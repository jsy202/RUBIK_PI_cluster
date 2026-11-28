#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "rpmparser.h"
#include "framecheck.h"

#include <QSerialPortInfo>
#include <QDebug>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <QDateTime>
#include <QRandomGenerator>
#include <QElapsedTimer>
#include <QCoreApplication>
#include <cstdio>
// ---- instrumentation (diagnostic copy only) ----
static QElapsedTimer g_t; static bool g_tinit=false;
static inline qint64 nowUs(){ if(!g_tinit){g_t.start();g_tinit=true;} return g_t.nsecsElapsed()/1000; }
static FILE *g_stage=nullptr;
static qint64 g_acceptMaxUs=0, g_acceptSumUs=0, g_acceptN=0, g_updMaxUs=0, g_feedMaxUs=0;
static qint64 g_statsUs=0, g_setTextUs=0, g_logUs=0, g_paintUs=0, g_flushUs=0;
static int g_histSize=0;
static long g_nflush=0;
static void stageDump(qint64 tms,int seq){
    if(!g_stage) return;
    fprintf(g_stage,"%lld,%d,%d,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld\n",(long long)tms,seq,g_histSize,
        (long long)g_flushUs,(long long)g_statsUs,(long long)g_setTextUs,(long long)g_logUs,(long long)g_paintUs,
        (long long)g_acceptMaxUs,(long long)g_updMaxUs,(long long)g_feedMaxUs);
    g_acceptMaxUs=0;g_updMaxUs=0;g_feedMaxUs=0;g_statsUs=0;g_setTextUs=0;
    if((++g_nflush & 63)==0) fflush(g_stage);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // === CSV 초기화 ===
    m_timerBase.start();
    g_stage=fopen("stage_times.csv","w");
    if(g_stage) fprintf(g_stage,"t_ms,seq,hist,flush_us,stats_us,setText_us,log_us,paint_us,accept_max_us,upd_max_us,feed_max_us\n");

    QString timestamp = QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    QString filename = QString("latency_metrics_%1.csv").arg(timestamp);

    m_csvFile.setFileName(filename);
    if (m_csvFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_csv.setDevice(&m_csvFile);
        m_csv << "seq,source,t_in_ms,t_frame_ms,e2e_latency_ms,raw_rpm,rpm\n";
    }

    // === 무결성 검사 모드 (임시조치): 거부된 줄 기록 ===
    const QByteArray protect = qgetenv("CLUSTER_PROTECT");
    m_protect = (protect == "1" || protect.toLower() == "true");
    if (m_protect) {
        m_rejectFile.setFileName(QString("reject_log_%1.csv").arg(timestamp));
        if (m_rejectFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            m_rejectLog.setDevice(&m_rejectFile);
            m_rejectLog << "t_ms,reason,raw_hex\n";
            m_rejectLog.flush();
        }
    }

    // 속도 업데이트 타이머
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MainWindow::update_values);
    m_timer->start(100);

    // RPM 애니메이션
    m_rpmAnimation = new QPropertyAnimation(this, "displayRpm", this);
    m_rpmAnimation->setEasingCurve(QEasingCurve::OutCubic);

    // UI 쓰로틀 (30Hz)
    m_uiThrottle.setInterval(kUiIntervalMs);
    m_uiThrottle.setTimerType(Qt::PreciseTimer);
    connect(&m_uiThrottle, &QTimer::timeout, this, &MainWindow::flushPendingRpm);
    m_uiThrottle.start();

    const QByteArray simulate = qgetenv("CLUSTER_SIMULATE");
    const QByteArray replayFile = qgetenv("CLUSTER_REPLAY_FILE");  // validation: recorded RPM sequence
    if (!replayFile.isEmpty())
        setupReplay(QString::fromLocal8Bit(replayFile));
    else if (simulate == "1" || simulate.toLower() == "true")
        setupSimulation();
    else
        setupSerialPort();

    // paintEvent 시점 연결
    if (auto tsLabel = qobject_cast<TimestampLabel*>(ui->rpmLabel)) {
        connect(tsLabel, &TimestampLabel::painted, this, [this]() {
            if (m_frameSeq <= 0 || m_frameSeq == m_lastLoggedSeq)
                return;

            qint64 t_paint = m_timerBase.elapsed();
            qint64 a=nowUs();
            logEvent(m_frameSeq, m_frameSerialTime, t_paint,
                     m_frameRawRpm, m_frameRpm);
            g_logUs=nowUs()-a;
            m_lastLoggedSeq = m_frameSeq;
            stageDump(t_paint,m_frameSeq);
        });
    }
}

MainWindow::~MainWindow()
{
    if (m_serialPort && m_serialPort->isOpen())
        m_serialPort->close();
    if (g_stage){fflush(g_stage);fclose(g_stage);g_stage=nullptr;}
    if (m_csvFile.isOpen())
        m_csvFile.close();
    if (m_rejectFile.isOpen())
        m_rejectFile.close();
    delete ui;
}

int MainWindow::displayRpm() const noexcept { return m_displayRpm; }

void MainWindow::setDisplayRpm(int rpm) noexcept
{
    if (m_displayRpm == rpm) return;
    m_displayRpm = rpm;
    const QString text = QString::number(rpm);
    if (ui->rpmLabel && ui->rpmLabel->text() != text) {
        qint64 a=nowUs();
        ui->rpmLabel->setText(text);
        g_setTextUs=nowUs()-a;
    }
}

void MainWindow::readSerialData()
{
    if (m_protect) {
        const FrameCheck::Result r =
            FrameCheck::consume(m_serialBuffer, m_serialPort->readAll(), kMaxLineLen, kMaxBufferBytes);
        for (const auto &rej : r.rejects) {
            const char *reason = rej.reason == FrameCheck::Reject::Crc ? "crc"
                               : rej.reason == FrameCheck::Reject::TooLong ? "too_long" : "format";
            if (m_rejectLog.device()) {
                m_rejectLog << m_timerBase.elapsed() << "," << reason << ","
                            << QString::fromLatin1(rej.raw.toHex().toUpper()) << "\n";
                m_rejectLog.flush();
            }
        }
        for (const int rawRpm : r.values)
            acceptRpmSample(rawRpm, "serial");
        return;
    }

    // Line parsing lives in rpmparser.h (unit-tested); behaviour unchanged.
    const QVector<int> samples =
        RpmParser::consume(m_serialBuffer, m_serialPort->readAll(), kMaxLineLen, kMaxBufferBytes);
    for (const int rawRpm : samples)
        acceptRpmSample(rawRpm, "serial");
}

void MainWindow::flushPendingRpm()
{
    if (m_pendingRpm < 0) return;
    const qint64 flushStart=nowUs();
    struct FG{qint64 a; ~FG(){ g_flushUs=nowUs()-a; }} fg{flushStart};

    const int target = m_pendingRpm;
    const int rawTarget = m_pendingRawRpm;
    const int seq = m_pendingSeq;
    const qint64 tIn = m_pendingSerialTime;

    const int start = m_displayRpm;
    const qint64 delta = std::abs(qint64(target) - start);   // 64-bit: no overflow for any ints (DEF-SW-02)

    m_pendingRpm = -1;
    m_pendingRawRpm = -1;
    m_pendingSeq = -1;
    m_pendingSerialTime = 0;
    m_frameSeq = seq;
    m_frameRawRpm = rawTarget;
    m_frameRpm = target;
    m_frameSerialTime = tIn;
    m_frameSource = m_pendingSource;
    m_lastRawRpmValue = rawTarget;
    m_lastRpmValue = target;

    if (++m_flushCount % 32 == 0) {
        qint64 a=nowUs();
        refreshRpmStats();
        g_statsUs=nowUs()-a;
    }
    g_histSize=m_history.size();

    const QByteArray animate = qgetenv("CLUSTER_ANIMATE");
    if (!(animate == "1" || animate.toLower() == "true")) {
        setDisplayRpm(target);
        return;
    }

    if (delta < kSmallDelta) {
        setDisplayRpm(target);
        return;
    }

    const int dur = int(2 * std::clamp<qint64>(delta, 30, 90));   // == clamp(2*delta, 60, 180), no overflow (DEF-SW-02)
    if (m_rpmAnimation->state() == QAbstractAnimation::Running)
        m_rpmAnimation->stop();
    m_rpmAnimation->setDuration(dur);
    m_rpmAnimation->setStartValue(start);
    m_rpmAnimation->setEndValue(target);
    m_rpmAnimation->start();
}

void MainWindow::update_values()
{
    struct UG{qint64 a; ~UG(){ qint64 d=nowUs()-a; if(d>g_updMaxUs) g_updMaxUs=d; }} ug{nowUs()};
    const double currentRpm = static_cast<double>(m_displayRpm);
    const double wheelCirc  = M_PI * 2.5;
    const double calculated = currentRpm * (4.5 / 2.5) * wheelCirc * 10.0 / 60.0;

    const int newSpeed = static_cast<int>(calculated);
    if (newSpeed != m_speed) {
        m_speed = newSpeed;
        if (ui->speedLabel)
            ui->speedLabel->setText(QString::number(m_speed));
    }
}

int MainWindow::correctRpmValue(int rawRpm)
{
    return RpmParser::correct(rawRpm);
}

void MainWindow::logEvent(int seq, qint64 t_serial, qint64 t_paint, int rawRpm, int rpm)
{
    if (!m_csv.device()) return;

    qint64 dt_sp = (t_paint - t_serial); // 엔드투엔드 지연시간

    m_csv << seq << "," << m_frameSource << "," << t_serial << "," << t_paint << ","
          << dt_sp << "," << rawRpm << "," << rpm << "\n";
    m_csv.flush();
}

void MainWindow::acceptRpmSample(int rawRpm, const QString &source)
{
    struct AG{qint64 a; ~AG(){ qint64 d=nowUs()-a; if(d>g_acceptMaxUs) g_acceptMaxUs=d; }} ag{nowUs()};
    const int finalRpm = correctRpmValue(rawRpm);

    m_seq++;
    m_lastSerialTime = m_timerBase.elapsed();
    m_lastSource = source;
    m_pendingSeq = m_seq;
    m_pendingSerialTime = m_lastSerialTime;
    m_pendingSource = source;
    m_pendingRawRpm = rawRpm;
    m_pendingRpm = finalRpm;
    m_history.append({m_lastSerialTime, rawRpm, finalRpm, source});
}

void MainWindow::refreshRpmStats()
{
    QVector<RpmSample> sorted = m_history;
    std::sort(sorted.begin(), sorted.end(),
              [](const RpmSample &a, const RpmSample &b) {
                  if (a.rpm != b.rpm) return a.rpm < b.rpm;
                  if (a.source != b.source) return a.source < b.source;
                  return a.tIn < b.tIn;
              });
    if (!sorted.isEmpty())
        m_rpmP95 = sorted.at(int(qint64(sorted.size()) * 95 / 100)).rpm;
}

void MainWindow::setupSerialPort()
{
    m_serialPort = new QSerialPort(this);
    m_serialPort->setReadBufferSize(1024);

    QString portName = QString::fromLocal8Bit(qgetenv("CLUSTER_SERIAL_PORT"));
    const int baudRate = QString::fromLocal8Bit(qgetenv("CLUSTER_BAUD")).toInt();

    if (portName.isEmpty()) {
        const auto infos = QSerialPortInfo::availablePorts();
        if (!infos.isEmpty())
            portName = infos.first().portName();
    }

    if (portName.isEmpty()) {
        qWarning() << "No serial ports available. Set CLUSTER_SERIAL_PORT or CLUSTER_SIMULATE=1.";
        if (ui->rpmLabel) ui->rpmLabel->setText("Port Err");
        return;
    }

    qDebug() << "Connecting to serial port:" << portName;

    m_serialPort->setPortName(portName);
    m_serialPort->setBaudRate(baudRate > 0 ? baudRate : QSerialPort::Baud9600);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::OneStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);

    if (m_serialPort->open(QIODevice::ReadOnly)) {
        connect(m_serialPort, &QSerialPort::readyRead,
                this, &MainWindow::readSerialData);
    } else {
        qWarning() << "Failed to open serial port:" << m_serialPort->errorString();
        if (ui->rpmLabel) ui->rpmLabel->setText("Open Err");
    }
}

void MainWindow::setupSimulation()
{
    m_lastSource = "simulation";
    qDebug() << "Running with simulated RPM input.";

    m_simTimer.setInterval(20);
    m_simTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_simTimer, &QTimer::timeout, this, &MainWindow::generateSimulatedRpm);
    m_simTimer.start();
}

void MainWindow::generateSimulatedRpm()
{
    const double t = static_cast<double>(m_timerBase.elapsed()) / 1000.0;
    const int wave = static_cast<int>(2500.0 + 1700.0 * std::sin(t * 1.3));
    const int noise = static_cast<int>(QRandomGenerator::global()->bounded(121)) - 60;
    acceptRpmSample(wave + noise, "simulation");
}


// Validation input: replays a file of RPM values (same line protocol as the serial port)
// at a fixed interval, so performance runs are repeatable without Arduino/sensor hardware.
//   CLUSTER_REPLAY_FILE=<path>  CLUSTER_REPLAY_INTERVAL_MS=<ms, default 20>
// The sequence is played once; samples go through the same acceptRpmSample() path.
bool MainWindow::setupReplay(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "Cannot open CLUSTER_REPLAY_FILE:" << path;
        if (ui->rpmLabel) ui->rpmLabel->setText("Replay Err");
        return false;
    }
    QByteArray buffer;
    const QByteArray data = f.readAll() + "\n";
    m_replaySamples = RpmParser::consume(buffer, data, kMaxLineLen, data.size());
    m_replayIndex = 0;
    m_lastSource = "replay";

    const int interval = QString::fromLocal8Bit(qgetenv("CLUSTER_REPLAY_INTERVAL_MS")).toInt();
    m_replayTimer.setInterval(interval > 0 ? interval : 20);
    m_replayTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_replayTimer, &QTimer::timeout, this, &MainWindow::feedReplaySample);
    m_replayTimer.start();
    qDebug() << "Replaying" << m_replaySamples.size() << "RPM samples from" << path
             << "every" << m_replayTimer.interval() << "ms";
    return true;
}

void MainWindow::feedReplaySample()
{
    struct FD{qint64 a; ~FD(){ qint64 d=nowUs()-a; if(d>g_feedMaxUs) g_feedMaxUs=d; }} fd{nowUs()};
    if (m_replayIndex >= m_replaySamples.size()) {
        m_replayTimer.stop();
        qDebug() << "Replay finished" << "m_seq" << m_seq << "history" << m_history.size();
        QTimer::singleShot(1500, qApp, &QCoreApplication::quit);
        return;
    }
    acceptRpmSample(m_replaySamples.at(m_replayIndex++), "replay");
}

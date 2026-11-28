// Regression test for the long-run latency degradation found in the blind diagnosis
// (validation/blind_diagnosis): an unbounded sample history was copied and sorted on the UI thread
// every 32nd flush, so one flush per ~second took longer the longer the app had been running.
//
// The test does not assume where the cost comes from. It accumulates a large number of samples
// and asserts that the slowest of the next 64 flushes is still short. A healthy build needs
// microseconds; the defective build needed tens of milliseconds at this size.
#include <QtTest>
#include <QTemporaryDir>
#include <QElapsedTimer>

#include "mainwindow.h"

namespace {
constexpr int kManySamples = 300000;       // about 100 minutes of input at 20 ms
constexpr int kFlushesObserved = 64;       // covers a periodic job that runs every 32nd flush
constexpr double kLimitMs = 10.0;          // far above a healthy flush, far below the defective one

void invoke(MainWindow &w, const char *slot)
{
    QVERIFY2(QMetaObject::invokeMethod(&w, slot, Qt::DirectConnection), slot);
}
} // namespace

class TstFlushCost : public QObject
{
    Q_OBJECT
    QTemporaryDir *m_dir{nullptr};
    QString m_oldCwd;

    // slowest flush (ms) among kFlushesObserved flushes performed after `prefill` samples were accepted
    double slowestFlushAfter(int prefill)
    {
        QByteArray content;
        const int total = prefill + kFlushesObserved;
        for (int i = 0; i < total; ++i)
            content += QByteArray::number(800 + int(qint64(i) * 7919 % 6000)) + "\n";   // 64-bit: i * 7919 overflows int above ~271,000
        const QString path = m_dir->filePath("replay.txt");
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return -1;
        f.write(content);
        f.close();

        qputenv("CLUSTER_REPLAY_FILE", path.toLocal8Bit());
        qputenv("CLUSTER_REPLAY_INTERVAL_MS", "3600000");     // the replay timer never fires by itself
        double slowest = 0.0;
        {
            MainWindow w;
            for (int i = 0; i < prefill; ++i) invoke(w, "feedReplaySample");
            for (int i = 0; i < kFlushesObserved; ++i) {
                invoke(w, "feedReplaySample");                 // a flush only works on a pending sample
                QElapsedTimer t;
                t.start();
                invoke(w, "flushPendingRpm");
                slowest = qMax(slowest, t.nsecsElapsed() / 1e6);
            }
        }
        qunsetenv("CLUSTER_REPLAY_FILE");
        qunsetenv("CLUSTER_REPLAY_INTERVAL_MS");
        return slowest;
    }

private slots:
    void init()
    {
        m_dir = new QTemporaryDir;
        QVERIFY(m_dir->isValid());
        m_oldCwd = QDir::currentPath();
        QDir::setCurrent(m_dir->path());
    }
    void cleanup()
    {
        QDir::setCurrent(m_oldCwd);
        delete m_dir;
        m_dir = nullptr;
    }

    void flushTimeDoesNotGrowWithNumberOfProcessedSamples()
    {
        const double fresh = slowestFlushAfter(0);
        const double aged = slowestFlushAfter(kManySamples);
        qInfo() << "slowest flush (ms): fresh" << fresh << " after" << kManySamples << "samples" << aged;
        QVERIFY2(fresh >= 0 && aged >= 0, "could not prepare the replay file");
        QVERIFY2(aged < kLimitMs,
                 qPrintable(QString("slowest flush after %1 samples took %2 ms (limit %3 ms, fresh app %4 ms)")
                            .arg(kManySamples).arg(aged).arg(kLimitMs).arg(fresh)));
    }
};

QTEST_MAIN(TstFlushCost)
#include "tst_flushcost.moc"

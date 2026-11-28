# RUBIK Pi 3 Qt Digital Cluster

Arduino가 UART로 보내는 RPM을 Qt 디지털 클러스터에 표시하고, 표시까지의 지연을 CSV로 기록하는 프로젝트다. 이 저장소의 **대표 검증**은 아래의 "오래 켜 두면 가끔 멈칫하는 계기판" 결함 주입 진단 실습이다(증상 관측, 원인 추적, 수정, 전후 비교, 봉인한 정답과 대조). 간헐 RPM 튐과 CRC 임시조치는 보조 실험(시뮬레이션)이다.

## Representative Verification: 오래 켜 두면 가끔 멈칫하는 계기판 (결함 주입 진단 실습)

> 이 실습의 결함은 **의도적으로 심은 것**이다. 결함은 AI 서브에이전트가 심고 정답을 봉인했으며(해시 파일은 진단 시작 전에 만들었지만 정답 공개와 같은 커밋으로 올라가서, 그 순서는 git으로 증명되지 않는다), 진단은 정답을 모르는 별도의 AI 서브에이전트가 증상 문서만 보고 수행했다. 아래 수치는 모두 실제 실행 결과이고, 환경은 x86 오프스크린 컨테이너이며 RUBIK Pi 실보드가 아니다.

**증상(사람이 알아챌 수 있는 수준).** 장시간 켜 둔 계기판이 가끔 한 프레임 멈칫하고, 오래 켤수록 심해지며, 평균 지연은 정상으로 보이고, 재시작하면 회복된다. 사람이 느끼는 끊김은 100 ms 이상으로 보았다(지각 지연의 경험칙, 가정).

### 1. 느려진 이유에 대한 가설 3개와 검증 설계

처음에 세운 가설은 9개였고(전체는 [DIAGNOSIS.md](validation/blind_diagnosis/DIAGNOSIS.md) 3장), 원인이 올 수 있는 세 갈래(입출력, 시스템 부하, 계산)로 묶으면 아래 세 개다.

| 가설 | 검증을 어떻게 설계했나 | 결과 |
|---|---|---|
| H1 디스크 쓰기(CSV flush)가 UI를 막는다 | CSV를 쓰는 함수의 소요 시간을 프레임마다 기록하고, 0분부터 25분까지 증가 추세가 있는지 본다. 그 시간이 해당 프레임의 지연에 포함되는지도 코드로 확인 | **기각.** 7~30 ms로 증가 추세가 없고, 지연을 잰 뒤에 실행되어 프레임 지연에 안 들어간다 |
| H2 다른 프로세스와의 CPU 경합이다 | 컨테이너 3~6개를 동시에 돌려 부하를 주고, 같은 부하에서 고친 앱과 비교 | **기각.** 같은 부하에서 고친 앱은 평탄했다 |
| H3 쌓인 데이터 전체를 도는 계산이 UI 스레드에 있다 | 처리 단계마다 소요 시간과 쌓인 샘플 수를 함께 기록하고, 33.3 ms를 넘은 프레임이 어느 단계였는지 대응시킨다. 입력 속도를 달리해(3 ms 대 6 ms) 비용이 시간이 아니라 샘플 수에 따르는지 가른다 | **맞음** |

### 2. 문제 발견(재현)과 수정

- **재현.** 입력 700,000샘플을 2 ms 간격으로 반복 재생(정상 20 ms 속도로 3시간 53분 분량, 실제 약 25분). 평균은 정상인데 33.3 ms 초과 988번, 100 ms 이상 309번, 최대 145 ms가 나타났고 오래 켤수록 늘었다.
- **원인.** 받은 샘플을 상한 없이 전부 쌓아 두고, 약 1초마다(32번째 화면 갱신) 그 전체를 복사해 정렬한다. 그 결과는 어디에도 쓰이지 않는다. 33.3 ms를 넘은 988개는 전부 정렬이 실행된 프레임이었고, 정렬 시간은 이력 크기에 거의 비례했다(10만에서 15.7 ms, 69만에서 133 ms). 32번 중 1번만 영향을 받아 평균에는 안 보인다.
- **수정.** 이력을 최근 1,024개로 제한(코드 3줄).

### 3. 회귀검증

| 확인 | 방법 | 결과 |
|---|---|---|
| 같은 조건에서 사라졌나 | 같은 입력, 같은 간격, 같은 길이로 수정 전후 비교 | 33.3 ms 초과 988 → **0**, 100 ms 이상 309 → **0**, 최대 145 → 10 ms |
| 값이 안 바뀌었나 | 로그에 남은 모든 행을 입력 파일과 비교, 두 앱의 공통 seq 2,453개 비교 | 불일치 0건(화면에 그려진 샘플만 로그에 남으므로 입력 전수 비교는 아님) |
| 기존 기능이 안 깨졌나 | 기존 `tst_mainwindow` 시험을 고친 앱에 실행 | 29개 통과 |
| 같은 결함이 다시 생기면 잡히나 | 새 회귀 시험 [tst_flushcost](tests/tst_flushcost/tst_flushcost.cpp): 샘플 30만 개를 쌓은 뒤 이어지는 64번의 화면 갱신 중 가장 느린 것이 10 ms 미만인지 검사 | 결함 있는 앱 **63.4 ms로 실패**, 고친 앱 0.043 ms 통과, 현재 앱 0.011 ms 통과 |

회귀 시험은 결함이 어느 코드인지 가정하지 않고 "오래 쓴 뒤의 화면 갱신(flush) 시간"만 본다. 갱신 경로에서 같은 종류의 열화가 다른 코드로 생겨도 잡지만, 그리는 단계 등 다른 경로의 열화는 이 시험의 범위 밖이다. 이 시험은 `scripts/run_unit_tests.sh`(CI)에 들어 있고, 세 대상 확인 결과는 [regression_run.txt](validation/blind_diagnosis/results/regression_run.txt)에 있다.

봉인한 정답과 위치, 메커니즘, 수정 방향이 모두 일치했다([REVEAL.md](validation/blind_diagnosis/REVEAL.md)).

**검증 규모(프레임 수).** 긴 쌍: 입력 700,000샘플 × 2(수정 전, 후), CSV 43,619 / 42,370행. 짧은 쌍: 입력 160,000샘플 × 4, 계측본 입력 700,000샘플 × 1.

**한계.** 오프스크린 컨테이너이고 RUBIK Pi 실보드가 아니다. 20 ms 환산은 외삽이다. paint 단계는 따로 재지 않았다. 100 ms는 가정이다. 결함은 심은 것이라 실제 현장 사고가 아니다.

- 진단 보고서: [validation/blind_diagnosis/DIAGNOSIS.md](validation/blind_diagnosis/DIAGNOSIS.md)
- 증상 문서: [validation/blind_diagnosis/SYMPTOM.md](validation/blind_diagnosis/SYMPTOM.md)
- 그림: [validation/blind_diagnosis/results/timeline.svg](validation/blind_diagnosis/results/timeline.svg)

## Supporting Experiment: 간헐 RPM 튐과 CRC 임시조치 (시뮬레이션)

> 2025-10-21의 현상 설명은 작성자와 팀원의 증언이다. 아래 수치는 **시뮬레이션** 결과이며 실제 현장 로그가 아니다. 발생률(32,400프레임에 1회)은 측정값이 아니라 설정값이고, 회로 원인은 추정이다.

**상황.** 2025-10-21, 팀원이 RPM이 순간 튀었다가 돌아오는 것을 관측했고 이후 1~2번 더 관측됐다. 작성자는 보지 못했고, 소프트웨어 디버깅으로도 원인을 못 찾았다. 당시 시스템은 줄마다 "정수인가"만 확인했고, 버려진 줄이나 덮어쓰인 샘플은 로그에 남지 않았다. 튄 값이 정상 숫자처럼 보이면 형식 검사로는 걸러지지 않는다.

**검증.** 실제 앱을 가상 시리얼로 **32,400프레임(20 ms 주기, 약 10.8분) 실시간** 돌리는 동안, 정상 숫자처럼 보이는 튄 값(앞자리 글자의 비트 하나가 바뀜)이 **정확히 1건** 나오게 하고, 두 방식이 그 1건을 잡는지 본다. 6,000 / 12,500 / 19,000 / 26,000번째 프레임의 4곳에서 반복했다.

1. 형식 검사만(당시 구현)
2. 줄마다 CRC-8 검산값(임시조치): 안 맞으면 버리고, 마지막 정상값을 유지하고, 사유와 원본 바이트를 기록

**결과 (32,400프레임 × 4번, 튄 값 1건씩).**

| 튄 값 위치 | 보낸 값 → 받은 값 | 형식 검사: 틀린 값이 화면에 / 기록 | CRC: 틀린 값이 화면에 / 기록 |
|---|---|---|---|
| 6,000번째 | 971 → 871 | **나감** / 없음 | 안 나감 / **있음** |
| 12,500번째 | 818 → 918 | 안 나감 / 없음 | 안 나감 / **있음** |
| 19,000번째 | 1345 → 0345 | 안 나감 / 없음 | 안 나감 / **있음** |
| 26,000번째 | 1643 → 0643 | **나감** / 없음 | 안 나감 / **있음** |
| **합계** | | 화면 2/4, 기록 **0/4** | 화면 0/4, 기록 **4/4** |

형식 검사는 4건 중 2건을 틀린 값으로 화면에 내보냈고, 4건 모두 흔적을 남기지 못했다. CRC는 4건 모두 거부 기록으로 잡았다. 나머지 2건이 화면에 안 나간 것은 33 ms 쓰로틀에서 다음 샘플에 덮였기 때문이다.

**검증 규모(프레임 수).**

| 검증 | 프레임 수 | 결함 |
|---|---|---|
| **핵심: 실제 앱, 튄 값 1건** | 32,400프레임 × 4번 = 129,600프레임(보호 끔, 켬 각각), 합계 43.2분 | 1번에 1건, 합계 4건 |
| 보조: 파서 수준 시뮬레이션 | 900만 프레임(50시간) | 247건: 형식 검사 106건(43%) 놓침, CRC 0건 |
| 보조: 실제 앱, 가속 | 10,000프레임(각각) | 104건: 화면에 그려진 틀린 값 형식 검사 31, CRC 0 |
| 참고: 무작위 결함 1건씩, 실제 앱 | 32,400프레임 × 4번(각각) | 4건: 형식 검사도 전부 걸렀음(기록은 없음) |

**한계.** 이 실험은 4번 반복이고 튄 값은 4건이다. CRC는 전송 구간 변조만 막고, 송신 전에 이미 틀린 값은 통과한다. 걸러진 순간에는 이전 값이 유지된다. 회로 근본 원인은 미확정이다. PTY는 실제 UART가 아니다.

- 보고서: [validation/fault_injection/README.md](validation/fault_injection/README.md)
- 상황 설명서(사실, 증언, 추정 구분): [validation/fault_injection/SITUATION.md](validation/fault_injection/SITUATION.md)
- 설계 문서: [docs/superpowers/specs/2026-11-23-uart-spike-containment-design.md](docs/superpowers/specs/2026-11-23-uart-spike-containment-design.md)

### How to Run (하드웨어 불필요)

```bash
docker build -f Dockerfile.verify -t rubik-verify .
# 단위/통합 시험: tests/tst_framecheck, tests/tst_rpmparser, tests/tst_mainwindow
# 파서 수준 시뮬레이션과 실제 앱 시험: validation/fault_injection/README.md 8절 참고
```


## Project
RUBIK Pi 3 보드에서 동작하는 C++/Qt5 디지털 클러스터다. Arduino가 시리얼(9600 baud)로 보내는 RPM 값을 화면에 표시하고, 그 과정의 지연시간을 CSV로 기록해 분석한다.

## Architecture
```text
Sensor → Arduino → Serial → readSerialData() → acceptRpmSample()  [t_in]
       → pending (30 Hz flush, 33 ms QTimer) → setText → TimestampLabel::paintEvent  [t_frame] → CSV → 분석
```

## Historical Research Result (original research / poster)

- 논문: 「루빅파이 3에서 QT 기반 디지털 클러스터 시스템의 성능 평가」
- 정승육(SeungYook Jung): 제1저자

> **출처: original research poster result.** RUBIK Pi 3 연구 환경에서 측정한 값이다. 원본 측정 CSV는 이 저장소에 포함되어 있지 않다.
> 위의 검증 실습과 보조 실험(PC/Docker 시뮬레이션)과는 별개이며, 그 결과와 섞거나 같은 조건으로 비교하지 않는다.
> 측정한 코드는 연구 당시 코드인 tag [`research-baseline`](https://github.com/jsy202/RUBIK_PI_cluster/tree/research-baseline) (`4d4e3f8`)이다. 이후 main에 반영된 SW 수정은 이 결과에 포함되지 않으며, 수정된 코드는 RUBIK Pi에서 측정하지 않았다.

| 항목 | 값 |
|---|---|
| 목표 UI update rate | 30 Hz |
| 비교 기준 | 약 33.3 ms (30 Hz 한 주기, soft budget) |
| 측정 횟수 | 3,000회 이상 |
| 평균 latency | **10.38 ms** |
| 최대 latency | **21 ms** |

RPM 수신 이후 Qt 렌더링 완료까지 3,000회 이상 측정한 결과 평균 10.38 ms, 최대 21 ms로, 30 Hz 요구 기준인 약 33.3 ms 이내임을 확인했다.

## Measurement Boundary

`RPM sample accepted by Qt application → QLabel paintEvent completed`

| 포함 | 미포함 |
|---|---|
| Qt 애플리케이션이 sample을 받은 이후의 처리 | 센서 측정 |
| 30 Hz throttle 대기 | UART/Serial 전송 시간 |
| paintEvent 완료까지 | compositor / vsync |
| | 실제 물리 디스플레이 표시 |

코드 기준의 상세 정의: [validation/measurement_boundary.md](validation/measurement_boundary.md)

---

## Original Research Documentation (연구 당시 README 원문)

> 아래는 연구 당시 README 원문이며 수정하지 않았다. 원문의 "E2E 지연시간"은 위에 적은 측정 경계(`sample accepted → paintEvent completed`)를 뜻하며, 센서나 물리 디스플레이를 포함하지 않는다.


이 저장소는 **RUBIK PI 3 보드에서 Qt 기반 디지털 클러스터 시스템을 구현하고, 센서 데이터가 화면에 표시되기까지의 End-to-End(E2E) 지연시간을 측정하기 위한 프로젝트**입니다.

포스터/논문에서 사용한 전체 흐름은 다음과 같습니다.

```text
Sensor Data -> Arduino -> Serial Bus -> Debian/RUBIK PI 3 -> Qt Program -> CSV File -> MATLAB/Python Analysis
```

Qt 애플리케이션은 시리얼 포트로 들어오는 RPM 값을 받아 디지털 클러스터 화면에 표시하고, 데이터가 애플리케이션에 들어온 시점부터 Qt 위젯이 실제로 paint 된 시점까지의 시간을 CSV로 기록합니다. 이후 Python 또는 MATLAB 스크립트로 평균 지연시간, 지터, 최악 지연시간, 지연 분포를 분석할 수 있습니다.

## 주요 기능

- Qt 5 기반 디지털 클러스터 GUI
- 시리얼 통신 기반 RPM 데이터 수신
- RPM 값 기반 속도 표시
- 30Hz UI 갱신 제한
- E2E 지연시간 CSV 로깅
- 센서/아두이노 없이 실행 가능한 시뮬레이션 모드
- Python 분석 스크립트 제공
- MATLAB 분석 스크립트 제공
- Docker 기반 빌드 및 실행 환경 제공

## 프로젝트 구조

```text
.
├── ctest101.pro                  # qmake 프로젝트 파일
├── main.cpp                      # Qt 애플리케이션 진입점, 배경 리소스 설정
├── mainwindow.cpp                # 시리얼 수신, UI 갱신, CSV 로깅 핵심 로직
├── mainwindow.h                  # MainWindow 클래스 선언
├── mainwindow.ui                 # Qt Designer UI 파일
├── timestamplabel.h              # paint 완료 시점을 알리기 위한 QLabel 확장 클래스
├── resources.qrc                 # Qt 리소스 파일
├── images/                       # 클러스터 배경 이미지
├── scripts/
│   ├── analyze_latency.py         # Python 지연시간 분석 스크립트
│   └── analyze_latency.m          # MATLAB 지연시간 분석 스크립트
├── Dockerfile                    # Qt 빌드/실행용 Dockerfile
└── README.md
```

## 측정 정의

본 프로젝트에서 E2E 지연시간은 다음과 같이 정의합니다.

```text
T_E2E = T_frame - T_in
```

- `T_in`: RPM 데이터가 Qt 애플리케이션에 수신된 시점
- `T_frame`: 해당 RPM 값이 Qt GUI 위젯에 렌더링 완료된 시점
- `T_E2E`: 수신부터 화면 표시까지 걸린 전체 시간

앱은 `TimestampLabel`의 `paintEvent()`가 끝난 시점을 사용해 `T_frame`을 기록합니다. 따라서 단순히 `setText()`를 호출한 시간이 아니라, Qt가 실제 화면 갱신을 수행한 뒤의 시점을 기준으로 로그가 남습니다.

## 요구 환경

### 네이티브 빌드

Ubuntu/Debian 계열 기준으로 다음 패키지가 필요합니다.

```bash
sudo apt update
sudo apt install -y \
  build-essential \
  qtbase5-dev \
  qt5-qmake \
  qtbase5-dev-tools \
  libqt5serialport5-dev
```

### Docker 빌드

Docker를 사용할 경우 로컬에 Qt 개발 패키지를 직접 설치하지 않아도 됩니다.

```bash
docker --version
```

## 빌드 방법

### 네이티브 빌드

```bash
qmake ctest101.pro
make -j"$(nproc)"
```

빌드가 성공하면 현재 디렉터리에 실행 파일이 생성됩니다.

```text
digital_cluster
```

### Docker 빌드

```bash
docker build -t digital-cluster .
```

Dockerfile은 두 단계로 구성되어 있습니다.

- build stage: Ubuntu 20.04에서 Qt 5 프로젝트 빌드
- runtime stage: Debian bullseye slim에 실행에 필요한 Qt 런타임만 포함

## 실행 방법

### 1. 실제 RUBIK PI 3 / Arduino / 센서 환경

기본 시리얼 설정은 다음과 같습니다.

- Baud rate: `9600`
- Data bits: `8`
- Parity: `None`
- Stop bits: `1`
- Flow control: `None`

실행 예시:

```bash
CLUSTER_SERIAL_PORT=/dev/ttyACM0 CLUSTER_BAUD=9600 ./digital_cluster
```

USB-Serial 장치명이 `/dev/ttyUSB0`인 경우:

```bash
CLUSTER_SERIAL_PORT=/dev/ttyUSB0 CLUSTER_BAUD=9600 ./digital_cluster
```

`CLUSTER_SERIAL_PORT`를 지정하지 않으면 Qt가 감지한 첫 번째 시리얼 포트를 사용합니다. 실험 재현성을 위해서는 포트를 명시하는 것을 권장합니다.

### 2. 노트북/PC에서 시뮬레이션 실행

RUBIK PI 3, Arduino, 센서가 없어도 GUI와 로깅 파이프라인을 확인할 수 있습니다.

```bash
CLUSTER_SIMULATE=1 ./digital_cluster
```

시뮬레이션 모드는 내부적으로 주기적인 RPM 값을 생성합니다. 이 모드에서도 실제 실행과 동일하게 CSV 로그가 생성되고 분석 스크립트를 사용할 수 있습니다.

### 3. Docker로 GUI 실행

Linux X11 환경에서 Docker 컨테이너로 실행하는 예시입니다.

```bash
xhost +local:docker

docker run --rm -it \
  -e DISPLAY="$DISPLAY" \
  -e CLUSTER_SIMULATE=1 \
  -e QT_X11_NO_MITSHM=1 \
  -v /tmp/.X11-unix:/tmp/.X11-unix \
  digital-cluster
```

실제 시리얼 장치를 연결해서 Docker로 실행하려면 장치를 컨테이너에 넘겨야 합니다.

```bash
xhost +local:docker

docker run --rm -it \
  -e DISPLAY="$DISPLAY" \
  -e CLUSTER_SERIAL_PORT=/dev/ttyACM0 \
  -e CLUSTER_BAUD=9600 \
  -e QT_X11_NO_MITSHM=1 \
  -v /tmp/.X11-unix:/tmp/.X11-unix \
  --device=/dev/ttyACM0 \
  digital-cluster
```

## 환경변수

| 변수 | 기본값 | 설명 |
| --- | --- | --- |
| `CLUSTER_SERIAL_PORT` | 첫 번째 감지 포트 | 사용할 시리얼 포트 경로 |
| `CLUSTER_BAUD` | `9600` | 시리얼 baud rate |
| `CLUSTER_SIMULATE` | 비활성 | `1` 또는 `true`로 설정하면 시뮬레이션 RPM 입력 사용 |
| `CLUSTER_ANIMATE` | 비활성 | `1` 또는 `true`로 설정하면 RPM 표시 애니메이션 사용 |

지연시간 측정 시에는 `CLUSTER_ANIMATE`를 끄는 것을 권장합니다. 애니메이션을 켜면 표시 값이 중간값을 거치므로 “수신된 값이 처음 화면에 표시된 시점”을 엄밀하게 비교하기 어려워질 수 있습니다.

## CSV 로그

앱을 실행하면 실행 위치에 다음 형식의 CSV 파일이 생성됩니다.

```text
latency_metrics_YYYYMMDD_hhmmss.csv
```

CSV 컬럼은 다음과 같습니다.

| 컬럼 | 의미 |
| --- | --- |
| `seq` | 수신 샘플 번호 |
| `source` | `serial` 또는 `simulation` |
| `t_in_ms` | 애플리케이션이 데이터를 수신한 시점 |
| `t_frame_ms` | Qt 위젯 paint 완료 시점 |
| `e2e_latency_ms` | `t_frame_ms - t_in_ms` |
| `raw_rpm` | 시리얼/시뮬레이션에서 받은 원본 RPM |
| `rpm` | 보정 후 화면에 표시한 RPM |

예시:

```csv
seq,source,t_in_ms,t_frame_ms,e2e_latency_ms,raw_rpm,rpm
1,serial,120,131,11,2500,2500
2,serial,140,151,11,2512,2512
```

## 분석 방법

### Python 분석

```bash
python3 scripts/analyze_latency.py latency_metrics_YYYYMMDD_hhmmss.csv --out-dir analysis_output
```

출력되는 주요 지표:

- 샘플 수
- 평균 지연시간
- 지터: 표준편차
- 최소 지연시간
- 최악 지연시간
- p50, p95, p99 지연시간

`matplotlib`가 설치되어 있으면 다음 이미지도 생성됩니다.

- `analysis_output/latency_trend.png`
- `analysis_output/latency_distribution.png`

`matplotlib` 설치:

```bash
python3 -m pip install matplotlib
```

### MATLAB 분석

MATLAB에서 다음 명령을 실행합니다.

```matlab
analyze_latency("latency_metrics_YYYYMMDD_hhmmss.csv")
```

MATLAB 스크립트는 평균 지연시간, 지터, 최악 지연시간을 출력하고 trend/distribution 그래프를 저장합니다.

## 실험 절차 예시

1. Arduino가 RPM 값을 줄 단위 정수 문자열로 송신하도록 설정합니다.

   ```text
   2500\n
   2512\n
   2498\n
   ```

2. RUBIK PI 3에서 시리얼 장치를 확인합니다.

   ```bash
   ls /dev/ttyACM*
   ls /dev/ttyUSB*
   ```

3. 앱을 실행합니다.

   ```bash
   CLUSTER_SERIAL_PORT=/dev/ttyACM0 CLUSTER_BAUD=9600 ./digital_cluster
   ```

4. 충분한 시간 동안 데이터를 수집합니다.

5. 생성된 CSV를 분석합니다.

   ```bash
   python3 scripts/analyze_latency.py latency_metrics_20260612_141545.csv --out-dir analysis_output
   ```

6. 평균 지연시간, 지터, 최악 지연시간, 분포 그래프를 포스터/논문 결과와 비교합니다.

## 구현 로직 요약

### 시리얼 수신

`mainwindow.cpp`의 `readSerialData()`는 시리얼 포트에서 들어온 바이트를 버퍼에 저장하고, 줄바꿈 문자 `\n` 기준으로 RPM 샘플을 분리합니다. 너무 긴 라인은 무시해 잘못된 입력이 UI 갱신 루프를 방해하지 않도록 했습니다.

### UI 갱신

수신된 RPM은 바로 화면에 반영하지 않고, 30Hz 타이머에서 `flushPendingRpm()`을 통해 UI에 적용합니다. 이는 너무 높은 빈도의 입력이 들어와도 UI가 과도하게 갱신되지 않도록 하기 위한 구조입니다.

### paint 완료 시점 기록

`TimestampLabel`은 `QLabel`을 상속해 `paintEvent()`가 끝난 뒤 `painted()` signal을 emit합니다. `MainWindow`는 이 signal을 받아 `t_frame_ms`를 기록하고 CSV에 E2E latency를 저장합니다.

### 시뮬레이션 입력

`CLUSTER_SIMULATE=1`을 설정하면 실제 시리얼 포트를 열지 않고 내부 타이머가 RPM 값을 생성합니다. 이 기능은 노트북에서 GUI, CSV 로깅, 분석 스크립트가 정상 동작하는지 확인할 때 사용합니다.

## 문제 해결

### `qmake: command not found`

Qt 개발 도구가 설치되지 않은 상태입니다.

```bash
sudo apt install -y qt5-qmake qtbase5-dev qtbase5-dev-tools
```

### `libQt5SerialPort.so.5: cannot open shared object file`

Qt SerialPort 런타임 라이브러리가 없습니다.

```bash
sudo apt install -y libqt5serialport5 libqt5serialport5-dev
```

### `Port Err`가 화면에 표시됨

시리얼 포트를 찾지 못한 상태입니다.

확인 명령:

```bash
ls /dev/ttyACM*
ls /dev/ttyUSB*
```

실행 예:

```bash
CLUSTER_SERIAL_PORT=/dev/ttyUSB0 ./digital_cluster
```

### 시리얼 포트 권한 오류

현재 사용자가 `dialout` 그룹에 없을 수 있습니다.

```bash
sudo usermod -aG dialout "$USER"
```

이후 로그아웃/로그인하거나 재부팅합니다.

### Docker GUI 창이 뜨지 않음

X11 권한 또는 DISPLAY 전달 문제가 원인일 수 있습니다.

```bash
echo "$DISPLAY"
xhost +local:docker
```

Wayland 세션에서도 XWayland가 동작하면 실행될 수 있지만, 환경에 따라 추가 설정이 필요할 수 있습니다.

### Docker에서 OpenGL 관련 경고가 표시됨

다음과 같은 경고가 뜰 수 있습니다.

```text
libGL error: failed to load driver
```

단순 Qt Widgets GUI 실행에는 치명적이지 않을 수 있습니다. 앱 창이 뜨고 CSV가 생성되면 로직은 동작 중입니다.

## 재현성 관련 주의

포스터에 제시된 평균 지연시간과 지터 값은 특정 하드웨어, OS, Docker 런타임, 디스플레이 환경, 센서 입력 주기에서 측정된 결과입니다. 다른 노트북이나 보드에서 실행하면 수치는 달라질 수 있습니다.

이 저장소는 특정 수치를 하드코딩하지 않고, 동일한 방식으로 데이터를 수집하고 분석할 수 있도록 구성되어 있습니다.

## 권장 커밋 제외 파일

다음 파일들은 빌드 또는 실행 중 생성되는 산출물이므로 저장소에 올리지 않는 것을 권장합니다.

- `*.o`
- `Makefile`
- `moc_*.cpp`
- `moc_*.o`
- `qrc_*.cpp`
- `qrc_*.o`
- `ui_*.h`
- `.qmake.stash`
- `*.pro.user`
- `digital_cluster`
- `latency_metrics_*.csv`
- `analysis_output/`

`.dockerignore`에는 Docker 빌드 컨텍스트에서 불필요한 산출물이 제외되도록 설정되어 있습니다.

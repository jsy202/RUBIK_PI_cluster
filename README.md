<div align="center">

<img src="docs/images/banner.png" alt="루빅파이 3에서 QT 기반 디지털 클러스터 시스템의 평가" width="100%">

<h3>RUBIK Pi 3 기반 Qt 디지털 클러스터<br>RPM 수신부터 화면 렌더링까지의 지연을 프레임 단위로 측정·기록</h3>

[![tests](https://github.com/jsy202/RUBIK_PI_cluster/actions/workflows/test.yml/badge.svg)](https://github.com/jsy202/RUBIK_PI_cluster/actions/workflows/test.yml) ![board](https://img.shields.io/badge/RUBIK%20Pi%203-Qualcomm-3253DC) ![qt](https://img.shields.io/badge/Qt-5-41CD52?logo=qt&logoColor=white) ![cpp](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white) ![uart](https://img.shields.io/badge/UART-9600%20baud-1f6feb) ![docker](https://img.shields.io/badge/Docker-ready-2496ED?logo=docker&logoColor=white) [![paper](https://img.shields.io/badge/KSAE%202025%20Fall-paper-B31B1B)](https://www.dbpia.co.kr/journal/articleDetail?nodeId=NODE12539676)

[**논문**](#-논문) · [**측정 결과**](#-측정-결과) · [**동작 원리**](#%EF%B8%8F-동작-원리) · [**검증 및 문제해결**](#-검증-및-문제해결-오래-켜-두면-멈칫하는-계기판) · [**바로 실행**](#-바로-실행) · [**인용**](#-인용)

<img src="docs/images/cluster-demo.gif" alt="시뮬레이션 RPM 입력으로 동작하는 디지털 클러스터 화면" width="85%">

<sub>시뮬레이션 입력(20 ms) 실행 화면 · 왼쪽 속도, 오른쪽 RPM · 30 Hz 갱신 · 노트북 가상 디스플레이 캡처</sub>

</div>

<br>

## ✨ 핵심 기능

<table>
<tr>
<td width="33%" valign="top">

### 🚗 RPM 계기판
Arduino에서 UART(9600 baud)로 받은 RPM과 환산 속도를 Qt 5 화면에 표시. 센서·Arduino 없이 시뮬레이션 입력으로도 실행 가능.

</td>
<td width="33%" valign="top">

### ⏱️ 표시 지연 측정
샘플 수신 시점부터 라벨 `paintEvent` 완료 시점까지 측정. `setText()` 호출 시각이 아닌 실제 렌더링 완료 시각 기준.

</td>
<td width="33%" valign="top">

### 📈 CSV 기록과 분석
프레임마다 CSV 한 줄 기록. Python·MATLAB 스크립트로 평균, 지터, p95/p99, 최대 지연, 분포 그래프 산출.

</td>
</tr>
</table>

> 계기판 숫자가 늦게 바뀌면 운전자는 이미 지난 속도를 보게 됨. 평균 지연뿐 아니라 가장 늦은 프레임도 화면 갱신 한 주기(30 Hz 기준 33.3 ms) 안에 들어오는지가 기준.

<br>

## 📄 논문

<table>
<tr>
<td>

**루빅파이 3에서 QT 기반 디지털 클러스터 시스템의 성능 평가**<br>
*Performance Evaluation of QT-based Digital Cluster System on RUBIK Pi 3*

정승욱, 정진우, 이유성, 김재현, 박주환, 김종찬 · 국민대학교<br>
<sub>SeungYook Jung, JinWoo Jung, YuSeong Lee, JaeHyun Kim, JuHwan Park, Jong-Chan Kim</sub><br>
2025 한국자동차공학회 추계학술대회 및 전시회, p. 1745, 2025년 11월

[![DBpia](https://img.shields.io/badge/DBpia-논문%20보기-005BAC)](https://www.dbpia.co.kr/journal/articleDetail?nodeId=NODE12539676)
[![code](https://img.shields.io/badge/측정%20코드-research--baseline-555)](https://github.com/jsy202/RUBIK_PI_cluster/tree/research-baseline)

</td>
</tr>
</table>

Qualcomm 칩 기반 RUBIK Pi 3 보드에 Qt 5 디지털 클러스터를 이식하고, 센서 입력이 화면에 표시되기까지의 지연 측정. 측정 당시 코드: tag [`research-baseline`](https://github.com/jsy202/RUBIK_PI_cluster/tree/research-baseline) (`4d4e3f8`)

<br>

## 📊 측정 결과

<p align="center">
<img src="docs/images/rubik-latency-trend.png" alt="RUBIK Pi 3에서 측정한 E2E 지연 추이: 약 4,100개 샘플이 대부분 3~20 ms에 분포, 평균 약 10 ms" width="95%">
</p>

<sub>RUBIK Pi 3 실측 E2E 지연 (MATLAB) · x: 샘플 번호, y: 지연(ms) · 파랑 측정값 / 점선 평균 / 주황 이동평균</sub>

| 항목 | 값 | 기준 | 판정 |
|---|:---:|:---:|:---:|
| 측정 횟수 | 3,000회 이상 | | |
| 평균 지연 | **10.38 ms** | 33.3 ms 이내 | ✅ |
| 최대 지연 | **21 ms** | 33.3 ms 이내 | ✅ |
| 지터 (표준편차) | **4.73 ms** | | |
| 목표 갱신 주기 | 30 Hz | 한 주기 ≈ 33.3 ms | |

가장 늦은 프레임도 30 Hz 한 주기 안에 렌더링 완료.

<br>

## ⚙️ 동작 원리

<p align="center">
<img src="docs/images/pipeline.svg" alt="센서 → Arduino → UART → readSerialData(t_in) → pending → 33 ms 타이머 → TimestampLabel paintEvent(t_frame) → CSV" width="100%">
</p>

- **지연 정의:** `T_E2E = t_frame − t_in`. 앱의 샘플 수신 시점부터 RPM 라벨 렌더링 완료 시점까지.
- **30 Hz 제한:** 입력 속도와 관계없이 33 ms마다 가장 최근 값 하나만 화면에 반영. 그 사이 값은 덮어씀.
- **paint 시각:** `QLabel::paintEvent()` 직후 `TimestampLabel`이 보내는 signal 시점에 `t_frame` 기록.

<details>
<summary><b>📐 측정 범위 자세히 보기</b></summary>

| 포함 | 미포함 |
|---|---|
| 앱이 샘플을 받은 이후의 처리 | 센서 측정 |
| 30 Hz 쓰로틀 대기 | UART 전송 시간 |
| `paintEvent` 완료까지 | compositor / vsync |
| | 실제 패널에 빛이 나오는 시점 |

코드 기준 정의: [measurement_boundary.md](validation/measurement_boundary.md)

</details>

<br>

## 🔍 검증 및 문제해결: 오래 켜 두면 멈칫하는 계기판

개발 중 계기판을 오래 켜 두면 화면이 가끔 멈칫하는 문제 발생. 가설 검증으로 원인을 찾고, 수정 후 전후 비교와 회귀시험으로 해결 확인.

수정 전 코드: [`app_seeded/`](validation/blind_diagnosis/app_seeded/) · 수정 내용: [`fix.diff`](validation/blind_diagnosis/results/fix.diff)

**증상.** 켜 둔 시간이 길수록 한 프레임씩 멈칫하는 횟수 증가. 평균 지연은 정상, 앱 재시작 시 회복.

```mermaid
flowchart LR
  S["증상<br/>오래 켜면 가끔 멈칫"] --> H1["H1 CSV 쓰기가 UI를 막음"]
  S --> H2["H2 다른 프로세스와 CPU 경합"]
  S --> H3["H3 쌓인 데이터 전체를 도는 계산"]
  H1 -->|"쓰기 시간 추세 없음"| X1["❌ 기각"]
  H2 -->|"같은 부하에서 고친 앱은 평탄"| X2["❌ 기각"]
  H3 -->|"느린 프레임 988개 = 전부 정렬 실행 프레임"| OK["✅ 원인"]
  OK --> FIX["이력 1,024개 제한<br/>코드 3줄"]
```

**원인.** 수신 샘플을 개수 제한 없이 누적하고, 화면 32회 갱신마다 전체를 복사·정렬(결과는 미사용). 정렬 시간이 누적 개수에 거의 비례해 증가(10만 개 15.7 ms, 69만 개 133 ms). 32번 중 1번만 느려져 평균에는 드러나지 않음.

<p align="center">
<img src="validation/blind_diagnosis/results/timeline.svg" alt="수정 전후 분당 최대 지연과 100 ms 이상 끊김 횟수" width="90%">
</p>

| 같은 입력 70만 샘플 (20 ms 환산 3시간 53분) | 수정 전 | 수정 후 |
|---|:---:|:---:|
| 33.3 ms 초과 | 🔴 988회 | 🟢 **0회** |
| 100 ms 이상 | 🔴 309회 | 🟢 **0회** |
| 최대 지연 | 🔴 145 ms | 🟢 **10 ms** |

<details>
<summary><b>✅ 회귀검증</b></summary>

| 확인 | 방법 | 결과 |
|---|---|---|
| 값이 바뀌지 않았나 | 로그 전 행을 입력과 비교, 두 앱의 공통 seq 2,453개 비교 | 불일치 0건 |
| 기존 기능이 깨지지 않았나 | 기존 `tst_mainwindow` 시험 | 29개 통과 |
| 같은 결함이 다시 생기면 잡히나 | 새 회귀 시험 [`tst_flushcost`](tests/tst_flushcost/tst_flushcost.cpp): 30만 샘플 뒤 64번 갱신 중 최악이 10 ms 미만인가 | 결함 앱 63.4 ms **실패** · 고친 앱 0.043 ms 통과 |

진단 보고서 [DIAGNOSIS.md](validation/blind_diagnosis/DIAGNOSIS.md) · 증상 문서 [SYMPTOM.md](validation/blind_diagnosis/SYMPTOM.md) · 결과 [regression_run.txt](validation/blind_diagnosis/results/regression_run.txt)

</details>

<details>
<summary><b>🛠️ 문제해결 2: 가끔 튀는 RPM 값 (CRC-8 적용)</b></summary>

<br>

**문제.** 2025-10-21, 계기판 RPM 값이 순간 튀었다가 돌아오는 현상 발생.

**원인 코드.** 줄마다 "정수인가"만 검사. 전송 중 숫자 하나가 바뀌어도 정상 값처럼 화면에 표시되고 로그에도 남지 않음.

**해결.** 줄마다 CRC-8 검사값 추가. 불일치 줄은 버리고 직전 값 유지, 거부 사유와 원본 바이트 기록.

**확인 방법.** 가상 시리얼로 32,400프레임(20 ms 간격, 약 10.8분) 입력 중 정상 숫자처럼 보이는 튄 값 1건 삽입, 위치를 바꿔 4회 반복.

| 튄 값 위치 | 보낸 값 → 받은 값 | 형식 검사만 | CRC-8 |
|---|---|:---:|:---:|
| 6,000번째 | 971 → 871 | 🔴 화면에 나감 · 기록 없음 | 🟢 거부 · 기록 |
| 12,500번째 | 818 → 918 | 덮어써짐 · 기록 없음 | 🟢 거부 · 기록 |
| 19,000번째 | 1345 → 0345 | 덮어써짐 · 기록 없음 | 🟢 거부 · 기록 |
| 26,000번째 | 1643 → 0643 | 🔴 화면에 나감 · 기록 없음 | 🟢 거부 · 기록 |
| **합계** | | 화면 2/4 · 기록 **0/4** | 화면 0/4 · 기록 **4/4** |

보고서 [fault_injection/README.md](validation/fault_injection/README.md) · 상황 설명 [SITUATION.md](validation/fault_injection/SITUATION.md)

</details>

<br>

## 🚀 바로 실행

보드 없이 노트북에서 화면, CSV 기록, 분석까지 확인 가능 (Ubuntu/Debian, Qt 5)

```bash
git clone https://github.com/jsy202/RUBIK_PI_cluster.git && cd RUBIK_PI_cluster
sudo apt install -y build-essential qtbase5-dev qt5-qmake libqt5serialport5-dev

qmake ctest101.pro && make -j"$(nproc)"
CLUSTER_SIMULATE=1 ./digital_cluster                                   # 시뮬레이션 입력으로 실행
python3 scripts/analyze_latency.py latency_metrics_*.csv --out-dir analysis_output
```

실행 시 `latency_metrics_YYYYMMDD_hhmmss.csv` 생성, 분석 스크립트로 지연 통계 산출.

<p align="center">
<img src="docs/images/sample-analysis.svg" alt="노트북 시뮬레이션 804프레임 예시: 평균 11.35 ms, p95 20 ms, 최대 24 ms" width="90%">
</p>

<sub>예시 출력 · 노트북 시뮬레이션 804프레임 · 입력 20 ms, 화면 33 ms 갱신이라 지연이 0~20 ms에 고르게 분포</sub>

<details>
<summary><b>🔧 실보드 · Docker · 시험</b></summary>

| 하고 싶은 일 | 명령 |
|---|---|
| RUBIK Pi + Arduino | `CLUSTER_SERIAL_PORT=/dev/ttyACM0 CLUSTER_BAUD=9600 ./digital_cluster` |
| Docker 빌드 | `docker build -t digital-cluster .` |
| Docker로 GUI 실행 | `xhost +local:docker && docker run --rm -it -e DISPLAY -e CLUSTER_SIMULATE=1 -v /tmp/.X11-unix:/tmp/.X11-unix digital-cluster` |
| Docker에 시리얼 장치 넘기기 | 위 명령에 `-e CLUSTER_SERIAL_PORT=/dev/ttyACM0 --device=/dev/ttyACM0` 추가 |
| 단위/회귀 시험 (하드웨어 불필요) | `docker build -f Dockerfile.verify -t rubik-verify . && docker run --rm -v "$PWD":/src:ro rubik-verify bash /src/scripts/run_unit_tests.sh` |
| MATLAB 분석 | `analyze_latency("latency_metrics_YYYYMMDD_hhmmss.csv")` |

Arduino 송신 형식: 줄 단위 정수 문자열(`2500\n`) · 시리얼 설정: 9600 baud, 8N1, 흐름 제어 없음

</details>

<details>
<summary><b>⚙️ 환경변수와 CSV 형식</b></summary>

| 환경변수 | 기본값 | 설명 |
|---|---|---|
| `CLUSTER_SERIAL_PORT` | 첫 감지 포트 | 시리얼 포트 경로 (재현성을 위해 명시 권장) |
| `CLUSTER_BAUD` | `9600` | baud rate |
| `CLUSTER_SIMULATE` | 꺼짐 | `1` 또는 `true`면 내부 시뮬레이션 입력 |
| `CLUSTER_ANIMATE` | 꺼짐 | `1` 또는 `true`면 표시 애니메이션 (지연 측정 시 끄기 권장) |

| CSV 컬럼 | 의미 |
|---|---|
| `seq` | 수신 샘플 번호 |
| `source` | `serial` 또는 `simulation` |
| `t_in_ms` | 앱이 샘플을 받은 시각 |
| `t_frame_ms` | 라벨 paint 완료 시각 |
| `e2e_latency_ms` | `t_frame_ms − t_in_ms` |
| `raw_rpm` / `rpm` | 받은 값 / 보정 후 표시한 값 |

</details>

<details>
<summary><b>🩹 자주 나는 문제</b></summary>

| 증상 | 해결 |
|---|---|
| `qmake: command not found` | `sudo apt install -y qt5-qmake qtbase5-dev qtbase5-dev-tools` |
| `libQt5SerialPort.so.5` 없음 | `sudo apt install -y libqt5serialport5 libqt5serialport5-dev` |
| 화면에 `Port Err` | `ls /dev/ttyACM* /dev/ttyUSB*`로 포트를 확인하고 `CLUSTER_SERIAL_PORT` 지정 |
| 시리얼 권한 오류 | `sudo usermod -aG dialout "$USER"` 후 다시 로그인 |
| Docker GUI 창이 안 뜸 | `echo $DISPLAY`, `xhost +local:docker` 확인 |
| `libGL error: failed to load driver` | Qt Widgets 앱은 대부분 그대로 동작함. 창이 뜨고 CSV가 생기면 정상 |

</details>

<br>

## 🗂️ 프로젝트 구조

```text
RUBIK_PI_cluster
├─ main.cpp / mainwindow.*   시리얼 수신 · 30 Hz 갱신 · CSV 기록
├─ timestamplabel.h          paint 완료 시각을 알려 주는 QLabel
├─ rpmparser.h               줄 단위 RPM 파서
├─ framecheck.h              CRC-8 검사 (CLUSTER_PROTECT=1)
├─ scripts/                  Python/MATLAB 분석 · 시험 실행
├─ tests/                    tst_rpmparser · tst_framecheck · tst_mainwindow · tst_flushcost
├─ validation/
│   ├─ blind_diagnosis/      검증 및 문제해결 (증상 · 진단 · 수정 · 결과)
│   └─ fault_injection/      문제해결 2 (RPM 튐 · CRC)
└─ docs/images/              README 그림
```

<br>

## 📚 문서

| 문서 | 내용 |
|---|---|
| [measurement_boundary.md](validation/measurement_boundary.md) | 지연을 어디서 어디까지 재는지 |
| [DIAGNOSIS.md](validation/blind_diagnosis/DIAGNOSIS.md) | 문제해결 진단 보고서 (가설 9개 전체) |
| [fault_injection/README.md](validation/fault_injection/README.md) | RPM 튐 문제해결 보고서 |
| [`research-baseline`](https://github.com/jsy202/RUBIK_PI_cluster/tree/research-baseline) | 논문 측정 당시 코드와 README 원문 |

<br>

## 📝 인용

이 저장소나 논문 인용 시 아래 BibTeX 사용

```bibtex
@inproceedings{jung2025rubikcluster,
  title     = {루빅파이 3에서 QT 기반 디지털 클러스터 시스템의 성능 평가},
  author    = {정승욱 and 정진우 and 이유성 and 김재현 and 박주환 and 김종찬},
  booktitle = {2025년 한국자동차공학회 추계학술대회 및 전시회},
  pages     = {1745},
  year      = {2025},
  month     = nov,
  publisher = {한국자동차공학회}
}
```


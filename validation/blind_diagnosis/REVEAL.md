# 정답 공개 (REVEAL)

결함을 심은 쪽(AI 서브에이전트)이 정답을 봉인해 두고 SHA-256만 저장소(`SEALED_ANSWER.sha256`)에 남겼다. 진단이 끝난 뒤 정답을 열었고, 해시가 일치함을 확인했다.

- SHA-256: `db96a54432a65e6c6181c164031e593b17d8eac8e4a3bfeded95dd9ea6ecd165`
- 진단 쪽(별도의 AI 서브에이전트)은 정답 파일을 읽지 않았고, 원본 소스와 비교(diff)하지 않았다는 규칙 아래 수행했다.

## 봉인한 정답 원문

# SEALED ANSWER

File: mainwindow.cpp (+ mainwindow.h members), functions MainWindow::acceptRpmSample, MainWindow::flushPendingRpm, MainWindow::refreshRpmStats (new).

Original: acceptRpmSample ended with `m_pendingRpm = finalRpm;`; flushPendingRpm had no periodic work after `m_lastRpmValue = target;`; no history member.

Planted:
- acceptRpmSample: `m_history.append({m_lastSerialTime, rawRpm, finalRpm, source});` (unbounded QVector<RpmSample>, each with a QString)
- flushPendingRpm: `if (++m_flushCount % 32 == 0) refreshRpmStats();`
- refreshRpmStats: copies the whole m_history, std::sort by (rpm, source, tIn), takes the 95th percentile into m_rpmP95 (never displayed).
- mainwindow.h: struct RpmSample, m_history, m_flushCount, m_rpmP95, refreshRpmStats().

Mechanism: every accepted sample is appended to an unbounded history; every 32nd UI flush (~1 s) the UI thread copies and sorts the entire history, O(N log N) with N growing with run time. The frame pending at that moment is painted after the stall, so its e2e latency = stall length; the stall grows with N, so over-budget frames get longer (and, with more N, are hit by more of the flushes/first paints). Mean stays normal because only 1 in 32 flushes is affected.

Fix: bound the history (ring buffer / fixed window, e.g. last few hundred samples), or maintain the percentile incrementally (histogram of RPM buckets), or compute off the UI thread / remove the unused stat. No copy+sort of an unbounded container on the UI thread.


## 진단 결과와의 대조

| 항목 | 봉인한 정답 | 진단 결과(`DIAGNOSIS.md`) | 일치 |
|---|---|---|---|
| 위치 | `acceptRpmSample`, `flushPendingRpm`, `refreshRpmStats` | 같은 세 함수 | 일치 |
| 메커니즘 | 이력이 무한히 쌓이고 32번째 갱신마다 전체를 복사해 정렬 | 32번째 플러시마다 이력 전체를 복사해 정렬 O(n log n) | 일치 |
| 결과값의 용도 | 화면에 안 쓰는 통계 | `m_rpmP95`는 대입만 있고 읽히지 않음 | 일치 |
| 평균이 정상인 이유 | 32번 중 1번만 영향 | 초과 프레임 988개 전부 정렬이 실행된 프레임 | 일치 |
| 수정 | 이력을 제한하거나 제거 | 최근 1,024개로 제한 | 정답이 제시한 방향 중 하나 |

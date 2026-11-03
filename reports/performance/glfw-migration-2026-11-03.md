# GLFW 전환 및 성능 점검

## 변경 범위

- FreeGLUT의 창 생성, 이벤트 처리, 입력 콜백, 16ms 타이머 루프를 GLFW 3.5.1로 교체했다.
- 기본 프레임 제한은 60 FPS, 기본 VSync는 꺼짐이다. `--vsync`와 `--fps-limit`으로 각각 바꿀 수 있다.
- 창 크기 변경은 framebuffer 픽셀 크기를 Renderer에 전달한다. 창 최소화 중에는 그리기를 멈추고 NPC 갱신은 20Hz로 이어간다. 포커스를 잃으면 눌린 키 상태를 지운다.
- GLFW 3.5.1과 현재 코드가 사용하던 버전과 일치하는 GLEW 2.1.0 소스를 저장소에 포함했다. 두 라이브러리는 각 Visual Studio 빌드 구성에 맞춰 빌드 및 정적 링크된다.
- 기존 FreeGLUT/GLEW용 정적 라이브러리와 실행 DLL을 제거했다. 빌드된 실행 파일은 GLFW, GLEW 또는 MSVC 런타임 DLL을 요구하지 않는다.
- 초당 프레임 제한 대기 시간을 `pacing_wait_ms`로 CSV에 추가했다. 성능 분석 도구는 동일한 세션 시간 구간(`--time-range START END`) 비교를 지원한다.

## 실행 환경 및 방법

- 기준: FreeGLUT 기반 x64 Release 실행 파일
- 변경 후: GLFW/GLEW 정적 소스 기반 x64 Release 실행 파일
- 두 실행 모두 `--seed 20261103 --no-monitor`를 사용했다. 마을과 청크 배치, 카메라 위치, HDR, 해상도(1280×800)를 맞췄고, 플레이 입력 없이 세션 시작 후 15~30초 구간을 비교했다.
- 양쪽 구간에는 각각 479개와 494개의 유효 프레임이 포함됐다. NPC 이동에 따른 화면 부하는 삼각형 인스턴스 평균 161,779 대 161,766, 에셋 제출 평균 149.97 대 149.96으로 거의 같았다.

## 측정 결과

| 지표 | FreeGLUT | GLFW | 변화 |
|---|---:|---:|---:|
| FPS | 31.94 | 32.90 | +3.0% |
| 프레임 간격 중앙값 | 29.47 ms | 28.38 ms | -3.7% |
| 프레임 간격 p95 | 50.27 ms | 50.60 ms | +0.6% |
| CPU 렌더 평균 | 28.85 ms | 28.32 ms | -1.8% |
| CPU 렌더 p95 | 43.88 ms | 44.64 ms | +1.7% |
| Draw call 평균 | 11.597 | 11.593 | -0.03% |
| 프레임 제한 대기 평균 | 기록 없음 | 0.00 ms | CPU 부하가 기본 60 FPS 제한에 먼저 도달 |

이 동일 구간에서는 FPS, 평균 CPU 렌더 시간과 Draw call 수에서 GLFW 회귀가 측정되지 않았다. p95 CPU 렌더 시간은 0.8ms 높았고 프레임 p95 차이는 0.33ms였다. 이 차이는 이번 측정의 실행 간 변동 범위에 있다.

기준 실행의 다른 시점에서는 20~48 FPS가 관찰됐다. NPC 배치와 PC의 부하가 시간에 따라 변하므로 이 보고서는 같은 시드와 같은 세션 시간 구간의 수치를 사용한다. CPU 시간은 벽시계 기준이며 GPU 실행 시간은 측정하지 않았다. 이동·줌·HDR 전환을 반복하는 스트레스 측정은 포함하지 않았다.

## 빌드 및 실행 확인

- Visual Studio 2022 / v143 구성에서 `Debug|x64`, `Release|x64`, `Debug|x86`, `Release|x86` 빌드가 성공했다. 정리 후 x64 Release도 다시 빌드하고 `--help`와 5초 자동 측정 실행을 확인했다.
- GLFW/GLEW 및 MSVC CRT는 정적 링크된다. 실행 파일의 동적 의존성은 Windows 시스템의 OpenGL, WinHTTP, Kernel, GDI, User, Shell 라이브러리뿐이다.
- 빌드 로그에는 변경 범위 밖의 기존 정수→실수 변환 경고 두 건(`WorldSociety.cpp:175`, `WorldSettlements.cpp:452`)이 남아 있다.
- 다른 PC에서는 Visual Studio 2022 C++ 데스크톱 구성 요소와 Windows SDK로 `SimpleGame.sln`을 빌드하면 된다. 빌드 때 별도 GLFW 설치나 인터넷 연결은 필요하지 않으며, 실행 PC에는 OpenGL 3.3 드라이버가 필요하다.

## 재현

```text
SimpleGame.exe --no-monitor --seed 20261103 --benchmark-seconds 45
python tools/analyze_performance.py <FreeGLUT-Diagnostics> <GLFW-Diagnostics> --warmup 0 --time-range 15 30
```

# Rendering debug overlay

배칭·파일 캐시·지속 CSV 분석 상세: RENDER_BATCHING_REPORT.md.
F11 배칭 비교, F12 콘솔 프레임 출력 전환. 매 프레임 CSV는 실행 파일 옆 Logs에 계속 기록한다.

- 기본 숨김, F10으로 표시/숨김. SceneGraph의 DebugStatsActor로 메뉴 위에도 표시한다.
- FPS와 frame ms: 실제 Display 시작 간격의 0.5초 구간 평균. 고정 60 Hz 게임 업데이트와 별개다.
- CPU draw+swap: 장면 그리기와 버퍼 교환에 걸린 CPU 측 시간의 평균. VSync 대기가 포함될 수 있으며 GPU 실행 시간이 아니다.
- Draw calls: 실제 glDrawArrays / glDrawArraysInstanced 호출 횟수. World + Post + UI 합계다.
- Instances: 월드/UI에 제출한 mesh instance 수. Actor 수와 다르며 글자/이미지/패널도 포함한다.
- Triangles: 후처리 fullscreen triangle까지 포함한 제출 삼각형 수. 화면에서 보이는 삼각형만 세는 값이 아니다.
- Instance upload: 그 프레임의 동적 instance VBO 업로드 합계. 전체 GPU 메모리나 텍스처 업로드량이 아니다.

시간은 구간 평균, 나머지는 구간 마지막 완료 프레임의 스냅샷이다. 표시는 0.5초마다 갱신한다.
패널 자체의 draw call도 포함되므로 F10을 끄면 UI 부하가 줄어든다. GPU 강제 동기화는 추가하지 않는다.

## 콘솔 로그

일반 게임 실행 시 기존 콘솔/IDE 가상 콘솔에서 분리하고 전용 콘솔을 새로 생성한다.
stdout/stderr를 CONOUT$에 연결하므로 일반 실행의 IDE 출력 캡처/파일 리다이렉션 대신 전용 콘솔로 출력한다.
자체 테스트 실행은 기존 stdout 리다이렉션을 유지한다.
재빌드 후 IDE 실행 및 exe 직접 실행에서 `Console ready`와 프레임 로그가 보이는지 확인한다.
`--console-self-test`는 게임/GL 초기화 없이 콘솔을 열고 확인 대화상자를 유지한다.
이 옵션으로 IDE 실행과 직접 실행 각각의 창 표시를 확인할 수 있다. 생성 실패 시 Win32 오류 코드를 표시한다.

매 완료 프레임마다 `[Render] frame=번호 draw_calls=합계 world=월드 post=후처리 ui=UI fps=FPS`를 출력한다.
draw_calls는 해당 프레임의 실제 glDrawArrays/glDrawArraysInstanced 호출 합계다.
콘솔 fps는 직전 Display 시작과 현재 시작 사이 간격의 역수이며, 첫 프레임은 N/A다.
패널의 0.5초 평균 FPS와 달리 프레임별 순간값이다. F10으로 패널을 숨겨도 콘솔 로그는 계속 출력한다.
시작 안내와 매 프레임 로그는 WriteConsoleW로 직접 출력한다. std::wcout의 문자 변환 실패나 버퍼 상태에 의존하지 않는다.
콘솔 출력 비용도 다음 프레임 간격에 포함되므로 성능에 영향을 줄 수 있다.
`--console-self-test`는 wcout를 강제로 실패 상태로 만든 뒤 한글과 PASS 안내가 직접 출력되는지도 검사한다.
확인: 연속 프레임 번호, draw_calls = world + post + ui, F1 OFF 시 post=0을 확인한다.

## 수동 확인

1. 실행 후 오른쪽 아래에 FPS, ms, draw calls와 World/Post/UI가 나타나는지 확인한다.
2. F1 전체 후처리 OFF: Post 0. ON + Bloom/edge blur 모두 ON: Post 11.
3. 후처리 ON 상태에서 F2 Bloom OFF: 7 calls 감소. F4 edge blur OFF: 3 calls 감소.
4. 비넷 F3는 composite pass 내부 효과이므로 draw call 수를 늘리지 않는다.
5. F10 표시/숨김, ESC 일시정지 상태에서도 갱신되는지 확인한다.
6. --mesh-self-test는 배칭, 프레임 초기화, HDR OFF의 World/UI 분리와 후처리 횟수를 검사한다.

빌드 및 실행 검증은 사용자에게 맡긴다.

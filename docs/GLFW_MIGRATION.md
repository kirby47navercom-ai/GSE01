# FreeGLUT → GLFW 전환

작성일: 2026-11-03. 단계: 기존 프로토타입의 플랫폼 의존성 전환.
목표는 같은 게임·렌더러·저장 데이터·입력 감각을 유지하면서 창/입력/이벤트 루프만 GLFW로 교체하는 것이다.
아직 빌드·게임 실행·GPU/FPS 측정은 하지 않았다. 소스 정적 검사만으로 성능 무저하를 보증하지 않는다.
정적 확인 결과: GLFW 계약 검사 PASS, 프로젝트/필터 XML 파싱 PASS, 변경 공백 검사 PASS. 원본 ZIP SHA-256 및159개 upstream 파일의 바이트 일치 확인. 입력/옵션 C++ 테스트는 작성했지만 실행하지 않았다.

## 바뀐 범위와 보존 계약

- OpenGL 3.3 core, 더블 버퍼, 1280×720 시작 크기, 깊이24·스텐실0·추가 MSAA0. GLEW 초기화는 GLFW 컨텍스트를 current로 만든 다음 수행한다.
- 기존 Renderer·WorldRenderer·셰이더·배칭·스키닝·메시/텍스처 캐시·저장 형식·게임 규칙은 수정하지 않는다.
- FreeGLUT의 타이머 콜백을 명시적인 GLFW 이벤트 루프로 바꾼다. 시뮬레이션은 기존과 동일한 1/60초 누산기, 한 번에 받아들이는 경과 시간 최대0.1초다.
- 기존 8ms 타이머 간격을 유지한다. Tick 직후 다음 기한을 정하고 Draw/Swap/로그가 이 대기 예산을 소비한다. 느린 프레임 뒤에 무조건 8ms를 추가하지 않는다. 긴 정지 뒤 렌더링을 여러 번 몰아 수행하지 않는다.
- 대기는 `glfwWaitEventsTimeout`으로 하며 입력 이벤트가 대기를 깨운다. Windows GLFW 구현이 초→밀리초를 내림하므로 1ms 미만의 양수 대기는 1ms로 보정한다. 0ms 폴링 반복을 피한다.
- GLFW는 Windows 타이머 주기를 높이지 않으므로 이 앱에서만 `timeBeginPeriod(1)` 요청, 종료 시 `timeEndPeriod(1)`로 대응한다. 실패는 로그/메타데이터에 남기며 게임 시작을 막지 않는다. 실제 간격은 OS 스케줄러와 부하에 영향받으며 정확한125FPS 보장은 아니다. Windows11은 최소화/가려진 앱에 높은 타이머 해상도를 보장하지 않는다.
- 기본 swap interval은0이다. 의도치 않은 VSync60/30FPS 상한을 추가하지 않기 위해 명시한다. `--swap-interval 1`로 VSync를 선택할 수 있다. 이전 FreeGLUT 앱은 swap interval을 명시하지 않았으므로 전환 전 측정 때 드라이버 설정/실제 상한을 반드시 확인한다. 0에서 티어링이 생길 수 있고 드라이버 강제 동기화는 별개다.
- 최소화/0픽셀 프레임버퍼에서는 Draw/Swap과 0크기 타깃 생성을 생략한다. 시뮬레이션·NPC·모니터 JSON 발행은 계속 갱신한다. Alt-Tab/콘솔 포커스에서도 시간은 멈추지 않고 플레이어 입력만 비운다.
- framebuffer size 콜백과 시작 시 `glfwGetFramebufferSize`로 실제 픽셀 크기를 전달한다. 논리 window size와 혼동하지 않는다. 같은 크기의 연속 콜백은 재할당 경로에 들어가지 않는다. DPI 인식은 GLFW에 맡기고 옛 `SetProcessDPIAware` 호출은 제거했다.
- 종료 버튼/Alt-F4는 GLFW close flag로 루프를 빠져나온 뒤 Scene → Renderer/GPU 자원 → Window → GLFW → 로그 순서로 정리한다. 초기화 실패/렌더 자체 검사 종료도 같은 경로다.

## 입력

`WindowInput.h`가 GLFW 키 식별자를 게임의 기존 ASCII 입력으로 연결한다. 텍스트 입력/IME가 아닌 게임 조작이다.

- WASD·Q·SPACE·상호작용/메뉴 키와 숫자, Enter/Tab/Esc, 대괄호 및 F1~F12 유지. 키패드 숫자/Enter도 같은 입력으로 연결한다.
- `GLFW_REPEAT`는 무시한다. 한 번 눌러 전환하는 F키·세이브·메뉴가 길게 누르기로 연속 토글되지 않는다.
- Shift/Caps Lock 및 한/영 전환에 관계없이 동일 키로 눌림/해제를 매핑한다. Ctrl/Alt/Super 조합의 신규 press는 게임으로 전달하지 않지만 release는 항상 처리한다.
- 포커스 상실/최소화 즉시 `ClearInput`, 비활성 Tick에서도 `ClearInput`. 키가 눌린 상태로 남는 문제를 막는다.
- 기존 `[`/`]`는 실행 진입점의 노출 조절이 먼저 소비하는 동작을 그대로 유지한다. 주민 수첩 페이지 키 충돌 해결은 이번 창 프레임워크 전환에 포함하지 않는다.

## 다른 PC / 오프라인 빌드

GLFW 3.5.1 전체 소스·헤더·CMake 지원 파일·라이선스를 `SimpleGame/Dependencies/GLFW/glfw-3.5.1/`에 포함한다. `GLFW.vcxproj`가 Win32 정적 라이브러리를 빌드한다. DLL/CRT/아키텍처가 다른 미리 빌드된 GLFW 파일을 수동으로 골라 넣지 않는다.
정확한 출처·ZIP SHA-256·상위 커밋은 해당 폴더 README에 기록한다.

필요 환경: Windows, Visual Studio 2022의 C++ Desktop 개발(v143) 및 Windows SDK10.0, OpenGL3.3 지원 GPU/드라이버. 기존 WIC/Windows API/GLEW 의존은 남는다. Linux/macOS 게임 빌드 지원을 새로 구현한 것은 아니다.
VS 도구 설치/활성화 후 개발자 PowerShell에서 저장소 루트를 기준으로:

```powershell
MSBuild.exe .\SimpleGame.sln /m /p:Configuration=Release /p:Platform=x64
MSBuild.exe .\SimpleGame.sln /m /p:Configuration=Debug /p:Platform=x64
MSBuild.exe .\SimpleGame.sln /m /p:Configuration=Release /p:Platform=x86
MSBuild.exe .\SimpleGame.sln /m /p:Configuration=Debug /p:Platform=x86
# 솔루션을 거치지 않을 때 프로젝트 플랫폼은 x86이 아닌 Win32다.
MSBuild.exe .\SimpleGame\SimpleGame.vcxproj /m /p:Configuration=Release /p:Platform=Win32
```

게임 출력은 기존 `bin/<Platform>/<Configuration>/`이고 GLFW 생성물은 의존 폴더 안 `build/<Platform>/<Configuration>/`이다. 모두 Git에서 제외한다.
네트워크 없이 새 clone에서 빌드할 수 있도록 소스가 포함되며 submodule 초기화, CMake 또는 패키지 매니저 설치가 필요 없다. 실제 새 PC 빌드 검증은 미실시다.
GLEW의 기존 아키텍처별 lib 경로도 `$(ProjectDir)` 기준으로 정리했다. 배포는 기존 GLEW DLL만 복사하고 GLFW 라이선스를 추가 복사한다. 예전 출력 디렉터리에 남아 있는 freeglut.dll을 자동으로 삭제하지 않으며 이제 실행 의존성이 아니므로 새 배포에는 필요 없다.

## 사용자 확인 목록

정적 계약 검사(컴파일/창 생성 없음):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-GLFWContract.ps1
```

입력/실행 옵션 단위 검사(개발자 PowerShell, 임시 출력 폴더에 빌드):

```powershell
New-Item -ItemType Directory -Force .\bin\checks | Out-Null
cl.exe /nologo /EHsc /std:c++17 /utf-8 /UNDEBUG /I .\SimpleGame\Dependencies\GLFW\glfw-3.5.1\include .\scripts\WindowInputTests.cpp /Fo.\bin\checks\WindowInputTests.obj /Fe.\bin\checks\WindowInputTests.exe
& .\bin\checks\WindowInputTests.exe
```

입력 검사는 문자/특수키 매핑·반복/수정키 필터, 0시드·uint32최대·오버플로·음수·불완전 옵션·잘못된 VSync 값을 포함한다. assert가 제거되는 NDEBUG 빌드로 실행하지 않는다.
기존 `--asset-self-test`, `--dream-self-test`, `--scene-self-test`, `--self-test`는 계속 GLFW 초기화 전에 동작한다. `--bloom-self-test`/`--mesh-self-test`는 정상 GL 컨텍스트에서 수행하고 정리한다. 이전에 기록된 3×3 맵 연결성 FAIL을 이번 전환의 성공으로 덮어쓰지 않는다.

실제 창에서는 다음을 확인한다: 시작/종료, WASD+Q+SPACE 유지/해제, 길게 누른 F1/F5/F9/F11/F12의 단발 동작, Shift/Caps Lock·한/영 전환·Alt-Tab·최소화 중 키 고착 없음, 최소화60초 후 NPC 시간/모니터 진행, 창 크기·최대화·서로 다른 DPI 모니터 이동, 저장/로드, 고해상도 렌더 타깃 및 그림자.

## 성능 전후 비교 절차

1. 기준 커밋은 `66d0f49`(FreeGLUT). 별도 체크아웃/별도 출력에서 기준 Release를 빌드하고 동일 PC·드라이버·전원·해상도·GPU 설정으로 측정한다. 현재 작업 폴더나 저장 파일을 reset/덮어쓰지 않는다.
2. 같은 시드/씬/플레이어 위치/시뮬레이션 시점/패널/후처리/디버그/배칭 조건을 맞춘다. 기준 CSV의 seed로 새 실행을 `SimpleGame.exe --seed <기준시드> --swap-interval 0`처럼 시작할 수 있다. 진행된 세션은 별도 복사한 동일 저장 스냅샷에서 비교한다.
3. 두 빌드 모두 같은 상태의 콘솔 로그를 사용한다. 권장: F12로 프레임 콘솔을 끄고 CSV는 유지. F10/F11 등도 맞춘다. 시작 후120프레임 이상 워밍업, 정지/이동/350명 마을 장면 각각60초 이상을3회 측정한다. 창 최소화/포커스 전환 표본은 전경 FPS 비교에서 제외한다.
4. `scripts/Summarize-RenderProfile.ps1 -Path <기준CSV>,<GLFW_CSV> -SkipFrames 120`으로 EffectiveFPS, Median/P95/P99, DrawCalls, MeshCreates, TextMisses를 비교한다. GPU/드라이버와 새 swap_interval/timer_period_1ms는 CSV 옆 TXT 메타데이터에 기록된다. frame_ms는 전체 프레임 간격이며 cpu_draw_swap_ms는 Draw+Swap 대기를 포함한다. GPU 실행 시간이라는 뜻은 아니다.
5. 배칭·드로콜·메시 생성 수가 같은 상태에서 비교한다. 8ms 상한 부근은 FPS만 같아도 성능 여유를 증명하지 못하므로 draw+swap 시간과 CPU 사용률도 확인한다. 지속적인 FPS 하락이나 P95/P99 증가가 반복되면 완료로 판단하지 않는다. 5% 이상의 평균/P95 악화는 우선 조사 기준이며, 그 미만도 반복성/측정 노이즈를 확인해야 한다. 실제 무저하 판정은 측정 후 한다.
6. 소스 단계에서 새 per-frame 자산 탐색/로딩/인스턴스 복사/스레드/강제 glFinish/후처리 증설은 없다. 입력 처리와 창 루프만 바꿨지만, OS 대기·DPI·드라이버 동기화 차이는 실행 확인이 필요하다.

## 되돌리기

이번 변경 커밋을 `git revert <전환커밋>`하면 FreeGLUT 소스/링크/배포로 복원된다. 강제 reset은 필요 없다. 세이브 형식과 콘텐츠 데이터는 바꾸지 않아 역변환이 없다. 옛 라이브러리 파일도 지우지 않았다. 이전 빌드와 비교할 때는 같은 출력 디렉터리의 실행 파일/GLFW 중간물을 섞지 않는다.

## 공식 참고

- GLFW 버전/소스: https://github.com/glfw/glfw/releases/tag/3.5.1
- 이벤트 처리/키 반복: https://www.glfw.org/docs/latest/input_guide.html
- 프레임버퍼/VSync: https://www.glfw.org/docs/latest/window_guide.html
- 수동 소스 빌드: https://www.glfw.org/docs/latest/compile_guide.html
- Windows 타이머 수명·제약: https://learn.microsoft.com/en-us/windows/win32/api/timeapi/nf-timeapi-timebeginperiod

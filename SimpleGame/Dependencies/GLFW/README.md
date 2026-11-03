# GLFW 3.5.1 — 저장소 내 소스 의존성

## 출처와 무결성

- 공식 저장소: https://github.com/glfw/glfw
- 릴리스: https://github.com/glfw/glfw/releases/tag/3.5.1
- 원본 ZIP: https://github.com/glfw/glfw/archive/refs/tags/3.5.1.zip
- 태그가 가리키는 커밋: `d9d6f0f1f967807ffade6598ea9a631ebaf37a56`
- 원본 ZIP SHA-256: `e9a80355e8a0c59b15ae8576c2c3aeae792c2b1082ec426dc93bde70d5017fda`
- `glfw-3.5.1/`: ZIP의 전체 소스 159파일을 수정 없이 포함한다. GLFW 헤더·Win32 및 다른 플랫폼 구현·CMake·기존 테스트·예제와 그 지원 파일을 보존한다. 게임에서는 Win32 구현만 빌드한다.
- 원문 라이선스: `glfw-3.5.1/LICENSE.md` (zlib/libpng). 게임 빌드 시 출력 폴더 `Licenses/GLFW-LICENSE.md`로 복사한다. 개별 upstream 파일에 있는 저작권 고지도 유지한다.

## 프로젝트 연결

`GLFW.vcxproj`는 이 프로젝트에서 추가한 MSBuild 정적 라이브러리 어댑터다. upstream 소스를 수정하지 않는다.
`SimpleGame.vcxproj`의 ProjectReference와 `SimpleGame.sln`에 연결되어 있으므로 솔루션 또는 게임 프로젝트를 빌드하면 먼저 GLFW가 빌드되고 자동으로 링크된다.

- Windows / Visual Studio 2022 C++ Desktop 도구(v143) / Windows SDK 10.0 필요. 원래 게임이 Windows API·WIC·GLEW를 사용하므로 이번 변경은 게임 전체의 Linux/macOS 포팅이 아니다.
- x64와 Win32(x86), Debug와 Release 지원 설정. 실제 빌드 검증은 사용자 담당이다.
- GLFW CRT는 게임 기본값과 같이 Debug `/MDd`, Release `/MD`다. 최적화는 두 설정 모두 `/O2`로, 기존 Release 바이너리 의존성 대비 GLFW Debug 자체의 불필요한 비용을 줄인다.
- 모든 경로는 프로젝트 기준이며 사용자 PC 절대 경로·시스템 설치 GLFW·vcpkg·NuGet·Git submodule·CMake 설치·빌드 중 다운로드가 필요하지 않다.
- 출력: `build/<Platform>/<Configuration>/glfw3.lib`, 중간 파일: 같은 경로 `obj/`. 이 생성물은 Git에서 제외한다. 다른 PC는 자신의 아키텍처와 CRT로 동일 소스를 빌드한다.
- `glfw3.dll`은 사용하지 않는다. 헤더만 복사하거나 다른 아키텍처의 미리 빌드된 `.lib`를 선택할 필요가 없다. 관련 구현·헤더·지원 소스·라이선스는 모두 커밋 대상이다.
- 기존 GLEW 헤더·lib·DLL은 기존 저장소 파일을 그대로 사용한다. FreeGLUT의 옛 파일도 복구/참조용으로 남기지만 이제 링크·배포하지 않는다.

수동 MSBuild 목록은 upstream `src/CMakeLists.txt`의 common + null + Win32(time/thread/module 포함) 구성과 맞춘 21개 C 파일이다. 버전 변경 시 소스 목록도 다시 대조해야 한다.
`GLFW_INCLUDE_NONE`은 게임 헤더에만 적용한다. GLFW 자체 빌드에 정의하면 upstream에서 오류를 내므로 공유 전처리 옵션에 넣지 않는다.

자세한 변경 계약·빌드/성능 확인·복구 절차: 저장소 `docs/GLFW_MIGRATION.md`.

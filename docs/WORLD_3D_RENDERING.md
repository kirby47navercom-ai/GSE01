# 3D 월드 렌더링 전환

## 범위

기존 C++17/OpenGL 3.3 게임과 Actor/SceneGraph를 유지한다. 월드 좌표 `(x,y)`는 3D의 `(x,높이,z=y)`로 표시한다. 이동·사거리·충돌·NPC 사회·마을·저장·모니터링 규칙은 변경하지 않는다. 메뉴, 대화 초상화, HUD는 2D 화면 공간에 남는다.

## 구현

- `WorldRenderer.cpp/h`: 실제 삼각형 메쉬, 원근 카메라, 깊이 테스트, 인스턴싱, 그림자 패스.
- `World3DMath.h`: 행렬, 투영, 카메라-플레이어 시야선과 건물의 교차 판정.
- `World3DGeometry.h`: 재사용하는 박스·원통·구·테이퍼 메쉬. 시작 시에만 생성하거나 디스크에서 읽는다.
- `WorldActors.cpp`: 건물, 포장, 정원, 분수, 제단, 상자, 플레이어, 주민, 적, 보스, 드랍, 발사체를 메쉬 인스턴스로 제출한다. 월드 PNG 빌보드는 사용하지 않는다.
- `SceneDrawing.cpp`: 이름판·체력바에 월드와 동일한 카메라 투영을 적용한다. 기존 충돌 방지 이름판 배치를 유지한다.
- `WorldLit.vs/fs`, `WorldShadow.vs/fs`: 방향광, 표면 법선, 반사광, 3x3 PCF 그림자, 거리 안개. 기존 HDR/Bloom 뒤에 HUD를 그린다.

건물 본체의 가로·깊이는 충돌 영역의 `shape.w/d`와 같고, 장식은 1단위 이하의 미세 돌출만 허용한다. 캐릭터 높이는 기존 비율 기준을 유지한다. 시야선을 막는 건물은 반투명해져 플레이어를 볼 수 있도록 한다. 카메라는 현재 플레이어 추적 좌표를 중심으로 고정 각도에서 월드를 내려다본다. 자유 카메라·점프·입체 물리는 이번 범위가 아니다.

## 캐싱·성능 분석

실행 파일 옆 `Cache/world-primitives-v1.mesh`에 정점/법선 데이터를 저장한다. 버전, 정점 개수, 범위, 유한성, 법선 길이, 파일 끝을 확인한 후 읽고, 잘못된 캐시는 재생성한다. 임시 파일 작성 후 교체하며 저장 실패 시 메모리 메쉬로 실행한다. 기존 PNG 파일과 저장 데이터는 삭제하지 않는다. 메뉴용 인물 초상화만 시작에 로딩한다.

프레임마다 새로운 메쉬/VBO는 만들지 않는다. 모델 행렬·색상만 스트리밍한다. 메쉬와 불투명/반투명 상태별로 최대 4096개씩 `glDrawArraysInstanced`로 그린다. F11의 배칭 비교는 3D에도 적용된다. 실제 FPS/전체 drawcall 절감량은 실행하지 않았으므로 미측정이다.

그림자는 추가 드로우콜이다. 기존 `world`와 전체 `draw_calls`에 포함하고, 부분 집계 `shadow`를 콘솔·CSV·JSON에 추가했다. `shadow`를 전체에 다시 더하지 않는다. 삼각형·인스턴스·업로드 바이트는 그림자와 본 장면의 실제 제출 작업을 모두 집계한다. CSV는 끝에 `shadow` 열을 추가했고 세션 메타데이터는 `schema=2`, `implementation=world3d-instanced-v1`이다. 기존 요약 스크립트의 카운터 합계 계약을 유지한다.

## 확인과 제한

- x64 Debug 빌드와 그래픽 창 없는 메쉬/수학 테스트, UI 소스 계약, 리소스·배포 검사로 확인한다.
- 사용자의 지시대로 게임 창 실행·화면 검증·스크린샷은 하지 않는다. 따라서 실제 GPU 셰이더 컴파일, 시각 품질, 프레임 시간은 별도 확인이 필요하다.
- 캐릭터는 현재 절차적으로 조립한 입체 모델이다. 고품질 원화 기반의 조각·리깅·스킨드 애니메이션 모델이 완성된 상태는 아니다. 호요버스 수준의 최종 모델 품질을 주장하지 않는다.
- 걷기는 메쉬 파트의 단순 관절 움직임이다. 행동별 정교한 애니메이션·텍스처·PBR 재질·물리 기반 물 표면은 미포함이다.
- 반투명 오브젝트는 메쉬 버킷별로 그려 복잡한 표면 교차 시 블렌딩 순서 문제가 남을 수 있다. 이 경우 정렬된 투명 패스나 OIT로 교체한다.
- 섀도 맵은 1024 고정이며 카메라 주변을 비춘다. 멀리 있는 건물의 세부 그림자는 제한된다.

## 재현 가능한 비시각 검사

2026-10-13 검사 결과: x64 Debug 빌드 오류/경고 없이 통과, World3DTests·WorldPresentationTests·UI 계약·리소스/배포·프로파일 요약 통과, Python 모니터 테스트 5개 통과. 그래픽을 초기화하지 않는 `--dream-self-test`도 통과했다.

추가로 그래픽 없는 `--self-test`를 실행했다. SceneGraph 34개와 기본 프로토타입 20개 검사는 통과했지만, 기존 FarmingTests의 `all sampled free space connects across 3x3 chunks`에서 중단됐다. 전체 게임플레이 회귀 검사를 통과했다고 주장하지 않는다. 이번 전환은 Game::Blocked/TraceWall/Buildings를 변경하지 않았다. 경계 접촉의 Blocked(엄격 비교)/SegmentBox(포함 비교) 불일치 또는 샘플 경계 문제를 별도 조사해야 한다. 현재 원인은 확정하지 않았다.

```powershell
& 'C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/MSBuild.exe' SimpleGame/SimpleGame.vcxproj /p:Configuration=Debug /p:Platform=x64 /m /verbosity:minimal /nologo
& 'C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang++.exe' -std=c++17 scripts/World3DTests.cpp -o bin/world-3d-tests.exe
& ./bin/world-3d-tests.exe
& ./scripts/Test-UIContract.ps1
& ./scripts/Check-RenderingAssets.ps1
& ./scripts/Test-RenderProfile.ps1
```

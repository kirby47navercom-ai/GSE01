# Blender 모델·스켈레탈 애니메이션 로더

2026-10-20 / 구현 단계: 소스 연결 완료, 빌드·테스트·게임 실행 미실시

## 기준으로 읽은 자료

- `CODEX_HANDOFF.md`의 모델링 및 후속 리깅·몹·키프레임 인계
- `SimpleGame/Assets/Models/LowPolyModular/README.md`
- `SimpleGame/Assets/Models/LowPolyModular/npc-parts.json`
- `SimpleGame/Assets/Models/LowPolyModular/Rigged/README.md`
- `SimpleGame/Assets/Models/LowPolyModular/Rigged/rig-animation-manifest.json`
- GLB 내부의 노드, 스킨, 재질, 애니메이션 메타데이터

이 문서가 런타임 연결 상태를 설명한다. 원본 모델링 README의 ‘게임 적용 전’ 표기는 제작 작업 당시의 범위이며, 이번 변경에서 해당 원본 문서나 `.blend`를 덮어쓰지 않았다.

## 파일과 책임

| 파일 | 책임 |
|---|---|
| GltfAsset.h/.cpp | GLB 해석, 입력 검증, 노드 계층, 스킨, 키프레임 샘플링, 포즈 아틀라스 |
| ModelCatalog.h/.cpp | 파일 발견, NPC ID·파트·색상, 리그 명세·속도·반복 설정 |
| WorldModelAssets.cpp | GPU 메시·포즈 캐시, 공용 리그 재바인딩, 인스턴싱, 재질별 렌더링 |
| WorldRenderer.cpp | 프레임 초기화와 그림자·본 장면 연결, 기존 모델 대체 경로 |
| Renderer.cpp | 외부 호출 API와 WIC 기반 내장 PNG/JPEG 로딩 |
| ModelAssetTests.cpp | 그래픽 없이 실행 가능한 로더·수학·실제 자산 검사 |

게임 실행 중 Blender나 Python이 필요하지 않다. 편집은 `.blend`, 런타임 입력은 Blender에서 내보낸 GLB 2.0이다. 기존 `.model/.skin/.anim` 경로도 유지한다.

## 로딩 흐름

1. 실행 파일 옆 `Assets/Models/LowPolyModular/npc-parts.json`을 읽는다.
2. `Rigged/rig-animation-manifest.json`이 있으면 공용 NPC와 종별 리그·클립을 등록한다.
3. NPC 공용 GLB가 있으면 캐릭터 25개 파트는 그 파일의 명명된 노드를 참조한다. 정적 원본과 리깅용 파트 GLB를 중복으로 모두 적재하지 않는다.
4. 환경 카탈로그의 파일을 등록하고, Models 하위의 추가 GLB를 발견해 파일명(확장자 제외)을 ID로 등록한다.
5. `Source`, `previews` 폴더는 런타임 발견에서 제외한다. 명세의 경로 이탈과 중복 ID는 오류로 보고한다.
6. 파일마다 메시와 포즈를 시작 시 한 번 GPU에 올린다. 프레임 도중 파일 읽기나 CPU 본 베이크는 하지 않는다.
7. 실패한 파일은 경로와 사유를 콘솔에 출력한다. 기존 모델 대체 경로를 유지하고, 캐릭터를 완성할 수 없는 경우 반쪽 조합을 먼저 큐에 넣지 않는다.

추가 파일은 다음 게임 시작 시 발견한다. 실행 중 파일 감시·핫 리로드는 제공하지 않는다. 게임을 종료한 상태에서 Blender 출력과 명세를 함께 갱신하는 것을 권장한다.

## NPC 조립

- NPC ID 1~350을 `npc_id`로 조회한다. 배열 위치나 현재 거주 마을로 외형을 선택하지 않는다. 이사해도 같은 외형을 유지한다.
- body/hair/upper/lower/feet/accessory/weapon 인덱스는 카탈로그의 실제 노드 이름으로 변환한다.
- body/upper/lower/feet는 필수다. hair/accessory/weapon은 -1로 생략할 수 있다.
- 전신 모델 350개를 복제하지 않고 파트의 GPU 메시와 공용 스켈레톤·포즈 텍스처를 공유한다.
- 새 파트가 공용 번들에 없으면 명시된 개별 파트 파일을 시도한다. 본 이름·inverse bind·본의 전역 바인드 포즈를 공용 리그와 비교한 뒤 가중치 인덱스를 재매핑한다. 맞지 않는 리그를 임의로 붙이지 않는다.
- mat-cloth/mat-lining/mat-hair/mat-skin에 JSON의 선형 RGB 색을 적용한다. 다른 재질의 원래 색은 유지한다.
- 오르페와 전승자는 special_npcs 및 echo_template을 사용한다. 플레이어는 별도 전용 조합이 아직 없으므로 첫 NPC 조합을 기본 외형으로 사용한다.

## 단위와 축

- GLB의 +Y 위, +Z 앞, 발밑 공용 원점을 사용한다.
- 주민의 기본 키는 카탈로그의 1.8m다. 파트마다 따로 정규화하거나 중심을 옮기지 않는다.
- 게임 캐릭터 높이 / 1.8로 같은 단위 배율을 모든 파트에 적용한다.
- 이전 VRM용 180도 정면 보정을 새 GLB에는 적용하지 않는다.
- 건물은 읽어온 실제 bind bounds를 기존 폭·깊이·높이에 맞춘다. 주택 뒤쪽 열은 현관 방향에 맞춰 180도 돌린다.
- 일반 Model3D 호출의 scale은 ‘GLB 1m당 게임 단위’다. 원점을 자동으로 지우지 않는다.

## 지원하는 모델·애니메이션

- GLB 2.0, 내장 버퍼, 삼각형 인덱스와 비인덱스 메시
- POSITION, NORMAL, TEXCOORD_0
- 노드 행렬 또는 TRS와 부모 계층, 기본 scene 선택
- 재질별 primitive, Base Color, emissive 밝기, OPAQUE/MASK/BLEND 분류
- GLB에 포함된 PNG/JPEG Base Color 이미지, UV 원본 전체 보존
- JOINTS_0/WEIGHTS_0, 정규화된 최대 4본 영향, inverse bind matrices
- 스킨 여러 개의 팔레트 오프셋과 스킨 없는 노드의 정적/키프레임 변환
- translation/rotation/scale 키, LINEAR/STEP/CUBICSPLINE CPU 샘플링
- 회전 쿼터니언 정규화 및 LINEAR의 최단 경로 구면 보간
- 클립 이름·길이·반복 여부에 따른 재생. 24프레임 고정 제한 없음
- 본 이름과 계층 보존. CPU SampleNodes 결과로 손 소켓 등 이름 있는 노드의 전역 변환 조회 가능

현재 리그 인계의 12개 클립(idle/walk/run/jump/정지 좌우45·90도/walk-turn 좌우/run-turn 좌우)은 이름으로 등록한다. 향후 새 클립은 GLB와 리그 명세에 추가한다.

GPU는 명세 fps(현재30)로 시작 시 베이크한 본 행렬을 텍스처에서 보간한다. 이는 원본 곡선의 무한 정밀도 평가가 아니며, STEP 키의 경계도 베이크 간격의 영향을 받는다. CPU SampleNodes는 원본 키와 보간 방식을 직접 평가한다.

## 호출 API

기존 자동 캐릭터 표시:

```cpp
// appearanceId: 0 기본 플레이어, 양수는 NPC ID, -1 오르페, -2 전승자
renderer.Human3D(x, z, height, facingX, facingZ, phase, tint, femaleFallback,
    CharacterClip::Walk, npcId);
```

현재 CharacterMotion의 대기·걷기·공격 상태를 연결한다. 걷기는 이동 거리와 manifest의 speed를 사용해 재생 속도를 조정한다. 새 GLB에 공격 클립이 없으면 대기 클립으로 대체하며, 공격·피해 판정은 기존 게임 코드가 계속 담당한다.

주민의 임의 이름 클립 재생:

```cpp
renderer.Character3D(npcId, {x, 0, z}, 52.f, yaw, "run", elapsedSeconds);
renderer.Character3D(npcId, {x, 0, z}, 52.f, yaw, "jump", jumpSeconds);
```

일반 모델·몹·환경 표시:

```cpp
// manifest가 지정한 종 ID. travelled는 실제 누적 이동 거리이며 생략하면 seconds 사용.
renderer.Model3D("wolf", {x, 0, z}, {40, 40, 40}, yaw,
    "walk", elapsedSeconds, {1, 1, 1, 1}, travelled);

// 정적 모델은 클립이 없어도 bind pose로 표시한다.
renderer.Model3D("env-tree-00-broadleaf", {x, 0, z}, {30, 30, 30}, 0);
```

이 호출은 월드 렌더 패스에서 사용한다. 없는 자산/클립이면 false를 반환한다. 정적 자산의 기본 idle 및 빈 문자열 클립은 bind pose로 취급한다. Character3D도 빈 문자열로 bind pose를 선택할 수 있다.

`Model3D("npc", ...)`는 대안 의상 전체의 동시 표시를 막기 위해 거부한다. NPC 번들은 Human3D 또는 Character3D로 조립해 표시한다.

## 현재 연결한 범위

- 주민·플레이어·오르페·전승자의 기존 ScenePainter 경로에 조합형 캐릭터 연결
- 주택에 새 마을 주택 GLB 연결
- 기존 일반 적은 늑대, 기존 보스는 곰의 표시 모델 사용. 전투·스폰·드랍 규칙은 유지한다.
- 다른 건물·자연지물·동물도 캐시에 등록하고 Model3D에서 호출 가능
- 자연지물의 새 월드 배치, 초식 동물 행동·채집·전용 충돌체는 이번 로더 작업에서 추가하지 않음

건물 7종, 식물·나무·자원·소품 전부가 자동으로 월드에 새로 배치되는 것은 아니다. 로딩/표시 가능 상태와 실제 레벨 배치는 구분한다.

## 루트 모션과 후속 애니메이션 작업

- 현재는 본 애니메이션이 포함한 root 이동과 회전을 시각적으로 그대로 평가한다. 플레이어/AI의 월드 위치를 루트 모션으로 바꾸지 않는다.
- walk/run은 제자리 동작이므로 기존 이동 코드와 함께 사용한다. Model3D의 travelled를 전달하면 manifest 속도와 배율로 재생 시간을 계산한다.
- jump에 들어 있는 루트 높이를 같은 프레임의 모델 position.y에도 다시 더하지 않는다.
- 정지45/90도 회전 클립의 root yaw를 배우의 yaw에 중복해서 더하지 않는다.
- Character3D의 run/jump/turn 호출 API는 제공하지만, 입력·상태 전환·점프 충돌·착지 이벤트 소비·블렌드 트리는 별도 게임플레이 작업이다.
- 손에 이미 가중치가 들어간 장비는 공용 본을 따라 움직인다. 런타임 장비 교체 UI, 별도 소켓 부착 Actor와 리타기팅은 아직 없다.

## 새 자산을 추가할 때

1. Blender 원본을 보존하고 `.glb`로 내보낸다. 단위 m, +Y 위/+Z 앞(GLB), 발밑 원점을 지킨다.
2. GLB에는 삼각형·노멀·내장 버퍼를 사용한다. 텍스처를 쓰면 PNG/JPEG를 GLB에 포함한다.
3. 일반 환경 파일은 Models 하위에 고유한 파일명으로 넣으면 다음 시작 때 ID로 발견된다.
4. NPC 신규 파트는 npc-parts.json의 catalog에 슬롯·새 인덱스·파일을 추가하고 필요한 NPC 조합을 갱신한다. 기존 인덱스를 재사용하거나 재정렬하지 않는다.
5. 공용 NPC 번들을 다시 내보내는 것이 우선이다. 개별 Rigged/parts를 추가한다면 기존과 같은 본 이름·바인드 포즈를 유지한다.
6. 새 몹/애니메이션 묶음은 rig-animation-manifest.json의 assets에 id/glb/clips를 추가한다. clips에는 name/loop/speed, 최상위에는 fps를 유지한다.
7. 사용자가 빌드하면 GLB와 JSON 하위 폴더 구조를 실행 폴더에 복사한다. `.blend`, 미리보기와 제작 검증 JSON은 런타임 배포 대상에서 제외한다.
8. 삭제한 자산은 기존 실행 폴더에 남아 있을 수 있다. 복사 단계가 사용자 파일을 자동 삭제하지 않으므로 제거 작업은 출력 폴더 정리를 별도로 관리한다.

## 제한과 오류 처리

- `.blend` 직접 로딩, 외부 .bin/이미지 URI, Draco/meshopt 등 필수 확장, morph target, 4개를 넘는 본 영향은 지원하지 않는다. 해당 계약은 로더 오류로 보고한다.
- Base Color 중심의 기존 조명 셰이더를 재사용한다. glTF의 전체 PBR 모델(금속·거칠기·노멀·전송·클리어코트 등), vertex color와 텍스처 변환은 이번 범위가 아니다.
- 투명 메시의 겹침 정렬에는 기존 인스턴싱 경로의 한계가 있다.
- GLB 파일64MiB, 본256개/스킨, 노드2048개, 펼친 정점150만개, 포즈64MiB 등의 상한이 있다. 실제 GPU의 최대 텍스처 크기도 검사한다.
- 파싱·카탈로그·베이크 실패 시 호출자가 보유하던 출력 객체를 교체하지 않는다. GPU 업로드 실패 시 새 VAO/VBO/소유 포즈 텍스처를 해제한다.
- 카탈로그 또는 일부 모델이 잘못되어도 기존 모델 대체 경로를 사용한다. 새 캐릭터와 기존 캐릭터를 모두 준비할 수 없으면 기존 시작 준비 검사에서 실패한다.
- 모델 선택은 시각 상태다. 마을 이주·주택·전투·저장 포맷은 이 로더가 변경하지 않는다.

## 검사 인계

작성한 검사: 계층/이동/쿼터니언 중간값, inverse bind 적용, STEP/CUBICSPLINE, 반복/비반복, 동적 베이크 프레임, 실제 카탈로그와 GLB 전체 파싱, 소켓 이름, 주민 파트 매핑, 잘못된 파일의 실패 시 기존 객체 보존.

사용자가 빌드한 뒤 실행할 명령:

```powershell
.\bin\x64\Debug\SimpleGame.exe --asset-self-test
# 기본값은 실행 파일 옆 Assets/Models. 다른 폴더를 검사할 때는 두 번째 인수로 지정.
.\bin\x64\Debug\SimpleGame.exe --asset-self-test "C:\path\to\Assets\Models"
```

`--asset-self-test`는 OpenGL 창을 만들기 전에 종료한다. 화면·GPU·프레임률 검사를 대신하지 않는다. 이번 작업에서는 이 명령, 기존 검사 스크립트, 빌드와 게임 실행을 수행하지 않았다.

사용자 확인이 남은 것: 컴파일, 실제 GLB/JSON 로딩 성공, GPU 스키닝/그림자/텍스처, 발 접지·속도·정면, 모든 의상 간섭, 350명 상황의 성능. 반복 오류 조사가 아니므로 DEBUG_HANDOFF.md는 추가하지 않았다.

## 외부 코드

glTF 파서는 [cgltf 1.15](https://github.com/jkuhlmann/cgltf/tree/v1.15), 명세 JSON은 [nlohmann/json 3.12.0](https://github.com/nlohmann/json/tree/v3.12.0)을 사용한다. MIT 라이선스 원문은 Dependencies/AssetLoading에 보존하고 실행 폴더의 Licenses로 복사한다. 버전·원본 주소는 해당 폴더 README에 기록했다.

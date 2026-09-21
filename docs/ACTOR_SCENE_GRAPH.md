# Actor와 SceneGraph 구조

2026-09-21. 기존 레벨 1의 규칙과 v2 저장 형식은 유지하고 화면 오브젝트의 소유·배치·렌더링을 분리했다.

## 파일별 책임

| 파일 | 책임 |
| --- | --- |
| `Actor.h/.cpp` | 공통 노드, 부모·자식, 상대 위치, 표시·갱신 상태, 삭제 예약, 가상 Update/Draw |
| `SceneGraph.h/.cpp` | 노드 소유, 생성·재배치, 순회, 지연 삭제, 월드 전체 깊이 정렬, 월드/UI 패스 |
| `GameScene.h/.cpp` | 게임 상태와 장면 동기화, 활성 청크의 Actor 재사용·회수, 업데이트·렌더 패스 연결 |
| `WorldActors.h/.cpp` | 지면·건물·상자·플레이어·드론·보스·NPC·드랍·발사체·표식·비의 Actor 구현 |
| `UIActors.h/.cpp` | HUD·미니맵·모달 창 Actor |
| `SceneDrawing.h/.cpp` | 공용 투영, 선·링·패널, 플레이어/NPC가 공유하는 인물 표현, 색상 |
| `Math.h` | 게임과 Actor가 공유하는 벡터 연산 |
| `Game.cpp`, `Farming.cpp` | 기존 게임 규칙, 이동·충돌·전투·성장·상호작용 |
| `GamePersistence.cpp` | 기존 저장 형식의 직렬화·검증·복원 |
| `GameTests.cpp`, `FarmingTests.cpp`, `SceneGraphTests.cpp` | 선택 실행하는 CPU 회귀 검사 |
| `Renderer.h/.cpp` | GPU 메시 캐시, 텍스처, 셰이더, HDR/Bloom 등 후처리 |
| `SimpleGame.cpp` | 창·입력·타이머·애플리케이션 초기화와 종료 |

## 실제 계층

```text
scene
├─ world
│  ├─ chunk:x:y (활성 구역만 유지)
│  │  ├─ ground
│  │  ├─ building:0 / building:1
│  │  ├─ cache:0 / cache:1
│  │  ├─ drone:n
│  │  │  └─ attack-warning
│  │  └─ drop:runtime-id
│  ├─ player
│  │  ├─ range
│  │  └─ magnet
│  ├─ boss
│  │  └─ attack-warning
│  ├─ terminal / citizen / echo:life-id
│  ├─ projectile:runtime-id / aim / secret
│  └─ weather
│     └─ rain:0 ... rain:49
└─ ui
   ├─ hud
   │  └─ minimap
   └─ panel
```

Actor는 의미 있는 오브젝트 단위다. 건물의 창문·면·선, HUD 내부 글자·막대까지
모두 별도 노드로 만들지는 않았다. 이 내부 도형은 해당 Actor의 Draw에서 렌더러를 재사용한다.
새 월드 종류를 추가할 때 기존의 중앙 `DrawItem.kind` switch에 분기를 추가하지 않는다.

## 소유와 수명

- 부모는 `unique_ptr`로 자식을 단독 소유한다. 같은 Actor를 두 부모가 소유할 수 없다.
- `Spawn<T>(parent, name, ...)`으로 파생 Actor를 생성한다. 형제 이름 중복은 거부한다.
- `FindChild(name)`은 바로 아래 자식만 찾는다. 위치는 부모 기준 상대 좌표다.
- `WorldPosition()`은 부모들의 이동을 합산한다. 이번 변환 범위는 평행 이동이며 회전·스케일 계층은 없다.
- `Reparent`는 현재 월드 위치를 보존한다. 순환 구조·다른 그래프의 부모는 거부한다.
- `visible=false`는 자식까지 숨긴다. `active=false`는 자신과 자식의 Actor Update를 멈춘다.
  두 설정은 독립이다. 숨긴 Actor가 갱신되어야 하는 경우도 지원한다.
- `Destroy()`는 삭제 예약이다. Update 뒤 또는 `CollectDestroyed()`에서 하위 트리까지 회수한다.
- 순회 중 즉시 생성·재배치는 금지한다. 새 노드는 순회 밖에서 추가하고, Update에서는 삭제만 예약한다.
- 삭제 후 Actor 포인터/참조는 사용할 수 없다. 장기간 캐싱할 때는 부모와 이름으로 다시 조회한다.
- GameScene이 만든 world/ui/hud/panel 루트는 장면의 예약 노드다. 외부에서 삭제·재배치하지 않는다.

## 게임 상태와 장면 상태의 경계

기존 Game/Life/Enemy/Drop 등의 데이터는 저장 가능한 게임 상태다. scene graph는 그 상태를 표시하는
Actor 계층이며, 전투 시뮬레이션을 별도로 복제하지 않는다. GameScene::Update는 기존 규칙을 한 번
업데이트한 뒤 Actor를 동기화하고 scene graph의 Update를 실행한다. 메뉴가 열리면 기존처럼 멈춘다.
입력으로 사망·불러오기·창 상태가 바뀔 수 있으므로 Draw 직전에도 동기화한다.

모델에 연결된 Actor의 position/state는 동기화 시 게임 상태에서 갱신된다. 이 Actor의 위치만 바꾸는
것은 충돌·스폰·저장 위치를 바꾸는 게임 명령이 아니다. gameplay 이동·처치는 기존 Game 규칙을 통해
적용한다. 마찬가지로 Actor를 숨기거나 Actor Update를 꺼도 기존 적 AI가 자동으로 정지하지는 않는다.
게임플레이 컴포넌트와 물리까지 Actor로 완전히 이관하는 것은 이번 화면 구조 분리와 구별된다.

드랍·발사체는 런타임 ID를 가져 벡터 erase/reallocation 뒤에도 다른 오브젝트로 바뀌지 않는다.
배열 원소 포인터를 Actor에 저장하지 않고 필요한 상태를 복사한다. ID와 Actor 포인터는 세이브에
쓰지 않으며, 저장 복원 후 장면을 다시 동기화한다. 기존 level1-v2.txt를 그대로 사용한다.
활성 청크를 벗어나면 화면 Actor만 회수한다. 방문한 게임 상태는 기존 청크 저장에 남는다.
직접 추가한 Actor는 모델 동기화로 지워지지 않는다. 다만 부모가 회수되면 자식도 함께 회수된다.

## 렌더링과 확장

그리기 순서는 Ground → GroundEffects → World → WorldOverlay → 후처리 → HUD → Modal이다.
World는 청크/부모가 달라도 월드 Y + depthOffset으로 함께 정렬한다. 건물은 발판 앞쪽을 기준으로 쓴다.
그 외 레이어는 depthOffset과 안정적인 순회 순서를 사용한다. 각 자식의 레이어는 명시적으로 설정한다.
월드 Actor는 ScenePainter::Screen(WorldPosition())으로 투영한다. UI Actor는 graph가 설정한
Renderer 원점을 통해 부모·자식 이동을 반영한다. UI에는 HDR/Bloom을 적용하지 않는다.
기존 GPU 기본 메시 캐시와 외부 .vs/.fs 셰이더 구조는 유지한다.

단순 표시 오브젝트를 추가하는 예 (초기화/동기화 등 순회 밖에서):

```cpp
auto& marker = scene.Graph().Spawn<RingActor>(scene.Graph().Root(), "quest-marker");
marker.position = {430, 420};
marker.layer = RenderLayer::GroundEffects;
marker.radius = 35;
marker.color = {1, .7f, .2f, 1};
```

새 종류는 Actor를 상속하고 Update/Draw를 구현한다. 고유 렌더링은 해당 Actor에 둔다.
저장되는 새 게임 오브젝트라면 Game 모델과 저장 규칙을 먼저 정의하고 GameScene::Sync에 연결한다.
범용 ECS·외부 엔진·별도 에셋 관리 프레임워크는 추가하지 않았다.

## 사용자 검증

이번 작업은 빌드·실행을 수행하지 않았다. 프로젝트 등록/XML, 소스 분리, 포맷·UTF-8·공백을 정적으로 확인한다.
Visual Studio/Rider에서 프로젝트 변경을 다시 불러온 뒤 빌드한다.

```powershell
& '.\bin\x64\Debug\SimpleGame.exe' --scene-self-test
& '.\bin\x64\Debug\SimpleGame.exe' --self-test
& '.\bin\x64\Debug\SimpleGame.exe' --mesh-self-test
& '.\bin\x64\Debug\SimpleGame.exe' --bloom-self-test
```

scene-self-test는 OpenGL 없이 계층 이동·재배치·순환 거부·표시/갱신 상속·깊이 정렬·지연 삭제,
Actor 재사용·드랍 삭제·발사체 소멸·보스 예고·사망·일시정지·청크 복귀·모델 교체를 검사한다.
self-test에는 scene 검사와 기존 게임/파밍 검사가 모두 포함된다.
mesh 검사는 UI 원점의 도형·텍스처 이동도 확인한다. mesh/bloom 검사는 GPU 창을 사용한다.
실제 플레이에서는 건물 앞뒤 정렬, 드랍 회수·사격, 보스/전승, F5/F9, UI 겹침과 후처리를 확인한다.

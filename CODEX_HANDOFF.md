# 작업 인계 — 2026-12-01

## release 월드 시각 개편

기본 도로는 16m 교차로 메시를 청크당 40배로 배치해 기존 640단위 경계를 맞춰요. 포장·차선·배수구·맨홀, 상자·우체통·단말·분수·벤치·화단과 드롭 네 종류를 게임에서 직접 그려요. 공격 예고는 같은 판정 반경에 투사하고, 전투 조준 링은 단일 인스턴스를 사용해요.

모듈형 인물의 얼굴과 안구는 CC0 MakeHuman hm08을 축소한 메시로 교체했어요. 7종 동물은 주 몸통을 다시 연결해 피부 가중치를 이전했고, 의상과 식생도 새 윤곽을 사용해요. GLB 인덱스를 GPU까지 유지하고 정적 바인드 행렬이 항등인 모델은 스키닝을 건너뛰어요.

원본 GLB 재출력 시 마감 순서는 `Finish-ModelSurfaces.py`, `Fit-ModularFaces.py <hm08 base.obj>`, `Refine-OrganicMeshes.py`, `Sculpt-CreatureCoats.py`, Blender 백그라운드에서 `Build-StreetObjects.py`예요. 건물은 마지막 단계에서 기존 외관에 측면 창과 배수관을 추가해요. 사진 기반 재질 9종과 야간 반사맵은 모델 폴더에 포함돼 있어요. 재패킹 도구는 `Pack-SurfaceDetails.py`와 `Filter-StreetLight.py`, 원본 출처는 모델 폴더의 LICENSES.md예요.

거리 오브젝트를 만든 뒤 `python scripts/Pack-ModelGeometry.py`로 최종 GLB를 정리해요. Khronos glTF Validator로 92개 GLB를 검사한 결과 오류는 0건이고, 스킨 메시 노드가 루트 아래에 있는 계층에 대한 경고는 57건이에요.

## release 전투·탐험·3D 모델

챕터 v7은 기존 슬롯에서 문지기와 회피 타이머를 복원해요. 유리새벽 주민의 우편함 단서와 경로별 서명을 추가했어요. 꿈짐승의 공격 대상 고정, 먼 사냥터의 챕터 부활, 잘못된 상호작용 안내를 수정했어요. 렌더 프로필 schema 4의 마지막 두 열은 직전 고정 업데이트의 주민 조회 횟수와 실제 후보 수예요. 기존 전체 순회 후보 수는 조회 횟수 × 주민 수로 비교할 수 있어요.

Blender에서 GLB를 새로 내보낸 뒤 `python scripts/Finish-ModelSurfaces.py`를 실행하면 모듈형 메시·동물·환경의 비율, 표면, 건물 설비, 식생을 적용해요. NumPy와 Pillow가 필요해요. 기존 리그·키프레임을 그대로 사용하며, 같은 결과물에 다시 실행해도 중복 적용되지 않아요. 레거시 캐릭터의 비율은 기존 Blender 내보내기 스크립트에 반영했어요.

86개 GLB의 인덱스 범위, UV, 내장 PNG를 검사했고, 기존 스킨 가중치·역바인드 행렬과 96개 애니메이션의 키 데이터를 원본과 대조했어요. 전체 파일 합계는 34,837 → 36,585삼각형이에요. 실제 프레임당 삼각형 수와 FPS는 별도 측정 대상이에요. UI·GLFW·렌더 프로필·에셋 배포 정적 검사는 통과했어요.

## 첫 챕터 자유 탐험

기본 챕터에서 편지를 받기 전부터 일곱 마을을 방문할 수 있어요. 이동과 저장 검사는 동일한 55×51청크 경계를 사용하고, 화면은 주변 최대 25개의 활성 청크를 그려요. 기존 v6 파일 형식과 경로를 유지했어요. 편지 배달은 문지기 격파 후에 가능해요. 이전 도로 경계 횡단과 다른 마을에서의 저장 복원을 회귀 검사에 추가했어요. 빌드와 플레이 확인은 사용자 담당이에요.

## 최신 수정: 챕터 저장 범위 / NPC 검사 / 입력 충돌

- 유지보수 범위예요. 화면 밖 사냥꾼이 챕터 지도에 샌드박스 청크를 추가해 v6 로더의 23청크/중앙 축 검사를 위반하던 경로를 막았어요. 챕터에서는 이미 생성된 사냥터만 사용하고, 샌드박스에서는 기존 생성/사냥을 유지해요. 저장 형식·읽기 검증은 변경하지 않았고, 기존 저장 파일도 건드리지 않았어요.
- NPC 회귀 검사의 고정 배열에 대한 clear/push_back 호출을 인덱스 대입으로 수정했어요. 이미 생성된 청크 충돌을 없애고 안전 마을 밖에서 전투를 검사하도록 좌표를 고쳤어요. 몬스터 피해는 플레이어 적대감을 올리지 않는 기존 규칙에 맞춰 기대값도 수정했어요.
- 유효한 대상이 없는 몬스터가 자기 자리에 공격 예고를 만들지 않아요. 주민 수첩이 열린 동안 [ / ]를 노출 조절이 먼저 소비하지 않도록 했어요.
- 회귀 코드: LetterChapterTests의 실제 주민 업데이트 뒤 지도 크기/저장 왕복, DreamWorldTests의 NPC 피격/플레이어 오인 없음/대상 없는 공격, GameTests의 수첩 페이지 왕복. C++ 빌드와 자체 테스트 실행은 사용자 요청에 따라 미실시예요.
- 정적 확인: Test-UIContract.ps1, Test-GLFWContract.ps1, Test-RenderProfile.ps1 및 git diff --check 통과. 화면·FPS·게임 실행은 하지 않았어요. 원인이 확인된 경로만 고쳤으므로 게임 전체 무결성을 보증하지 않아요.
- 다음 확인: 사용자 빌드 → --letter-self-test → --dream-self-test → --self-test. 실제 플레이에서 주민 수첩 [ / ], 진행 후 F5/F9, 안전구역 밖 NPC 전투를 확인해요. 이전 잘못된 청크를 포함한 v6 파일의 자동 복구는 이번 변경에 포함하지 않아요. 반복 실패 경로가 아니어서 DEBUG_HANDOFF는 생성하지 않았어요.

## 최신 수정: 편지 챕터 주변 지형 누락

- 스크린샷에서 중앙 1열만 바닥/건물이 있고 옆 주민은 공중에 보였어요. 챕터의 전투·저장용 `Game::active`만 장면 지형 생성에 사용한 것이 원인이에요.
- `GameScene::Sync`의 챕터 분기는 플레이어 주변 5×5에 지형/건물을 만들고, 저장 데이터가 없는 청크에는 보급·적·드랍 없이 배경만 표시해요. 이동 제한, 전투 및 저장은 그대로예요.
- `--scene-self-test`에 시작 위치의 좌우/남쪽 배경, 컨텐츠/이동/저장 경계 유지, 북쪽 이동 후 배경 교체 검사를 추가했어요. 빌드·실제 화면 확인은 사용자 담당이에요.

## 최신: 첫 챕터 「배달되지 않은 편지」

- 기본 실행: 유한 북쪽 도로로 몽유 마을→안개 서고. 브리핑/편지→상점(갈래탄, 추가 매복) 또는 야간 이벤트(잔향탄, 매복 우회)→세 중계기→파동 뒤 반격하는 문지기→서고 E 배달. 기존 7마을 프로토타입은 `--sandbox`.
- 사망 시 책에 사인/실제 위치/경로/룬 기록, 런 전체 초기화. 최근 전승자는 대화만. 책 읽기+세 번째 중계기 뒤 숨은 우편함→금빛 인장(외형만). 주민 I 대사는 실제 보유 소식 기반 오프라인; 외부 AI 없음.
- `Saves/letter-chapter-v6.txt`에 F5/F9, 샌드박스 v2~v5 읽기 및 v5 쓰기 유지. 수동 로드로 예전 상태 복원 가능(철인 모드 아님). 시험용 구/신 저장 파일은 분리.
- 기존 3×3 실패: 점 판정 열린 AABB vs 선분 닫힌 AABB 불일치. 선분 판정을 통일. 독립 계산 기존 시드 2*7919에서 28점 고립 재현, 새 규칙으로 24시드 고립 0, 챕터 주요 동선 512시드 확인. C++ 회귀 미실행.
- CSV schema 3: update/monitor/submit/swap와 챕터 상태/경로 추가. 정적 GLFW/UI 및 요약 스크립트 확인. 원거리 주민 최적화는 계측이 병목을 확인할 때까지 보류.
- 다음: 사용자 빌드 → `--letter-self-test`, `--self-test`, `--dream-self-test` → 두 경로/책/인장/F5/F9 플레이 → 동일 조건 CSV 비교. 자세한 절차 `docs/LETTER_CHAPTER.md`. DEBUG_HANDOFF는 반복 수정 실패가 아니어서 생성하지 않음.

## 최신: FreeGLUT → GLFW 소스 포함 전환

- 사용자 범위: 창 프레임워크 전환, 성능 저하 방지, 다른 PC에서 의존성 누락 없이 빌드, 라이브러리 커밋 포함. 기존 요청에 따라 빌드·C++ 테스트 실행·게임 실행·화면/FPS 측정은 사용자 담당이다.
- GLFW3.5.1 upstream 전체 소스159파일을 Dependencies/GLFW/glfw-3.5.1에 무수정 포함. 출처/상위 SHA/ZIP 해시는 같은 폴더 README. GLFW.vcxproj가 common/null/Win32 C21개를 x86/x64 Debug/Release용 정적 lib로 빌드한다. 소스 포함이므로 다른 PC에서 다운로드·submodule·CMake·GLFW DLL 불필요. 게임은 여전히 Windows 전용이며 VS2022 C++/SDK 필요.
- SimpleGame.sln/vcxproj ProjectReference 연결, FreeGLUT 링크/배포 제거(옛 파일은 보존), GLEW lib 경로를 ProjectDir 기준으로 정리, GLFW 라이선스 배포. 게임·GLFW CRT는 Debug MDd/Release MD, GLFW 최적화는 둘 다 O2.
- SimpleGame.cpp: GL3.3 core/GLEW/더블 버퍼 유지. GLFW PollEvents/WaitEventsTimeout, 기존8ms cadence·60Hz fixed update·0.1초 clamp·최소화 중 시뮬레이션/모니터 유지. 추가 glFinish/동적 자산 로딩/렌더러 수정 없음. 양수 대기 최소1ms와 balanced timeBeginPeriod/timeEndPeriod로 Windows 폴링/타이머 퇴행 방지.
- WindowInput.h: 키 식별자 기반 기존 ASCII 매핑, 반복 press 무시, 수정키와 무관한 release, focus/iconify 시 ClearInput. 실제 framebuffer 픽셀로 resize하고0크기는 렌더 생략. 종료/실패 시 GPU 자원→창→GLFW 순서 정리.
- WindowOptions.h: 검증한 --seed uint32 / --swap-interval 0|1 옵션. 기본 swap0으로 신규 VSync 상한을 피하고 메타데이터에 backend/version/시드/swap/타이머 기록. 드라이버 강제 동기화는 별개이며 옛 코드의 swap 기본값은 명시되어 있지 않았다.
- scripts/WindowInputTests.cpp 준비(미실행), scripts/Test-GLFWContract.ps1 정적 계약 검사 제공. 실제 빌드·새PC clone 빌드·입력/종료·GPU/FPS 성능 확인은 미완료이며 무저하 검증 완료라고 보고하지 않는다. 이전3×3 연결성 FAIL 유지. 상세 사용/검증/복구: docs/GLFW_MIGRATION.md.
- 정적 확인: Test-GLFWContract.ps1 PASS(4설정/21소스/링크·라이선스·수명·루프 계약), 필터 XML 파싱 및 git diff --check PASS. 원본 ZIP SHA-256 일치와 upstream159파일 전부 바이트 단위 동일 확인. 컴파일/테스트 실행/성능 측정의 증거로 간주하지 않는다.
- 다음: 사용자가4설정 빌드 → 입력/옵션 및 기존 self-test → 전경/최소화/Alt-Tab/DPI/종료 회귀 → 기준66d0f49와 동일 조건 Release CSV3회 비교. DEBUG_HANDOFF는 반복 실패 조사가 아니므로 미작성.

## 최신: Blender GLB / 공용 스켈레톤 / 모델 카탈로그 로더

- 사용자 요청: Assets/Models와 모델링·리깅 인계 MD를 기준으로 추가 자산 및 스켈레탈 애니메이션 로더 구현. 기존 모델 원본·제작 README·저장 파일은 수정하지 않는다. 빌드·테스트·게임/Blender 실행·화면 검증은 사용자 담당이다.
- GltfAsset.cpp/h: cgltf1.15 기반 GLB 검증, 메시/재질/내장 PNG·JPEG/노드·스킨·inverse bind·이름 있는 클립. LINEAR/STEP/CUBICSPLINE CPU 샘플 및 fps 기반 동적 GPU 포즈 아틀라스. 출력 실패 보존과 자원 상한 적용. 고정24프레임 경로는 기존 전용 모델에만 남긴다.
- ModelCatalog.cpp/h: npc-parts.json의 NPC ID350명·슬롯·선형 색상, Rigged 명세의12클립/루프/속도와 몹7종, 추가GLB 발견. Source/previews 제외. npc 공용 번들의 대안 파트를 동시에 모두 그리지 않는다.
- WorldModelAssets.cpp: 공용 파트·포즈 캐시/인스턴싱, 누락 번들의 개별 파트 본 이름·바인드 검사와 공용 리그 재바인딩, 그림자와 본 장면에 같은 포즈. 모델 업로드 실패는 로그+기존 모델 대체 경로. Renderer의 WIC 경로에 내장 이미지 메모리 디코딩 추가.
- 기존 NPC/플레이어/오르페/전승자/주택 표시 연결. 일반 적은 늑대, 보스는 곰의 시각 모델을 사용하며 전투/스폰 규칙은 유지한다. 다른 동물·건물·자연물도 로딩/명명 호출 가능하나 새로운 배치/행동/충돌은 추가하지 않는다.
- Renderer::Character3D(NPC ID, position, height, yaw, clipName, seconds)와 Model3D(assetID, position, scale, yaw, clipName, seconds, tint, travelled) 제공. jump/turn 루트는 시각 포즈에 남기며 물리/회전 중복 적용 금지. 블렌드 트리/리타기팅/핫 리로드 없음.
- 프로젝트 소스와 GLB/JSON 재귀 배포, 라이선스 복사 연결. 신규 의존은 cgltf1.15/nlohmann-json3.12.0 고정 헤더와 MIT 원문이며 Dependencies/AssetLoading/README.md에 출처 기록.
- ModelAssetTests.cpp 및 --asset-self-test 진입점 추가. 작성만 했고 모든 테스트·빌드·실행은 미실시. 코드/입력 메타데이터 읽기만 수행했으며 로딩 성공·GPU/FPS를 검증했다고 보고하면 안 된다. 주요 계약/사용법/제한: docs/MODEL_LOADER.md.
- 다음 확인: 사용자 x64 빌드 → --asset-self-test → 실제 NPC 파트/색상/걷기·그림자와 몹 표시. 기존 3×3 연결성 FAIL은 별개로 유지한다. 기존 미커밋 변경 보존, 커밋/푸시 없음. 반복 실패 조사가 아니므로 DEBUG_HANDOFF.md 미작성.

## 최신: 마을 확대 / 350명 / 주택 / 편지와 이주

- 단계: 기존 C++/OpenGL 프로토타입 기능 확장. 사용자 지시로 빌드·테스트 실행·게임 실행·결과 화면 검증은 하지 않는다.
- 마을 7개, 각 5×3청크(3200×1920), 초기 50명/전체 350명, 집 60채/마을. 기존 72명의 ID·이름은 보존한다. 인접 마을 경계 간 12160 단위 = 기본 속도205에서 약59.3초(계산값). 중심 간 시간은 더 길다.
- VillageSociety.cpp: 지역 소식, 지연 우편(최대42통), 상인 왕복 방문, 근접 정보 전달, 직업·성향·받은 소식 기반 이주, 빈집 예약과 도착 시 소속 변경. 인구는 예약을 고려해45~55명 유지. 화면 밖 주민도 기존 틱에서 이동한다.
- Buildings/HomeDoor/HouseSlot을 충돌·표시·NPC 자택의 공통 기준으로 연결. 기존 모델을 낮춘 주택과 현관 표시를 재사용. 자택 회복/일상 귀가, 마을 밖 사냥 지점, 시장 출근을 적용한다. 집 내부는 없다.
- N 수첩은 현재 소속을 조회하며 12명씩 [ / ] 페이지. I 대화와 외부 모니터에 주소·소식·목적지 추가. 마을 7개/소식/이주와 SceneGraph 검사의 소스를 갱신했다.
- GamePersistence v5: 소속·주택·예약·이주/방문·개방성·알려진 소식·편지를 보존. v2/v3/v4 읽기와 옛72명 위치/상태 변환. 기존 실제 저장 파일은 건드리지 않았다. 구 실행 파일은 v5를 읽지 못한다.
- 중요 파일: Game.h, Game.cpp, Farming.cpp, DreamWorld.cpp, VillageSociety.cpp, GamePersistence.cpp, GameScene.cpp, WorldActors.cpp/h, UIActors.cpp, Monitoring.cpp, 테스트/프로젝트 파일, tools/monitor. 상세 계약: docs/VILLAGE_EXPANSION.md.
- 검증: 소스 연결과 변경 부분만 읽었다. 준비한 테스트는 미실행. 실제59초 이동·도로 추적·저장 호환·UI·350명 성능은 미검증. 이전 3×3 맵 연결성 FAIL 기록 유지.
- 사용자 확인 순서: x64 빌드 → --dream-self-test → --self-test → N 페이지/I 대화/각 마을 이동 → 편지·이사·F5 저장/로드. 저장 전 기존 파일 별도 보관 권장.
- 기존 미커밋 변경을 보존했고 커밋/푸시는 하지 않았다. 반복 실패 조사 작업이 아니므로 DEBUG_HANDOFF.md는 작성하지 않았다.

## 후속 리깅·몹 모델링·키프레임 — 2026-10-20 (게임 적용 전)

- 사용자 후속 요청: NPC 리깅 + 위험 동물/초식 동물 포함 몹 약 7종의 모델링·리깅 + 2족/4족을 구분한 키프레임 걷기·달리기·점프·방향 전환. 모델 자산만 제작하고 게임 코드/빌드/실행/통합은 하지 않았다.
- 산출물: `SimpleGame/Assets/Models/LowPolyModular/Rigged/`. NPC 25개 공용 파트/23본, 동물 7종 각 1개 스킨 메시/26본. 동물은 늑대·멧돼지·곰·스라소니(위험), 사슴·아이벡스·토끼(초식)이다. 이전 정적 모델 원본과 주민 ID/외형 인덱스는 보존했다.
- 리그당 12클립/전체96개: idle, walk, run, jump, turn-left/right-45/90, walk-turn-left/right, run-turn-left/right. 30fps 위치/쿼터니언/스케일 키프레임이며 출력 리그에 IK 제약/드라이버 의존성이 없다. 종별 발 디딤/공중 구간, 앞뒤 다리 굽힘, 토끼의 도약형 달리기를 구분했다. 긴 지팡이의 리깅용 잡는 높이를 0.25m 올려 바닥 간섭을 줄였다.
- 원본: npc-modular-rigged.blend, creature-rigged-library.blend, animation-review.blend. 교환: NPC 전체 GLB + 파트별25 GLB + 종별7 GLB. 규격/접지 이벤트/속도/스켈레톤은 rig-animation-manifest.json, 결과는 rig-animation-validation.json. 정지 렌더·걷기/달리기/점프/회전 GIF·MP4 포함.
- 검증 PASS: 96클립 명칭/시간0부터 시작/길이/LINEAR 키/유한 수치, 정규화 스킨 가중치, 모든 제작 프레임에서 다리 도달 범위·접지발 위치, 반복 시작/끝, GLB 재수입 후 원본 대비 여러 시점의 실제 스킨 변형 bounds, 점프 루트 상승·좌우90도 회전. 모델 렌더/동작 샘플 검토. 게임 내 전환/성능/경사 지형이나 모든 의상 조합의 간섭 검증은 하지 않았다.
- 통합 주의: walk/run은 제자리이므로 manifest speed와 재생 속도를 맞춘다. jump는 root Z, 정지45/90도 회전은 root yaw를 포함하므로 액터 이동과 중복 적용하지 않는다. 이동 중 회전 클립은 위상을 맞춰 블렌드할 자세이며 경로 이동은 다른 작업에서 구현한다. 비교 GIF의 걷기/달리기는 종별 한 주기를 같은 시간으로 정규화했다.
- 인계 README를 읽고 기존 엔진 로더에 공통 골격/파트 인덱스를 연결하는 일이 다음 단계다. 공격/피격/사망 클립, 게임 블렌드 트리, 충돌/LOD는 이번 요청에 포함하지 않았다. 반복 게임 오류 조사가 아니므로 DEBUG_HANDOFF는 갱신하지 않았다.

## 별도 모델링 작업 — 2026-10-20 (게임 적용 전)

- 사용자 범위: 모델링만. 게임 코드/렌더러/빌드/저장 형식 변경과 게임 실행은 하지 않았다.
- `SimpleGame/Assets/Models/LowPolyModular/`에 원본 `dream-lowpoly-library.blend`, 캐릭터 공용 파트 25개 + 환경 28개 개별 GLB, 350명 파트 인덱스 JSON/CSV, 미리보기 3장, README, 검사 기록을 제작했다. 기존 female/male/hotel 모델은 보존했다.
- 3등신(1.8m/머리 0.6m), 남녀 몸형 2·헤어 4·상의 5·하의 3·신발 2·액세서리 5·무기 4. 공용 발밑 원점으로 조립한다. 7개 마을/350명의 현재 소스 ID·이름·직업을 반영하고 파트/색상 인덱스를 부여했다. 오르페/전승자 템플릿 포함. 전체 조합 350개가 서로 다르며 주민별 고유 메시를 복제하지 않는다.
- 실제 검증: Blender 렌더 미리보기 검토, GLB 53개 재수입 이름/삼각형 수/유한 좌표/퇴화 삼각형 없음/원점/바운딩 크기 PASS, 주민 ID·인덱스·조합 유일성 PASS. 조합당 최대 2,022삼각형. 공용 메시 53개와 출력 제외 바닥 1개이며 견본은 메시 데이터를 공유한다.
- 미포함: 런타임 적용, 리깅·스키닝·애니메이션·장비 소켓·LOD·충돌·건물 내부. 재질 색상 인덱스 적용도 다른 작업에서 구현한다. 16명 견본 검토만 했으며 모든 조합의 간섭/게임 성능은 검증하지 않았다.
- 다음 작업은 해당 폴더 README의 축/원점/인덱스 계약을 읽고 기존 로더 및 게임 단위에 맞춰 적용하는 일이다. 자동 적용하지 않았다. 반복 게임 오류 조사가 아니므로 DEBUG_HANDOFF는 갱신하지 않았다.

## 이전: 본 애니메이션 / 방향 / 사이버펑크 꿈 도시

- 대기·걷기·공격 본 동작을 Blender 스크립트에 작성했다. 참조 모델의 바인드 메쉬 + .skin(4본 가중치) + .anim(여성119/남성91본 ×24포즈)을 제작/배포한다. 본 포즈 텍스처와 정점 가중치를 시작에 캐싱하고 lit/shadow 양쪽에서 GPU 스키닝·포즈 보간한다.
- AnimatedActor/CharacterMotion이 실제 이동과 공격 타이머 변화를 관측한다. 생성/휴식 타이머를 공격으로 취급하지 않는다. NPC의 플레이어 좌우 강제 바라보기 제거. VRM 정면 -Z 기준에 맞춰 yaw+pi 보정.
- 어두운 도로·네온 배선/회로 간판·옥상 설비·비를 추가했다. 꿈 전환(T) 시 부유 파편/수정·공중 시계·금빛 입자·보라 안개/홀로그램 스캔을 표시한다. 캐릭터 전체 발광은 하지 않는다. sRGB 텍스처의 이중 감마 변환도 제거했다.
- CharacterAnimationTests에서 두 모델의 실제 본/정점 변형·정면 팔 뻗기·4방향·상태/클립·타이머·로드 실패 보존 PASS. 모델, 리소스/애니메이션 배포, UI, 프로파일 검사 PASS. x64 Debug 빌드 PASS. 그래픽 없는 SceneGraph 34개 검사와 꿈/NPC/거래/PK/저장 회귀 PASS. 화면/게임 창/GPU/FPS 확인은 하지 않는다.
- 기본 작성 클립이며 모캡·발 IK·상태 간 크로스페이드·무기별 조준·립싱크는 없다. 이전 맵 연결성 FAIL 유지. docs/ANIMATION_AND_DREAM_CITY.md 참고. 커밋/푸시 없음.

## 이전: 초기화 실패 / UV 텍스처 로딩 수정

- 사용자 첨부 화면: 렌더러 초기화 실패. 새 화면 확인/게임 창 실행 없이 파일·코드 검사로 조사했다.
- 확정된 실패 경로: 배포된 male-06.png는 1024x256이며 모든 알파가 0이다. 기존 LoadSprite는 투명 픽셀이 아닌 영역만 업로드해서 이 정상 모델 텍스처의 texture=0을 반환했다. WorldRenderer는 texture=0에서 LoadCharacters를 종료해 charactersReady=false가 되고 시작이 중단된다.
- 추가로 모델 UV 텍스처의 투명 패딩을 잘라 기존 UV와 이미지가 어긋나는 문제도 같은 로더에 있었다.
- 수정: LoadSprite(file,trim=true), 캐시 키는 (경로,trim). WorldRenderer 모델 텍스처는 trim=false로 로딩한다. TextureRegion.h로 순수 경계 계산을 분리하고, UV 모드는 완전 투명 이미지도 원본 전체를 업로드한다. 기존 2D 초상화의 패딩 제거는 유지한다. 모델 텍스처 실패 경로 로그와 시작 안내의 Assets/Models 경로를 추가했다.
- 검사: TextureRegionTests PASS(투명/UV 원본/2D 트림/잘못된 버퍼), x64 Debug 빌드 PASS. 실제 GPU 초기화/게임 실행/화면 검증은 하지 않아 정상 실행 확인으로 보고하지 않는다. 새 원인 후보를 두 번 반복 실패한 것이 아니므로 DEBUG_HANDOFF는 추가하지 않았다.

## 이전: 레퍼런스 기반 실제 모델 교체

- 사용자 지적: 단순 도형 입체화가 아니라 레퍼런스 모델을 기준으로 제작해야 함.
- VRoid HairSample_Female/Male를 공식 CC0 안내와 VRM 내 전투 사용 허용 확인 후 채택했다. 실제 얼굴/머리/손발/의복/UV 텍스처를 사용한다. Alicia Solid는 전투 사용 금지로 제외해 게임 Assets 밖의 C:/Users/kirby/.codex/model-research에 연구용으로 옮겼다.
- 설치된 Blender 5.1 백그라운드 변환으로 female/male/hotel.blend 및 .model/.png를 제작했다. 사용자의 열린 Blender 씬은 건드리지 않았으며 렌더/화면 확인도 하지 않았다. scripts/Build-CharacterModels.py에서 재현 가능하다.
- 건축 레퍼런스는 Rockefeller Center/Radio City 아르데코. 별도 오리지널 호텔 메쉬는 아치창, 베벨, 필라스터, 코니스, 인레이, 후퇴형 크라운을 갖는다. 메쉬 실제 폭/깊이를 충돌값에 맞추고 문 높이를 캐릭터와 맞췄다.
- CharacterModel.h의 검증 로더, WorldRenderer의 캐싱/모델 인스턴싱, UV 색상/알파 컷아웃 본 장면·그림자, 실행 파일 옆 모델/텍스처/라이선스 복사를 연결했다. 도형으로 조립하던 인체와 건물 본체 경로는 실제 모델 경로로 교체했다.
- 모델 삼각형 수: 여성 26874, 남성 24712, 호텔 7486. 인체는 CC0 샘플 기반이며 최종 독자적 꿈 세계 코스튬은 아니다. 정적 포즈, 스키닝 애니메이션 미구현. 호텔은 한 유형이다. 실제 FPS/시각 품질 미검증.
- x64 Debug 빌드 및 CharacterModelTests(3개 모델), World3DTests, UI 계약/리소스 배포 검사 PASS. 기존 맵 연결성 테스트 FAIL은 이전 기록 그대로 유지한다. 커밋/푸시 없음. docs/REFERENCE_MODEL_REPLACEMENT.md 및 Assets/Models/LICENSES.md 참고.

## 이전: 실제 3D 월드 전환

- 사용자 요청: 2D 대신 3D 렌더링. 게임 실행/화면 검증 금지 유지, 컴파일과 그래픽 없는 테스트만 진행.
- WorldRenderer.cpp/h, World3DMath.h, World3DGeometry.h, WorldLit/WorldShadow 외부 셰이더를 추가했다. 원근 투영·깊이 테스트·조명·PCF 그림자·실제 메쉬 인스턴싱을 기존 Actor/SceneGraph 및 HDR 경로에 연결했다.
- 월드 Actor는 PNG 빌보드 대신 메쉬를 사용한다. 기존 PNG는 삭제하지 않고 메뉴용 초상화만 로딩한다. 건물 본체 크기는 기존 충돌 폭/깊이와 같다. 플레이어 시야선을 가리는 건물은 반투명 처리한다. 이름판은 같은 3D 카메라로 투영하고 기존 겹침 방지 배치를 유지한다.
- Cache/world-primitives-v1.mesh는 검증 후 로딩/실패 시 재생성한다. 프레임별 메쉬 생성 없음. 그림자 드로우콜은 world에 포함되며 콘솔/CSV/JSON의 shadow는 부분 집계다. CSV 뒤에 shadow 열 추가, 메타데이터 schema=2.
- x64 Debug 빌드 PASS(오류/경고 없음). World3DTests, UI 계약, 리소스/배포, 기존 프로파일 요약 테스트 PASS. 상세 내용과 추가 검사 결과는 docs/WORLD_3D_RENDERING.md 참고.
- 미검증: GPU 셰이더 컴파일/런타임, 화면, 실제 FPS. 캐릭터는 절차적 입체 모델로, 최종 고품질 리깅 모델은 아니다. 투명 표면 교차 시 블렌딩 순서 제한이 있다. 이동/물리는 기존 평면 규칙을 유지한다. 커밋/푸시 없음.

추가 비시각 검사: WorldPresentationTests와 모니터 Python 5개, --dream-self-test PASS. --self-test는 SceneGraph 34개/프로토타입 20개 PASS 후 기존 FarmingTests의 3x3 맵 연결성 검사에서 FAIL. 전체 게임플레이 회귀 PASS로 보고하면 안 된다. 충돌 경계/샘플링 문제 후보가 있으며 원인 미확정, 이번 변경에서 Gameplay 충돌 함수는 수정하지 않았다.

아래 항목은 이전 작업 이력이며 최신 상태는 위 항목이 우선한다.

- 단계: 기존 C++ / OpenGL 프로토타입 확장. 빌드·게임 실행·화면 검증은 사용자가 진행한다.
- 최신 우선 작업: 사용자가 직접 빌드 오류 확인을 지시해 x64 Debug 컴파일 실시. SceneGraphTests의 UIActors.h 누락(C4430/C2146)을 재현·수정, 최종 빌드 PASS(오류/경고 없음). WorldPresentation.h로 캐릭터 크기·건물 바닥 기준점의 충돌 모서리 아핀 정렬·이름판 겹침 없는 배치 도입. 독립적인 그래픽 없는 수학 테스트 PASS. 모니터의 강제 디스크 동기화 제거, 콘솔 Quick Edit 정지 방지, 시작 단계 로그 추가. docs/WORLD_ALIGNMENT_AND_BUILD_FIX.md 참고. 게임 실행·화면 검증은 여전히 하지 않는다. 실제 성능/픽셀 보정은 미검증.
- 최신 추가: 월드 이름판/체력바/상호작용을 WorldLabelsActor의 후처리 이후 HUD 패스로 이동. UIStyle 텍스트/미터/팔레트를 HUD와 공유. 새 AI 호텔·아케이드·분수·보급함 PNG 4종을 시작 로딩/Actor/배포에 연결. 격자/구형 지붕/반복 가로등 제거, 돌 포장·연석·정원으로 변경. docs/WORLD_ART_AND_LABELS.md 및 Assets/reverie-art.json 참고. 정적 UI/PNG/프로젝트 연결 검사는 통과했으며 빌드·게임 실행·화면 검증은 하지 않았다.
- 최신 작업: 사용자의 UI 지적 대상은 HTML이 아닌 인게임 화면. UIActors.cpp의 HUD/시작/대화/거래/메뉴/결과/주민/디버그를 개편했다. 세부 방향과 미검증 범위는 docs/INGAME_UI_DIRECTION.md. 입력/저장/월드 시뮬레이션은 이번 UI 작업에서 변경하지 않았다. 강화된 Test-UIContract.ps1 및 Check-RenderingAssets.ps1 PASS, git diff --check PASS. 게임 빌드·실행·화면 검증은 하지 않았다.
- 목표: 기존 시작 마을 + 5개 마을, 고유 이름의 주민 72명, JSON 수신형 로컬 HTML 모니터링.
- 변경: Game/DreamWorld의 마을·소속·활동 기준, GamePersistence의 v4 저장 및 v2/v3 읽기, Actor/SceneGraph 표시, Monitoring.cpp/h 스냅샷/JSONL, SimpleGame 연결, tools/monitor 대시보드·서버, scripts/Start-Monitor.ps1.
- UI: 기존 엔진 UI를 유지하고 N 주민표는 가장 가까운 마을의 12명으로 한정. 외부 HTML 모니터는 큰 제목/금색 카드를 제거하고 거점 표·주민 목록·사건 로그·진단 열로 재구성. 검색·필터·마을 버튼 키보드 포커스 유지.
- 백그라운드: SimpleGame의 Timer/Visibility 자동 일시정지 제거. 비활성 창에서는 ClearInput만 수행. JSON 발행은 Display에서 Timer로 이동해 최소화 중에도 진행. focused/render_age_ms 추가, 1초 이상 렌더 없음은 FPS=null. 명시적인 메뉴/사망/결과 정지는 기존 규칙 유지.
- 저장: 기존 경로를 그대로 사용한다. F5로 v4를 쓰기 전 기존 저장을 백업할 것. 구 실행 파일은 v4를 읽지 못한다. 이름·소속은 ID 기반 고정 콘텐츠다.
- 관측 계약/사용법: docs/monitoring-and-villages.md. 실행 파일 옆 Logs/monitor-state.json을 500ms마다 발행, 로컬 서버가 1초마다 읽는다. 사건 ID는 프로세스 내 저장 불러오기에도 증가한다.
- 검사: 2026-10-13 Python 합성 JSON/HTTP/접근 제한/정적 연결/백그라운드 갱신/DOM 계약 5개 테스트 PASS, node --check PASS, Test-UIContract.ps1 PASS, git diff --check PASS. 브라우저·게임 실행 없이 확인. C++ 테스트는 실행하지 않는다.
- 제한: 관측 중에도 전투/자동 사격/피해는 진행된다. 주민 꿈체 붕괴는 영구 사망이 아니다. 소문은 근접 목격담이며 연쇄 전파·거짓 소문·평판 규칙은 없다. 몹 전체 수는 생성된 청크만 집계한다. 사건 256건이 발행 사이에 몰리면 미수집 가능. 로그 자동 보관 정리는 없다.
- 미검증: 게임 빌드·런타임 JSON 생성·실제 이동/경제 균형·시각 품질·추가 NPC 성능. 다음 안전 작업은 사용자의 빌드 후 JSON 수신과 여섯 거점 방문 확인이다.
- DEBUG_HANDOFF.md: 새 반복 실패가 없으므로 작성하지 않았다. 기존 많은 미커밋 변경을 보존하며 커밋/푸시는 하지 않았다.

## 120FPS 성능 기준

지원 대상 PC의 마을·도로·문지기 전투에서 평균 120FPS 이상, 프레임 시간 P99 8.33ms 이하를 목표로 한다. 내장 GPU와 구형 보급형 외장 GPU는 별도 실기 측정 대상으로 남아 있다. 기기별 CPU·GPU·드라이버·해상도와 화질 모드를 함께 기록한다.

동일 시드 비교에는 Release 실행 파일의 `--paced-playtest --profile --seed 424242`를 사용한다. 같은 명령 끝에 `--performance`를 붙이면 실시간 그림자·환경 반사·기본 후처리를 줄인 성능 모드를 비교할 수 있다. 일반 게임 실행에도 `--performance`를 적용할 수 있다. 테스트는 임시 슬롯과 숨김 창을 쓰며, 출력 폴더의 `budget-120.csv`에 구간별 FPS, P99, 8.33ms 초과 횟수를 기록한다. `--hidden-playtest`는 대기를 제거한 최대 처리량 측정이다. 두 측정의 FPS는 직접 비교하지 않는다.

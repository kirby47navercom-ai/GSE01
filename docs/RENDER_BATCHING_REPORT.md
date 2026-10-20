# 렌더링 배칭·메시 캐시 개선 보고서

작성: 2026-09-22 / 구현: unified-quad-v1 / 로그 스키마: 1.
상태: 소스 구현 및 정적 확인. 사용자 방침에 따라 게임 빌드, GPU 테스트, 개선 후 FPS 측정은 수행하지 않았다.

## 1. 제공 로그 기준선

첫 프레임 FPS=N/A 제외, 유효 표본 978개:

| 항목 | 관찰값 |
| --- | --- |
| 평균 draw calls / 범위 | 417.85 / 412–418 |
| World / Post | 매 프레임 356 / 11 |
| UI 평균 / 범위 | 50.85 / 45–51 |
| 순간 FPS 산술평균 / 범위 | 60.87 / 약 1.59–137.01 |
| 프레임 간격 역산 합계 | 약 16.9734초 |
| 유효 처리율 | 약 57.62 FPS = 978 / 16.9734 |

순간 FPS 산술평균은 전체 처리율과 다르다. 기존 로그에는 GPU 시간이나 배치 사유가 없어
draw call만으로 병목을 확정할 수 없다. CPU 제출, 콘솔 I/O, 텍스트 생성, VSync도 구분해야 한다.

## 2. 확인한 원인

기존 quad 6정점과 disk 72정점은 생성자에서 한 번 생성해 GL_STATIC_DRAW로 재사용했다.
매 프레임 생성되는 것은 주로 CPU Instance 레코드와 GL_STREAM_DRAW 인스턴스 업로드다.
기본 메시를 매 프레임 재생성하고 있었다고 표현하는 것은 부정확하다.

- 사각형/타원 전환마다 Flush가 발생했다. Actor 내부 선·면·그림자의 교차가 배치를 분리했다.
- 이미지와 텍스트는 앞의 배치를 비우고 즉시 제출했다. 같은 이미지의 연속 사용도 합치지 않았다.
- 글자는 문자열별 텍스처 캐시다. 숫자가 변하면 GDI 래스터라이즈/텍스처 업로드가 발생할 수 있다.
- 문자열 384개에 도달하면 전체 캐시 삭제. 이것은 기본 메시 생성과 다른 리소스 변동이다.

## 3. 적용한 draw call 감소 방법

### 공통 quad + 도형별 인스턴스 속성

사각형·선·임의 quad·타원·텍스트·이미지는 정점 6개 공통 메시를 사용한다.
타원은 shape 속성에 따라 fragment shader에서 기존 24각형 외부를 discard한다.
geometry 구간의 사각형↔타원 전환이 더 이상 배치를 끊지 않는다.
24각형의 수학적 윤곽은 유지하지만 raster edge 픽셀은 기존 triangle fan과 차이가 날 수 있다.

### 순서 보존 연속 배칭

Renderer가 인스턴스를 모아 glDrawArraysInstanced로 제출한다. 최대 크기는 4096개다.
텍스처 모드·텍스처 ID·이미지 발광 강도가 같은 연속 호출을 합친다.
위치·색상·UV flip·geometry 발광·도형 종류는 인스턴스 속성이라 배치를 나누지 않는다.
SceneGraph의 투명 오브젝트 그리기 순서를 재배치하지 않는다.

종료 사유: 재질 변경 / 최대 크기 도달 / 명시적 Flush 및 월드·후처리·UI 경계 / 즉시 제출 비교 모드.
텍스트 캐시 삭제 전에 pending draw를 제출해 삭제된 텍스처를 참조하지 않도록 했다.
외부 코드가 framebuffer/blend 상태를 바꾸거나 텍스처를 삭제할 때도 먼저 Renderer::Flush가 필요하다.

후처리는 서로 다른 입력·출력 의존성이 있어 그대로 유지한다: Bloom 7 + edge blur 3 + composite 1 = 11회.
서로 다른 문자열 텍스처는 아직 한 draw로 묶지 않는다. glyph atlas는 후속 개선 항목이다.

## 4. 파일 캐시 범위

실행 파일 옆 Cache/unit-quad-v1.mesh에 버전 헤더와 6정점을 저장한다.
재실행 시 버전·정점값·개수·trailing data를 검증하고 로드한다. 없거나 잘못됐으면 다시 생성한다.
저장 권한이 없으면 메모리 메시로 실행하며 regenerated_memory_only를 기록한다.
첫 저장은 regenerated_saved, 재사용은 disk_hit. GPU VAO/VBO 업로드는 프로세스당 한 번이다.
GPU 핸들을 파일에 저장하지 않는다. 매 프레임 위치·색상의 변화는 필요한 동적 데이터라 파일 캐싱하지 않는다.
쓰기 중 종료돼도 다음 실행에서 검증 후 재생성한다. 사용자 세이브와 별도 경로다.

작은 quad 파일 캐시 자체가 FPS 개선의 핵심은 아니다. 핵심은 메시 전환을 없애고 제출을 합치는 것이다.
건물별 월드 인스턴스 데이터·청크 생성 결과의 파일 캐시는 이번에 추가하지 않았다.

## 5. 지속적인 분석 로그

매 실행: 실행 파일 옆 Logs/render-세션ID.csv와 같은 이름 .txt를 생성한다. 세션끼리 덮어쓰지 않는다.
CSV는 매 프레임 기록하고 120프레임마다 flush한다. 정상 종료는 close, 강제 종료는 마지막 버퍼 일부 유실 가능.
시작 시 경로/캐시 상태를 콘솔에 표시한다. 파일 생성·쓰기 실패도 콘솔에 경고한다.
로그는 자동 삭제하지 않으므로 장시간 실행 후 보관/정리는 사용자가 수행한다.

메타데이터: 구현/스키마 버전, 빌드 시각, GL 공급자·GPU·버전, 캐시 상태, 시작 시 메시 생성 횟수.

| CSV 필드 | 의미 |
| --- | --- |
| frame, frame_ms, fps | 실제 Display 시작 간격. 첫 프레임 fps 빈칸 |
| cpu_draw_swap_ms | Scene Sync/Draw + swap 대기, GPU 시간이 아님 |
| previous_log_ms | 직전 프레임 콘솔+CSV 기록 CPU 비용. 현재 간격에 포함된 비용 |
| draw_calls, world, post, ui | 실제 glDraw* 호출 수. total=world+post+ui |
| instances, triangles, instance_bytes | 제출 인스턴스·삼각형·동적 VBO 업로드량 |
| max_batch | 한 geometry/UI draw의 최대 인스턴스 수 |
| material_breaks, capacity_breaks | 재질/크기 때문에 제출한 배치 수 |
| explicit_flushes, immediate_flushes | 비어 있지 않은 명시적 Flush / 즉시 제출 수 |
| text_hits, text_misses, text_evictions | 문자열 캐시 재사용·생성 시도·삭제 수 |
| mesh_creates | 프레임 중 CreateMesh 호출 수. 정상 플레이는 0이어야 함 |
| batching, console_log, debug_overlay | 배칭·콘솔·HUD 활성 여부 |
| post_enabled, bloom, edge_blur, exposure | 후처리 설정 |
| panel, player_x, player_y, active_chunks, seed | 게임 상태 및 재현 정보 |
| window_width, window_height, character_art | 창 크기와 아트 설정 |

World+UI는 네 배치 종료 사유의 합과 같아야 한다. Post는 별도다.
mesh_creates는 기본 메시 생성 수이며 GDI 텍스처나 CPU 할당 총량이 아니다.
타원 판정은 대칭 접기와 세 번의 내적으로 계산한다. 픽셀마다 삼각함수를 계산하지 않는다.
타원 삼각형이 줄어도 quad 외곽의 fragment/discard 비용은 늘 수 있다. draw 수 감소가 FPS 향상을 보장하지 않는다.

F11: 배칭 ON/OFF. OFF는 새 렌더러의 개별 인스턴스 즉시 제출이며 옛 렌더러 재현 모드가 아니다.
F12: 콘솔 프레임 출력 ON/OFF. CSV는 유지한다. 계측 비용이 완전히 사라지는 모드는 아니다.
F10: HUD ON/OFF. UI draw와 문자열 캐시 비용에 영향을 주므로 비교 조건을 맞춘다.

## 6. 비교 및 검증 절차

1. 같은 세이브·위치·창 크기·후처리 설정을 사용하고 Debug/Release 비교를 섞지 않는다.
2. 캐시 없는 실행과 재실행 metadata를 비교한다. 손상 시 재생성과 쓰기 실패 fallback도 확인한다.
3. 첫 120프레임을 제외하고 구간당 30초 이상 기록한다. 각 모드 전환 직후도 별도 warmup을 둔다.
4. F11/F12 조건을 분리 비교한다. 이동·전투·메뉴 구간은 따로 캡처한다.
5. scripts/Summarize-RenderProfile.ps1 -Path '...csv' -SkipFrames 120 으로 요약한다.
   모드별 유효 FPS, p95/p99 프레임 시간, draw 평균·최대, 메시 생성·문자열 미스, 카운터 불일치를 출력한다.
6. --mesh-self-test: 혼합 도형 1 draw, 같은 텍스처 배칭, 4096개 분할, GPU 메시 재사용,
   투명 도형 200개+배경의 batch 1 vs immediate 201 draw 및 HDR 전체 픽셀 동일성을 검사한다.
7. --bloom-self-test: 발광과 UI 후처리 분리를 검사한다.
8. 캐릭터 가림·타원 가장자리·그림자·텍스트 순서·메뉴·리사이즈는 시각 검증한다.

개선 후 실제 draw 수/감소율/FPS는 아직 측정하지 않았다. 합성 테스트 기대값을 게임 실측으로 제시하지 않는다.

## 7. 후속 최적화 판단 기준

1. text_misses/evictions, material_breaks가 크면 glyph atlas와 숫자 glyph 재사용.
2. draw가 줄어도 CPU가 느리면 Scene Sync/DrawOrder 계측 및 청크별 정적 인스턴스 캐시.
3. instance_bytes가 크거나 업로드 대기가 확인되면 ring buffer/orphaning, 변경 빈도별 데이터 분리.
4. 화면 밖 Actor culling. 그림자·발광 영향 영역까지 고려해야 하며 이번에는 미구현.
5. 비동기 GPU timer query로 CPU/GPU 병목 분리. 매 프레임 glFinish는 넣지 않는다.
6. 타원 fragment 비용이 높으면 mask 계산 간소화 또는 별도 geometry 배치와 비교.

## 변경 기록

- 2026-09-22: 기존 로그 분석. 기본 메시 재생성이 아닌 도형 전환 Flush를 확인.
- 2026-09-22: unified quad, 연속 texture 배칭, 검증형 디스크 캐시, CSV/metadata 추가.
- 2026-09-22: A/B 토글, 요약 스크립트, GPU 회귀 체크 추가. 게임 실행 결과는 사용자 검증 대기.
- 2026-09-22: 포맷/공백, 외부 셰이더·에셋 연결 정적 검사 통과. Test-RenderProfile.ps1 합성 로그 검사 통과.

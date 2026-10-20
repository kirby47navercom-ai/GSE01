# 꿈의 극장: HUD·적 아트 교체

2026-09-28. 내장 image_gen 사용. 기존 이미지 로더·텍스처 캐시·인스턴싱을 재사용하고 새 라이브러리는 추가하지 않았다.

## 적용

- Assets/nightmare-hunter.png: 1254×1254 투명 PNG. 일반 적의 원/날개 도형을 제거하고 가면·깃털 망토·발톱이 있는 원화를 표시한다. 플레이어 방향으로 좌우 반전, 작은 호흡 움직임, 공격 예고/피격 색 변화를 적용한다. 보스는 같은 원화의 확대·색 변형이다. 단일 프레임이며 전용 보스 원화와 걷기 애니메이션은 아직 없다.
- Assets/dream-hud-ornament.png: 2155×730 투명 PNG. 초승달·샴페인 골드·벨벳 퀘스트 장식. 글자는 PNG에 굽지 않고 고해상도 런타임 텍스트로 표시한다.
- 하단 상태 박스를 캐릭터 메달과 독립 생명/경험치 게이지로 교체. Q/R/T는 구분되는 아이콘·키 배지. 미니맵은 원형 나침반으로 변경하고 범위 밖 마커는 숨긴다. 상시 사거리 원은 F10 디버그 표시에서만 보인다.
- 상세 메뉴는 절단 모서리·얇은 금속 테두리 스타일로 변경. 상시 도움말 박스 제거, 근접 상호작용만 표시. 전체 안내는 ESC/N에 유지한다.
- 이미지 누락은 시작 시 경고하고 적 위치에 누락 문구를 표시한다. 기존 도형 적으로 조용히 되돌리지 않는다.

## 확인

Check-RenderingAssets.ps1에 PNG 투명도·프로젝트 등록·출력 폴더 복사를 검사하는 항목을 추가했다. 정적 검사와 diff/format 검사는 통과. 사용자 요청에 따라 빌드·게임 실행은 하지 않았으므로 최종 화면·성능·텍스트 배치는 미검증이다. 실제 게임에서 퀘스트 문구 두 줄, HUD 대비, 적의 발 위치·좌우 반전·피격 표시·보스 가독성을 확인해야 한다. 배경과 일반 주민 아트는 이번 변경 범위가 아니다.

## 생성 프롬프트 (원문)

### nightmare-hunter.png

Use case: stylized-concept. Asset type: production-ready transparent full-body enemy sprite for a polished 2.5D dream-world action RPG. One original masked nightmare hunter, elegant sinister theatrical humanoid, asymmetric ivory porcelain owl mask with two small amber eyes, swept-back hornlike gilded feathers, tailored midnight plum velvet tailcoat, layered flowing feather cloak, slender articulated legs and boots, long clawed gloved hands, subtle champagne gold embroidery. Painterly high-end anime game character rendering, rich material shading and crisp readable silhouette, not chibi, not cartoon geometric shapes. Isometric camera slightly above three-quarter front view, facing left, poised stalking combat stance. Entire body and cloak fully visible, centered and filling 88 percent of canvas height, generous transparent margin, feet at bottom center. Restrained warm rim light, dark plum and desaturated ivory, no bloom, no bright aura, no floor, no shadow backdrop, no text, no UI, no watermark. Actual transparent background alpha. Single character only, square canvas.

### dream-hud-ornament.png

Use case: stylized-concept. Asset type: transparent production game HUD ornament plate, not a screenshot. Single wide horizontal elegant Art Deco dream theatre quest header, 3:1 aspect ratio. Sculpted thin champagne gold and ivory metal filigree, crescent moon seal at the far left, fan-shaped stepped decorative endings, delicate tiny constellation engraving. A subtle translucent midnight plum silk inset across middle provides an empty readable area for runtime text; upper and lower edges taper away organically into true transparency, not a rectangular solid black panel. Restrained polished premium fantasy RPG UI craftsmanship, clean at small size, no excessive curls, no bloom. Keep center 70 percent calm, plain dark and empty for two lines of text. Full frame with padding visible. No letters, no numbers, no typography, no bars, no icons except left crescent seal, no backdrop. Actual transparent alpha background.

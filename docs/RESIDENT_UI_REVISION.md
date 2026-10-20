# 주민 전체 원화·타이포그래피 재수정

2026-09-28. 사용자가 지적한 막대형 캐릭터는 ResidentActor/CitizenActor 경로였다. 기존 꿈짐승 원화 교체에서 누락되었던 범위를 수정한다.

## 적용

- 사냥꾼·약탈자·상인·구도자 PNG를 각각 생성하고 주민 12명은 직업별 텍스처를 공유한다. 구조 대상 시민도 구도자 원화를 사용한다. Person의 도형 몸체 렌더링을 제거했다.
- 원화는 104 논리픽셀 높이로 표시하며 발 위치를 기준으로 정렬한다. 약탈 성향이 높고 외곽에 있거나 보복 중인 주민은 적대 표시를 사용한다. 실제 전투/거래 규칙은 바꾸지 않는다.
- 새 에셋 모두 내장 image_gen으로 제작한 투명 PNG다. 단일 포즈이며 걷기 프레임 애니메이션은 아직 없다. F7 디버그 비교에서는 주인공/전승 원화만 위치 링으로 대체한다.
- HUD의 커다란 금색 장식은 제거하고 짧은 목표·진행 수치를 분리했다. 장식 PNG 파일은 보존한다. 상태·능력 UI 뒤에는 대비를 확보하는 페이드 배경을 둔다.
- 시작 화면을 인물 삽화, 장 제목, 3단계 안내, 시작 버튼으로 재구성했다. 제목 44 / 단계 제목 24 / 본문 19 논리픽셀. 상시 HUD 안내 최소 16, 핵심 목표 19, 자원 수치 18.
- 텍스트 래스터는 ceil(출력배율×2), 최소 2~최대 6배. 작은 창에서도 초과 샘플링한다. GPU 회귀 검사의 배율/캐시 초기화 조건도 함께 갱신했다.

## 확인과 한계

Check-RenderingAssets.ps1은 7개 PNG의 투명도·프로젝트 등록·출력 복사 및 모든 주민 직업과 시민의 원화 연결을 검사한다. clang-format/diff 검사도 수행한다. 사용자 선호대로 빌드·게임 실행은 하지 않았고 화면 개선의 최종 합격을 주장하지 않는다. 확인할 장면은 시작 안내, 마을의 4직업, 외곽 약탈자, 작은 창/전체화면 한글, 퀘스트·알림의 줄바꿈이다.

배경 건물·상자·랜드마크는 기존 상태이며 이번 주민/HUD 수정과 구분한다. 고해상도 원화가 실제 화면에서 적절히 축소되는지와 군중 겹침은 실행 확인이 필요하다.

## 저장 경로와 생성 프롬프트

### SimpleGame/Assets/resident-hunter.png

Use case: stylized-concept. Production game sprite for a dream-world 2.5D anime RPG. One original full-body adult character, elegant hand-painted anime game rendering, believable anatomy and material shading, readable silhouette at 100 pixels high. Slightly elevated three-quarter front camera, facing right. Complete head and both boots visible, feet at center bottom, upright relaxed ready pose. Fill 88% of canvas height, narrow silhouette, portrait canvas. Actual transparent background, no floor, no scenery, no text, no glow, no geometric placeholder limbs, no chibi. Palette charcoal plum, muted ivory, restrained antique gold. Subject: female dream hunter with short silver bob hair, fitted deep teal long coat with divided tails, ivory blouse, leather utility belt, tall dark boots, carrying a compact ornate crossbow down beside her leg, practical layered costume, confident expression.

### SimpleGame/Assets/resident-raider.png

Use case: stylized-concept. Production game sprite for a dream-world 2.5D anime RPG. One original full-body adult character, elegant hand-painted anime game rendering, believable anatomy and material shading, readable silhouette at 100 pixels high. Slightly elevated three-quarter front camera, facing right. Complete head and both boots visible, feet at center bottom, upright relaxed ready pose. Fill 88% of canvas height, narrow silhouette, portrait canvas. Actual transparent background, no floor, no scenery, no text, no glow, no geometric placeholder limbs, no chibi. Palette charcoal plum, muted ivory, restrained antique gold. Subject: adult male outlaw raider, swept black hair, half-face porcelain masquerade mask, burgundy red fitted tailcoat with ivory collar and leather armored shoulders, tall boots, one lowered curved short blade, threatening but elegant, no wings. Clear narrow human silhouette.

### SimpleGame/Assets/resident-merchant.png

Use case: stylized-concept. Production game sprite for a dream-world 2.5D anime RPG. One original full-body adult character, elegant hand-painted anime game rendering, believable anatomy and material shading, readable silhouette at 100 pixels high. Slightly elevated three-quarter front camera, facing right. Complete head and both boots visible, feet at center bottom, upright relaxed ready pose. Fill 88% of canvas height, narrow silhouette, portrait canvas. Actual transparent background, no floor, no scenery, no text, no glow, no geometric placeholder limbs, no chibi. Palette charcoal plum, muted ivory, restrained antique gold. Subject: adult woman traveling merchant with warm brown braided hair, cream and muted amber tailored knee-length coat over plum skirt, fitted boots, elegant satchel and small ledger held at waist, brass pocketwatch, welcoming composed expression. No weapon, no hat, no wings.

### SimpleGame/Assets/resident-seeker.png

Use case: stylized-concept. Production game sprite for a dream-world 2.5D anime RPG. One original full-body adult character, elegant hand-painted anime game rendering, believable anatomy and material shading, readable silhouette at 100 pixels high. Slightly elevated three-quarter front camera, facing right. Complete head and both boots visible, feet at center bottom, upright relaxed ready pose. Fill 88% of canvas height, narrow silhouette, portrait canvas. Actual transparent background, no floor, no scenery, no text, no glow, no geometric placeholder limbs, no chibi. Palette charcoal plum, muted ivory, restrained antique gold. Subject: adult female seeker scholar, long dark lavender hair, elegant layered ivory and violet ankle-length robe with a split hem revealing boots, narrow gold shoulder mantle, small closed book held against chest, crescent pendant, introspective expression. No weapon, no wings, no large hat.

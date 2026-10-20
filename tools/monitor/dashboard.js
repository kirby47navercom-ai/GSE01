"use strict";
const $ = id => document.getElementById(id);
let state = null;
let villageKey = "";
const labels = {society:"사회",trade:"거래",hunt:"사냥",insight:"깨달음",violence:"습격 / 꿈체 붕괴",death:"플레이어 사망",rebirth:"재형성",rumor:"소문 / 소식",story:"스토리",letter:"편지 도착",migration:"이사"};
const number = value => Number(value).toLocaleString("ko-KR", {maximumFractionDigits:1});
function element(tag, text, className) {
    const item = document.createElement(tag);
    if (text !== undefined) item.textContent = text;
    if (className) item.className = className;
    return item;
}
function details(id, pairs) {
    $(id).replaceChildren(...pairs.flatMap(([key, value]) => [element("dt", key), element("dd", value)]));
}
function render() {
    if (!state) return;
    const town = id => state.villages.find(v => v.id === id)?.name ?? "꿈의 외곽";
    const c = state.counts;
    $("metrics").replaceChildren(...[
        ["마을", state.villages.length], ["주민 / 활동 중", `${c.residents} / ${c.alive_residents}`],
        ["몹 / 활성 구역", `${c.generated_mobs} / ${c.active_mobs}`], ["재형성 중", c.reforming],
        ["전승 NPC", c.echoes], ["스토리 NPC / 보스", `${c.story_npcs} / ${c.bosses}`]
    ].map(([label, value]) => {
        const item = element("div", undefined, "metric");
        item.append(element("label", label), element("strong", value));
        return item;
    }));
    const key = state.villages.map(v => `${v.id}:${v.name}`).join("|");
    if (key !== villageKey) {
        const selected = $("village-filter").value;
        $("village-filter").replaceChildren(new Option("모든 마을", ""), ...state.villages.map(v => new Option(v.name, String(v.id))));
        $("village-filter").value = selected;
        villageKey = key;
    }
    const focusedVillage = document.activeElement?.dataset.village;
    $("villages").replaceChildren(...state.villages.map(v => {
        const row = element("tr", undefined, "village" + ($("village-filter").value === String(v.id) ? " selected" : ""));
        const button = element("button", v.name);
        button.dataset.village = String(v.id);
        button.type = "button";
        button.setAttribute("aria-label", `${v.name} 주민 보기`);
        button.setAttribute("aria-pressed", $("village-filter").value === String(v.id) ? "true" : "false");
        const name = element("td");
        name.append(button, element("small", `${v.x}, ${v.y}`));
        row.append(name, element("td", v.mood, v.mood === "불안" ? "danger" : "healthy"),
            element("td", `${v.alive} / ${v.population}`), element("td", `${v.injured} / ${v.hostile}`),
            element("td", number(v.wealth)), element("td", v.goods), element("td", v.insight), element("td", v.atmosphere));
        button.addEventListener("click", () => { $("village-filter").value = String(v.id); render(); });
        return row;
    }));
    if (focusedVillage !== undefined) $("villages").querySelector(`[data-village="${focusedVillage}"]`)?.focus({preventScroll:true});
    const query = $("search").value.trim().toLowerCase();
    const npcs = state.npcs.filter(n => (!query || `${n.id} ${n.name}`.toLowerCase().includes(query))
        && (!$("village-filter").value || n.village_id === Number($("village-filter").value))
        && (!$("job-filter").value || n.job === $("job-filter").value)
        && (!$("state-filter").value || ($("state-filter").value === "reform" ? n.hp === 0
            : $("state-filter").value === "hostile" ? n.hostility_seconds > 0 : n.hp > 0 && n.hp < n.max_hp / 2)));
    $("population").textContent = `${npcs.length}명 표시 / 전체 NPC ${c.all_npcs}명`;
    $("empty").hidden = npcs.length > 0;
    $("empty").textContent = "조건에 맞는 주민이 없어요.";
    $("npcs").replaceChildren(...npcs.map(n => {
        const row = element("tr");
        const name = element("td", n.name);
        name.append(element("small", `#${n.id} · 승리 ${n.victories}`));
        const location = element("td", town(n.village_id));
        location.append(element("small", `${town(n.current_village_id)} (${number(n.x)}, ${number(n.y)})`));
        if (n.home_slot != null) location.append(element("small", `자택 ${n.home_slot}번지 (${number(n.home_x)}, ${number(n.home_y)})`));
        if (n.destination_village_id >= 0) location.append(element("small", `→ ${town(n.destination_village_id)} · ${n.migration_home_slot > 0 ? "이사" : "방문"}`));
        const job = element("td", n.job);
        job.append(element("small", `${n.intent}${n.hp === 0 ? ` · ${number(n.timer_seconds)}초` : ""}`));
        const hp = element("td", `${n.hp} / ${n.max_hp}`, n.hp === 0 ? "danger" : "");
        const bar = element("progress"); bar.max = n.max_hp; bar.value = n.hp;
        bar.setAttribute("aria-label", `${n.name} 체력`); hp.append(bar);
        const tendency = element("td", `${Math.round(n.raid_weight * 100)}%`, n.hostility_seconds > 0 ? "danger" : "");
        tendency.append(element("small", n.hostility_seconds > 0 ? `적대 ${number(n.hostility_seconds)}초` : "비적대"));
        row.append(name, location, job, hp, element("td", number(n.wealth)), element("td", n.goods), element("td", n.insight), tendency, element("td", n.rumor || "—"));
        return row;
    }));
    const feed = state.events.filter(e => !$("event-filter").value || e.kind === $("event-filter").value).slice().reverse();
    $("events").replaceChildren(...feed.map(e => {
        const item = element("li");
        const content = element("div", e.message, ["violence", "death"].includes(e.kind) ? "danger" : "");
        content.append(element("small", `${labels[e.kind] ?? e.kind} · ${town(e.village_id)} · #${e.id}`));
        item.append(element("time", `${number(e.world_seconds)}초`), content); return item;
    }));
    if (!feed.length) $("events").append(element("li", "관측된 사건이 없어요."));
    const p = state.performance;
    details("performance", [["FPS / 프레임", `${p.fps == null ? "—" : number(p.fps)} / ${number(p.frame_ms)} ms`],
        ["렌더 샘플 경과", `${number(p.render_age_ms ?? 0)} ms`],
        ["Draw calls", `${p.draw_calls} (W ${p.world} / P ${p.post} / UI ${p.ui})`],
        ["CPU draw+swap", `${number(p.cpu_draw_swap_ms)} ms`], ["모니터 쓰기 (이전)", `${number(p.previous_monitor_write_ms)} ms`],
        ["인스턴스 / 삼각형", `${number(p.instances)} / ${number(p.triangles)}`], ["이번 프레임 mesh 생성", p.mesh_creates],
        ["인스턴스 업로드", `${number(p.upload_bytes / 1024)} KiB`], ["청크 / 활성", `${c.generated_chunks} / ${c.active_chunks}`],
        ["드랍 / 발사체", `${c.drops} / ${c.projectiles}`]]);
    $("echoes").replaceChildren(...state.echoes.map(e => element("li", `${e.name} · ${e.role} · ${e.mood} (${number(e.x)}, ${number(e.y)})`)));
    if (!state.echoes.length) $("echoes").append(element("li", "아직 전승된 삶이 없어요."));
    for (const npc of state.story_npcs ?? []) $("echoes").append(element("li", `${npc.name} · ${npc.status} (${npc.x}, ${npc.y})`));
    const player = state.player;
    details("player", [["삶 / 레벨", `${player.life} / ${player.level}`], ["체력", `${player.hp} / ${player.max_hp}`],
        ["자산 / 감정", `${player.wealth} / ${player.mood}`], ["위치", `${town(player.village_id)} (${number(player.x)}, ${number(player.y)})`],
        ["꿈의 계약", ["미결정", "안온한 꿈 유지", "떠날 권리 개방"][state.ending]]]);
}
for (const id of ["search", "village-filter", "job-filter", "state-filter", "event-filter"]) $(id).addEventListener("input", render);
async function poll() {
    try {
        const response = await fetch("/api/state", {cache:"no-store", signal:AbortSignal.timeout(4000)});
        const data = await response.json();
        if (!response.ok) throw new Error(data.error || "JSON 수신 실패");
        if (data.schema_version !== 1 || !Array.isArray(data.npcs)) throw new Error("JSON 버전을 확인해주세요.");
        state = data;
        const age = Date.now() - state.updated_unix_ms;
        const stale = age > 5000;
        $("connection").textContent = stale ? "수신 지연" : state.paused ? "연결 정상 · 메뉴 정지" : state.focused === false ? "실시간 · 백그라운드" : "실시간 · 게임 활성";
        $("connection").className = stale ? "danger" : "healthy";
        $("clock").textContent = `세계 ${number(state.world_seconds)}초 · 샘플 ${state.sequence} · ${new Date(state.updated_unix_ms).toLocaleTimeString("ko-KR")}`;
        $("notice").textContent = !state.event_log_ok ? "사건 파일 기록에 실패했어요. 디스크 공간과 권한을 확인해주세요."
            : stale ? "마지막 수신 데이터를 표시하고 있어요. 게임 실행 상태를 확인해주세요."
            : state.paused ? "게임 메뉴에서 시뮬레이션이 정지됐습니다. 포커스 이탈은 정지 사유가 아닙니다."
            : "월드 시뮬레이션 진행 중 · JSON 발행 500 ms / 수신 1 s · 포커스 이탈 시 키 입력만 해제";
        render();
    } catch (error) {
        $("connection").textContent = "연결 대기 / 수신 오류";
        $("connection").className = "danger";
        $("notice").textContent = error.message + " · 게임을 실행하고 서버의 --data 경로를 확인해주세요. 기존 데이터는 보관해요.";
    } finally { setTimeout(poll, 1000); }
}
poll();

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$ui = Get-Content -LiteralPath (Join-Path $root 'SimpleGame/UIActors.cpp') -Raw -Encoding UTF8
$game = Get-Content -LiteralPath (Join-Path $root 'SimpleGame/Game.h') -Raw -Encoding UTF8
$app = Get-Content -LiteralPath (Join-Path $root 'SimpleGame/SimpleGame.cpp') -Raw -Encoding UTF8
if ($app -notmatch "if\s*\(renderer\s*&&\s*!game\.showSociety\s*&&\s*\(key == '\[' \|\| key == '\]'\)\)")
{
    throw 'Exposure hotkeys must not swallow resident notebook page keys.'
}
$drawing = Get-Content -LiteralPath (Join-Path $root 'SimpleGame/SceneDrawing.cpp') -Raw -Encoding UTF8
$world = Get-Content -LiteralPath (Join-Path $root 'SimpleGame/WorldActors.cpp') -Raw -Encoding UTF8
$scene = Get-Content -LiteralPath (Join-Path $root 'SimpleGame/GameScene.cpp') -Raw -Encoding UTF8
$sceneTests = Get-Content -LiteralPath (Join-Path $root 'SimpleGame/SceneGraphTests.cpp') -Raw -Encoding UTF8

# Source-contract checks only. No compilation, window creation, screenshots or game execution.
if (!$sceneTests.Contains('#include "UIActors.h"')) { throw 'WorldLabelsActor test needs its declaring header.' }
if (!$ui.Contains('WorldPresentation::PlaceLabel') -or !$drawing.Contains('renderer->Project3D'))
{
    throw 'World labels must pack and use the same perspective camera as world meshes.'
}
foreach ($shared in @('UIStyle::Text', 'UIStyle::Meter', 'UIStyle::Nameplate'))
{
    if (!$ui.Contains($shared) -or !$drawing.Contains($shared)) { throw "Shared world/HUD style missing: $shared" }
}
if (!$scene.Contains('labels.layer = RenderLayer::HUD') -or !$ui.Contains('void WorldLabelsActor::Draw'))
{
    throw 'World labels must draw in the post-composite UI pass.'
}
foreach ($legacy in @('renderer->Text(p.x - 82', '40.f * state.body.hp', '44 * e.hp / 60.f'))
{
    if ($world.Contains($legacy)) { throw "Post-processed legacy world label returned: $legacy" }
}
foreach ($binding in @('c.renderer->Shape3D', 'c.renderer->Human3D', 'c.renderer->Building3D', 'w = shape.w'))
{
    if (!$world.Contains($binding)) { throw "3D world/collision binding missing: $binding" }
}
if ($world -match '->Image\(' -or !$scene.Contains('BeginWorld3D') -or !$scene.Contains('EndWorld3D'))
{
    throw 'World actors must render meshes in the 3D pass, not sprite billboards.'
}
if ($world.Contains('b.w * .30f') -or $world.Contains('paint.Ring(base +'))
{
    throw 'Repeated spherical roofs or glowing avenue circles returned.'
}
$panelEnum = [regex]::Match($game, '(?s)enum class Panel\s*\{([^}]+)\}').Groups[1].Value
foreach ($name in ($panelEnum -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ }))
{
    if ($ui -notmatch ('Panel::' + [regex]::Escape($name) + '\b'))
    {
        throw "UI path missing for panel: $name"
    }
}
foreach ($helper in @('Sheet', 'Command', 'Card', 'Key', 'Meter', 'Portrait', 'Fade', 'Seal'))
{
    if ($ui -notmatch ('void\s+' + $helper + '\(')) { throw "Shared UI helper missing: $helper" }
}
$hud = [regex]::Match($ui, '(?s)void HUDActor::Draw.*?(?=void PanelActor::Draw)').Value
$map = [regex]::Match($ui, '(?s)void MinimapActor::Draw.*?(?=void HUDActor::Draw)').Value
if (!$map.Contains('game.dashDirection : game.player.facing') -or !$map.Contains('r->Quad(arrowPoint(8, 0)'))
{
    throw 'The player marker must rotate with movement and the active dash.'
}
foreach ($asset in @('arrival', 'counter', 'relay', 'archive', 'signal', 'evade', 'reticle', 'logbook'))
{
    if (!(Test-Path -LiteralPath (Join-Path $root "SimpleGame/Assets/UI/$asset.png")) -or
        !$app.Contains(('L"{0}.png"' -f $asset)) -or !$ui.Contains("context.$asset"))
    {
        throw "Missing interface artwork or runtime binding: $asset"
    }
}
$headlines = [regex]::Match($app, '(?s)const wchar_t\* headlines\[\] = \{([^}]+)\}').Groups[1].Value
$marks = [regex]::Matches($headlines, 'L"([^"]+)"')
if ($marks.Count -lt 17) { throw 'Missing printed screen titles.' }
for ($i = 0; $i -lt $marks.Count; ++$i)
{
    $file = 'SimpleGame/Assets/UI/press-{0:D2}.png' -f $i
    if (!(Test-Path (Join-Path $root $file)) -or !$ui.Contains($marks[$i].Groups[1].Value))
    { throw "Unbound printed title: $file" }
}
if ($hud -match 'Card\(r, 32, 32|Card\(r, 32, 588|Card\(r, 965, 554')
{
    throw 'Large permanent HUD dashboard cards returned.'
}
foreach ($contract in @('Text(r, 43, 62, objective', 'g.chapter.rune != LetterChapter::Rune::None', 'g.dashCooldown / 1.1f', 'npc->name', 'std::clamp(g.messageTime'))
{
    if (!$hud.Contains($contract)) { throw "In-game HUD contract missing: $contract" }
}
if ($ui -notmatch 'bool enabled = true' -or $ui -notmatch 'true, 488, g.player.trades < 3')
{
    throw 'Trade commands must distinguish primary styling from eligibility.'
}
if ($ui -notmatch 'Card\(r, 32, 276, 360, 251\)' -or $hud -notmatch 'Card\(r, 875, 229, 373, 264\)')
{
    throw 'Performance and post-processing settings need separate screen anchors.'
}
if ($ui.Contains('REVERIE  /  '))
{
    throw 'Document-style generic menu header/copy returned.'
}
if ($ui -match 'hudOrnament|PanelBox|Scrim|Diamond')
{
    throw 'Legacy HUD ornament/overlapping style path returned.'
}
$columns = [regex]::Match($ui, 'const float columns\[\] = \{([^}]+)\}').Groups[1].Value -split ','
if ($columns.Count -ne 7) { throw 'Resident table needs seven aligned columns.' }
if (!$ui.Contains('compact ? 4 : 7') -or !$ui.Contains('g.NearestResident(130)') -or !$ui.Contains('const auto prompt = g.Prompt();'))
{
    throw 'Compact notebook or per-key interaction target contract missing.'
}
for ($i = 1; $i -lt $columns.Count; $i++)
{
    if ([float]$columns[$i] -le [float]$columns[$i - 1]) { throw 'Resident columns overlap or reverse.' }
}
if ($app -notmatch 'WriteConsoleW\(logConsole,' -or $app -notmatch 'CreateFileW\(L"CONOUT\$"')
{
    throw 'Profiling must use an owned console handle, not a CRT-dependent standard handle.'
}
if ($app.IndexOf('CreateFileW(L"CONOUT$"') -lt $app.IndexOf('freopen_s(&errors'))
{
    throw 'Create the native sink after CRT rebinding to avoid stale-handle reuse.'
}
if ($app.Contains('콘솔 출력 스트림을 연결하지 못했어.') -or $app.Contains('Render log console write failed.'))
{
    throw 'Blocking console error popups returned.'
}
Write-Output 'PASS: UI state coverage, shared components, resident columns and console source contracts. Static checks only.'

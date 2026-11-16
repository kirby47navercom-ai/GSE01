$ErrorActionPreference = 'Stop'
$result = @(& "$PSScriptRoot/Summarize-RenderProfile.ps1" -Path "$PSScriptRoot/fixtures/render-profile.csv" -SkipFrames 0)
$batched = @($result | Where-Object { $_.Samples -eq 2 })
if ($result.Count -ne 2 -or $batched.Count -ne 1 -or $batched[0].EffectiveFPS -ne 50 -or
    $batched[0].MeanDrawCalls -ne 4 -or $batched[0].P95Ms -ne 30 -or
    $batched[0].TextMisses -ne 2 -or ($result | Where-Object { $_.CounterMismatches -ne 0 }))
{
    throw 'Render profile summary regression failed.'
}
Write-Output 'PASS: mode grouping, first-frame exclusion, effective FPS, percentile and counter invariants.'

$letter = @(& "$PSScriptRoot/Summarize-RenderProfile.ps1" -Path "$PSScriptRoot/fixtures/render-profile-letter.csv" -SkipFrames 0)
$shop = @($letter | Where-Object { $_.Samples -eq 2 })
if ($letter.Count -ne 2 -or $shop.Count -ne 1 -or $shop[0].MeanUpdateMs -ne 2 -or $shop[0].MeanMonitorMs -ne .5 -or
    $shop[0].MeanSubmitMs -ne 3 -or $shop[0].MeanSwapMs -ne .5 -or $shop[0].MeanPreviousLogMs -ne .3)
{
    throw 'Letter chapter profiling columns or route grouping regression.'
}
Write-Output 'PASS: chapter-route grouping and split CPU/monitor/swap costs.'

param(
    [Parameter(Mandatory = $true)]
    [string[]]$Path,
    [int]$SkipFrames = 120
)

$ErrorActionPreference = 'Stop'
$culture = [Globalization.CultureInfo]::InvariantCulture

foreach ($file in $Path)
{
    $rows = @(Import-Csv -LiteralPath $file | Where-Object {
        [long]$_.frame -gt $SkipFrames -and $_.fps -ne ''
    })
    if (!$rows.Count)
    {
        Write-Warning "No samples after warmup: $file"
        continue
    }
    # Movement and scene changes still require controlled captures.
    $groups = $rows | Group-Object batching, console_log, post_enabled, bloom, edge_blur, panel, seed, window_width, window_height, debug_overlay, character_art, exposure
    foreach ($group in $groups)
    {
        $frameMs = @($group.Group | ForEach-Object { [double]::Parse($_.frame_ms, $culture) } | Sort-Object)
        $draws = @($group.Group | ForEach-Object { [long]$_.draw_calls })
        $sumMs = ($frameMs | Measure-Object -Sum).Sum
        $badTotals = @($group.Group | Where-Object {
            [long]$_.draw_calls -ne ([long]$_.world + [long]$_.post + [long]$_.ui) -or
            ([long]$_.world + [long]$_.ui) -ne ([long]$_.material_breaks + [long]$_.capacity_breaks + [long]$_.explicit_flushes + [long]$_.immediate_flushes)
        }).Count
        if ($sumMs -le 0) { throw "Invalid frame duration: $file" }
        [pscustomobject]@{
            File = $file
            Modes = $group.Name
            Samples = $frameMs.Count
            EffectiveFPS = [math]::Round(1000 * $frameMs.Count / $sumMs, 2)
            MedianMs = $frameMs[[int][math]::Floor(($frameMs.Count - 1) / 2)]
            P95Ms = $frameMs[[int][math]::Ceiling(.95 * $frameMs.Count) - 1]
            P99Ms = $frameMs[[int][math]::Ceiling(.99 * $frameMs.Count) - 1]
            MeanDrawCalls = [math]::Round(($draws | Measure-Object -Average).Average, 2)
            MaxDrawCalls = ($draws | Measure-Object -Maximum).Maximum
            MeshCreates = ($group.Group | ForEach-Object { [long]$_.mesh_creates } | Measure-Object -Sum).Sum
            TextMisses = ($group.Group | ForEach-Object { [long]$_.text_misses } | Measure-Object -Sum).Sum
            CounterMismatches = $badTotals
        }
    }
}

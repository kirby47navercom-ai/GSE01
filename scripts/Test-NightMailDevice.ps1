param([string]$Game = (Join-Path $PSScriptRoot 'SimpleGame.exe'), [switch]$Quality)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $Game).Path
$testArgs = @('--paced-playtest','--profile','--1080p','--seed','424242')
if (!$Quality) { $testArgs += '--performance' }
$log = Join-Path ([IO.Path]::GetTempPath()) ("nightmail-start-" + [guid]::NewGuid() + ".txt")
$process = Start-Process -FilePath $exe -ArgumentList $testArgs -WorkingDirectory (Split-Path $exe) -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput $log
if ($process.ExitCode -ne 0) { throw "Playtest exited $($process.ExitCode): $log" }
$line = Get-Content -LiteralPath $log -Encoding UTF8 | Where-Object { $_ -like 'Playtest: *' } | Select-Object -First 1
if (!$line) { throw "No output directory in $log" }
$path = $line.Substring(10).Trim('"')
$budget = Import-Csv (Join-Path $path 'budget-120.csv')
if ($budget.Count -ne 5) { throw "Incomplete measurements: $path" }
Get-ChildItem $path -Filter 'render-*.txt' | Get-Content | Select-String '^GL_RENDERER=|^GL_VERSION=' | ForEach-Object { $_.Line }
$budget | Format-Table | Out-Host
Write-Output "Results: $path"

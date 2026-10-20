param(
    [string]$DataPath = '',
    [ValidateRange(1024,65535)][int]$Port = 8765
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (!$DataPath)
{
    $DataPath = Join-Path $root 'bin/x64/Debug/Logs/monitor-state.json'
}
$python = Get-Command python -ErrorAction SilentlyContinue
if (!$python) { $python = Get-Command py -ErrorAction SilentlyContinue }
if (!$python) { throw 'Python 3가 필요해요. 설치 후 다시 실행해주세요.' }
Write-Output "브라우저에서 http://127.0.0.1:$Port 를 열어주세요. 종료: Ctrl+C"
& $python.Source (Join-Path $root 'tools/monitor/server.py') --data $DataPath --port $Port

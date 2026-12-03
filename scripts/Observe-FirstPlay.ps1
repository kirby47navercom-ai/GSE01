param([string]$Game = (Join-Path $PSScriptRoot '../bin/x64/Release/SimpleGame.exe'))
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $Game).Path
$folder = Split-Path $exe
if (Test-Path (Join-Path $folder 'Saves')) { throw 'Use a freshly extracted test copy so existing slots stay private.' }
$result = Join-Path $env:TEMP ("NightMail-first-play-" + [guid]::NewGuid() + ".csv")
$clock = [Diagnostics.Stopwatch]::StartNew()
$process = Start-Process -FilePath $exe -WorkingDirectory $folder -PassThru
Write-Host '관찰자 전용. 참가자에게 조작이나 정답을 알려주지 마세요. 이름이나 개인정보는 기록하지 마세요.'
foreach ($event in '첫 편지를 받음','경로 선택과 그 이유','첫 사망 또는 보스 격파','다음 시도에서 달라진 행동','첫 배달과 다음 목표 이해','막힌 위치 또는 중단 이유') {
    $note = Read-Host "$event (관찰하면 입력, 관찰 못 했으면 빈칸)"
    [pscustomobject]@{seconds=[int]$clock.Elapsed.TotalSeconds;event=$event;observation=$note} |
        Export-Csv -LiteralPath $result -Append -NoTypeInformation -Encoding utf8
}
Write-Host "관찰 기록 $result"

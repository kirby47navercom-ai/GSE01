param([string]$Output = (Join-Path $PSScriptRoot '../bin/NightMail-Windows-x64.zip'))
$ErrorActionPreference = 'Stop'
$release = (Resolve-Path (Join-Path $PSScriptRoot '../bin/x64/Release')).Path
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$crt = Get-ChildItem (Join-Path $vs 'VC/Redist/MSVC') -Directory |
    Where-Object { $_.Name -match '^\d+\.\d+\.\d+$' } | Sort-Object { [version]$_.Name } -Descending |
    ForEach-Object { Join-Path $_.FullName 'x64/Microsoft.VC143.CRT' } | Where-Object { Test-Path $_ } | Select-Object -First 1
if (!$crt) { throw 'Visual C++ x64 redistributable DLLs missing.' }
$temp = [IO.Path]::GetTempPath()
$stage = Join-Path $temp ('NightMail-package-' + [guid]::NewGuid())
New-Item -ItemType Directory $stage | Out-Null
try {
    foreach ($item in 'SimpleGame.exe','glew32.dll','Assets','Shaders','Licenses') {
        Copy-Item -LiteralPath (Join-Path $release $item) -Destination $stage -Recurse
    }
    Copy-Item "$crt/*.dll" $stage
    Copy-Item (Join-Path $PSScriptRoot 'Observe-FirstPlay.ps1') $stage
    Copy-Item (Join-Path $PSScriptRoot 'Test-NightMailDevice.ps1') $stage
    foreach ($asset in 'Audio/exploration.mp3','Audio/sentinel.mp3','Audio/windup.wav','UI/radar.png','Models/LICENSES.md') {
        if (!(Test-Path (Join-Path "$stage/Assets" $asset))) { throw "Missing $asset" }
    }
    $target = [IO.Path]::GetFullPath($Output)
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
    Add-Type -AssemblyName System.IO.Compression.FileSystem

    $zip = Join-Path (Split-Path $target) ([guid]::NewGuid().ToString() + '.zip')
    [IO.Compression.ZipFile]::CreateFromDirectory($stage,$zip)
    Move-Item -LiteralPath $zip -Destination $target -Force
    Write-Output $target
} finally {
    if ((Split-Path (Resolve-Path $stage).Path) -eq $temp.TrimEnd('\')) { Remove-Item -LiteralPath $stage -Recurse -Force }
}

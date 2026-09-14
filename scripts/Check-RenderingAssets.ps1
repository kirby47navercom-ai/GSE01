$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$projectPath = Join-Path (Split-Path $PSScriptRoot -Parent) 'SimpleGame'
[xml]$project = Get-Content -LiteralPath (Join-Path $projectPath 'SimpleGame.vcxproj') -Raw -Encoding UTF8
[xml]$filters = Get-Content -LiteralPath (Join-Path $projectPath 'SimpleGame.vcxproj.filters') -Raw -Encoding UTF8
$assets = @('heroine.png')
$shaders = @('SolidRect.vs', 'SolidRect.fs', 'Fullscreen.vs', 'PostFilter.fs', 'PostComposite.fs')

foreach ($relative in @($assets | ForEach-Object { "Assets\$_" }) + @($shaders | ForEach-Object { "Shaders\$_" }))
{
    if (!(Test-Path -LiteralPath (Join-Path $projectPath $relative)))
    {
        throw "Missing: $relative"
    }

    if ($relative -notin @($project.Project.ItemGroup.None.Include))
    {
        throw "Not in project: $relative"
    }

    if ($relative -notin @($filters.Project.ItemGroup.None.Include))
    {
        throw "Not in filters: $relative"
    }
}

# Keep every project-owned shader external and make deployment omissions visible without starting OpenGL.
foreach ($shader in $shaders)
{
    $shaderSource = Get-Content -LiteralPath (Join-Path $projectPath "Shaders\$shader") -Raw -Encoding UTF8
    if ($shaderSource -notmatch '^\s*#version 330 core' -or $shaderSource -notmatch '\bvoid\s+main\s*\(')
    {
        throw "Missing GLSL version or entry point: $shader"
    }
}

$ownedSources = Get-ChildItem -LiteralPath $projectPath -File | Where-Object { $_.Extension -in @('.cpp', '.h') }
foreach ($source in $ownedSources)
{
    if ((Get-Content -LiteralPath $source.FullName -Raw -Encoding UTF8) -match '#version\s+\d+')
    {
        throw "Embedded GLSL must be moved to Shaders/*.vs or *.fs: $($source.Name)"
    }
}

$rendererSource = Get-Content -LiteralPath (Join-Path $projectPath 'Renderer.cpp') -Raw -Encoding UTF8
foreach ($shaderLink in [regex]::Matches($rendererSource, 'Link\(directory, L"([^"]+\.vs)", L"([^"]+\.fs)"\)'))
{
    foreach ($name in @($shaderLink.Groups[1].Value, $shaderLink.Groups[2].Value))
    {
        if ($name -notin $shaders)
        {
            throw "Runtime shader missing from checks/project manifest: $name"
        }
    }
}

$copyPattern = [string]$project.Project.Target.ItemGroup.PrototypeShaders.Include
if (!$copyPattern.Contains('Shaders\*.vs') -or !$copyPattern.Contains('Shaders\*.fs'))
{
    throw 'Runtime shader deployment must include both *.vs and *.fs.'
}

foreach ($asset in $assets)
{
    $bitmap = [System.Drawing.Bitmap]::new((Join-Path $projectPath "Assets\$asset"))

    try
    {
        $minAlpha = 255
        $maxAlpha = 0

        for ($y = 0; $y -lt $bitmap.Height; $y += 16)
        {
            for ($x = 0; $x -lt $bitmap.Width; $x += 16)
            {
                $alpha = $bitmap.GetPixel($x, $y).A
                $minAlpha = [Math]::Min($minAlpha, $alpha)
                $maxAlpha = [Math]::Max($maxAlpha, $alpha)
            }
        }

        if ($maxAlpha -lt 240)
        {
            throw "No opaque subject pixels: $asset"
        }

        if ($minAlpha -ne 0 -or $bitmap.GetPixel(0, 0).A -ne 0)
        {
            throw "Expected transparent sprite, got opaque background: $asset"
        }

        Write-Output "$asset : $($bitmap.Width)x$($bitmap.Height), sampled alpha $minAlpha..$maxAlpha"
    }
    finally
    {
        $bitmap.Dispose()
    }
}

Write-Output 'PASS: PNG samples, external GLSL entry points, runtime shader links and project/copy references. No build or GPU validation performed.'

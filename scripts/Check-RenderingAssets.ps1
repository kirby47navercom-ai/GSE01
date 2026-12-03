$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$projectPath = Join-Path (Split-Path $PSScriptRoot -Parent) 'SimpleGame'
[xml]$project = Get-Content -LiteralPath (Join-Path $projectPath 'SimpleGame.vcxproj') -Raw -Encoding UTF8
[xml]$filters = Get-Content -LiteralPath (Join-Path $projectPath 'SimpleGame.vcxproj.filters') -Raw -Encoding UTF8
$assets = @('heroine.png', 'nightmare-hunter.png', 'resident-hunter.png', 'resident-raider.png', 'resident-merchant.png', 'resident-seeker.png', 'reverie-hotel.png', 'reverie-arcade.png', 'reverie-fountain.png', 'reverie-cache.png')
$shaders = @('SolidRect.vs', 'SolidRect.fs', 'Fullscreen.vs', 'PostFilter.fs', 'PostComposite.fs', 'WorldLit.vs', 'WorldLit.fs', 'WorldShadow.vs', 'WorldShadow.fs')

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
$rendererSource += Get-Content -LiteralPath (Join-Path $projectPath 'WorldRenderer.cpp') -Raw -Encoding UTF8
foreach ($shaderLink in [regex]::Matches($rendererSource, 'Link(?:Shaders)?\(directory,\s*L"([^"]+\.vs)",\s*L"([^"]+\.fs)"\)'))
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
    if ('$(ProjectDir)Assets\' + $asset -notin @($project.Project.Target.ItemGroup.PrototypeArt.Include))
    {
        throw "Runtime copy missing: $asset"
    }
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

$startupSource = Get-Content -LiteralPath (Join-Path $projectPath 'SimpleGame.cpp') -Raw -Encoding UTF8
if (!$startupSource.Contains('Is3DReady()') -or !$startupSource.Contains('glfwWindowHint(GLFW_DEPTH_BITS, 24)'))
{
    throw '3D renderer initialization gate/depth buffer missing.'
}
foreach ($role in @('hunter', 'raider', 'merchant', 'seeker'))
{
    if (!$startupSource.Contains("resident-$role.png"))
    {
        throw "Resident art not loaded at startup: $role"
    }
}
$worldSource = Get-Content -LiteralPath (Join-Path $projectPath 'WorldActors.cpp') -Raw -Encoding UTF8
$personSource = Get-Content -LiteralPath (Join-Path $projectPath 'SceneDrawing.cpp') -Raw -Encoding UTF8
if (!$worldSource.Contains('c.residentSprites[static_cast<size_t>(state.job)]') -or !$personSource.Contains('renderer->Human3D') -or !$personSource.Contains('residentSprites[3]'))
{
    throw 'Resident/citizen mesh path or menu portrait binding is missing.'
}
Write-Output 'PASS: PNG alpha, resident/citizen mesh bindings, external shaders and deployment. No GPU validation performed.'
foreach ($name in @('female.model', 'male.model', 'hotel.model', 'female.skin', 'male.skin', 'female.anim', 'male.anim', 'LICENSES.md'))
{
    if (!(Test-Path -LiteralPath (Join-Path $projectPath "Assets/Models/$name"))) { throw "Missing runtime model: $name" }
}
$modelCopy = [string]$project.Project.Target.ItemGroup.PrototypeModels.Include
if (!$modelCopy.Contains('*.model') -or !$modelCopy.Contains('*.png') -or !$modelCopy.Contains('LICENSES.md') -or !$modelCopy.Contains('*.skin') -or !$modelCopy.Contains('*.anim'))
{
    throw 'Runtime model, texture or license deployment missing.'
}
if (!$rendererSource.Contains('LoadCharacterModel') -or !$rendererSource.Contains('DrawPeople'))
{
    throw 'Reference model loading/instancing missing.'
}
if (!$rendererSource.Contains('owner.LoadSprite(directory / part.texture, false)') -or !$rendererSource.Contains('FindTextureRegion(rgba, w, h, trim)'))
{
    throw 'UV-mapped model textures must preserve their full canvas, including fully transparent textures.'
}
Write-Output 'PASS: reference model files, cached renderer path, texture and license deployment.'
if (!$rendererSource.Contains('LoadCharacterRig') -or !$rendererSource.Contains('CharacterFrames(clip, phase)'))
{
    throw 'Rig loading or per-instance animation selection missing.'
}
foreach ($vertexShader in @('WorldLit.vs', 'WorldShadow.vs'))
{
    $shader = Get-Content -LiteralPath (Join-Path $projectPath "Shaders/$vertexShader") -Raw -Encoding UTF8
    if (!$shader.Contains('u_Skinned') -or !$shader.Contains('texelFetch(u_Poses') -or !$shader.Contains('a_Animation'))
    {
        throw "Skeletal animation missing from $vertexShader"
    }
}
Write-Output 'PASS: rig/animation deployment and matching lit/shadow skinning source contracts.'

$glbCopy = [string]$project.Project.Target.ItemGroup.GltfRuntimeModels.Include
if (!$glbCopy.Contains('Models\**\*.glb') -or !$glbCopy.Contains('Models\**\*.json'))
{
    throw 'Recursive GLB and catalog/rig JSON deployment missing.'
}
foreach ($source in @('GltfAsset.cpp', 'ModelCatalog.cpp', 'WorldModelAssets.cpp', 'ModelAssetTests.cpp'))
{
    if ($source -notin @($project.Project.ItemGroup.ClCompile.Include))
    {
        throw "Asset loader source not in project: $source"
    }
}
$assetSource = Get-Content -LiteralPath (Join-Path $projectPath 'WorldModelAssets.cpp') -Raw -Encoding UTF8
if (!$assetSource.Contains('Assets::LoadGlb') -or !$assetSource.Contains('Assets::BakePoses') -or
    !$assetSource.Contains('CanAssemble') -or !$assetSource.Contains('sharedRig'))
{
    throw 'GLB loading, animation baking or common-rig assembly source contract missing.'
}
Write-Output 'PASS: GLB loader source/deployment contracts. No build, GPU or runtime check performed.'

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$gameDir = Join-Path $root 'SimpleGame'
$vendorDir = Join-Path $gameDir 'Dependencies/GLFW'
[xml]$gameProject = Get-Content -LiteralPath (Join-Path $gameDir 'SimpleGame.vcxproj') -Raw -Encoding UTF8
[xml]$glfwProject = Get-Content -LiteralPath (Join-Path $vendorDir 'GLFW.vcxproj') -Raw -Encoding UTF8
$app = Get-Content -LiteralPath (Join-Path $gameDir 'SimpleGame.cpp') -Raw -Encoding UTF8
$projectText = $gameProject.OuterXml
$vendorText = $glfwProject.OuterXml
$solution = Get-Content -LiteralPath (Join-Path $root 'SimpleGame.sln') -Raw -Encoding UTF8
$cmake = Get-Content -LiteralPath (Join-Path $vendorDir 'glfw-3.5.1/src/CMakeLists.txt') -Raw -Encoding UTF8

# Source/configuration checks only: does not invoke a compiler or initialize a window.
if ($app -match '\bglut\w*\s*\(' -or $projectText -match 'freeglut\.(lib|dll)')
{
    throw 'Active application still depends on FreeGLUT.'
}
$references = @($gameProject.Project.ItemGroup.ProjectReference | Where-Object { $_.Include -eq 'Dependencies\GLFW\GLFW.vcxproj' })
if ($references.Count -ne 1 -or $references[0].LinkLibraryDependencies -ne 'true')
{
    throw 'Game must build and link the vendored GLFW project.'
}
foreach ($config in @('Debug|Win32', 'Release|Win32', 'Debug|x64', 'Release|x64'))
{
    if ($config -notin @($glfwProject.Project.ItemGroup.ProjectConfiguration.Include)) { throw "Missing configuration: $config" }
}
foreach ($config in @('Debug|x86', 'Release|x86', 'Debug|x64', 'Release|x64'))
{
    if (!$solution.Contains("{E02836CF-841C-40E2-81B4-87902D52F011}.$config.Build.0")) { throw "Missing solution mapping: $config" }
}
if ($vendorText -notmatch '<ConfigurationType>StaticLibrary</ConfigurationType>' -or
    $vendorText -match 'GLFW_DLL|_GLFW_BUILD_DLL|GLFW_INCLUDE_NONE') { throw 'GLFW must compile as a static library with no client header macros.' }
if ($vendorText -notmatch 'MultiThreadedDebugDLL' -or $vendorText -notmatch 'MultiThreadedDLL') { throw 'CRT configuration missing.' }
$sources = @($glfwProject.Project.ItemGroup.ClCompile.Include | Where-Object { $_ })
if ($sources.Count -ne 21) { throw 'Expected 21 upstream common/null/Win32 C sources; recheck upstream CMake.' }
foreach ($source in $sources)
{
    if (!(Test-Path -LiteralPath (Join-Path $vendorDir $source))) { throw "Missing vendored source: $source" }
    if (!$cmake.Contains([IO.Path]::GetFileName($source))) { throw "Source not declared upstream: $source" }
}
if (@(Get-ChildItem -LiteralPath (Join-Path $vendorDir 'glfw-3.5.1') -File -Recurse).Count -ne 159)
{
    throw 'Vendored release file count differs; check accidental omission or build output.'
}
if (!(Test-Path -LiteralPath (Join-Path $vendorDir 'glfw-3.5.1/LICENSE.md')) -or !$projectText.Contains('Licenses\GLFW-LICENSE.md'))
{
    throw 'GLFW license or runtime license copy is missing.'
}
foreach ($contract in @('glfwSetFramebufferSizeCallback', 'glfwSetWindowFocusCallback', 'glfwSetWindowIconifyCallback',
    'glfwSwapInterval(options.swapInterval)', 'glfwWaitEventsTimeout((std::max)(.001, wait))', 'timeBeginPeriod(1)',
    'timeEndPeriod(1)', 'std::chrono::milliseconds(8)', 'scene->Update(1.f / 60)', 'windowWidth > 0 && windowHeight > 0'))
{
    if (!$app.Contains($contract)) { throw "Missing window-loop contract: $contract" }
}
if ($app.IndexOf('renderer.reset();') -gt $app.IndexOf('glfwDestroyWindow(window)')) { throw 'GPU resources must be released before destroying the context.' }
if ($app.IndexOf('"--self-test"') -gt $app.IndexOf('glfwInit()')) { throw 'Headless self-tests must remain before GLFW initialization.' }
if ($projectText -match '[A-Z]:\\Users\\') { throw 'Machine-local path in application project.' }
Write-Output 'PASS: static GLFW wiring, four configurations, 21 C sources, complete release, license, input/lifecycle and frame-loop contracts.'
Write-Output 'Not a build, runtime or FPS validation.'

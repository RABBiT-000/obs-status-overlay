# Builds obs-status-overlay for OBS Studio (Windows x64) by dropping the sources into the official
# obs-plugintemplate, which downloads the matching OBS libraries and Qt automatically.
# Needs: Visual Studio 2022 (Desktop C++), CMake 3.28+, Git.   Run:  pwsh ./build-windows.ps1
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$tpl  = Join-Path $root 'build\obs-plugintemplate'
$utf8 = New-Object System.Text.UTF8Encoding($false)

if (-not (Test-Path $tpl)) {
    git clone --depth 1 https://github.com/obsproject/obs-plugintemplate.git $tpl
    if ($LASTEXITCODE) { throw 'git clone failed' }
}

Copy-Item "$root\src\*" "$tpl\src\" -Force
Remove-Item "$tpl\src\plugin-main.c" -ErrorAction SilentlyContinue

$cm = Join-Path $tpl 'CMakeLists.txt'
$text = [IO.File]::ReadAllText($cm)
if ($text -notmatch 'src/plugin-main\.c') { throw 'Template CMakeLists.txt changed: add src/*.cpp to target_sources manually.' }
$text = $text -replace 'src/plugin-main\.c', 'src/plugin-main.cpp src/overlay.cpp src/settings.cpp'
[IO.File]::WriteAllText($cm, $text, $utf8)

$bs = Join-Path $tpl 'buildspec.json'
$json = [IO.File]::ReadAllText($bs) -replace '"name":\s*"plugin-template"', '"name": "obs-status-overlay"'
[IO.File]::WriteAllText($bs, $json, $utf8)

Push-Location $tpl
try {
    cmake --preset windows-x64 -DENABLE_FRONTEND_API=ON -DENABLE_QT=ON -DCMAKE_COMPILE_WARNING_AS_ERROR=OFF
    if ($LASTEXITCODE) { throw 'cmake configure failed' }
    cmake --build --preset windows-x64 --config RelWithDebInfo
    if ($LASTEXITCODE) { throw 'build failed' }
    $out = Join-Path $root 'dist\obs-status-overlay'
    if (Test-Path $out) { Remove-Item $out -Recurse -Force }
    cmake --install build_x64 --config RelWithDebInfo --prefix $out
    if ($LASTEXITCODE) { throw 'install failed' }
} finally { Pop-Location }

$dll = Get-ChildItem $out -Recurse -Filter 'obs-status-overlay.dll' | Select-Object -First 1
if (-not $dll) { throw 'DLL not found in install output' }
Compress-Archive -Path "$out\*" -DestinationPath (Join-Path $root 'dist\obs-status-overlay-windows-x64.zip') -Force
Write-Host "Built: $($dll.FullName)"

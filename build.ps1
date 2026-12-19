# Builds Simple Camera, runs its tests and packs a zip for Mod Organizer 2 into .\dist.
# Needs Visual Studio 2022 or newer with the "Desktop development with C++" workload.
# Everything that gets downloaded or built stays inside this folder.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio with the C++ workload was not found.' }
Import-Module (Join-Path $vs 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null

$env:VCPKG_ROOT = Join-Path $vs 'VC\vcpkg'
$env:VCPKG_DOWNLOADS = Join-Path $root '.vcpkg\downloads'
$env:VCPKG_DEFAULT_BINARY_CACHE = Join-Path $root '.vcpkg\binary-cache'
New-Item -ItemType Directory -Force $env:VCPKG_DOWNLOADS, $env:VCPKG_DEFAULT_BINARY_CACHE | Out-Null

$build = Join-Path $root 'build'
cmake -S $root -B $build -G Ninja `
	'-DCMAKE_BUILD_TYPE=Release' `
	"-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
	'-DVCPKG_TARGET_TRIPLET=x64-windows-static-md' `
	"-DVCPKG_INSTALLED_DIR=$root\.vcpkg\installed"
if ($LASTEXITCODE) { throw "Configure failed ($LASTEXITCODE)" }

cmake --build $build --target SimpleCamera LagFilterTests
if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }

ctest --test-dir $build --output-on-failure
if ($LASTEXITCODE) { throw "Tests failed ($LASTEXITCODE)" }

$version = [regex]::Match((Get-Content (Join-Path $root 'CMakeLists.txt') -Raw), 'project\(SimpleCamera VERSION ([\d.]+)').Groups[1].Value
$mod = Join-Path $root 'dist\Simple Camera'
$plugins = Join-Path $mod 'SKSE\Plugins'
if (Test-Path $mod) { Remove-Item -Recurse -Force $mod }
New-Item -ItemType Directory -Force $plugins | Out-Null
Copy-Item (Join-Path $build 'SimpleCamera.dll'), (Join-Path $root 'data\SimpleCamera.ini') $plugins

# Debug symbols stay out of the mod. Put the file next to the DLL to get function names in crash logs.
Copy-Item (Join-Path $build 'SimpleCamera.pdb') (Join-Path $root 'dist')

$zip = Join-Path $root "dist\Simple Camera $version.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
# Not Compress-Archive: in Windows PowerShell it writes backslashes into the zip.
& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $mod SKSE
if ($LASTEXITCODE) { throw "Packing failed ($LASTEXITCODE)" }
Write-Host "Done: $zip"

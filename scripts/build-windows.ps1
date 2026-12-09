<#
.SYNOPSIS
  Builds Twitch Multiview on Windows and creates a portable folder + zip (no Qt install needed to run).

.EXAMPLE
  # MSVC (recommended): Qt from the online installer, component "MSVC 2022 64-bit" + "Qt Multimedia"
  powershell -ExecutionPolicy Bypass -File scripts\build-windows.ps1 -QtDir C:\Qt\6.8.3\msvc2022_64

.EXAMPLE
  # MinGW: Qt "MinGW 13.1.0 64-bit" + Tools\mingw1310_64 (found automatically under C:\Qt\Tools)
  powershell -ExecutionPolicy Bypass -File scripts\build-windows.ps1 -QtDir C:\Qt\6.8.3\mingw_64

.NOTES
  Requirements: CMake >= 3.21 (bundled with Qt Creator / Visual Studio), Qt >= 6.5 with Qt Multimedia,
  and either Visual Studio 2022 (Desktop C++ workload) or the Qt MinGW toolchain.
  Ninja is used if found (Qt ships it in C:\Qt\Tools\Ninja).
#>
param(
    [string]$QtDir = $env:QT_DIR,
    [ValidateSet("Release", "RelWithDebInfo", "Debug")]
    [string]$Config = "Release",
    [string]$BuildDir = "",
    [switch]$NoZip
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = Join-Path $Root "build-windows" }

function Find-Qt {
    $candidates = @()
    foreach ($base in @("C:\Qt", "$env:USERPROFILE\Qt")) {
        if (Test-Path $base) {
            $candidates += Get-ChildItem $base -Directory -Filter "6.*" -ErrorAction SilentlyContinue |
                ForEach-Object { Get-ChildItem $_.FullName -Directory | Where-Object { $_.Name -match "msvc20\d\d_64|mingw_64" } }
        }
    }
    $best = $candidates | Sort-Object { [version]($_.Parent.Name) } -Descending | Select-Object -First 1
    if ($best) { return $best.FullName }
    return $null
}

if (-not $QtDir) { $QtDir = Find-Qt }
if (-not $QtDir -or -not (Test-Path "$QtDir\bin\windeployqt.exe")) {
    throw "Qt not found. Pass -QtDir C:\Qt\6.x.y\msvc2022_64 (or mingw_64)."
}
$QtDir = (Resolve-Path $QtDir).Path
$IsMinGW = $QtDir -match "mingw"
Write-Host "==> Qt: $QtDir ($(if ($IsMinGW) {'MinGW'} else {'MSVC'}))"

# ---- toolchain environment -------------------------------------------------
$QtRoot = Split-Path -Parent (Split-Path -Parent $QtDir)     # C:\Qt
$ninja = Get-Command ninja -ErrorAction SilentlyContinue
if (-not $ninja -and (Test-Path "$QtRoot\Tools\Ninja\ninja.exe")) {
    $env:PATH = "$QtRoot\Tools\Ninja;$env:PATH"; $ninja = $true
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue) -and (Test-Path "$QtRoot\Tools\CMake_64\bin\cmake.exe")) {
    $env:PATH = "$QtRoot\Tools\CMake_64\bin;$env:PATH"
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw "cmake not found in PATH" }

if ($IsMinGW) {
    if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) {
        $mingw = Get-ChildItem "$QtRoot\Tools" -Directory -Filter "mingw*_64" -ErrorAction SilentlyContinue |
            Sort-Object Name -Descending | Select-Object -First 1
        if (-not $mingw) { throw "MinGW toolchain not found (install Qt Tools > MinGW 64-bit)" }
        $env:PATH = "$($mingw.FullName)\bin;$env:PATH"
    }
    $Generator = if ($ninja) { "Ninja" } else { "MinGW Makefiles" }
} else {
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        # Import the VS 2022 x64 developer environment
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (-not (Test-Path $vswhere)) { throw "Visual Studio not found (vswhere.exe missing)" }
        $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw "Visual Studio with C++ tools not found" }
        $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars64.bat"
        Write-Host "==> Using MSVC environment: $vcvars"
        cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
            if ($_ -match "^([^=]+)=(.*)$") { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
        }
    }
    $Generator = if ($ninja) { "Ninja" } else { "Visual Studio 17 2022" }
}

# ---- configure & build -------------------------------------------------------
$cmakeArgs = @("-S", $Root, "-B", $BuildDir, "-G", $Generator, "-DCMAKE_PREFIX_PATH=$QtDir")
if ($Generator -like "Visual Studio*") { $cmakeArgs += @("-A", "x64") } else { $cmakeArgs += "-DCMAKE_BUILD_TYPE=$Config" }
Write-Host "==> Configure ($Generator)"
& cmake @cmakeArgs
if ($LASTEXITCODE) { throw "cmake configure failed" }
Write-Host "==> Build ($Config)"
& cmake --build $BuildDir --config $Config --parallel
if ($LASTEXITCODE) { throw "build failed" }

$exe = Get-ChildItem $BuildDir -Recurse -Filter "TwitchMultiview.exe" | Select-Object -First 1
$selftest = Get-ChildItem $BuildDir -Recurse -Filter "tmv_selftest.exe" | Select-Object -First 1
if (-not $exe) { throw "TwitchMultiview.exe not produced" }

# ---- deploy (portable folder) -------------------------------------------------
$version = (Select-String -Path "$Root\CMakeLists.txt" -Pattern "project\(TwitchMultiview VERSION ([0-9.]+)").Matches[0].Groups[1].Value
$name = "TwitchMultiview-$version-win64"
$distRoot = Join-Path $Root "dist"
$out = Join-Path $distRoot $name
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item $exe.FullName $out

$env:PATH = "$QtDir\bin;$env:PATH"
if ($selftest) {
    Write-Host "==> Self-test"
    & $selftest.FullName
    if ($LASTEXITCODE) { throw "self-test failed" }
}

Write-Host "==> windeployqt"
$mode = if ($Config -eq "Debug") { "--debug" } else { "--release" }
& "$QtDir\bin\windeployqt.exe" $mode --no-system-d3d-compiler --no-opengl-sw --translations ru `
    --compiler-runtime "$out\TwitchMultiview.exe"
if ($LASTEXITCODE) { throw "windeployqt failed" }

# Qt Multimedia's FFmpeg backend needs the FFmpeg DLLs shipped in Qt's bin folder.
Get-ChildItem "$QtDir\bin\*" -Include "avcodec*.dll", "avformat*.dll", "avutil*.dll", "swresample*.dll", "swscale*.dll" -File -ErrorAction SilentlyContinue |
    ForEach-Object { if (-not (Test-Path "$out\$($_.Name)")) { Copy-Item $_.FullName $out } }

if (-not $IsMinGW -and $env:VCToolsRedistDir) {
    # App-local MSVC runtime, so the user does not need the VC++ Redistributable.
    $crt = Get-ChildItem "$env:VCToolsRedistDir\x64" -Directory -Filter "Microsoft.VC*.CRT" | Select-Object -First 1
    if ($crt) { Copy-Item "$($crt.FullName)\*.dll" $out -Force }
    Remove-Item "$out\vc_redist*.exe" -ErrorAction SilentlyContinue
}

# Portable mode: settings and the downloaded Streamlink live in .\data next to the exe.
Set-Content -Path "$out\portable.txt" -Encoding UTF8 -Value @"
Portable mode: settings and Streamlink are stored in the 'data' folder next to TwitchMultiview.exe.
Delete this file to store them in %LOCALAPPDATA%\TwitchMultiview instead.
"@
Copy-Item "$Root\README.md" $out -ErrorAction SilentlyContinue
Copy-Item "$Root\README.ru.md" $out -ErrorAction SilentlyContinue

Write-Host "Portable folder: $out"
if (-not $NoZip) {
    $zip = "$out.zip"
    if (Test-Path $zip) { Remove-Item $zip }
    Compress-Archive -Path $out -DestinationPath $zip
    Write-Host "Zip: $zip"
}

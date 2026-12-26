<#
  build.ps1 - build (and optionally run) OpenPickleWars on Windows.

  .\build.ps1            build only
  .\build.ps1 -Run       build, then start the game
  .\build.ps1 -Clean     delete the build folder first (full rebuild)
  .\build.ps1 -Pak       rebuild data\pw.pak from the game files even if it exists
  .\build.ps1 -GameDir "C:\path\to\Pickle_Wars"   use a different game folder
  .\build.ps1 -Run -Viewer   build, then start the level viewer instead of the game
  .\build.ps1 -Package  build, then make dist\PickleWars.zip to give to others
                        (pickle.exe, the DLLs it needs, data\pw.pak)

  Needs: MSYS2 UCRT64 gcc + cmake + ninja + SDL2 on PATH, and Python.
#>
param(
    [switch]$Run,
    [switch]$Clean,
    [switch]$Pak,
    [switch]$Viewer,
    [switch]$Package,
    [string]$GameDir = "$PSScriptRoot\..\Pickle Wars\Pickle_Wars"
)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

function Fail($msg) {
    Write-Host "ERROR: $msg" -ForegroundColor Red
    exit 1
}

# --- check tools ------------------------------------------------------------
foreach ($tool in @("python", "cmake", "ninja", "gcc")) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        Fail "$tool not found on PATH (see README: MSYS2 UCRT64 setup)"
    }
}

# --- data pack ----------------------------------------------------------------
$pakStale = (Test-Path "data\pw.pak") -and
    ((Get-ChildItem "tools\*.py", "assets\lang\*\*.txt", "assets\*\*.png" -ErrorAction SilentlyContinue | Measure-Object -Property LastWriteTime -Maximum).Maximum -gt (Get-Item "data\pw.pak").LastWriteTime)
if ($pakStale) { Write-Host "== Pack tools or assets changed since data\pw.pak was built: rebuilding it" -ForegroundColor Yellow }
if ($Pak -or $pakStale -or -not (Test-Path "data\pw.pak")) {
    if (-not (Test-Path $GameDir)) {
        Fail "Game folder not found: $GameDir  (pass -GameDir `"C:\path\to\Pickle_Wars`")"
    }
    Write-Host "== Building data\pw.pak from $GameDir" -ForegroundColor Cyan
    python tools\build_pak.py "$GameDir" data\pw.pak
    if ($LASTEXITCODE -ne 0) { Fail "build_pak.py failed" }
}

# --- configure + build ------------------------------------------------------------
if ($Clean -and (Test-Path "build")) {
    Write-Host "== Removing build folder" -ForegroundColor Cyan
    Remove-Item -Recurse -Force "build"
}
if (-not (Test-Path "build\build.ninja")) {
    Write-Host "== Configuring" -ForegroundColor Cyan
    cmake -S . -B build -G Ninja
    if ($LASTEXITCODE -ne 0) { Fail "CMake configure failed" }
}
Write-Host "== Building" -ForegroundColor Cyan
cmake --build build
if ($LASTEXITCODE -ne 0) { Fail "Build failed" }
Write-Host "== Build OK" -ForegroundColor Green

# --- package -----------------------------------------------------------------------
if ($Package) {
    $dist = "dist\Pickle Wars"
    Write-Host "== Packaging $dist" -ForegroundColor Cyan
    if (Test-Path "dist") { Remove-Item -Recurse -Force "dist" }
    New-Item -ItemType Directory -Force "$dist\data" | Out-Null
    Copy-Item "build\pickle.exe" "$dist\Pickle Wars.exe"
    Copy-Item "build\SDL2.dll" $dist
    Copy-Item "data\pw.pak" "$dist\data"
    # the SoundFont for the music (falls back to the Windows MIDI synth without it)
    foreach ($f in @("data\GeneralUser-GS.sf2", "data\GeneralUser-GS-LICENSE.txt")) {
        if (Test-Path $f) { Copy-Item $f "$dist\data" }
    }
    # any MSYS2 DLLs the exe or SDL2.dll use (system DLLs are left out)
    $bin = Split-Path (Get-Command gcc).Source
    foreach ($f in @("build\pickle.exe", "build\SDL2.dll")) {
        foreach ($line in (objdump -p $f | Select-String "DLL Name: (.+)$")) {
            $dll = $line.Matches[0].Groups[1].Value.Trim()
            if ((Test-Path "$bin\$dll") -and -not (Test-Path "$dist\$dll")) { Copy-Item "$bin\$dll" $dist }
        }
    }
    Compress-Archive -Path $dist -DestinationPath "dist\PickleWars.zip" -Force
    Write-Host "== Made dist\PickleWars.zip: unzip it and double-click Pickle Wars.exe" -ForegroundColor Green
}

# --- run --------------------------------------------------------------------------
if ($Run) {
    Write-Host "== Running build\pickle.exe" -ForegroundColor Cyan
    if ($Viewer) { & ".\build\pickle.exe" --viewer "data\pw.pak" }
    else         { & ".\build\pickle.exe" "data\pw.pak" }
}

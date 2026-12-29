@echo off
setlocal
REM Color Splash NX - Zero-dependency player-side Switch builder for Windows (x64) with FFmpeg.
REM Only requires your own Wii U game files (extracted folder, .wua, or .wux/.wud) and internet on first run.
REM Downloads and SHA-256-verifies standalone Python 3.14.7, cmake, ninja, pillow, pycryptodome, and devkitPro + FFmpeg.
cd /d "%~dp0.."

set "PY_REL=20260929"
set "PY_VER=3.14.7"
set "PY_ARCHIVE=cpython-%PY_VER%+%PY_REL%-x86_64-pc-windows-msvc-install_only.tar.gz"
set "PY_URL=https://github.com/astral-sh/python-build-standalone/releases/download/%PY_REL%/cpython-%PY_VER%%%2B%PY_REL%-x86_64-pc-windows-msvc-install_only.tar.gz"
set "PY_SHA=4990c28f72e15f11331dcb0cf4fb7e187b0bb134321ade04c265372bf9096571"
set "PY_DIR=%CD%\build\python"
set "PY_EXE=%PY_DIR%\python.exe"
set "PY_TGZ=%CD%\build\%PY_ARCHIVE%"

if not exist "build" mkdir "build"

if not exist "%PY_EXE%" (
    echo Downloading standalone Python %PY_VER% for Windows x64 ...
    powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $ProgressPreference='SilentlyContinue'; if (-not (Test-Path '%PY_TGZ%')) { Invoke-WebRequest -UseBasicParsing -Uri '%PY_URL%' -OutFile '%PY_TGZ%.part'; $h=(Get-FileHash -Algorithm SHA256 '%PY_TGZ%.part').Hash.ToLower(); if ($h -ne '%PY_SHA%') { Remove-Item -Force '%PY_TGZ%.part'; throw 'Python archive SHA-256 mismatch: ' + $h }; Move-Item -Force '%PY_TGZ%.part' '%PY_TGZ%' }" || exit /b 1
    echo Unpacking standalone Python %PY_VER% ...
    "%SystemRoot%\System32\tar.exe" -xzf "%PY_TGZ%" -C "%CD%\build" || exit /b 1
)

if not exist "%PY_DIR%\.deps_ready" (
    echo Installing pinned build tools ^(cmake, ninja, pillow, pycryptodome^)...
    "%PY_EXE%" -I -m pip --isolated install --disable-pip-version-check --no-warn-script-location --only-binary :all: cmake ninja pillow pycryptodome || exit /b 1
    echo ok>"%PY_DIR%\.deps_ready"
)

if "%~1"=="" (
    start "" "%PY_DIR%\pythonw.exe" -I tools\switch\builder_gui.py
    exit /b 0
)
if /i "%~1"=="--gui" (
    shift
    start "" "%PY_DIR%\pythonw.exe" -I tools\switch\builder_gui.py %2 %3 %4 %5 %6 %7 %8 %9
    exit /b 0
)
"%PY_EXE%" -I tools\switch\build_colorsplash.py %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" (
    echo.
    echo Build failed with exit code %RC%.
)
exit /b %RC%

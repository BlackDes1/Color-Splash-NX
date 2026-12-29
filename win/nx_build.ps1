# nx_build.ps1 [ninja target] [jobs] [-Gen FOLDER] [-Out NAME]: the Switch build in the pinned container. Log: win\logs\nx_build.log
# -Gen: generated code from another folder of build (gen: the old slow form), compiled in a volume of its own; -Out: the .nro's name in build
param([string]$Target = 'wwhd_nro', [int]$Jobs = 6, [string]$Gen = 'gen10', [string]$Out = 'colorsplash-nx')
. "$PSScriptRoot\lib.ps1"
$ErrorActionPreference = 'Continue'
if (-not (Wait-Free)) { 'PC not free: no build'; exit 2 }
docker desktop start 2>$null | Out-Null
$cmd = "git config --global --add safe.directory /src; cmake -S /src -B /b -G Ninja -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake -DCMAKE_BUILD_TYPE=Release -DWWHD_RENDERER=DEKO3D -DWWHD_PGO=OFF -DWWHD_HOT_ORDER=OFF -DGEN_DIR=/src/build/$Gen '-DWWHD_NACP_NAME=Color Splash NX' -DWWHD_NRO_ICON=/src/local/icon.jpg && ninja -C /b -k 0 -j $Jobs $Target && cp wwhd.nro /src/build/$Out.nro"
# objects stay in a Docker volume: a Windows bind mount is slow for thousands of small files
docker run --rm -v "${Color}:/src" -v "colorsplash-nx-build$(if ($Gen -ne 'gen') { "-$Gen" }):/b" $Image bash -c "cd /b; $cmd" 2>&1 | ForEach-Object { "$_" } | Set-Content -Encoding utf8 "$PSScriptRoot\logs\nx_build.log"
$c = $LASTEXITCODE; "nx build $Target exit $c, $(Get-Date -Format s)"; exit $c

# pc_build.ps1 [--runtime-only]. Phase 1: builds Lumen for Windows in local\lumen, a copy (the original is never edited). Log: win\logs\pc_build.log
. "$PSScriptRoot\lib.ps1"
$L = "$Local\lumen"; $D = "$Local\dl"; New-Item -ItemType Directory -Force $D | Out-Null
if (-not (Test-Path "$L\tools\build_pmcs.py")) {
  robocopy "$Paper\Project-Lumen-Etherion-main" $L /E /XF 'pmcs-v*.exe' /NFL /NDL /NP /NJH | Out-Null
  if ($LASTEXITCODE -ge 8) { throw "robocopy $LASTEXITCODE" }
  # 14 clangs at once do not fit in 16 GB
  $b = "$L\tools\build_pmcs.py"
  [IO.File]::WriteAllText($b, [IO.File]::ReadAllText($b).Replace('min(14,os.cpu_count() or 2)', '6').Replace('ThreadPoolExecutor(8)', 'ThreadPoolExecutor(6)'))
}
if (-not (Test-Path "$L\data\toolchain\llvm-mingw-20260922-ucrt-x86_64\bin\llvm-ar.exe")) {
  Get-Pinned 'https://github.com/mstorsjo/llvm-mingw/releases/download/20260922/llvm-mingw-20260922-ucrt-x86_64.zip' 'e3ad77d117a4bea19a7a3b333341824d79a5a371004a10e25b8504e7b3047666' "$D\llvm-mingw.zip"
  New-Item -ItemType Directory -Force "$L\data\toolchain" | Out-Null
  & "$env:SystemRoot\System32\tar.exe" -xf "$D\llvm-mingw.zip" -C "$L\data\toolchain"; if ($LASTEXITCODE) { throw 'unpack llvm-mingw' }
}
if (-not (Test-Path "$D\SDL3-3.4.18\include\SDL3\SDL.h")) {
  Get-Pinned 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.18/SDL3-3.4.18.tar.gz' '9c75cf16330322c217dedd2e0609f1124f1b54b8633e763467b4684d0f4334a3' "$D\SDL3.tar.gz"
  & "$env:SystemRoot\System32\tar.exe" -xf "$D\SDL3.tar.gz" -C $D 'SDL3-3.4.18/include'; if ($LASTEXITCODE) { throw 'unpack SDL3' }
}
$V = "$D\Vulkan-Headers"
if (-not (Test-Path "$V\include\vulkan\vulkan_beta.h")) {  # ttt2-nx has only part of this commit's headers
  Invoke-WebRequest -UseBasicParsing 'https://github.com/KhronosGroup/Vulkan-Headers/archive/73814d00.zip' -OutFile "$D\vkh.zip"
  Expand-Archive -Force "$D\vkh.zip" "$D\vkh"; Move-Item (Get-ChildItem "$D\vkh" -Directory | Select-Object -First 1).FullName $V
  $a = (Get-Content -Raw "$V\include\vulkan\vulkan_core.h") -replace "`r", ''; $b = (Get-Content -Raw "$Paper\ttt2-nx-main\third_party\Vulkan-Headers\include\vulkan\vulkan_core.h") -replace "`r", ''
  if ($a -ne $b) { throw 'Vulkan-Headers is not the commit ttt2-nx pins' }
}
$env:SDL3_INCLUDE = "$D\SDL3-3.4.18\include"; $env:VULKAN_INCLUDE = "$V\include"
# MSYS2's cmake (first in PATH) misreads Windows paths
$env:PATH = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;' + $env:PATH
$env:PMCS_GAME_DIR = $Game; $env:PYTHONUTF8 = '1'
$ErrorActionPreference = 'Continue'; Set-Location $L
& $env:ComSpec /c "C:\Python314\python.exe tools\build_pmcs.py $args > `"$PSScriptRoot\logs\pc_build.log`" 2>&1"
$c = $LASTEXITCODE; "pc build exit $c, $(Get-Date -Format s)"
Get-ChildItem "$L\sdk\pmcs\bin\*.exe" -ErrorAction SilentlyContinue | ForEach-Object { "$($_.Name) $($_.Length)" }
exit $c

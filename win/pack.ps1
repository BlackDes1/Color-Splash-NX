# pack.ps1: the SD card folder for the console in local/SD (never committed: it holds the game). Copies only what changed, checks at the end.
. "$PSScriptRoot\lib.ps1"
$sd = "$Local\SD"; $to = "$sd\switch\colorsplash-nx"; $emu = "$Paper\..\ryujinx\ColorSplash-NX\sdcard\switch\colorsplash-nx"
New-Item -ItemType Directory -Force $to | Out-Null
foreach ($d in 'code', 'content', 'meta') {
  robocopy "$Game\$d" "$to\game\$d" /E /R:2 /W:2 /NFL /NDL /NP /NJH /NJS | Out-Null
  if ($LASTEXITCODE -ge 8) { "error: robocopy $d ended with $LASTEXITCODE"; exit 1 }
}
Copy-Item "$Color\build\colorsplash-nx.nro" $to -Force
# shaders seen in the emulator so far: compiled for the Switch's GPU, keyed by the compiler's version
foreach ($f in 'shader_manifest.bin', 'shadercache_dk_translations.bin', 'shadercache_gl.bin') { Copy-Item "$emu\$f" $to -Force }
# all of them compiled with this version: tools/switch/dksh_cache build shadercache_gl.bin shadercache_dksh.bin
Copy-Item "$Local\shadercache_dksh.bin" $to -Force
Set-Content -Encoding ascii "$to\settings.ini" "[dev]`r`nWWHD_SCHED_STATS=2"
$bad = 0; $n = 0; $bytes = 0
foreach ($d in 'code', 'content', 'meta') {
  $root = (Resolve-Path -LiteralPath "$Game\$d").Path
  foreach ($f in Get-ChildItem -LiteralPath $root -Recurse -File) {
    $c = Get-Item -LiteralPath ("$to\game\$d" + $f.FullName.Substring($root.Length)) -ErrorAction SilentlyContinue
    if (-not $c -or $c.Length -ne $f.Length) { $bad++; "error: missing or wrong size: $($f.FullName)" } else { $n++; $bytes += $f.Length }
  }
}
$same = (Get-FileHash "$Color\build\colorsplash-nx.nro").Hash -eq (Get-FileHash "$to\colorsplash-nx.nro").Hash
"packed: $n game files, $([math]::Round($bytes / 1GB, 2)) GB, $bad bad; nro the same: $same"
Get-ChildItem $to | ForEach-Object { "  $($_.Name)  $($_.Length)" }
'pack done'

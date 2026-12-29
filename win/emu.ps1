# emu.ps1 [-Name emu1] [-Seconds 120] [-Dev 'A=1;B=1'] [-Play 'wait 30;shot a;press A']: one Ryujinx run with this port's own data folder. Proves only that something runs.
param([string]$Name = 'emu1', [int]$Seconds = 120, [string]$Dev = '', [string]$Play = '', [switch]$Live, [string]$Ini = '', [string]$Nro = 'colorsplash-nx')
. "$PSScriptRoot\lib.ps1"
$R = (Resolve-Path "$Paper\..\ryujinx").Path; $D = "$R\ColorSplash-NX"; $sd = "$D\sdcard\switch\colorsplash-nx"
if (-not (Wait-Free -CommitGB 8)) { 'PC not free: no run'; exit 2 }
if (-not (Test-Path "$D\Config.json")) {
  # keys and firmware come from the owner's Enslaved-NX data folder
  robocopy "$R\Enslaved-NX" $D /E /XD sdcard games /NFL /NDL /NP /NJH /NJS | Out-Null
}
if ($Live) { Set-Content "$PSScriptRoot\live.txt" '' }
New-Item -ItemType Directory -Force $sd, "$Paper\log\$Name" | Out-Null
if (-not (Test-Path "$sd\game")) { & $env:ComSpec /c mklink /J "$sd\game" "$Game" | Out-Null }
& C:\Python314\python.exe "$Color\tools\nro_no_title_id.py" "$Color\build\$Nro.nro" "$sd\colorsplash-nx.nro"
if ($LASTEXITCODE) { exit 1 }
$cfg = [IO.File]::ReadAllText("$D\Config.json"); [IO.File]::WriteAllText("$D\Config.json", ($cfg -replace '("enable_internet_access":\s*)false', '$1true'))  # the debug server
$kept = if (Test-Path "$sd\settings.ini") { [IO.File]::ReadAllText("$sd\settings.ini") }  # put back after the run
Set-Content -Encoding ascii "$sd\settings.ini" ("switchDebugServer=1`r`n" + (($Ini -split ';') -join "`r`n") + "`r`n[dev]`r`n" + ($Dev -replace ';', "`r`n"))
$t0 = Get-Date
$p = Start-Process "$R\Ryujinx.exe" -ArgumentList '-r', "`"$D`"", "`"$sd\colorsplash-nx.nro`"" -PassThru -WindowStyle Minimized -RedirectStandardOutput "$Paper\log\$Name\ryujinx.txt" -RedirectStandardError "$Paper\log\$Name\ryujinx_err.txt"
$ErrorActionPreference = 'Continue'  # a failed command must not leave this Ryujinx running
$p.Id | Set-Content "$PSScriptRoot\logs\emu.pid"
# -Play: "wait SECONDS", "shot NAME" (into the log folder) or a command of tools/switch/wwhd_debug.py
# -Live: then the same commands from win/live.txt, line by line as they are appended, until "quit"
function Invoke-Play([string]$c) {
  $w = $c -split '\s+'
  if ($w[0] -eq 'wait') { $null = $p.WaitForExit([int]([double]$w[1] * 1000)); return }
  if ($w[0] -eq 'shot') { $w = @('shot', "$Paper\log\$Name\$($w[1]).png") }
  if ($w[0] -eq 'gshot') { $w = @('shot', '--game', "$Paper/log/$Name/$($w[1]).png") }  # the game's picture at its own size
  $o = & C:\Python314\python.exe "$Color\tools\switch\wwhd_debug.py" --host 127.0.0.1 @w 2>&1 | ForEach-Object { "$_" } | Select-Object -Last 3
  "$([int]((Get-Date) - $t0).TotalSeconds) s: $c -> $o"
}
foreach ($c in ($Play -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ })) {
  if ($p.HasExited) { "stopped before: $c"; break }
  Invoke-Play $c
}
if ($Live) {
  $n = 0
  while (-not $p.HasExited -and ((Get-Date) - $t0).TotalSeconds -lt $Seconds) {
    $l = @(Get-Content "$PSScriptRoot\live.txt" -ErrorAction SilentlyContinue | Where-Object { $_ })
    if ($n -ge $l.Count) { Start-Sleep -Milliseconds 300; continue }
    $c = $l[$n++].Trim()
    if ($c -eq 'quit') { $Seconds = 0; break }
    Invoke-Play $c
  }
}
$null = $p.WaitForExit([math]::Max(1, $Seconds - [int]((Get-Date) - $t0).TotalSeconds) * 1000)
"after $([int]((Get-Date) - $t0).TotalSeconds) s: $(if ($p.HasExited) { "Ryujinx exited $($p.ExitCode)" } else { 'still running, stopped by this script' })"
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; Start-Sleep 1 }
Get-ChildItem "$sd\logs" -File -ErrorAction SilentlyContinue | Where-Object LastWriteTime -ge $t0 | Copy-Item -Destination "$Paper\log\$Name"
# Ryujinx's own log names the address of a stop, which the output above can lose; it keeps only three
Get-ChildItem "$R\Logs" -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1 | Copy-Item -Destination "$Paper\log\$Name\full.log"
if ($null -ne $kept) { [IO.File]::WriteAllText("$sd\settings.ini", $kept) }

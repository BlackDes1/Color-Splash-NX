# console.ps1 -Name RUN [-Seconds 3600]: the console, live: runs each line appended to win/live.txt until "quit". Only with the owner's word.
# "wait S", "shot NAME" (to log/RUN/NAME.jpg), "put LOCAL REMOTE" (LOCAL from this project's folder), else a command of the Enslaved project's switch_remote.py, with this port's folder.
param([string]$Name = 'console1', [int]$Seconds = 3600)
. "$PSScriptRoot\lib.ps1"
$ErrorActionPreference = 'Continue'
$tool = "$Paper\..\Enslaved\Enslaved-NX-nx\tools\switch_remote.py"; $to = "$Paper\log\$Name"
New-Item -ItemType Directory -Force $to | Out-Null
Set-Content "$PSScriptRoot\live.txt" ''
$t0 = Get-Date; $n = 0
'console driver ready'
while (((Get-Date) - $t0).TotalSeconds -lt $Seconds) {
  $l = @(Get-Content "$PSScriptRoot\live.txt" -ErrorAction SilentlyContinue | Where-Object { $_ })
  if ($n -ge $l.Count) { Start-Sleep -Milliseconds 200; continue }
  $c = $l[$n++].Trim(); $w = $c -split '\s+'
  if ($c -eq 'quit') { break }
  if ($w[0] -eq 'wait') { Start-Sleep -Milliseconds ([int]([double]$w[1] * 1000)); continue }
  if ($w[0] -eq 'shot') { $w = @('shot', "$to\$($w[1]).jpg") }
  if ($w[0] -eq 'put' -and $w.Count -eq 3) { $w[1] = "$Color\$($w[1])" }
  if ($w[0] -in 'get', 'crash-get' -and $w.Count -eq 3) { $w[2] = "$to\$($w[2])" }
  foreach ($try in 1..3) {  # the console's FTP server sometimes answers 451 right after another transfer: file commands are tried again
    $o = & C:\Python314\python.exe $tool --root /switch/colorsplash-nx @w 2>&1 | ForEach-Object { "$_" } | Select-Object -Last 200
    if ($w[0] -notin 'ls', 'get', 'put' -or "$o" -notmatch 'error_temp: 451') { break }
    Start-Sleep -Seconds 4
  }
  "$([int]((Get-Date) - $t0).TotalSeconds) s: $c -> $($o -join ' | ')"
}
'console driver ended, stopped by this script'

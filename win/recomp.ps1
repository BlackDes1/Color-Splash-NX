# recomp.ps1 [-Out gen10] [-Check]: the game's code as C in build\OUT, about 6 minutes. Log: win\logs\recomp.log
# -Check: a build of it stops when a function breaks the rules the register passes rely on (use -Out gen10c, then nx_build.ps1 -Gen gen10c -Out check)
param([string]$Out = 'gen10', [switch]$Check)
. "$PSScriptRoot\lib.ps1"
if (-not (Wait-Free -CommitGB 6)) { 'PC not free: nothing generated'; exit 2 }
Set-Location $Color
if ($Check) { $env:WWHD_RECOMP_CR_CHECK = '1'; $env:WWHD_RECOMP_NONLEAF_CHECK = '1' }
$p = Start-Process C:\Python314\python.exe -ArgumentList 'tools\recomp\recomp.py', "`"$Local\SD\switch\colorsplash-nx\game\code\main.rpx`"", "build\$Out" -PassThru -NoNewWindow -RedirectStandardOutput "$PSScriptRoot\logs\recomp.log" -RedirectStandardError "$PSScriptRoot\logs\recomp.err"
$null = $p.Handle; $p.WaitForExit()
"generated build\$Out, exit $($p.ExitCode)"; exit $p.ExitCode

# Color Splash port task watcher: runs task.ps1 of this folder each time task.go appears (made from the agent's shell).
# Close the window, or create task.stop, to end it. task.kill ends the running task and its children.
$W = $PSScriptRoot; $L = "$W\logs"
function Alive($s) { "$s $(Get-Date -Format s)" | Set-Content "$L\watch.txt" }
if (-not (Test-Path "$L\empty.txt")) { New-Item -ItemType File "$L\empty.txt" | Out-Null }
Write-Host "Color Splash port watcher. Leave this window open; close it to stop."
while (-not (Test-Path "$W\task.stop")) {
  if (Test-Path "$W\task.go") {
    Remove-Item "$W\task.go"
    if (Test-Path "$W\task.kill") { Remove-Item "$W\task.kill" }
    "running" | Set-Content "$L\task.done"
    Write-Host "$(Get-Date -Format T) task started"
    $p = Start-Process powershell -ArgumentList '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$W\task.ps1`"" `
      -WorkingDirectory $W -RedirectStandardInput "$L\empty.txt" -RedirectStandardOutput "$L\task.log" `
      -RedirectStandardError "$L\task.err" -NoNewWindow -PassThru
    $null = $p.Handle  # keeps ExitCode readable after the process ends
    while (-not $p.WaitForExit(2000)) {
      Alive "running"
      if (Test-Path "$W\task.kill") { Remove-Item "$W\task.kill"; taskkill /T /F /PID $p.Id | Out-Null }
    }
    $p.WaitForExit()
    "exit $($p.ExitCode)" | Set-Content "$L\task.done"
    Write-Host "$(Get-Date -Format T) task ended: exit $($p.ExitCode)"
  }
  Alive "idle"
  Start-Sleep 2
}
Remove-Item "$W\task.stop"

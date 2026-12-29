# Shared by the tasks: paths, and a download that is checked before it is used.
$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'
$Color = (Resolve-Path "$PSScriptRoot\..").Path; $Paper = (Resolve-Path "$Color\..").Path; $Local = "$Color\local"
$Game = "$Paper\DATA\EMULATORS\Cemu\GAMES\PAPER MARIO Color Splash [CNFP]"
$Image = 'devkitpro/devkita64@sha256:1fc388c3a0d34bd2045a6dadcb1020e069d5f876a187fd705de14b4440c00282'
function Get-Pinned($Url, $Sha, $Out) {
  if (-not (Test-Path $Out)) { Invoke-WebRequest -UseBasicParsing $Url -OutFile $Out }
  $h = (Get-FileHash -Algorithm SHA256 -LiteralPath $Out).Hash
  if ($h -ne $Sha) { throw "$Out has SHA-256 $h, expected $Sha" }
}
# The PC is shared with other port sessions. Waits (up to $Minutes) until nothing compiles and no emulator runs, then
# checks free commit memory and disk space. Says why and returns $false when it is not free.
function Wait-Free([int]$Minutes = 60, [double]$CommitGB = 8, [int]$DiskGB = 20) {
  $end = (Get-Date).AddMinutes($Minutes); $said = ''
  while ($true) {
    $why = @()
    $busy = Get-Process Ryujinx, Cemu, xenia_canary, cl, clang, 'clang++', 'clang-cl', cc1plus, ninja, 'lld-link', link -ErrorAction SilentlyContinue
    if ($busy) { $why += 'running: ' + (($busy.ProcessName | Sort-Object -Unique) -join ', ') }
    if (Get-Process 'com.docker.backend' -ErrorAction SilentlyContinue) {
      $c = @(docker ps --format '{{.Names}}' 2>$null | Where-Object { $_ }); if ($c) { $why += 'containers: ' + ($c -join ', ') }
    }
    $free = (Get-CimInstance Win32_OperatingSystem).FreeVirtualMemory / 1MB
    if ($free -lt $CommitGB) { $why += "free commit memory $([math]::Round($free, 1)) GB, needs $CommitGB" }
    $disk = (Get-PSDrive (Split-Path $Color -Qualifier).TrimEnd(':')).Free / 1GB
    if ($disk -lt $DiskGB) { Write-Output "DISK: only $([int]$disk) GB free" | Out-Host; return $false }
    if (-not $why) { return $true }
    $t = $why -join '; '; if ($t -ne $said) { "$(Get-Date -Format T) waiting, $t" | Out-Host; $said = $t }
    if ((Get-Date) -gt $end) { return $false }
    Start-Sleep 10
  }
}

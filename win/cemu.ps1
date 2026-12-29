# cemu.ps1 [-Name cemu1] [-Seconds 600] [-Play 'wait 30;shot a;press A'] [-Live]: Cemu as the picture reference.
# Its data stays in Cemu\portable. Commands as emu.ps1: wait S, shot NAME (Cemu's own screenshot: the game's picture at
# its own size), press BUTTON [ms], stick L X Y [ms], quit. Never used to compare speed.
# -GoTo Fld_G1_ForestEntrance: the game goes to that map at the first talk bubble (as the port's debug command map). It is a Cemu code patch.
param([string]$Name = 'cemu1', [int]$Seconds = 600, [string]$Play = '', [switch]$Live, [string]$GoTo = '')
. "$PSScriptRoot\lib.ps1"
$ErrorActionPreference = 'Continue'
$C = "$Paper\Cemu"; $U = "$C\portable"; $out = "$Paper\log\$Name"
if (-not (Wait-Free)) { 'PC not free'; exit 2 }
$pack = "$U\graphicPacks\MapJump"
New-Item -ItemType Directory -Force $pack | Out-Null
@"
[Definition]
titleIds = 000500001F600B00
name = Map jump
path = "Paper Mario Color Splash/Tests/Map jump"
description = Test only: a new game starts in another map.
version = 6
"@ | Set-Content -Encoding ascii "$pack\rules.txt"
# As the port's debug command "map": at the first talk bubble (025E8510, its update) the game's own functions 022B5848
# and 022B5568 (r3 the map manager, r4 name, r5 link, r6 0) go to the map, once.
if ($GoTo) { @"
[MapJump]
moduleMatches = 0xca6b9a52
.origin = codecave
_mapDone:
.int 0
_mapName:
.string "$GoTo"
.align 4
_mapJump:
mflr r0
lis r12, _mapDone@ha
lwz r11, _mapDone@l(r12)
cmpwi r11, 0
bne _mapBack
li r11, 1
stw r11, _mapDone@l(r12)
stwu r1, -0x20(r1)
stw r0, 0x24(r1)
stw r3, 0x10(r1)
stw r4, 0x14(r1)
lis r3, 0x100B
lwz r3, 0x5EEC(r3)
bl 0x022B5848
lis r3, 0x100B
lwz r3, 0x5EEC(r3)
lis r4, _mapName@ha
addi r4, r4, _mapName@l
li r5, 0
li r6, 0
bl 0x022B5568
lwz r3, 0x10(r1)
lwz r4, 0x14(r1)
lwz r0, 0x24(r1)
mtlr r0
addi r1, r1, 0x20
_mapBack:
b 0x025E8514
0x025E8510 = b _mapJump
"@ | Set-Content -Encoding ascii "$pack\patch_map.asm" }
elseif (Test-Path "$pack\patch_map.asm") { Set-Content -Encoding ascii "$pack\patch_map.asm" '' }
New-Item -ItemType Directory -Force $U, "$U\controllerProfiles", "$U\mlc01", $out | Out-Null
if (-not (Test-Path "$U\settings.xml")) {
  @'
<?xml version="1.0" encoding="UTF-8"?>
<content>
    <logflag>0</logflag>
    <advanced_ppc_logging>false</advanced_ppc_logging>
    <mlc_path></mlc_path>
    <permanent_storage>false</permanent_storage>
    <language>0</language>
    <use_discord_presence>false</use_discord_presence>
    <fullscreen_menubar>false</fullscreen_menubar>
    <check_update>false</check_update>
    <receive_untested_updates>false</receive_untested_updates>
    <save_screenshot>true</save_screenshot>
    <did_show_vulkan_warning>true</did_show_vulkan_warning>
    <did_show_graphic_pack_download>true</did_show_graphic_pack_download>
    <did_show_macos_disclaimer>true</did_show_macos_disclaimer>
    <fullscreen>false</fullscreen>
    <console_language>1</console_language>
    <Graphic>
        <api>1</api>
        <VSync>0</VSync>
        <GX2DrawdoneSync>true</GX2DrawdoneSync>
        <AsyncCompile>false</AsyncCompile>
    </Graphic>
    <Audio><TVVolume>0</TVVolume><PadVolume>0</PadVolume></Audio>
</content>
'@ | Set-Content -Encoding utf8 "$U\settings.xml"
}
# Cemu's GamePad button numbers and the keys used for them (virtual key codes)
$map = [ordered]@{ A = 1, 0x58; B = 2, 0x5A; X = 3, 0x53; Y = 4, 0x41; L = 5, 0x51; R = 6, 0x57; ZL = 7, 0x31; ZR = 8, 0x32
  PLUS = 9, 0x4D; MINUS = 10, 0x4E; UP = 11, 0x54; DOWN = 12, 0x47; LEFT = 13, 0x46; RIGHT = 14, 0x48
  LS = 15, 0x35; RS = 16, 0x36; LUP = 17, 0x49; LDOWN = 18, 0x4B; LLEFT = 19, 0x4A; LRIGHT = 20, 0x4C }
$e = ($map.Values | ForEach-Object { "<entry><mapping>$($_[0])</mapping><button>$($_[1])</button></entry>" }) -join ''
"<?xml version=`"1.0`" encoding=`"UTF-8`"?><emulated_controller><type>Wii U GamePad</type><controller><api>Keyboard</api><uuid>keyboard</uuid><display_name>Keyboard</display_name><axis><deadzone>0.25</deadzone><range>1</range></axis><rotation><deadzone>0.25</deadzone><range>1</range></rotation><trigger><deadzone>0.25</deadzone><range>1</range></trigger><mappings>$e</mappings></controller></emulated_controller>" |
  Set-Content -Encoding utf8 "$U\controllerProfiles\controller0.xml"
Add-Type @'
using System; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Text;
public static class CemuWin {
  delegate bool Cb(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] static extern bool EnumWindows(Cb f, IntPtr p);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, Cb f, IntPtr p);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern uint MapVirtualKey(uint c, uint t);
  public static List<string> Titles(uint pid) {
    var r = new List<string>();
    EnumWindows((h, p) => { uint q; GetWindowThreadProcessId(h, out q); if (q == pid && IsWindowVisible(h)) { var s = new StringBuilder(300); GetWindowText(h, s, 300); r.Add(s.ToString()); } return true; }, IntPtr.Zero);
    return r;
  }
  // to this process's own windows only: nothing the owner types or clicks is touched
  public static void Key(uint pid, uint vk, bool down) {
    var all = new List<IntPtr>();
    EnumWindows((h, p) => { uint q; GetWindowThreadProcessId(h, out q); if (q == pid && IsWindowVisible(h)) { all.Add(h); } return true; }, IntPtr.Zero);
    foreach (var t in all.ToArray()) EnumChildWindows(t, (h, p) => { all.Add(h); return true; }, IntPtr.Zero);
    uint sc = MapVirtualKey(vk, 0); long l = 1 | ((long)sc << 16) | (down ? 0 : 0xC0000000L);
    foreach (var h in all) PostMessage(h, down ? 0x100u : 0x101u, (IntPtr)vk, (IntPtr)l);
  }
}
'@
if ($Live) { Set-Content "$PSScriptRoot\live.txt" '' }
$t0 = Get-Date
$p = Start-Process "$C\Cemu.exe" -ArgumentList '-g', "`"$Game\code\main.rpx`"" -WorkingDirectory $C -PassThru
$p.Id | Set-Content "$PSScriptRoot\logs\cemu.pid"
$shots = "$U\screenshots"
function Send-Keys($vks, [int]$ms) {
  foreach ($k in $vks) { [CemuWin]::Key($p.Id, $k, $true) }
  Start-Sleep -Milliseconds $ms
  foreach ($k in $vks) { [CemuWin]::Key($p.Id, $k, $false) }
  Start-Sleep -Milliseconds 80
}
function Invoke-Play([string]$c) {
  $w = $c -split '\s+'; $r = ''
  switch ($w[0]) {
    'wait' { $null = $p.WaitForExit([int]([double]$w[1] * 1000)); return }
    'press' { $ms = if ($w.Count -gt 2) { [int]$w[2] } else { 150 }; Send-Keys @($w[1] -split '\+' | ForEach-Object { $map[$_][1] }) $ms }
    'stick' {
      $k = @(); if ([double]$w[2] -lt -0.3) { $k += $map.LLEFT[1] }; if ([double]$w[2] -gt 0.3) { $k += $map.LRIGHT[1] }
      if ([double]$w[3] -lt -0.3) { $k += $map.LDOWN[1] }; if ([double]$w[3] -gt 0.3) { $k += $map.LUP[1] }
      Send-Keys $k ([int]$w[4])
    }
    'shot' {
      $before = Get-Date; Send-Keys @(0x7B) 100; Start-Sleep 2
      $f = Get-ChildItem $U -Recurse -Include *.png, *.jpg -File | Where-Object LastWriteTime -ge $before.AddSeconds(-1)
      foreach ($x in $f) { Copy-Item $x.FullName "$out\$($w[1])$(if ($x.Name -match 'pad|drc') { '_pad' })$($x.Extension)" }
      $r = ($f.Name -join ', ')
    }
    'titles' { $r = ([CemuWin]::Titles($p.Id) -join ' | ') }
  }
  "$([int]((Get-Date) - $t0).TotalSeconds) s: $c -> $r"
}
foreach ($c in ($Play -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ })) { if ($p.HasExited) { break }; Invoke-Play $c }
if ($Live) {
  $n = 0
  while (-not $p.HasExited -and ((Get-Date) - $t0).TotalSeconds -lt $Seconds) {
    $l = @(Get-Content "$PSScriptRoot\live.txt" -ErrorAction SilentlyContinue | Where-Object { $_ })
    if ($n -ge $l.Count) { Start-Sleep -Milliseconds 300; continue }
    $c = $l[$n++].Trim(); if ($c -eq 'quit') { break }; Invoke-Play $c
  }
}
"after $([int]((Get-Date) - $t0).TotalSeconds) s: $(if ($p.HasExited) { "Cemu exited $($p.ExitCode)" } else { 'stopped by this script' })"
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
Copy-Item "$U\log.txt" $out -ErrorAction SilentlyContinue

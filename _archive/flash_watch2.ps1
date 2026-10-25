# flash_watch2.ps1 — 高速検知版(WMIフィルタ)+デバイス変化トレース付き
param(
  [string]$Bin = "D:\code\midi-keyboard\rv003usb\testing\demo_diag\demo_diag.bin",
  [int]$WaitSec = 300
)
$ErrorActionPreference = "Continue"
$ml  = "C:\Users\tanak\AppData\Local\Arduino15\packages\UIAP\tools\minichlink-2982dfd\1.0.0\minichlink.exe"
$log = "D:\code\midi-keyboard\flash_watch2.log"
Set-Content -Path $log -Value "=== flash_watch2 start ==="
function L([string]$m){ $line = (Get-Date -Format "HH:mm:ss.fff") + " " + $m; $line; Add-Content -Path $log -Value $line }

# 現在つながっている 1209:xxxx を "PID_XXXX[&MI_yy]," で列挙(WMIサーバ側フィルタで高速)
function PresentIds {
  try {
    $r = Get-CimInstance Win32_PnPEntity -Filter "DeviceID LIKE 'USB\\VID_1209%'" -ErrorAction Stop
    ($r | ForEach-Object { [regex]::Match($_.DeviceID,'PID_([0-9A-Fa-f]{4})').Groups[1].Value } | Sort-Object -Unique) -join ','
  } catch {
    (Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue |
      Where-Object { $_.DeviceID -match 'VID_1209' } |
      ForEach-Object { [regex]::Match($_.DeviceID,'PID_([0-9A-Fa-f]{4})').Groups[1].Value } |
      Sort-Object -Unique) -join ','
  }
}

L "target: $Bin"
$prev = PresentIds
L "present(baseline)=$prev   waiting up to $WaitSec s"
$deadline = (Get-Date).AddSeconds($WaitSec)
$done = $false
while (-not $done -and (Get-Date) -lt $deadline) {
  $ids = PresentIds
  if ($ids -ne $prev) { L "present=$ids"; $prev = $ids }
  if ($ids -match 'B803') {
    L "B803 detected -> flashing in 300ms"
    Start-Sleep -Milliseconds 300
    $out = & $ml -w $Bin flash -b 2>&1
    foreach ($o in $out) { L ("ml| " + [string]$o) }
    L "minichlink exit=$LASTEXITCODE"
    $done = $true
  }
  Start-Sleep -Milliseconds 50
}
if (-not $done) { L "TIMEOUT: B803 never appeared"; L "SUMMARY B803=0"; exit 2 }

$e003 = $false; $deadline = (Get-Date).AddSeconds(60)
while ((Get-Date) -lt $deadline) {
  if ((PresentIds) -match 'E003') { $e003 = $true; break }
  Start-Sleep -Milliseconds 200
}
if ($e003) { L "E003 back: app is running" } else { L "E003 not seen: USB replug needed" }
L "SUMMARY B803=1 e003=$([int]$e003)"

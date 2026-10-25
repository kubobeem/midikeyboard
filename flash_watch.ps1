# flash_watch.ps1 — リセットボタン押下を待って B803 を検知し minichlink で焼く
# 使い方: pwsh -NoProfile -ExecutionPolicy Bypass -File flash_watch.ps1 [-Bin <path>]
param(
  [string]$Bin = "D:\code\midi-keyboard\rv003usb\testing\demo_diag\demo_diag.bin",
  [int]$WaitSec = 240
)
$ErrorActionPreference = "Continue"
$ml  = "C:\Users\tanak\AppData\Local\Arduino15\packages\UIAP\tools\minichlink-2982dfd\1.0.0\minichlink.exe"
$log = "D:\code\midi-keyboard\flash_watch.log"
Set-Content -Path $log -Value "=== flash_watch start ==="
function L([string]$m){ $line = (Get-Date -Format "HH:mm:ss") + " " + $m; $line; Add-Content -Path $log -Value $line }

L "target: $Bin"
L "B803 waiting (press RESET on the board), up to $WaitSec s"
$deadline = (Get-Date).AddSeconds($WaitSec)
$found = $false
while ((Get-Date) -lt $deadline) {
  $d = Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.DeviceID -match 'VID_1209&PID_B803' }
  if ($d) { $found = $true; break }
  Start-Sleep -Milliseconds 150
}
if (-not $found) { L "TIMEOUT: B803 never appeared"; L "SUMMARY B803=0"; exit 2 }
L "B803 detected -> flashing in 400ms"
Start-Sleep -Milliseconds 400
$out = & $ml -w $Bin flash -b 2>&1
foreach ($o in $out) { L ("ml| " + [string]$o) }
$mlExit = $LASTEXITCODE
L "minichlink exit=$mlExit"
$e003 = $false
$deadline = (Get-Date).AddSeconds(60)
while ((Get-Date) -lt $deadline) {
  if (Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.DeviceID -match 'VID_1209&PID_E003' }) { $e003 = $true; break }
  Start-Sleep -Milliseconds 300
}
if ($e003) { L "E003 back: app is running" } else { L "E003 not seen: USB replug needed" }
L "SUMMARY B803=1 mlexit=$mlExit e003=$([int]$e003)"

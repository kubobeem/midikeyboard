# flash_loop.ps1 - retry minichlink continuously; no PnP matching needed.
# Catches the short B803 window whenever it appears. Safe while app runs (hid_open just fails).
param(
  [string]$Bin = "D:\code\midi-keyboard\rv003usb\testing\demo_diag\demo_diag.bin",
  [int]$WaitSec = 900
)
$ErrorActionPreference = "Continue"
$ml  = "C:\Users\tanak\AppData\Local\Arduino15\packages\UIAP\tools\minichlink-2982dfd\1.0.0\minichlink.exe"
$log = "D:\code\midi-keyboard\flash_loop.log"
Set-Content -Path $log -Value "=== flash_loop start ==="
function L([string]$m){ $line = (Get-Date -Format "HH:mm:ss.fff") + " " + $m; $line; Add-Content -Path $log -Value $line }

L "target: $Bin"
L "loop up to $WaitSec s, attempt every 400 ms"

$deadline = (Get-Date).AddSeconds($WaitSec)
$attempt = 0
$ok = $false
while ((Get-Date) -lt $deadline) {
  $attempt++
  $out = & $ml -C b803boot -w $Bin flash -b 2>&1
  $code = $LASTEXITCODE
  if ($code -eq 0) {
    foreach ($o in $out) { L ("ml| " + [string]$o) }
    L "SUCCESS on attempt $attempt exit=0"
    $ok = $true
    break
  }
  # log only transitions so the file stays small
  $msg = ($out | Out-String).Trim()
  if ($msg -notmatch 'Could not initialize any supported programmers') {
    L ("attempt $attempt exit=$code :: " + ($msg -replace '\s+',' '))
  }
  if ($attempt % 150 -eq 0) { L "hb attempts=$attempt" }
  Start-Sleep -Milliseconds 20
}
if (-not $ok) { L "GIVEUP attempts=$attempt"; L "SUMMARY flashed=0 attempts=$attempt"; exit 2 }

$e003 = $false; $deadline = (Get-Date).AddSeconds(90)
while ((Get-Date) -lt $deadline) {
  $ids = (Get-CimInstance Win32_PnPEntity -Filter "DeviceID LIKE 'USB\\VID_1209%'" -ErrorAction SilentlyContinue |
          ForEach-Object { [regex]::Match($_.DeviceID,'PID_([0-9A-Fa-f]{4})').Groups[1].Value }) -join ','
  if ($ids -match 'E003') { $e003 = $true; break }
  Start-Sleep -Milliseconds 300
}
L "present after flash: $ids"
if ($e003) { L "E003 back: app is running" } else { L "E003 not seen: USB replug needed" }
L "SUMMARY flashed=1 attempts=$attempt e003=$([int]$e003)"

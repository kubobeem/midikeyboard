# flash_verify.ps1 - wait for B803, write, read back, byte-compare, then boot.
# Verifies the flash content instead of trusting "Image written."
param(
  [string]$Bin = "D:\code\midi-keyboard\rv003usb\testing\demo_diag\demo_diag.bin",
  [int]$WaitSec = 600
)
$ErrorActionPreference = "Continue"
$ml  = "C:\Users\tanak\AppData\Local\Arduino15\packages\UIAP\tools\minichlink-2982dfd\1.0.0\minichlink.exe"
$log = "D:\code\midi-keyboard\flash_verify.log"
$rb  = "D:\code\midi-keyboard\_readback.bin"
Set-Content -Path $log -Value "=== flash_verify start ==="
function L([string]$m){ $line = (Get-Date -Format "HH:mm:ss.fff") + " " + $m; $line; Add-Content -Path $log -Value $line }

$src = [IO.File]::ReadAllBytes($Bin)
L "target: $Bin ($($src.Length) bytes)"

$deadline = (Get-Date).AddSeconds($WaitSec)
$connected = $false
while ((Get-Date) -lt $deadline) {
  $probe = & $ml -C b803boot -i 2>&1
  if ($LASTEXITCODE -eq 0) { $connected = $true; foreach ($x in $probe) { L ("info| " + [string]$x) }; break }
  Start-Sleep -Milliseconds 20
}
if (-not $connected) { L "TIMEOUT waiting for bootloader"; L "SUMMARY flashed=0"; exit 2 }
L "bootloader connected"

# write WITHOUT -b so it stays in the bootloader for read-back
$out = & $ml -C b803boot -w $Bin flash 2>&1
foreach ($x in $out) { L ("wr| " + [string]$x) }
$wrExit = $LASTEXITCODE
L "write exit=$wrExit"

if (Test-Path $rb) { Remove-Item $rb -Force }
$sizeHex = "0x" + $src.Length.ToString("x")
$out = & $ml -C b803boot -r $rb flash $sizeHex 2>&1
foreach ($x in $out) { L ("rd| " + [string]$x) }
L "read exit=$LASTEXITCODE"

$match = $false
if (Test-Path $rb) {
  $back = [IO.File]::ReadAllBytes($rb)
  $n = [Math]::Min($back.Length, $src.Length)
  $diff = -1
  for ($i = 0; $i -lt $n; $i++) { if ($back[$i] -ne $src[$i]) { $diff = $i; break } }
  if ($back.Length -eq $src.Length -and $diff -lt 0) { $match = $true; L "VERIFY OK: $($back.Length) bytes identical" }
  else { L "VERIFY FAIL: read=$($back.Length) bytes, first diff at $diff" }
} else { L "VERIFY FAIL: no readback file" }

$out = & $ml -C b803boot -b 2>&1
foreach ($x in $out) { L ("boot| " + [string]$x) }
L "SUMMARY flashed=$([int]($wrExit -eq 0)) verified=$([int]$match)"
if (-not $match) { exit 3 }

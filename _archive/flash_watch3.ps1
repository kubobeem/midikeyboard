# flash_watch3.ps1 - no PID hardcoding. Log all 1209:* devices, flash when a non-E003 one shows up.
param(
  [string]$Bin = "D:\code\midi-keyboard\rv003usb\testing\demo_diag\demo_diag.bin",
  [int]$WaitSec = 300
)
$ErrorActionPreference = "Continue"
$ml  = "C:\Users\tanak\AppData\Local\Arduino15\packages\UIAP\tools\minichlink-2982dfd\1.0.0\minichlink.exe"
$log = "D:\code\midi-keyboard\flash_watch3.log"
Set-Content -Path $log -Value "=== flash_watch3 start ==="
function L([string]$m){ $line = (Get-Date -Format "HH:mm:ss.fff") + " " + $m; $line; Add-Content -Path $log -Value $line }

function Ids {
  try {
    (Get-CimInstance Win32_PnPEntity -Filter "DeviceID LIKE 'USB\\VID_1209%'" -ErrorAction Stop |
      ForEach-Object { [regex]::Match($_.DeviceID,'PID_([0-9A-Fa-f]{4})').Groups[1].Value } |
      Sort-Object -Unique) -join ','
  } catch {
    (Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue |
      Where-Object { $_.DeviceID -match 'VID_1209' } |
      ForEach-Object { [regex]::Match($_.DeviceID,'PID_([0-9A-Fa-f]{4})').Groups[1].Value } |
      Sort-Object -Unique) -join ','
  }
}

L "target: $Bin"
$prev = Ids
L "present(baseline)=$prev   waiting up to $WaitSec s"
$deadline = (Get-Date).AddSeconds($WaitSec)
$done = $false
$lastBeat = Get-Date
while (-not $done -and (Get-Date) -lt $deadline) {
  $ids = Ids
  if ($ids -ne $prev) { L "present=$ids"; $prev = $ids }
  if (((Get-Date) - $lastBeat).TotalSeconds -ge 60) { L "hb present=$ids"; $lastBeat = Get-Date }
  $other = @($ids -split ',' | Where-Object { $_ -and $_ -ne 'E003' })
  if ($other.Count -gt 0) {
    $qp = $other[0]
    L "non-E003 seen: [$($other -join '/')] -> minichlink default first"
    $o1 = & $ml -w $Bin flash 2>&1
    $e1 = $LASTEXITCODE
    foreach ($x in $o1) { L ("mlA| " + [string]$x) }
    L "mlA exit=$e1"
    if ($e1 -ne 0) {
      $arg = "0x1209" + $qp.ToLower()
      L "retry: -c $arg -w BIN flash -b"
      $o2 = & $ml -c $arg -w $Bin flash -b 2>&1
      $e2 = $LASTEXITCODE
      foreach ($x in $o2) { L ("mlB| " + [string]$x) }
      L "mlB exit=$e2"
    }
    $done = $true
  }
  Start-Sleep -Milliseconds 120
}
if (-not $done) { L "TIMEOUT: no non-E003 1209 device appeared"; L "SUMMARY done=0"; exit 2 }

$e003 = $false; $deadline = (Get-Date).AddSeconds(90)
while ((Get-Date) -lt $deadline) {
  if ((Ids) -match 'E003') { $e003 = $true; break }
  Start-Sleep -Milliseconds 250
}
if ($e003) { L "E003 back: app is running" } else { L "E003 not seen: USB replug needed" }
L "SUMMARY done=1 e003=$([int]$e003)"

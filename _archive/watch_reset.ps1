# watch_reset.ps1 - log every 1209:* PID transition for N seconds (does the board re-enumerate when RESET is pressed?)
param([int]$Sec = 120)
$log = "D:\code\midi-keyboard\watch_reset.log"
Set-Content -Path $log -Value "=== watch_reset start ==="
function L([string]$m){ $line = (Get-Date -Format "HH:mm:ss.fff") + " " + $m; $line; Add-Content -Path $log -Value $line }
function Ids {
  try {
    (Get-CimInstance Win32_PnPEntity -Filter "DeviceID LIKE 'USB\\VID_1209%'" -ErrorAction Stop |
      ForEach-Object { [regex]::Match($_.DeviceID,'PID_([0-9A-Fa-f]{4})').Groups[1].Value } | Sort-Object -Unique) -join ','
  } catch { '' }
}
L "watching 1209:* transitions for $Sec s"
$prev = Ids
L "t0=$prev"
$deadline = (Get-Date).AddSeconds($Sec)
while ((Get-Date) -lt $deadline) {
  $ids = Ids
  if ($ids -ne $prev) { L "present=[$ids]"; $prev = $ids }
  Start-Sleep -Milliseconds 80
}
L "SUMMARY end=[$prev]"

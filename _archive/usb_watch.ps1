# usb_watch.ps1 - log every USB PnP arrival/removal and problem state for N seconds
param([int]$Sec = 120)
$log = "D:\code\midi-keyboard\usb_watch.log"
Set-Content -Path $log -Value "=== usb_watch start ==="
function L([string]$m){ $line = (Get-Date -Format "HH:mm:ss.fff") + " " + $m; $line; Add-Content -Path $log -Value $line }

function Snap {
  $r = @{}
  foreach ($d in (Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.Class -eq 'USB' -or $_.InstanceId -match 'VID_1209' })) {
    $r[$d.InstanceId] = "$($d.Status)/$($d.Problem)"
  }
  $r
}

L "watching $Sec s"
$prev = Snap
L ("t0 count=" + $prev.Count)
foreach ($k in $prev.Keys) { if ($k -match 'VID_1209|VID_0000') { L "  t0 $k = $($prev[$k])" } }

$deadline = (Get-Date).AddSeconds($Sec)
while ((Get-Date) -lt $deadline) {
  $now = Snap
  foreach ($k in $now.Keys) {
    if (-not $prev.ContainsKey($k)) { L "ADD   $k = $($now[$k])" }
    elseif ($prev[$k] -ne $now[$k]) { L "CHG   $k : $($prev[$k]) -> $($now[$k])" }
  }
  foreach ($k in $prev.Keys) { if (-not $now.ContainsKey($k)) { L "DEL   $k" } }
  $prev = $now
  Start-Sleep -Milliseconds 100
}
L "SUMMARY end count=$($prev.Count)"

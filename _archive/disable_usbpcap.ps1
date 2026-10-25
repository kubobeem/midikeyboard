# USBPcap を USB デバイスクラスのフィルタから外す(要管理者)
# 元の設定は usbpcap_backup.txt に保存する
$ErrorActionPreference = 'Continue'
$log = 'D:\code\midi-keyboard\disable_usbpcap.log'
$cls = 'HKLM:\SYSTEM\CurrentControlSet\Control\Class\{36fc9e60-c465-11cf-8056-444553540000}'
$bak = 'D:\code\midi-keyboard\usbpcap_backup.txt'

function L($m) { "$((Get-Date).ToString('HH:mm:ss')) $m" | Tee-Object -FilePath $log -Append }

L "=== start ==="

$orig = (Get-ItemProperty $cls -Name UpperFilters -ErrorAction SilentlyContinue).UpperFilters
L "original UpperFilters: $($orig -join ',')"
"UpperFilters=$($orig -join ',')" | Set-Content $bak

$new = @($orig | Where-Object { $_ -ne 'USBPcap' })
if ($new.Count -eq 0) {
    Remove-ItemProperty -Path $cls -Name UpperFilters -ErrorAction SilentlyContinue
    L "removed UpperFilters (now empty)"
} else {
    Set-ItemProperty -Path $cls -Name UpperFilters -Value $new
    L "UpperFilters now: $($new -join ',')"
}

foreach ($svc in @('USBPcap', 'hcmon')) {
    $s = Get-Service $svc -ErrorAction SilentlyContinue
    if ($s) {
        Stop-Service $svc -Force -ErrorAction SilentlyContinue
        Set-Service $svc -StartupType Disabled -ErrorAction SilentlyContinue
        $s2 = Get-Service $svc -ErrorAction SilentlyContinue
        L "$svc -> $($s2.Status) / $((Get-CimInstance Win32_Service -Filter "Name='$svc'").StartMode)"
    } else {
        L "$svc not found"
    }
}

L "=== done ==="

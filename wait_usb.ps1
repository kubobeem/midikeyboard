# 指定した VID/PID (既定: 1209:E003) が現れるまで待つ
param(
    [string]$Pattern = 'VID_1209&PID_E003',
    [int]$Sec = 600
)
$end = (Get-Date).AddSeconds($Sec)
while ((Get-Date) -lt $end) {
    $d = Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -match $Pattern }
    if ($d) {
        Get-Date -Format 'HH:mm:ss'
        $d | Select-Object Status, Problem, Class, InstanceId | Format-Table -AutoSize | Out-String -Width 160
        exit 0
    }
    Start-Sleep -Milliseconds 500
}
"no $Pattern in $Sec`sec"
exit 1

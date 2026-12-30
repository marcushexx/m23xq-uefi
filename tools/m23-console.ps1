# Run commands in the M23's test Linux over the USB serial console. usage: m23-console.ps1 "uname -a" "uptime"
param([Parameter(ValueFromRemainingArguments=$true)][string[]]$Cmd)
$d = Get-PnpDevice -PresentOnly -Class Ports | Where-Object { $_.InstanceId -match 'VID_1D6B&PID_0104' } | Select-Object -First 1
if (-not $d -or $d.FriendlyName -notmatch '\((COM\d+)\)') { 'Brak konsoli M23 na USB'; exit 1 }
$p = New-Object System.IO.Ports.SerialPort $Matches[1],115200,'None',8,'One'
$p.DtrEnable = $true; $p.RtsEnable = $true; $p.Open(); Start-Sleep -Milliseconds 500; $null = $p.ReadExisting()
$p.Write("stty -echo`n"); Start-Sleep -Milliseconds 400; $null = $p.ReadExisting()
$p.Write((($Cmd -join '; ') + "; echo KONIEC_M23`n"))
$o = ''; $t = Get-Date
while (((Get-Date) - $t).TotalSeconds -lt 20 -and $o -notmatch 'KONIEC_M23') { Start-Sleep -Milliseconds 150; $o += $p.ReadExisting() }
$p.Close(); $o -replace 'KONIEC_M23[\s\S]*',''

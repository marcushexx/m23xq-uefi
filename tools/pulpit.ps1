# Shows the M23's desktop in this PC's browser, with mouse and keyboard, over the USB cable. Ctrl+C ends it.
Set-Location (Split-Path $PSScriptRoot)
$ssh = "$env:WINDIR\System32\OpenSSH\ssh.exe"
$o = '-i','debian\m23_ssh_key','-o','UserKnownHostsFile=debian/known_hosts','-o','BatchMode=yes','-o','ConnectTimeout=8','-o','ServerAliveInterval=15'
& $ssh @o root@172.16.42.1 'systemctl start m23-vnc m23-novnc; sleep 2; systemctl is-active m23-vnc m23-novnc'
if ($LASTEXITCODE) { 'Telefon nie odpowiada albo podglad nie ruszyl'; exit 1 }
'Pulpit: http://127.0.0.1:6080/vnc_lite.html?scale=true   (Ctrl+C konczy)'
if (-not $env:M23_NOBROWSER) { Start-Job { Start-Sleep 2; Start-Process 'http://127.0.0.1:6080/vnc_lite.html?scale=true' } | Out-Null }
try { & $ssh @o -o ExitOnForwardFailure=yes -N -L 127.0.0.1:6080:127.0.0.1:6080 root@172.16.42.1 }
finally { & $ssh @o root@172.16.42.1 'systemctl stop m23-novnc m23-vnc' }

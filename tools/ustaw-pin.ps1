# Ustawia PIN konta m23 na telefonie. PIN wpisujesz sam, dwa razy; znaki sie nie pokazuja.
param([switch]$Test)
$d = Join-Path (Split-Path $PSScriptRoot) 'debian'
$cmd = if ($Test) { 'passwd -S m23' } else { 'passwd m23' }
$t = if ($Test) { '-T' } else { '-t' }
& "$env:WINDIR\System32\OpenSSH\ssh.exe" $t -i "$d\m23_ssh_key" -o "UserKnownHostsFile=`"$d\known_hosts`"" -o ConnectTimeout=8 root@172.16.42.1 $cmd
exit $LASTEXITCODE

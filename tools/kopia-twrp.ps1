# Kopia partycji M23 z TWRP. Z telefonu tylko czyta; pliki tymczasowe tworzy w /tmp (RAM).
param([string]$Adb = "adb", [string]$Out = (Join-Path (Split-Path $PSScriptRoot) "backup"))

if (-not (Get-Command $Adb -ErrorAction SilentlyContinue)) { Write-Host "BLAD: nie znaleziono adb. Podaj sciezke: -Adb C:\platform-tools\adb.exe"; exit 1 }
$state = (& $Adb get-state) -join ""
if ($state.Trim() -ne "recovery") { Write-Host "BLAD: telefon nie jest w TWRP (stan: '$state')"; exit 1 }
$dev = ((& $Adb shell "getprop ro.product.device; getprop ro.boot.bootloader") -join " ").Trim()
Write-Host "Telefon: $dev"

$dir = ((& $Adb shell "for d in /dev/block/by-name /dev/block/bootdevice/by-name; do [ -e `$d/boot ] && echo `$d && break; done") -join "").Trim()
if (-not $dir) { Write-Host "BLAD: nie znaleziono partycji boot"; exit 1 }
New-Item -ItemType Directory -Force $Out | Out-Null
& $Adb shell "ls -l $dir/" | Out-File (Join-Path $Out "by-name.txt") -Encoding utf8

$bad = @()
$sums = @()
foreach ($p in "boot","recovery","dtbo","vbmeta","xbl","xbl_config","abl","persist","efs","sec_efs","modemst1","modemst2","fsc","fsg") {
    $there = ((& $Adb shell "if [ -e $dir/$p ]; then echo tak; else echo nie; fi") -join "").Trim()
    if ($there -eq "nie") { Write-Host "  brak partycji: $p"; continue }
    if ($there -ne "tak") { Write-Host "BLAD: telefon sie rozlaczyl przy '$p'. Podlacz go i uruchom skrypt ponownie - gotowe pliki zostana pominiete."; exit 1 }
    $file = Join-Path $Out "$p.img"
    if (Test-Path $file) { Write-Host "  pomijam, plik juz jest: $p.img"; continue }
    & $Adb shell "dd if=$dir/$p of=/tmp/$p.img bs=1048576 2>/dev/null"
    $remote = (((& $Adb shell "sha256sum /tmp/$p.img") -join "").Trim() -split "\s+")[0]
    & $Adb pull "/tmp/$p.img" $file | Out-Null
    & $Adb shell "rm -f /tmp/$p.img"
    if ((Test-Path $file) -and ((Get-FileHash $file -Algorithm SHA256).Hash -eq $remote)) {
        Write-Host ("  OK  {0,-10} {1,8:N1} MB" -f $p, ((Get-Item $file).Length / 1MB))
        $sums += "$remote  $p.img"
    } else {
        Write-Host "  BLAD sumy: $p"; $bad += $p
        if (Test-Path $file) { Move-Item -Force $file "$file.zly" }  # nie moze udawac dobrej kopii przy kolejnym uruchomieniu
    }
}
if ($sums) { $sums | Out-File (Join-Path $Out "sha256.txt") -Append -Encoding ascii }

& $Adb pull /sys/firmware/fdt (Join-Path $Out "live.dtb") | Out-Null
& $Adb shell "cat /proc/iomem"  | Out-File (Join-Path $Out "iomem.txt")  -Encoding utf8
& $Adb shell "cat /proc/cmdline" | Out-File (Join-Path $Out "cmdline.txt") -Encoding utf8
$dtb = Join-Path $Out "live.dtb"
if (-not (Test-Path $dtb) -or (Get-Item $dtb).Length -lt 10000) { Write-Host "  BLAD: live.dtb"; $bad += "live.dtb" } else { Write-Host "  OK  live.dtb" }

if ($bad) { Write-Host "NIEUDANE: $($bad -join ', ')"; exit 1 }
Write-Host "GOTOWE. Kopia: $Out"

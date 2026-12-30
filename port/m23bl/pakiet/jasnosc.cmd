@echo off
rem Run as administrator on the M23: installs the brightness driver, a desktop icon and the automatic start.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23bl
sc query m23bl 2>nul | findstr RUNNING >nul && (sc stop m23bl >nul & ping -n 3 127.0.0.1 >nul)
if not exist %D% mkdir %D%
copy /y "%~dp0m23bl.sys" %D% >nul || goto err
copy /y "%~dp0jasnosc.exe" %D% >nul || goto err
del %D%\proba.txt %D%\log.txt >nul 2>&1
schtasks /delete /tn M23JASNOSC /f >nul 2>&1
sc query m23bl >nul 2>&1 || sc create m23bl type= kernel start= demand binPath= %D%\m23bl.sys >nul || goto err
sc start m23bl > %D%\sc.txt 2>&1
findstr M23_JASNOSC_OK %D%\log.txt >nul 2>&1 || goto err
echo Ekran teraz sciemnieje na 3 sekundy.
%D%\jasnosc.exe 20
if errorlevel 1 goto err
ping -n 4 127.0.0.1 >nul
%D%\jasnosc.exe 80
if errorlevel 1 goto err
schtasks /create /tn M23JASNOSC /sc onstart /delay 0000:15 /ru SYSTEM /rl HIGHEST /tr "sc.exe start m23bl" /f >nul || goto err
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; Set-ScheduledTask -TaskName M23JASNOSC -Settings (New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries) | Out-Null; $s=(New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('CommonDesktopDirectory')+'\Jasnosc.lnk'); $s.TargetPath='C:\m23bl\jasnosc.exe'; $s.IconLocation=$env:SystemRoot+'\System32\shell32.dll,43'; $s.Save()" || goto err
echo M23_JASNOSC_OK - na pulpicie jest ikona Jasnosc
start "" %D%\jasnosc.exe
pause
exit /b 0
:err
if exist %D%\sc.txt type %D%\sc.txt
if exist %D%\log.txt type %D%\log.txt
echo M23_JASNOSC_BLAD - zrob zdjecie tego okna.
pause
exit /b 1

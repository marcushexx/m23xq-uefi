@echo off
rem Run as administrator on the M23: measures the CPU speed, raises it step by step and keeps it under control until a restart.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23cpu
rem an older version that is running is replaced (it gives the starting speed back first)
sc query m23cpu 2>nul | findstr RUNNING >nul && (sc stop m23cpu >nul & ping -n 3 127.0.0.1 >nul)
if not exist %D% mkdir %D%
copy /y "%~dp0m23cpu.sys" %D% >nul || goto err
del %D%\proba.txt %D%\log.txt %D%\sc.txt >nul 2>&1
schtasks /delete /tn M23CPU /f >nul 2>&1
sc delete m23cpu >nul 2>&1
sc create m23cpu type= kernel start= demand binPath= %D%\m23cpu.sys >nul || goto err
start "" /b cmd /c "sc start m23cpu > %D%\sc.txt 2>&1"
set N=0
:petla
ping -n 2 127.0.0.1 >nul
findstr KONIEC %D%\log.txt >nul 2>&1 && goto koniec
set /a N+=1
if %N% lss 30 goto petla
:err
schtasks /delete /tn M23CPU /f >nul 2>&1
if exist %D%\sc.txt type %D%\sc.txt
if exist %D%\log.txt type %D%\log.txt
echo M23_CPU_BLAD - zrob zdjecie tego okna.
pause
exit /b 1
:koniec
cls
findstr /v /c:"  mV" %D%\log.txt | findstr /v /c:"    MHz"
findstr M23_CPU_OK %D%\log.txt >nul || goto err
schtasks /create /tn M23CPU /sc onstart /delay 0000:30 /ru SYSTEM /rl HIGHEST /tr "sc.exe start m23cpu" /f >nul || goto err
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; Set-ScheduledTask -TaskName M23CPU -Settings (New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries)" >nul || goto err
echo Szybszy procesor bedzie wlaczal sie sam po starcie telefonu. Zrob zdjecie tego okna.
pause

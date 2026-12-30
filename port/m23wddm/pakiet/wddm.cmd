@echo off
rem Run as administrator on the M23: adds the Adreno 619 to Windows as a graphics card, checks it with the demo, and only then turns on the automatic start.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23wddm
rem the GPU can be started once per boot: if the older version already did it, a restart is needed first
reg query HKLM\SOFTWARE\M23Gpu2Ran >nul 2>&1 && goto restart
if not exist %D% mkdir %D%
findstr zatrzymany %D%\log.txt >nul 2>&1 && del %D%\proba.txt >nul 2>&1
rem a crash of an older version does not block this one
if exist %D%\log.txt findstr /c:"M23 WDDM 12" %D%\log.txt >nul 2>&1 || del %D%\proba.txt >nul 2>&1
if exist %D%\proba.txt goto dalej
for %%f in (m23wddm.inf m23wddm.cat m23wddm.sys m23wddm.exe trojkat2.exe a619_gmu.bin a630_sqe.fw a615_zap.mdt a615_zap.b02) do copy /y "%~dp0%%f" %D% >nul || goto err
:dalej
schtasks /delete /tn M23WDDM /f >nul 2>&1
del %D%\trojkat.txt >nul 2>&1
%D%\m23wddm.exe install || goto err
echo Karta dodana. GPU wlacza sie ok. 15 sekund...
start "" /wait %D%\trojkat2.exe
type %D%\trojkat.txt
findstr /c:"MHz" /c:"stopni" %D%\log.txt
findstr M23_TROJKAT_OK %D%\trojkat.txt >nul || goto err
schtasks /create /tn M23WDDM /sc onstart /delay 0000:20 /ru SYSTEM /rl HIGHEST /tr "%D%\m23wddm.exe start" /f >nul || goto err
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; Set-ScheduledTask -TaskName M23WDDM -Settings (New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries)" >nul || goto err
echo M23_WDDM_OK - karta bedzie wlaczac sie sama po starcie telefonu
echo Zrob zdjecie tego okna.
pause
exit /b 0
:restart
schtasks /delete /tn M23WDDM /f >nul 2>&1
echo GPU juz dzialalo od startu telefonu. Zrestartuj Windows i uruchom to polecenie jeszcze raz.
pause
exit /b 2
:err
schtasks /delete /tn M23WDDM /f >nul 2>&1
%D%\m23wddm.exe stan
if exist %D%\log.txt type %D%\log.txt
if exist %D%\trojkat.txt type %D%\trojkat.txt
echo M23_WDDM_BLAD - samoczynny start zostaje wylaczony. Zrob zdjecie tego okna.
pause
exit /b 1

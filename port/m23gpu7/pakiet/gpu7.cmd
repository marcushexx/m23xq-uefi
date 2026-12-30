@echo off
rem Run as administrator on the M23: installs the GPU driver (started by hand, stays on until a restart) and runs the demo. Can be run again.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23gpu7
sc query m23gpu7 2>nul | findstr RUNNING >nul && goto demo
if not exist %D% mkdir %D%
for %%f in (m23gpu7.sys trojkat.exe a619_gmu.bin a630_sqe.fw a615_zap.mdt a615_zap.b02) do copy /y "%~dp0%%f" %D% >nul || goto err
del %D%\log.txt %D%\sc.txt >nul 2>&1
sc delete m23gpu7 >nul 2>&1
sc create m23gpu7 type= kernel start= demand binPath= %D%\m23gpu7.sys >nul || goto err
start "" /b cmd /c "sc start m23gpu7 > %D%\sc.txt 2>&1"
set N=0
:petla
ping -n 2 127.0.0.1 >nul
cls
type %D%\log.txt 2>nul
findstr KONIEC %D%\log.txt >nul 2>&1 && goto koniec
set /a N+=1
if %N% lss 75 goto petla
:err
if exist %D%\sc.txt type %D%\sc.txt
echo M23_GPU7_BLAD - sterownik sie nie uruchomil
pause
exit /b 1
:koniec
findstr M23_GPU7_WLACZONE %D%\log.txt >nul || (pause & exit /b 1)
ping -n 3 127.0.0.1 >nul
:demo
del %D%\trojkat.txt >nul 2>&1
echo Otwieram okno z trojkatami. Zamknij je krzyzykiem, a pokaze wynik.
start "" /wait %D%\trojkat.exe
type %D%\trojkat.txt
findstr /c:"GPU STANELO" %D%\log.txt && type %D%\log.txt
echo Zrob zdjecie tego okna. GPU zostaje wlaczone do restartu telefonu.
pause

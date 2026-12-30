@echo off
rem Run as administrator on the M23: makes the GPU command processor run its first two commands. Once per boot.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23gpu3
if not exist %D% mkdir %D%
copy /y "%~dp0m23gpu3.sys" %D% >nul || goto err
copy /y "%~dp0a619_gmu.bin" %D% >nul || goto err
copy /y "%~dp0a630_sqe.fw" %D% >nul || goto err
del %D%\log.txt %D%\sc.txt >nul 2>&1
sc stop m23gpu3 >nul 2>&1
sc delete m23gpu3 >nul 2>&1
sc create m23gpu3 type= kernel start= demand binPath= %D%\m23gpu3.sys >nul || goto err
start "" /b cmd /c "sc start m23gpu3 > %D%\sc.txt 2>&1"
set N=0
:petla
ping -n 2 127.0.0.1 >nul
cls
type %D%\log.txt 2>nul
findstr KONIEC %D%\log.txt >nul 2>&1 && goto koniec
set /a N+=1
if %N% lss 75 goto petla
type %D%\sc.txt
:err
echo M23_GPU3_BLAD - test sie nie uruchomil
:koniec
ping -n 2 127.0.0.1 >nul
sc stop m23gpu3 >nul 2>&1
sc delete m23gpu3 >nul 2>&1
echo Zrob zdjecie tego okna.
pause

@echo off
rem Run as administrator on the M23, after d3d.cmd gave M23_D3D_OK. Lets Windows load our Direct3D 10 part for the Adreno card once, shows a turning cube in a window (10 seconds each way) and removes it again.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
if not exist "%PUBLIC%\Desktop\CMD M23.lnk" call "%~dp0skrot.cmd"
set L=%SystemRoot%\System32\m23d3d.dll
set D=C:\m23d3d
if not exist %D% mkdir %D%
copy /y "%~dp0d3dwin.exe" %D% >nul || goto err
copy /y "%~dp0m23d3d.dll" %D% >nul || goto err
echo Proba 1: sama biblioteka, kostka przez 10 sekund
set M23_LOG=1
%D%\d3dwin.exe %D%\m23d3d.dll > %D%\okno1.txt 2>&1
echo kod %errorlevel% >> %D%\okno1.txt
type %D%\okno1.txt
echo Proba 2: przez karte Adreno, kostka przez 10 sekund
if not exist %D%\stale.txt copy /y %D%\m23d3d.dll %L% >nul || goto err
%D%\d3dwin.exe > %D%\okno2.txt 2>&1
echo kod %errorlevel% >> %D%\okno2.txt
if not exist %D%\stale.txt del %L% >nul 2>&1
rem still in use by some program: Windows allows renaming, and nothing loads the new name
if not exist %D%\stale.txt if exist %L% ren %L% m23d3d-stary-%RANDOM%.dll
if not exist %D%\stale.txt if exist %L% echo UWAGA: biblioteka zostala w System32
type %D%\okno2.txt
echo Zrob zdjecie tego okna.
pause
exit /b 0
:err
echo M23_OKNO_BLAD - nie udalo sie skopiowac plikow
pause
exit /b 1

@echo off
rem Run as administrator on the M23, after S:\m23\wddm.cmd gave M23_WDDM_OK. Lets Windows load our Direct3D 10 part for the Adreno card once, draws two test pictures with the Adreno GPU and removes it again.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
if not exist "%PUBLIC%\Desktop\CMD M23.lnk" call "%~dp0skrot.cmd"
set L=%SystemRoot%\System32\m23d3d.dll
set D=C:\m23d3d
if not exist %D% mkdir %D%
copy /y "%~dp0d3dtest.exe" %D% >nul || goto err
copy /y "%~dp0m23d3d.dll" %D% >nul || goto err
echo Proba 1: sama biblioteka
set M23_LOG=1
%D%\d3dtest.exe %D%\m23d3d.dll > %D%\wynik1.txt 2>&1
echo kod %errorlevel% >> %D%\wynik1.txt
type %D%\wynik1.txt
echo Proba 2: przez karte Adreno
if not exist %D%\stale.txt copy /y %D%\m23d3d.dll %L% >nul || goto err
%D%\d3dtest.exe > %D%\wynik.txt 2>&1
echo kod %errorlevel% >> %D%\wynik.txt
if not exist %D%\stale.txt del %L% >nul 2>&1
rem still in use by some program: Windows allows renaming, and nothing loads the new name
if not exist %D%\stale.txt if exist %L% ren %L% m23d3d-stary-%RANDOM%.dll
if not exist %D%\stale.txt if exist %L% echo UWAGA: biblioteka zostala w System32
type %D%\wynik.txt
echo Zrob zdjecie tego okna.
pause
exit /b 0
:err
echo M23_D3D_BLAD - nie udalo sie skopiowac plikow
pause
exit /b 1

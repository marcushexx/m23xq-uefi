@echo off
rem Run as administrator on the M23, after okno.cmd gave M23_OKNO_OK. Keeps our Direct3D 10 part for the Adreno in Windows for good. d3d-usun.cmd takes it out again.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set L=%SystemRoot%\System32\m23d3d.dll
set D=C:\m23d3d
if not exist %D% mkdir %D%
copy /y "%~dp0d3dwin.exe" %D% >nul || goto err
copy /y "%~dp0m23d3d.dll" %D% >nul || goto err
copy /y "%~dp0adreno.cmd" %D% >nul || goto err
if exist %L% del %L% >nul 2>&1
rem still in use by some program: Windows allows renaming
if exist %L% ren %L% m23d3d-stary-%RANDOM%.dll
set M23_LOG=1
echo Proba 1: karta Adreno, kostka przez 10 sekund
copy /y %D%\m23d3d.dll %L% >nul || goto err
%D%\d3dwin.exe > %D%\stale1.txt 2>&1
if errorlevel 1 (type %D%\stale1.txt & goto cofnij)
type %D%\stale1.txt
echo Proba 2: jak zwykly program, z wyborem Adreno w Windows
reg add HKCU\Software\Microsoft\DirectX\UserGpuPreferences /v "%D%\d3dwin.exe" /t REG_SZ /d "GpuPreference=2;" /f >nul
%D%\d3dwin.exe zwykly > %D%\stale2.txt 2>&1
type %D%\stale2.txt
echo Proba 3: program bez przydzialu nie moze dostac tej biblioteki
copy /y %D%\d3dwin.exe %D%\obcy.exe >nul || goto cofnij
reg delete HKCU\Software\Microsoft\DirectX\UserGpuPreferences /v "%D%\obcy.exe" /f >nul 2>&1
%D%\obcy.exe 3 > %D%\stale3.txt 2>&1
type %D%\stale3.txt
findstr /c:"rysuje Adreno" %D%\stale3.txt >nul && goto cofnij
echo Proba 4: explorer i Menedzer zadan, 25 sekund. Pulpit na chwile zniknie.
taskkill /f /im explorer.exe >nul 2>&1
start "" explorer.exe
start "" taskmgr.exe
ping -n 26 127.0.0.1 >nul
powershell -NoProfile -Command "if (Get-WinEvent -FilterHashtable @{LogName='Application';ProviderName='Application Error';StartTime=(Get-Date).AddSeconds(-30)} -ErrorAction SilentlyContinue) { exit 1 }" || goto cofnij
tasklist /fi "imagename eq explorer.exe" | findstr /i explorer.exe >nul || goto cofnij
echo pulpit dziala
echo zainstalowane> %D%\stale.txt
echo M23_STALE_OK - biblioteka zostaje w Windows
echo Zrob zdjecie tego okna.
pause
exit /b 0
:cofnij
if exist %L% del %L% >nul 2>&1
if exist %L% ren %L% m23d3d-stary-%RANDOM%.dll
del %D%\stale.txt >nul 2>&1
tasklist /fi "imagename eq explorer.exe" | findstr /i explorer.exe >nul || start "" explorer.exe
echo M23_STALE_BLAD - biblioteka usunieta z Windows. Zrob zdjecie tego okna.
pause
exit /b 1
:err
echo M23_STALE_BLAD - nie udalo sie skopiowac plikow
pause
exit /b 1

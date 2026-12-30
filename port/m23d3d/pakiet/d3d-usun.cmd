@echo off
rem Run as administrator on the M23: takes our Direct3D part out of Windows again.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set L=%SystemRoot%\System32\m23d3d.dll
if exist %L% del %L% >nul 2>&1
if exist %L% ren %L% m23d3d-stary-%RANDOM%.dll
del C:\m23d3d\stale.txt >nul 2>&1
if exist %L% (echo M23_USUN_BLAD) else echo M23_USUN_OK - programy znow rysuja bez Adreno
pause

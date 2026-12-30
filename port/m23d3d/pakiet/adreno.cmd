@echo off
rem adreno.cmd "C:\folder\program.exe": asks Windows to give this program the Adreno card. Same as Settings - System - Display - Graphics.
if "%~1"=="" (echo Uzycie: adreno.cmd "C:\folder\program.exe" & exit /b 1)
if not exist "%~f1" (echo Nie ma pliku "%~f1" & exit /b 1)
reg add HKCU\Software\Microsoft\DirectX\UserGpuPreferences /v "%~f1" /t REG_SZ /d "GpuPreference=2;" /f >nul && echo Gotowe: "%~f1" dostanie Adreno po ponownym uruchomieniu

@echo off
rem Run as administrator on the M23: removes the graphics card and its automatic start.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
schtasks /delete /tn M23WDDM /f >nul 2>&1
C:\m23wddm\m23wddm.exe remove
pause

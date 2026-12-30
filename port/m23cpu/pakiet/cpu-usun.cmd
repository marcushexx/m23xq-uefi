@echo off
rem Run as administrator on the M23: stops the CPU speed driver and its automatic start.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
schtasks /delete /tn M23CPU /f >nul 2>&1
sc stop m23cpu >nul 2>&1
sc delete m23cpu
pause

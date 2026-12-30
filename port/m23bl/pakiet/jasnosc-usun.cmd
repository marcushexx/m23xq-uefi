@echo off
rem Run as administrator on the M23: removes the brightness driver, its icon and its automatic start.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
schtasks /delete /tn M23JASNOSC /f >nul 2>&1
sc stop m23bl >nul 2>&1
sc delete m23bl
del "%PUBLIC%\Desktop\Jasnosc.lnk" >nul 2>&1
pause

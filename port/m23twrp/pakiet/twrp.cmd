@echo off
rem Restarts the M23 straight into TWRP. Started by the desktop shortcut, needs administrator.
net session >nul 2>&1 || (echo Uruchom jako administrator. & pause & exit /b 1)
set K=HKLM\SYSTEM\CurrentControlSet\Services\m23twrp
sc stop m23twrp >nul 2>&1
reg add %K% /v blad /t REG_DWORD /d 255 /f >nul
sc start m23twrp >nul
sc stop m23twrp >nul 2>&1
reg query %K% /v blad | findstr /r /c:"0x0$" >nul || goto err
echo M23: restart do TWRP...
shutdown /r /t 0
exit /b 0
:err
echo M23_TWRP_BLAD - nie restartuje. Zrob zdjecie tego okna:
reg query %K%
pause
exit /b 1

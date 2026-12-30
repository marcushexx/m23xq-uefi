@echo off
rem Run as administrator on the M23: puts a "TWRP" shortcut on the desktop. Does not restart anything.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23twrp
if not exist %D% mkdir %D%
sc stop m23twrp >nul 2>&1
sc delete m23twrp >nul 2>&1
copy /y "%~dp0m23twrp.sys" %D% >nul || goto err
copy /y "%~dp0twrp.cmd" %D% >nul || goto err
sc create m23twrp type= kernel start= demand binPath= %D%\m23twrp.sys >nul || goto err
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; $p=[Environment]::GetFolderPath('CommonDesktopDirectory')+'\TWRP.lnk'; $s=(New-Object -ComObject WScript.Shell).CreateShortcut($p); $s.TargetPath='C:\m23twrp\twrp.cmd'; $s.IconLocation='shell32.dll,238'; $s.Save(); $b=[IO.File]::ReadAllBytes($p); $b[21]=$b[21] -bor 32; [IO.File]::WriteAllBytes($p,$b)" || goto err
echo M23_SKROT_GOTOWY - na pulpicie jest ikona TWRP
pause
exit /b 0
:err
echo M23_SKROT_BLAD - zrob zdjecie tego okna
pause
exit /b 1

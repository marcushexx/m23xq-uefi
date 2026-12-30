@echo off
rem Run as administrator on the M23: puts a "CMD M23" shortcut on the desktop. It opens cmd as administrator, in S:\m23, with S: already connected.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & exit /b 1)
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; $p=[Environment]::GetFolderPath('CommonDesktopDirectory')+'\CMD M23.lnk'; $s=(New-Object -ComObject WScript.Shell).CreateShortcut($p); $s.TargetPath=$env:SystemRoot+'\System32\cmd.exe'; $s.Arguments='/k title CMD M23 & (if not exist S:\m23 mountvol S: /S) & cd /d S:\m23'; $s.IconLocation=$env:SystemRoot+'\System32\cmd.exe,0'; $s.Save(); $b=[IO.File]::ReadAllBytes($p); $b[21]=$b[21] -bor 32; [IO.File]::WriteAllBytes($p,$b)" || (echo M23_SKROT_BLAD & exit /b 1)
echo M23_SKROT_GOTOWY - na pulpicie jest ikona CMD M23
exit /b 0

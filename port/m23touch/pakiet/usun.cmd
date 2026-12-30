@echo off
rem Undo install.cmd (run as administrator)
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
for /f %%i in ('powershell -NoProfile -Command "(Get-WindowsDriver -Online | Where-Object { $_.OriginalFileName -like '*m23touch.inf' }).Driver"') do pnputil /delete-driver %%i /uninstall /force
bcdedit /set {current} testsigning off
certutil -delstore TrustedPublisher "M23 touch test" >nul
certutil -delstore Root "M23 touch test" >nul
echo M23_DOTYK_USUNIETY - zrestartuj telefon
pause

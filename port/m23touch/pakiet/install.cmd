@echo off
rem Run as administrator on the M23: trusts the home-made certificate, installs the touch driver, turns on test mode.
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23touch
if not exist %D% mkdir %D%
copy /y "%~dp0*.*" %D% >nul || goto err
certutil -f -addstore Root %D%\m23touch.cer >nul || goto err
certutil -f -addstore TrustedPublisher %D%\m23touch.cer >nul || goto err
bcdedit /set {current} testsigning on || goto err
rem The clock starts in 2022, before the certificate was made
powershell -NoProfile -Command "if ((Get-Date) -lt [datetime]'2026-12-30') { Set-Date '2026-12-30T12:00:00' }"
pnputil /add-driver %D%\m23touch.inf /install
if not %errorlevel%==0 if not %errorlevel%==3010 if not %errorlevel%==259 goto err
echo.
echo M23_DOTYK_ZAINSTALOWANY - zrestartuj telefon: Start, Zasilanie, Uruchom ponownie
pause
exit /b 0
:err
echo M23_DOTYK_BLAD - zrob zdjecie tego okna
pause
exit /b 1

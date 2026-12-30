@echo off
rem Run as administrator on the M23: turns the GPU's always-on half on in 5 small steps, reads it, puts it back. Installs nothing permanent.
setlocal
net session >nul 2>&1 || (echo Uruchom okno cmd jako administrator. & pause & exit /b 1)
if /i not "%PROCESSOR_ARCHITECTURE%"=="ARM64" (echo To nie jest M23. & pause & exit /b 1)
set D=C:\m23gpu
set K=HKLM\SYSTEM\CurrentControlSet\Services\m23gpu
if not exist %D% mkdir %D%
copy /y "%~dp0m23gpu.sys" %D% >nul || goto err
sc stop m23gpu >nul 2>&1
sc delete m23gpu >nul 2>&1
sc create m23gpu type= kernel start= demand binPath= %D%\m23gpu.sys >nul || goto err
echo M23 GPU test v2 %DATE% %TIME% > %D%\wynik.txt
echo M23 GPU test v2
for %%S in (1 2 3 4 5) do call :etap %%S || goto stop
echo.
echo M23_GPU_OK - wszystkie etapy przeszly
echo M23_GPU_OK >> %D%\wynik.txt
goto koniec
:etap
echo Etap %1 z 5 ...
echo Etap %1 start >> %D%\wynik.txt
fsutil volume flush C: >nul 2>&1
rem Time to see the step number on the screen in case the phone hangs
ping -n 3 127.0.0.1 >nul
reg add %K% /v Etap /t REG_DWORD /d %1 /f >nul
reg add %K% /v blad /t REG_DWORD /d 255 /f >nul
sc start m23gpu > %D%\sc.txt 2>&1
if errorlevel 1 (type %D%\sc.txt & type %D%\sc.txt >> %D%\wynik.txt & exit /b 1)
sc stop m23gpu >nul 2>&1
for /f "tokens=1,3" %%A in ('reg query %K% ^| findstr /r "etap zegar_ zasilanie_ licznik_ SMMU_ blad wykonany"') do (
  echo    %%A = %%B
  echo    %%A = %%B >> %D%\wynik.txt
)
reg query %K% /v blad | findstr /r /c:"0x0$" >nul || exit /b 1
exit /b 0
:stop
echo.
echo M23_GPU_STOP - test zatrzymal sie, telefon dziala dalej
echo M23_GPU_STOP >> %D%\wynik.txt
goto koniec
:err
echo M23_GPU_BLAD - nie udalo sie zaladowac testu
:koniec
sc stop m23gpu >nul 2>&1
sc delete m23gpu >nul 2>&1
echo Zrob zdjecie tego okna.
pause

@echo off
rem Run as administrator on the M23: draws what the Windows desktop draws, on the Adreno, and compares it with Microsoft's renderer.
rem Only the test program uses the new library: the copy in System32 is put back at the end.
setlocal
set L=%SystemRoot%\System32\m23d3d.dll
set D=C:\m23d3d
if not exist %D% mkdir %D%
copy /y "%~dp0d3ddesk.exe" %D% >nul || goto err
if exist %D%\przed.dll del %D%\przed.dll
if exist %L% copy /y %L% %D%\przed.dll >nul
if exist %L% ren %L% m23d3d-stary-%RANDOM%.dll
copy /y "%~dp0m23d3d.dll" %L% >nul || goto wroc
echo Rysuje Adreno, porownanie z wzorcem Microsoftu
%D%\d3ddesk.exe adreno > %D%\pulpit.txt 2>&1
type %D%\pulpit.txt
:wroc
if exist %L% ren %L% m23d3d-stary-%RANDOM%.dll
if exist %D%\przed.dll copy /y %D%\przed.dll %L% >nul
if exist %D%\przed.dll fc /b %D%\przed.dll %L% >nul && echo poprzednia biblioteka przywrocona
del %SystemRoot%\System32\m23d3d-stary-*.dll >nul 2>&1
echo Zrob zdjecie tego okna.
pause
exit /b 0
:err
echo M23_DESK_BLAD - nie udalo sie skopiowac plikow
pause
exit /b 1

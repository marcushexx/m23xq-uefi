@echo off
rem Shows what the touch driver reported (read only)
reg query HKLM\SYSTEM\CurrentControlSet\Services\m23touch\Parameters
pnputil /enum-devices /deviceid ACPI\M23T0001
bcdedit /enum {current} | findstr /i testsigning
pause

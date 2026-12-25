@echo off
rem Runs every test at once. Optional: test.bat "path\to\the original fumee_drift.asi"
setlocal
cd /d "%~dp0"
if not defined VCINSTALLDIR for /d %%v in ("%ProgramFiles%\Microsoft Visual Studio\*") do for /d %%e in ("%%~v\*") do if exist "%%~e\VC\Auxiliary\Build\vcvars64.bat" set "VCV=%%~e\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCINSTALLDIR call "%VCV%" >nul || exit /b 1
if not "%~1"=="" cmake -DORIGINAL_ASI="%~1" -S . -B build >nul || exit /b 1
cmake --build build || exit /b 1
ctest --test-dir build -j3 -V

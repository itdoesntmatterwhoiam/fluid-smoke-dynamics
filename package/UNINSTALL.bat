@echo off
setlocal EnableDelayedExpansion
title Fluid Smoke Dynamics - uninstall
if not defined SMOKE_TEST tasklist | findstr /i "larp.exe larp-znver5 vodka.exe" >nul && (echo  Close the game first. & goto fin)
set "L=%~1"
if not defined L for %%d in ("%~dp0.." "%~dp0..\.." "C:\LMB" "D:\LMB" "E:\LMB" "F:\LMB" "C:\Vodka" "D:\Vodka" "E:\Vodka" "F:\Vodka") do if not defined L (if exist "%%~d\bin\plugins\Fluid Smoke Dynamics.asi" (set "L=%%~fd") else if exist "%%~d\plugins\Fluid Smoke Dynamics.asi" set "L=%%~fd")
if not defined L (echo  Drag the game folder here and press Enter: & set /p "L=> ")
set "L=!L:"=!"
set "P=!L!\bin\plugins"
if exist "!L!\vise_core.dll" set "P=!L!\plugins"
if exist "!L!\plugins\Fluid Smoke Dynamics.asi" set "P=!L!\plugins"
if exist "!P!\Fluid Smoke Dynamics Menu.asi" del "!P!\Fluid Smoke Dynamics Menu.asi"
if exist "!P!\Fluid Smoke Dynamics.*" del /q "!P!\Fluid Smoke Dynamics.*"
if exist "!P!\Fluid Smoke Dynamics.asi" (echo  FAILED: the file is still there.) else (echo  Fluid Smoke Dynamics removed. The game's own smoke is back.)
:fin
echo.
if "%~2"=="" pause

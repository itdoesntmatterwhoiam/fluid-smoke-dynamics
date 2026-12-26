@echo off
setlocal EnableDelayedExpansion
title Fluid Smoke Dynamics @VERSION@ - install
cd /d "%~dp0"
echo.
echo  Fluid Smoke Dynamics @VERSION@ for LMB and Vodka
echo  -------------------------------------------------
if not defined SMOKE_TEST tasklist | findstr /i "larp.exe larp-znver5 vodka.exe" >nul && (echo  Close the game first. & goto fin)
set "L=%~1"
if not defined L for %%d in ("%~dp0.." "%~dp0..\.." "C:\LMB" "D:\LMB" "E:\LMB" "F:\LMB" "C:\Vodka" "D:\Vodka" "E:\Vodka" "F:\Vodka") do if not defined L (if exist "%%~d\bin\vise_core.dll" (set "L=%%~fd") else if exist "%%~d\vise_core.dll" set "L=%%~fd")
if not defined L (
 echo  LMB folder not found automatically.
 echo  Drag the game folder here ^(LMB, Vodka...^) and press Enter:
 set /p "L=> "
)
set "L=!L:"=!"
set "B=!L!\bin"
if exist "!L!\vise_core.dll" set "B=!L!"
if not exist "!B!\vise_core.dll" (echo. & echo  ERROR: VISE was not found in "!B!". & echo  You need LMB or Vodka 0.8.1 or later with VISE installed ^(vise_core.dll^). & goto fin)
if not exist "!B!\plugins" mkdir "!B!\plugins"
set "P=!B!\plugins"
set NEW="Fluid Smoke Dynamics.asi" "Fluid Smoke Dynamics Menu.asi"
rem Other smoke mods that must not run beside this one: the versions before the new name, and the Light edition.
set OLD="fumee_drift.asi" "drift_smoke_menu.asi" "Fluid Smoke Dynamics Light.asi" "Fluid Smoke Menu.asi"
rem 1. Save what is there now, in a folder that does not exist yet.
set "K="
for %%f in (%OLD% %NEW%) do if exist "!P!\%%~f" set "K=y"
if defined K (
 set "K=!B!\Fluid Smoke Dynamics backup"
 for /l %%n in (2,1,99) do if exist "!K!" set "K=!B!\Fluid Smoke Dynamics backup %%n"
 mkdir "!K!" || (echo  ERROR: backup failed, nothing was changed. & goto fin)
 for %%f in (%OLD% %NEW% "fumee_drift.ini" "Fluid Smoke Dynamics.ini" "Fluid Smoke Dynamics Light.ini") do if exist "!P!\%%~f" copy /y "!P!\%%~f" "!K!\" >nul || (echo  ERROR: backup failed, nothing was changed. & goto fin)
 echo  Your previous version was saved in "!K!".
)
rem 2. The new files.
for %%f in (%NEW%) do copy /y "files\%%~f" "!P!\" >nul || (echo  ERROR: copy failed. & goto fin)
for %%f in (%NEW%) do fc /b "files\%%~f" "!P!\%%~f" >nul || (echo  ERROR: the copy does not match. & goto fin)
rem 3. Settings carry over from the old name.
if not exist "!P!\Fluid Smoke Dynamics.ini" if exist "!P!\fumee_drift.ini" copy /y "!P!\fumee_drift.ini" "!P!\Fluid Smoke Dynamics.ini" >nul || (echo  ERROR: your settings could not be carried over. & goto fin)
set "N=Y"
if exist "!P!\Fluid Smoke Dynamics.ini" (
 set "N=N"
 if "%~2"=="" (
  echo.
  echo  Use the recommended settings (Realistic)? Your current ones are saved first.
  set /p "N= Y = new settings, N = keep mine: "
 )
)
if /i "!N:~0,1!"=="Y" (
 if exist "!P!\Fluid Smoke Dynamics.ini" (copy /y "!P!\Fluid Smoke Dynamics.ini" "!P!\Fluid Smoke Dynamics.before_@VERSION@.ini" >nul || (echo  ERROR: your settings could not be saved, so they were kept. & goto fin))
 copy /y "recommended\Fluid Smoke Dynamics.ini" "!P!\" >nul && echo  New settings installed.
) else echo  Your settings are kept.
rem 4. Take the old mod out. It is in the backup folder.
for %%f in (%OLD%) do if exist "!P!\%%~f" (
 del "!P!\%%~f"
 if exist "!P!\%%~f" (echo  ERROR: "%%~f" could not be removed. Delete it from "!P!" yourself, or two smoke mods run at once. & goto fin)
 echo  Removed %%~f, it is in the backup.
)
if exist "!P!\fumee_drift.ini" if exist "!K!\fumee_drift.ini" del "!P!\fumee_drift.ini"
if exist "!B!\scripts\fumee_drift.luau" del "!B!\scripts\fumee_drift.luau"
echo.
echo  Installed in "!B!\plugins".
echo  In game: turn on DLSS + Ray Reconstruction. Settings: VISE menu, Extensions ^& Custom Menus
:fin
echo.
if "%~2"=="" pause

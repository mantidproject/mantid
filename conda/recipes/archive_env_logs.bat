@echo on
setlocal

set build_env_prefix=%1
set host_env_prefix=%2
set package_name=%3
set log_dir=..\..\..\env_logs\win-64

if not defined PIXI_CACHE_DIR set "PIXI_CACHE_DIR=%SRC_DIR%\..\pixi_cache"
set "pixi_manifest=%~dp0..\..\pixi.toml"
set pixi_cmd=pixi run --manifest-path "%pixi_manifest%" --frozen -e package-standalone

if not exist %log_dir% mkdir %log_dir%
if %package_name%==mantid (
  call %pixi_cmd% conda list --explicit base > %log_dir%\base_environment.txt 2>&1
  if errorlevel 1 echo Failed to write base conda list output to file
)

call %pixi_cmd% conda list --explicit --prefix %host_env_prefix% > %log_dir%\%package_name%_host_environment.txt 2>&1
if errorlevel 1 echo Failed to write %package_name% host environment conda list output to file
call %pixi_cmd% conda list --explicit --prefix %build_env_prefix% > %log_dir%\%package_name%_build_environment.txt 2>&1
if errorlevel 1 echo Failed to write %package_name% build environment conda list output to file

endlocal
exit /b 0

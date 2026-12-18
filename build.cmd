@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "CONFIG=Release"
if /i "%~1"=="Debug" set "CONFIG=Debug"
if /i "%~1"=="Release" set "CONFIG=Release"
if "%~1"=="" goto findtools
if /i "%~1"=="Debug" goto findtools
if /i "%~1"=="Release" goto findtools
echo Usage: build.cmd [Release^|Debug]
goto fail

:findtools
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto missing
set "VSROOT="
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT goto missing
set "MSBUILD=%VSROOT%\MSBuild\Current\Bin\amd64\MSBuild.exe"
if not exist "%MSBUILD%" set "MSBUILD=%VSROOT%\MSBuild\Current\Bin\MSBuild.exe"
if not exist "%MSBUILD%" goto missing
set "HYDRASIM_VCVARS64=%VSROOT%\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%HYDRASIM_VCVARS64%" goto missing
if not exist ".hydra\logs" mkdir ".hydra\logs"
echo Visual Studio installation: "%VSROOT%"
echo Native MSBuild: "%MSBUILD%"
echo Building HydraSIM v0.16.2 [P162-SIMIT-03] - %CONFIG% x64
"%MSBUILD%" "HydraSIM.sln" /m /t:Rebuild /p:Configuration=%CONFIG% /p:Platform=x64 /p:VcpkgEnabled=false /nr:false /fl /flp:logfile=.hydra\logs\solution-%CONFIG%.log;verbosity=normal
if errorlevel 1 goto buildfailed

echo Running native core and compiler/deployment smoke tests...
"bin\x64\%CONFIG%\HydraPLANT.exe" --native-smoke
if errorlevel 1 goto testfailed
echo.
echo SUCCESS: all three applications built and native tests passed.
echo HydraPLANT: bin\x64\%CONFIG%\HydraPLANT.exe
echo HydraTrace: bin\x64\%CONFIG%\HydraTrace.exe
echo HydraDEV:   bin\x64\%CONFIG%\HydraDEV.exe
echo PLCSIM V5 helper: bin\x64\%CONFIG%\HydraS7Bridge.exe
popd
exit /b 0

:missing
echo ERROR: Visual Studio C++ Build Tools were not found.
echo Open Visual Studio Installer and install or modify an installation:
echo   Desktop development with C++ workload
echo   MSVC v143 x64/x86 build tools and Windows 10 or 11 SDK
echo The .NET SDK alone is insufficient. Do not use dotnet build.
goto fail
:buildfailed
echo ERROR: Native solution build failed. See .hydra\logs\solution-%CONFIG%.log.
echo If MSB8020 appears, install the v143 toolset in Visual Studio Installer.
echo If MSB8036 appears, install a Windows SDK in Visual Studio Installer.
goto fail
:testfailed
echo ERROR: The native smoke test failed. See .hydra\logs\HydraPLANT-checks-*.log and .hydra\builds.
popd
exit /b 2
:fail
popd
exit /b 1

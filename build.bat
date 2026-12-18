@echo off
setlocal EnableExtensions

REM ---------------------------------------------------------------
REM Build OVMF.fd (OvmfPkgX64 + MoeRainPkg) with VS2026.
REM
REM Usage:
REM   build.bat              Build DEBUG, incremental
REM   build.bat RELEASE      Build RELEASE
REM   build.bat DUET         Build the legacy BIOS X64 RELEASE test disk
REM   build.bat PVE          Build KVM/PVE RELEASE with iPXE and split pflash
REM   build.bat DUET modern  Single-screen logo variant (also PVE or RELEASE)
REM   build.bat DUET thinkpad  ThinkPad X201i Legacy BIOS disk and update files
REM   build.bat DEBUG clean  Remove Build\OvmfX64 first
REM
REM Optional environment variables:
REM   IASL_PATH    Folder containing iasl.exe
REM   NASM_PREFIX  Folder containing nasm.exe
REM   PYTHON_COMMAND  Python interpreter (default: python)
REM ---------------------------------------------------------------

set "WORKSPACE=%~dp0"
if "%WORKSPACE:~-1%"=="\" set "WORKSPACE=%WORKSPACE:~0,-1%"
pushd "%WORKSPACE%" >nul 2>&1
if errorlevel 1 (
  echo ERROR: cannot enter "%WORKSPACE%".
  exit /b 1
)

set "TOOLCHAIN=VS2026"
set "ARCH=X64"
set "PLATFORM_DSC=OvmfPkg\OvmfPkgX64.dsc"

set "TARGET=DEBUG"
if /I "%~1"=="DEBUG"   set "TARGET=DEBUG"
if /I "%~1"=="RELEASE" set "TARGET=RELEASE"
set "OUTPUT_TREE=OvmfX64"
set "ARTIFACT=OVMF.fd"
set "BUILD_ARGS=-D FD_SIZE_4MB"
if /I "%~1"=="PVE" (
  set "TARGET=RELEASE"
  set "BUILD_ARGS=-D FD_SIZE_4MB -D MOERAIN_PVE=TRUE -D PVSCSI_ENABLE=TRUE -D MPT_SCSI_ENABLE=TRUE -D LSI_SCSI_ENABLE=TRUE -D TPM2_ENABLE=TRUE -D NETWORK_TLS_ENABLE=TRUE -D NETWORK_IP6_ENABLE=TRUE -D NETWORK_HTTP_BOOT_ENABLE=TRUE"
)
if /I "%~1"=="DUET" (
  set "PLATFORM_DSC=DuetPkg\DuetPkgX64.dsc"
  set "TARGET=RELEASE"
  set "OUTPUT_TREE=DuetPkgX64"
  set "ARTIFACT=MoeRain-Duet.img"
  set "BUILD_ARGS="
)

set "CLEAN="
if /I "%~1"=="clean"   set "CLEAN=clean"
if /I "%~2"=="clean"   set "CLEAN=clean"
if /I "%~3"=="clean"   set "CLEAN=clean"
set "MODERN="
set "THINKPAD="
if /I "%~1"=="DUET" if /I "%~2"=="thinkpad" set "THINKPAD=1"
if /I "%~1"=="DUET" if /I "%~3"=="thinkpad" set "THINKPAD=1"
if /I "%~2"=="modern" set "MODERN=1"
if /I "%~3"=="modern" set "MODERN=1"
set "EXPORT_DIR=%WORKSPACE%\Build\MoeRain"
set "RESOURCE_DIR=%WORKSPACE%\Build\MoeRain"
if defined THINKPAD (
  set "MODERN=1"
  set "LOGO_ARG=thinkpad"
) else (
  set "LOGO_ARG="
)
if defined MODERN (
  set "RESOURCE_DIR=%WORKSPACE%\Build\MoeRainModern"
  set "OUTPUT_TREE=%OUTPUT_TREE%Modern"
  set "EXPORT_DIR=%WORKSPACE%\Build\MoeRainModern\OVMF"
  if /I "%~1"=="PVE" set "EXPORT_DIR=%WORKSPACE%\Build\MoeRainModern\PVE"
  if /I "%~1"=="DUET" set "EXPORT_DIR=%WORKSPACE%\Build\MoeRainModern\DUET"
)

if defined THINKPAD (
  set "OUTPUT_TREE=DuetPkgX64ThinkPad"
  set "EXPORT_DIR=%WORKSPACE%\Build\MoeRainThinkPad\DUET"
)
if not defined PYTHON_COMMAND set "PYTHON_COMMAND=python"

set "BUILD_DIR=%WORKSPACE%\Build\%OUTPUT_TREE%\%TARGET%_%TOOLCHAIN%"
set "OVMF_FD=%BUILD_DIR%\FV\OVMF.fd"

echo ============================================================
echo  %OUTPUT_TREE% build: %ARCH% / %TARGET% / %TOOLCHAIN%
echo  Platform:   %PLATFORM_DSC%
echo  Output:     %BUILD_DIR%\FV\%ARTIFACT%
echo ============================================================

REM --- 1. Python -------------------------------------------------------
%PYTHON_COMMAND% --version >nul 2>&1
if errorlevel 1 (
  echo ERROR: Python not found. Install Python 3.10+ and add it to PATH.
  goto :fail
)

REM Keep edk2toollib's child-process decoding in sync with the system ANSI
REM code page (localized nmake/compiler output). Avoids UnicodeDecodeError
REM when the terminal/Python defaults to UTF-8 on a CP936 system.
for /f "delims=" %%E in ('%PYTHON_COMMAND% -c "import ctypes;print('cp'+str(ctypes.windll.kernel32.GetACP()))"') do set "PYTHONIOENCODING=%%E"

REM --- 2. NASM ---------------------------------------------------------
where nasm >nul 2>&1
if errorlevel 1 if defined NASM_PREFIX if exist "%NASM_PREFIX%\nasm.exe" set "PATH=%NASM_PREFIX%;%PATH%"
where nasm >nul 2>&1
if errorlevel 1 (
  echo ERROR: nasm.exe not found.
  echo        Install NASM and add it to PATH, or set NASM_PREFIX.
  echo        https://www.nasm.us/
  goto :fail
)

REM --- 3. iasl (ACPICA) ------------------------------------------------
if defined IASL_PATH if exist "%IASL_PATH%\iasl.exe" set "PATH=%IASL_PATH%;%PATH%"
where iasl >nul 2>&1
if errorlevel 1 (
  echo ERROR: iasl.exe not found.
  echo        Install ACPICA iasl and add it to PATH, or set IASL_PATH
  echo        to the folder containing iasl.exe.
  echo        https://www.acpica.org/downloads/binary-tools
  goto :fail
)

if /I "%CLEAN%"=="clean" (
  echo [1/5] Removing "%WORKSPACE%\Build\%OUTPUT_TREE%" ...
  if exist "%WORKSPACE%\Build\%OUTPUT_TREE%" rmdir /s /q "%WORKSPACE%\Build\%OUTPUT_TREE%"
)

REM --- 4. Python requirements and BaseTools ----------------------------
%PYTHON_COMMAND% -c "import edk2toolext, edk2toollib, antlr4" >nul 2>&1
if errorlevel 1 (
  echo [2/5] Installing pip-requirements.txt ...
  %PYTHON_COMMAND% -m pip install -r "%WORKSPACE%\pip-requirements.txt"
  if errorlevel 1 goto :fail
)

if not exist "%WORKSPACE%\BaseTools\Bin\Win32\GenFw.exe" (
  echo [3/5] Building BaseTools ...
  %PYTHON_COMMAND% "%WORKSPACE%\BaseTools\Edk2ToolsBuild.py" -t %TOOLCHAIN%
  if errorlevel 1 goto :fail
) else (
  echo [3/5] BaseTools already built.
)

if not exist "%WORKSPACE%\BaseTools\Bin\Win32\GenFw.exe" (
  echo ERROR: BaseTools build did not produce BaseTools\Bin\Win32\GenFw.exe.
  goto :fail
)

REM --- 5. edk2 environment ---------------------------------------------
echo [4/5] Setting up edk2 environment ...
call "%WORKSPACE%\edksetup.bat" %TOOLCHAIN%
if errorlevel 1 goto :fail

REM --- 6. Build --------------------------------------------------------
REM StrGather reads C sources with Python's default text encoding.
set "PYTHONUTF8=1"
if /I "%~1"=="PVE" if not exist "%WORKSPACE%\USTC iPXE\esp.img" (
  echo Missing USTC iPXE\esp.img
  goto :fail
)
if exist "%WORKSPACE%\USTC iPXE\esp.img" (
  if not exist "%RESOURCE_DIR%" mkdir "%RESOURCE_DIR%"
  copy /y "%WORKSPACE%\USTC iPXE\esp.img" "%RESOURCE_DIR%\USTC.img" >nul
  if errorlevel 1 goto :fail
  if /I "%~1"=="DUET" set "BUILD_ARGS=-D MOERAIN_IPXE=TRUE"
)

if defined MODERN (
  if not exist "%EXPORT_DIR%" mkdir "%EXPORT_DIR%"
  %PYTHON_COMMAND% MoeRainPkg\Tools\GenModernLogo.py %LOGO_ARG%
  if errorlevel 1 goto :fail
  set "BUILD_ARGS=%BUILD_ARGS% -D MOERAIN_MODERN=TRUE"
)
if defined THINKPAD set "BUILD_ARGS=%BUILD_ARGS% -D MOERAIN_THINKPAD=TRUE"
echo [5/5] Building firmware ...
REM Use the explicit wrapper: invoking "build" here would re-enter this script.
call "%WORKSPACE%\BaseTools\BinWrappers\WindowsLike\build.bat" -a %ARCH% -t %TOOLCHAIN% -b %TARGET% -p %PLATFORM_DSC% %BUILD_ARGS%
if errorlevel 1 goto :fail

if /I "%~1"=="DUET" (
  %PYTHON_COMMAND% "%WORKSPACE%\DuetPkg\MakeImage.py" "%BUILD_DIR%"
  if errorlevel 1 goto :fail
  if defined MODERN (
    for %%F in (MoeRain-Duet.img EFILDR16 MOERAIN.FV) do (
      copy /y "%BUILD_DIR%\FV\%%F" "%EXPORT_DIR%\%%F" >nul
      if errorlevel 1 goto :fail
    )
    echo Modern DUET: %EXPORT_DIR%
  )
  echo BUILD OK: %BUILD_DIR%\FV\%ARTIFACT%
  popd
  endlocal
  exit /b 0
)

if not exist "%OVMF_FD%" (
  echo ERROR: build completed but "%OVMF_FD%" was not created.
  goto :fail
)

set "OVMF_OUT=%WORKSPACE%\OVMF.fd"
if defined MODERN set "OVMF_OUT=%EXPORT_DIR%\OVMF.fd"
copy /y "%OVMF_FD%" "%OVMF_OUT%" >nul
if errorlevel 1 goto :fail
if /I "%~1"=="PVE" (
  for %%F in (OVMF.fd OVMF_CODE.fd OVMF_VARS.fd) do (
    copy /y "%BUILD_DIR%\FV\%%F" "%EXPORT_DIR%\%%F" >nul
    if errorlevel 1 goto :fail
  )
  echo PVE pflash images: %EXPORT_DIR%
)

echo.
echo BUILD OK: %OVMF_OUT%
for %%F in ("%OVMF_OUT%") do echo   Size: %%~zF bytes    Time: %%~tF
popd
endlocal
exit /b 0

:fail
echo.
echo BUILD FAILED.
popd
endlocal
exit /b 1

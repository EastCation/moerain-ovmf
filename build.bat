@echo off
setlocal EnableExtensions

REM ---------------------------------------------------------------
REM Build OVMF.fd (OvmfPkgX64 + MoeRainPkg) with VS2026.
REM
REM Usage:
REM   build.bat              Build DEBUG, incremental
REM   build.bat RELEASE      Build RELEASE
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

set "CLEAN="
if /I "%~1"=="clean"   set "CLEAN=clean"
if /I "%~2"=="clean"   set "CLEAN=clean"

if not defined PYTHON_COMMAND set "PYTHON_COMMAND=python"

set "BUILD_DIR=%WORKSPACE%\Build\OvmfX64\%TARGET%_%TOOLCHAIN%"
set "OVMF_FD=%BUILD_DIR%\FV\OVMF.fd"

echo ============================================================
echo  OVMF build: %ARCH% / %TARGET% / %TOOLCHAIN%
echo  Platform:   %PLATFORM_DSC%
echo  Output:     %BUILD_DIR%\FV\OVMF.fd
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
  echo [1/5] Removing "%WORKSPACE%\Build\OvmfX64" ...
  if exist "%WORKSPACE%\Build\OvmfX64" rmdir /s /q "%WORKSPACE%\Build\OvmfX64"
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
findstr /I /C:"MoeRainPkg" "%WORKSPACE%\OvmfPkg\OvmfPkgX64.dsc" "%WORKSPACE%\OvmfPkg\OvmfPkgX64.fdf" >nul 2>&1
if errorlevel 1 echo WARNING: MoeRainPkg is not referenced by OvmfPkgX64.dsc/.fdf

echo [5/5] Building firmware ...
REM Use the explicit wrapper: invoking "build" here would re-enter this script.
call "%WORKSPACE%\BaseTools\BinWrappers\WindowsLike\build.bat" -a %ARCH% -t %TOOLCHAIN% -b %TARGET% -p %PLATFORM_DSC% -D FD_SIZE_4MB
if errorlevel 1 goto :fail

if not exist "%OVMF_FD%" (
  echo ERROR: build completed but "%OVMF_FD%" was not created.
  goto :fail
)

copy /y "%OVMF_FD%" "%WORKSPACE%\OVMF.fd" >nul
if errorlevel 1 goto :fail

echo.
echo BUILD OK: %WORKSPACE%\OVMF.fd
for %%F in ("%WORKSPACE%\OVMF.fd") do echo   Size: %%~zF bytes    Time: %%~tF
popd
endlocal
exit /b 0

:fail
echo.
echo BUILD FAILED.
popd
endlocal
exit /b 1

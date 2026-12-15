@echo off
rem Convenience build for Windows: finds Visual Studio, configures with Ninja,
rem builds and runs the tests. Plain cmake commands in README.md do the same.
setlocal

set "ROOT=%~dp0.."
set "VCVARS="
for %%V in ("C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
            "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
            "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
            "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat") do (
    if not defined VCVARS if exist %%~V set "VCVARS=%%~V"
)
if not defined VCVARS (
    echo vcvars64.bat not found - open a "x64 Native Tools Command Prompt" and run cmake directly.
    exit /b 1
)
call "%VCVARS%" >nul

if not defined QT_DIR set "QT_DIR=C:\Qt\6.8.3\msvc2022_64"
if exist "%QT_DIR%\bin" set "PATH=%QT_DIR%\bin;%PATH%"

cmake -S "%ROOT%" -B "%ROOT%\build" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="%QT_DIR%" -DBRAVOGE_BUILD_TOOLS=ON
if errorlevel 1 exit /b 1
cmake --build "%ROOT%\build"
if errorlevel 1 exit /b 1
ctest --test-dir "%ROOT%\build" --output-on-failure

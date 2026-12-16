@echo off
rem Copies the Easy-Code source from its own repository checkout into
rem third_party\easycode, where BravoGE builds and bundles it.
rem
rem Usage: tools\sync_easycode.bat [path-to-EasyCode\Source]
rem Default: ..\..\EasyCode\Source (the sibling checkout next to BravoGE).
setlocal

set "SRC=%~1"
if not defined SRC set "SRC=%~dp0..\..\..\EasyCode\Source"
if not exist "%SRC%\CMakeLists.txt" (
    echo Easy-Code Source folder not found at "%SRC%".
    echo Pass it as the first argument: tools\sync_easycode.bat C:\path\to\EasyCode\Source
    exit /b 1
)

set "DST=%~dp0..\third_party\easycode"
if exist "%DST%" rmdir /s /q "%DST%"
mkdir "%DST%"
mkdir "%DST%\docs"

copy /y "%SRC%\CMakeLists.txt" "%DST%\CMakeLists.txt" >nul
copy /y "%SRC%\README.md" "%DST%\README.md" >nul
copy /y "%SRC%\RELEASE_NOTES_v0.1.0-beta.md" "%DST%\RELEASE_NOTES_v0.1.0-beta.md" >nul
copy /y "%SRC%\docs\reference.md" "%DST%\docs\reference.md" >nul
xcopy /e /i /q /y "%SRC%\src" "%DST%\src" >nul
xcopy /e /i /q /y "%SRC%\assets" "%DST%\assets" >nul
if errorlevel 1 (
    echo Copy failed.
    exit /b 1
)
echo Synced Easy-Code from "%SRC%" to "%DST%".
endlocal

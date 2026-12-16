; BravoGE - Windows installer (0.3.2)
; BravoGE - A Moron Bytes Game Studio Product
;
; Build from Source\tools after package_windows.bat has filled dist\BravoGE:
;   "C:\Program Files (x86)\NSIS\makensis.exe" /DBRAVOGE_VERSION=0.3.2 bravoge.nsi
;
; Installs per user into %LOCALAPPDATA%\Programs\BravoGE, so no administrator
; prompt is needed and user projects can live anywhere they like. All Qt
; libraries stay next to BravoGE.exe: a desktop/Start Menu shortcut always
; starts the complete folder, never a lone exe.

Unicode True
SetCompressor /SOLID lzma

!include "MUI2.nsh"
!include "LogicLib.nsh"

!ifndef BRAVOGE_VERSION
  !define BRAVOGE_VERSION "0.3.2"
!endif
!ifndef BRAVOGE_SRC
  !define BRAVOGE_SRC "..\dist\BravoGE"
!endif
!ifndef BRAVOGE_OUT
  !define BRAVOGE_OUT "..\releases\BravoGE_Setup_${BRAVOGE_VERSION}.exe"
!endif

Name "BravoGE ${BRAVOGE_VERSION} Beta"
OutFile "${BRAVOGE_OUT}"
InstallDir "$LOCALAPPDATA\Programs\BravoGE"
InstallDirRegKey HKCU "Software\BravoGE" "InstallDir"
RequestExecutionLevel user

VIProductVersion "${BRAVOGE_VERSION}.0"
VIAddVersionKey /LANG=1033 "ProductName" "BravoGE"
VIAddVersionKey /LANG=1033 "FileDescription" "BravoGE - A Moron Bytes Game Studio Product"
VIAddVersionKey /LANG=1033 "CompanyName" "Moron Bytes Game Studio"
VIAddVersionKey /LANG=1033 "LegalCopyright" "Moron Bytes Game Studio"
VIAddVersionKey /LANG=1033 "FileVersion" "${BRAVOGE_VERSION}"
VIAddVersionKey /LANG=1033 "ProductVersion" "${BRAVOGE_VERSION}"
VIAddVersionKey /LANG=1033 "Comments" "Windows installer - installs BravoGE with its bundled Qt libraries"

!define MUI_ICON "..\assets\branding\logo.ico"
!define MUI_UNICON "..\assets\branding\logo.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\BravoGE.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Launch BravoGE"
!define MUI_FINISHPAGE_LINK "BravoGE on GitHub"
!define MUI_FINISHPAGE_LINK_LOCATION "https://github.com/g33k-dev-yt/bravoge"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Polish"

; Remove files from an older BravoGE install before copying the new ones, so a
; downgrade or upgrade cannot leave a stale Qt plugin behind. Only files in
; the installer's own list are removed.
Section "BravoGE (required)" SecMain
    SectionIn RO
    ; Refuse to install into a drive root or the Windows directory.
    ${If} $INSTDIR == "$WINDIR"
    ${OrIf} $INSTDIR == ""
        MessageBox MB_ICONSTOP|MB_OK "Please choose a normal program folder, for example the default one."
        Abort
    ${EndIf}

    SetOutPath "$INSTDIR"
    File /r "${BRAVOGE_SRC}\*.*"
    File "..\README.md"

    WriteRegStr HKCU "Software\BravoGE" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "Software\BravoGE" "Version" "${BRAVOGE_VERSION}"

    CreateDirectory "$SMPROGRAMS\BravoGE"
    CreateShortcut "$SMPROGRAMS\BravoGE\BravoGE.lnk" "$INSTDIR\BravoGE.exe" "" \
        "$INSTDIR\BravoGE.exe" 0 SW_SHOWNORMAL "" "BravoGE - A Moron Bytes Game Studio Product"
    CreateShortcut "$SMPROGRAMS\BravoGE\Uninstall BravoGE.lnk" "$INSTDIR\uninstall.exe" "" \
        "$INSTDIR\uninstall.exe" 0

    WriteUninstaller "$INSTDIR\uninstall.exe"

    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "DisplayName" "BravoGE"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "DisplayVersion" "${BRAVOGE_VERSION}"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "Publisher" "Moron Bytes Game Studio"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "DisplayIcon" "$INSTDIR\BravoGE.exe"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "UninstallString" '"$INSTDIR\uninstall.exe"'
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "URLInfoAbout" "https://github.com/g33k-dev-yt/bravoge"
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "NoModify" 1
    WriteRegDWORD HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE" "NoRepair" 1
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\App Paths\BravoGE.exe" "" "$INSTDIR\BravoGE.exe"
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\App Paths\BravoGE.exe" "Path" "$INSTDIR"
SectionEnd

Section /o "Desktop shortcut" SecDesktop
    CreateShortcut "$DESKTOP\BravoGE.lnk" "$INSTDIR\BravoGE.exe" "" \
        "$INSTDIR\BravoGE.exe" 0 SW_SHOWNORMAL "" "BravoGE - A Moron Bytes Game Studio Product"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SecMain} "BravoGE and the Qt libraries it needs (required)."
    !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "Add a BravoGE shortcut to the desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
    Delete "$DESKTOP\BravoGE.lnk"
    RMDir /r "$SMPROGRAMS\BravoGE"

    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\BravoGE"
    DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\App Paths\BravoGE.exe"
    DeleteRegKey HKCU "Software\BravoGE"

    ; Remove only what the installer put there. User projects, recent-project
    ; settings and recovery copies never live in the program folder and are
    ; deliberately left untouched.
    RMDir /r "$INSTDIR\assets"
    RMDir /r "$INSTDIR\generic"
    RMDir /r "$INSTDIR\iconengines"
    RMDir /r "$INSTDIR\imageformats"
    RMDir /r "$INSTDIR\networkinformation"
    RMDir /r "$INSTDIR\platforms"
    RMDir /r "$INSTDIR\styles"
    RMDir /r "$INSTDIR\tls"
    Delete "$INSTDIR\BravoGE.exe"
    Delete "$INSTDIR\EasyCode.exe"
    Delete "$INSTDIR\Qt6Core.dll"
    Delete "$INSTDIR\Qt6Gui.dll"
    Delete "$INSTDIR\Qt6Network.dll"
    Delete "$INSTDIR\Qt6Svg.dll"
    Delete "$INSTDIR\Qt6Widgets.dll"
    Delete "$INSTDIR\vc_redist.x64.exe"
    Delete "$INSTDIR\README.md"
    Delete "$INSTDIR\uninstall.exe"
    RMDir "$INSTDIR"
SectionEnd

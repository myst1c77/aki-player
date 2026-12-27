Unicode true
RequestExecutionLevel user
ManifestDPIAware true
ManifestSupportedOS all
!ifdef QUICK_TEST
SetCompressor zlib
!else
SetCompressor /SOLID lzma
SetCompressorDictSize 64
!endif
!include "MUI2.nsh"
!include "x64.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "WinVer.nsh"

!define APP "Aki Player"
!define EXE "AkiPlayer.exe"
!define PROG "AkiPlayer.Video"
!define CAP "Software\AkiPlayer\Capabilities"
!define APPS "Software\Classes\Applications\AkiPlayer.exe"
!define REG "Software\Microsoft\Windows\CurrentVersion\Uninstall\AkiPlayer"
!define PATHS "Software\Microsoft\Windows\CurrentVersion\App Paths\AkiPlayer.exe"

Name "Aki Player ${VER}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\Aki Player"
BrandingText "Aki Player ${VER}"
VIProductVersion "${VER}.0"
VIAddVersionKey "ProductName" "Aki Player"
VIAddVersionKey "ProductVersion" "${VER}"
VIAddVersionKey "FileDescription" "Aki Player Setup"
VIAddVersionKey "FileVersion" "${VER}"
VIAddVersionKey "LegalCopyright" "Aki Player contributors"
!define MUI_ICON "aki.ico"
!define MUI_UNICON "aki.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TEXT "$(Welcome)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\AkiPlayer.exe"
!define MUI_FINISHPAGE_RUN_TEXT "$(Launch)"
!define MUI_FINISHPAGE_SHOWREADME
!define MUI_FINISHPAGE_SHOWREADME_TEXT "$(Desktop)"
!define MUI_FINISHPAGE_SHOWREADME_FUNCTION Shortcut
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"

LangString Welcome ${LANG_RUSSIAN} "Просмотр, нарезка и улучшение локальных видео.$\r$\n$\r$\nAki Player установится для твоей учётной записи в папку$\r$\n$INSTDIR.$\r$\n$\r$\nПлеер появится в меню «Открыть с помощью». Программа по умолчанию останется прежней."
LangString Welcome ${LANG_ENGLISH} "Play, trim and enhance local videos.$\r$\n$\r$\nAki Player will be installed for your user account in$\r$\n$INSTDIR.$\r$\n$\r$\nAki will appear in the Open with menu. Your current default apps will stay the same."
LangString Launch ${LANG_RUSSIAN} "Запустить Aki Player"
LangString Launch ${LANG_ENGLISH} "Launch Aki Player"
LangString Desktop ${LANG_RUSSIAN} "Создать ярлык на рабочем столе"
LangString Desktop ${LANG_ENGLISH} "Create a desktop shortcut"
LangString CloseApp ${LANG_RUSSIAN} "Сначала закрой Aki Player, затем нажми «Повторить»."
LangString CloseApp ${LANG_ENGLISH} "Close Aki Player first, then click Retry."
LangString NeedWindows ${LANG_RUSSIAN} "Нужна 64-разрядная Windows 10 (1809 или новее) или Windows 11."
LangString NeedWindows ${LANG_ENGLISH} "Requires 64-bit Windows 10 (1809 or later) or Windows 11."

!macro CheckRunning
    IfFileExists "$INSTDIR\AkiPlayer.exe" 0 ready
retry:
    ClearErrors
    FileOpen $0 "$INSTDIR\AkiPlayer.exe" a
    IfErrors locked
    FileClose $0
    Goto ready
locked:
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "$(CloseApp)" /SD IDCANCEL IDRETRY retry
    SetErrorLevel 1
    Abort
ready:
!macroend

Function .onInit
    SetShellVarContext current
    SetRegView 64
    ${IfNot} ${RunningX64}
    ${OrIfNot} ${AtLeastWin10}
        MessageBox MB_OK|MB_ICONSTOP "$(NeedWindows)" /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
    ReadRegStr $0 HKLM "SOFTWARE\Microsoft\Windows NT\CurrentVersion" "CurrentBuildNumber"
    ${If} $0 != ""
    ${AndIf} $0 < 17763
        MessageBox MB_OK|MB_ICONSTOP "$(NeedWindows)" /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
    !insertmacro CheckRunning
FunctionEnd

Function un.onInit
    SetShellVarContext current
    SetRegView 64
    !insertmacro CheckRunning
FunctionEnd

Function Shortcut
    IfFileExists "$DESKTOP\Aki Player.lnk" done
    ClearErrors
    CreateShortcut "$DESKTOP\Aki Player.lnk" "$INSTDIR\AkiPlayer.exe"
    IfErrors done
    WriteRegDWORD HKCU "${REG}" "DesktopShortcut" 1
done:
FunctionEnd

!macro AddExt ext
    WriteRegStr HKCU "${APPS}\SupportedTypes" ".${ext}" ""
    WriteRegStr HKCU "${CAP}\FileAssociations" ".${ext}" "${PROG}"
    WriteRegStr HKCU "Software\Classes\.${ext}\OpenWithProgids" "${PROG}" ""
!macroend

!macro RemoveExt ext
    DeleteRegValue HKCU "Software\Classes\.${ext}\OpenWithProgids" "${PROG}"
    DeleteRegKey /ifempty HKCU "Software\Classes\.${ext}\OpenWithProgids"
    DeleteRegKey /ifempty HKCU "Software\Classes\.${ext}"
!macroend

!macro VideoTypes Action
    !insertmacro ${Action} mp4
    !insertmacro ${Action} mkv
    !insertmacro ${Action} avi
    !insertmacro ${Action} mov
    !insertmacro ${Action} webm
    !insertmacro ${Action} m4v
    !insertmacro ${Action} mpg
    !insertmacro ${Action} mpeg
    !insertmacro ${Action} m2v
    !insertmacro ${Action} mts
    !insertmacro ${Action} m2ts
    !insertmacro ${Action} ts
    !insertmacro ${Action} flv
    !insertmacro ${Action} f4v
    !insertmacro ${Action} ogv
    !insertmacro ${Action} wmv
    !insertmacro ${Action} vob
    !insertmacro ${Action} mxf
    !insertmacro ${Action} 3gp
    !insertmacro ${Action} 3g2
    !insertmacro ${Action} divx
    !insertmacro ${Action} asf
    !insertmacro ${Action} mpe
    !insertmacro ${Action} rm
    !insertmacro ${Action} rmvb
    !insertmacro ${Action} h264
    !insertmacro ${Action} h265
    !insertmacro ${Action} hevc
    !insertmacro ${Action} av1
    !insertmacro ${Action} ivf
    !insertmacro ${Action} mjpeg
    !insertmacro ${Action} mpv
    !insertmacro ${Action} y4m
!macroend

Section "Aki Player"
    SetOutPath "$INSTDIR"
    SetOverwrite on
    File /r "${STAGE}\*"
    WriteUninstaller "$INSTDIR\Uninstall-Aki.exe"
    CreateDirectory "$SMPROGRAMS\Aki Player"
    CreateShortcut "$SMPROGRAMS\Aki Player\Aki Player.lnk" "$INSTDIR\AkiPlayer.exe"
    CreateShortcut "$SMPROGRAMS\Aki Player\Aki Player (CPU).lnk" "$INSTDIR\AkiPlayer.exe" "--software"
    WriteRegStr HKCU "${REG}" "DisplayName" "${APP}"
    WriteRegStr HKCU "${REG}" "DisplayVersion" "${VER}"
    WriteRegStr HKCU "${REG}" "Publisher" "Aki Player"
    WriteRegStr HKCU "${REG}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${REG}" "DisplayIcon" "$INSTDIR\AkiPlayer.exe,0"
    WriteRegStr HKCU "${REG}" "UninstallString" '"$INSTDIR\Uninstall-Aki.exe"'
    WriteRegStr HKCU "${REG}" "QuietUninstallString" '"$INSTDIR\Uninstall-Aki.exe" /S'
    WriteRegDWORD HKCU "${REG}" "NoModify" 1
    WriteRegDWORD HKCU "${REG}" "NoRepair" 1
    WriteRegDWORD HKCU "${REG}" "EstimatedSize" ${KBYTES}
    WriteRegStr HKCU "${PATHS}" "" "$INSTDIR\AkiPlayer.exe"
    WriteRegStr HKCU "Software\Classes\${PROG}" "" "Aki Player Video"
    WriteRegStr HKCU "Software\Classes\${PROG}\DefaultIcon" "" '"$INSTDIR\AkiPlayer.exe",0'
    WriteRegStr HKCU "Software\Classes\${PROG}\shell\open\command" "" '"$INSTDIR\AkiPlayer.exe" -- "%1"'
    WriteRegStr HKCU "Software\Classes\${PROG}\Application" "ApplicationName" "${APP}"
    WriteRegStr HKCU "${APPS}" "FriendlyAppName" "${APP}"
    WriteRegStr HKCU "${APPS}\shell\open\command" "" '"$INSTDIR\AkiPlayer.exe" -- "%1"'
    WriteRegStr HKCU "${CAP}" "ApplicationName" "${APP}"
    WriteRegStr HKCU "${CAP}" "ApplicationDescription" "Aki Player - video playback, clips and export"
    WriteRegStr HKCU "${CAP}" "ApplicationIcon" "$INSTDIR\AkiPlayer.exe,0"
    WriteRegStr HKCU "Software\RegisteredApplications" "${APP}" "${CAP}"
    !insertmacro VideoTypes AddExt
    System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
SectionEnd

Section "Uninstall"
    ReadRegDWORD $0 HKCU "${REG}" "DesktopShortcut"
    ${If} $0 = 1
        Delete "$DESKTOP\Aki Player.lnk"
    ${EndIf}
    Delete "$SMPROGRAMS\Aki Player\Aki Player.lnk"
    Delete "$SMPROGRAMS\Aki Player\Aki Player (CPU).lnk"
    RMDir "$SMPROGRAMS\Aki Player"
    !insertmacro VideoTypes RemoveExt
    DeleteRegKey HKCU "Software\Classes\${PROG}"
    DeleteRegKey HKCU "${APPS}"
    DeleteRegKey HKCU "${CAP}"
    DeleteRegKey /ifempty HKCU "Software\AkiPlayer"
    DeleteRegValue HKCU "Software\RegisteredApplications" "${APP}"
    DeleteRegKey HKCU "${PATHS}"
    DeleteRegKey HKCU "${REG}"
    System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
    ; Only remove paths in our build manifest. Never recursively delete a user folder.
    !include "${UNLIST}"
    Delete "$INSTDIR\Uninstall-Aki.exe"
    RMDir "$INSTDIR"
SectionEnd

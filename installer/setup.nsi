; setup.nsi — AchmaTaskbar-Setup.exe. Built by "./build.sh installer".
; Silent install: AchmaTaskbar-Setup.exe /S   (does not start the icons)
Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!define NAME "Achma Taskbar"
!define VERSION "2.0.0"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\AchmaTaskbar"
!define RUN   "Software\Microsoft\Windows\CurrentVersion\Run"

Name "${NAME}"
OutFile "..\build\AchmaTaskbar-Setup.exe"
InstallDir "$PROGRAMFILES\${NAME}"
InstallDirRegKey HKLM "${UNKEY}" "InstallLocation"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
VIProductVersion "2.0.0.0"
VIAddVersionKey "ProductName" "${NAME}"
VIAddVersionKey "FileDescription" "${NAME} installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "achma-learning"

!define MUI_ICON "..\src\icons\prayer-tray.ico"
!define MUI_UNICON "..\src\icons\prayer-tray.ico"
!define MUI_COMPONENTSPAGE_SMALLDESC
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

!macro CloseApp class
  FindWindow $0 "${class}"
  ${If} $0 != 0
    SendMessage $0 ${WM_CLOSE} 0 0 /TIMEOUT=2000
  ${EndIf}
!macroend
!macro CloseAll
  !insertmacro CloseApp "AchmaPrayerTray.Main"
  !insertmacro CloseApp "AchmaAIHubTray.Main"
  !insertmacro CloseApp "AchmaGoogleHubTray.Main"
  !insertmacro CloseApp "AchmaJailTray.Main"
  !insertmacro CloseApp "AchmaCageTray.Main"
  Sleep 700
!macroend

; An app that was already installed keeps its "Start with Windows" choice.
!macro App exe runname title
  StrCpy $1 0
  ${If} ${FileExists} "$INSTDIR\${exe}"
    StrCpy $1 1
  ${EndIf}
  File "..\build\${exe}"
  ${If} $1 == 0
    WriteRegStr HKCU "${RUN}" "${runname}" '"$INSTDIR\${exe}"'
  ${EndIf}
  CreateShortcut "$SMPROGRAMS\${NAME}\${title}.lnk" "$INSTDIR\${exe}"
  ; through Explorer, so the icon does not inherit the installer's admin rights
  ${IfNot} ${Silent}
    Exec '"$WINDIR\explorer.exe" "$INSTDIR\${exe}"'
  ${EndIf}
!macroend

Section "-common"
  SetOutPath "$INSTDIR"
  !insertmacro CloseAll
  CreateDirectory "$SMPROGRAMS\${NAME}"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "${NAME}"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "achma-learning"
  WriteRegStr HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${UNKEY}" "DisplayIcon" "$INSTDIR\uninstall.exe"
  WriteRegDWORD HKLM "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
SectionEnd

Section "Prayer Spine" s_prayer
  !insertmacro App "prayer-tray.exe" "AchmaPrayerTray" "Prayer Spine"
SectionEnd
Section "AI Hub" s_ai
  !insertmacro App "ai-hub-tray.exe" "AchmaAIHubTray" "AI Hub"
SectionEnd
Section "Google Hub" s_google
  !insertmacro App "google-hub-tray.exe" "AchmaGoogleHubTray" "Google Hub"
SectionEnd
Section "Guard service (for the two below)" s_guard
  ${If} ${FileExists} "$INSTDIR\achma-guard.exe"
    nsExec::ExecToLog '"$INSTDIR\achma-guard.exe" --stop'
    Pop $0
  ${EndIf}
  File "..\build\achma-guard.exe"
  nsExec::ExecToLog '"$INSTDIR\achma-guard.exe" --install'
  Pop $0
  ${If} $0 != 0
    MessageBox MB_ICONEXCLAMATION "The guard service could not be started. Laptop Jail and Faraday Cage will not work until it is." /SD IDOK
    SetErrorLevel 3
  ${EndIf}
SectionEnd
Section "Laptop Jail" s_jail
  !insertmacro App "jail-tray.exe" "AchmaJailTray" "Laptop Jail"
SectionEnd
Section "Faraday Cage" s_cage
  !insertmacro App "cage-tray.exe" "AchmaCageTray" "Faraday Cage"
SectionEnd

Function .onSelChange
  ; Jail and Cage cannot work without the service
  SectionGetFlags ${s_jail} $0
  SectionGetFlags ${s_cage} $1
  IntOp $0 $0 | $1
  IntOp $0 $0 & ${SF_SELECTED}
  ${If} $0 <> 0
    SectionGetFlags ${s_guard} $1
    IntOp $1 $1 | ${SF_SELECTED}
    SectionSetFlags ${s_guard} $1
  ${EndIf}
FunctionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${s_prayer} "Prayer times, weather and the day spine."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_ai} "AI assistants, one click or Ctrl+Alt+A."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_google} "Google and Google AI apps, Ctrl+Alt+G."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_guard} "The background service that holds the locks."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_jail} "Lock distracting sites for a set time."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_cage} "Block incoming, or all, connections."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  !insertmacro CloseAll
  ${If} ${FileExists} "$INSTDIR\achma-guard.exe"
    nsExec::ExecToLog '"$INSTDIR\achma-guard.exe" --uninstall'
    Pop $0
    ${If} $0 != 0
      MessageBox MB_ICONSTOP "The network settings could not be fully restored, so nothing was removed. Restart the PC and try again." /SD IDOK
      SetErrorLevel 4
      Abort
    ${EndIf}
  ${EndIf}
  Delete "$INSTDIR\prayer-tray.exe"
  Delete "$INSTDIR\ai-hub-tray.exe"
  Delete "$INSTDIR\google-hub-tray.exe"
  Delete "$INSTDIR\jail-tray.exe"
  Delete "$INSTDIR\cage-tray.exe"
  Delete "$INSTDIR\achma-guard.exe"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\${NAME}\*.lnk"
  RMDir "$SMPROGRAMS\${NAME}"
  DeleteRegValue HKCU "${RUN}" "AchmaPrayerTray"
  DeleteRegValue HKCU "${RUN}" "AchmaAIHubTray"
  DeleteRegValue HKCU "${RUN}" "AchmaGoogleHubTray"
  DeleteRegValue HKCU "${RUN}" "AchmaJailTray"
  DeleteRegValue HKCU "${RUN}" "AchmaCageTray"
  DeleteRegKey HKLM "${UNKEY}"
SectionEnd

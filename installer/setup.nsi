; setup.nsi — AchmaTaskbar-Setup.exe. Built by "./build.sh installer".
;
; One program for both jobs:
;   new PC              pick the icons, everything needed is inside (works offline)
;   already installed   opens with the current choices ticked: tick to add, untick to remove
; It keeps a copy of itself in the install folder, for Start menu > Choose icons and
; Windows Settings > Apps > Modify.
;
; Silent:  AchmaTaskbar-Setup.exe /S [/ICONS=prayer,ai,google,keyboard,jail,cage]
;   Without /ICONS: every icon on a new PC, the same icons on an update. Icons are not started.
;   Exit codes: 3 guard service failed, 4 network settings not restored,
;               5 Laptop Jail is locked so it was not removed, 6 NohBoard failed
Unicode true
ManifestDPIAware true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "Sections.nsh"
!include "FileFunc.nsh"
!include "WordFunc.nsh"
!include "WinVer.nsh"
!include "x64.nsh"
!include "StrFunc.nsh"
${StrStr}
!define NAME "Achma Taskbar"
!define VERSION "2.4.0"
!define SETUP "AchmaTaskbar-Setup.exe"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\AchmaTaskbar"
!define RUN   "Software\Microsoft\Windows\CurrentVersion\Run"
!define TRAYKEY "Control Panel\NotifyIconSettings"
!include "..\build\deps\nohboard.nsh"   ; NOHBOARD_VERSION, from get-nohboard.sh
!define NOHBOARD_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\{8E9B7D4A-3B42-4F55-9A1C-4A2F0E8B6C91}_is1"

; id, program, Run value name, window class, title. The one list of icons.
!macro EachApp action
  !insertmacro ${action} prayer   "prayer-tray.exe"     "AchmaPrayerTray"    "AchmaPrayerTray.Main"    "Prayer Spine"
  !insertmacro ${action} ai       "ai-hub-tray.exe"     "AchmaAIHubTray"     "AchmaAIHubTray.Main"     "AI Hub"
  !insertmacro ${action} google   "google-hub-tray.exe" "AchmaGoogleHubTray" "AchmaGoogleHubTray.Main" "Google Hub"
  !insertmacro ${action} keyboard "keyboard-tray.exe"   "AchmaKeyboardTray"  "AchmaKeyboardTray.Main"  "Keyboard"
  !insertmacro ${action} jail     "jail-tray.exe"       "AchmaJailTray"      "AchmaJailTray.Main"      "Laptop Jail"
  !insertmacro ${action} cage     "cage-tray.exe"       "AchmaCageTray"      "AchmaCageTray.Main"      "Faraday Cage"
!macroend

Name "${NAME}"
OutFile "..\build\${SETUP}"
InstallDir "$PROGRAMFILES\${NAME}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "${NAME}"
VIAddVersionKey "FileDescription" "${NAME} installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "achma-learning"

Var Modify          ; 1 = already installed
Var Text
Var LeafDir         ; last part of $INSTDIR
Var IconKey
!macro AppVars id exe runname class title
  Var Show_${id}    ; 1 = next to the clock, 0 = in the ^ menu
  Var Box_${id}
!macroend
!insertmacro EachApp AppVars

!define MUI_ICON "..\src\icons\prayer-tray.ico"
!define MUI_UNICON "..\src\icons\prayer-tray.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "banner.bmp"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "${NAME}"
!define MUI_WELCOMEPAGE_TEXT "$Text"
!insertmacro MUI_PAGE_WELCOME
!define MUI_PAGE_HEADER_TEXT "Choose your icons"
!define MUI_PAGE_HEADER_SUBTEXT "Ticked icons are installed. Unticked icons are removed."
!define MUI_COMPONENTSPAGE_TEXT_TOP "Tick the icons you want in the taskbar. Point at one to see what it does."
!define MUI_COMPONENTSPAGE_SMALLDESC
!define MUI_PAGE_CUSTOMFUNCTION_LEAVE IconsLeave
!insertmacro MUI_PAGE_COMPONENTS
Page custom PlacePage PlaceLeave
!define MUI_PAGE_CUSTOMFUNCTION_PRE FolderPre
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_TITLE "Done"
!define MUI_FINISHPAGE_TEXT "Your icons are next to the clock. If one is missing, look under the ^ arrow.$\r$\n$\r$\nTo change your icons later, open Start and choose ${NAME} > Choose icons."
!insertmacro MUI_PAGE_FINISH
!define MUI_UNCONFIRMPAGE_TEXT_TOP "This removes all the icons and undoes any site or network block. NohBoard is a separate program and stays: remove it in Windows Settings > Apps."
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

; ── helpers ──────────────────────────────────────────────────────────
!macro CloseApp id exe runname class title
  FindWindow $0 "${class}"
  ${If} $0 != 0
    SendMessage $0 ${WM_CLOSE} 0 0 /TIMEOUT=2000
  ${EndIf}
!macroend
!macro CloseAll
  !insertmacro EachApp CloseApp
  Sleep 700
!macroend

!macro RemoveApp id exe runname class title
  Delete "$INSTDIR\${exe}"
  Delete "$SMPROGRAMS\${NAME}\${title}.lnk"
  DeleteRegValue HKCU "${RUN}" "${runname}"
!macroend

; An app that was already installed keeps its "Start with Windows" choice.
!macro InstallApp exe runname title
  StrCpy $1 0
  ${If} ${FileExists} "$INSTDIR\${exe}"
    StrCpy $1 1
  ${EndIf}
  File "..\build\${exe}"
  ${If} $1 == 0
    WriteRegStr HKCU "${RUN}" "${runname}" '"$INSTDIR\${exe}"'
  ${EndIf}
  CreateShortcut "$SMPROGRAMS\${NAME}\${title}.lnk" "$INSTDIR\${exe}"
!macroend

; $0 = program name. $IconKey = where Windows 11 keeps that icon's place, or "".
Function FindIconKey
  Push $1
  Push $2
  Push $3
  Push $4
  StrCpy $IconKey ""
  StrCpy $4 "\$LeafDir\$0"
  StrLen $3 $4
  StrCpy $1 0
  ${Do}
    EnumRegKey $2 HKCU "${TRAYKEY}" $1
    ${If} $2 == ""
      ${ExitDo}
    ${EndIf}
    ReadRegStr $0 HKCU "${TRAYKEY}\$2" "ExecutablePath"
    StrCpy $0 $0 "" -$3
    ${If} $0 == $4
      StrCpy $IconKey "${TRAYKEY}\$2"
      ${ExitDo}
    ${EndIf}
    IntOp $1 $1 + 1
  ${Loop}
  Pop $4
  Pop $3
  Pop $2
  Pop $1
FunctionEnd

; $0 = 1 while a Laptop Jail lock is running
Function JailLocked
  StrCpy $0 0
  ${If} ${FileExists} "$INSTDIR\achma-guard.exe"
    nsExec::ExecToStack '"$INSTDIR\achma-guard.exe" --send STATUS'
    Pop $1
    Pop $1
    ${StrStr} $2 $1 " jail="
    ${If} $2 != ""
      StrCpy $2 $2 8
      ${If} $2 != " jail=0 "
        StrCpy $0 1
      ${EndIf}
    ${EndIf}
  ${EndIf}
FunctionEnd

; $0 = version of NohBoard on this PC, or ""
Function NohBoardVersion
  ReadRegStr $0 HKCU "${NOHBOARD_KEY}" "DisplayVersion"
  ${If} $0 == ""
    SetRegView 64
    ReadRegStr $0 HKLM "${NOHBOARD_KEY}" "DisplayVersion"
    SetRegView 32
  ${EndIf}
FunctionEnd

; ── what gets installed ──────────────────────────────────────────────
Section "-common"
  SetOutPath "$INSTDIR"
  ${GetFileName} "$INSTDIR" $LeafDir
  !insertmacro CloseAll
  CreateDirectory "$SMPROGRAMS\${NAME}"
  ${If} $EXEPATH != "$INSTDIR\${SETUP}"
    CopyFiles /SILENT "$EXEPATH" "$INSTDIR\${SETUP}"
  ${EndIf}
  CreateShortcut "$SMPROGRAMS\${NAME}\Choose icons.lnk" "$INSTDIR\${SETUP}"
  WriteUninstaller "$INSTDIR\uninstall.exe"
  WriteRegStr HKLM "${UNKEY}" "DisplayName" "${NAME}"
  WriteRegStr HKLM "${UNKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKLM "${UNKEY}" "Publisher" "achma-learning"
  WriteRegStr HKLM "${UNKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${UNKEY}" "ModifyPath" '"$INSTDIR\${SETUP}"'
  WriteRegStr HKLM "${UNKEY}" "DisplayIcon" "$INSTDIR\uninstall.exe"
  WriteRegDWORD HKLM "${UNKEY}" "KnowsKeyboard" 1
  DeleteRegValue HKLM "${UNKEY}" "NoModify"
  WriteRegDWORD HKLM "${UNKEY}" "NoRepair" 1
SectionEnd

Section "Prayer Spine" s_prayer
  !insertmacro InstallApp "prayer-tray.exe" "AchmaPrayerTray" "Prayer Spine"
SectionEnd
Section "AI Hub" s_ai
  !insertmacro InstallApp "ai-hub-tray.exe" "AchmaAIHubTray" "AI Hub"
SectionEnd
Section "Google Hub" s_google
  !insertmacro InstallApp "google-hub-tray.exe" "AchmaGoogleHubTray" "Google Hub"
SectionEnd
Section "Keyboard (NohBoard)" s_keyboard
  !insertmacro InstallApp "keyboard-tray.exe" "AchmaKeyboardTray" "Keyboard"
  ; NohBoard comes with its own per-user installer. Same or newer already there: leave it alone.
  Call NohBoardVersion
  StrCpy $1 2
  ${If} $0 != ""
    ${VersionCompare} "$0" "${NOHBOARD_VERSION}" $1
  ${EndIf}
  ${If} $1 == 2
    DetailPrint "Installing NohBoard ${NOHBOARD_VERSION}..."
    File "/oname=$PLUGINSDIR\NohBoard-Setup.exe" "..\build\deps\NohBoard-Setup.exe"
    ExecWait '"$PLUGINSDIR\NohBoard-Setup.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER' $0
    Delete "$PLUGINSDIR\NohBoard-Setup.exe"
    ${If} $0 != 0
      MessageBox MB_ICONEXCLAMATION "NohBoard could not be installed (code $0). Right-click the Keyboard icon to download it." /SD IDOK
      SetErrorLevel 6
    ${EndIf}
  ${Else}
    DetailPrint "NohBoard $0 is already installed."
  ${EndIf}
SectionEnd
Section "Laptop Jail" s_jail
  !insertmacro InstallApp "jail-tray.exe" "AchmaJailTray" "Laptop Jail"
SectionEnd
Section "Faraday Cage" s_cage
  !insertmacro InstallApp "cage-tray.exe" "AchmaCageTray" "Faraday Cage"
SectionEnd

; Laptop Jail and Faraday Cage need the guard service; without them it goes away.
Section "-guard"
  ${If} ${SectionIsSelected} ${s_jail}
  ${OrIf} ${SectionIsSelected} ${s_cage}
    ${If} ${FileExists} "$INSTDIR\achma-guard.exe"
      ${IfNot} ${SectionIsSelected} ${s_cage}
        nsExec::ExecToLog '"$INSTDIR\achma-guard.exe" --send "CAGE OFF 0"'
        Pop $0
      ${EndIf}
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
  ${ElseIf} ${FileExists} "$INSTDIR\achma-guard.exe"
    nsExec::ExecToLog '"$INSTDIR\achma-guard.exe" --uninstall'
    Pop $0
    ${If} $0 == 0
      Delete "$INSTDIR\achma-guard.exe"
    ${Else}
      MessageBox MB_ICONEXCLAMATION "The network settings could not be fully restored. Restart the PC and open Choose icons again." /SD IDOK
      SetErrorLevel 4
    ${EndIf}
  ${EndIf}
SectionEnd

!macro RemoveIfUnticked id exe runname class title
  ${IfNot} ${SectionIsSelected} ${s_${id}}
    !insertmacro RemoveApp "${id}" "${exe}" "${runname}" "${class}" "${title}"
  ${EndIf}
!macroend
; through Explorer, so the icon does not inherit the installer's admin rights
!macro StartApp id exe runname class title
  ${If} ${SectionIsSelected} ${s_${id}}
    Exec '"$WINDIR\explorer.exe" "$INSTDIR\${exe}"'
  ${EndIf}
!macroend
; Windows makes an icon's key when the icon first appears, so wait for it a little.
!macro PlaceApp id exe runname class title
  ${If} ${SectionIsSelected} ${s_${id}}
    ${Do}
      StrCpy $0 "${exe}"
      Call FindIconKey
      ${If} $IconKey != ""
        ReadRegDWORD $1 HKCU "$IconKey" "IsPromoted"
        ${If} $1 != $Show_${id}
          WriteRegDWORD HKCU "$IconKey" "IsPromoted" $Show_${id}
        ${EndIf}
        ${ExitDo}
      ${EndIf}
      IntOp $9 $9 - 1
      ${If} $9 < 0
        ${ExitDo}
      ${EndIf}
      Sleep 250
    ${Loop}
  ${EndIf}
!macroend
Section "-finish"
  !insertmacro EachApp RemoveIfUnticked
  ${IfNot} ${Silent}
    !insertmacro EachApp StartApp
    ${If} ${AtLeastBuild} 22000
      StrCpy $9 40        ; 10 seconds at most, for all of them together
      !insertmacro EachApp PlaceApp
    ${EndIf}
  ${EndIf}
SectionEnd

; ── pages ────────────────────────────────────────────────────────────
!macro TickInstalled id exe runname class title
  ${If} ${FileExists} "$INSTDIR\${exe}"
    !insertmacro SelectSection ${s_${id}}
  ${Else}
    !insertmacro UnselectSection ${s_${id}}
  ${EndIf}
!macroend
!macro TickListed id exe runname class title
  ${StrStr} $1 ",$0," ",${id},"
  ${If} $1 != ""
    !insertmacro SelectSection ${s_${id}}
  ${Else}
    !insertmacro UnselectSection ${s_${id}}
  ${EndIf}
!macroend
; the place each icon has now; a new icon starts visible
!macro ReadPlace id exe runname class title
  StrCpy $Show_${id} 1
  ${If} ${FileExists} "$INSTDIR\${exe}"
    StrCpy $0 "${exe}"
    Call FindIconKey
    ${If} $IconKey != ""
      ReadRegDWORD $1 HKCU "$IconKey" "IsPromoted"
      ${If} $1 != 1
        StrCpy $Show_${id} 0
      ${EndIf}
    ${EndIf}
  ${EndIf}
!macroend

Function .onInit
  InitPluginsDir
  StrCpy $Modify 0
  ReadRegStr $0 HKLM "${UNKEY}" "InstallLocation"
  ${If} $0 != ""
  ${AndIf} ${FileExists} "$0\uninstall.exe"
    StrCpy $Modify 1
    StrCpy $INSTDIR $0
  ${EndIf}
  ${GetFileName} "$INSTDIR" $LeafDir

  ${If} $Modify == 1
    StrCpy $Text "${NAME} is already on this PC.$\r$\n$\r$\nYou can:$\r$\n  • tick an icon to add it$\r$\n  • untick an icon to remove it$\r$\n  • choose which icons stay visible next to the clock$\r$\n$\r$\nYour settings are kept, and all icons are updated to version ${VERSION}.$\r$\n$\r$\nClick Next to continue."
    !insertmacro EachApp TickInstalled
    ReadRegDWORD $0 HKLM "${UNKEY}" "KnowsKeyboard"
    ${If} $0 != 1         ; installed before the Keyboard icon existed: offer it
      !insertmacro SelectSection ${s_keyboard}
    ${EndIf}
  ${Else}
    StrCpy $Text "This puts small tools next to the clock on your taskbar.$\r$\n$\r$\n  1. Tick the icons you want.$\r$\n  2. Choose which ones stay visible (Windows 11).$\r$\n  3. Keep the suggested folder and click Install.$\r$\n$\r$\nEverything needed is inside this file, so no internet is required. You can change your choice at any time.$\r$\n$\r$\nClick Next to continue."
  ${EndIf}
  ${GetParameters} $2
  ClearErrors
  ${GetOptions} $2 "/ICONS=" $0
  ${IfNot} ${Errors}
    !insertmacro EachApp TickListed
  ${EndIf}
  ; NohBoard is 64-bit, for Windows 10 and later
  ${IfNot} ${RunningX64}
  ${OrIfNot} ${AtLeastWin10}
    !insertmacro UnselectSection ${s_keyboard}
    !insertmacro SetSectionFlag ${s_keyboard} ${SF_RO}
  ${EndIf}
  !insertmacro EachApp ReadPlace

  ${If} ${Silent}
  ${AndIfNot} ${SectionIsSelected} ${s_jail}
    Call JailLocked
    ${If} $0 == 1
      SetErrorLevel 5
      Quit
    ${EndIf}
  ${EndIf}
FunctionEnd

Function IconsLeave
  ${IfNot} ${SectionIsSelected} ${s_jail}
    Call JailLocked
    ${If} $0 == 1
      !insertmacro SelectSection ${s_jail}
      MessageBox MB_ICONINFORMATION "Laptop Jail is locked right now, so it cannot be removed. Try again when the time is over."
      Abort
    ${EndIf}
  ${EndIf}
FunctionEnd

!macro PlaceBox id exe runname class title
  ${If} ${SectionIsSelected} ${s_${id}}
    ${NSD_CreateCheckbox} 12u $8u 90% 12u "${title}"
    Pop $Box_${id}
    ${If} $Show_${id} == 1
      ${NSD_Check} $Box_${id}
    ${EndIf}
    IntOp $8 $8 + 16
  ${EndIf}
!macroend
!macro ReadBox id exe runname class title
  ${If} ${SectionIsSelected} ${s_${id}}
    ${NSD_GetState} $Box_${id} $Show_${id}
  ${EndIf}
!macroend
Function PlacePage
  ${IfNot} ${AtLeastBuild} 22000
    Abort                 ; before Windows 11 icons are placed by dragging
  ${EndIf}
  !insertmacro MUI_HEADER_TEXT "Visible icons" "Choose which icons stay next to the clock."
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateLabel} 0 0 100% 22u "Ticked icons are always visible. The others wait under the ^ arrow."
  Pop $0
  StrCpy $8 28
  !insertmacro EachApp PlaceBox
  ${If} $Modify == 1      ; no folder page after this one
    GetDlgItem $0 $HWNDPARENT 1
    SendMessage $0 ${WM_SETTEXT} 0 "STR:Install"
  ${EndIf}
  nsDialogs::Show
FunctionEnd
Function PlaceLeave
  !insertmacro EachApp ReadBox
FunctionEnd

Function FolderPre
  ${If} $Modify == 1
    Abort
  ${EndIf}
FunctionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${s_prayer} "Prayer times, weather and the day spine."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_ai} "AI assistants, one click or Ctrl+Alt+A."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_google} "Google and Google AI apps, Ctrl+Alt+G."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_keyboard} "Shows the keys you press on screen. Installs NohBoard too. Needs 64-bit Windows 10 or 11."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_jail} "Lock distracting sites for a set time. Adds a background service."
  !insertmacro MUI_DESCRIPTION_TEXT ${s_cage} "Block incoming, or all, connections. Adds a background service."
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
  !insertmacro EachApp RemoveApp
  Delete "$INSTDIR\achma-guard.exe"
  Delete "$INSTDIR\${SETUP}"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\${NAME}\*.lnk"
  RMDir "$SMPROGRAMS\${NAME}"
  DeleteRegKey HKLM "${UNKEY}"
SectionEnd

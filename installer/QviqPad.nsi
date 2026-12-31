Unicode True
RequestExecutionLevel user
ManifestDPIAware true
SetCompressor /SOLID lzma
!include "LogicLib.nsh"
!include "nsDialogs.nsh"
!include "FileFunc.nsh"
!include "x64.nsh"
!include "Win\COM.nsh"

!define VERSION "1.7.0"
!define SOURCE "..\QviqPad"
!ifdef QA
 !define ROOT "Software\QviqPadSetupTest\Software"
 !define DIR "$LOCALAPPDATA\QviqPadSetupTest\Программа с пробелами"
 !define START "$LOCALAPPDATA\QviqPadSetupTest\Пуск"
 !define DESK "$LOCALAPPDATA\QviqPadSetupTest\Рабочий стол"
 OutFile "TestSetup.exe"
!else
 !define ROOT "Software"
 !define DIR "$LOCALAPPDATA\Programs\QviqPad"
 !define START "$SMPROGRAMS"
 !define DESK "$DESKTOP"
 OutFile "..\..\outputs\QviqPad-Setup-1.7.0-x64.exe"
!endif
!define CL "${ROOT}\Classes"
!define CAP "${ROOT}\QviqPad\Capabilities"
!define WIN "${ROOT}\Microsoft\Windows\CurrentVersion"
!define ARP "${WIN}\Uninstall\QviqPad"
!define APP "$INSTDIR\QviqPad.exe"
!define ICO "$INSTDIR\QviqPad-Cobalt.ico"
!define STARTLINK "${START}\QviqPad.lnk"
!define DESKLINK "${DESK}\QviqPad.lnk"

Name "QviqPad"
Caption "Установка QviqPad"
UninstallCaption "Удаление QviqPad"
InstallDir "${DIR}"
Icon "${SOURCE}\QviqPad.ico"
UninstallIcon "${SOURCE}\QviqPad.ico"
VIProductVersion "1.7.0.0"
VIAddVersionKey /LANG=1049 "ProductName" "QviqPad"
VIAddVersionKey /LANG=1049 "ProductVersion" "${VERSION}"
VIAddVersionKey /LANG=1049 "FileDescription" "Установка QviqPad для Windows x64"
VIAddVersionKey /LANG=1049 "FileVersion" "${VERSION}"
VIAddVersionKey /LANG=1049 "LegalCopyright" "QviqPad"
BrandingText "QviqPad   ·   ${VERSION}   ·   x64"
SetFont "Segoe UI" 9
XPStyle on
ShowInstDetails nevershow
ShowUninstDetails nevershow
InstallButtonText "Установить"
UninstallButtonText "Удалить"
UninstallText "Удалить QviqPad, его ярлыки и команды Проводника? Документы, черновики и настройки сохранятся." "Папка приложения"
Page custom Options ReadOptions
Page instfiles
Page custom Finish Done
UninstPage uninstConfirm
UninstPage instfiles
LoadLanguageFile "${NSISDIR}\Contrib\Language files\Russian.nlf"

Var startWanted
Var deskWanted
Var startBox
Var deskBox
Var runBox
Var settingsBox
Var bigFont
Var groupFont
Var iconHandle
Var linkPath
Var linkOwner

Function .onInit
 SetShellVarContext current
 ${IfNot} ${RunningX64}
  MessageBox MB_ICONSTOP|MB_OK "Для QviqPad требуется 64-разрядная Windows." /SD IDOK
  SetErrorLevel 1
  Abort
 ${EndIf}
 SetRegView 64
 StrCpy $INSTDIR "${DIR}"
 StrCpy $startWanted 1
 StrCpy $deskWanted 1
 ClearErrors
 ReadRegDWORD $0 HKCU "${ARP}" "StartShortcut"
 ${IfNot} ${Errors}
  StrCpy $startWanted $0
 ${EndIf}
 ClearErrors
 ReadRegDWORD $0 HKCU "${ARP}" "DesktopShortcut"
 ${IfNot} ${Errors}
  StrCpy $deskWanted $0
 ${EndIf}
 ${GetParameters} $1
 ClearErrors
 ${GetOptions} $1 "/STARTMENU=" $0
 ${IfNot} ${Errors}
  ${If} $0 == 0
  ${OrIf} $0 == 1
   StrCpy $startWanted $0
  ${EndIf}
 ${EndIf}
 ClearErrors
 ${GetOptions} $1 "/DESKTOP=" $0
 ${IfNot} ${Errors}
  ${If} $0 == 0
  ${OrIf} $0 == 1
   StrCpy $deskWanted $0
  ${EndIf}
 ${EndIf}
 ClearErrors
FunctionEnd

Function un.onInit
 SetShellVarContext current
 SetRegView 64
 StrCpy $INSTDIR "${DIR}"
FunctionEnd

!macro Header TITLE SUBTITLE
 nsDialogs::Create 1018
 Pop $0
 ${If} $0 == error
  Abort
 ${EndIf}
 SetCtlColors $0 192742 FFFFFF
 ${NSD_CreateLabel} 0 0 100% 42u " "
 Pop $1
 SetCtlColors $1 FFFFFF 153552
 ${NSD_CreateIcon} 11u 10u 24u 24u ""
 Pop $1
 SetCtlColors $1 FFFFFF 153552
 ${NSD_SetIconFromInstaller} $1 $iconHandle
 ${NSD_CreateLabel} 41u 4u 215u 20u "${TITLE}"
 Pop $1
 CreateFont $bigFont "Segoe UI" 14 600
 SendMessage $1 ${WM_SETFONT} $bigFont 1
 SetCtlColors $1 FFFFFF 153552
 ${NSD_CreateLabel} 42u 24u 218u 14u "${SUBTITLE}"
 Pop $1
 SetCtlColors $1 D5E8FF 153552
 ${NSD_CreateLabel} 0 42u 100% 2u " "
 Pop $1
 SetCtlColors $1 2460D7 2460D7
!macroend

!macro Choice ID Y TEXT STATE
 ${NSD_CreateCheckbox} 14u ${Y} 238u 17u "${TEXT}"
 Pop ${ID}
 SetCtlColors ${ID} 192742 FFFFFF
 ${NSD_SetState} ${ID} ${STATE}
!macroend

!macro Note TEXT
 ${NSD_CreateLabel} 0 106u 100% 24u " "
 Pop $0
 SetCtlColors $0 ECF3FF ECF3FF
 ${NSD_CreateLabel} 13u 111u 244u 15u "${TEXT}"
 Pop $0
 SetCtlColors $0 244673 ECF3FF
!macroend

Function Options
 !insertmacro Header "QviqPad" "Текстовый редактор  ·  Windows x64"
 ${NSD_CreateLabel} 13u 51u 240u 14u "Где создать ярлыки?"
 Pop $0
 CreateFont $groupFont "Segoe UI" 10 600
 SendMessage $0 ${WM_SETFONT} $groupFont 1
 SetCtlColors $0 153552 FFFFFF
 !insertmacro Choice $startBox 66u "В меню «Пуск»" $startWanted
 !insertmacro Choice $deskBox 84u "На рабочем столе" $deskWanted
 !insertmacro Note "Только для вашей учётной записи"
 GetDlgItem $0 $HWNDPARENT 1
 ${NSD_SetText} $0 "Установить"
 nsDialogs::Show
 ${NSD_FreeIcon} $iconHandle
FunctionEnd

Function ReadOptions
 ${NSD_GetState} $startBox $startWanted
 ${NSD_GetState} $deskBox $deskWanted
FunctionEnd

Function Finish
 !insertmacro Header "QviqPad установлен" "Версия ${VERSION}  ·  Windows x64"
 !insertmacro Choice $runBox 53u "Запустить QviqPad" 1
 !insertmacro Choice $settingsBox 77u "Открыть настройки приложений по умолчанию" 0
 !insertmacro Note "В настройках можно выбрать QviqPad для .txt"
 GetDlgItem $0 $HWNDPARENT 1
 ${NSD_SetText} $0 "Готово"
 GetDlgItem $0 $HWNDPARENT 2
 EnableWindow $0 0
 nsDialogs::Show
 ${NSD_FreeIcon} $iconHandle
FunctionEnd

Function Done
 ${NSD_GetState} $runBox $0
 ${If} $0 == 1
  Exec '"${APP}"'
 ${EndIf}
 ${NSD_GetState} $settingsBox $0
 ${If} $0 == 1
  ExecShell "open" "ms-settings:defaultapps?registeredAppUser=QviqPad"
 ${EndIf}
FunctionEnd

; Only update or remove links that point to this copy of QviqPad.
!macro LinkCheck PREFIX
Function ${PREFIX}CheckLink
 StrCpy $linkOwner 0
 IfFileExists "$linkPath" 0 clearLink
 !insertmacro ComHlpr_CreateInProcInstance ${CLSID_ShellLink} ${IID_IShellLink} r0 ""
 ${If} $0 P<> 0
  ${IUnknown::QueryInterface} $0 '("${IID_IPersistFile}",.r1)'
  ${If} $1 P<> 0
   ${IPersistFile::Load} $1 '("$linkPath",0).r2'
   ${If} $2 == 0
    ${IShellLink::GetPath} $0 '(.r3,${NSIS_MAX_STRLEN},0,0).r2'
    ${If} $2 == 0
    ${AndIf} $3 == "${APP}"
     StrCpy $linkOwner 1
    ${EndIf}
   ${EndIf}
   ${IUnknown::Release} $1 ""
  ${EndIf}
  ${IUnknown::Release} $0 ""
 ${EndIf}
 Return
 clearLink:
 StrCpy $linkOwner 1
FunctionEnd
!macroend
!insertmacro LinkCheck ""
!insertmacro LinkCheck "un."

!macro Shortcut PATH STATE
 StrCpy $linkPath "${PATH}"
 Call CheckLink
 ${If} $linkOwner == 1
  ${If} ${STATE} == 1
   ClearErrors
   CreateShortCut "$linkPath" "${APP}" "" "${ICO}" 0 SW_SHOWNORMAL "" "QviqPad — текстовый редактор"
   ${If} ${Errors}
    MessageBox MB_ICONEXCLAMATION|MB_OK "Не удалось создать ярлык $linkPath" /SD IDOK
   ${EndIf}
  ${Else}
   Delete "$linkPath"
  ${EndIf}
 ${EndIf}
!macroend

!macro RegisterClass CLASS
 WriteRegStr HKCU "${CL}\${CLASS}" "" "Текстовый документ QviqPad"
 WriteRegStr HKCU "${CL}\${CLASS}" "FriendlyAppName" "QviqPad"
 WriteRegStr HKCU "${CL}\${CLASS}\Application" "ApplicationName" "QviqPad"
 WriteRegStr HKCU "${CL}\${CLASS}\Application" "ApplicationIcon" '"${APP}",0'
 WriteRegStr HKCU "${CL}\${CLASS}\Application" "ApplicationDescription" "Текстовый редактор QviqPad"
 WriteRegStr HKCU "${CL}\${CLASS}\DefaultIcon" "" '"${APP}",0'
 WriteRegStr HKCU "${CL}\${CLASS}\shell\open\command" "" '"${APP}" "%1"'
!macroend

!macro FileType EXT VERB
 WriteRegStr HKCU "${CL}\Applications\QviqPad.exe\SupportedTypes" "${EXT}" ""
 WriteRegStr HKCU "${CAP}\FileAssociations" "${EXT}" "QviqPad.Text"
 WriteRegStr HKCU "${CL}\${EXT}\OpenWithProgids" "QviqPad.Text" ""
 !if ${VERB} = 1
  WriteRegStr HKCU "${CL}\SystemFileAssociations\${EXT}\shell\QviqPad.Edit" "" "Открыть в QviqPad"
  WriteRegStr HKCU "${CL}\SystemFileAssociations\${EXT}\shell\QviqPad.Edit" "Icon" '"${APP}",0'
  WriteRegStr HKCU "${CL}\SystemFileAssociations\${EXT}\shell\QviqPad.Edit" "MultiSelectModel" "Document"
  WriteRegStr HKCU "${CL}\SystemFileAssociations\${EXT}\shell\QviqPad.Edit\command" "" '"${APP}" "%1"'
 !endif
!macroend

!macro RemoveType EXT VERB
 DeleteRegValue HKCU "${CL}\${EXT}\OpenWithProgids" "QviqPad.Text"
 DeleteRegKey /ifempty HKCU "${CL}\${EXT}\OpenWithProgids"
 DeleteRegKey /ifempty HKCU "${CL}\${EXT}"
 !if ${VERB} = 1
  DeleteRegKey HKCU "${CL}\SystemFileAssociations\${EXT}\shell\QviqPad.Edit"
  DeleteRegKey /ifempty HKCU "${CL}\SystemFileAssociations\${EXT}\shell"
  DeleteRegKey /ifempty HKCU "${CL}\SystemFileAssociations\${EXT}"
 !endif
!macroend
!include "types.nsh"

Section "QviqPad"
 SetOutPath "$INSTDIR"
 SetOverwrite on
 File "${SOURCE}\QviqPad.exe"
 File /oname=QviqPad-Cobalt.ico "${SOURCE}\QviqPad.ico"
 File "${SOURCE}\Blood-LICENSE.txt"
 File "${SOURCE}\UNICODE-LICENSE.txt"
 File "${SOURCE}\THIRD-PARTY-NOTICES.md"
 ClearErrors
 WriteUninstaller "$INSTDIR\Uninstall.exe"
 IfErrors installError
 !insertmacro RegisterClass "QviqPad.Text"
 !insertmacro RegisterClass "Applications\QviqPad.exe"
 WriteRegStr HKCU "${CAP}" "ApplicationName" "QviqPad"
 WriteRegStr HKCU "${CAP}" "ApplicationDescription" "Текстовый редактор QviqPad"
 WriteRegStr HKCU "${CAP}" "ApplicationIcon" '"${APP}",0'
 !insertmacro Formats FileType
 WriteRegStr HKCU "${ROOT}\RegisteredApplications" "QviqPad" "${CAP}"
 WriteRegStr HKCU "${WIN}\App Paths\QviqPad.exe" "" "${APP}"
 WriteRegStr HKCU "${ARP}" "DisplayName" "QviqPad"
 WriteRegStr HKCU "${ARP}" "DisplayVersion" "${VERSION}"
 WriteRegStr HKCU "${ARP}" "DisplayIcon" "${APP},0"
 WriteRegStr HKCU "${ARP}" "InstallLocation" "$INSTDIR"
 WriteRegStr HKCU "${ARP}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
 WriteRegStr HKCU "${ARP}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
 WriteRegDWORD HKCU "${ARP}" "NoModify" 1
 WriteRegDWORD HKCU "${ARP}" "NoRepair" 1
 WriteRegDWORD HKCU "${ARP}" "StartShortcut" $startWanted
 WriteRegDWORD HKCU "${ARP}" "DesktopShortcut" $deskWanted
 IfErrors installError
 !ifdef QA
  CreateDirectory "${START}"
  CreateDirectory "${DESK}"
 !endif
 !insertmacro Shortcut "${STARTLINK}" $startWanted
 !insertmacro Shortcut "${DESKLINK}" $deskWanted
 !ifndef QA
  System::Call 'shell32::SHChangeNotify(i 0x08000000,i 0,p 0,p 0)'
 !endif
 Goto installDone
 installError:
 SetErrorLevel 2
 Abort "Не удалось завершить установку QviqPad."
 installDone:
SectionEnd

Section "Uninstall"
 ClearErrors
 Delete "${APP}"
 IfErrors busy
 StrCpy $linkPath "${STARTLINK}"
 Call un.CheckLink
 ${If} $linkOwner == 1
  Delete "$linkPath"
 ${EndIf}
 StrCpy $linkPath "${DESKLINK}"
 Call un.CheckLink
 ${If} $linkOwner == 1
  Delete "$linkPath"
 ${EndIf}
 !insertmacro Formats RemoveType
 DeleteRegValue HKCU "${ROOT}\RegisteredApplications" "QviqPad"
 DeleteRegKey HKCU "${CAP}"
 DeleteRegKey /ifempty HKCU "${ROOT}\QviqPad"
 DeleteRegKey HKCU "${CL}\QviqPad.Text"
 DeleteRegKey HKCU "${CL}\Applications\QviqPad.exe"
 DeleteRegKey HKCU "${WIN}\App Paths\QviqPad.exe"
 DeleteRegKey HKCU "${ARP}"
 Delete "${ICO}"
 Delete "$INSTDIR\Blood-LICENSE.txt"
 Delete "$INSTDIR\UNICODE-LICENSE.txt"
 Delete "$INSTDIR\THIRD-PARTY-NOTICES.md"
 Delete "$INSTDIR\Uninstall.exe"
 SetOutPath "$TEMP"
 RMDir "$INSTDIR"
 !ifndef QA
  System::Call 'shell32::SHChangeNotify(i 0x08000000,i 0,p 0,p 0)'
 !endif
 Goto removeDone
 busy:
 MessageBox MB_ICONEXCLAMATION|MB_OK "Закройте QviqPad и повторите удаление." /SD IDOK
 SetErrorLevel 2
 Abort
 removeDone:
SectionEnd


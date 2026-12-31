Unicode true
!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "WinMessages.nsh"
!include "LogicLib.nsh"
!include "FileFunc.nsh"
!include "x64.nsh"

!pragma warning disable 8000

!define APP_NAME "ChromaLarp"
!define APP_VERSION "12.0.0"
!define APP_EXE "chromalarp.exe"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\ChromaLarp"
!define UNINST_ROOT "Software\ChromaLarp"
!define MUI_ICON "assets\chromalarp.ico"
!define MUI_UNICON "assets\chromalarp.ico"

Name "ChromaLarp"
Caption "Установка ChromaLarp — паровой фембой-котёл"
UninstallCaption "Удаление ChromaLarp — выключаем паровой котёл"
BrandingText "ChromaLarp • паровой фембой-котёл • Minecraft"
InstallDir "$LOCALAPPDATA\Programs\ChromaLarp"
InstallDirRegKey HKCU "${UNINST_ROOT}" "InstallDir"
RequestExecutionLevel user
OutFile "ChromaLarp-Setup.exe"
Icon "assets\chromalarp.ico"
UninstallIcon "assets\chromalarp.ico"
XPStyle on
ShowInstDetails nevershow
ShowUninstDetails hide

;--------------------------------
; Pages (all custom, each has its own nuclear theme)

Page custom PageIntroShow PageIntroLeave
Page custom PageWarningShow PageWarningLeave
Page custom PageDirShow PageDirLeave
Page custom PageOptionsShow PageOptionsLeave
Page custom PageInstallShow PageInstallLeave
Page custom PageFinishShow PageFinishLeave

UninstPage custom un.PageUninstallShow un.PageUninstallLeave
UninstPage instfiles

!insertmacro MUI_LANGUAGE "Russian"

;--------------------------------
; Variables

Var DIALOG
Var BGCTL
Var IMAGE
Var CURRENT_BG
Var FONT_UI
Var FONT_SMALL

Var CHECK_AGREE
Var DIREDIT
Var DIRINFO
Var CHECK_START
Var CHECK_DESKTOP
Var CHECK_ASSOC
Var STATUS
Var PROGRESS
Var RUN_CHECK
Var UNINST_AGREE
Var UNINST_DATA

Var AGREED
Var ADD_START
Var ADD_DESKTOP
Var ADD_ASSOC
Var RUN_APP
Var REMOVE_DATA
Var INSTALL_STAGE
Var INSTALL_DONE

;--------------------------------
; Init

Function .onInit
  InitPluginsDir
  File /oname=$PLUGINSDIR\page1.bmp "assets\page1.bmp"
  File /oname=$PLUGINSDIR\page2.bmp "assets\page2.bmp"
  File /oname=$PLUGINSDIR\page3.bmp "assets\page3.bmp"
  File /oname=$PLUGINSDIR\page4.bmp "assets\page4.bmp"
  File /oname=$PLUGINSDIR\page5.bmp "assets\page5.bmp"
  File /oname=$PLUGINSDIR\page6.bmp "assets\page6.bmp"
  CreateFont $FONT_UI "Segoe UI" 15 700
  CreateFont $FONT_SMALL "Segoe UI" 13 600
  StrCpy $AGREED 0
  StrCpy $ADD_START 1
  StrCpy $ADD_DESKTOP 1
  StrCpy $ADD_ASSOC 1
  StrCpy $RUN_APP 1
  StrCpy $REMOVE_DATA 0
  StrCpy $INSTALL_STAGE 0
  StrCpy $INSTALL_DONE 0
FunctionEnd

;--------------------------------
; Helpers

Function AddBg
  System::Call 'USER32::GetClientRect(p $DIALOG, @r0)'
  System::Call '*$0(i,i,i.r3,i.r4)'
  nsDialogs::CreateControl STATIC ${WS_VISIBLE}|${WS_CHILD}|${WS_CLIPSIBLINGS}|${SS_BITMAP} 0 0 0 $3 $4 ""
  Pop $BGCTL
  System::Call 'user32::LoadImage(p 0, t "$PLUGINSDIR\$CURRENT_BG", i ${IMAGE_BITMAP}, i $3, i $4, i ${LR_LOADFROMFILE})p.s'
  Pop $IMAGE
  SendMessage $BGCTL ${STM_SETIMAGE} ${IMAGE_BITMAP} $IMAGE
FunctionEnd

Function SetNextText
  ; $R0 = text
  GetDlgItem $0 $HWNDPARENT 1
  SendMessage $0 ${WM_SETTEXT} 0 "STR:$R0"
FunctionEnd

Function CleanupBg
  System::Call gdi32::DeleteObject(p$IMAGE)
FunctionEnd

;--------------------------------
; Page 1: steampunk / femboy / Minecraft intro

Function PageIntroShow
  !insertmacro MUI_HEADER_TEXT "ChromaLarp: паровой котёл приколов" "Страница 1 из 6 • стимпанк, соксы, редстоун и немного безумия"
  nsDialogs::Create 1018
  Pop $DIALOG
  StrCpy $CURRENT_BG "page1.bmp"
  Call AddBg
  StrCpy $R0 "Погнали! >"
  Call SetNextText
  nsDialogs::Show
  Call CleanupBg
FunctionEnd

Function PageIntroLeave
FunctionEnd

;--------------------------------
; Page 2: warning + agreement checkbox

Function PageWarningShow
  !insertmacro MUI_HEADER_TEXT "СТОП! ЭТО ХУЙНЯ (рофл)" "Страница 2 из 6 • подтверди, что ты в адеквате, кот проверяет"
  nsDialogs::Create 1018
  Pop $DIALOG
  StrCpy $CURRENT_BG "page2.bmp"
  Call AddBg
  nsDialogs::CreateControl BUTTON 0x50012003 0 14u 112u 272u 25u "СОГЛАСЕН(НА): ЭТО ХУЙНЯ,$\r$\nНО Я ВСЁ РАВНО ХОЧУ CHROMALARP"
  Pop $CHECK_AGREE
  SendMessage $CHECK_AGREE ${WM_SETFONT} $FONT_SMALL 1
  SetCtlColors $CHECK_AGREE 0x6ae9ff 0x1a0c12
  ${NSD_OnClick} $CHECK_AGREE OnAgreeClick
  ${If} $AGREED == 1
    ${NSD_SetState} $CHECK_AGREE ${BST_CHECKED}
  ${EndIf}
  GetDlgItem $0 $HWNDPARENT 1
  ${If} $AGREED == 1
    EnableWindow $0 1
  ${Else}
    EnableWindow $0 0
  ${EndIf}
  StrCpy $R0 "Согласен! >"
  Call SetNextText
  nsDialogs::Show
  Call CleanupBg
FunctionEnd

Function OnAgreeClick
  ${NSD_GetState} $CHECK_AGREE $0
  GetDlgItem $1 $HWNDPARENT 1
  ${If} $0 == ${BST_CHECKED}
    EnableWindow $1 1
    StrCpy $AGREED 1
  ${Else}
    EnableWindow $1 0
    StrCpy $AGREED 0
  ${EndIf}
FunctionEnd

Function PageWarningLeave
  ${NSD_GetState} $CHECK_AGREE $0
  ${If} $0 != ${BST_CHECKED}
    MessageBox MB_ICONSTOP "Без согласия котёл не поедет! Поставь галочку — это же рофл :3"
    Abort
  ${EndIf}
  StrCpy $AGREED 1
FunctionEnd

;--------------------------------
; Page 3: install directory

Function PageDirShow
  !insertmacro MUI_HEADER_TEXT "Куда ставить сундук?" "Страница 3 из 6 • Minecraft-пещера и паровые трубы: выбери папку"
  nsDialogs::Create 1018
  Pop $DIALOG
  StrCpy $CURRENT_BG "page3.bmp"
  Call AddBg
  nsDialogs::CreateControl EDIT ${WS_VISIBLE}|${WS_CHILD}|${WS_TABSTOP}|${ES_AUTOHSCROLL} ${WS_EX_CLIENTEDGE} 14u 109u 210u 14u "$INSTDIR"
  Pop $DIREDIT
  SendMessage $DIREDIT ${WM_SETFONT} $FONT_SMALL 1
  nsDialogs::CreateControl BUTTON ${WS_VISIBLE}|${WS_CHILD}|${WS_TABSTOP} 0 230u 108u 60u 17u "Выбрать"
  Pop $0
  SendMessage $0 ${WM_SETFONT} $FONT_SMALL 1
  ${NSD_OnClick} $0 OnBrowseClick
  nsDialogs::CreateControl STATIC ${WS_VISIBLE}|${WS_CHILD} 0 20u 127u 264u 10u ""
  Pop $DIRINFO
  SendMessage $DIRINFO ${WM_SETFONT} $FONT_SMALL 1
  SetCtlColors $DIRINFO 0xc0ffb8 0x16180c
  ${NSD_OnChange} $DIREDIT OnDirChange
  Call UpdateDirStatus
  StrCpy $R0 "Ставить! >"
  Call SetNextText
  nsDialogs::Show
  Call CleanupBg
FunctionEnd

Function OnBrowseClick
  nsDialogs::SelectFolderDialog "Куда ставить сундук с ChromaLarp?" "$INSTDIR"
  Pop $0
  ${If} $0 != ""
    ${NSD_SetText} $DIREDIT "$0"
    StrCpy $INSTDIR "$0"
    Call UpdateDirStatus
  ${EndIf}
FunctionEnd

Function OnDirChange
  ${NSD_GetText} $DIREDIT $0
  StrCpy $INSTDIR "$0"
  Call UpdateDirStatus
FunctionEnd

Function UpdateDirStatus
  ${NSD_GetText} $DIREDIT $0
  GetDlgItem $1 $HWNDPARENT 1
  ${If} $0 == ""
    SendMessage $DIRINFO ${WM_SETTEXT} 0 "STR:Пустой путь? Кот не понял, мяу :("
    EnableWindow $1 0
  ${Else}
    SendMessage $DIRINFO ${WM_SETTEXT} 0 "STR:Кот проверил: путь выглядит съедобно :3"
    EnableWindow $1 1
  ${EndIf}
FunctionEnd

Function PageDirLeave
  ${NSD_GetText} $DIREDIT $0
  ${If} $0 == ""
    MessageBox MB_ICONEXCLAMATION "Кот не нашёл папку. Напиши путь или нажми «Выбрать...»."
    Abort
  ${EndIf}
  StrCpy $INSTDIR "$0"
FunctionEnd

;--------------------------------
; Page 4: options / femboy socks

Function PageOptionsShow
  !insertmacro MUI_HEADER_TEXT "Соксы и приколы" "Страница 4 из 6 • выбери, что поставить вместе с паровым котлом"
  nsDialogs::Create 1018
  Pop $DIALOG
  StrCpy $CURRENT_BG "page4.bmp"
  Call AddBg
  nsDialogs::CreateControl BUTTON 0x50010003 0 14u 99u 272u 12u "Ярлык в меню «Пуск» — кошачий"
  Pop $CHECK_START
  SendMessage $CHECK_START ${WM_SETFONT} $FONT_SMALL 1
  SetCtlColors $CHECK_START 0xfff48c 0x220a0e
  ${If} $ADD_START == 1
    ${NSD_SetState} $CHECK_START ${BST_CHECKED}
  ${EndIf}
  nsDialogs::CreateControl BUTTON 0x50010003 0 14u 112u 272u 12u "Ярлык на рабочем столе — паровой"
  Pop $CHECK_DESKTOP
  SendMessage $CHECK_DESKTOP ${WM_SETFONT} $FONT_SMALL 1
  SetCtlColors $CHECK_DESKTOP 0xde8aff 0x220a0e
  ${If} $ADD_DESKTOP == 1
    ${NSD_SetState} $CHECK_DESKTOP ${BST_CHECKED}
  ${EndIf}
  nsDialogs::CreateControl BUTTON 0x50010003 0 14u 125u 272u 12u "Ассоциации .mrpack / .zip (Open With)"
  Pop $CHECK_ASSOC
  SendMessage $CHECK_ASSOC ${WM_SETFONT} $FONT_SMALL 1
  SetCtlColors $CHECK_ASSOC 0xffffff 0x220a0e
  ${If} $ADD_ASSOC == 1
    ${NSD_SetState} $CHECK_ASSOC ${BST_CHECKED}
  ${EndIf}
  StrCpy $R0 "Далее! >"
  Call SetNextText
  nsDialogs::Show
  Call CleanupBg
FunctionEnd

Function PageOptionsLeave
  ${NSD_GetState} $CHECK_START $0
  ${If} $0 == ${BST_CHECKED}
    StrCpy $ADD_START 1
  ${Else}
    StrCpy $ADD_START 0
  ${EndIf}
  ${NSD_GetState} $CHECK_DESKTOP $0
  ${If} $0 == ${BST_CHECKED}
    StrCpy $ADD_DESKTOP 1
  ${Else}
    StrCpy $ADD_DESKTOP 0
  ${EndIf}
  ${NSD_GetState} $CHECK_ASSOC $0
  ${If} $0 == ${BST_CHECKED}
    StrCpy $ADD_ASSOC 1
  ${Else}
    StrCpy $ADD_ASSOC 0
  ${EndIf}
FunctionEnd

;--------------------------------
; Page 5: custom install progress (timer stages)

Function PageInstallShow
  !insertmacro MUI_HEADER_TEXT "Котёл запущен — ставим приколы" "Страница 5 из 6 • пар, редстоун, соксы и Qt-библиотеки"
  nsDialogs::Create 1018
  Pop $DIALOG
  StrCpy $CURRENT_BG "page5.bmp"
  Call AddBg
  nsDialogs::CreateControl STATIC ${WS_VISIBLE}|${WS_CHILD} 0 18u 105u 264u 12u "Разогреваем паровой котёл..."
  Pop $STATUS
  SendMessage $STATUS ${WM_SETFONT} $FONT_UI 1
  SetCtlColors $STATUS 0xfff49a 0x160c0e
  nsDialogs::CreateControl "msctls_progress32" 0x50000001 0 18u 121u 264u 10u ""
  Pop $PROGRESS
  SendMessage $PROGRESS ${PBM_SETRANGE32} 0 100
  SendMessage $PROGRESS ${PBM_SETBARCOLOR} 0 0xD25AFF
  SendMessage $PROGRESS ${PBM_SETBKCOLOR} 0 0x160c0e
  SendMessage $PROGRESS ${PBM_SETPOS} 0 0
  StrCpy $INSTALL_STAGE 0
  StrCpy $INSTALL_DONE 0
  GetDlgItem $0 $HWNDPARENT 1
  EnableWindow $0 0
  GetDlgItem $0 $HWNDPARENT 3
  EnableWindow $0 0
  StrCpy $R0 "Ставим..."
  Call SetNextText
  ${NSD_CreateTimer} InstallTick 120
  nsDialogs::Show
  Call CleanupBg
FunctionEnd

Function InstallTick
  ${If} $INSTALL_STAGE == 0
    SendMessage $STATUS ${WM_SETTEXT} 0 "STR:Куём exe-файлы в паровой кузнице..."
    SendMessage $PROGRESS ${PBM_SETPOS} 8 0
    nsExec::Exec /TIMEOUT=2000 'TaskKill /IM ${APP_EXE} /F'
    CreateDirectory "$INSTDIR"
    SetOutPath "$INSTDIR"
    File "${APP_EXE}"
    File "chromalarp_filelink.exe"
    File "qt.conf"
    File "qtlogging.ini"
    File "README-Windows.txt"
    File "LICENSE"
    File "COPYING.md"
    File "THIRD-PARTY-NOTICES.txt"
    SendMessage $PROGRESS ${PBM_SETPOS} 24 0
    StrCpy $INSTALL_STAGE 1
    Return
  ${EndIf}
  ${If} $INSTALL_STAGE == 1
    SendMessage $STATUS ${WM_SETTEXT} 0 "STR:Закидываем Qt-библиотеки и драконьи DLL..."
    SendMessage $PROGRESS ${PBM_SETPOS} 28 0
    SetOutPath "$INSTDIR"
    File *.dll
    File "opengl32sw.dll"
    SendMessage $PROGRESS ${PBM_SETPOS} 56 0
    StrCpy $INSTALL_STAGE 2
    Return
  ${EndIf}
  ${If} $INSTALL_STAGE == 2
    SendMessage $STATUS ${WM_SETTEXT} 0 "STR:Распихиваем плагины, переводы и кошачьи ярлыки..."
    SendMessage $PROGRESS ${PBM_SETPOS} 60 0
    SetOutPath "$INSTDIR"
    File /r "iconengines"
    File /r "imageformats"
    File /r "jars"
    File /r "platforms"
    File /r "styles"
    File /r "tls"
    File /r "translations"
    SendMessage $PROGRESS ${PBM_SETPOS} 80 0
    StrCpy $INSTALL_STAGE 3
    Return
  ${EndIf}
  ${If} $INSTALL_STAGE == 3
    SendMessage $STATUS ${WM_SETTEXT} 0 "STR:Прописываем реестр, ассоциации и uninstaller..."
    SendMessage $PROGRESS ${PBM_SETPOS} 84 0
    WriteRegStr HKCU "${UNINST_ROOT}" "InstallDir" "$INSTDIR"
    ; URL handler chromalarp://
    WriteRegStr HKCU "Software\Classes\chromalarp" "URL Protocol" ""
    WriteRegStr HKCU "Software\Classes\chromalarp\shell\open\command" "" '"$INSTDIR\${APP_EXE}" "%1"'
    ; Open With associations
    ${If} $ADD_ASSOC == 1
      WriteRegStr HKCU "Software\Classes\ChromaLarp.App" "" "ChromaLarp Modpack"
      WriteRegStr HKCU "Software\Classes\ChromaLarp.App\DefaultIcon" "" "$INSTDIR\${APP_EXE},0"
      WriteRegStr HKCU "Software\Classes\ChromaLarp.App\shell\open\command" "" '"$INSTDIR\${APP_EXE}" -I "%1"'
      WriteRegStr HKCU "Software\Classes\Applications\chromalarp.exe" "FriendlyAppName" "ChromaLarp"
      WriteRegStr HKCU "Software\Classes\Applications\chromalarp.exe\shell\open\command" "" '"$INSTDIR\${APP_EXE}" -I "%1"'
      WriteRegStr HKCU "Software\Classes\Applications\chromalarp.exe\Capabilities" "ApplicationDescription" "ChromaLarp — паровой фембой-котёл для Minecraft"
      WriteRegStr HKCU "Software\Classes\Applications\chromalarp.exe\Capabilities" "ApplicationName" "ChromaLarp"
      WriteRegStr HKCU "Software\Classes\Applications\chromalarp.exe\Capabilities\FileAssociations" ".mrpack" "ChromaLarp.App"
      WriteRegStr HKCU "Software\Classes\Applications\chromalarp.exe\Capabilities\FileAssociations" ".zip" "ChromaLarp.App"
      WriteRegStr HKCU "Software\RegisteredApplications" "ChromaLarp" "Software\Classes\Applications\chromalarp.exe\Capabilities"
      WriteRegNone HKCU "Software\Classes\.mrpack\OpenWithProgids" "ChromaLarp.App"
      WriteRegNone HKCU "Software\Classes\.zip\OpenWithProgids" "ChromaLarp.App"
    ${EndIf}
    ; Shortcuts
    ${If} $ADD_START == 1
      CreateShortcut "$SMPROGRAMS\ChromaLarp.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
    ${EndIf}
    ${If} $ADD_DESKTOP == 1
      CreateShortcut "$DESKTOP\ChromaLarp.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
    ${EndIf}
    ; Add/Remove Programs entry
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "ChromaLarp"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE}"
    WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe" _?=$INSTDIR'
    WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S _?=$INSTDIR'
    WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "Sigmo & Dobriden"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
    WriteRegStr HKCU "${UNINST_KEY}" "VersionMajor" "12"
    WriteRegStr HKCU "${UNINST_KEY}" "VersionMinor" "0"
    WriteRegStr HKCU "${UNINST_KEY}" "Comments" "Паровой фембой-котёл для Minecraft"
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
    ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
    IntFmt $0 "0x%08X" $0
    WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" "$0"
    WriteUninstaller "$INSTDIR\uninstall.exe"
    SendMessage $PROGRESS ${PBM_SETPOS} 96 0
    StrCpy $INSTALL_STAGE 4
    Return
  ${EndIf}
  ${If} $INSTALL_STAGE == 4
    SendMessage $STATUS ${WM_SETTEXT} 0 "STR:Готово! Котёл пыхтит, фембой доволен :3"
    SendMessage $PROGRESS ${PBM_SETPOS} 100 0
    ${NSD_KillTimer} InstallTick
    StrCpy $INSTALL_DONE 1
    GetDlgItem $0 $HWNDPARENT 1
    EnableWindow $0 1
    StrCpy $R0 "К финишу! >"
    Call SetNextText
    StrCpy $INSTALL_STAGE 5
    Return
  ${EndIf}
FunctionEnd

Function PageInstallLeave
  ${If} $INSTALL_DONE != 1
    MessageBox MB_ICONEXCLAMATION "Котёл ещё не докипел! Подожди секунду."
    Abort
  ${EndIf}
FunctionEnd

;--------------------------------
; Page 6: finish

Function PageFinishShow
  !insertmacro MUI_HEADER_TEXT "Готово! Котёл поставлен" "Страница 6 из 6 • спасибо, что выбрал ChromaLarp :3"
  nsDialogs::Create 1018
  Pop $DIALOG
  StrCpy $CURRENT_BG "page6.bmp"
  Call AddBg
  nsDialogs::CreateControl BUTTON 0x50010003 0 14u 118u 272u 14u "Запустить ChromaLarp прямо сейчас :3"
  Pop $RUN_CHECK
  SendMessage $RUN_CHECK ${WM_SETFONT} $FONT_UI 1
  SetCtlColors $RUN_CHECK 0xf4b6ff 0x200a0e
  ${If} $RUN_APP == 1
    ${NSD_SetState} $RUN_CHECK ${BST_CHECKED}
  ${EndIf}
  GetDlgItem $0 $HWNDPARENT 1
  SendMessage $0 ${WM_SETTEXT} 0 "STR:Завершить!"
  GetDlgItem $0 $HWNDPARENT 2
  ShowWindow $0 ${SW_HIDE}
  GetDlgItem $0 $HWNDPARENT 3
  ShowWindow $0 ${SW_HIDE}
  nsDialogs::Show
  Call CleanupBg
FunctionEnd

Function PageFinishLeave
  ${NSD_GetState} $RUN_CHECK $0
  ${If} $0 == ${BST_CHECKED}
    StrCpy $RUN_APP 1
    ExecShell "open" "$INSTDIR\${APP_EXE}"
  ${Else}
    StrCpy $RUN_APP 0
  ${EndIf}
FunctionEnd

;--------------------------------
; Uninstaller UI

Function un.onInit
  InitPluginsDir
  File /oname=$PLUGINSDIR\uninstall.bmp "assets\uninstall.bmp"
  CreateFont $FONT_UI "Segoe UI" 15 700
  CreateFont $FONT_SMALL "Segoe UI" 13 600
  StrCpy $REMOVE_DATA 0
  StrCpy $UNINST_AGREE 0
FunctionEnd

Function un.AddBg
  System::Call 'USER32::GetClientRect(p $DIALOG, @r0)'
  System::Call '*$0(i,i,i.r3,i.r4)'
  nsDialogs::CreateControl STATIC ${WS_VISIBLE}|${WS_CHILD}|${WS_CLIPSIBLINGS}|${SS_BITMAP} 0 0 0 $3 $4 ""
  Pop $BGCTL
  System::Call 'user32::LoadImage(p 0, t "$PLUGINSDIR\$CURRENT_BG", i ${IMAGE_BITMAP}, i $3, i $4, i ${LR_LOADFROMFILE})p.s'
  Pop $IMAGE
  SendMessage $BGCTL ${STM_SETIMAGE} ${IMAGE_BITMAP} $IMAGE
FunctionEnd

Function un.SetNextText
  GetDlgItem $0 $HWNDPARENT 1
  SendMessage $0 ${WM_SETTEXT} 0 "STR:$R0"
FunctionEnd

Function un.CleanupBg
  System::Call gdi32::DeleteObject(p$IMAGE)
FunctionEnd

Function un.PageUninstallShow
  GetDlgItem $0 $HWNDPARENT 1037
  SendMessage $0 ${WM_SETTEXT} 0 "STR:Выключаем паровой котёл?"
  GetDlgItem $0 $HWNDPARENT 1038
  SendMessage $0 ${WM_SETTEXT} 0 "STR:Страница удаления • кот немножко против, но ты тут главный"
  nsDialogs::Create 1018
  Pop $DIALOG
  StrCpy $CURRENT_BG "uninstall.bmp"
  Call un.AddBg
  nsDialogs::CreateControl BUTTON 0x50012003 0 14u 95u 272u 25u "ДА, ВЫКЛЮЧИТЬ КОТЁЛ,$\r$\nУДАЛИТЬ CHROMALARP"
  Pop $UNINST_AGREE
  SendMessage $UNINST_AGREE ${WM_SETFONT} $FONT_UI 1
  SetCtlColors $UNINST_AGREE 0xb0d8ff 0x120c14
  ${NSD_OnClick} $UNINST_AGREE un.OnUninstAgreeClick
  nsDialogs::CreateControl BUTTON 0x50010003 0 14u 122u 272u 14u "Снести инстансы и конфиги ChromaLarp"
  Pop $UNINST_DATA
  SendMessage $UNINST_DATA ${WM_SETFONT} $FONT_SMALL 1
  SetCtlColors $UNINST_DATA 0xffe0b0 0x120c14
  GetDlgItem $0 $HWNDPARENT 1
  EnableWindow $0 0
  StrCpy $R0 "Удалить! >"
  Call un.SetNextText
  nsDialogs::Show
  Call un.CleanupBg
FunctionEnd

Function un.OnUninstAgreeClick
  ${NSD_GetState} $UNINST_AGREE $0
  GetDlgItem $1 $HWNDPARENT 1
  ${If} $0 == ${BST_CHECKED}
    EnableWindow $1 1
  ${Else}
    EnableWindow $1 0
  ${EndIf}
FunctionEnd

Function un.PageUninstallLeave
  ${NSD_GetState} $UNINST_AGREE $0
  ${If} $0 != ${BST_CHECKED}
    MessageBox MB_ICONEXCLAMATION "Котёл нельзя выключить без подтверждения! Поставь галочку."
    Abort
  ${EndIf}
  ${NSD_GetState} $UNINST_DATA $0
  ${If} $0 == ${BST_CHECKED}
    StrCpy $REMOVE_DATA 1
  ${Else}
    StrCpy $REMOVE_DATA 0
  ${EndIf}
FunctionEnd

Section "-HiddenInstallerStub"
  ; Installation is performed by the custom progress page timer.
SectionEnd

Section "Uninstall"
  nsExec::Exec /TIMEOUT=2000 'TaskKill /IM ${APP_EXE} /F'
  Delete "$INSTDIR\${APP_EXE}"
  Delete "$INSTDIR\chromalarp_filelink.exe"
  Delete "$INSTDIR\qt.conf"
  Delete "$INSTDIR\qtlogging.ini"
  Delete "$INSTDIR\README-Windows.txt"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\COPYING.md"
  Delete "$INSTDIR\THIRD-PARTY-NOTICES.txt"
  Delete "$INSTDIR\*.dll"
  RMDir /r "$INSTDIR\iconengines"
  RMDir /r "$INSTDIR\imageformats"
  RMDir /r "$INSTDIR\jars"
  RMDir /r "$INSTDIR\platforms"
  RMDir /r "$INSTDIR\styles"
  RMDir /r "$INSTDIR\tls"
  RMDir /r "$INSTDIR\translations"
  Delete "$INSTDIR\uninstall.exe"
  Delete "$SMPROGRAMS\ChromaLarp.lnk"
  Delete "$DESKTOP\ChromaLarp.lnk"
  DeleteRegKey HKCU "${UNINST_KEY}"
  DeleteRegKey HKCU "${UNINST_ROOT}"
  DeleteRegKey HKCU "Software\Classes\chromalarp"
  DeleteRegKey HKCU "Software\Classes\ChromaLarp.App"
  DeleteRegKey HKCU "Software\Classes\Applications\chromalarp.exe"
  DeleteRegValue HKCU "Software\RegisteredApplications" "ChromaLarp"
  DeleteRegValue HKCU "Software\Classes\.mrpack\OpenWithProgids" "ChromaLarp.App"
  DeleteRegValue HKCU "Software\Classes\.zip\OpenWithProgids" "ChromaLarp.App"
  ${If} $REMOVE_DATA == 1
    RMDir /r "$APPDATA\ChromaLarp"
  ${EndIf}
  RMDir "$INSTDIR"
SectionEnd

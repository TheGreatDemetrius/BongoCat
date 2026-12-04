; BongoCat installer script for NSIS 3.
;
; One-click install: no pages other than the progress window, which closes
; itself. The installer copies BongoCat.exe to Program Files, signs it with a
; certificate generated on this machine, and adds only the public part of that
; certificate to the LocalMachine "Trusted Root Certification Authorities"
; store. The private key never leaves LocalMachine\My and is deleted before the
; installer exits.

Unicode true
SetCompressor /SOLID lzma
RequestExecutionLevel admin          ; also ends up in the uninstaller manifest
ManifestSupportedOS Win10
ManifestDPIAware true

!define MUI_ICON   "..\res\BongoCat.ico"
!define MUI_UNICON "..\res\BongoCat.ico"

!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!include "WinVer.nsh"
!include "FileFunc.nsh"
!include "StrFunc.nsh"

${Using:StrFunc} StrStr
${Using:StrFunc} StrRep

!define APP_NAME      "BongoCat"
!define APP_VERSION   "1.0.0.0"
!define APP_PUBLISHER "TheGreatDemetrius"
!define APP_EXE       "BongoCat.exe"
!define APP_KEY       "Software\BongoCat"
!define UNINST_KEY    "Software\Microsoft\Windows\CurrentVersion\Uninstall\BongoCat"
!define WNDCLASS      "BongoCat.MainWindow.{3398CC86-A9B0-48C2-84A2-A2FDDD356F07}"
!define APP_SRC       "..\x64\Release\BongoCat.exe"

; BrandingText must come after the constants above: NSIS only expands ${...}
; for constants that are already defined at the point of use.
BrandingText "${APP_NAME} ${APP_VERSION}"

; package.ps1 passes the SHA-256 of the executable and of sign.ps1 so the
; installer can verify both files it stages. Missing defines are a build error:
; a hand-run `makensis installer\BongoCat.nsi` must not produce an installer
; that silently skips the checks.
!ifndef APP_SHA256
  !error "APP_SHA256 is not defined; build the installer with installer\package.ps1."
!endif
!ifndef SIGN_SCRIPT_SHA256
  !error "SIGN_SCRIPT_SHA256 is not defined; build the installer with installer\package.ps1."
!endif
; An empty define passes !ifndef, and StrStr with an empty substring returns the
; whole input, which would turn the script-integrity check into a no-op. Reject
; empty values at compile time so a hand-run makensis cannot skip the checks.
!if "${APP_SHA256}" == ""
  !error "APP_SHA256 is empty; build the installer with installer\package.ps1."
!endif
!if "${SIGN_SCRIPT_SHA256}" == ""
  !error "SIGN_SCRIPT_SHA256 is empty; build the installer with installer\package.ps1."
!endif

Name "${APP_NAME}"
OutFile "..\BongoCatSetup.exe"
InstallDir "$PROGRAMFILES64\${APP_NAME}"

ShowInstDetails nevershow
ShowUninstDetails nevershow
AutoCloseWindow true

VIProductVersion "${APP_VERSION}"
VIAddVersionKey "ProductName"      "${APP_NAME}"
VIAddVersionKey "CompanyName"      "${APP_PUBLISHER}"
VIAddVersionKey "FileDescription"  "${APP_NAME} Setup"
VIAddVersionKey "FileVersion"      "${APP_VERSION}"
VIAddVersionKey "ProductVersion"   "${APP_VERSION}"
VIAddVersionKey "LegalCopyright"   "2026 ${APP_PUBLISHER}"
VIAddVersionKey "OriginalFilename" "BongoCatSetup.exe"

Var CloseAppResult

; State used by the install transaction and its rollback. The old values are
; saved before the first registry write so a failed update can put the previous
; uninstall entry back instead of leaving this run's values behind.
Var BuildCheckAvailable
Var OldDisplayVersion
Var OldEstimatedSize
Var OldInstallLocation
Var HadEstimatedSize
Var HadUninstallKey
Var DidBackupUninstaller
Var DidInstallUninstaller
Var DidBackupShortcut
Var DidCreateShortcut
Var RegistryTouched
Var RestoreFailed
Var FirstInstallDeletePending

!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"
!insertmacro MUI_LANGUAGE "Russian"
!insertmacro MUI_LANGUAGE "SimpChinese"
!insertmacro MUI_LANGUAGE "Spanish"
!insertmacro MUI_LANGUAGE "Japanese"
!insertmacro MUI_LANGUAGE "PortugueseBR"

LangString ErrUnsupported ${LANG_ENGLISH} "BongoCat requires 64-bit Windows 10 version 1809 (build 17763) or newer."
LangString ErrUnsupported ${LANG_RUSSIAN} "BongoCat требует 64-разрядную Windows 10 версии 1809 (сборка 17763) или новее."
LangString ErrUnsupported ${LANG_SIMPCHINESE} "BongoCat 需要 64 位 Windows 10 版本 1809（内部版本 17763）或更高版本。"
LangString ErrUnsupported ${LANG_SPANISH} "BongoCat requiere Windows 10 de 64 bits, versión 1809 (compilación 17763) o posterior."
LangString ErrUnsupported ${LANG_JAPANESE} "BongoCat には 64 ビット版 Windows 10 バージョン 1809（ビルド 17763）以降が必要です。"
LangString ErrUnsupported ${LANG_PORTUGUESEBR} "O BongoCat requer Windows 10 de 64 bits, versão 1809 (build 17763) ou mais recente."

LangString ErrAppRunning ${LANG_ENGLISH} "BongoCat is still running and could not be closed. Close it and try again."
LangString ErrAppRunning ${LANG_RUSSIAN} "BongoCat всё ещё запущен и не закрылся. Закройте его и повторите попытку."
LangString ErrAppRunning ${LANG_SIMPCHINESE} "BongoCat 仍在运行且无法关闭。请关闭后重试。"
LangString ErrAppRunning ${LANG_SPANISH} "BongoCat sigue en ejecución y no se pudo cerrar. Ciérrelo y vuelva a intentarlo."
LangString ErrAppRunning ${LANG_JAPANESE} "BongoCat が実行中で、終了できませんでした。終了してからもう一度お試しください。"
LangString ErrAppRunning ${LANG_PORTUGUESEBR} "O BongoCat ainda está em execução e não pôde ser fechado. Feche-o e tente novamente."

LangString ErrSignFailed ${LANG_ENGLISH} "Could not sign BongoCat.exe, so the installation was cancelled."
LangString ErrSignFailed ${LANG_RUSSIAN} "Не удалось подписать BongoCat.exe, поэтому установка отменена."
LangString ErrSignFailed ${LANG_SIMPCHINESE} "无法对 BongoCat.exe 进行签名，安装已取消。"
LangString ErrSignFailed ${LANG_SPANISH} "No se pudo firmar BongoCat.exe, por lo que se canceló la instalación."
LangString ErrSignFailed ${LANG_JAPANESE} "BongoCat.exe に署名できなかったため、インストールを中止しました。"
LangString ErrSignFailed ${LANG_PORTUGUESEBR} "Não foi possível assinar o BongoCat.exe, portanto a instalação foi cancelada."

LangString ErrInstallFailed ${LANG_ENGLISH} "Could not replace BongoCat.exe. The previous installation was kept."
LangString ErrInstallFailed ${LANG_RUSSIAN} "Не удалось заменить BongoCat.exe. Предыдущая установка сохранена."
LangString ErrInstallFailed ${LANG_SIMPCHINESE} "无法替换 BongoCat.exe。已保留之前的安装。"
LangString ErrInstallFailed ${LANG_SPANISH} "No se pudo reemplazar BongoCat.exe. Se conservó la instalación anterior."
LangString ErrInstallFailed ${LANG_JAPANESE} "BongoCat.exe を置き換えできませんでした。以前のインストールは保持されています。"
LangString ErrInstallFailed ${LANG_PORTUGUESEBR} "Não foi possível substituir o BongoCat.exe. A instalação anterior foi mantida."
LangString ErrInstallFailedFresh ${LANG_ENGLISH} "Could not install BongoCat.exe. No changes were made."
LangString ErrInstallFailedFresh ${LANG_RUSSIAN} "Не удалось установить BongoCat.exe. Изменения не внесены."
LangString ErrInstallFailedFresh ${LANG_SIMPCHINESE} "无法安装 BongoCat.exe。未做任何更改。"
LangString ErrInstallFailedFresh ${LANG_SPANISH} "No se pudo instalar BongoCat.exe. No se realizó ningún cambio."
LangString ErrInstallFailedFresh ${LANG_JAPANESE} "BongoCat.exe をインストールできませんでした。変更は加えられていません。"
LangString ErrInstallFailedFresh ${LANG_PORTUGUESEBR} "Não foi possível instalar o BongoCat.exe. Nenhuma alteração foi feita."

LangString ErrStaging ${LANG_ENGLISH} "Could not secure the temporary installation directory, so the installation was cancelled."
LangString ErrStaging ${LANG_RUSSIAN} "Не удалось защитить временный каталог установки, поэтому установка отменена."
LangString ErrStaging ${LANG_SIMPCHINESE} "无法保护临时安装目录，安装已取消。"
LangString ErrStaging ${LANG_SPANISH} "No se pudo proteger el directorio temporal de instalación, por lo que se canceló la instalación."
LangString ErrStaging ${LANG_JAPANESE} "一時インストールディレクトリを保護できなかったため、インストールを中止しました。"
LangString ErrStaging ${LANG_PORTUGUESEBR} "Não foi possível proteger o diretório temporário de instalação, portanto a instalação foi cancelada."

LangString ErrRestoreFailed ${LANG_ENGLISH} "Could not restore the previous BongoCat.exe. The backup is kept at:"
LangString ErrRestoreFailed ${LANG_RUSSIAN} "Не удалось восстановить предыдущий BongoCat.exe. Резервная копия сохранена здесь:"
LangString ErrRestoreFailed ${LANG_SIMPCHINESE} "无法恢复之前的 BongoCat.exe。备份保存在："
LangString ErrRestoreFailed ${LANG_SPANISH} "No se pudo restaurar el BongoCat.exe anterior. La copia de seguridad se conserva en:"
LangString ErrRestoreFailed ${LANG_JAPANESE} "以前の BongoCat.exe を復元できませんでした。バックアップは次の場所に保存されています:"
LangString ErrRestoreFailed ${LANG_PORTUGUESEBR} "Não foi possível restaurar o BongoCat.exe anterior. O backup foi mantido em:"

LangString ErrLaunchFailed ${LANG_ENGLISH} "BongoCat was installed, but could not be started. Start it from the Start menu."
LangString ErrLaunchFailed ${LANG_RUSSIAN} "BongoCat установлен, но запустить его не удалось. Запустите его из меню «Пуск»."
LangString ErrLaunchFailed ${LANG_SIMPCHINESE} "BongoCat 已安装，但无法启动。请从“开始”菜单启动它。"
LangString ErrLaunchFailed ${LANG_SPANISH} "BongoCat se instaló, pero no se pudo iniciar. Inícielo desde el menú Inicio."
LangString ErrLaunchFailed ${LANG_JAPANESE} "BongoCat はインストールされましたが、起動できませんでした。スタート メニューから起動してください。"
LangString ErrLaunchFailed ${LANG_PORTUGUESEBR} "O BongoCat foi instalado, mas não pôde ser iniciado. Inicie-o pelo menu Iniciar."

; Use the OS UI language when its primary language is one of the six supported
; languages and English otherwise. English is inserted first, so it is the
; default. Primary IDs: 9=en, 25=ru, 4=zh, 10=es, 17=ja, 22=pt.
!macro SelectLanguage
  System::Call 'kernel32::GetUserDefaultUILanguage() i .r0'
  IntOp $0 $0 & 0x3FF
  ${Switch} $0
    ${Case} 9
      StrCpy $LANGUAGE ${LANG_ENGLISH}
      ${Break}
    ${Case} 25
      StrCpy $LANGUAGE ${LANG_RUSSIAN}
      ${Break}
    ${Case} 4
      StrCpy $LANGUAGE ${LANG_SIMPCHINESE}
      ${Break}
    ${Case} 10
      StrCpy $LANGUAGE ${LANG_SPANISH}
      ${Break}
    ${Case} 17
      StrCpy $LANGUAGE ${LANG_JAPANESE}
      ${Break}
    ${Case} 22
      StrCpy $LANGUAGE ${LANG_PORTUGUESEBR}
      ${Break}
  ${EndSwitch}
!macroend

!macro AbortStaging
  MessageBox MB_ICONSTOP|MB_OK "$(ErrStaging)" /SD IDOK
  SetErrorLevel 1
  Abort
!macroend

; $PLUGINSDIR lives under %TEMP%, which the user who started the installer can
; write to even though the installer itself runs elevated. An attacker could
; therefore swap sign.ps1 or the executable between the hash check and the
; signature. The directory is secured before anything is extracted into it:
; ownership has to change as well, because the owner of an object always keeps
; an implicit WRITE_DAC. A High mandatory label covers everything created later
; (the .cer, thumbprint.txt, plug-in DLLs): those files are owned by the user
; again, and the label stops a medium-integrity process from rewriting even the
; DACL of a file it owns. Every step is mandatory, so a directory that cannot be
; protected aborts the installation instead of being used as is. icacls is run
; with ExecWait, a built-in command, so no plug-in has to be extracted first.
!macro SecureStagingDir
  InitPluginsDir
  ; ExecWait leaves the output variable untouched when the process cannot be
  ; started and only sets the error flag. Clear the flag and preload a non-zero
  ; value before every call, so a failed launch cannot be mistaken for a
  ; successful icacls run that returned 0.
  ClearErrors
  StrCpy $0 1
  ExecWait '"$SYSDIR\icacls.exe" "$PLUGINSDIR" /setowner "*S-1-5-32-544"' $0
  ${If} ${Errors}
    !insertmacro AbortStaging
  ${EndIf}
  ${If} $0 != 0
    !insertmacro AbortStaging
  ${EndIf}
  ClearErrors
  StrCpy $0 1
  ExecWait '"$SYSDIR\icacls.exe" "$PLUGINSDIR" /inheritance:r /grant:r "*S-1-5-18:(OI)(CI)F" "*S-1-5-32-544:(OI)(CI)F"' $0
  ${If} ${Errors}
    !insertmacro AbortStaging
  ${EndIf}
  ${If} $0 != 0
    !insertmacro AbortStaging
  ${EndIf}
  ClearErrors
  StrCpy $0 1
  ExecWait '"$SYSDIR\icacls.exe" "$PLUGINSDIR" /setintegritylevel (OI)(CI)High' $0
  ${If} ${Errors}
    !insertmacro AbortStaging
  ${EndIf}
  ${If} $0 != 0
    !insertmacro AbortStaging
  ${EndIf}
!macroend

; Plug-in DLLs are extracted into $PLUGINSDIR on first use and cached there for
; the rest of the run, which leaves them owned by the installing user as well.
; System.dll is already extracted by SelectLanguage; nsExec.dll is pulled in
; here, while nothing sensitive is staged yet, so the ownership pass that
; follows covers both and no later call loads a file the user could still take
; over through its DACL.
!macro WarmUpPlugins
  nsExec::ExecToStack '"$SYSDIR\cmd.exe" /c exit 0'
  Pop $0
  Pop $1
!macroend

; Files extracted by `File` are owned by the installing user again, which would
; hand back WRITE_DAC, so ownership and the DACL are re-applied to the whole
; tree. icacls ignores (OI)(CI) for files and would leave them without a DACL,
; hence files get explicit rights and only the directory keeps inheritance for
; the files the signing script creates later.
!macro SecureStagedFiles
  ClearErrors
  StrCpy $0 1
  ExecWait '"$SYSDIR\icacls.exe" "$PLUGINSDIR" /T /setowner "*S-1-5-32-544"' $0
  ${If} ${Errors}
    !insertmacro AbortStaging
  ${EndIf}
  ${If} $0 != 0
    !insertmacro AbortStaging
  ${EndIf}
  ClearErrors
  StrCpy $0 1
  ExecWait '"$SYSDIR\icacls.exe" "$PLUGINSDIR" /T /inheritance:r /grant:r "*S-1-5-18:F" "*S-1-5-32-544:F"' $0
  ${If} ${Errors}
    !insertmacro AbortStaging
  ${EndIf}
  ${If} $0 != 0
    !insertmacro AbortStaging
  ${EndIf}
  ClearErrors
  StrCpy $0 1
  ExecWait '"$SYSDIR\icacls.exe" "$PLUGINSDIR" /grant:r "*S-1-5-18:(OI)(CI)F" "*S-1-5-32-544:(OI)(CI)F"' $0
  ${If} ${Errors}
    !insertmacro AbortStaging
  ${EndIf}
  ${If} $0 != 0
    !insertmacro AbortStaging
  ${EndIf}
!macroend

; The window class is checked rather than the image name, so only this
; application is closed. WM_CLOSE takes the normal shutdown path, which saves
; the counter and the position before the process releases the executable.
!macro CloseRunningAppMacro PREFIX
Function ${PREFIX}CloseRunningApp
  Push $0
  Push $1
  StrCpy $CloseAppResult "ok"

  System::Call 'user32::FindWindowW(w "${WNDCLASS}", p 0) p .r0'
  ${If} $0 != 0
    System::Call 'user32::PostMessageW(p $0, i 0x0010, p 0, p 0)'
    StrCpy $1 0
    ${Do}
      Sleep 100
      IntOp $1 $1 + 100
      System::Call 'user32::FindWindowW(w "${WNDCLASS}", p 0) p .r0'
      ${If} $0 == 0
        ${Break}
      ${EndIf}
    ${LoopWhile} $1 < 5000
  ${EndIf}

  ${If} $0 != 0
    StrCpy $CloseAppResult "fail"
  ${EndIf}

  Pop $1
  Pop $0
FunctionEnd
!macroend

!insertmacro CloseRunningAppMacro ""
!insertmacro CloseRunningAppMacro "un."

; Sysnative is the 64-bit System32 for this 32-bit installer. ARM64 is rejected
; in .onInit, so the System32 fallback only covers unusual x64 setups.
!macro ResolvePowerShell
  StrCpy $R8 "$WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe"
  ${IfNot} ${FileExists} "$R8"
    StrCpy $R8 "$WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"
  ${EndIf}
!macroend

Function .onInit
  ; Must run before SelectLanguage and before any plug-in is used: System.dll
  ; is extracted into $PLUGINSDIR, and from that moment on nothing in there may
  ; be writable by the user who started the installer.
  !insertmacro SecureStagingDir
  !insertmacro SelectLanguage
  !insertmacro WarmUpPlugins
  !insertmacro SecureStagedFiles

  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP|MB_OK "$(ErrUnsupported)" /SD IDOK
    Abort
  ${EndIf}
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP|MB_OK "$(ErrUnsupported)" /SD IDOK
    Abort
  ${EndIf}
  ; AtLeastWin10 above already proved the OS family, so a missing or unreadable
  ; build number must not be reported as an old OS: continue without the build
  ; check, but still reject ARM64 below. A malformed value is still compared as
  ; a number and rejected, because CurrentBuildNumber is numeric on real systems.
  StrCpy $BuildCheckAvailable 0
  ClearErrors
  ReadRegStr $0 HKLM "SOFTWARE\Microsoft\Windows NT\CurrentVersion" CurrentBuildNumber
  ${If} ${Errors}
    DetailPrint "Could not read CurrentBuildNumber; skipping the build check."
  ${ElseIf} $0 == ""
    DetailPrint "CurrentBuildNumber is empty; skipping the build check."
  ${ElseIf} $0 < 17763
    MessageBox MB_ICONSTOP|MB_OK "$(ErrUnsupported)" /SD IDOK
    Abort
  ${Else}
    StrCpy $BuildCheckAvailable 1
  ${EndIf}

  ; RunningX64 only proves that this 32-bit process is running under a 64-bit
  ; OS; it is also true for x86 emulation on ARM64, where the x64 payload cannot
  ; run on Windows 10. IsNativeARM64 uses IsWow64Process2, which exists since
  ; Windows 10 1709, so it is only called once the build check has succeeded.
  ; If the build number could not be read, use the environment instead: a
  ; 32-bit process on ARM64 has PROCESSOR_ARCHITEW6432=ARM64.
  ${If} $BuildCheckAvailable == 1
    ${If} ${IsNativeARM64}
      MessageBox MB_ICONSTOP|MB_OK "$(ErrUnsupported)" /SD IDOK
      Abort
    ${EndIf}
  ${Else}
    ReadEnvStr $0 "PROCESSOR_ARCHITEW6432"
    ${If} $0 == "ARM64"
      MessageBox MB_ICONSTOP|MB_OK "$(ErrUnsupported)" /SD IDOK
      Abort
    ${EndIf}
  ${EndIf}

  ; InstallDirRegKey ignores SetRegView, so the previous location is read here.
  SetRegView 64
  ReadRegStr $0 HKLM "${APP_KEY}" "InstallLocation"
  ${If} $0 != ""
    StrCpy $INSTDIR $0
  ${EndIf}
FunctionEnd

Function un.onInit
  !insertmacro SecureStagingDir
  !insertmacro SelectLanguage
  !insertmacro WarmUpPlugins
  !insertmacro SecureStagedFiles
  SetRegView 64
  SetAutoClose true
FunctionEnd

Section "Install"
  SetShellVarContext all
  SetRegView 64
  SetAutoClose true

  ; There is no directory page, and /D= must not point the installation (and
  ; later the uninstaller) at an arbitrary directory. Reuse the recorded
  ; location or fall back to Program Files, ignoring any command-line value.
  StrCpy $INSTDIR "$PROGRAMFILES64\${APP_NAME}"
  ReadRegStr $0 HKLM "${APP_KEY}" "InstallLocation"
  ${If} $0 != ""
    StrCpy $INSTDIR $0
  ${EndIf}

  Call CloseRunningApp
  ${If} $CloseAppResult == "fail"
    MessageBox MB_ICONSTOP|MB_OK "$(ErrAppRunning)" /SD IDOK
    SetErrorLevel 1
    Abort
  ${EndIf}

  ; Remember the previous trust anchor before anything is changed.
  ReadRegStr $R9 HKLM "${APP_KEY}" "CertThumbprint"

  ; Sign and verify the new executable while it is still in $PLUGINSDIR.
  ; $INSTDIR and the registry are not touched until the signature is valid,
  ; so a failed update leaves the previous installation intact.
  File /oname=$PLUGINSDIR\${APP_EXE} "${APP_SRC}"
  File /oname=$PLUGINSDIR\sign.ps1 "sign.ps1"
  Delete "$PLUGINSDIR\thumbprint.txt"

  ; $PLUGINSDIR was secured in .onInit, but these files are owned by the
  ; installing user again, so the protection is re-applied before anything is
  ; read back or executed.
  !insertmacro SecureStagedFiles

  ; The signing script is the only thing that runs elevated from here, so its
  ; bytes must match the copy package.ps1 hashed. certutil prints the digest on a
  ; line of its own; searching for the expected value avoids parsing the
  ; localized header, and spaces are removed because older certutil builds
  ; separate the bytes. StrStr compares case-insensitively, which is correct for
  ; hex. nsExec was extracted and secured in .onInit, so it is safe to call.
  nsExec::ExecToStack '"$SYSDIR\certutil.exe" -hashfile "$PLUGINSDIR\sign.ps1" SHA256'
  Pop $0
  Pop $1
  StrCpy $R4 "fail"
  ${If} $0 == "0"
    ${StrRep} $2 "$1" " " ""
    ${StrStr} $3 "$2" "${SIGN_SCRIPT_SHA256}"
    ${If} $3 != ""
      StrCpy $R4 "ok"
    ${EndIf}
  ${EndIf}
  ${If} $R4 != "ok"
    DetailPrint "The staged signing script did not match SIGN_SCRIPT_SHA256."
    DetailPrint "$1"
    MessageBox MB_ICONSTOP|MB_OK "$(ErrSignFailed)" /SD IDOK
    Delete "$PLUGINSDIR\sign.ps1"
    Delete "$PLUGINSDIR\thumbprint.txt"
    SetErrorLevel 1
    Abort
  ${EndIf}

  ; Sysnative is the 64-bit System32 for this 32-bit installer. ARM64 is rejected
  ; in .onInit, so the System32 fallback only covers unusual x64 setups.
  !insertmacro ResolvePowerShell

  nsExec::ExecToStack '"$R8" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$PLUGINSDIR\sign.ps1" -Exe "$PLUGINSDIR\${APP_EXE}" -ExpectedSha256 "${APP_SHA256}" -ThumbprintFile "$PLUGINSDIR\thumbprint.txt"'
  Pop $0   ; exit code ("0", "error" or "timeout")
  Pop $1   ; stdout
  ${If} $0 != "0"
    DetailPrint "$1"
    MessageBox MB_ICONSTOP|MB_OK "$(ErrSignFailed)" /SD IDOK
    Delete "$PLUGINSDIR\sign.ps1"
    Delete "$PLUGINSDIR\thumbprint.txt"
    SetErrorLevel 1
    Abort
  ${EndIf}

  FileOpen $R6 "$PLUGINSDIR\thumbprint.txt" r
  FileRead $R6 $R7
  FileClose $R6
  ${If} $R7 == ""
    ; The thumbprint is missing even though sign.ps1 imported a root before it
    ; wrote the file. Aborting here must not leave that root trusted, so drop
    ; every certificate this application owns except the one recorded for the
    ; installed copy, which the abort restores. The script reads that value from
    ; the registry itself, so nothing is passed on the command line and a first
    ; install needs no special case. Errors are ignored: the abort below is the
    ; outcome that matters, and -Cleanup cannot fail the install a second time.
    nsExec::ExecToLog '"$R8" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$PLUGINSDIR\sign.ps1" -Cleanup -KeepInstalled'
    Pop $0
    MessageBox MB_ICONSTOP|MB_OK "$(ErrSignFailed)" /SD IDOK
    Delete "$PLUGINSDIR\sign.ps1"
    Delete "$PLUGINSDIR\thumbprint.txt"
    SetErrorLevel 1
    Abort
  ${EndIf}

  ; Save the values this run may overwrite so a failed update can be undone.
  ; DisplayName, Publisher, DisplayIcon, UninstallString, QuietUninstallString,
  ; NoModify and NoRepair are derived from the constants above and cannot differ
  ; between versions; only DisplayVersion, EstimatedSize and InstallLocation can.
  ReadRegStr $OldDisplayVersion HKLM "${UNINST_KEY}" "DisplayVersion"
  ReadRegStr $OldInstallLocation HKLM "${APP_KEY}" "InstallLocation"
  ReadRegStr $0 HKLM "${UNINST_KEY}" "DisplayName"
  ${If} $0 != ""
    StrCpy $HadUninstallKey 1
  ${Else}
    StrCpy $HadUninstallKey 0
  ${EndIf}
  ClearErrors
  ReadRegDWORD $OldEstimatedSize HKLM "${UNINST_KEY}" "EstimatedSize"
  ${If} ${Errors}
    StrCpy $HadEstimatedSize 0
  ${Else}
    StrCpy $HadEstimatedSize 1
  ${EndIf}

  StrCpy $R5 0   ; set once the previous exe has been moved to .old
  StrCpy $R3 0   ; set once this run's exe is in place
  StrCpy $DidBackupUninstaller 0
  StrCpy $DidInstallUninstaller 0
  StrCpy $DidBackupShortcut 0
  StrCpy $DidCreateShortcut 0
  StrCpy $RegistryTouched 0
  StrCpy $RestoreFailed 0
  StrCpy $FirstInstallDeletePending 0

  ClearErrors
  CreateDirectory "$INSTDIR"
  IfErrors install_failed

  ; Build the uninstaller next to its destination first. A failure here leaves
  ; the previous Uninstall.exe untouched and aborts before the exe is swapped.
  Delete "$INSTDIR\Uninstall.exe.new"
  ClearErrors
  WriteUninstaller "$INSTDIR\Uninstall.exe.new"
  IfErrors install_failed
  IfFileExists "$INSTDIR\Uninstall.exe.new" 0 install_failed

  ; Copy the signed file next to its destination first, so both a failed copy
  ; and a failed rename can be rolled back without touching the old exe.
  Delete "$PLUGINSDIR\${APP_EXE}.new"
  ClearErrors
  Rename "$PLUGINSDIR\${APP_EXE}" "$PLUGINSDIR\${APP_EXE}.new"
  IfErrors install_failed
  Delete "$INSTDIR\${APP_EXE}.new"
  ClearErrors
  CopyFiles /SILENT "$PLUGINSDIR\${APP_EXE}.new" "$INSTDIR"
  IfErrors install_failed
  IfFileExists "$INSTDIR\${APP_EXE}.new" 0 install_failed

  ; A previous update can leave .old locked by a cat that is still running in
  ; another session. The fixed name must be free before this run moves the
  ; current executable aside, so a file that survives the delete is renamed to
  ; a per-run name and scheduled for deletion at reboot. This keeps the next
  ; update from failing on a name that is still held by the running image.
  Delete "$INSTDIR\${APP_EXE}.old"
  ${If} ${FileExists} "$INSTDIR\${APP_EXE}.old"
    System::Call 'kernel32::GetCurrentProcessId() i .r1'
    System::Call 'kernel32::GetTickCount() i .r2'
    StrCpy $R2 "$INSTDIR\${APP_EXE}.old.$1.$2"
    ClearErrors
    Rename "$INSTDIR\${APP_EXE}.old" "$R2"
    IfErrors install_failed
    Delete /REBOOTOK "$R2"
  ${EndIf}
  IfFileExists "$INSTDIR\${APP_EXE}" 0 install_swap
    ClearErrors
    Rename "$INSTDIR\${APP_EXE}" "$INSTDIR\${APP_EXE}.old"
    IfErrors install_failed
    StrCpy $R5 1
  install_swap:
  ClearErrors
  Rename "$INSTDIR\${APP_EXE}.new" "$INSTDIR\${APP_EXE}"
  IfErrors install_failed
  StrCpy $R3 1

  ; Put the new uninstaller in place now, keeping the previous one for rollback.
  ; The rename stays on one volume, so it cannot fail halfway like a copy.
  IfFileExists "$INSTDIR\Uninstall.exe" 0 uninstaller_ready
    Delete "$INSTDIR\Uninstall.exe.old"
    ClearErrors
    Rename "$INSTDIR\Uninstall.exe" "$INSTDIR\Uninstall.exe.old"
    IfErrors install_failed
    StrCpy $DidBackupUninstaller 1
  uninstaller_ready:
  StrCpy $DidInstallUninstaller 1
  ClearErrors
  Rename "$INSTDIR\Uninstall.exe.new" "$INSTDIR\Uninstall.exe"
  IfErrors install_failed
  IfFileExists "$INSTDIR\Uninstall.exe" 0 install_failed

  ; Publish the shortcut and registry entries before the commit. Commit retires
  ; the previous certificate, so it must be the last step that can require a
  ; rollback: after it succeeds the previous executable can no longer run.
  ClearErrors
  CreateDirectory "$SMPROGRAMS"
  IfErrors install_failed
  IfFileExists "$SMPROGRAMS\${APP_NAME}.lnk" 0 shortcut_ready
    Delete "$SMPROGRAMS\${APP_NAME}.lnk.old"
    ClearErrors
    Rename "$SMPROGRAMS\${APP_NAME}.lnk" "$SMPROGRAMS\${APP_NAME}.lnk.old"
    IfErrors install_failed
    StrCpy $DidBackupShortcut 1
  shortcut_ready:
  StrCpy $DidCreateShortcut 1
  ClearErrors
  CreateShortCut "$SMPROGRAMS\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}"
  IfErrors install_failed
  IfFileExists "$SMPROGRAMS\${APP_NAME}.lnk" 0 install_failed

  StrCpy $RegistryTouched 1
  ClearErrors
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  IfErrors install_failed
  ClearErrors
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  IfErrors install_failed
  ClearErrors
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE}"
  IfErrors install_failed
  ClearErrors
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${APP_PUBLISHER}"
  IfErrors install_failed
  ClearErrors
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  IfErrors install_failed
  ClearErrors
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  IfErrors install_failed
  ClearErrors
  WriteRegStr HKLM "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  IfErrors install_failed
  ClearErrors
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  IfErrors install_failed
  ClearErrors
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
  IfErrors install_failed
  ; EstimatedSize now includes Uninstall.exe, which is already in place. The
  ; .old backups are still present until the commit succeeds, so the value can
  ; be slightly high; it is a display hint only. GetSize leaves the error flag
  ; set by its final FindNext even when it succeeds, so an empty result is the
  ; only reliable failure signal; skip the hint instead of writing 0.
  ${GetSize} "$INSTDIR" "/S=0K /G=1" $0 $1 $2
  ${If} $0 == ""
    DetailPrint "Could not compute EstimatedSize; leaving it unset."
  ${Else}
    ClearErrors
    WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" "$0"
    IfErrors install_failed
  ${EndIf}

  ClearErrors
  WriteRegStr HKLM "${APP_KEY}" "InstallLocation" "$INSTDIR"
  IfErrors install_failed

  ; Publish the new thumbprint and only then retire the previous certificate.
  ; This is the last fallible step: once the old certificate is gone, the old
  ; executable cannot be restored, so nothing that needs a rollback may follow.
  ; ExecToLog also logs sign.ps1's warning if a private key survives.
  nsExec::ExecToLog '"$R8" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$PLUGINSDIR\sign.ps1" -Commit -ThumbprintFile "$PLUGINSDIR\thumbprint.txt"'
  Pop $0
  ${If} $0 != "0"
    Goto install_failed
  ${EndIf}
  Delete /REBOOTOK "$INSTDIR\${APP_EXE}.old"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe.old"
  Delete "$SMPROGRAMS\${APP_NAME}.lnk.old"
  Delete "$INSTDIR\Uninstall.exe.new"
  Delete "$PLUGINSDIR\sign.ps1"
  Delete "$PLUGINSDIR\thumbprint.txt"

  ; explorer.exe hands the request to the running shell, so the application
  ; starts as the logged-on user rather than elevated. A launch failure does not
  ; invalidate the installation, so it is reported without rolling back.
  ${IfNot} ${Silent}
    ClearErrors
    Exec '"$WINDIR\explorer.exe" "$INSTDIR\${APP_EXE}"'
    ${If} ${Errors}
      DetailPrint "Could not start the application."
      MessageBox MB_ICONEXCLAMATION|MB_OK "$(ErrLaunchFailed)" /SD IDOK
    ${EndIf}
  ${EndIf}
  Goto install_done

  install_failed:
  ; Undo only what this run changed. The order mirrors the install order, so a
  ; failure at any point leaves the previous installation in place.
  Delete "$INSTDIR\${APP_EXE}.new"
  Delete "$INSTDIR\Uninstall.exe.new"

  ${If} $DidInstallUninstaller == 1
    Delete "$INSTDIR\Uninstall.exe"
  ${EndIf}
  ${If} $DidBackupUninstaller == 1
    ClearErrors
    Rename "$INSTDIR\Uninstall.exe.old" "$INSTDIR\Uninstall.exe"
    ${If} ${Errors}
      DetailPrint "Could not restore the previous Uninstall.exe."
    ${EndIf}
  ${EndIf}

  ${If} $DidCreateShortcut == 1
    Delete "$SMPROGRAMS\${APP_NAME}.lnk"
  ${EndIf}
  ${If} $DidBackupShortcut == 1
    ClearErrors
    Rename "$SMPROGRAMS\${APP_NAME}.lnk.old" "$SMPROGRAMS\${APP_NAME}.lnk"
    ${If} ${Errors}
      DetailPrint "Could not restore the previous Start-menu shortcut."
    ${EndIf}
  ${EndIf}

  ${If} $RegistryTouched == 1
    ${If} $HadUninstallKey == 1
      ${If} $OldDisplayVersion != ""
        WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "$OldDisplayVersion"
      ${Else}
        DeleteRegValue HKLM "${UNINST_KEY}" "DisplayVersion"
      ${EndIf}
      ${If} $HadEstimatedSize == 1
        WriteRegDWORD HKLM "${UNINST_KEY}" "EstimatedSize" "$OldEstimatedSize"
      ${Else}
        DeleteRegValue HKLM "${UNINST_KEY}" "EstimatedSize"
      ${EndIf}
    ${Else}
      DeleteRegKey HKLM "${UNINST_KEY}"
    ${EndIf}
    ${If} $OldInstallLocation != ""
      WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$OldInstallLocation"
      WriteRegStr HKLM "${APP_KEY}" "InstallLocation" "$OldInstallLocation"
    ${Else}
      DeleteRegValue HKLM "${UNINST_KEY}" "InstallLocation"
      DeleteRegValue HKLM "${APP_KEY}" "InstallLocation"
    ${EndIf}
  ${EndIf}

  ${If} $R5 == "1"
    ; Rename refuses to overwrite, so drop this run's exe before restoring.
    ClearErrors
    Delete "$INSTDIR\${APP_EXE}"
    ${If} ${Errors}
      StrCpy $RestoreFailed 1
    ${Else}
      ClearErrors
      Rename "$INSTDIR\${APP_EXE}.old" "$INSTDIR\${APP_EXE}"
      ${If} ${Errors}
        StrCpy $RestoreFailed 1
      ${EndIf}
    ${EndIf}
  ${ElseIf} $R3 == "1"
    ; A first install has no previous executable to restore. The file this run
    ; put in place is signed by the certificate removed below, so it could never
    ; launch again; leaving it would also keep $INSTDIR from being removed.
    ClearErrors
    Delete "$INSTDIR\${APP_EXE}"
    ${If} ${Errors}
      ClearErrors
      Delete /REBOOTOK "$INSTDIR\${APP_EXE}"
      ${If} ${Errors}
        DetailPrint "Could not remove the new executable; remove it manually."
      ${EndIf}
      StrCpy $FirstInstallDeletePending 1
    ${EndIf}
  ${EndIf}

  ${If} $R9 == ""
    DeleteRegValue HKLM "${APP_KEY}" "CertThumbprint"
    ; A first install creates APP_KEY only to hold InstallLocation and the
    ; thumbprint; remove the now-empty key so the rollback leaves no trace.
    DeleteRegKey /ifempty HKLM "${APP_KEY}"
  ${Else}
    WriteRegStr HKLM "${APP_KEY}" "CertThumbprint" "$R9"
  ${EndIf}
  ${If} $R7 != ""
    nsExec::ExecToLog '"$SYSDIR\certutil.exe" -delstore Root "$R7"'
    Pop $0
    nsExec::ExecToLog '"$SYSDIR\certutil.exe" -delstore My "$R7"'
    Pop $0
  ${EndIf}
  Delete "$PLUGINSDIR\sign.ps1"
  Delete "$PLUGINSDIR\thumbprint.txt"
  ; The message must match what was left behind: a failed update keeps the
  ; previous installation, a failed first install leaves nothing. A failed
  ; restore is reported separately because the backup is still on disk, and
  ; $INSTDIR is then left alone so the backup cannot be swept away.
  ${If} $RestoreFailed == 1
    MessageBox MB_ICONSTOP|MB_OK "$(ErrRestoreFailed)$\r$\n$INSTDIR\${APP_EXE}.old" /SD IDOK
    Goto install_failed_end
  ${EndIf}
  RMDir "$INSTDIR"
  ${If} $FirstInstallDeletePending == 1
    MessageBox MB_ICONSTOP|MB_OK "$(ErrInstallFailedFresh)" /SD IDOK
    Goto install_failed_end
  ${EndIf}
  IfFileExists "$INSTDIR\${APP_EXE}" 0 install_failed_fresh
  MessageBox MB_ICONSTOP|MB_OK "$(ErrInstallFailed)" /SD IDOK
  Goto install_failed_end
  install_failed_fresh:
  MessageBox MB_ICONSTOP|MB_OK "$(ErrInstallFailedFresh)" /SD IDOK
  install_failed_end:
  SetErrorLevel 1
  Abort

  install_done:
SectionEnd

Section "Uninstall"
  SetShellVarContext all
  SetRegView 64
  SetAutoClose true

  Call un.CloseRunningApp
  ${If} $CloseAppResult == "fail"
    MessageBox MB_ICONSTOP|MB_OK "$(ErrAppRunning)" /SD IDOK
    SetErrorLevel 1
    Abort
  ${EndIf}

  ; Remove every root this application ever created, including certificates
  ; orphaned by an interrupted update, instead of only the recorded thumbprint.
  ; The script is included in the uninstaller itself, so no extra file remains
  ; in $INSTDIR.
  File /oname=$PLUGINSDIR\sign.ps1 "sign.ps1"
  !insertmacro SecureStagedFiles
  !insertmacro ResolvePowerShell
  nsExec::ExecToLog '"$R8" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$PLUGINSDIR\sign.ps1" -Cleanup'
  Pop $1
  Delete "$PLUGINSDIR\sign.ps1"
  ${If} $1 != "0"
    ; PowerShell may be unavailable by policy. Fall back to the thumbprint the
    ; installer recorded.
    ReadRegStr $0 HKLM "${APP_KEY}" "CertThumbprint"
    ${If} $0 != ""
      nsExec::ExecToLog '"$SYSDIR\certutil.exe" -delstore Root "$0"'
      Pop $1
      nsExec::ExecToLog '"$SYSDIR\certutil.exe" -delstore My "$0"'
      Pop $1
    ${EndIf}
  ${EndIf}

  ; The application keeps its counter, skin and position in HKCU and writes its
  ; autostart values there too, so clean every loaded profile, not only the one
  ; that started the uninstaller (it may run under another administrator).
  ; Deleting HKCU first covers the current user even when the enumeration fails;
  ; the Run and StartupApproved values are not under ${APP_KEY}, so they are
  ; deleted explicitly as well.
  DeleteRegKey HKCU "${APP_KEY}"
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "BongoCat"
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run" "BongoCat"
  StrCpy $0 0
  ${Do}
    EnumRegKey $1 HKU "" $0
    ${If} $1 == ""
      ${Break}
    ${EndIf}
    DeleteRegKey HKU "$1\${APP_KEY}"
    DeleteRegValue HKU "$1\Software\Microsoft\Windows\CurrentVersion\Run" "BongoCat"
    DeleteRegValue HKU "$1\Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run" "BongoCat"
    IntOp $0 $0 + 1
  ${Loop}

  Delete "$SMPROGRAMS\${APP_NAME}.lnk"
  Delete "$SMPROGRAMS\${APP_NAME}.lnk.old"
  SetOutPath $TEMP
  ; Remove only files this installer owns. $INSTDIR may point at a directory
  ; that also contains unrelated user files, so never recurse into it. A copy
  ; that another logged-in session still runs cannot be deleted now, so it is
  ; scheduled for deletion at reboot. The wildcard removes backups an update
  ; renamed out of the way for the same reason.
  Delete /REBOOTOK "$INSTDIR\${APP_EXE}"
  Delete /REBOOTOK "$INSTDIR\${APP_EXE}.new"
  Delete /REBOOTOK "$INSTDIR\${APP_EXE}.old"
  Delete /REBOOTOK "$INSTDIR\${APP_EXE}.old.*"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe.new"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe.old"
  Delete /REBOOTOK "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  DeleteRegKey HKLM "${UNINST_KEY}"
  DeleteRegKey HKLM "${APP_KEY}"
SectionEnd

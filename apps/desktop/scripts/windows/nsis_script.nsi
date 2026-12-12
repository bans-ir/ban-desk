Unicode true
; Set search path
!addincludedir "${__FILEDIR__}"
!addplugindir /x86-unicode "${__FILEDIR__}"
!define /ifndef TARGET_ARCH x64
!define /ifndef APP_BUILD_DIR "..\..\..\..\build\windows\${TARGET_ARCH}\release"
!ifndef SERVICE_BUILD_ID
    !error "Package the installer with pkg.ps1 to supply the expected service build."
!endif

; Installer initial constants
!define PRODUCT_NAME "BanDesk"
!define PRODUCT_VERSION "${VERSION}"
!define PRODUCT_VERSION_NUMERIC "${VERSION_NUMERIC}"
!define PRODUCT_PUBLISHER "BanDesk"
!define PRODUCT_WEB_SITE "https://bans.ir/"
!define APP_NAME "BanDesk"
!define UNINSTALL_REG_KEY "BanDesk"
!define UNLOCK_CLSID "{FBEC31A3-7425-4EB0-9A95-C0F61B79CF3A}"
!define UNLOCK_PROVIDER "Software\Microsoft\Windows\CurrentVersion\Authentication\Credential Providers\${UNLOCK_CLSID}"
!define UNLOCK_COM "Software\Classes\CLSID\${UNLOCK_CLSID}"
!define PRODUCT_SERVICE_NAME "BanDeskService"
!define REPAIR_FILENAME "Repair-BanDesk-Service.cmd"
!define REPAIR_SHORTCUT "BanDesk Service Repair.lnk"

; Installer icon path
!define MUI_ICON "${__FILEDIR__}\..\..\resources\windows\bandesk.ico"

; Compression settings
SetCompressor /FINAL lzma

; Request admin privileges (needed to write HKLM)
RequestExecutionLevel admin

; ------ MUI Modern UI Definition ------
!include "MUI.nsh"
!include "nsDialogs.nsh"
!define MUI_ABORTWARNING
; Persian is the default; the choice is remembered for the uninstaller.
!define MUI_LANGDLL_REGISTRY_ROOT "HKCU"
!define MUI_LANGDLL_REGISTRY_KEY "Software\${PRODUCT_NAME}"
!define MUI_LANGDLL_REGISTRY_VALUENAME "InstallerLanguage"
!define MUI_WELCOMEPAGE_TEXT "$(WELCOME_TEXT)"
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES

; Add run-after-install option
!define MUI_FINISHPAGE_RUN
!define MUI_FINISHPAGE_RUN_TEXT "$(RUN_APP)"
!define MUI_FINISHPAGE_RUN_FUNCTION LaunchApp
!define MUI_FINISHPAGE_NOREBOOTSUPPORT

!insertmacro MUI_PAGE_FINISH
UninstPage custom un.DataPage un.LeaveDataPage
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Farsi"
!insertmacro MUI_LANGUAGE "English"
LangString WELCOME_TEXT ${LANG_FARSI} "این برنامه BanDesk را نصب می‌کند و درایور نمایشگر مجازی Amyuni و کارت صدای مجازی VB-CABLE از VB-Audio را آماده می‌کند. اگر این درایورها از قبل نصب باشند، از همان‌ها استفاده می‌شود.$\r$\n$\r$\nVB-CABLE نرم‌افزاری اهدایی است؛ می‌توانید در www.vb-cable.com از سازندهٔ آن حمایت کنید یا مجوز آن را بخرید."
LangString WELCOME_TEXT ${LANG_ENGLISH} "Setup will install BanDesk and prepare the Amyuni virtual display driver and the VB-CABLE virtual sound card from VB-Audio. Drivers that are already installed are reused.$\r$\n$\r$\nVB-CABLE is donationware; you can support its author or buy a license at www.vb-cable.com."
LangString RUN_APP ${LANG_FARSI} "اجرای BanDesk"
LangString RUN_APP ${LANG_ENGLISH} "Run BanDesk"
LangString NEED_WIN10 ${LANG_FARSI} "BanDesk به ویندوز ۱۰ یا جدیدتر نیاز دارد."
LangString NEED_WIN10 ${LANG_ENGLISH} "BanDesk requires Windows 10 or later."
LangString NEED_X64 ${LANG_FARSI} "برای ویندوز ۳۲ بیتی از نصب‌کنندهٔ x86 برنامهٔ BanDesk استفاده کنید."
LangString NEED_X64 ${LANG_ENGLISH} "For 32-bit Windows, use the BanDesk x86 installer."
LangString RUNNING_INSTALL ${LANG_FARSI} "BanDesk در حال اجراست. آن را ببندیم و نصب را ادامه دهیم؟"
LangString RUNNING_INSTALL ${LANG_ENGLISH} "BanDesk is running. Do you want to close it and continue the installation?"
LangString INSTALL_ABORTED ${LANG_FARSI} "نصب لغو شد."
LangString INSTALL_ABORTED ${LANG_ENGLISH} "Installation has been aborted."
LangString AUTOSTART_RETRY_LOG ${LANG_FARSI} "BanDesk انتقال تنظیم اجرای خودکار را در اجرای بعدی دوباره امتحان می‌کند."
LangString AUTOSTART_RETRY_LOG ${LANG_ENGLISH} "BanDesk will retry auto-start migration on the next launch."
LangString AUTOSTART_RETRY ${LANG_FARSI} "BanDesk انتقال تنظیم اجرای خودکار را دفعهٔ بعد که باز شود دوباره امتحان می‌کند."
LangString AUTOSTART_RETRY ${LANG_ENGLISH} "BanDesk will retry auto-start migration when you next open it."
LangString RUNNING_UNINSTALL ${LANG_FARSI} "BanDesk در حال اجراست. آن را ببندیم و حذف را ادامه دهیم؟"
LangString RUNNING_UNINSTALL ${LANG_ENGLISH} "BanDesk is running. Do you want to close it and uninstall?"
LangString UNINSTALL_ABORTED ${LANG_FARSI} "حذف برنامه لغو شد."
LangString UNINSTALL_ABORTED ${LANG_ENGLISH} "Uninstallation has been aborted."
LangString AUTOSTART_REMOVE_FAILED ${LANG_FARSI} "حذف اجرای خودکار BanDesk ممکن نشد. کارهای باقی‌ماندهٔ «BanDesk Autostart» را در Task Scheduler حذف کنید."
LangString AUTOSTART_REMOVE_FAILED ${LANG_ENGLISH} "Could not remove BanDesk auto-start. Remove any remaining BanDesk Autostart tasks in Task Scheduler."
LangString PURGE_FAILED ${LANG_FARSI} "پاک کردن همهٔ داده‌های BanDesk ممکن نشد. برنامه‌هایی را که از این فایل‌ها استفاده می‌کنند ببندید و حذف برنامه را دوباره اجرا کنید."
LangString PURGE_FAILED ${LANG_ENGLISH} "Could not remove all BanDesk data. Close any programs using these files, then run the uninstaller again."
LangString DRV_PREPARING ${LANG_FARSI} "در حال آماده‌سازی $R9"
LangString DRV_PREPARING ${LANG_ENGLISH} "Preparing $R9"
LangString DRV_PENDING ${LANG_FARSI} "درایور $R9 نصب شد؛ در انتظار پایان راه‌اندازی دستگاه توسط ویندوز (3010)."
LangString DRV_PENDING ${LANG_ENGLISH} "$R9 driver installed; waiting for Windows to finish initializing the device (3010)."
LangString DRV_DEFERRED ${LANG_FARSI} "حذف درایور قبلی $R9 هنوز کامل نشده است؛ نصب آن این بار به تعویق افتاد (3017)."
LangString DRV_DEFERRED ${LANG_ENGLISH} "The previous $R9 driver has not finished uninstalling; installation was postponed this time (3017)."
LangString DRV_FAILED_LOG ${LANG_FARSI} "آماده‌سازی درایور $R9 ناموفق بود، کد خطا $0."
LangString DRV_FAILED_LOG ${LANG_ENGLISH} "$R9 driver setup failed, error code $0."
LangString DRV_FAILED ${LANG_FARSI} "آماده‌سازی درایور $R9 ناموفق بود (کد خطا $0). نصب BanDesk ادامه می‌یابد. برای تلاش دوباره، نصب‌کننده را دوباره اجرا کنید."
LangString DRV_FAILED ${LANG_ENGLISH} "$R9 driver setup failed (error code $0). BanDesk installation will continue. Run the installer again to retry."
LangString DRV_DONE ${LANG_FARSI} "درایور $R9 نصب شد."
LangString DRV_DONE ${LANG_ENGLISH} "$R9 driver installed."
LangString DRV_AMYUNI ${LANG_FARSI} "نمایشگر مجازی Amyuni"
LangString DRV_AMYUNI ${LANG_ENGLISH} "Amyuni virtual display"
LangString UN_TITLE ${LANG_FARSI} "حذف BanDesk"
LangString UN_TITLE ${LANG_ENGLISH} "Uninstall BanDesk"
LangString UN_SUBTITLE ${LANG_FARSI} "داده‌های محلی به‌طور پیش‌فرض نگه داشته می‌شوند تا در نصب دوباره استفاده شوند."
LangString UN_SUBTITLE ${LANG_ENGLISH} "Local data is kept by default for use if you reinstall."
LangString UN_PURGE ${LANG_FARSI} "داده‌های محلی BanDesk هم پاک شود"
LangString UN_PURGE ${LANG_ENGLISH} "Also delete BanDesk local data"
LangString UN_PURGE_DETAIL ${LANG_FARSI} "شناسهٔ این دستگاه، گذرواژه‌های ذخیره‌شده، دستگاه‌های مورد اعتماد، تنظیمات و سابقهٔ اتصال کاربر فعلی و گزارش‌های برنامه و سرویس پاک می‌شوند. این کار برگشت‌پذیر نیست."
LangString UN_PURGE_DETAIL ${LANG_ENGLISH} "Deletes this device's ID, saved passwords, trusted devices, the current user's settings and connection history, and app and service logs. This cannot be undone."
LangString SVC_STOPPING_OLD ${LANG_FARSI} "در حال متوقف کردن سرویس فعلی BanDesk"
LangString SVC_STOPPING_OLD ${LANG_ENGLISH} "Stopping existing BanDesk service"
LangString SVC_STOPPING_OLD_SC ${LANG_FARSI} "در حال متوقف کردن سرویس فعلی BanDesk از طریق مدیر سرویس‌های ویندوز"
LangString SVC_STOPPING_OLD_SC ${LANG_ENGLISH} "Stopping existing BanDesk service via Service Control Manager"
LangString SVC_STOP_OLD_FAILED ${LANG_FARSI} "متوقف کردن سرویس فعلی BanDesk ناموفق بود. نصب لغو می‌شود."
LangString SVC_STOP_OLD_FAILED ${LANG_ENGLISH} "Failed to stop the existing BanDesk service. The installation will be aborted."
LangString SVC_REGISTERING ${LANG_FARSI} "در حال ثبت سرویس BanDesk"
LangString SVC_REGISTERING ${LANG_ENGLISH} "Registering BanDesk service"
LangString SVC_REGISTER_FAILED_LOG ${LANG_FARSI} "ثبت سرویس BanDesk ناموفق بود."
LangString SVC_REGISTER_FAILED_LOG ${LANG_ENGLISH} "Failed to register the BanDesk service."
LangString SVC_REGISTER_FAILED ${LANG_FARSI} "ثبت سرویس BanDesk ناموفق بود. نصب لغو می‌شود."
LangString SVC_REGISTER_FAILED ${LANG_ENGLISH} "Failed to register the BanDesk service. The installation will be aborted."
LangString SVC_REGISTERED ${LANG_FARSI} "سرویس BanDesk ثبت شد"
LangString SVC_REGISTERED ${LANG_ENGLISH} "BanDesk service registered"
LangString SVC_FILES_MISSING ${LANG_FARSI} "فایل‌های سرویس BanDesk در بستهٔ نصب نیستند. نصب لغو می‌شود."
LangString SVC_FILES_MISSING ${LANG_ENGLISH} "BanDesk service files are missing from the installer package. The installation will be aborted."
LangString UPGRADE_FAILED_LOG ${LANG_FARSI} "ارتقای سرویس کامل نشد. از منوی استارت «BanDesk Service Repair» را باز کنید یا روی $INSTDIR\${REPAIR_FILENAME} دوبار کلیک کنید."
LangString UPGRADE_FAILED_LOG ${LANG_ENGLISH} "The service upgrade did not finish. Open “BanDesk Service Repair” from the Start menu, or double-click $INSTDIR\${REPAIR_FILENAME}."
LangString UPGRADE_FAILED ${LANG_FARSI} "ارتقای سرویس کامل نشد. از منوی استارت «BanDesk Service Repair» را باز کنید و درخواست دسترسی مدیر را تأیید کنید. می‌توانید روی این فایل هم دوبار کلیک کنید:$\r$\n$INSTDIR\${REPAIR_FILENAME}"
LangString UPGRADE_FAILED ${LANG_ENGLISH} "The service upgrade did not finish. Open “BanDesk Service Repair” from the Start menu and approve the administrator prompt. You can also double-click this file:$\r$\n$INSTDIR\${REPAIR_FILENAME}"
LangString SVC_STOPPING ${LANG_FARSI} "در حال متوقف کردن سرویس BanDesk"
LangString SVC_STOPPING ${LANG_ENGLISH} "Stopping BanDesk service"
LangString SVC_REMOVING ${LANG_FARSI} "در حال حذف سرویس BanDesk"
LangString SVC_REMOVING ${LANG_ENGLISH} "Removing BanDesk service"
LangString SVC_REMOVING_SC ${LANG_FARSI} "در حال حذف سرویس BanDesk از طریق مدیر سرویس‌های ویندوز"
LangString SVC_REMOVING_SC ${LANG_ENGLISH} "Removing BanDesk service via Service Control Manager"
LangString SVC_STOP_FAILED ${LANG_FARSI} "متوقف کردن سرویس BanDesk ناموفق بود. حذف برنامه لغو می‌شود."
LangString SVC_STOP_FAILED ${LANG_ENGLISH} "Failed to stop the BanDesk service. Uninstall will be aborted."
LangString SVC_REMOVE_FAILED ${LANG_FARSI} "حذف سرویس BanDesk ناموفق بود. حذف برنامه لغو می‌شود."
LangString SVC_REMOVE_FAILED ${LANG_ENGLISH} "Failed to remove the BanDesk service. Uninstall will be aborted."
LangString USBMMIDD_RECORD_FAILED ${LANG_FARSI} "ثبت حذفِ در انتظارِ usbmmidd ممکن نشد؛ درایور دست‌نخورده می‌ماند"
LangString USBMMIDD_RECORD_FAILED ${LANG_ENGLISH} "Could not record pending usbmmidd removal; leaving the driver untouched"
LangString USBMMIDD_REMOVING ${LANG_FARSI} "در حال حذف درایور نمایشگر مجازی usbmmidd که BanDesk نصب کرده است"
LangString USBMMIDD_REMOVING ${LANG_ENGLISH} "Removing the usbmmidd virtual display driver installed by BanDesk"
LangString USBMMIDD_RESTART ${LANG_FARSI} "حذف درایور usbmmidd به راه‌اندازی دوبارهٔ ویندوز نیاز دارد؛ نشانگر نصب آن نگه داشته می‌شود"
LangString USBMMIDD_RESTART ${LANG_ENGLISH} "usbmmidd driver removal requires a restart; keeping its installation marker"
LangString USBMMIDD_RETURNED ${LANG_FARSI} "حذف درایور usbmmidd کد $2 را برگرداند؛ نشانگر نصب آن نگه داشته می‌شود. اگر «USB Mobile Monitor Virtual Display» در Device Manager مانده است، آن را حذف کنید"
LangString USBMMIDD_RETURNED ${LANG_ENGLISH} "usbmmidd driver removal returned $2; keeping its installation marker. Remove 'USB Mobile Monitor Virtual Display' from Device Manager if it remains"
LangString USBMMIDD_UNCONFIRMED ${LANG_FARSI} "حذف usbmmidd تأیید نشد (پرس‌وجو کد $2 را برگرداند)؛ نشانگر نصب آن نگه داشته می‌شود"
LangString USBMMIDD_UNCONFIRMED ${LANG_ENGLISH} "Could not confirm usbmmidd removal (query returned $2); keeping its installation marker"
!insertmacro MUI_RESERVEFILE_INSTALLOPTIONS
!insertmacro MUI_RESERVEFILE_LANGDLL
; ------ End of MUI Definition ------

; Include LogicLib for process handling
!include "LogicLib.nsh"
!include "WinVer.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
Var UpdateMode
Var DriverSetupResult
Var UnattendedBeforeInstall
Var InstallFailureCode
Var PurgeCheckbox
Var PurgeLocalData

Function .onInit
    StrCpy $InstallFailureCode 1
    StrCpy $LANGUAGE ${LANG_FARSI}
    ${IfNot} ${Silent}
        !insertmacro MUI_LANGDLL_DISPLAY
    ${EndIf}
    ${IfNot} ${AtLeastWin10}
        MessageBox MB_ICONSTOP|MB_OK "$(NEED_WIN10)" /SD IDOK
        SetErrorLevel 1
        Abort
    ${EndIf}
    !if "${TARGET_ARCH}" == "x64"
        ${IfNot} ${RunningX64}
            MessageBox MB_ICONSTOP|MB_OK "$(NEED_X64)" /SD IDOK
            SetErrorLevel 1
            Abort
        ${EndIf}
    !endif
    ${GetParameters} $0
    ClearErrors
    ${GetOptions} $0 "/CROSSDESK_UPDATE" $1
    StrCpy $UpdateMode 0
    ${IfNot} ${Errors}
        StrCpy $UpdateMode 1
    ${EndIf}
FunctionEnd

Name "${PRODUCT_NAME} ${PRODUCT_VERSION}"
OutFile "bandesk-win-${TARGET_ARCH}-${PRODUCT_VERSION}.exe"
VIProductVersion "${PRODUCT_VERSION_NUMERIC}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "CompanyName" "BanDesk"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileDescription" "BanDesk Installer"
VIAddVersionKey /LANG=${LANG_ENGLISH} "FileVersion" "${PRODUCT_VERSION}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "LegalCopyright" "Copyright (C) CrossDesk contributors"
VIAddVersionKey /LANG=${LANG_ENGLISH} "OriginalFilename" "bandesk-win-${TARGET_ARCH}-${PRODUCT_VERSION}.exe"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductName" "${PRODUCT_NAME}"
VIAddVersionKey /LANG=${LANG_ENGLISH} "ProductVersion" "${PRODUCT_VERSION}"
!if "${TARGET_ARCH}" == "x64"
    InstallDir "$PROGRAMFILES64\BanDesk"
!else
    InstallDir "$PROGRAMFILES\BanDesk"
!endif
InstallDirRegKey HKCU "Software\${PRODUCT_NAME}" "InstallDir"
ShowInstDetails show

Section "MainSection"
    ; The updater has already coordinated shutdown. Never kill unrelated
    ; instances by name during an unattended upgrade.
    ${If} $UpdateMode = 1
        Goto installApp
    ${EndIf}
    ; Check if BanDesk is running
    StrCpy $1 "BanDesk.exe"
    
    nsProcess::_FindProcess "$1"
    Pop $R0
    ${If} $R0 = 0  ;
        MessageBox MB_ICONQUESTION|MB_YESNO "$(RUNNING_INSTALL)" IDYES closeApp IDNO cancelInstall
    ${Else}
        Goto installApp
    ${EndIf}

closeApp:
    nsProcess::_KillProcess "$1"
    Pop $R0
    Sleep 500
    Goto installApp

cancelInstall:
    SetDetailsPrint both
    MessageBox MB_ICONEXCLAMATION|MB_OK "$(INSTALL_ABORTED)"
    Abort

installApp:
    ${If} ${RunningX64}
        SetRegView 64
    ${EndIf}
    ReadRegDWORD $UnattendedBeforeInstall HKLM "Software\BanDesk\Unattended" "Enabled"
    SetRegView 32
    Call StopInstalledService

    SetOutPath "$INSTDIR"
    ; The signed release determines file versions, not filesystem timestamps.
    SetOverwrite on

    ; Main application executable path
    File /oname=BanDesk.exe "${APP_BUILD_DIR}\bandesk.exe"
    File "${APP_BUILD_DIR}\bandesk_updater.exe"
    ; Bundle service-side binaries required by the Windows service flow
    File "${APP_BUILD_DIR}\bandesk_service.exe"
    File "${APP_BUILD_DIR}\bandesk_session_helper.exe"
    ; Publish the repair entry before service registration or verification can fail.
    File "/oname=${REPAIR_FILENAME}" "${REPAIR_SCRIPT}"
    SetShellVarContext all
    CreateShortCut "$SMPROGRAMS\${REPAIR_SHORTCUT}" "$INSTDIR\${REPAIR_FILENAME}" "" "$INSTDIR\BanDesk.exe"
    SetShellVarContext current
    File "${APP_BUILD_DIR}\bandesk_privacy_cursor_helper.exe"
    File "${APP_BUILD_DIR}\bandesk_privacy_window.dll"
    ; Require the Slint runtime so an incomplete build cannot be packaged.
    File "${APP_BUILD_DIR}\slint_cpp.dll"
    ; Bundle the remaining runtime DLLs from the release output directory
    File /x bandesk_unlock.dll /x bandesk_privacy_window.dll /x slint_cpp.dll "${APP_BUILD_DIR}\*.dll"
    ; Amyuni usbmmidd_v2 virtual display driver for headless hosts. xmake
    ; copies apps\desktop\resources\windows\usbmmidd_v2 into the release
    ; output directory after building bandesk; its License.txt ships with it.
    File /r "${APP_BUILD_DIR}\usbmmidd_v2"
    File "${APP_BUILD_DIR}\VBCABLE_Driver_Pack46.zip"


    ; LogonUI loads this DLL as SYSTEM. Always use the native, protected
    ; system directory even when the user chooses a custom application folder.
    !if "${TARGET_ARCH}" == "x64"
        SetRegView 64
        ${DisableX64FSRedirection}
    !else
        ${IfNot} ${RunningX64}
    !endif
        SetOutPath "$SYSDIR"
        File "${APP_BUILD_DIR}\bandesk_unlock.dll"
        WriteRegStr HKLM "${UNLOCK_COM}\InprocServer32" "" "$SYSDIR\bandesk_unlock.dll"
        WriteRegStr HKLM "${UNLOCK_COM}\InprocServer32" "ThreadingModel" "Apartment"
        WriteRegStr HKLM "${UNLOCK_PROVIDER}" "" "BanDesk"
        SetOutPath "$INSTDIR"
    !if "${TARGET_ARCH}" == "x64"
        ${EnableX64FSRedirection}
        SetRegView 32
    !else
        ${EndIf}
    !endif

    Call PrepareBundledDrivers
    Call RegisterInstalledService

    ; Import the previous user's startup preference after installing service
    ; binaries. The migration CLI also runs during a silent updater install.
    ClearErrors
    ExecWait '"$INSTDIR\BanDesk.exe" --autostart-migrate' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        DetailPrint "$(AUTOSTART_RETRY_LOG)"
        IfSilent +2
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(AUTOSTART_RETRY)"
    ${EndIf}

    ; Write uninstall information
    WriteUninstaller "$INSTDIR\uninstall.exe"

    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayName" "${PRODUCT_NAME}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "UninstallString" "$INSTDIR\uninstall.exe"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayVersion" "${PRODUCT_VERSION}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "Publisher" "${PRODUCT_PUBLISHER}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "URLInfoAbout" "${PRODUCT_WEB_SITE}"
    WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "DisplayIcon" "$INSTDIR\BanDesk.exe"
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoModify" 1
    WriteRegDWORD HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}" "NoRepair" 1
    WriteRegStr HKCU "Software\${PRODUCT_NAME}" "InstallDir" "$INSTDIR"
    Call VerifyUnattendedUpgrade
SectionEnd

Section -AdditionalIcons
    ; Desktop shortcut
    CreateShortCut "$DESKTOP\${PRODUCT_NAME}.lnk" "$INSTDIR\BanDesk.exe" "" "$INSTDIR\BanDesk.exe"

    ; Start menu shortcut
    CreateShortCut "$SMPROGRAMS\${PRODUCT_NAME}.lnk" "$INSTDIR\BanDesk.exe" "" "$INSTDIR\BanDesk.exe"
SectionEnd

Section "Uninstall"
    ; Check if BanDesk is running
    StrCpy $1 "BanDesk.exe"
    
    nsProcess::_FindProcess "$1"
    Pop $R0
    ${If} $R0 = 0
        MessageBox MB_ICONQUESTION|MB_YESNO "$(RUNNING_UNINSTALL)" IDYES closeApp IDNO cancelUninstall
    ${Else}
        Goto uninstallApp
    ${EndIf}

closeApp:
    nsProcess::_KillProcess "$1"
    Pop $R0
    Sleep 500
    Goto uninstallApp

cancelUninstall:
    SetDetailsPrint both
    MessageBox MB_ICONEXCLAMATION|MB_OK "$(UNINSTALL_ABORTED)"
    Abort

uninstallApp:
    ClearErrors
    ExecWait '"$INSTDIR\BanDesk.exe" --autostart-uninstall' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(AUTOSTART_REMOVE_FAILED)"
    ${EndIf}

    ; LogonUI loads this DLL as SYSTEM. Always use the native, protected
    ; system directory even when the user chooses a custom application folder.
    !if "${TARGET_ARCH}" == "x64"
        SetRegView 64
        ${DisableX64FSRedirection}
    !else
        ${IfNot} ${RunningX64}
    !endif
        DeleteRegKey HKLM "${UNLOCK_PROVIDER}"
        DeleteRegKey HKLM "${UNLOCK_COM}"
        Delete /REBOOTOK "$SYSDIR\bandesk_unlock.dll"
    !if "${TARGET_ARCH}" == "x64"
        ${EnableX64FSRedirection}
        SetRegView 32
    !else
        ${EndIf}
    !endif

    Call un.UnregisterInstalledService
    ${If} $PurgeLocalData == ${BST_CHECKED}
        ClearErrors
        ExecWait '"$INSTDIR\BanDesk.exe" --purge-local-data' $0
        ${If} ${Errors}
        ${OrIf} $0 != 0
            MessageBox MB_ICONSTOP|MB_OK "$(PURGE_FAILED)" /SD IDOK
            SetErrorLevel 1
            Quit
        ${EndIf}
    ${EndIf}
    Call un.RemoveUsbmmiddDriver

    ; Delete main executable and uninstaller
    Delete "$INSTDIR\BanDesk.exe"
    Delete "$INSTDIR\bandesk_updater.exe"
    Delete "$INSTDIR\bandesk_service.exe"
    Delete "$INSTDIR\bandesk_session_helper.exe"
    Delete "$INSTDIR\bandesk_privacy_cursor_helper.exe"
    Delete "$INSTDIR\bandesk_privacy_window.dll"
    Delete "$INSTDIR\uninstall.exe"

    ; Leave the install directory before removing it
    SetOutPath "$TEMP"

    ; Recursively delete installation directory
    RMDir /r "$INSTDIR"

    ; Delete desktop and start menu shortcuts
    Delete "$DESKTOP\${PRODUCT_NAME}.lnk"
    Delete "$SMPROGRAMS\${PRODUCT_NAME}.lnk"
    SetShellVarContext all
    Delete "$SMPROGRAMS\${REPAIR_SHORTCUT}"
    SetShellVarContext current

    ; Delete registry uninstall entry
    DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\${UNINSTALL_REG_KEY}"

    ; Delete remembered install dir
    DeleteRegKey HKCU "Software\${PRODUCT_NAME}"
SectionEnd

; ------ Functions ------
!macro PrepareDriver name argument
    StrCpy $R9 "${name}"
    DetailPrint "$(DRV_PREPARING)"
    ClearErrors
    ExecWait '"$INSTDIR\BanDesk.exe" ${argument}' $0
    ${If} ${Errors}
        StrCpy $0 1603
    ${EndIf}
    ${If} $0 = 3010
        DetailPrint "$(DRV_PENDING)"
        ${If} $DriverSetupResult = 0
            StrCpy $DriverSetupResult 3010
        ${EndIf}
    ${ElseIf} $0 = 3017
        ${If} $DriverSetupResult != 1603
            StrCpy $DriverSetupResult 3017
        ${EndIf}
        DetailPrint "$(DRV_DEFERRED)"
    ${ElseIf} $0 != 0
        StrCpy $DriverSetupResult 1603
        DetailPrint "$(DRV_FAILED_LOG)"
        MessageBox MB_ICONEXCLAMATION|MB_OK "$(DRV_FAILED)" /SD IDOK
    ${Else}
        DetailPrint "$(DRV_DONE)"
    ${EndIf}
!macroend

Function PrepareBundledDrivers
    StrCpy $DriverSetupResult 0
    !insertmacro PrepareDriver "$(DRV_AMYUNI)" "--install-display-driver"
    !insertmacro PrepareDriver "VB-CABLE" "--install-audio-driver"
FunctionEnd

Function .onInstSuccess
    ; Released BanDesk updaters require zero after a successful app upgrade.
    ${If} $UpdateMode = 0
        IfSilent 0 +2
        SetErrorLevel $DriverSetupResult
    ${EndIf}
FunctionEnd

Function un.onInit
    !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Function un.DataPage
    !insertmacro MUI_HEADER_TEXT "$(UN_TITLE)" "$(UN_SUBTITLE)"
    nsDialogs::Create 1018
    Pop $0
    ${If} $0 == error
        Abort
    ${EndIf}
    ${NSD_CreateCheckbox} 0 4u 100% 14u "$(UN_PURGE)"
    Pop $PurgeCheckbox
    ${NSD_CreateLabel} 12u 23u 94% 42u "$(UN_PURGE_DETAIL)"
    Pop $0
    nsDialogs::Show
FunctionEnd

Function un.LeaveDataPage
    ${NSD_GetState} $PurgeCheckbox $PurgeLocalData
FunctionEnd

Function LaunchApp
    ${If} $UpdateMode = 1
        Return
    ${EndIf}
    Exec "$INSTDIR\BanDesk.exe"
FunctionEnd

Function .onInstFailed
    SetErrorLevel $InstallFailureCode
FunctionEnd

Function StopInstalledService
    IfFileExists "$INSTDIR\BanDesk.exe" 0 stop_with_sc
    IfFileExists "$INSTDIR\bandesk_service.exe" 0 stop_with_sc

    DetailPrint "$(SVC_STOPPING_OLD)"
    ClearErrors
    ExecWait '"$INSTDIR\BanDesk.exe" --service-stop' $0
    ${IfNot} ${Errors}
    ${AndIf} $0 = 0
        Return
    ${EndIf}

stop_with_sc:
    DetailPrint "$(SVC_STOPPING_OLD_SC)"
    ClearErrors
    ExecWait '"$SYSDIR\sc.exe" stop ${PRODUCT_SERVICE_NAME}' $0
    ${If} ${Errors}
        StrCpy $0 -1
    ${EndIf}
    ${If} $0 != 0
    ${AndIf} $0 != 1060
    ${AndIf} $0 != 1062
        MessageBox MB_ICONSTOP|MB_OK "$(SVC_STOP_OLD_FAILED)" /SD IDOK
        Abort
    ${EndIf}
    Sleep 1500
FunctionEnd

Function RegisterInstalledService
    IfFileExists "$INSTDIR\BanDesk.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\bandesk_service.exe" 0 missing_service_binary
    IfFileExists "$INSTDIR\bandesk_session_helper.exe" 0 missing_service_binary

    DetailPrint "$(SVC_REGISTERING)"
    ClearErrors
    ExecWait '"$INSTDIR\BanDesk.exe" --service-install' $0
    ${If} ${Errors}
    ${OrIf} $0 != 0
        DetailPrint "$(SVC_REGISTER_FAILED_LOG)"
        ${If} $UnattendedBeforeInstall = 1
            Call FailUnattendedUpgrade
        ${EndIf}
        MessageBox MB_ICONSTOP|MB_OK "$(SVC_REGISTER_FAILED)" /SD IDOK
        Abort
    ${EndIf}

    DetailPrint "$(SVC_REGISTERED)"
    Return

missing_service_binary:
    MessageBox MB_ICONSTOP|MB_OK "$(SVC_FILES_MISSING)" /SD IDOK
    Abort
FunctionEnd

Function FailUnattendedUpgrade
    DetailPrint "$(UPGRADE_FAILED_LOG)"
    MessageBox MB_ICONSTOP|MB_OK "$(UPGRADE_FAILED)" /SD IDOK
    StrCpy $InstallFailureCode 42
    SetErrorLevel 42
    Abort
FunctionEnd

Function VerifyUnattendedUpgrade
    ; Migration can enable a legacy installation. An existing opt-in must also
    ; be verified if the migration unexpectedly lost that preference.
    ${If} ${RunningX64}
        SetRegView 64
    ${EndIf}
    ReadRegDWORD $1 HKLM "Software\BanDesk\Unattended" "Enabled"
    SetRegView 32
    ${If} $1 = 1
    ${OrIf} $UnattendedBeforeInstall = 1
        ClearErrors
        ExecWait '"$INSTDIR\BanDesk.exe" --service-start' $0
        ${IfNot} ${Errors}
        ${AndIf} $0 = 0
            nsExec::ExecToLog '"$INSTDIR\bandesk_service.exe" --verify-upgrade "${SERVICE_BUILD_ID}"'
            Pop $0
            StrCmp $0 "0" verified_upgrade
        ${EndIf}
        Call FailUnattendedUpgrade
    ${EndIf}
verified_upgrade:
FunctionEnd

Function un.UnregisterInstalledService
    ; Also disarm unattended startup when removal must fall back to sc.exe.
    ${If} ${RunningX64}
        SetRegView 64
    ${EndIf}
    DeleteRegKey HKLM "Software\BanDesk\Unattended"
    SetRegView 32
    IfFileExists "$INSTDIR\BanDesk.exe" 0 unregister_with_sc

    DetailPrint "$(SVC_STOPPING)"
    ExecWait '"$INSTDIR\BanDesk.exe" --service-stop' $0
    ${If} $0 = 0
        DetailPrint "$(SVC_REMOVING)"
        ExecWait '"$INSTDIR\BanDesk.exe" --service-uninstall' $0
        ${If} $0 = 0
            Return
        ${EndIf}
    ${EndIf}

unregister_with_sc:
    DetailPrint "$(SVC_REMOVING_SC)"
    ExecWait '"$SYSDIR\sc.exe" stop ${PRODUCT_SERVICE_NAME}' $0
    ${If} $0 != 0
    ${AndIf} $0 != 1060
    ${AndIf} $0 != 1062
        MessageBox MB_ICONSTOP|MB_OK "$(SVC_STOP_FAILED)"
        Abort
    ${EndIf}
    Sleep 1500

    ExecWait '"$SYSDIR\sc.exe" delete ${PRODUCT_SERVICE_NAME}' $0
    ${If} $0 != 0
    ${AndIf} $0 != 1060
        MessageBox MB_ICONSTOP|MB_OK "$(SVC_REMOVE_FAILED)"
        Abort
    ${EndIf}
FunctionEnd

; The installer or first headless session records HKLM\SOFTWARE\BanDesk\
; UsbmmiddDriverInstalled in the 64-bit registry view. Only a driver BanDesk
; installed is removed here; one set up by the user for other software stays.
; The native driver installer resolves usbmmIdd.dll relative to the working
; directory, so run it from the driver folder. Failures are logged, not fatal:
; the driver can still be removed from Device Manager.
Function un.RemoveUsbmmiddDriver
    ${If} ${RunningX64}
        StrCpy $3 "$INSTDIR\usbmmidd_v2\deviceinstaller64.exe"
        SetRegView 64
    ${Else}
        StrCpy $3 "$INSTDIR\usbmmidd_v2\deviceinstaller.exe"
    ${EndIf}
    ClearErrors
    ReadRegDWORD $0 HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled"
    ${If} ${Errors}
        Goto done
    ${EndIf}

    ; 1 = installed by BanDesk, 2 = removal attempted or pending.
    ; A device with the same hardware ID may have been installed since the
    ; last uninstall. A pending marker permits only a read-only query.
    ${If} $0 == 1
        ; Record the attempt first so interruption cannot authorize another removal.
        ClearErrors
        WriteRegDWORD HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled" 2
        ${If} ${Errors}
            DetailPrint "$(USBMMIDD_RECORD_FAILED)"
            Goto done
        ${EndIf}
    ${ElseIf} $0 != 2
        Goto done
    ${EndIf}

    IfFileExists "$3" 0 done
    SetOutPath "$INSTDIR\usbmmidd_v2"
    ${If} $0 == 2
        Goto confirm_absence
    ${EndIf}

    DetailPrint "$(USBMMIDD_REMOVING)"
    ; Unplug every virtual monitor first (the driver allows up to four).
    StrCpy $1 0
unplug_loop:
    nsExec::ExecToLog '"$3" enableidd 0'
    Pop $2
    IntOp $1 $1 + 1
    ${If} $2 = 0
    ${AndIf} $1 < 4
        Goto unplug_loop
    ${EndIf}
    nsExec::ExecToLog '"$3" stop usbmmidd'
    Pop $2
    nsExec::ExecToLog '"$3" remove usbmmidd'
    Pop $2
    ${If} $2 = 1
        DetailPrint "$(USBMMIDD_RESTART)"
        Goto leave_driver_dir
    ${ElseIf} $2 != 0
        DetailPrint "$(USBMMIDD_RETURNED)"
        Goto leave_driver_dir
    ${EndIf}

confirm_absence:
    ; DevCon may return zero even when a per-device removal failed. Check all
    ; devices (including non-present ones) and require the bundled tool's exact
    ; absence message; errors, unknown or truncated output must keep ownership.
    nsExec::ExecToStack '"$3" findall usbmmidd'
    Pop $2
    Pop $4
    ${If} $2 != 0
    ${OrIf} $4 S!= "No matching devices found.$\r$\n"
        DetailPrint "$(USBMMIDD_UNCONFIRMED)"
        DetailPrint "$4"
        Goto leave_driver_dir
    ${EndIf}

    DeleteRegValue HKLM "Software\${PRODUCT_NAME}" "UsbmmiddDriverInstalled"
    DeleteRegKey /ifempty HKLM "Software\${PRODUCT_NAME}"

leave_driver_dir:
    SetOutPath "$TEMP"
done:
    SetRegView 32
FunctionEnd

#include "StandAloneApplication.h"

#include "ApplicationHelpers.h"
#include "dialogs/AboutDialog.h"
#include "dialogs/OptionsDialog.h"
#include "dialogs/SigninProgressDialog.h"

#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlwapi.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")

namespace
{

constexpr LPCWSTR kMainMutexName = L"LightshotStandAloneAppMainMutex";
constexpr LPCWSTR kGoogleAnalyticsTrackingId = L"UA-31173726-1";
constexpr LPCWSTR kGoogleAnalyticsPathPrefix = L"win/Lightshot.exe/";

bool g_optionsOpen = false;
bool g_signinOpen = false;
bool g_aboutOpen = false;

void SetMenuItemText(HMENU menuHandle, UINT itemId, const ATL::CStringW& text)
{
    MENUITEMINFOW menuItemInfo = {};
    menuItemInfo.cbSize = sizeof(menuItemInfo);
    menuItemInfo.fMask = MIIM_STRING;
    menuItemInfo.dwTypeData = const_cast<LPWSTR>(text.GetString());
    SetMenuItemInfoW(menuHandle, itemId, FALSE, &menuItemInfo);
}

void InsertMenuItemAtTop(HMENU menuHandle, UINT itemId, const ATL::CStringW& text)
{
    MENUITEMINFOW menuItemInfo = {};
    menuItemInfo.cbSize = sizeof(menuItemInfo);
    menuItemInfo.wID = itemId;
    if (text == L"-")
    {
        menuItemInfo.fMask = MIIM_ID | MIIM_FTYPE;
        menuItemInfo.fType = MFT_SEPARATOR;
    }
    else
    {
        menuItemInfo.fMask = MIIM_ID | MIIM_STRING;
        menuItemInfo.dwTypeData = const_cast<LPWSTR>(text.GetString());
    }
    InsertMenuItemW(menuHandle, 0, TRUE, &menuItemInfo);
}

}

CStandAloneApplication::CStandAloneApplication()
    : CTrayIcon(lightshot::kTrayWindowTitle),
      m_trayIconHandle(nullptr),
      m_rootMenuHandle(nullptr),
      m_popupMenuHandle(nullptr),
      m_mutexHandle(nullptr),
      m_lightshotLibraryModule(nullptr),
      m_initializeLightshotFunction(nullptr),
      m_deinitializeLightshotFunction(nullptr),
      m_makeScreenshotFunction(nullptr),
      m_makeScreenshotByCommandFunction(nullptr),
      m_setTranslationsFunction(nullptr),
      m_balloonClickable(false),
      m_balloonOpenOptions(false),
      m_mainHotkeyRegistered(false),
      m_cryptography(lightshot::CAesCryptography::DeriveMachineKey().GetString()),
      m_signedIn(false),
      m_getUserAttempts(0),
      m_analytics(kGoogleAnalyticsTrackingId, kGoogleAnalyticsPathPrefix)
{
    m_mutexHandle = CreateMutexW(nullptr, TRUE, kMainMutexName);
    if (m_mutexHandle == nullptr || WaitForSingleObject(m_mutexHandle, 0) != WAIT_OBJECT_0)
    {
        PostQuitMessage(0);
        return;
    }

    MigrateMachineSettingsToCurrentUser();

    if (!LoadLightshotLibrary())
    {
        PostQuitMessage(0);
        return;
    }

    auto& localizer = CApplicationLocalizer::Instance();
    localizer.Reload();

    m_initializeLightshotFunction();
    m_setTranslationsFunction(localizer.GetLocaleData());

    HINSTANCE instanceHandle = GetModuleHandleW(nullptr);
    m_rootMenuHandle = LoadMenuW(instanceHandle, MAKEINTRESOURCEW(IDR_TRAY_MENU));
    m_popupMenuHandle = GetSubMenu(m_rootMenuHandle, 0);

    LocalizeTrayMenu();
    UpdateAccountMenuItems();

    m_trayIconHandle = LoadIconW(instanceHandle, MAKEINTRESOURCEW(IDI_LIGHTSHOT));
    AddIcon(m_trayIconHandle, L"Lightshot");

    RegisterAllHotkeys();
    SetTooltip(BuildTrayTooltip());
    ShowFirstRunBalloonIfNeeded();

    ++m_getUserAttempts;
    if (m_signedIn)
    {
        m_getUserRequest.SetNotifyWindow(m_hWnd);
        m_getUserRequest.Execute();
    }
}

CStandAloneApplication::~CStandAloneApplication()
{
    if (m_deinitializeLightshotFunction != nullptr)
    {
        m_deinitializeLightshotFunction();
    }

    RemoveIcon();

    if (m_mutexHandle != nullptr)
    {
        ReleaseMutex(m_mutexHandle);
        CloseHandle(m_mutexHandle);
        m_mutexHandle = nullptr;
    }

    if (m_lightshotLibraryModule != nullptr)
    {
        FreeLibrary(m_lightshotLibraryModule);
        m_lightshotLibraryModule = nullptr;
    }

    if (m_rootMenuHandle != nullptr)
    {
        DestroyMenu(m_rootMenuHandle);
        m_rootMenuHandle = nullptr;
        m_popupMenuHandle = nullptr;
    }

    if (m_trayIconHandle != nullptr)
    {
        DestroyIcon(m_trayIconHandle);
        m_trayIconHandle = nullptr;
    }
}

bool CStandAloneApplication::LoadLightshotLibrary()
{
    ATL::CStringW dir = lightshot::GetModuleDirectory(nullptr);
    if (dir.IsEmpty())
    {
        return false;
    }

    ATL::CStringW dllPath = dir + L"\\Lightshot.dll";
    if (!PathFileExistsW(dllPath))
    {
        return false;
    }

    m_lightshotLibraryModule = LoadLibraryW(dllPath);
    if (m_lightshotLibraryModule == nullptr)
    {
        return false;
    }

    m_makeScreenshotFunction = reinterpret_cast<MakeScreenshotFunction>(GetProcAddress(m_lightshotLibraryModule, "MakeScreenshot"));
    m_makeScreenshotByCommandFunction = reinterpret_cast<MakeScreenshotByCommandFunction>(GetProcAddress(m_lightshotLibraryModule, "MakeScreenshotByCommand"));
    m_setTranslationsFunction = reinterpret_cast<SetTranslationsFunction>(GetProcAddress(m_lightshotLibraryModule, "SetTranslations"));
    m_initializeLightshotFunction = reinterpret_cast<InitializeLightshotFunction>(GetProcAddress(m_lightshotLibraryModule, "InitLightshot"));
    m_deinitializeLightshotFunction = reinterpret_cast<DeinitializeLightshotFunction>(GetProcAddress(m_lightshotLibraryModule, "DeinitLightshot"));

    return m_makeScreenshotFunction != nullptr &&
           m_makeScreenshotByCommandFunction != nullptr &&
           m_setTranslationsFunction != nullptr &&
           m_initializeLightshotFunction != nullptr &&
           m_deinitializeLightshotFunction != nullptr;
}

void CStandAloneApplication::RegisterAllHotkeys()
{
    BOOL mainRegistered = TRUE;
    if (lightshot::RegistryReadDword(L"Hotkey_main_enabled", 1) != 0)
    {
        UINT mod = lightshot::RegistryReadDword(L"Hotkey_main_mod", 0);
        UINT virtualKey = lightshot::RegistryReadDword(L"Hotkey_main_vk", 0);
        if (mod == 0 && virtualKey == 0)
        {
            virtualKey = VK_SNAPSHOT;
        }
        mainRegistered = RegisterHotKey(m_hWnd, kHotkeyMainId, mod, virtualKey);
    }

    BOOL okSaveFull = TRUE;
    if (lightshot::RegistryReadDword(L"Hotkey_savefull_enabled", 1) != 0)
    {
        UINT mod = lightshot::RegistryReadDword(L"Hotkey_savefull_mod", 0);
        UINT virtualKey = lightshot::RegistryReadDword(L"Hotkey_savefull_vk", 0);
        if (mod == 0 && virtualKey == 0)
        {
            mod = MOD_SHIFT;
            virtualKey = VK_SNAPSHOT;
        }
        okSaveFull = RegisterHotKey(m_hWnd, kHotkeySaveFullId, mod, virtualKey);
    }

    BOOL okUploadFull = TRUE;
    if (lightshot::RegistryReadDword(L"Hotkey_uploadfull_enabled", 0) == 1)
    {
        UINT mod = lightshot::RegistryReadDword(L"Hotkey_uploadfull_mod", 0);
        UINT virtualKey = lightshot::RegistryReadDword(L"Hotkey_uploadfull_vk", 0);
        if (mod == 0 && virtualKey == 0)
        {
            mod = MOD_CONTROL;
            virtualKey = VK_SNAPSHOT;
        }
        okUploadFull = RegisterHotKey(m_hWnd, kHotkeyUploadFullId, mod, virtualKey);
    }

    if (!mainRegistered || !okSaveFull || !okUploadFull)
    {
        m_balloonOpenOptions = true;
        m_balloonClickable = true;

        auto& localizer = CApplicationLocalizer::Instance();
        ATL::CStringW msg = localizer.Translate(
            L"[[screenshot_app.hotkey.failtoregister1]]",
            L"Failed to register the hotkey:") + L"\n";

        if (!mainRegistered)
        {
            msg += L"* " + localizer.Translate(L"[[screenshot_app.options.hotkeygeneral]]", L"General hotkey") + L"\n";
        }
        if (!okSaveFull)
        {
            msg += L"* " + localizer.Translate(L"[[screenshot_app.options.hotkeysavefullscreen]]", L"Instant save fullscreen") + L"\n";
        }
        if (!okUploadFull)
        {
            msg += L"* " + localizer.Translate(L"[[screenshot_app.options.hotkeyuploadfullscreen]]", L"Instant upload fullscreen") + L"\n";
        }

        msg += localizer.Translate(
            L"[[screenshot_app.hotkey.failtoregister2]]",
            L"Likely another application already uses it. Click on this message to open options dialog.");

        ShowBalloon(L"Lightshot", msg);
    }

    m_mainHotkeyRegistered = (mainRegistered == TRUE);
}

void CStandAloneApplication::LocalizeTrayMenu()
{
    auto& localizer = CApplicationLocalizer::Instance();
    SetMenuItemText(m_popupMenuHandle, IDM_TRAY_TAKE_SCREENSHOT, localizer.Translate(L"[[screenshot_app.take_screenshot]]", L"Take screenshot"));
    SetMenuItemText(m_popupMenuHandle, IDM_TRAY_OPTIONS, localizer.Translate(L"[[screenshot_app.options]]", L"Options") + L"...");
    SetMenuItemText(m_popupMenuHandle, IDM_TRAY_ABOUT, localizer.Translate(L"[[screenshot_app.about]]", L"About") + L"...");
    SetMenuItemText(m_popupMenuHandle, IDM_TRAY_HELP, localizer.Translate(L"[[screenshot_app.help]]", L"Help"));
    SetMenuItemText(m_popupMenuHandle, IDM_TRAY_EXIT, localizer.Translate(L"[[screenshot_app.exit]]", L"Exit"));
}

void CStandAloneApplication::UpdateAccountMenuItems()
{
    RemoveMenu(m_popupMenuHandle, IDM_TRAY_ACCOUNT_SEPARATOR, MF_BYCOMMAND);
    RemoveMenu(m_popupMenuHandle, IDM_TRAY_SIGN_IN, MF_BYCOMMAND);
    RemoveMenu(m_popupMenuHandle, IDM_TRAY_SIGN_OUT, MF_BYCOMMAND);
    RemoveMenu(m_popupMenuHandle, IDM_TRAY_GALLERY, MF_BYCOMMAND);

    auto& localizer = CApplicationLocalizer::Instance();
    ATL::CStringW username = lightshot::RegistryReadString(L"username", L"");
    if (username.IsEmpty())
    {
        InsertMenuItemAtTop(m_popupMenuHandle, IDM_TRAY_ACCOUNT_SEPARATOR, L"-");
        InsertMenuItemAtTop(m_popupMenuHandle, IDM_TRAY_SIGN_IN, localizer.Translate(L"[[screenshot_app.menu.sign_in]]", L"Sign In..."));
        m_signedIn = false;
    }
    else
    {
        InsertMenuItemAtTop(m_popupMenuHandle, IDM_TRAY_ACCOUNT_SEPARATOR, L"-");
        InsertMenuItemAtTop(m_popupMenuHandle, IDM_TRAY_SIGN_OUT, localizer.Translate(L"[[screenshot_app.menu.sign_out]]", L"Sign Out"));

        ATL::CStringW gallery = localizer.Translate(L"[[screenshot_app.menu.gallery]]", L"My gallery (%username%)");
        gallery.Replace(L"%username%", username);
        InsertMenuItemAtTop(m_popupMenuHandle, IDM_TRAY_GALLERY, gallery);
        m_signedIn = true;
    }
}

void CStandAloneApplication::ShowFirstRunBalloonIfNeeded()
{
    if (lightshot::RegistryReadDword(L"appFirstRun", 1) == 1)
    {
        ShowBalloon(L"Lightshot", BuildTrayTooltip());
    }
    lightshot::RegistryWriteDword(L"appFirstRun", 0);
}

ATL::CStringW CStandAloneApplication::BuildTrayTooltip() const
{
    if (!m_mainHotkeyRegistered)
    {
        return L"Lightshot";
    }

    UINT mod = lightshot::RegistryReadDword(L"Hotkey_main_mod", 0);
    UINT virtualKey = lightshot::RegistryReadDword(L"Hotkey_main_vk", 0);
    if (mod == 0 && virtualKey == 0)
    {
        virtualKey = VK_SNAPSHOT;
    }

    ATL::CStringW hotkeyName = FormatHotkeyString(mod, virtualKey);
    ATL::CStringW tooltipText = CApplicationLocalizer::Instance().Translate(
        L"[[screenshot_app.tray_tooltip]]",
        L"Press the \"%hotkey_main%\" on your keyboard to take a screenshot");
    tooltipText.Replace(L"%hotkey_main%", hotkeyName);
    return tooltipText;
}

void CStandAloneApplication::OpenOptionsDialog(UINT startPage)
{
    if (g_optionsOpen)
    {
        return;
    }
    g_optionsOpen = true;

    ATL::CStringW prevLocale = CApplicationLocalizer::GetCurrentLocaleCode();
    ATL::CStringW title = CApplicationLocalizer::Instance().Translate(L"[[screenshot_app.options]]", L"Options");

    COptionsDialog dialog(title.GetString(), startPage);

    UnregisterHotKey(m_hWnd, kHotkeyMainId);
    UnregisterHotKey(m_hWnd, kHotkeySaveFullId);
    UnregisterHotKey(m_hWnd, kHotkeyUploadFullId);
    m_mainHotkeyRegistered = false;

    if (dialog.DoModal(GetActiveWindow()) == IDOK)
    {
        ATL::CStringW newLocale = CApplicationLocalizer::GetCurrentLocaleCode();
        if (prevLocale != newLocale)
        {
            if (m_setTranslationsFunction != nullptr)
            {
                m_setTranslationsFunction(CApplicationLocalizer::Instance().GetLocaleData());
            }
            LocalizeTrayMenu();
            UpdateAccountMenuItems();
        }
    }

    RegisterAllHotkeys();
    SetTooltip(BuildTrayTooltip());
    g_optionsOpen = false;
}

int CStandAloneApplication::PerformSignInFlow()
{
    if (g_signinOpen)
    {
        return 0;
    }
    g_signinOpen = true;

    m_analytics.Track(L"Signin/try");

    ATL::CStringW loginToken = GenerateRandomLoginToken();
    ATL::CStringW url = L"https://prntscr.com/app/attach_app.php?id=" + loginToken;
    ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);

    CSigninProgressDialog dialog(loginToken);
    int result = static_cast<int>(dialog.DoModal(m_hWnd));

    g_signinOpen = false;
    return result;
}

int CStandAloneApplication::ClampPopupX(int x, int y)
{
    POINT point = {x, y};
    HMONITOR monitorHandle = MonitorFromPoint(point, MONITOR_DEFAULTTONULL);
    if (monitorHandle == nullptr)
    {
        monitorHandle = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
        if (monitorHandle != nullptr)
        {
            MONITORINFO monitorInfo = {sizeof(monitorInfo)};
            GetMonitorInfoW(monitorHandle, &monitorInfo);
        }
    }
    return x;
}

LRESULT CStandAloneApplication::OnHotKey(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    if (wParam == kHotkeyMainId || wParam == kHotkeySaveFullId || wParam == kHotkeyUploadFullId)
    {
        if (m_makeScreenshotByCommandFunction != nullptr)
        {
            m_makeScreenshotByCommandFunction(static_cast<int>(wParam));
        }
    }
    return 0;
}

LRESULT CStandAloneApplication::OnSessionEnd(UINT , WPARAM , LPARAM , BOOL& )
{
    PostQuitMessage(0);
    return TRUE;
}

LRESULT CStandAloneApplication::OnPowerBroadcast(UINT , WPARAM , LPARAM , BOOL& )
{
    return TRUE;
}

LRESULT CStandAloneApplication::OnCopyData(UINT , WPARAM , LPARAM lParam, BOOL& )
{
    const COPYDATASTRUCT* copyData = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
    if (copyData == nullptr)
    {
        return 0;
    }

    switch (copyData->dwData)
    {
    case lightshot::TRAY_COMMAND_SHOW_BALLOON:
        if (copyData->lpData != nullptr && copyData->cbData >= sizeof(lightshot::TrayBalloonPayload))
        {
            const auto* payload = reinterpret_cast<const lightshot::TrayBalloonPayload*>(copyData->lpData);
            m_balloonClickable = false;
            m_balloonOpenOptions = false;
            m_balloonFolder.Empty();
            m_balloonUrl.Empty();

            if (payload->flags & 1)
            {
                m_balloonFolder = payload->folderPath;
                m_balloonClickable = true;
            }
            if (payload->flags & 2)
            {
                m_balloonUrl = payload->url;
                m_balloonClickable = true;
            }

            ShowBalloon(payload->title, payload->text);
        }
        break;

    case lightshot::TRAY_COMMAND_INVALID_TOKEN:
        m_getUserRequest.SetNotifyWindow(m_hWnd);
        m_getUserRequest.Execute();
        break;

    case 3:
        if (m_makeScreenshotFunction != nullptr)
        {
            m_makeScreenshotFunction();
        }
        break;

    case lightshot::TRAY_COMMAND_OPEN_PROXY_OPTIONS:
        OpenOptionsDialog(3);
        break;

    default:
        break;
    }
    return 0;
}

LRESULT CStandAloneApplication::OnTimer(UINT , WPARAM , LPARAM , BOOL& )
{
    KillTimer(kGetUserRetryTimerId);
    ++m_getUserAttempts;
    if (m_signedIn)
    {
        m_getUserRequest.SetNotifyWindow(m_hWnd);
        m_getUserRequest.Execute();
    }
    return 0;
}

LRESULT CStandAloneApplication::OnTrayIcon(UINT , WPARAM , LPARAM lParam, BOOL& handled)
{
    WORD ev = LOWORD(lParam);
    if (ev == WM_RBUTTONDOWN)
    {
        return OnTrayRightClick();
    }
    if (ev == WM_LBUTTONDOWN)
    {
        if (m_makeScreenshotFunction != nullptr)
        {
            m_makeScreenshotFunction();
        }
        return 1;
    }
    if (ev == NIN_BALLOONUSERCLICK)
    {
        return OnTrayBalloonClick();
    }
    handled = FALSE;
    return 0;
}

LRESULT CStandAloneApplication::OnTrayRightClick()
{
    POINT point = {};
    GetCursorPos(&point);
    SetForegroundWindow(m_hWnd);
    int x = ClampPopupX(point.x, point.y);
    TrackPopupMenu(m_popupMenuHandle, TPM_RIGHTALIGN, x, point.y, 0, m_hWnd, nullptr);
    ::PostMessageW(m_hWnd, WM_NULL, 0, 0);
    return 1;
}

LRESULT CStandAloneApplication::OnTrayBalloonClick()
{
    if (m_balloonClickable)
    {
        if (!m_balloonFolder.IsEmpty())
        {
            ATL::CStringW arguments = L"/select," + m_balloonFolder;
            ShellExecuteW(nullptr, L"open", L"explorer", arguments, nullptr, SW_SHOWNORMAL);
            m_balloonFolder.Empty();
        }
        if (!m_balloonUrl.IsEmpty())
        {
            ShellExecuteW(nullptr, L"open", m_balloonUrl, nullptr, nullptr, SW_SHOWNORMAL);
            m_balloonUrl.Empty();
        }
        if (m_balloonOpenOptions)
        {
            OpenOptionsDialog(0);
            m_balloonOpenOptions = false;
        }
        m_balloonClickable = false;
    }
    return 0;
}

LRESULT CStandAloneApplication::OnMenuTakeScreenshot(WORD , WORD , HWND , BOOL& )
{
    if (m_makeScreenshotFunction != nullptr)
    {
        m_makeScreenshotFunction();
    }
    return 1;
}

LRESULT CStandAloneApplication::OnMenuAbout(WORD , WORD , HWND , BOOL& )
{
    if (!g_aboutOpen)
    {
        g_aboutOpen = true;
        CAboutDialog dialog;
        dialog.DoModal(m_hWnd);
        g_aboutOpen = false;
    }
    return 1;
}

LRESULT CStandAloneApplication::OnMenuExit(WORD , WORD , HWND , BOOL& )
{
    PostQuitMessage(0);
    return 1;
}

LRESULT CStandAloneApplication::OnMenuSignIn(WORD , WORD , HWND , BOOL& )
{
    int result = PerformSignInFlow();
    ATL::CStringW username = lightshot::RegistryReadString(L"username", L"");
    auto& localizer = CApplicationLocalizer::Instance();

    if (result == IDOK && !username.IsEmpty())
    {
        m_analytics.Track(L"Signin/success");
        ATL::CStringW text = localizer.Translate(L"[[screenshot_app.signed_in_as]]", L"Signed in as:") + L" " + username;
        ShowBalloon(L"Lightshot", text);
    }
    else if (result == CSigninProgressDialog::kResultGetUserFailed || result == CSigninProgressDialog::kResultTimeout)
    {
        m_analytics.Track(L"Signin/fail");
        ATL::CStringW caption = localizer.Translate(L"[[screenshot_app.signin_error_caption]]", L"Lightshot sign in error");
        ATL::CStringW text = localizer.Translate(L"[[screenshot_app.signin_error_text]]", L"Lightshot: Error occured while sign in. Please retry.");
        ::MessageBoxW(m_hWnd, text, caption, MB_OK);
    }

    UpdateAccountMenuItems();
    return 1;
}

LRESULT CStandAloneApplication::OnMenuSignOut(WORD , WORD , HWND , BOOL& )
{
    m_analytics.Track(L"Signout/try");
    m_detachRequest.SetNotifyWindow(m_hWnd);
    m_detachRequest.Execute();

    lightshot::RegistryDeleteValue(L"username");
    lightshot::RegistryDeleteValue(L"userid");
    lightshot::RegistryDeleteValue(L"token");

    UpdateAccountMenuItems();
    return 1;
}

LRESULT CStandAloneApplication::OnMenuGallery(WORD , WORD , HWND , BOOL& )
{
    ATL::CStringW userId = lightshot::RegistryReadString(L"userid", L"");
    ATL::CStringW url = L"https://prntscr.com/gallery.html#id=" + userId;
    ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
    return 1;
}

LRESULT CStandAloneApplication::OnMenuOptions(WORD , WORD , HWND , BOOL& )
{
    OpenOptionsDialog(0);
    return 1;
}

LRESULT CStandAloneApplication::OnMenuHelp(WORD , WORD , HWND , BOOL& )
{
    ShellExecuteW(nullptr, L"open", L"https://app.prntscr.com/help.html", nullptr, nullptr, SW_SHOWNORMAL);
    return 1;
}

void CStandAloneApplication::OnDetachDone(bool success)
{
    m_analytics.Track(success ? L"Signout/success" : L"Signout/fail");
}

void CStandAloneApplication::OnGetUserDone(bool success, bool networkError)
{
    if (m_signedIn && !success)
    {
        if (networkError)
        {
            if (m_getUserAttempts < 2)
            {
                SetTimer(kGetUserRetryTimerId, kGetUserRetryIntervalMilliseconds, nullptr);
            }
            else
            {
                m_getUserAttempts = 0;
            }
            return;
        }
        UpdateAccountMenuItems();
    }
}

WTL::CAppModule _Module;

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE , LPWSTR , int )
{
    CoInitialize(nullptr);
    _Module.Init(nullptr, hInstance);

    INITCOMMONCONTROLSEX commonControlsInfo = {sizeof(commonControlsInfo), ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&commonControlsInfo);

    CStandAloneApplication* app = new CStandAloneApplication();

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) != 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    delete app;
    _Module.Term();
    CoUninitialize();
    return 0;
}

#pragma once

#include <atlstr.h>
#include <windows.h>

#include "CommonUtilities.h"
#include "GoogleAnalytics.h"
#include "TrayIcon.h"
#include "api/ApiRequests.h"
#include "resource.h"

class CStandAloneApplication
    : public CTrayIcon
    , public CRequestDetachReceiver
    , public CRequestGetUserReceiver
{
public:
    static constexpr UINT_PTR kGetUserRetryTimerId = 0x4719;
    static constexpr UINT kGetUserRetryIntervalMilliseconds = 60000;
    static constexpr int kHotkeyMainId = 0;
    static constexpr int kHotkeySaveFullId = 1;
    static constexpr int kHotkeyUploadFullId = 2;

    CStandAloneApplication();
    virtual ~CStandAloneApplication();

    BEGIN_MSG_MAP(CStandAloneApplication)
        MESSAGE_HANDLER(WM_HOTKEY, OnHotKey)
        MESSAGE_HANDLER(WM_QUERYENDSESSION, OnSessionEnd)
        MESSAGE_HANDLER(WM_ENDSESSION, OnSessionEnd)
        MESSAGE_HANDLER(WM_POWERBROADCAST, OnPowerBroadcast)
        MESSAGE_HANDLER(WM_COPYDATA, OnCopyData)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        MESSAGE_HANDLER(WM_TRAYICON, OnTrayIcon)
        COMMAND_ID_HANDLER(IDM_TRAY_TAKE_SCREENSHOT, OnMenuTakeScreenshot)
        COMMAND_ID_HANDLER(IDM_TRAY_ABOUT, OnMenuAbout)
        COMMAND_ID_HANDLER(IDM_TRAY_EXIT, OnMenuExit)
        COMMAND_ID_HANDLER(IDM_TRAY_SIGN_IN, OnMenuSignIn)
        COMMAND_ID_HANDLER(IDM_TRAY_SIGN_OUT, OnMenuSignOut)
        COMMAND_ID_HANDLER(IDM_TRAY_GALLERY, OnMenuGallery)
        COMMAND_ID_HANDLER(IDM_TRAY_OPTIONS, OnMenuOptions)
        COMMAND_ID_HANDLER(IDM_TRAY_HELP, OnMenuHelp)
        {
            if (ProcessGetUserMessage(uMsg, wParam, lParam, lResult))
                return TRUE;
            if (ProcessDetachMessage(uMsg, wParam, lParam, lResult))
                return TRUE;
        }
        CHAIN_MSG_MAP(CTrayIcon)
    END_MSG_MAP()

protected:
    virtual void OnDetachDone(bool success) override;
    virtual void OnGetUserDone(bool success, bool networkError) override;

private:
    typedef HRESULT(__stdcall* InitializeLightshotFunction)();
    typedef HRESULT(__stdcall* DeinitializeLightshotFunction)();
    typedef HRESULT(__stdcall* MakeScreenshotFunction)();
    typedef HRESULT(__stdcall* MakeScreenshotByCommandFunction)(int command);
    typedef HRESULT(__stdcall* SetTranslationsFunction)(LPCWSTR translations);

    bool LoadLightshotLibrary();
    void RegisterAllHotkeys();
    void LocalizeTrayMenu();
    void UpdateAccountMenuItems();
    void ShowFirstRunBalloonIfNeeded();
    ATL::CStringW BuildTrayTooltip() const;
    void OpenOptionsDialog(UINT startPage = 0);
    int PerformSignInFlow();
    static int ClampPopupX(int x, int y);

    LRESULT OnHotKey(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSessionEnd(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnPowerBroadcast(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCopyData(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnTimer(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnTrayIcon(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnTrayRightClick();
    LRESULT OnTrayBalloonClick();

    LRESULT OnMenuTakeScreenshot(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnMenuAbout(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnMenuExit(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnMenuSignIn(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnMenuSignOut(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnMenuGallery(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnMenuOptions(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnMenuHelp(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);

    HICON m_trayIconHandle;
    HMENU m_rootMenuHandle;
    HMENU m_popupMenuHandle;
    HANDLE m_mutexHandle;
    HMODULE m_lightshotLibraryModule;
    InitializeLightshotFunction m_initializeLightshotFunction;
    DeinitializeLightshotFunction m_deinitializeLightshotFunction;
    MakeScreenshotFunction m_makeScreenshotFunction;
    MakeScreenshotByCommandFunction m_makeScreenshotByCommandFunction;
    SetTranslationsFunction m_setTranslationsFunction;

    ATL::CStringW m_balloonFolder;
    ATL::CStringW m_balloonUrl;
    bool m_balloonClickable;
    bool m_balloonOpenOptions;
    bool m_mainHotkeyRegistered;

    lightshot::CAesCryptography m_cryptography;
    CRequestDetach m_detachRequest;
    CRequestGetUser m_getUserRequest;
    bool m_signedIn;
    int m_getUserAttempts;
    CGoogleAnalyticsAsync m_analytics;
};

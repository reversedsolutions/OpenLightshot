#pragma once

#include <atlbase.h>
#include <atlcoll.h>
#include <atlstr.h>
#include <atlwin.h>
#include <atlapp.h>
#include <atlctrls.h>
#include <atldlgs.h>

#include "ApplicationHelpers.h"
#include "resource.h"

class CCustomHotkeyControl
    : public ATL::CWindowImpl<CCustomHotkeyControl, WTL::CEdit>
{
public:
    CCustomHotkeyControl() : m_modifiers(0), m_virtualKey(0) {}

    UINT GetModifiers() const { return m_modifiers; }
    UINT GetVirtualKey() const { return m_virtualKey; }
    void SetHotkey(UINT modifiers, UINT virtualKey);

    BEGIN_MSG_MAP(CCustomHotkeyControl)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_KEYUP, OnKeyUp)
        MESSAGE_HANDLER(WM_SYSKEYDOWN, OnSystemKeyDown)
        MESSAGE_HANDLER(WM_SYSKEYUP, OnSystemKeyUp)
        MESSAGE_HANDLER(WM_CHAR, OnEatChar)
        MESSAGE_HANDLER(WM_SYSCHAR, OnEatChar)
        MESSAGE_HANDLER(WM_GETDLGCODE, OnGetDialogCode)
        DEFAULT_REFLECTION_HANDLER()
    END_MSG_MAP()

private:
    LRESULT OnKeyDown(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnKeyUp(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSystemKeyDown(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSystemKeyUp(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnEatChar(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnGetDialogCode(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    void UpdateModifiersFromAsyncState();
    void HandleKeyEvent(UINT virtualKey, bool isKeyUp);

    UINT m_modifiers;
    UINT m_virtualKey;
};

class CGeneralPage : public WTL::CPropertyPageImpl<CGeneralPage>
{
public:
    enum { IDD = IDD_OPTIONS_GENERAL };

    CGeneralPage();

    BEGIN_MSG_MAP(CGeneralPage)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        COMMAND_HANDLER(IDC_OPTIONS_AUTO_COPY, BN_CLICKED, OnAutoCopyClicked)
        CHAIN_MSG_MAP(WTL::CPropertyPageImpl<CGeneralPage>)
    END_MSG_MAP()

    int OnApply();

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnAutoCopyClicked(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    void PopulateLanguages();

    ATL::CStringW m_pageTitle;
    HWND m_checkboxAutoCopyHandle = nullptr;
    HWND m_checkboxAutoCloseHandle = nullptr;
    HWND m_checkboxShowBubblesHandle = nullptr;
    HWND m_checkboxKeepSelectionHandle = nullptr;
    HWND m_checkboxCaptureCursorHandle = nullptr;
    HWND m_labelLanguageHandle = nullptr;
    HWND m_comboboxLanguageHandle = nullptr;
    ATL::CAtlArray<LanguageEntry> m_languages;
};

class CHotkeysPage : public WTL::CPropertyPageImpl<CHotkeysPage>
{
public:
    enum { IDD = IDD_OPTIONS_HOTKEYS };

    CHotkeysPage();

    BEGIN_MSG_MAP(CHotkeysPage)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        COMMAND_ID_HANDLER(IDC_OPTIONS_HOTKEY_MAIN_CHECKBOX, OnCheckMain)
        COMMAND_ID_HANDLER(IDC_OPTIONS_HOTKEY_SAVE_FULLSCREEN_CHECKBOX, OnCheckSaveFull)
        COMMAND_ID_HANDLER(IDC_OPTIONS_HOTKEY_UPLOAD_FULLSCREEN_CHECKBOX, OnCheckUploadFull)
        CHAIN_MSG_MAP(WTL::CPropertyPageImpl<CHotkeysPage>)
    END_MSG_MAP()

    int OnApply();

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCheckMain(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnCheckSaveFull(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnCheckUploadFull(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);

    ATL::CStringW m_pageTitle;
    HWND m_checkboxMainHandle = nullptr;
    HWND m_checkboxSaveFullscreenHandle = nullptr;
    HWND m_checkboxUploadFullscreenHandle = nullptr;
    CCustomHotkeyControl m_editMain;
    CCustomHotkeyControl m_editSaveFullscreen;
    CCustomHotkeyControl m_editUploadFullscreen;
};

class CFormatsPage : public WTL::CPropertyPageImpl<CFormatsPage>
{
public:
    enum { IDD = IDD_OPTIONS_FORMATS };

    CFormatsPage();

    BEGIN_MSG_MAP(CFormatsPage)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_HSCROLL, OnHorizontalScroll)
        CHAIN_MSG_MAP(WTL::CPropertyPageImpl<CFormatsPage>)
    END_MSG_MAP()

    int OnApply();

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnHorizontalScroll(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    void PopulateFormats(DWORD selectedFormat);
    void UpdateQualityEdit(int quality);

    ATL::CStringW m_pageTitle;
    HWND m_labelFormatHandle = nullptr;
    HWND m_labelJpegQualityHandle = nullptr;
    HWND m_comboboxFormatHandle = nullptr;
    HWND m_sliderQualityHandle = nullptr;
    HWND m_editQualityHandle = nullptr;
};

class CProxyPage : public WTL::CPropertyPageImpl<CProxyPage>
{
public:
    enum { IDD = IDD_OPTIONS_PROXY };

    CProxyPage();

    BEGIN_MSG_MAP(CProxyPage)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        COMMAND_ID_HANDLER(IDC_OPTIONS_NO_PROXY, OnProxyModeChanged)
        COMMAND_ID_HANDLER(IDC_OPTIONS_SYSTEM_PROXY, OnProxyModeChanged)
        COMMAND_ID_HANDLER(IDC_OPTIONS_MANUAL_PROXY, OnProxyModeChanged)
        COMMAND_ID_HANDLER(IDC_OPTIONS_SYSTEM_PROXY_CONFIGURE, OnConfigureSystemProxy)
        CHAIN_MSG_MAP(WTL::CPropertyPageImpl<CProxyPage>)
    END_MSG_MAP()

    int OnApply();

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnProxyModeChanged(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnConfigureSystemProxy(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);

    void RefreshSystemProxyDisplay();
    void UpdateControlStates();
    static bool SplitHostPort(const ATL::CStringW& proxyString, ATL::CStringW& outHost, ATL::CStringW& outPort);

    ATL::CStringW m_pageTitle;
    HWND m_radioNoProxyHandle = nullptr;
    HWND m_radioSystemProxyHandle = nullptr;
    HWND m_radioManualProxyHandle = nullptr;
    HWND m_buttonConfigureHandle = nullptr;
    HWND m_labelHostHandle = nullptr;
    HWND m_labelPortHandle = nullptr;
    HWND m_labelSystemProxyHandle = nullptr;
    HWND m_editHostHandle = nullptr;
    HWND m_editPortHandle = nullptr;
    HWND m_editSystemProxyHandle = nullptr;
};

class COptionsDialog : public WTL::CPropertySheetImpl<COptionsDialog>
{
public:
    COptionsDialog(ATL::_U_STRINGorID title, UINT startPage = 0, HWND parentWindowHandle = nullptr);

    BEGIN_MSG_MAP(COptionsDialog)
        MESSAGE_HANDLER(WM_SHOWWINDOW, OnShowWindow)
        CHAIN_MSG_MAP(WTL::CPropertySheetImpl<COptionsDialog>)
    END_MSG_MAP()

private:
    LRESULT OnShowWindow(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    CProxyPage m_pageProxy;
    CGeneralPage m_pageGeneral;
    CFormatsPage m_pageFormats;
    CHotkeysPage m_pageHotkeys;
    bool m_centered;
};

#include "dialogs/OptionsDialog.h"

#include "CommonUtilities.h"

#include <commctrl.h>
#include <shellapi.h>

void CCustomHotkeyControl::SetHotkey(UINT modifiers, UINT virtualKey)
{
    m_modifiers = modifiers;
    m_virtualKey = virtualKey;
    if (IsWindow())
    {
        SetWindowText(FormatHotkeyString(m_modifiers, m_virtualKey));
    }
}

void CCustomHotkeyControl::UpdateModifiersFromAsyncState()
{
    m_modifiers = 0;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) m_modifiers |= MOD_CONTROL;
    if (GetAsyncKeyState(VK_SHIFT) & 0x8000)   m_modifiers |= MOD_SHIFT;
    if (GetAsyncKeyState(VK_MENU) & 0x8000)    m_modifiers |= MOD_ALT;
    if ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000))
        m_modifiers |= MOD_WIN;
}

void CCustomHotkeyControl::HandleKeyEvent(UINT virtualKey, bool isKeyUp)
{
    if (!isKeyUp || virtualKey == VK_SNAPSHOT)
    {
        m_virtualKey = 0;
        UpdateModifiersFromAsyncState();
        switch (virtualKey)
        {
        case VK_SHIFT:
        case VK_CONTROL:
        case VK_MENU:
        case VK_LWIN:
        case VK_RWIN:
            break;
        default:
            m_virtualKey = virtualKey;
            break;
        }
    }

    if (isKeyUp && m_virtualKey == 0)
    {
        UpdateModifiersFromAsyncState();
    }

    SetWindowText(FormatHotkeyString(m_modifiers, m_virtualKey));
}

LRESULT CCustomHotkeyControl::OnKeyDown(UINT , WPARAM wParam, LPARAM lParam, BOOL& )
{

    if (wParam == VK_CANCEL && (((lParam >> 16) & 0xFF) == 0x46) && ((lParam >> 24) & 1))
    {
        return 0;
    }
    HandleKeyEvent(static_cast<UINT>(wParam), false);
    return 0;
}

LRESULT CCustomHotkeyControl::OnKeyUp(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    HandleKeyEvent(static_cast<UINT>(wParam), true);
    return 0;
}

LRESULT CCustomHotkeyControl::OnSystemKeyDown(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    HandleKeyEvent(static_cast<UINT>(wParam), false);
    return 0;
}

LRESULT CCustomHotkeyControl::OnSystemKeyUp(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    HandleKeyEvent(static_cast<UINT>(wParam), true);
    return 0;
}

LRESULT CCustomHotkeyControl::OnEatChar(UINT , WPARAM , LPARAM , BOOL& )
{
    return 0;
}

LRESULT CCustomHotkeyControl::OnGetDialogCode(UINT , WPARAM , LPARAM , BOOL& )
{
    return DLGC_WANTARROWS | DLGC_WANTTAB | DLGC_WANTALLKEYS;
}

CGeneralPage::CGeneralPage()
{
    m_pageTitle = CApplicationLocalizer::Instance().Translate(L"[[screenshot_app.options.general]]", L"General");
    m_psp.dwFlags |= PSP_USETITLE;
    m_psp.pszTitle = m_pageTitle;
    CApplicationLocalizer::EnumerateLanguages(m_languages);
}

void CGeneralPage::PopulateLanguages()
{
    ATL::CStringW currentLocale = CApplicationLocalizer::GetCurrentLocaleCode();
    bool matched = false;

    for (size_t i = 0; i < m_languages.GetCount(); ++i)
    {
        LRESULT index = ::SendMessageW(
            m_comboboxLanguageHandle,
            CB_ADDSTRING,
            0,
            reinterpret_cast<LPARAM>(m_languages[i].displayName.GetString()));
        ::SendMessageW(m_comboboxLanguageHandle, CB_SETITEMDATA, static_cast<WPARAM>(index), static_cast<LPARAM>(i));

        if (m_languages[i].code == currentLocale)
        {
            ::SendMessageW(m_comboboxLanguageHandle, CB_SETCURSEL, static_cast<WPARAM>(index), 0);
            matched = true;
        }
    }

    if (!matched)
    {
        ::SendMessageW(
            m_comboboxLanguageHandle,
            CB_SELECTSTRING,
            static_cast<WPARAM>(-1),
            reinterpret_cast<LPARAM>(L"English"));
    }
}

LRESULT CGeneralPage::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    m_checkboxAutoCloseHandle = GetDlgItem(IDC_OPTIONS_AUTO_CLOSE);
    if (lightshot::RegistryReadDword(L"AutoClose", 0) == 1)
    {
        ::SendMessageW(m_checkboxAutoCloseHandle, BM_SETCHECK, BST_CHECKED, 0);
    }

    m_checkboxAutoCopyHandle = GetDlgItem(IDC_OPTIONS_AUTO_COPY);
    if (lightshot::RegistryReadDword(L"AutoCopy", 0) == 1)
    {
        ::SendMessageW(m_checkboxAutoCopyHandle, BM_SETCHECK, BST_CHECKED, 0);
    }
    else
    {
        ::EnableWindow(m_checkboxAutoCloseHandle, FALSE);
        ::SendMessageW(m_checkboxAutoCloseHandle, BM_SETCHECK, BST_UNCHECKED, 0);
    }

    m_checkboxShowBubblesHandle = GetDlgItem(IDC_OPTIONS_SHOW_BUBBLES);
    if (lightshot::RegistryReadDword(L"ShowBubbles", 1) != 0)
    {
        ::SendMessageW(m_checkboxShowBubblesHandle, BM_SETCHECK, BST_CHECKED, 0);
    }

    m_checkboxKeepSelectionHandle = GetDlgItem(IDC_OPTIONS_KEEP_SELECTION);
    if (lightshot::RegistryReadDword(L"KeepSelection", 0) == 1)
    {
        ::SendMessageW(m_checkboxKeepSelectionHandle, BM_SETCHECK, BST_CHECKED, 0);
    }

    m_checkboxCaptureCursorHandle = GetDlgItem(IDC_OPTIONS_CAPTURE_CURSOR);
    if (lightshot::RegistryReadDword(L"CaptureCursor", 0) == 1)
    {
        ::SendMessageW(m_checkboxCaptureCursorHandle, BM_SETCHECK, BST_CHECKED, 0);
    }

    m_labelLanguageHandle = GetDlgItem(IDC_OPTIONS_LANGUAGE_LABEL);
    m_comboboxLanguageHandle = GetDlgItem(IDC_OPTIONS_LANGUAGE_COMBOBOX);
    PopulateLanguages();

    auto& localizer = CApplicationLocalizer::Instance();
    ::SetWindowTextW(m_checkboxAutoCopyHandle, localizer.Translate(L"[[screenshot_app.options.autocopy]]", L"Automatically copy link after upload"));
    ::SetWindowTextW(m_checkboxAutoCloseHandle, localizer.Translate(L"[[screenshot_app.options.autoclose]]", L"Automatically close upload window"));
    ::SetWindowTextW(m_checkboxShowBubblesHandle, localizer.Translate(L"[[screenshot_app.options.showbubbles]]", L"Show notification bubbles on copy and save"));
    ::SetWindowTextW(m_checkboxKeepSelectionHandle, localizer.Translate(L"[[screenshot_app.options.keepselection]]", L"Keep selected area position"));
    ::SetWindowTextW(m_checkboxCaptureCursorHandle, localizer.Translate(L"[[screenshot_app.options.capturecursor]]", L"Capture cursor"));
    ::SetWindowTextW(m_labelLanguageHandle, localizer.Translate(L"[[screenshot_app.options.language]]", L"Language"));

    return 0;
}

LRESULT CGeneralPage::OnAutoCopyClicked(WORD , WORD , HWND , BOOL& )
{
    if (::SendMessageW(m_checkboxAutoCopyHandle, BM_GETCHECK, 0, 0) == BST_CHECKED)
    {
        ::EnableWindow(m_checkboxAutoCloseHandle, TRUE);
        ::SendMessageW(m_checkboxAutoCloseHandle, BM_SETCHECK, BST_CHECKED, 0);
    }
    else
    {
        ::EnableWindow(m_checkboxAutoCloseHandle, FALSE);
        ::SendMessageW(m_checkboxAutoCloseHandle, BM_SETCHECK, BST_UNCHECKED, 0);
    }
    return 0;
}

int CGeneralPage::OnApply()
{
    lightshot::RegistryWriteDword(L"AutoCopy", static_cast<DWORD>(::SendMessageW(m_checkboxAutoCopyHandle, BM_GETCHECK, 0, 0)));
    lightshot::RegistryWriteDword(L"AutoClose", static_cast<DWORD>(::SendMessageW(m_checkboxAutoCloseHandle, BM_GETCHECK, 0, 0)));
    lightshot::RegistryWriteDword(L"ShowBubbles", static_cast<DWORD>(::SendMessageW(m_checkboxShowBubblesHandle, BM_GETCHECK, 0, 0)));
    lightshot::RegistryWriteDword(L"KeepSelection", static_cast<DWORD>(::SendMessageW(m_checkboxKeepSelectionHandle, BM_GETCHECK, 0, 0)));
    lightshot::RegistryWriteDword(L"CaptureCursor", static_cast<DWORD>(::SendMessageW(m_checkboxCaptureCursorHandle, BM_GETCHECK, 0, 0)));

    LRESULT selection = ::SendMessageW(m_comboboxLanguageHandle, CB_GETCURSEL, 0, 0);
    if (selection != CB_ERR)
    {
        size_t index = static_cast<size_t>(::SendMessageW(m_comboboxLanguageHandle, CB_GETITEMDATA, static_cast<WPARAM>(selection), 0));
        if (index < m_languages.GetCount())
        {
            CApplicationLocalizer::SetCurrentLocaleCode(m_languages[index].code);
        }
    }
    return PSNRET_NOERROR;
}

CHotkeysPage::CHotkeysPage()
{
    m_pageTitle = CApplicationLocalizer::Instance().Translate(L"[[screenshot_app.options.hotkeys]]", L"Hotkeys");
    m_psp.dwFlags |= PSP_USETITLE;
    m_psp.pszTitle = m_pageTitle;
}

LRESULT CHotkeysPage::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{

    m_checkboxMainHandle = GetDlgItem(IDC_OPTIONS_HOTKEY_MAIN_CHECKBOX);
    m_editMain.SubclassWindow(GetDlgItem(IDC_OPTIONS_HOTKEY_MAIN_EDIT));
    m_editMain.SetWindowText(L"");

    if (lightshot::RegistryReadDword(L"Hotkey_main_enabled", 1) == 0)
    {
        m_editMain.EnableWindow(FALSE);
    }
    else
    {
        ::SendMessageW(m_checkboxMainHandle, BM_SETCHECK, BST_CHECKED, 0);
    }

    UINT mainModifiers = lightshot::RegistryReadDword(L"Hotkey_main_mod", 0);
    UINT mainVirtualKey = lightshot::RegistryReadDword(L"Hotkey_main_vk", 0);
    if (mainModifiers == 0 && mainVirtualKey == 0)
    {
        mainVirtualKey = VK_SNAPSHOT;
    }
    m_editMain.SetHotkey(mainModifiers, mainVirtualKey);

    m_checkboxSaveFullscreenHandle = GetDlgItem(IDC_OPTIONS_HOTKEY_SAVE_FULLSCREEN_CHECKBOX);
    m_editSaveFullscreen.SubclassWindow(GetDlgItem(IDC_OPTIONS_HOTKEY_SAVE_FULLSCREEN_EDIT));
    m_editSaveFullscreen.SetWindowText(L"");

    if (lightshot::RegistryReadDword(L"Hotkey_savefull_enabled", 1) == 0)
    {
        m_editSaveFullscreen.EnableWindow(FALSE);
    }
    else
    {
        ::SendMessageW(m_checkboxSaveFullscreenHandle, BM_SETCHECK, BST_CHECKED, 0);
    }

    UINT saveModifiers = lightshot::RegistryReadDword(L"Hotkey_savefull_mod", 0);
    UINT saveVirtualKey = lightshot::RegistryReadDword(L"Hotkey_savefull_vk", 0);
    if (saveModifiers == 0 && saveVirtualKey == 0)
    {
        saveModifiers = MOD_SHIFT;
        saveVirtualKey = VK_SNAPSHOT;
    }
    m_editSaveFullscreen.SetHotkey(saveModifiers, saveVirtualKey);

    m_checkboxUploadFullscreenHandle = GetDlgItem(IDC_OPTIONS_HOTKEY_UPLOAD_FULLSCREEN_CHECKBOX);
    m_editUploadFullscreen.SubclassWindow(GetDlgItem(IDC_OPTIONS_HOTKEY_UPLOAD_FULLSCREEN_EDIT));
    m_editUploadFullscreen.SetWindowText(L"");

    if (lightshot::RegistryReadDword(L"Hotkey_uploadfull_enabled", 0) == 1)
    {
        ::SendMessageW(m_checkboxUploadFullscreenHandle, BM_SETCHECK, BST_CHECKED, 0);
    }
    else
    {
        m_editUploadFullscreen.EnableWindow(FALSE);
    }

    UINT uploadModifiers = lightshot::RegistryReadDword(L"Hotkey_uploadfull_mod", 0);
    UINT uploadVirtualKey = lightshot::RegistryReadDword(L"Hotkey_uploadfull_vk", 0);
    if (uploadModifiers == 0 && uploadVirtualKey == 0)
    {
        uploadModifiers = MOD_CONTROL;
        uploadVirtualKey = VK_SNAPSHOT;
    }
    m_editUploadFullscreen.SetHotkey(uploadModifiers, uploadVirtualKey);

    auto& localizer = CApplicationLocalizer::Instance();
    ::SetWindowTextW(m_checkboxMainHandle, localizer.Translate(L"[[screenshot_app.options.hotkeygeneral]]", L"General hotkey"));
    ::SetWindowTextW(m_checkboxSaveFullscreenHandle, localizer.Translate(L"[[screenshot_app.options.hotkeysavefullscreen]]", L"Instant save fullscreen"));
    ::SetWindowTextW(m_checkboxUploadFullscreenHandle, localizer.Translate(L"[[screenshot_app.options.hotkeyuploadfullscreen]]", L"Instant upload fullscreen"));

    return 0;
}

LRESULT CHotkeysPage::OnCheckMain(WORD , WORD , HWND , BOOL& )
{
    BOOL checked = (::SendMessageW(m_checkboxMainHandle, BM_GETCHECK, 0, 0) == BST_CHECKED);
    m_editMain.EnableWindow(checked);
    return 0;
}

LRESULT CHotkeysPage::OnCheckSaveFull(WORD , WORD , HWND , BOOL& )
{
    BOOL checked = (::SendMessageW(m_checkboxSaveFullscreenHandle, BM_GETCHECK, 0, 0) == BST_CHECKED);
    m_editSaveFullscreen.EnableWindow(checked);
    return 0;
}

LRESULT CHotkeysPage::OnCheckUploadFull(WORD , WORD , HWND , BOOL& )
{
    BOOL checked = (::SendMessageW(m_checkboxUploadFullscreenHandle, BM_GETCHECK, 0, 0) == BST_CHECKED);
    m_editUploadFullscreen.EnableWindow(checked);
    return 0;
}

int CHotkeysPage::OnApply()
{
    bool mainValid = (m_editMain.GetVirtualKey() != 0);
    UINT mainModifiers = mainValid ? m_editMain.GetModifiers() : 0;
    UINT mainVirtualKey = mainValid ? m_editMain.GetVirtualKey() : 0;
    bool mainEnabled = (::SendMessageW(m_checkboxMainHandle, BM_GETCHECK, 0, 0) == BST_CHECKED);

    bool saveValid = (m_editSaveFullscreen.GetVirtualKey() != 0);
    UINT saveModifiers = saveValid ? m_editSaveFullscreen.GetModifiers() : 0;
    UINT saveVirtualKey = saveValid ? m_editSaveFullscreen.GetVirtualKey() : 0;
    bool saveEnabled = (::SendMessageW(m_checkboxSaveFullscreenHandle, BM_GETCHECK, 0, 0) == BST_CHECKED);

    bool uploadValid = (m_editUploadFullscreen.GetVirtualKey() != 0);
    UINT uploadModifiers = uploadValid ? m_editUploadFullscreen.GetModifiers() : 0;
    UINT uploadVirtualKey = uploadValid ? m_editUploadFullscreen.GetVirtualKey() : 0;
    bool uploadEnabled = (::SendMessageW(m_checkboxUploadFullscreenHandle, BM_GETCHECK, 0, 0) == BST_CHECKED);

    auto& localizer = CApplicationLocalizer::Instance();

    if ((mainEnabled && !mainValid) || (saveEnabled && !saveValid) || (uploadEnabled && !uploadValid))
    {
        ATL::CStringW caption = localizer.Translate(L"[[screenshot_plugin.error_capt]]", L"Error");
        ATL::CStringW text = localizer.Translate(
            L"[[screenshot_app.options.error_hotkeyinvalid]]",
            L"One of your hotkeys is invalid. If you want to disable that hotkey, please uncheck corresponding checkbox.");
        ::MessageBoxW(m_hWnd, text, caption, MB_OK);
        return PSNRET_INVALID;
    }

    bool duplicate =
        (mainEnabled && saveEnabled && mainModifiers == saveModifiers && mainVirtualKey == saveVirtualKey) ||
        (mainEnabled && uploadEnabled && mainModifiers == uploadModifiers && mainVirtualKey == uploadVirtualKey) ||
        (saveEnabled && uploadEnabled && saveModifiers == uploadModifiers && saveVirtualKey == uploadVirtualKey);

    if (duplicate)
    {
        ATL::CStringW caption = localizer.Translate(L"[[screenshot_plugin.error_capt]]", L"Error");
        ATL::CStringW text = localizer.Translate(
            L"[[screenshot_app.options.error_hotkeyequal]]",
            L"You can not set the same hotkeys for different functions. Please change one of the hotkeys.");
        ::MessageBoxW(m_hWnd, text, caption, MB_OK);
        return PSNRET_INVALID;
    }

    if (mainValid)
    {
        lightshot::RegistryWriteDword(L"Hotkey_main_mod", mainModifiers);
        lightshot::RegistryWriteDword(L"Hotkey_main_vk", mainVirtualKey);
    }
    if (saveValid)
    {
        lightshot::RegistryWriteDword(L"Hotkey_savefull_mod", saveModifiers);
        lightshot::RegistryWriteDword(L"Hotkey_savefull_vk", saveVirtualKey);
    }
    if (uploadValid)
    {
        lightshot::RegistryWriteDword(L"Hotkey_uploadfull_mod", uploadModifiers);
        lightshot::RegistryWriteDword(L"Hotkey_uploadfull_vk", uploadVirtualKey);
    }

    lightshot::RegistryWriteDword(L"Hotkey_main_enabled", mainEnabled ? 1 : 0);
    lightshot::RegistryWriteDword(L"Hotkey_savefull_enabled", saveEnabled ? 1 : 0);
    lightshot::RegistryWriteDword(L"Hotkey_uploadfull_enabled", uploadEnabled ? 1 : 0);

    return PSNRET_NOERROR;
}

CFormatsPage::CFormatsPage()
{
    m_pageTitle = CApplicationLocalizer::Instance().Translate(L"[[screenshot_app.options.formats]]", L"Formats");
    m_psp.dwFlags |= PSP_USETITLE;
    m_psp.pszTitle = m_pageTitle;
}

void CFormatsPage::PopulateFormats(DWORD selectedFormat)
{
    LRESULT pngIndex = ::SendMessageW(m_comboboxFormatHandle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"PNG"));
    ::SendMessageW(m_comboboxFormatHandle, CB_SETITEMDATA, static_cast<WPARAM>(pngIndex), 1);
    if (selectedFormat != 2)
    {
        ::SendMessageW(m_comboboxFormatHandle, CB_SETCURSEL, static_cast<WPARAM>(pngIndex), 0);
    }

    LRESULT jpegIndex = ::SendMessageW(m_comboboxFormatHandle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"JPEG"));
    ::SendMessageW(m_comboboxFormatHandle, CB_SETITEMDATA, static_cast<WPARAM>(jpegIndex), 2);
    if (selectedFormat == 2)
    {
        ::SendMessageW(m_comboboxFormatHandle, CB_SETCURSEL, static_cast<WPARAM>(jpegIndex), 0);
    }
}

void CFormatsPage::UpdateQualityEdit(int quality)
{
    ATL::CStringW text;
    text.Format(L"%d", quality);
    ::SetWindowTextW(m_editQualityHandle, text);
}

LRESULT CFormatsPage::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    m_labelFormatHandle = GetDlgItem(IDC_OPTIONS_FORMAT_LABEL);
    m_labelJpegQualityHandle = GetDlgItem(IDC_OPTIONS_JPEG_LABEL);
    m_comboboxFormatHandle = GetDlgItem(IDC_OPTIONS_FORMAT_COMBOBOX);
    m_sliderQualityHandle = GetDlgItem(IDC_OPTIONS_JPEG_SLIDER);
    m_editQualityHandle = GetDlgItem(IDC_OPTIONS_JPEG_VALUE);

    DWORD uploadFormat = lightshot::RegistryReadDword(L"UploadFormat", 1);
    PopulateFormats(uploadFormat);

    DWORD jpegQuality = lightshot::RegistryReadDword(L"JpegQuality", 90);
    int clamped = (jpegQuality >= 50 && jpegQuality <= 100) ? static_cast<int>(jpegQuality) : 90;

    ::SendMessageW(m_sliderQualityHandle, TBM_SETRANGE, TRUE, MAKELONG(50, 100));
    ::SendMessageW(m_sliderQualityHandle, TBM_SETPOS, TRUE, clamped);
    UpdateQualityEdit(clamped);
    ::SendMessageW(m_editQualityHandle, EM_SETLIMITTEXT, 3, 0);

    auto& localizer = CApplicationLocalizer::Instance();
    ::SetWindowTextW(m_labelFormatHandle, localizer.Translate(L"[[screenshot_app.options.uploadformat]]", L"Upload images format"));
    ::SetWindowTextW(m_labelJpegQualityHandle, localizer.Translate(L"[[screenshot_app.options.jpegquality]]", L"JPEG quality"));

    return 0;
}

LRESULT CFormatsPage::OnHorizontalScroll(UINT , WPARAM , LPARAM , BOOL& )
{
    int position = static_cast<int>(::SendMessageW(m_sliderQualityHandle, TBM_GETPOS, 0, 0));
    UpdateQualityEdit(position);
    return 0;
}

int CFormatsPage::OnApply()
{
    DWORD quality = static_cast<DWORD>(::SendMessageW(m_sliderQualityHandle, TBM_GETPOS, 0, 0));
    if (quality < 50 || quality > 100)
    {
        quality = 90;
    }
    lightshot::RegistryWriteDword(L"JpegQuality", quality);

    LRESULT selection = ::SendMessageW(m_comboboxFormatHandle, CB_GETCURSEL, 0, 0);
    DWORD format = (selection != CB_ERR)
        ? static_cast<DWORD>(::SendMessageW(m_comboboxFormatHandle, CB_GETITEMDATA, static_cast<WPARAM>(selection), 0))
        : 1;
    lightshot::RegistryWriteDword(L"UploadFormat", format);

    return PSNRET_NOERROR;
}

CProxyPage::CProxyPage()
{
    m_pageTitle = CApplicationLocalizer::Instance().Translate(L"[[screenshot_app.options.proxy]]", L"Proxy");
    m_psp.dwFlags |= PSP_USETITLE;
    m_psp.pszTitle = m_pageTitle;
}

bool CProxyPage::SplitHostPort(const ATL::CStringW& proxyString, ATL::CStringW& outHost, ATL::CStringW& outPort)
{
    int colon = proxyString.ReverseFind(L':');
    if (colon == -1)
    {
        return false;
    }
    outHost = proxyString.Left(colon);
    outPort = proxyString.Right(proxyString.GetLength() - colon - 1);
    return true;
}

void CProxyPage::RefreshSystemProxyDisplay()
{
    ATL::CStringW sysProxy;
    lightshot::GetSystemProxyString(sysProxy);

    ATL::CStringW display;
    if (sysProxy.IsEmpty())
    {
        display = CApplicationLocalizer::Instance().Translate(
            L"[[screenshot_app.options.system_proxy_not_set]]",
            L"not set (direct connection)");
    }
    else
    {
        display = sysProxy;
    }
    ::SetWindowTextW(m_editSystemProxyHandle, display);
}

void CProxyPage::UpdateControlStates()
{
    if (::SendMessageW(m_radioNoProxyHandle, BM_GETCHECK, 0, 0) == BST_CHECKED)
    {
        ::EnableWindow(m_editHostHandle, FALSE);
        ::EnableWindow(m_editPortHandle, FALSE);
        ::EnableWindow(m_labelHostHandle, FALSE);
        ::EnableWindow(m_labelPortHandle, FALSE);
        ::EnableWindow(m_labelSystemProxyHandle, FALSE);
        ::EnableWindow(m_editSystemProxyHandle, FALSE);
        ::EnableWindow(m_buttonConfigureHandle, FALSE);
    }
    else if (::SendMessageW(m_radioSystemProxyHandle, BM_GETCHECK, 0, 0) == BST_CHECKED)
    {
        ::EnableWindow(m_editHostHandle, FALSE);
        ::EnableWindow(m_editPortHandle, FALSE);
        ::EnableWindow(m_labelHostHandle, FALSE);
        ::EnableWindow(m_labelPortHandle, FALSE);
        ::EnableWindow(m_labelSystemProxyHandle, TRUE);
        ::EnableWindow(m_editSystemProxyHandle, TRUE);
        ::EnableWindow(m_buttonConfigureHandle, TRUE);
    }
    else
    {
        ::EnableWindow(m_editHostHandle, TRUE);
        ::EnableWindow(m_editPortHandle, TRUE);
        ::EnableWindow(m_labelHostHandle, TRUE);
        ::EnableWindow(m_labelPortHandle, TRUE);
        ::EnableWindow(m_labelSystemProxyHandle, FALSE);
        ::EnableWindow(m_editSystemProxyHandle, FALSE);
        ::EnableWindow(m_buttonConfigureHandle, FALSE);
    }
}

LRESULT CProxyPage::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    m_radioNoProxyHandle = GetDlgItem(IDC_OPTIONS_NO_PROXY);
    m_radioSystemProxyHandle = GetDlgItem(IDC_OPTIONS_SYSTEM_PROXY);
    m_radioManualProxyHandle = GetDlgItem(IDC_OPTIONS_MANUAL_PROXY);
    m_labelHostHandle = GetDlgItem(IDC_OPTIONS_PROXY_HOST_LABEL);
    m_labelPortHandle = GetDlgItem(IDC_OPTIONS_PROXY_PORT_LABEL);
    m_editHostHandle = GetDlgItem(IDC_OPTIONS_PROXY_HOST);
    m_editPortHandle = GetDlgItem(IDC_OPTIONS_PROXY_PORT);
    m_labelSystemProxyHandle = GetDlgItem(IDC_OPTIONS_SYSTEM_PROXY_LABEL);
    m_buttonConfigureHandle = GetDlgItem(IDC_OPTIONS_SYSTEM_PROXY_CONFIGURE);
    m_editSystemProxyHandle = GetDlgItem(IDC_OPTIONS_SYSTEM_PROXY_VALUE);

    RefreshSystemProxyDisplay();

    DWORD proxyType = lightshot::RegistryReadDword(L"ProxyType", PROXY_TYPE_SYSTEM);
    HWND hChecked = m_radioSystemProxyHandle;
    if (proxyType == PROXY_TYPE_NONE)
        hChecked = m_radioNoProxyHandle;
    else if (proxyType == PROXY_TYPE_MANUAL)
        hChecked = m_radioManualProxyHandle;

    ::SendMessageW(hChecked, BM_SETCHECK, BST_CHECKED, 0);
    UpdateControlStates();

    ATL::CStringW proxyString = lightshot::RegistryReadString(L"ProxyString", L"");
    ATL::CStringW host;
    ATL::CStringW port;
    if (SplitHostPort(proxyString, host, port))
    {
        ::SetWindowTextW(m_editHostHandle, host);
        ::SetWindowTextW(m_editPortHandle, port);
    }

    auto& localizer = CApplicationLocalizer::Instance();
    ::SetWindowTextW(m_radioNoProxyHandle, localizer.Translate(L"[[screenshot_app.options.noproxy]]", L"No proxy"));
    ::SetWindowTextW(m_radioSystemProxyHandle, localizer.Translate(L"[[screenshot_app.options.systemproxy]]", L"Use system proxy settings"));
    ::SetWindowTextW(m_radioManualProxyHandle, localizer.Translate(L"[[screenshot_app.options.manualproxy]]", L"Manual proxy configuration"));
    ::SetWindowTextW(m_labelHostHandle, localizer.Translate(L"[[screenshot_app.options.httpsproxy]]", L"HTTP(S) proxy") + L":");
    ::SetWindowTextW(m_labelPortHandle, localizer.Translate(L"[[screenshot_app.options.proxyport]]", L"Port") + L":");
    ::SetWindowTextW(m_labelSystemProxyHandle, localizer.Translate(L"[[screenshot_app.options.current_system_proxy]]", L"Current system proxy") + L": ");
    ::SetWindowTextW(m_buttonConfigureHandle, localizer.Translate(L"[[screenshot_app.options.configure_system_proxy]]", L"Configure"));

    return 0;
}

LRESULT CProxyPage::OnProxyModeChanged(WORD , WORD , HWND , BOOL& )
{
    UpdateControlStates();
    return 0;
}

LRESULT CProxyPage::OnConfigureSystemProxy(WORD , WORD , HWND , BOOL& )
{
    ShellExecuteW(nullptr, L"open", L"rundll32.exe", L"shell32.dll,Control_RunDLL inetcpl.cpl,,4", nullptr, SW_SHOWNORMAL);
    return 0;
}

int CProxyPage::OnApply()
{
    DWORD proxyType = PROXY_TYPE_MANUAL;
    if (::SendMessageW(m_radioNoProxyHandle, BM_GETCHECK, 0, 0) == BST_CHECKED)
    {
        proxyType = PROXY_TYPE_NONE;
    }
    else if (::SendMessageW(m_radioSystemProxyHandle, BM_GETCHECK, 0, 0) == BST_CHECKED)
    {
        proxyType = PROXY_TYPE_SYSTEM;
    }
    lightshot::RegistryWriteDword(L"ProxyType", proxyType);

    auto readWindowText = [](HWND hWnd) -> ATL::CStringW {
        int length = ::GetWindowTextLengthW(hWnd);
        ATL::CStringW s;
        if (length > 0)
        {
            ::GetWindowTextW(hWnd, s.GetBuffer(length + 1), length + 1);
            s.ReleaseBuffer(length);
        }
        return s;
    };

    ATL::CStringW host = readWindowText(m_editHostHandle);
    ATL::CStringW port = readWindowText(m_editPortHandle);
    lightshot::RegistryWriteString(L"ProxyString", host + L":" + port);

    return PSNRET_NOERROR;
}

COptionsDialog::COptionsDialog(ATL::_U_STRINGorID title, UINT startPage, HWND parentWindowHandle)
    : WTL::CPropertySheetImpl<COptionsDialog>(title, startPage, parentWindowHandle),
      m_centered(false)
{
    m_psh.dwFlags |= PSH_NOAPPLYNOW | PSH_NOCONTEXTHELP;

    AddPage(m_pageGeneral);
    AddPage(m_pageHotkeys);
    AddPage(m_pageFormats);
    AddPage(m_pageProxy);
}

LRESULT COptionsDialog::OnShowWindow(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    if (wParam != 0 && !m_centered)
    {
        m_centered = true;
        CenterWindowOnMonitor(m_hWnd, m_psh.hwndParent);
    }
    return 0;
}

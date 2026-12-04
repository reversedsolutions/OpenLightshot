#include "dialogs/AboutDialog.h"

#include "ApplicationHelpers.h"
#include "CommonUtilities.h"

CAboutDialog::CAboutDialog()
    : m_fontNormal(nullptr),
      m_fontMedium(nullptr),
      m_fontTitle(nullptr),
      m_brushWhite(nullptr),
      m_titleStaticHandle(nullptr),
      m_versionStaticHandle(nullptr),
      m_copyrightStaticHandle(nullptr),
      m_logoStaticHandle(nullptr)
{
    int dpiY = 96;
    HDC hdc = ::GetDC(nullptr);
    if (hdc != nullptr)
    {
        GetDeviceCaps(hdc, LOGPIXELSX);
        dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
        ::ReleaseDC(nullptr, hdc);
    }

    m_fontNormal = CreateFontW(MulDiv(16, dpiY, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH, L"Calibri");
    m_fontMedium = CreateFontW(MulDiv(18, dpiY, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               DEFAULT_QUALITY, DEFAULT_PITCH, L"Calibri");
    m_fontTitle = CreateFontW(MulDiv(36, dpiY, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              DEFAULT_QUALITY, DEFAULT_PITCH, L"Calibri");
    m_brushWhite = CreateSolidBrush(RGB(255, 255, 255));
}

CAboutDialog::~CAboutDialog()
{
    if (m_fontNormal) DeleteObject(m_fontNormal);
    if (m_fontMedium) DeleteObject(m_fontMedium);
    if (m_fontTitle) DeleteObject(m_fontTitle);
    if (m_brushWhite) DeleteObject(m_brushWhite);
}

LRESULT CAboutDialog::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    CenterWindowOnMonitor(m_hWnd);
    DoDataExchange(FALSE);

    m_logoStaticHandle = GetDlgItem(IDC_ABOUT_LOGO);

    int dpiX = 96;
    int dpiY = 96;
    HDC hdc = ::GetDC(nullptr);
    if (hdc != nullptr)
    {
        dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
        dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
        ::ReleaseDC(nullptr, hdc);
    }
    ::SetWindowPos(
        m_logoStaticHandle,
        nullptr,
        0,
        0,
        MulDiv(128, dpiX, 96),
        MulDiv(128, dpiY, 96),
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);

    m_titleStaticHandle = GetDlgItem(IDC_ABOUT_TITLE);
    ::SendMessageW(m_titleStaticHandle, WM_SETFONT, reinterpret_cast<WPARAM>(m_fontTitle), TRUE);

    m_versionStaticHandle = GetDlgItem(IDC_ABOUT_VERSION);
    ::SendMessageW(m_versionStaticHandle, WM_SETFONT, reinterpret_cast<WPARAM>(m_fontNormal), TRUE);

    ATL::CStringW prodName;
    ATL::CStringW prodVersion;
    lightshot::GetModuleProductInfo(nullptr, prodName, prodVersion);
    ::SetWindowTextW(m_versionStaticHandle, prodVersion);

    m_copyrightStaticHandle = GetDlgItem(IDC_ABOUT_COPYRIGHT);
    ::SendMessageW(m_copyrightStaticHandle, WM_SETFONT, reinterpret_cast<WPARAM>(m_fontNormal), TRUE);

    m_linkTerms.SetHyperLink(L"https://app.prntscr.com/privacy.html");
    m_linkTerms.SetFont(m_fontNormal, TRUE);

    m_linkWebsite.SetHyperLink(L"https://app.prntscr.com/");
    m_linkWebsite.SetFont(m_fontNormal, TRUE);

    SYSTEMTIME status = {};
    GetLocalTime(&status);
    ATL::CStringW yearString;
    yearString.Format(L"%d", static_cast<int>(status.wYear));
    ATL::CStringW companyString = ATL::CStringW(L"\x00A9 2009-") + yearString + L" Skillbrains.";

    ATL::CStringW copyrightText = CApplicationLocalizer::Instance().Translate(
        L"[[screenshot_app.copyright]]",
        L"%company% All Rights Reserved.");
    copyrightText.Replace(L"%company%", companyString);
    ::SetWindowTextW(m_copyrightStaticHandle, copyrightText);

    ATL::CStringW termsLabel = CApplicationLocalizer::Instance().Translate(
        L"[[screenshot_app.terms]]",
        L"Lightshot Terms of Service");
    m_linkTerms.SetLabel(termsLabel);

    ATL::CStringW aboutCaption = CApplicationLocalizer::Instance().Translate(
        L"[[screenshot_app.about]]",
        L"About");
    SetWindowText(aboutCaption);

    return TRUE;
}

LRESULT CAboutDialog::OnControlColorStatic(UINT , WPARAM wParam, LPARAM lParam, BOOL& )
{
    HWND controlHandle = reinterpret_cast<HWND>(lParam);
    if (controlHandle == m_titleStaticHandle || controlHandle == m_versionStaticHandle || controlHandle == GetDlgItem(IDC_ABOUT_BANNER))
    {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetTextColor(hdc, RGB(0, 0, 0));
        SetBkColor(hdc, RGB(255, 255, 255));
        return reinterpret_cast<LRESULT>(m_brushWhite);
    }
    return 0;
}

LRESULT CAboutDialog::OnCloseCommand(WORD , WORD , HWND , BOOL& )
{
    EndDialog(0);
    return 0;
}

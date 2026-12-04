#include "ProgressDialog.h"
#include "UploaderLibrary.h"
#include "UploaderGlobals.h"
#include "CommonUtilities.h"

#include <commctrl.h>
#include <shellapi.h>

CProgressDialog::CProgressDialog(
    ATL::CStringW imagePath,
    int shareTarget,
    int width,
    int height,
    ATL::CStringW thumbnailPath)
    : m_imagePath(imagePath)
    , m_shareTarget(shareTarget)
    , m_width(width)
    , m_height(height)
    , m_thumbnailPath(thumbnailPath)
    , m_cancelling(FALSE)
    , m_completed(FALSE)
{
}

CProgressDialog::~CProgressDialog()
{
    m_worker.WaitAndClose(0);
}

LRESULT CProgressDialog::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    ::KillTimer(m_hWnd, kCancelTimerId);

    ATL::CStringW caption = uploader_globals::GetLocalizer().GetString(
        L"[[screenshot_plugin.uploading_window_capt]]",
        L"Uploading Image");
    ::SetWindowTextW(m_hWnd, caption);

    ::SetWindowPos(m_hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    LayoutControls();

    bool needDirectLink = (m_shareTarget != SHARE_NONE);
    m_worker.Start(m_imagePath, m_hWnd, m_width, m_height, m_thumbnailPath, needDirectLink);
    return 0;
}

void CProgressDialog::LayoutControls()
{
    int dpiX = 96;
    int dpiY = 96;
    HDC hDC = ::GetDC(nullptr);
    if (hDC != nullptr)
    {
        dpiX = ::GetDeviceCaps(hDC, LOGPIXELSX);
        dpiY = ::GetDeviceCaps(hDC, LOGPIXELSY);
        ::ReleaseDC(nullptr, hDC);
    }

    auto screenshotX = [dpiX](int pixels) { return ::MulDiv(pixels, dpiX, 96); };
    auto screenshotY = [dpiY](int pixels) { return ::MulDiv(pixels, dpiY, 96); };

    auto& localizer = uploader_globals::GetLocalizer();

    HWND hCancel = ::GetDlgItem(m_hWnd, IDCANCEL);
    ::MoveWindow(hCancel, screenshotX(10), screenshotY(10), screenshotX(70), screenshotY(22), TRUE);
    ::SetWindowTextW(hCancel, localizer.GetString(L"[[screenshot_plugin.cancel]]", L"Cancel"));

    HWND hProgress = ::GetDlgItem(m_hWnd, IDC_PROGRESS_BAR);
    ::MoveWindow(hProgress, screenshotX(90), screenshotY(10), screenshotX(250), screenshotY(22), TRUE);

    HWND copiedBitmapHandle = ::GetDlgItem(m_hWnd, IDC_COPY_BUTTON);
    ::ShowWindow(copiedBitmapHandle, SW_HIDE);
    ::MoveWindow(copiedBitmapHandle, screenshotX(90), screenshotY(10), screenshotX(80), screenshotY(22), TRUE);
    ::SetWindowTextW(copiedBitmapHandle, localizer.GetString(L"[[screenshot_plugin.copy]]", L"Copy"));

    HWND editControlHandle = ::GetDlgItem(m_hWnd, IDC_URL_EDIT);
    ::ShowWindow(editControlHandle, SW_HIDE);
    ::MoveWindow(editControlHandle, screenshotX(180), screenshotY(10), screenshotX(160), screenshotY(22), TRUE);

    HWND internetHandle = ::GetDlgItem(m_hWnd, IDC_OPEN_BUTTON);
    ::ShowWindow(internetHandle, SW_HIDE);
    ::MoveWindow(internetHandle, screenshotX(10), screenshotY(10), screenshotX(70), screenshotY(22), TRUE);
    ::SetWindowTextW(internetHandle, localizer.GetString(L"[[screenshot_plugin.open]]", L"Open"));

    RECT workArea = {};
    ::SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    int workAreaWidth = workArea.right - workArea.left;
    int workAreaHeight = workArea.bottom - workArea.top;

    int captionH = ::GetSystemMetrics(SM_CYCAPTION);
    int frameSize = ::GetSystemMetrics(SM_CYSIZEFRAME);
    int windowWidth = screenshotX(360);
    int windowHeight = captionH + screenshotY(48);

    ::MoveWindow(
        m_hWnd,
        workAreaWidth - windowWidth - frameSize,
        workAreaHeight - frameSize - windowHeight,
        windowWidth,
        windowHeight,
        TRUE);
}

void CProgressDialog::CopyUrlToClipboard()
{
    HWND editControlHandle = ::GetDlgItem(m_hWnd, IDC_URL_EDIT);
    int length = ::GetWindowTextLengthW(editControlHandle);
    ATL::CStringW url;
    if (length > 0)
    {
        ::GetWindowTextW(editControlHandle, url.GetBuffer(length + 1), length + 1);
        url.ReleaseBuffer();
    }
    lightshot::CopyStringToClipboard(url);
}

LRESULT CProgressDialog::OnUploadProgress(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    HWND progressBarHandle = ::GetDlgItem(m_hWnd, IDC_PROGRESS_BAR);
    LONG style = ::GetWindowLongW(progressBarHandle, GWL_STYLE);
    if ((style & PBS_MARQUEE) != 0)
    {
        ::SendMessageW(progressBarHandle, PBM_SETMARQUEE, FALSE, 0);
        ::SetWindowLongW(progressBarHandle, GWL_STYLE, style ^ PBS_MARQUEE);
    }
    ::SendMessageW(progressBarHandle, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    ::SendMessageW(progressBarHandle, PBM_SETPOS, wParam, 0);
    return m_cancelling ? E_ABORT : S_OK;
}

LRESULT CProgressDialog::OnUploadIndeterminate(UINT , WPARAM , LPARAM , BOOL& )
{
    HWND progressBarHandle = ::GetDlgItem(m_hWnd, IDC_PROGRESS_BAR);
    LONG style = ::GetWindowLongW(progressBarHandle, GWL_STYLE);
    if ((style & PBS_MARQUEE) == 0)
    {
        ::SetWindowLongW(progressBarHandle, GWL_STYLE, style | PBS_MARQUEE);
        ::SendMessageW(progressBarHandle, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
        ::SendMessageW(progressBarHandle, PBM_SETPOS, 100, 0);
        ::SendMessageW(progressBarHandle, PBM_SETMARQUEE, TRUE, 0);
    }
    return m_cancelling ? E_ABORT : S_OK;
}

LRESULT CProgressDialog::OnUploadSuccess(UINT , WPARAM wParam, LPARAM lParam, BOOL& )
{
    if (wParam == 0)
    {
        return E_FAIL;
    }

    ATL::CStringW shareUrl = *reinterpret_cast<ATL::CStringW*>(wParam);
    ATL::CStringW directUrl;
    if (lParam != 0)
    {
        directUrl = *reinterpret_cast<ATL::CStringW*>(lParam);
    }

    ::DeleteFileW(m_imagePath);
    if (!m_thumbnailPath.IsEmpty())
    {
        ::DeleteFileW(m_thumbnailPath);
    }

    if (m_shareTarget == SHARE_TWITTER ||
        m_shareTarget == SHARE_FACEBOOK ||
        m_shareTarget == SHARE_VK ||
        m_shareTarget == SHARE_PINTEREST)
    {
        HandleSocialShareSuccess(shareUrl, directUrl);
    }
    else if (m_shareTarget == SHARE_GOOGLE_SEARCH)
    {
        HandleGoogleSearchSuccess(directUrl);
    }
    else
    {
        HandleNormalUploadSuccess(shareUrl);
    }

    m_completed = TRUE;
    return S_OK;
}

void CProgressDialog::HandleNormalUploadSuccess(ATL::CStringW shareUrl)
{
    ::ShowWindow(::GetDlgItem(m_hWnd, IDCANCEL), SW_HIDE);
    ::ShowWindow(::GetDlgItem(m_hWnd, IDC_PROGRESS_BAR), SW_HIDE);

    HWND editControlHandle = ::GetDlgItem(m_hWnd, IDC_URL_EDIT);
    ::SetWindowTextW(editControlHandle, shareUrl);
    ::ShowWindow(editControlHandle, SW_SHOW);
    ::SendMessageW(editControlHandle, EM_SETSEL, 0, shareUrl.GetLength());
    ::SendMessageW(editControlHandle, EM_SCROLLCARET, 0, 0);
    ::SetFocus(editControlHandle);

    HWND copiedBitmapHandle = ::GetDlgItem(m_hWnd, IDC_COPY_BUTTON);
    ::ShowWindow(copiedBitmapHandle, SW_SHOW);
    HWND internetHandle = ::GetDlgItem(m_hWnd, IDC_OPEN_BUTTON);
    ::ShowWindow(internetHandle, SW_SHOW);

    ::SetWindowPos(m_hWnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    ::FlashWindow(m_hWnd, TRUE);
    ::SetFocus(m_hWnd);

    ::ShowWindow(copiedBitmapHandle, SW_SHOW);
    ::ShowWindow(copiedBitmapHandle, SW_HIDE);
    ::ShowWindow(copiedBitmapHandle, SW_SHOW);
    ::ShowWindow(internetHandle, SW_SHOW);
    ::ShowWindow(internetHandle, SW_HIDE);
    ::ShowWindow(internetHandle, SW_SHOW);

    if (lightshot::RegistryReadDword(L"AutoCopy", 0) == 1)
    {
        CopyUrlToClipboard();
        if (lightshot::RegistryReadDword(L"AutoClose", 0) == 1)
        {
            ATL::CStringW msg = uploader_globals::GetLocalizer().GetString(
                L"[[screenshot_plugin.screenshot_uploaded_link_copied]]",
                L"Screenshot uploaded. Link copied to your clipboard.");
            lightshot::SendTrayBalloon(m_hWnd, L"Lightshot", msg, L"", shareUrl);
            ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
        }
    }
}

void CProgressDialog::HandleGoogleSearchSuccess(ATL::CStringW imageUrl)
{
    ATL::CStringW url = L"https://www.google.com/searchbyimage?image_url=" + imageUrl;
    ::ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
    ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
}

void CProgressDialog::HandleSocialShareSuccess(ATL::CStringW shareUrl, ATL::CStringW imageUrl)
{
    ATL::CStringW url;
    switch (m_shareTarget)
    {
    case SHARE_TWITTER:
        url = L"https://twitter.com/home?source=Lightshot&status=" + shareUrl + L"%20";
        break;
    case SHARE_FACEBOOK:
        url = L"https://www.facebook.com/sharer.php?u=" + shareUrl;
        break;
    case SHARE_VK:
        url = L"https://vk.com/share.php?url=" + shareUrl;
        break;
    case SHARE_PINTEREST:
        url = L"https://pinterest.com/pin/create/button/?url=" + shareUrl + L"&media=" + imageUrl;
        break;
    default:
        break;
    }

    if (!url.IsEmpty())
    {
        ::ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
    }
    ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
}

LRESULT CProgressDialog::OnUploadFailed(UINT , WPARAM , LPARAM , BOOL& )
{
    auto& localizer = uploader_globals::GetLocalizer();

    ATL::CStringW text = localizer.GetString(
        L"[[screenshot_plugin.upload_failed_retry]]",
        L"Uploading failed, retry?");
    UINT mbType = MB_YESNO;
    bool openLightshotProxy = true;

    DWORD proxyType = lightshot::RegistryReadDword(L"ProxyType", PROXY_TYPE_SYSTEM);
    ATL::CStringW proxyString;

    if (proxyType == PROXY_TYPE_MANUAL)
    {
        proxyString = lightshot::RegistryReadString(L"ProxyString", L"");
        mbType = MB_CANCELTRYCONTINUE;
    }
    else if (proxyType == PROXY_TYPE_SYSTEM)
    {
        lightshot::GetSystemProxyString(proxyString);
        if (!proxyString.IsEmpty())
        {
            mbType = MB_CANCELTRYCONTINUE;
        }
    }

    if (mbType == MB_CANCELTRYCONTINUE)
    {
        ATL::CStringW hostApp = lightshot::GetHostApplicationName();
        hostApp.MakeLower();

        text.Empty();
        if (hostApp == L"lightshot.exe")
        {
            openLightshotProxy = true;
            text += localizer.GetString(L"[[screenshot_plugin.upload_failed]]", L"Uploading failed.") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.lightshot_uses_proxy]]",
                L"Currently Lightshot is configured to use proxy: %proxy%") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.check_proxy_settings]]",
                L"Please be sure configuration is correct and proxy does not block Lightshot requests.") + L"\n\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.continue_open_lightshot_proxy]]",
                L"Continue - open Lightshot proxy configuration") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.try_again_with_current_settings]]",
                L"Try Again - retry with current settings") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.cancel_uploading_screenshot]]",
                L"Cancel - cancel uploading screenshot") + L"\n";
        }
        else
        {
            openLightshotProxy = false;
            text += localizer.GetString(L"[[screenshot_plugin.upload_failed]]", L"Uploading failed.") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.lightshot_uses_system_proxy]]",
                L"Lightshot uses current system proxy settings: %proxy%") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.check_proxy_settings]]",
                L"Please be sure configuration is correct and proxy does not block Lightshot requests.") + L"\n\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.continue_open_system_proxy]]",
                L"Continue - open system proxy configuration") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.try_again_with_current_settings]]",
                L"Try Again - retry with current settings") + L"\n";
            text += localizer.GetString(
                L"[[screenshot_plugin.upl_fail.cancel_uploading_screenshot]]",
                L"Cancel - cancel uploading screenshot") + L"\n";
        }
    }

    text.Replace(L"%proxy%", proxyString);
    ATL::CStringW caption = localizer.GetString(L"[[screenshot_plugin.error_capt]]", L"Error");

    int choice = ::MessageBoxW(m_hWnd, text, caption, mbType | MB_ICONERROR | MB_TOPMOST);
    if (choice == IDYES || choice == IDTRYAGAIN)
    {
        return 1;
    }

    if (choice == IDCONTINUE)
    {
        if (openLightshotProxy)
        {
            lightshot::SendTrayCommand(m_hWnd, lightshot::TRAY_COMMAND_OPEN_PROXY_OPTIONS);
            return 1;
        }
        ::ShellExecuteW(
            nullptr,
            L"open",
            L"rundll32.exe",
            L"shell32.dll,Control_RunDLL inetcpl.cpl,,4",
            nullptr,
            SW_SHOWNORMAL);
    }

    m_cancelling = TRUE;
    ::SetTimer(m_hWnd, kCancelTimerId, 2000, nullptr);
    return 0;
}

LRESULT CProgressDialog::OnUploadFinished(UINT , WPARAM , LPARAM , BOOL& )
{
    m_worker.WaitAndClose(2000);
    if (!m_completed)
    {
        ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
    }
    return 0;
}

LRESULT CProgressDialog::OnTimer(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    if (wParam == kCancelTimerId)
    {
        ::KillTimer(m_hWnd, kCancelTimerId);
        m_worker.WaitAndClose(0);
        ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
    }
    return 0;
}

LRESULT CProgressDialog::OnCancel(WORD , WORD , HWND , BOOL& )
{
    if (m_completed)
    {
        ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
        return 0;
    }
    m_cancelling = TRUE;
    ::SetTimer(m_hWnd, kCancelTimerId, 2000, nullptr);
    return 0;
}

LRESULT CProgressDialog::OnCopy(WORD , WORD , HWND , BOOL& )
{
    CopyUrlToClipboard();
    ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
    return 0;
}

LRESULT CProgressDialog::OnOpen(WORD , WORD , HWND , BOOL& )
{
    HWND editControlHandle = ::GetDlgItem(m_hWnd, IDC_URL_EDIT);
    int length = ::GetWindowTextLengthW(editControlHandle);
    ATL::CStringW url;
    if (length > 0)
    {
        ::GetWindowTextW(editControlHandle, url.GetBuffer(length + 1), length + 1);
        url.ReleaseBuffer();
    }
    ::ShellExecuteW(nullptr, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
    ::PostMessageW(m_hWnd, WM_QUIT, 0, 0);
    return 0;
}

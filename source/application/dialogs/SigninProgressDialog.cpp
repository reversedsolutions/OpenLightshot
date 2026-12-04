#include "dialogs/SigninProgressDialog.h"

#include "ApplicationHelpers.h"

#include <commctrl.h>

CSigninProgressDialog::CSigninProgressDialog(const ATL::CStringW& loginToken)
    : m_loginToken(loginToken),
      m_requestInFlight(false),
      m_attempts(0)
{
}

CSigninProgressDialog::~CSigninProgressDialog() = default;

LRESULT CSigninProgressDialog::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    ATL::CStringW caption = CApplicationLocalizer::Instance().Translate(
        L"[[screenshot_app.signin_dialog.caption]]",
        L"Sign In");
    SetWindowText(caption);

    HWND hProgress = GetDlgItem(IDC_SIGNIN_PROGRESS);
    LONG style = ::GetWindowLongW(hProgress, GWL_STYLE);
    ::SetWindowLongW(hProgress, GWL_STYLE, style | PBS_MARQUEE);
    ::SendMessageW(hProgress, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    ::SendMessageW(hProgress, PBM_SETPOS, 100, 0);
    ::SendMessageW(hProgress, PBM_SETMARQUEE, TRUE, 0);

    PositionBottomRight();
    ::SetWindowPos(m_hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);

    m_attempts = 0;
    SetTimer(kPollTimerId, kPollIntervalMilliseconds, nullptr);
    return 0;
}

void CSigninProgressDialog::PositionBottomRight()
{
    RECT rcWork = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0);
    int workAreaWidth = rcWork.right - rcWork.left;
    int workAreaHeight = rcWork.bottom - rcWork.top;

    int dpiX = 96;
    int dpiY = 96;
    HDC hdc = ::GetDC(nullptr);
    if (hdc != nullptr)
    {
        dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
        dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
        ::ReleaseDC(nullptr, hdc);
    }

    int w = MulDiv(217, dpiX, 96);
    int h = MulDiv(48, dpiY, 96) + GetSystemMetrics(SM_CYCAPTION);
    int frameY = GetSystemMetrics(SM_CYSIZEFRAME);

    MoveWindow(workAreaWidth - w - frameY, workAreaHeight - h - frameY, w, h, TRUE);
}

LRESULT CSigninProgressDialog::OnTimer(UINT , WPARAM , LPARAM , BOOL& )
{
    if (!m_requestInFlight)
    {
        if (m_attempts < kMaxPollAttempts)
        {
            ++m_attempts;
            m_requestInFlight = true;
            m_attachRequest.SetNotifyWindow(m_hWnd);
            m_attachRequest.Execute(m_loginToken);
            return 0;
        }
        EndDialog(kResultTimeout);
    }
    return 0;
}

LRESULT CSigninProgressDialog::OnCancel(WORD , WORD , HWND , BOOL& )
{
    EndDialog(IDCANCEL);
    return 0;
}

void CSigninProgressDialog::OnAttachDone(bool success)
{
    if (success)
    {
        m_getUserRequest.SetNotifyWindow(m_hWnd);
        m_getUserRequest.Execute();
        return;
    }
    m_requestInFlight = false;
}

void CSigninProgressDialog::OnGetUserDone(bool success, bool )
{
    EndDialog(success ? IDOK : kResultGetUserFailed);
}

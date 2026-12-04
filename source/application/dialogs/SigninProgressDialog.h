#pragma once

#include <atlbase.h>
#include <atlstr.h>
#include <atlwin.h>

#include "api/ApiRequests.h"
#include "resource.h"

class CSigninProgressDialog
    : public ATL::CDialogImpl<CSigninProgressDialog>
    , public CRequestGetUserReceiver
    , public CRequestAttachReceiver
{
public:
    enum { IDD = IDD_SIGNIN_PROGRESS };
    static constexpr UINT_PTR kPollTimerId = 0x4718;
    static constexpr UINT kPollIntervalMilliseconds = 5000;
    static constexpr int kMaxPollAttempts = 20;
    static constexpr int kResultTimeout = 32000;
    static constexpr int kResultGetUserFailed = 4;

    explicit CSigninProgressDialog(const ATL::CStringW& loginToken);
    virtual ~CSigninProgressDialog();

    BEGIN_MSG_MAP(CSigninProgressDialog)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
        {
            if (ProcessAttachMessage(uMsg, wParam, lParam, lResult))
                return TRUE;
            if (ProcessGetUserMessage(uMsg, wParam, lParam, lResult))
                return TRUE;
        }
    END_MSG_MAP()

protected:
    virtual void OnAttachDone(bool success) override;
    virtual void OnGetUserDone(bool success, bool networkError) override;

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnTimer(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCancel(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);

    void PositionBottomRight();

    CRequestAttach m_attachRequest;
    CRequestGetUser m_getUserRequest;
    ATL::CStringW m_loginToken;
    bool m_requestInFlight;
    int m_attempts;
};

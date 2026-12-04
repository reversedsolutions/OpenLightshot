#pragma once

#include <atlbase.h>
#include <atlwin.h>
#include <atlstr.h>

#include "PrintscreenUploader.h"
#include "resource.h"

constexpr UINT WM_UPLOAD_PROGRESS     = WM_USER + 0x65;
constexpr UINT WM_UPLOAD_INDETERMINATE = WM_USER + 0x66;
constexpr UINT WM_UPLOAD_SUCCESS      = WM_USER + 0x67;
constexpr UINT WM_UPLOAD_FAILED       = WM_USER + 0x68;
constexpr UINT WM_UPLOAD_FINISHED     = WM_USER + 0x69;

constexpr UINT_PTR kCancelTimerId = 0x471A;

class CProgressDialog : public ATL::CDialogImpl<CProgressDialog>
{
public:
    enum { IDD = IDD_PROGRESS_DIALOG };

    CProgressDialog(
        ATL::CStringW imagePath,
        int shareTarget,
        int width,
        int height,
        ATL::CStringW thumbnailPath);
    virtual ~CProgressDialog();

    BEGIN_MSG_MAP(CProgressDialog)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_TIMER, OnTimer)
        MESSAGE_HANDLER(WM_UPLOAD_PROGRESS, OnUploadProgress)
        MESSAGE_HANDLER(WM_UPLOAD_INDETERMINATE, OnUploadIndeterminate)
        MESSAGE_HANDLER(WM_UPLOAD_SUCCESS, OnUploadSuccess)
        MESSAGE_HANDLER(WM_UPLOAD_FAILED, OnUploadFailed)
        MESSAGE_HANDLER(WM_UPLOAD_FINISHED, OnUploadFinished)
        COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
        COMMAND_ID_HANDLER(IDC_COPY_BUTTON, OnCopy)
        COMMAND_ID_HANDLER(IDC_OPEN_BUTTON, OnOpen)
    END_MSG_MAP()

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnTimer(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnUploadProgress(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnUploadIndeterminate(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnUploadSuccess(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnUploadFailed(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnUploadFinished(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCancel(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnCopy(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);
    LRESULT OnOpen(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);

    void LayoutControls();
    void CopyUrlToClipboard();
    void HandleNormalUploadSuccess(ATL::CStringW shareUrl);
    void HandleGoogleSearchSuccess(ATL::CStringW imageUrl);
    void HandleSocialShareSuccess(ATL::CStringW shareUrl, ATL::CStringW imageUrl);

    ATL::CStringW m_imagePath;
    int m_shareTarget = 0;
    int m_width = 0;
    int m_height = 0;
    ATL::CStringW m_thumbnailPath;
    BOOL m_cancelling = FALSE;
    BOOL m_completed = FALSE;
    CUploadWorker m_worker;
};

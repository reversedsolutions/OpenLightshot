#pragma once

#include <atlbase.h>
#include <atlwin.h>
#include <shellapi.h>
#include <atlapp.h>
#include <atlctrls.h>
#include <atlctrlx.h>
#include <atlddx.h>

#include "resource.h"

class CAboutDialog
    : public ATL::CDialogImpl<CAboutDialog>
    , public WTL::CWinDataExchange<CAboutDialog>
{
public:
    enum { IDD = IDD_ABOUT };

    CAboutDialog();
    ~CAboutDialog();

    BEGIN_DDX_MAP(CAboutDialog)
        DDX_CONTROL(IDC_ABOUT_TERMS, m_linkTerms)
        DDX_CONTROL(IDC_ABOUT_WEBSITE, m_linkWebsite)
    END_DDX_MAP()

    BEGIN_MSG_MAP(CAboutDialog)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnControlColorStatic)
        COMMAND_ID_HANDLER(IDOK, OnCloseCommand)
        COMMAND_ID_HANDLER(IDCANCEL, OnCloseCommand)
    END_MSG_MAP()

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnControlColorStatic(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCloseCommand(WORD notifyCode, WORD controlId, HWND controlWindowHandle, BOOL& handled);

    HFONT m_fontNormal;
    HFONT m_fontMedium;
    HFONT m_fontTitle;
    HBRUSH m_brushWhite;
    WTL::CHyperLink m_linkTerms;
    WTL::CHyperLink m_linkWebsite;
    HWND m_titleStaticHandle;
    HWND m_versionStaticHandle;
    HWND m_copyrightStaticHandle;
    HWND m_logoStaticHandle;
};

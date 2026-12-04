#pragma once

#include <atlbase.h>
#include <atlwin.h>
#include <windows.h>

#include "interface/Controls.h"
#include "GdiPlusHelpers.h"
#include "resource.h"

class CMainDialog;

template <typename T>
class CMyToolbar : public ATL::CDialogImpl<T>
{
public:
    int GetToolbarWidth() const { return m_width; }
    int GetToolbarHeight() const { return m_height; }

protected:
    int m_width = 0;
    int m_height = 0;
    CMainDialog* m_mainDialog = nullptr;
};

class CEditToolbar : public CMyToolbar<CEditToolbar>
{
public:
    enum { IDD = IDD_EDIT_TOOLBAR };

    explicit CEditToolbar(CMainDialog* mainDialog);
    virtual ~CEditToolbar();

    BEGIN_MSG_MAP(CEditToolbar)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_COMMAND, OnCommand)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        REFLECT_NOTIFICATIONS()
    END_MSG_MAP()

    void UncheckAllTools();

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCommand(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSetCursor(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnEraseBackground(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnPaint(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    CGdiPlusBitmapResource m_backgroundBitmap;
    HDC m_memoryDeviceContext = nullptr;
    HBITMAP m_memoryBitmapHandle = nullptr;
    HGDIOBJ m_oldBitmapHandle = nullptr;
    CSkilledButton* m_buttonPen = nullptr;
    CSkilledButton* m_buttonLine = nullptr;
    CSkilledButton* m_buttonArrow = nullptr;
    CSkilledButton* m_buttonRectangle = nullptr;
    CSkilledButton* m_buttonMarker = nullptr;
    CSkilledButton* m_buttonText = nullptr;
    CSkilledButton* m_buttonUndo = nullptr;
    CSkilledColorButton* m_buttonColor = nullptr;
    int m_buttonWidth = 20;
    int m_buttonHeight = 20;
    int m_scale = 1;
};

class CScreenshotToolbar : public CMyToolbar<CScreenshotToolbar>
{
public:
    enum { IDD = IDD_SCREENSHOT_TOOLBAR };

    explicit CScreenshotToolbar(CMainDialog* mainDialog);
    virtual ~CScreenshotToolbar();

    BEGIN_MSG_MAP(CScreenshotToolbar)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_COMMAND, OnCommand)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        REFLECT_NOTIFICATIONS()
    END_MSG_MAP()

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCommand(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSetCursor(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnEraseBackground(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnPaint(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    CSkilledButton* m_buttonClose = nullptr;
    CSkilledButton* m_buttonSave = nullptr;
    CSkilledButton* m_buttonCopy = nullptr;
    CSkilledButton* m_buttonUpload = nullptr;
    CSkilledButton* m_buttonPrint = nullptr;
    CSkilledButton* m_buttonGoogle = nullptr;
    CSkilledButton* m_buttonShare = nullptr;
    CGdiPlusBitmapResource m_backgroundBitmap;
    HDC m_memoryDeviceContext = nullptr;
    HBITMAP m_memoryBitmapHandle = nullptr;
    HGDIOBJ m_oldBitmapHandle = nullptr;
    int m_buttonWidth = 24;
    int m_buttonHeight = 20;
    int m_scale = 1;
};

class CShareToolbar : public CMyToolbar<CShareToolbar>
{
public:
    enum { IDD = IDD_SHARE_TOOLBAR };

    explicit CShareToolbar(CMainDialog* mainDialog);
    virtual ~CShareToolbar();

    BEGIN_MSG_MAP(CShareToolbar)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_COMMAND, OnCommand)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        REFLECT_NOTIFICATIONS()
    END_MSG_MAP()

    void SetArrowAtBottom(bool atBottom);

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCommand(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSetCursor(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnEraseBackground(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnPaint(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    CSkilledButton* m_buttonTwitter = nullptr;
    CSkilledButton* m_buttonFacebook = nullptr;
    CSkilledButton* m_buttonVk = nullptr;
    CSkilledButton* m_buttonPinterest = nullptr;
    CGdiPlusBitmapResource m_backgroundTopArrow;
    CGdiPlusBitmapResource m_backgroundBottomArrow;
    HDC m_memoryDeviceContext = nullptr;
    HBITMAP m_memoryBitmapHandle = nullptr;
    HGDIOBJ m_oldBitmapHandle = nullptr;
    int m_buttonWidth = 16;
    int m_buttonHeight = 16;
    int m_scale = 1;
    bool m_arrowAtBottom = false;
};

#pragma once

#include <atlbase.h>
#include <atlapp.h>
#include <atlwin.h>
#include <atlctrls.h>
#include <atlframe.h>
#include <atldlgs.h>
#include <atlstr.h>
#include <windows.h>

#include "GdiPlusHelpers.h"

class CMainDialog;

class CCustomColorDialog : public WTL::CColorDialog
{
public:
    CCustomColorDialog(COLORREF initialColor, int anchorX, int anchorY, HWND parentWindowHandle);

    BEGIN_MSG_MAP(CCustomColorDialog)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        CHAIN_MSG_MAP(WTL::CColorDialog)
    END_MSG_MAP()

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    int m_anchorX;
    int m_anchorY;
};

class CCustomEdit : public ATL::CWindowImpl<CCustomEdit, WTL::CEdit>
{
public:
    explicit CCustomEdit(CMainDialog* mainDialog);
    virtual ~CCustomEdit();

    DECLARE_WND_SUPERCLASS(nullptr, L"EDIT")

    BEGIN_MSG_MAP(CCustomEdit)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        MESSAGE_HANDLER(OCM_COMMAND, OnReflectedCommand)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
        MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLeftButtonDown)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnLeftButtonUp)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
    END_MSG_MAP()

    void CreateEditControl();
    void SetFontSize(int pixelSize);
    int GetFontSize() const { return m_fontSize; }
    void SetTextColorValue(COLORREF color);
    void UpdateEditSize();
    RECT MeasureTextRectangle(ATL::CStringW text);

private:
    void RebuildFont();
    void RebuildCaret();

    LRESULT OnEraseBackground(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnReflectedCommand(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnKeyDown(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnMouseWheel(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnLeftButtonDown(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnLeftButtonUp(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnMouseMove(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSetCursor(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    CMainDialog* m_mainDialog;
    int m_fontSize;
    int m_lineHeight;
    HFONT m_fontHandle;
    HBITMAP m_caretBitmapHandle;
    bool m_dragging;
    int m_dragStartWindowX;
    int m_dragStartWindowY;
    int m_dragStartScreenX;
    int m_dragStartScreenY;
    HPEN m_borderPenHandle;
    int m_borderHitWidth;
};

class CSelectAreaTooltip
{
public:
    explicit CSelectAreaTooltip(HWND ownerWindowHandle);
    ~CSelectAreaTooltip();

    void ShowAtCursor();
    void MoveToClientPosition(int x, int y);
    void Hide();

private:
    TOOLINFOW m_toolInfo;
    HWND m_tooltipWindowHandle;
    HWND m_ownerWindowHandle;
};

class CSkilledButton
    : public ATL::CWindowImpl<CSkilledButton, WTL::CButton>
    , public WTL::COwnerDraw<CSkilledButton>
{
public:
    CSkilledButton(
        CMainDialog* mainDialog,
        UINT resourceNormal,
        UINT resourcePressed,
        UINT resourceHover,
        LPCWSTR resourceType,
        int width,
        int height);
    virtual ~CSkilledButton();

    BEGIN_MSG_MAP(CSkilledButton)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_MOUSELEAVE, OnMouseLeave)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        CHAIN_MSG_MAP_ALT(WTL::COwnerDraw<CSkilledButton>, 1)
        DEFAULT_REFLECTION_HANDLER()
    END_MSG_MAP()

    virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct);
    void SetTooltipText(ATL::CStringW text);
    void SetChecked(bool checked) { m_checked = checked; }
    bool IsChecked() const { return m_checked; }

protected:
    void CopyBackgroundFromMainDialog();
    void DrawButtonBitmap(LPDRAWITEMSTRUCT lpDrawItemStruct);

    LRESULT OnMouseMove(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnMouseLeave(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnEraseBackground(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    int m_width;
    int m_height;
    UINT m_resourceNormal;
    UINT m_resourcePressed;
    UINT m_resourceHover;
    HWND m_tooltipHandle;
    bool m_hovered;
    bool m_checked;
    CGdiPlusBitmapResource m_bitmapNormal;
    CGdiPlusBitmapResource m_bitmapPressed;
    CGdiPlusBitmapResource m_bitmapHover;
    CMainDialog* m_mainDialog;
    HDC m_memoryDeviceContext;
    HBITMAP m_memoryBitmapHandle;
    HGDIOBJ m_oldBitmapHandle;
};

class CSkilledColorButton : public CSkilledButton
{
public:
    CSkilledColorButton(
        CMainDialog* mainDialog,
        UINT resourceId,
        LPCWSTR resourceType,
        int width,
        int height);
    virtual ~CSkilledColorButton() {}

    virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct) override;
};

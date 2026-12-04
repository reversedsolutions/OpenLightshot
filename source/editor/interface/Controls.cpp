#include "interface/Controls.h"
#include "LightshotGlobals.h"
#include "MainDialog.h"

#include <commctrl.h>

CCustomColorDialog::CCustomColorDialog(COLORREF initialColor, int anchorX, int anchorY, HWND parentWindowHandle)
    : WTL::CColorDialog(initialColor, CC_FULLOPEN, parentWindowHandle)
    , m_anchorX(anchorX)
    , m_anchorY(anchorY)
{
}

LRESULT CCustomColorDialog::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& handled)
{
    RECT dialogRectangle = {};
    ::GetWindowRect(m_hWnd, &dialogRectangle);

    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    int dialogWidth = dialogRectangle.right - dialogRectangle.left;
    int dialogHeight = dialogRectangle.bottom - dialogRectangle.top;

    int x = m_anchorX - dialogWidth - 5;
    if (x < virtualScreenRectangle.left) x = virtualScreenRectangle.left;

    int y = m_anchorY - dialogHeight - 5;
    if (y < virtualScreenRectangle.top) y = virtualScreenRectangle.top;

    ::SetWindowPos(m_hWnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    handled = FALSE;
    return 0;
}

CCustomEdit::CCustomEdit(CMainDialog* mainDialog)
    : m_mainDialog(mainDialog)
    , m_fontSize(20)
    , m_lineHeight(0)
    , m_fontHandle(nullptr)
    , m_caretBitmapHandle(nullptr)
    , m_dragging(false)
    , m_dragStartWindowX(0)
    , m_dragStartWindowY(0)
    , m_dragStartScreenX(0)
    , m_dragStartScreenY(0)
    , m_borderPenHandle(nullptr)
    , m_borderHitWidth(4)
{
    m_borderPenHandle = ::CreatePen(PS_DOT, 1, RGB(0, 0, 0));
    m_borderHitWidth = ScaleByDpiX(4);
}

CCustomEdit::~CCustomEdit()
{
    if (m_borderPenHandle) ::DeleteObject(m_borderPenHandle);
    if (m_fontHandle) ::DeleteObject(m_fontHandle);
    if (m_caretBitmapHandle) ::DeleteObject(m_caretBitmapHandle);
}

void CCustomEdit::CreateEditControl()
{
    if (!m_mainDialog || !::IsWindow(m_mainDialog->m_hWnd))
    {
        return;
    }

    Create(
        m_mainDialog->m_hWnd,
        rcDefault,
        nullptr,
        WS_CHILD | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN,
        WS_EX_TRANSPARENT | WS_EX_NOPARENTNOTIFY);

    if (::IsWindow(m_hWnd))
    {
        if (!m_fontHandle) RebuildFont();
        if (!m_caretBitmapHandle) RebuildCaret();
        ::SendMessageW(m_hWnd, WM_SETFONT, reinterpret_cast<WPARAM>(m_fontHandle), TRUE);
        ::CreateCaret(m_hWnd, m_caretBitmapHandle, 0, 0);
        ::ShowCaret(m_hWnd);
        ::SendMessageW(m_hWnd, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    }
}

void CCustomEdit::SetFontSize(int pixelSize)
{
    if (m_fontSize != pixelSize)
    {
        m_fontSize = pixelSize;
        RebuildFont();
        RebuildCaret();
        RECT rcSample = MeasureTextRectangle(L"gM");
        m_lineHeight = rcSample.bottom - rcSample.top;
        UpdateEditSize();
    }
}

void CCustomEdit::SetTextColorValue(COLORREF color)
{
    if (m_mainDialog != nullptr)
    {
        m_mainDialog->SetEditTextColor(color);
    }
}

void CCustomEdit::RebuildFont()
{
    if (m_fontHandle != nullptr)
    {
        ::DeleteObject(m_fontHandle);
        m_fontHandle = nullptr;
    }
    m_fontHandle = ::CreateFontW(
        -m_fontSize, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Calibri");
    if (::IsWindow(m_hWnd))
    {
        ::SendMessageW(m_hWnd, WM_SETFONT, reinterpret_cast<WPARAM>(m_fontHandle), TRUE);
    }
}

void CCustomEdit::RebuildCaret()
{
    if (m_caretBitmapHandle != nullptr)
    {
        ::DeleteObject(m_caretBitmapHandle);
        m_caretBitmapHandle = nullptr;
    }

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    UINT bitsPerPixel = static_cast<UINT>(::GetDeviceCaps(screenDeviceContext, BITSPIXEL));
    m_caretBitmapHandle = ::CreateBitmap(1, m_fontSize, 1, bitsPerPixel, nullptr);

    HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HGDIOBJ oldObject = ::SelectObject(memoryDeviceContext, m_caretBitmapHandle);
    HBRUSH brushHandle = ::CreateSolidBrush(RGB(128, 128, 128));
    RECT rectangle = { 0, 0, 1, m_fontSize };
    ::FillRect(memoryDeviceContext, &rectangle, brushHandle);
    ::SelectObject(memoryDeviceContext, oldObject);
    ::DeleteObject(brushHandle);
    ::DeleteDC(memoryDeviceContext);
    ::ReleaseDC(nullptr, screenDeviceContext);

    if (::IsWindow(m_hWnd))
    {
        ::CreateCaret(m_hWnd, m_caretBitmapHandle, 0, 0);
        ::ShowCaret(m_hWnd);
    }
}

RECT CCustomEdit::MeasureTextRectangle(ATL::CStringW text)
{
    RECT rectangle = { 0, 0, 100, 100 };
    if (text.IsEmpty() && ::IsWindow(m_hWnd))
    {
        int length = ::GetWindowTextLengthW(m_hWnd);
        if (length > 0)
        {
            ::GetWindowTextW(m_hWnd, text.GetBuffer(length + 1), length + 1);
            text.ReleaseBuffer();
        }
        ::SendMessageW(m_hWnd, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&rectangle));
    }

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HGDIOBJ oldObject = ::SelectObject(memoryDeviceContext, m_fontHandle);
    ::DrawTextW(memoryDeviceContext, text.GetString(), text.GetLength(), &rectangle, DT_CALCRECT);
    ::SelectObject(memoryDeviceContext, oldObject);
    ::DeleteDC(memoryDeviceContext);
    ::ReleaseDC(nullptr, screenDeviceContext);
    return rectangle;
}

void CCustomEdit::UpdateEditSize()
{
    if (!::IsWindow(m_hWnd))
    {
        return;
    }

    RECT windowRectangle = {};
    ::GetWindowRect(m_hWnd, &windowRectangle);
    RECT textRectangle = MeasureTextRectangle(L"");

    int newRight = windowRectangle.left + (textRectangle.right - textRectangle.left) + m_fontSize;
    int newBottom = (textRectangle.bottom == textRectangle.top)
        ? (windowRectangle.top + (m_lineHeight + 2) * 2)
        : (windowRectangle.top + 4 + m_lineHeight + (textRectangle.bottom - textRectangle.top));

    if (newRight != windowRectangle.right || newBottom != windowRectangle.bottom)
    {
        ::SetWindowPos(
            m_hWnd,
            nullptr,
            0,
            0,
            newRight - windowRectangle.left,
            newBottom - windowRectangle.top,
            SWP_NOMOVE | SWP_NOZORDER);
    }
}

LRESULT CCustomEdit::OnEraseBackground(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    if (!m_mainDialog) return 0;

    HDC hDC = reinterpret_cast<HDC>(wParam);
    RECT windowRectangle = {};
    ::GetWindowRect(m_hWnd, &windowRectangle);
    ::ScreenToClient(m_mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.left));
    ::ScreenToClient(m_mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.right));

    int w = windowRectangle.right - windowRectangle.left;
    int h = windowRectangle.bottom - windowRectangle.top;
    ::BitBlt(hDC, 0, 0, w, h, m_mainDialog->GetCompositeDeviceContext(), windowRectangle.left, windowRectangle.top, SRCCOPY);

    HGDIOBJ hOldPen = ::SelectObject(hDC, m_borderPenHandle);
    HGDIOBJ hOldBrush = ::SelectObject(hDC, ::GetStockObject(NULL_BRUSH));
    ::Rectangle(hDC, 0, 0, w, h);
    ::SelectObject(hDC, hOldBrush);
    ::SelectObject(hDC, hOldPen);
    return 1;
}

LRESULT CCustomEdit::OnReflectedCommand(UINT , WPARAM wParam, LPARAM lParam, BOOL& )
{
    WORD code = HIWORD(wParam);
    if (code == EN_UPDATE)
    {
        UpdateEditSize();
        ::InvalidateRect(reinterpret_cast<HWND>(lParam), nullptr, TRUE);
    }
    else if (code == EN_SETFOCUS)
    {
        RebuildCaret();
    }
    return 0;
}

LRESULT CCustomEdit::OnKeyDown(UINT , WPARAM wParam, LPARAM , BOOL& handled)
{
    bool control = (::GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (::GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

    if (control && !shift && m_mainDialog)
    {
        if (wParam == 'Z') m_mainDialog->ActionUndo();
        else if (wParam == VK_ADD) m_mainDialog->ActionIncreaseBrush();
        else if (wParam == VK_SUBTRACT) m_mainDialog->ActionDecreaseBrush();
    }
    else if (!control && !shift && wParam == VK_ESCAPE && m_mainDialog)
    {
        ::PostMessageW(m_mainDialog->m_hWnd, WM_KEYDOWN, VK_ESCAPE, 0);
    }

    handled = FALSE;
    return 0;
}

LRESULT CCustomEdit::OnMouseWheel(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    short delta = GET_WHEEL_DELTA_WPARAM(wParam);
    if (m_mainDialog)
    {
        if (delta < 0) m_mainDialog->ActionIncreaseBrush();
        else if (delta > 0) m_mainDialog->ActionDecreaseBrush();
    }
    return 0;
}

LRESULT CCustomEdit::OnLeftButtonDown(UINT , WPARAM , LPARAM lParam, BOOL& handled)
{
    int x = static_cast<short>(LOWORD(lParam));
    int y = static_cast<short>(HIWORD(lParam));

    RECT windowRectangle = {};
    ::GetWindowRect(m_hWnd, &windowRectangle);
    int w = windowRectangle.right - windowRectangle.left;
    int h = windowRectangle.bottom - windowRectangle.top;

    if (x >= m_borderHitWidth && y >= m_borderHitWidth &&
        x <= w - m_borderHitWidth - 1 && y <= h - m_borderHitWidth - 1)
    {
        handled = FALSE;
        return 0;
    }

    if (m_mainDialog) m_mainDialog->ShowToolbars(false);
    ::SetCapture(m_hWnd);
    m_dragStartWindowX = windowRectangle.left;
    m_dragStartWindowY = windowRectangle.top;
    m_dragging = true;

    POINT point = { x, y };
    ::ClientToScreen(m_hWnd, &point);
    m_dragStartScreenX = point.x;
    m_dragStartScreenY = point.y;
    return 0;
}

LRESULT CCustomEdit::OnLeftButtonUp(UINT , WPARAM , LPARAM , BOOL& handled)
{
    if (!m_dragging)
    {
        handled = FALSE;
        return 0;
    }
    m_dragging = false;
    ::ReleaseCapture();
    if (m_mainDialog) m_mainDialog->ShowToolbars(true);
    return 0;
}

LRESULT CCustomEdit::OnMouseMove(UINT , WPARAM , LPARAM lParam, BOOL& handled)
{
    if (!m_dragging)
    {
        handled = FALSE;
        return 0;
    }

    POINT point = { static_cast<short>(LOWORD(lParam)), static_cast<short>(HIWORD(lParam)) };
    ::ClientToScreen(m_hWnd, &point);

    POINT newPosition = {
        m_dragStartWindowX + (point.x - m_dragStartScreenX),
        m_dragStartWindowY + (point.y - m_dragStartScreenY)
    };

    if (m_mainDialog)
    {
        ::ScreenToClient(m_mainDialog->m_hWnd, &newPosition);
        ::SetWindowPos(m_hWnd, nullptr, newPosition.x, newPosition.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOREDRAW);
        ::InvalidateRect(m_mainDialog->m_hWnd, nullptr, FALSE);
        ::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_FRAME);
    }
    return 0;
}

LRESULT CCustomEdit::OnSetCursor(UINT , WPARAM , LPARAM , BOOL& )
{
    POINT point = {};
    ::GetCursorPos(&point);
    ::ScreenToClient(m_hWnd, &point);

    RECT windowRectangle = {};
    ::GetWindowRect(m_hWnd, &windowRectangle);
    int w = windowRectangle.right - windowRectangle.left;
    int h = windowRectangle.bottom - windowRectangle.top;

    LPCWSTR cursorId = IDC_IBEAM;
    if (point.x < m_borderHitWidth || point.y < m_borderHitWidth ||
        point.x > w - m_borderHitWidth - 1 || point.y > h - m_borderHitWidth - 1)
    {
        cursorId = IDC_SIZEALL;
    }
    ::SetCursor(::LoadCursorW(nullptr, cursorId));
    return 1;
}

CSelectAreaTooltip::CSelectAreaTooltip(HWND ownerWindowHandle)
    : m_toolInfo{}
    , m_tooltipWindowHandle(nullptr)
    , m_ownerWindowHandle(ownerWindowHandle)
{
    HMODULE moduleHandle = lightshot_globals::GetModuleHandleSelf();
    m_tooltipWindowHandle = ::CreateWindowExW(
        0,
        TOOLTIPS_CLASSW,
        nullptr,
        WS_POPUP | TTS_NOPREFIX,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        m_ownerWindowHandle,
        nullptr,
        moduleHandle,
        nullptr);

    m_toolInfo.cbSize = IsWindowsVistaOrGreater() ? sizeof(TOOLINFOW) : TTTOOLINFOW_V2_SIZE;
    m_toolInfo.uFlags = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
    m_toolInfo.hwnd = m_ownerWindowHandle;
    m_toolInfo.uId = reinterpret_cast<UINT_PTR>(this);
    m_toolInfo.hinst = moduleHandle;

    ATL::CStringW text = lightshot_globals::GetLocalizer().GetString(
        L"[[screenshot_plugin.tooltip]]",
        L"Select area");
    m_toolInfo.lpszText = const_cast<LPWSTR>(text.GetString());
    ::SetRectEmpty(&m_toolInfo.rect);

    ::SendMessageW(m_tooltipWindowHandle, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&m_toolInfo));
}

CSelectAreaTooltip::~CSelectAreaTooltip()
{
    if (::IsWindow(m_tooltipWindowHandle))
    {
        ::DestroyWindow(m_tooltipWindowHandle);
        m_tooltipWindowHandle = nullptr;
    }
}

void CSelectAreaTooltip::ShowAtCursor()
{
    if (!::IsWindow(m_tooltipWindowHandle)) return;
    POINT point = {};
    ::GetCursorPos(&point);
    ::SendMessageW(m_tooltipWindowHandle, TTM_TRACKPOSITION, 0, MAKELPARAM(point.x, point.y + 32));
    ::SendMessageW(m_tooltipWindowHandle, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&m_toolInfo));
    ::SetWindowPos(m_tooltipWindowHandle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void CSelectAreaTooltip::MoveToClientPosition(int x, int y)
{
    if (!::IsWindow(m_tooltipWindowHandle)) return;
    POINT point = { x, y };
    ::ClientToScreen(m_ownerWindowHandle, &point);
    ::SendMessageW(m_tooltipWindowHandle, TTM_TRACKPOSITION, 0, MAKELPARAM(point.x, point.y + 32));
}

void CSelectAreaTooltip::Hide()
{
    if (::IsWindow(m_tooltipWindowHandle))
    {
        ::SendMessageW(m_tooltipWindowHandle, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&m_toolInfo));
    }
}

CSkilledButton::CSkilledButton(
    CMainDialog* mainDialog,
    UINT resourceNormal,
    UINT resourcePressed,
    UINT resourceHover,
    LPCWSTR resourceType,
    int width,
    int height)
    : m_width(width)
    , m_height(height)
    , m_resourceNormal(resourceNormal)
    , m_resourcePressed(resourcePressed)
    , m_resourceHover(resourceHover)
    , m_tooltipHandle(nullptr)
    , m_hovered(false)
    , m_checked(false)
    , m_mainDialog(mainDialog)
    , m_memoryDeviceContext(nullptr)
    , m_memoryBitmapHandle(nullptr)
    , m_oldBitmapHandle(nullptr)
{
    HMODULE moduleHandle = lightshot_globals::GetModuleHandleSelf();
    m_bitmapHover.Load(resourceHover, resourceType, moduleHandle);
    m_bitmapPressed.Load(resourcePressed, resourceType, moduleHandle);
    m_bitmapNormal.Load(resourceNormal, resourceType, moduleHandle);

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    m_memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    m_memoryBitmapHandle = ::CreateCompatibleBitmap(screenDeviceContext, m_width, m_height);
    m_oldBitmapHandle = ::SelectObject(m_memoryDeviceContext, m_memoryBitmapHandle);
    ::ReleaseDC(nullptr, screenDeviceContext);
}

CSkilledButton::~CSkilledButton()
{
    if (::IsWindow(m_tooltipHandle))
    {
        ::DestroyWindow(m_tooltipHandle);
        m_tooltipHandle = nullptr;
    }
    if (m_memoryDeviceContext)
    {
        if (m_oldBitmapHandle) ::SelectObject(m_memoryDeviceContext, m_oldBitmapHandle);
        ::DeleteDC(m_memoryDeviceContext);
        m_memoryDeviceContext = nullptr;
    }
    if (m_memoryBitmapHandle)
    {
        ::DeleteObject(m_memoryBitmapHandle);
        m_memoryBitmapHandle = nullptr;
    }
}

LRESULT CSkilledButton::OnMouseMove(UINT , WPARAM , LPARAM , BOOL& )
{
    if (!m_hovered)
    {
        ::InvalidateRect(m_hWnd, nullptr, FALSE);
    }
    m_hovered = true;
    TRACKMOUSEEVENT trackMouseEvent = {};
    trackMouseEvent.cbSize = sizeof(trackMouseEvent);
    trackMouseEvent.dwFlags = TME_LEAVE;
    trackMouseEvent.hwndTrack = m_hWnd;
    trackMouseEvent.dwHoverTime = HOVER_DEFAULT;
    ::TrackMouseEvent(&trackMouseEvent);
    return 0;
}

LRESULT CSkilledButton::OnMouseLeave(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
    m_hovered = false;
    ::InvalidateRect(m_hWnd, nullptr, FALSE);
    return 0;
}

LRESULT CSkilledButton::OnEraseBackground(UINT , WPARAM , LPARAM , BOOL& )
{
    return 1;
}

void CSkilledButton::CopyBackgroundFromMainDialog()
{
    if (!m_mainDialog || !::IsWindow(m_hWnd)) return;
    RECT windowRectangle = {};
    ::GetWindowRect(m_hWnd, &windowRectangle);
    ::ScreenToClient(m_mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.left));
    ::ScreenToClient(m_mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.right));
    ::BitBlt(m_memoryDeviceContext, 0, 0, m_width, m_height, m_mainDialog->GetCompositeDeviceContext(), windowRectangle.left, windowRectangle.top, SRCCOPY);
}

void CSkilledButton::DrawButtonBitmap(LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    Gdiplus::Graphics graphics(m_memoryDeviceContext);
    Gdiplus::Bitmap* bitmapPointer = nullptr;
    if ((lpDrawItemStruct->itemState & ODS_SELECTED) != 0)
    {
        bitmapPointer = m_bitmapPressed.GetBitmap();
    }
    else if (m_hovered || m_checked)
    {
        bitmapPointer = m_bitmapHover.GetBitmap();
    }
    else
    {
        bitmapPointer = m_bitmapNormal.GetBitmap();
    }

    if (bitmapPointer != nullptr)
    {
        graphics.DrawImage(bitmapPointer, 0, 0, m_width, m_height);
    }
}

void CSkilledButton::DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    CopyBackgroundFromMainDialog();
    DrawButtonBitmap(lpDrawItemStruct);
    ::BitBlt(lpDrawItemStruct->hDC, 0, 0, m_width, m_height, m_memoryDeviceContext, 0, 0, SRCCOPY);
}

void CSkilledButton::SetTooltipText(ATL::CStringW text)
{
    if (::IsWindow(m_tooltipHandle))
    {
        ::DestroyWindow(m_tooltipHandle);
        m_tooltipHandle = nullptr;
    }

    HMODULE moduleHandle = lightshot_globals::GetModuleHandleSelf();
    m_tooltipHandle = ::CreateWindowExW(
        WS_EX_TOPMOST,
        TOOLTIPS_CLASSW,
        nullptr,
        WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        m_hWnd,
        nullptr,
        moduleHandle,
        nullptr);

    TOOLINFOW toolInfo = {};
    toolInfo.cbSize = IsWindowsVistaOrGreater() ? sizeof(TOOLINFOW) : TTTOOLINFOW_V2_SIZE;
    toolInfo.uFlags = TTF_SUBCLASS | TTF_IDISHWND;
    toolInfo.hwnd = ::GetParent(m_hWnd);
    toolInfo.uId = reinterpret_cast<UINT_PTR>(m_hWnd);
    toolInfo.hinst = moduleHandle;
    toolInfo.lpszText = const_cast<LPWSTR>(text.GetString());

    ::SendMessageW(m_tooltipHandle, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&toolInfo));
    ::SendMessageW(m_tooltipHandle, TTM_SETMAXTIPWIDTH, 0, 300);
    ::SendMessageW(m_tooltipHandle, TTM_ACTIVATE, TRUE, 0);
}

CSkilledColorButton::CSkilledColorButton(
    CMainDialog* mainDialog,
    UINT resourceId,
    LPCWSTR resourceType,
    int width,
    int height)
    : CSkilledButton(mainDialog, resourceId, resourceId, resourceId, resourceType, width, height)
{
}

void CSkilledColorButton::DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    COLORREF color = m_mainDialog ? m_mainDialog->GetDrawManager().GetCurrentColor() : RGB(255, 0, 0);
    HBRUSH brushHandle = ::CreateSolidBrush(color);
    RECT rectangle = { 0, 0, m_width, m_height };
    ::FillRect(m_memoryDeviceContext, &rectangle, brushHandle);
    ::DeleteObject(brushHandle);

    DrawButtonBitmap(lpDrawItemStruct);
    ::BitBlt(lpDrawItemStruct->hDC, 0, 0, m_width, m_height, m_memoryDeviceContext, 0, 0, SRCCOPY);
}

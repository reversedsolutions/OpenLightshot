#include "interface/Toolbars.h"
#include "LightshotGlobals.h"
#include "MainDialog.h"
#include "UploaderLibrary.h"

namespace
{

void PaintToolbarWithCompositeBackground(
    HWND hWnd,
    CMainDialog* mainDialog,
    HDC memoryDeviceContext,
    Gdiplus::Bitmap* pBgBitmap,
    int width,
    int height)
{
    RECT windowRectangle = {};
    ::GetWindowRect(hWnd, &windowRectangle);
    if (mainDialog && ::IsWindow(mainDialog->m_hWnd))
    {
        ::ScreenToClient(mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.left));
        ::ScreenToClient(mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.right));
        ::BitBlt(memoryDeviceContext, 0, 0, width, height, mainDialog->GetCompositeDeviceContext(), windowRectangle.left, windowRectangle.top, SRCCOPY);
    }

    if (pBgBitmap != nullptr)
    {
        Gdiplus::Graphics graphics(memoryDeviceContext);
        graphics.DrawImage(pBgBitmap, 0, 0, width, height);
    }

    PAINTSTRUCT paintStruct = {};
    HDC hDC = ::BeginPaint(hWnd, &paintStruct);
    ::BitBlt(hDC, 0, 0, width, height, memoryDeviceContext, 0, 0, SRCCOPY);
    ::EndPaint(hWnd, &paintStruct);
}

}

CEditToolbar::CEditToolbar(CMainDialog* mainDialog)
{
    m_mainDialog = mainDialog;
    HMODULE moduleHandle = lightshot_globals::GetModuleHandleSelf();

    UINT bgResId = 0;
    if (!IsHighDpiScreen())
    {
        m_scale = 1;
        m_buttonWidth = 20;
        m_buttonHeight = 20;
        m_buttonPen    = new CSkilledButton(mainDialog, 0x9C, 0x9B, 0x9A, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonLine   = new CSkilledButton(mainDialog, 0x9F, 0x9E, 0x9D, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonArrow  = new CSkilledButton(mainDialog, 0xA2, 0xA1, 0xA0, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonRectangle   = new CSkilledButton(mainDialog, 0xA5, 0xA4, 0xA3, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonMarker = new CSkilledButton(mainDialog, 0xA8, 0xA7, 0xA6, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonText   = new CSkilledButton(mainDialog, 0xAB, 0xAA, 0xA9, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonColor  = new CSkilledColorButton(mainDialog, 0xAF, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonUndo   = new CSkilledButton(mainDialog, 0xAE, 0xAD, 0xAC, L"PNG", m_buttonWidth, m_buttonHeight);
        bgResId = 0x99;
    }
    else
    {
        m_scale = 2;
        m_buttonWidth = 40;
        m_buttonHeight = 40;
        m_buttonPen    = new CSkilledButton(mainDialog, 0xCA, 0xC9, 0xC8, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonLine   = new CSkilledButton(mainDialog, 0xCD, 0xCC, 0xCB, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonArrow  = new CSkilledButton(mainDialog, 0xD0, 0xCF, 0xCE, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonRectangle   = new CSkilledButton(mainDialog, 0xD3, 0xD2, 0xD1, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonMarker = new CSkilledButton(mainDialog, 0xD6, 0xD5, 0xD4, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonText   = new CSkilledButton(mainDialog, 0xD9, 0xD8, 0xD7, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonColor  = new CSkilledColorButton(mainDialog, 0xDD, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonUndo   = new CSkilledButton(mainDialog, 0xDC, 0xDB, 0xDA, L"PNG", m_buttonWidth, m_buttonHeight);
        bgResId = 0xDE;
    }

    m_backgroundBitmap.Load(bgResId, L"PNG", moduleHandle);

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    m_memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    m_memoryBitmapHandle = ::CreateCompatibleBitmap(screenDeviceContext, m_scale * 29, m_scale * 204);
    m_oldBitmapHandle = ::SelectObject(m_memoryDeviceContext, m_memoryBitmapHandle);
    ::ReleaseDC(nullptr, screenDeviceContext);
}

CEditToolbar::~CEditToolbar()
{
    delete m_buttonPen;
    delete m_buttonLine;
    delete m_buttonArrow;
    delete m_buttonRectangle;
    delete m_buttonMarker;
    delete m_buttonText;
    delete m_buttonUndo;
    delete m_buttonColor;
    if (m_memoryDeviceContext)
    {
        if (m_oldBitmapHandle) ::SelectObject(m_memoryDeviceContext, m_oldBitmapHandle);
        ::DeleteDC(m_memoryDeviceContext);
    }
    if (m_memoryBitmapHandle) ::DeleteObject(m_memoryBitmapHandle);
}

void CEditToolbar::UncheckAllTools()
{
    if (m_buttonPen)    m_buttonPen->SetChecked(false);
    if (m_buttonLine)   m_buttonLine->SetChecked(false);
    if (m_buttonArrow)  m_buttonArrow->SetChecked(false);
    if (m_buttonRectangle)   m_buttonRectangle->SetChecked(false);
    if (m_buttonMarker) m_buttonMarker->SetChecked(false);
    if (m_buttonText)   m_buttonText->SetChecked(false);
}

LRESULT CEditToolbar::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetWindowLongW(m_hWnd, GWL_STYLE, WS_CHILD | WS_CLIPSIBLINGS);
    auto& localizer = lightshot_globals::GetLocalizer();

    int x = m_scale * 4;
    int y = m_scale * 9;

    auto initializeButton = [&](CSkilledButton* button, UINT controlId, ATL::CStringW tooltip, int gapAfter) {
        button->SubclassWindow(::GetDlgItem(m_hWnd, controlId));
        button->SetTooltipText(tooltip);
        ::MoveWindow(button->m_hWnd, x, y, m_buttonWidth, m_buttonHeight, TRUE);
        y += m_buttonHeight + m_scale * gapAfter;
    };

    initializeButton(m_buttonPen,    IDC_BUTTON_PEN,    localizer.GetString(L"[[screenshot_plugin.edit_pencil]]", L"Pen"),    4);
    initializeButton(m_buttonLine,   IDC_BUTTON_LINE,   localizer.GetString(L"[[screenshot_plugin.edit_line]]",   L"Line"),   4);
    initializeButton(m_buttonArrow,  IDC_BUTTON_ARROW,  localizer.GetString(L"[[screenshot_plugin.edit_arrow]]",  L"Arrow"),  4);
    initializeButton(m_buttonRectangle,   IDC_BUTTON_RECTANGLE,   localizer.GetString(L"[[screenshot_plugin.edit_rect]]",   L"Rect"),   4);
    initializeButton(m_buttonMarker, IDC_BUTTON_MARKER, localizer.GetString(L"[[screenshot_plugin.edit_marker]]", L"Marker"), 4);
    initializeButton(m_buttonText,   IDC_BUTTON_TEXT,   localizer.GetString(L"[[screenshot_plugin.edit_text]]",   L"Text"),   4);
    initializeButton(m_buttonColor,  IDC_BUTTON_COLOR,  localizer.GetString(L"[[screenshot_plugin.edit_color]]",  L"Color"),  6);
    initializeButton(m_buttonUndo,   IDC_BUTTON_UNDO,   localizer.GetString(L"[[screenshot_plugin.edit_undo]]",   L"Undo") + L" (Ctrl+Z)", 0);

    m_width = m_scale * 29;
    m_height = m_scale * 204;
    return 0;
}

LRESULT CEditToolbar::OnCommand(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    auto toggleTool = [&](CSkilledButton* button, DrawToolType tool) {
        bool wasChecked = button->IsChecked();
        UncheckAllTools();
        if (!wasChecked)
        {
            if (m_mainDialog) m_mainDialog->ActionSelectTool(tool);
            button->SetChecked(true);
        }
        else
        {
            if (m_mainDialog) m_mainDialog->ActionSelectTool(DRAW_TOOL_NONE);
        }
    };

    switch (LOWORD(wParam))
    {
    case IDC_BUTTON_PEN:    toggleTool(m_buttonPen,    DRAW_TOOL_PENCIL); break;
    case IDC_BUTTON_LINE:   toggleTool(m_buttonLine,   DRAW_TOOL_LINE);   break;
    case IDC_BUTTON_ARROW:  toggleTool(m_buttonArrow,  DRAW_TOOL_ARROW);  break;
    case IDC_BUTTON_RECTANGLE:   toggleTool(m_buttonRectangle,   DRAW_TOOL_RECTANGLE);   break;
    case IDC_BUTTON_MARKER: toggleTool(m_buttonMarker, DRAW_TOOL_MARKER); break;
    case IDC_BUTTON_TEXT:   toggleTool(m_buttonText,   DRAW_TOOL_TEXT);   break;
    case IDC_BUTTON_UNDO:   if (m_mainDialog) m_mainDialog->ActionUndo(); break;
    case IDC_BUTTON_COLOR:  if (m_mainDialog) m_mainDialog->ActionPickColor(); break;
    default: break;
    }

    ::RedrawWindow(m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    return 0;
}

LRESULT CEditToolbar::OnSetCursor(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
    return 0;
}

LRESULT CEditToolbar::OnEraseBackground(UINT , WPARAM , LPARAM , BOOL& )
{
    return 1;
}

LRESULT CEditToolbar::OnPaint(UINT , WPARAM , LPARAM , BOOL& )
{
    PaintToolbarWithCompositeBackground(m_hWnd, m_mainDialog, m_memoryDeviceContext, m_backgroundBitmap.GetBitmap(), m_width, m_height);
    return 0;
}

CScreenshotToolbar::CScreenshotToolbar(CMainDialog* mainDialog)
{
    m_mainDialog = mainDialog;
    HMODULE moduleHandle = lightshot_globals::GetModuleHandleSelf();

    UINT bgResId = 0;
    if (!IsHighDpiScreen())
    {
        m_scale = 1;
        m_buttonWidth = 24;
        m_buttonHeight = 20;
        m_buttonClose  = new CSkilledButton(mainDialog, 0x75, 0x77, 0x76, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonSave   = new CSkilledButton(mainDialog, 0x81, 0x83, 0x82, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonCopy   = new CSkilledButton(mainDialog, 0x78, 0x7A, 0x79, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonUpload = new CSkilledButton(mainDialog, 0x84, 0x86, 0x85, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonPrint  = new CSkilledButton(mainDialog, 0x7E, 0x80, 0x7F, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonGoogle = new CSkilledButton(mainDialog, 0x90, 0x92, 0x91, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonShare  = new CSkilledButton(mainDialog, 0x7B, 0x7D, 0x7C, L"PNG", m_buttonWidth, m_buttonHeight);
        bgResId = 0x74;
    }
    else
    {
        m_scale = 2;
        m_buttonWidth = 48;
        m_buttonHeight = 40;
        m_buttonClose  = new CSkilledButton(mainDialog, 0xB2, 0xB4, 0xB3, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonSave   = new CSkilledButton(mainDialog, 0xBE, 0xC0, 0xBF, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonCopy   = new CSkilledButton(mainDialog, 0xB5, 0xB7, 0xB6, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonUpload = new CSkilledButton(mainDialog, 0xC1, 0xC3, 0xC2, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonPrint  = new CSkilledButton(mainDialog, 0xBB, 0xBD, 0xBC, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonGoogle = new CSkilledButton(mainDialog, 0xC4, 0xC6, 0xC5, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonShare  = new CSkilledButton(mainDialog, 0xB8, 0xBA, 0xB9, L"PNG", m_buttonWidth, m_buttonHeight);
        bgResId = 0xC7;
    }

    m_backgroundBitmap.Load(bgResId, L"PNG", moduleHandle);

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    m_memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    m_memoryBitmapHandle = ::CreateCompatibleBitmap(screenDeviceContext, m_scale * 204, m_scale * 29);
    m_oldBitmapHandle = ::SelectObject(m_memoryDeviceContext, m_memoryBitmapHandle);
    ::ReleaseDC(nullptr, screenDeviceContext);
}

CScreenshotToolbar::~CScreenshotToolbar()
{
    delete m_buttonClose;
    delete m_buttonSave;
    delete m_buttonCopy;
    delete m_buttonUpload;
    delete m_buttonPrint;
    delete m_buttonGoogle;
    delete m_buttonShare;
    if (m_memoryDeviceContext)
    {
        if (m_oldBitmapHandle) ::SelectObject(m_memoryDeviceContext, m_oldBitmapHandle);
        ::DeleteDC(m_memoryDeviceContext);
    }
    if (m_memoryBitmapHandle) ::DeleteObject(m_memoryBitmapHandle);
}

LRESULT CScreenshotToolbar::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetWindowLongW(m_hWnd, GWL_STYLE, WS_CHILD | WS_CLIPSIBLINGS);
    auto& localizer = lightshot_globals::GetLocalizer();

    int x = m_scale * 5;
    int y = m_scale * 4;

    auto initializeButton = [&](CSkilledButton* button, UINT controlId, ATL::CStringW tooltip, int gapAfter) {
        button->SubclassWindow(::GetDlgItem(m_hWnd, controlId));
        button->SetTooltipText(tooltip);
        ::MoveWindow(button->m_hWnd, x, y, m_buttonWidth, m_buttonHeight, TRUE);
        x += m_buttonWidth + m_scale * gapAfter;
    };

    initializeButton(m_buttonUpload, IDC_BUTTON_UPLOAD, localizer.GetString(L"[[screenshot_plugin.upload]]", L"Upload") + L" (Ctrl+D)", 6);
    initializeButton(m_buttonShare,  IDC_BUTTON_SHARE,  localizer.GetString(L"[[screenshot_plugin.share]]", L"Share on Social Networks"), 2);
    initializeButton(m_buttonGoogle, IDC_BUTTON_GOOGLE, localizer.GetString(L"[[screenshot_plugin.share_googlesearch]]", L"Search for similar images on Google") + L" (Ctrl+G)", 3);
    initializeButton(m_buttonPrint,  IDC_BUTTON_PRINT,  localizer.GetString(L"[[screenshot_plugin.print]]", L"Print") + L" (Ctrl+P)", 4);
    initializeButton(m_buttonCopy,   IDC_BUTTON_COPY,   localizer.GetString(L"[[screenshot_plugin.copy]]", L"Copy") + L" (Ctrl+C)", 5);
    initializeButton(m_buttonSave,   IDC_BUTTON_SAVE,   localizer.GetString(L"[[screenshot_plugin.save]]", L"Save") + L" (Ctrl+S)", 7);
    initializeButton(m_buttonClose,  IDC_BUTTON_CANCEL, localizer.GetString(L"[[screenshot_plugin.close]]", L"Close") + L" (Ctrl+X)", 0);

    m_width = m_scale * 204;
    m_height = m_scale * 29;
    return 0;
}

LRESULT CScreenshotToolbar::OnCommand(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    if (!m_mainDialog) return 0;
    switch (LOWORD(wParam))
    {
    case IDC_BUTTON_SAVE:   m_mainDialog->ActionSave(false); break;
    case IDC_BUTTON_CANCEL: m_mainDialog->ActionCancel(); break;
    case IDC_BUTTON_UPLOAD: m_mainDialog->ActionUpload(SHARE_NONE); break;
    case IDC_BUTTON_COPY:   m_mainDialog->ActionCopy(); break;
    case IDC_BUTTON_PRINT:  m_mainDialog->ActionPrint(); break;
    case IDC_BUTTON_GOOGLE: m_mainDialog->ActionUpload(SHARE_GOOGLE_SEARCH); break;
    case IDC_BUTTON_SHARE:  m_mainDialog->ShowShareToolbar(); break;
    default: break;
    }
    return 0;
}

LRESULT CScreenshotToolbar::OnSetCursor(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
    return 0;
}

LRESULT CScreenshotToolbar::OnEraseBackground(UINT , WPARAM , LPARAM , BOOL& )
{
    return 1;
}

LRESULT CScreenshotToolbar::OnPaint(UINT , WPARAM , LPARAM , BOOL& )
{
    PaintToolbarWithCompositeBackground(m_hWnd, m_mainDialog, m_memoryDeviceContext, m_backgroundBitmap.GetBitmap(), m_width, m_height);
    return 0;
}

CShareToolbar::CShareToolbar(CMainDialog* mainDialog)
{
    m_mainDialog = mainDialog;
    HMODULE moduleHandle = lightshot_globals::GetModuleHandleSelf();

    UINT bgTop = 0;
    UINT bgBot = 0;
    if (!IsHighDpiScreen())
    {
        m_scale = 1;
        m_buttonWidth = 16;
        m_buttonHeight = 16;
        m_buttonTwitter   = new CSkilledButton(mainDialog, 0x8D, 0x8E, 0x8E, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonFacebook  = new CSkilledButton(mainDialog, 0x8A, 0x8B, 0x8B, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonVk        = new CSkilledButton(mainDialog, 0x87, 0x88, 0x88, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonPinterest = new CSkilledButton(mainDialog, 0x93, 0x94, 0x94, L"PNG", m_buttonWidth, m_buttonHeight);
        bgTop = 0xB0;
        bgBot = 0xB1;
    }
    else
    {
        m_scale = 2;
        m_buttonWidth = 32;
        m_buttonHeight = 32;
        m_buttonTwitter   = new CSkilledButton(mainDialog, 0xE3, 0xE4, 0xE4, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonFacebook  = new CSkilledButton(mainDialog, 0xE1, 0xE2, 0xE2, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonVk        = new CSkilledButton(mainDialog, 0xDF, 0xE0, 0xE0, L"PNG", m_buttonWidth, m_buttonHeight);
        m_buttonPinterest = new CSkilledButton(mainDialog, 0xE5, 0xE6, 0xE6, L"PNG", m_buttonWidth, m_buttonHeight);
        bgTop = 0xE7;
        bgBot = 0xE8;
    }

    m_backgroundTopArrow.Load(bgTop, L"PNG", moduleHandle);
    m_backgroundBottomArrow.Load(bgBot, L"PNG", moduleHandle);

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    m_memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    m_memoryBitmapHandle = ::CreateCompatibleBitmap(screenDeviceContext, m_scale * 84, m_scale * 24);
    m_oldBitmapHandle = ::SelectObject(m_memoryDeviceContext, m_memoryBitmapHandle);
    ::ReleaseDC(nullptr, screenDeviceContext);
}

CShareToolbar::~CShareToolbar()
{
    delete m_buttonTwitter;
    delete m_buttonFacebook;
    delete m_buttonVk;
    delete m_buttonPinterest;
    if (m_memoryDeviceContext)
    {
        if (m_oldBitmapHandle) ::SelectObject(m_memoryDeviceContext, m_oldBitmapHandle);
        ::DeleteDC(m_memoryDeviceContext);
    }
    if (m_memoryBitmapHandle) ::DeleteObject(m_memoryBitmapHandle);
}

LRESULT CShareToolbar::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetWindowLongW(m_hWnd, GWL_STYLE, WS_CHILD | WS_CLIPSIBLINGS);
    auto& localizer = lightshot_globals::GetLocalizer();

    int x = m_scale * 4;
    int y = m_scale * 6;

    auto initializeButton = [&](CSkilledButton* button, UINT controlId, ATL::CStringW tooltip) {
        button->SubclassWindow(::GetDlgItem(m_hWnd, controlId));
        button->SetTooltipText(tooltip);
        ::MoveWindow(button->m_hWnd, x, y, m_buttonWidth, m_buttonHeight, TRUE);
        x += m_buttonWidth + m_scale * 4;
    };

    initializeButton(m_buttonTwitter,   IDC_BUTTON_TWITTER,   localizer.GetString(L"[[screenshot_plugin.share_twitter]]",   L"Share on Twitter"));
    initializeButton(m_buttonFacebook,  IDC_BUTTON_FACEBOOK,  localizer.GetString(L"[[screenshot_plugin.share_facebook]]",  L"Share on Facebook"));
    initializeButton(m_buttonVk,        IDC_BUTTON_VK,        localizer.GetString(L"[[screenshot_plugin.share_vk]]",        L"Share on VK"));
    initializeButton(m_buttonPinterest, IDC_BUTTON_PINTEREST, localizer.GetString(L"[[screenshot_plugin.share_pinterest]]", L"Share on Pinterest"));

    m_width = m_scale * 84;
    m_height = m_scale * 24;
    return 0;
}

void CShareToolbar::SetArrowAtBottom(bool atBottom)
{
    m_arrowAtBottom = atBottom;
    int x = m_scale * 4;
    int y = atBottom ? (m_scale * 3) : (m_scale * 6);

    ::MoveWindow(m_buttonTwitter->m_hWnd,   x, y, m_buttonWidth, m_buttonHeight, TRUE); x += m_buttonWidth + m_scale * 4;
    ::MoveWindow(m_buttonFacebook->m_hWnd,  x, y, m_buttonWidth, m_buttonHeight, TRUE); x += m_buttonWidth + m_scale * 4;
    ::MoveWindow(m_buttonVk->m_hWnd,        x, y, m_buttonWidth, m_buttonHeight, TRUE); x += m_buttonWidth + m_scale * 4;
    ::MoveWindow(m_buttonPinterest->m_hWnd, x, y, m_buttonWidth, m_buttonHeight, TRUE);

    m_width = m_scale * 84;
    m_height = m_scale * 24;
}

LRESULT CShareToolbar::OnCommand(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    ::ShowWindow(m_hWnd, SW_HIDE);
    if (!m_mainDialog) return 0;

    switch (LOWORD(wParam))
    {
    case IDC_BUTTON_FACEBOOK:  m_mainDialog->ActionUpload(SHARE_FACEBOOK);  break;
    case IDC_BUTTON_TWITTER:   m_mainDialog->ActionUpload(SHARE_TWITTER);   break;
    case IDC_BUTTON_VK:        m_mainDialog->ActionUpload(SHARE_VK);        break;
    case IDC_BUTTON_PINTEREST: m_mainDialog->ActionUpload(SHARE_PINTEREST); break;
    default: break;
    }
    return 0;
}

LRESULT CShareToolbar::OnSetCursor(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
    return 0;
}

LRESULT CShareToolbar::OnEraseBackground(UINT , WPARAM , LPARAM , BOOL& )
{
    return 1;
}

LRESULT CShareToolbar::OnPaint(UINT , WPARAM , LPARAM , BOOL& )
{
    Gdiplus::Bitmap* backgroundBitmap = m_arrowAtBottom ? m_backgroundBottomArrow.GetBitmap() : m_backgroundTopArrow.GetBitmap();
    PaintToolbarWithCompositeBackground(m_hWnd, m_mainDialog, m_memoryDeviceContext, backgroundBitmap, m_width, m_height);
    return 0;
}

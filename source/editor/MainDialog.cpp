#include "MainDialog.h"
#include "LightshotGlobals.h"
#include "GdiPlusHelpers.h"
#include "CommonUtilities.h"
#include "UploaderLibrary.h"

#include <atldlgs.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <cmath>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

CSelectionRectangle::CSelectionRectangle()
{
    Reset();
}

void CSelectionRectangle::Reset()
{
    ::SetRectEmpty(&m_rectangle);
    ::SetRectEmpty(&m_previousRectangle);
    ::SetRectEmpty(&m_savedToggleRectangle);
    m_hasSelection = false;
    UpdateHandles();
}

void CSelectionRectangle::SetRect(int l, int t, int r, int b)
{
    m_rectangle.left = l;
    m_rectangle.top = t;
    m_rectangle.right = r;
    m_rectangle.bottom = b;
    m_hasSelection = true;
    UpdateHandles();
}

void CSelectionRectangle::UpdateHandles()
{
    int half = ScaleByDpiX(3);
    int middleX = m_rectangle.left + (m_rectangle.right - m_rectangle.left) / 2;
    int middleY = m_rectangle.top + (m_rectangle.bottom - m_rectangle.top) / 2;

    m_handles[HIT_RIGHT]        = { m_rectangle.right - half, middleY - half,          m_rectangle.right + half, middleY + half };
    m_handles[HIT_LEFT]         = { m_rectangle.left - half,  middleY - half,          m_rectangle.left + half,  middleY + half };
    m_handles[HIT_TOP]          = { middleX - half,         m_rectangle.top - half,    middleX + half,         m_rectangle.top + half };
    m_handles[HIT_BOTTOM]       = { middleX - half,         m_rectangle.bottom - half, middleX + half,         m_rectangle.bottom + half };

    m_handles[HIT_TOP_LEFT]     = { m_rectangle.left - half,  m_rectangle.top - half,    m_rectangle.left + half,  m_rectangle.top + half };
    m_handles[HIT_TOP_RIGHT]    = { m_rectangle.right - half, m_rectangle.top - half,    m_rectangle.right + half, m_rectangle.top + half };
    m_handles[HIT_BOTTOM_LEFT]  = { m_rectangle.left - half,  m_rectangle.bottom - half, m_rectangle.left + half,  m_rectangle.bottom + half };
    m_handles[HIT_BOTTOM_RIGHT] = { m_rectangle.right - half, m_rectangle.bottom - half, m_rectangle.right + half, m_rectangle.bottom + half };

    m_handles[HIT_BODY]         = m_rectangle;
}

CSelectionRectangle::HitZone CSelectionRectangle::HitTest(int x, int y) const
{
    POINT point = { x, y };
    for (int i = 0; i < 9; ++i)
    {
        if (::PtInRect(&m_handles[i], point))
        {
            return static_cast<HitZone>(i);
        }
    }
    return HIT_NONE;
}

void CSelectionRectangle::SaveCurrentAsPrevious()
{
    if (m_hasSelection)
    {
        m_previousRectangle = m_rectangle;
    }
}

void CSelectionRectangle::RestorePreviousOrClear()
{
    if (!::IsRectEmpty(&m_previousRectangle))
    {
        m_rectangle = m_previousRectangle;
        m_hasSelection = true;
    }
    else
    {
        ::SetRectEmpty(&m_previousRectangle);
        ::SetRectEmpty(&m_rectangle);
        m_hasSelection = false;
    }
    UpdateHandles();
}

void CSelectionRectangle::ToggleFullscreen(const RECT& clientScreenRectangle)
{
    if (!::EqualRect(&clientScreenRectangle, &m_rectangle))
    {
        if (m_hasSelection)
        {
            m_savedToggleRectangle = m_rectangle;
        }
        m_rectangle = clientScreenRectangle;
        m_hasSelection = true;
        UpdateHandles();
    }
    else if (!::IsRectEmpty(&m_savedToggleRectangle))
    {
        m_rectangle = m_savedToggleRectangle;
        m_hasSelection = true;
        UpdateHandles();
    }
}

void CSelectionRectangle::ResizeDelta(int deltaX, int deltaY, const RECT& bounds)
{
    RECT candidate = { m_rectangle.left, m_rectangle.top, m_rectangle.right + deltaX, m_rectangle.bottom + deltaY };
    if (!::IsRectEmpty(&candidate))
    {
        ::IntersectRect(&candidate, &candidate, &bounds);
        m_rectangle = candidate;
        m_hasSelection = true;
        UpdateHandles();
    }
}

void CSelectionRectangle::MoveDelta(int deltaX, int deltaY, const RECT& bounds)
{
    RECT candidate = m_rectangle;
    ::OffsetRect(&candidate, deltaX, deltaY);
    ::IntersectRect(&candidate, &candidate, &bounds);

    long oldArea = (m_rectangle.bottom - m_rectangle.top) * (m_rectangle.right - m_rectangle.left);
    long newArea = (candidate.bottom - candidate.top) * (candidate.right - candidate.left);
    if (newArea == oldArea)
    {
        m_rectangle = candidate;
        m_hasSelection = true;
        UpdateHandles();
    }
}

ATL::CStringW CSelectionRectangle::FormatSizeText() const
{
    ATL::CStringW text;
    text.Format(L"%dx%d", m_rectangle.right - m_rectangle.left, m_rectangle.bottom - m_rectangle.top);
    return text;
}

CDrawManager::CDrawManager(CMainDialog* mainDialog)
    : m_activeTool(DRAW_TOOL_NONE)
    , m_currentObject(nullptr)
    , m_sizeStep(0)
    , m_penColor(RGB(255, 0, 0))
    , m_markerColor(RGB(255, 255, 0))
    , m_mainDialog(mainDialog)
    , m_customEdit(mainDialog)
    , m_isDrawing(false)
    , m_cursorPen(nullptr)
{
    m_cursorPen = new Gdiplus::Pen(Gdiplus::Color(255, 0, 0, 0), 1.0f);
}

CDrawManager::~CDrawManager()
{
    ClearAll();
    delete m_cursorPen;
    m_cursorPen = nullptr;
}

void CDrawManager::SetActiveTool(DrawToolType tool)
{
    CommitActiveObject();
    m_activeTool = tool;
}

void CDrawManager::CommitActiveObject()
{
    if (m_currentObject != nullptr)
    {
        if (m_currentObject->GetToolType() == DRAW_TOOL_TEXT)
        {
            static_cast<CUserText*>(m_currentObject)->CommitText();
        }
        if (!m_currentObject->IsEmpty())
        {
            m_objects.AddTail(m_currentObject);
        }
        else
        {
            delete m_currentObject;
        }
        m_currentObject = nullptr;
    }
}

void CDrawManager::ClearAll()
{
    CommitActiveObject();
    while (!m_objects.IsEmpty())
    {
        delete m_objects.RemoveHead();
    }
    m_activeTool = DRAW_TOOL_NONE;
}

CDrawObject* CDrawManager::AllocateToolObject()
{
    switch (m_activeTool)
    {
    case DRAW_TOOL_LINE:   return new CLine();
    case DRAW_TOOL_PENCIL: return new CPencil();
    case DRAW_TOOL_ARROW:  return new CArrowLine();
    case DRAW_TOOL_RECTANGLE:   return new CUserRectangle();
    case DRAW_TOOL_MARKER: return new CMarker();
    case DRAW_TOOL_TEXT:
        if (!::IsWindow(m_customEdit.m_hWnd))
        {
            m_customEdit.CreateEditControl();
        }
        return new CUserText(m_mainDialog, &m_customEdit);
    default:
        return nullptr;
    }
}

void CDrawManager::CreateCurrentObject()
{
    if (m_activeTool == DRAW_TOOL_NONE) return;

    delete m_currentObject;
    m_currentObject = AllocateToolObject();
    if (m_currentObject != nullptr && m_currentObject->GetState() != DRAW_STATE_FINISHED)
    {
        COLORREF column = (m_currentObject->GetToolType() == DRAW_TOOL_MARKER) ? m_markerColor : m_penColor;
        m_currentObject->SetStyle(GetBrushPixelSize(), column);
    }
}

RECT CDrawManager::UndoLast()
{
    CommitActiveObject();
    RECT rectangle = {};
    if (!m_objects.IsEmpty())
    {
        CDrawObject* lastObject = m_objects.RemoveTail();
        rectangle = lastObject->GetBounds();
        delete lastObject;
    }
    return rectangle;
}

void CDrawManager::BeginStroke(int x, int y)
{
    m_isDrawing = true;
    CommitActiveObject();
    CreateCurrentObject();
    if (m_currentObject != nullptr)
    {
        m_currentObject->BeginDraw(x, y);
    }
}

RECT CDrawManager::MoveStroke(int x, int y)
{
    RECT rcBefore = {};
    if (m_currentObject != nullptr)
    {
        rcBefore = m_currentObject->GetBounds();
    }
    RECT previousCursorRectangle = GetBrushCursorRectangle();
    ::UnionRect(&rcBefore, &rcBefore, &previousCursorRectangle);

    if (m_currentObject != nullptr)
    {
        m_currentObject->MoveDraw(x, y);
    }

    RECT rcAfter = {};
    if (m_currentObject != nullptr)
    {
        rcAfter = m_currentObject->GetBounds();
    }
    RECT currentCursorRectangle = GetBrushCursorRectangle();
    ::UnionRect(&rcAfter, &rcAfter, &currentCursorRectangle);

    RECT outputRectangle = {};
    ::UnionRect(&outputRectangle, &rcBefore, &rcAfter);
    return outputRectangle;
}

RECT CDrawManager::EndStroke(int x, int y)
{
    RECT rectangle = GetActiveBounds();
    if (m_isDrawing)
    {
        if (m_currentObject != nullptr)
        {
            m_currentObject->EndDraw(x, y);
        }
        m_isDrawing = false;
    }
    return rectangle;
}

void CDrawManager::DrawAll(Gdiplus::Graphics* graphics, bool drawBrushCursor)
{
    if (!graphics) return;
    graphics->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    for (POSITION position = m_objects.GetHeadPosition(); position != nullptr;)
    {
        CDrawObject* drawObject = m_objects.GetNext(position);
        drawObject->Draw(graphics);
    }
    if (m_currentObject != nullptr)
    {
        m_currentObject->Draw(graphics);
    }

    if (drawBrushCursor && m_activeTool != DRAW_TOOL_NONE && m_activeTool != DRAW_TOOL_TEXT && m_mainDialog)
    {
        POINT point = {};
        ::GetCursorPos(&point);
        ::ScreenToClient(m_mainDialog->m_hWnd, &point);
        int fileSize = GetBrushPixelSize();
        int half = fileSize / 2;
        graphics->DrawEllipse(m_cursorPen, point.x - half, point.y - half, fileSize, fileSize);
    }
}

RECT CDrawManager::GetActiveBounds()
{
    RECT rectangle = {};
    if (m_currentObject != nullptr)
    {
        rectangle = m_currentObject->GetBounds();
    }
    RECT cursorRectangle = GetBrushCursorRectangle();
    ::UnionRect(&rectangle, &rectangle, &cursorRectangle);
    return rectangle;
}

RECT CDrawManager::GetAllObjectsBounds()
{
    RECT rectangle = {};
    for (POSITION position = m_objects.GetHeadPosition(); position != nullptr;)
    {
        RECT itemRectangle = m_objects.GetNext(position)->GetBounds();
        ::UnionRect(&rectangle, &rectangle, &itemRectangle);
    }
    if (m_currentObject != nullptr)
    {
        RECT currentRectangle = m_currentObject->GetBounds();
        ::UnionRect(&rectangle, &rectangle, &currentRectangle);
    }
    return rectangle;
}

RECT CDrawManager::GetBrushCursorRectangle()
{
    RECT rectangle = {};
    if (m_activeTool != DRAW_TOOL_NONE && m_activeTool != DRAW_TOOL_TEXT && m_mainDialog)
    {
        POINT point = {};
        ::GetCursorPos(&point);
        ::ScreenToClient(m_mainDialog->m_hWnd, &point);
        int fileSize = GetBrushPixelSize();
        ::SetRect(&rectangle, point.x - fileSize, point.y - fileSize, point.x + fileSize, point.y + fileSize);
    }
    return rectangle;
}

void CDrawManager::PickColor()
{
    if (!m_mainDialog) return;

    m_mainDialog->ShowToolbars(false);
    COLORREF initialColor = GetCurrentColor();

    RECT selection = m_mainDialog->GetSelectionRectangle();
    POINT ptBR = { selection.right, selection.bottom };
    ::ClientToScreen(m_mainDialog->m_hWnd, &ptBR);

    CCustomColorDialog dialog(initialColor, ptBR.x, ptBR.y, m_mainDialog->m_hWnd);
    if (dialog.DoModal(::GetActiveWindow()) == IDOK)
    {
        COLORREF chosen = dialog.GetColor();
        if (m_activeTool == DRAW_TOOL_MARKER)
        {
            m_markerColor = chosen;
        }
        else
        {
            m_penColor = chosen;
        }

        if (m_currentObject != nullptr && m_currentObject->GetState() != DRAW_STATE_FINISHED)
        {
            COLORREF column = (m_currentObject->GetToolType() == DRAW_TOOL_MARKER) ? m_markerColor : m_penColor;
            m_currentObject->SetStyle(GetBrushPixelSize(), column);
        }
    }

    m_mainDialog->ShowToolbars(true);
}

void CDrawManager::IncreaseSize()
{
    if (m_activeTool != DRAW_TOOL_NONE && m_sizeStep < 10)
    {
        ++m_sizeStep;
        if (m_currentObject != nullptr && m_currentObject->GetState() != DRAW_STATE_FINISHED)
        {
            COLORREF column = (m_currentObject->GetToolType() == DRAW_TOOL_MARKER) ? m_markerColor : m_penColor;
            m_currentObject->SetStyle(GetBrushPixelSize(), column);
        }
    }
}

void CDrawManager::DecreaseSize()
{
    if (m_activeTool != DRAW_TOOL_NONE && m_sizeStep > 0)
    {
        --m_sizeStep;
        if (m_currentObject != nullptr && m_currentObject->GetState() != DRAW_STATE_FINISHED)
        {
            COLORREF column = (m_currentObject->GetToolType() == DRAW_TOOL_MARKER) ? m_markerColor : m_penColor;
            m_currentObject->SetStyle(GetBrushPixelSize(), column);
        }
    }
}

int CDrawManager::GetBrushPixelSize() const
{
    switch (m_activeTool)
    {
    case DRAW_TOOL_LINE:
    case DRAW_TOOL_PENCIL:
    case DRAW_TOOL_ARROW:
    case DRAW_TOOL_RECTANGLE:
        return ScaleByDpiX(3) + m_sizeStep * 2;
    case DRAW_TOOL_MARKER:
        return ScaleByDpiX(16) + m_sizeStep * 2;
    case DRAW_TOOL_TEXT:
        return ScaleByDpiX(16) + m_sizeStep * 4;
    default:
        return 0;
    }
}

COLORREF CDrawManager::GetCurrentColor() const
{
    return (m_activeTool == DRAW_TOOL_MARKER) ? m_markerColor : m_penColor;
}

CUploaderLibraryLoader::CUploaderLibraryLoader()
{
    ATL::CStringW dllPath = lightshot::GetModuleDirectory(lightshot_globals::GetModuleHandleSelf());
    ::PathAppendW(dllPath.GetBuffer(MAX_PATH * 4), L"uploader.dll");
    dllPath.ReleaseBuffer();

    if (::PathFileExistsW(dllPath))
    {
        m_moduleHandle = ::LoadLibraryW(dllPath);
        if (m_moduleHandle != nullptr)
        {
            m_setLocaleFunction = reinterpret_cast<SetLocaleStringFunction>(::GetProcAddress(m_moduleHandle, "SetLocaleString"));
            m_uploadFunction = reinterpret_cast<UploadImageFunction>(::GetProcAddress(m_moduleHandle, "UploadImage"));
            m_loaded = (m_setLocaleFunction != nullptr && m_uploadFunction != nullptr);
        }
    }
}

CUploaderLibraryLoader::~CUploaderLibraryLoader()
{
    if (m_moduleHandle != nullptr)
    {
        ::FreeLibrary(m_moduleHandle);
        m_moduleHandle = nullptr;
    }
}

void CUploaderLibraryLoader::SetLocaleString(LPCWSTR localeData)
{
    if (m_setLocaleFunction != nullptr)
    {
        m_setLocaleFunction(localeData);
    }
}

void CUploaderLibraryLoader::UploadImage(
    ATL::CStringW imagePath,
    int shareTarget,
    int width,
    int height,
    ATL::CStringW thumbnailPath)
{
    if (m_uploadFunction != nullptr)
    {
        m_uploadFunction(imagePath, shareTarget, width, height, thumbnailPath);
    }
}

CMainDialog::CMainDialog()
    : m_screenshotToolbar(this)
    , m_editToolbar(this)
    , m_shareToolbar(this)
    , m_drawManager(this)
{
    m_badgeBackgroundBrush = new Gdiplus::SolidBrush(Gdiplus::Color(200, 0, 0, 0));
    m_badgeTextBrush = new Gdiplus::SolidBrush(Gdiplus::Color(255, 222, 222, 222));

    Gdiplus::FontFamily arialFamily(L"Arial");
    if (arialFamily.IsAvailable())
    {
        m_badgeFont = new Gdiplus::Font(&arialFamily, 10.0f);
    }
    else
    {
        m_badgeFont = new Gdiplus::Font(Gdiplus::FontFamily::GenericSansSerif(), 10.0f);
    }
    m_badgeFormat = new Gdiplus::StringFormat();
    m_badgeFormat->SetAlignment(Gdiplus::StringAlignmentNear);

    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    m_sourceDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    m_dimmedDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    m_compositeDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    ::SetBkColor(m_compositeDeviceContext, RGB(0, 0, 0));

    UINT bitsPerPixel = static_cast<UINT>(::GetDeviceCaps(screenDeviceContext, BITSPIXEL));
    m_compositeBitmapHandle = ::CreateBitmap(
        virtualScreenRectangle.right - virtualScreenRectangle.left,
        virtualScreenRectangle.bottom - virtualScreenRectangle.top,
        1,
        bitsPerPixel,
        nullptr);
    m_oldCompositeBitmapHandle = ::SelectObject(m_compositeDeviceContext, m_compositeBitmapHandle);
    RecreateCompositeGraphics();

    m_dashedWhitePenHandle = ::CreatePen(PS_DOT, 1, RGB(255, 255, 255));
    m_solidWhitePenHandle = ::CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
    m_blackBrushHandle = ::CreateSolidBrush(RGB(0, 0, 0));

    ::ReleaseDC(nullptr, screenDeviceContext);
}

CMainDialog::~CMainDialog()
{
    delete m_selectTooltip;
    delete m_compositeGraphics;
    delete m_badgeBackgroundBrush;
    delete m_badgeTextBrush;
    delete m_badgeFont;
    delete m_badgeFormat;

    if (m_compositeDeviceContext)
    {
        if (m_oldCompositeBitmapHandle) ::SelectObject(m_compositeDeviceContext, m_oldCompositeBitmapHandle);
        ::DeleteDC(m_compositeDeviceContext);
    }
    if (m_compositeBitmapHandle) ::DeleteObject(m_compositeBitmapHandle);
    if (m_sourceDeviceContext) ::DeleteDC(m_sourceDeviceContext);
    if (m_dimmedDeviceContext) ::DeleteDC(m_dimmedDeviceContext);
    if (m_dimmedBitmapHandle) ::DeleteObject(m_dimmedBitmapHandle);
    if (m_dashedWhitePenHandle) ::DeleteObject(m_dashedWhitePenHandle);
    if (m_solidWhitePenHandle) ::DeleteObject(m_solidWhitePenHandle);
    if (m_blackBrushHandle) ::DeleteObject(m_blackBrushHandle);
}

void CMainDialog::RecreateCompositeGraphics()
{
    delete m_compositeGraphics;
    m_compositeGraphics = new Gdiplus::Graphics(m_compositeDeviceContext);
    m_compositeGraphics->SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    m_compositeGraphics->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    m_compositeGraphics->SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    m_compositeGraphics->SetCompositingQuality(Gdiplus::CompositingQualityHighQuality);
}

void CMainDialog::SetScreenBitmap(HBITMAP hBitmap)
{
    m_sourceBitmapHandle = hBitmap;
    m_oldSourceBitmapHandle = ::SelectObject(m_sourceDeviceContext, m_sourceBitmapHandle);

    HBITMAP hNewDim = CreateDimmedBitmap(m_sourceBitmapHandle, 0.5f);
    if (m_dimmedBitmapHandle != nullptr && m_dimmedBitmapHandle != hNewDim)
    {
        ::DeleteObject(m_dimmedBitmapHandle);
    }
    m_dimmedBitmapHandle = hNewDim;
    m_oldDimmedBitmapHandle = ::SelectObject(m_dimmedDeviceContext, m_dimmedBitmapHandle);

    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    int virtualWidth = virtualScreenRectangle.right - virtualScreenRectangle.left;
    int virtualHeight = virtualScreenRectangle.bottom - virtualScreenRectangle.top;

    BITMAP bitmapInfo = {};
    int currentWidth = 0;
    int currentHeight = 0;
    if (m_compositeBitmapHandle && ::GetObjectW(m_compositeBitmapHandle, sizeof(bitmapInfo), &bitmapInfo) != 0)
    {
        currentWidth = bitmapInfo.bmWidth;
        currentHeight = bitmapInfo.bmHeight;
    }

    if (virtualWidth != currentWidth || virtualHeight != currentHeight)
    {
        delete m_compositeGraphics;
        m_compositeGraphics = nullptr;
        ::SelectObject(m_compositeDeviceContext, m_oldCompositeBitmapHandle);
        ::DeleteObject(m_compositeBitmapHandle);

        HDC screenDeviceContext = ::GetWindowDC(nullptr);
        UINT bitsPerPixel = static_cast<UINT>(::GetDeviceCaps(screenDeviceContext, BITSPIXEL));
        ::ReleaseDC(nullptr, screenDeviceContext);

        m_compositeBitmapHandle = ::CreateBitmap(virtualWidth, virtualHeight, 1, bitsPerPixel, nullptr);
        m_oldCompositeBitmapHandle = ::SelectObject(m_compositeDeviceContext, m_compositeBitmapHandle);
        RecreateCompositeGraphics();
    }

    m_hasPendingBalloon = false;
    m_pendingBalloonTitle.Empty();
    m_pendingBalloonText.Empty();
    m_pendingBalloonFolder.Empty();

    if (lightshot::RegistryReadDword(L"KeepSelection", 0) == 1)
    {
        RECT rcClient = { 0, 0, virtualWidth, virtualHeight };
        RECT rcUnion = {};
        ::UnionRect(&rcUnion, &rcClient, &m_selection.m_rectangle);
        if (!::EqualRect(&rcUnion, &rcClient))
        {
            m_selection.Reset();
        }
    }
    else
    {
        m_selection.Reset();
    }
}

void CMainDialog::OnSessionFinished()
{
    m_drawManager.ClearAll();
    m_activeHitZone = CSelectionRectangle::HIT_NONE;

    FlushPendingBalloon();

    if (lightshot::RegistryReadDword(L"KeepSelection", 0) != 1)
    {
        m_selection.Reset();
    }

    if (m_sourceDeviceContext && m_oldSourceBitmapHandle) ::SelectObject(m_sourceDeviceContext, m_oldSourceBitmapHandle);
    if (m_dimmedDeviceContext && m_oldDimmedBitmapHandle) ::SelectObject(m_dimmedDeviceContext, m_oldDimmedBitmapHandle);
    if (m_dimmedBitmapHandle)
    {
        ::DeleteObject(m_dimmedBitmapHandle);
        m_dimmedBitmapHandle = nullptr;
    }
}

LRESULT CMainDialog::OnInitDialog(UINT , WPARAM , LPARAM , BOOL& )
{
    m_selectTooltip = new CSelectAreaTooltip(m_hWnd);
    if (!m_selection.m_hasSelection)
    {
        m_selectTooltip->ShowAtCursor();
    }

    ::SetWindowLongW(m_hWnd, GWL_STYLE, WS_POPUP);
    ::SetWindowLongW(m_hWnd, GWL_EXSTYLE, WS_EX_TOPMOST);

    m_virtualScreenRectangle = GetVirtualScreenRectangle();
    ::SetWindowPos(
        m_hWnd,
        nullptr,
        m_virtualScreenRectangle.left,
        m_virtualScreenRectangle.top,
        m_virtualScreenRectangle.right - m_virtualScreenRectangle.left,
        m_virtualScreenRectangle.bottom - m_virtualScreenRectangle.top,
        SWP_SHOWWINDOW);

    ::ShowWindow(m_hWnd, SW_SHOW);
    ::SetWindowPos(m_hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    ::SetForegroundWindow(m_hWnd);
    ::SetFocus(m_hWnd);
    ::UpdateWindow(m_hWnd);

    m_screenshotToolbar.Create(m_hWnd);
    m_editToolbar.Create(m_hWnd);
    m_shareToolbar.Create(m_hWnd);

    if (lightshot::RegistryReadDword(L"KeepSelection", 0) == 1 && m_selection.m_hasSelection)
    {
        ShowToolbars(true);
    }

    return 0;
}

LRESULT CMainDialog::OnEraseBackground(UINT , WPARAM , LPARAM , BOOL& )
{
    return 1;
}

LRESULT CMainDialog::OnDestroy(UINT , WPARAM , LPARAM , BOOL& )
{
    delete m_selectTooltip;
    m_selectTooltip = nullptr;
    return 0;
}

LRESULT CMainDialog::OnPaint(UINT , WPARAM , LPARAM , BOOL& )
{
    RenderCompositeFrame();
    PAINTSTRUCT paintStruct = {};
    HDC hDC = ::BeginPaint(m_hWnd, &paintStruct);
    ::BitBlt(
        hDC,
        paintStruct.rcPaint.left,
        paintStruct.rcPaint.top,
        paintStruct.rcPaint.right - paintStruct.rcPaint.left,
        paintStruct.rcPaint.bottom - paintStruct.rcPaint.top,
        m_compositeDeviceContext,
        paintStruct.rcPaint.left,
        paintStruct.rcPaint.top,
        SRCCOPY);
    ::EndPaint(m_hWnd, &paintStruct);
    return 0;
}

void CMainDialog::RenderCompositeFrame()
{
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    int virtualWidth = virtualScreenRectangle.right - virtualScreenRectangle.left;
    int virtualHeight = virtualScreenRectangle.bottom - virtualScreenRectangle.top;

    if (!m_selection.m_hasSelection)
    {
        ::BitBlt(m_compositeDeviceContext, 0, 0, virtualWidth, virtualHeight, m_dimmedDeviceContext, 0, 0, SRCCOPY);
        m_drawManager.DrawAll(m_compositeGraphics, m_mouseInside);
        return;
    }

    int left = (std::min)(m_selection.m_rectangle.left, m_selection.m_rectangle.right);
    int right = (std::max)(m_selection.m_rectangle.left, m_selection.m_rectangle.right);
    int top = (std::min)(m_selection.m_rectangle.top, m_selection.m_rectangle.bottom);
    int bottom = (std::max)(m_selection.m_rectangle.top, m_selection.m_rectangle.bottom);

    ::BitBlt(m_compositeDeviceContext, 0, 0, virtualWidth, top, m_dimmedDeviceContext, 0, 0, SRCCOPY);
    ::BitBlt(m_compositeDeviceContext, 0, top, left, virtualHeight - top, m_dimmedDeviceContext, 0, top, SRCCOPY);
    ::BitBlt(m_compositeDeviceContext, left, bottom, virtualWidth - left, virtualHeight - bottom, m_dimmedDeviceContext, left, bottom, SRCCOPY);
    ::BitBlt(m_compositeDeviceContext, right, top, virtualWidth - right, bottom - top, m_dimmedDeviceContext, right, top, SRCCOPY);

    RenderSelectionArea();
    RenderDimensionBadge();
}

void CMainDialog::RenderSelectionArea()
{
    const RECT& r = m_selection.m_rectangle;
    ::BitBlt(m_compositeDeviceContext, r.left, r.top, r.right - r.left, r.bottom - r.top, m_sourceDeviceContext, r.left, r.top, SRCCOPY);

    m_drawManager.DrawAll(m_compositeGraphics, m_mouseInside);
    m_compositeGraphics->SetSmoothingMode(Gdiplus::SmoothingModeDefault);

    ::SetBkMode(m_compositeDeviceContext, OPAQUE);
    ::SetBkColor(m_compositeDeviceContext, RGB(0, 0, 0));
    ::SelectObject(m_compositeDeviceContext, m_dashedWhitePenHandle);
    ::SelectObject(m_compositeDeviceContext, ::GetStockObject(NULL_BRUSH));
    ::Rectangle(m_compositeDeviceContext, r.left, r.top, r.right, r.bottom);

    ::SelectObject(m_compositeDeviceContext, m_solidWhitePenHandle);
    ::SelectObject(m_compositeDeviceContext, m_blackBrushHandle);
    for (int i = 0; i < 8; ++i)
    {
        const RECT& h = m_selection.m_handles[i];
        ::Rectangle(m_compositeDeviceContext, h.left, h.top, h.right, h.bottom);
    }
}

void CMainDialog::RenderDimensionBadge()
{
    int margin = ScaleByDpiX(5);
    float padding = static_cast<float>(ScaleByDpiX(2));
    int radius = ScaleByDpiX(4);

    ATL::CStringW sizeString = m_selection.FormatSizeText();
    m_compositeGraphics->SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    Gdiplus::RectF layout(0, 0, 0, 0);
    Gdiplus::RectF measured(0, 0, 0, 0);
    m_compositeGraphics->MeasureString(
        sizeString.GetString(),
        sizeString.GetLength(),
        m_badgeFont,
        layout,
        m_badgeFormat,
        &measured);

    float boxWidth = measured.Width + padding * 2.0f;
    float boxHeight = measured.Height + padding * 2.0f;
    float boxX = static_cast<float>(m_selection.m_rectangle.left);
    float boxY = static_cast<float>(m_selection.m_rectangle.top) - boxHeight - static_cast<float>(margin);

    if (boxY < 0.0f)
    {
        boxX = static_cast<float>(m_selection.m_rectangle.left + margin);
        boxY = static_cast<float>(m_selection.m_rectangle.top + margin);
    }

    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    if (boxX + boxWidth > static_cast<float>(virtualScreenRectangle.right - virtualScreenRectangle.left))
    {
        boxX = static_cast<float>(m_selection.m_rectangle.left - margin) - boxWidth;
        boxY = static_cast<float>(m_selection.m_rectangle.top);
    }

    FillRoundedRectangle(m_compositeGraphics, m_badgeBackgroundBrush, radius, boxX, boxY, boxWidth, boxHeight);

    Gdiplus::PointF textPosition(boxX + padding, boxY + padding);
    m_compositeGraphics->DrawString(
        sizeString.GetString(),
        sizeString.GetLength(),
        m_badgeFont,
        textPosition,
        m_badgeFormat,
        m_badgeTextBrush);

    ::SetRect(
        &m_badgeRectangle,
        static_cast<int>(boxX),
        static_cast<int>(boxY),
        static_cast<int>(boxX + boxWidth),
        static_cast<int>(boxY + boxHeight));
}

void CMainDialog::InvalidateSelectionArea()
{
    RECT rectangle = m_selection.m_rectangle;
    ::InflateRect(&rectangle, 50, 50);
    ::InvalidateRect(m_hWnd, &rectangle, FALSE);

    for (int i = 0; i < 8; ++i)
    {
        RECT h = m_selection.m_handles[i];
        ::InflateRect(&h, 20, 20);
        ::InvalidateRect(m_hWnd, &h, FALSE);
    }

    RECT brush = m_badgeRectangle;
    ::InflateRect(&brush, 50, 50);
    ::InvalidateRect(m_hWnd, &brush, FALSE);
}

void CMainDialog::UpdateCursorForPosition()
{
    static const LPCWSTR kCursors[10] = {
        IDC_SIZEWE,
        IDC_SIZEWE,
        IDC_SIZENS,
        IDC_SIZENS,
        IDC_SIZENWSE,
        IDC_SIZENESW,
        IDC_SIZENESW,
        IDC_SIZENWSE,
        IDC_SIZEALL,
        IDC_ARROW
    };

    LPCWSTR cursorId = IDC_ARROW;
    if (m_drawManager.GetActiveTool() == DRAW_TOOL_NONE && m_selection.m_hasSelection)
    {
        if (m_activeHitZone == CSelectionRectangle::HIT_NONE)
        {
            POINT point = {};
            ::GetCursorPos(&point);
            ::ScreenToClient(m_hWnd, &point);
            cursorId = kCursors[m_selection.HitTest(point.x, point.y)];
        }
        else
        {
            cursorId = kCursors[m_activeHitZone];
        }
    }
    ::SetCursor(::LoadCursorW(nullptr, cursorId));
}

RECT CMainDialog::ComputeEdgeResizeRectangle(int anchorX1, int anchorY1, int anchorX2, int anchorY2, int mouseX, int mouseY)
{
    int l, t, r, b;
    if (anchorX1 == anchorX2)
    {
        l = (anchorX1 < mouseX) ? anchorX1 : mouseX;
        r = (mouseX < anchorX1) ? anchorX1 : mouseX;
        t = (anchorY1 < anchorY2) ? anchorY1 : anchorY2;
        b = (anchorY2 < anchorY1) ? anchorY1 : anchorY2;
    }
    else
    {
        l = (anchorX1 < anchorX2) ? anchorX1 : anchorX2;
        r = (anchorX2 < anchorX1) ? anchorX1 : anchorX2;
        t = (anchorY1 < mouseY) ? anchorY1 : mouseY;
        b = (mouseY < anchorY1) ? anchorY1 : mouseY;
    }
    RECT rectangle = { l, t, r, b };
    return rectangle;
}

LRESULT CMainDialog::OnLeftButtonDown(UINT , WPARAM , LPARAM lParam, BOOL& )
{
    int x = static_cast<short>(LOWORD(lParam));
    int y = static_cast<short>(HIWORD(lParam));

    if (m_selectTooltip) m_selectTooltip->Hide();

    if (m_drawManager.GetActiveTool() != DRAW_TOOL_NONE)
    {
        ShowToolbars(false);
        m_drawManager.BeginStroke(x, y);
        RECT rectangle = m_drawManager.GetActiveBounds();
        if (!::IsRectEmpty(&rectangle))
        {
            ::InflateRect(&rectangle, 100, 100);
            ::InvalidateRect(m_hWnd, &rectangle, FALSE);
        }
        return 0;
    }

    if (m_selection.m_hasSelection)
    {
        m_activeHitZone = m_selection.HitTest(x, y);
    }

    const RECT& r = m_selection.m_rectangle;
    switch (m_activeHitZone)
    {
    case CSelectionRectangle::HIT_RIGHT:
        m_anchorX1 = r.left; m_anchorY1 = r.top; m_anchorX2 = r.left; m_anchorY2 = r.bottom;
        break;
    case CSelectionRectangle::HIT_LEFT:
        m_anchorX1 = r.right; m_anchorY1 = r.top; m_anchorX2 = r.right; m_anchorY2 = r.bottom;
        break;
    case CSelectionRectangle::HIT_TOP:
        m_anchorX1 = r.left; m_anchorY1 = r.bottom; m_anchorX2 = r.right; m_anchorY2 = r.bottom;
        break;
    case CSelectionRectangle::HIT_BOTTOM:
        m_anchorX1 = r.left; m_anchorY1 = r.top; m_anchorX2 = r.right; m_anchorY2 = r.top;
        break;
    case CSelectionRectangle::HIT_TOP_LEFT:
        m_anchorX1 = r.right; m_anchorY1 = r.bottom;
        break;
    case CSelectionRectangle::HIT_TOP_RIGHT:
        m_anchorX1 = r.left; m_anchorY1 = r.bottom;
        break;
    case CSelectionRectangle::HIT_BOTTOM_LEFT:
        m_anchorX1 = r.right; m_anchorY1 = r.top;
        break;
    case CSelectionRectangle::HIT_BOTTOM_RIGHT:
        m_anchorX1 = r.left; m_anchorY1 = r.top;
        break;
    case CSelectionRectangle::HIT_BODY:
        m_dragMarginLeft = x - r.left;
        m_dragMarginTop = y - r.top;
        m_dragMarginRight = r.right - x;
        m_dragMarginBottom = r.bottom - y;
        break;
    default:
        m_controlAutoCopy = (::GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        InvalidateSelectionArea();
        m_selection.SetRect(x, y, x, y);
        m_anchorX1 = x;
        m_anchorY1 = y;
        m_activeHitZone = CSelectionRectangle::HIT_BOTTOM_RIGHT;
        RenderCompositeFrame();
        InvalidateSelectionArea();
        ShowToolbars(false);
        break;
    }

    return 0;
}

LRESULT CMainDialog::OnLeftButtonUp(UINT , WPARAM , LPARAM lParam, BOOL& )
{
    int x = static_cast<short>(LOWORD(lParam));
    int y = static_cast<short>(HIWORD(lParam));
    m_activeHitZone = CSelectionRectangle::HIT_NONE;

    if (m_drawManager.GetActiveTool() != DRAW_TOOL_NONE)
    {
        RECT rectangle = m_drawManager.EndStroke(x, y);
        if (!::IsRectEmpty(&rectangle))
        {
            ::InflateRect(&rectangle, 100, 100);
            ::InvalidateRect(m_hWnd, &rectangle, FALSE);
        }
        ShowToolbars(true);
    }
    else
    {
        if (::IsRectEmpty(&m_selection.m_rectangle))
        {
            InvalidateSelectionArea();
            m_selection.RestorePreviousOrClear();
            RenderCompositeFrame();
            InvalidateSelectionArea();
        }

        if (!::IsRectEmpty(&m_selection.m_rectangle))
        {
            m_selection.SaveCurrentAsPrevious();
            ::UpdateWindow(m_hWnd);
            ShowToolbars(true);
            if (m_controlAutoCopy)
            {
                ActionCopy();
            }
        }
        else
        {
            ShowToolbars(false);
            if (m_selectTooltip) m_selectTooltip->ShowAtCursor();
        }
    }

    ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
    return 0;
}

LRESULT CMainDialog::OnMouseMove(UINT , WPARAM , LPARAM lParam, BOOL& )
{
    int x = static_cast<short>(LOWORD(lParam));
    int y = static_cast<short>(HIWORD(lParam));

    m_mouseInside = true;
    TRACKMOUSEEVENT trackMouseEvent = {};
    trackMouseEvent.cbSize = sizeof(trackMouseEvent);
    trackMouseEvent.dwFlags = TME_LEAVE;
    trackMouseEvent.hwndTrack = m_hWnd;
    trackMouseEvent.dwHoverTime = HOVER_DEFAULT;
    ::TrackMouseEvent(&trackMouseEvent);

    if (m_drawManager.GetActiveTool() != DRAW_TOOL_NONE)
    {
        RECT rectangle = m_drawManager.MoveStroke(x, y);
        if (!::IsRectEmpty(&rectangle))
        {
            ::InflateRect(&rectangle, 100, 100);
            ::InvalidateRect(m_hWnd, &rectangle, FALSE);
        }
        return 0;
    }

    if (m_activeHitZone == CSelectionRectangle::HIT_NONE)
    {
        if (m_selectTooltip) m_selectTooltip->MoveToClientPosition(x, y);
        return 0;
    }

    ShowToolbars(false);
    InvalidateSelectionArea();

    switch (m_activeHitZone)
    {
    case CSelectionRectangle::HIT_RIGHT:
    case CSelectionRectangle::HIT_LEFT:
    case CSelectionRectangle::HIT_TOP:
    case CSelectionRectangle::HIT_BOTTOM:
    {
        RECT rectangle = ComputeEdgeResizeRectangle(m_anchorX1, m_anchorY1, m_anchorX2, m_anchorY2, x, y);
        m_selection.SetRect(rectangle.left, rectangle.top, rectangle.right, rectangle.bottom);
        break;
    }
    case CSelectionRectangle::HIT_TOP_LEFT:
    case CSelectionRectangle::HIT_TOP_RIGHT:
    case CSelectionRectangle::HIT_BOTTOM_LEFT:
    case CSelectionRectangle::HIT_BOTTOM_RIGHT:
    {
        int l = (std::min)(x, m_anchorX1);
        int r = (std::max)(x, m_anchorX1);
        int t = (std::min)(y, m_anchorY1);
        int b = (std::max)(y, m_anchorY1);
        m_selection.SetRect(l, t, r, b);
        break;
    }
    case CSelectionRectangle::HIT_BODY:
    {
        RECT virtualScreenRectangle = GetVirtualScreenRectangle();
        int maximumWidth = virtualScreenRectangle.right - virtualScreenRectangle.left;
        int maximumHeight = virtualScreenRectangle.bottom - virtualScreenRectangle.top;
        auto clampValue = [](int v, int lowValue, int highValue) { return (v < lowValue) ? lowValue : ((v > highValue) ? highValue : v); };
        int l = clampValue(x - m_dragMarginLeft, 0, maximumWidth);
        int t = clampValue(y - m_dragMarginTop, 0, maximumHeight);
        int r = clampValue(x + m_dragMarginRight, 0, maximumWidth);
        int b = clampValue(y + m_dragMarginBottom, 0, maximumHeight);
        m_selection.SetRect(l, t, r, b);
        break;
    }
    default:
        break;
    }

    InvalidateSelectionArea();
    return 0;
}

LRESULT CMainDialog::OnMouseLeave(UINT , WPARAM , LPARAM , BOOL& )
{
    m_mouseInside = false;
    RECT rectangle = m_drawManager.GetActiveBounds();
    if (!::IsRectEmpty(&rectangle))
    {
        ::InflateRect(&rectangle, 100, 100);
        ::InvalidateRect(m_hWnd, &rectangle, FALSE);
    }
    return 0;
}

LRESULT CMainDialog::OnLeftButtonDoubleClick(UINT , WPARAM , LPARAM lParam, BOOL& )
{
    int x = static_cast<short>(LOWORD(lParam));
    int y = static_cast<short>(HIWORD(lParam));

    if (m_drawManager.GetActiveTool() == DRAW_TOOL_NONE)
    {
        POINT point = { x, y };
        if (::PtInRect(&m_selection.m_rectangle, point))
        {
            ActionSelectFullscreen();
        }
    }
    else
    {
        ShowToolbars(false);
        m_drawManager.BeginStroke(x, y);
        RECT rectangle = m_drawManager.GetActiveBounds();
        if (!::IsRectEmpty(&rectangle))
        {
            ::InflateRect(&rectangle, 100, 100);
            ::InvalidateRect(m_hWnd, &rectangle, FALSE);
        }
    }
    return 0;
}

LRESULT CMainDialog::OnMouseWheel(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    short delta = GET_WHEEL_DELTA_WPARAM(wParam);
    if (delta < 0) ActionIncreaseBrush();
    else if (delta > 0) ActionDecreaseBrush();
    return 0;
}

LRESULT CMainDialog::OnSetCursor(UINT , WPARAM , LPARAM , BOOL& )
{
    UpdateCursorForPosition();
    return 1;
}

LRESULT CMainDialog::OnRightButtonUp(UINT , WPARAM , LPARAM lParam, BOOL& )
{
    int x = static_cast<short>(LOWORD(lParam));
    int y = static_cast<short>(HIWORD(lParam));

    auto& localizer = lightshot_globals::GetLocalizer();
    HMENU menuHandle = ::CreatePopupMenu();

    ::AppendMenuW(menuHandle, MF_STRING, ID_CONTEXT_UPLOAD,     localizer.GetString(L"[[screenshot_plugin.upload]]",     L"Upload")          + L"\tCtrl+D");
    ::AppendMenuW(menuHandle, MF_STRING, ID_CONTEXT_PRINT,      localizer.GetString(L"[[screenshot_plugin.print]]",      L"Print")           + L"\tCtrl+P");
    ::AppendMenuW(menuHandle, MF_STRING, ID_CONTEXT_COPY,       localizer.GetString(L"[[screenshot_plugin.copy]]",       L"Copy")            + L"\tCtrl+C");
    ::AppendMenuW(menuHandle, MF_STRING, ID_CONTEXT_SAVE,       localizer.GetString(L"[[screenshot_plugin.save]]",       L"Save")            + L"\tCtrl+S");
    ::AppendMenuW(menuHandle, MF_STRING, ID_CONTEXT_FULLSCREEN, localizer.GetString(L"[[screenshot_plugin.fullscreen]]", L"Fullscreen")      + L"\tCtrl+A");
    ::AppendMenuW(menuHandle, MF_STRING, ID_CONTEXT_CLEAR,      localizer.GetString(L"[[screenshot_plugin.clear]]",      L"Clear selection"));
    ::AppendMenuW(menuHandle, MF_STRING, ID_CONTEXT_CANCEL,     localizer.GetString(L"[[screenshot_plugin.cancel]]",     L"Cancel")          + L"\tEsc");

    if (!m_selection.m_hasSelection)
    {
        ::EnableMenuItem(menuHandle, ID_CONTEXT_SAVE,   MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        ::EnableMenuItem(menuHandle, ID_CONTEXT_COPY,   MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        ::EnableMenuItem(menuHandle, ID_CONTEXT_CLEAR,  MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        ::EnableMenuItem(menuHandle, ID_CONTEXT_PRINT,  MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
        ::EnableMenuItem(menuHandle, ID_CONTEXT_UPLOAD, MF_BYCOMMAND | MF_DISABLED | MF_GRAYED);
    }

    POINT point = { x, y };
    ::ClientToScreen(m_hWnd, &point);
    ::SetForegroundWindow(m_hWnd);
    ::TrackPopupMenu(menuHandle, 0, point.x, point.y, 0, m_hWnd, nullptr);
    ::PostMessageW(m_hWnd, WM_NULL, 0, 0);
    ::DestroyMenu(menuHandle);
    return 0;
}

LRESULT CMainDialog::OnInitMenuPopup(UINT , WPARAM , LPARAM , BOOL& )
{
    ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
    return 0;
}

LRESULT CMainDialog::OnKeyDown(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    bool control = (::GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool shift = (::GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

    if (!shift)
    {
        if (control)
        {
            switch (wParam)
            {
            case 'C':         ActionCopy(); break;
            case 'S':         ActionSave(true); break;
            case 'A':         ActionSelectFullscreen(); break;
            case 'X':         ActionCancel(); break;
            case 'D':         ActionUpload(SHARE_NONE); break;
            case 'P':         ActionPrint(); break;
            case 'Z':         ActionUndo(); break;
            case VK_ADD:      ActionIncreaseBrush(); break;
            case VK_SUBTRACT: ActionDecreaseBrush(); break;
            default: break;
            }
        }
        else
        {
            switch (wParam)
            {
            case VK_UP:     MoveSelectionByArrow(0, -1); break;
            case VK_DOWN:   MoveSelectionByArrow(0, 1); break;
            case VK_LEFT:   MoveSelectionByArrow(-1, 0); break;
            case VK_RIGHT:  MoveSelectionByArrow(1, 0); break;
            case VK_ESCAPE: ActionEscape(); break;
            default: break;
            }
        }
    }
    else if (!control)
    {
        switch (wParam)
        {
        case VK_UP:    ResizeSelectionByArrow(0, -1); break;
        case VK_DOWN:  ResizeSelectionByArrow(0, 1); break;
        case VK_LEFT:  ResizeSelectionByArrow(-1, 0); break;
        case VK_RIGHT: ResizeSelectionByArrow(1, 0); break;
        default: break;
        }
    }

    return 0;
}

LRESULT CMainDialog::OnGetDialogCode(UINT , WPARAM , LPARAM , BOOL& )
{
    return DLGC_WANTALLKEYS;
}

LRESULT CMainDialog::OnCommand(UINT , WPARAM wParam, LPARAM , BOOL& handled)
{
    WORD notify = HIWORD(wParam);
    if (notify == EN_UPDATE || notify == EN_KILLFOCUS || notify == EN_SETFOCUS)
    {
        handled = FALSE;
        return 0;
    }

    switch (LOWORD(wParam))
    {
    case ID_CONTEXT_SAVE:       ActionSave(false); break;
    case ID_CONTEXT_COPY:       ActionCopy(); break;
    case ID_CONTEXT_FULLSCREEN: ActionSelectFullscreen(); break;
    case ID_CONTEXT_CLEAR:      ActionClearSelection(); break;
    case ID_CONTEXT_CANCEL:     ActionCancel(); break;
    case ID_CONTEXT_PRINT:      ActionPrint(); break;
    case ID_CONTEXT_UPLOAD:     ActionUpload(SHARE_NONE); break;
    default: break;
    }
    return 0;
}

LRESULT CMainDialog::OnControlColorEdit(UINT , WPARAM wParam, LPARAM , BOOL& )
{
    HDC hDC = reinterpret_cast<HDC>(wParam);
    ::SetBkMode(hDC, TRANSPARENT);
    ::SetTextColor(hDC, m_editTextColor);
    return reinterpret_cast<LRESULT>(::GetStockObject(NULL_BRUSH));
}

LRESULT CMainDialog::OnDisplayChange(UINT , WPARAM , LPARAM , BOOL& )
{
    RECT currentVirtualScreen = GetVirtualScreenRectangle();
    if (!::EqualRect(&m_virtualScreenRectangle, &currentVirtualScreen))
    {
        ActionCancel();
    }
    return 0;
}

void CMainDialog::ClampToolbarsToMonitors(RECT& screenshotRectangle, RECT& editRectangle)
{
    HRGN hMonRgn = GetAllMonitorsRegion();
    if (hMonRgn == nullptr) return;

    if (!::RectInRegion(hMonRgn, &screenshotRectangle) || !::RectInRegion(hMonRgn, &editRectangle))
    {
        int primaryWidth = ::GetSystemMetrics(SM_CXSCREEN);
        int primaryHeight = ::GetSystemMetrics(SM_CYSCREEN);
        int screenshotWidth = screenshotRectangle.right - screenshotRectangle.left;
        int screenshotHeight = screenshotRectangle.bottom - screenshotRectangle.top;
        int editWidth = editRectangle.right - editRectangle.left;
        int editHeight = editRectangle.bottom - editRectangle.top;

        ::SetRect(&screenshotRectangle, primaryWidth - screenshotWidth, primaryHeight - screenshotHeight, primaryWidth, primaryHeight);
        ::OffsetRect(&screenshotRectangle, -5, -5);

        ::SetRect(&editRectangle, primaryWidth - editWidth, primaryHeight - screenshotHeight - editHeight, primaryWidth, primaryHeight - screenshotHeight);
        ::OffsetRect(&editRectangle, -5, -5);
    }

    ::DeleteObject(hMonRgn);
}

void CMainDialog::PositionToolbars()
{
    if (!::IsWindow(m_screenshotToolbar.m_hWnd) || !::IsWindow(m_editToolbar.m_hWnd))
    {
        return;
    }

    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    int virtualWidth = virtualScreenRectangle.right - virtualScreenRectangle.left;
    int virtualHeight = virtualScreenRectangle.bottom - virtualScreenRectangle.top;
    const RECT& selection = m_selection.m_rectangle;

    int screenshotWidth = m_screenshotToolbar.GetToolbarWidth();
    int screenshotHeight = m_screenshotToolbar.GetToolbarHeight();
    int editWidth = m_editToolbar.GetToolbarWidth();
    int editHeight = m_editToolbar.GetToolbarHeight();

    RECT screenshotToolbarRectangle = {};
    screenshotToolbarRectangle.left = (selection.right - screenshotWidth < 0) ? 0 : (selection.right - screenshotWidth);
    screenshotToolbarRectangle.right = screenshotToolbarRectangle.left + screenshotWidth;
    screenshotToolbarRectangle.top = selection.bottom + 5;
    screenshotToolbarRectangle.bottom = screenshotToolbarRectangle.top + screenshotHeight;

    if (screenshotToolbarRectangle.bottom > virtualHeight)
    {
        screenshotToolbarRectangle.bottom = selection.top - 5;
        screenshotToolbarRectangle.top = screenshotToolbarRectangle.bottom - screenshotHeight;
        if (screenshotToolbarRectangle.top < 0)
        {
            screenshotToolbarRectangle.bottom = selection.bottom - 5;
            screenshotToolbarRectangle.top = screenshotToolbarRectangle.bottom - screenshotHeight;
            screenshotToolbarRectangle.left = selection.right - screenshotWidth - 5;
            if (screenshotToolbarRectangle.left < 0) screenshotToolbarRectangle.left = selection.right + 5;
            screenshotToolbarRectangle.right = screenshotToolbarRectangle.left + screenshotWidth;
        }
    }

    RECT editRectangle = {};
    editRectangle.top = (selection.bottom - editHeight < 0) ? 0 : (selection.bottom - editHeight);
    editRectangle.bottom = editRectangle.top + editHeight;
    editRectangle.left = selection.right + 5;
    editRectangle.right = editRectangle.left + editWidth;

    if (editRectangle.right > virtualWidth)
    {
        editRectangle.left = selection.left - editWidth - 5;
        editRectangle.right = editRectangle.left + editWidth;
        if (editRectangle.left < 0)
        {
            editRectangle.left = selection.right - editWidth - 5;
            editRectangle.right = editRectangle.left + editWidth;
            editRectangle.top = selection.bottom - editHeight - 5;
            if (editRectangle.top < 0) editRectangle.top = 0;
            editRectangle.bottom = editRectangle.top + editHeight;
        }
    }

    RECT rcOverlap = {};
    if (::IntersectRect(&rcOverlap, &screenshotToolbarRectangle, &editRectangle))
    {
        editRectangle.left = screenshotToolbarRectangle.right + 5;
        editRectangle.right = editRectangle.left + editWidth;
        if (editRectangle.right > virtualWidth)
        {
            editRectangle.left = screenshotToolbarRectangle.left - editWidth - 5;
            editRectangle.right = editRectangle.left + editWidth;
        }
        if (::IntersectRect(&rcOverlap, &selection, &editRectangle))
        {
            editRectangle.top = screenshotToolbarRectangle.top;
            editRectangle.bottom = editRectangle.top + editHeight;
            if (::IntersectRect(&rcOverlap, &selection, &editRectangle))
            {
                editRectangle.bottom = screenshotToolbarRectangle.bottom;
                editRectangle.top = editRectangle.bottom - editHeight;
            }
        }
    }

    ::ClientToScreen(m_hWnd, reinterpret_cast<LPPOINT>(&screenshotToolbarRectangle.left));
    ::ClientToScreen(m_hWnd, reinterpret_cast<LPPOINT>(&screenshotToolbarRectangle.right));
    ::ClientToScreen(m_hWnd, reinterpret_cast<LPPOINT>(&editRectangle.left));
    ::ClientToScreen(m_hWnd, reinterpret_cast<LPPOINT>(&editRectangle.right));

    if (::GetSystemMetrics(SM_CMONITORS) > 1)
    {
        ClampToolbarsToMonitors(screenshotToolbarRectangle, editRectangle);
    }

    ::MoveWindow(m_screenshotToolbar.m_hWnd, screenshotToolbarRectangle.left, screenshotToolbarRectangle.top, screenshotToolbarRectangle.right - screenshotToolbarRectangle.left, screenshotToolbarRectangle.bottom - screenshotToolbarRectangle.top, TRUE);
    ::MoveWindow(m_editToolbar.m_hWnd, editRectangle.left, editRectangle.top, editRectangle.right - editRectangle.left, editRectangle.bottom - editRectangle.top, TRUE);
}

void CMainDialog::ShowToolbars(bool show)
{
    if (!::IsWindow(m_screenshotToolbar.m_hWnd) || !::IsWindow(m_editToolbar.m_hWnd))
    {
        return;
    }
    if (show)
    {
        PositionToolbars();
        ::ShowWindow(m_screenshotToolbar.m_hWnd, SW_SHOWNOACTIVATE);
        ::ShowWindow(m_editToolbar.m_hWnd, SW_SHOWNOACTIVATE);
    }
    else
    {
        ::ShowWindow(m_screenshotToolbar.m_hWnd, SW_HIDE);
        ::ShowWindow(m_editToolbar.m_hWnd, SW_HIDE);
        ::ShowWindow(m_shareToolbar.m_hWnd, SW_HIDE);
    }
}

void CMainDialog::ShowShareToolbar()
{
    if (!::IsWindow(m_screenshotToolbar.m_hWnd) || !::IsWindow(m_shareToolbar.m_hWnd))
    {
        return;
    }

    RECT screenshotToolbarRectangle = {};
    ::GetWindowRect(m_screenshotToolbar.m_hWnd, &screenshotToolbarRectangle);

    int w = m_shareToolbar.GetToolbarWidth();
    int h = m_shareToolbar.GetToolbarHeight();

    RECT rcShare = { screenshotToolbarRectangle.left, screenshotToolbarRectangle.bottom, screenshotToolbarRectangle.left + w, screenshotToolbarRectangle.bottom + h };
    ::OffsetRect(&rcShare, 3, 0);
    m_shareToolbar.SetArrowAtBottom(false);

    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    RECT rcInter = {};
    ::IntersectRect(&rcInter, &virtualScreenRectangle, &rcShare);
    HRGN hMonRgn = GetAllMonitorsRegion();

    if (!::RectInRegion(hMonRgn, &rcShare) || !::EqualRect(&rcInter, &rcShare))
    {
        ::SetRect(&rcShare, screenshotToolbarRectangle.left, screenshotToolbarRectangle.top - h, screenshotToolbarRectangle.left + w, screenshotToolbarRectangle.top);
        ::OffsetRect(&rcShare, 3, 0);
        m_shareToolbar.SetArrowAtBottom(true);
    }

    ::MoveWindow(m_shareToolbar.m_hWnd, rcShare.left, rcShare.top, rcShare.right - rcShare.left, rcShare.bottom - rcShare.top, TRUE);
    ::ShowWindow(m_shareToolbar.m_hWnd, SW_SHOWNOACTIVATE);
    if (hMonRgn) ::DeleteObject(hMonRgn);
}

void CMainDialog::ResetEditToolSelection()
{
    m_drawManager.CommitActiveObject();
    m_drawManager.SetActiveTool(DRAW_TOOL_NONE);
    m_editToolbar.UncheckAllTools();
    if (::IsWindow(m_editToolbar.m_hWnd))
    {
        ::RedrawWindow(m_editToolbar.m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    }
}

void CMainDialog::ActionCancel()
{
    ResetEditToolSelection();
    ShowToolbars(false);
    if (::IsWindow(m_hWnd))
    {
        ::EndDialog(m_hWnd, 0);
    }
}

void CMainDialog::ActionSelectFullscreen()
{
    ShowToolbars(false);
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    ::ScreenToClient(m_hWnd, reinterpret_cast<LPPOINT>(&virtualScreenRectangle.left));
    ::ScreenToClient(m_hWnd, reinterpret_cast<LPPOINT>(&virtualScreenRectangle.right));
    m_selection.ToggleFullscreen(virtualScreenRectangle);
    ::InvalidateRect(m_hWnd, nullptr, FALSE);
    ::UpdateWindow(m_hWnd);
    ShowToolbars(true);
}

void CMainDialog::ActionClearSelection()
{
    ResetEditToolSelection();
    InvalidateSelectionArea();
    m_selection.Reset();
    ::SetCursor(::LoadCursorW(nullptr, IDC_ARROW));
    if (m_selectTooltip) m_selectTooltip->ShowAtCursor();
    ShowToolbars(false);
}

void CMainDialog::ResizeSelectionByArrow(int deltaX, int deltaY)
{
    if (!m_selection.m_hasSelection) return;
    ShowToolbars(false);
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    ::ScreenToClient(m_hWnd, reinterpret_cast<LPPOINT>(&virtualScreenRectangle.left));
    ::ScreenToClient(m_hWnd, reinterpret_cast<LPPOINT>(&virtualScreenRectangle.right));
    InvalidateSelectionArea();
    m_selection.ResizeDelta(deltaX, deltaY, virtualScreenRectangle);
    InvalidateSelectionArea();
    ShowToolbars(true);
}

void CMainDialog::MoveSelectionByArrow(int deltaX, int deltaY)
{
    if (!m_selection.m_hasSelection) return;
    ShowToolbars(false);
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    ::ScreenToClient(m_hWnd, reinterpret_cast<LPPOINT>(&virtualScreenRectangle.left));
    ::ScreenToClient(m_hWnd, reinterpret_cast<LPPOINT>(&virtualScreenRectangle.right));
    InvalidateSelectionArea();
    m_selection.MoveDelta(deltaX, deltaY, virtualScreenRectangle);
    InvalidateSelectionArea();
    ShowToolbars(true);
}

HBITMAP CMainDialog::CropRawSelectedBitmap()
{
    const RECT& r = m_selection.m_rectangle;
    int w = r.right - r.left;
    int h = r.bottom - r.top;

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    UINT bitsPerPixel = static_cast<UINT>(::GetDeviceCaps(screenDeviceContext, BITSPIXEL));
    HBITMAP outputBitmapHandle = ::CreateBitmap(w, h, 1, bitsPerPixel, nullptr);
    HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HGDIOBJ oldObject = ::SelectObject(memoryDeviceContext, outputBitmapHandle);
    ::BitBlt(memoryDeviceContext, 0, 0, w, h, m_sourceDeviceContext, r.left, r.top, SRCCOPY);
    ::SelectObject(memoryDeviceContext, oldObject);
    ::DeleteDC(memoryDeviceContext);
    ::ReleaseDC(nullptr, screenDeviceContext);
    return outputBitmapHandle;
}

HBITMAP CMainDialog::RenderSelectedBitmap()
{
    RECT drawBounds = m_drawManager.GetAllObjectsBounds();
    if (::IsRectEmpty(&drawBounds))
    {
        return CropRawSelectedBitmap();
    }

    const RECT& r = m_selection.m_rectangle;
    int selectionWidth = r.right - r.left;
    int selectionHeight = r.bottom - r.top;
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    int virtualWidth = virtualScreenRectangle.right - virtualScreenRectangle.left;
    int virtualHeight = virtualScreenRectangle.bottom - virtualScreenRectangle.top;

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    UINT bitsPerPixel = static_cast<UINT>(::GetDeviceCaps(screenDeviceContext, BITSPIXEL));
    HBITMAP fullBitmapHandle = ::CreateBitmap(virtualWidth, virtualHeight, 1, bitsPerPixel, nullptr);
    HDC fullDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HDC outputDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HGDIOBJ hOldFull = ::SelectObject(fullDeviceContext, fullBitmapHandle);

    RECT rcWhite = { 0, 0, virtualWidth, virtualHeight };
    COLORREF previousBackgroundMode = ::SetBkColor(fullDeviceContext, RGB(255, 255, 255));
    ::ExtTextOutW(fullDeviceContext, 0, 0, ETO_OPAQUE, &rcWhite, nullptr, 0, nullptr);
    ::SetBkColor(fullDeviceContext, previousBackgroundMode);

    ::BitBlt(fullDeviceContext, r.left, r.top, selectionWidth, selectionHeight, m_sourceDeviceContext, r.left, r.top, SRCCOPY);
    {
        Gdiplus::Graphics graphics(fullDeviceContext);
        m_drawManager.DrawAll(&graphics, false);
    }

    HBITMAP outputBitmapHandle = ::CreateBitmap(selectionWidth, selectionHeight, 1, bitsPerPixel, nullptr);
    HGDIOBJ oldOutputObject = ::SelectObject(outputDeviceContext, outputBitmapHandle);
    ::BitBlt(outputDeviceContext, 0, 0, selectionWidth, selectionHeight, fullDeviceContext, r.left, r.top, SRCCOPY);

    ::SelectObject(fullDeviceContext, hOldFull);
    ::SelectObject(outputDeviceContext, oldOutputObject);
    ::DeleteDC(outputDeviceContext);
    ::DeleteDC(fullDeviceContext);
    ::DeleteObject(fullBitmapHandle);
    ::ReleaseDC(nullptr, screenDeviceContext);
    return outputBitmapHandle;
}

void CMainDialog::ActionCopy()
{
    if (!m_selection.m_hasSelection)
    {
        ::MessageBeep(MB_ICONHAND);
        return;
    }

    ResetEditToolSelection();
    if (::OpenClipboard(m_hWnd))
    {
        ::EmptyClipboard();
        HBITMAP bitmapHandle = RenderSelectedBitmap();
        ::SetClipboardData(CF_BITMAP, bitmapHandle);
        ::CloseClipboard();

        if (lightshot::RegistryReadDword(L"ShowBubbles", 1) == 1)
        {
            ATL::CStringW text = lightshot_globals::GetLocalizer().GetString(
                L"[[screenshot_plugin.screenshot_copied_to_clipboard]]",
                L"Screenshot copied to clipboard");
            QueueTrayBalloon(L"Lightshot", text, L"");
        }
        ::EndDialog(m_hWnd, 0);
    }
}

ATL::CStringW CMainDialog::GetExtensionForFormatIndex(int index)
{
    static const LPCWSTR kExtensions[4] = { L"", L".png", L".jpg", L".bmp" };
    if (index >= 0 && index < 4) return kExtensions[index];
    return L".png";
}

ATL::CStringW CMainDialog::BuildDefaultSavePath()
{
    ATL::CStringW dir = lightshot::RegistryReadString(L"LastSavedDir", L"");
    if (dir.IsEmpty())
    {
        wchar_t documentsBuffer[MAX_PATH * 4] = {};
        ::SHGetSpecialFolderPathW(nullptr, documentsBuffer, CSIDL_PERSONAL, TRUE);
        dir = documentsBuffer;
        ::PathAppendW(dir.GetBuffer(MAX_PATH * 4), L"Lightshot");
        dir.ReleaseBuffer();
    }

    if (!::PathFileExistsW(dir))
    {
        ::CreateDirectoryW(dir, nullptr);
    }

    DWORD format = lightshot::RegistryReadDword(L"Format", 1);
    if (format < 1 || format > 3) format = 1;
    ATL::CStringW extension = GetExtensionForFormatIndex(static_cast<int>(format));

    ATL::CStringW fullPath;
    for (int index = 1; index <= 9999; ++index)
    {
        ATL::CStringW name;
        name.Format(L"Screenshot_%d%s", index, extension.GetString());
        ::PathCombineW(fullPath.GetBuffer(MAX_PATH * 2), dir, name);
        fullPath.ReleaseBuffer();
        if (!::PathFileExistsW(fullPath))
        {
            break;
        }
    }
    return fullPath;
}

ATL::CStringW CMainDialog::PromptSaveFilePath(ATL::CStringW defaultPath)
{
    ATL::CStringW initialDirectory = defaultPath;
    ::PathRemoveFileSpecW(initialDirectory.GetBuffer(initialDirectory.GetLength() + 1));
    initialDirectory.ReleaseBuffer();

    DWORD format = lightshot::RegistryReadDword(L"Format", 1);
    if (format < 1 || format > 3) format = 1;

    ATL::CStringW fileName(::PathFindFileNameW(defaultPath));
    static const wchar_t kFilter[] = L"PNG\0*.png\0JPEG\0*.jpg\0BMP\0*.bmp\0\0";

    WTL::CFileDialog dialog(
        FALSE,
        L"",
        fileName,
        OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_EXPLORER,
        kFilter,
        m_hWnd);
    dialog.m_ofn.nFilterIndex = format;
    dialog.m_ofn.lpstrInitialDir = initialDirectory;

    ATL::CStringW result;
    if (dialog.DoModal(::GetActiveWindow()) == IDOK)
    {
        result = dialog.m_szFileName;
        int chosenIndex = static_cast<int>(dialog.m_ofn.nFilterIndex);
        ATL::CStringW extension = GetExtensionForFormatIndex(chosenIndex);
        if (!extension.IsEmpty())
        {
            int position = result.Find(extension);
            if (position != result.GetLength() - extension.GetLength())
            {
                result += extension;
            }
        }

        ATL::CStringW newDirectory = result;
        ::PathRemoveFileSpecW(newDirectory.GetBuffer(newDirectory.GetLength() + 1));
        newDirectory.ReleaseBuffer();
        lightshot::RegistryWriteString(L"LastSavedDir", newDirectory);
        lightshot::RegistryWriteDword(L"Format", static_cast<DWORD>(chosenIndex));
    }
    return result;
}

void CMainDialog::ActionSave(bool instantNoDialog)
{
    if (!m_selection.m_hasSelection)
    {
        ::MessageBeep(MB_ICONHAND);
        return;
    }

    ResetEditToolSelection();
    ATL::CStringW savePath = BuildDefaultSavePath();
    if (!instantNoDialog)
    {
        ShowToolbars(false);
        savePath = PromptSaveFilePath(savePath);
    }

    if (savePath.IsEmpty())
    {
        ShowToolbars(true);
        return;
    }

    static const LPCWSTR kMimeTypes[4] = { L"", L"image/png", L"image/jpeg", L"image/bmp" };
    DWORD format = lightshot::RegistryReadDword(L"Format", 1);
    if (format < 1 || format > 3) format = 1;

    HBITMAP bitmapHandle = RenderSelectedBitmap();
    SaveBitmapUsingSettings(bitmapHandle, savePath, kMimeTypes[format]);
    ::DeleteObject(bitmapHandle);

    ATL::CStringW msg = lightshot_globals::GetLocalizer().GetString(
        L"[[screenshot_plugin.screenshot_saved]]",
        L"Screenshot saved to %filename%. Click here to open in folder.");
    msg.Replace(L"%filename%", ::PathFindFileNameW(savePath));

    if (lightshot::RegistryReadDword(L"ShowBubbles", 1) == 1)
    {
        QueueTrayBalloon(L"Lightshot", msg, savePath);
    }

    if (::IsWindow(m_hWnd))
    {
        ::EndDialog(m_hWnd, 0);
    }
}

void CMainDialog::ActionPrint()
{
    if (!m_selection.m_hasSelection)
    {
        ::MessageBeep(MB_ICONHAND);
        return;
    }

    ResetEditToolSelection();
    const RECT& r = m_selection.m_rectangle;
    int selectionWidth = r.right - r.left;
    int selectionHeight = r.bottom - r.top;

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HBITMAP bitmapHandle = RenderSelectedBitmap();
    HGDIOBJ oldObject = ::SelectObject(memoryDeviceContext, bitmapHandle);

    ShowToolbars(false);

    WTL::CPrintDialogEx dialog(
        PD_ALLPAGES | PD_USEDEVMODECOPIES | PD_NOPAGENUMS | PD_NOSELECTION | PD_RETURNDC,
        m_hWnd);

    if (dialog.DoModal() == S_OK && dialog.m_pdex.dwResultAction == PD_RESULT_PRINT && dialog.m_pdex.hDC != nullptr)
    {
        HDC printerDeviceContext = dialog.m_pdex.hDC;
        double aspect = static_cast<double>(selectionWidth) / static_cast<double>(selectionHeight);

        int physicalWidth = ::GetDeviceCaps(printerDeviceContext, PHYSICALWIDTH);
        int physicalHeight = ::GetDeviceCaps(printerDeviceContext, PHYSICALHEIGHT);
        int offsetX = ::GetDeviceCaps(printerDeviceContext, PHYSICALOFFSETX);
        int offsetY = ::GetDeviceCaps(printerDeviceContext, PHYSICALOFFSETY);

        int destinationWidth = physicalWidth - offsetX * 2;
        int destinationHeight = static_cast<int>(static_cast<double>(destinationWidth) / aspect);
        if (destinationHeight > physicalHeight)
        {
            destinationHeight = physicalHeight - offsetY * 2;
            destinationWidth = static_cast<int>(static_cast<double>(destinationHeight) * aspect);
        }

        DOCINFOW documentInfo = {};
        documentInfo.cbSize = sizeof(documentInfo);
        documentInfo.lpszDocName = L"Screenshot";

        ATL::CStringW outputPath;
        if (dialog.m_pdex.hDevNames != nullptr)
        {
            auto* pDevNames = static_cast<DEVNAMES*>(::GlobalLock(dialog.m_pdex.hDevNames));
            if (pDevNames != nullptr)
            {
                ATL::CStringW deviceName(reinterpret_cast<LPCWSTR>(
                    reinterpret_cast<const BYTE*>(pDevNames) + pDevNames->wDeviceOffset * sizeof(wchar_t)));
                ::GlobalUnlock(dialog.m_pdex.hDevNames);

                if (deviceName == L"Microsoft XPS Document Writer" || deviceName == L"Adobe PDF")
                {
                    bool isXps = (deviceName == L"Microsoft XPS Document Writer");
                    LPCWSTR extension = isXps ? L".xps" : L".pdf";
                    LPCWSTR filter = isXps ? L"XPS Document (*.xps)\0*.xps\0\0" : L"PDF Document (*.pdf)\0*.pdf\0\0";

                    WTL::CFileDialog saveDialog(
                        FALSE,
                        nullptr,
                        nullptr,
                        OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_EXPLORER,
                        filter,
                        m_hWnd);
                    if (saveDialog.DoModal(::GetActiveWindow()) == IDOK)
                    {
                        outputPath = saveDialog.m_szFileName;
                        if (outputPath.Find(extension) != outputPath.GetLength() - static_cast<int>(wcslen(extension)))
                        {
                            outputPath += extension;
                        }
                    }
                    documentInfo.lpszOutput = outputPath.GetString();
                }
            }
        }

        ::StartDocW(printerDeviceContext, &documentInfo);
        ::StartPage(printerDeviceContext);
        ::StretchBlt(printerDeviceContext, offsetX, offsetY, destinationWidth, destinationHeight, memoryDeviceContext, 0, 0, selectionWidth, selectionHeight, SRCCOPY);
        ::EndPage(printerDeviceContext);
        ::EndDoc(printerDeviceContext);
        ::DeleteDC(printerDeviceContext);
        ::EndDialog(m_hWnd, 0);
    }
    else
    {
        ShowToolbars(true);
    }

    ::SelectObject(memoryDeviceContext, oldObject);
    ::DeleteObject(bitmapHandle);
    ::DeleteDC(memoryDeviceContext);
    ::ReleaseDC(nullptr, screenDeviceContext);
}

void CMainDialog::ActionUpload(int shareTarget)
{
    if (!m_selection.m_hasSelection)
    {
        ::MessageBeep(MB_ICONHAND);
        return;
    }

    ResetEditToolSelection();
    if (::IsWindow(m_hWnd))
    {
        ShowToolbars(false);
        ::EndDialog(m_hWnd, 0);
    }

    int selectionWidth = m_selection.m_rectangle.right - m_selection.m_rectangle.left;
    int selectionHeight = m_selection.m_rectangle.bottom - m_selection.m_rectangle.top;

    DWORD uploadFormat = lightshot::RegistryReadDword(L"UploadFormat", 1);
    if (uploadFormat < 1 || uploadFormat > 3) uploadFormat = 1;

    static const LPCWSTR kExtensions[4] = { L"", L".png", L".jpeg", L".bmp" };
    static const LPCWSTR kMimeTypes[4] = { L"", L"image/png", L"image/jpeg", L"image/bmp" };

    ATL::CStringW imagePath = GenerateTemporaryScreenshotPath(kExtensions[uploadFormat]);
    if (!imagePath.IsEmpty())
    {
        HBITMAP bitmapHandle = RenderSelectedBitmap();
        SaveBitmapUsingSettings(bitmapHandle, imagePath, kMimeTypes[uploadFormat]);

        ATL::CStringW thumbnailPath = imagePath + L"_thumb.jpg";
        SaveThumbnailJpeg(bitmapHandle, thumbnailPath, 90, 90);
        ::DeleteObject(bitmapHandle);

        if (m_uploader.IsLoaded())
        {
            m_uploader.SetLocaleString(lightshot_globals::GetLocalizer().GetLocaleData());
            m_uploader.UploadImage(imagePath, shareTarget, selectionWidth, selectionHeight, thumbnailPath);
        }
    }
}

void CMainDialog::InstantSaveFullscreen()
{
    m_selection.SaveCurrentAsPrevious();
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    m_selection.SetRect(0, 0, virtualScreenRectangle.right - virtualScreenRectangle.left, virtualScreenRectangle.bottom - virtualScreenRectangle.top);
    ActionSave(true);
    m_selection.RestorePreviousOrClear();
}

void CMainDialog::InstantUploadFullscreen()
{
    m_selection.SaveCurrentAsPrevious();
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    m_selection.SetRect(0, 0, virtualScreenRectangle.right - virtualScreenRectangle.left, virtualScreenRectangle.bottom - virtualScreenRectangle.top);
    ActionUpload(SHARE_NONE);
    m_selection.RestorePreviousOrClear();
}

void CMainDialog::ActionSelectTool(DrawToolType tool)
{
    m_drawManager.SetActiveTool(tool);
    if (::IsWindow(m_editToolbar.m_hWnd))
    {
        ::RedrawWindow(m_editToolbar.m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    }
}

void CMainDialog::ActionUndo()
{
    RECT rectangle = m_drawManager.UndoLast();
    if (!::IsRectEmpty(&rectangle))
    {
        ::InflateRect(&rectangle, 100, 100);
        ::InvalidateRect(m_hWnd, &rectangle, FALSE);
    }

    if (!m_drawManager.HasObjects())
    {
        RECT cursorRectangle = m_drawManager.GetBrushCursorRectangle();
        ResetEditToolSelection();
        if (!::IsRectEmpty(&cursorRectangle))
        {
            ::InflateRect(&cursorRectangle, 100, 100);
            ::InvalidateRect(m_hWnd, &cursorRectangle, FALSE);
        }
        UpdateCursorForPosition();
    }

    ::UpdateWindow(m_hWnd);
    if (::IsWindow(m_screenshotToolbar.m_hWnd))
    {
        ::RedrawWindow(m_screenshotToolbar.m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    }
    if (::IsWindow(m_editToolbar.m_hWnd))
    {
        ::RedrawWindow(m_editToolbar.m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    }
}

void CMainDialog::ActionPickColor()
{
    m_drawManager.PickColor();
}

void CMainDialog::ActionIncreaseBrush()
{
    m_drawManager.IncreaseSize();
    RECT rectangle = m_drawManager.GetActiveBounds();
    if (!::IsRectEmpty(&rectangle))
    {
        ::InflateRect(&rectangle, 100, 100);
        ::InvalidateRect(m_hWnd, &rectangle, FALSE);
    }
}

void CMainDialog::ActionDecreaseBrush()
{
    m_drawManager.DecreaseSize();
    RECT rectangle = m_drawManager.GetActiveBounds();
    if (!::IsRectEmpty(&rectangle))
    {
        ::InflateRect(&rectangle, 100, 100);
        ::InvalidateRect(m_hWnd, &rectangle, FALSE);
    }
}

void CMainDialog::ActionEscape()
{
    if (m_drawManager.GetActiveTool() != DRAW_TOOL_NONE)
    {
        RECT rectangle = m_drawManager.GetActiveBounds();
        ResetEditToolSelection();
        if (!::IsRectEmpty(&rectangle))
        {
            ::InflateRect(&rectangle, 100, 100);
            ::InvalidateRect(m_hWnd, &rectangle, FALSE);
        }
        return;
    }
    ActionCancel();
}

void CMainDialog::QueueTrayBalloon(ATL::CStringW title, ATL::CStringW text, ATL::CStringW folderPath)
{
    m_hasPendingBalloon = true;
    m_pendingBalloonTitle = title;
    m_pendingBalloonText = text;
    m_pendingBalloonFolder = folderPath;
}

void CMainDialog::FlushPendingBalloon()
{
    if (m_hasPendingBalloon)
    {
        lightshot::SendTrayBalloon(m_hWnd, m_pendingBalloonTitle, m_pendingBalloonText, m_pendingBalloonFolder, L"");
        m_hasPendingBalloon = false;
    }
}

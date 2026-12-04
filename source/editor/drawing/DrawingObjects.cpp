#include "drawing/DrawingObjects.h"
#include "interface/Controls.h"
#include "MainDialog.h"

#include <cmath>
#include <algorithm>

CPenDrawnObject::CPenDrawnObject()
    : m_pen(nullptr)
{
    m_pen = new Gdiplus::Pen(Gdiplus::Color(255, 255, 0, 0), 3.0f);
    m_pen->SetStartCap(Gdiplus::LineCapRound);
    m_pen->SetEndCap(Gdiplus::LineCapRound);
    m_pen->SetLineJoin(Gdiplus::LineJoinRound);
}

CPenDrawnObject::~CPenDrawnObject()
{
    delete m_pen;
    m_pen = nullptr;
}

void CPenDrawnObject::SetStyle(int width, COLORREF color)
{
    m_width = width;
    m_color = color;
    if (m_pen != nullptr)
    {
        m_pen->SetColor(Gdiplus::Color(
            static_cast<BYTE>(m_alpha),
            GetRValue(color),
            GetGValue(color),
            GetBValue(color)));
        m_pen->SetWidth(static_cast<Gdiplus::REAL>(width));
    }
}

void CTwoPointsObject::BeginDraw(int x, int y)
{
    m_x1 = x;
    m_y1 = y;
    m_x2 = x;
    m_y2 = y;
    m_state = DRAW_STATE_DRAWING;
}

void CTwoPointsObject::EndDraw(int x, int y)
{
    m_x2 = x;
    m_y2 = y;
    m_state = DRAW_STATE_FINISHED;
}

void CTwoPointsObject::MoveDraw(int x, int y)
{
    if (m_state == DRAW_STATE_DRAWING)
    {
        m_x2 = x;
        m_y2 = y;
    }
}

RECT CTwoPointsObject::GetBounds()
{
    RECT rectangle = {
        (m_x2 < m_x1) ? m_x2 : m_x1,
        (m_y2 < m_y1) ? m_y2 : m_y1,
        (m_x2 < m_x1) ? m_x1 : m_x2,
        (m_y2 < m_y1) ? m_y1 : m_y2
    };
    ::InflateRect(&rectangle, m_width, m_width);
    return rectangle;
}

bool CTwoPointsObject::IsEmpty()
{
    return (m_x1 == m_x2 && m_y1 == m_y2);
}

CLine::CLine()
{
    m_toolType = DRAW_TOOL_LINE;
}

void CLine::Draw(Gdiplus::Graphics* graphics)
{
    if (graphics != nullptr && m_pen != nullptr)
    {
        graphics->DrawLine(m_pen, m_x1, m_y1, m_x2, m_y2);
    }
}

CArrowLine::CArrowLine()
{
    m_toolType = DRAW_TOOL_ARROW;
    Gdiplus::AdjustableArrowCap arrowCap(5.0f, 3.0f, TRUE);
    if (m_pen != nullptr)
    {
        m_pen->SetCustomEndCap(&arrowCap);
    }
}

void CArrowLine::Draw(Gdiplus::Graphics* graphics)
{
    if (graphics != nullptr && m_pen != nullptr)
    {
        graphics->DrawLine(m_pen, m_x1, m_y1, m_x2, m_y2);
    }
}

CUserRectangle::CUserRectangle()
{
    m_toolType = DRAW_TOOL_RECTANGLE;
}

void CUserRectangle::Draw(Gdiplus::Graphics* graphics)
{
    if (graphics == nullptr || m_pen == nullptr)
    {
        return;
    }
    int left = (m_x1 < m_x2) ? m_x1 : m_x2;
    int right = (m_x1 < m_x2) ? m_x2 : m_x1;
    int top = (m_y1 < m_y2) ? m_y1 : m_y2;
    int bottom = (m_y1 < m_y2) ? m_y2 : m_y1;
    graphics->DrawRectangle(m_pen, left, top, right - left, bottom - top);
}

bool CUserRectangle::IsEmpty()
{
    return (m_x1 == m_x2 || m_y1 == m_y2);
}

void CMultiplePointsObject::BeginDraw(int x, int y)
{
    m_points.clear();
    m_points.emplace_back(x, y);
    m_state = DRAW_STATE_DRAWING;
}

void CMultiplePointsObject::EndDraw(int x, int y)
{
    m_points.emplace_back(x, y);
    m_state = DRAW_STATE_FINISHED;
}

void CMultiplePointsObject::MoveDraw(int x, int y)
{
    if (m_state == DRAW_STATE_DRAWING && !m_points.empty())
    {
        const Gdiplus::Point& last = m_points.back();
        double deltaX = static_cast<double>(last.X - x);
        double deltaY = static_cast<double>(last.Y - y);
        double distance = sqrt(deltaX * deltaX + deltaY * deltaY);
        if (distance >= static_cast<double>(m_width) * 0.125)
        {
            m_points.emplace_back(x, y);
        }
    }
}

RECT CMultiplePointsObject::GetBounds()
{
    RECT rectangle = {};
    if (!m_points.empty())
    {
        int minimumX = m_points[0].X;
        int maximumX = minimumX;
        int minimumY = m_points[0].Y;
        int maximumY = minimumY;
        for (const auto& point : m_points)
        {
            if (point.X < minimumX) minimumX = point.X;
            if (point.X > maximumX) maximumX = point.X;
            if (point.Y < minimumY) minimumY = point.Y;
            if (point.Y > maximumY) maximumY = point.Y;
        }
        rectangle.left = minimumX;
        rectangle.top = minimumY;
        rectangle.right = maximumX;
        rectangle.bottom = maximumY;
    }
    ::InflateRect(&rectangle, m_width, m_width);
    return rectangle;
}

bool CMultiplePointsObject::IsEmpty()
{
    return m_points.empty();
}

CPencil::CPencil()
{
    m_toolType = DRAW_TOOL_PENCIL;
}

void CPencil::Draw(Gdiplus::Graphics* graphics)
{
    if (graphics == nullptr || m_points.empty())
    {
        return;
    }

    if (m_points.size() == 1 ||
        (m_points.size() == 2 && m_points[0].X == m_points[1].X && m_points[0].Y == m_points[1].Y))
    {
        Gdiplus::SolidBrush brush(Gdiplus::Color(
            static_cast<BYTE>(m_alpha),
            GetRValue(m_color),
            GetGValue(m_color),
            GetBValue(m_color)));
        float diameter = static_cast<float>(m_width);
        float radius = diameter * 0.5f;
        graphics->FillEllipse(
            &brush,
            static_cast<float>(m_points[0].X) - radius,
            static_cast<float>(m_points[0].Y) - radius,
            diameter,
            diameter);
    }
    else if (m_pen != nullptr)
    {
        graphics->DrawLines(m_pen, m_points.data(), static_cast<INT>(m_points.size()));
    }
}

CMarker::CMarker()
{
    m_toolType = DRAW_TOOL_MARKER;
    m_alpha = 125;
    if (m_pen != nullptr)
    {
        m_pen->SetStartCap(Gdiplus::LineCapFlat);
        m_pen->SetEndCap(Gdiplus::LineCapFlat);
    }
}

CUserText::CUserText(CMainDialog* mainDialog, CCustomEdit* editControl)
    : m_editControl(editControl)
    , m_x(0)
    , m_y(0)
    , m_textRectangle{}
    , m_mainDialog(mainDialog)
    , m_fontHandle(nullptr)
{
    m_toolType = DRAW_TOOL_TEXT;
}

CUserText::~CUserText()
{
    if (m_fontHandle != nullptr)
    {
        ::DeleteObject(m_fontHandle);
        m_fontHandle = nullptr;
    }
}

void CUserText::BeginDraw(int x, int y)
{
    m_x = x;
    m_y = y;
    m_state = DRAW_STATE_DRAWING;

    if (m_editControl != nullptr && ::IsWindow(m_editControl->m_hWnd))
    {
        ::SetWindowPos(m_editControl->m_hWnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        ::SetWindowTextW(m_editControl->m_hWnd, L"");
        m_editControl->UpdateEditSize();
        m_editControl->SetFontSize(m_width);
        ::ShowWindow(m_editControl->m_hWnd, SW_SHOW);
        ::SetFocus(m_editControl->m_hWnd);
    }
}

void CUserText::Draw(Gdiplus::Graphics* graphics)
{
    if (graphics == nullptr || m_state != DRAW_STATE_FINISHED)
    {
        return;
    }

    HDC hDC = graphics->GetHDC();
    if (hDC != nullptr)
    {
        HGDIOBJ hOldFont = ::SelectObject(hDC, m_fontHandle);
        ::SetBkMode(hDC, TRANSPARENT);
        ::SetTextColor(hDC, m_color);
        ::DrawTextW(hDC, m_text.GetString(), m_text.GetLength(), &m_textRectangle, 0);
        ::SelectObject(hDC, hOldFont);
        graphics->ReleaseHDC(hDC);
    }
}

RECT CUserText::GetBounds()
{
    return m_textRectangle;
}

void CUserText::SetStyle(int width, COLORREF color)
{
    m_width = width;
    m_color = color;
    if (m_editControl != nullptr)
    {
        m_editControl->SetFontSize(width);
        m_editControl->SetTextColorValue(color);
        if (::IsWindow(m_editControl->m_hWnd))
        {
            ::RedrawWindow(m_editControl->m_hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
        }
    }
}

void CUserText::CommitText()
{
    if (m_editControl != nullptr && ::IsWindow(m_editControl->m_hWnd))
    {
        int length = ::GetWindowTextLengthW(m_editControl->m_hWnd);
        if (length > 0)
        {
            ::GetWindowTextW(m_editControl->m_hWnd, m_text.GetBuffer(length + 1), length + 1);
            m_text.ReleaseBuffer();
        }
        else
        {
            m_text.Empty();
        }

        RECT windowRectangle = {};
        ::GetWindowRect(m_editControl->m_hWnd, &windowRectangle);
        if (m_mainDialog != nullptr && ::IsWindow(m_mainDialog->m_hWnd))
        {
            ::ScreenToClient(m_mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.left));
            ::ScreenToClient(m_mainDialog->m_hWnd, reinterpret_cast<LPPOINT>(&windowRectangle.right));
        }

        m_x = windowRectangle.left;
        m_y = windowRectangle.top;
        ::SendMessageW(m_editControl->m_hWnd, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&m_textRectangle));
        ::OffsetRect(&m_textRectangle, m_x, m_y);

        ::ShowWindow(m_editControl->m_hWnd, SW_HIDE);
        ::DestroyWindow(m_editControl->m_hWnd);
        m_editControl->m_hWnd = nullptr;

        if (m_mainDialog != nullptr && ::IsWindow(m_mainDialog->m_hWnd))
        {
            ::SetFocus(m_mainDialog->m_hWnd);
        }
    }

    if (m_fontHandle != nullptr)
    {
        ::DeleteObject(m_fontHandle);
    }
    m_fontHandle = ::CreateFontW(
        -m_width, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Calibri");
    m_state = DRAW_STATE_FINISHED;
}

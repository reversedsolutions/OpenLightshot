#pragma once

#include <atlbase.h>
#include <atlcoll.h>
#include <atlstr.h>
#include <windows.h>
#include <gdiplus.h>
#include <vector>

class CMainDialog;
class CCustomEdit;

enum DrawToolType : int
{
    DRAW_TOOL_NONE   = 0,
    DRAW_TOOL_LINE   = 1,
    DRAW_TOOL_PENCIL = 2,
    DRAW_TOOL_ARROW  = 3,
    DRAW_TOOL_RECTANGLE   = 4,
    DRAW_TOOL_MARKER = 5,
    DRAW_TOOL_TEXT   = 6,
};

enum DrawObjectState : int
{
    DRAW_STATE_INITIAL     = 0,
    DRAW_STATE_DRAWING  = 1,
    DRAW_STATE_FINISHED = 2,
};

class CDrawObject
{
public:
    CDrawObject()
        : m_state(DRAW_STATE_INITIAL)
        , m_width(3)
        , m_toolType(DRAW_TOOL_NONE)
        , m_alpha(255)
        , m_color(RGB(255, 0, 0))
    {}
    virtual ~CDrawObject() {}

    virtual void BeginDraw(int x, int y) = 0;
    virtual void EndDraw(int x, int y) = 0;
    virtual void MoveDraw(int x, int y) = 0;
    virtual void Draw(Gdiplus::Graphics* graphics) = 0;
    virtual RECT GetBounds() = 0;
    virtual void SetStyle(int width, COLORREF color) = 0;
    virtual bool IsEmpty() = 0;

    DrawObjectState GetState() const { return m_state; }
    DrawToolType GetToolType() const { return m_toolType; }

protected:
    DrawObjectState m_state;
    int m_width;
    DrawToolType m_toolType;
    int m_alpha;
    COLORREF m_color;
};

class CPenDrawnObject : public CDrawObject
{
public:
    CPenDrawnObject();
    virtual ~CPenDrawnObject();

    virtual void SetStyle(int width, COLORREF color) override;

protected:
    Gdiplus::Pen* m_pen;
};

class CTwoPointsObject : public CPenDrawnObject
{
public:
    CTwoPointsObject() : m_x1(0), m_y1(0), m_x2(0), m_y2(0) {}
    virtual ~CTwoPointsObject() {}

    virtual void BeginDraw(int x, int y) override;
    virtual void EndDraw(int x, int y) override;
    virtual void MoveDraw(int x, int y) override;
    virtual RECT GetBounds() override;
    virtual bool IsEmpty() override;

protected:
    int m_x1;
    int m_y1;
    int m_x2;
    int m_y2;
};

class CLine : public CTwoPointsObject
{
public:
    CLine();
    virtual ~CLine() {}

    virtual void Draw(Gdiplus::Graphics* graphics) override;
};

class CArrowLine : public CTwoPointsObject
{
public:
    CArrowLine();
    virtual ~CArrowLine() {}

    virtual void Draw(Gdiplus::Graphics* graphics) override;
};

class CUserRectangle : public CTwoPointsObject
{
public:
    CUserRectangle();
    virtual ~CUserRectangle() {}

    virtual void Draw(Gdiplus::Graphics* graphics) override;
    virtual bool IsEmpty() override;
};

class CMultiplePointsObject : public CPenDrawnObject
{
public:
    CMultiplePointsObject() = default;
    virtual ~CMultiplePointsObject() {}

    virtual void BeginDraw(int x, int y) override;
    virtual void EndDraw(int x, int y) override;
    virtual void MoveDraw(int x, int y) override;
    virtual RECT GetBounds() override;
    virtual bool IsEmpty() override;

protected:
    std::vector<Gdiplus::Point> m_points;
};

class CPencil : public CMultiplePointsObject
{
public:
    CPencil();
    virtual ~CPencil() {}

    virtual void Draw(Gdiplus::Graphics* graphics) override;
};

class CMarker : public CPencil
{
public:
    CMarker();
    virtual ~CMarker() {}
};

class CUserText : public CDrawObject
{
public:
    CUserText(CMainDialog* mainDialog, CCustomEdit* editControl);
    virtual ~CUserText();

    virtual void BeginDraw(int x, int y) override;
    virtual void EndDraw(int x, int y) override {}
    virtual void MoveDraw(int x, int y) override {}
    virtual void Draw(Gdiplus::Graphics* graphics) override;
    virtual RECT GetBounds() override;
    virtual void SetStyle(int width, COLORREF color) override;
    virtual bool IsEmpty() override { return m_text.IsEmpty(); }

    void CommitText();

private:
    CCustomEdit* m_editControl;
    int m_x;
    int m_y;
    ATL::CStringW m_text;
    RECT m_textRectangle;
    CMainDialog* m_mainDialog;
    HFONT m_fontHandle;
};

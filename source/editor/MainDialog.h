#pragma once

#include <atlbase.h>
#include <atlcoll.h>
#include <atlstr.h>
#include <atlwin.h>
#include <windows.h>
#include <gdiplus.h>

#include "drawing/DrawingObjects.h"
#include "interface/Controls.h"
#include "interface/Toolbars.h"
#include "resource.h"

class CSelectionRectangle
{
public:
    enum HitZone : int
    {
        HIT_RIGHT        = 0,
        HIT_LEFT         = 1,
        HIT_TOP          = 2,
        HIT_BOTTOM       = 3,
        HIT_TOP_LEFT     = 4,
        HIT_TOP_RIGHT    = 5,
        HIT_BOTTOM_LEFT  = 6,
        HIT_BOTTOM_RIGHT = 7,
        HIT_BODY         = 8,
        HIT_NONE         = 9,
    };

    CSelectionRectangle();

    void Reset();
    void SetRect(int l, int t, int r, int b);
    void UpdateHandles();
    HitZone HitTest(int x, int y) const;
    void RestorePreviousOrClear();
    void ToggleFullscreen(const RECT& clientScreenRectangle);
    void ResizeDelta(int deltaX, int deltaY, const RECT& bounds);
    void MoveDelta(int deltaX, int deltaY, const RECT& bounds);
    void SaveCurrentAsPrevious();

    ATL::CStringW FormatSizeText() const;

    RECT m_rectangle;
    RECT m_handles[9];
    bool m_hasSelection;
    RECT m_previousRectangle;
    RECT m_savedToggleRectangle;
};

class CDrawManager
{
public:
    explicit CDrawManager(CMainDialog* mainDialog);
    ~CDrawManager();

    void SetActiveTool(DrawToolType tool);
    DrawToolType GetActiveTool() const { return m_activeTool; }

    void CommitActiveObject();
    void ClearAll();
    void CreateCurrentObject();
    RECT UndoLast();

    void BeginStroke(int x, int y);
    RECT MoveStroke(int x, int y);
    RECT EndStroke(int x, int y);

    void DrawAll(Gdiplus::Graphics* graphics, bool drawBrushCursor);
    RECT GetActiveBounds();
    RECT GetAllObjectsBounds();
    RECT GetBrushCursorRectangle();
    void PickColor();

    void IncreaseSize();
    void DecreaseSize();
    int GetBrushPixelSize() const;

    COLORREF GetCurrentColor() const;
    COLORREF GetPenColor() const { return m_penColor; }
    COLORREF GetMarkerColor() const { return m_markerColor; }
    bool HasObjects() const { return !m_objects.IsEmpty(); }
    bool IsDrawing() const { return m_isDrawing; }

private:
    CDrawObject* AllocateToolObject();

    DrawToolType m_activeTool;
    CDrawObject* m_currentObject;
    ATL::CAtlList<CDrawObject*> m_objects;
    int m_sizeStep;
    COLORREF m_penColor;
    COLORREF m_markerColor;
    CMainDialog* m_mainDialog;
    CCustomEdit m_customEdit;
    bool m_isDrawing;
    Gdiplus::Pen* m_cursorPen;
};

class CUploaderLibraryLoader
{
public:
    CUploaderLibraryLoader();
    ~CUploaderLibraryLoader();

    bool IsLoaded() const { return m_loaded; }
    void SetLocaleString(LPCWSTR localeData);
    void UploadImage(ATL::CStringW imagePath, int shareTarget, int width, int height, ATL::CStringW thumbnailPath);

private:
    typedef void(__stdcall* SetLocaleStringFunction)(LPCWSTR);
    typedef void(__stdcall* UploadImageFunction)(ATL::CStringW, int, int, int, ATL::CStringW);

    HMODULE m_moduleHandle = nullptr;
    SetLocaleStringFunction m_setLocaleFunction = nullptr;
    UploadImageFunction m_uploadFunction = nullptr;
    bool m_loaded = false;
};

class CMainDialog : public ATL::CDialogImpl<CMainDialog>
{
public:
    enum { IDD = IDD_MAIN_DIALOG };

    CMainDialog();
    virtual ~CMainDialog();

    BEGIN_MSG_MAP(CMainDialog)
        MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
        MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBackground)
        MESSAGE_HANDLER(WM_DESTROY, OnDestroy)
        MESSAGE_HANDLER(WM_PAINT, OnPaint)
        MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLeftButtonDown)
        MESSAGE_HANDLER(WM_LBUTTONUP, OnLeftButtonUp)
        MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
        MESSAGE_HANDLER(WM_MOUSELEAVE, OnMouseLeave)
        MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnLeftButtonDoubleClick)
        MESSAGE_HANDLER(WM_MOUSEWHEEL, OnMouseWheel)
        MESSAGE_HANDLER(WM_SETCURSOR, OnSetCursor)
        MESSAGE_HANDLER(WM_RBUTTONUP, OnRightButtonUp)
        MESSAGE_HANDLER(WM_INITMENUPOPUP, OnInitMenuPopup)
        MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
        MESSAGE_HANDLER(WM_GETDLGCODE, OnGetDialogCode)
        MESSAGE_HANDLER(WM_COMMAND, OnCommand)
        MESSAGE_HANDLER(WM_CTLCOLOREDIT, OnControlColorEdit)
        MESSAGE_HANDLER(WM_DISPLAYCHANGE, OnDisplayChange)
        REFLECT_NOTIFICATIONS()
    END_MSG_MAP()

    void SetScreenBitmap(HBITMAP hBitmap);
    void OnSessionFinished();

    void InstantSaveFullscreen();
    void InstantUploadFullscreen();

    void ActionCancel();
    void ActionSelectFullscreen();
    void ActionClearSelection();
    void ActionCopy();
    void ActionSave(bool instantNoDialog);
    void ActionPrint();
    void ActionUpload(int shareTarget);
    void ActionSelectTool(DrawToolType tool);
    void ActionUndo();
    void ActionPickColor();
    void ActionIncreaseBrush();
    void ActionDecreaseBrush();
    void ActionEscape();
    void ShowShareToolbar();
    void ShowToolbars(bool show);
    void ResetEditToolSelection();

    HDC GetCompositeDeviceContext() const { return m_compositeDeviceContext; }
    const RECT& GetSelectionRectangle() const { return m_selection.m_rectangle; }
    CDrawManager& GetDrawManager() { return m_drawManager; }
    void SetEditTextColor(COLORREF color) { m_editTextColor = color; }

private:
    LRESULT OnInitDialog(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnEraseBackground(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnDestroy(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnPaint(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnLeftButtonDown(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnLeftButtonUp(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnMouseMove(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnMouseLeave(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnLeftButtonDoubleClick(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnMouseWheel(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnSetCursor(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnRightButtonUp(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnInitMenuPopup(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnKeyDown(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnGetDialogCode(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnCommand(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnControlColorEdit(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
    LRESULT OnDisplayChange(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    void RecreateCompositeGraphics();
    void RenderCompositeFrame();
    void RenderSelectionArea();
    void RenderDimensionBadge();
    void InvalidateSelectionArea();
    void UpdateCursorForPosition();
    void PositionToolbars();
    void ResizeSelectionByArrow(int deltaX, int deltaY);
    void MoveSelectionByArrow(int deltaX, int deltaY);
    HBITMAP RenderSelectedBitmap();
    HBITMAP CropRawSelectedBitmap();
    ATL::CStringW BuildDefaultSavePath();
    ATL::CStringW PromptSaveFilePath(ATL::CStringW defaultPath);
    void QueueTrayBalloon(ATL::CStringW title, ATL::CStringW text, ATL::CStringW folderPath);
    void FlushPendingBalloon();
    static void ClampToolbarsToMonitors(RECT& screenshotRectangle, RECT& editRectangle);
    static ATL::CStringW GetExtensionForFormatIndex(int index);
    static RECT ComputeEdgeResizeRectangle(int anchorX1, int anchorY1, int anchorX2, int anchorY2, int mouseX, int mouseY);

    CSelectionRectangle m_selection;

    HDC m_compositeDeviceContext = nullptr;
    Gdiplus::Graphics* m_compositeGraphics = nullptr;
    HBITMAP m_compositeBitmapHandle = nullptr;
    HGDIOBJ m_oldCompositeBitmapHandle = nullptr;

    HBITMAP m_sourceBitmapHandle = nullptr;
    HBITMAP m_dimmedBitmapHandle = nullptr;
    HDC m_sourceDeviceContext = nullptr;
    HDC m_dimmedDeviceContext = nullptr;
    HGDIOBJ m_oldSourceBitmapHandle = nullptr;
    HGDIOBJ m_oldDimmedBitmapHandle = nullptr;

    HPEN m_dashedWhitePenHandle = nullptr;
    HPEN m_solidWhitePenHandle = nullptr;
    HBRUSH m_blackBrushHandle = nullptr;

    Gdiplus::SolidBrush* m_badgeBackgroundBrush = nullptr;
    Gdiplus::Font* m_badgeFont = nullptr;
    Gdiplus::StringFormat* m_badgeFormat = nullptr;
    Gdiplus::SolidBrush* m_badgeTextBrush = nullptr;

    CSelectionRectangle::HitZone m_activeHitZone = CSelectionRectangle::HIT_NONE;
    int m_anchorX1 = 0;
    int m_anchorY1 = 0;
    int m_anchorX2 = 0;
    int m_anchorY2 = 0;
    RECT m_badgeRectangle = {};
    int m_dragMarginLeft = 0;
    int m_dragMarginTop = 0;
    int m_dragMarginRight = 0;
    int m_dragMarginBottom = 0;
    bool m_controlAutoCopy = false;

    CSelectAreaTooltip* m_selectTooltip = nullptr;
    CScreenshotToolbar m_screenshotToolbar;
    CEditToolbar m_editToolbar;
    CShareToolbar m_shareToolbar;
    CDrawManager m_drawManager;

    COLORREF m_editTextColor = RGB(255, 0, 0);
    bool m_mouseInside = false;
    bool m_hasPendingBalloon = false;
    ATL::CStringW m_pendingBalloonTitle;
    ATL::CStringW m_pendingBalloonText;
    ATL::CStringW m_pendingBalloonFolder;

    RECT m_virtualScreenRectangle = {};
    CUploaderLibraryLoader m_uploader;
};

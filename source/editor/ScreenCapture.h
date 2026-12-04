#pragma once

#include <windows.h>
#include <d3d9.h>

class CDirect3D9Capture
{
public:
    CDirect3D9Capture();
    ~CDirect3D9Capture();

    void Reinitialize();
    bool CaptureToDeviceContext(int virtualLeft, int virtualTop, int virtualRight, int virtualBottom, HDC destinationDeviceContext);

private:
    void Initialize();
    void Cleanup();
    HBITMAP CaptureAdapter(UINT adapterIndex, int& outWidth, int& outHeight);
    static HBITMAP SurfaceToDeviceIndependentBitmap(IDirect3DSurface9* surface, int width, int height);

    typedef IDirect3D9*(WINAPI* Direct3DCreate9Function)(UINT);

    HMODULE m_direct3D9Module = nullptr;
    HMODULE m_direct3DX9Module = nullptr;
    Direct3DCreate9Function m_createDirect3D9Function = nullptr;
    FARPROC m_saveSurfaceFunction = nullptr;
    IDirect3D9* m_direct3D = nullptr;
};

class CDesktopDuplicationLoader
{
public:
    CDesktopDuplicationLoader();
    ~CDesktopDuplicationLoader();

    bool CaptureToDeviceContext(HDC destinationDeviceContext, RECT virtualScreenRectangle);

private:
    typedef bool(__stdcall* TakeScreenshotExportFunction)(HDC, RECT);

    HMODULE m_moduleHandle = nullptr;
    TakeScreenshotExportFunction m_takeScreenshotFunction = nullptr;
};

class CScreenCapturer
{
public:
    CScreenCapturer() = default;
    ~CScreenCapturer();

    void AllocateScreenBitmap();
    void CaptureDesktop();
    HBITMAP GetBitmap() const { return m_bitmapHandle; }

private:
    static bool IsBitmapUniformColor(HBITMAP hBitmap);

    HBITMAP m_bitmapHandle = nullptr;
    CDirect3D9Capture m_direct3D9;
    CDesktopDuplicationLoader m_dxgi;
    bool m_allowD3D9 = true;
    bool m_allowDxgi = true;
};

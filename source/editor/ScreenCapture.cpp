#include "ScreenCapture.h"
#include "LightshotGlobals.h"
#include "CommonUtilities.h"

#include <atlcoll.h>
#include <shlwapi.h>
#include <cstring>

CDirect3D9Capture::CDirect3D9Capture()
{
    Initialize();
}

CDirect3D9Capture::~CDirect3D9Capture()
{
    Cleanup();
}

void CDirect3D9Capture::Initialize()
{
    m_direct3D9Module = ::LoadLibraryW(L"D3d9.dll");
    if (m_direct3D9Module != nullptr)
    {
        m_createDirect3D9Function = reinterpret_cast<Direct3DCreate9Function>(::GetProcAddress(m_direct3D9Module, "Direct3DCreate9"));
        if (m_createDirect3D9Function != nullptr)
        {
            m_direct3DX9Module = ::LoadLibraryW(L"d3dx9_32.dll");
            if (m_direct3DX9Module != nullptr)
            {
                m_saveSurfaceFunction = ::GetProcAddress(m_direct3DX9Module, "D3DXSaveSurfaceToFileW");
            }
        }
    }
    if (m_createDirect3D9Function != nullptr)
    {
        m_direct3D = m_createDirect3D9Function(D3D_SDK_VERSION);
    }
}

void CDirect3D9Capture::Cleanup()
{
    if (m_direct3D != nullptr)
    {
        m_direct3D->Release();
        m_direct3D = nullptr;
    }
    m_saveSurfaceFunction = nullptr;
    if (m_direct3DX9Module != nullptr)
    {
        ::FreeLibrary(m_direct3DX9Module);
        m_direct3DX9Module = nullptr;
    }
    m_createDirect3D9Function = nullptr;
    if (m_direct3D9Module != nullptr)
    {
        ::FreeLibrary(m_direct3D9Module);
        m_direct3D9Module = nullptr;
    }
}

void CDirect3D9Capture::Reinitialize()
{
    Cleanup();
    Initialize();
}

HBITMAP CDirect3D9Capture::SurfaceToDeviceIndependentBitmap(IDirect3DSurface9* surface, int width, int height)
{
    if (!surface || width <= 0 || height <= 0)
    {
        return nullptr;
    }

    BITMAPINFO bitmapInfoHeader = {};
    bitmapInfoHeader.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfoHeader.bmiHeader.biWidth = width;
    bitmapInfoHeader.bmiHeader.biHeight = -height;
    bitmapInfoHeader.bmiHeader.biPlanes = 1;
    bitmapInfoHeader.bmiHeader.biBitCount = 32;
    bitmapInfoHeader.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    HBITMAP bitmapHandle = ::CreateDIBSection(nullptr, &bitmapInfoHeader, DIB_RGB_COLORS, &pBits, nullptr, 0);
    if (!bitmapHandle || !pBits)
    {
        if (bitmapHandle) ::DeleteObject(bitmapHandle);
        return nullptr;
    }

    D3DLOCKED_RECT locked = {};
    if (SUCCEEDED(surface->LockRect(&locked, nullptr, D3DLOCK_READONLY | D3DLOCK_NO_DIRTY_UPDATE | D3DLOCK_NOSYSLOCK)))
    {
        size_t rowBytes = static_cast<size_t>(width) * 4;
        for (int y = 0; y < height; ++y)
        {
            memcpy(
                static_cast<BYTE*>(pBits) + static_cast<size_t>(y) * rowBytes,
                static_cast<const BYTE*>(locked.pBits) + static_cast<size_t>(y) * static_cast<size_t>(locked.Pitch),
                rowBytes);
        }
        HRESULT hrUnlock = surface->UnlockRect();
        if (SUCCEEDED(hrUnlock))
        {
            return bitmapHandle;
        }
    }

    ::DeleteObject(bitmapHandle);
    return nullptr;
}

HBITMAP CDirect3D9Capture::CaptureAdapter(UINT adapterIndex, int& outWidth, int& outHeight)
{
    outWidth = 0;
    outHeight = 0;
    if (!m_direct3D)
    {
        return nullptr;
    }

    D3DDISPLAYMODE mode = {};
    if (FAILED(m_direct3D->GetAdapterDisplayMode(adapterIndex, &mode)))
    {
        return nullptr;
    }

    D3DPRESENT_PARAMETERS printDialogParameters = {};
    printDialogParameters.BackBufferWidth = mode.Width;
    printDialogParameters.BackBufferHeight = mode.Height;
    printDialogParameters.BackBufferFormat = mode.Format;
    printDialogParameters.BackBufferCount = 1;
    printDialogParameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    printDialogParameters.hDeviceWindow = ::GetDesktopWindow();
    printDialogParameters.Windowed = TRUE;

    IDirect3DDevice9* pDevice = nullptr;
    ::SetLastError(0);
    HRESULT resultCode = m_direct3D->CreateDevice(
        adapterIndex,
        D3DDEVTYPE_HAL,
        ::GetDesktopWindow(),
        D3DCREATE_SOFTWARE_VERTEXPROCESSING,
        &printDialogParameters,
        &pDevice);
    if (FAILED(resultCode) || !pDevice)
    {
        return nullptr;
    }

    HBITMAP hResult = nullptr;
    IDirect3DSurface9* surface = nullptr;
    if (SUCCEEDED(pDevice->CreateOffscreenPlainSurface(
            mode.Width,
            mode.Height,
            D3DFMT_A8R8G8B8,
            D3DPOOL_SYSTEMMEM,
            &surface,
            nullptr)) &&
        surface != nullptr)
    {
        if (SUCCEEDED(pDevice->GetFrontBufferData(0, surface)))
        {
            hResult = SurfaceToDeviceIndependentBitmap(surface, static_cast<int>(mode.Width), static_cast<int>(mode.Height));
            outWidth = static_cast<int>(mode.Width);
            outHeight = static_cast<int>(mode.Height);
        }
        surface->Release();
    }

    pDevice->Release();
    return hResult;
}

bool CDirect3D9Capture::CaptureToDeviceContext(int virtualLeft, int virtualTop, int , int , HDC destinationDeviceContext)
{
    if (!m_direct3D)
    {
        return false;
    }

    UINT adapterCount = m_direct3D->GetAdapterCount();
    if (adapterCount == 0)
    {
        return false;
    }

    ATL::CAtlList<RECT> capturedRects;
    for (UINT i = 0; i < adapterCount; ++i)
    {
        int w = 0;
        int h = 0;
        HBITMAP bitmapHandle = CaptureAdapter(i, w, h);
        if (!bitmapHandle)
        {
            break;
        }

        HMONITOR monitorHandle = m_direct3D->GetAdapterMonitor(i);
        if (!monitorHandle)
        {
            ::DeleteObject(bitmapHandle);
            break;
        }

        MONITORINFO monitorInfo = {};
        monitorInfo.cbSize = sizeof(monitorInfo);
        if (!::GetMonitorInfoW(monitorHandle, &monitorInfo))
        {
            ::DeleteObject(bitmapHandle);
            break;
        }

        HDC screenDeviceContext = ::GetWindowDC(nullptr);
        HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
        if (!memoryDeviceContext)
        {
            ::ReleaseDC(nullptr, screenDeviceContext);
            ::DeleteObject(bitmapHandle);
            break;
        }

        HGDIOBJ oldObject = ::SelectObject(memoryDeviceContext, bitmapHandle);
        BOOL succeeded = ::BitBlt(
            destinationDeviceContext,
            monitorInfo.rcMonitor.left - virtualLeft,
            monitorInfo.rcMonitor.top - virtualTop,
            w,
            h,
            memoryDeviceContext,
            0,
            0,
            SRCCOPY | CAPTUREBLT);
        ::SelectObject(memoryDeviceContext, oldObject);
        ::DeleteDC(memoryDeviceContext);
        ::ReleaseDC(nullptr, screenDeviceContext);
        ::DeleteObject(bitmapHandle);

        if (!succeeded)
        {
            break;
        }
        capturedRects.AddTail(monitorInfo.rcMonitor);
    }

    if (capturedRects.IsEmpty())
    {
        return false;
    }

    HRGN hCapturedRgn = nullptr;
    for (POSITION position = capturedRects.GetHeadPosition(); position != nullptr;)
    {
        RECT rectangle = capturedRects.GetNext(position);
        HRGN partBitmapHandle = ::CreateRectRgnIndirect(&rectangle);
        if (!hCapturedRgn)
        {
            hCapturedRgn = partBitmapHandle;
        }
        else
        {
            ::CombineRgn(hCapturedRgn, hCapturedRgn, partBitmapHandle, RGN_OR);
            ::DeleteObject(partBitmapHandle);
        }
    }

    HRGN hAllMonitors = GetAllMonitorsRegion();
    bool equal = (::EqualRgn(hAllMonitors, hCapturedRgn) == TRUE);

    if (hAllMonitors) ::DeleteObject(hAllMonitors);
    if (hCapturedRgn) ::DeleteObject(hCapturedRgn);
    return equal;
}

CDesktopDuplicationLoader::CDesktopDuplicationLoader()
{
    if (!IsOperatingSystemWindows8Point1OrGreater())
    {
        return;
    }

    ATL::CStringW dllPath = lightshot::GetModuleDirectory(lightshot_globals::GetModuleHandleSelf());
    ::PathAppendW(dllPath.GetBuffer(MAX_PATH * 4), L"DXGIODScreenshot.dll");
    dllPath.ReleaseBuffer();

    if (::PathFileExistsW(dllPath))
    {
        m_moduleHandle = ::LoadLibraryW(dllPath);
        if (m_moduleHandle != nullptr)
        {
            m_takeScreenshotFunction = reinterpret_cast<TakeScreenshotExportFunction>(
                ::GetProcAddress(m_moduleHandle, "TakeScreenshotExp"));
        }
    }
}

CDesktopDuplicationLoader::~CDesktopDuplicationLoader()
{
    if (m_moduleHandle != nullptr)
    {
        ::FreeLibrary(m_moduleHandle);
        m_moduleHandle = nullptr;
    }
}

bool CDesktopDuplicationLoader::CaptureToDeviceContext(HDC destinationDeviceContext, RECT virtualScreenRectangle)
{
    if (m_takeScreenshotFunction != nullptr)
    {
        return m_takeScreenshotFunction(destinationDeviceContext, virtualScreenRectangle);
    }
    return false;
}

CScreenCapturer::~CScreenCapturer()
{
    if (m_bitmapHandle != nullptr)
    {
        ::DeleteObject(m_bitmapHandle);
        m_bitmapHandle = nullptr;
    }
}

void CScreenCapturer::AllocateScreenBitmap()
{
    if (m_bitmapHandle != nullptr)
    {
        if (::DeleteObject(m_bitmapHandle))
        {
            m_bitmapHandle = nullptr;
        }
    }

    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    UINT bitsPerPixel = static_cast<UINT>(::GetDeviceCaps(screenDeviceContext, BITSPIXEL));
    ::ReleaseDC(nullptr, screenDeviceContext);

    m_bitmapHandle = ::CreateBitmap(
        virtualScreenRectangle.right - virtualScreenRectangle.left,
        virtualScreenRectangle.bottom - virtualScreenRectangle.top,
        1,
        bitsPerPixel,
        nullptr);
}

bool CScreenCapturer::IsBitmapUniformColor(HBITMAP hBitmap)
{
    BITMAP bitmapInfo = {};
    if (::GetObjectW(hBitmap, sizeof(bitmapInfo), &bitmapInfo) == 0 || bitmapInfo.bmWidth <= 0 || bitmapInfo.bmHeight <= 0)
    {
        return true;
    }

    BITMAPINFO bitmapInfoHeader = {};
    bitmapInfoHeader.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfoHeader.bmiHeader.biWidth = bitmapInfo.bmWidth;
    bitmapInfoHeader.bmiHeader.biHeight = -bitmapInfo.bmHeight;
    bitmapInfoHeader.bmiHeader.biPlanes = 1;
    bitmapInfoHeader.bmiHeader.biBitCount = 32;
    bitmapInfoHeader.bmiHeader.biCompression = BI_RGB;

    size_t totalBytes = static_cast<size_t>(bitmapInfo.bmWidth) * static_cast<size_t>(bitmapInfo.bmHeight) * 4;
    BYTE* pPixels = static_cast<BYTE*>(malloc(totalBytes));
    if (!pPixels)
    {
        return false;
    }

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    ::GetDIBits(screenDeviceContext, hBitmap, 0, static_cast<UINT>(bitmapInfo.bmHeight), pPixels, &bitmapInfoHeader, DIB_RGB_COLORS);
    ::ReleaseDC(nullptr, screenDeviceContext);

    bool uniform = true;
    if (totalBytes >= 4)
    {
        BYTE b0 = pPixels[0];
        BYTE g0 = pPixels[1];
        BYTE r0 = pPixels[2];
        for (size_t offset = 0; offset < totalBytes; offset += 4)
        {
            if (pPixels[offset] != b0 || pPixels[offset + 1] != g0 || pPixels[offset + 2] != r0)
            {
                uniform = false;
                break;
            }
        }
    }

    free(pPixels);
    return uniform;
}

void CScreenCapturer::CaptureDesktop()
{
    RECT virtualScreenRectangle = GetVirtualScreenRectangle();
    int virtualWidth = virtualScreenRectangle.right - virtualScreenRectangle.left;
    int virtualHeight = virtualScreenRectangle.bottom - virtualScreenRectangle.top;

    BITMAP bitmapInfo = {};
    int currentWidth = 0;
    int currentHeight = 0;
    if (m_bitmapHandle != nullptr && ::GetObjectW(m_bitmapHandle, sizeof(bitmapInfo), &bitmapInfo) != 0)
    {
        currentWidth = bitmapInfo.bmWidth;
        currentHeight = bitmapInfo.bmHeight;
    }

    if (virtualWidth != currentWidth || virtualHeight != currentHeight)
    {
        AllocateScreenBitmap();
        if (m_allowD3D9)
        {
            m_direct3D9.Reinitialize();
        }
    }

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HGDIOBJ oldBitmapObject = ::SelectObject(memoryDeviceContext, m_bitmapHandle);

    RECT fillRectangle = { 0, 0, virtualWidth, virtualHeight };
    ::FillRect(memoryDeviceContext, &fillRectangle, static_cast<HBRUSH>(::GetStockObject(WHITE_BRUSH)));

    ::SetLastError(0);
    BOOL blitSucceeded = ::BitBlt(
        memoryDeviceContext,
        0,
        0,
        virtualWidth,
        virtualHeight,
        screenDeviceContext,
        virtualScreenRectangle.left,
        virtualScreenRectangle.top,
        SRCCOPY | CAPTUREBLT);

    if (IsBitmapUniformColor(m_bitmapHandle) || !blitSucceeded)
    {
        bool dxgiSucceeded = false;
        if (m_allowDxgi)
        {
            dxgiSucceeded = m_dxgi.CaptureToDeviceContext(memoryDeviceContext, virtualScreenRectangle);
            m_allowDxgi = dxgiSucceeded;
        }
        if (!dxgiSucceeded && m_allowD3D9)
        {
            m_allowD3D9 = m_direct3D9.CaptureToDeviceContext(virtualScreenRectangle.left, virtualScreenRectangle.top, virtualScreenRectangle.right, virtualScreenRectangle.bottom, memoryDeviceContext);
        }
    }

    if (lightshot::RegistryReadDword(L"CaptureCursor", 0) == 1)
    {
        CURSORINFO cursorInfo = {};
        cursorInfo.cbSize = sizeof(cursorInfo);
        if (::GetCursorInfo(&cursorInfo) && (cursorInfo.flags & CURSOR_SHOWING) != 0)
        {
            ICONINFO iconInfo = {};
            if (::GetIconInfo(cursorInfo.hCursor, &iconInfo))
            {
                ::DrawIcon(
                    memoryDeviceContext,
                    cursorInfo.ptScreenPos.x - virtualScreenRectangle.left - static_cast<int>(iconInfo.xHotspot),
                    cursorInfo.ptScreenPos.y - virtualScreenRectangle.top - static_cast<int>(iconInfo.yHotspot),
                    cursorInfo.hCursor);
                if (iconInfo.hbmMask) ::DeleteObject(iconInfo.hbmMask);
                if (iconInfo.hbmColor) ::DeleteObject(iconInfo.hbmColor);
            }
        }
    }

    ::SelectObject(memoryDeviceContext, oldBitmapObject);
    if (memoryDeviceContext != nullptr)
    {
        ::DeleteDC(memoryDeviceContext);
    }
    ::ReleaseDC(nullptr, screenDeviceContext);
}

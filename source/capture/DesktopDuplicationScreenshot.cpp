#include "DesktopDuplicationScreenshot.h"

#include <atlbase.h>
#include <atlapp.h>
#include <atlcoll.h>
#include <atlgdi.h>
#include <d3d11.h>
#include <dxgi1_2.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace
{

struct MonitorEntry
{
    RECT rcMonitor;
    HMONITOR hMonitor;
};

BOOL CALLBACK MonitorEnumerationCallback(HMONITOR hMonitor, HDC , LPRECT lprcMonitor, LPARAM dwData)
{
    auto* regionList = reinterpret_cast<ATL::CAtlList<MonitorEntry>*>(dwData);
    MonitorEntry entry;
    ::CopyRect(&entry.rcMonitor, lprcMonitor);
    entry.hMonitor = hMonitor;
    regionList->AddTail(entry);
    return TRUE;
}

HRGN GetDisplayMonitorsRegion()
{
    ATL::CAtlList<MonitorEntry> monitors;
    ::EnumDisplayMonitors(nullptr, nullptr, MonitorEnumerationCallback, reinterpret_cast<LPARAM>(&monitors));

    HRGN hResultRgn = nullptr;
    POSITION position = monitors.GetHeadPosition();
    if (position != nullptr)
    {
        const MonitorEntry& first = monitors.GetNext(position);
        hResultRgn = ::CreateRectRgnIndirect(&first.rcMonitor);
        while (position != nullptr)
        {
            const MonitorEntry& item = monitors.GetNext(position);
            HRGN hNextRgn = ::CreateRectRgnIndirect(&item.rcMonitor);
            ::CombineRgn(hResultRgn, hResultRgn, hNextRgn, RGN_OR);
            if (hNextRgn != nullptr)
            {
                ::DeleteObject(hNextRgn);
            }
        }
    }
    return hResultRgn;
}

HRGN CreateRegionFromRectangleList(const ATL::CAtlList<RECT>& rects)
{
    HRGN hResultRgn = nullptr;
    POSITION position = rects.GetHeadPosition();
    if (position != nullptr)
    {
        const RECT& first = rects.GetNext(position);
        hResultRgn = ::CreateRectRgnIndirect(&first);
        while (position != nullptr)
        {
            const RECT& rectangle = rects.GetNext(position);
            HRGN hNextRgn = ::CreateRectRgnIndirect(&rectangle);
            ::CombineRgn(hResultRgn, hResultRgn, hNextRgn, RGN_OR);
            if (hNextRgn != nullptr)
            {
                ::DeleteObject(hNextRgn);
            }
        }
    }
    return hResultRgn;
}

bool IsWindows8Point1OrGreaterInternal()
{
    OSVERSIONINFOEXW osVersionInfo = {};
    osVersionInfo.dwOSVersionInfoSize = sizeof(osVersionInfo);

    DWORDLONG dwlConditionMask = 0;
    dwlConditionMask = ::VerSetConditionMask(dwlConditionMask, VER_MAJORVERSION, VER_GREATER_EQUAL);
    dwlConditionMask = ::VerSetConditionMask(dwlConditionMask, VER_MINORVERSION, VER_GREATER_EQUAL);
    dwlConditionMask = ::VerSetConditionMask(dwlConditionMask, VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL);

    osVersionInfo.dwMajorVersion = 6;
    osVersionInfo.dwMinorVersion = 3;
    osVersionInfo.wServicePackMajor = 0;

    return ::VerifyVersionInfoW(
        &osVersionInfo,
        VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR,
        dwlConditionMask) != FALSE;
}

HRESULT EnumerateDxgiAdapters(ATL::CAtlArray<ATL::CComPtr<IDXGIAdapter1>>& adapters)
{
    ATL::CComPtr<IDXGIFactory1> spFactory;
    HRESULT resultCode = ::CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&spFactory));
    if (FAILED(resultCode) || !spFactory)
    {
        return E_FAIL;
    }

    UINT index = 0;
    ATL::CComPtr<IDXGIAdapter1> spAdapter;
    for (resultCode = spFactory->EnumAdapters1(0, &spAdapter);
         resultCode != DXGI_ERROR_NOT_FOUND;
         resultCode = spFactory->EnumAdapters1(index, &spAdapter))
    {
        if (FAILED(resultCode))
        {
            return E_FAIL;
        }
        adapters.Add(spAdapter);
        ++index;
        spAdapter.Release();
    }
    return S_OK;
}

HRESULT EnumerateDxgiOutputs(ATL::CAtlArray<ATL::CComPtr<IDXGIOutput>>& outputs, ATL::CComPtr<IDXGIAdapter1> spAdapter)
{
    UINT index = 0;
    ATL::CComPtr<IDXGIOutput> spOutput;
    for (HRESULT resultCode = spAdapter->EnumOutputs(0, &spOutput);
         resultCode != DXGI_ERROR_NOT_FOUND;
         resultCode = spAdapter->EnumOutputs(index, &spOutput))
    {
        if (FAILED(resultCode))
        {
            return E_FAIL;
        }
        outputs.Add(spOutput);
        ++index;
        spOutput.Release();
    }
    return S_OK;
}

HRESULT CopyTextureToBitmap(
    HBITMAP* pOutBitmap,
    ATL::CComPtr<ID3D11Device> spDevice,
    ATL::CComPtr<ID3D11DeviceContext> deviceContext,
    ATL::CComPtr<ID3D11Texture2D> spSrcTexture)
{
    if (!spDevice || !spSrcTexture)
    {
        return E_FAIL;
    }

    D3D11_TEXTURE2D_DESC description = {};
    spSrcTexture->GetDesc(&description);

    description.BindFlags = D3D11_BIND_RENDER_TARGET;
    description.MiscFlags = (description.MiscFlags & 0xFFFF96FDu) | D3D11_RESOURCE_MISC_GDI_COMPATIBLE;
    description.Usage = D3D11_USAGE_DEFAULT;

    ATL::CComPtr<ID3D11Texture2D> spGdiTexture;
    HRESULT resultCode = spDevice->CreateTexture2D(&description, nullptr, &spGdiTexture);
    if (FAILED(resultCode))
    {
        return E_FAIL;
    }

    deviceContext->CopyResource(spGdiTexture, spSrcTexture);

    ATL::CComPtr<IDXGISurface1> spSurface;
    if (spGdiTexture)
    {
        spGdiTexture.QueryInterface(&spSurface);
    }

    if (!spSurface)
    {
        return E_FAIL;
    }

    HDC surfaceDeviceContext = nullptr;
    resultCode = spSurface->GetDC(FALSE, &surfaceDeviceContext);
    if (FAILED(resultCode) || surfaceDeviceContext == nullptr)
    {
        return E_FAIL;
    }

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
    HBITMAP hBitmap = ::CreateCompatibleBitmap(screenDeviceContext, static_cast<int>(description.Width), static_cast<int>(description.Height));
    *pOutBitmap = hBitmap;

    HGDIOBJ hOldBitmap = ::SelectObject(memoryDeviceContext, hBitmap);
    BOOL blitSucceeded = ::BitBlt(
        memoryDeviceContext,
        0,
        0,
        static_cast<int>(description.Width),
        static_cast<int>(description.Height),
        surfaceDeviceContext,
        0,
        0,
        SRCCOPY | CAPTUREBLT);
    ::SelectObject(memoryDeviceContext, hOldBitmap);

    RECT rcDirty = {};
    HRESULT hrRelease = spSurface->ReleaseDC(&rcDirty);

    if (memoryDeviceContext != nullptr)
    {
        ::DeleteDC(memoryDeviceContext);
    }
    ::ReleaseDC(nullptr, screenDeviceContext);

    return (SUCCEEDED(hrRelease) && blitSucceeded != FALSE) ? S_OK : E_FAIL;
}

HRESULT AcquireDuplicatedFrameBitmap(
    HBITMAP* pOutBitmap,
    ATL::CComPtr<ID3D11Device> spDevice,
    ATL::CComPtr<ID3D11DeviceContext> deviceContext,
    ATL::CComPtr<IDXGIOutputDuplication> spDuplication)
{
    ATL::CComPtr<IDXGIResource> spDesktopResource;
    DXGI_OUTDUPL_FRAME_INFO frameInfo = {};

    for (UINT attempt = 1; attempt <= 3; ++attempt)
    {
        spDesktopResource.Release();

        HRESULT resultCode = spDuplication->AcquireNextFrame(60, &frameInfo, &spDesktopResource);
        if (FAILED(resultCode))
        {
            if (resultCode == DXGI_ERROR_WAIT_TIMEOUT)
            {
                continue;
            }
            return E_FAIL;
        }

        if (frameInfo.LastPresentTime.QuadPart != 0)
        {
            ATL::CComPtr<ID3D11Texture2D> frameTexture;
            if (spDesktopResource)
            {
                spDesktopResource.QueryInterface(&frameTexture);
            }
            if (frameTexture)
            {
                HRESULT copyResultCode = CopyTextureToBitmap(pOutBitmap, spDevice, deviceContext, frameTexture);
                if (SUCCEEDED(copyResultCode))
                {
                    spDuplication->ReleaseFrame();
                    return S_OK;
                }
            }
        }

        spDuplication->ReleaseFrame();
    }

    return E_FAIL;
}

void CaptureAllOutputs(ATL::CAtlList<RECT>& capturedRects, HDC destinationDeviceContext, RECT virtualScreenRectangle)
{
    ATL::CAtlArray<ATL::CComPtr<IDXGIAdapter1>> adapters;
    if (FAILED(EnumerateDxgiAdapters(adapters)) || adapters.GetCount() == 0)
    {
        return;
    }

    for (size_t i = 0; i < adapters.GetCount(); ++i)
    {
        ATL::CComPtr<IDXGIAdapter1> spAdapter = adapters[i];
        ATL::CComPtr<ID3D11Device> spDevice;
        ATL::CComPtr<ID3D11DeviceContext> deviceContext;

        const D3D_FEATURE_LEVEL featureLevels[4] = {
            D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1,
            D3D_FEATURE_LEVEL_10_0,
            D3D_FEATURE_LEVEL_9_1
        };

        HRESULT resultCode = ::D3D11CreateDevice(
            spAdapter,
            D3D_DRIVER_TYPE_UNKNOWN,
            nullptr,
            0,
            featureLevels,
            4,
            D3D11_SDK_VERSION,
            &spDevice,
            nullptr,
            &deviceContext);

        if (FAILED(resultCode) || !spDevice)
        {
            continue;
        }

        ATL::CAtlArray<ATL::CComPtr<IDXGIOutput>> outputs;
        if (FAILED(EnumerateDxgiOutputs(outputs, spAdapter)) || outputs.GetCount() == 0)
        {
            continue;
        }

        for (size_t j = 0; j < outputs.GetCount(); ++j)
        {
            ATL::CComPtr<IDXGIOutput> spOutput = outputs[j];
            ATL::CComPtr<IDXGIOutputDuplication> spDuplication;

            ATL::CComPtr<IDXGIOutput1> spOutput1;
            if (spOutput)
            {
                spOutput.QueryInterface(&spOutput1);
            }
            if (!spOutput1)
            {
                continue;
            }

            resultCode = spOutput1->DuplicateOutput(spDevice, &spDuplication);
            if (FAILED(resultCode) || !spDuplication)
            {
                continue;
            }

            HBITMAP hOutputBitmap = nullptr;
            if (SUCCEEDED(AcquireDuplicatedFrameBitmap(&hOutputBitmap, spDevice, deviceContext, spDuplication)) &&
                hOutputBitmap != nullptr)
            {
                DXGI_OUTPUT_DESC outputDesc = {};
                if (SUCCEEDED(spOutput->GetDesc(&outputDesc)))
                {
                    RECT rcDesktop = {};
                    ::CopyRect(&rcDesktop, &outputDesc.DesktopCoordinates);

                    HDC screenDeviceContext = ::GetWindowDC(nullptr);
                    HDC memoryDeviceContext = ::CreateCompatibleDC(screenDeviceContext);
                    HGDIOBJ oldBitmapObject = ::SelectObject(memoryDeviceContext, hOutputBitmap);

                    BOOL succeeded = ::BitBlt(
                        destinationDeviceContext,
                        rcDesktop.left - virtualScreenRectangle.left,
                        rcDesktop.top - virtualScreenRectangle.top,
                        rcDesktop.right - rcDesktop.left,
                        rcDesktop.bottom - rcDesktop.top,
                        memoryDeviceContext,
                        0,
                        0,
                        SRCCOPY | CAPTUREBLT);

                    if (succeeded != FALSE)
                    {
                        capturedRects.AddTail(rcDesktop);
                    }

                    ::SelectObject(memoryDeviceContext, oldBitmapObject);
                    if (memoryDeviceContext != nullptr)
                    {
                        ::DeleteDC(memoryDeviceContext);
                    }
                    ::ReleaseDC(nullptr, screenDeviceContext);
                }
            }

            if (hOutputBitmap != nullptr)
            {
                ::DeleteObject(hOutputBitmap);
            }
        }
    }
}

bool TakeScreenshotInternal(HDC destinationDeviceContext, RECT virtualScreenRectangle)
{
    if (!IsWindows8Point1OrGreaterInternal())
    {
        return false;
    }

    ATL::CAtlList<RECT> capturedRects;
    CaptureAllOutputs(capturedRects, destinationDeviceContext, virtualScreenRectangle);

    HRGN hCapturedRgn = CreateRegionFromRectangleList(capturedRects);
    HRGN hAllMonitorsRgn = GetDisplayMonitorsRegion();

    bool bAllCaptured = (::EqualRgn(hAllMonitorsRgn, hCapturedRgn) == TRUE);

    if (hAllMonitorsRgn != nullptr)
    {
        ::DeleteObject(hAllMonitorsRgn);
    }
    if (hCapturedRgn != nullptr)
    {
        ::DeleteObject(hCapturedRgn);
    }

    return bAllCaptured;
}

}

extern "C" bool __stdcall TakeScreenshotExp(HDC destinationDeviceContext, RECT virtualScreenRectangle)
{
    return TakeScreenshotInternal(destinationDeviceContext, virtualScreenRectangle);
}

BOOL APIENTRY DllMain(HMODULE , DWORD , LPVOID )
{
    return TRUE;
}

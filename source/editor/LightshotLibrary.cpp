#include "LightshotLibrary.h"
#include "LightshotGlobals.h"
#include "MainDialog.h"
#include "ScreenCapture.h"

#include <atlbase.h>
#include <atlcoll.h>
#include <commctrl.h>
#include <gdiplus.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdiplus.lib")

ATL::CComModule _Module;

namespace
{

HMODULE g_hModule = nullptr;
CSimpleLocalizer g_localizer;
ULONG_PTR g_gdiplusToken = 0;
CMainDialog* g_pMainDlg = nullptr;
CScreenCapturer* g_pCapturer = nullptr;

constexpr LPCWSTR kScreenshotMutexName = L"COOL_SCREENSHOT_MUTEX_YARRR";

bool CheckOperatingSystemVersion(DWORD major, DWORD minor)
{
    OSVERSIONINFOEXW osVersionInfo = {};
    osVersionInfo.dwOSVersionInfoSize = sizeof(osVersionInfo);
    osVersionInfo.dwMajorVersion = major;
    osVersionInfo.dwMinorVersion = minor;

    DWORDLONG mask = 0;
    mask = ::VerSetConditionMask(mask, VER_MAJORVERSION, VER_GREATER_EQUAL);
    mask = ::VerSetConditionMask(mask, VER_MINORVERSION, VER_GREATER_EQUAL);
    mask = ::VerSetConditionMask(mask, VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL);

    return ::VerifyVersionInfoW(
        &osVersionInfo,
        VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR,
        mask) != FALSE;
}

BOOL CALLBACK EnumerateMonitorRegionCallback(HMONITOR , HDC , LPRECT lprc, LPARAM dwData)
{
    auto* regionList = reinterpret_cast<ATL::CAtlList<RECT>*>(dwData);
    regionList->AddTail(*lprc);
    return TRUE;
}

}

namespace lightshot_globals
{

HMODULE GetModuleHandleSelf()
{
    return g_hModule;
}

CSimpleLocalizer& GetLocalizer()
{
    return g_localizer;
}

}

int ScaleByDpiX(int valueAt96)
{
    int dpiX = 96;
    HDC hDC = ::GetDC(nullptr);
    if (hDC != nullptr)
    {
        dpiX = ::GetDeviceCaps(hDC, LOGPIXELSX);
        ::ReleaseDC(nullptr, hDC);
    }
    return ::MulDiv(valueAt96, dpiX, 96);
}

bool IsHighDpiScreen()
{
    int dpiX = 96;
    HDC hDC = ::GetDC(nullptr);
    if (hDC != nullptr)
    {
        dpiX = ::GetDeviceCaps(hDC, LOGPIXELSX);
        ::ReleaseDC(nullptr, hDC);
    }
    return (static_cast<float>(dpiX) / 96.0f) >= 1.5f;
}

bool IsOperatingSystemVistaOrGreater()
{
    return CheckOperatingSystemVersion(6, 0);
}

bool IsOperatingSystemWindows8Point1OrGreater()
{
    return CheckOperatingSystemVersion(6, 3);
}

void InitializeProcessDpiAwareness()
{
    HMODULE hShcore = ::LoadLibraryW(L"Shcore.dll");
    if (hShcore != nullptr)
    {
        typedef HRESULT(WINAPI* SetProcessDpiAwarenessFunction)(int);
        auto functionPointer = reinterpret_cast<SetProcessDpiAwarenessFunction>(::GetProcAddress(hShcore, "SetProcessDpiAwareness"));
        if (functionPointer != nullptr && functionPointer(2) != E_INVALIDARG)
        {
            ::FreeLibrary(hShcore);
            return;
        }
        ::FreeLibrary(hShcore);
    }

    HMODULE hUser32 = ::LoadLibraryW(L"user32.dll");
    if (hUser32 != nullptr)
    {
        typedef BOOL(WINAPI* SetProcessDpiAwareFunction)();
        auto functionPointer = reinterpret_cast<SetProcessDpiAwareFunction>(::GetProcAddress(hUser32, "SetProcessDPIAware"));
        if (functionPointer != nullptr)
        {
            functionPointer();
        }
        ::FreeLibrary(hUser32);
    }
}

RECT GetVirtualScreenRectangle()
{
    int x = ::GetSystemMetrics(SM_XVIRTUALSCREEN);
    int y = ::GetSystemMetrics(SM_YVIRTUALSCREEN);
    int w = ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int h = ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
    RECT rectangle = { x, y, x + w, y + h };
    return rectangle;
}

HRGN GetAllMonitorsRegion()
{
    ATL::CAtlList<RECT> rects;
    ::EnumDisplayMonitors(nullptr, nullptr, EnumerateMonitorRegionCallback, reinterpret_cast<LPARAM>(&rects));

    HRGN regionHandle = nullptr;
    for (POSITION position = rects.GetHeadPosition(); position != nullptr;)
    {
        RECT rectangle = rects.GetNext(position);
        HRGN partBitmapHandle = ::CreateRectRgnIndirect(&rectangle);
        if (!regionHandle)
        {
            regionHandle = partBitmapHandle;
        }
        else
        {
            ::CombineRgn(regionHandle, regionHandle, partBitmapHandle, RGN_OR);
            ::DeleteObject(partBitmapHandle);
        }
    }
    return regionHandle;
}

extern "C" HRESULT __stdcall InitLightshot()
{
    InitializeProcessDpiAwareness();

    if (g_pCapturer == nullptr)
    {
        g_pCapturer = new CScreenCapturer();
    }
    g_pCapturer->AllocateScreenBitmap();

    INITCOMMONCONTROLSEX commonControlsInfo = { sizeof(commonControlsInfo), ICC_BAR_CLASSES };
    ::InitCommonControlsEx(&commonControlsInfo);

    Gdiplus::GdiplusStartupInput gdiPlusStartupInput;
    Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiPlusStartupInput, nullptr);

    if (g_pMainDlg == nullptr)
    {
        g_pMainDlg = new CMainDialog();
    }
    return S_OK;
}

extern "C" HRESULT __stdcall SetTranslations(LPCWSTR translations)
{
    if (translations != nullptr)
    {
        g_localizer.SetLocaleData(ATL::CStringW(translations));
    }
    else
    {
        g_localizer.SetLocaleData(L"");
    }
    return S_OK;
}

extern "C" HRESULT __stdcall DeinitLightshot()
{
    delete g_pMainDlg;
    g_pMainDlg = nullptr;

    delete g_pCapturer;
    g_pCapturer = nullptr;

    if (g_gdiplusToken != 0)
    {
        Gdiplus::GdiplusShutdown(g_gdiplusToken);
        g_gdiplusToken = 0;
    }
    return S_OK;
}

extern "C" HRESULT __stdcall MakeScreenshot()
{
    return MakeScreenshotByCommand(SCREENSHOT_COMMAND_NORMAL);
}

extern "C" HRESULT __stdcall MakeScreenshotByCommand(int command)
{
    ::SetLastError(0);
    HANDLE mutexHandle = ::CreateMutexW(nullptr, TRUE, kScreenshotMutexName);
    DWORD errorCode = ::GetLastError();

    if (errorCode != ERROR_ALREADY_EXISTS && errorCode != ERROR_ACCESS_DENIED)
    {
        if (g_pCapturer && g_pMainDlg)
        {
            g_pCapturer->CaptureDesktop();
            g_pMainDlg->SetScreenBitmap(g_pCapturer->GetBitmap());

            if (command == SCREENSHOT_COMMAND_INSTANT_SAVE_FULLSCREEN)
            {
                g_pMainDlg->InstantSaveFullscreen();
            }
            else if (command == SCREENSHOT_COMMAND_INSTANT_UPLOAD_FULLSCREEN)
            {
                g_pMainDlg->InstantUploadFullscreen();
            }
            else
            {
                g_pMainDlg->DoModal(::GetActiveWindow());
            }

            g_pMainDlg->OnSessionFinished();
        }
    }

    if (mutexHandle != nullptr)
    {
        ::ReleaseMutex(mutexHandle);
        ::CloseHandle(mutexHandle);
    }
    return S_OK;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID )
{
    if (ul_reason_for_call == DLL_PROCESS_ATTACH)
    {
        g_hModule = hModule;
        _Module.Init(nullptr, hModule);
    }
    else if (ul_reason_for_call == DLL_PROCESS_DETACH)
    {
        _Module.Term();
    }
    return TRUE;
}

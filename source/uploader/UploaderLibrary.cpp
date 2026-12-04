#include "UploaderLibrary.h"
#include "UploaderGlobals.h"
#include "ProgressDialog.h"
#include "CommonUtilities.h"

#include <atlbase.h>

ATL::CComModule _Module;

namespace
{

HMODULE g_hModule = nullptr;
CSimpleLocalizer g_localizer;

}

namespace uploader_globals
{

HMODULE GetModuleHandleSelf()
{
    return g_hModule;
}

CSimpleLocalizer& GetLocalizer()
{
    return g_localizer;
}

CGoogleAnalyticsAsync& GetAnalytics()
{
    static CGoogleAnalyticsAsync instance(
        L"UA-31173726-1",
        L"win/" + lightshot::GetHostApplicationName() + L"/",
        g_hModule);
    return instance;
}

}

extern "C" void __stdcall SetLocaleString(LPCWSTR localeData)
{
    if (localeData != nullptr)
    {
        g_localizer.SetLocaleData(ATL::CStringW(localeData));
    }
    else
    {
        g_localizer.SetLocaleData(L"");
    }
}

extern "C" void __stdcall UploadImage(
    ATL::CStringW imagePath,
    int shareTarget,
    int width,
    int height,
    ATL::CStringW thumbnailPath)
{
    ATL::CStringW productName;
    ATL::CStringW productVersion;
    lightshot::GetModuleProductInfo(g_hModule, productName, productVersion);

    CProgressDialog dialog(imagePath, shareTarget, width, height, thumbnailPath);
    dialog.Create(nullptr);
    dialog.ShowWindow(SW_SHOW);

    MSG msg = {};
    while (::GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        if (!::IsDialogMessageW(dialog.m_hWnd, &msg))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
        }
    }

    if (::IsWindow(dialog.m_hWnd))
    {
        dialog.DestroyWindow();
    }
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

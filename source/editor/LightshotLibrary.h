#pragma once

#include <windows.h>

enum ScreenshotCommand : int
{
    SCREENSHOT_COMMAND_NORMAL = 0,
    SCREENSHOT_COMMAND_INSTANT_SAVE_FULLSCREEN = 1,
    SCREENSHOT_COMMAND_INSTANT_UPLOAD_FULLSCREEN = 2,
};

#ifdef __cplusplus
extern "C" {
#endif

HRESULT __stdcall DeinitLightshot();
HRESULT __stdcall InitLightshot();
HRESULT __stdcall MakeScreenshot();
HRESULT __stdcall MakeScreenshotByCommand(int command);
HRESULT __stdcall SetTranslations(LPCWSTR translations);

#ifdef __cplusplus
}
#endif

#pragma once

#include <atlbase.h>
#include <atlstr.h>
#include <windows.h>

enum UploadShareTarget : int
{
    SHARE_NONE = 0,
    SHARE_TWITTER = 1,
    SHARE_FACEBOOK = 2,
    SHARE_GOOGLE_SEARCH = 3,
    SHARE_VK = 4,
    SHARE_PINTEREST = 5,
};

#ifdef __cplusplus
extern "C" {
#endif

void __stdcall SetLocaleString(LPCWSTR localeData);
void __stdcall UploadImage(
    ATL::CStringW imagePath,
    int shareTarget,
    int width,
    int height,
    ATL::CStringW thumbnailPath);

#ifdef __cplusplus
}
#endif

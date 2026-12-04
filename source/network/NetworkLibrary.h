#pragma once

#include "NetworkTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

CPostResponse __stdcall PostExp(int engineType, const CPostRequest& request);
void __stdcall SetCustomProxyExp(DWORD proxyType, ATL::CStringW proxyString);
ATL::CStringW __stdcall UrlReadToString(ATL::CStringW url);

#ifdef __cplusplus
}
#endif

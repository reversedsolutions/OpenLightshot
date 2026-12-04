#ifndef CURL_STATICLIB
#define CURL_STATICLIB
#endif
#include "NetworkLibrary.h"
#include "CommonUtilities.h"

#include <atlconv.h>
#include <curl/curl.h>
#include <shlwapi.h>
#include <wininet.h>
#include <cstdio>
#include <cstdlib>

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "wldap32.lib")
#pragma comment(lib, "advapi32.lib")

namespace
{

DWORD g_proxyType = PROXY_TYPE_SYSTEM;
ATL::CStringW g_proxyString;

struct ProgressContext
{
    NetworkProgressCallback callback;
    void* userData;
    DWORD totalBytes;
    DWORD sentBytes;
    BOOL aborted;
};

struct CurlProgressReference
{
    NetworkProgressCallback callback;
    void* userData;
};

ATL::CStringW ExtractFileName(ATL::CStringW path)
{
    LPCWSTR fileParameter = ::PathFindFileNameW(path);
    return (fileParameter != nullptr) ? ATL::CStringW(fileParameter) : path;
}

LONGLONG GetFileSizeBytes(ATL::CStringW filePath)
{
    HANDLE fileHandle = ::CreateFileW(
        filePath,
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (fileHandle == INVALID_HANDLE_VALUE)
    {
        return 0;
    }

    LARGE_INTEGER fileSizeInfo = {};
    fileSizeInfo.LowPart = ::GetFileSize(fileHandle, reinterpret_cast<LPDWORD>(&fileSizeInfo.HighPart));
    ::CloseHandle(fileHandle);
    if (fileSizeInfo.LowPart == INVALID_FILE_SIZE && ::GetLastError() != NO_ERROR)
    {
        return 0;
    }
    return fileSizeInfo.QuadPart;
}

size_t __cdecl CurlWriteCallback(void* pointer, size_t size, size_t nmemb, void* userdata)
{
    size_t totalBytes = size * nmemb;
    if (userdata != nullptr && pointer != nullptr && totalBytes > 0)
    {
        ATL::CStringA chunk(static_cast<const char*>(pointer), static_cast<int>(totalBytes));
        ATL::CStringW wide = ATL::CA2W(chunk, CP_UTF8);
        auto* outputBitmap = static_cast<ATL::CStringW*>(userdata);
        *outputBitmap += wide;
    }
    return totalBytes;
}

int __cdecl CurlProgressCallback(
    void* clientp,
    double ,
    double ,
    double ultotal,
    double ulnow)
{
    auto* context = static_cast<CurlProgressReference*>(clientp);
    if (context != nullptr && ultotal > 0.01)
    {
        int percent = 0;
        if (ultotal > 0.0)
        {
            percent = static_cast<int>((ulnow * 100.0) / ultotal);
        }
        if (context->callback != nullptr)
        {
            if (FAILED(context->callback(context->userData, percent)))
            {
                return CURLE_ABORTED_BY_CALLBACK;
            }
        }
    }
    return 0;
}

void CurlApplySystemProxy(CURL* curl)
{
    ATL::CStringW sysProxy;
    if (SUCCEEDED(lightshot::GetSystemProxyString(sysProxy)))
    {
        ATL::CStringA proxyUtf8 = ATL::CW2A(sysProxy, CP_UTF8);
        curl_easy_setopt(curl, CURLOPT_PROXY, proxyUtf8.GetString());
        curl_easy_setopt(curl, CURLOPT_HTTPPROXYTUNNEL, 1L);
    }
}

void CurlApplyProxy(CURL* curl)
{
    if (g_proxyType == PROXY_TYPE_SYSTEM)
    {
        CurlApplySystemProxy(curl);
    }
    else if (g_proxyType == PROXY_TYPE_MANUAL)
    {
        ATL::CStringA proxyUtf8 = ATL::CW2A(g_proxyString, CP_UTF8);
        curl_easy_setopt(curl, CURLOPT_PROXY, proxyUtf8.GetString());
        curl_easy_setopt(curl, CURLOPT_HTTPPROXYTUNNEL, 1L);
    }
}

ATL::CStringW CurlUrlReadToString(ATL::CStringW url)
{
    ATL::CStringW result;
    CURL* curl = curl_easy_init();
    if (curl != nullptr)
    {
        CurlApplyProxy(curl);
        ATL::CStringA urlUtf8 = ATL::CW2A(url, CP_UTF8);
        curl_easy_setopt(curl, CURLOPT_URL, urlUtf8.GetString());
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 30L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &result);
        curl_easy_perform(curl);
        curl_easy_cleanup(curl);
    }
    return result;
}

CPostResponse CurlPost(const CPostRequest& request)
{
    CPostResponse response;
    CURL* curl = curl_easy_init();
    if (curl == nullptr)
    {
        return response;
    }

    CurlApplyProxy(curl);

    curl_httppost* formpost = nullptr;
    curl_httppost* lastptr = nullptr;

    if (request.rawBody.IsEmpty())
    {
        for (POSITION position = request.textParameters.GetHeadPosition(); position != nullptr;)
        {
            const CParameterText& p = request.textParameters.GetNext(position);
            ATL::CStringA nameUtf8 = ATL::CW2A(p.GetName(), CP_UTF8);
            ATL::CStringA valUtf8 = ATL::CW2A(p.GetValue(), CP_UTF8);
            curl_formadd(
                &formpost,
                &lastptr,
                CURLFORM_COPYNAME, nameUtf8.GetString(),
                CURLFORM_COPYCONTENTS, valUtf8.GetString(),
                CURLFORM_END);
        }

        for (POSITION position = request.fileParameters.GetHeadPosition(); position != nullptr;)
        {
            const CParameterFile& p = request.fileParameters.GetNext(position);
            ATL::CStringA nameUtf8 = ATL::CW2A(p.GetName(), CP_UTF8);
            ATL::CStringA pathUtf8 = ATL::CW2A(p.GetFilePath(), CP_UTF8);
            ATL::CStringW contentType = p.GetContentType();

            if (contentType.IsEmpty())
            {
                curl_formadd(
                    &formpost,
                    &lastptr,
                    CURLFORM_COPYNAME, nameUtf8.GetString(),
                    CURLFORM_FILE, pathUtf8.GetString(),
                    CURLFORM_END);
            }
            else
            {
                ATL::CStringA contentTypeUtf8 = ATL::CW2A(contentType, CP_UTF8);
                curl_formadd(
                    &formpost,
                    &lastptr,
                    CURLFORM_COPYNAME, nameUtf8.GetString(),
                    CURLFORM_FILE, pathUtf8.GetString(),
                    CURLFORM_CONTENTTYPE, contentTypeUtf8.GetString(),
                    CURLFORM_END);
            }
        }

        curl_easy_setopt(curl, CURLOPT_HTTPPOST, formpost);
    }
    else
    {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        ATL::CStringA bodyUtf8 = ATL::CW2A(request.rawBody, CP_UTF8);
        curl_easy_setopt(curl, CURLOPT_COPYPOSTFIELDS, bodyUtf8.GetString());
    }

    curl_slist* headerList = curl_slist_append(nullptr, "Expect:");
    for (POSITION position = request.headers.GetStartPosition(); position != nullptr;)
    {
        ATL::CStringW key;
        ATL::CStringW value;
        request.headers.GetNextAssoc(position, key, value);

        ATL::CStringW line;
        line.Format(L"%s: %s", key.GetString(), value.GetString());
        ATL::CStringA lineUtf8 = ATL::CW2A(line, CP_UTF8);
        headerList = curl_slist_append(headerList, lineUtf8.GetString());
    }

    char errorBuffer[CURL_ERROR_SIZE] = {};
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headerList);

    ATL::CStringA urlUtf8 = ATL::CW2A(request.url, CP_UTF8);
    curl_easy_setopt(curl, CURLOPT_URL, urlUtf8.GetString());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, CurlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);
    curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NO_REVOKE));

    CurlProgressReference progRef = { request.progressFunction, request.progressUserData };
    if (request.progressFunction != nullptr)
    {
        curl_easy_setopt(curl, CURLOPT_PROGRESSFUNCTION, CurlProgressCallback);
        curl_easy_setopt(curl, CURLOPT_PROGRESSDATA, &progRef);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    }

    CURLcode result = curl_easy_perform(curl);
    response.errorCode = static_cast<DWORD>(result);
    if (result == CURLE_ABORTED_BY_CALLBACK)
    {
        response.resultCode = E_ABORT;
    }

    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
    response.httpStatusCode = static_cast<DWORD>(httpCode);

    curl_slist_free_all(headerList);
    if (formpost != nullptr)
    {
        curl_formfree(formpost);
    }
    curl_easy_cleanup(curl);

    return response;
}

BOOL AdvanceProgress(ProgressContext& context, DWORD deltaBytes)
{
    context.sentBytes += deltaBytes;
    int percent = 0;
    if (context.totalBytes != 0)
    {
        percent = static_cast<int>((static_cast<double>(context.sentBytes) * 100.0) / static_cast<double>(context.totalBytes));
    }
    if (context.callback != nullptr)
    {
        if (FAILED(context.callback(context.userData, percent)))
        {
            context.aborted = TRUE;
            return FALSE;
        }
    }
    return TRUE;
}

HRESULT WinInetReadResponse(HINTERNET requestHandle, ATL::CStringW& outBody, DWORD& outStatusCode, ProgressContext& context)
{
    outStatusCode = 0;
    DWORD statusSize = sizeof(outStatusCode);
    DWORD index = 0;

    if (!::HttpQueryInfoW(requestHandle, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &outStatusCode, &statusSize, &index))
    {
        return E_FAIL;
    }

    ATL::CStringW body;
    char buffer[16384] = {};
    DWORD bytesRead = 0;

    while (::InternetReadFile(requestHandle, buffer, sizeof(buffer), &bytesRead) && bytesRead != 0)
    {
        ATL::CStringA chunk(buffer, static_cast<int>(bytesRead));
        body += ATL::CA2W(chunk, CP_UTF8);

        if (context.callback != nullptr)
        {
            if (FAILED(context.callback(context.userData, 100)))
            {
                context.aborted = TRUE;
                return E_ABORT;
            }
        }
    }

    outBody = body;
    return S_OK;
}

HRESULT WinInetUrlReadToString(ATL::CStringW url, ATL::CStringW& outBody)
{
    HRESULT resultCode = E_FAIL;
    LPCWSTR proxyPtr = (g_proxyType == PROXY_TYPE_MANUAL) ? g_proxyString.GetString() : nullptr;

    ::SetLastError(0);
    HINTERNET internetHandle = ::InternetOpenW(L"", g_proxyType, proxyPtr, nullptr, 0);
    if (internetHandle != nullptr)
    {
        ::SetLastError(0);
        HINTERNET urlHandle = ::InternetOpenUrlW(
            internetHandle,
            url,
            L"",
            0,
            INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_PRAGMA_NOCACHE | INTERNET_FLAG_NO_UI,
            0);
        if (urlHandle != nullptr)
        {
            ProgressContext context = {};
            DWORD statusCode = 0;
            resultCode = WinInetReadResponse(urlHandle, outBody, statusCode, context);
            ::InternetCloseHandle(urlHandle);
        }
        ::InternetCloseHandle(internetHandle);
    }
    return resultCode;
}

ATL::CStringW GenerateMultipartBoundary()
{
    int r1 = rand();
    int r2 = rand();
    int r3 = rand();
    ATL::CStringW boundary;
    boundary.Format(L"---------------------------%04X%04X%04X", r1, r2, r3);
    return boundary;
}

ATL::CStringW FormatHttpHeaderLine(ATL::CStringW name, ATL::CStringW value)
{
    ATL::CStringW line;
    line.Format(L"%s: %s\r\n", name.GetString(), value.GetString());
    return line;
}

ATL::CStringW FormatTextFormPart(ATL::CStringW name, ATL::CStringW value, ATL::CStringW boundary)
{
    ATL::CStringW part;
    part.Format(
        L"--%s\r\nContent-Disposition: form-data; name=\"%s\"\r\n\r\n%s\r\n",
        boundary.GetString(),
        name.GetString(),
        value.GetString());
    return part;
}

ATL::CStringW FormatFileFormHeader(
    ATL::CStringW name,
    ATL::CStringW filePath,
    ATL::CStringW contentType,
    ATL::CStringW boundary)
{
    ATL::CStringW fileName = ExtractFileName(filePath);
    ATL::CStringW header;
    header.Format(
        L"--%s\r\nContent-Disposition: form-data; name=\"%s\"; filename=\"%s\"\r\n",
        boundary.GetString(),
        name.GetString(),
        fileName.GetString());

    if (!contentType.IsEmpty())
    {
        ATL::CStringW contentTypeLine;
        contentTypeLine.Format(L"Content-Type: %s\r\n", contentType.GetString());
        header += contentTypeLine;
    }
    header += L"\r\n";
    return header;
}

ATL::CStringW FormatMultipartFooter(ATL::CStringW boundary)
{
    return L"--" + boundary + L"--\r\n";
}

BOOL WinInetAddHeaders(HINTERNET requestHandle, const ATL::CAtlMap<ATL::CStringW, ATL::CStringW>& headers)
{
    for (POSITION position = headers.GetStartPosition(); position != nullptr;)
    {
        ATL::CStringW key;
        ATL::CStringW value;
        headers.GetNextAssoc(position, key, value);

        ATL::CStringW line = FormatHttpHeaderLine(key, value);
        ::SetLastError(0);
        if (!::HttpAddRequestHeadersW(requestHandle, line, static_cast<DWORD>(line.GetLength()), HTTP_ADDREQ_FLAG_ADD | HTTP_ADDREQ_FLAG_REPLACE))
        {
            return FALSE;
        }
    }
    return TRUE;
}

BOOL WinInetWriteFileBody(HINTERNET requestHandle, ProgressContext& context, ATL::CStringW filePath)
{
    LONGLONG fileSize = GetFileSizeBytes(filePath);
    if (fileSize == 0)
    {
        return TRUE;
    }

    FILE* filePointer = nullptr;
    if (_wfopen_s(&filePointer, filePath.GetString(), L"rb") != 0 || filePointer == nullptr)
    {
        return FALSE;
    }

    BYTE buffer[16384];
    BOOL succeeded = TRUE;
    while (fileSize > 0)
    {
        size_t bytesRead = fread(buffer, 1, sizeof(buffer), filePointer);
        if (bytesRead != sizeof(buffer) && !feof(filePointer))
        {
            succeeded = FALSE;
            break;
        }

        DWORD written = 0;
        if (!::InternetWriteFile(requestHandle, buffer, static_cast<DWORD>(bytesRead), &written))
        {
            succeeded = FALSE;
            break;
        }

        fileSize -= static_cast<LONGLONG>(written);
        if (!AdvanceProgress(context, written))
        {
            succeeded = FALSE;
            break;
        }
    }

    fclose(filePointer);
    return succeeded;
}

DWORD CalculateMultipartContentLength(const CPostRequest& request, ATL::CStringW boundary)
{
    DWORD totalLength = 0;

    for (POSITION position = request.textParameters.GetHeadPosition(); position != nullptr;)
    {
        const CParameterText& p = request.textParameters.GetNext(position);
        ATL::CStringA utf8 = ATL::CW2A(FormatTextFormPart(p.GetName(), p.GetValue(), boundary), CP_UTF8);
        totalLength += static_cast<DWORD>(utf8.GetLength());
    }

    for (POSITION position = request.fileParameters.GetHeadPosition(); position != nullptr;)
    {
        const CParameterFile& p = request.fileParameters.GetNext(position);
        ATL::CStringA hdrUtf8 = ATL::CW2A(
            FormatFileFormHeader(p.GetName(), p.GetFilePath(), p.GetContentType(), boundary),
            CP_UTF8);
        totalLength += static_cast<DWORD>(hdrUtf8.GetLength());
        totalLength += static_cast<DWORD>(GetFileSizeBytes(p.GetFilePath()));
        totalLength += 2;
    }

    ATL::CStringA footerUtf8 = ATL::CW2A(FormatMultipartFooter(boundary), CP_UTF8);
    totalLength += static_cast<DWORD>(footerUtf8.GetLength());
    return totalLength;
}

BOOL WinInetWriteMultipartBody(HINTERNET requestHandle, const CPostRequest& request, ATL::CStringW boundary, ProgressContext& context)
{
    auto writeUtf8String = [&](const ATL::CStringW& wideString) -> BOOL {
        ATL::CStringA utf8 = ATL::CW2A(wideString, CP_UTF8);
        DWORD written = 0;
        ::SetLastError(0);
        BOOL succeeded = ::InternetWriteFile(requestHandle, utf8.GetString(), static_cast<DWORD>(utf8.GetLength()), &written);
        return succeeded && AdvanceProgress(context, written);
    };

    for (POSITION position = request.textParameters.GetHeadPosition(); position != nullptr;)
    {
        const CParameterText& p = request.textParameters.GetNext(position);
        if (!writeUtf8String(FormatTextFormPart(p.GetName(), p.GetValue(), boundary)))
        {
            return FALSE;
        }
    }

    for (POSITION position = request.fileParameters.GetHeadPosition(); position != nullptr;)
    {
        const CParameterFile& p = request.fileParameters.GetNext(position);
        if (!writeUtf8String(FormatFileFormHeader(p.GetName(), p.GetFilePath(), p.GetContentType(), boundary)))
        {
            return FALSE;
        }
        if (!WinInetWriteFileBody(requestHandle, context, p.GetFilePath()))
        {
            return FALSE;
        }
        if (!writeUtf8String(L"\r\n"))
        {
            return FALSE;
        }
    }

    return writeUtf8String(FormatMultipartFooter(boundary));
}

void WinInetSendMultipart(HINTERNET requestHandle, const CPostRequest& request, CPostResponse& response)
{
    ATL::CStringW boundary = GenerateMultipartBoundary();
    ATL::CAtlMap<ATL::CStringW, ATL::CStringW> ctHeader;
    ctHeader.SetAt(L"Content-Type", L"multipart/form-data; boundary=" + boundary);

    if (!WinInetAddHeaders(requestHandle, ctHeader))
    {
        response.errorCode = ::GetLastError();
        return;
    }

    DWORD totalLength = CalculateMultipartContentLength(request, boundary);

    INTERNET_BUFFERSW ib = {};
    ib.dwStructSize = sizeof(ib);
    ib.dwBufferTotal = totalLength;

    ::SetLastError(0);
    if (!::HttpSendRequestExW(requestHandle, &ib, nullptr, 0, 0))
    {
        response.errorCode = ::GetLastError();
        return;
    }

    ProgressContext context = {};
    context.callback = request.progressFunction;
    context.userData = request.progressUserData;
    context.totalBytes = totalLength;

    if (!WinInetWriteMultipartBody(requestHandle, request, boundary, context))
    {
        if (context.aborted)
        {
            response.resultCode = E_ABORT;
        }
        else
        {
            response.errorCode = ::GetLastError();
        }
        return;
    }

    if (!::HttpEndRequestW(requestHandle, nullptr, 0, 0))
    {
        response.errorCode = ::GetLastError();
        return;
    }

    response.resultCode = WinInetReadResponse(requestHandle, response.body, response.httpStatusCode, context);
}

void WinInetSendRawBody(HINTERNET requestHandle, const CPostRequest& request, CPostResponse& response)
{
    ATL::CStringA utf8Body = ATL::CW2A(request.rawBody, CP_UTF8);
    ::SetLastError(0);

    if (!::HttpSendRequestW(
            requestHandle,
            nullptr,
            0,
            const_cast<char*>(utf8Body.GetString()),
            static_cast<DWORD>(utf8Body.GetLength())))
    {
        response.errorCode = ::GetLastError();
        return;
    }

    ProgressContext context = {};
    context.callback = request.progressFunction;
    context.userData = request.progressUserData;
    response.resultCode = WinInetReadResponse(requestHandle, response.body, response.httpStatusCode, context);
}

CPostResponse WinInetPost(const CPostRequest& request)
{
    CPostResponse response;
    response.resultCode = E_FAIL;

    LPCWSTR proxyPtr = (g_proxyType == PROXY_TYPE_MANUAL) ? g_proxyString.GetString() : nullptr;

    ::SetLastError(0);
    HINTERNET internetHandle = ::InternetOpenW(L"", g_proxyType, proxyPtr, nullptr, 0);
    if (internetHandle == nullptr)
    {
        response.errorCode = ::GetLastError();
        return response;
    }

    URL_COMPONENTSW urlComponents = {};
    wchar_t scheme[32] = {};
    wchar_t host[512] = {};
    wchar_t urlPath[4096] = {};
    wchar_t extraInfo[2048] = {};
    urlComponents.dwStructSize = sizeof(urlComponents);
    urlComponents.lpszScheme = scheme;
    urlComponents.dwSchemeLength = _countof(scheme);
    urlComponents.lpszHostName = host;
    urlComponents.dwHostNameLength = _countof(host);
    urlComponents.lpszUrlPath = urlPath;
    urlComponents.dwUrlPathLength = _countof(urlPath);
    urlComponents.lpszExtraInfo = extraInfo;
    urlComponents.dwExtraInfoLength = _countof(extraInfo);

    ::InternetCrackUrlW(request.url, 0, 0, &urlComponents);

    bool isHttps = (urlComponents.nScheme == INTERNET_SCHEME_HTTPS);
    INTERNET_PORT port = urlComponents.nPort;
    if (port == 0)
    {
        port = isHttps ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
    }

    ::SetLastError(0);
    HINTERNET connectionHandle = ::InternetConnectW(internetHandle, host, port, nullptr, nullptr, INTERNET_SERVICE_HTTP, 0, 0);
    if (connectionHandle == nullptr)
    {
        response.errorCode = ::GetLastError();
        ::InternetCloseHandle(internetHandle);
        return response;
    }

    ATL::CStringW pathWithQuery(urlPath);
    pathWithQuery += extraInfo;

    LPCWSTR acceptTypes[2] = { L"*/*", nullptr };
    DWORD flags = INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_PRAGMA_NOCACHE | INTERNET_FLAG_NO_UI;
    if (isHttps)
    {
        flags |= INTERNET_FLAG_SECURE;
    }
    if (!request.allowRedirect)
    {
        flags |= INTERNET_FLAG_NO_AUTO_REDIRECT;
    }

    ::SetLastError(0);
    HINTERNET hReq = ::HttpOpenRequestW(connectionHandle, L"POST", pathWithQuery, nullptr, nullptr, acceptTypes, flags, 0);
    if (hReq == nullptr)
    {
        response.errorCode = ::GetLastError();
    }
    else
    {
        if (WinInetAddHeaders(hReq, request.headers))
        {
            if (!request.rawBody.IsEmpty())
            {
                WinInetSendRawBody(hReq, request, response);
            }
            else
            {
                WinInetSendMultipart(hReq, request, response);
            }
        }
        ::InternetCloseHandle(hReq);
    }

    ::InternetCloseHandle(connectionHandle);
    ::InternetCloseHandle(internetHandle);
    return response;
}

}

extern "C" void __stdcall SetCustomProxyExp(DWORD proxyType, ATL::CStringW proxyString)
{
    g_proxyType = proxyType;
    g_proxyString = proxyString;
}

extern "C" ATL::CStringW __stdcall UrlReadToString(ATL::CStringW url)
{
    ATL::CStringW result;
    if (FAILED(WinInetUrlReadToString(url, result)))
    {
        result = CurlUrlReadToString(url);
    }
    return result;
}

extern "C" CPostResponse __stdcall PostExp(int engineType, const CPostRequest& request)
{
    if (engineType == NETWORK_ENGINE_WININET)
    {
        return WinInetPost(request);
    }
    return CurlPost(request);
}

BOOL APIENTRY DllMain(HMODULE , DWORD , LPVOID )
{
    return TRUE;
}

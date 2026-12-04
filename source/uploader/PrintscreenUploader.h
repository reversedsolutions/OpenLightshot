#pragma once

#include <atlbase.h>
#include <atlstr.h>
#include <windows.h>

#include "NetworkTypes.h"

struct CUploadInput
{
    ATL::CStringW imagePath;
    ATL::CStringW thumbnailPath;
    int width = 0;
    int height = 0;
    float dpiScale = 1.0f;
    bool needDirectLink = false;
};

struct CUploadResult
{
    bool success = false;
    ATL::CStringW shareUrl;
    ATL::CStringW directImageUrl;
    bool invalidToken = false;
};

class CImageUploaderSync
{
public:
    CImageUploaderSync();
    virtual ~CImageUploaderSync() {}

    virtual CUploadResult Upload(
        const CUploadInput& input,
        NetworkProgressCallback progressCallback,
        void* progressUserData) = 0;

    ATL::CStringW GetName() const { return m_name; }
    int GetEngineType() const { return m_engineType; }
    ATL::CStringW BuildStatisticsTag() const;

    static ATL::CStringW ExtractXmlTag(ATL::CStringW tagName, ATL::CStringW xml);

protected:
    ATL::CStringW m_name;
    ATL::CStringW m_secret;
    int m_engineType = NETWORK_ENGINE_CURL;
};

class CPrintscreenUploaderSync : public CImageUploaderSync
{
public:
    CPrintscreenUploaderSync(ATL::CStringW secret, int engineType);
    virtual ~CPrintscreenUploaderSync() {}

    virtual CUploadResult Upload(
        const CUploadInput& input,
        NetworkProgressCallback progressCallback,
        void* progressUserData) override;

private:
    static bool ParseStatusSuccess(ATL::CStringW xml);
    static ATL::CStringW ParseShareUrl(ATL::CStringW xml);
    static ATL::CStringW ParseDirectUrl(ATL::CStringW xml);
    static bool HasInvalidTokenTag(ATL::CStringW xml);
    static bool IsValidHttpUrl(ATL::CStringW url);
};

class CUploadWorker
{
public:
    CUploadWorker() = default;
    ~CUploadWorker();

    void Start(
        ATL::CStringW imagePath,
        HWND notifyWindowHandle,
        int width,
        int height,
        ATL::CStringW thumbnailPath,
        bool needDirectLink);

    void WaitAndClose(DWORD timeoutMilliseconds);

    HANDLE GetThreadHandle() const { return m_threadHandle; }
    void ClearThreadHandle();

private:
    static DWORD WINAPI ThreadEntry(LPVOID parameter);
    static HRESULT __cdecl ProgressCallback(void* userData, int percent);

    CUploadResult ExecuteAttempt();
    CUploadResult RunUploadChain(
        const ATL::CAtlArray<CImageUploaderSync*>& uploaders,
        const CUploadInput& input);

    static bool ShouldPreferCurl();
    static void IncrementEngineStatistic(ATL::CStringW engineName);

    HANDLE m_threadHandle = nullptr;
    int m_width = 0;
    int m_height = 0;
    HWND m_notifyWindowHandle = nullptr;
    ATL::CStringW m_imagePath;
    ATL::CStringW m_thumbnailPath;
    bool m_cancelled = false;
    bool m_needDirectLink = false;
};

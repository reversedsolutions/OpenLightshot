#include "PrintscreenUploader.h"
#include "ProgressDialog.h"
#include "UploaderGlobals.h"
#include "CommonUtilities.h"

#include <atlcoll.h>
#include <atlconv.h>
#include <cstdlib>
#include <ctime>

CImageUploaderSync::CImageUploaderSync()
    : m_name(L"General Uploader")
    , m_engineType(NETWORK_ENGINE_CURL)
{
}

ATL::CStringW CImageUploaderSync::ExtractXmlTag(ATL::CStringW tagName, ATL::CStringW xml)
{
    ATL::CStringW openTag = L"<" + tagName + L">";
    int startPosition = xml.Find(openTag);
    if (startPosition == -1)
    {
        return L"";
    }

    ATL::CStringW rest = xml.Mid(startPosition + openTag.GetLength());
    ATL::CStringW closeTag = L"</" + tagName + L">";
    int endPosition = rest.Find(closeTag);
    if (endPosition == -1)
    {
        return L"";
    }

    return rest.Left(endPosition);
}

ATL::CStringW CImageUploaderSync::BuildStatisticsTag() const
{
    ATL::CStringW secretPrefix = m_secret.Left(3);
    ATL::CStringW engineString(L"unknown");
    if (m_engineType == NETWORK_ENGINE_WININET)
    {
        engineString = L"Wininet";
    }
    else if (m_engineType == NETWORK_ENGINE_CURL)
    {
        engineString = L"Curl";
    }

    return m_name + L"_" + secretPrefix + L"_" + engineString;
}

CPrintscreenUploaderSync::CPrintscreenUploaderSync(ATL::CStringW secret, int engineType)
{
    m_name = L"prntscr";
    m_secret = secret;
    m_engineType = engineType;
}

bool CPrintscreenUploaderSync::ParseStatusSuccess(ATL::CStringW xml)
{
    ATL::CStringW status = ExtractXmlTag(L"status", xml);
    status.Trim();
    return status.Find(L"success") != -1;
}

ATL::CStringW CPrintscreenUploaderSync::ParseShareUrl(ATL::CStringW xml)
{
    ATL::CStringW url = ExtractXmlTag(L"share", xml);
    url.Trim();
    return url;
}

ATL::CStringW CPrintscreenUploaderSync::ParseDirectUrl(ATL::CStringW xml)
{
    ATL::CStringW url = ExtractXmlTag(L"url", xml);
    url.Trim();
    return url;
}

bool CPrintscreenUploaderSync::HasInvalidTokenTag(ATL::CStringW xml)
{
    return xml.Find(L"<invalid_token") != -1;
}

bool CPrintscreenUploaderSync::IsValidHttpUrl(ATL::CStringW url)
{
    return url.Find(L"https://") == 0 || url.Find(L"http://") == 0;
}

CUploadResult CPrintscreenUploaderSync::Upload(
    const CUploadInput& input,
    NetworkProgressCallback progressCallback,
    void* progressUserData)
{
    CUploadResult result;

    __time64_t timestamp = _time64(nullptr);
    ATL::CStringW sigInput;
    sigInput.Format(L"%s*%I64d", m_secret.GetString(), static_cast<long long>(timestamp));

    ATL::CStringA sigUtf8 = ATL::CW2A(sigInput, CP_UTF8);
    ATL::CStringW signatureMd5 = lightshot::ComputeMD5HexString(sigUtf8);

    CPostRequest request;
    request.url.Format(
        L"%s/%I64d/%s/",
        L"https://upload.prntscr.com/upload",
        static_cast<long long>(timestamp),
        signatureMd5.GetString());

    request.fileParameters.AddTail(CParameterFile(L"image", input.imagePath, L"application/octet-stream"));
    if (!input.thumbnailPath.IsEmpty())
    {
        request.fileParameters.AddTail(CParameterFile(L"thumb", input.thumbnailPath, L"application/octet-stream"));
    }

    if (input.needDirectLink)
    {
        request.textParameters.AddTail(CParameterText(L"direct_link", L"True"));
    }

    ATL::CStringW widthString;
    widthString.Format(L"%ld", static_cast<long>(input.width));
    request.textParameters.AddTail(CParameterText(L"width", widthString));

    ATL::CStringW heightString;
    heightString.Format(L"%ld", static_cast<long>(input.height));
    request.textParameters.AddTail(CParameterText(L"height", heightString));

    ATL::CStringW dpiString;
    dpiString.Format(L"%f", static_cast<double>(input.dpiScale));
    request.textParameters.AddTail(CParameterText(L"dpi", dpiString));

    ATL::CStringA machineKey = lightshot::CAesCryptography::DeriveMachineKey();
    lightshot::CAesCryptography cryptography(machineKey.GetString());

    ATL::CStringW token = cryptography.RegistryReadEncrypted(L"token", L"");
    if (!token.IsEmpty())
    {
        request.textParameters.AddTail(CParameterText(L"app_token", token));
    }

    ATL::CStringW applicationId = cryptography.GetOrCreateApplicationId();
    request.textParameters.AddTail(CParameterText(L"app_id", applicationId));

    request.progressFunction = progressCallback;
    request.progressUserData = progressUserData;

    lightshot::CNetworkLibraryLoader networkLoader(uploader_globals::GetModuleHandleSelf());
    ATL::CStringW proxyString = lightshot::RegistryReadString(L"ProxyString", L"");
    DWORD proxyType = lightshot::RegistryReadDword(L"ProxyType", PROXY_TYPE_SYSTEM);
    networkLoader.SetCustomProxy(proxyType, proxyString);

    CPostResponse response = networkLoader.Post(m_engineType, request);
    if (response.httpStatusCode == 200 && response.errorCode == 0 && SUCCEEDED(response.resultCode))
    {
        if (ParseStatusSuccess(response.body))
        {
            ATL::CStringW shareUrl = ParseShareUrl(response.body);
            if (IsValidHttpUrl(shareUrl))
            {
                result.success = true;
                result.shareUrl = shareUrl;
                result.directImageUrl = ParseDirectUrl(response.body);
                result.invalidToken = HasInvalidTokenTag(response.body);
            }
        }
    }

    return result;
}

CUploadWorker::~CUploadWorker()
{
    WaitAndClose(0);
}

void CUploadWorker::ClearThreadHandle()
{
    if (m_threadHandle != nullptr)
    {
        ::CloseHandle(m_threadHandle);
        m_threadHandle = nullptr;
    }
}

void CUploadWorker::WaitAndClose(DWORD timeoutMilliseconds)
{
    if (m_threadHandle != nullptr)
    {
        if (::WaitForSingleObject(m_threadHandle, timeoutMilliseconds) == WAIT_TIMEOUT)
        {
            ::TerminateThread(m_threadHandle, 0);
        }
        ::CloseHandle(m_threadHandle);
        m_threadHandle = nullptr;
    }
}

void CUploadWorker::Start(
    ATL::CStringW imagePath,
    HWND notifyWindowHandle,
    int width,
    int height,
    ATL::CStringW thumbnailPath,
    bool needDirectLink)
{
    m_width = width;
    m_height = height;
    m_notifyWindowHandle = notifyWindowHandle;
    m_imagePath = imagePath;
    m_thumbnailPath = thumbnailPath;
    m_cancelled = false;
    m_needDirectLink = needDirectLink;

    m_threadHandle = ::CreateThread(nullptr, 0, ThreadEntry, this, 0, nullptr);
}

HRESULT __cdecl CUploadWorker::ProgressCallback(void* userData, int percent)
{
    if (userData == nullptr)
    {
        return E_FAIL;
    }
    auto* self = static_cast<CUploadWorker*>(userData);
    UINT msg = (percent < 100) ? WM_UPLOAD_PROGRESS : WM_UPLOAD_INDETERMINATE;
    WPARAM windowPlacement = (percent < 100) ? static_cast<WPARAM>(percent) : 0;
    LRESULT longResult = ::SendMessageW(self->m_notifyWindowHandle, msg, windowPlacement, 0);
    if (longResult < 0)
    {
        self->m_cancelled = true;
    }
    return static_cast<HRESULT>(longResult);
}

void CUploadWorker::IncrementEngineStatistic(ATL::CStringW engineName)
{
    DWORD cur = lightshot::RegistryReadDword(engineName, 0, L"EngineStats");
    lightshot::RegistryWriteDword(engineName, cur + 1, L"EngineStats");
}

bool CUploadWorker::ShouldPreferCurl()
{
    DWORD curlWins = lightshot::RegistryReadDword(L"curl", 0, L"EngineStats");
    DWORD wininetWins = lightshot::RegistryReadDword(L"wininet", 0, L"EngineStats");
    if (wininetWins == curlWins)
    {
        return (rand() % 2) == 0;
    }
    return wininetWins < curlWins;
}

CUploadResult CUploadWorker::RunUploadChain(
    const ATL::CAtlArray<CImageUploaderSync*>& uploaders,
    const CUploadInput& input)
{
    for (size_t i = 0; i < uploaders.GetCount(); ++i)
    {
        CImageUploaderSync* uploader = uploaders[i];
        CUploadResult result = uploader->Upload(input, ProgressCallback, this);
        if (m_cancelled)
        {
            return CUploadResult();
        }

        if (result.success)
        {
            uploader_globals::GetAnalytics().Track(L"success_upload_" + uploader->BuildStatisticsTag());
            if (uploader->GetEngineType() == NETWORK_ENGINE_CURL)
            {
                IncrementEngineStatistic(L"curl");
            }
            else if (uploader->GetEngineType() == NETWORK_ENGINE_WININET)
            {
                IncrementEngineStatistic(L"wininet");
            }
            return result;
        }

        uploader_globals::GetAnalytics().Track(L"fail_upload_" + uploader->BuildStatisticsTag());
        if (uploader->GetEngineType() == NETWORK_ENGINE_CURL)
        {
            lightshot::RegistryDeleteValue(L"curl", L"EngineStats");
        }
        else if (uploader->GetEngineType() == NETWORK_ENGINE_WININET)
        {
            lightshot::RegistryDeleteValue(L"wininet", L"EngineStats");
        }
    }

    return CUploadResult();
}

CUploadResult CUploadWorker::ExecuteAttempt()
{

    ATL::CStringA uploadKey = lightshot::CAesCryptography::DeriveUploadSecretKey();
    lightshot::CAesCryptography secretCryptography(uploadKey.GetString());
    ATL::CStringW uploadSecret;
    secretCryptography.DecryptFromBase64(L"gEI/L0Dw2yCeZXFeNsOapQ==", uploadSecret);

    bool preferCurl = ShouldPreferCurl();
    int firstEngine = preferCurl ? NETWORK_ENGINE_CURL : NETWORK_ENGINE_WININET;
    int secondEngine = preferCurl ? NETWORK_ENGINE_WININET : NETWORK_ENGINE_CURL;

    ATL::CAtlArray<CImageUploaderSync*> uploaders;
    uploaders.Add(new CPrintscreenUploaderSync(uploadSecret, firstEngine));
    uploaders.Add(new CPrintscreenUploaderSync(uploadSecret, secondEngine));

    ATL::CStringA machineKey = lightshot::CAesCryptography::DeriveMachineKey();
    lightshot::CAesCryptography machineCryptography(machineKey.GetString());
    ATL::CStringW token = machineCryptography.RegistryReadEncrypted(L"token", L"");

    CUploadInput input;
    input.imagePath = m_imagePath;
    input.thumbnailPath = token.IsEmpty() ? ATL::CStringW(L"") : m_thumbnailPath;
    input.width = m_width;
    input.height = m_height;
    input.needDirectLink = m_needDirectLink;

    int dpiX = 96;
    HDC hDC = ::GetDC(nullptr);
    if (hDC != nullptr)
    {
        dpiX = ::GetDeviceCaps(hDC, LOGPIXELSX);
        ::ReleaseDC(nullptr, hDC);
    }
    input.dpiScale = static_cast<float>(dpiX) / 96.0f;

    CUploadResult result;
    if (!m_cancelled)
    {
        result = RunUploadChain(uploaders, input);
        if (result.success && !token.IsEmpty() && result.invalidToken)
        {
            lightshot::SendTrayCommand(m_notifyWindowHandle, lightshot::TRAY_COMMAND_INVALID_TOKEN);
        }
    }

    for (size_t i = 0; i < uploaders.GetCount(); ++i)
    {
        delete uploaders[i];
    }

    return result;
}

DWORD WINAPI CUploadWorker::ThreadEntry(LPVOID parameter)
{
    srand(static_cast<unsigned int>(_time64(nullptr)));
    auto* self = static_cast<CUploadWorker*>(parameter);
    if (self == nullptr)
    {
        return 0;
    }

    for (;;)
    {
        CUploadResult result = self->ExecuteAttempt();
        if (self->m_cancelled)
        {
            break;
        }

        if (result.success)
        {
            ::SendMessageW(
                self->m_notifyWindowHandle,
                WM_UPLOAD_SUCCESS,
                reinterpret_cast<WPARAM>(&result.shareUrl),
                reinterpret_cast<LPARAM>(&result.directImageUrl));
            break;
        }

        uploader_globals::GetAnalytics().Track(L"total_upload_fail");
        LRESULT retry = ::SendMessageW(self->m_notifyWindowHandle, WM_UPLOAD_FAILED, 0, 0);
        if (retry == 0)
        {
            break;
        }
    }

    ::PostMessageW(self->m_notifyWindowHandle, WM_UPLOAD_FINISHED, 0, 0);
    return 0;
}

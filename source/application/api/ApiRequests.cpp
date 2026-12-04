#include "api/ApiRequests.h"

#include <string>

namespace api
{

namespace
{

ATL::CStringW EscapeJsonString(const ATL::CStringW& input)
{
    ATL::CStringW out;
    out.Preallocate(input.GetLength() + 16);
    for (int i = 0; i < input.GetLength(); ++i)
    {
        wchar_t character = input[i];
        switch (character)
        {
        case L'\"': out += L"\\\""; break;
        case L'\\': out += L"\\\\"; break;
        case L'\b': out += L"\\b"; break;
        case L'\f': out += L"\\f"; break;
        case L'\n': out += L"\\n"; break;
        case L'\r': out += L"\\r"; break;
        case L'\t': out += L"\\t"; break;
        default:
            if (character < 0x20)
            {
                ATL::CStringW esc;
                esc.Format(L"\\u%04x", static_cast<unsigned int>(character));
                out += esc;
            }
            else
            {
                out.AppendChar(character);
            }
            break;
        }
    }
    return out;
}

void SkipWhitespace(const wchar_t* s, size_t length, size_t& position)
{
    while (position < length && (s[position] == L' ' || s[position] == L'\t' || s[position] == L'\r' || s[position] == L'\n'))
    {
        ++position;
    }
}

bool ParseJsonStringAt(const wchar_t* s, size_t length, size_t& position, ATL::CStringW& outStr)
{
    SkipWhitespace(s, length, position);
    if (position >= length || s[position] != L'\"')
    {
        return false;
    }
    ++position;

    ATL::CStringW result;
    while (position < length)
    {
        wchar_t character = s[position++];
        if (character == L'\"')
        {
            outStr = result;
            return true;
        }
        if (character == L'\\' && position < length)
        {
            wchar_t esc = s[position++];
            switch (esc)
            {
            case L'\"': result.AppendChar(L'\"'); break;
            case L'\\': result.AppendChar(L'\\'); break;
            case L'/':  result.AppendChar(L'/'); break;
            case L'b':  result.AppendChar(L'\b'); break;
            case L'f':  result.AppendChar(L'\f'); break;
            case L'n':  result.AppendChar(L'\n'); break;
            case L'r':  result.AppendChar(L'\r'); break;
            case L't':  result.AppendChar(L'\t'); break;
            case L'u':
                if (position + 4 <= length)
                {
                    unsigned int code = 0;
                    for (int k = 0; k < 4; ++k)
                    {
                        wchar_t h = s[position + k];
                        code <<= 4;
                        if (h >= L'0' && h <= L'9') code |= (h - L'0');
                        else if (h >= L'a' && h <= L'f') code |= (h - L'a' + 10);
                        else if (h >= L'A' && h <= L'F') code |= (h - L'A' + 10);
                    }
                    position += 4;
                    result.AppendChar(static_cast<wchar_t>(code));
                }
                break;
            default:
                result.AppendChar(esc);
                break;
            }
        }
        else
        {
            result.AppendChar(character);
        }
    }
    return false;
}

bool SkipJsonValue(const wchar_t* s, size_t length, size_t& position);

bool FindObjectMemberPosition(const wchar_t* s, size_t length, size_t objStart, const wchar_t* targetKey, size_t& outValPos)
{
    size_t position = objStart;
    SkipWhitespace(s, length, position);
    if (position >= length || s[position] != L'{')
    {
        return false;
    }
    ++position;

    while (position < length)
    {
        SkipWhitespace(s, length, position);
        if (position >= length || s[position] == L'}')
        {
            return false;
        }
        ATL::CStringW key;
        if (!ParseJsonStringAt(s, length, position, key))
        {
            return false;
        }
        SkipWhitespace(s, length, position);
        if (position >= length || s[position] != L':')
        {
            return false;
        }
        ++position;
        SkipWhitespace(s, length, position);
        if (key == targetKey)
        {
            outValPos = position;
            return true;
        }
        if (!SkipJsonValue(s, length, position))
        {
            return false;
        }
        SkipWhitespace(s, length, position);
        if (position < length && s[position] == L',')
        {
            ++position;
        }
    }
    return false;
}

bool SkipJsonValue(const wchar_t* s, size_t length, size_t& position)
{
    SkipWhitespace(s, length, position);
    if (position >= length)
    {
        return false;
    }
    wchar_t character = s[position];
    if (character == L'\"')
    {
        ATL::CStringW dummy;
        return ParseJsonStringAt(s, length, position, dummy);
    }
    if (character == L'{')
    {
        ++position;
        SkipWhitespace(s, length, position);
        if (position < length && s[position] == L'}')
        {
            ++position;
            return true;
        }
        while (position < length)
        {
            ATL::CStringW k;
            if (!ParseJsonStringAt(s, length, position, k))
            {
                return false;
            }
            SkipWhitespace(s, length, position);
            if (position >= length || s[position] != L':')
            {
                return false;
            }
            ++position;
            if (!SkipJsonValue(s, length, position))
            {
                return false;
            }
            SkipWhitespace(s, length, position);
            if (position < length && s[position] == L',')
            {
                ++position;
            }
            else if (position < length && s[position] == L'}')
            {
                ++position;
                return true;
            }
            else
            {
                return false;
            }
        }
        return false;
    }
    if (character == L'[')
    {
        ++position;
        SkipWhitespace(s, length, position);
        if (position < length && s[position] == L']')
        {
            ++position;
            return true;
        }
        while (position < length)
        {
            if (!SkipJsonValue(s, length, position))
            {
                return false;
            }
            SkipWhitespace(s, length, position);
            if (position < length && s[position] == L',')
            {
                ++position;
            }
            else if (position < length && s[position] == L']')
            {
                ++position;
                return true;
            }
            else
            {
                return false;
            }
        }
        return false;
    }

    while (position < length && s[position] != L',' && s[position] != L'}' && s[position] != L']' &&
           s[position] != L' ' && s[position] != L'\t' && s[position] != L'\r' && s[position] != L'\n')
    {
        ++position;
    }
    return true;
}

bool ReadBooleanMember(const wchar_t* s, size_t length, size_t objStart, const wchar_t* key, bool& outVal)
{
    size_t vpos = 0;
    if (!FindObjectMemberPosition(s, length, objStart, key, vpos))
    {
        return false;
    }
    if (vpos + 4 <= length && wcsncmp(s + vpos, L"true", 4) == 0)
    {
        outVal = true;
        return true;
    }
    if (vpos + 5 <= length && wcsncmp(s + vpos, L"false", 5) == 0)
    {
        outVal = false;
        return true;
    }
    return false;
}

bool ReadStringMember(const wchar_t* s, size_t length, size_t objStart, const wchar_t* key, ATL::CStringW& outVal)
{
    size_t vpos = 0;
    if (!FindObjectMemberPosition(s, length, objStart, key, vpos))
    {
        return false;
    }
    return ParseJsonStringAt(s, length, vpos, outVal);
}

}

ATL::CStringW BuildAttachRequestJson(
    const ATL::CStringW& applicationId,
    const ATL::CStringW& loginToken,
    const ATL::CStringW& appDescription,
    int appType)
{
    ATL::CStringW json;
    json.Format(
        L"{\"jsonrpc\":\"2.0\",\"method\":\"attach_application\",\"params\":{\"app_id\":\"%s\",\"login_token\":\"%s\",\"app_description\":\"%s\",\"app_type\":%d}}",
        EscapeJsonString(applicationId).GetString(),
        EscapeJsonString(loginToken).GetString(),
        EscapeJsonString(appDescription).GetString(),
        appType);
    return json;
}

ATL::CStringW BuildDetachRequestJson(const ATL::CStringW& applicationId, const ATL::CStringW& appToken)
{
    ATL::CStringW json;
    json.Format(
        L"{\"jsonrpc\":\"2.0\",\"method\":\"detach_application\",\"params\":{\"app_id\":\"%s\",\"app_token\":\"%s\"}}",
        EscapeJsonString(applicationId).GetString(),
        EscapeJsonString(appToken).GetString());
    return json;
}

ATL::CStringW BuildGetUserRequestJson(const ATL::CStringW& applicationId, const ATL::CStringW& appToken)
{
    ATL::CStringW json;
    json.Format(
        L"{\"jsonrpc\":\"2.0\",\"method\":\"get_user\",\"params\":{\"app_id\":\"%s\",\"app_token\":\"%s\"}}",
        EscapeJsonString(applicationId).GetString(),
        EscapeJsonString(appToken).GetString());
    return json;
}

bool ParseAttachResponse(const ATL::CStringW& json, ATL::CStringW& outToken)
{
    const wchar_t* s = json.GetString();
    const size_t length = static_cast<size_t>(json.GetLength());

    size_t resultPosition = 0;
    if (!FindObjectMemberPosition(s, length, 0, L"result", resultPosition) || resultPosition >= length || s[resultPosition] != L'{')
    {
        return false;
    }

    bool success = false;
    if (!ReadBooleanMember(s, length, resultPosition, L"success", success) || !success)
    {
        return false;
    }

    ATL::CStringW token;
    if (!ReadStringMember(s, length, resultPosition, L"token", token) || token.IsEmpty())
    {
        return false;
    }

    outToken = token;
    return true;
}

bool ParseDetachResponse(const ATL::CStringW& json)
{
    const wchar_t* s = json.GetString();
    const size_t length = static_cast<size_t>(json.GetLength());

    size_t resultPosition = 0;
    if (!FindObjectMemberPosition(s, length, 0, L"result", resultPosition) || resultPosition >= length || s[resultPosition] != L'{')
    {
        return false;
    }

    bool success = false;
    return ReadBooleanMember(s, length, resultPosition, L"success", success) && success;
}

bool ParseGetUserResponse(
    const ATL::CStringW& json,
    bool& outSuccess,
    ATL::CStringW& outUsername,
    ATL::CStringW& outUserId)
{
    outSuccess = false;
    const wchar_t* s = json.GetString();
    const size_t length = static_cast<size_t>(json.GetLength());

    size_t resultPosition = 0;
    if (!FindObjectMemberPosition(s, length, 0, L"result", resultPosition) || resultPosition >= length || s[resultPosition] != L'{')
    {
        return false;
    }

    bool success = false;
    if (!ReadBooleanMember(s, length, resultPosition, L"success", success))
    {
        outSuccess = false;
        return true;
    }

    outSuccess = success;
    if (!success)
    {
        return true;
    }

    ATL::CStringW username;
    ATL::CStringW userId;
    if (!ReadStringMember(s, length, resultPosition, L"username", username) || username.IsEmpty() ||
        !ReadStringMember(s, length, resultPosition, L"id", userId) || userId.IsEmpty())
    {
        return false;
    }

    outUsername = username;
    outUserId = userId;
    return true;
}

}

CAsyncRequest::~CAsyncRequest()
{
    Stop();
}

void CAsyncRequest::SendPost(ATL::CStringW url, ATL::CStringW body)
{
    m_request.headers.SetAt(L"Content-Type", L"application/x-www-form-urlencoded");
    m_request.url = url;
    m_request.rawBody = body;
    Start();
}

void CAsyncRequest::Run()
{
    lightshot::CNetworkLibraryLoader networkLoader(nullptr);

    ATL::CStringW proxyString = lightshot::RegistryReadString(L"ProxyString", L"");
    DWORD proxyType = lightshot::RegistryReadDword(L"ProxyType", 0);
    networkLoader.SetCustomProxy(proxyType, proxyString);

    CPostResponse response = networkLoader.Post(NETWORK_ENGINE_WININET, m_request);
    if (response.body.IsEmpty())
    {
        response = networkLoader.Post(NETWORK_ENGINE_CURL, m_request);
    }

    OnResponse(response.body);
}

CRequestAttachReceiver::CRequestAttachReceiver()
    : m_messageAttachDone(RegisterWindowMessageW(L"AttachRequestDone"))
{
}

bool CRequestAttachReceiver::ProcessAttachMessage(UINT message, WPARAM wParam, LPARAM , LRESULT& lResult)
{
    if (message == m_messageAttachDone)
    {
        OnAttachDone(wParam == 1);
        lResult = 0;
        return true;
    }
    return false;
}

CRequestDetachReceiver::CRequestDetachReceiver()
    : m_messageDetachDone(RegisterWindowMessageW(L"DetachRequestDone"))
{
}

bool CRequestDetachReceiver::ProcessDetachMessage(UINT message, WPARAM wParam, LPARAM , LRESULT& lResult)
{
    if (message == m_messageDetachDone)
    {
        OnDetachDone(wParam == 1);
        lResult = 0;
        return true;
    }
    return false;
}

CRequestGetUserReceiver::CRequestGetUserReceiver()
    : m_messageGetUserDone(RegisterWindowMessageW(L"GetUserRequestDone"))
{
}

bool CRequestGetUserReceiver::ProcessGetUserMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult)
{
    if (message == m_messageGetUserDone)
    {
        OnGetUserDone(wParam == 1, lParam == 1);
        lResult = 0;
        return true;
    }
    return false;
}

CRequestAttach::CRequestAttach()
    : m_cryptography(lightshot::CAesCryptography::DeriveMachineKey().GetString()),
      m_notifyWindowHandle(nullptr),
      m_messageDone(RegisterWindowMessageW(L"AttachRequestDone"))
{
}

void CRequestAttach::Execute(const ATL::CStringW& loginToken)
{
    wchar_t computerName[MAX_COMPUTERNAME_LENGTH + 1] = {};
    DWORD length = _countof(computerName);
    GetComputerNameW(computerName, &length);

    ATL::CStringW applicationId = m_cryptography.GetOrCreateApplicationId();
    ATL::CStringW body = api::BuildAttachRequestJson(applicationId, loginToken, computerName, 1);
    SendPost(api::kPrintscreenApiUrl, body);
}

void CRequestAttach::OnResponse(ATL::CStringW responseBody)
{
    WPARAM wParam = 0;
    ATL::CStringW token;
    if (!responseBody.IsEmpty() && api::ParseAttachResponse(responseBody, token))
    {
        m_cryptography.RegistryWriteEncrypted(L"token", token);
        wParam = 1;
    }
    else
    {
        lightshot::RegistryDeleteValue(L"username");
        lightshot::RegistryDeleteValue(L"userid");
        lightshot::RegistryDeleteValue(L"token");
        wParam = 0;
    }

    if (m_notifyWindowHandle != nullptr)
    {
        PostMessageW(m_notifyWindowHandle, m_messageDone, wParam, 0);
    }
}

CRequestDetach::CRequestDetach()
    : m_cryptography(lightshot::CAesCryptography::DeriveMachineKey().GetString()),
      m_notifyWindowHandle(nullptr),
      m_messageDone(RegisterWindowMessageW(L"DetachRequestDone"))
{
}

void CRequestDetach::Execute()
{
    ATL::CStringW token = m_cryptography.RegistryReadEncrypted(L"token", L"");
    ATL::CStringW applicationId = m_cryptography.GetOrCreateApplicationId();
    ATL::CStringW body = api::BuildDetachRequestJson(applicationId, token);
    SendPost(api::kPrintscreenApiUrl, body);
}

void CRequestDetach::OnResponse(ATL::CStringW responseBody)
{
    WPARAM wParam = 0;
    if (!responseBody.IsEmpty() && api::ParseDetachResponse(responseBody))
    {
        wParam = 1;
    }

    if (m_notifyWindowHandle != nullptr)
    {
        PostMessageW(m_notifyWindowHandle, m_messageDone, wParam, 0);
    }
}

CRequestGetUser::CRequestGetUser()
    : m_cryptography(lightshot::CAesCryptography::DeriveMachineKey().GetString()),
      m_notifyWindowHandle(nullptr),
      m_messageDone(RegisterWindowMessageW(L"GetUserRequestDone"))
{
}

void CRequestGetUser::Execute()
{
    ATL::CStringW token = m_cryptography.RegistryReadEncrypted(L"token", L"");
    ATL::CStringW applicationId = m_cryptography.GetOrCreateApplicationId();
    ATL::CStringW body = api::BuildGetUserRequestJson(applicationId, token);
    SendPost(api::kPrintscreenApiUrl, body);
}

void CRequestGetUser::OnResponse(ATL::CStringW responseBody)
{
    WPARAM wParam = 0;
    LPARAM lParam = 1;

    if (!responseBody.IsEmpty())
    {
        bool success = false;
        ATL::CStringW username;
        ATL::CStringW userId;
        if (api::ParseGetUserResponse(responseBody, success, username, userId))
        {
            if (success)
            {
                lightshot::RegistryWriteString(L"username", username);
                lightshot::RegistryWriteString(L"userid", userId);
                wParam = 1;
                lParam = 0;
            }
            else
            {
                lightshot::RegistryDeleteValue(L"username");
                lightshot::RegistryDeleteValue(L"userid");
                lightshot::RegistryDeleteValue(L"token");
                wParam = 0;
                lParam = 0;
            }
        }
    }

    if (m_notifyWindowHandle != nullptr)
    {
        PostMessageW(m_notifyWindowHandle, m_messageDone, wParam, lParam);
    }
}

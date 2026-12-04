#pragma once

#include <atlstr.h>
#include <windows.h>
#include <wincrypt.h>

#include "NetworkTypes.h"

namespace lightshot
{

constexpr LPCWSTR kTrayWindowTitle = L"Lightshot_Tray_Wnd";
constexpr LPCWSTR kRegistryBaseKey = L"Software\\SkillBrains\\Lightshot";

enum TrayCopyDataCommand : ULONG_PTR
{
    TRAY_COMMAND_SHOW_BALLOON = 1,
    TRAY_COMMAND_INVALID_TOKEN = 2,
    TRAY_COMMAND_OPEN_PROXY_OPTIONS = 4,
};

#pragma pack(push, 4)
struct TrayBalloonPayload
{
    wchar_t title[64];
    wchar_t text[256];
    wchar_t folderPath[1000];
    wchar_t url[1000];
    DWORD flags;
};
#pragma pack(pop)
static_assert(sizeof(TrayBalloonPayload) == 0x1224, "TrayBalloonPayload size must be 0x1224");

void SendTrayBalloon(
    HWND senderWindowHandle,
    ATL::CStringW title,
    ATL::CStringW text,
    ATL::CStringW folderPath = L"",
    ATL::CStringW url = L"");
void SendTrayCommand(HWND senderWindowHandle, TrayCopyDataCommand cmd);

HRESULT GetSystemProxyString(ATL::CStringW& outProxy);
HRESULT QueryWinInetProxyServer(ATL::CStringW& outServer);

ATL::CStringW RegistryReadString(ATL::CStringW valueName, ATL::CStringW defaultValue = L"", ATL::CStringW subKey = L"");
DWORD RegistryReadDword(ATL::CStringW valueName, DWORD defaultValue = 0, ATL::CStringW subKey = L"");
LSTATUS RegistryReadBinary(ATL::CStringW valueName, ATL::CStringW subKey, BYTE** outData, DWORD* outSize);
ATL::CStringW RegistryReadBinaryString(ATL::CStringW valueName, ATL::CStringW defaultValue = L"", ATL::CStringW subKey = L"");

LSTATUS RegistryWriteString(ATL::CStringW valueName, ATL::CStringW value, ATL::CStringW subKey = L"");
LSTATUS RegistryWriteDword(ATL::CStringW valueName, DWORD value, ATL::CStringW subKey = L"");
LSTATUS RegistryWriteBinary(ATL::CStringW valueName, const BYTE* data, DWORD size, ATL::CStringW subKey = L"");
LSTATUS RegistryWriteBinaryString(ATL::CStringW valueName, ATL::CStringW value, ATL::CStringW subKey = L"");
LSTATUS RegistryDeleteValue(ATL::CStringW valueName, ATL::CStringW subKey = L"");

ATL::CStringW GetModuleFilePath(HMODULE moduleHandle);
ATL::CStringW GetModuleDirectory(HMODULE moduleHandle);
ATL::CStringW GetHostApplicationName();
bool GetModuleProductInfo(HMODULE moduleHandle, ATL::CStringW& outProductName, ATL::CStringW& outProductVersion);

BOOL ComputeMD5(const BYTE* data, DWORD length, BYTE outDigest[16]);
ATL::CStringW ComputeMD5Hex(const BYTE* data, DWORD length);
ATL::CStringW ComputeMD5HexString(const ATL::CStringA& text);

class CAesCryptography
{
public:
    explicit CAesCryptography(const char* key16Bytes);
    bool EncryptToBase64(ATL::CStringW plainText, ATL::CStringW& outBase64) const;
    bool DecryptFromBase64(ATL::CStringW base64Text, ATL::CStringW& outPlain) const;

    LSTATUS RegistryWriteEncrypted(ATL::CStringW valueName, ATL::CStringW value) const;
    ATL::CStringW RegistryReadEncrypted(ATL::CStringW valueName, ATL::CStringW defaultValue = L"") const;
    ATL::CStringW GetOrCreateApplicationId() const;

    static ATL::CStringA DeriveMachineKey();
    static ATL::CStringA DeriveUploadSecretKey();

private:
    bool ImportAesKey(HCRYPTPROV* outProviderHandle, HCRYPTKEY* outKeyHandle) const;
    bool EncryptRaw(const BYTE* inputData, DWORD inputLength, BYTE* outputBuffer, DWORD* outLength) const;
    bool DecryptRaw(const BYTE* inputData, DWORD inputLength, BYTE* outputBuffer, DWORD* outLength) const;

    BYTE m_initializationVector[16];
    BYTE m_key[16];
};

BOOL CopyStringToClipboard(ATL::CStringW text);

class CNetworkLibraryLoader
{
public:
    explicit CNetworkLibraryLoader(HMODULE anchorModuleHandle);
    ~CNetworkLibraryLoader();

    void SetCustomProxy(DWORD proxyType, ATL::CStringW proxyString);
    ATL::CStringW UrlReadToString(ATL::CStringW url);
    CPostResponse Post(int engineType, const CPostRequest& request);

private:
    typedef void(__stdcall* SetCustomProxyExportFunction)(DWORD, ATL::CStringW);
    typedef ATL::CStringW(__stdcall* UrlReadToStringFunction)(ATL::CStringW);
    typedef CPostResponse(__stdcall* PostExportFunction)(int, const CPostRequest&);

    HMODULE m_moduleHandle = nullptr;
    SetCustomProxyExportFunction m_setCustomProxyFunction = nullptr;
    UrlReadToStringFunction m_urlReadToStringFunction = nullptr;
    PostExportFunction m_postFunction = nullptr;
};

}

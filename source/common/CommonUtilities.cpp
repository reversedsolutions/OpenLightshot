#include "CommonUtilities.h"

#include <atlbase.h>
#include <atlconv.h>
#include <objbase.h>
#include <shlwapi.h>
#include <wincrypt.h>
#include <wininet.h>
#include <cstring>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "version.lib")
#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace lightshot
{

namespace
{

const char kBase64Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int Base64EncodeGetRequiredLength(int sourceLength)
{
    long long returnValue = (static_cast<long long>(sourceLength) * 4) / 3 + 4;
    returnValue += (returnValue / 76) * 2 + 2;
    return static_cast<int>(returnValue);
}

bool Base64EncodeRaw(const BYTE* sourceData, int sourceLength, char* destinationBuffer, int* destinationLength)
{
    if (!sourceData || !destinationBuffer || !destinationLength)
    {
        return false;
    }
    if (*destinationLength < Base64EncodeGetRequiredLength(sourceLength))
    {
        return false;
    }

    int writtenCount = 0;
    int encodedBlockLength = (sourceLength / 3) * 4;
    int lineCount = encodedBlockLength / 76;
    int blocksPerLine = 19;

    for (int i = 0; i <= lineCount; ++i)
    {
        if (i == lineCount)
        {
            blocksPerLine = (encodedBlockLength % 76) / 4;
        }

        for (int j = 0; j < blocksPerLine; ++j)
        {
            DWORD currentBlock = (static_cast<DWORD>(sourceData[0]) << 16) |
                           (static_cast<DWORD>(sourceData[1]) << 8) |
                           static_cast<DWORD>(sourceData[2]);
            sourceData += 3;

            destinationBuffer[0] = kBase64Alphabet[(currentBlock >> 18) & 0x3F];
            destinationBuffer[1] = kBase64Alphabet[(currentBlock >> 12) & 0x3F];
            destinationBuffer[2] = kBase64Alphabet[(currentBlock >> 6) & 0x3F];
            destinationBuffer[3] = kBase64Alphabet[currentBlock & 0x3F];
            destinationBuffer += 4;
        }

        writtenCount += blocksPerLine * 4;
        destinationBuffer[0] = '\r';
        destinationBuffer[1] = '\n';
        destinationBuffer += 2;
        writtenCount += 2;
    }

    if (writtenCount > 0)
    {
        destinationBuffer -= 2;
        writtenCount -= 2;
    }

    int remainder = sourceLength % 3;
    if (remainder == 0)
    {
        *destinationLength = writtenCount;
        return true;
    }

    DWORD currentBlock = 0;
    for (int i = 0; i < 3; ++i)
    {
        currentBlock <<= 8;
        if (i < remainder)
        {
            currentBlock |= *sourceData++;
        }
    }

    int outputCharacters = remainder + 1;
    for (int i = 0; i < outputCharacters; ++i)
    {
        *destinationBuffer++ = kBase64Alphabet[(currentBlock >> 18) & 0x3F];
        currentBlock <<= 6;
    }

    int paddingCharacters = 4 - outputCharacters;
    for (int i = 0; i < paddingCharacters; ++i)
    {
        *destinationBuffer++ = '=';
    }

    *destinationLength = writtenCount + outputCharacters + paddingCharacters;
    return true;
}

int DecodeBase64Character(int character)
{
    if (character >= 'A' && character <= 'Z') return character - 'A';
    if (character >= 'a' && character <= 'z') return character - 'a' + 26;
    if (character >= '0' && character <= '9') return character - '0' + 52;
    if (character == '+') return 62;
    if (character == '/') return 63;
    return -1;
}

bool Base64DecodeRaw(const char* sourceString, int sourceLength, BYTE* destinationBuffer, int* destinationLength)
{
    if (!sourceString || !destinationLength)
    {
        return false;
    }

    const char* sourceEnd = sourceString + sourceLength;
    int writtenCount = 0;
    bool overflowed = (destinationBuffer == nullptr);

    while (sourceString < sourceEnd && *sourceString != '\0')
    {
        DWORD currentBlock = 0;
        int bitCount = 0;
        int i = 0;

        while (i < 4 && sourceString < sourceEnd)
        {
            int characterValue = DecodeBase64Character(static_cast<unsigned char>(*sourceString));
            ++sourceString;
            if (characterValue != -1)
            {
                currentBlock = (currentBlock << 6) | static_cast<DWORD>(characterValue);
                bitCount += 6;
                ++i;
            }
        }

        if (!overflowed && (writtenCount + (bitCount / 8) > *destinationLength))
        {
            overflowed = true;
        }

        currentBlock <<= (24 - bitCount);
        int outputByteCount = bitCount / 8;
        for (int b = 0; b < outputByteCount; ++b)
        {
            if (!overflowed)
            {
                *destinationBuffer++ = static_cast<BYTE>((currentBlock >> 16) & 0xFF);
            }
            currentBlock <<= 8;
            ++writtenCount;
        }
    }

    *destinationLength = writtenCount;
    return !overflowed;
}

ATL::CStringW BuildRegistryPath(const ATL::CStringW& subKey)
{
    ATL::CStringW path(kRegistryBaseKey);
    if (!subKey.IsEmpty())
    {
        path += L"\\";
        path += subKey;
    }
    return path;
}

}

void SendTrayBalloon(
    HWND senderWindowHandle,
    ATL::CStringW title,
    ATL::CStringW text,
    ATL::CStringW folderPath,
    ATL::CStringW url)
{
    HWND trayWindowHandle = ::FindWindowW(nullptr, kTrayWindowTitle);
    if (trayWindowHandle == nullptr)
    {
        return;
    }

    TrayBalloonPayload payload = {};
    wcsncpy_s(payload.title, _countof(payload.title), title.GetString(), _TRUNCATE);
    wcsncpy_s(payload.text, _countof(payload.text), text.GetString(), _TRUNCATE);

    if (!folderPath.IsEmpty())
    {
        wcsncpy_s(payload.folderPath, _countof(payload.folderPath), folderPath.GetString(), _TRUNCATE);
        payload.flags |= 1u;
    }
    if (!url.IsEmpty())
    {
        wcsncpy_s(payload.url, _countof(payload.url), url.GetString(), _TRUNCATE);
        payload.flags |= 2u;
    }

    COPYDATASTRUCT copyData = {};
    copyData.dwData = TRAY_COMMAND_SHOW_BALLOON;
    copyData.cbData = sizeof(payload);
    copyData.lpData = &payload;

    ::SendMessageW(trayWindowHandle, WM_COPYDATA, reinterpret_cast<WPARAM>(senderWindowHandle), reinterpret_cast<LPARAM>(&copyData));
}

void SendTrayCommand(HWND senderWindowHandle, TrayCopyDataCommand cmd)
{
    HWND trayWindowHandle = ::FindWindowW(nullptr, kTrayWindowTitle);
    if (trayWindowHandle == nullptr)
    {
        return;
    }

    COPYDATASTRUCT copyData = {};
    copyData.dwData = cmd;
    copyData.cbData = 0;
    copyData.lpData = nullptr;

    ::SendMessageW(trayWindowHandle, WM_COPYDATA, reinterpret_cast<WPARAM>(senderWindowHandle), reinterpret_cast<LPARAM>(&copyData));
}

HRESULT QueryWinInetProxyServer(ATL::CStringW& outServer)
{
    INTERNET_PER_CONN_OPTIONW option = {};
    option.dwOption = INTERNET_PER_CONN_PROXY_SERVER;

    INTERNET_PER_CONN_OPTION_LISTW list = {};
    list.dwSize = sizeof(list);
    list.pszConnection = nullptr;
    list.dwOptionCount = 1;
    list.dwOptionError = 0;
    list.pOptions = &option;

    DWORD listSize = sizeof(list);
    if (::InternetQueryOptionW(nullptr, INTERNET_OPTION_PER_CONNECTION_OPTION, &list, &listSize) &&
        option.Value.pszValue != nullptr)
    {
        outServer = option.Value.pszValue;
        ::GlobalFree(option.Value.pszValue);
        return S_OK;
    }

    return E_FAIL;
}

HRESULT GetSystemProxyString(ATL::CStringW& outProxy)
{
    outProxy.Empty();

    INTERNET_PER_CONN_OPTIONW flagOption = {};
    flagOption.dwOption = INTERNET_PER_CONN_FLAGS;

    INTERNET_PER_CONN_OPTION_LISTW list = {};
    list.dwSize = sizeof(list);
    list.pszConnection = nullptr;
    list.dwOptionCount = 1;
    list.dwOptionError = 0;
    list.pOptions = &flagOption;

    DWORD listSize = sizeof(list);
    DWORD flags = 0;
    if (::InternetQueryOptionW(nullptr, INTERNET_OPTION_PER_CONNECTION_OPTION, &list, &listSize))
    {
        flags = flagOption.Value.dwValue;
    }

    if ((flags & PROXY_TYPE_PROXY) == 0)
    {
        return E_FAIL;
    }

    ATL::CStringW rawProxy;
    QueryWinInetProxyServer(rawProxy);

    if (rawProxy.Find(L"=") == -1)
    {
        outProxy = rawProxy;
        return S_OK;
    }

    int httpPosition = rawProxy.Find(L"http=");
    if (httpPosition == -1)
    {
        return E_FAIL;
    }

    int start = httpPosition + 5;
    if (start >= rawProxy.GetLength())
    {
        return E_FAIL;
    }

    int semicolonPosition = rawProxy.Find(L";", start);
    if (semicolonPosition == -1)
    {
        outProxy = rawProxy.Mid(start, rawProxy.GetLength() - start);
    }
    else
    {
        outProxy = rawProxy.Mid(start, semicolonPosition - start);
    }

    return S_OK;
}

ATL::CStringW RegistryReadString(ATL::CStringW valueName, ATL::CStringW defaultValue, ATL::CStringW subKey)
{
    ATL::CRegKey key;
    if (key.Open(HKEY_CURRENT_USER, BuildRegistryPath(subKey), KEY_READ) == ERROR_SUCCESS)
    {
        DWORD type = 0;
        DWORD bytes = 0;
        if (::RegQueryValueExW(key.m_hKey, valueName, nullptr, &type, nullptr, &bytes) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ))
        {
            ULONG chars = bytes / sizeof(wchar_t);
            ATL::CStringW result;
            LPWSTR buffer = result.GetBuffer(static_cast<int>(chars) + 1);
            if (key.QueryStringValue(valueName, buffer, &chars) == ERROR_SUCCESS)
            {
                result.ReleaseBuffer();
                return result;
            }
            result.ReleaseBuffer(0);
        }
    }
    return defaultValue;
}

DWORD RegistryReadDword(ATL::CStringW valueName, DWORD defaultValue, ATL::CStringW subKey)
{
    ATL::CRegKey key;
    if (key.Open(HKEY_CURRENT_USER, BuildRegistryPath(subKey), KEY_READ) == ERROR_SUCCESS)
    {
        DWORD value = 0;
        if (key.QueryDWORDValue(valueName, value) == ERROR_SUCCESS)
        {
            return value;
        }
    }
    return defaultValue;
}

LSTATUS RegistryReadBinary(ATL::CStringW valueName, ATL::CStringW subKey, BYTE** outData, DWORD* outSize)
{
    if (!outData || !outSize)
    {
        return ERROR_INVALID_PARAMETER;
    }
    *outData = nullptr;
    *outSize = 0;

    ATL::CRegKey key;
    if (key.Open(HKEY_CURRENT_USER, BuildRegistryPath(subKey), KEY_READ) != ERROR_SUCCESS)
    {
        return ERROR_FUNCTION_FAILED;
    }

    DWORD type = 0;
    DWORD bytes = 0;
    LSTATUS status = ::RegQueryValueExW(key.m_hKey, valueName, nullptr, &type, nullptr, &bytes);
    if (status != ERROR_SUCCESS || type != REG_BINARY)
    {
        return ERROR_FUNCTION_FAILED;
    }

    BYTE* buffer = static_cast<BYTE*>(malloc(bytes > 0 ? bytes : 1));
    if (!buffer)
    {
        return ERROR_OUTOFMEMORY;
    }

    status = ::RegQueryValueExW(key.m_hKey, valueName, nullptr, &type, buffer, &bytes);
    if (status != ERROR_SUCCESS || type != REG_BINARY)
    {
        free(buffer);
        return (status == ERROR_SUCCESS) ? ERROR_INVALID_DATA : status;
    }

    *outData = buffer;
    *outSize = bytes;
    return ERROR_SUCCESS;
}

ATL::CStringW RegistryReadBinaryString(ATL::CStringW valueName, ATL::CStringW defaultValue, ATL::CStringW subKey)
{
    BYTE* data = nullptr;
    DWORD size = 0;
    if (RegistryReadBinary(valueName, subKey, &data, &size) == ERROR_SUCCESS && data != nullptr)
    {
        int chars = static_cast<int>(size / sizeof(wchar_t));
        ATL::CStringW result;
        if (chars > 0)
        {
            LPWSTR buffer = result.GetBuffer(chars);
            memcpy(buffer, data, chars * sizeof(wchar_t));
            result.ReleaseBuffer(chars);
        }
        free(data);
        return result;
    }
    return defaultValue;
}

LSTATUS RegistryWriteString(ATL::CStringW valueName, ATL::CStringW value, ATL::CStringW subKey)
{
    ATL::CRegKey key;
    if (key.Create(HKEY_CURRENT_USER, BuildRegistryPath(subKey)) != ERROR_SUCCESS)
    {
        return ERROR_FUNCTION_FAILED;
    }
    return key.SetStringValue(valueName, value);
}

LSTATUS RegistryWriteDword(ATL::CStringW valueName, DWORD value, ATL::CStringW subKey)
{
    ATL::CRegKey key;
    if (key.Create(HKEY_CURRENT_USER, BuildRegistryPath(subKey)) != ERROR_SUCCESS)
    {
        return ERROR_FUNCTION_FAILED;
    }
    return key.SetDWORDValue(valueName, value);
}

LSTATUS RegistryWriteBinary(ATL::CStringW valueName, const BYTE* data, DWORD size, ATL::CStringW subKey)
{
    ATL::CRegKey key;
    if (key.Create(HKEY_CURRENT_USER, BuildRegistryPath(subKey)) != ERROR_SUCCESS)
    {
        return ERROR_FUNCTION_FAILED;
    }
    return ::RegSetValueExW(key.m_hKey, valueName, 0, REG_BINARY, data, size);
}

LSTATUS RegistryWriteBinaryString(ATL::CStringW valueName, ATL::CStringW value, ATL::CStringW subKey)
{
    DWORD bytes = static_cast<DWORD>(value.GetLength() * sizeof(wchar_t));
    return RegistryWriteBinary(valueName, reinterpret_cast<const BYTE*>(value.GetString()), bytes, subKey);
}

LSTATUS RegistryDeleteValue(ATL::CStringW valueName, ATL::CStringW subKey)
{
    ATL::CRegKey key;
    if (key.Open(HKEY_CURRENT_USER, BuildRegistryPath(subKey), KEY_SET_VALUE) != ERROR_SUCCESS)
    {
        return ERROR_FUNCTION_FAILED;
    }
    return key.DeleteValue(valueName);
}

ATL::CStringW GetModuleFilePath(HMODULE moduleHandle)
{
    ATL::CStringW path;
    DWORD capacity = 2000;
    ::SetLastError(0);
    DWORD length = ::GetModuleFileNameW(moduleHandle, path.GetBuffer(static_cast<int>(capacity)), capacity);
    if (length == capacity || ::GetLastError() == ERROR_INSUFFICIENT_BUFFER)
    {
        capacity = 10000;
        length = ::GetModuleFileNameW(moduleHandle, path.GetBuffer(static_cast<int>(capacity)), capacity);
    }
    if (length != 0 && length != capacity && ::GetLastError() != ERROR_INSUFFICIENT_BUFFER)
    {
        path.ReleaseBuffer(static_cast<int>(length));
        return path;
    }
    path.ReleaseBuffer(0);
    return L"";
}

ATL::CStringW GetModuleDirectory(HMODULE moduleHandle)
{
    ATL::CStringW path = GetModuleFilePath(moduleHandle);
    if (path.IsEmpty())
    {
        return L"";
    }
    ::PathRemoveFileSpecW(path.GetBuffer(path.GetLength() + 1));
    path.ReleaseBuffer();
    ::PathAddBackslashW(path.GetBuffer(path.GetLength() + 2));
    path.ReleaseBuffer();
    return path;
}

ATL::CStringW GetHostApplicationName()
{
    ATL::CStringW processPath = GetModuleFilePath(nullptr);
    if (processPath.Find(L"plugin-container.exe") != -1 || processPath.Find(L"firefox.exe") != -1)
    {
        return L"firefox.exe";
    }
    int slash = processPath.ReverseFind(L'\\');
    if (slash >= 0)
    {
        return processPath.Mid(slash + 1);
    }
    return processPath.IsEmpty() ? ATL::CStringW(L"Lightshot.exe") : processPath;
}

bool GetModuleProductInfo(HMODULE moduleHandle, ATL::CStringW& outProductName, ATL::CStringW& outProductVersion)
{
    ATL::CStringW path = GetModuleFilePath(moduleHandle);
    if (path.IsEmpty() || !::PathFileExistsW(path))
    {
        return false;
    }

    DWORD handle = 0;
    DWORD size = ::GetFileVersionInfoSizeW(path, &handle);
    if (size == 0)
    {
        return false;
    }

    BYTE* block = static_cast<BYTE*>(malloc(size));
    if (!block)
    {
        return false;
    }

    bool succeeded = false;
    if (::GetFileVersionInfoW(path, 0, size, block))
    {
        LPVOID productNamePointer = nullptr;
        UINT productNameLength = 0;
        LPVOID productVersionPointer = nullptr;
        UINT productVersionLength = 0;
        if (::VerQueryValueW(block, L"\\StringFileInfo\\000004b0\\ProductName", &productNamePointer, &productNameLength) &&
            ::VerQueryValueW(block, L"\\StringFileInfo\\000004b0\\ProductVersion", &productVersionPointer, &productVersionLength))
        {
            outProductName = ATL::CStringW(static_cast<LPCWSTR>(productNamePointer), static_cast<int>(productNameLength));
            outProductVersion = ATL::CStringW(static_cast<LPCWSTR>(productVersionPointer), static_cast<int>(productVersionLength));
            succeeded = true;
        }
    }

    free(block);
    return succeeded;
}

BOOL ComputeMD5(const BYTE* data, DWORD length, BYTE outDigest[16])
{
    HCRYPTPROV providerHandle = 0;
    HCRYPTHASH hashHandle = 0;
    BOOL succeeded = ::CryptAcquireContextW(&providerHandle, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT);
    if (succeeded)
    {
        succeeded = ::CryptCreateHash(providerHandle, CALG_MD5, 0, 0, &hashHandle);
        if (succeeded)
        {
            succeeded = ::CryptHashData(hashHandle, data, length, 0);
            if (succeeded)
            {
                DWORD hashLength = 16;
                succeeded = ::CryptGetHashParam(hashHandle, HP_HASHVAL, outDigest, &hashLength, 0);
            }
            ::CryptDestroyHash(hashHandle);
        }
        ::CryptReleaseContext(providerHandle, 0);
    }
    return succeeded;
}

ATL::CStringW ComputeMD5Hex(const BYTE* data, DWORD length)
{
    BYTE digest[16] = {};
    ComputeMD5(data, length, digest);

    ATL::CStringW hex;
    hex.Format(
        L"%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
        digest[0], digest[1], digest[2], digest[3],
        digest[4], digest[5], digest[6], digest[7],
        digest[8], digest[9], digest[10], digest[11],
        digest[12], digest[13], digest[14], digest[15]);
    return hex;
}

ATL::CStringW ComputeMD5HexString(const ATL::CStringA& text)
{
    return ComputeMD5Hex(reinterpret_cast<const BYTE*>(text.GetString()), static_cast<DWORD>(text.GetLength()));
}

CAesCryptography::CAesCryptography(const char* key16Bytes)
{
    memset(m_initializationVector, 0, sizeof(m_initializationVector));
    memset(m_key, 0, sizeof(m_key));
    if (key16Bytes != nullptr)
    {
        memcpy(m_key, key16Bytes, 16);
    }
}

bool CAesCryptography::ImportAesKey(HCRYPTPROV* outProviderHandle, HCRYPTKEY* outKeyHandle) const
{
    struct PlainTextKeyBlob128
    {
        BLOBHEADER header;
        DWORD cbKeySize;
        BYTE rgbKeyData[16];
    };

    PlainTextKeyBlob128 blob = {};
    blob.header.bType = PLAINTEXTKEYBLOB;
    blob.header.bVersion = CUR_BLOB_VERSION;
    blob.header.reserved = 0;
    blob.header.aiKeyAlg = CALG_AES_128;
    blob.cbKeySize = 16;
    memcpy(blob.rgbKeyData, m_key, 16);

    if (!::CryptAcquireContextW(outProviderHandle, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
    {
        return false;
    }

    if (!::CryptImportKey(*outProviderHandle, reinterpret_cast<const BYTE*>(&blob), sizeof(blob), 0, 0, outKeyHandle))
    {
        ::CryptReleaseContext(*outProviderHandle, 0);
        *outProviderHandle = 0;
        return false;
    }
    return true;
}

bool CAesCryptography::EncryptRaw(const BYTE* inputData, DWORD inputLength, BYTE* outputBuffer, DWORD* outLength) const
{
    HCRYPTPROV providerHandle = 0;
    HCRYPTKEY keyHandle = 0;
    bool succeeded = false;

    if (ImportAesKey(&providerHandle, &keyHandle))
    {
        ::CryptSetKeyParam(keyHandle, KP_IV, m_initializationVector, 0);
        DWORD mode = CRYPT_MODE_CBC;
        ::CryptSetKeyParam(keyHandle, KP_MODE, reinterpret_cast<const BYTE*>(&mode), 0);

        if (*outLength >= inputLength)
        {
            memcpy(outputBuffer, inputData, inputLength);
            DWORD dataLength = inputLength;
            if (::CryptEncrypt(keyHandle, 0, TRUE, 0, outputBuffer, &dataLength, *outLength))
            {
                *outLength = dataLength;
                succeeded = true;
            }
        }
    }

    if (keyHandle != 0) ::CryptDestroyKey(keyHandle);
    if (providerHandle != 0) ::CryptReleaseContext(providerHandle, 0);
    return succeeded;
}

bool CAesCryptography::DecryptRaw(const BYTE* inputData, DWORD inputLength, BYTE* outputBuffer, DWORD* outLength) const
{
    HCRYPTPROV providerHandle = 0;
    HCRYPTKEY keyHandle = 0;
    bool succeeded = false;

    if (ImportAesKey(&providerHandle, &keyHandle))
    {
        ::CryptSetKeyParam(keyHandle, KP_IV, m_initializationVector, 0);
        DWORD mode = CRYPT_MODE_CBC;
        ::CryptSetKeyParam(keyHandle, KP_MODE, reinterpret_cast<const BYTE*>(&mode), 0);

        if (*outLength >= inputLength)
        {
            memcpy(outputBuffer, inputData, inputLength);
            DWORD dataLength = inputLength;
            if (::CryptDecrypt(keyHandle, 0, TRUE, 0, outputBuffer, &dataLength))
            {
                *outLength = dataLength;
                succeeded = true;
            }
        }
    }

    if (keyHandle != 0) ::CryptDestroyKey(keyHandle);
    if (providerHandle != 0) ::CryptReleaseContext(providerHandle, 0);
    return succeeded;
}

bool CAesCryptography::EncryptToBase64(ATL::CStringW plainText, ATL::CStringW& outBase64) const
{
    ATL::CStringA utf8 = ATL::CW2A(plainText, CP_UTF8);
    DWORD sourceLength = static_cast<DWORD>(utf8.GetLength());
    DWORD encryptedBufferLength = sourceLength + 32;
    BYTE* encryptedBuffer = static_cast<BYTE*>(malloc(encryptedBufferLength));
    if (!encryptedBuffer)
    {
        return false;
    }

    bool succeeded = false;
    if (EncryptRaw(reinterpret_cast<const BYTE*>(utf8.GetString()), sourceLength, encryptedBuffer, &encryptedBufferLength))
    {
        int base64Capacity = Base64EncodeGetRequiredLength(static_cast<int>(encryptedBufferLength)) + 1;
        char* base64Buffer = static_cast<char*>(calloc(static_cast<size_t>(base64Capacity), 1));
        if (base64Buffer)
        {
            int base64Length = base64Capacity;
            if (Base64EncodeRaw(encryptedBuffer, static_cast<int>(encryptedBufferLength), base64Buffer, &base64Length) && base64Length > 0)
            {
                outBase64 = ATL::CA2W(base64Buffer, CP_UTF8);
                succeeded = true;
            }
            free(base64Buffer);
        }
    }

    free(encryptedBuffer);
    return succeeded;
}

bool CAesCryptography::DecryptFromBase64(ATL::CStringW base64Text, ATL::CStringW& outPlain) const
{
    ATL::CStringA base64Ascii = ATL::CW2A(base64Text, CP_UTF8);
    int decodedLength = base64Ascii.GetLength();
    if (decodedLength <= 0)
    {
        return false;
    }

    BYTE* rawCipher = static_cast<BYTE*>(malloc(static_cast<size_t>(decodedLength)));
    if (!rawCipher)
    {
        return false;
    }

    bool succeeded = false;
    if (Base64DecodeRaw(base64Ascii.GetString(), base64Ascii.GetLength(), rawCipher, &decodedLength) && decodedLength > 0)
    {
        BYTE* rawPlain = static_cast<BYTE*>(malloc(static_cast<size_t>(decodedLength) + 1));
        if (rawPlain)
        {
            DWORD plainLength = static_cast<DWORD>(decodedLength);
            if (DecryptRaw(rawCipher, static_cast<DWORD>(decodedLength), rawPlain, &plainLength))
            {
                ATL::CStringA utf8Plain(reinterpret_cast<const char*>(rawPlain), static_cast<int>(plainLength));
                outPlain = ATL::CA2W(utf8Plain, CP_UTF8);
                succeeded = true;
            }
            free(rawPlain);
        }
    }

    free(rawCipher);
    return succeeded;
}

LSTATUS CAesCryptography::RegistryWriteEncrypted(ATL::CStringW valueName, ATL::CStringW value) const
{
    ATL::CStringW encrypted;
    if (EncryptToBase64(value, encrypted) && !encrypted.IsEmpty())
    {
        return RegistryWriteBinaryString(valueName + L"_e", encrypted);
    }
    return RegistryWriteBinaryString(valueName, value);
}

ATL::CStringW CAesCryptography::RegistryReadEncrypted(ATL::CStringW valueName, ATL::CStringW defaultValue) const
{
    ATL::CStringW encryptedValue = RegistryReadBinaryString(valueName + L"_e", L"");
    ATL::CStringW result;
    if (!encryptedValue.IsEmpty())
    {
        DecryptFromBase64(encryptedValue, result);
    }
    else
    {
        result = RegistryReadBinaryString(valueName, defaultValue);
    }

    if (result.IsEmpty())
    {
        result = defaultValue;
    }
    return result;
}

ATL::CStringW CAesCryptography::GetOrCreateApplicationId() const
{
    ATL::CStringW applicationId = RegistryReadEncrypted(L"appId", L"");
    if (applicationId.IsEmpty())
    {
        GUID guid = {};
        ::CoCreateGuid(&guid);
        OLECHAR buffer[64] = {};
        ::StringFromGUID2(guid, buffer, 64);
        applicationId = buffer;
        RegistryWriteEncrypted(L"appId", applicationId);
    }
    return applicationId;
}

ATL::CStringA CAesCryptography::DeriveMachineKey()
{
    ATL::CStringA seed;
    ATL::CRegKey key;
    if (key.Open(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", KEY_READ | KEY_WOW64_64KEY) == ERROR_SUCCESS)
    {
        wchar_t guidBuffer[100] = {};
        ULONG chars = _countof(guidBuffer);
        if (key.QueryStringValue(L"MachineGuid", guidBuffer, &chars) == ERROR_SUCCESS)
        {
            seed += ATL::CW2A(guidBuffer, CP_UTF8);
        }
    }

    for (int i = 5000; i <= 7999; ++i)
    {
        if ((i % 59 == 0) || (i % 97 == 0))
        {
            ATL::CStringA count;
            count.Format("%d", i);
            seed += count;
        }
    }

    ATL::CStringW md5HexString = ComputeMD5HexString(seed);
    ATL::CStringA md5Ascii = ATL::CW2A(md5HexString, CP_ACP);
    return md5Ascii.Left(16);
}

ATL::CStringA CAesCryptography::DeriveUploadSecretKey()
{
    ATL::CStringA seed;
    for (int i = 15000; i <= 15999; ++i)
    {
        if ((i % 39 == 16) || (i % 61 == 19))
        {
            ATL::CStringA count;
            count.Format("%d", i);
            seed += count;
        }
    }

    ATL::CStringW md5HexString = ComputeMD5HexString(seed);
    ATL::CStringA md5Ascii = ATL::CW2A(md5HexString, CP_ACP);
    return md5Ascii.Left(16);
}

BOOL CopyStringToClipboard(ATL::CStringW text)
{
    if (!::OpenClipboard(nullptr))
    {
        return FALSE;
    }
    if (!::EmptyClipboard())
    {
        ::CloseClipboard();
        return FALSE;
    }

    ATL::CStringA ansi = ATL::CW2A(text, CP_ACP);
    SIZE_T bytes = static_cast<SIZE_T>(ansi.GetLength()) + 1;
    HGLOBAL memoryHandle = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memoryHandle != nullptr)
    {
        void* destinationPointer = ::GlobalLock(memoryHandle);
        if (destinationPointer != nullptr)
        {
            memcpy(destinationPointer, ansi.GetString(), bytes);
            ::GlobalUnlock(memoryHandle);
        }
        ::SetClipboardData(CF_TEXT, memoryHandle);
    }

    ::CloseClipboard();
    return TRUE;
}

CNetworkLibraryLoader::CNetworkLibraryLoader(HMODULE anchorModuleHandle)
{
    ATL::CStringW dllPath = GetModuleDirectory(anchorModuleHandle);
    ::PathAppendW(dllPath.GetBuffer(MAX_PATH * 4), L"net.dll");
    dllPath.ReleaseBuffer();

    if (::PathFileExistsW(dllPath))
    {
        m_moduleHandle = ::LoadLibraryW(dllPath);
        if (m_moduleHandle != nullptr)
        {
            m_setCustomProxyFunction = reinterpret_cast<SetCustomProxyExportFunction>(::GetProcAddress(m_moduleHandle, "SetCustomProxyExp"));
            m_urlReadToStringFunction = reinterpret_cast<UrlReadToStringFunction>(::GetProcAddress(m_moduleHandle, "UrlReadToString"));
            m_postFunction = reinterpret_cast<PostExportFunction>(::GetProcAddress(m_moduleHandle, "PostExp"));
        }
    }
}

CNetworkLibraryLoader::~CNetworkLibraryLoader()
{
    if (m_moduleHandle != nullptr)
    {
        ::FreeLibrary(m_moduleHandle);
        m_moduleHandle = nullptr;
    }
}

void CNetworkLibraryLoader::SetCustomProxy(DWORD proxyType, ATL::CStringW proxyString)
{
    if (m_setCustomProxyFunction != nullptr)
    {
        m_setCustomProxyFunction(proxyType, proxyString);
    }
}

ATL::CStringW CNetworkLibraryLoader::UrlReadToString(ATL::CStringW url)
{
    if (m_urlReadToStringFunction != nullptr)
    {
        return m_urlReadToStringFunction(url);
    }
    return L"";
}

CPostResponse CNetworkLibraryLoader::Post(int engineType, const CPostRequest& request)
{
    if (m_postFunction != nullptr)
    {
        return m_postFunction(engineType, request);
    }
    return CPostResponse();
}

}

#include "ApplicationHelpers.h"

#include "CommonUtilities.h"

#include <shlwapi.h>
#include <stdlib.h>
#include <time.h>

#pragma comment(lib, "shlwapi.lib")

namespace
{

bool EnumerateDirectoryFiles(ATL::CStringW dirPath, ATL::CAtlList<ATL::CStringW>& outFiles)
{
    if (!PathFileExistsW(dirPath) || !PathIsDirectoryW(dirPath))
    {
        return false;
    }

    ATL::CStringW pattern = dirPath + L"*.*";
    WIN32_FIND_DATAW findData = {};
    HANDLE findHandle = FindFirstFileW(pattern, &findData);
    if (findHandle == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    do
    {
        ATL::CStringW name(findData.cFileName);
        if (name != L"." && name != L"..")
        {
            outFiles.AddTail(dirPath + name);
        }
    } while (FindNextFileW(findHandle, &findData));

    FindClose(findHandle);
    return true;
}

}

CApplicationLocalizer& CApplicationLocalizer::Instance()
{
    static CApplicationLocalizer instance;
    return instance;
}

CApplicationLocalizer::CApplicationLocalizer()
{
    MigrateLegacyLocaleCodes();
    m_localeData = LoadLocaleFile(L"");
}

void CApplicationLocalizer::MigrateLegacyLocaleCodes()
{
    ATL::CAtlMap<ATL::CStringW, ATL::CStringW> mapping;
    mapping.SetAt(L"CH-SM", L"ZH-CN");
    mapping.SetAt(L"CH-TR", L"ZH-TW");
    mapping.SetAt(L"GR", L"EL");
    mapping.SetAt(L"JP", L"JA");
    mapping.SetAt(L"NO", L"NB-NO");
    mapping.SetAt(L"PT", L"PT-PT");
    mapping.SetAt(L"UA", L"UK");

    ATL::CStringW current = GetCurrentLocaleCode();
    current.MakeUpper();

    ATL::CStringW replacement;
    if (mapping.Lookup(current, replacement))
    {
        SetCurrentLocaleCode(replacement);
    }
}

ATL::CStringW CApplicationLocalizer::GetLocalesDirectory()
{
    ATL::CStringW baseDirectory = lightshot::GetModuleDirectory(nullptr);
    if (baseDirectory.IsEmpty())
    {
        return L"";
    }

    wchar_t buffer[MAX_PATH] = {};
    wcsncpy_s(buffer, baseDirectory, _TRUNCATE);
    PathAppendW(buffer, L"locales\\");
    PathAddBackslashW(buffer);

    wchar_t canonicalCode[MAX_PATH] = {};
    if (PathCanonicalizeW(canonicalCode, buffer))
    {
        return canonicalCode;
    }
    return buffer;
}

ATL::CStringW CApplicationLocalizer::GetCurrentLocaleCode()
{
    return lightshot::RegistryReadString(L"Locale", L"EN");
}

void CApplicationLocalizer::SetCurrentLocaleCode(ATL::CStringW code)
{
    lightshot::RegistryWriteString(L"Locale", code);
    Instance().Reload();
}

ATL::CStringW CApplicationLocalizer::LoadLocaleFile(ATL::CStringW filePath)
{
    ATL::CStringW path = filePath;
    if (path.IsEmpty())
    {
        path = GetLocalesDirectory();
        if (!PathFileExistsW(path))
        {
            return L"";
        }
        wchar_t buffer[MAX_PATH] = {};
        wcsncpy_s(buffer, path, _TRUNCATE);
        ATL::CStringW fileName = GetCurrentLocaleCode() + L".txt";
        PathAppendW(buffer, fileName);
        path = buffer;
    }

    if (!PathFileExistsW(path))
    {
        return L"";
    }

    CLocalizer temp;
    if (temp.LoadFromFile(path))
    {
        return temp.GetLocaleData();
    }
    return L"";
}

void CApplicationLocalizer::EnumerateLanguages(ATL::CAtlArray<LanguageEntry>& outLanguages)
{
    ATL::CAtlList<ATL::CStringW> files;
    bool hasEnglish = false;

    if (EnumerateDirectoryFiles(GetLocalesDirectory(), files))
    {
        POSITION position = files.GetHeadPosition();
        while (position != nullptr)
        {
            ATL::CStringW filePath = files.GetNext(position);
            if (filePath.Find(L".txt") == -1)
            {
                continue;
            }

            ATL::CStringW content = LoadLocaleFile(filePath);
            if (content.IsEmpty())
            {
                continue;
            }

            ATL::CStringW nativeName = ExtractValue(content, L"[[screenshot_app.language.name]]", L"");
            ATL::CStringW engName = ExtractValue(content, L"[[screenshot_app.language.name_eng]]", L"");
            ATL::CStringW langCode = ExtractValue(content, L"[[screenshot_app.language.code]]", L"");

            if (!engName.IsEmpty() && !langCode.IsEmpty())
            {
                ATL::CStringW display = engName;
                if (!nativeName.IsEmpty() && nativeName != engName)
                {
                    display += L" - " + nativeName;
                }

                LanguageEntry entry;
                entry.displayName = display;
                entry.code = langCode;
                outLanguages.Add(entry);

                ATL::CStringW upperCode = langCode;
                upperCode.MakeUpper();
                if (upperCode == L"EN")
                {
                    hasEnglish = true;
                }
            }
        }
    }

    if (!hasEnglish)
    {
        LanguageEntry fallback;
        fallback.displayName = L"English";
        fallback.code = L"EN";
        outLanguages.Add(fallback);
    }
}

void CApplicationLocalizer::Reload()
{
    m_localeData = LoadLocaleFile(L"");
}

ATL::CStringW CApplicationLocalizer::Translate(ATL::CStringW key, ATL::CStringW defaultValue) const
{
    return GetString(key, defaultValue);
}

void MigrateMachineSettingsToCurrentUser()
{
    HKEY currentUserKeyHandle = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, lightshot::kRegistryBaseKey, 0, KEY_ALL_ACCESS, &currentUserKeyHandle) == ERROR_SUCCESS)
    {
        RegCloseKey(currentUserKeyHandle);
        return;
    }

    if (RegCreateKeyExW(HKEY_CURRENT_USER, lightshot::kRegistryBaseKey, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &currentUserKeyHandle, nullptr) != ERROR_SUCCESS)
    {
        return;
    }

    HKEY localMachineKeyHandle = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, lightshot::kRegistryBaseKey, 0, KEY_READ, &localMachineKeyHandle) == ERROR_SUCCESS)
    {
        DWORD index = 0;
        for (;;)
        {
            wchar_t valueName[512] = {};
            DWORD productNameLength = _countof(valueName);
            LSTATUS status = RegEnumValueW(localMachineKeyHandle, index, valueName, &productNameLength, nullptr, nullptr, nullptr, nullptr);
            if (status != ERROR_SUCCESS)
            {
                break;
            }

            DWORD type = 0;
            DWORD dataSize = 0;
            if (RegQueryValueExW(localMachineKeyHandle, valueName, nullptr, &type, nullptr, &dataSize) == ERROR_SUCCESS && dataSize > 0)
            {
                BYTE* buffer = new BYTE[dataSize];
                if (RegQueryValueExW(localMachineKeyHandle, valueName, nullptr, &type, buffer, &dataSize) == ERROR_SUCCESS)
                {
                    RegSetValueExW(currentUserKeyHandle, valueName, 0, type, buffer, dataSize);
                }
                delete[] buffer;
            }
            ++index;
        }
        RegCloseKey(localMachineKeyHandle);
    }

    RegCloseKey(currentUserKeyHandle);
}

ATL::CStringW GenerateRandomLoginToken()
{
    static const wchar_t kCharset[] = L"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    const unsigned int charsetLength = static_cast<unsigned int>(wcslen(kCharset)) - 1;

    unsigned int r1 = 0, r2 = 0, r3 = 0;
    rand_s(&r1);
    rand_s(&r2);
    rand_s(&r3);
    __time64_t now = _time64(nullptr);
    DWORD tick = GetTickCount();

    wchar_t randomString[51] = {};
    for (int i = 0; i < 50; ++i)
    {
        unsigned int returnValue = 0;
        rand_s(&returnValue);
        randomString[i] = kCharset[returnValue % charsetLength];
    }
    randomString[50] = L'\0';

    ATL::CStringW token;
    token.Format(L"%u%s%u%lld%u%lu", r1, randomString, r2, static_cast<long long>(now), r3, static_cast<unsigned long>(tick));
    return token;
}

LPARAM VirtualKeyToKeyNameParameter(UINT virtualKey)
{
    UINT scanCode = MapVirtualKeyW(virtualKey, MAPVK_VK_TO_VSC);
    switch (virtualKey)
    {
    case VK_PAUSE:
        scanCode = 0x45;
        break;
    case VK_PRIOR:
    case VK_NEXT:
    case VK_END:
    case VK_HOME:
    case VK_LEFT:
    case VK_UP:
    case VK_RIGHT:
    case VK_DOWN:
    case VK_INSERT:
    case VK_DELETE:
    case VK_DIVIDE:
    case VK_NUMLOCK:
        return static_cast<LPARAM>((scanCode | 0x100) << 16);
    case VK_SNAPSHOT:
        return 0x01370000;
    default:
        break;
    }
    return static_cast<LPARAM>(scanCode << 16);
}

ATL::CStringW FormatHotkeyString(UINT modifiers, UINT virtualKey)
{
    ATL::CStringW result;
    if (modifiers & MOD_CONTROL)
    {
        result += L"Ctrl + ";
    }
    if (modifiers & MOD_SHIFT)
    {
        result += L"Shift + ";
    }
    if (modifiers & MOD_ALT)
    {
        result += L"Alt + ";
    }
    if (modifiers & MOD_WIN)
    {
        result += L"Win + ";
    }

    if (virtualKey != 0)
    {
        wchar_t keyName[100] = {};
        GetKeyNameTextW(static_cast<LONG>(VirtualKeyToKeyNameParameter(virtualKey)), keyName, _countof(keyName));
        result += keyName;
    }
    return result;
}

void CenterWindowOnMonitor(HWND hWnd, HWND centerWindowHandle)
{
    if (!IsWindow(hWnd))
    {
        return;
    }

    DWORD style = static_cast<DWORD>(GetWindowLongW(hWnd, GWL_STYLE));
    if (centerWindowHandle == nullptr)
    {
        centerWindowHandle = (style & WS_CHILD) ? GetParent(hWnd) : GetWindow(hWnd, GW_OWNER);
    }

    RECT dialogRectangle = {};
    GetWindowRect(hWnd, &dialogRectangle);

    RECT areaRectangle = {};
    RECT rcCenter = {};

    if (!(style & WS_CHILD))
    {
        if (centerWindowHandle != nullptr)
        {
            DWORD centerStyle = static_cast<DWORD>(GetWindowLongW(centerWindowHandle, GWL_STYLE));
            if (!(centerStyle & WS_VISIBLE) || (centerStyle & WS_MINIMIZE))
            {
                centerWindowHandle = nullptr;
            }
        }

        HMONITOR monitorHandle = MonitorFromWindow(centerWindowHandle ? centerWindowHandle : hWnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitorInfo = {sizeof(monitorInfo)};
        GetMonitorInfoW(monitorHandle, &monitorInfo);
        areaRectangle = monitorInfo.rcWork;

        if (centerWindowHandle == nullptr)
        {
            rcCenter = areaRectangle;
        }
        else
        {
            GetWindowRect(centerWindowHandle, &rcCenter);
        }
    }
    else
    {
        HWND parentWindowHandle = GetParent(hWnd);
        GetClientRect(parentWindowHandle, &areaRectangle);
        GetClientRect(centerWindowHandle, &rcCenter);
        MapWindowPoints(centerWindowHandle, parentWindowHandle, reinterpret_cast<POINT*>(&rcCenter), 2);
    }

    int dialogWidth = dialogRectangle.right - dialogRectangle.left;
    int dialogHeight = dialogRectangle.bottom - dialogRectangle.top;
    int x = (rcCenter.left + rcCenter.right) / 2 - dialogWidth / 2;
    int y = (rcCenter.top + rcCenter.bottom) / 2 - dialogHeight / 2;

    if (x < areaRectangle.left)
        x = areaRectangle.left;
    else if (x + dialogWidth > areaRectangle.right)
        x = areaRectangle.right - dialogWidth;

    if (y < areaRectangle.top)
        y = areaRectangle.top;
    else if (y + dialogHeight > areaRectangle.bottom)
        y = areaRectangle.bottom - dialogHeight;

    SetWindowPos(hWnd, nullptr, x, y, -1, -1, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

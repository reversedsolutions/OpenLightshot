#pragma once

#include <atlbase.h>
#include <atlcoll.h>
#include <atlstr.h>
#include <windows.h>

#include "Localizer.h"

struct LanguageEntry
{
    ATL::CStringW displayName;
    ATL::CStringW code;
};

class CApplicationLocalizer : public CLocalizer
{
public:
    static CApplicationLocalizer& Instance();

    static ATL::CStringW GetLocalesDirectory();
    static ATL::CStringW GetCurrentLocaleCode();
    static void SetCurrentLocaleCode(ATL::CStringW code);
    static ATL::CStringW LoadLocaleFile(ATL::CStringW filePath);
    static void EnumerateLanguages(ATL::CAtlArray<LanguageEntry>& outLanguages);

    void Reload();
    ATL::CStringW Translate(ATL::CStringW key, ATL::CStringW defaultValue) const;

private:
    CApplicationLocalizer();
    static void MigrateLegacyLocaleCodes();
};

void MigrateMachineSettingsToCurrentUser();

ATL::CStringW GenerateRandomLoginToken();

LPARAM VirtualKeyToKeyNameParameter(UINT virtualKey);
ATL::CStringW FormatHotkeyString(UINT modifiers, UINT virtualKey);

void CenterWindowOnMonitor(HWND hWnd, HWND centerWindowHandle = nullptr);

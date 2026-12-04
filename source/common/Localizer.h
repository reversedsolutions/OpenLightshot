#pragma once

#include <atlstr.h>
#include <windows.h>

class CLocalizerBase
{
public:
    virtual ~CLocalizerBase() {}
};

class CSimpleLocalizer : public CLocalizerBase
{
public:
    CSimpleLocalizer() = default;
    virtual ~CSimpleLocalizer() {}

    void SetLocaleData(ATL::CStringW localeData) { m_localeData = localeData; }
    ATL::CStringW GetLocaleData() const { return m_localeData; }

    static ATL::CStringW ExtractValue(ATL::CStringW data, ATL::CStringW key, ATL::CStringW defaultValue);
    ATL::CStringW GetString(ATL::CStringW key, ATL::CStringW defaultValue) const;

protected:
    ATL::CStringW m_localeData;
};

class CLocalizer : public CSimpleLocalizer
{
public:
    CLocalizer() = default;
    virtual ~CLocalizer() {}

    bool LoadFromFile(const ATL::CStringW& filePath);
};

#pragma once

#include <atlbase.h>
#include <atlcoll.h>
#include <atlstr.h>
#include <windows.h>

typedef HRESULT(__cdecl* NetworkProgressCallback)(void* userData, int percent);

class CParameter
{
public:
    explicit CParameter(ATL::CStringW name) : m_name(name) {}
    CParameter(const CParameter& other) : m_name(other.m_name) {}
    virtual ~CParameter() {}

    ATL::CStringW GetName() const { return m_name; }

protected:
    ATL::CStringW m_name;
};

class CParameterText : public CParameter
{
public:
    CParameterText(ATL::CStringW name, ATL::CStringW value)
        : CParameter(name), m_value(value) {}
    CParameterText(const CParameterText& other)
        : CParameter(other), m_value(other.m_value) {}
    virtual ~CParameterText() {}

    ATL::CStringW GetValue() const { return m_value; }

protected:
    ATL::CStringW m_value;
};

class CParameterFile : public CParameter
{
public:
    CParameterFile(ATL::CStringW name, ATL::CStringW filePath, ATL::CStringW contentType)
        : CParameter(name), m_filePath(filePath), m_contentType(contentType) {}
    CParameterFile(const CParameterFile& other)
        : CParameter(other), m_filePath(other.m_filePath), m_contentType(other.m_contentType) {}
    virtual ~CParameterFile() {}

    ATL::CStringW GetFilePath() const { return m_filePath; }
    ATL::CStringW GetContentType() const { return m_contentType; }

protected:
    ATL::CStringW m_filePath;
    ATL::CStringW m_contentType;
};

struct CPostRequest
{
    ATL::CStringW url;
    ATL::CAtlList<CParameterText> textParameters;
    ATL::CAtlList<CParameterFile> fileParameters;
    ATL::CStringW rawBody;
    ATL::CAtlMap<ATL::CStringW, ATL::CStringW> headers;
    bool allowRedirect = false;
    NetworkProgressCallback progressFunction = nullptr;
    void* progressUserData = nullptr;
};

struct CPostResponse
{
    ATL::CStringW body;
    DWORD httpStatusCode = 0;
    DWORD errorCode = 0;
    HRESULT resultCode = S_OK;
};

enum NetworkEngineType : int
{
    NETWORK_ENGINE_WININET = 0,
    NETWORK_ENGINE_CURL = 1,
};

enum ProxyType : DWORD
{
    PROXY_TYPE_SYSTEM = 0,
    PROXY_TYPE_NONE = 1,
    PROXY_TYPE_MANUAL = 3,
};

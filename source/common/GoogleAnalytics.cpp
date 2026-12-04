#include "GoogleAnalytics.h"
#include "CommonUtilities.h"

#include <cstdlib>
#include <ctime>

CAsyncWorker::~CAsyncWorker()
{
    Stop();
}

void CAsyncWorker::Start()
{
    Stop();
    m_threadHandle = ::CreateThread(nullptr, 0, ThreadProcedure, this, 0, nullptr);
}

void CAsyncWorker::Stop()
{
    if (m_threadHandle != nullptr)
    {
        if (::WaitForSingleObject(m_threadHandle, 0) == WAIT_TIMEOUT)
        {
            ::TerminateThread(m_threadHandle, 0);
        }
        ::CloseHandle(m_threadHandle);
        m_threadHandle = nullptr;
    }
}

DWORD WINAPI CAsyncWorker::ThreadProcedure(LPVOID parameter)
{
    if (parameter != nullptr)
    {
        static_cast<CAsyncWorker*>(parameter)->Run();
    }
    return 0;
}

CGoogleAnalyticsSync::CGoogleAnalyticsSync(
    ATL::CStringW trackingId,
    ATL::CStringW pathPrefix,
    HMODULE anchorModuleHandle)
    : m_pathPrefix(pathPrefix)
    , m_trackingId(trackingId)
    , m_anchorModuleHandle(anchorModuleHandle)
{
    m_uniqueId = lightshot::RegistryReadString(L"ga_unique_id", L"");
    if (m_uniqueId.IsEmpty())
    {
        m_uniqueId = GenerateRandomId();
        lightshot::RegistryWriteString(L"ga_unique_id", m_uniqueId);
    }

    m_firstTime = lightshot::RegistryReadString(L"ga_first_time", L"");
    if (m_firstTime.IsEmpty())
    {
        m_firstTime = GetCurrentTimestampString();
        lightshot::RegistryWriteString(L"ga_first_time", m_firstTime);
    }

    HDC screenDeviceContext = ::GetWindowDC(nullptr);
    int bitsPerPixel = ::GetDeviceCaps(screenDeviceContext, BITSPIXEL);
    ::ReleaseDC(nullptr, screenDeviceContext);
    m_colorDepth.Format(L"%d", bitsPerPixel);

    int cx = ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int cy = ::GetSystemMetrics(SM_CYVIRTUALSCREEN);
    m_screenResolution.Format(L"%dx%d", cx, cy);
}

ATL::CStringW CGoogleAnalyticsSync::GetCurrentTimestampString()
{
    __time64_t now = _time64(nullptr);
    ATL::CStringW s;
    s.Format(L"%lld", static_cast<long long>(now));
    return s;
}

ATL::CStringW CGoogleAnalyticsSync::GenerateRandomId()
{
    srand(static_cast<unsigned int>(_time64(nullptr)));
    ATL::CStringW part1;
    part1.Format(L"%d", rand());
    ATL::CStringW part2;
    part2.Format(L"%ld", static_cast<long>(clock()));
    return part1 + part2;
}

ATL::CStringW CGoogleAnalyticsSync::IncrementAndGetCounter()
{
    DWORD count = lightshot::RegistryReadDword(L"ga_counter", 0) + 1;
    lightshot::RegistryWriteDword(L"ga_counter", count);
    ATL::CStringW s;
    s.Format(L"%lu", count);
    return s;
}

void CGoogleAnalyticsSync::TrackPageView(ATL::CStringW eventName)
{
    ATL::CStringW currentTime = GetCurrentTimestampString();
    ATL::CStringW lastTime = lightshot::RegistryReadString(L"ga_last_time", L"");
    m_uniqueId = GenerateRandomId();

    ATL::CStringW url(L"http://www.google-analytics.com/__utm.gif?utmwv=4.4sh");
    url += L"&utmac=" + m_trackingId;
    url += L"&utmp=%2F" + m_pathPrefix + eventName;
    url += L"&utmcc=__utma%3D1." + m_uniqueId + L"." + m_firstTime + L"." + lastTime + L"." + currentTime + L"." + IncrementAndGetCounter();
    url += L"&utmn=" + GenerateRandomId();
    url += L"&utmsc=" + m_colorDepth + L"-bit";
    url += L"&utmsr=" + m_screenResolution;

    lightshot::CNetworkLibraryLoader networkLoader(m_anchorModuleHandle);
    ATL::CStringW proxyString = lightshot::RegistryReadString(L"ProxyString", L"");
    DWORD proxyType = lightshot::RegistryReadDword(L"ProxyType", PROXY_TYPE_SYSTEM);
    networkLoader.SetCustomProxy(proxyType, proxyString);
    networkLoader.UrlReadToString(url);

    lightshot::RegistryWriteString(L"ga_last_time", currentTime);
}

CGoogleAnalyticsAsync::CGoogleAnalyticsAsync(
    ATL::CStringW trackingId,
    ATL::CStringW pathPrefix,
    HMODULE anchorModuleHandle)
    : m_trackingId(trackingId)
    , m_pathPrefix(pathPrefix)
    , m_eventHandle(nullptr)
    , m_anchorModuleHandle(anchorModuleHandle)
{
    ::InitializeCriticalSectionAndSpinCount(&m_criticalSection, 0);
    m_eventHandle = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    Start();
}

CGoogleAnalyticsAsync::~CGoogleAnalyticsAsync()
{
    Stop();
    if (m_eventHandle != nullptr)
    {
        ::CloseHandle(m_eventHandle);
        m_eventHandle = nullptr;
    }
    ::DeleteCriticalSection(&m_criticalSection);
}

void CGoogleAnalyticsAsync::Track(ATL::CStringW eventName)
{
    ::EnterCriticalSection(&m_criticalSection);
    m_queue.AddTail(eventName);
    ::LeaveCriticalSection(&m_criticalSection);
    ::SetEvent(m_eventHandle);
}

void CGoogleAnalyticsAsync::Run()
{
    for (;;)
    {
        if (::WaitForSingleObject(m_eventHandle, INFINITE) != WAIT_OBJECT_0)
        {
            continue;
        }

        ATL::CStringW eventName;
        ::EnterCriticalSection(&m_criticalSection);
        if (m_queue.IsEmpty())
        {
            ::ResetEvent(m_eventHandle);
        }
        else
        {
            eventName = m_queue.RemoveHead();
        }
        ::LeaveCriticalSection(&m_criticalSection);

        if (!eventName.IsEmpty())
        {
            CGoogleAnalyticsSync synchronizer(m_trackingId, m_pathPrefix, m_anchorModuleHandle);
            synchronizer.TrackPageView(eventName);
        }
    }
}

#pragma once

#include <atlcoll.h>
#include <atlstr.h>
#include <windows.h>

class CAsyncWorker
{
public:
    CAsyncWorker() : m_threadHandle(nullptr) {}
    virtual ~CAsyncWorker();

    void Start();
    void Stop();

protected:
    virtual void Run() = 0;
    static DWORD WINAPI ThreadProcedure(LPVOID parameter);

    HANDLE m_threadHandle;
};

class CGoogleAnalyticsSync
{
public:
    CGoogleAnalyticsSync(ATL::CStringW trackingId, ATL::CStringW pathPrefix, HMODULE anchorModuleHandle = nullptr);
    virtual ~CGoogleAnalyticsSync() {}

    void TrackPageView(ATL::CStringW eventName);

    static ATL::CStringW GetCurrentTimestampString();
    static ATL::CStringW GenerateRandomId();
    static ATL::CStringW IncrementAndGetCounter();

private:
    ATL::CStringW m_pathPrefix;
    ATL::CStringW m_trackingId;
    ATL::CStringW m_uniqueId;
    ATL::CStringW m_firstTime;
    ATL::CStringW m_colorDepth;
    ATL::CStringW m_screenResolution;
    HMODULE m_anchorModuleHandle;
};

class CGoogleAnalyticsAsync : public CAsyncWorker
{
public:
    CGoogleAnalyticsAsync(ATL::CStringW trackingId, ATL::CStringW pathPrefix, HMODULE anchorModuleHandle = nullptr);
    virtual ~CGoogleAnalyticsAsync();

    void Track(ATL::CStringW eventName);

protected:
    virtual void Run() override;

private:
    ATL::CStringW m_trackingId;
    ATL::CStringW m_pathPrefix;
    ATL::CAtlList<ATL::CStringW> m_queue;
    CRITICAL_SECTION m_criticalSection;
    HANDLE m_eventHandle;
    HMODULE m_anchorModuleHandle;
};

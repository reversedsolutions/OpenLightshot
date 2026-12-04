#pragma once

#include <atlstr.h>
#include <windows.h>

#include "CommonUtilities.h"
#include "GoogleAnalytics.h"
#include "NetworkTypes.h"

namespace api
{

constexpr LPCWSTR kPrintscreenApiUrl = L"https://api.prntscr.com/v1.1/";

ATL::CStringW BuildAttachRequestJson(
    const ATL::CStringW& applicationId,
    const ATL::CStringW& loginToken,
    const ATL::CStringW& appDescription,
    int appType = 1);
ATL::CStringW BuildDetachRequestJson(const ATL::CStringW& applicationId, const ATL::CStringW& appToken);
ATL::CStringW BuildGetUserRequestJson(const ATL::CStringW& applicationId, const ATL::CStringW& appToken);

bool ParseAttachResponse(const ATL::CStringW& json, ATL::CStringW& outToken);
bool ParseDetachResponse(const ATL::CStringW& json);
bool ParseGetUserResponse(const ATL::CStringW& json, bool& outSuccess, ATL::CStringW& outUsername, ATL::CStringW& outUserId);

}

class CAsyncRequest : public CAsyncWorker
{
public:
    CAsyncRequest() = default;
    virtual ~CAsyncRequest();

    void SendPost(ATL::CStringW url, ATL::CStringW body);

protected:
    virtual void Run() override;
    virtual void OnResponse(ATL::CStringW responseBody) = 0;

    CPostRequest m_request;
};

class CRequestAttachReceiver
{
public:
    CRequestAttachReceiver();
    virtual ~CRequestAttachReceiver() = default;
    virtual void OnAttachDone(bool success) = 0;

    bool ProcessAttachMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

protected:
    UINT m_messageAttachDone;
};

class CRequestDetachReceiver
{
public:
    CRequestDetachReceiver();
    virtual ~CRequestDetachReceiver() = default;
    virtual void OnDetachDone(bool success) = 0;

    bool ProcessDetachMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

protected:
    UINT m_messageDetachDone;
};

class CRequestGetUserReceiver
{
public:
    CRequestGetUserReceiver();
    virtual ~CRequestGetUserReceiver() = default;
    virtual void OnGetUserDone(bool success, bool networkError) = 0;

    bool ProcessGetUserMessage(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& lResult);

protected:
    UINT m_messageGetUserDone;
};

class CRequestAttach : public CAsyncRequest
{
public:
    CRequestAttach();
    void SetNotifyWindow(HWND hWnd) { m_notifyWindowHandle = hWnd; }
    void Execute(const ATL::CStringW& loginToken);

protected:
    virtual void OnResponse(ATL::CStringW responseBody) override;

private:
    lightshot::CAesCryptography m_cryptography;
    HWND m_notifyWindowHandle;
    UINT m_messageDone;
};

class CRequestDetach : public CAsyncRequest
{
public:
    CRequestDetach();
    void SetNotifyWindow(HWND hWnd) { m_notifyWindowHandle = hWnd; }
    void Execute();

protected:
    virtual void OnResponse(ATL::CStringW responseBody) override;

private:
    lightshot::CAesCryptography m_cryptography;
    HWND m_notifyWindowHandle;
    UINT m_messageDone;
};

class CRequestGetUser : public CAsyncRequest
{
public:
    CRequestGetUser();
    void SetNotifyWindow(HWND hWnd) { m_notifyWindowHandle = hWnd; }
    void Execute();

protected:
    virtual void OnResponse(ATL::CStringW responseBody) override;

private:
    lightshot::CAesCryptography m_cryptography;
    HWND m_notifyWindowHandle;
    UINT m_messageDone;
};

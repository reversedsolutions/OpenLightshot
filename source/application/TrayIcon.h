#pragma once

#include <atlbase.h>
#include <atlstr.h>
#include <atlwin.h>
#include <shellapi.h>

class CTrayIcon : public ATL::CWindowImpl<CTrayIcon>
{
public:
    static constexpr UINT kTrayIconId = 123;
    static constexpr UINT WM_TRAYICON = WM_USER + 123;

    explicit CTrayIcon(ATL::CStringW windowTitle);
    virtual ~CTrayIcon();

    void AddIcon(HICON hIcon, LPCWSTR tooltip);
    void RemoveIcon();
    void ShowBalloon(LPCWSTR title, LPCWSTR text);
    void SetTooltip(LPCWSTR tooltip);

    BEGIN_MSG_MAP(CTrayIcon)
        MESSAGE_HANDLER(m_messageTaskbarCreated, OnTaskbarCreated)
    END_MSG_MAP()

protected:
    LRESULT OnTaskbarCreated(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);

    UINT m_iconId;
    UINT m_messageTaskbarCreated;
    bool m_iconAdded;
    HICON m_currentIconHandle;
    ATL::CStringW m_tooltip;
    ATL::CStringW m_windowTitle;
};

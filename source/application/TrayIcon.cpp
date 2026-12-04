#include "TrayIcon.h"

#include <strsafe.h>

CTrayIcon::CTrayIcon(ATL::CStringW windowTitle)
    : m_iconId(kTrayIconId),
      m_messageTaskbarCreated(RegisterWindowMessageA("TaskbarCreated")),
      m_iconAdded(false),
      m_currentIconHandle(nullptr),
      m_windowTitle(windowTitle)
{
}

CTrayIcon::~CTrayIcon()
{
    RemoveIcon();
    if (m_currentIconHandle != nullptr)
    {
        DestroyIcon(m_currentIconHandle);
        m_currentIconHandle = nullptr;
    }
}

void CTrayIcon::AddIcon(HICON hIcon, LPCWSTR tooltip)
{
    if (m_hWnd == nullptr)
    {
        RECT rectangle = {};
        Create(nullptr, rectangle, m_windowTitle, WS_POPUP, 0);
    }
    if (m_hWnd == nullptr)
    {
        return;
    }

    NOTIFYICONDATAW notifyIconData = {};
    notifyIconData.cbSize = sizeof(NOTIFYICONDATAW);
    notifyIconData.hWnd = m_hWnd;
    notifyIconData.uID = m_iconId;
    notifyIconData.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    notifyIconData.uCallbackMessage = WM_TRAYICON;
    notifyIconData.hIcon = hIcon;
    if (tooltip != nullptr)
    {
        StringCchCopyW(notifyIconData.szTip, _countof(notifyIconData.szTip), tooltip);
    }

    SetLastError(0);
    if (Shell_NotifyIconW(NIM_ADD, &notifyIconData))
    {
        m_iconAdded = true;
        if (m_currentIconHandle != nullptr && m_currentIconHandle != hIcon)
        {
            DestroyIcon(m_currentIconHandle);
        }
        m_currentIconHandle = hIcon;
        m_tooltip = tooltip ? tooltip : L"";
    }
}

void CTrayIcon::RemoveIcon()
{
    if (m_hWnd != nullptr)
    {
        NOTIFYICONDATAW notifyIconData = {};
        notifyIconData.cbSize = sizeof(NOTIFYICONDATAW);
        notifyIconData.hWnd = m_hWnd;
        notifyIconData.uID = m_iconId;

        if (Shell_NotifyIconW(NIM_DELETE, &notifyIconData))
        {
            m_iconAdded = false;
        }
        DestroyWindow();
        m_hWnd = nullptr;
    }
}

void CTrayIcon::ShowBalloon(LPCWSTR title, LPCWSTR text)
{
    if (m_hWnd == nullptr)
    {
        return;
    }

    NOTIFYICONDATAW notifyIconData = {};
    notifyIconData.cbSize = sizeof(NOTIFYICONDATAW);
    notifyIconData.hWnd = m_hWnd;
    notifyIconData.uID = m_iconId;
    notifyIconData.uFlags = NIF_INFO;
    if (text != nullptr)
    {
        StringCchCopyW(notifyIconData.szInfo, _countof(notifyIconData.szInfo), text);
    }
    if (title != nullptr)
    {
        StringCchCopyW(notifyIconData.szInfoTitle, _countof(notifyIconData.szInfoTitle), title);
    }
    Shell_NotifyIconW(NIM_MODIFY, &notifyIconData);
}

void CTrayIcon::SetTooltip(LPCWSTR tooltip)
{
    if (m_hWnd == nullptr)
    {
        return;
    }

    NOTIFYICONDATAW notifyIconData = {};
    notifyIconData.cbSize = sizeof(NOTIFYICONDATAW);
    notifyIconData.hWnd = m_hWnd;
    notifyIconData.uID = m_iconId;
    notifyIconData.uFlags = NIF_TIP;
    if (tooltip != nullptr)
    {
        StringCchCopyW(notifyIconData.szTip, _countof(notifyIconData.szTip), tooltip);
    }
    Shell_NotifyIconW(NIM_MODIFY, &notifyIconData);
}

LRESULT CTrayIcon::OnTaskbarCreated(UINT , WPARAM , LPARAM , BOOL& )
{
    if (m_iconAdded)
    {
        AddIcon(m_currentIconHandle, m_tooltip);
    }
    return 0;
}

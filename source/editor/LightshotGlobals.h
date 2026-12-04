#pragma once

#include <windows.h>
#include <atlstr.h>
#include "Localizer.h"

namespace lightshot_globals
{

HMODULE GetModuleHandleSelf();
CSimpleLocalizer& GetLocalizer();

}

int ScaleByDpiX(int valueAt96);
bool IsHighDpiScreen();
bool IsOperatingSystemVistaOrGreater();
bool IsOperatingSystemWindows8Point1OrGreater();
void InitializeProcessDpiAwareness();
RECT GetVirtualScreenRectangle();
HRGN GetAllMonitorsRegion();

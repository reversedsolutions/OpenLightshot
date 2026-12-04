#pragma once

#include "Localizer.h"
#include "GoogleAnalytics.h"

namespace uploader_globals
{

HMODULE GetModuleHandleSelf();
CSimpleLocalizer& GetLocalizer();
CGoogleAnalyticsAsync& GetAnalytics();

}

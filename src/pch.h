#pragma once

#include <Windows.h>
#include <shlobj.h>
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <memory>

// SKSE 1.7.3 headers (mounted inside SKSE tree by build.yml, same as NahIDWin)
#include "common/IDebugLog.h"
#include "skse/PluginAPI.h"
#include "skse/skse_version.h"
#include "skse/GameEvents.h"
#include "skse/GameInput.h"
#include "skse/GameMenus.h"
#include "skse/GameObjects.h"
#include "skse/GameReferences.h"
#include "skse/GameRTTI.h"
#include "skse/GameTypes.h"

// Header-only INI parser (fetched into plugin folder by build.yml)
#include "SimpleIni.h"

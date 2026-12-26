#pragma once

#include <Windows.h>
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>
#include <chrono>
#include <algorithm>
#include <cmath>
#include <memory>

// SKSE 1.7.3 headers (expected in extern/skse)
#include "common/IDebugLog.h"
#include "skse/PluginAPI.h"
#include "skse/skse_version.h"
#include "skse/GameReferences.h"
#include "skse/GameInput.h"
#include "skse/GameRTTI.h"

// Header-only INI parser (expected in extern/simpleini)
#include "SimpleIni.h"

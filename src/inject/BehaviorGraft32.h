#pragma once

#include "HkxPackfile32.h"
#include <cstdint>
#include <string>
#include <vector>

namespace SkyDodgeLE::Inject {

    // Summary of SkyDodge events/variables found in an hkbBehaviorGraphStringData object.
    struct DodgeGraphReport {
        bool hasStringData = false;
        std::uint32_t stringDataOffset = 0;
        std::int32_t existingEvents = 0;
        std::int32_t existingVars = 0;
        std::int32_t foundDodgeEvents = 0;
        std::int32_t foundDodgeVars = 0;
        std::int32_t totalDodgeEvents = 17; // 8 Step + 8 Roll + SD_DodgeStop
        std::int32_t totalDodgeVars = 6;    // SD_InDodge, SD_IsMagic, SD_DodgeType, SD_Dir8, SD_DodgeSpeed, ODAA_Pending
    };

    // Locates hkbBehaviorGraphStringData and inspects all event/variable names (LE 32-bit layout).
    DodgeGraphReport InspectDodgeReadiness(const Packfile32& pf);

    // Returns the list of SkyDodge behavior event names required in 1hm_behavior / magicbehavior.
    const char* const* GetRequiredDodgeEvents(std::size_t& outCount);

    // Returns the list of SkyDodge + ODaA behavior variable names.
    const char* const* GetRequiredDodgeVars(std::size_t& outCount);

    // Ensures a named event exists inside hkbBehaviorGraphStringData::eventNames (LE 32-bit).
    // Returns the event index (existing or newly appended), or -1 on error.
    std::int32_t EnsureEventName(Packfile32& pf, const char* eventName);

    // Ensures a named variable exists inside hkbBehaviorGraphStringData::variableNames (LE 32-bit).
    // Returns the variable index (existing or newly appended), or -1 on error.
    std::int32_t EnsureVariableName(Packfile32& pf, const char* varName);

}

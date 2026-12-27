#pragma once

#include "HkxPackfile32.h"
#include <cstdint>
#include <string>
#include <vector>

namespace SkyDodgeLE::Inject {

    // Summary of SkyDodge events/variables and Havok array sync in a 32-bit LE behavior.
    struct DodgeGraphReport {
        bool hasStringData = false;
        bool hasGraphData = false;
        bool hasVarValues = false;
        std::uint32_t stringDataOffset = 0;
        std::int32_t existingEvents = 0;
        std::int32_t existingEventInfos = 0;
        std::int32_t existingVars = 0;
        std::int32_t existingVarInfos = 0;
        std::int32_t existingWordVals = 0;
        std::int32_t foundDodgeEvents = 0;
        std::int32_t foundDodgeVars = 0;
        std::int32_t totalDodgeEvents = 17;
        std::int32_t totalDodgeVars = 6;
    };

    struct GraftResult {
        bool ok = false;
        std::int32_t addedEvents = 0;
        std::int32_t addedVars = 0;
        std::int32_t eventsAfter = 0;
        std::int32_t eventInfosAfter = 0;
        std::int32_t varsAfter = 0;
        std::int32_t varInfosAfter = 0;
        std::int32_t wordValsAfter = 0;
    };

    struct StateMachineCandidate {
        std::uint32_t offset = 0;
        std::string name;
        std::int32_t statesCount = 0;
        bool hasWildcards = false;
    };

    DodgeGraphReport InspectDodgeReadiness(const Packfile32& pf);
    const char* const* GetRequiredDodgeEvents(std::size_t& outCount);
    const char* const* GetRequiredDodgeVars(std::size_t& outCount);
    std::int32_t EnsureEventName(Packfile32& pf, const char* eventName);
    std::int32_t EnsureVariableName(Packfile32& pf, const char* varName);

    // Synchronizes all 5 Havok LE 32-bit arrays together:
    //   StringData::eventNames (0x08) <-> GraphData::eventInfos (0x2C)
    //   StringData::variableNames (0x20) <-> GraphData::variableInfos (0x14) <-> VariableValueSet::wordVariableValues (0x08)
    GraftResult GraftDodgeSymbols(Packfile32& pf);

    // Returns top combat/locomotion/root hkbStateMachine candidates (verified offsets: name@0x20, states@0x5C, wildcards@0x68).
    std::vector<StateMachineCandidate> FindCombatStateMachines(const Packfile32& pf);

    struct WildcardInfo {
        bool hasWildcardObj = false;
        std::uint32_t smOffset = 0;
        std::uint32_t wcObjOffset = 0;
        std::int32_t transArrayOff = -1;
        std::int32_t transCount = 0;
        std::uint32_t transDataOff = 0;
        std::int32_t sampleEventId = -1;
        std::int32_t sampleToStateId = -1;
        std::string smName;
        std::string sampleEventName;
    };

    // Inspects wildcardTransitions (offset 0x68 in LE 32-bit hkbStateMachine) for a given SM object offset.
    WildcardInfo InspectWildcardTransitions(const Packfile32& pf, std::uint32_t smOffset);

    struct WildcardGraftResult {
        bool ok = false;
        std::uint32_t stride = 0;
        std::int32_t eventIdOff = -1;
        std::int32_t oldCount = 0;
        std::int32_t newCount = 0;
        std::int32_t addedCount = 0;
        std::string smName;
    };

    // Appends wildcard transitions for the 16 directional dodge events (SD_Step* / SD_Roll*)
    // into an LE 32-bit hkbStateMachine's wildcardTransitions array (offset 0x68).
    // Auto-detects element stride & eventId offset from existing transitions.
    WildcardGraftResult GraftWildcardTransitions(
        Packfile32& pf,
        std::uint32_t smOffset,
        std::int32_t targetStateId);

}

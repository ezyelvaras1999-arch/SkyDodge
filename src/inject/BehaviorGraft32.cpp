#include "BehaviorGraft32.h"

#include <cstring>
#include <vector>

namespace SkyDodgeLE::Inject {

    namespace {
        constexpr std::uint32_t kEventNamesOffset    = 0x08u; // LE 32-bit hkbBehaviorGraphStringData
        constexpr std::uint32_t kVariableNamesOffset = 0x20u;

        constexpr const char* kDodgeEvents[17] = {
            "SD_StepF", "SD_StepFR", "SD_StepR", "SD_StepBR",
            "SD_StepB", "SD_StepBL", "SD_StepL", "SD_StepFL",
            "SD_RollF", "SD_RollFR", "SD_RollR", "SD_RollBR",
            "SD_RollB", "SD_RollBL", "SD_RollL", "SD_RollFL",
            "SD_DodgeStop"
        };

        constexpr const char* kDodgeVars[6] = {
            "SD_InDodge", "SD_IsMagic", "SD_DodgeType",
            "SD_Dir8", "SD_DodgeSpeed", "ODAA_Pending"
        };

        const HkxObject* FindStringDataObj(const Packfile32& pf) {
            for (const auto& o : pf.Objects()) {
                if (pf.ClassOf(o) == "hkbBehaviorGraphStringData") {
                    return &o;
                }
            }
            return nullptr;
        }

        std::int32_t FindInStringArray(const Packfile32& pf, std::uint32_t arrayFieldOff, const char* target) {
            if (!target || !target[0]) return -1;
            const auto arr = pf.ArrayAt(arrayFieldOff);
            if (!arr.hasData || arr.size <= 0) return -1;
            const std::uint32_t step = pf.PtrSize();
            for (std::int32_t i = 0; i < arr.size; ++i) {
                const auto s = pf.StringAt(arr.dataOffset + static_cast<std::uint32_t>(i) * step);
                if (s == target) return i;
            }
            return -1;
        }

        std::int32_t AppendBatchToStringArray(
            Packfile32& pf,
            std::uint32_t arrayFieldOff,
            const char* const* names,
            std::size_t count,
            std::int32_t& outAfter)
        {
            const std::uint32_t step = pf.PtrSize();
            if (step != 4u) return -1; // LE 32-bit only

            const auto arr = pf.ArrayAt(arrayFieldOff);
            const std::int32_t oldSize = (arr.size > 0) ? arr.size : 0;

            std::vector<const char*> missing;
            missing.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                if (FindInStringArray(pf, arrayFieldOff, names[i]) < 0) {
                    missing.push_back(names[i]);
                }
            }

            if (missing.empty()) {
                outAfter = oldSize;
                return 0;
            }

            const std::int32_t newSize = oldSize + static_cast<std::int32_t>(missing.size());
            std::vector<std::uint32_t> newStrOffs;
            newStrOffs.reserve(missing.size());
            for (const char* s : missing) {
                newStrOffs.push_back(pf.AppendString(s));
            }

            const std::uint32_t newArrOff = pf.AppendZeros(static_cast<std::uint32_t>(newSize) * step);

            // Copy existing element pointers into the new block.
            for (std::int32_t i = 0; i < oldSize; ++i) {
                const auto srcSlot = arr.dataOffset + static_cast<std::uint32_t>(i) * step;
                if (const auto dst = pf.PointerAt(srcSlot)) {
                    pf.SetPointer(newArrOff + static_cast<std::uint32_t>(i) * step, *dst, false);
                }
            }
            for (std::size_t i = 0; i < newStrOffs.size(); ++i) {
                const auto slot = newArrOff + static_cast<std::uint32_t>(oldSize + static_cast<std::int32_t>(i)) * step;
                pf.SetPointer(slot, newStrOffs[i], false);
            }

            // Update hkArray header (LE 32-bit: ptr @ +0, size @ +4, cap @ +8).
            pf.SetPointer(arrayFieldOff, newArrOff, false);
            pf.WriteValue<std::int32_t>(arrayFieldOff + 4u, newSize);
            pf.WriteValue<std::int32_t>(arrayFieldOff + 8u, newSize);
            outAfter = newSize;
            return static_cast<std::int32_t>(missing.size());
        }

        std::int32_t AppendToStringArray(Packfile32& pf, std::uint32_t arrayFieldOff, const char* name) {
            if (!name || !name[0]) return -1;
            const std::int32_t existing = FindInStringArray(pf, arrayFieldOff, name);
            if (existing >= 0) return existing;
            std::int32_t after = 0;
            const char* one[1] = { name };
            if (AppendBatchToStringArray(pf, arrayFieldOff, one, 1, after) < 0) return -1;
            return after - 1;
        }
    }

    const char* const* GetRequiredDodgeEvents(std::size_t& outCount) {
        outCount = sizeof(kDodgeEvents) / sizeof(kDodgeEvents[0]);
        return kDodgeEvents;
    }

    const char* const* GetRequiredDodgeVars(std::size_t& outCount) {
        outCount = sizeof(kDodgeVars) / sizeof(kDodgeVars[0]);
        return kDodgeVars;
    }

    DodgeGraphReport InspectDodgeReadiness(const Packfile32& pf) {
        DodgeGraphReport r{};
        if (pf.PtrSize() != 4u) return r;
        const HkxObject* sd = FindStringDataObj(pf);
        if (!sd) return r;

        r.hasStringData = true;
        r.stringDataOffset = sd->offset;

        const std::uint32_t evField  = sd->offset + kEventNamesOffset;
        const std::uint32_t varField = sd->offset + kVariableNamesOffset;
        r.existingEvents = pf.ArrayAt(evField).size;
        r.existingVars   = pf.ArrayAt(varField).size;

        for (const char* ev : kDodgeEvents) {
            if (FindInStringArray(pf, evField, ev) >= 0) r.foundDodgeEvents++;
        }
        for (const char* v : kDodgeVars) {
            if (FindInStringArray(pf, varField, v) >= 0) r.foundDodgeVars++;
        }
        return r;
    }

    std::int32_t EnsureEventName(Packfile32& pf, const char* eventName) {
        const HkxObject* sd = FindStringDataObj(pf);
        if (!sd) return -1;
        return AppendToStringArray(pf, sd->offset + kEventNamesOffset, eventName);
    }

    std::int32_t EnsureVariableName(Packfile32& pf, const char* varName) {
        const HkxObject* sd = FindStringDataObj(pf);
        if (!sd) return -1;
        return AppendToStringArray(pf, sd->offset + kVariableNamesOffset, varName);
    }

    GraftResult GraftDodgeSymbols(Packfile32& pf) {
        GraftResult res{};
        if (pf.PtrSize() != 4u) return res;
        const HkxObject* sd = FindStringDataObj(pf);
        if (!sd) return res;

        const std::uint32_t evField  = sd->offset + kEventNamesOffset;
        const std::uint32_t varField = sd->offset + kVariableNamesOffset;

        res.addedEvents = AppendBatchToStringArray(pf, evField, kDodgeEvents, 17, res.eventsAfter);
        res.addedVars   = AppendBatchToStringArray(pf, varField, kDodgeVars, 6, res.varsAfter);
        res.ok = (res.addedEvents >= 0 && res.addedVars >= 0);
        return res;
    }

}

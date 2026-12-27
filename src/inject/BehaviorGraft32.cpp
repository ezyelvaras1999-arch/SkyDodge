#include "BehaviorGraft32.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>

namespace SkyDodgeLE::Inject {

    namespace {
        // VERIFIED Skyrim LE 1.9.32.0 (hk_2010 32-bit) offsets from user's 1hm_behavior.hkx & magicbehavior.hkx:
        constexpr std::uint32_t kEventNamesOffset       = 0x08u; // hkbBehaviorGraphStringData
        constexpr std::uint32_t kVariableNamesOffset    = 0x20u; // hkbBehaviorGraphStringData
        constexpr std::uint32_t kVarInfosOffset         = 0x14u; // hkbBehaviorGraphData (stride 6 bytes)
        constexpr std::uint32_t kEventInfosOffset       = 0x2Cu; // hkbBehaviorGraphData (stride 4 bytes)
        constexpr std::uint32_t kVarValuesPtrOffset     = 0x50u; // hkbBehaviorGraphData -> hkbVariableValueSet*
        constexpr std::uint32_t kStringDataPtrOffset    = 0x54u; // hkbBehaviorGraphData -> hkbBehaviorGraphStringData*
        constexpr std::uint32_t kWordValuesOffset       = 0x08u; // hkbVariableValueSet (stride 4 bytes)
        constexpr std::uint32_t kSmNameOffset           = 0x20u; // hkbStateMachine
        constexpr std::uint32_t kSmStatesOffset         = 0x5Cu; // hkbStateMachine
        constexpr std::uint32_t kSmWildcardsOffset      = 0x68u; // hkbStateMachine

        constexpr std::uint32_t kVarInfoStride          = 6u;    // hkbRoleAttribute (4B) + m_type (1B) + pad (1B)
        constexpr std::uint32_t kEventInfoStride        = 4u;    // hkFlags<Flags, uint32>
        constexpr std::uint32_t kWordValStride          = 4u;    // int32 / float32

        constexpr const char* kDodgeEvents[17] = {
            "SD_StepF", "SD_StepFR", "SD_StepR", "SD_StepBR",
            "SD_StepB", "SD_StepBL", "SD_StepL", "SD_StepFL",
            "SD_RollF", "SD_RollFR", "SD_RollR", "SD_RollBR",
            "SD_RollB", "SD_RollBL", "SD_RollL", "SD_RollFL",
            "SD_DodgeStop"
        };

        struct VarSpec {
            const char* name;
            std::uint8_t hkType; // Havok hkbVariableInfo::VariableType (1=BOOL, 2=INT8, 4=REAL)
            std::uint32_t initWord;
        };

        constexpr VarSpec kDodgeVars[6] = {
            { "SD_InDodge",    1u, 0x00000000u }, // BOOL false
            { "SD_IsMagic",    1u, 0x00000000u }, // BOOL false
            { "SD_DodgeType",  2u, 0x00000000u }, // INT8 0
            { "SD_Dir8",       2u, 0x00000000u }, // INT8 0
            { "SD_DodgeSpeed", 4u, 0x3F800000u }, // REAL 1.0f
            { "ODAA_Pending",  1u, 0x00000000u }  // BOOL false
        };

        constexpr const char* kDodgeVarNames[6] = {
            "SD_InDodge", "SD_IsMagic", "SD_DodgeType",
            "SD_Dir8", "SD_DodgeSpeed", "ODAA_Pending"
        };

        const HkxObject* FindFirstClass(const Packfile32& pf, const char* className) {
            for (const auto& o : pf.Objects()) {
                if (pf.ClassOf(o) == className) return &o;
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
            std::vector<std::size_t>& outAddedIndices,
            std::int32_t& outAfter)
        {
            outAddedIndices.clear();
            const std::uint32_t step = pf.PtrSize();
            if (step != 4u) return -1;

            const auto arr = pf.ArrayAt(arrayFieldOff);
            const std::int32_t oldSize = (arr.size > 0) ? arr.size : 0;

            for (std::size_t i = 0; i < count; ++i) {
                if (FindInStringArray(pf, arrayFieldOff, names[i]) < 0) {
                    outAddedIndices.push_back(i);
                }
            }

            if (outAddedIndices.empty()) {
                outAfter = oldSize;
                return 0;
            }

            const std::int32_t newSize = oldSize + static_cast<std::int32_t>(outAddedIndices.size());
            std::vector<std::uint32_t> newStrOffs;
            newStrOffs.reserve(outAddedIndices.size());
            for (std::size_t idx : outAddedIndices) {
                newStrOffs.push_back(pf.AppendString(names[idx]));
            }

            const std::uint32_t newArrOff = pf.AppendZeros(static_cast<std::uint32_t>(newSize) * step);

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

            pf.SetPointer(arrayFieldOff, newArrOff, false);
            pf.WriteValue<std::int32_t>(arrayFieldOff + 4u, newSize);
            pf.WriteValue<std::int32_t>(arrayFieldOff + 8u, newSize);
            outAfter = newSize;
            return static_cast<std::int32_t>(outAddedIndices.size());
        }

        // Expands a POD hkArray (eventInfos, variableInfos, wordVariableValues), copying raw bytes cleanly.
        bool AppendRawArrayElements(
            Packfile32& pf,
            std::uint32_t arrayFieldOff,
            std::uint32_t stride,
            const std::vector<std::uint8_t>& appendedBytes,
            std::int32_t addCount,
            std::int32_t& outAfter)
        {
            const auto arr = pf.ArrayAt(arrayFieldOff);
            const std::int32_t oldSize = (arr.size > 0) ? arr.size : 0;
            if (addCount <= 0) {
                outAfter = oldSize;
                return true;
            }

            const std::int32_t newSize = oldSize + addCount;
            const std::uint32_t oldBytes = static_cast<std::uint32_t>(oldSize) * stride;
            const std::uint32_t newBytes = static_cast<std::uint32_t>(newSize) * stride;
            const std::uint32_t newArrOff = pf.AppendZeros(newBytes);

            if (oldBytes > 0 && arr.hasData) {
                const auto* src = pf.RawData() + arr.dataOffset;
                pf.WriteRaw(newArrOff, src, oldBytes);
            }
            if (!appendedBytes.empty()) {
                pf.WriteRaw(newArrOff + oldBytes, appendedBytes.data(), appendedBytes.size());
            }

            pf.SetPointer(arrayFieldOff, newArrOff, false);
            pf.WriteValue<std::int32_t>(arrayFieldOff + 4u, newSize);
            pf.WriteValue<std::int32_t>(arrayFieldOff + 8u, newSize);
            outAfter = newSize;
            return true;
        }
    }

    const char* const* GetRequiredDodgeEvents(std::size_t& outCount) {
        outCount = sizeof(kDodgeEvents) / sizeof(kDodgeEvents[0]);
        return kDodgeEvents;
    }

    const char* const* GetRequiredDodgeVars(std::size_t& outCount) {
        outCount = sizeof(kDodgeVarNames) / sizeof(kDodgeVarNames[0]);
        return kDodgeVarNames;
    }

    DodgeGraphReport InspectDodgeReadiness(const Packfile32& pf) {
        DodgeGraphReport r{};
        if (pf.PtrSize() != 4u) return r;

        const HkxObject* sd = FindFirstClass(pf, "hkbBehaviorGraphStringData");
        const HkxObject* gd = FindFirstClass(pf, "hkbBehaviorGraphData");
        const HkxObject* vv = FindFirstClass(pf, "hkbVariableValueSet");
        if (!sd) return r;

        r.hasStringData = true;
        r.stringDataOffset = sd->offset;

        const std::uint32_t evField  = sd->offset + kEventNamesOffset;
        const std::uint32_t varField = sd->offset + kVariableNamesOffset;
        r.existingEvents = pf.ArrayAt(evField).size;
        r.existingVars   = pf.ArrayAt(varField).size;

        if (gd) {
            r.hasGraphData = true;
            r.existingEventInfos = pf.ArrayAt(gd->offset + kEventInfosOffset).size;
            r.existingVarInfos   = pf.ArrayAt(gd->offset + kVarInfosOffset).size;
        }
        if (vv) {
            r.hasVarValues = true;
            r.existingWordVals = pf.ArrayAt(vv->offset + kWordValuesOffset).size;
        }

        for (const char* ev : kDodgeEvents) {
            if (FindInStringArray(pf, evField, ev) >= 0) r.foundDodgeEvents++;
        }
        for (const char* v : kDodgeVarNames) {
            if (FindInStringArray(pf, varField, v) >= 0) r.foundDodgeVars++;
        }
        return r;
    }

    std::int32_t EnsureEventName(Packfile32& pf, const char* eventName) {
        const HkxObject* sd = FindFirstClass(pf, "hkbBehaviorGraphStringData");
        if (!sd || !eventName || !eventName[0]) return -1;
        const std::int32_t existing = FindInStringArray(pf, sd->offset + kEventNamesOffset, eventName);
        if (existing >= 0) return existing;
        std::vector<std::size_t> added;
        std::int32_t after = 0;
        const char* one[1] = { eventName };
        if (AppendBatchToStringArray(pf, sd->offset + kEventNamesOffset, one, 1, added, after) < 0) return -1;
        return after - 1;
    }

    std::int32_t EnsureVariableName(Packfile32& pf, const char* varName) {
        const HkxObject* sd = FindFirstClass(pf, "hkbBehaviorGraphStringData");
        if (!sd || !varName || !varName[0]) return -1;
        const std::int32_t existing = FindInStringArray(pf, sd->offset + kVariableNamesOffset, varName);
        if (existing >= 0) return existing;
        std::vector<std::size_t> added;
        std::int32_t after = 0;
        const char* one[1] = { varName };
        if (AppendBatchToStringArray(pf, sd->offset + kVariableNamesOffset, one, 1, added, after) < 0) return -1;
        return after - 1;
    }

    GraftResult GraftDodgeSymbols(Packfile32& pf) {
        GraftResult res{};
        if (pf.PtrSize() != 4u) return res;

        const HkxObject* sd = FindFirstClass(pf, "hkbBehaviorGraphStringData");
        const HkxObject* gd = FindFirstClass(pf, "hkbBehaviorGraphData");
        const HkxObject* vv = FindFirstClass(pf, "hkbVariableValueSet");
        if (!sd || !gd || !vv) return res;

        std::vector<std::size_t> addedEv, addedVar;
        res.addedEvents = AppendBatchToStringArray(pf, sd->offset + kEventNamesOffset, kDodgeEvents, 17, addedEv, res.eventsAfter);
        res.addedVars   = AppendBatchToStringArray(pf, sd->offset + kVariableNamesOffset, kDodgeVarNames, 6, addedVar, res.varsAfter);
        if (res.addedEvents < 0 || res.addedVars < 0) return res;

        // 1) Sync hkbBehaviorGraphData::eventInfos (0x2C, stride 4B, zeros = default flags)
        std::vector<std::uint8_t> evInfoBytes(static_cast<std::size_t>(res.addedEvents) * kEventInfoStride, 0);
        if (!AppendRawArrayElements(pf, gd->offset + kEventInfosOffset, kEventInfoStride, evInfoBytes, res.addedEvents, res.eventInfosAfter))
            return res;

        // 2) Sync hkbBehaviorGraphData::variableInfos (0x14, stride 6B: role=0(4B), type(1B), pad=0(1B))
        std::vector<std::uint8_t> varInfoBytes(static_cast<std::size_t>(res.addedVars) * kVarInfoStride, 0);
        for (std::size_t i = 0; i < addedVar.size(); ++i) {
            varInfoBytes[i * kVarInfoStride + 4u] = kDodgeVars[addedVar[i]].hkType;
        }
        if (!AppendRawArrayElements(pf, gd->offset + kVarInfosOffset, kVarInfoStride, varInfoBytes, res.addedVars, res.varInfosAfter))
            return res;

        // 3) Sync hkbVariableValueSet::wordVariableValues (0x08, stride 4B)
        std::vector<std::uint8_t> wordBytes(static_cast<std::size_t>(res.addedVars) * kWordValStride, 0);
        for (std::size_t i = 0; i < addedVar.size(); ++i) {
            const std::uint32_t w = kDodgeVars[addedVar[i]].initWord;
            std::memcpy(wordBytes.data() + i * kWordValStride, &w, sizeof(w));
        }
        if (!AppendRawArrayElements(pf, vv->offset + kWordValuesOffset, kWordValStride, wordBytes, res.addedVars, res.wordValsAfter))
            return res;

        res.ok = (res.eventsAfter == res.eventInfosAfter &&
                  res.varsAfter == res.varInfosAfter &&
                  res.varsAfter == res.wordValsAfter);
        return res;
    }

    std::vector<StateMachineCandidate> FindCombatStateMachines(const Packfile32& pf) {
        std::vector<StateMachineCandidate> out;
        if (pf.PtrSize() != 4u) return out;

        auto isInteresting = [](const std::string& n) {
            if (n.empty()) return false;
            std::string l = n;
            std::transform(l.begin(), l.end(), l.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return (l.find("root") != std::string::npos ||
                    l.find("master") != std::string::npos ||
                    l.find("default") != std::string::npos ||
                    l.find("1hm") != std::string::npos ||
                    l.find("combat") != std::string::npos ||
                    l.find("movement") != std::string::npos ||
                    l.find("locomotion") != std::string::npos ||
                    l.find("magic") != std::string::npos ||
                    l.find("action") != std::string::npos ||
                    l.find("dodge") != std::string::npos ||
                    l.find("sprint") != std::string::npos);
        };

        for (const auto& o : pf.Objects()) {
            if (pf.ClassOf(o) != "hkbStateMachine") continue;
            const std::string name(pf.StringAt(o.offset + kSmNameOffset));
            const auto stArr = pf.ArrayAt(o.offset + kSmStatesOffset);
            if (!stArr.hasData || stArr.size <= 0) continue;
            if (!isInteresting(name)) continue;
            const bool hasWc = pf.PointerAt(o.offset + kSmWildcardsOffset).has_value();
            out.push_back({ o.offset, name, stArr.size, hasWc });
        }

        std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
            return a.statesCount > b.statesCount;
        });
        if (out.size() > 12) out.resize(12);
        return out;
    }


    WildcardInfo InspectWildcardTransitions(const Packfile32& pf, std::uint32_t smOffset) {
        WildcardInfo wi{};
        if (pf.PtrSize() != 4u) return wi;

        const HkxObject* sm = pf.ObjectAt(smOffset);
        if (!sm || pf.ClassOf(*sm) != "hkbStateMachine") return wi;

        wi.smOffset = smOffset;
        wi.smName = std::string(pf.StringAt(smOffset + kSmNameOffset));

        const auto wcPtr = pf.PointerAt(smOffset + kSmWildcardsOffset);
        if (!wcPtr) return wi;

        const HkxObject* wcObj = pf.ObjectAt(*wcPtr);
        if (!wcObj || pf.ClassOf(*wcObj) != "hkbStateMachineTransitionInfoArray") return wi;

        wi.hasWildcardObj = true;
        wi.wcObjOffset = wcObj->offset;

        // Scan hkArray header inside hkbStateMachineTransitionInfoArray (LE 32-bit typically @ 0x08).
        for (std::uint32_t rel = 0x04u; rel <= 0x1Cu; rel += 4u) {
            const auto arr = pf.ArrayAt(wcObj->offset + rel);
            if (arr.hasData && arr.size > 0 && arr.size <= 512) {
                wi.transArrayOff = static_cast<std::int32_t>(rel);
                wi.transCount = arr.size;
                wi.transDataOff = arr.dataOffset;
                break;
            }
        }

        // Read first transition's eventId & toStateId candidates (scan LE offsets 0x18..0x34).
        if (wi.transCount > 0 && wi.transDataOff > 0) {
            const HkxObject* sd = FindFirstClass(pf, "hkbBehaviorGraphStringData");
            const auto evArr = sd ? pf.ArrayAt(sd->offset + kEventNamesOffset) : decltype(pf.ArrayAt(0)){};
            const std::uint8_t* raw = pf.RawData();
            auto readI32 = [&](std::uint32_t off) -> std::int32_t {
                std::int32_t v = 0;
                std::memcpy(&v, raw + off, sizeof(v));
                return v;
            };
            // In Havok hk_2010 32-bit TransitionInfo: eventId & toStateId sit right after pointers
            // (typical LE: eventId @ +0x1C or +0x20, toStateId right after at +4).
            for (std::uint32_t off = 0x14u; off <= 0x2Cu; off += 4u) {
                const std::int32_t evId = readI32(wi.transDataOff + off);
                const std::int32_t toId = readI32(wi.transDataOff + off + 4u);
                if (evId >= 0 && evId < evArr.size && toId >= 0 && toId < 500) {
                    wi.sampleEventId = evId;
                    wi.sampleToStateId = toId;
                    wi.sampleEventName = std::string(pf.StringAt(evArr.dataOffset + static_cast<std::uint32_t>(evId) * 4u));
                    if (!wi.sampleEventName.empty()) break;
                }
            }
        }
        return wi;
    }


    WildcardGraftResult GraftWildcardTransitions(
        Packfile32& pf,
        std::uint32_t smOffset,
        std::int32_t targetStateId)
    {
        WildcardGraftResult res{};
        if (pf.PtrSize() != 4u) return res;

        const HkxObject* sm = pf.ObjectAt(smOffset);
        if (!sm || pf.ClassOf(*sm) != "hkbStateMachine") return res;
        res.smName = std::string(pf.StringAt(smOffset + kSmNameOffset));

        const auto wcPtr = pf.PointerAt(smOffset + kSmWildcardsOffset);
        if (!wcPtr) return res;
        const HkxObject* wcObj = pf.ObjectAt(*wcPtr);
        if (!wcObj || pf.ClassOf(*wcObj) != "hkbStateMachineTransitionInfoArray") return res;

        // Verified LE 32-bit offset from v0.15 log: arrOff = 0x08.
        constexpr std::uint32_t kWcTransArrOff = 0x08u;
        const auto arr = pf.ArrayAt(wcObj->offset + kWcTransArrOff);
        if (!arr.hasData || arr.size <= 0 || arr.size > 512) return res;
        res.oldCount = arr.size;

        const HkxObject* sd = FindFirstClass(pf, "hkbBehaviorGraphStringData");
        if (!sd) return res;
        const std::uint32_t evField = sd->offset + kEventNamesOffset;
        const auto evArr = pf.ArrayAt(evField);
        if (!evArr.hasData || evArr.size <= 0) return res;

        const std::uint8_t* raw = pf.RawData();
        auto readI32 = [&](std::uint32_t off) -> std::int32_t {
            std::int32_t v = 0;
            std::memcpy(&v, raw + off, sizeof(v));
            return v;
        };

        // 1) Detect eventId offset inside element [0] (same heuristic verified in v0.15).
        std::int32_t evOff = -1;
        for (std::uint32_t off = 0x14u; off <= 0x2Cu; off += 4u) {
            const std::int32_t evId = readI32(arr.dataOffset + off);
            const std::int32_t toId = readI32(arr.dataOffset + off + 4u);
            if (evId >= 0 && evId < evArr.size && toId >= 0 && toId < 500) {
                const auto name = pf.StringAt(evArr.dataOffset + static_cast<std::uint32_t>(evId) * 4u);
                if (!name.empty()) {
                    evOff = static_cast<std::int32_t>(off);
                    break;
                }
            }
        }
        if (evOff < 0) return res;
        res.eventIdOff = evOff;

        // 2) Auto-detect element stride by checking where element [1] also yields a valid eventId & toStateId.
        //    (Havok hk_2010 32-bit hkbStateMachine::TransitionInfo is typically 0x38, 0x3C, or 0x40 bytes.)
        std::uint32_t stride = 0;
        if (arr.size >= 2) {
            const std::uint32_t kCandidates[] = { 0x38u, 0x3Cu, 0x40u, 0x34u, 0x44u, 0x48u };
            for (std::uint32_t cand : kCandidates) {
                const std::int32_t ev1 = readI32(arr.dataOffset + cand + static_cast<std::uint32_t>(evOff));
                const std::int32_t to1 = readI32(arr.dataOffset + cand + static_cast<std::uint32_t>(evOff) + 4u);
                if (ev1 >= 0 && ev1 < evArr.size && to1 >= 0 && to1 < 500) {
                    const auto n1 = pf.StringAt(evArr.dataOffset + static_cast<std::uint32_t>(ev1) * 4u);
                    if (!n1.empty()) {
                        // Extra check: if arr.size >= 3, verify element [2] as well.
                        bool ok2 = true;
                        if (arr.size >= 3) {
                            const std::int32_t ev2 = readI32(arr.dataOffset + cand * 2u + static_cast<std::uint32_t>(evOff));
                            const std::int32_t to2 = readI32(arr.dataOffset + cand * 2u + static_cast<std::uint32_t>(evOff) + 4u);
                            ok2 = (ev2 >= 0 && ev2 < evArr.size && to2 >= 0 && to2 < 500);
                        }
                        if (ok2) {
                            stride = cand;
                            break;
                        }
                    }
                }
            }
        }
        if (stride == 0) {
            // Safe fallback using next sorted object offset
            std::vector<std::uint32_t> offs;
            offs.reserve(pf.Objects().size());
            for (const auto& o : pf.Objects()) offs.push_back(o.offset);
            std::sort(offs.begin(), offs.end());
            auto it = std::upper_bound(offs.begin(), offs.end(), arr.dataOffset);
            if (it != offs.end() && *it > arr.dataOffset) {
                const std::uint32_t avail = *it - arr.dataOffset;
                const std::uint32_t guess = (avail / static_cast<std::uint32_t>(arr.size)) & ~3u;
                if (guess >= 0x30u && guess <= 0x50u) stride = guess;
            }
        }
        if (stride == 0) return res;
        res.stride = stride;

        // 3) Collect event indices for the 16 directional dodge events (SD_Step* + SD_Roll*).
        std::vector<std::int32_t> dodgeEvIds;
        dodgeEvIds.reserve(16);
        for (std::size_t i = 0; i < 16; ++i) {
            const std::int32_t id = FindInStringArray(pf, evField, kDodgeEvents[i]);
            if (id >= 0) {
                // Skip if a wildcard transition for this event already exists.
                bool exists = false;
                for (std::int32_t j = 0; j < arr.size; ++j) {
                    const std::uint32_t eOff = arr.dataOffset + static_cast<std::uint32_t>(j) * stride + static_cast<std::uint32_t>(evOff);
                    if (readI32(eOff) == id) { exists = true; break; }
                }
                if (!exists) dodgeEvIds.push_back(id);
            }
        }

        if (dodgeEvIds.empty()) {
            res.newCount = res.oldCount;
            res.ok = true;
            return res;
        }

        // 4) Allocate new expanded transition array (old entries copied verbatim + 16 cloned templates).
        const std::int32_t addCount = static_cast<std::int32_t>(dodgeEvIds.size());
        const std::int32_t newCount = arr.size + addCount;
        const std::uint32_t oldBytes = static_cast<std::uint32_t>(arr.size) * stride;
        const std::uint32_t newBytes = static_cast<std::uint32_t>(newCount) * stride;
        const std::uint32_t newArrOff = pf.AppendZeros(newBytes);

        // Copy raw bytes of existing transitions.
        pf.WriteRaw(newArrOff, raw + arr.dataOffset, oldBytes);

        // Re-register any existing global/local pointer fixups inside the copied range so old pointers stay valid.
        const auto globalsCopy = pf.GlobalFixups();
        for (const auto& gf : globalsCopy) {
            if (gf.src >= arr.dataOffset && gf.src < arr.dataOffset + oldBytes) {
                const std::uint32_t rel = gf.src - arr.dataOffset;
                pf.SetPointer(newArrOff + rel, gf.dst, true);
            }
        }

        // Build clean template from entry [0] with pointer fields zeroed out (condition/transition = nullptr).
        std::vector<std::uint8_t> tmpl(raw + arr.dataOffset, raw + arr.dataOffset + stride);
        for (std::uint32_t pOff = 0x18u; pOff < static_cast<std::uint32_t>(evOff); pOff += 4u) {
            std::uint32_t zero = 0u;
            std::memcpy(tmpl.data() + pOff, &zero, sizeof(zero));
        }

        for (std::int32_t i = 0; i < addCount; ++i) {
            const std::uint32_t dstOff = newArrOff + oldBytes + static_cast<std::uint32_t>(i) * stride;
            const std::int32_t evId = dodgeEvIds[static_cast<std::size_t>(i)];
            std::memcpy(tmpl.data() + static_cast<std::uint32_t>(evOff), &evId, sizeof(evId));
            std::memcpy(tmpl.data() + static_cast<std::uint32_t>(evOff) + 4u, &targetStateId, sizeof(targetStateId));
            pf.WriteRaw(dstOff, tmpl.data(), tmpl.size());
        }

        // Update hkArray header (ptr @ +0, size @ +4, cap @ +8).
        pf.SetPointer(wcObj->offset + kWcTransArrOff, newArrOff, false);
        pf.WriteValue<std::int32_t>(wcObj->offset + kWcTransArrOff + 4u, newCount);
        pf.WriteValue<std::int32_t>(wcObj->offset + kWcTransArrOff + 8u, newCount);

        res.newCount = newCount;
        res.addedCount = addCount;
        res.ok = true;
        return res;
    }

}

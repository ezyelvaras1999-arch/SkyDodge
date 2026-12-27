#include "BehaviorInject.h"
#include "BehaviorGraft32.h"
#include "HkxPackfile32.h"
#include "../pch.h"

#include <windows.h>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <string>
#include <unordered_map>

namespace SkyDodgeLE::Inject {

    namespace {
        constexpr const char* kBehaviorTargets[] = {
            "Data\\meshes\\actors\\character\\behaviors\\1hm_behavior.hkx",
            "Data\\meshes\\actors\\character\\behaviors\\magicbehavior.hkx",
            "Data\\meshes\\actors\\character\\characters\\defaultmale.hkx",
            "Data\\meshes\\actors\\character\\characters\\defaultfemale.hkx"
        };

        std::unordered_map<std::string, std::vector<std::uint8_t>> g_graftedCache;

        std::string NormalizeKey(const char* path) {
            if (!path) return {};
            std::string s(path);
            std::replace(s.begin(), s.end(), '/', '\\');
            std::transform(s.begin(), s.end(), s.begin(),
                [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (s.rfind("data\\", 0) == 0) {
                s.erase(0, 5);
            }
            return s;
        }

        void ProbeAndGraftOne(const char* path) {
            std::vector<std::uint8_t> bytes;
            if (!LoadLooseFile(path, bytes)) {
                _MESSAGE("SkyDodgeLE [Inject]: '%s' not found as loose file (may be inside BSA).", path);
                return;
            }
            Packfile32 pf;
            std::string err;
            if (!pf.Parse(bytes, err)) {
                _WARNING("SkyDodgeLE [Inject]: '%s' parse FAILED (%s, size=%u).",
                    path, err.c_str(), static_cast<unsigned>(bytes.size()));
                return;
            }

            const auto before = InspectDodgeReadiness(pf);
            if (!before.hasStringData) {
                const auto out = pf.Write();
                _MESSAGE("SkyDodgeLE [Inject]: '%s' OK (ptr=%uB objs=%u in=%uB out=%uB sameSize=%d stringData=0).",
                    path, pf.PtrSize(), static_cast<unsigned>(pf.Objects().size()),
                    static_cast<unsigned>(bytes.size()), static_cast<unsigned>(out.size()),
                    (out.size() == bytes.size()) ? 1 : 0);
                return;
            }

            // Log candidate combat/locomotion hkbStateMachines using verified LE 32-bit offsets.
            const auto sms = FindCombatStateMachines(pf);
            for (const auto& sm : sms) {
                _MESSAGE("SkyDodgeLE [SM]: '%s' -> '%s' (off=0x%X states=%d wc=%d).",
                    path, sm.name.c_str(), sm.offset, sm.statesCount, sm.hasWildcards ? 1 : 0);
                if (sm.hasWildcards && (sm.name == "1HM_Behavior" || sm.name == "1HM_AttackBehavior" || sm.name == "MagicBehavior")) {
                    const auto wi = InspectWildcardTransitions(pf, sm.offset);
                    _MESSAGE("SkyDodgeLE [WC]: '%s' SM='%s' wcObj=0x%X arrOff=0x%X count=%d dataOff=0x%X sample(evId=%d '%s' -> stateId=%d).",
                        path, wi.smName.c_str(), wi.wcObjOffset, wi.transArrayOff,
                        wi.transCount, wi.transDataOff,
                        wi.sampleEventId, wi.sampleEventName.c_str(), wi.sampleToStateId);
                }
            }

            const auto gr = GraftDodgeSymbols(pf);
            if (!gr.ok) {
                _WARNING("SkyDodgeLE [Inject]: '%s' 5-array GraftDodgeSymbols FAILED (ev=%d/%d var=%d/%d/%d).",
                    path, gr.eventsAfter, gr.eventInfosAfter,
                    gr.varsAfter, gr.varInfosAfter, gr.wordValsAfter);
                return;
            }

            // v0.16: Graft 16 wildcard dodge transitions into 1HM_Behavior (verified offset 0x120, wcObj=0xDE7A0).
            if (NormalizeKey(path).find("1hm_behavior.hkx") != std::string::npos) {
                const auto wgr = GraftWildcardTransitions(pf, 0x120u, 0);
                _MESSAGE("SkyDodgeLE [WC-GRAFT]: '%s' SM='%s' %s (stride=0x%X evOff=0x%X old=%d new=%d +%d).",
                    path, wgr.smName.c_str(), wgr.ok ? "OK" : "FAILED",
                    wgr.stride, wgr.eventIdOff, wgr.oldCount, wgr.newCount, wgr.addedCount);
            }

            std::vector<std::uint8_t> grafted = pf.Write();

            Packfile32 verify;
            std::string verr;
            const bool reparseOk = verify.Parse(grafted, verr);
            const auto after = reparseOk ? InspectDodgeReadiness(verify) : DodgeGraphReport{};
            const bool synced = reparseOk &&
                after.existingEvents == after.existingEventInfos &&
                after.existingVars == after.existingVarInfos &&
                after.existingVars == after.existingWordVals &&
                after.foundDodgeEvents == after.totalDodgeEvents &&
                after.foundDodgeVars == after.totalDodgeVars;

            _MESSAGE("SkyDodgeLE [Inject]: '%s' GRAFT-5 %s (+ev=%d +var=%d in=%uB out=%uB reparse=%d ev=%d/%d var=%d/%d/%d dodgeEv=%d/%d dodgeVar=%d/%d).",
                path, synced ? "OK" : "PARTIAL",
                gr.addedEvents, gr.addedVars,
                static_cast<unsigned>(bytes.size()),
                static_cast<unsigned>(grafted.size()),
                reparseOk ? 1 : 0,
                after.existingEvents, after.existingEventInfos,
                after.existingVars, after.existingVarInfos, after.existingWordVals,
                after.foundDodgeEvents, after.totalDodgeEvents,
                after.foundDodgeVars, after.totalDodgeVars);

            if (synced) {
                const std::string key = NormalizeKey(path);
                g_graftedCache[key] = std::move(grafted);
                _MESSAGE("SkyDodgeLE [Inject]: cached synced key '%s'.", key.c_str());
            }
        }
    }

    bool LoadLooseFile(const char* relativePath, std::vector<std::uint8_t>& outBytes) {
        outBytes.clear();
        if (!relativePath || !relativePath[0]) return false;
        std::ifstream ifs(relativePath, std::ios::binary | std::ios::ate);
        if (!ifs.is_open()) return false;
        const auto pos = ifs.tellg();
        if (pos <= 0 || pos > 0x04000000) return false;
        outBytes.resize(static_cast<std::size_t>(pos));
        ifs.seekg(0, std::ios::beg);
        return static_cast<bool>(ifs.read(reinterpret_cast<char*>(outBytes.data()), pos));
    }

    void ProbeInstalledBehaviors() {
        g_graftedCache.clear();
        _MESSAGE("SkyDodgeLE [Inject]: starting Packfile32 + BehaviorGraft32 5-array sync...");
        for (const char* path : kBehaviorTargets) {
            ProbeAndGraftOne(path);
        }
        _MESSAGE("SkyDodgeLE [Inject]: cached %u synced behavior packfile(s) in memory.",
            static_cast<unsigned>(g_graftedCache.size()));
    }

    const std::vector<std::uint8_t>* GetGraftedBehavior(const char* relativePath) {
        const std::string key = NormalizeKey(relativePath);
        auto it = g_graftedCache.find(key);
        return (it != g_graftedCache.end()) ? &it->second : nullptr;
    }

}

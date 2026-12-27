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

            // Structural LE 32-bit offset probe (before modifying arrays)
            const auto st = InspectGraphStructure(pf);
            _MESSAGE("SkyDodgeLE [Struct]: '%s' graphData=%d(sz=%d sdPtr=0x%X varInf=0x%X evInf=0x%X vvPtr=0x%X wordOff=0x%X/%d) SM=%u transArr=%u clips=%u bestSM(states=%d @0x%X wcPtr=0x%X name='%s' @0x%X) sampleClip='%s'.",
                path,
                st.hasGraphData ? 1 : 0, st.graphDataSize,
                st.stringDataPtrOff, st.varInfosOff, st.eventInfosOff,
                st.varValuesPtrOff, st.wordValuesOff, st.wordValuesCount,
                st.stateMachineCount, st.transArrayCount, st.clipGenCount,
                st.bestSmStatesCount, st.bestSmStatesOff, st.bestSmWildcardPtrOff,
                st.bestSmName.c_str(), st.bestSmNamePtrOff,
                st.sampleClipName.c_str());

            const auto gr = GraftDodgeSymbols(pf);
            if (!gr.ok) {
                _WARNING("SkyDodgeLE [Inject]: '%s' GraftDodgeSymbols FAILED.", path);
                return;
            }

            std::vector<std::uint8_t> grafted = pf.Write();

            Packfile32 verify;
            std::string verr;
            const bool reparseOk = verify.Parse(grafted, verr);
            const auto after = reparseOk ? InspectDodgeReadiness(verify) : DodgeGraphReport{};

            _MESSAGE("SkyDodgeLE [Inject]: '%s' GRAFT %s (+ev=%d +var=%d in=%uB out=%uB reparse=%d events=%d dodgeEv=%d/%d vars=%d dodgeVar=%d/%d).",
                path,
                (reparseOk && after.foundDodgeEvents == after.totalDodgeEvents && after.foundDodgeVars == after.totalDodgeVars) ? "OK" : "PARTIAL",
                gr.addedEvents, gr.addedVars,
                static_cast<unsigned>(bytes.size()),
                static_cast<unsigned>(grafted.size()),
                reparseOk ? 1 : 0,
                after.existingEvents,
                after.foundDodgeEvents, after.totalDodgeEvents,
                after.existingVars,
                after.foundDodgeVars, after.totalDodgeVars);

            if (reparseOk) {
                const std::string key = NormalizeKey(path);
                g_graftedCache[key] = std::move(grafted);
                _MESSAGE("SkyDodgeLE [Inject]: cached key '%s'.", key.c_str());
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
        _MESSAGE("SkyDodgeLE [Inject]: starting Packfile32 + BehaviorGraft32 in-memory graft...");
        for (const char* path : kBehaviorTargets) {
            ProbeAndGraftOne(path);
        }
        _MESSAGE("SkyDodgeLE [Inject]: cached %u grafted behavior packfile(s) in memory.",
            static_cast<unsigned>(g_graftedCache.size()));
    }

    const std::vector<std::uint8_t>* GetGraftedBehavior(const char* relativePath) {
        const std::string key = NormalizeKey(relativePath);
        auto it = g_graftedCache.find(key);
        return (it != g_graftedCache.end()) ? &it->second : nullptr;
    }

}

#include "BehaviorInject.h"
#include "BehaviorGraft32.h"
#include "HkxPackfile32.h"
#include "../pch.h"

#include <windows.h>
#include <fstream>

namespace SkyDodgeLE::Inject {

    namespace {
        constexpr const char* kBehaviorTargets[] = {
            "Data\\meshes\\actors\\character\\behaviors\\1hm_behavior.hkx",
            "Data\\meshes\\actors\\character\\behaviors\\magicbehavior.hkx",
            "Data\\meshes\\actors\\character\\characters\\defaultmale.hkx",
            "Data\\meshes\\actors\\character\\characters\\defaultfemale.hkx"
        };

        void ProbeOne(const char* path) {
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
            const auto rep = InspectDodgeReadiness(pf);
            const auto out = pf.Write();
            _MESSAGE("SkyDodgeLE [Inject]: '%s' OK (ptr=%uB objs=%u in=%uB out=%uB sameSize=%d stringData=%d events=%d dodgeEv=%d/%d vars=%d dodgeVar=%d/%d).",
                path,
                pf.PtrSize(),
                static_cast<unsigned>(pf.Objects().size()),
                static_cast<unsigned>(bytes.size()),
                static_cast<unsigned>(out.size()),
                (out.size() == bytes.size()) ? 1 : 0,
                rep.hasStringData ? 1 : 0,
                rep.existingEvents,
                rep.foundDodgeEvents, rep.totalDodgeEvents,
                rep.existingVars,
                rep.foundDodgeVars, rep.totalDodgeVars);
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
        _MESSAGE("SkyDodgeLE [Inject]: starting Packfile32 + BehaviorGraft32 probe on LE behavior files...");
        for (const char* path : kBehaviorTargets) {
            ProbeOne(path);
        }
    }

}

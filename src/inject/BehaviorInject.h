#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace SkyDodgeLE::Inject {

    // Phase 1 of Nemesis-free runtime behavior injection for Skyrim LE 1.9.32.0:
    //   - Reads target behavior .hkx files (1hm_behavior.hkx, magicbehavior.hkx).
    //   - Parses them in-memory using Packfile32 (Havok hk_2010 32-bit).
    //   - Logs object/class/fixup stats & round-trip verification into SkyDodgeLE.log.
    // Phase 2 will inject the 16 SD_Step*/SD_Roll* states, SD_DodgeStop trigger,
    // and graph variables directly in RAM before the game loads character graphs.
    void ProbeInstalledBehaviors();

    bool LoadLooseFile(const char* relativePath, std::vector<std::uint8_t>& outBytes);

}

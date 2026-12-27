#pragma once

#include <cstdint>
#include <vector>

namespace SkyDodgeLE::Inject {

    // Reads a loose file relative to Skyrim LE root (e.g. "Data\\meshes\\...\\1hm_behavior.hkx").
    bool LoadLooseFile(const char* relativePath, std::vector<std::uint8_t>& outBytes);

    // Parses, batch-grafts SkyDodge symbols (17 events + 6 vars), re-parses to verify, and caches in memory.
    void ProbeInstalledBehaviors();

    // Returns pointer to grafted HKX bytes in memory (normalizes slashes and optional Data\ prefix).
    const std::vector<std::uint8_t>* GetGraftedBehavior(const char* relativePath);

}

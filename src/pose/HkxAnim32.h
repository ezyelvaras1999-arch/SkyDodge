#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Pure C++ Skyrim LE 32-bit (Havok hk_2010.2.0-r1) .hkx animation & skeleton decoder.
// Ported from Freeflow Combat's HkxFile (Praisetheford, GPL-3.0-or-later) and adapted for
// Win32 4-byte pointer packfiles verified against real Skyrim LE .hkx clips.
namespace SkyDodgeLE::Pose {

    struct HkxAnimation32 {
        double duration = 0.0;
        int frames = 0;
        int tracks = 0;
        std::vector<std::array<double, 3>> t; // [frame * tracks + track] translation
        std::vector<std::array<double, 4>> q; // [frame * tracks + track] quaternion (x,y,z,w)
        std::vector<std::array<double, 3>> s; // [frame * tracks + track] scale
        std::vector<std::pair<double, std::string>> annotations;
    };

    struct HkxSkeleton32 {
        std::vector<std::string> bones;
        std::vector<int> parents;
        std::vector<std::array<double, 12>> pose; // pos(4), rot(4), scale(4)
    };

    // Reads a loose .hkx file from disk into raw bytes.
    std::vector<std::uint8_t> ReadFileBytes(const char* path);

    // Decodes hkaSplineCompressedAnimation or hkaInterleavedUncompressedAnimation (LE 32-bit).
    // Returns false and populates outError on invalid/SE-64bit/corrupted files.
    bool ReadHkxAnimation32(
        const std::uint8_t* data,
        std::size_t size,
        HkxAnimation32& outAnim,
        std::string& outError);

    inline bool ReadHkxAnimation32(
        const std::vector<std::uint8_t>& bytes,
        HkxAnimation32& outAnim,
        std::string& outError)
    {
        return ReadHkxAnimation32(bytes.data(), bytes.size(), outAnim, outError);
    }

}

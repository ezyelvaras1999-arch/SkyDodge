#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

// Pure C++17 Skyrim LE 32-bit dodge clip bank and sampler.
// Ported from Freeflow Combat's ClipBank/ClipTypes (Praisetheford, GPL-3.0-or-later)
// to load loose LE .hkx files directly via HkxAnim32 with zero external baking tools
// and zero game/SKSE headers required.
namespace SkyDodgeLE::Pose {

    struct BoneTransform32 {
        float pos[3]{ 0.0f, 0.0f, 0.0f };
        float rot[4]{ 0.0f, 0.0f, 0.0f, 1.0f }; // x, y, z, w (Havok order)
        float scale[3]{ 1.0f, 1.0f, 1.0f };
    };
    static_assert(sizeof(BoneTransform32) == 40, "BoneTransform32 must be 40 bytes");

    struct ClipAnnotation32 {
        float       time{ 0.0f };
        std::string text;
    };

    struct ClipData32 {
        std::string                    id;
        std::string                    filePath;
        std::uint32_t                  numFrames{ 0 };
        std::uint32_t                  numTracks{ 0 };
        float                          duration{ 0.0f };
        float                          fps{ 30.0f };
        float                          totalForwardDisp{ 0.0f };
        float                          totalLateralDisp{ 0.0f };
        std::vector<ClipAnnotation32>  annotations;
        std::vector<BoneTransform32>   rootMotion; // [numFrames], cumulative from frame 0
        std::vector<BoneTransform32>   frames;     // [numFrames * numTracks], local bone transforms
    };

    class ClipBank32 {
    public:
        void Clear();

        // Loads a single loose LE .hkx file directly into the bank under `id`.
        bool LoadClipFromHkx(
            const std::string& id,
            const char*        path,
            std::string&       outError);

        // Scans a folder (non-recursive) for *.hkx files and loads every valid LE clip.
        // Returns number of clips successfully loaded.
        std::size_t LoadDirectory(
            const char*  dirPath,
            std::size_t* outFailed = nullptr,
            std::string* outLog = nullptr);

        bool Empty() const { return m_clips.empty(); }
        std::size_t Size() const { return m_clips.size(); }
        const std::vector<ClipData32>& GetClips() const { return m_clips; }

        // Case-insensitive lookup by clip ID (filename without .hkx).
        const ClipData32* FindClip(const std::string& id) const;

        // Maps 8-way vanilla dodge direction (0=F, 1=FR, 2=R, 3=BR, 4=B, 5=BL, 6=L, 7=FL)
        // to Freeflow Combat naming: RollForward..RollForwardLeft / StepDodgeForward..StepDodgeForwardLeft.
        // Falls back to Forward if a diagonal clip is missing.
        const ClipData32* FindDodgeClip(bool isRoll, int dir8, bool preferTudm = false) const;

        // Smooth 4-frame Catmull-Rom pose sampling into outPose[0..count-1].
        // Optional boneSkipMask[track] == true leaves outPose[track] untouched.
        // If blendWeight < 0.999f, blends from existing outPose[track] values.
        static void SampleLocalPose(
            const ClipData32& clip,
            float             timeSec,
            BoneTransform32*  outPose,
            std::size_t       maxTracks,
            const std::uint8_t* boneSkipMask = nullptr,
            float             blendWeight = 1.0f);

        // Local-space root motion delta between tPrev and tCur:
        // dPos = inv(R0) * (P1 - P0), dRot = inv(R0) * R1.
        static BoneTransform32 SampleRootDelta(
            const ClipData32& clip,
            float             tPrev,
            float             tCur);

        // Cumulative local-space displacement [x, y, z] between t0 and t1.
        static void SampleCumulativeDisp(
            const ClipData32& clip,
            float             t0,
            float             t1,
            float             outDisp[3]);

        // Bone classification helpers (case-insensitive) matching Freeflow Combat safety rules.
        static bool IsRootBoneName(const std::string& name);
        static bool IsPelvisRootName(const std::string& name);
        static bool IsSkippedBoneName(const std::string& name);
        static bool IsUpperBodyBoneName(const std::string& name);

        // Pure quaternion math helpers (Havok x,y,z,w order).
        static void QuatNormalize(float q[4]);
        static void QuatSlerp(const float a[4], const float b[4], float t, float out[4]);
        static void QuatMul(const float a[4], const float b[4], float out[4]);
        static void QuatConj(const float a[4], float out[4]);
        static void QuatRotateVec(const float q[4], const float v[3], float out[3]);

        // Returns canonical clip name for a given style and 8-way direction.
        static const char* DodgeClipName(bool isRoll, int dir8);

    private:
        std::vector<ClipData32>                      m_clips;
        std::unordered_map<std::string, std::size_t> m_idMap; // lowercased id -> index
    };

} // namespace SkyDodgeLE::Pose

#pragma once

#include "ClipBank32.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

// Skyrim LE 1.9.32.0 runtime pose driver & RTTI/vtable probe for Route B (zero Nemesis / FNIS).
//
// Core playback state machine (PlayDodge, StepSlot, ApplyToPoseBuffer, ConsumeRootDelta)
// is pure C++17 so it compiles and unit-tests cleanly both offline (g++) and inside SkyDodgeLE.dll.
//
// Low-level TESV.exe 1.9.32.0 hook installation uses a read-only RTTI scanner (ProbeHookTargets)
// protected by SEH and explicit byte-signature checks — never blind hardcoded guesses.
namespace SkyDodgeLE::Pose {

    struct PosePlayParams32 {
        bool  isRoll{ false };
        int   dir8{ 0 };              // vanilla 8-way: 0=F, 1=FR, 2=R, 3=BR, 4=B, 5=BL, 6=L, 7=FL
        float speedScale{ 1.0f };
        float rootMotionScale{ 1.0f };
        float blendInSec{ 0.06f };
        float blendOutSec{ 0.10f };
    };

    struct PoseSlot32 {
        std::uint32_t     formID{ 0 };
        const ClipData32* clip{ nullptr };
        PosePlayParams32  params{};
        bool              active{ false };
        bool              fadingOut{ false };
        float             timeSec{ 0.0f };
        float             motionTimeSec{ 0.0f };
        float             blendTimeSec{ 0.0f };
        float             fadeOutTimeSec{ 0.0f };
        float             currentWeight{ 0.0f };
    };

    struct HookTargets32 {
        bool          probed{ false };
        std::uint32_t bshkbAnimGraphVtbl{ 0 };
        std::uint32_t bhkCharProxyVtbl{ 0 };
        std::uint32_t bhkCharRigidBodyVtbl{ 0 };
        std::uint32_t playerCharVtbl{ 0 };
        std::uint32_t charVtbl{ 0 };
        bool          processPoseHooked{ false };
        bool          velocityHooked{ false };
    };

    class PoseDriver32 {
    public:
        static PoseDriver32& Get();

        // Loads all loose LE .hkx dodge clips from `dirPath` (default: "Data\\meshes\\skydodge\\simpledodge").
        // Returns number of clips loaded.
        std::size_t LoadClips(const char* dirPath = "Data\\meshes\\skydodge\\simpledodge");

        const ClipBank32& Bank() const { return m_bank; }
        std::size_t LoadedClipCount() const { return m_bank.Size(); }

        // Switches active clip pack priority (true = TUDM/DMC roll_*/sidestep_*, false = SimpleDodge/Freeflow).
        void SetPreferTudm(bool prefer) { m_preferTudm = prefer; }
        bool PreferTudm() const { return m_preferTudm; }

        // Starts a dodge clip on the given actor FormID using vanilla 8-way direction (dir8).
        // Returns false if no matching clip is loaded in ClipBank32.
        bool StartDodge(std::uint32_t formID, const PosePlayParams32& params);

        // Smoothly fades out the active clip back to vanilla locomotion.
        void StopDodge(std::uint32_t formID, float fadeOutSec = 0.10f);

        // Immediately clears an actor's slot (e.g., on cell change, death, or load).
        void ClearActor(std::uint32_t formID);
        void ClearAll();

        bool IsActorPlaying(std::uint32_t formID) const;
        bool HasWrittenPoseSinceStart(std::uint32_t formID) const;
        bool GetSlotStatus(
            std::uint32_t formID,
            float&        outTime,
            float&        outDuration,
            float&        outWeight,
            bool&         outFadingOut) const;

        // Advances playback clock by `dtSec` and blends the sampled pose into `poseBuf[0..numBones-1]`.
        // Designed to be called directly from the BShkbAnimationGraph::ProcessPose hook or unit tests.
        // Returns true if the buffer was modified.
        bool ApplyToPoseBuffer(
            std::uint32_t       formID,
            BoneTransform32*    poseBuf,
            std::size_t         numBones,
            float               dtSec,
            const std::uint8_t* boneSkipMask = nullptr);

        // Applies directional dodge velocity through TESV.exe CharacterController (verified FreeClimb_LE chain).
        // Preserves vertical gravity (vel[2]), wall collision, and slopes. No-op on non-Win32.
        bool ApplyRootVelocity(
            void* actorPtr,
            float dtSec,
            int   dir8,
            bool  isRoll,
            float speedScale = 1.0f);

        // Consumes the local-space root motion delta since the previous call (scaled by rootMotionScale).
        // Returns false when no active slot exists or delta is zero.
        bool ConsumeRootDelta(
            std::uint32_t formID,
            float         outDisp[3],
            float         outRot[4]);

        // Read-only RTTI scan of TESV.exe 1.9.32.0 to locate live vtables without blind assumptions.
        // Logs findings to SkyDodgeLE.log on Win32; no-op returning false on non-Win32.
        HookTargets32 ProbeHookTargets();
        const HookTargets32& Targets() const { return m_targets; }

    private:
        static float ComputeWeight(const PoseSlot32& slot);

        ClipBank32                                  m_bank;
        mutable std::mutex                          m_lock;
        std::unordered_map<std::uint32_t, PoseSlot32> m_slots;
        bool                                        m_preferTudm{ false };
        HookTargets32                               m_targets{};
    };

} // namespace SkyDodgeLE::Pose

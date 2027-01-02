#include "ClipBank32.h"
#include "HkxAnim32.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <sstream>

namespace SkyDodgeLE::Pose {

    namespace {

        std::string ToLowerAscii(const std::string& s) {
            std::string out;
            out.reserve(s.size());
            for (char c : s) {
                if (c >= 'A' && c <= 'Z') {
                    out.push_back(static_cast<char>(c - 'A' + 'a'));
                } else {
                    out.push_back(c);
                }
            }
            return out;
        }

        bool ContainsCI(const std::string& lowerHaystack, const char* lowerNeedle) {
            return lowerHaystack.find(lowerNeedle) != std::string::npos;
        }

        // Four frames around a fractional frame index using Catmull-Rom weights.
        // Keeps velocity continuous between frames even during slow-motion playback.
        struct Around4 {
            std::size_t f[4]{ 0, 0, 0, 0 };
            float       w[4]{ 0.0f, 1.0f, 0.0f, 0.0f };

            Around4(float frameExact, std::size_t count) {
                if (count == 0) return;
                const std::size_t last = count - 1;
                const float clamped = std::max(0.0f, frameExact);
                const std::size_t i = std::min(last, static_cast<std::size_t>(clamped));
                const float a = std::clamp(clamped - static_cast<float>(i), 0.0f, 1.0f);
                const float aa = a * a;
                const float aaa = aa * a;

                f[0] = (i > 0) ? (i - 1) : 0;
                f[1] = i;
                f[2] = std::min(last, i + 1);
                f[3] = std::min(last, i + 2);

                w[0] = 0.5f * (-a + 2.0f * aa - aaa);
                w[1] = 0.5f * (2.0f - 5.0f * aa + 3.0f * aaa);
                w[2] = 0.5f * (a + 4.0f * aa - 3.0f * aaa);
                w[3] = 0.5f * (aaa - aa);
            }

            void SamplePos(const BoneTransform32* const (&rows)[4], float out[3]) const {
                for (int k = 0; k < 3; ++k) {
                    out[k] = w[0] * rows[0]->pos[k]
                           + w[1] * rows[1]->pos[k]
                           + w[2] * rows[2]->pos[k]
                           + w[3] * rows[3]->pos[k];
                }
            }

            void SampleScale(const BoneTransform32* const (&rows)[4], float out[3]) const {
                for (int k = 0; k < 3; ++k) {
                    out[k] = w[0] * rows[0]->scale[k]
                           + w[1] * rows[1]->scale[k]
                           + w[2] * rows[2]->scale[k]
                           + w[3] * rows[3]->scale[k];
                }
            }

            void SampleRot(const BoneTransform32* const (&rows)[4], float out[4]) const {
                float sum[4]{ 0.0f, 0.0f, 0.0f, 0.0f };
                const float* ref = rows[1]->rot;
                for (int i = 0; i < 4; ++i) {
                    const float* q = rows[i]->rot;
                    const float dot = q[0] * ref[0] + q[1] * ref[1] + q[2] * ref[2] + q[3] * ref[3];
                    const float signW = (dot < 0.0f) ? -w[i] : w[i];
                    for (int k = 0; k < 4; ++k) {
                        sum[k] += signW * q[k];
                    }
                }
                const float len = std::sqrt(
                    sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2] + sum[3] * sum[3]);
                if (len > 1e-4f) {
                    const float inv = 1.0f / len;
                    for (int k = 0; k < 4; ++k) out[k] = sum[k] * inv;
                } else {
                    for (int k = 0; k < 4; ++k) out[k] = ref[k];
                }
            }
        };

    } // namespace

    void ClipBank32::Clear() {
        m_clips.clear();
        m_idMap.clear();
    }

    const char* ClipBank32::DodgeClipName(bool isRoll, int dir8) {
        const int d = ((dir8 % 8) + 8) % 8;
        static const char* kRollNames[8] = {
            "RollForward",
            "RollForwardRight",
            "RollRight",
            "RollBackRight",
            "RollBack",
            "RollBackLeft",
            "RollLeft",
            "RollForwardLeft"
        };
        static const char* kStepNames[8] = {
            "StepDodgeForward",
            "StepDodgeForwardRight",
            "StepDodgeRight",
            "StepDodgeBackRight",
            "StepDodgeBack",
            "StepDodgeBackLeft",
            "StepDodgeLeft",
            "StepDodgeForwardLeft"
        };
        return isRoll ? kRollNames[d] : kStepNames[d];
    }

    bool ClipBank32::LoadClipFromHkx(
        const std::string& id,
        const char*        path,
        std::string&       outError)
    {
        if (!path || !*path) {
            outError = "empty path";
            return false;
        }

        const auto bytes = ReadFileBytes(path);
        if (bytes.empty()) {
            outError = std::string("failed to read file: ") + path;
            return false;
        }

        HkxAnimation32 raw;
        if (!ReadHkxAnimation32(bytes, raw, outError)) {
            return false;
        }

        if (raw.frames <= 0 || raw.tracks <= 0) {
            outError = "animation has zero frames or zero tracks";
            return false;
        }

        const std::size_t expected = static_cast<std::size_t>(raw.frames) * static_cast<std::size_t>(raw.tracks);
        if (raw.t.size() < expected || raw.q.size() < expected || raw.s.size() < expected) {
            outError = "decoded frame buffer smaller than frames*tracks";
            return false;
        }

        ClipData32 clip;
        clip.id        = id;
        clip.filePath  = path;
        clip.numFrames = static_cast<std::uint32_t>(raw.frames);
        clip.numTracks = static_cast<std::uint32_t>(raw.tracks);
        clip.duration  = static_cast<float>(std::max(0.0, raw.duration));
        clip.fps       = (clip.duration > 1e-4f && clip.numFrames > 1)
                       ? static_cast<float>(clip.numFrames - 1) / clip.duration
                       : 30.0f;

        clip.annotations.reserve(raw.annotations.size());
        for (const auto& a : raw.annotations) {
            clip.annotations.push_back({ static_cast<float>(a.first), a.second });
        }

        clip.frames.resize(expected);
        for (std::size_t i = 0; i < expected; ++i) {
            BoneTransform32& dst = clip.frames[i];
            dst.pos[0] = static_cast<float>(raw.t[i][0]);
            dst.pos[1] = static_cast<float>(raw.t[i][1]);
            dst.pos[2] = static_cast<float>(raw.t[i][2]);
            dst.rot[0] = static_cast<float>(raw.q[i][0]);
            dst.rot[1] = static_cast<float>(raw.q[i][1]);
            dst.rot[2] = static_cast<float>(raw.q[i][2]);
            dst.rot[3] = static_cast<float>(raw.q[i][3]);
            QuatNormalize(dst.rot);
            dst.scale[0] = static_cast<float>(raw.s[i][0]);
            dst.scale[1] = static_cast<float>(raw.s[i][1]);
            dst.scale[2] = static_cast<float>(raw.s[i][2]);
        }

        // Build cumulative root motion track from track 0 (NPC Root [Root]).
        clip.rootMotion.resize(clip.numFrames);
        const std::size_t nTracks = clip.numTracks;
        for (std::uint32_t f = 0; f < clip.numFrames; ++f) {
            clip.rootMotion[f] = clip.frames[static_cast<std::size_t>(f) * nTracks];
        }

        // Total displacement in clip-local space relative to frame 0.
        if (clip.numFrames >= 2) {
            float disp[3]{ 0.0f, 0.0f, 0.0f };
            SampleCumulativeDisp(clip, 0.0f, clip.duration, disp);
            // Skyrim forward axis is +Y, lateral is +X.
            clip.totalLateralDisp = disp[0];
            clip.totalForwardDisp = disp[1];
        }

        const std::string key = ToLowerAscii(id);
        auto it = m_idMap.find(key);
        if (it != m_idMap.end()) {
            m_clips[it->second] = std::move(clip);
        } else {
            m_idMap[key] = m_clips.size();
            m_clips.push_back(std::move(clip));
        }

        outError.clear();
        return true;
    }

    std::size_t ClipBank32::LoadDirectory(
        const char*  dirPath,
        std::size_t* outFailed,
        std::string* outLog)
    {
        if (outFailed) *outFailed = 0;
        if (!dirPath || !*dirPath) return 0;

        namespace fs = std::filesystem;
        std::error_code ec;
        if (!fs::exists(dirPath, ec) || !fs::is_directory(dirPath, ec)) {
            if (outLog) {
                *outLog = std::string("directory not found: ") + dirPath;
            }
            return 0;
        }

        std::vector<fs::path> files;
        for (const auto& entry : fs::directory_iterator(dirPath, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            const std::string ext = ToLowerAscii(entry.path().extension().string());
            if (ext == ".hkx") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());

        std::size_t loaded = 0;
        std::size_t failed = 0;
        std::ostringstream log;

        for (const auto& p : files) {
            const std::string stem = p.stem().string();
            const std::string full = p.string();
            std::string err;
            if (LoadClipFromHkx(stem, full.c_str(), err)) {
                ++loaded;
            } else {
                ++failed;
                if (outLog) {
                    log << "FAIL " << stem << ": " << err << "\n";
                }
            }
        }

        if (outFailed) *outFailed = failed;
        if (outLog) *outLog = log.str();
        return loaded;
    }

    const ClipData32* ClipBank32::FindClip(const std::string& id) const {
        const auto it = m_idMap.find(ToLowerAscii(id));
        if (it == m_idMap.end()) return nullptr;
        return &m_clips[it->second];
    }

    static const char* TudmClipName(bool isRoll, int dir8) {
        const int d = ((dir8 % 8) + 8) % 8;
        static const char* kTudmRoll[8] = {
            "roll_forward",
            "roll_forwardright",
            "roll_right",
            "roll_backwardright",
            "roll_backward",
            "roll_backwardleft",
            "roll_left",
            "roll_forwardleft"
        };
        static const char* kTudmStep[8] = {
            "sidestep_forward",
            "sidestep_forwardright",
            "sidestep_right",
            "sidestep_backwardright",
            "sidestep_backward",
            "sidestep_backwardleft",
            "sidestep_left",
            "sidestep_forwardleft"
        };
        return isRoll ? kTudmRoll[d] : kTudmStep[d];
    }

    const ClipData32* ClipBank32::FindDodgeClip(bool isRoll, int dir8, bool preferTudm) const {
        // Strict pack & style separation:
        // - SimpleDodge (preferTudm=false) ONLY uses SimpleDodge/Freeflow clips matching the requested style (Roll vs Sidestep).
        // - TUDM (preferTudm=true) ONLY uses TUDM clips matching the requested style (Roll vs Sidestep).
        // - Diagonals fall back to cardinal axis inside the SAME pack & style (never swapping Roll <-> Sidestep).
        const int d = ((dir8 % 8) + 8) % 8;
        const int cardinalFallback = (d == 1 || d == 7) ? 0 :
                                     (d == 3 || d == 5) ? 4 : d;

        if (preferTudm) {
            if (const ClipData32* exact = FindClip(TudmClipName(isRoll, d))) return exact;
            if (cardinalFallback != d) {
                if (const ClipData32* card = FindClip(TudmClipName(isRoll, cardinalFallback))) return card;
            }
            return FindClip(TudmClipName(isRoll, 0));
        }

        if (const ClipData32* exact = FindClip(DodgeClipName(isRoll, d))) return exact;
        if (cardinalFallback != d) {
            if (const ClipData32* card = FindClip(DodgeClipName(isRoll, cardinalFallback))) return card;
        }
        return FindClip(DodgeClipName(isRoll, 0));
    }

    void ClipBank32::SampleLocalPose(
        const ClipData32& clip,
        float             timeSec,
        BoneTransform32*  outPose,
        std::size_t       maxTracks,
        const std::uint8_t* boneSkipMask,
        float             blendWeight)
    {
        if (!outPose || clip.numFrames == 0 || clip.numTracks == 0 || maxTracks == 0) {
            return;
        }
        const float w = std::clamp(blendWeight, 0.0f, 1.0f);
        if (w <= 1e-4f) return;

        const float clampedT = std::clamp(timeSec, 0.0f, std::max(0.0f, clip.duration));
        const float frameExact = clampedT * clip.fps;
        const Around4 around(frameExact, clip.numFrames);

        const std::size_t nTracks = clip.numTracks;
        const std::size_t count = std::min<std::size_t>(nTracks, maxTracks);

        for (std::size_t t = 0; t < count; ++t) {
            if (boneSkipMask && boneSkipMask[t]) continue;

            const BoneTransform32* const rows[4] = {
                &clip.frames[around.f[0] * nTracks + t],
                &clip.frames[around.f[1] * nTracks + t],
                &clip.frames[around.f[2] * nTracks + t],
                &clip.frames[around.f[3] * nTracks + t]
            };

            float sampledPos[3];
            float sampledRot[4];
            float sampledScale[3];
            around.SamplePos(rows, sampledPos);
            around.SampleRot(rows, sampledRot);
            around.SampleScale(rows, sampledScale);

            BoneTransform32& dst = outPose[t];
            if (w >= 0.999f) {
                std::memcpy(dst.pos, sampledPos, sizeof(sampledPos));
                std::memcpy(dst.rot, sampledRot, sizeof(sampledRot));
                std::memcpy(dst.scale, sampledScale, sizeof(sampledScale));
            } else {
                for (int k = 0; k < 3; ++k) {
                    dst.pos[k] += w * (sampledPos[k] - dst.pos[k]);
                    dst.scale[k] += w * (sampledScale[k] - dst.scale[k]);
                }
                float blended[4];
                QuatSlerp(dst.rot, sampledRot, w, blended);
                std::memcpy(dst.rot, blended, sizeof(blended));
            }
        }
    }

    BoneTransform32 ClipBank32::SampleRootDelta(
        const ClipData32& clip,
        float             tPrev,
        float             tCur)
    {
        BoneTransform32 ident;
        if (clip.rootMotion.size() < 2 || tCur <= tPrev) {
            return ident;
        }

        auto sampleAt = [&](float tSec) -> BoneTransform32 {
            const float ct = std::clamp(tSec, 0.0f, std::max(0.0f, clip.duration));
            const float fExact = ct * clip.fps;
            const Around4 around(fExact, clip.rootMotion.size());
            const BoneTransform32* const rows[4] = {
                &clip.rootMotion[around.f[0]],
                &clip.rootMotion[around.f[1]],
                &clip.rootMotion[around.f[2]],
                &clip.rootMotion[around.f[3]]
            };
            BoneTransform32 out;
            around.SamplePos(rows, out.pos);
            around.SampleRot(rows, out.rot);
            return out;
        };

        const BoneTransform32 m0 = sampleAt(tPrev);
        const BoneTransform32 m1 = sampleAt(tCur);

        float invR0[4], dRot[4], diff[3], localDiff[3];
        QuatConj(m0.rot, invR0);
        QuatMul(invR0, m1.rot, dRot);
        QuatNormalize(dRot);
        for (int k = 0; k < 3; ++k) {
            diff[k] = m1.pos[k] - m0.pos[k];
        }
        QuatRotateVec(invR0, diff, localDiff);

        BoneTransform32 delta;
        std::memcpy(delta.pos, localDiff, sizeof(localDiff));
        std::memcpy(delta.rot, dRot, sizeof(dRot));
        return delta;
    }

    void ClipBank32::SampleCumulativeDisp(
        const ClipData32& clip,
        float             t0,
        float             t1,
        float             outDisp[3])
    {
        const BoneTransform32 d = SampleRootDelta(clip, t0, t1);
        outDisp[0] = d.pos[0];
        outDisp[1] = d.pos[1];
        outDisp[2] = d.pos[2];
    }

    bool ClipBank32::IsRootBoneName(const std::string& name) {
        const std::string low = ToLowerAscii(name);
        return low == "npc root [root]" || low == "npc";
    }

    bool ClipBank32::IsPelvisRootName(const std::string& name) {
        const std::string low = ToLowerAscii(name);
        return low == "npc com [com ]" || low == "npc pelvis [pelv]";
    }

    bool ClipBank32::IsSkippedBoneName(const std::string& name) {
        const std::string low = ToLowerAscii(name);
        return ContainsCI(low, "camera")
            || ContainsCI(low, "weaponsword") || ContainsCI(low, "weaponaxe")
            || ContainsCI(low, "weaponback")  || ContainsCI(low, "weaponbow")
            || ContainsCI(low, "weapondagger")|| ContainsCI(low, "weaponmace")
            || ContainsCI(low, "weaponstaff") || ContainsCI(low, "quiver")
            || ContainsCI(low, "skirt")       || ContainsCI(low, "belly")
            || ContainsCI(low, "wing")        || ContainsCI(low, "anus")
            || ContainsCI(low, "breast")      || ContainsCI(low, "butt")
            || ContainsCI(low, "tail")        || ContainsCI(low, "cloak")
            || ContainsCI(low, "cape")        || ContainsCI(low, "hair")
            || ContainsCI(low, "hdt")         || ContainsCI(low, "smp")
            || ContainsCI(low, "braid")       || ContainsCI(low, "pony")
            || ContainsCI(low, "cme ");
    }

    bool ClipBank32::IsUpperBodyBoneName(const std::string& name) {
        const std::string low = ToLowerAscii(name);
        return ContainsCI(low, "spine")
            || ContainsCI(low, "clavicle") || ContainsCI(low, "upperarm")
            || ContainsCI(low, "forearm")  || ContainsCI(low, "hand")
            || ContainsCI(low, "neck")     || ContainsCI(low, "head")
            || low == "weapon" || low == "shield";
    }

    void ClipBank32::QuatNormalize(float q[4]) {
        const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        if (n > 1e-6f) {
            const float inv = 1.0f / n;
            q[0] *= inv; q[1] *= inv; q[2] *= inv; q[3] *= inv;
        } else {
            q[0] = 0.0f; q[1] = 0.0f; q[2] = 0.0f; q[3] = 1.0f;
        }
    }

    void ClipBank32::QuatSlerp(const float a[4], const float b[4], float t, float out[4]) {
        float bx = b[0], by = b[1], bz = b[2], bw = b[3];
        float dot = a[0] * bx + a[1] * by + a[2] * bz + a[3] * bw;
        if (dot < 0.0f) {
            dot = -dot;
            bx = -bx; by = -by; bz = -bz; bw = -bw;
        }
        if (dot > 0.9995f) {
            out[0] = a[0] + t * (bx - a[0]);
            out[1] = a[1] + t * (by - a[1]);
            out[2] = a[2] + t * (bz - a[2]);
            out[3] = a[3] + t * (bw - a[3]);
        } else {
            const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
            const float sinT0 = std::sin(theta0);
            const float s0 = std::sin((1.0f - t) * theta0) / sinT0;
            const float s1 = std::sin(t * theta0) / sinT0;
            out[0] = s0 * a[0] + s1 * bx;
            out[1] = s0 * a[1] + s1 * by;
            out[2] = s0 * a[2] + s1 * bz;
            out[3] = s0 * a[3] + s1 * bw;
        }
        QuatNormalize(out);
    }

    void ClipBank32::QuatMul(const float a[4], const float b[4], float out[4]) {
        const float ax = a[0], ay = a[1], az = a[2], aw = a[3];
        const float bx = b[0], by = b[1], bz = b[2], bw = b[3];
        out[0] = aw * bx + ax * bw + ay * bz - az * by;
        out[1] = aw * by - ax * bz + ay * bw + az * bx;
        out[2] = aw * bz + ax * by - ay * bx + az * bw;
        out[3] = aw * bw - ax * bx - ay * by - az * bz;
    }

    void ClipBank32::QuatConj(const float a[4], float out[4]) {
        out[0] = -a[0]; out[1] = -a[1]; out[2] = -a[2]; out[3] = a[3];
    }

    void ClipBank32::QuatRotateVec(const float q[4], const float v[3], float out[3]) {
        const float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
        const float tx = 2.0f * (qy * v[2] - qz * v[1]);
        const float ty = 2.0f * (qz * v[0] - qx * v[2]);
        const float tz = 2.0f * (qx * v[1] - qy * v[0]);
        out[0] = v[0] + qw * tx + (qy * tz - qz * ty);
        out[1] = v[1] + qw * ty + (qz * tx - qx * tz);
        out[2] = v[2] + qw * tz + (qx * ty - qy * tx);
    }

} // namespace SkyDodgeLE::Pose

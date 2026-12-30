#include "HkxAnim32.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace SkyDodgeLE::Pose {

    namespace {
        using Bytes = std::vector<std::uint8_t>;
        using Quat = std::array<double, 4>;

        template <class T>
        T At(const std::uint8_t* data, std::size_t size, std::size_t off) {
            if (off > size || size - off < sizeof(T)) {
                throw std::runtime_error("file ends too early");
            }
            T v;
            std::memcpy(&v, data + off, sizeof(T));
            return v;
        }

        std::string ReadCString(const std::uint8_t* data, std::size_t size, std::size_t off) {
            std::string s;
            while (off < size) {
                const char c = static_cast<char>(data[off++]);
                if (c == '\0') break;
                s.push_back(c);
            }
            return s;
        }

        struct PackReader32 {
            const std::uint8_t* b;
            std::size_t size;
            std::unordered_map<std::uint32_t, std::uint32_t> fix;
            std::vector<std::pair<std::string, std::uint32_t>> objects;
            bool is64 = false;

            PackReader32(const std::uint8_t* data, std::size_t sz) : b(data), size(sz) {
                static constexpr std::uint8_t kMagic[8] = { 0x57, 0xE0, 0xE0, 0x57, 0x10, 0xC0, 0xC0, 0x10 };
                if (size < 64 || std::memcmp(b, kMagic, 8) != 0) {
                    throw std::runtime_error("not a Havok packfile");
                }
                if (b[16] != 4 && b[16] != 8) {
                    throw std::runtime_error("unsupported Havok packfile ptrSize");
                }
                is64 = (b[16] == 8);
                const auto numSec = At<std::int32_t>(b, size, 20);
                if (numSec < 1 || numSec > 16) {
                    throw std::runtime_error("invalid section count");
                }
                struct Section { std::uint32_t start, loc, glob, virt, exp; };
                std::vector<Section> secs;
                secs.reserve(static_cast<std::size_t>(numSec));
                for (std::int32_t i = 0; i < numSec; ++i) {
                    const std::size_t o = 64 + 48 * static_cast<std::size_t>(i) + 20;
                    secs.push_back({
                        At<std::uint32_t>(b, size, o),
                        At<std::uint32_t>(b, size, o + 4),
                        At<std::uint32_t>(b, size, o + 8),
                        At<std::uint32_t>(b, size, o + 12),
                        At<std::uint32_t>(b, size, o + 16)
                    });
                }
                auto base = [&](std::int32_t idx) -> std::uint32_t {
                    if (idx < 0 || idx >= numSec) throw std::runtime_error("invalid section index");
                    return secs[static_cast<std::size_t>(idx)].start;
                };
                for (const auto& s : secs) {
                    for (std::size_t q = std::size_t{ s.start } + s.loc; q + 8 <= std::size_t{ s.start } + s.glob; q += 8) {
                        const auto a = At<std::int32_t>(b, size, q);
                        if (a != -1) {
                            fix[s.start + static_cast<std::uint32_t>(a)] =
                                s.start + static_cast<std::uint32_t>(At<std::int32_t>(b, size, q + 4));
                        }
                    }
                    for (std::size_t q = std::size_t{ s.start } + s.glob; q + 12 <= std::size_t{ s.start } + s.virt; q += 12) {
                        const auto a = At<std::int32_t>(b, size, q);
                        if (a != -1) {
                            fix[s.start + static_cast<std::uint32_t>(a)] =
                                base(At<std::int32_t>(b, size, q + 4)) +
                                static_cast<std::uint32_t>(At<std::int32_t>(b, size, q + 8));
                        }
                    }
                    for (std::size_t q = std::size_t{ s.start } + s.virt; q + 12 <= std::size_t{ s.start } + s.exp; q += 12) {
                        const auto a = At<std::int32_t>(b, size, q);
                        if (a != -1) {
                            const auto strOff = std::size_t{ base(At<std::int32_t>(b, size, q + 4)) } +
                                static_cast<std::uint32_t>(At<std::int32_t>(b, size, q + 8));
                            objects.emplace_back(ReadCString(b, size, strOff), s.start + static_cast<std::uint32_t>(a));
                        }
                    }
                }
            }

            // LE 32-bit hkArray: ptr @ +0, size @ +4; SE 64-bit hkArray: ptr @ +0, size @ +8
            std::pair<std::uint32_t, int> Array(std::uint32_t off) const {
                const int n = At<std::int32_t>(b, size, std::size_t{ off } + (is64 ? 8u : 4u));
                if (n < 0 || n > 50000000) throw std::runtime_error("invalid hkArray size");
                const auto it = fix.find(off);
                if (it == fix.end() && n > 0) throw std::runtime_error("missing hkArray pointer fixup");
                return { (it == fix.end()) ? 0u : it->second, n };
            }

            std::string String(std::uint32_t off) const {
                const auto it = fix.find(off);
                return (it == fix.end()) ? std::string{} : ReadCString(b, size, it->second);
            }
        };

        Quat Insert(const std::array<double, 3>& v, int at, double r) {
            Quat q{};
            for (int i = 0, k = 0; i < 4; ++i) q[i] = (i == at) ? r : v[k++];
            return q;
        }

        Quat Quat40(const Bytes& d, std::size_t o) {
            At<std::array<std::uint8_t, 5>>(d.data(), d.size(), o);
            std::uint64_t v = 0;
            for (int i = 0; i < 5; ++i) v |= static_cast<std::uint64_t>(d[o + i]) << (8 * i);
            std::array<double, 3> c{};
            for (int i = 0; i < 3; ++i) c[i] = (static_cast<double>((v >> (12 * i)) & 0xFFF) - 2047.0) * 0.000345436;
            const double r = std::sqrt(std::max(0.0, 1.0 - (c[0] * c[0] + c[1] * c[1] + c[2] * c[2])));
            return Insert(c, static_cast<int>((v >> 36) & 3), ((v >> 38) & 1) ? -r : r);
        }

        Quat Quat48(const Bytes& d, std::size_t o) {
            const auto w = At<std::array<std::uint16_t, 3>>(d.data(), d.size(), o);
            const int at = ((w[1] >> 14) & 2) | ((w[0] >> 15) & 1);
            std::array<double, 3> c{};
            for (int i = 0; i < 3; ++i) c[i] = (static_cast<double>(w[i] & 0x7FFF) - 16383.0) * 0.000043161;
            const double r = std::sqrt(std::max(0.0, 1.0 - (c[0] * c[0] + c[1] * c[1] + c[2] * c[2])));
            return Insert(c, at, (w[2] >> 15) ? -r : r);
        }

        Quat Quat128(const Bytes& d, std::size_t o) {
            const auto f = At<std::array<float, 4>>(d.data(), d.size(), o);
            return { f[0], f[1], f[2], f[3] };
        }

        int Basis(const std::uint8_t* knots, int deg, int ncp, double t, double (&N)[16]) {
            int span = deg;
            while (span < ncp - 1 && t >= knots[span + 1]) ++span;
            N[0] = 1.0;
            for (int i = 1; i <= deg; ++i) {
                double M[16]{};
                for (int j = 0; j < i; ++j) {
                    const double lo = knots[span - i + 1 + j];
                    const double hi = knots[span + 1 + j];
                    const double a = (hi > lo) ? (t - lo) / (hi - lo) : 0.0;
                    M[j] += N[j] * (1.0 - a);
                    M[j + 1] += N[j] * a;
                }
                std::copy(M, M + i + 1, N);
            }
            return span - deg;
        }

        void AllocAnim(HkxAnimation32& a, double duration, int frames, int tracks) {
            if (frames < 1 || tracks < 1 || frames > 40000 || tracks > 2000 ||
                static_cast<std::int64_t>(frames) * tracks > 8000000 ||
                !std::isfinite(duration) || duration < 0.0 || duration > 600.0) {
                throw std::runtime_error("animation dimensions out of range");
            }
            a.duration = duration;
            a.frames = frames;
            a.tracks = tracks;
            const auto n = static_cast<std::size_t>(frames) * static_cast<std::size_t>(tracks);
            a.t.assign(n, { 0.0, 0.0, 0.0 });
            a.q.assign(n, { 0.0, 0.0, 0.0, 1.0 });
            a.s.assign(n, { 1.0, 1.0, 1.0 });
        }

        // Shared spline block decoder used by both binary Havok packfiles (LE/SE) and XML <hktagfile>.
        void DecodeSplineBlocks(
            const Bytes&                      d,
            const std::vector<std::uint32_t>& blockOffsets,
            int                               ntr,
            int                               nfr,
            int                               nbl,
            int                               maxf,
            int                               maskq,
            double                            duration,
            HkxAnimation32&                   outAnim)
        {
            AllocAnim(outAnim, duration, nfr, ntr);
            if (nbl < 1 || nbl > nfr + 1 || maxf < 2 || maxf > 4096 || maskq < 0) {
                throw std::runtime_error("invalid spline block parameters");
            }
            if (static_cast<int>(blockOffsets.size()) < nbl) {
                throw std::runtime_error("blockOffsets smaller than numBlocks");
            }

            struct Spline {
                int n = 0;
                int deg = 0;
                std::vector<std::uint8_t> knots;
            };
            auto readSpline = [&](std::size_t& q) {
                Spline s;
                s.n = At<std::uint16_t>(d.data(), d.size(), q);
                s.deg = At<std::uint8_t>(d.data(), d.size(), q + 2);
                const auto count = static_cast<std::size_t>(s.n) + static_cast<std::size_t>(s.deg) + 2;
                if (s.deg > 8 || s.n < s.deg || q + 3 + count > d.size()) {
                    throw std::runtime_error("invalid spline header");
                }
                s.knots.assign(d.begin() + static_cast<std::ptrdiff_t>(q + 3),
                               d.begin() + static_cast<std::ptrdiff_t>(q + 3 + count));
                q += 3 + count;
                return s;
            };

            std::vector<Quat> cq;
            std::vector<std::array<double, 3>> cp;
            for (int bi = 0; bi < nbl; ++bi) {
                const std::size_t base = blockOffsets[static_cast<std::size_t>(bi)];
                if (base >= d.size() || base + static_cast<std::size_t>(maskq) > d.size()) {
                    throw std::runtime_error("spline block offset out of bounds");
                }
                const int f0 = bi * (maxf - 1);
                const int f1 = std::min(nfr, f0 + maxf);
                std::size_t q = base + static_cast<std::size_t>(maskq);
                auto align = [&](std::size_t x, std::size_t a) {
                    return base + ((x - base + a - 1) / a) * a;
                };

                for (int tr = 0; tr < ntr; ++tr) {
                    const auto m = At<std::array<std::uint8_t, 4>>(d.data(), d.size(), base + 4 * static_cast<std::size_t>(tr));
                    auto readVec = [&](std::vector<std::array<double, 3>>& dst, std::uint8_t mask, int quant, double noneVal) {
                        const bool dyn = (mask & 0x70) != 0;
                        Spline s;
                        if (dyn) {
                            s = readSpline(q);
                            q = align(q, 4);
                        }
                        double lo[3]{}, hi[3]{};
                        for (int i = 0; i < 3; ++i) {
                            if ((mask >> (4 + i)) & 1) {
                                lo[i] = At<float>(d.data(), d.size(), q);
                                hi[i] = At<float>(d.data(), d.size(), q + 4);
                                q += 8;
                            } else {
                                double v = noneVal;
                                if ((mask >> i) & 1) {
                                    v = At<float>(d.data(), d.size(), q);
                                    q += 4;
                                }
                                for (int f = f0; f < f1; ++f) {
                                    dst[static_cast<std::size_t>(f) * static_cast<std::size_t>(ntr) + static_cast<std::size_t>(tr)][i] = v;
                                }
                            }
                        }
                        if (dyn) {
                            cp.assign(static_cast<std::size_t>(s.n) + 1, { 0.0, 0.0, 0.0 });
                            for (auto& c : cp) {
                                for (int i = 0; i < 3; ++i) {
                                    if (!((mask >> (4 + i)) & 1)) continue;
                                    const double raw = (quant == 1)
                                        ? At<std::uint16_t>(d.data(), d.size(), q) / 65535.0
                                        : At<std::uint8_t>(d.data(), d.size(), q) / 255.0;
                                    q += (quant == 1) ? 2 : 1;
                                    c[i] = lo[i] + (hi[i] - lo[i]) * raw;
                                }
                            }
                            for (int f = f0; f < f1; ++f) {
                                double N[16]{};
                                const int at = Basis(s.knots.data(), s.deg, s.n + 1, f - f0, N);
                                for (int i = 0; i < 3; ++i) {
                                    if (!((mask >> (4 + i)) & 1)) continue;
                                    double v = 0.0;
                                    for (int j = 0; j <= s.deg; ++j) v += N[j] * cp[static_cast<std::size_t>(at + j)][i];
                                    dst[static_cast<std::size_t>(f) * static_cast<std::size_t>(ntr) + static_cast<std::size_t>(tr)][i] = v;
                                }
                            }
                        }
                        q = align(q, 4);
                    };

                    readVec(outAnim.t, m[1], m[0] & 3, 0.0);

                    const int quant = (m[0] >> 2) & 15;
                    if (quant != 1 && quant != 2 && quant != 5) {
                        throw std::runtime_error("unsupported quaternion quantization");
                    }
                    auto readQ = (quant == 1) ? Quat40 : (quant == 2) ? Quat48 : Quat128;
                    const std::size_t qsz = (quant == 1) ? 5 : (quant == 2) ? 6 : 16;
                    const std::size_t qal = (quant == 1) ? 1 : (quant == 2) ? 2 : 4;
                    if (m[2] & 0xF0) {
                        const auto s = readSpline(q);
                        q = align(q, qal);
                        cq.resize(static_cast<std::size_t>(s.n) + 1);
                        for (auto& c : cq) {
                            c = readQ(d, q);
                            q += qsz;
                        }
                        for (int f = f0; f < f1; ++f) {
                            double N[16]{};
                            const int at = Basis(s.knots.data(), s.deg, s.n + 1, f - f0, N);
                            Quat v{};
                            for (int j = 0; j <= s.deg; ++j) {
                                for (int i = 0; i < 4; ++i) v[i] += N[j] * cq[static_cast<std::size_t>(at + j)][i];
                            }
                            const double len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
                            if (!(len > 1e-9)) throw std::runtime_error("degenerate quaternion");
                            for (auto& x : v) x /= len;
                            outAnim.q[static_cast<std::size_t>(f) * static_cast<std::size_t>(ntr) + static_cast<std::size_t>(tr)] = v;
                        }
                    } else {
                        Quat v{ 0.0, 0.0, 0.0, 1.0 };
                        if (m[2] & 0x0F) {
                            q = align(q, qal);
                            v = readQ(d, q);
                            q += qsz;
                        }
                        for (int f = f0; f < f1; ++f) {
                            outAnim.q[static_cast<std::size_t>(f) * static_cast<std::size_t>(ntr) + static_cast<std::size_t>(tr)] = v;
                        }
                    }
                    q = align(q, 4);

                    readVec(outAnim.s, m[3], (m[0] >> 6) & 3, 1.0);
                }
            }
        }

        // Verified LE 32-bit offsets inside hkaAnimation base:
        //   duration @ +0x0C, numberOfTransformTracks @ +0x10, annotationTracks @ +0x1C (stride 16B: trackName@0, annotations@4)
        //   hkaAnnotationTrack::annotations element (LE 32-bit, stride 8B): float time @ +0, const char* text @ +4
        void DecodeAnnotationsLE(const PackReader32& p, std::uint32_t animOff, HkxAnimation32& out) {
            const auto [aa, an] = p.Array(animOff + 0x1Cu);
            for (int i = 0; i < an; ++i) {
                const std::uint32_t trOff = aa + static_cast<std::uint32_t>(i) * 16u;
                const auto [e, en] = p.Array(trOff + 4u);
                for (int k = 0; k < en; ++k) {
                    const std::uint32_t evOff = e + static_cast<std::uint32_t>(k) * 8u;
                    const float tm = At<float>(p.b, p.size, evOff);
                    out.annotations.emplace_back(
                        std::nearbyint(static_cast<double>(tm) * 1e4) / 1e4,
                        p.String(evOff + 4u));
                }
            }
        }

        HkxAnimation32 DecodeUncompressedLE(const PackReader32& p, std::uint32_t o) {
            HkxAnimation32 out;
            const auto [a, n] = p.Array(o + (p.is64 ? 56u : 0x28u));
            const int tracks = At<std::int32_t>(p.b, p.size, std::size_t{ o } + (p.is64 ? 24u : 0x10u));
            AllocAnim(out, At<float>(p.b, p.size, std::size_t{ o } + (p.is64 ? 20u : 0x0Cu)), tracks > 0 ? n / tracks : 0, tracks);
            for (std::size_t i = 0; i < out.t.size(); ++i) {
                const auto x = At<std::array<float, 12>>(p.b, p.size, a + 48 * i);
                out.t[i] = { x[0], x[1], x[2] };
                out.q[i] = { x[4], x[5], x[6], x[7] };
                out.s[i] = { x[8], x[9], x[10] };
            }
            DecodeAnnotationsLE(p, o, out);
            return out;
        }

        // Detects Havok <hktagfile> XML (used natively by TUDM 3rd-person .hkx clips).
        bool LooksLikeXmlHkTagfile(const std::uint8_t* data, std::size_t size) {
            std::size_t i = 0;
            if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
                i = 3;
            }
            while (i < size && (data[i] == ' ' || data[i] == '\t' || data[i] == '\r' || data[i] == '\n')) {
                ++i;
            }
            const std::size_t rem = (i < size) ? (size - i) : 0;
            if (rem < 10) return false;
            const std::string_view head(reinterpret_cast<const char*>(data + i), std::min<std::size_t>(rem, 128));
            return head.rfind("<?xml", 0) == 0 || head.rfind("<hktagfile", 0) == 0;
        }

        bool ExtractXmlTagBody(
            std::string_view block,
            const char*      openTagPrefix,
            const char*      closeTag,
            std::string_view& outBody)
        {
            const std::size_t pos = block.find(openTagPrefix);
            if (pos == std::string_view::npos) return false;
            const std::size_t gt = block.find('>', pos);
            if (gt == std::string_view::npos) return false;
            const std::size_t end = block.find(closeTag, gt + 1);
            if (end == std::string_view::npos) return false;
            outBody = block.substr(gt + 1, end - (gt + 1));
            return true;
        }

        int ParseXmlInt(std::string_view block, const char* openTagPrefix) {
            std::string_view body;
            if (!ExtractXmlTagBody(block, openTagPrefix, "</int>", body)) {
                throw std::runtime_error(std::string("missing XML int: ") + openTagPrefix);
            }
            const std::string tmp(body);
            char* endPtr = nullptr;
            const long v = std::strtol(tmp.c_str(), &endPtr, 10);
            if (endPtr == tmp.c_str()) {
                throw std::runtime_error(std::string("invalid XML int: ") + openTagPrefix);
            }
            return static_cast<int>(v);
        }

        double ParseXmlReal(std::string_view block, const char* openTagPrefix) {
            std::string_view body;
            if (!ExtractXmlTagBody(block, openTagPrefix, "</real>", body)) {
                throw std::runtime_error(std::string("missing XML real: ") + openTagPrefix);
            }
            std::size_t i = 0;
            while (i < body.size() && std::isspace(static_cast<unsigned char>(body[i]))) ++i;
            if (i < body.size() && (body[i] == 'x' || body[i] == 'X')) {
                const std::string hexStr(body.substr(i + 1));
                char* endPtr = nullptr;
                const unsigned long bits = std::strtoul(hexStr.c_str(), &endPtr, 16);
                if (endPtr != hexStr.c_str()) {
                    const std::uint32_t u32 = static_cast<std::uint32_t>(bits);
                    float f = 0.0f;
                    std::memcpy(&f, &u32, sizeof(f));
                    return static_cast<double>(f);
                }
            }
            const std::string decStr(body.substr(i));
            char* endPtr = nullptr;
            const double v = std::strtod(decStr.c_str(), &endPtr);
            if (endPtr == decStr.c_str()) {
                throw std::runtime_error(std::string("invalid XML real: ") + openTagPrefix);
            }
            return v;
        }

        template <typename T>
        std::vector<T> ParseXmlDecimalArray(std::string_view block, const char* openTagPrefix) {
            std::string_view body;
            if (!ExtractXmlTagBody(block, openTagPrefix, "</array>", body)) {
                throw std::runtime_error(std::string("missing XML array: ") + openTagPrefix);
            }
            std::vector<T> out;
            const char* p = body.data();
            const char* const end = p + body.size();
            while (p < end) {
                while (p < end && std::isspace(static_cast<unsigned char>(*p))) ++p;
                if (p >= end) break;
                if (p + 1 < end && p[0] == '<' && p[1] == '!') {
                    while (p < end && *p != '>') ++p;
                    if (p < end) ++p;
                    continue;
                }
                std::uint32_t v = 0;
                bool any = false;
                while (p < end && *p >= '0' && *p <= '9') {
                    v = v * 10u + static_cast<std::uint32_t>(*p - '0');
                    any = true;
                    ++p;
                }
                if (!any) {
                    ++p;
                    continue;
                }
                out.push_back(static_cast<T>(v));
            }
            return out;
        }

        bool ReadHkTagfileXmlAnimation32(
            const std::uint8_t* data,
            std::size_t         size,
            HkxAnimation32&     outAnim,
            std::string&        outError)
        {
            const std::string_view xml(reinterpret_cast<const char*>(data), size);
            const std::size_t objPos = xml.find("type=\"hkaSplineCompressedAnimation\"");
            if (objPos == std::string_view::npos) {
                outError = "XML hktagfile has no hkaSplineCompressedAnimation object";
                return false;
            }
            const std::size_t objEnd = xml.find("</object>", objPos);
            if (objEnd == std::string_view::npos) {
                outError = "XML hktagfile truncated hkaSplineCompressedAnimation object";
                return false;
            }
            const std::string_view block = xml.substr(objPos, objEnd - objPos);

            const double dur   = ParseXmlReal(block, "<real name=\"duration\"");
            const int ntr      = ParseXmlInt(block, "<int name=\"numberOfTransformTracks\"");
            const int nfr      = ParseXmlInt(block, "<int name=\"numFrames\"");
            const int nbl      = ParseXmlInt(block, "<int name=\"numBlocks\"");
            const int maxf     = ParseXmlInt(block, "<int name=\"maxFramesPerBlock\"");
            const int maskq    = ParseXmlInt(block, "<int name=\"maskAndQuantizationSize\"");
            const auto offsets = ParseXmlDecimalArray<std::uint32_t>(block, "<array name=\"blockOffsets\"");
            const auto bytes   = ParseXmlDecimalArray<std::uint8_t>(block, "<array name=\"data\"");

            DecodeSplineBlocks(bytes, offsets, ntr, nfr, nbl, maxf, maskq, dur, outAnim);
            return true;
        }
    }

    std::vector<std::uint8_t> ReadFileBytes(const char* path) {
        if (!path || !path[0]) return {};
        std::ifstream is(path, std::ios::binary | std::ios::ate);
        if (!is.is_open()) return {};
        const auto n = static_cast<std::int64_t>(is.tellg());
        if (n <= 0 || n > 128000000) return {};
        std::vector<std::uint8_t> b(static_cast<std::size_t>(n));
        is.seekg(0);
        if (!is.read(reinterpret_cast<char*>(b.data()), n)) return {};
        return b;
    }

    bool ReadHkxAnimation32(
        const std::uint8_t* data,
        std::size_t size,
        HkxAnimation32& outAnim,
        std::string& outError)
    {
        outAnim = {};
        outError.clear();
        if (!data || size < 64) {
            outError = "empty or too small";
            return false;
        }
        try {
            if (LooksLikeXmlHkTagfile(data, size)) {
                return ReadHkTagfileXmlAnimation32(data, size, outAnim, outError);
            }

            const PackReader32 p(data, size);
            std::uint32_t o = 0;
            for (const auto& [name, at] : p.objects) {
                if (name == "hkaSplineCompressedAnimation" && !o) o = at;
            }
            if (!o) {
                for (const auto& [name, at] : p.objects) {
                    if (name == "hkaInterleavedUncompressedAnimation") {
                        outAnim = DecodeUncompressedLE(p, at);
                        return true;
                    }
                }
                outError = "no supported animation object in packfile";
                return false;
            }

            // VERIFIED LE 32-bit offsets inside hkaSplineCompressedAnimation:
            //   duration @ 0x0C, tracks @ 0x10, annotations @ 0x1C
            //   numFrames @ 0x28, numBlocks @ 0x2C, maxFramesPerBlock @ 0x30, maskAndQuantizationSize @ 0x34
            //   blockOffsets @ 0x44, data @ 0x74
            const std::size_t O = o;
            const float dur   = At<float>(p.b, p.size, O + (p.is64 ? 20u : 0x0Cu));
            const int ntr     = At<std::int32_t>(p.b, p.size, O + (p.is64 ? 24u : 0x10u));
            const int nfr     = At<std::int32_t>(p.b, p.size, O + (p.is64 ? 56u : 0x28u));
            const int nbl     = At<std::int32_t>(p.b, p.size, O + (p.is64 ? 60u : 0x2Cu));
            const int maxf    = At<std::int32_t>(p.b, p.size, O + (p.is64 ? 64u : 0x30u));
            const int maskq   = At<std::int32_t>(p.b, p.size, O + (p.is64 ? 68u : 0x34u));

            const auto [bo, bn] = p.Array(o + (p.is64 ? 88u : 0x44u));
            const auto [da, dn] = p.Array(o + (p.is64 ? 152u : 0x74u));
            if (bn < nbl || std::size_t{ da } + static_cast<std::size_t>(dn) > p.size) {
                throw std::runtime_error("spline data out of bounds");
            }
            const Bytes d(p.b + da, p.b + da + dn);
            std::vector<std::uint32_t> blockOffsets(static_cast<std::size_t>(nbl));
            for (int bi = 0; bi < nbl; ++bi) {
                blockOffsets[static_cast<std::size_t>(bi)] =
                    At<std::uint32_t>(p.b, p.size, std::size_t{ bo } + 4 * static_cast<std::size_t>(bi));
            }

            DecodeSplineBlocks(d, blockOffsets, ntr, nfr, nbl, maxf, maskq, dur, outAnim);
            DecodeAnnotationsLE(p, o, outAnim);
            return true;
        } catch (const std::exception& e) {
            outError = e.what();
            return false;
        }
    }

}

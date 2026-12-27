#include "HkxPackfile32.h"

#include <algorithm>
#include <cstring>

namespace SkyDodgeLE::Inject {

    namespace {
        constexpr std::uint32_t kMagic0 = 0x57E0E057u;
        constexpr std::uint32_t kMagic1 = 0x10C0C010u;
        constexpr std::uint32_t kHeaderSize = 0x40u;
        constexpr std::uint32_t kSectionHeaderSize = 0x30u;
        constexpr std::uint32_t kNone = 0xFFFFFFFFu;
        constexpr std::uint32_t kLayoutLE32 = 0x01000104u;
        constexpr std::uint32_t kLayoutSE64 = 0x01000108u;

        template <class T>
        T Get(const std::uint8_t* base, std::size_t off) {
            T v{};
            std::memcpy(&v, base + off, sizeof(T));
            return v;
        }

        template <class T>
        void Put(std::vector<std::uint8_t>& out, T v) {
            const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
            out.insert(out.end(), p, p + sizeof(T));
        }

        template <class T>
        void PutAt(std::vector<std::uint8_t>& out, std::size_t off, T v) {
            std::memcpy(out.data() + off, &v, sizeof(T));
        }

        void PadTo16(std::vector<std::uint8_t>& out, std::size_t base, std::uint8_t fill) {
            while ((out.size() - base) % 16 != 0) out.push_back(fill);
        }
    }

    bool Packfile32::Parse(const std::uint8_t* b, std::size_t size, std::string& outError) {
        *this = Packfile32{};
        if (!b || size < kHeaderSize + 3 * kSectionHeaderSize) {
            outError = "file too small";
            return false;
        }
        if (Get<std::uint32_t>(b, 0) != kMagic0 || Get<std::uint32_t>(b, 4) != kMagic1) {
            outError = "not a Havok binary packfile";
            return false;
        }
        const auto fileVer = Get<std::int32_t>(b, 0x0C);
        const auto layout = Get<std::uint32_t>(b, 0x10);
        const auto numSec = Get<std::int32_t>(b, 0x14);
        if (fileVer != 8 || numSec != 3 || (layout != kLayoutLE32 && layout != kLayoutSE64)) {
            outError = "unsupported packfile version/layout (expected hk_2010, 3 sections, LE32 or SE64)";
            return false;
        }
        m_ptrSize = (layout == kLayoutLE32) ? 4u : 8u;

        if (Get<std::int32_t>(b, 0x18) != 2 || Get<std::int32_t>(b, 0x20) != 0) {
            outError = "unexpected contents section indices";
            return false;
        }
        m_header.assign(b, b + kHeaderSize);

        struct Sec {
            std::uint32_t start, local, global, virt, exports, imports, end;
        } sec[3]{};

        for (int i = 0; i < 3; ++i) {
            const std::size_t o = kHeaderSize + i * kSectionHeaderSize;
            m_sectionTags[i].assign(b + o, b + o + 20);
            sec[i] = {
                Get<std::uint32_t>(b, o + 20), Get<std::uint32_t>(b, o + 24),
                Get<std::uint32_t>(b, o + 28), Get<std::uint32_t>(b, o + 32),
                Get<std::uint32_t>(b, o + 36), Get<std::uint32_t>(b, o + 40),
                Get<std::uint32_t>(b, o + 44)
            };
            if (sec[i].start > size ||
                static_cast<std::uint64_t>(sec[i].start) + sec[i].end > size ||
                sec[i].local > sec[i].global || sec[i].global > sec[i].virt ||
                sec[i].virt > sec[i].exports || sec[i].exports > sec[i].end) {
                outError = "section table out of range";
                return false;
            }
        }
        if (std::memcmp(m_sectionTags[0].data(), "__classnames__", 14) != 0 ||
            std::memcmp(m_sectionTags[2].data(), "__data__", 8) != 0) {
            outError = "unexpected section names";
            return false;
        }

        std::unordered_map<std::uint32_t, std::uint32_t> classByNameOffset;
        {
            const std::uint8_t* body = b + sec[0].start;
            const std::size_t bodyLen = sec[0].local;
            std::size_t p = 0;
            while (p + 6 <= bodyLen && body[p + 4] == 0x09) {
                const auto sig = Get<std::uint32_t>(body, p);
                const auto* s = reinterpret_cast<const char*>(body + p + 5);
                const std::size_t maxLen = bodyLen - (p + 5);
                const std::size_t len = strnlen(s, maxLen);
                if (len == maxLen) {
                    outError = "class name not terminated";
                    return false;
                }
                classByNameOffset[static_cast<std::uint32_t>(p + 5)] = static_cast<std::uint32_t>(m_classes.size());
                m_classes.push_back({ sig, std::string(s, len) });
                p += 5 + len + 1;
            }
        }
        if (sec[1].local != sec[1].end) {
            outError = "__types__ section with fixups (not supported)";
            return false;
        }
        m_typesBody.assign(b + sec[1].start, b + sec[1].start + sec[1].local);

        const std::uint8_t* ds = b + sec[2].start;
        m_data.assign(ds, ds + sec[2].local);
        const auto dataSize = static_cast<std::uint32_t>(m_data.size());
        m_origEnd = dataSize;

        for (std::uint32_t p = sec[2].local; p + 8 <= sec[2].global; p += 8) {
            const auto src = Get<std::uint32_t>(ds, p);
            const auto dst = Get<std::uint32_t>(ds, p + 4);
            if (src == kNone) continue;
            if (static_cast<std::uint64_t>(src) + m_ptrSize > dataSize || dst >= dataSize ||
                m_localBySrc.find(src) != m_localBySrc.end()) {
                outError = "local fixup out of range or duplicated";
                return false;
            }
            m_localBySrc[src] = m_locals.size();
            m_locals.push_back({ src, dst });
        }
        for (std::uint32_t p = sec[2].global; p + 12 <= sec[2].virt; p += 12) {
            const auto src = Get<std::uint32_t>(ds, p);
            const auto secIdx = Get<std::uint32_t>(ds, p + 4);
            const auto dst = Get<std::uint32_t>(ds, p + 8);
            if (src == kNone) continue;
            if (secIdx != 2 || static_cast<std::uint64_t>(src) + m_ptrSize > dataSize || dst >= dataSize ||
                m_globalBySrc.find(src) != m_globalBySrc.end() ||
                m_localBySrc.find(src) != m_localBySrc.end()) {
                outError = "global fixup out of range, duplicated or into another section";
                return false;
            }
            m_globalBySrc[src] = m_globals.size();
            m_globals.push_back({ src, secIdx, dst });
        }
        for (std::uint32_t p = sec[2].virt; p + 12 <= sec[2].exports; p += 12) {
            const auto obj = Get<std::uint32_t>(ds, p);
            const auto secIdx = Get<std::uint32_t>(ds, p + 4);
            const auto name = Get<std::uint32_t>(ds, p + 8);
            if (obj == kNone) continue;
            const auto it = classByNameOffset.find(name);
            if (secIdx != 0 || obj >= dataSize || it == classByNameOffset.end() ||
                m_objectByOffset.find(obj) != m_objectByOffset.end()) {
                outError = "virtual fixup out of range or duplicated";
                return false;
            }
            m_objectByOffset[obj] = m_objects.size();
            m_objects.push_back({ obj, it->second });
        }
        if (sec[2].exports != sec[2].end) {
            outError = "exports / imports present (not supported)";
            return false;
        }

        m_contentsOffset = Get<std::uint32_t>(b, 0x1C);
        const auto contentsName = classByNameOffset.find(Get<std::uint32_t>(b, 0x24));
        if (contentsName == classByNameOffset.end() ||
            m_objectByOffset.find(m_contentsOffset) == m_objectByOffset.end()) {
            outError = "contents object not found";
            return false;
        }
        m_contentsClass = contentsName->second;
        return true;
    }

    Packfile32 Packfile32::Relayout() const {
        struct Chunk {
            std::uint32_t start = 0, end = 0;
            bool object = false;
            int owner = -1;
            std::vector<int> children;
            std::uint32_t newStart = 0;
            bool emitted = false;
        };
        std::vector<Chunk> chunks;

        std::vector<std::uint32_t> starts;
        for (const auto& o : m_objects) {
            if (o.offset < m_origEnd) starts.push_back(o.offset);
        }
        std::sort(starts.begin(), starts.end());
        if (starts.empty() || starts.front() != 0) starts.insert(starts.begin(), 0);
        for (std::size_t i = 0; i < starts.size(); ++i) {
            chunks.push_back({ starts[i], i + 1 < starts.size() ? starts[i + 1] : m_origEnd, true });
        }
        for (const auto& blk : m_blocks) {
            const bool isObj = (m_objectByOffset.find(blk.first) != m_objectByOffset.end());
            chunks.push_back({ blk.first, blk.first + blk.second, isObj });
        }

        std::vector<int> order(chunks.size());
        for (std::size_t i = 0; i < chunks.size(); ++i) order[i] = static_cast<int>(i);
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            return chunks[a].start < chunks[b].start;
        });

        auto chunkOf = [&](std::uint32_t off) -> int {
            int lo = 0, hi = static_cast<int>(order.size()) - 1, found = -1;
            while (lo <= hi) {
                const int mid = (lo + hi) / 2;
                if (chunks[order[mid]].start <= off) {
                    found = order[mid];
                    lo = mid + 1;
                } else {
                    hi = mid - 1;
                }
            }
            return (found >= 0 && off < chunks[found].end) ? found : -1;
        };

        std::unordered_map<std::uint32_t, int> blockByStart;
        for (std::size_t i = 0; i < chunks.size(); ++i) {
            if (!chunks[i].object && chunks[i].start >= m_origEnd) {
                blockByStart[chunks[i].start] = static_cast<int>(i);
            }
        }
        std::vector<std::pair<std::uint32_t, int>> edges;
        for (const auto& f : m_locals) {
            if (f.src == kNone) continue;
            const auto it = blockByStart.find(f.dst);
            if (it == blockByStart.end() || chunks[it->second].owner >= 0) continue;
            const int owner = chunkOf(f.src);
            if (owner < 0 || owner == it->second) continue;
            chunks[it->second].owner = owner;
            edges.emplace_back(f.src, it->second);
        }
        std::sort(edges.begin(), edges.end());
        for (const auto& e : edges) {
            chunks[chunks[e.second].owner].children.push_back(e.second);
        }

        Packfile32 out(*this);
        out.m_data.clear();
        out.m_blocks.clear();
        std::vector<int> stack;
        auto emit = [&](int root) {
            stack.push_back(root);
            while (!stack.empty()) {
                const int c = stack.back();
                stack.pop_back();
                if (chunks[c].emitted) continue;
                chunks[c].emitted = true;
                while (out.m_data.size() % 16 != 0) out.m_data.push_back(0);
                chunks[c].newStart = static_cast<std::uint32_t>(out.m_data.size());
                out.m_data.insert(out.m_data.end(), m_data.begin() + chunks[c].start, m_data.begin() + chunks[c].end);
                for (auto it = chunks[c].children.rbegin(); it != chunks[c].children.rend(); ++it) {
                    stack.push_back(*it);
                }
            }
        };

        for (const int c : order) {
            if (chunks[c].object && chunks[c].start < m_origEnd) emit(c);
        }
        for (std::size_t i = 0; i < chunks.size(); ++i) {
            if (chunks[i].object && chunks[i].start >= m_origEnd) emit(static_cast<int>(i));
        }
        while (out.m_data.size() % 16 != 0) out.m_data.push_back(0);

        auto mapOff = [&](std::uint32_t off) -> std::optional<std::uint32_t> {
            const int c = chunkOf(off);
            if (c < 0 || !chunks[c].emitted) return std::nullopt;
            return chunks[c].newStart + (off - chunks[c].start);
        };

        out.m_locals.clear();
        out.m_globals.clear();
        out.m_localBySrc.clear();
        out.m_globalBySrc.clear();
        for (const auto& f : m_locals) {
            if (f.src == kNone) continue;
            const auto s = mapOff(f.src), d = mapOff(f.dst);
            if (!s || !d) continue;
            out.m_localBySrc[*s] = out.m_locals.size();
            out.m_locals.push_back({ *s, *d });
        }
        for (const auto& f : m_globals) {
            if (f.src == kNone) continue;
            const auto s = mapOff(f.src), d = mapOff(f.dst);
            if (!s || !d) continue;
            out.m_globalBySrc[*s] = out.m_globals.size();
            out.m_globals.push_back({ *s, f.dstSection, *d });
        }
        out.m_objectByOffset.clear();
        for (auto& o : out.m_objects) {
            const auto mapped = mapOff(o.offset);
            if (mapped) o.offset = *mapped;
        }
        for (std::size_t i = 0; i < out.m_objects.size(); ++i) {
            out.m_objectByOffset[out.m_objects[i].offset] = i;
        }
        const auto mc = mapOff(m_contentsOffset);
        if (mc) out.m_contentsOffset = *mc;
        out.m_origEnd = static_cast<std::uint32_t>(out.m_data.size());
        return out;
    }

    std::vector<std::uint8_t> Packfile32::Write() const {
        if (!m_blocks.empty()) return Relayout().Write();
        std::vector<std::uint8_t> out(m_header);
        out.resize(kHeaderSize + 3 * kSectionHeaderSize, 0);

        const auto csStart = static_cast<std::uint32_t>(out.size());
        std::vector<std::uint32_t> nameOffset(m_classes.size());
        for (std::size_t i = 0; i < m_classes.size(); ++i) {
            Put(out, m_classes[i].signature);
            out.push_back(0x09);
            nameOffset[i] = static_cast<std::uint32_t>(out.size() - csStart);
            out.insert(out.end(), m_classes[i].name.begin(), m_classes[i].name.end());
            out.push_back(0);
        }
        PadTo16(out, csStart, 0xFF);
        const auto csSize = static_cast<std::uint32_t>(out.size() - csStart);

        const auto tsStart = static_cast<std::uint32_t>(out.size());
        out.insert(out.end(), m_typesBody.begin(), m_typesBody.end());
        const auto tsSize = static_cast<std::uint32_t>(out.size() - tsStart);

        const auto dsStart = static_cast<std::uint32_t>(out.size());
        out.insert(out.end(), m_data.begin(), m_data.end());
        PadTo16(out, dsStart, 0x00);
        const auto localOff = static_cast<std::uint32_t>(out.size() - dsStart);
        for (const auto& f : m_locals) {
            if (f.src == kNone) continue;
            Put(out, f.src);
            Put(out, f.dst);
        }
        PadTo16(out, dsStart, 0xFF);
        const auto globalOff = static_cast<std::uint32_t>(out.size() - dsStart);
        for (const auto& f : m_globals) {
            if (f.src == kNone) continue;
            Put(out, f.src);
            Put(out, f.dstSection);
            Put(out, f.dst);
        }
        PadTo16(out, dsStart, 0xFF);
        const auto virtOff = static_cast<std::uint32_t>(out.size() - dsStart);
        for (const auto& o : m_objects) {
            Put(out, o.offset);
            Put(out, std::uint32_t{ 0 });
            Put(out, nameOffset[o.classIndex]);
        }
        PadTo16(out, dsStart, 0xFF);
        const auto endOff = static_cast<std::uint32_t>(out.size() - dsStart);

        auto writeSection = [&](int i, std::uint32_t start, std::uint32_t local,
                                std::uint32_t global, std::uint32_t virt, std::uint32_t end) {
            const std::size_t o = kHeaderSize + i * kSectionHeaderSize;
            std::memcpy(out.data() + o, m_sectionTags[i].data(), 20);
            const std::uint32_t v[7]{ start, local, global, virt, end, end, end };
            std::memcpy(out.data() + o + 20, v, sizeof(v));
        };
        writeSection(0, csStart, csSize, csSize, csSize, csSize);
        writeSection(1, tsStart, tsSize, tsSize, tsSize, tsSize);
        writeSection(2, dsStart, localOff, globalOff, virtOff, endOff);
        PutAt(out, 0x1C, m_contentsOffset);
        PutAt(out, 0x24, nameOffset[m_contentsClass]);
        return out;
    }

    std::optional<std::uint32_t> Packfile32::ClassIndex(std::string_view name) const {
        for (std::size_t i = 0; i < m_classes.size(); ++i) {
            if (m_classes[i].name == name) return static_cast<std::uint32_t>(i);
        }
        return std::nullopt;
    }

    std::uint32_t Packfile32::ClassSignature(std::string_view className) const {
        const auto i = ClassIndex(className);
        return i ? m_classes[*i].signature : 0;
    }

    const HkxObject* Packfile32::ObjectAt(std::uint32_t offset) const {
        const auto it = m_objectByOffset.find(offset);
        return (it == m_objectByOffset.end()) ? nullptr : &m_objects[it->second];
    }

    std::optional<std::uint32_t> Packfile32::PointerAt(std::uint32_t src) const {
        if (const auto it = m_localBySrc.find(src); it != m_localBySrc.end()) return m_locals[it->second].dst;
        if (const auto it = m_globalBySrc.find(src); it != m_globalBySrc.end()) return m_globals[it->second].dst;
        return std::nullopt;
    }

    std::string_view Packfile32::StringAt(std::uint32_t src) const {
        const auto p = PointerAt(src);
        if (!p || *p >= m_data.size()) return {};
        const auto* s = reinterpret_cast<const char*>(m_data.data() + *p);
        return std::string_view(s, strnlen(s, m_data.size() - *p));
    }

    Packfile32::ArrayView Packfile32::ArrayAt(std::uint32_t offset) const {
        ArrayView v{};
        // LE 32-bit: ptr @ +0, size @ +4, cap @ +8
        // SE 64-bit: ptr @ +0, size @ +8, cap @ +12
        const std::uint32_t sizeOff = (m_ptrSize == 4) ? 4u : 8u;
        const std::uint32_t capOff  = (m_ptrSize == 4) ? 8u : 12u;
        v.size = Read<std::int32_t>(offset + sizeOff);
        v.capacityAndFlags = Read<std::int32_t>(offset + capOff);
        if (const auto p = PointerAt(offset)) {
            v.dataOffset = *p;
            v.hasData = true;
        }
        return v;
    }

    std::uint32_t Packfile32::AppendBlock(const std::uint8_t* data, std::size_t size) {
        while (m_data.size() % 16 != 0) m_data.push_back(0);
        const auto at = static_cast<std::uint32_t>(m_data.size());
        m_data.insert(m_data.end(), data, data + size);
        m_blocks.emplace_back(at, static_cast<std::uint32_t>(size));
        while (m_data.size() % 16 != 0) m_data.push_back(0);
        return at;
    }

    std::uint32_t Packfile32::AppendZeros(std::uint32_t size) {
        std::vector<std::uint8_t> z(size, 0);
        return AppendBlock(z.data(), z.size());
    }

    std::uint32_t Packfile32::AppendString(std::string_view text) {
        std::vector<std::uint8_t> s(text.begin(), text.end());
        s.push_back(0);
        return AppendBlock(s.data(), s.size());
    }

    void Packfile32::SetPointer(std::uint32_t src, std::optional<std::uint32_t> dst, bool isGlobal) {
        bool had = false;
        if (const auto it = m_localBySrc.find(src); it != m_localBySrc.end()) {
            m_locals[it->second].src = kNone;
            m_localBySrc.erase(it);
            had = true;
        }
        if (const auto it = m_globalBySrc.find(src); it != m_globalBySrc.end()) {
            m_globals[it->second].src = kNone;
            m_globalBySrc.erase(it);
            had = true;
        }
        if (had || dst) {
            if (m_ptrSize == 4) WriteValue<std::uint32_t>(src, 0);
            else WriteValue<std::uint64_t>(src, 0);
        }
        if (!dst) return;
        if (isGlobal) {
            m_globalBySrc[src] = m_globals.size();
            m_globals.push_back({ src, 2, *dst });
        } else {
            m_localBySrc[src] = m_locals.size();
            m_locals.push_back({ src, *dst });
        }
    }

    std::uint32_t Packfile32::InternClass(std::string_view name, std::uint32_t signature) {
        if (const auto i = ClassIndex(name)) return *i;
        m_classes.push_back({ signature, std::string(name) });
        return static_cast<std::uint32_t>(m_classes.size() - 1);
    }

    void Packfile32::AddObject(std::uint32_t offset, std::string_view className, std::uint32_t signature) {
        const auto idx = InternClass(className, signature);
        m_objectByOffset[offset] = m_objects.size();
        m_objects.push_back({ offset, idx });
    }

}

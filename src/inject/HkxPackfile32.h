#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

// Ported from VanillaPlusControls (Saruzoru, GPL-3.0-or-later)
// Adapted for Skyrim LE 1.9.32.0 (Win32 x86, Havok hk_2010.2.0-r1, 4-byte pointers).
namespace SkyDodgeLE::Inject {

    struct HkxClassName {
        std::uint32_t signature = 0;
        std::string name;
    };

    struct HkxLocalFixup {
        std::uint32_t src = 0;
        std::uint32_t dst = 0;
    };

    struct HkxGlobalFixup {
        std::uint32_t src = 0;
        std::uint32_t dstSection = 2;
        std::uint32_t dst = 0;
    };

    struct HkxObject {
        std::uint32_t offset = 0;
        std::uint32_t classIndex = 0;
    };

    class Packfile32 {
    public:
        bool Parse(const std::uint8_t* data, std::size_t size, std::string& outError);
        bool Parse(const std::vector<std::uint8_t>& bytes, std::string& outError) {
            return Parse(bytes.data(), bytes.size(), outError);
        }
        std::vector<std::uint8_t> Write() const;

        std::uint32_t PtrSize() const noexcept { return m_ptrSize; }
        std::uint32_t RootOffset() const noexcept { return m_contentsOffset; }
        const std::vector<HkxClassName>& Classes() const noexcept { return m_classes; }
        const std::vector<HkxObject>& Objects() const noexcept { return m_objects; }
        const std::vector<HkxLocalFixup>& LocalFixups() const noexcept { return m_locals; }
        const std::vector<HkxGlobalFixup>& GlobalFixups() const noexcept { return m_globals; }

        std::string_view ClassOf(const HkxObject& obj) const { return m_classes[obj.classIndex].name; }
        std::optional<std::uint32_t> ClassIndex(std::string_view name) const;
        std::uint32_t ClassSignature(std::string_view className) const;
        const HkxObject* ObjectAt(std::uint32_t offset) const;

        const std::uint8_t* RawData() const noexcept { return m_data.data(); }
        void WriteRaw(std::uint32_t offset, const void* src, std::size_t size) {
            if (offset + size <= m_data.size() && src && size > 0) {
                std::memcpy(m_data.data() + offset, src, size);
            }
        }

        bool ObjectsAligned() const noexcept {
            for (const auto& o : m_objects) {
                if (o.offset % 16 != 0) return false;
            }
            return true;
        }

        std::optional<std::uint32_t> PointerAt(std::uint32_t src) const;
        bool IsGlobalPointer(std::uint32_t src) const {
            return m_globalBySrc.find(src) != m_globalBySrc.end();
        }
        std::string_view StringAt(std::uint32_t src) const;

        template <class T>
        T Read(std::uint32_t offset) const {
            T v{};
            if (static_cast<std::size_t>(offset) + sizeof(T) <= m_data.size()) {
                std::memcpy(&v, m_data.data() + offset, sizeof(T));
            }
            return v;
        }

        template <class T>
        void WriteValue(std::uint32_t offset, T value) {
            if (static_cast<std::size_t>(offset) + sizeof(T) <= m_data.size()) {
                std::memcpy(m_data.data() + offset, &value, sizeof(T));
            }
        }

        struct ArrayView {
            std::uint32_t dataOffset = 0;
            std::int32_t size = 0;
            std::int32_t capacityAndFlags = 0;
            bool hasData = false;
        };

        // LE 32-bit hkArray: m_data (4 bytes @ +0), m_size (4 bytes @ +4), m_capacityAndFlags (4 bytes @ +8).
        ArrayView ArrayAt(std::uint32_t offset) const;

        std::uint32_t AppendBlock(const std::uint8_t* data, std::size_t size);
        std::uint32_t AppendZeros(std::uint32_t size);
        std::uint32_t AppendString(std::string_view text);

        void SetPointer(std::uint32_t src, std::optional<std::uint32_t> dst, bool isGlobal);
        void AddObject(std::uint32_t offset, std::string_view className, std::uint32_t signature);

        std::vector<std::uint8_t>& Data() noexcept { return m_data; }
        const std::vector<std::uint8_t>& Data() const noexcept { return m_data; }

    private:
        std::uint32_t InternClass(std::string_view name, std::uint32_t signature);
        Packfile32 Relayout() const;

        std::uint32_t m_ptrSize = 4;
        std::uint32_t m_origEnd = 0;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> m_blocks;
        std::vector<std::uint8_t> m_header;
        std::vector<std::uint8_t> m_sectionTags[3];
        std::vector<HkxClassName> m_classes;
        std::vector<std::uint8_t> m_typesBody;
        std::vector<std::uint8_t> m_data;
        std::vector<HkxLocalFixup> m_locals;
        std::vector<HkxGlobalFixup> m_globals;
        std::vector<HkxObject> m_objects;
        std::unordered_map<std::uint32_t, std::size_t> m_localBySrc;
        std::unordered_map<std::uint32_t, std::size_t> m_globalBySrc;
        std::unordered_map<std::uint32_t, std::size_t> m_objectByOffset;
        std::uint32_t m_contentsOffset = 0;
        std::uint32_t m_contentsClass = 0;
    };

}

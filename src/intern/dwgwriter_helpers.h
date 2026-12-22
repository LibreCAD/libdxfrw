/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef DWGWRITER_HELPERS_H
#define DWGWRITER_HELPERS_H

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "../drw_header.h"
#include "dwg_header_time.h"

namespace drw_detail {

// R2004 and R2007 use the same section map and stream ordering.
static constexpr std::array<const char*, 17> kPagedDwgSectionMapOrder = {
    "AcDb:Security",
    "AcDb:FileDepList",
    "AcDb:AcDsPrototype_1b",
    "AcDb:VBAProject",
    "AcDb:AppInfoHistory",
    "AcDb:AppInfo",
    "AcDb:Preview",
    "AcDb:SummaryInfo",
    "AcDb:RevHistory",
    "AcDb:AcDbObjects",
    "AcDb:ObjFreeSpace",
    "AcDb:Template",
    "AcDb:Handles",
    "AcDb:Classes",
    "AcDb:AuxHeader",
    "AcDb:Header",
    "AcDb:Signature",
};

static constexpr std::array<const char*, 17> kPagedDwgStreamOrder = {
    "AcDb:SummaryInfo",
    "AcDb:Preview",
    "AcDb:VBAProject",
    "AcDb:AppInfo",
    "AcDb:AppInfoHistory",
    "AcDb:FileDepList",
    "AcDb:AcDsPrototype_1b",
    "AcDb:RevHistory",
    "AcDb:Security",
    "AcDb:AcDbObjects",
    "AcDb:ObjFreeSpace",
    "AcDb:Template",
    "AcDb:Handles",
    "AcDb:Classes",
    "AcDb:AuxHeader",
    "AcDb:Header",
    "AcDb:Signature",
};

static inline bool controlEntryCountUsesBitShort(std::int32_t objectType) noexcept {
    switch (objectType) {
    case DRW::DwgLTypeControlObjectType:
    case DRW::DwgUcsControlObjectType:
    case DRW::DwgVPortControlObjectType:
    case DRW::DwgDimStyleControlObjectType:
        return true;
    default:
        return false;
    }
}

template <std::size_t N>
static inline
std::size_t sectionOrderRank(
    const std::string& name, const std::array<const char*, N>& order) {
    const auto it = std::find_if(order.cbegin(), order.cend(),
                                 [&name](const char* item) { return name == item; });
    return it == order.cend()
        ? order.size()
        : static_cast<std::size_t>(it - order.cbegin());
}

static inline double headerDoubleVar(const DRW_Header *header,
                                     const std::string& key) {
    if (header == nullptr)
        return 0.0;
    auto it = header->vars.find(key);
    if (it == header->vars.end() || it->second == nullptr
        || it->second->type() != DRW_Variant::DOUBLE) {
        return 0.0;
    }
    return it->second->d_val();
}

// Fixed-width little-endian fields used by the DWG page and section maps.
template <typename UInt>
static inline void writeLittleEndian(std::uint8_t* bytes, UInt value) {
    for (std::size_t i = 0; i < sizeof(UInt); ++i)
        bytes[i] = static_cast<std::uint8_t>(value >> (8u * i));
}

template <typename UInt>
static inline void appendLittleEndian(std::vector<std::uint8_t>& bytes, UInt value) {
    for (std::size_t i = 0; i < sizeof(UInt); ++i)
        bytes.push_back(static_cast<std::uint8_t>(value >> (8u * i)));
}

static inline void putRS(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    appendLittleEndian(bytes, value);
}

static inline void putRL(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    appendLittleEndian(bytes, value);
}

static inline void putRLL(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    appendLittleEndian(bytes, value);
}

static inline void putRLL(std::uint8_t* bytes, std::uint64_t value) {
    writeLittleEndian(bytes, value);
}

static inline void patchRL(std::vector<std::uint8_t>& bytes, std::size_t offset,
                           std::uint32_t value) {
    writeLittleEndian(bytes.data() + offset, value);
}

static inline void patchRLL(std::vector<std::uint8_t>& bytes, std::size_t offset,
                            std::uint64_t value) {
    writeLittleEndian(bytes.data() + offset, value);
}

template <typename PutLong>
static inline
bool putAuxDate(std::vector<std::uint8_t>& bytes, double stored,
                PutLong putLong) {
    std::int32_t day = 0;
    std::int32_t milliseconds = 0;
    if (!dwgHeaderTime::split(stored, day, milliseconds))
        return false;
    putLong(bytes, static_cast<std::uint32_t>(day));
    putLong(bytes, static_cast<std::uint32_t>(milliseconds));
    return true;
}

static inline void appendUtf16Name(std::vector<std::uint8_t>& bytes,
                                   const std::string& name) {
    for (const unsigned char character : name) {
        bytes.push_back(character);
        bytes.push_back(0);
    }
    bytes.push_back(0);
    bytes.push_back(0);
}

std::string toUpperCase(const std::string& value);

} // namespace drw_detail

#endif // DWGWRITER_HELPERS_H

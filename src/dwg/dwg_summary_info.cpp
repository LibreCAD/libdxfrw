// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_summary_info.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgsafety.h"
#include <limits>
#include <string_view>

namespace {
bool supported(DRW::Version version) {
    return version == DRW::AC1018 || version == DRW::AC1021
        || version == DRW::AC1024 || version == DRW::AC1027
        || version == DRW::AC1032;
}

class SummaryCursor {
public:
    explicit SummaryCursor(const std::vector<std::uint8_t>& bytes) : data(bytes) {}
    bool word(std::uint16_t& value) {
        if (remaining() < 2) return false;
        value = data[pos] | (std::uint16_t(data[pos + 1]) << 8);
        pos += 2;
        return true;
    }
    bool dword(std::uint32_t& value) {
        std::uint16_t low, high;
        if (!word(low) || !word(high)) return false;
        value = low | (std::uint32_t(high) << 16);
        return true;
    }
    bool time(DRW_DwgSummaryTime& value) {
        return dword(value.days) && dword(value.milliseconds);
    }
    bool text(bool wide, DRW_Converter& codec, std::string& value) {
        std::uint16_t count;
        if (!word(count)) return false;
        if (count == 0) { value.clear(); return true; }
        const std::size_t width = wide ? 2 : 1;
        if (count > remaining() / width) return false;
        const std::size_t size = std::size_t(count) * width;
        if (data[pos + size - 1] != 0 || (wide && data[pos + size - 2] != 0))
            return false;
        const auto* start = reinterpret_cast<const char*>(data.data() + pos);
        const std::string_view bytes(start, size - width);
        pos += size;
        value = codec.toUtf8(bytes);
        return codec.decodeObservation().issues == 0
            && value.find('\0') == std::string::npos
            && DRW_TextCodec::isUtf8ScalarText(value);
    }
    void rest(std::vector<std::uint8_t>& output) const {
        output.assign(data.begin() + pos, data.end());
    }
private:
    std::size_t remaining() const { return data.size() - pos; }
    const std::vector<std::uint8_t>& data;
    std::size_t pos = 0;
};

void word(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
}
void dword(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    word(bytes, static_cast<std::uint16_t>(value));
    word(bytes, static_cast<std::uint16_t>(value >> 16));
}
void time(std::vector<std::uint8_t>& bytes, const DRW_DwgSummaryTime& value) {
    dword(bytes, value.days);
    dword(bytes, value.milliseconds);
}

// The existing UTF-16 converter decodes DWG text but does not encode it.
bool utf16(const std::string& text, std::string& bytes) {
    if (!DRW_TextCodec::isUtf8ScalarText(text) || text.find('\0') != std::string::npos)
        return false;
    auto append = [&](std::uint16_t unit) {
        bytes.push_back(static_cast<char>(unit));
        bytes.push_back(static_cast<char>(unit >> 8));
    };
    for (std::size_t i = 0; i < text.size();) {
        auto first = static_cast<unsigned char>(text[i++]);
        std::uint32_t scalar = first;
        unsigned count = 0;
        if (first >= 0xf0) { scalar = first & 7u; count = 3; }
        else if (first >= 0xe0) { scalar = first & 15u; count = 2; }
        else if (first >= 0xc0) { scalar = first & 31u; count = 1; }
        for (unsigned n = 0; n < count; ++n)
            scalar = (scalar << 6) | (static_cast<unsigned char>(text[i++]) & 63u);
        if (scalar < 0x10000) append(static_cast<std::uint16_t>(scalar));
        else {
            scalar -= 0x10000;
            append(static_cast<std::uint16_t>(0xd800u | (scalar >> 10)));
            append(static_cast<std::uint16_t>(0xdc00u | (scalar & 0x3ffu)));
        }
        if (bytes.size() > 2u * (std::numeric_limits<std::uint16_t>::max() - 1u))
            return false;
    }
    return true;
}

bool text(std::vector<std::uint8_t>& out, const std::string& value,
          bool wide, DRW_Converter& codec) {
    if (value.size() > 4u * (std::numeric_limits<std::uint16_t>::max() - 1u)
        || !DRW_TextCodec::isUtf8ScalarText(value)
        || value.find('\0') != std::string::npos) return false;
    std::string bytes;
    if (wide) {
        if (!utf16(value, bytes)) return false;
    } else {
        bytes = codec.fromUtf8(value);
        if (codec.toUtf8(bytes) != value || codec.decodeObservation().issues != 0)
            return false;
    }
    const std::size_t width = wide ? 2 : 1;
    const std::size_t units = bytes.size() / width;
    if (units >= std::numeric_limits<std::uint16_t>::max()
        || out.size() > dwgSafety::MaxBufferSize - bytes.size() - width - 2)
        return false;
    word(out, static_cast<std::uint16_t>(units + 1));
    out.insert(out.end(), bytes.begin(), bytes.end());
    out.insert(out.end(), width, 0);
    return true;
}
std::unique_ptr<DRW_Converter> converter(bool wide, const std::string& page) {
    if (wide) return std::unique_ptr<DRW_Converter>(new DRW_ConvUTF16());
    auto result = DRW_TextCodec::createExactCodePageConverter(page);
    if (!result || result->sourceKind() != DRW_TextSourceKind::LegacyBytes) return nullptr;
    return result;
}
} // namespace

bool DRW_decodeDwgSummaryInfo(const DRW_RawDwgSection& section,
                              const std::string& codePage,
                              DRW_DwgSummaryInfo& output) {
    if (section.m_name != "AcDb:SummaryInfo" || section.m_encrypted != 0
        || !supported(section.m_version) || section.m_data.size() > dwgSafety::MaxBufferSize)
        return false;
    const bool wide = section.m_version >= DRW::AC1021;
    auto codec = converter(wide, codePage);
    if (!codec) return false;
    SummaryCursor cursor(section.m_data);
    DRW_DwgSummaryInfo result;
    result.version = section.m_version;
    result.sourceVersion = section.m_version;
    result.codePage = codePage;
    result.maxPageSize = section.m_maxSize;
    for (auto* field : {&result.title, &result.subject, &result.author, &result.keywords,
                        &result.comments, &result.lastSavedBy, &result.revision,
                        &result.hyperlinkBase})
        if (!cursor.text(wide, *codec, *field)) return false;
    if (!cursor.time(result.editingTime) || !cursor.time(result.created)
        || !cursor.time(result.modified)) return false;
    std::uint16_t count;
    if (!cursor.word(count)) return false;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::pair<std::string, std::string> property;
        if (!cursor.text(wide, *codec, property.first)
            || !cursor.text(wide, *codec, property.second)) return false;
        result.properties.push_back(std::move(property));
    }
    if (!cursor.dword(result.footer[0]) || !cursor.dword(result.footer[1])) return false;
    cursor.rest(result.trailing);
    output = std::move(result);
    return true;
}

bool DRW_encodeDwgSummaryInfo(const DRW_DwgSummaryInfo& info,
                              DRW_RawDwgSection& output) {
    if (!supported(info.version)
        || (info.sourceVersion != DRW::UNKNOWNV && info.sourceVersion != info.version)
        || info.properties.size() > std::numeric_limits<std::uint16_t>::max())
        return false;
    const bool wide = info.version >= DRW::AC1021;
    auto codec = converter(wide, info.codePage);
    if (!codec) return false;
    DRW_RawDwgSection result;
    result.m_name = "AcDb:SummaryInfo";
    result.m_version = info.version;
    result.m_encoding = 1;
    result.m_maxSize = info.maxPageSize ? info.maxPageSize : 256;
    auto& bytes = result.m_data;
    for (const auto* field : {&info.title, &info.subject, &info.author, &info.keywords,
                              &info.comments, &info.lastSavedBy, &info.revision,
                              &info.hyperlinkBase})
        if (!text(bytes, *field, wide, *codec)) return false;
    time(bytes, info.editingTime);
    time(bytes, info.created);
    time(bytes, info.modified);
    word(bytes, static_cast<std::uint16_t>(info.properties.size()));
    for (const auto& property : info.properties)
        if (!text(bytes, property.first, wide, *codec)
            || !text(bytes, property.second, wide, *codec)) return false;
    for (auto value : info.footer) dword(bytes, value);
    if (bytes.size() > dwgSafety::MaxBufferSize
        || info.trailing.size() > dwgSafety::MaxBufferSize - bytes.size()) return false;
    bytes.insert(bytes.end(), info.trailing.begin(), info.trailing.end());
    output = std::move(result);
    return true;
}

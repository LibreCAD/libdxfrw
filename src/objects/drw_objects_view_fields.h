#ifndef DRW_OBJECTS_VIEW_FIELDS_H
#define DRW_OBJECTS_VIEW_FIELDS_H

#include "drw_objects_detail.h"

namespace drw_detail {

// VIEW and VPORT use the same DXF codes for these appearance fields.
// Color names retain record-specific string accounting in the caller.
struct DxfViewAppearance {
    unsigned int& renderMode;
    bool& useDefaultLighting;
    std::uint8_t& lightingType;
    double& brightness;
    double& contrast;
    std::uint32_t& color;
    int& rgb;
    DRW_DwgCmcColorMetadata& cmc;

    bool read(int code, const std::unique_ptr<dxfReader>& reader) {
        switch (code) {
        case 63: {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            cmc = {};
            color = static_cast<std::uint32_t>(value);
            return true;
        }
        case 421:
            if (!readDxfIntInRange(reader, 0, 0xFFFFFF, rgb))
                return false;
            cmc = {};
            return true;
        case 281: {
            int value = 0;
            if (!readDxfIntInRange(reader, 0, std::numeric_limits<int>::max(), value))
                return false;
            renderMode = static_cast<unsigned int>(value);
            return true;
        }
        case 282: {
            const int value = reader->getInt32();
            if (value < 0 || value > std::numeric_limits<std::uint8_t>::max())
                return false;
            lightingType = static_cast<std::uint8_t>(value);
            return true;
        }
        case 292: useDefaultLighting = reader->getBool(); return true;
        case 141: brightness = reader->getDouble(); return true;
        case 142: contrast = reader->getDouble(); return true;
        default: return false;
        }
    }
};

// The geometry, UCS settings and reference codes common to VIEW and VPORT.
struct DxfViewProperties {
    double& lens;
    double& frontClip;
    double& backClip;
    int& viewMode;
    int& ucsOrthoType;
    double& ucsElevation;
    std::uint32_t& background;
    std::uint32_t& visualStyle;
    std::uint32_t& sun;
    std::uint32_t& namedUcs;
    std::uint32_t& baseUcs;

    bool read(int code, const std::unique_ptr<dxfReader>& reader) {
        switch (code) {
        case 42: lens = reader->getDouble(); return true;
        case 43: frontClip = reader->getDouble(); return true;
        case 44: backClip = reader->getDouble(); return true;
        case 71: viewMode = reader->getInt32(); return true;
        case 79: ucsOrthoType = reader->getInt32(); return true;
        case 146: ucsElevation = reader->getDouble(); return true;
        case 332: background = static_cast<std::uint32_t>(reader->getHandleString()); return true;
        case 348: visualStyle = static_cast<std::uint32_t>(reader->getHandleString()); return true;
        case 361: sun = static_cast<std::uint32_t>(reader->getHandleString()); return true;
        case 345: namedUcs = static_cast<std::uint32_t>(reader->getHandleString()); return true;
        case 346: baseUcs = static_cast<std::uint32_t>(reader->getHandleString()); return true;
        default: return false;
        }
    }
};

// VIEW and VPORT share the R2007 lighting and ambient CMC wire fields.
struct DwgViewLighting {
    bool useDefault = true;
    std::uint8_t type = 1;
    double brightness = 0.0;
    double contrast = 0.0;
    std::uint32_t color = 250;
    std::int32_t rgb = -1;
    bool hasRgb = false;
    DRW_DwgCmcColorMetadata cmc;

    bool read(DRW::Version version, dwgBuffer* body, dwgBuffer* strings,
              std::uint32_t bodyEnd, std::uint32_t stringEnd) {
        if (version <= DRW::AC1018)
            return true;
        if (!readBitWithinBody(body, version, bodyEnd, useDefault)
            || !readRawCharWithinBody(body, version, bodyEnd, type)
            || !readBitDoubleWithinBody(body, version, bodyEnd, brightness)
            || !std::isfinite(brightness)
            || !readBitDoubleWithinBody(body, version, bodyEnd, contrast)
            || !std::isfinite(contrast)
            || !readCmColorWithinBounds(body, strings, version, bodyEnd, stringEnd,
                                        color, &rgb, &cmc.colorName, &cmc.bookName,
                                        &hasRgb, &cmc.method, &cmc.flags,
                                        &cmc.rawIndex))
            return false;
        cmc.present = true;
        return true;
    }

    void publishColor(std::uint32_t& index, int& trueColor, UTF8STRING& name,
                      DRW_DwgCmcColorMetadata& metadata) {
        index = color;
        trueColor = hasRgb ? rgb : -1;
        name = colorBookEntryName(cmc.bookName, cmc.colorName,
                                  (cmc.flags & 0x02u) != 0u);
        if (cmc.present)
            metadata = std::move(cmc);
    }
};

namespace {

// The common prefix in ODA §§20.4.60 and 20.4.64 ends at the ambient
// color. VIEW stores a width, VPORT stores the scaled aspect ratio. Keep
// that wire value intact until the record-specific conversion.
struct DwgViewFields {
    enum class Kind { View, Vport };
    Kind kind;
    DRW::Version version;
    dwgBuffer bodyCopy, stringCopy;
    dwgBuffer *body, *strings;
    std::uint32_t bodyEnd = 0, stringEnd = 0;
    UTF8STRING name;
    int flags = 0, mode = 0;
    double height = 0, width = 0, twist = 0, lens = 0, front = 0, back = 0;
    DRW_Coord center{}, target{}, direction{};
    std::uint8_t renderMode = 0;
    DwgViewLighting lighting;

    DwgViewFields(Kind type, DRW::Version v, dwgBuffer* buf, const dwgBuffer& text)
        : kind(type), version(v), bodyCopy(*buf), stringCopy(text),
          body(v > DRW::AC1018 ? &bodyCopy : buf),
          strings(v > DRW::AC1018 ? &stringCopy : buf) {}
    DwgViewFields(const DwgViewFields&) = delete;
    DwgViewFields& operator=(const DwgViewFields&) = delete;

    bool bit(bool& value) {
        return readBitWithinBody(body, version, bodyEnd, value);
    }
    bool number(double& value) {
        return readBitDoubleWithinBody(body, version, bodyEnd, value) && std::isfinite(value);
    }
    bool point2(DRW_Coord& value) {
        return read2RawDoubleWithinBody(body, version, bodyEnd, value)
            && std::isfinite(value.x) && std::isfinite(value.y);
    }
    bool point3(DRW_Coord& value) {
        return read3BitDoubleWithinBody(body, version, bodyEnd, value)
            && std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }
    bool integer(int& value) {
        std::int32_t decoded = 0;
        if (!readBitShortWithinBody(body, version, bodyEnd, decoded))
            return false;
        value = decoded;
        return true;
    }

    bool readPrefix(std::uint32_t size) {
        if (!resolveR2007StreamBounds(version, stringCopy, size, bodyEnd, stringEnd)
            || !readVariableTextWithinBounds(body, strings, version, bodyEnd, stringEnd, name))
            return false;
        if (kind == Kind::View) {
            DRW_DBG("view name: "); DRW_DBG(name); DRW_DBG("\n");
        }
        if (!readTableEntryXrefFlagsWithinBody(body, version, bodyEnd, flags)
            || !number(height) || !number(width) || !point2(center)
            || !point3(target) || !point3(direction) || !number(twist)
            || !number(lens) || !number(front) || !number(back))
            return false;
        // Bit 3 on disk is the inverse of DXF 71 bit 4. VPORT reads
        // UCSFOLLOW (DXF bit 3) after the viewport corners.
        bool value = false;
        for (const int mask : {1, 2, 4, 16}) {
            if (!bit(value))
                return false;
            if (mask == 16 ? !value : value)
                mode |= mask;
        }
        return (version <= DRW::AC1014
                || readRawCharWithinBody(body, version, bodyEnd, renderMode))
            && lighting.read(version, body, strings, bodyEnd, stringEnd);
    }

    template<class Record>
    bool readUcs(Record& record) {
        return point3(record.ucsOrigin) && point3(record.ucsXAxis)
            && point3(record.ucsYAxis) && number(record.ucsElevation)
            && integer(record.ucsOrthoType);
    }

    bool readView(DRW_View& view) {
        bool paper = false;
        if (!bit(paper))
            return false;
        flags = paper ? flags | 1 : flags & ~1;
        if (version > DRW::AC1014 && (!bit(view.hasUCS) || (view.hasUCS && !readUcs(view))))
            return false;
        return version <= DRW::AC1018 || bit(view.cameraPlottable);
    }

    bool readVport(DRW_Vport& port) {
        bool follow, fast, iconLow, iconHigh, grid, snap, style;
        if (!point2(port.lowerLeft) || !point2(port.UpperRight) || !bit(follow)
            || !integer(port.circleZoom) || !bit(fast) || !bit(iconLow) || !bit(iconHigh)
            || !bit(grid) || !point2(port.gridSpacing) || !bit(snap) || !bit(style)
            || !integer(port.snapIsopair) || !number(port.snapAngle)
            || !point2(port.snapBase) || !point2(port.snapSpacing))
            return false;
        if (follow)
            mode |= 8;
        port.fastZoom = fast;
        port.ucsIcon = (iconLow ? 1 : 0) | (iconHigh ? 2 : 0);
        port.grid = grid;
        port.snap = snap;
        port.snapStyle = style;
        bool atOrigin = false;
        if (version > DRW::AC1014 && (!bit(atOrigin) || !bit(port.ucsPerVP) || !readUcs(port)))
            return false;
        return version <= DRW::AC1018
            || (integer(port.gridBehavior) && integer(port.gridMajorLines));
    }

    dwgHandle control, xdict, xref, background, visualStyle, sun, baseUcs, namedUcs, liveSection;
    std::vector<std::uint32_t> reactors;
    std::vector<DRW_DwgSubrecordRange> spans;

    bool accepts(const dwgHandle& field, bool offset, std::uint8_t role) const {
        if (field.rawCode == role)
            return true;
        if (kind == Kind::View)
            return field.ref == 0u && field.ref64 == 0u && field.size == 0u
                && (field.rawCode == DRW::DwgNullReference
                    || (field.rawCode >= DRW::DwgSoftOwnership && field.rawCode <= DRW::DwgHardPointer));
        // VPORT alone admits relative soft-pointer control handles (§2.13).
        return (field.ref == 0u && field.rawCode == DRW::DwgNullReference)
            || (offset && role == DRW::DwgSoftPointer
                && (field.rawCode == 0x06u || field.rawCode == 0x08u
                    || field.rawCode == 0x0Au || field.rawCode == 0x0Cu));
    }

    bool readHandles(dwgBuffer* input, std::uint32_t size, std::uint32_t bs,
                     std::uint32_t base, std::int32_t count, bool hasXdict, bool hasUcs) {
        if (!body->isGood() || !strings->isGood()
            || !objectBodyFitsSize(body->getPosition() * 8u + body->getBitPos(), bodyEnd)
            || !objectBodyFitsSize(currentObjectDwgBit(strings), stringEnd))
            return false;
        dwgBuffer copy = *input;
        auto* handles = version > DRW::AC1018 ? &copy : input;
        std::uint64_t end = 0;
        if (!objectHandleStreamEndBit(*handles, version, size, bs, end))
            return false;
        seekObjectHandleStream(version, handles, size);
        const auto read = [&](const char* label, std::uint8_t role, dwgHandle& field,
                              bool offset = false) {
            std::uint64_t start = 0, stop = 0;
            if (!objectCurrentBit(*handles, start)
                || !readBoundedObjectHandle(*handles, base, offset, field, end)
                || !objectCurrentBit(*handles, stop) || stop < start)
                return false;
            if (!accepts(field, offset, role)) {
                DRW_DBG(kind == Kind::View ? "VIEW handle role mismatch for "
                                          : "VPORT handle role mismatch for ");
                DRW_DBG(label); DRW_DBG(": raw code ");
                DRW_DBG(static_cast<unsigned int>(field.rawCode));
                DRW_DBG(" target "); DRW_DBG(field.ref); DRW_DBG("\n");
                return false;
            }
            DRW_DwgSubrecordRange span;
            span.m_name = label;
            span.m_startBit = start;
            span.m_bitSize = stop - start;
            span.m_version = version;
            span.m_rawHandleCode = field.rawCode;
            span.m_parseComplete = true;
            spans.push_back(std::move(span));
            return true;
        };
        if (!handles->isGood() || !read("control", DRW::DwgSoftPointer, control, true)
            || !dwgSafety::validReactorCount(count) || !DRW::reserve(reactors, count))
            return false;
        for (std::int32_t i = 0; i < count; ++i) {
            const std::string label = "reactor[" + std::to_string(i) + "]";
            dwgHandle reactor;
            if (!read(label.c_str(), DRW::DwgSoftPointer, reactor))
                return false;
            reactors.push_back(reactor.ref);
        }
        if ((hasXdict && !read("xdict", DRW::DwgHardOwnership, xdict))
            || !read("xrefBlock", DRW::DwgHardPointer, xref))
            return false;
        if (version > DRW::AC1018
            && (!read("background", DRW::DwgSoftPointer, background)
                || !read("visualStyle", DRW::DwgHardPointer, visualStyle)
                || !read("sun", DRW::DwgHardOwnership, sun)))
            return false;
        // The order of the UCS references differs between the two tables.
        if (version > DRW::AC1014 && hasUcs) {
            const auto baseRef = [&] { return read("baseUcs", DRW::DwgHardPointer, baseUcs); };
            const auto namedRef = [&] { return read("namedUcs", DRW::DwgHardPointer, namedUcs); };
            const bool ok = kind == Kind::View ? baseRef() && namedRef()
                                               : namedRef() && baseRef();
            if (!ok)
                return false;
        }
        if (kind == Kind::View && version > DRW::AC1018
            && !read("liveSection", DRW::DwgSoftPointer, liveSection))
            return false;
        return input->isGood() && strings->isGood() && handles->isGood();
    }
};

} // namespace
} // namespace drw_detail

#endif

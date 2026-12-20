#ifndef DRW_OBJECTS_VIEW_LIGHTING_H
#define DRW_OBJECTS_VIEW_LIGHTING_H

#include "drw_objects_detail.h"

namespace drw_detail {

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

} // namespace drw_detail

#endif

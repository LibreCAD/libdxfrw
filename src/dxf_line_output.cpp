// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdxfrw.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxfwriter.h"
#include <array>
#include <cmath>
#include <typeinfo>

namespace {
// These standard DXF linetype names are ASCII case-insensitive. Keep this
// bounded to those names rather than imposing collation on arbitrary names.
bool isBuiltin(std::string_view name, std::string_view canonical) noexcept {
    if (name.size() != canonical.size()) return false;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        const unsigned char upper = c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
        if (upper != static_cast<unsigned char>(canonical[i])) return false;
    }
    return true;
}
bool isByLayer(std::string_view name) noexcept { return isBuiltin(name, "BYLAYER"); }
bool isByBlock(std::string_view name) noexcept { return isBuiltin(name, "BYBLOCK"); }
bool isContinuous(std::string_view name) noexcept { return isBuiltin(name, "CONTINUOUS"); }

// This is a deliberately bounded first profile. Broader appearance, text and
// sidecar handling require their own source and staged-output evidence.
bool isPlainPlanarLine(const DRW_Line& line) {
    if (typeid(line) != typeid(DRW_Line) || line.eType != DRW::LINE ||
        line.space != DRW::ModelSpace || line.layer.empty() ||
        (!isByLayer(line.lineType) && !isByBlock(line.lineType) && !isContinuous(line.lineType)) ||
        line.color < 0 || line.color > DRW::ColorByLayer ||
        (line.lWeight != DRW_LW_Conv::widthByLayer && line.lWeight != DRW_LW_Conv::widthByBlock &&
         (line.lWeight < DRW_LW_Conv::width00 || line.lWeight > DRW_LW_Conv::width23)) ||
        !std::isfinite(line.ltypeScale) ||
        line.ltypeScale <= 0.0 ||
        line.material != DRW::MaterialByLayer ||
        line.plotStyle != DRW::DefaultPlotStyle || line.color24 != -1 ||
        !line.colorName.empty() || line.transparency != DRW::Opaque ||
        line.shadow != DRW::CastAndReceieveShadows || line.shadowHandle ||
        line.fullVisualStyleHandle || line.faceVisualStyleHandle || line.edgeVisualStyleHandle ||
        !line.appData.empty() || !line.extData.empty() || !line.reactorHandles.empty() ||
        line.xDictHandle || line.numProxyGraph || !line.proxyGraphics.empty() ||
        !line.pendingAppIdResolutions.empty() || !line.pendingLayerRefResolutions.empty() ||
        line.hasDwgAcDbColorHandle() || line.dwgAcDbColorHandle() ||
        line.hasDataStorageRecord || line.hasDataStorageBinaryData() || line.dataStorageHandle ||
        !line.dataStorageHandleKey.empty() || !line.dataStorageData.empty() ||
        line.dataStorageSegmentIndex || line.dataStorageSchemaIndex ||
        line.hasDataStoragePayloadMarker || line.dataStoragePayloadMarkerOffset ||
        line.dataStoragePayloadMarkerLength || !line.dataStoragePayloadMarkerSection.empty() ||
        line.basePoint.z != 0.0 || line.secPoint.z != 0.0 ||
        line.thickness != 0.0 || line.extPoint.x != 0.0 || line.extPoint.y != 0.0 ||
        line.extPoint.z != 1.0 || !std::isfinite(line.basePoint.x) ||
        !std::isfinite(line.basePoint.y) || !std::isfinite(line.secPoint.x) ||
        !std::isfinite(line.secPoint.y)) return false;
    for (const unsigned char c : line.layer)
        if (c < 0x20u || c > 0x7eu || c == '\\') return false;
    return true;
}

bool matchesLine(std::string_view body, bool binary, dx_raster_output::Profile profile,
                 std::uint32_t entity, std::uint32_t owner, const DRW_Line& expected) {
    using namespace dx_raster_output;
    Cursor cursor(body, binary, profile);
    Token token;
    enum : unsigned { Self, Owner, Layer, Ltype, Color, Weight, Scale, Visible,
                      Space, X1, Y1, Z1, X2, Y2, Z2, Thickness, Ex, Ey, Ez, Count };
    std::array<bool, Count> seen{};
    unsigned subclass = 0;
    auto mark = [&](unsigned slot) { if (seen[slot]) return false; seen[slot] = true; return true; };
    auto real = [&](unsigned slot, double value) {
        return mark(slot) && token.type == Kind::Double && token.real == value;
    };
    auto number = [&](unsigned slot, std::int64_t value) {
        return mark(slot) && token.type == Kind::Integer && token.number == value;
    };
    auto handle = [&](unsigned slot, std::uint32_t value) {
        std::uint32_t parsed = 0;
        return mark(slot) && token.type == Kind::Text && integer(token.text, parsed, 16) && parsed == value;
    };
    while (!cursor.done()) {
        if (!cursor.next(token)) return false;
        if (token.code == 100) {
            if (subclass == 0 && token.text == "AcDbEntity") subclass = 1;
            else if (subclass == 1 && token.text == "AcDbLine") subclass = 2;
            else return false;
            continue;
        }
        if (subclass == 0) {
            if (token.code == 5) { if (!handle(Self, entity)) return false; }
            else if (token.code == 330) { if (!handle(Owner, owner)) return false; }
            else return false;
        } else if (subclass == 1) {
            switch (token.code) {
            case 8: if (!mark(Layer) || token.type != Kind::Text || token.text != expected.layer) return false; break;
            case 6:
                if (!mark(Ltype) || token.type != Kind::Text ||
                    !(isByLayer(expected.lineType) ? isByLayer(token.text)
                        : isByBlock(expected.lineType) ? isByBlock(token.text) : isContinuous(token.text))) return false;
                break;
            case 62: if (!number(Color, expected.color)) return false; break;
            case 370: if (!number(Weight, DRW_LW_Conv::lineWidth2dxfInt(expected.lWeight))) return false; break;
            case 48: if (!real(Scale, expected.ltypeScale)) return false; break;
            case 60: if (!number(Visible, expected.visible ? 0 : 1)) return false; break;
            case 67: if (!number(Space, 0)) return false; break;
            default: return false;
            }
        } else {
            switch (token.code) {
            case 10: if (!real(X1, expected.basePoint.x)) return false; break;
            case 20: if (!real(Y1, expected.basePoint.y)) return false; break;
            case 30: if (!real(Z1, 0.0)) return false; break;
            case 11: if (!real(X2, expected.secPoint.x)) return false; break;
            case 21: if (!real(Y2, expected.secPoint.y)) return false; break;
            case 31: if (!real(Z2, 0.0)) return false; break;
            case 39: if (!real(Thickness, 0.0)) return false; break;
            case 210: if (!real(Ex, 0.0)) return false; break;
            case 220: if (!real(Ey, 0.0)) return false; break;
            case 230: if (!real(Ez, 1.0)) return false; break;
            default: return false;
            }
        }
    }
    const bool anyExtrusion = seen[Ex] || seen[Ey] || seen[Ez];
    return subclass == 2 && seen[Self] && seen[Owner] && seen[Layer] &&
        seen[X1] && seen[Y1] && seen[X2] && seen[Y2] &&
        (expected.visible || seen[Visible]) && (expected.ltypeScale == 1.0 || seen[Scale]) &&
        (expected.color == DRW::ColorByLayer || seen[Color]) &&
        (expected.lWeight == DRW_LW_Conv::widthByLayer || seen[Weight]) &&
        (isByLayer(expected.lineType) || seen[Ltype]) &&
        (!anyExtrusion || (seen[Ex] && seen[Ey] && seen[Ez]));
}
} // namespace

bool dxfRW::inspectDxfPlainLineOutput(const DxfObjectsWriteView& view,
        std::uint32_t entity, std::uint32_t owner, const DRW_Line& expected) const noexcept {
    if (!m_dxfWriteAttemptActive || !m_dxfWriteInspecting || !writer || m_writeError ||
        writer->hasWriteError() || view.version != version || version != DRW::AC1024 ||
        view.binary != binFile || !entity || entity == DRW::NoHandle ||
        !owner || owner == DRW::NoHandle || !isPlainPlanarLine(expected)) return false;
    try {
        const bool standalone = writer->classifierProfile() == DxfClassifierProfile::StandaloneSafe;
        const auto expectedProfile = standalone ? DxfCompatibilityProfile::StandaloneSafe
                                                : DxfCompatibilityProfile::LibreCadMasterLegacy;
        if (view.compatibilityProfile != expectedProfile) return false;
        const auto profile = standalone ? dx_raster_output::Profile::StandaloneSafe
                                        : dx_raster_output::Profile::LibreCadMasterLegacy;
        bool found = false;
        const bool valid = dx_raster_output::inspect(view.bytes, view.binary,
            [&](std::string_view name, std::uint32_t handle, std::string_view body) {
                if (handle != entity) return true;
                if (found || name != "LINE") return false;
                found = true;
                return matchesLine(body, view.binary, profile, entity, owner, expected);
            }, profile);
        return valid && found;
    } catch (...) { return false; }
}

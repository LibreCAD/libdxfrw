/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"



namespace {
bool captureAcShExtrusionDxfProjection(
        const DRW_RawDxfObject& raw,
        DRW_AcShHistoryObject::ExtrusionDxfProjection& projection);
}
namespace {
bool renderingSourceSelected(const DRW_Interface& iface);
}
namespace {
template<class Typed>
void publishDxfRendering(dxfReader& reader,DRW_Interface& iface,
                         dxfRW::DxfRenderingSourceView view,
                         const DRW_TableEntry& model,DRW_RawDxfObject& raw,
                         bool selected,Typed typed,const DRW_DxfVisualStyleProperties* visualProperties=nullptr);
}
namespace {
template<class Typed>
void publishDxfResource(dxfReader& reader,DRW_Interface& iface,std::uint8_t kind,
                        const DRW_TableEntry& model,DRW_RawDxfObject& raw,
                        bool typedAvailable,bool payloadComplete,Typed typed);
}
namespace {
bool isRootDictionary(const DRW_RawDxfObject &raw, bool firstInObjects);
}

namespace {
bool captureAcShExtrusionDxfProjection(
        const DRW_RawDxfObject& raw,
        DRW_AcShHistoryObject::ExtrusionDxfProjection& projection){
    if (raw.name != "ACSH_EXTRUSION_CLASS")
        return false;

    DRW_AcShHistoryObject::ExtrusionDxfProjection parsed;
    std::array<std::size_t, 2> transformCounts{};
    std::array<std::size_t, 2> optionCounts{};
    std::array<std::size_t, 6> flagCounts{};
    std::array<std::size_t, 3> pointCounts{};
    double point[3] = {};
    bool inSweepBase = false;
    std::size_t sweepBaseMarkerCount = 0;
    int applicationDepth = 0;

    for (const DRW_Variant& group : raw.groups) {
        if (group.code() == 102) {
            if (!updateRawDxfApplicationDepth(group, applicationDepth))
                return false;
            continue;
        }
        // A foreign application's marker or scalar cannot enter/leave the
        // host subclass or contribute a missing transform/option field.
        if (applicationDepth != 0)
            continue;
        if (group.code() == 100) {
            if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
                return false;
            inSweepBase = std::strcmp(group.c_str(), "AcDbShSweepBase") == 0;
            if (inSweepBase && ++sweepBaseMarkerCount != 1u)
                return false;
            continue;
        }
        if (!inSweepBase)
            continue;

        if (group.code() == 46 || group.code() == 47) {
            const std::size_t transformIndex =
                group.code() == 46 ? 0u : 1u;
            if (group.type() != DRW_Variant::DOUBLE
                || transformCounts[transformIndex] >= 16u
                || !std::isfinite(group.d_val())) {
                return false;
            }
            auto& transform = transformIndex == 0u
                ? parsed.m_sweepEntityTransform
                : parsed.m_pathEntityTransform;
            transform[transformCounts[transformIndex]++] = group.d_val();
            continue;
        }

        if (group.code() == 70 || group.code() == 71) {
            const std::size_t optionIndex = group.code() == 70 ? 0u : 1u;
            // DXF group codes 60-79 are int16; do not apply the DWG RC width.
            if (group.type() != DRW_Variant::INTEGER
                || optionCounts[optionIndex] != 0u
                || group.i_val() < std::numeric_limits<std::int16_t>::min()
                || group.i_val() > std::numeric_limits<std::int16_t>::max()
                || (group.code() == 70
                    && (group.i_val() < 0 || group.i_val() > 3))) {
                return false;
            }
            (optionIndex == 0u ? parsed.m_alignOption : parsed.m_miterOption) =
                group.i_val();
            ++optionCounts[optionIndex];
            continue;
        }

        std::size_t flagIndex = flagCounts.size();
        switch (group.code()) {
        case 290: flagIndex = 0u; break;
        case 292: flagIndex = 1u; break;
        case 293: flagIndex = 2u; break;
        case 294: flagIndex = 3u; break;
        case 295: flagIndex = 4u; break;
        case 296: flagIndex = 5u; break;
        default: break;
        }
        if (flagIndex != flagCounts.size()) {
            if (group.type() != DRW_Variant::INTEGER
                || flagCounts[flagIndex] != 0u
                || (group.i_val() != 0 && group.i_val() != 1)) {
                return false;
            }
            const bool value = group.i_val() != 0;
            switch (flagIndex) {
            case 0: parsed.m_isSolid = value; break;
            case 1: parsed.m_hasAlignStart = value; break;
            case 2: parsed.m_bank = value; break;
            case 3: parsed.m_basePointSet = value; break;
            case 4: parsed.m_sweepEntityTransformComputed = value; break;
            case 5: parsed.m_pathEntityTransformComputed = value; break;
            default: return false;
            }
            ++flagCounts[flagIndex];
            continue;
        }

        std::size_t pointIndex = pointCounts.size();
        switch (group.code()) {
        case 11: pointIndex = 0u; break;
        case 21: pointIndex = 1u; break;
        case 31: pointIndex = 2u; break;
        default: break;
        }
        if (pointIndex != pointCounts.size()) {
            if (group.type() != DRW_Variant::DOUBLE
                || pointCounts[pointIndex] != 0u
                || !std::isfinite(group.d_val())) {
                return false;
            }
            point[pointIndex] = group.d_val();
            ++pointCounts[pointIndex];
        }
    }

    if (applicationDepth != 0 || sweepBaseMarkerCount != 1u
        || transformCounts[0] != 16u || transformCounts[1] != 16u
        || optionCounts[0] != 1u || optionCounts[1] != 1u
        || std::any_of(flagCounts.begin(), flagCounts.end(),
                       [](std::size_t count) { return count != 1u; })
        || std::any_of(pointCounts.begin(), pointCounts.end(),
                       [](std::size_t count) { return count != 1u; })) {
        return false;
    }

    parsed.m_point = DRW_Coord(point[0], point[1], point[2]);
    parsed.m_transformAndOptionFieldsComplete = true;
    projection = parsed;
    return true;
}
}

bool dxfRW::processAcShHistoryObject() {
    DRW_DBG("dxfRW::processAcShHistoryObject");
    int code;
    DRW_AcShHistoryObject data;
    try {
        DxfReadRetainedLeaseCheckpoint nameCheckpoint(
            data.m_dxfRetainedStringLease);
        if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                                reader->retainedByteBudget(),
                                nextentity.size()))
            return setError(DRW::BAD_CODE_PARSED);
        data.m_recordName = nextentity;
        nameCheckpoint.commit();
    } catch (...) {
        return setError(DRW::BAD_CODE_PARSED);
    }
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    int applicationDepth = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || boundary == DxfEntityBoundary::EndBlock) {
                return setError(DRW::BAD_READ_OBJECTS);
            }
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            data.handle = raw.handle;
            data.parentHandle = raw.parentHandle;
            // Retain only the bounded transform/option projection observed in
            // AcDbShSweepBase. The full DXF object stays in `raw`; an
            // incomplete projection is diagnostic-only and must not make an
            // otherwise preservable raw object unreadable.
            captureAcShExtrusionDxfProjection(raw,
                                               data.m_extrusionDxfProjection);
            iface->addAcShHistoryObject(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureRawGroup(raw, code,
                             /*validateHandles=*/applicationDepth == 0 || code != 5,
                             /*selfHandle=*/applicationDepth == 0)
            || raw.groups.empty()
            || !updateRawDxfApplicationDepth(raw.groups.back(), applicationDepth))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processDetailViewStyle() {
    DRW_DBG("dxfRW::processDetailViewStyle");
    int code;
    DRW_DetailViewStyle style;
    //Also route to the raw net so this typed-read OBJECT survives DXF->DXF (it
    //has no typed DXF writer). Without it the object is dropped and any extension
    //dictionary it owns is orphaned (dangling 330). CLASS is registered via
    //dxfClassForRecordName(ACDB(DETAIL|SECTION)VIEWSTYLE).
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            const std::uint32_t handle = style.handle;
            const std::uint32_t parentHandle = style.parentHandle;
            auto publish = [this, style = std::move(style),
                            raw = std::move(raw)](
                    const std::string& dictionaryName) mutable {
                std::string parsedName = std::move(style.name);
                if (!dictionaryName.empty()
                    && (parsedName.empty() || parsedName == dictionaryName))
                    style.name = dictionaryName;
                iface->addDetailViewStyle(style);
                iface->addRawDxfObject(raw);
            };
            if (!publishOrQueueDxfViewStyleName(
                    false, handle, parentHandle, std::move(publish)))
                return setError(DRW::BAD_CODE_PARSED);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, style))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processSectionViewStyle() {
    DRW_DBG("dxfRW::processSectionViewStyle");
    int code;
    DRW_SectionViewStyle style;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!style.dxfHatchAngleCountMatches())
                return setError(DRW::BAD_CODE_PARSED);
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            const std::uint32_t handle = style.handle;
            const std::uint32_t parentHandle = style.parentHandle;
            auto publish = [this, style = std::move(style),
                            raw = std::move(raw)](
                    const std::string& dictionaryName) mutable {
                std::string parsedName = std::move(style.name);
                if (!dictionaryName.empty()
                    && (parsedName.empty() || parsedName == dictionaryName))
                    style.name = dictionaryName;
                iface->addSectionViewStyle(style);
                iface->addRawDxfObject(raw);
            };
            if (!publishOrQueueDxfViewStyleName(
                    true, handle, parentHandle, std::move(publish)))
                return setError(DRW::BAD_CODE_PARSED);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, style))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processBreakData() {
    DRW_DBG("dxfRW::processBreakData");
    int code;
    DRW_BreakData data;
    DRW_RawDxfObject raw;       //data-only type: also preserved for DXF re-emit
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addBreakData(data);
            iface->addRawDxfObject(raw);  // else dropped on DXF->DXF (no typed writer)
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processMaterial() {
    DRW_DBG("dxfRW::processMaterial");
    int code;
    DRW_Material data;
    DRW_RawDxfObject raw;
    bool pendingSparseTail = false;
    bool pendingCompactTail = false;
    bool pendingMinimalChannelTail = false;
    bool pendingEzdxfDefaultMaterial = false;
    // ezdxf's default AC1024/AC1027/AC1032 MATERIAL profile emits a second group 73 after
    // specular gloss, where Autodesk documents group 76. Treat only this
    // bounded shape as opaque; never assign either meaning to the second 73.
    const auto isEzdxfDefaultPrefix = [&]() {
        if ((reader->getSourceVersion() != DRW::AC1024
             && reader->getSourceVersion() != DRW::AC1027
             && reader->getSourceVersion() != DRW::AC1032)
            || raw.groups.size() != dxfMaterial::ezdxfDefaultPrefixSize
            || raw.handle == 0u || raw.handle == DRW::NoHandle
            || raw.parentHandle == 0u || raw.parentHandle == DRW::NoHandle
            || data.handle != raw.handle || data.parentHandle != raw.parentHandle
            || data.reactorHandles.size() != 1u
            || data.reactorHandles[0] != raw.parentHandle
            || data.xDictHandle != 0u
            || (data.m_name != "ByBlock" && data.m_name != "ByLayer"
                && data.m_name != "Global"))
            return false;
        for (std::size_t i = 0; i != raw.groups.size(); ++i)
            if (raw.groups[i].code() != dxfMaterial::ezdxfDefaultCodes[i]) return false;
        const auto text = [&raw](std::size_t i, const char* value) {
            return raw.groups[i].type() == DRW_Variant::STRING
                && raw.groups[i].c_str() != nullptr
                && *raw.groups[i].content.s == value;
        };
        return text(1u, "{ACAD_REACTORS") && text(3u, "}")
            && text(5u, "AcDbMaterial");
    };
    // A bounded R2007 prefix makes a final group 94 unambiguous. For the
    // independently checked R2010/R2013 shape, retain only the exact
    // four-field prefix and terminal 63 as opaque, without assigning a role.
    // Unversioned values also stay opaque.
    const auto isMinimalChannelPrefix = [&]() {
        const auto version = reader->getSourceVersion();
        if (version == DRW::AC1024 || version == DRW::AC1027) {
            constexpr int codes[] = {5, 330, 100, 1};
            if (reader->getInt32() != 63 ||
                raw.groups.size() != sizeof(codes) / sizeof(codes[0])) return false;
            for (std::size_t i = 0; i < raw.groups.size(); ++i)
                if (raw.groups[i].code() != codes[i]) return false;
        } else if (version != DRW::AC1021 && version != DRW::UNKNOWNV) {
            return false;
        }
        if (raw.handle == 0u || raw.parentHandle == 0u
            || raw.handle == DRW::NoHandle || raw.parentHandle == DRW::NoHandle
            || data.handle != raw.handle || data.parentHandle != raw.parentHandle
            || data.m_name.empty())
            return false;
        unsigned depth = 0, handles = 0, owners = 0, subclasses = 0, names = 0;
        for (const DRW_Variant& group : raw.groups) {
            if (group.code() == 102) {
                if (group.type() != DRW_Variant::STRING || group.content.s == nullptr)
                    return false;
                const std::string& text = *group.content.s;
                if (!text.empty() && text.front() == '{'
                    && depth < DRW::kMaxDxfApplicationGroupNesting) ++depth;
                else if (text == "}" && depth != 0u) --depth;
                else return false;
            } else if (depth == 0u) {
                switch (group.code()) {
                case 5: ++handles; break;
                case 330: ++owners; break;
                case 100:
                    if (group.type() != DRW_Variant::STRING || group.content.s == nullptr
                        || *group.content.s != "AcDbMaterial") return false;
                    ++subclasses;
                    break;
                case 1:
                    if (subclasses != 1u) return false;
                    ++names;
                    break;
                default: return false;
                }
            }
        }
        return depth == 0u && handles == 1u && owners == 1u
            && subclasses == 1u && names == 1u;
    };
    const auto isSparseProducerPrefix = [&]() {
        constexpr int codes[] = {5,102,330,102,330,100,1,71,91,72,273};
        if (reader->getSourceVersion() != DRW::AC1027 || raw.groups.size() != 11u
            || raw.handle == 0u || raw.parentHandle == 0u
            || data.handle != raw.handle || data.parentHandle != raw.parentHandle
            || data.reactorHandles.size() != 1u || data.reactorHandles[0] != raw.parentHandle
            || data.xDictHandle != 0u
            || (data.m_name != "ByBlock" && data.m_name != "ByLayer" && data.m_name != "Global")
            || !data.m_hasDiffuseColorMethod || data.m_diffuseColorMethod != 1u
            || !data.m_hasDiffuseColorValue || data.m_diffuseColorValue != 0xC2FFFFFFu
            || !data.m_hasDiffuseMapSource || data.m_diffuseMapSource != 1u
            || !data.m_hasRefractionMapSource || data.m_refractionMapSource != 1u)
            return false;
        for (std::size_t i = 0; i != 11u; ++i)
            if (raw.groups[i].code() != codes[i]) return false;
        const auto text = [&raw](std::size_t i, const char* value) {
            return raw.groups[i].type() == DRW_Variant::STRING
                && raw.groups[i].c_str() != nullptr && *raw.groups[i].content.s == value;
        };
        return text(1u, "{ACAD_REACTORS") && text(3u, "}")
            && text(5u, "AcDbMaterial");
    };
    const auto isCompactProducerPrefix = [&]() {
        constexpr int codes[] = {5,102,330,102,330,100,1,72};
        if ((reader->getSourceVersion()!=DRW::AC1024 && reader->getSourceVersion()!=DRW::AC1027)
            || raw.groups.size()!=8u
            || raw.handle==0u || raw.handle==DRW::NoHandle
            || raw.parentHandle==0u || raw.parentHandle==DRW::NoHandle || data.handle!=raw.handle
            || data.parentHandle!=raw.parentHandle || data.reactorHandles.size()!=1u
            || data.reactorHandles[0]!=raw.parentHandle || data.xDictHandle!=0u
            || (data.m_name!="ByBlock" && data.m_name!="ByLayer" && data.m_name!="Global")
            || !data.m_hasDiffuseMapSource || data.m_diffuseMapSource!=1u)
            return false;
        for (std::size_t i=0;i<8u;++i)
            if (raw.groups[i].code()!=codes[i]) return false;
        const auto text = [&raw](std::size_t i,const char* value) {
            return raw.groups[i].type()==DRW_Variant::STRING
                && raw.groups[i].content.s && *raw.groups[i].content.s==value;
        };
        return text(1u,"{ACAD_REACTORS") && text(3u,"}") && text(5u,"AcDbMaterial");
    };
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    struct UnsignedColorModeRestore {
        dxfReader* reader;
        bool previous;
        ~UnsignedColorModeRestore() {
            reader->setMaterialUnsignedColorValues(previous);
        }
    } restore{reader.get(),
              reader->setMaterialUnsignedColorValues(true)};
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (pendingEzdxfDefaultMaterial && !dxfMaterial::hasEzdxfDefaultShape(raw.groups))
                return setError(DRW::BAD_CODE_PARSED);
            // Pending sparse/minimal tails are marked raw-only below. Check
            // their policy before publishing either callback as well.
            if (data.requiresRawDxfMaterialReplay()
                || pendingSparseTail || pendingMinimalChannelTail) {
                const auto* policy =
                    dynamic_cast<const DRW_DxfSparseMaterialRawPolicy*>(iface);
                if (policy == nullptr
                    || !policy->wantsDxfSparseMaterialRawCapture())
                    return setError(DRW::BAD_CODE_PARSED);
            }
            if (!data.requiresRawDxfMaterialReplay()
                && (!data.hasCompleteDxfMapTransforms()
                || ((!data.m_hasLuminance && !data.m_hasNormalMapStrength)
                    && (data.m_hasLuminanceMode || data.m_hasNormalMapMethod))))
                return setError(DRW::BAD_CODE_PARSED);
            if (pendingSparseTail) {
                // Keep the ambiguous 72 or 273 value only in the raw
                // carrier, without assigning it a typed map-source role.
                if (pendingCompactTail)
                    data.m_hasDiffuseMapSource = false;
                else
                    data.m_hasRefractionMapSource = false;
                // This combination is unreachable in ordinary parsing: 300
                // and 292 refuse an implicit tail, while implicit-tail paths
                // require that the procedural table has not started.
                data.m_dxfMaterialGenProcTableStarted = true;
                data.m_dxfMaterialImplicitTail = true;
            }
            if (pendingMinimalChannelTail) {
                // The omitted body has no qualified typed-output profile.
                // Only the qualified R2007 flag is exposed to readers; the
                // other versions stay opaque. Typed encoders refuse this body.
                data.m_dxfMaterialGenProcTableStarted = true;
                data.m_dxfMaterialImplicitTail = true;
            }
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addMaterial(data);
            iface->addRawDxfObject(raw);  // no typed writer: raw re-emits on DXF->DXF
            return true;
        }
        if (data.requiresRawDxfMaterialReplay()) {
            const auto* policy =
                dynamic_cast<const DRW_DxfSparseMaterialRawPolicy*>(iface);
            if (policy == nullptr
                || !policy->wantsDxfSparseMaterialRawCapture())
                return setError(DRW::BAD_CODE_PARSED);
            if (!captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }
        if (pendingSparseTail || pendingMinimalChannelTail)
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 73 && isEzdxfDefaultPrefix()) {
            const auto* policy = dynamic_cast<const DRW_DxfSparseMaterialRawPolicy*>(iface);
            const int value = reader->getInt32();
            if (policy != nullptr && policy->wantsDxfSparseMaterialRawCapture()
                && (value == 0 || value == 1)) {
                if (!captureRawGroup(raw, code, /*validateHandles=*/true))
                    return setError(DRW::BAD_CODE_PARSED);
                data.m_dxfMaterialGenProcTableStarted = true;
                data.m_dxfMaterialImplicitTail = true;
                pendingEzdxfDefaultMaterial = true;
                continue;
            }
        }
        if (code == 94 && isMinimalChannelPrefix()) {
            const std::int32_t channelFlags = reader->getInt32();
            if (!captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            if (reader->getSourceVersion() == DRW::AC1021) {
                data.m_channelFlags = channelFlags;
                data.m_hasChannelFlags = true;
            }
            pendingMinimalChannelTail = true;
            continue;
        }
        if (code == 94 && reader->getInt32() == 127 && isCompactProducerPrefix()) {
            const auto* policy = dynamic_cast<const DRW_DxfSparseMaterialRawPolicy*>(iface);
            if (policy && policy->wantsDxfSparseMaterialRawCapture()) {
                if (!captureRawGroup(raw, code, /*validateHandles=*/true))
                    return setError(DRW::BAD_CODE_PARSED);
                data.m_channelFlags = 127;
                data.m_hasChannelFlags = true;
                pendingCompactTail = true;
                pendingSparseTail = true;
                continue;
            }
        }
        if (code == 94 && reader->getInt32() == 63 && isSparseProducerPrefix()) {
            const auto* policy = dynamic_cast<const DRW_DxfSparseMaterialRawPolicy*>(iface);
            if (policy != nullptr && policy->wantsDxfSparseMaterialRawCapture()) {
                if (!captureRawGroup(raw, code, /*validateHandles=*/true))
                    return setError(DRW::BAD_CODE_PARSED);
                data.m_channelFlags = 63;
                data.m_hasChannelFlags = true;
                pendingSparseTail = true;
                continue;
            }
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processDbColor() {
    return processRawCapturedObject<DRW_DbColor>(
        "dxfRW::processDbColor", [this](DRW_DbColor& data) { iface->addDbColor(data); });
}

bool dxfRW::processGeoData() {
    DRW_DBG("dxfRW::processGeoData");
    int code;
    DRW_GeoData data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addGeoData(data);
            iface->addRawDxfObject(raw);  // no typed writer: raw re-emits on DXF->DXF
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

namespace {
bool renderingSourceSelected(const DRW_Interface& iface){
    const auto* handler=dynamic_cast<const DRW_DxfResourceSourceHandler*>(&iface);
    return handler&&handler->wantsDxfResourceSource();
}
}

namespace {
template<class Typed>
void publishDxfRendering(dxfReader& reader,DRW_Interface& iface,
                         dxfRW::DxfRenderingSourceView view,
                         const DRW_TableEntry& model,DRW_RawDxfObject& raw,
                         bool selected,Typed typed,const DRW_DxfVisualStyleProperties* visualProperties){
    if(!selected) {
        typed();iface.addRawDxfObject(raw);return;
    }
    const auto common=DRW::internal::DxfBlockRecordDecoder::observeCommonState(model);
    const DRW_RawDxfObject original(std::move(raw));
    view.model=&model;view.source=&original;
    view.originalPendingXdata=common.first;
    view.originalCoordinateMask=common.second;
    view.phase=dxfRW::DxfRenderingSourceView::Phase::Typed;
    DxfRenderingPublication publication{view,visualProperties};
    DxfRenderingPublicationScope scope(reader.renderingPublication(),&publication);
    typed();
    publication.view.phase=dxfRW::DxfRenderingSourceView::Phase::Raw;
    iface.addRawDxfObject(original);
}
}

bool dxfRW::processVisualStyle() {
    DRW_DBG("dxfRW::processVisualStyle");
    struct UnsignedColorModeRestore {
        dxfReader* reader;
        bool previous;
        ~UnsignedColorModeRestore() {
            reader->setVisualStyleUnsignedColorValues(previous);
        }
    } restore{reader.get(),
              reader->setVisualStyleUnsignedColorValues(true)};
    const bool selected=renderingSourceSelected(*iface);
    dxfObjectPhysicalSource::Capture physical(*reader,*iface,selected,nextentity);
    int code;
    DRW_VisualStyle data;
    dxfRendering::VisualStyleDecoder decoder(data);
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            DxfRenderingSourceView view;
            view.kind=DxfRenderingSourceView::Kind::VisualStyle;
            const auto state=dxfRendering::Observation::visualStyle(data);
            view.originalVisualStyleScope=state.first;
            view.originalVisualStylePropertyTail=state.second;
            const auto properties=decoder.snapshot();
            publishDxfRendering(*reader,*iface,view,data,raw,selected,
                [&](){iface->addVisualStyle(data);},&properties);
            return true;
        }
        if (code==102 ? !captureAndParseRawDxfGroup(raw,code,data)
                      : !(captureRawGroup(raw,code,true)&&decoder.parseCode(code,reader)))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processImageDefReactor() {
    return processRawCapturedObject<DRW_ImageDefinitionReactor>(
        "dxfRW::processImageDefReactor", [this](DRW_ImageDefinitionReactor& data) { iface->addImageDefinitionReactor(data); });
}

bool dxfRW::processSpatialFilter() {
    DRW_DBG("dxfRW::processSpatialFilter");
    int code;
    DRW_SpatialFilter data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!data.hasValidDxfSourceFields())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addSpatialFilter(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

namespace {
template<class Typed>
void publishDxfResource(dxfReader& reader,DRW_Interface& iface,std::uint8_t kind,
                        const DRW_TableEntry& model,DRW_RawDxfObject& raw,
                        bool typedAvailable,bool payloadComplete,Typed typed){
    const auto* handler=dynamic_cast<const DRW_DxfResourceSourceHandler*>(&iface);
    const bool selected=handler&&handler->wantsDxfResourceSource();
    if(!selected){if(typedAvailable)typed();iface.addRawDxfObject(raw);return;}
    const auto cursor=DRW::internal::DxfBlockRecordDecoder::observeCommonState(model);
    const DRW_RawDxfObject original(std::move(raw));
    DxfResourcePublication view;view.kind=kind;view.phase=typedAvailable?1u:2u;
    view.model=&model;view.source=&original;view.pendingXdata=cursor.first;view.coordinateMask=cursor.second;
    view.typedAvailable=typedAvailable;view.payloadComplete=payloadComplete;
    DxfResourcePublicationScope scope(reader.resourcePublication(),view);
    if (typedAvailable)
        typed();
    scope.raw();
    iface.addRawDxfObject(original);
}
}

bool dxfRW::processTableStyle() {
    DRW_DBG("dxfRW::processTableStyle");
    int code = 0;
    DRW_TableStyle data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            const bool ready=data.finalizeDxfNestedStyles();
            if (!ready)
                DRW_DBG("TABLESTYLE nested DXF row-style state incomplete; retaining raw object only\n");
            publishDxfResource(*reader,*iface,1u,data,raw,ready,ready,[&](){iface->addTableStyle(data);});
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processCellStyleMap() {
    DRW_DBG("dxfRW::processCellStyleMap");
    int code = 0;
    DRW_CellStyleMap data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (data.finalizeDxf())
                iface->addCellStyleMap(data);
            else
                DRW_DBG("CELLSTYLEMAP typed DXF projection incomplete; retaining raw object only\n");
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processDataTable() {
    DRW_DBG("dxfRW::processDataTable");
    int code = 0;
    DRW_DataTable data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            const bool ready = data.hasCompleteDxfProjection()
                && data.columns.size() <= dwgSafety::MaxOwnedObjectCount;
            if (ready)
                iface->addDataTable(data);
            else
                DRW_DBG("DATATABLE typed DXF projection incomplete; retaining raw object only\n");
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processMLeaderStyle() {
    DRW_DBG("dxfRW::processMLeaderStyle");
    constexpr std::array<int, 48> singletonFields{{
        2, 3, 5, 40, 41, 42, 43, 44, 45, 46, 47, 49, 70, 90, 91, 92,
        140, 141, 142, 143, 170, 171, 172, 173, 174, 175, 176, 177,
        178, 179, 271, 272, 273, 290, 291, 292, 293, 294, 295, 296,
        297, 298, 300, 330, 340, 341, 342, 343
    }};
    int code = 0;
    DRW_MLeaderStyle data;
    DRW_RawDxfObject raw;
    std::array<bool, 344> seen{};
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addMLeaderStyle(&data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (std::binary_search(singletonFields.begin(), singletonFields.end(),
                               code)) {
            if (seen[static_cast<std::size_t>(code)])
                return setError(DRW::BAD_CODE_PARSED);
            seen[static_cast<std::size_t>(code)] = true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processSortEntsTable() {
    DRW_DBG("dxfRW::processSortEntsTable");
    int code;
    DRW_SortEntsTable data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!data.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addSortEntsTable(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        const bool sortHandle = data.m_dxfInBody
            && code == DRW::dxfCode::HANDLE;
        if (sortHandle
                ? !(captureRawGroup(raw, code, /*validateHandles=*/true,
                                    /*selfHandle=*/false)
                    && data.parseCode(code, reader))
                : !captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processDimAssoc() {
    return processRawCapturedObject<DRW_DimensionAssociation>(
        "dxfRW::processDimAssoc", [this](DRW_DimensionAssociation& data) { iface->addDimensionAssociation(data); });
}

bool dxfRW::processEvaluationGraph() {
    DRW_DBG("dxfRW::processEvaluationGraph");
    int code;
    DRW_EvaluationGraph data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!data.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addEvaluationGraph(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processBlockRepresentationData() {
    DRW_DBG("dxfRW::processBlockRepresentationData");
    int code = 0;
    DRW_BlockRepresentationData data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!data.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addBlockRepresentationData(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processBackground() {
    DRW_DBG("dxfRW::processBackground");
    int code;
    DRW_Background data;
    if (dxfKeywordEquals(nextentity, "GRADIENTBACKGROUND")
        || dxfKeywordEquals(nextentity, "GRADIENT_BACKGROUND"))
        data.m_kind = DRW_Background::Gradient;
    else if (dxfKeywordEquals(nextentity, "GROUNDPLANEBACKGROUND")
             || dxfKeywordEquals(nextentity, "GROUND_PLANE_BACKGROUND"))
        data.m_kind = DRW_Background::GroundPlane;
    else if (dxfKeywordEquals(nextentity, "IMAGEBACKGROUND")
             || dxfKeywordEquals(nextentity, "IMAGE_BACKGROUND"))
        data.m_kind = DRW_Background::Image;
    else if (dxfKeywordEquals(nextentity, "IBLBACKGROUND")
             || dxfKeywordEquals(nextentity, "IBL_BACKGROUND"))
        data.m_kind = DRW_Background::Ibl;
    else if (dxfKeywordEquals(nextentity, "SKYLIGHTBACKGROUND")
             || dxfKeywordEquals(nextentity, "SKYLIGHT_BACKGROUND"))
        data.m_kind = DRW_Background::Skylight;
    else
        data.m_kind = DRW_Background::Solid;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addBackground(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processPointCloudDef() {
    DRW_DBG("dxfRW::processPointCloudDef");
    int code;
    auto* sourceHandler =
        dynamic_cast<DRW_DxfPointCloudDefinitionSourceHandler*>(iface);
    const bool captureSource = sourceHandler != nullptr
        && sourceHandler->wantsDxfPointCloudDefinitionSource();
    dxfObjectPhysicalSource::Capture physical(
        *reader, *iface, captureSource, nextentity);
    DRW_PointCloudDef data;
    if (dxfKeywordEquals(nextentity, "POINTCLOUDDEFINITIONEX")
        || dxfKeywordEquals(nextentity, "ACDBPOINTCLOUDDEFEX"))
        data.m_kind = DRW_PointCloudDef::DefinitionEx;
    else if (dxfKeywordEquals(nextentity, "POINTCLOUDDEFREACTOREX")
             || dxfKeywordEquals(nextentity, "ACDBPOINTCLOUDDEFREACTOREX"))
        data.m_kind = DRW_PointCloudDef::ReactorEx;
    else if (dxfKeywordEquals(nextentity, "POINTCLOUDDEFREACTOR")
             || dxfKeywordEquals(nextentity, "ACDBPOINTCLOUDDEFREACTOR"))
        data.m_kind = DRW_PointCloudDef::Reactor;
    else
        data.m_kind = DRW_PointCloudDef::Definition;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (data.m_classVersion < 0
                || data.m_classVersion > DRW_PointCloudDef::kMaxClassVersion
                || ((data.m_kind == DRW_PointCloudDef::Definition
                     || data.m_kind == DRW_PointCloudDef::DefinitionEx)
                    && data.m_pointCount > DRW_PointCloudDef::kMaxPointCount))
                return setError(DRW::BAD_CODE_PARSED);
            iface->addPointCloudDef(data);
            iface->addRawDxfObject(raw);
            if (captureSource) {
                sourceHandler->addDxfPointCloudDefinitionSource(
                    data, raw, physical.sourceStatus(), physical.source());
            }
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processNavisworksModelDef() {
    return processRawCapturedObject<DRW_NavisworksModelDef>(
        "dxfRW::processNavisworksModelDef", [this](DRW_NavisworksModelDef& data) { iface->addNavisworksModelDef(data); });
}

bool dxfRW::processPointCloudColorMap() {
    DRW_DBG("dxfRW::processPointCloudColorMap");
    int code;
    DRW_PointCloudColorMap data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (data.m_colorRampCount != data.m_colorRamps.size()
                || data.m_classificationColorRampCount
                       != data.m_classificationColorRamps.size())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addPointCloudColorMap(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processSunStudy() {
    return processRawCapturedObject<DRW_SunStudy>(
        "dxfRW::processSunStudy", [this](DRW_SunStudy& data) { iface->addSunStudy(data); });
}

bool dxfRW::processMotionPath() {
    return processRawCapturedObject<DRW_MotionPath>(
        "dxfRW::processMotionPath", [this](DRW_MotionPath& data) { iface->addMotionPath(data); });
}

bool dxfRW::processCurvePath() {
    return processRawCapturedObject<DRW_CurvePath>(
        "dxfRW::processCurvePath", [this](DRW_CurvePath& data) { iface->addCurvePath(data); });
}

bool dxfRW::processPointPath() {
    return processRawCapturedObject<DRW_PointPath>(
        "dxfRW::processPointPath", [this](DRW_PointPath& data) { iface->addPointPath(data); });
}

bool dxfRW::processObjectPtr() {
    return processRawCapturedObject<DRW_ObjectPtr>(
        "dxfRW::processObjectPtr", [this](DRW_ObjectPtr& data) { iface->addObjectPtr(data); });
}

bool dxfRW::processPartialViewingIndex() {
    DRW_DBG("dxfRW::processPartialViewingIndex");
    int code;
    DRW_PartialViewingIndex data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!data.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addPartialViewingIndex(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processRenderSettings() {
    DRW_DBG("dxfRW::processRenderSettings");
    const bool selected=renderingSourceSelected(*iface);
    dxfObjectPhysicalSource::Capture physical(*reader,*iface,selected,nextentity);
    int code;
    DRW_RenderSettings data;
    if (dxfKeywordEquals(nextentity, "RENDERGLOBAL")
        || dxfKeywordEquals(nextentity, "ACDBRENDERGLOBAL"))
        data.m_kind = DRW_RenderSettings::Global;
    else if (dxfKeywordEquals(nextentity, "RENDERENVIRONMENT")
             || dxfKeywordEquals(nextentity, "ACDBRENDERENVIRONMENT"))
        data.m_kind = DRW_RenderSettings::Environment;
    else if (dxfKeywordEquals(nextentity, "RENDERENTRY")
             || dxfKeywordEquals(nextentity, "ACDBRENDERENTRY"))
        data.m_kind = DRW_RenderSettings::Entry;
    else if (dxfKeywordEquals(nextentity, "RAPIDRTRENDERSETTINGS")
             || dxfKeywordEquals(nextentity, "ACDBRAPIDRTRENDERSETTINGS"))
        data.m_kind = DRW_RenderSettings::RapidRT;
    else if (dxfKeywordEquals(nextentity, "MENTALRAYRENDERSETTINGS")
             || dxfKeywordEquals(nextentity, "ACDBMENTALRAYRENDERSETTINGS"))
        data.m_kind = DRW_RenderSettings::MentalRay;
    else data.m_kind = DRW_RenderSettings::Settings;
    dxfRenderSettings::Decoder decoder(data);
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            decoder.finish();
            DxfRenderingSourceView view;
            view.kind=DxfRenderingSourceView::Kind::RenderSettings;
            const auto state=decoder.snapshot();
            view.originalRenderBaseScope=state.base;
            view.originalRenderCounts=state.counts;
            view.originalRenderLongs=state.longs;
            view.originalRenderBytes=state.bytes;
            view.originalRenderBools=state.bools;
            view.originalRenderDoubles=state.doubles;
            publishDxfRendering(*reader,*iface,view,data,raw,selected,
                [&](){iface->addRenderSettings(data);});
            return true;
        }
        if (code == 102 ? !captureAndParseRawDxfGroup(raw, code, data)
                        : !(captureRawGroup(raw, code, true)
                            && decoder.parseCode(code, reader)))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processSection() {
    DRW_DBG("dxfRW::processSection");
    int code;
    DRW_Section data;
    if (dxfKeywordEquals(nextentity, "SECTIONSETTINGS")
        || dxfKeywordEquals(nextentity, "ACDBSECTIONSETTINGS")
        || dxfKeywordEquals(nextentity, "SECTION_SETTINGS"))
        data.m_kind = DRW_Section::Settings;
    else
        data.m_kind = DRW_Section::Manager;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    const auto validSection = [&data]() {
        if (data.m_kind == DRW_Section::Manager) {
            return data.m_sectionCount >= 0
                && data.m_sectionCount <= DRW_Section::kMaxSectionCount
                && data.m_sectionHandles.size()
                    == static_cast<std::size_t>(data.m_sectionCount);
        }
        // Legacy flat SECTIONSETTINGS records reuse the same scalar codes
        // without nested type markers, so their populated typeCount field is
        // ambiguous and must remain tolerant. A negative count is unambiguously
        // malformed even when no nested records were present.
        if (data.m_types.empty())
            return data.m_typeCount >= 0;
        if (data.m_typeCount < 0
            || data.m_typeCount > DRW_Section::kMaxSectionTypeCount
            || data.m_types.size()
                != static_cast<std::size_t>(data.m_typeCount))
            return false;
        for (const DRW_SectionTypeSettings& type : data.m_types) {
            if (type.m_numSources < 0
                || type.m_numSources > DRW_Section::kMaxSectionSourceCount
                || type.m_sourceHandles.size()
                    != static_cast<std::size_t>(type.m_numSources)
                || type.m_numGeometrySettings < 0
                || type.m_numGeometrySettings
                    > DRW_Section::kMaxSectionGeometryCount
                || type.m_geometry.size()
                    != static_cast<std::size_t>(type.m_numGeometrySettings))
                return false;
        }
        return true;
    };
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!validSection())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addSection(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processBreakPointRef() {
    DRW_DBG("dxfRW::processBreakPointRef");
    int code;
    DRW_BreakPointRef ref;
    DRW_RawDxfObject raw;       //data-only type: also preserved for DXF re-emit
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addBreakPointRef(ref);
            iface->addRawDxfObject(raw);  // else dropped on DXF->DXF (no typed writer)
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, ref))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processUnderlayDefinition() {
    DRW_DBG("dxfRW::processUnderlayDefinition");
    int code;
    DRW_UnderlayDefinition definition;
    if (dxfKeywordEquals(nextentity, "DGNDEFINITION")
        || dxfKeywordEquals(nextentity, "ACDBDGNDEFINITION"))
        definition.kind = DRW_UnderlayDefinition::DGN;
    else if (dxfKeywordEquals(nextentity, "DWFDEFINITION")
             || dxfKeywordEquals(nextentity, "ACDBDWFDEFINITION"))
        definition.kind = DRW_UnderlayDefinition::DWF;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->linkUnderlay(&definition);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, definition))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processImageDef() {
    DRW_DBG("dxfRW::processImageDef");
    int code;
    DRW_ImageDef img;
    auto* sourceHandler = dynamic_cast<DRW_DxfRasterSourceHandler*>(iface);
    const bool captureSource = sourceHandler && sourceHandler->wantsDxfImageDefSource();
    DRW_RawDxfObject raw;
    if (captureSource && !copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (captureSource) {
                try {
                    const DRW_ImageDef original(img);
                    iface->linkImage(&img);
                    sourceHandler->addDxfImageDefSource(original, raw);
                } catch (...) {
                    return setError(DRW::BAD_READ_OBJECTS);
                }
            } else {
                iface->linkImage(&img);
            }
            return true;  //found new entity or ENDSEC, terminate
        }

        if (captureSource ? !captureAndParseRawDxfGroup(raw, code, img)
                          : !img.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processPlotSettings() {
    DRW_DBG("dxfRW::processPlotSettings");
    int code;
    DRW_PlotSettings ps;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addPlotSettings(&ps);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!ps.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processGroup() {
    DRW_DBG("dxfRW::processGroup");
    int code;
    DRW_Group group;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addGroup(group);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!group.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processLightList() {
    DRW_DBG("dxfRW::processLightList");
    int code;
    DRW_LightList lightList;
    DRW_RawDxfObject raw;
    bool inLightListSubclass = false;
    bool sawLightReference = false;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (lightList.m_dxfPendingLightHandle != 0u
                || (sawLightReference && (raw.handle == 0u || lightList.handle != raw.handle
                    || lightList.m_dxfSeen90 != 2u
                    || lightList.m_lightCount != lightList.m_lights.size())))
                return setError(DRW::BAD_CODE_PARSED);
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addLightList(lightList);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (code == 100) {
            if (lightList.m_dxfPendingLightHandle != 0u)
                return setError(DRW::BAD_CODE_PARSED);
            inLightListSubclass = reader->getStringView() == "AcDbLightList";
        }
        if (code == 1 && inLightListSubclass
            && lightList.m_dxfPendingLightHandle == 0u)
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 5 && inLightListSubclass
            && (lightList.m_dxfPendingLightHandle != 0u
                || !reader->isValidHandleString() || reader->getHandleString() == 0u))
            return setError(DRW::BAD_CODE_PARSED);
        const bool parsed = code == 5 && inLightListSubclass
            ? captureRawGroup(raw, code, /*validateHandles=*/true, /*selfHandle=*/false)
                && lightList.parseCode(code, reader)
            : captureAndParseRawDxfGroup(raw, code, lightList);
        if (!parsed)
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 5 && inLightListSubclass)
            sawLightReference = true;
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processLayerFilter() {
    DRW_DBG("dxfRW::processLayerFilter");
    int code;
    DRW_LayerFilter layerFilter;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addLayerFilter(layerFilter);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, layerFilter))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processDataLink() {
    DRW_DBG("dxfRW::processDataLink");
    int code;
    DRW_DataLink dataLink;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            publishDxfResource(*reader,*iface,4u,dataLink,raw,true,true,[&](){iface->addDataLink(dataLink);});
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, dataLink))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processIndex() {
    DRW_DBG("dxfRW::processIndex");
    int code;
    DRW_Index index;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addIndex(index);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, index))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processLayerIndex() {
    DRW_DBG("dxfRW::processLayerIndex");
    int code;
    DRW_LayerIndex index;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!index.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addLayerIndex(index);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, index))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processSpatialIndex() {
    DRW_DBG("dxfRW::processSpatialIndex");
    int code;
    DRW_SpatialIndex index;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addSpatialIndex(index);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, index))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processIDBuffer() {
    return processRawCapturedObject<DRW_IDBuffer>(
        "dxfRW::processIDBuffer", [this](DRW_IDBuffer& data) { iface->addIDBuffer(data); });
}

bool dxfRW::processGeoMapImage() {
    DRW_DBG("dxfRW::processGeoMapImage");
    int code;
    DRW_GeoMapImage geoMapImage;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addGeoMapImage(geoMapImage);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureAndParseRawDxfGroup(raw, code, geoMapImage))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

namespace {
bool isRootDictionary(const DRW_RawDxfObject &raw, bool firstInObjects){
    if (raw.handle == 0xCu || raw.handle == 0xDu)
        return true;
    return firstInObjects && raw.parentHandle == 0;
}
}

bool dxfRW::processDictionary() {
    DRW_DBG("dxfRW::processDictionary");
    int code;
    DRW_Dictionary dict;
    bool inDictionarySubclass = false;
    bool pendingEntryName = false;
    auto* rootSourceHandler=dynamic_cast<DRW_DxfRootDictionarySourceHandler*>(iface);
    const bool captureRootSource=!m_objectsRootPositionPassed && rootSourceHandler
        && rootSourceHandler->wantsDxfRootDictionarySource();
    auto* dictionarySourceHandler=dynamic_cast<DRW_DxfDictionarySourceHandler*>(iface);
    const bool captureDictionarySource=m_objectsRootPositionPassed&&dictionarySourceHandler
        &&dictionarySourceHandler->wantsDxfDictionarySource();
    dxfObjectPhysicalSource::Capture physical(*reader,*iface,captureRootSource||captureDictionarySource,nextentity);
    // Route non-root named dictionaries through the raw net so they round-trip
    // DXF->DXF (re-attached to the regenerated root via setRootDictEntries).
    // The source root is not routed: fixed handles C/D are regenerated, while
    // other handles are suppressed only when this is the first OBJECTS record
    // and its owner value is 0. An absent owner group alone is not enough to
    // classify a later record.
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!dict.hasCompleteDxfEntries())
                return setError(DRW::BAD_CODE_PARSED);
            DRW_DBG(nextentity); DRW_DBG("\n");
            const bool first = !m_objectsRootPositionPassed;
            // DXF defines the Named Object Dictionary by its position as the
            // first OBJECTS record. A nonzero owner there proves that the
            // first dictionary is an owned object instead, so reject before
            // publishing callbacks rather than guessing a later root.
            if (first && raw.parentHandle != 0)
                return setError(DRW::BAD_READ_OBJECTS);
            const bool suppressRaw=isRootDictionary(raw,first);
            if (first) {
                if(captureRootSource) {
                    const DRW_RawDxfObject original=std::move(raw);
                    auto& view=reader->m_structuralPublication;
                    view={2u,2u,dict.currCoordMask,dict.curr!=nullptr,&dict,&original};
                    struct Clear {DxfStructuralPublication& view;~Clear(){view={};}} clear{view};
                    iface->addNamedObjectDictionary(dict);view.phase=1u;
                    rootSourceHandler->addDxfRootDictionarySource(dict,original);
                } else iface->addNamedObjectDictionary(dict);
            } else if(captureDictionarySource) {
                const DRW_RawDxfObject original=std::move(raw);
                auto& view=reader->m_structuralPublication;
                view={3u,2u,dict.currCoordMask,dict.curr!=nullptr,&dict,&original};
                struct Clear {DxfStructuralPublication& view;~Clear(){view={};}} clear{view};
                iface->addDictionary(dict);m_objectsRootPositionPassed=true;
                if(!suppressRaw) {view.phase=3u;view.rawCallbackDelivered=true;iface->addRawDxfObject(original);}
                view.phase=1u;dictionarySourceHandler->addDxfDictionarySource(dict,original);
            } else iface->addDictionary(dict);
            //Skip only the root — the codec regenerates it, and routing it
            //would duplicate the NamedObjectsDictionary / ACAD_GROUP dict.
            m_objectsRootPositionPassed = true;
            if (!suppressRaw&&!captureDictionarySource)
                iface->addRawDxfObject(raw);
            if (first) {
                observeDxfViewStyleRoot(dict);
            } else if (!observeDxfViewStyleDictionary(std::move(dict))) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            flushPendingDxfViewStyleNames(false);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (code == 100)
            inDictionarySubclass = reader->getUtf8String() == "AcDbDictionary";
        if (code == 280 && inDictionarySubclass && !dict.m_entries.empty()) {
            const int hardOwner = reader->getInt32();
            if (pendingEntryName || hardOwner < 0 || hardOwner > 1
                || !captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            dict.hardOwner = hardOwner;
            continue;
        }

        if (!captureAndParseRawDxfGroup(raw, code, dict)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
        if (code == 3)
            pendingEntryName = true;
        else if (code == 350 || code == 360)
            pendingEntryName = false;
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processScale() {
    DRW_DBG("dxfRW::processScale");
    int code;
    DRW_Scale scale;
    DRW_RawDxfObject raw;       //data-only type: also preserved for DXF re-emit
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addScale(scale);
            iface->addRawDxfObject(raw);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!captureAndParseRawDxfGroup(raw, code, scale)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processMLineStyle() {
    DRW_DBG("dxfRW::processMLineStyle");
    int code;
    DRW_MLineStyle style;
    style.resetDxf();
    DRW_RawDxfObject raw;       //data-only type: also preserved for DXF re-emit
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!style.validateDxfRecord())
                return setError(DRW::BAD_READ_OBJECTS);
            iface->addMLineStyle(style);
            iface->addRawDxfObject(raw);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!captureAndParseRawDxfGroup(raw, code, style)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processDictionaryVar() {
    DRW_DBG("dxfRW::processDictionaryVar");
    int code;
    DRW_DictionaryVar var;
    DRW_RawDxfObject raw;       //data-only type: also preserved for DXF re-emit
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addDictionaryVar(var);
            iface->addRawDxfObject(raw);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!captureAndParseRawDxfGroup(raw, code, var)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processXRecord() {
    DRW_DBG("dxfRW::processXRecord");
    int code;
    DRW_XRecord record;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            publishDxfResource(*reader,*iface,3u,record,raw,true,record.hasExactDxfCoordinateTuples(),[&](){iface->addXRecord(record);});
            return true;
        }

        // XRECORD body groups are payload, not the object's common identity.
        // In particular, body 5 and 330 must not register or infer identities.
        if (record.m_dxfBodySeen
                ? !(captureRawGroup(raw, code, /*validateHandles=*/true,
                                    /*selfHandle=*/false, /*commonIdentity=*/false)
                    && record.parseCode(code, reader))
                : !captureAndParseRawDxfGroup(raw, code, record))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processDictionaryWithDefault() {
    DRW_DBG("dxfRW::processDictionaryWithDefault");
    int code;
    DRW_DictionaryWithDefault dict;
    //Same as processDictionary: route non-root WDFLT dicts (e.g. ACAD_PLOTSTYLENAME)
    //through the raw net; its 340 default points at a raw-net-preserved placeholder.
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!dict.hasCompleteDxfPayload())
                return setError(DRW::BAD_CODE_PARSED);
            DRW_DBG(nextentity); DRW_DBG("\n");
            // WDFLT is a separate object kind.  It must not consume the
            // first-regular-DICTIONARY slot used for owner-less root
            // detection; otherwise a WDFLT appearing first would make the
            // actual root look like a named dictionary.
            if (!isRootDictionary(raw, false))
                publishDxfResource(*reader,*iface,9u,dict,raw,true,true,[&](){iface->addDictionaryWithDefault(dict);});
            else
                iface->addDictionaryWithDefault(dict);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!captureAndParseRawDxfGroup(raw, code, dict)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processRasterVariables() {
    DRW_DBG("dxfRW::processRasterVariables");
    int code;
    DRW_RasterVariables rv;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addRasterVariables(rv);
            iface->addRawDxfObject(raw);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!captureAndParseRawDxfGroup(raw, code, rv)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processField() {
    DRW_DBG("dxfRW::processField");
    int code;
    DRW_Field field;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    // read() assigns the façade's version only after processDxf() completes.
    // Use the version already parsed from HEADER so versioned FIELD payload
    // rules are applied while OBJECTS is being decoded.
    dxfField::Decoder decoder(
        field, static_cast<DRW::Version>(reader->getVersion()));
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (!decoder.beforeRecord(code,reader))
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!decoder.finish(reader)
                || !validateCapturedRawDxfObject(raw,binFile,reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            publishDxfResource(*reader,*iface,2u,field,raw,true,decoder.sourceCorePresent(),[&](){iface->addField(field);});
            return true;
        }
        if (code == 102) {
            if (!captureRawDxfApplicationGroup(raw,field))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }
        if (!captureRawGroup(raw,code,/*validateHandles=*/true))
            return setError(DRW::BAD_CODE_PARSED);
        if (code >= 1000 && code <= 1071) {
            if (!field.parseCode(code,reader))
                return setError(DRW::BAD_CODE_PARSED);
        } else {
            dxfField::ReferenceKind reference;
            if (!decoder.parseCode(code,reader,reference))
                return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processFieldList() {
    DRW_DBG("dxfRW::processFieldList");
    int code;
    DRW_FieldList list;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);

    enum class FieldListState {
        Preamble,
        IdSet,
        Complete
    };
    FieldListState state = FieldListState::Preamble;
    bool sawHandle = false;
    bool sawOwner = false;
    bool sawAcDbObject = false;
    bool sawApplicationData = false;
    bool sawCount = false;
    bool sawUnknown = false;
    int fieldCount = -1;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (state != FieldListState::Complete || !sawHandle
                || !sawCount || list.handle == 0 || fieldCount < 0
                || static_cast<std::size_t>(fieldCount)
                    != list.m_fieldHandles.size()
                || !validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            list.setDwgCommonObjectState(
                static_cast<std::int32_t>(list.reactorHandles.size()),
                list.xDictHandle != 0 ? 1 : 0, false);
            iface->addFieldList(list);
            iface->addRawDxfObject(raw);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (code == 102) {
            if (state != FieldListState::Preamble)
                return setError(DRW::BAD_CODE_PARSED);
            if (!captureRawDxfApplicationGroup(raw, list))
                return setError(DRW::BAD_CODE_PARSED);
            sawApplicationData = true;
            continue;
        }
        if (!captureRawGroup(raw, code, /*validateHandles=*/true))
            return setError(DRW::BAD_CODE_PARSED);

        if (code >= 1000 && code <= 1071) {
            if (state != FieldListState::Complete)
                return setError(DRW::BAD_CODE_PARSED);
            if (!list.parseCode(code, reader))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }

        if (100 == code) {
            const std::string_view sub = reader->getStringView();
            if (sub == "AcDbObject" && state == FieldListState::Preamble
                && !sawAcDbObject && !sawApplicationData) {
                sawAcDbObject = true;
                continue;
            }
            if (sub == "AcDbIdSet" && state == FieldListState::Preamble) {
                state = FieldListState::IdSet;
                continue;
            }
            if (sub == "AcDbFieldList" && state == FieldListState::IdSet
                && sawCount
                && static_cast<std::size_t>(fieldCount)
                       == list.m_fieldHandles.size()) {
                state = FieldListState::Complete;
                continue;
            }
            return setError(DRW::BAD_CODE_PARSED);
        }

        if (state == FieldListState::Complete)
            return setError(DRW::BAD_CODE_PARSED);

        if (state == FieldListState::Preamble) {
            if (sawApplicationData && code != 330)
                return setError(DRW::BAD_CODE_PARSED);
            switch (code) {
            case 5:
                if (sawHandle)
                    return setError(DRW::BAD_CODE_PARSED);
                list.handle = reader->getHandleString();
                sawHandle = true;
                break;
            case 330:
                if (sawOwner)
                    return setError(DRW::BAD_CODE_PARSED);
                list.parentHandle = reader->getHandleString();
                sawOwner = true;
                break;
            default:
                return setError(DRW::BAD_CODE_PARSED);
            }
            continue;
        }

        switch (code) {
        case 90:
            if (sawCount || sawUnknown || !list.m_fieldHandles.empty())
                return setError(DRW::BAD_CODE_PARSED);
            fieldCount = reader->getInt32();
            if (fieldCount < 0
                || fieldCount > static_cast<int>(DRW_Field::kMaxItems))
                return setError(DRW::BAD_CODE_PARSED);
            sawCount = true;
            break;
        case 290:
            if (!sawCount || sawUnknown || !list.m_fieldHandles.empty())
                return setError(DRW::BAD_CODE_PARSED);
            list.m_unknown = reader->getInt32();
            if (list.m_unknown != 0 && list.m_unknown != 1)
                return setError(DRW::BAD_CODE_PARSED);
            sawUnknown = true;
            break;
        case 330: {
            const std::uint32_t h = reader->getHandleString();
            if (!sawCount || fieldCount < 0
                || list.m_fieldHandles.size() >= DRW_Field::kMaxItems
                || list.m_fieldHandles.size()
                       >= static_cast<std::size_t>(fieldCount))
                return setError(DRW::BAD_CODE_PARSED);
            list.m_fieldHandles.push_back(h);
            break;
        }
        default:
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processSun() {
    DRW_DBG("dxfRW::processSun");
    int code;
    DRW_Sun sun;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addSun(sun);
            iface->addRawDxfObject(raw);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!captureAndParseRawDxfGroup(raw, code, sun)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processLayout() {
    DRW_DBG("dxfRW::processLayout");
    int code;
    DRW_Layout layout;
    dxfLayout::Decoder decoder(layout);
    auto* sourceHandler=dynamic_cast<DRW_DxfLayoutSourceHandler*>(iface);
    const bool captureSource=sourceHandler&&sourceHandler->wantsDxfLayoutSource();
    DRW_RawDxfObject raw;
    if(captureSource&&!copyRawDxfCarrierName(raw,nextentity))return setError(DRW::BAD_CODE_PARSED);
    if(captureSource){raw.m_version=reader->getSourceVersion();raw.hasRawValues=!binFile;}
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if(captureSource) {
                // The later AcDbLayout 330 is a block pointer, not its owner.
                raw.handle=layout.handle;raw.parentHandle=layout.parentHandle;
                const DRW_RawDxfObject original(std::move(raw));
                struct Publication {
                    DxfLayoutPublication& view;
                    ~Publication(){view={};}
                } publication{reader->layoutPublication()};
                reader->layoutPublication()={1u,&layout,&original};
                sourceHandler->addDxfLayoutSource(layout,original);
                reader->layoutPublication().phase=2u;
                iface->addLayout(layout);
                return true;
            }
            iface->addLayout(layout);
            return true;  //found new entity or ENDSEC, terminate
        }

        if(captureSource?!captureAndParseRawDxfGroup(raw,code,layout):!decoder.parseCode(code,reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processWipeoutVariables() {
    DRW_DBG("dxfRW::processWipeoutVariables");
    int code;
    DRW_WipeoutVariables wv;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            DRW_DBG(nextentity); DRW_DBG("\n");
            iface->addWipeoutVariables(wv);
            iface->addRawDxfObject(raw);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!captureAndParseRawDxfGroup(raw, code, wv)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processTvDeviceProperties() {
    DRW_DBG("dxfRW::processTvDeviceProperties");
    int code;
    DRW_TvDeviceProperties data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);

    int seen90 = 0;
    int seen70 = 0;
    int seenBll = 0;
    int seen40 = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            data.handle = raw.handle;
            data.parentHandle = raw.parentHandle;
            iface->addTvDeviceProperties(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (code == 102) {
            if (!captureRawDxfApplicationGroup(raw, data))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }

        if (!captureRawGroup(raw, code, /*validateHandles=*/true))
            return setError(DRW::BAD_CODE_PARSED);
        switch (code) {
        case 90:
            if (seen90 == 0)
                data.flags = reader->getInt32();
            else if (seen90 == 1)
                data.useLutPalette = reader->getInt32();
            else if (seen90 == 2)
                data.blendingMode = reader->getInt32();
            ++seen90;
            break;
        case 70:
            if (seen70++ == 0)
                data.maxRegenThreads = reader->getInt32();
            break;
        case 160: case 161: case 162: case 163: case 164:
        case 165: case 166: case 167: case 168: case 169:
            if (seenBll == 0)
                data.alternateHighlight = reader->getInt64();
            else if (seenBll == 1)
                data.alternateHighlightColor = reader->getInt64();
            else if (seenBll == 2)
                data.geometryShaderUsage = reader->getInt64();
            ++seenBll;
            break;
        case 40:
            if (seen40 == 0)
                data.antialiasingLevel = reader->getDouble();
            else if (seen40 == 1)
                data.valueBd2 = reader->getDouble();
            ++seen40;
            break;
        default:
            break;
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

bool dxfRW::processCsacDocumentOptions() {
    DRW_DBG("dxfRW::processCsacDocumentOptions");
    int code;
    DRW_CsacDocumentOptions data;
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);

    int seen90 = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (!acceptObjectBoundary(code))
                return setError(DRW::BAD_READ_OBJECTS);
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            data.handle = raw.handle;
            data.parentHandle = raw.parentHandle;
            iface->addCsacDocumentOptions(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (code == 102) {
            if (!captureRawDxfApplicationGroup(raw, data))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }

        if (!captureRawGroup(raw, code, /*validateHandles=*/true))
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 90) {
            if (seen90 == 0)
                data.classVersion = static_cast<std::uint32_t>(
                    reader->getInt32());
            else if (seen90 == 1)
                data.flags = static_cast<std::uint32_t>(reader->getInt32());
            ++seen90;
        }
    }

    return setError(DRW::BAD_READ_OBJECTS);
}

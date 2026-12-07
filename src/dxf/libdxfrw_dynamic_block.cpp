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





bool dxfRW::processDynamicBlockObject() {
    DRW_DBG("dxfRW::processDynamicBlockObject");
    int code;
    DRW_DynamicBlockObject data;
    try {
        DxfReadRetainedLeaseCheckpoint nameCheckpoint(
            data.m_dxfRetainedStringLease);
        if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                                reader->retainedByteBudget(),
                                nextentity.size()))
            return setError(DRW::BAD_CODE_PARSED);
        data.m_recordName = nextentity;
        data.m_kind = DRW_DynamicBlockObject::classify(data.m_recordName);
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
            if (data.m_kind == DRW_DynamicBlockObject::Kind::PurgePreventer
                && data.m_recordName
                    == "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION") {
                bool inPurgeSubclass = false;
                bool sawPurgeSubclass = false;
                bool sawPurgeFlag = false;
                bool completeBody = true;
                for (const DRW_Variant& group : raw.groups) {
                    if (group.code() == 100
                        && group.type() == DRW_Variant::STRING) {
                        const char* marker = group.c_str();
                        if (marker != nullptr
                            && std::string_view(marker)
                                == "AcDbDynamicBlockPurgePreventer") {
                            if (sawPurgeSubclass)
                                completeBody = false;
                            sawPurgeSubclass = true;
                            inPurgeSubclass = true;
                        } else if (inPurgeSubclass) {
                            completeBody = false;
                        }
                        continue;
                    }
                    if (!inPurgeSubclass)
                        continue;
                    if (group.code() != 70 || sawPurgeFlag
                        || group.type() != DRW_Variant::INTEGER
                        || group.i_val() < 0
                        || group.i_val()
                            > std::numeric_limits<std::int16_t>::max()) {
                        completeBody = false;
                        continue;
                    }
                    data.m_purgeFlag = static_cast<std::uint16_t>(
                        group.i_val());
                    sawPurgeFlag = true;
                }
                data.m_bodyFullyDecoded = completeBody
                    && sawPurgeSubclass && sawPurgeFlag;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::EvalExprOnly
                       && data.m_recordName
                           == "ACDB_DYNAMICBLOCKPROXYNODE"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // The AC1024 proxy-node witness has only the EvalExpr DXF
                // subclass.  Keep the typed projection closed to this exact
                // four-group body; future class revisions remain raw-only.
                std::array<const DRW_Variant*, 4> body{};
                std::size_t bodyCount = 0u;
                bool inBody = false;
                bool completeBody = true;
                for (const DRW_Variant& group : raw.groups) {
                    if (!inBody) {
                        if (group.code() != 100
                            || group.type() != DRW_Variant::STRING)
                            continue;
                        const char* marker = group.c_str();
                        if (marker != nullptr
                            && std::string_view(marker) == "AcDbEvalExpr") {
                            inBody = true;
                            body[bodyCount++] = &group;
                        }
                        continue;
                    }
                    if (bodyCount >= body.size()) {
                        completeBody = false;
                        break;
                    }
                    body[bodyCount++] = &group;
                }
                const auto integerGroup = [](const DRW_Variant* group,
                                             int expectedCode,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != expectedCode
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                std::int32_t nodeId = 0;
                std::int32_t major = 0;
                std::int32_t minor = 0;
                completeBody = completeBody && inBody
                    && bodyCount == body.size()
                    && body[0] != nullptr && body[0]->code() == 100
                    && body[0]->type() == DRW_Variant::STRING
                    && body[0]->c_str() != nullptr
                    && std::string_view(body[0]->c_str())
                        == "AcDbEvalExpr"
                    && integerGroup(body[1], 90, nodeId)
                    && integerGroup(body[2], 98, major)
                    && integerGroup(body[3], 99, minor)
                    && nodeId >= 0 && major == 33 && minor == 29;
                if (completeBody) {
                    data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                    data.m_major = static_cast<std::uint32_t>(major);
                    data.m_minor = static_cast<std::uint32_t>(minor);
                    data.m_parentId =
                        std::numeric_limits<std::uint32_t>::max();
                    data.m_valueCode = -9999;
                    data.m_evalExprParsed = true;
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                       && data.m_recordName
                           == "BLOCKPARAMDEPENDENCYBODY"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // AC1024's fixed dependency-body projection is bounded to the
                // exact subclass/group sequence used by the physical witness.
                // Retain any other body shape as raw-only until its fields are
                // established independently.
                static constexpr std::array<int, 7> expectedCodes{{
                    100, 90, 100, 90, 1, 100, 90}};
                static constexpr std::array<std::string_view, 3>
                    expectedSubclasses{{
                        "AcDbAssocDependencyBody",
                        "AcDbImpAssocDimDependencyBodyBase",
                        "AcDbBlockParameterDependencyBody"}};
                std::array<const DRW_Variant*, expectedCodes.size()> body{};
                std::size_t bodyCount = 0u;
                bool inBody = false;
                bool completeBody = true;
                for (const DRW_Variant& group : raw.groups) {
                    if (!inBody) {
                        if (group.code() != 100
                            || group.type() != DRW_Variant::STRING
                            || group.c_str() == nullptr
                            || std::string_view(group.c_str())
                                != expectedSubclasses.front())
                            continue;
                        inBody = true;
                    }
                    if (bodyCount >= body.size()) {
                        completeBody = false;
                        break;
                    }
                    body[bodyCount++] = &group;
                }
                const auto bodyVersion = [](const DRW_Variant* group,
                                           int expectedCode,
                                           std::int32_t& value) {
                    if (group == nullptr || group->code() != expectedCode
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return value >= 0
                        && value <= std::numeric_limits<std::uint16_t>::max();
                };
                std::array<std::int32_t, 3> versions{};
                completeBody = completeBody && inBody
                    && bodyCount == body.size();
                for (std::size_t index = 0u;
                     index < body.size() && completeBody; ++index) {
                    const DRW_Variant* group = body[index];
                    if (group == nullptr
                        || group->code() != expectedCodes[index]) {
                        completeBody = false;
                        break;
                    }
                    if (index == 0u || index == 2u || index == 5u) {
                        const std::size_t subclassIndex = index == 0u ? 0u
                            : index == 2u ? 1u : 2u;
                        completeBody = group->type() == DRW_Variant::STRING
                            && group->c_str() != nullptr
                            && std::string_view(group->c_str())
                                == expectedSubclasses[subclassIndex];
                    } else if (index == 4u) {
                        completeBody = group->type() == DRW_Variant::STRING
                            && group->c_str() != nullptr;
                    } else {
                        const std::size_t versionIndex = index == 1u ? 0u
                            : index == 3u ? 1u : 2u;
                        completeBody = bodyVersion(
                            group, expectedCodes[index],
                            versions[versionIndex]);
                    }
                }
                if (completeBody) {
                    data.m_adbVersion = versions[0];
                    data.m_dimensionBaseVersion = versions[1];
                    data.m_dependencyName = body[4]->c_str();
                    data.m_classVersion = versions[2];
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::BasePointParameter
                       && data.m_recordName == "BLOCKBASEPOINTPARAMETER"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // AC1024's exact base-point subclass chain is retained raw and
                // projected only when every field and scalar domain matches.
                static constexpr std::array<int, 26> expectedCodes{{
                    100, 90, 98, 99, 100, 300, 98, 99, 1071, 100, 280, 281,
                    100, 1010, 1020, 1030, 93, 170, 171, 100, 1011, 1021,
                    1031, 1012, 1022, 1032}};
                static constexpr std::array<std::string_view, 4>
                    expectedSubclasses{{
                        "AcDbEvalExpr", "AcDbBlockElement",
                        "AcDbBlockParameter", "AcDbBlock1PtParameter"}};
                std::array<const DRW_Variant*, expectedCodes.size()> body{};
                std::size_t bodyCount = 0u;
                bool inBody = false;
                bool completeBody = raw.groups.size()
                        == expectedCodes.size() + 2u
                    && raw.groups.size() >= 2u
                    && raw.groups[0].code() == 5
                    && raw.groups[1].code() == 330;
                for (const DRW_Variant& group : raw.groups) {
                    if (!inBody) {
                        if (group.code() != 100
                            || group.type() != DRW_Variant::STRING
                            || group.c_str() == nullptr
                            || std::string_view(group.c_str())
                                != expectedSubclasses[0])
                            continue;
                        inBody = true;
                    }
                    if (bodyCount >= body.size()) {
                        completeBody = false;
                        continue;
                    }
                    body[bodyCount++] = &group;
                }
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto doubleGroup = [](const DRW_Variant* group,
                                            int code, double& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                const auto subclassGroup = [&body](std::size_t index,
                                                   std::string_view value) {
                    const DRW_Variant* group = body[index];
                    return group != nullptr && group->code() == 100
                        && group->type() == DRW_Variant::STRING
                        && group->c_str() != nullptr
                        && std::string_view(group->c_str()) == value;
                };
                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t showProperties = 0;
                std::int32_t chainActions = 0;
                std::int32_t value93 = 0;
                std::int32_t value170 = 0;
                std::int32_t value171 = 0;
                std::array<double, 9> coordinates{};
                const DRW_Variant* elementName = body[5];
                completeBody = completeBody && inBody
                    && bodyCount == body.size()
                    && subclassGroup(0u, expectedSubclasses[0])
                    && integerGroup(body[1], 90, nodeId)
                    && integerGroup(body[2], 98, evalMajor)
                    && integerGroup(body[3], 99, evalMinor)
                    && subclassGroup(4u, expectedSubclasses[1])
                    && elementName != nullptr && elementName->code() == 300
                    && elementName->type() == DRW_Variant::STRING
                    && elementName->c_str() != nullptr
                    && std::string_view(elementName->c_str()) == "Base Point"
                    && integerGroup(body[6], 98, elementMajor)
                    && integerGroup(body[7], 99, elementMinor)
                    && integerGroup(body[8], 1071, eed1071)
                    && subclassGroup(9u, expectedSubclasses[2])
                    && integerGroup(body[10], 280, showProperties)
                    && integerGroup(body[11], 281, chainActions)
                    && subclassGroup(12u, expectedSubclasses[3])
                    && integerGroup(body[16], 93, value93)
                    && integerGroup(body[17], 170, value170)
                    && integerGroup(body[18], 171, value171)
                    && subclassGroup(19u,
                        "AcDbBlockBasepointParameter")
                    && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29
                    && showProperties >= 0 && showProperties <= 1
                    && chainActions >= 0 && chainActions <= 1
                    && value170 >= std::numeric_limits<std::int16_t>::min()
                    && value170 <= std::numeric_limits<std::int16_t>::max()
                    && value171 >= std::numeric_limits<std::int16_t>::min()
                    && value171 <= std::numeric_limits<std::int16_t>::max();
                static constexpr std::array<int, 9> coordinateCodes{{
                    1010, 1020, 1030, 1011, 1021, 1031, 1012, 1022, 1032}};
                static constexpr std::array<std::size_t, 9>
                    coordinateIndexes{{13u, 14u, 15u, 20u, 21u, 22u,
                                       23u, 24u, 25u}};
                for (std::size_t index = 0u;
                     index < coordinateCodes.size() && completeBody; ++index) {
                    completeBody = doubleGroup(
                        body[coordinateIndexes[index]], coordinateCodes[index],
                        coordinates[index]);
                }
                if (completeBody) {
                    const char* name = elementName->c_str();
                    DxfReadRetainedLeaseCheckpoint nameCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), std::strlen(name)))
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementParsed = true;
                        data.m_elementName = name;
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_showProperties = showProperties != 0;
                        data.m_chainActions = chainActions != 0;
                        data.m_defPoint = DRW_Coord(
                            coordinates[0], coordinates[1], coordinates[2]);
                        data.m_parameterValue93 = value93;
                        data.m_parameterValue170 =
                            static_cast<std::int16_t>(value170);
                        data.m_parameterValue171 =
                            static_cast<std::int16_t>(value171);
                        data.m_point = DRW_Coord(
                            coordinates[3], coordinates[4], coordinates[5]);
                        data.m_basePoint = DRW_Coord(
                            coordinates[6], coordinates[7], coordinates[8]);
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    nameCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (reader->getSourceVersion() == DRW::AC1024
                       && (data.m_kind
                               == DRW_DynamicBlockObject::Kind::FlipParameter
                           || data.m_kind
                               == DRW_DynamicBlockObject::Kind::LinearParameter
                           || data.m_kind
                               == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                           || data.m_kind
                               == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter)) {
                // These four AC1024 classes share the exact two-point
                // parameter prefix. Their distinct subclass tails are kept
                // separate so an unknown suffix cannot publish a partial
                // typed body.
                const bool flipParameter = data.m_kind
                    == DRW_DynamicBlockObject::Kind::FlipParameter;
                const bool linearParameter = data.m_kind
                    == DRW_DynamicBlockObject::Kind::LinearParameter;
                const bool horizontalConstraint = data.m_kind
                    == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter;
                const bool verticalConstraint = data.m_kind
                    == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter;
                const bool constraintParameter = horizontalConstraint
                    || verticalConstraint;
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto doubleGroup = [](const DRW_Variant* group,
                                            int code, double& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                const auto stringGroup = [](const DRW_Variant* group,
                                            int code) {
                    return group != nullptr && group->code() == code
                        && group->type() == DRW_Variant::STRING
                        && group->c_str() != nullptr;
                };
                const auto markerGroup = [&stringGroup](
                        const DRW_Variant* group, std::string_view marker) {
                    return stringGroup(group, 100)
                        && std::string_view(group->c_str()) == marker;
                };
                std::size_t cursor = 0u;
                bool headerValid = !raw.groups.empty()
                    && raw.groups.front().code() == 5
                    && raw.groups.front().type() == DRW_Variant::STRING;
                bool sawOwner = false;
                int headerApplicationDepth = 0;
                while (cursor < raw.groups.size() && headerValid) {
                    const DRW_Variant& group = raw.groups[cursor];
                    if (group.code() == 100 && group.type() == DRW_Variant::STRING
                        && group.c_str() != nullptr
                        && std::string_view(group.c_str()) == "AcDbEvalExpr")
                        break;
                    if (group.code() == 102) {
                        headerValid = updateRawDxfApplicationDepth(
                            group, headerApplicationDepth);
                    } else if (group.code() == 330) {
                        if (headerApplicationDepth == 0) {
                            headerValid = !sawOwner;
                            sawOwner = true;
                        }
                    } else if (group.code() == 5) {
                        headerValid = cursor == 0u;
                    } else {
                        headerValid = false;
                    }
                    ++cursor;
                }
                const auto takeGroup = [&raw, &cursor](int code)
                        -> const DRW_Variant* {
                    if (cursor >= raw.groups.size())
                        return nullptr;
                    const DRW_Variant* group = &raw.groups[cursor++];
                    return group->code() == code ? group : nullptr;
                };
                const auto takeInteger = [&](int code,
                                             std::int32_t& value) {
                    return integerGroup(takeGroup(code), code, value);
                };
                const auto takeDouble = [&](int code, double& value) {
                    return doubleGroup(takeGroup(code), code, value);
                };
                const auto takeString = [&](int code,
                                            std::string_view& value) {
                    const DRW_Variant* group = takeGroup(code);
                    if (!stringGroup(group, code))
                        return false;
                    value = group->c_str();
                    return true;
                };
                const auto takeMarker = [&](std::string_view marker) {
                    return markerGroup(takeGroup(100), marker);
                };
                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t showProperties = 0;
                std::int32_t chainActions = 0;
                std::int32_t stateCount = 0;
                std::int32_t baseLocation = 0;
                std::array<double, 6> points{};
                std::array<std::int32_t, 4> propertyStates{};
                std::array<std::vector<std::int32_t>, 4> propertyCodes;
                std::array<std::vector<std::string_view>, 4> propertyNames;
                std::string_view elementName;
                bool completeBody = headerValid && sawOwner
                    && headerApplicationDepth == 0
                    && takeMarker("AcDbEvalExpr")
                    && takeInteger(90, nodeId)
                    && takeInteger(98, evalMajor)
                    && takeInteger(99, evalMinor)
                    && takeMarker("AcDbBlockElement")
                    && takeString(300, elementName)
                    && takeInteger(98, elementMajor)
                    && takeInteger(99, elementMinor)
                    && takeInteger(1071, eed1071)
                    && takeMarker("AcDbBlockParameter")
                    && takeInteger(280, showProperties)
                    && takeInteger(281, chainActions)
                    && takeMarker("AcDbBlock2PtParameter")
                    && takeDouble(1010, points[0])
                    && takeDouble(1020, points[1])
                    && takeDouble(1030, points[2])
                    && takeDouble(1011, points[3])
                    && takeDouble(1021, points[4])
                    && takeDouble(1031, points[5])
                    && takeInteger(170, stateCount)
                    && stateCount == 4;
                for (std::size_t index = 0u;
                     index < propertyStates.size() && completeBody; ++index)
                    completeBody = takeInteger(91, propertyStates[index]);
                for (std::size_t property = 0u;
                     property < propertyCodes.size() && completeBody;
                     ++property) {
                    std::int32_t count = 0;
                    completeBody = takeInteger(
                        171 + static_cast<int>(property), count)
                        && count >= 0
                        && count <= std::numeric_limits<std::int16_t>::max();
                    const std::size_t reserved =
                        propertyCodes.size() - property - 1u + 1u;
                    if (!completeBody || cursor > raw.groups.size()
                        || raw.groups.size() - cursor < reserved
                        || static_cast<std::size_t>(count)
                            > (raw.groups.size() - cursor - reserved) / 2u) {
                        completeBody = false;
                        break;
                    }
                    try {
                        propertyCodes[property].reserve(
                            static_cast<std::size_t>(count));
                        propertyNames[property].reserve(
                            static_cast<std::size_t>(count));
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    for (std::int32_t index = 0;
                         index < count && completeBody; ++index) {
                        std::int32_t connection = 0;
                        std::string_view name;
                        completeBody = takeInteger(
                                92 + static_cast<int>(property), connection)
                            && takeString(
                                301 + static_cast<int>(property), name);
                        if (completeBody) {
                            propertyCodes[property].push_back(connection);
                            propertyNames[property].push_back(name);
                        }
                    }
                }
                completeBody = completeBody && takeInteger(177, baseLocation)
                    && baseLocation
                        >= std::numeric_limits<std::int16_t>::min()
                    && baseLocation
                        <= std::numeric_limits<std::int16_t>::max();
                std::string_view flipCaption;
                std::string_view flipDescription;
                std::string_view flipBaseState;
                std::string_view flipFlippedState;
                std::string_view flipTooltip;
                std::string_view linearName;
                std::string_view linearDescription;
                std::string_view valueDescription;
                std::string_view constraintName;
                std::string_view constraintDescription;
                std::string_view constraintValueDescription;
                std::array<double, 3> flipCaptionLocation{};
                std::array<double, 3> linearSetValues{};
                std::array<double, 3> constraintSetValues{};
                std::vector<double> linearValues;
                std::vector<double> constraintValues;
                std::int32_t flipValue96 = 0;
                std::int32_t linearFlags = 0;
                std::int32_t linearCount = 0;
                std::int32_t constraintFlags = 0;
                std::int32_t constraintCount = 0;
                double linearDistance = 0.0;
                double constraintValue = 0.0;
                std::uint32_t constraintDependency = 0u;
                if (completeBody && flipParameter) {
                    completeBody = takeMarker("AcDbBlockFlipParameter")
                        && takeString(305, flipCaption)
                        && takeString(306, flipDescription)
                        && takeString(307, flipBaseState)
                        && takeString(308, flipFlippedState)
                        && takeDouble(1012, flipCaptionLocation[0])
                        && takeDouble(1022, flipCaptionLocation[1])
                        && takeDouble(1032, flipCaptionLocation[2])
                        && takeInteger(96, flipValue96)
                        && takeString(309, flipTooltip);
                } else if (completeBody && linearParameter) {
                    completeBody = takeMarker("AcDbBlockLinearParameter")
                        && takeString(305, linearName)
                        && takeString(306, linearDescription)
                        && takeDouble(140, linearDistance)
                        && takeString(307, valueDescription)
                        && takeInteger(96, linearFlags)
                        && takeDouble(141, linearSetValues[0])
                        && takeDouble(142, linearSetValues[1])
                        && takeDouble(143, linearSetValues[2])
                        && takeInteger(175, linearCount)
                        && linearCount >= 0
                        && linearCount
                            <= std::numeric_limits<std::int16_t>::max();
                    if (completeBody) {
                        const std::size_t remaining = raw.groups.size() - cursor;
                        if (static_cast<std::size_t>(linearCount) > remaining)
                            completeBody = false;
                    }
                    if (completeBody) {
                        try {
                            linearValues.reserve(
                                static_cast<std::size_t>(linearCount));
                        } catch (...) {
                            return setError(DRW::BAD_CODE_PARSED);
                        }
                        for (std::int32_t index = 0;
                             index < linearCount && completeBody; ++index) {
                            double value = 0.0;
                            completeBody = takeDouble(144, value);
                            if (completeBody)
                                linearValues.push_back(value);
                        }
                    }
                } else if (completeBody && constraintParameter) {
                    completeBody = takeMarker("AcDbBlockConstraintParameter");
                    const DRW_Variant* dependency = completeBody
                        ? takeGroup(330) : nullptr;
                    std::uint64_t parsedDependency = 0u;
                    completeBody = completeBody
                        && stringGroup(dependency, 330)
                        && parseRawDxfHandleLexeme(
                            dependency->c_str(), parsedDependency)
                        && parsedDependency != 0u
                        && parsedDependency <= std::numeric_limits<std::uint32_t>::max()
                        && parsedDependency != DRW::NoHandle;
                    if (completeBody)
                        constraintDependency = static_cast<std::uint32_t>(
                            parsedDependency);
                    completeBody = completeBody
                        && takeMarker("AcDbBlockLinearConstraintParameter")
                        && takeString(305, constraintName)
                        && takeString(306, constraintDescription)
                        && takeDouble(140, constraintValue)
                        && takeString(307, constraintValueDescription)
                        && takeInteger(96, constraintFlags)
                        && takeDouble(128, constraintSetValues[0])
                        && takeDouble(129, constraintSetValues[1])
                        && takeDouble(130, constraintSetValues[2])
                        && takeInteger(175, constraintCount)
                        && constraintCount >= 0
                        && constraintCount
                            <= std::numeric_limits<std::int16_t>::max();
                    if (completeBody) {
                        const std::size_t remaining = raw.groups.size() - cursor;
                        completeBody = remaining
                                >= static_cast<std::size_t>(constraintCount) + 1u;
                    }
                    if (completeBody) {
                        try {
                            constraintValues.reserve(
                                static_cast<std::size_t>(constraintCount));
                        } catch (...) {
                            return setError(DRW::BAD_CODE_PARSED);
                        }
                        for (std::int32_t index = 0;
                             index < constraintCount && completeBody; ++index) {
                            double value = 0.0;
                            completeBody = takeDouble(131, value);
                            if (completeBody)
                                constraintValues.push_back(value);
                        }
                    }
                    completeBody = completeBody
                        && takeMarker(horizontalConstraint
                            ? "AcDbBlockHorizontalConstraintParameter"
                            : "AcDbBlockVerticalConstraintParameter");
                }
                // Any remaining groups must be a supported XDATA suffix.
                // Unlike most object readers, this shell only captures raw
                // groups in its loop, so build the typed EED payload here.
                // DXF point components are three physical groups but one
                // DRW coordinate variant.
                std::vector<std::unique_ptr<DRW_Variant>> parsedExtData;
                const auto appendXdataValue = [&](const DRW_Variant& value) {
                    if (!reader->chargeTypedVariantNode())
                        return false;
                    if (value.type() == DRW_Variant::STRING) {
                        if (value.c_str() == nullptr
                            || !retainDxfReadBytes(
                                data.m_dxfRetainedStringLease,
                                reader->retainedByteBudget(),
                                std::strlen(value.c_str())))
                            return false;
                    } else if (value.type() == DRW_Variant::BINARY) {
                        const std::vector<std::uint8_t>* bytes =
                            value.binary();
                        if (bytes == nullptr
                            || bytes->size()
                                > DRW::kMaxDxfBinaryPayloadBytes
                            || !retainDxfReadBytes(
                                data.m_dxfRetainedStringLease,
                                reader->retainedByteBudget(), bytes->size()))
                            return false;
                    }
                    try {
                        parsedExtData.emplace_back(
                            std::make_unique<DRW_Variant>(value));
                    } catch (...) {
                        return false;
                    }
                    return parsedExtData.size()
                        <= DRW_TableEntry::kMaxExtendedDataItems;
                };
                const auto parseXdataSuffix = [&]() {
                    std::size_t rawIndex = cursor;
                    while (rawIndex < raw.groups.size()) {
                        const DRW_Variant& value = raw.groups[rawIndex];
                        const int code = value.code();
                        if (code < 1000 || code > 1071)
                            return false;
                        if (code >= 1010 && code <= 1013) {
                            if (raw.groups.size() - rawIndex < 3u)
                                return false;
                            const DRW_Variant& y =
                                raw.groups[rawIndex + 1u];
                            const DRW_Variant& z =
                                raw.groups[rawIndex + 2u];
                            if (value.type() != DRW_Variant::DOUBLE
                                || y.code() != code + 10
                                || y.type() != DRW_Variant::DOUBLE
                                || z.code() != code + 20
                                || z.type() != DRW_Variant::DOUBLE
                                || !std::isfinite(value.d_val())
                                || !std::isfinite(y.d_val())
                                || !std::isfinite(z.d_val()))
                                return false;
                            if (!reader->chargeTypedVariantNode())
                                return false;
                            try {
                                parsedExtData.emplace_back(
                                    std::make_unique<DRW_Variant>(code,
                                        DRW_Coord(value.d_val(), y.d_val(),
                                                  z.d_val())));
                            } catch (...) {
                                return false;
                            }
                            rawIndex += 3u;
                            continue;
                        }
                        bool valid = false;
                        switch (code) {
                        case 1000:
                        case 1001:
                        case 1002:
                        case 1003:
                        case 1005:
                            valid = value.type() == DRW_Variant::STRING;
                            break;
                        case 1004:
                            valid = value.type() == DRW_Variant::BINARY
                                || value.type() == DRW_Variant::STRING;
                            break;
                        case 1040:
                        case 1041:
                        case 1042:
                            valid = value.type() == DRW_Variant::DOUBLE
                                && std::isfinite(value.d_val());
                            break;
                        case 1070:
                            valid = value.type() == DRW_Variant::INTEGER;
                            break;
                        case 1071:
                            valid = value.type() == DRW_Variant::INTEGER
                                || value.type() == DRW_Variant::INTEGER64;
                            break;
                        default:
                            break;
                        }
                        if (!valid || !appendXdataValue(value))
                            return false;
                        ++rawIndex;
                    }
                    return true;
                };
                std::size_t eedGroupCount = 0u;
                if (completeBody && cursor < raw.groups.size()) {
                    eedGroupCount = raw.groups.size() - cursor;
                    completeBody = parseXdataSuffix();
                } else if (completeBody && !data.extData.empty()) {
                    completeBody = false;
                }
                completeBody = completeBody && cursor + eedGroupCount
                    == raw.groups.size()
                    && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29
                    && (showProperties == 0 || showProperties == 1)
                    && (chainActions == 0 || chainActions == 1);
                if (completeBody) {
                    std::size_t stringBytes = elementName.size();
                    const auto addStringBytes = [&stringBytes](
                            std::string_view value) {
                        if (value.size()
                            > DRW::kMaxDxfBinaryPayloadBytes - stringBytes)
                            return false;
                        stringBytes += value.size();
                        return true;
                    };
                    bool stringsValid = stringBytes
                        <= DRW::kMaxDxfBinaryPayloadBytes;
                    if (stringsValid) {
                        stringsValid = addStringBytes(flipCaption)
                            && addStringBytes(flipDescription)
                            && addStringBytes(flipBaseState)
                            && addStringBytes(flipFlippedState)
                            && addStringBytes(flipTooltip)
                            && addStringBytes(linearName)
                            && addStringBytes(linearDescription)
                            && addStringBytes(valueDescription)
                            && addStringBytes(constraintName)
                            && addStringBytes(constraintDescription)
                            && addStringBytes(constraintValueDescription);
                    }
                    DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (stringBytes > DRW::kMaxDxfBinaryPayloadBytes
                        || !stringsValid
                        || !retainDxfReadBytes(data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), stringBytes))
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        for (auto& value : parsedExtData) {
                            if (!data.appendExtData(std::move(value)))
                                return setError(DRW::BAD_CODE_PARSED);
                        }
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementParsed = true;
                        data.m_elementName.assign(
                            elementName.data(), elementName.size());
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_showProperties = showProperties != 0;
                        data.m_chainActions = chainActions != 0;
                        data.m_firstPoint = DRW_Coord(
                            points[0], points[1], points[2]);
                        data.m_secondPoint = DRW_Coord(
                            points[3], points[4], points[5]);
                        data.m_twoPointPropertyCodes = std::move(propertyCodes);
                        for (std::size_t property = 0u;
                             property < propertyNames.size(); ++property) {
                            auto& names = data.m_twoPointPropertyNames[property];
                            names.reserve(propertyNames[property].size());
                            for (const std::string_view value :
                                 propertyNames[property])
                                names.emplace_back(value.data(), value.size());
                        }
                        data.m_propertyStates = propertyStates;
                        data.m_parameterBaseLocation =
                            static_cast<std::int16_t>(baseLocation);
                        if (flipParameter) {
                            data.m_flipCaption.assign(
                                flipCaption.data(), flipCaption.size());
                            data.m_flipDescription.assign(
                                flipDescription.data(), flipDescription.size());
                            data.m_flipBaseStateName.assign(
                                flipBaseState.data(), flipBaseState.size());
                            data.m_flipFlippedStateName.assign(
                                flipFlippedState.data(), flipFlippedState.size());
                            data.m_flipCaptionLocation = DRW_Coord(
                                flipCaptionLocation[0], flipCaptionLocation[1],
                                flipCaptionLocation[2]);
                            data.m_flipTooltip.assign(
                                flipTooltip.data(), flipTooltip.size());
                            data.m_flipValue96 = flipValue96;
                        } else if (linearParameter) {
                            data.m_linearDistanceName.assign(
                                linearName.data(), linearName.size());
                            data.m_linearDistanceDescription.assign(
                                linearDescription.data(),
                                linearDescription.size());
                            data.m_parameterValueDescription.assign(
                                valueDescription.data(),
                                valueDescription.size());
                            data.m_linearDistance = linearDistance;
                            data.m_linearValue96 = linearFlags;
                            data.m_linearValue141 = linearSetValues[0];
                            data.m_linearValue142 = linearSetValues[1];
                            data.m_linearValue143 = linearSetValues[2];
                            data.m_linearDeclaredValueCount =
                                static_cast<std::uint16_t>(linearCount);
                            data.m_linearValues = std::move(linearValues);
                        } else {
                            data.m_constraintDependencyHandle =
                                constraintDependency;
                            data.m_constraintExpressionName.assign(
                                constraintName.data(), constraintName.size());
                            data.m_constraintExpressionDescription.assign(
                                constraintDescription.data(),
                                constraintDescription.size());
                            data.m_parameterValueDescription.assign(
                                constraintValueDescription.data(),
                                constraintValueDescription.size());
                            data.m_constraintValue = constraintValue;
                            data.m_constraintValueSetFlags = constraintFlags;
                            data.m_constraintMinimum = constraintSetValues[0];
                            data.m_constraintMaximum = constraintSetValues[1];
                            data.m_constraintIncrement = constraintSetValues[2];
                            data.m_constraintDeclaredValueCount =
                                static_cast<std::uint16_t>(constraintCount);
                            data.m_constraintValues =
                                std::move(constraintValues);
                        }
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    fieldCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::AlignmentParameter
                       && data.m_recordName == "BLOCKALIGNMENTPARAMETER"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // The AC1024 DXF layout comes from AcDbBlock2PtParameter:
                // four property-state values, then four independently
                // counted code/name connection lists, followed by the
                // alignment-specific flag. Unknown tails stay raw-only.
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto doubleGroup = [](const DRW_Variant* group,
                                            int code, double& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                const auto stringGroup = [](const DRW_Variant* group,
                                            int code) {
                    return group != nullptr && group->code() == code
                        && group->type() == DRW_Variant::STRING
                        && group->c_str() != nullptr;
                };
                const auto markerGroup = [&stringGroup](
                        const DRW_Variant* group, std::string_view marker) {
                    return stringGroup(group, 100)
                        && std::string_view(group->c_str()) == marker;
                };
                std::size_t cursor = 2u;
                const auto takeGroup = [&raw, &cursor](int code)
                        -> const DRW_Variant* {
                    if (cursor >= raw.groups.size())
                        return nullptr;
                    const DRW_Variant* group = &raw.groups[cursor++];
                    return group->code() == code ? group : nullptr;
                };
                const auto takeInteger = [&](int code,
                                             std::int32_t& value) {
                    return integerGroup(takeGroup(code), code, value);
                };
                const auto takeDouble = [&](int code, double& value) {
                    return doubleGroup(takeGroup(code), code, value);
                };
                const auto takeMarker = [&](std::string_view marker) {
                    return markerGroup(takeGroup(100), marker);
                };
                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t showProperties = 0;
                std::int32_t chainActions = 0;
                std::int32_t propertyStateCount = 0;
                std::int32_t baseLocation = 0;
                std::int32_t alignPerpendicular = 0;
                std::array<double, 6> coordinates{};
                std::array<std::int32_t, 4> propertyStates{};
                std::array<std::vector<std::int32_t>, 4> propertyCodes;
                std::array<std::vector<std::string_view>, 4> propertyNames;
                const DRW_Variant* elementName = nullptr;
                bool completeBody = raw.groups.size() >= 33u
                    && raw.groups[0].code() == 5
                    && raw.groups[1].code() == 330
                    && raw.groups[0].type() == DRW_Variant::STRING
                    && raw.groups[1].type() == DRW_Variant::STRING
                    && takeMarker("AcDbEvalExpr")
                    && takeInteger(90, nodeId)
                    && takeInteger(98, evalMajor)
                    && takeInteger(99, evalMinor)
                    && takeMarker("AcDbBlockElement");
                elementName = completeBody ? takeGroup(300) : nullptr;
                completeBody = completeBody
                    && stringGroup(elementName, 300)
                    && takeInteger(98, elementMajor)
                    && takeInteger(99, elementMinor)
                    && takeInteger(1071, eed1071)
                    && takeMarker("AcDbBlockParameter")
                    && takeInteger(280, showProperties)
                    && takeInteger(281, chainActions)
                    && takeMarker("AcDbBlock2PtParameter")
                    && takeDouble(1010, coordinates[0])
                    && takeDouble(1020, coordinates[1])
                    && takeDouble(1030, coordinates[2])
                    && takeDouble(1011, coordinates[3])
                    && takeDouble(1021, coordinates[4])
                    && takeDouble(1031, coordinates[5])
                    && takeInteger(170, propertyStateCount)
                    && propertyStateCount == 4;
                for (std::size_t index = 0u;
                     index < propertyStates.size() && completeBody; ++index) {
                    completeBody = takeInteger(91, propertyStates[index]);
                }
                for (std::size_t property = 0u;
                     property < propertyCodes.size() && completeBody;
                     ++property) {
                    std::int32_t connectionCount = 0;
                    const int countCode = 171 + static_cast<int>(property);
                    completeBody = takeInteger(countCode, connectionCount)
                        && connectionCount >= 0
                        && connectionCount
                            <= std::numeric_limits<std::int16_t>::max();
                    if (!completeBody)
                        break;
                    const std::size_t reservedGroups =
                        propertyCodes.size() - property - 1u + 3u;
                    if (cursor > raw.groups.size()
                        || raw.groups.size() - cursor < reservedGroups
                        || static_cast<std::size_t>(connectionCount)
                            > (raw.groups.size() - cursor - reservedGroups)
                                / 2u) {
                        completeBody = false;
                        break;
                    }
                    try {
                        propertyCodes[property].reserve(
                            static_cast<std::size_t>(connectionCount));
                        propertyNames[property].reserve(
                            static_cast<std::size_t>(connectionCount));
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    const int connectionCode =
                        92 + static_cast<int>(property);
                    const int connectionNameCode =
                        301 + static_cast<int>(property);
                    for (std::int32_t connection = 0;
                         connection < connectionCount && completeBody;
                         ++connection) {
                        std::int32_t codeValue = 0;
                        const DRW_Variant* nameValue = nullptr;
                        completeBody = takeInteger(connectionCode, codeValue);
                        nameValue = completeBody
                            ? takeGroup(connectionNameCode) : nullptr;
                        completeBody = completeBody
                            && stringGroup(nameValue, connectionNameCode);
                        if (completeBody) {
                            propertyCodes[property].push_back(codeValue);
                            propertyNames[property].emplace_back(
                                nameValue->c_str());
                        }
                    }
                }
                completeBody = completeBody
                    && takeInteger(177, baseLocation)
                    && baseLocation
                        >= std::numeric_limits<std::int16_t>::min()
                    && baseLocation
                        <= std::numeric_limits<std::int16_t>::max()
                    && takeMarker("AcDbBlockAlignmentParameter")
                    && takeInteger(280, alignPerpendicular)
                    && (alignPerpendicular == 0 || alignPerpendicular == 1)
                    && cursor == raw.groups.size()
                    && nodeId >= 0
                    && nodeId <= std::numeric_limits<std::int32_t>::max()
                    && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29
                    && (showProperties == 0 || showProperties == 1)
                    && (chainActions == 0 || chainActions == 1);
                if (completeBody) {
                    const char* name = elementName->c_str();
                    DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), std::strlen(name)))
                        return setError(DRW::BAD_CODE_PARSED);
                    for (const auto& property : propertyNames) {
                        for (const std::string_view value : property) {
                            if (!retainDxfReadBytes(
                                    data.m_dxfRetainedStringLease,
                                    reader->retainedByteBudget(),
                                    value.size()))
                                return setError(DRW::BAD_CODE_PARSED);
                        }
                    }
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementParsed = true;
                        data.m_elementName = name;
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_showProperties = showProperties != 0;
                        data.m_chainActions = chainActions != 0;
                        data.m_firstPoint = DRW_Coord(
                            coordinates[0], coordinates[1], coordinates[2]);
                        data.m_secondPoint = DRW_Coord(
                            coordinates[3], coordinates[4], coordinates[5]);
                        data.m_twoPointPropertyCodes =
                            std::move(propertyCodes);
                        for (std::size_t property = 0u;
                             property < propertyNames.size(); ++property) {
                            auto& names = data.m_twoPointPropertyNames[property];
                            names.reserve(propertyNames[property].size());
                            for (const std::string_view value :
                                 propertyNames[property])
                                names.emplace_back(value.data(), value.size());
                        }
                        data.m_propertyStates = propertyStates;
                        data.m_parameterBaseLocation =
                            static_cast<std::int16_t>(baseLocation);
                        data.m_alignPerpendicular = alignPerpendicular != 0;
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    fieldCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if ((data.m_kind
                            == DRW_DynamicBlockObject::Kind::MoveAction
                        || data.m_kind
                            == DRW_DynamicBlockObject::Kind::ScaleAction
                        || data.m_kind
                            == DRW_DynamicBlockObject::Kind::StretchAction)
                       && reader->getSourceVersion() == DRW::AC1024) {
                // AC1024 action subclasses share the exact EvalExpr,
                // BlockElement, and BlockAction prefix. Their tails are
                // admitted independently because their connection ordering,
                // counts, and reference roles differ.
                const bool moveAction = data.m_kind
                    == DRW_DynamicBlockObject::Kind::MoveAction
                    && data.m_recordName == "BLOCKMOVEACTION";
                const bool scaleAction = data.m_kind
                    == DRW_DynamicBlockObject::Kind::ScaleAction
                    && data.m_recordName == "BLOCKSCALEACTION";
                const bool stretchAction = data.m_kind
                    == DRW_DynamicBlockObject::Kind::StretchAction
                    && data.m_recordName == "BLOCKSTRETCHACTION";
                const std::size_t tailAfterMarker = moveAction ? 7u
                    : scaleAction ? 18u : 10u;
                const std::size_t minimumGroups = 18u + tailAfterMarker;
                std::size_t cursor = 2u;
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto doubleGroup = [](const DRW_Variant* group,
                                            int code, double& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                const auto stringGroup = [](const DRW_Variant* group,
                                            int code,
                                            std::string_view& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::STRING
                        || group->c_str() == nullptr)
                        return false;
                    value = group->c_str();
                    return true;
                };
                const auto markerGroup = [&stringGroup](
                        const DRW_Variant* group, std::string_view marker) {
                    std::string_view value;
                    return stringGroup(group, 100, value)
                        && value == marker;
                };
                const auto takeGroup = [&raw, &cursor](int code)
                        -> const DRW_Variant* {
                    if (cursor >= raw.groups.size())
                        return nullptr;
                    const DRW_Variant* group = &raw.groups[cursor++];
                    return group->code() == code ? group : nullptr;
                };
                const auto hasRoom = [&raw, &cursor](std::size_t count,
                                                     std::size_t reserved) {
                    return cursor <= raw.groups.size()
                        && reserved <= raw.groups.size() - cursor
                        && count <= raw.groups.size() - cursor - reserved;
                };
                const auto reserveVector = [](auto& values,
                                              std::size_t count) {
                    try {
                        values.reserve(count);
                        return true;
                    } catch (...) {
                        return false;
                    }
                };
                const auto takeInteger = [&](int code,
                                             std::int32_t& value) {
                    return integerGroup(takeGroup(code), code, value);
                };
                const auto takeDouble = [&](int code, double& value) {
                    return doubleGroup(takeGroup(code), code, value);
                };
                const auto takeString = [&](int code,
                                            std::string_view& value) {
                    return stringGroup(takeGroup(code), code, value);
                };
                const auto takeMarker = [&](std::string_view marker) {
                    return markerGroup(takeGroup(100), marker);
                };
                const auto takeHandle = [&](int code,
                                            std::uint32_t& value) {
                    std::string_view text;
                    std::uint64_t handle = 0u;
                    if (!takeString(code, text)
                        || !parseRawDxfHandleLexeme(text, handle)
                        || handle == 0u
                        || handle > std::numeric_limits<std::uint32_t>::max())
                        return false;
                    value = static_cast<std::uint32_t>(handle);
                    return true;
                };
                const auto readCount = [&](int code, std::int32_t& value) {
                    return takeInteger(code, value) && value >= 0
                        && value <= std::numeric_limits<std::int16_t>::max();
                };

                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t actionCount = 0;
                std::int32_t dependencyCount = 0;
                std::array<double, 3> displayLocation{};
                std::vector<std::int32_t> actionIndexes;
                std::vector<std::uint32_t> dependencyHandles;
                std::array<std::int32_t, 2> connectionCodes{};
                std::array<std::string_view, 2> connectionNames{};
                std::array<std::int32_t, 2> baseConnectionCodes{};
                std::array<std::string_view, 2> baseConnectionNames{};
                std::array<std::int32_t, 3> scaleConnectionCodes{};
                std::array<std::string_view, 3> scaleConnectionNames{};
                std::array<double, 3> scaleOffset{};
                std::array<double, 3> scaleBasePoint{};
                std::int32_t scaleDependent = 0;
                std::int32_t stretchPointCount = 0;
                std::vector<DRW_Coord> stretchPoints;
                std::int32_t handleReferenceCount = 0;
                std::vector<std::uint32_t> handleReferenceHandles;
                std::vector<std::int32_t> handleReferenceIndexCounts;
                std::vector<std::vector<std::int32_t>>
                    handleReferenceIndexes;
                std::int32_t codeReferenceCount = 0;
                std::vector<std::int32_t> codeReferenceCodes;
                std::vector<std::int32_t> codeReferenceIndexCounts;
                std::vector<std::vector<std::int32_t>>
                    codeReferenceIndexes;
                std::array<double, 2> actionOffsets{};
                std::int32_t actionXYType = 0;
                std::string_view elementName;
                bool completeBody = (moveAction || scaleAction || stretchAction)
                    && raw.groups.size() >= minimumGroups
                    && raw.groups[0].code() == 5
                    && raw.groups[1].code() == 330
                    && raw.groups[0].type() == DRW_Variant::STRING
                    && raw.groups[1].type() == DRW_Variant::STRING
                    && takeMarker("AcDbEvalExpr")
                    && takeInteger(90, nodeId)
                    && takeInteger(98, evalMajor)
                    && takeInteger(99, evalMinor)
                    && takeMarker("AcDbBlockElement")
                    && takeString(300, elementName)
                    && takeInteger(98, elementMajor)
                    && takeInteger(99, elementMinor)
                    && takeInteger(1071, eed1071)
                    && takeMarker("AcDbBlockAction")
                    && readCount(70, actionCount)
                    && hasRoom(static_cast<std::size_t>(actionCount),
                        1u + 3u + 1u + tailAfterMarker);
                if (completeBody) {
                    if (!reserveVector(actionIndexes,
                            static_cast<std::size_t>(actionCount)))
                        return setError(DRW::BAD_CODE_PARSED);
                    for (std::int32_t index = 0;
                         index < actionCount && completeBody; ++index) {
                        std::int32_t value = 0;
                        completeBody = takeInteger(91, value);
                        if (completeBody)
                            actionIndexes.push_back(value);
                    }
                }
                completeBody = completeBody
                    && readCount(71, dependencyCount)
                    && hasRoom(static_cast<std::size_t>(dependencyCount),
                        3u + 1u + tailAfterMarker);
                if (completeBody) {
                    if (!reserveVector(dependencyHandles,
                            static_cast<std::size_t>(dependencyCount)))
                        return setError(DRW::BAD_CODE_PARSED);
                    for (std::int32_t index = 0;
                         index < dependencyCount && completeBody; ++index) {
                        std::uint32_t handle = 0u;
                        completeBody = takeHandle(330, handle);
                        if (completeBody)
                            dependencyHandles.push_back(handle);
                    }
                }
                completeBody = completeBody
                    && takeDouble(1010, displayLocation[0])
                    && takeDouble(1020, displayLocation[1])
                    && takeDouble(1030, displayLocation[2]);

                if (completeBody && moveAction) {
                    completeBody = takeMarker("AcDbBlockMoveAction")
                        && takeInteger(92, connectionCodes[0])
                        && takeString(301, connectionNames[0])
                        && takeInteger(93, connectionCodes[1])
                        && takeString(302, connectionNames[1])
                        && takeDouble(140, actionOffsets[0])
                        && takeDouble(141, actionOffsets[1])
                        && takeInteger(280, actionXYType)
                        && actionXYType == 1;
                } else if (completeBody && scaleAction) {
                    completeBody = takeMarker("AcDbBlockActionWithBasePt")
                        && takeInteger(92, baseConnectionCodes[0])
                        && takeInteger(93, baseConnectionCodes[1])
                        && takeString(301, baseConnectionNames[0])
                        && takeString(302, baseConnectionNames[1])
                        && takeDouble(1011, scaleOffset[0])
                        && takeDouble(1021, scaleOffset[1])
                        && takeDouble(1031, scaleOffset[2])
                        && takeInteger(280, scaleDependent)
                        && (scaleDependent == 0 || scaleDependent == 1)
                        && takeDouble(1012, scaleBasePoint[0])
                        && takeDouble(1022, scaleBasePoint[1])
                        && takeDouble(1032, scaleBasePoint[2])
                        && takeMarker("AcDbBlockScaleAction")
                        && takeInteger(94, scaleConnectionCodes[0])
                        && takeInteger(95, scaleConnectionCodes[1])
                        && takeInteger(96, scaleConnectionCodes[2])
                        && takeString(303, scaleConnectionNames[0])
                        && takeString(304, scaleConnectionNames[1])
                        && takeString(305, scaleConnectionNames[2]);
                } else if (completeBody && stretchAction) {
                    completeBody = takeMarker("AcDbBlockStretchAction")
                        && takeInteger(92, connectionCodes[0])
                        && takeString(301, connectionNames[0])
                        && takeInteger(93, connectionCodes[1])
                        && takeString(302, connectionNames[1])
                        && readCount(72, stretchPointCount)
                        && hasRoom(
                            static_cast<std::size_t>(stretchPointCount) * 2u,
                            5u);
                    if (completeBody) {
                        if (!reserveVector(stretchPoints,
                                static_cast<std::size_t>(stretchPointCount)))
                            return setError(DRW::BAD_CODE_PARSED);
                        for (std::int32_t index = 0;
                             index < stretchPointCount && completeBody;
                             ++index) {
                            DRW_Coord point;
                            completeBody = takeDouble(1011, point.x)
                                && takeDouble(1021, point.y);
                            if (completeBody)
                                stretchPoints.push_back(point);
                        }
                    }
                    completeBody = completeBody
                        && readCount(73, handleReferenceCount)
                        && hasRoom(
                            static_cast<std::size_t>(handleReferenceCount) * 2u,
                            4u);
                    if (completeBody) {
                        if (!reserveVector(handleReferenceHandles,
                                static_cast<std::size_t>(handleReferenceCount))
                            || !reserveVector(handleReferenceIndexCounts,
                                static_cast<std::size_t>(handleReferenceCount))
                            || !reserveVector(handleReferenceIndexes,
                                static_cast<std::size_t>(handleReferenceCount)))
                            return setError(DRW::BAD_CODE_PARSED);
                        for (std::int32_t index = 0;
                             index < handleReferenceCount && completeBody;
                             ++index) {
                            std::uint32_t handle = 0u;
                            std::int32_t indexCount = 0;
                            completeBody = takeHandle(331, handle)
                                && readCount(74, indexCount)
                                && hasRoom(
                                    static_cast<std::size_t>(indexCount),
                                    4u);
                            std::vector<std::int32_t> indexes;
                            if (completeBody) {
                                if (!reserveVector(indexes,
                                        static_cast<std::size_t>(indexCount)))
                                    return setError(DRW::BAD_CODE_PARSED);
                                for (std::int32_t item = 0;
                                     item < indexCount && completeBody; ++item) {
                                    std::int32_t value = 0;
                                    completeBody = takeInteger(94, value);
                                    if (completeBody)
                                        indexes.push_back(value);
                                }
                            }
                            if (completeBody) {
                                handleReferenceHandles.push_back(handle);
                                handleReferenceIndexCounts.push_back(
                                    indexCount);
                                handleReferenceIndexes.push_back(
                                    std::move(indexes));
                            }
                        }
                    }
                    completeBody = completeBody
                        && readCount(75, codeReferenceCount)
                        && hasRoom(
                            static_cast<std::size_t>(codeReferenceCount) * 2u,
                            3u);
                    if (completeBody) {
                        if (!reserveVector(codeReferenceCodes,
                                static_cast<std::size_t>(codeReferenceCount))
                            || !reserveVector(codeReferenceIndexCounts,
                                static_cast<std::size_t>(codeReferenceCount))
                            || !reserveVector(codeReferenceIndexes,
                                static_cast<std::size_t>(codeReferenceCount)))
                            return setError(DRW::BAD_CODE_PARSED);
                        for (std::int32_t index = 0;
                             index < codeReferenceCount && completeBody;
                             ++index) {
                            std::int32_t codeValue = 0;
                            std::int32_t indexCount = 0;
                            completeBody = takeInteger(95, codeValue)
                                && readCount(76, indexCount)
                                && hasRoom(
                                    static_cast<std::size_t>(indexCount),
                                    3u);
                            std::vector<std::int32_t> indexes;
                            if (completeBody) {
                                if (!reserveVector(indexes,
                                        static_cast<std::size_t>(indexCount)))
                                    return setError(DRW::BAD_CODE_PARSED);
                                for (std::int32_t item = 0;
                                     item < indexCount && completeBody; ++item) {
                                    std::int32_t value = 0;
                                    completeBody = takeInteger(94, value);
                                    if (completeBody)
                                        indexes.push_back(value);
                                }
                            }
                            if (completeBody) {
                                codeReferenceCodes.push_back(codeValue);
                                codeReferenceIndexCounts.push_back(
                                    indexCount);
                                codeReferenceIndexes.push_back(
                                    std::move(indexes));
                            }
                        }
                    }
                    completeBody = completeBody
                        && takeDouble(140, actionOffsets[0])
                        && takeDouble(141, actionOffsets[1])
                        && takeInteger(280, actionXYType)
                        && actionXYType == 1;
                }
                completeBody = completeBody
                    && cursor == raw.groups.size()
                    && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29;
                if (completeBody) {
                    DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), elementName.size()))
                        return setError(DRW::BAD_CODE_PARSED);
                    const auto retainNames = [&](
                            const auto& names) {
                        for (const std::string_view name : names) {
                            if (!retainDxfReadBytes(
                                    data.m_dxfRetainedStringLease,
                                    reader->retainedByteBudget(), name.size()))
                                return false;
                        }
                        return true;
                    };
                    if ((moveAction || stretchAction)
                            && !retainNames(connectionNames))
                        return setError(DRW::BAD_CODE_PARSED);
                    if (scaleAction
                        && (!retainNames(baseConnectionNames)
                            || !retainNames(scaleConnectionNames)))
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementParsed = true;
                        data.m_elementName.assign(
                            elementName.data(), elementName.size());
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_actionCount = actionCount;
                        data.m_actionIndexes = std::move(actionIndexes);
                        data.m_dependencyCount = dependencyCount;
                        data.m_dependencyHandles =
                            std::move(dependencyHandles);
                        data.m_displayLocation = DRW_Coord(
                            displayLocation[0], displayLocation[1],
                            displayLocation[2]);
                        if (moveAction) {
                            data.m_connectionCodes.assign(
                                connectionCodes.begin(),
                                connectionCodes.end());
                            for (const std::string_view name : connectionNames)
                                data.m_connectionNames.emplace_back(
                                    name.data(), name.size());
                            data.m_actionOffsetX = actionOffsets[0];
                            data.m_actionOffsetY = actionOffsets[1];
                        } else if (scaleAction) {
                            data.m_baseConnectionCodes.assign(
                                baseConnectionCodes.begin(),
                                baseConnectionCodes.end());
                            for (const std::string_view name :
                                 baseConnectionNames)
                                data.m_baseConnectionNames.emplace_back(
                                    name.data(), name.size());
                            data.m_scaleOffset = DRW_Coord(
                                scaleOffset[0], scaleOffset[1],
                                scaleOffset[2]);
                            data.m_scaleDependent = scaleDependent != 0;
                            data.m_scaleBasePoint = DRW_Coord(
                                scaleBasePoint[0], scaleBasePoint[1],
                                scaleBasePoint[2]);
                            data.m_scaleConnectionCodes.assign(
                                scaleConnectionCodes.begin(),
                                scaleConnectionCodes.end());
                            for (const std::string_view name :
                                 scaleConnectionNames)
                                data.m_scaleConnectionNames.emplace_back(
                                    name.data(), name.size());
                        } else {
                            data.m_connectionCodes.assign(
                                connectionCodes.begin(),
                                connectionCodes.end());
                            for (const std::string_view name : connectionNames)
                                data.m_connectionNames.emplace_back(
                                    name.data(), name.size());
                            data.m_stretchPointCount = stretchPointCount;
                            data.m_stretchPoints = std::move(stretchPoints);
                            data.m_handleReferenceCount =
                                handleReferenceCount;
                            data.m_handleReferenceHandles =
                                std::move(handleReferenceHandles);
                            data.m_handleReferenceIndexCounts =
                                std::move(handleReferenceIndexCounts);
                            data.m_handleReferenceIndexes =
                                std::move(handleReferenceIndexes);
                            data.m_codeReferenceCount = codeReferenceCount;
                            data.m_codeReferenceCodes =
                                std::move(codeReferenceCodes);
                            data.m_codeReferenceIndexCounts =
                                std::move(codeReferenceIndexCounts);
                            data.m_codeReferenceIndexes =
                                std::move(codeReferenceIndexes);
                            data.m_actionOffsetX = actionOffsets[0];
                            data.m_actionOffsetY = actionOffsets[1];
                        }
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    fieldCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::FlipAction
                       && data.m_recordName == "BLOCKFLIPACTION"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // AC1024 AcDbBlockAction writes action indexes and dependency
                // handles in separate counted runs, then the four
                // AcDbBlockFlipAction connection points.
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto doubleGroup = [](const DRW_Variant* group,
                                            int code, double& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                const auto stringGroup = [](const DRW_Variant* group,
                                            int code) {
                    return group != nullptr && group->code() == code
                        && group->type() == DRW_Variant::STRING
                        && group->c_str() != nullptr;
                };
                const auto markerGroup = [&stringGroup](
                        const DRW_Variant* group, std::string_view marker) {
                    return stringGroup(group, 100)
                        && std::string_view(group->c_str()) == marker;
                };
                std::size_t cursor = 2u;
                const auto takeGroup = [&raw, &cursor](int code)
                        -> const DRW_Variant* {
                    if (cursor >= raw.groups.size())
                        return nullptr;
                    const DRW_Variant* group = &raw.groups[cursor++];
                    return group->code() == code ? group : nullptr;
                };
                const auto takeInteger = [&](int code,
                                             std::int32_t& value) {
                    return integerGroup(takeGroup(code), code, value);
                };
                const auto takeDouble = [&](int code, double& value) {
                    return doubleGroup(takeGroup(code), code, value);
                };
                const auto takeMarker = [&](std::string_view marker) {
                    return markerGroup(takeGroup(100), marker);
                };
                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t actionCount = 0;
                std::int32_t dependencyCount = 0;
                std::array<double, 3> location{};
                std::array<std::int32_t, 4> connectionCodes{};
                std::array<std::string_view, 4> connectionNames{};
                std::vector<std::int32_t> actionIndexes;
                std::vector<std::uint32_t> dependencyHandles;
                const DRW_Variant* elementName = nullptr;
                bool completeBody = raw.groups.size() >= 26u
                    && raw.groups[0].code() == 5
                    && raw.groups[1].code() == 330
                    && raw.groups[0].type() == DRW_Variant::STRING
                    && raw.groups[1].type() == DRW_Variant::STRING
                    && takeMarker("AcDbEvalExpr")
                    && takeInteger(90, nodeId)
                    && takeInteger(98, evalMajor)
                    && takeInteger(99, evalMinor)
                    && takeMarker("AcDbBlockElement");
                elementName = completeBody ? takeGroup(300) : nullptr;
                completeBody = completeBody
                    && stringGroup(elementName, 300)
                    && takeInteger(98, elementMajor)
                    && takeInteger(99, elementMinor)
                    && takeInteger(1071, eed1071)
                    && takeMarker("AcDbBlockAction")
                    && takeInteger(70, actionCount)
                    && actionCount >= 0
                    && actionCount
                        <= std::numeric_limits<std::int16_t>::max();
                if (completeBody) {
                    const std::size_t reservedGroups =
                        static_cast<std::size_t>(actionCount) + 1u + 3u
                        + 1u + 8u;
                    completeBody = cursor <= raw.groups.size()
                        && raw.groups.size() - cursor >= reservedGroups;
                }
                if (completeBody) {
                    try {
                        actionIndexes.reserve(
                            static_cast<std::size_t>(actionCount));
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    for (std::int32_t index = 0;
                         index < actionCount && completeBody; ++index) {
                        std::int32_t actionIndex = 0;
                        completeBody = takeInteger(91, actionIndex);
                        if (completeBody)
                            actionIndexes.push_back(actionIndex);
                    }
                }
                completeBody = completeBody
                    && takeInteger(71, dependencyCount)
                    && dependencyCount >= 0
                    && dependencyCount
                        <= std::numeric_limits<std::int16_t>::max();
                if (completeBody) {
                    const std::size_t reservedGroups = 3u + 1u + 8u;
                    completeBody = cursor <= raw.groups.size()
                        && raw.groups.size() - cursor >= reservedGroups
                        && static_cast<std::size_t>(dependencyCount)
                            <= raw.groups.size() - cursor - reservedGroups;
                }
                if (completeBody) {
                    try {
                        dependencyHandles.reserve(
                            static_cast<std::size_t>(dependencyCount));
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    for (std::int32_t index = 0;
                         index < dependencyCount && completeBody; ++index) {
                        const DRW_Variant* group = takeGroup(330);
                        std::uint64_t handle = 0u;
                        completeBody = stringGroup(group, 330)
                            && parseRawDxfHandleLexeme(group->c_str(), handle)
                            && handle != 0u
                            && handle <= std::numeric_limits<std::uint32_t>::max()
                            && handle != DRW::NoHandle;
                        if (completeBody)
                            dependencyHandles.push_back(
                                static_cast<std::uint32_t>(handle));
                    }
                }
                completeBody = completeBody
                    && takeDouble(1010, location[0])
                    && takeDouble(1020, location[1])
                    && takeDouble(1030, location[2])
                    && takeMarker("AcDbBlockFlipAction");
                for (std::size_t index = 0u;
                     index < connectionCodes.size() && completeBody; ++index) {
                    completeBody = takeInteger(
                        92 + static_cast<int>(index), connectionCodes[index]);
                }
                for (std::size_t index = 0u;
                     index < connectionNames.size() && completeBody; ++index) {
                    const DRW_Variant* group = takeGroup(
                        301 + static_cast<int>(index));
                    completeBody = stringGroup(
                        group, 301 + static_cast<int>(index));
                    if (completeBody)
                        connectionNames[index] = group->c_str();
                }
                completeBody = completeBody
                    && cursor == raw.groups.size()
                    && nodeId >= 0
                    && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29;
                if (completeBody) {
                    const char* name = elementName->c_str();
                    DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), std::strlen(name)))
                        return setError(DRW::BAD_CODE_PARSED);
                    for (const std::string_view value : connectionNames) {
                        if (!retainDxfReadBytes(
                                data.m_dxfRetainedStringLease,
                                reader->retainedByteBudget(), value.size()))
                            return setError(DRW::BAD_CODE_PARSED);
                    }
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementParsed = true;
                        data.m_elementName = name;
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_actionCount = actionCount;
                        data.m_actionIndexes = std::move(actionIndexes);
                        data.m_dependencyCount = dependencyCount;
                        data.m_dependencyHandles =
                            std::move(dependencyHandles);
                        data.m_displayLocation = DRW_Coord(
                            location[0], location[1], location[2]);
                        data.m_connectionCodes.assign(
                            connectionCodes.begin(), connectionCodes.end());
                        data.m_connectionNames.clear();
                        data.m_connectionNames.reserve(
                            connectionNames.size());
                        for (const std::string_view value : connectionNames)
                            data.m_connectionNames.emplace_back(
                                value.data(), value.size());
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    fieldCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::LookupAction
                       && data.m_recordName == "BLOCKLOOKUPACTION"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // AC1024 DXF stores the lookup expression matrix row-major,
                // followed by one connection/flag record per column.
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto stringGroup = [](const DRW_Variant* group,
                                            int code,
                                            std::string_view& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::STRING
                        || group->c_str() == nullptr)
                        return false;
                    value = group->c_str();
                    return true;
                };
                const auto markerGroup = [&stringGroup](
                        const DRW_Variant* group, std::string_view marker) {
                    std::string_view value;
                    return stringGroup(group, 100, value)
                        && value == marker;
                };
                std::size_t cursor = 2u;
                const auto takeGroup = [&raw, &cursor](int code)
                        -> const DRW_Variant* {
                    if (cursor >= raw.groups.size())
                        return nullptr;
                    const DRW_Variant* group = &raw.groups[cursor++];
                    return group->code() == code ? group : nullptr;
                };
                const auto hasRoom = [&raw, &cursor](std::size_t count,
                                                     std::size_t reserved) {
                    return cursor <= raw.groups.size()
                        && reserved <= raw.groups.size() - cursor
                        && count <= raw.groups.size() - cursor - reserved;
                };
                const auto takeInteger = [&](int code,
                                             std::int32_t& value) {
                    return integerGroup(takeGroup(code), code, value);
                };
                const auto takeString = [&](int code,
                                            std::string_view& value) {
                    return stringGroup(takeGroup(code), code, value);
                };
                const auto takeMarker = [&](std::string_view marker) {
                    return markerGroup(takeGroup(100), marker);
                };
                const auto readCount = [&](int code, std::int32_t& value) {
                    return takeInteger(code, value) && value >= 0;
                };
                const auto takeHandle = [&](int code,
                                            std::uint32_t& value) {
                    std::string_view text;
                    std::uint64_t handle = 0u;
                    if (!takeString(code, text)
                        || !parseRawDxfHandleLexeme(text, handle)
                        || handle == 0u
                        || handle > std::numeric_limits<std::uint32_t>::max()
                        || handle == DRW::NoHandle)
                        return false;
                    value = static_cast<std::uint32_t>(handle);
                    return true;
                };

                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t actionCount = 0;
                std::int32_t dependencyCount = 0;
                std::int32_t rowCount = 0;
                std::int32_t columnCount = 0;
                std::array<double, 3> displayLocation{};
                std::vector<std::int32_t> actionIndexes;
                std::vector<std::uint32_t> dependencyHandles;
                std::vector<std::string_view> expressions;
                std::vector<std::vector<std::int32_t>> connectionCodes;
                std::vector<std::vector<std::string_view>> connectionNames;
                std::vector<bool> entryFlags282;
                std::vector<bool> entryFlags281;
                std::string_view elementName;
                bool completeBody = raw.groups.size() >= 22u
                    && raw.groups[0].code() == 5
                    && raw.groups[1].code() == 330
                    && raw.groups[0].type() == DRW_Variant::STRING
                    && raw.groups[1].type() == DRW_Variant::STRING
                    && takeMarker("AcDbEvalExpr")
                    && takeInteger(90, nodeId)
                    && takeInteger(98, evalMajor)
                    && takeInteger(99, evalMinor)
                    && takeMarker("AcDbBlockElement")
                    && takeString(300, elementName)
                    && takeInteger(98, elementMajor)
                    && takeInteger(99, elementMinor)
                    && takeInteger(1071, eed1071)
                    && takeMarker("AcDbBlockAction")
                    && readCount(70, actionCount)
                    && actionCount
                        <= std::numeric_limits<std::int16_t>::max();
                if (completeBody) {
                    completeBody = hasRoom(
                        static_cast<std::size_t>(actionCount), 9u);
                }
                if (completeBody) {
                    try {
                        actionIndexes.reserve(
                            static_cast<std::size_t>(actionCount));
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    for (std::int32_t index = 0;
                         index < actionCount && completeBody; ++index) {
                        std::int32_t actionIndex = 0;
                        completeBody = takeInteger(91, actionIndex);
                        if (completeBody)
                            actionIndexes.push_back(actionIndex);
                    }
                }
                completeBody = completeBody
                    && readCount(71, dependencyCount)
                    && dependencyCount
                        <= std::numeric_limits<std::int16_t>::max()
                    && hasRoom(
                        static_cast<std::size_t>(dependencyCount), 8u);
                if (completeBody) {
                    try {
                        dependencyHandles.reserve(
                            static_cast<std::size_t>(dependencyCount));
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    for (std::int32_t index = 0;
                         index < dependencyCount && completeBody; ++index) {
                        std::uint32_t handle = 0u;
                        completeBody = takeHandle(330, handle);
                        if (completeBody)
                            dependencyHandles.push_back(handle);
                    }
                }
                const auto takeDouble = [&](int code, double& value) {
                    const DRW_Variant* group = takeGroup(code);
                    if (group == nullptr || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                completeBody = completeBody
                    && takeDouble(1010, displayLocation[0])
                    && takeDouble(1020, displayLocation[1])
                    && takeDouble(1030, displayLocation[2])
                    && takeMarker("AcDbBlockLookupAction")
                    && readCount(92, rowCount)
                    && readCount(93, columnCount);
                std::size_t entryCount = 0u;
                std::size_t metadataGroupCount = 0u;
                if (completeBody) {
                    const std::size_t rows = static_cast<std::size_t>(rowCount);
                    const std::size_t columns =
                        static_cast<std::size_t>(columnCount);
                    completeBody = rows <= DRW::kMaxDxfRawRecordGroups
                        && columns <= DRW::kMaxDxfRawRecordGroups
                        && (rows == 0u
                            || columns
                                <= std::numeric_limits<std::size_t>::max()
                                    / rows);
                    if (completeBody) {
                        entryCount = rows * columns;
                        completeBody = entryCount
                                <= DRW::kMaxDxfRawRecordGroups
                            && columns
                                <= DRW::kMaxDxfRawRecordGroups / 8u;
                    }
                    if (completeBody)
                        metadataGroupCount = columns * 8u;
                    std::string_view emptyGridMarker;
                    completeBody = completeBody
                        && takeString(301, emptyGridMarker)
                        && emptyGridMarker.empty()
                        && hasRoom(entryCount + metadataGroupCount + 1u, 0u);
                }
                if (completeBody) {
                    try {
                        expressions.reserve(entryCount);
                        connectionCodes.reserve(
                            static_cast<std::size_t>(columnCount));
                        connectionNames.reserve(
                            static_cast<std::size_t>(columnCount));
                        entryFlags282.reserve(
                            static_cast<std::size_t>(columnCount));
                        entryFlags281.reserve(
                            static_cast<std::size_t>(columnCount));
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    for (std::size_t index = 0u;
                         index < entryCount && completeBody; ++index) {
                        std::string_view expression;
                        completeBody = takeString(302, expression);
                        if (completeBody)
                            expressions.push_back(expression);
                    }
                    for (std::int32_t column = 0;
                         column < columnCount && completeBody; ++column) {
                        std::string_view emptyMarker;
                        std::vector<std::int32_t> codes;
                        std::vector<std::string_view> names;
                        std::int32_t flag282 = 0;
                        std::int32_t flag281 = 0;
                        try {
                            codes.reserve(3u);
                            names.reserve(2u);
                        } catch (...) {
                            return setError(DRW::BAD_CODE_PARSED);
                        }
                        completeBody = takeString(303, emptyMarker)
                            && emptyMarker.empty();
                        for (const int code : {94, 95, 96}) {
                            std::int32_t value = 0;
                            completeBody = completeBody
                                && takeInteger(code, value);
                            if (completeBody)
                                codes.push_back(value);
                        }
                        completeBody = completeBody
                            && takeInteger(282, flag282)
                            && (flag282 == 0 || flag282 == 1);
                        std::string_view unmatchedName;
                        std::string_view connectionName;
                        completeBody = completeBody
                            && takeString(305, unmatchedName)
                            && takeInteger(281, flag281)
                            && (flag281 == 0 || flag281 == 1)
                            && takeString(304, connectionName);
                        if (completeBody) {
                            names.push_back(unmatchedName);
                            names.push_back(connectionName);
                            connectionCodes.push_back(std::move(codes));
                            connectionNames.push_back(std::move(names));
                            entryFlags282.push_back(flag282 != 0);
                            entryFlags281.push_back(flag281 != 0);
                        }
                    }
                }
                std::int32_t flag280 = 0;
                completeBody = completeBody
                    && takeInteger(280, flag280)
                    && (flag280 == 0 || flag280 == 1)
                    && cursor == raw.groups.size()
                    && nodeId >= 0
                    && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29;
                if (completeBody) {
                    DxfReadRetainedLeaseCheckpoint fieldCheckpoint(
                        data.m_dxfRetainedStringLease);
                    const auto retainName = [&](std::string_view value) {
                        return retainDxfReadBytes(
                            data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), value.size());
                    };
                    bool retained = retainName(elementName);
                    for (const std::string_view expression : expressions)
                        retained = retained && retainName(expression);
                    for (const auto& names : connectionNames) {
                        for (const std::string_view name : names)
                            retained = retained && retainName(name);
                    }
                    if (!retained)
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementParsed = true;
                        data.m_elementName.assign(
                            elementName.data(), elementName.size());
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_actionCount = actionCount;
                        data.m_actionIndexes = std::move(actionIndexes);
                        data.m_dependencyCount = dependencyCount;
                        data.m_dependencyHandles =
                            std::move(dependencyHandles);
                        data.m_displayLocation = DRW_Coord(
                            displayLocation[0], displayLocation[1],
                            displayLocation[2]);
                        data.m_lookupRowCount = rowCount;
                        data.m_lookupColumnCount = columnCount;
                        data.m_lookupExpressions.reserve(expressions.size());
                        for (const std::string_view expression : expressions)
                            data.m_lookupExpressions.emplace_back(
                                expression.data(), expression.size());
                        data.m_lookupConnectionCodes =
                            std::move(connectionCodes);
                        data.m_lookupConnectionNames.resize(
                            connectionNames.size());
                        for (std::size_t column = 0u;
                             column < connectionNames.size(); ++column) {
                            auto& names = data.m_lookupConnectionNames[column];
                            names.reserve(connectionNames[column].size());
                            for (const std::string_view name :
                                 connectionNames[column])
                                names.emplace_back(name.data(), name.size());
                        }
                        data.m_lookupEntryFlags282 =
                            std::move(entryFlags282);
                        data.m_lookupEntryFlags281 =
                            std::move(entryFlags281);
                        data.m_lookupFlag280 = flag280 != 0;
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    fieldCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::GripLocationComponent
                       && data.m_recordName
                           == "BLOCKGRIPLOCATIONCOMPONENT"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // AC1024 sources contain both the absent EvalExpr value
                // sentinel and the code-40 double variant. Preserve their
                // distinct DXF field spans; other value codes stay raw-only.
                std::array<const DRW_Variant*, 10> body{};
                std::size_t bodyCount = 0u;
                bool inBody = false;
                bool completeBody = true;
                for (const DRW_Variant& group : raw.groups) {
                    if (group.code() == 100
                        && group.type() == DRW_Variant::STRING) {
                        const char* marker = group.c_str();
                        const std::string_view name = marker != nullptr
                            ? std::string_view(marker) : std::string_view();
                        if (!inBody) {
                            if (name == "AcDbEvalExpr") {
                                inBody = true;
                                body[bodyCount++] = &group;
                            }
                            continue;
                        }
                        if ((bodyCount == 4u || bodyCount == 7u)
                            && name == "AcDbBlockGripExpr") {
                            body[bodyCount++] = &group;
                            continue;
                        }
                        completeBody = false;
                        continue;
                    }
                    if (!inBody)
                        continue;
                    if (bodyCount >= body.size()) {
                        completeBody = false;
                        continue;
                    }
                    body[bodyCount++] = &group;
                }
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                std::int32_t nodeId = 0;
                std::int32_t major = 0;
                std::int32_t minor = 0;
                std::int32_t valueCode = 0;
                std::int32_t gripType = 0;
                const bool hasValueDouble = bodyCount == body.size();
                const bool hasNoValue = bodyCount == 7u;
                const std::size_t gripSubclassIndex = hasValueDouble ? 7u : 4u;
                const std::size_t gripTypeIndex = gripSubclassIndex + 1u;
                const std::size_t gripExpressionIndex = gripSubclassIndex + 2u;
                const DRW_Variant* evaluatedText =
                    hasValueDouble ? body[4] : nullptr;
                const DRW_Variant* evaluatedDouble =
                    hasValueDouble ? body[6] : nullptr;
                const DRW_Variant* gripExpression =
                    (hasValueDouble || hasNoValue)
                        ? body[gripExpressionIndex] : nullptr;
                if (hasNoValue)
                    valueCode = -9999;
                completeBody = completeBody && inBody
                    && (hasValueDouble || hasNoValue)
                    && body[0] != nullptr && body[0]->code() == 100
                    && body[1] != nullptr && body[1]->code() == 90
                    && body[2] != nullptr && body[2]->code() == 98
                    && body[3] != nullptr && body[3]->code() == 99
                    && (!hasValueDouble
                        || (evaluatedText != nullptr
                            && evaluatedText->code() == 1
                            && evaluatedText->type() == DRW_Variant::STRING
                            && evaluatedText->c_str() != nullptr
                            && evaluatedText->c_str()[0] == '\0'
                            && integerGroup(body[5], 70, valueCode)
                            && valueCode == 40
                            && evaluatedDouble != nullptr
                            && evaluatedDouble->code() == 40
                            && evaluatedDouble->type() == DRW_Variant::DOUBLE
                            && std::isfinite(evaluatedDouble->d_val())))
                    && body[gripSubclassIndex] != nullptr
                    && body[gripSubclassIndex]->code() == 100
                    && integerGroup(body[gripTypeIndex], 91, gripType)
                    && gripExpression != nullptr
                    && gripExpression->code() == 300
                    && gripExpression->type() == DRW_Variant::STRING
                    && gripExpression->c_str() != nullptr
                    && integerGroup(body[1], 90, nodeId)
                    && integerGroup(body[2], 98, major)
                    && integerGroup(body[3], 99, minor)
                    && nodeId >= 0 && major == 33 && minor == 29;
                if (completeBody) {
                    const char* expression = gripExpression->c_str();
                    DxfReadRetainedLeaseCheckpoint expressionCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(
                            data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(),
                            std::strlen(expression)))
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(major);
                        data.m_minor = static_cast<std::uint32_t>(minor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = static_cast<std::int16_t>(valueCode);
                        data.m_valueDouble = hasValueDouble
                            ? evaluatedDouble->d_val() : 0.0;
                        data.m_hasValueDouble = hasValueDouble;
                        data.m_gripType = gripType;
                        data.m_gripExpr = expression;
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    expressionCheckpoint.commit();
                    data.m_evalExprParsed = true;
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::Grip
                       && data.m_recordName == "BLOCKVISIBILITYGRIP"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // The AC1024 visibility-grip body has a fixed DXF field
                // order. Keep its version/subclass framing exact while
                // preserving the source's signed fields and finite point.
                std::array<const DRW_Variant*, 18> body{};
                std::size_t bodyCount = 0u;
                bool inBody = false;
                bool completeBody = true;
                for (const DRW_Variant& group : raw.groups) {
                    if (!inBody) {
                        if (group.code() != 100
                            || group.type() != DRW_Variant::STRING)
                            continue;
                        const char* marker = group.c_str();
                        if (marker != nullptr
                            && std::string_view(marker) == "AcDbEvalExpr") {
                            inBody = true;
                            body[bodyCount++] = &group;
                        }
                        continue;
                    }
                    if (bodyCount >= body.size()) {
                        completeBody = false;
                        break;
                    }
                    body[bodyCount++] = &group;
                }
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto markerGroup = [](const DRW_Variant* group,
                                            std::string_view value) {
                    if (group == nullptr || group->code() != 100
                        || group->type() != DRW_Variant::STRING)
                        return false;
                    const char* marker = group->c_str();
                    return marker != nullptr && std::string_view(marker) == value;
                };
                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t grip91 = 0;
                std::int32_t grip92 = 0;
                std::int32_t cycling = 0;
                std::int32_t weight = 0;
                const DRW_Variant* elementName = body[5];
                const DRW_Variant* x = body[12];
                const DRW_Variant* y = body[13];
                const DRW_Variant* z = body[14];
                const char* elementNameText = elementName != nullptr
                    ? elementName->c_str() : nullptr;
                const std::string_view elementNameValue =
                    elementNameText != nullptr
                        ? std::string_view(elementNameText)
                        : std::string_view();
                completeBody = completeBody && inBody
                    && bodyCount == body.size()
                    && markerGroup(body[0], "AcDbEvalExpr")
                    && integerGroup(body[1], 90, nodeId)
                    && integerGroup(body[2], 98, evalMajor)
                    && integerGroup(body[3], 99, evalMinor)
                    && markerGroup(body[4], "AcDbBlockElement")
                    && elementName != nullptr && elementName->code() == 300
                    && elementName->type() == DRW_Variant::STRING
                    && elementNameText != nullptr
                    && !elementNameValue.empty()
                    && elementNameValue.size()
                        <= DRW::kMaxDxfBinaryPayloadBytes
                    && integerGroup(body[6], 98, elementMajor)
                    && integerGroup(body[7], 99, elementMinor)
                    && integerGroup(body[8], 1071, eed1071)
                    && markerGroup(body[9], "AcDbBlockGrip")
                    && integerGroup(body[10], 91, grip91)
                    && integerGroup(body[11], 92, grip92)
                    && x != nullptr && x->code() == 1010
                    && x->type() == DRW_Variant::DOUBLE
                    && std::isfinite(x->d_val())
                    && y != nullptr && y->code() == 1020
                    && y->type() == DRW_Variant::DOUBLE
                    && std::isfinite(y->d_val())
                    && z != nullptr && z->code() == 1030
                    && z->type() == DRW_Variant::DOUBLE
                    && std::isfinite(z->d_val())
                    && integerGroup(body[15], 280, cycling)
                    && integerGroup(body[16], 93, weight)
                    && markerGroup(body[17], "AcDbBlockVisibilityGrip")
                    && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29
                    && (cycling == 0 || cycling == 1);
                if (completeBody) {
                    DxfReadRetainedLeaseCheckpoint nameCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(
                            data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(),
                            elementNameValue.size()))
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementName.assign(
                            elementNameValue.data(), elementNameValue.size());
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_gripValue91 = grip91;
                        data.m_gripValue92 = grip92;
                        data.m_gripLocation = DRW_Coord(
                            x->d_val(), y->d_val(), z->d_val());
                        data.m_gripValue280 = cycling != 0;
                        data.m_gripValue93 = weight;
                        data.m_elementParsed = true;
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    nameCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::Grip
                       && reader->getSourceVersion() == DRW::AC1024
                       && (data.m_recordName == "BLOCKALIGNMENTGRIP"
                           || data.m_recordName == "BLOCKFLIPGRIP"
                           || data.m_recordName == "BLOCKLINEARGRIP")) {
                // These three AC1024 subclasses share the same BlockGrip
                // prefix.  The class-specific DXF tail is orientation for
                // alignment/linear grips and orientation followed by the
                // combined-state value for flip grips.
                const bool flipGrip =
                    data.m_recordName == "BLOCKFLIPGRIP";
                const std::string_view gripSubclass =
                    data.m_recordName == "BLOCKALIGNMENTGRIP"
                        ? "AcDbBlockAlignmentGrip"
                        : flipGrip ? "AcDbBlockFlipGrip"
                                   : "AcDbBlockLinearGrip";
                const std::size_t expectedCount = flipGrip ? 22u : 21u;
                std::array<const DRW_Variant*, 22> body{};
                std::size_t bodyCount = 0u;
                bool inBody = false;
                bool completeBody = true;
                for (const DRW_Variant& group : raw.groups) {
                    if (!inBody) {
                        if (group.code() != 100
                            || group.type() != DRW_Variant::STRING
                            || group.c_str() == nullptr
                            || std::string_view(group.c_str())
                                != "AcDbEvalExpr")
                            continue;
                        inBody = true;
                    }
                    if (bodyCount >= expectedCount) {
                        completeBody = false;
                        continue;
                    }
                    body[bodyCount++] = &group;
                }
                const auto integerGroup = [](const DRW_Variant* group,
                                             int code,
                                             std::int32_t& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto markerGroup = [](const DRW_Variant* group,
                                            std::string_view value) {
                    if (group == nullptr || group->code() != 100
                        || group->type() != DRW_Variant::STRING
                        || group->c_str() == nullptr)
                        return false;
                    return std::string_view(group->c_str()) == value;
                };
                const auto doubleGroup = [](const DRW_Variant* group,
                                            int code, double& value) {
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t grip91 = 0;
                std::int32_t grip92 = 0;
                std::int32_t cycling = 0;
                std::int32_t weight = 0;
                std::int32_t combinedState = 0;
                double locationX = 0.0;
                double locationY = 0.0;
                double locationZ = 0.0;
                double orientationX = 0.0;
                double orientationY = 0.0;
                double orientationZ = 0.0;
                const DRW_Variant* elementName = body[5];
                completeBody = completeBody && inBody
                    && bodyCount == expectedCount
                    && markerGroup(body[0], "AcDbEvalExpr")
                    && integerGroup(body[1], 90, nodeId)
                    && integerGroup(body[2], 98, evalMajor)
                    && integerGroup(body[3], 99, evalMinor)
                    && markerGroup(body[4], "AcDbBlockElement")
                    && elementName != nullptr && elementName->code() == 300
                    && elementName->type() == DRW_Variant::STRING
                    && elementName->c_str() != nullptr
                    && integerGroup(body[6], 98, elementMajor)
                    && integerGroup(body[7], 99, elementMinor)
                    && integerGroup(body[8], 1071, eed1071)
                    && markerGroup(body[9], "AcDbBlockGrip")
                    && integerGroup(body[10], 91, grip91)
                    && integerGroup(body[11], 92, grip92)
                    && doubleGroup(body[12], 1010, locationX)
                    && doubleGroup(body[13], 1020, locationY)
                    && doubleGroup(body[14], 1030, locationZ)
                    && integerGroup(body[15], 280, cycling)
                    && (cycling == 0 || cycling == 1)
                    && integerGroup(body[16], 93, weight)
                    && markerGroup(body[17], gripSubclass)
                    && doubleGroup(body[18], 140, orientationX)
                    && doubleGroup(body[19], 141, orientationY)
                    && doubleGroup(body[20], 142, orientationZ)
                    && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29;
                if (flipGrip)
                    completeBody = completeBody
                        && integerGroup(body[21], 93, combinedState);
                if (completeBody) {
                    const char* name = elementName->c_str();
                    DxfReadRetainedLeaseCheckpoint nameCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), std::strlen(name)))
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        // EvalExpr.parentId has no DXF group in this admitted
                        // profile. Match LibreDWG's DXF-import default (-1)
                        // instead of the unrelated null-handle value (0).
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementName = name;
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_elementParsed = true;
                        data.m_gripValue91 = grip91;
                        data.m_gripValue92 = grip92;
                        data.m_gripLocation = DRW_Coord(
                            locationX, locationY, locationZ);
                        data.m_gripValue280 = cycling != 0;
                        data.m_gripValue93 = weight;
                        data.m_gripHasOrientation = true;
                        data.m_gripOrientation = DRW_Coord(
                            orientationX, orientationY, orientationZ);
                        data.m_gripCombinedState = combinedState;
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    nameCheckpoint.commit();
                }
                data.m_bodyFullyDecoded = completeBody;
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::VisibilityParameter
                       && data.m_recordName == "BLOCKVISIBILITYPARAMETER"
                       && reader->getSourceVersion() == DRW::AC1024) {
                // Decode the represented visibility-state fields while
                // preserving the source ordering. Counts are bounded by the
                // already-captured record before any vector allocation; an
                // unrepresented property-info payload or body tail remains
                // raw-only.
                std::size_t bodyStart = raw.groups.size();
                for (std::size_t index = 0u; index < raw.groups.size();
                     ++index) {
                    const DRW_Variant& group = raw.groups[index];
                    if (group.code() == 100
                        && group.type() == DRW_Variant::STRING) {
                        const char* marker = group.c_str();
                        if (marker != nullptr
                            && std::string_view(marker) == "AcDbEvalExpr") {
                            bodyStart = index;
                            break;
                        }
                    }
                }
                std::size_t cursor = bodyStart;
                const auto takeGroup = [&]() -> const DRW_Variant* {
                    if (cursor >= raw.groups.size())
                        return nullptr;
                    return &raw.groups[cursor++];
                };
                const auto readMarker = [&](std::string_view value) {
                    const DRW_Variant* group = takeGroup();
                    if (group == nullptr || group->code() != 100
                        || group->type() != DRW_Variant::STRING)
                        return false;
                    const char* marker = group->c_str();
                    return marker != nullptr
                        && std::string_view(marker) == value;
                };
                const auto readText = [&](int code, std::string& value) {
                    const DRW_Variant* group = takeGroup();
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::STRING
                        || group->c_str() == nullptr)
                        return false;
                    const std::string_view source(group->c_str());
                    if (source.size() > DRW::kMaxDxfBinaryPayloadBytes)
                        return false;
                    try {
                        value.assign(source.data(), source.size());
                    } catch (...) {
                        return false;
                    }
                    return true;
                };
                const auto readInteger = [&](int code,
                                             std::int32_t& value) {
                    const DRW_Variant* group = takeGroup();
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::INTEGER
                        || group->i_val()
                            < std::numeric_limits<std::int32_t>::min()
                        || group->i_val()
                            > std::numeric_limits<std::int32_t>::max())
                        return false;
                    value = static_cast<std::int32_t>(group->i_val());
                    return true;
                };
                const auto readDouble = [&](int code, double& value) {
                    const DRW_Variant* group = takeGroup();
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(group->d_val()))
                        return false;
                    value = group->d_val();
                    return true;
                };
                const auto readHandle = [&](int code,
                                            std::uint32_t& handle) {
                    const DRW_Variant* group = takeGroup();
                    if (group == nullptr || group->code() != code
                        || group->type() != DRW_Variant::STRING
                        || group->c_str() == nullptr)
                        return false;
                    std::uint64_t parsed = 0u;
                    if (!parseRawDxfHandleLexeme(group->c_str(), parsed)
                        || parsed == 0u
                        || parsed > std::numeric_limits<std::uint32_t>::max()
                        || parsed == DRW::NoHandle)
                        return false;
                    handle = static_cast<std::uint32_t>(parsed);
                    return true;
                };
                std::int32_t nodeId = 0;
                std::int32_t evalMajor = 0;
                std::int32_t evalMinor = 0;
                std::int32_t elementMajor = 0;
                std::int32_t elementMinor = 0;
                std::int32_t eed1071 = 0;
                std::int32_t showProperties = 0;
                std::int32_t chainActions = 0;
                std::int32_t propertyInfoCount = 0;
                std::int32_t propertyInfo1Count = 0;
                std::int32_t propertyInfo2Count = 0;
                std::int32_t initialized = 0;
                std::int32_t unknownBool = 0;
                std::int32_t flatBlockCount = 0;
                std::int32_t stateCount = 0;
                std::string elementName;
                std::string visibilityName;
                std::string visibilityDescription;
                double defPointX = 0.0;
                double defPointY = 0.0;
                double defPointZ = 0.0;
                bool completeBody = bodyStart < raw.groups.size()
                    && readMarker("AcDbEvalExpr")
                    && readInteger(90, nodeId)
                    && readInteger(98, evalMajor)
                    && readInteger(99, evalMinor)
                    && readMarker("AcDbBlockElement")
                    && readText(300, elementName)
                    && readInteger(98, elementMajor)
                    && readInteger(99, elementMinor)
                    && readInteger(1071, eed1071)
                    && readMarker("AcDbBlockParameter")
                    && readInteger(280, showProperties)
                    && readInteger(281, chainActions)
                    && readMarker("AcDbBlock1PtParameter")
                    && readDouble(1010, defPointX)
                    && readDouble(1020, defPointY)
                    && readDouble(1030, defPointZ)
                    && readInteger(93, propertyInfoCount)
                    && readInteger(170, propertyInfo1Count)
                    && readInteger(171, propertyInfo2Count)
                    && readMarker("AcDbBlockVisibilityParameter")
                    && readInteger(281, initialized)
                    && readText(301, visibilityName)
                    && readText(302, visibilityDescription)
                    && readInteger(91, unknownBool)
                    && readInteger(93, flatBlockCount)
                    && nodeId >= 0 && evalMajor == 33 && evalMinor == 29
                    && elementMajor == 33 && elementMinor == 29
                    && !elementName.empty() && showProperties >= 0
                    && showProperties <= 1 && chainActions >= 0
                    && chainActions <= 1 && propertyInfoCount >= 0
                    && propertyInfo1Count == 0 && propertyInfo2Count == 0
                    && initialized >= 0 && initialized <= 1
                    && (unknownBool == 0 || unknownBool == 1)
                    && !visibilityName.empty() && flatBlockCount > 0
                    && static_cast<std::size_t>(flatBlockCount)
                        <= raw.groups.size();
                std::vector<std::uint32_t> flatHandles;
                std::vector<std::vector<std::uint32_t>> stateBlocks;
                std::vector<std::vector<std::uint32_t>> stateParameters;
                if (completeBody) {
                    try {
                        if (!DRW::reserve(flatHandles, flatBlockCount))
                            completeBody = false;
                    } catch (...) {
                        completeBody = false;
                    }
                }
                if (completeBody) {
                    for (std::int32_t index = 0;
                         index < flatBlockCount; ++index) {
                        std::uint32_t handle = 0u;
                        if (!readHandle(331, handle)
                            || std::find(flatHandles.begin(),
                                         flatHandles.end(), handle)
                                != flatHandles.end()) {
                            completeBody = false;
                            break;
                        }
                        flatHandles.push_back(handle);
                    }
                }
                if (completeBody)
                    completeBody = readInteger(92, stateCount)
                        && stateCount > 0
                        && static_cast<std::size_t>(stateCount)
                            <= raw.groups.size() - cursor;
                if (completeBody) {
                    try {
                        if (!DRW::reserve(stateBlocks, stateCount)
                            || !DRW::reserve(stateParameters, stateCount)
                            || !DRW::reserve(data.m_stateNames, stateCount))
                            completeBody = false;
                    } catch (...) {
                        completeBody = false;
                    }
                }
                std::vector<std::string> stateNames;
                if (completeBody) {
                    try {
                        if (!DRW::reserve(stateNames, stateCount))
                            completeBody = false;
                    } catch (...) {
                        completeBody = false;
                    }
                }
                if (completeBody) {
                    for (std::int32_t state = 0;
                         state < stateCount && completeBody; ++state) {
                        std::string stateName;
                        std::int32_t stateBlockCount = 0;
                        std::int32_t stateParameterCount = 0;
                        std::vector<std::uint32_t> blockHandles;
                        std::vector<std::uint32_t> parameterHandles;
                        try {
                            if (!DRW::reserve(blockHandles, 1)
                                || !DRW::reserve(parameterHandles, 1))
                                completeBody = false;
                        } catch (...) {
                            completeBody = false;
                        }
                        if (!completeBody || !readText(303, stateName)
                            || stateName.empty()
                            || !readInteger(94, stateBlockCount)
                            || stateBlockCount < 0
                            || static_cast<std::size_t>(stateBlockCount)
                                > raw.groups.size() - cursor) {
                            completeBody = false;
                            break;
                        }
                        try {
                            if (!DRW::reserve(blockHandles, stateBlockCount))
                                completeBody = false;
                        } catch (...) {
                            completeBody = false;
                        }
                        std::unordered_set<std::uint32_t> stateBlockSet;
                        if (completeBody) {
                            try {
                                stateBlockSet.reserve(
                                    static_cast<std::size_t>(stateBlockCount));
                            } catch (...) {
                                completeBody = false;
                            }
                        }
                        for (std::int32_t item = 0;
                             item < stateBlockCount && completeBody; ++item) {
                            std::uint32_t handle = 0u;
                            bool inserted = false;
                            if (!readHandle(332, handle)
                                || std::find(flatHandles.begin(),
                                             flatHandles.end(), handle)
                                    == flatHandles.end()) {
                                completeBody = false;
                                break;
                            }
                            try {
                                inserted = stateBlockSet.insert(handle).second;
                            } catch (...) {
                                completeBody = false;
                                break;
                            }
                            if (!inserted) {
                                completeBody = false;
                                break;
                            }
                            blockHandles.push_back(handle);
                        }
                        if (!completeBody
                            || !readInteger(95, stateParameterCount)
                            || stateParameterCount < 0
                            || static_cast<std::size_t>(stateParameterCount)
                                > raw.groups.size() - cursor) {
                            completeBody = false;
                            break;
                        }
                        try {
                            if (!DRW::reserve(parameterHandles,
                                              stateParameterCount))
                                completeBody = false;
                        } catch (...) {
                            completeBody = false;
                        }
                        std::unordered_set<std::uint32_t> stateParameterSet;
                        if (completeBody) {
                            try {
                                stateParameterSet.reserve(
                                    static_cast<std::size_t>(
                                        stateParameterCount));
                            } catch (...) {
                                completeBody = false;
                            }
                        }
                        for (std::int32_t item = 0;
                             item < stateParameterCount && completeBody;
                             ++item) {
                            std::uint32_t handle = 0u;
                            bool inserted = false;
                            if (!readHandle(333, handle)
                                || std::find(flatHandles.begin(),
                                             flatHandles.end(), handle)
                                    != flatHandles.end()) {
                                completeBody = false;
                                break;
                            }
                            try {
                                inserted = stateParameterSet.insert(handle).second;
                            } catch (...) {
                                completeBody = false;
                                break;
                            }
                            if (!inserted) {
                                completeBody = false;
                                break;
                            }
                            parameterHandles.push_back(handle);
                        }
                        if (completeBody) {
                            stateNames.push_back(std::move(stateName));
                            stateBlocks.push_back(std::move(blockHandles));
                            stateParameters.push_back(
                                std::move(parameterHandles));
                        }
                    }
                }
                std::size_t typedStringBytes = 0u;
                if (completeBody) {
                    const auto accountTypedString =
                        [&typedStringBytes](const std::string& value) {
                            if (value.size()
                                > DRW::kMaxDxfBinaryPayloadBytes
                                    - typedStringBytes)
                                return false;
                            typedStringBytes += value.size();
                            return true;
                        };
                    completeBody = cursor == raw.groups.size()
                        && data.appData.empty() && data.extData.empty()
                        && data.reactorHandles.empty()
                        && data.xDictHandle == 0
                        && accountTypedString(elementName)
                        && accountTypedString(visibilityName)
                        && accountTypedString(visibilityDescription);
                    for (const std::string& stateName : stateNames) {
                        if (!accountTypedString(stateName)) {
                            completeBody = false;
                            break;
                        }
                    }
                }
                if (completeBody) {
                    DxfReadRetainedLeaseCheckpoint typedCheckpoint(
                        data.m_dxfRetainedStringLease);
                    if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                            reader->retainedByteBudget(), typedStringBytes))
                        return setError(DRW::BAD_CODE_PARSED);
                    try {
                        data.m_nodeId = static_cast<std::uint32_t>(nodeId);
                        data.m_major = static_cast<std::uint32_t>(evalMajor);
                        data.m_minor = static_cast<std::uint32_t>(evalMinor);
                        // EvalExpr.parentId has no DXF group in this admitted
                        // profile. Match LibreDWG's DXF-import default (-1)
                        // instead of the unrelated null-handle value (0).
                        data.m_parentId =
                            std::numeric_limits<std::uint32_t>::max();
                        data.m_valueCode = -9999;
                        data.m_evalExprParsed = true;
                        data.m_elementName = std::move(elementName);
                        data.m_elementMajor =
                            static_cast<std::uint32_t>(elementMajor);
                        data.m_elementMinor =
                            static_cast<std::uint32_t>(elementMinor);
                        data.m_eed1071 = eed1071;
                        data.m_elementParsed = true;
                        data.m_showProperties = showProperties != 0;
                        data.m_chainActions = chainActions != 0;
                        data.m_defPoint = DRW_Coord(
                            defPointX, defPointY, defPointZ);
                        data.m_propertyInfoCount = propertyInfoCount;
                        data.m_propertyInfo1Count = propertyInfo1Count;
                        data.m_propertyInfo2Count = propertyInfo2Count;
                        data.m_isInitialized = initialized != 0;
                        data.m_visibilityName = std::move(visibilityName);
                        data.m_visibilityDescription =
                            std::move(visibilityDescription);
                        data.m_unknownBool = unknownBool != 0;
                        data.m_blockCount = flatBlockCount;
                        data.m_stateCount = stateCount;
                        data.m_stateNames = std::move(stateNames);
                        data.m_blockHandles = std::move(flatHandles);
                        data.m_stateBlockHandles = std::move(stateBlocks);
                        data.m_stateParameterHandles =
                            std::move(stateParameters);
                        data.m_bodyFullyDecoded = true;
                    } catch (...) {
                        return setError(DRW::BAD_CODE_PARSED);
                    }
                    typedCheckpoint.commit();
                }
                if (!completeBody)
                    data.m_bodyFullyDecoded = false;
            }
            iface->addDynamicBlockObject(data);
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

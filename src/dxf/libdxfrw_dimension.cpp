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
bool isValidTableLineWeight(int value);
}
namespace {
std::size_t tableColumnCount(const DRW_Table& table);
}
namespace {
UTF8STRING tableCellText(const DRW_TableCell& cell);
}

namespace {
bool isValidTableLineWeight(int value){
    static constexpr std::array<int, 27> lineWeights{{
        -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
        50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211
    }};
    return std::find(lineWeights.begin(), lineWeights.end(), value)
        != lineWeights.end();
}
}

namespace {
std::size_t tableColumnCount(const DRW_Table& table){
    std::size_t columns = table.m_content.m_columns.size();
    for (const auto& row : table.m_content.m_rows)
        columns = std::max(columns, row.m_cells.size());
    return columns;
}
}

namespace {
UTF8STRING tableCellText(const DRW_TableCell& cell){
    for (const DRW_TableCellContent& content : cell.m_contents) {
        if (!content.m_text.empty())
            return content.m_text;
        // An explicitly retained string value may be empty even when its
        // separate display cache is not.
        if (content.m_value.m_dataType == 4
            && content.m_value.m_value.type() == DRW_Variant::STRING
            && content.m_value.m_value.content.s != nullptr)
            return *content.m_value.m_value.content.s;
        if (!content.m_value.m_valueString.empty())
            return content.m_value.m_valueString;
        if (content.m_value.m_value.type() == DRW_Variant::STRING)
            return content.m_value.m_value.c_str();
    }
    return UTF8STRING();
}
}

bool dxfRW::preflightDimensionPictureBlock(
    const DRW_Dimension *dimension) {
    // This is only a strict-converter admission check for an explicit DXF
    // group-2 target. An empty name may be a constraint-only or otherwise
    // unclassified record; do not infer its semantics here. Also keep legacy
    // standalone writers unchanged unless the caller opted into resolved
    // block-owner validation.
    if (!m_requireResolvedBlockOwners || version <= DRW::AC1009
        || dimension == nullptr)
        return true;

    if (dimension->name.empty()) {
        if (dimension->blockH.ref == 0u
            || dimension->blockH.ref == DRW::NoHandle)
            return true;
        recordOperationDiagnostic(writingBlock ? DRW::OperationPhase::Blocks
                                               : DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unresolved-dimension-picture-block",
            "DIMENSION picture-block handle has no resolved BLOCK_RECORD name",
            0, false, dimension->handle,
            dimension->handle != DRW::NoHandle);
        return failDxfWrite();
    }

    const std::string key = dxfSymbolNameKey(dimension->name);
    const bool fixedSpace = key == "*MODEL_SPACE"
        || key == "*PAPER_SPACE";
    if (key.empty() || (!fixedSpace && blockMap.count(key) == 0)) {
        recordOperationDiagnostic(writingBlock ? DRW::OperationPhase::Blocks
                                               : DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unresolved-dimension-picture-block",
            "DIMENSION picture block has no planned BLOCK_RECORD", 0, false,
            dimension->handle, dimension->handle != DRW::NoHandle);
        return failDxfWrite();
    }

    if (m_dxfBlockSectionActive) {
        if (m_pendingDxfDimensionPictureBlocks.count(key) == 0) {
            const std::size_t mutationCheckpoint =
                m_dxfWriteMutations.size();
            try {
                if (m_recordStateScopeDepth != 0) {
                    m_dxfWriteMutations.push_back({
                        DxfWriteMutationKind::
                            PendingDxfDimensionPictureBlockInsert,
                        key, 0, 0, false});
                }
                const auto inserted =
                    m_pendingDxfDimensionPictureBlocks.emplace(
                        key, dimension->handle);
                if (!inserted.second) {
                    m_dxfWriteMutations.resize(mutationCheckpoint);
                    m_writeError = true;
                    return false;
                }
            } catch (...) {
                m_pendingDxfDimensionPictureBlocks.erase(key);
                m_dxfWriteMutations.resize(mutationCheckpoint);
                m_writeError = true;
                return false;
            }
        }
        return true;
    }

    if (m_dxfBlockSectionComplete
        && m_emittedDxfBlockBodyNames.count(key) == 0) {
        recordOperationDiagnostic(DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "incomplete-dimension-picture-block",
            "DIMENSION picture BLOCK_RECORD has no emitted BLOCK body", 0,
            false, dimension->handle, dimension->handle != DRW::NoHandle);
        return failDxfWrite();
    }

    // A direct standalone writeDimension() call outside the BLOCKS phase has
    // only the historical planned-name contract; the full writer performs
    // body closure once BLOCKS is structurally complete.
    return true;
}

bool dxfRW::preflightDimensionStyle(const DRW_Dimension *dimension) {
    if (dimension == nullptr)
        return true;
    return preflightDimensionStyleName(dimension->getStyle(),
                                       dimension->handle);
}

bool dxfRW::preflightDimensionStyleName(const std::string& styleName,
                                       std::uint32_t entityHandle) {
    // DIMENSION and LEADER group 3 name a DIMSTYLE table record. Resolve them
    // only during strict full conversion, after TABLES has been emitted;
    // standalone writer calls retain their historical behavior.
    if (!m_requireResolvedBlockOwners || version <= DRW::AC1009
        || (!m_dxfBlockSectionActive && !m_dxfBlockSectionComplete))
        return true;

    if (styleName.empty()) {
        // A DWG DIMENSION or LEADER carries a hard pointer to its DIMSTYLE.
        // The reader resolves that pointer to the DXF group-3 name before
        // callback delivery, retaining an empty name for unresolved non-null
        // targets. Do not silently emit an unstyled annotation.
        recordOperationDiagnostic(writingBlock ? DRW::OperationPhase::Blocks
                                               : DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unresolved-dimension-style",
            "DIMENSION/LEADER group-3 style has no resolved DIMSTYLE name", 0,
            false, entityHandle,
            entityHandle != DRW::NoHandle);
        return failDxfWrite();
    }

    const std::string key = dxfSymbolNameKey(styleName);
    if (key.empty() || m_emittedDxfDimStyleNames.count(key) == 0) {
        recordOperationDiagnostic(writingBlock ? DRW::OperationPhase::Blocks
                                               : DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "unresolved-dimension-style",
            "DIMENSION/LEADER group-3 style has no emitted DIMSTYLE record", 0,
            false, entityHandle,
            entityHandle != DRW::NoHandle);
        return failDxfWrite();
    }
    return true;
}

bool dxfRW::preflightInsertTargetBody(const DRW_Insert *insert) {
    if (!m_requireResolvedBlockOwners || version <= DRW::AC1009
        || insert == nullptr)
        return true;

    std::string emittedName;
    if (!resolveInsertBlockRecordName(*insert, emittedName)) {
        m_writeError = true;
        return false;
    }
    const std::string key = dxfSymbolNameKey(emittedName);
    if (key.empty()) {
        m_writeError = true;
        return false;
    }

    if (m_dxfBlockSectionActive) {
        if (m_emittedDxfBlockBodyNames.count(key) != 0
            || m_pendingDxfInsertBodyTargets.count(key) != 0)
            return true;

        const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
        try {
            if (m_recordStateScopeDepth != 0) {
                m_dxfWriteMutations.push_back({
                    DxfWriteMutationKind::PendingDxfInsertBodyTargetInsert,
                    key, 0, 0, false});
            }
            const auto inserted = m_pendingDxfInsertBodyTargets.emplace(
                key, insert->handle);
            if (!inserted.second) {
                m_dxfWriteMutations.resize(mutationCheckpoint);
                m_writeError = true;
                return false;
            }
        } catch (...) {
            m_pendingDxfInsertBodyTargets.erase(key);
            m_dxfWriteMutations.resize(mutationCheckpoint);
            m_writeError = true;
            return false;
        }
        return true;
    }

    if (m_dxfBlockSectionComplete
        && m_emittedDxfBlockBodyNames.count(key) == 0) {
        recordOperationDiagnostic(DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure,
            "incomplete-insert-target-block",
            "INSERT BLOCK_RECORD has no emitted BLOCK body", 0, false,
            insert->handle, insert->handle != DRW::NoHandle);
        return failDxfWrite();
    }

    // A direct standalone writeInsert() call before BLOCKS has completed can
    // establish only the historical planned-name contract. The full writer
    // performs body closure at the end of the BLOCKS section.
    return true;
}

bool dxfRW::recordEmittedDxfBlockBody(const std::string& name) {
    const std::string key = dxfSymbolNameKey(name);
    if (key.empty() || m_emittedDxfBlockBodyNames.count(key) != 0) {
        m_writeError = true;
        return false;
    }
    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    try {
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::EmittedDxfBlockBodyInsert,
                key, 0, 0, false});
        }
        const auto inserted = m_emittedDxfBlockBodyNames.insert(key);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_emittedDxfBlockBodyNames.erase(key);
        m_dxfWriteMutations.resize(mutationCheckpoint);
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::recordEmittedDxfDimStyleName(const std::string& name) {
    if (!m_requireResolvedBlockOwners || version <= DRW::AC1009)
        return true;

    const std::string key = dxfSymbolNameKey(name);
    if (key.empty() || m_emittedDxfDimStyleNames.count(key) != 0) {
        m_writeError = true;
        return false;
    }
    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    try {
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::EmittedDxfDimStyleNameInsert,
                key, 0, 0, false});
        }
        const auto inserted = m_emittedDxfDimStyleNames.insert(key);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_emittedDxfDimStyleNames.erase(key);
        m_dxfWriteMutations.resize(mutationCheckpoint);
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::recordSourceLinetypeTarget(std::uint32_t sourceHandle,
                                      const std::string& name,
                                      std::uint32_t emittedHandle) {
    if (sourceHandle == 0 || sourceHandle == DRW::NoHandle)
        return true;
    if (name.empty() || emittedHandle == 0) {
        m_writeError = true;
        return false;
    }
    const auto existing = m_sourceLinetypeTargetsByHandle.find(sourceHandle);
    if (existing != m_sourceLinetypeTargetsByHandle.end()) {
        const bool sameTarget = existing->second.name == name
            && existing->second.emittedHandle == emittedHandle;
        if (!sameTarget)
            m_writeError = true;
        return sameTarget;
    }

    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    try {
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::SourceLinetypeTargetInsert, {},
                sourceHandle, 0, false});
        }
        const auto inserted = m_sourceLinetypeTargetsByHandle.emplace(
            sourceHandle, SourceLinetypeTarget{name, emittedHandle});
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_sourceLinetypeTargetsByHandle.erase(sourceHandle);
        m_dxfWriteMutations.resize(mutationCheckpoint);
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::recordPendingDxfDimstyleBlockResource(
    const std::string& name, std::uint32_t sourceDimstyleHandle) {
    if (!m_requireResolvedBlockOwners || version <= DRW::AC1009)
        return true;
    const std::string key = dxfSymbolNameKey(name);
    if (key.empty()) {
        m_writeError = true;
        return false;
    }
    if (m_pendingDxfDimstyleBlockResources.count(key) != 0)
        return true;

    const std::size_t mutationCheckpoint = m_dxfWriteMutations.size();
    try {
        if (m_recordStateScopeDepth != 0) {
            m_dxfWriteMutations.push_back({
                DxfWriteMutationKind::PendingDxfDimstyleBlockResourceInsert,
                key, 0, 0, false});
        }
        const auto inserted = m_pendingDxfDimstyleBlockResources.emplace(
            key, sourceDimstyleHandle);
        if (!inserted.second) {
            m_dxfWriteMutations.resize(mutationCheckpoint);
            m_writeError = true;
            return false;
        }
    } catch (...) {
        m_pendingDxfDimstyleBlockResources.erase(key);
        m_dxfWriteMutations.resize(mutationCheckpoint);
        m_writeError = true;
        return false;
    }
    return true;
}

bool dxfRW::writeDimension(DRW_Dimension *ent) {
    // eType is public and can disagree with the runtime object. The fields
    // below are accessed through subtype pointers, so check the relationship
    // before any downcast or output. Preserve the established plain
    // DRW_Dimension path used for generic and dynamic-constraint records.
    const auto matchesDimensionType = [](const DRW_Dimension* value) {
        switch (value->eType) {
        case DRW::DIMALIGNED:
            return dynamic_cast<const DRW_DimAligned*>(value) != nullptr
                && dynamic_cast<const DRW_DimLinear*>(value) == nullptr;
        case DRW::DIMLINEAR:
            return dynamic_cast<const DRW_DimLinear*>(value) != nullptr;
        case DRW::DIMRADIAL:
            return dynamic_cast<const DRW_DimRadial*>(value) != nullptr;
        case DRW::DIMDIAMETRIC:
            return dynamic_cast<const DRW_DimDiametric*>(value) != nullptr;
        case DRW::DIMANGULAR:
            return dynamic_cast<const DRW_DimAngular*>(value) != nullptr;
        case DRW::DIMANGULAR3P:
            return dynamic_cast<const DRW_DimAngular3p*>(value) != nullptr;
        case DRW::DIMORDINATE:
            return dynamic_cast<const DRW_DimOrdinate*>(value) != nullptr;
        case DRW::DIMARC:
            return dynamic_cast<const DRW_DimArc*>(value) != nullptr;
        case DRW::DIMENSION:
            return dynamic_cast<const DRW_DimAligned*>(value) == nullptr
                && dynamic_cast<const DRW_DimRadial*>(value) == nullptr
                && dynamic_cast<const DRW_DimDiametric*>(value) == nullptr
                && dynamic_cast<const DRW_DimAngular*>(value) == nullptr
                && dynamic_cast<const DRW_DimAngular3p*>(value) == nullptr
                && dynamic_cast<const DRW_DimOrdinate*>(value) == nullptr
                && dynamic_cast<const DRW_DimArc*>(value) == nullptr;
        default:
            return false;
        }
    };
    if (ent != nullptr && !matchesDimensionType(ent))
        return rejectDxfWriteWithReason("DIMENSION", "runtime type and entity tag disagree");
    if (!preflightEntity(ent))
        return false;
    if (ent->eType == DRW::DIMARC)
        return writeArcDimension(static_cast<DRW_DimArc*>(ent));
    if (auto *largeRadial = dynamic_cast<DRW_DimLargeRadial*>(ent))
        return writeLargeRadialDimension(largeRadial);
    if (!preflightDimensionStyle(ent)
        || !preflightDimensionPictureBlock(ent))
        return false;
    // ALIGNED now emits this field; reject a nonfinite value before a record
    // starts so ignored callback returns cannot publish an incomplete file.
    if (version > DRW::AC1009 && ent->eType == DRW::DIMALIGNED
        && !std::isfinite(ent->getOb52()))
        return failDxfWrite();
    if (version > DRW::AC1009) {
        const std::string_view dimensionLayer(ent->layer);
        const bool constraintLayer =
            dxfAsciiNameEquals(dimensionLayer,
                               legacyDynamicConstraintLayerName)
            || dxfAsciiNameEquals(dimensionLayer,
                                 dynamicConstraintLayerName);
        const bool dimensionalConstraint = constraintLayer
            && ent->getName().empty()
            && (ent->blockH.ref == 0u
                || ent->blockH.ref == DRW::NoHandle);
        std::vector<std::shared_ptr<DRW_Variant>> dimensionXdata;
        if (!buildDimensionDstyleXdata(*ent, dimensionXdata))
            return false;
        EntityRecordScope scope(*this, ent);
        writer->writeString(0, "DIMENSION");
        if (!writeEntity(ent))
            return false;
        writer->writeString(100, "AcDbDimension");
        if (version >= DRW::AC1024)
            writer->writeInt16(280, 0);   // AcDbDimension version, 0 = R2010+
        if (!ent->getName().empty()){
            writer->writeUtf8String(2, ent->getName());
        }
        writer->writeDouble(10, ent->getDefPoint().x);
        writer->writeDouble(20, ent->getDefPoint().y);
        writer->writeDouble(30, ent->getDefPoint().z);
        const DRW_Coord textPoint = ent->getDxfTextPoint();
        writer->writeDouble(11, textPoint.x);
        writer->writeDouble(21, textPoint.y);
        writer->writeDouble(31, textPoint.z);
        // DRW_Dimension::type carries DXF flags, while the concrete C++
        // subtype is represented by eType.  Callers historically assigned
        // DRW::DIMENSION to type (the entity enum value) when constructing a
        // DRW_DimLinear/DRW_DimAligned; trusting that low nibble emitted a
        // different subtype (often DIAMETRIC) and made AutoCAD reject the
        // record.  Derive the subtype bits from the concrete subtype and
        // preserve all other flags supplied by the caller.
        int subtype = ent->type & 0x07;
        switch (ent->eType) {
        case DRW::DIMLINEAR:
            subtype = 0;
            break;
        case DRW::DIMALIGNED:
            subtype = 1;
            break;
        case DRW::DIMANGULAR:
            subtype = 2;
            break;
        case DRW::DIMDIAMETRIC:
            subtype = 3;
            break;
        case DRW::DIMRADIAL:
            subtype = 4;
            break;
        case DRW::DIMANGULAR3P:
            subtype = 5;
            break;
        case DRW::DIMORDINATE:
            subtype = 6;
            break;
        default:
            break;
        }
        // Bits 0..3 are the DXF subtype nibble.  Clear all four bits so an
        // accidental assignment of DRW::DIMENSION (the entity enum value 8)
        // cannot leak into the emitted subtype; preserve the documented
        // high flags (associativity, ordinate axis, and anonymous-block bit).
        if (!dimensionalConstraint) {
            const int dimType = (ent->type & ~0x0F) | subtype | 32;
            writer->writeInt16(70, dimType);
        }
        if ( !(ent->getText().empty()) )
            writer->writeUtf8String(1, ent->getText());
        writer->writeInt16(71, ent->getAlign());
        if ( ent->getTextLineStyle() != 1)
            writer->writeInt16(72, ent->getTextLineStyle());
        if ( ent->getTextLineFactor() != 1)
            writer->writeDouble(41, ent->getTextLineFactor());
        writer->writeUtf8String(3, ent->getStyle());
        // Measurement(42), horizontal direction(51) and flip-arrow flags(74/75)
        // — the DXF reader consumes all four (drw_entities.cpp parseCode) and the
        // DWG encoder writes hdir/flipArrow1/flipArrow2; emit them for symmetry.
        if (ent->measureValue != 0)
            writer->writeDouble(42, ent->measureValue);
        if (ent->getDir() != 0)
            writer->writeDouble(53, ent->getDir());
        if (ent->hdir != 0)
            writer->writeDouble(51, ent->hdir);
        if (ent->getFlipArrow1())
            writer->writeInt16(74, 1);
        if (ent->getFlipArrow2())
            writer->writeInt16(75, 1);
        writer->writeDouble(210, ent->getExtrusion().x);
        writer->writeDouble(220, ent->getExtrusion().y);
        writer->writeDouble(230, ent->getExtrusion().z);

        switch (ent->eType) {
            case DRW::DIMALIGNED:
            case DRW::DIMLINEAR: {
            DRW_DimAligned * dd = (DRW_DimAligned*)ent;
            writer->writeString(100, "AcDbAlignedDimension");
            // ALIGNED carries the same extension-line rotation as LINEAR.
            // Keep group 52 in the documented AcDbAlignedDimension subclass.
            if (ent->eType == DRW::DIMALIGNED && ent->getOb52() != 0) {
                writer->writeDouble(52, ent->getOb52());
            }
                DRW_Coord crd = ent->getDxfClonePoint();
                if (crd.x != 0 || crd.y != 0 || crd.z != 0) {
                writer->writeDouble(12, crd.x);
                writer->writeDouble(22, crd.y);
                writer->writeDouble(32, crd.z);
                }
            writer->writeDouble(13, dd->getDef1Point().x);
            writer->writeDouble(23, dd->getDef1Point().y);
            writer->writeDouble(33, dd->getDef1Point().z);
            writer->writeDouble(14, dd->getDef2Point().x);
            writer->writeDouble(24, dd->getDef2Point().y);
            writer->writeDouble(34, dd->getDef2Point().z);
                if (ent->eType == DRW::DIMLINEAR) {
                DRW_DimLinear * dl = (DRW_DimLinear*)ent;
                if (dl->getAngle() != 0)
                    writer->writeDouble(50, dl->getAngle());
                if (dl->getOblique() != 0)
                    writer->writeDouble(52, dl->getOblique());
                writer->writeString(100, "AcDbRotatedDimension");
                }
                break;
            }
            case DRW::DIMRADIAL: {
            DRW_DimRadial * dd = (DRW_DimRadial*)ent;
            writer->writeString(100, "AcDbRadialDimension");
            writer->writeDouble(15, dd->getDiameterPoint().x);
            writer->writeDouble(25, dd->getDiameterPoint().y);
            writer->writeDouble(35, dd->getDiameterPoint().z);
            writer->writeDouble(40, dd->getLeaderLength());
                break;
            }
            case DRW::DIMDIAMETRIC: {
            DRW_DimDiametric * dd = (DRW_DimDiametric*)ent;
            writer->writeString(100, "AcDbDiametricDimension");
            writer->writeDouble(15, dd->getDiameter1Point().x);
            writer->writeDouble(25, dd->getDiameter1Point().y);
            writer->writeDouble(35, dd->getDiameter1Point().z);
            writer->writeDouble(40, dd->getLeaderLength());
                break;
            }
            case DRW::DIMANGULAR: {
            DRW_DimAngular * dd = (DRW_DimAngular*)ent;
            writer->writeString(100, "AcDb2LineAngularDimension");
            writer->writeDouble(13, dd->getFirstLine1().x);
            writer->writeDouble(23, dd->getFirstLine1().y);
            writer->writeDouble(33, dd->getFirstLine1().z);
            writer->writeDouble(14, dd->getFirstLine2().x);
            writer->writeDouble(24, dd->getFirstLine2().y);
            writer->writeDouble(34, dd->getFirstLine2().z);
            writer->writeDouble(15, dd->getSecondLine1().x);
            writer->writeDouble(25, dd->getSecondLine1().y);
            writer->writeDouble(35, dd->getSecondLine1().z);
            const DRW_Coord dimPoint = ent->getDxfArcPoint();
            writer->writeDouble(16, dimPoint.x);
            writer->writeDouble(26, dimPoint.y);
            writer->writeDouble(36, dimPoint.z);
            break; }
            case DRW::DIMANGULAR3P: {
            DRW_DimAngular3p * dd = (DRW_DimAngular3p*)ent;
            writer->writeString(100, "AcDb3PointAngularDimension");
            writer->writeDouble(13, dd->getFirstLine().x);
            writer->writeDouble(23, dd->getFirstLine().y);
            writer->writeDouble(33, dd->getFirstLine().z);
            writer->writeDouble(14, dd->getSecondLine().x);
            writer->writeDouble(24, dd->getSecondLine().y);
            writer->writeDouble(34, dd->getSecondLine().z);
            writer->writeDouble(15, dd->getVertexPoint().x);
            writer->writeDouble(25, dd->getVertexPoint().y);
            writer->writeDouble(35, dd->getVertexPoint().z);
            break; }
            case DRW::DIMORDINATE: {
            DRW_DimOrdinate * dd = (DRW_DimOrdinate*)ent;
            writer->writeString(100, "AcDbOrdinateDimension");
            writer->writeDouble(13, dd->getFirstLine().x);
            writer->writeDouble(23, dd->getFirstLine().y);
            writer->writeDouble(33, dd->getFirstLine().z);
            writer->writeDouble(14, dd->getSecondLine().x);
            writer->writeDouble(24, dd->getSecondLine().y);
            writer->writeDouble(34, dd->getSecondLine().z);
            break; }
            default:
                break;
        }
        if (!dimensionXdata.empty() && !writeExtData(dimensionXdata))
            return false;
    } else  {
        return rejectUnsupportedDxfWrite("DIMENSION");
    }
    return !writer->hasWriteError();
}

bool dxfRW::writeInsert(DRW_Insert *ent){
    if (!preflightEntity(ent)
        || (ent->seqEndEntity != nullptr
            && !preflightEntity(ent->seqEndEntity.get()))
        || ent->name.empty()
        || !isSafeDxfRecordText(ent->name)
        || !dwgSafety::validInsertGridCounts(ent->colcount, ent->rowcount)
        || ent->attlist.size() > dwgSafety::MaxOwnedObjectCount
        || std::any_of(ent->attlist.cbegin(), ent->attlist.cend(),
                       [](const auto& attribute) {
                           return attribute == nullptr
                               || !isValidDxfEntityFields(*attribute)
                               || !isSafeDxfRecordText(attribute->tag)
                               // DXF currently has no route for the separate
                               // R2018 DWG outer annotative byte block and
                               // APPID hard pointer. Refuse the compound
                               // INSERT before publishing any child records.
                               || !attribute->m_r2018OuterAnnotativeData.empty()
                               || attribute->m_r2018OuterAnnotativeUnknown != 0
                               || attribute->m_r2018OuterAnnotativeAppHandle != 0
                               || !attribute->m_r2018OuterAnnotativeAppIdName.empty();
                       }))
    {
        m_writeError = true;
        return false;
    }
    // This writer omits per-entity linetype scale and visibility in R12.
    // Refuse before writing the INSERT or any of its attribute sequence.
    if (version == DRW::AC1009 && dynamic_cast<const DRW_Table*>(ent) == nullptr
        && (ent->ltypeScale != 1.0 || !ent->visible))
        return rejectDxfWriteWithReason("INSERT", "linetype scale or visibility is not preserved by this DXF writer");
    std::string emittedBlockName;
    if (!resolveInsertBlockRecordName(*ent, emittedBlockName)) {
        if (m_requireResolvedBlockOwners && version > DRW::AC1009) {
            recordOperationDiagnostic(
                writingBlock ? DRW::OperationPhase::Blocks
                             : DRW::OperationPhase::Entities,
                DRW::OperationCause::ValidationFailure,
                "unresolved-insert-target",
                "INSERT target does not resolve to an emitted BLOCK_RECORD",
                0, false, ent->handle, ent->handle != DRW::NoHandle);
        }
        return failDxfWrite();
    }
    // Strict converter closure applies to the referenced definition as well
    // as this entity's owner. TABLES has already planned all BLOCK_RECORDs,
    // including forward/nested references; reuse that index, not a new walk.
    // R12 has no BLOCK_RECORD table and keeps its existing fallback contract.
    if (m_requireResolvedBlockOwners && version > DRW::AC1009
        && getBlockRecordHandleToWrite(emittedBlockName)
            == DRW::NoHandle) {
        recordOperationDiagnostic(writingBlock ? DRW::OperationPhase::Blocks
                                               : DRW::OperationPhase::Entities,
            DRW::OperationCause::ValidationFailure, "unresolved-insert-target",
            "INSERT target has no emitted BLOCK_RECORD", 0, false,
            ent->handle, ent->handle != DRW::NoHandle);
        return failDxfWrite();
    }
    RecordStateScope state(*this, ent);
    if (!preflightInsertTargetBody(ent))
        return false;
    DxfWriterRecordScope record(*writer);
    // Successful child scopes still belong to this compound transaction.
    // Reverse the emitted prefix on failure, including intermediate handles
    // when the caller's attribute list contains the same pointer more than once.
    struct AttributeHandleRollback {
        std::vector<std::pair<DRW_Attrib*, std::uint32_t>> handles;
        bool committed {false};
        ~AttributeHandleRollback() {
            if (!committed) {
                for (auto saved = handles.rbegin(); saved != handles.rend(); ++saved)
                    saved->first->handle = saved->second;
            }
        }
    } attributeState;
    if (!DRW::reserve(attributeState.handles,
                      static_cast<int>(ent->attlist.size())))
        return failDxfWrite();
    const bool hasAttribs = !ent->attlist.empty();
    const bool hasSequenceEnd = hasAttribs || ent->seqEndEntity != nullptr;
    const bool isMInsert = ent->isMInsert();
    // DXF represents a multiple insert as an INSERT record with the
    // AcDbMInsertBlock subclass and grid groups.  MINSERT is the distinct DWG
    // object type, not the standard DXF group-0 entity name.
    writer->writeString(0, "INSERT");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, isMInsert ? "AcDbMInsertBlock" : "AcDbBlockReference");
        if (hasSequenceEnd)
            writer->writeInt16(66, 1); //attributes-follow flag
        writer->writeUtf8String(2, emittedBlockName);
    } else {
        if (hasSequenceEnd)
            writer->writeInt16(66, 1);
        writer->writeUtf8Caps(2, emittedBlockName);
    }
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    writer->writeDouble(41, ent->xscale);
    writer->writeDouble(42, ent->yscale);
    writer->writeDouble(43, ent->zscale);
    writer->writeDouble(50, (ent->angle)*ARAD); //in dxf angle is writed in degrees
    writer->writeInt16(70, ent->colcount);
    writer->writeInt16(71, ent->rowcount);
    writer->writeDouble(44, ent->colspace);
    writer->writeDouble(45, ent->rowspace);
    // extrusion(210/220/230) — OCS inserts re-import in the wrong plane without
    // it (reader reads it, DWG encoder preserves it). Default 0,0,1.
    if (ent->extPoint.x != 0 || ent->extPoint.y != 0 || ent->extPoint.z != 1) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    //Trailing block attributes + terminating SEQEND (mirrors writePolyline).
    if (hasSequenceEnd) {
        const std::uint32_t insertHandle = ent->handle;
        for (const auto &att : ent->attlist) {
            if (att) {
                attributeState.handles.emplace_back(att.get(), att->handle);
                if (!writeAttrib(att.get(), insertHandle))
                    return false;
            }
        }
        if (!writeSequenceEnd(ent->seqEndEntity.get(), insertHandle))
            return false;
    }
    if (!preflightDxfWrite() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    // A standalone compound writer preserves its minted caller handles for
    // the caller's child-owner links. During dxfRW::write, keep callback-owned
    // records unchanged; the codec identity ledger carries emitted mappings
    // through later records, and no borrowed entity pointer escapes this call.
    const bool preserveCallerHandles = hasAttribs && !m_dxfWriteAttemptActive;
    state.commit(preserveCallerHandles);
    attributeState.committed = preserveCallerHandles;
    return true;
}

bool dxfRW::writeTable(DRW_Table *ent){
    return writeTableWithLegacyZeroOverrides(ent, {});
}

bool dxfRW::writeTableWithLegacyZeroOverrides(DRW_Table *ent, const std::vector<std::uint8_t>& legacyZeroOverrides){
    if (legacyZeroOverrides.size() > 200000u) return failDxfWrite();
    for (const auto spelling : legacyZeroOverrides)
        if (spelling > 1u) return failDxfWrite();
    return writeTableWithLegacySourcePresence(ent,legacyZeroOverrides);
}

bool dxfRW::writeTableWithLegacySourcePresence(DRW_Table *ent, const std::vector<std::uint8_t>& legacyPresence){
    if (!preflightEntity(ent)
        || (ent != nullptr && ent->seqEndEntity != nullptr
            && !preflightEntity(ent->seqEndEntity.get())))
        return false;
    std::string blockName;
    if (m_requireResolvedBlockOwners && version > DRW::AC1009) {
        if (!resolveInsertBlockRecordName(*ent, blockName)) {
            recordOperationDiagnostic(
                writingBlock ? DRW::OperationPhase::Blocks
                             : DRW::OperationPhase::Entities,
                DRW::OperationCause::ValidationFailure,
                "unresolved-table-block",
                "TABLE target does not resolve to an emitted BLOCK_RECORD",
                0, false, ent->handle, ent->handle != DRW::NoHandle);
            return failDxfWrite();
        }
    } else {
        blockName = ent->name.empty() ? UTF8STRING("*T1") : ent->name;
    }
    if (ent->attlist.size() > dwgSafety::MaxOwnedObjectCount)
        return failDxfWrite();

    constexpr std::size_t maxRows = 10000u;
    constexpr std::size_t maxColumns = 1000u;
    constexpr std::size_t maxCells = 200000u;
    constexpr std::size_t maxCellAttributes = 10000u;
    constexpr std::size_t maxTextBytes = 16u * 1024u * 1024u;
    const std::size_t rows = ent->m_content.m_rows.size();
    const std::size_t columns = tableColumnCount(*ent);
    if (version < DRW::AC1018
        || !ent->m_hasSemanticContent || !ent->m_semanticContentComplete
        || rows == 0u || columns == 0u || rows > maxRows
        || columns > maxColumns || rows > maxCells / columns
        || ent->m_content.m_columns.size() != columns
        || ent->m_tableStyleHandle != ent->m_content.m_tableStyleHandle
        || (ent->m_tableStyleHandle != 0u
            && std::find(m_resolvedTableStyleHandles.begin(),
                         m_resolvedTableStyleHandles.end(),
                         ent->m_tableStyleHandle)
                == m_resolvedTableStyleHandles.end())
        || ent->m_content.m_name.size() != 0u
        || ent->m_content.m_description.size() != 0u
        || ent->m_content.m_overrideStyleType != 4
        || !ent->m_content.m_fieldHandles.empty()
        || !ent->m_content.m_subrecordRanges.empty()) {
        return failDxfWrite();
    }

    if (!legacyPresence.empty()) {
        if (version != DRW::AC1018 || legacyPresence.size() != rows * columns)
            return failDxfWrite();
        for (std::size_t row = 0u; row < rows; ++row) {
            if (ent->m_content.m_rows[row].m_cells.size() != columns)
                return failDxfWrite();
            for (std::size_t column = 0u; column < columns; ++column) {
                const auto spelling = legacyPresence[row * columns + column];
                const DRW_TableCell& value = ent->m_content.m_rows[row].m_cells[column];
                if (spelling > 3u || ((spelling & 1u) != 0u
                    && (value.m_overrideFlags != 0u || value.m_virtualEdgeFlags != 0))
                    || ((spelling & 2u) != 0u
                        && (value.m_type != 2 || !value.m_attributes.empty())))
                    return failDxfWrite();
            }
        }
    }

    bool legacyCoveredMerge = false;
    for (const DRW_TableRow& row : ent->m_content.m_rows) {
        if (row.m_cells.size() != columns)
            return failDxfWrite();
        for (const DRW_TableCell& cell : row.m_cells) {
            if (!cell.m_isMerged && (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1))
                legacyCoveredMerge = true;
        }
    }
    if (legacyCoveredMerge) {
        // The selected AC1018 spelling uses 173=0 on the spanning anchor and
        // 173=1 with unit spans on each covered cell. Validate the live model
        // against every stored rectangle before emitting any record bytes.
        if (version != DRW::AC1018 || ent->m_content.m_mergedRanges.empty()
            || ent->m_content.m_mergedRanges.size() > (rows * columns) / 2u)
            return failDxfWrite();
        try {
            std::vector<std::uint8_t> occupancy(rows * columns, 0u);
            for (const DRW_TableMergedRange& range : ent->m_content.m_mergedRanges) {
                if (range.m_topRow < 0 || range.m_leftColumn < 0
                    || range.m_bottomRow < range.m_topRow
                    || range.m_rightColumn < range.m_leftColumn
                    || static_cast<std::size_t>(range.m_bottomRow) >= rows
                    || static_cast<std::size_t>(range.m_rightColumn) >= columns)
                    return failDxfWrite();
                const std::size_t top = static_cast<std::size_t>(range.m_topRow);
                const std::size_t left = static_cast<std::size_t>(range.m_leftColumn);
                const std::size_t bottom = static_cast<std::size_t>(range.m_bottomRow);
                const std::size_t right = static_cast<std::size_t>(range.m_rightColumn);
                if (top == bottom && left == right)
                    return failDxfWrite();
                const DRW_TableCell& anchor = ent->m_content.m_rows[top].m_cells[left];
                if (anchor.m_isMerged
                    || anchor.m_mergedWidth != static_cast<int>(right - left + 1u)
                    || anchor.m_mergedHeight != static_cast<int>(bottom - top + 1u))
                    return failDxfWrite();
                for (std::size_t row = top; row <= bottom; ++row) {
                    for (std::size_t column = left; column <= right; ++column) {
                        const std::size_t index = row * columns + column;
                        const bool isAnchor = row == top && column == left;
                        const DRW_TableCell& cell = ent->m_content.m_rows[row].m_cells[column];
                        if (occupancy[index] != 0u || (!isAnchor
                            && (!cell.m_isMerged || cell.m_mergedWidth != 1
                                || cell.m_mergedHeight != 1)))
                            return failDxfWrite();
                        occupancy[index] = isAnchor ? 1u : 2u;
                    }
                }
            }
            for (std::size_t row = 0u; row < rows; ++row) {
                for (std::size_t column = 0u; column < columns; ++column) {
                    const DRW_TableCell& cell = ent->m_content.m_rows[row].m_cells[column];
                    if (occupancy[row * columns + column] == 0u
                        && (cell.m_isMerged || cell.m_mergedWidth != 1
                            || cell.m_mergedHeight != 1))
                        return failDxfWrite();
                }
            }
        } catch (...) {
            return failDxfWrite();
        }
    }

    const auto resolveLegacyCellTextStyle = [this](
            const DRW_TableCell& cell, std::string& resolvedName) {
        constexpr std::uint32_t textStyleFlag = 0x00000010u;
        if ((cell.m_overrideFlags & textStyleFlag) == 0u)
            return cell.m_textStyleOverrideHandle == 0u;
        const std::uint32_t sourceHandle = cell.m_textStyleOverrideHandle;
        if (sourceHandle != 0u
            && m_writingContext.ambiguousSourceHandles.count(sourceHandle) != 0u)
            return false;
        const auto sourceName = sourceHandle == 0u
            ? m_sourceTextStyleNamesByHandle.end()
            : m_sourceTextStyleNamesByHandle.find(sourceHandle);
        if (sourceHandle != 0u
            && sourceName == m_sourceTextStyleNamesByHandle.end())
            return false;
        const std::string key = dxfSymbolNameKey(
            sourceHandle == 0u ? cell.m_textStyleName : sourceName->second);
        const std::size_t sourceNameMatches = static_cast<std::size_t>(
            std::count_if(m_sourceTextStyleNamesByHandle.begin(),
                          m_sourceTextStyleNamesByHandle.end(),
                [&key](const auto& candidate) {
                    return candidate.second == key;
                }));
        if (key.empty() || sourceNameMatches != 1u
            || getTextStyleHandle(key) == DRW::NoHandle
            || !isSafeDxfRecordText(key)
            || (!cell.m_textStyleName.empty()
                && dxfSymbolNameKey(cell.m_textStyleName) != key))
            return false;
        resolvedName = key;
        return true;
    };

    const auto selectedLegacyCellOverride = [this](
            const DRW_TableCell& cell) {
        constexpr std::array<std::uint32_t, 4> borderColorFlags = {{
            0x00000040u, 0x00000080u, 0x00000100u, 0x00000200u
        }};
        constexpr std::array<std::uint32_t, 4> borderLineweightFlags = {{
            0x00000400u, 0x00000800u, 0x00001000u, 0x00002000u
        }};
        constexpr std::array<std::uint32_t, 4> borderVisibilityFlags = {{
            0x00004000u, 0x00008000u, 0x00010000u, 0x00020000u
        }};
        constexpr std::uint32_t cellAlignmentFlag = 0x00000001u;
        constexpr std::uint32_t fillStateFlag = 0x00000002u;
        constexpr std::uint32_t backgroundColorFlag = 0x00000004u;
        constexpr std::uint32_t contentColorFlag = 0x00000008u;
        constexpr std::uint32_t textStyleFlag = 0x00000010u;
        constexpr std::uint32_t textHeightFlag = 0x00000020u;
        if (version != DRW::AC1018 || cell.m_type != 1
            || cell.m_overrideFlags == 0u)
            return false;
        std::uint32_t representableFlags = cellAlignmentFlag | fillStateFlag
            | backgroundColorFlag | contentColorFlag | textStyleFlag
            | textHeightFlag;
        int expectedEdgeFlags = 0;
        for (std::size_t edge = 0u; edge < borderColorFlags.size(); ++edge) {
            const std::uint32_t edgeFlags = borderColorFlags[edge]
                | borderLineweightFlags[edge]
                | borderVisibilityFlags[edge];
            representableFlags |= edgeFlags;
            if ((cell.m_overrideFlags & edgeFlags) != 0u)
                expectedEdgeFlags |= 1 << edge;
        }
        if ((cell.m_overrideFlags & ~representableFlags) != 0u
            || cell.m_overrideFlags > 0x0000FFFFu
            || cell.m_edgeFlags != expectedEdgeFlags
            || cell.m_virtualEdgeFlags != 0
            || ((cell.m_overrideFlags & cellAlignmentFlag) != 0u
                ? (cell.m_textAlignment < 1 || cell.m_textAlignment > 9)
                : cell.m_textAlignment != 0)
            || ((cell.m_overrideFlags & fillStateFlag) == 0u
                && cell.m_backgroundEnabled)
            || ((cell.m_overrideFlags & backgroundColorFlag) != 0u
                ? (cell.m_fillColorRgb < 0 || cell.m_fillColorRgb > 256
                    || cell.m_fillColorMethod != 0u)
                : (cell.m_fillColorRgb != -1
                    || cell.m_fillColorMethod != 0u))
            || ((cell.m_overrideFlags & contentColorFlag) != 0u
                ? (cell.m_textColorRgb < 0 || cell.m_textColorRgb > 256
                    || cell.m_textColorMethod != 0u)
                : (cell.m_textColorRgb != -1
                    || cell.m_textColorMethod != 0u))
            || ((cell.m_overrideFlags & textHeightFlag) != 0u
                && (!std::isfinite(cell.m_textHeight)
                    || cell.m_textHeight <= 0.0)))
            return false;
        for (std::size_t edge = 0u; edge < borderColorFlags.size(); ++edge) {
            const DRW_TableBorder& border = cell.m_borders[edge];
            const bool hasColor = (cell.m_overrideFlags
                & borderColorFlags[edge]) != 0u;
            const bool hasLineweight = (cell.m_overrideFlags
                & borderLineweightFlags[edge]) != 0u;
            const bool hasVisibility = (cell.m_overrideFlags
                & borderVisibilityFlags[edge]) != 0u;
            if (border.m_colorMethod != 0u
                || (hasColor
                    ? (border.m_colorRgb < 0 || border.m_colorRgb > 32767)
                    : border.m_colorRgb != -1)
                || (hasLineweight
                    ? !isValidTableLineWeight(border.m_lineWeight)
                    : border.m_lineWeight != 0)
                || (hasVisibility
                    ? !border.m_hasDxfVisibility
                    : (!border.m_visible || border.m_hasDxfVisibility)))
                return false;
        }
        return std::all_of(cell.m_borders.begin() + 4,
                           cell.m_borders.end(),
            [](const DRW_TableBorder& border) {
                return border.m_lineWeight == 0 && border.m_visible
                    && border.m_colorRgb == -1
                    && border.m_colorMethod == 0u
                    && !border.m_hasDxfVisibility;
            });
    };

    std::vector<std::string> legacyCellTextStyleNames;
    bool hasLegacyCellTextStyleOverride = false;
    if (version == DRW::AC1018) {
        for (const DRW_TableRow& row : ent->m_content.m_rows) {
            if (std::any_of(row.m_cells.begin(), row.m_cells.end(),
                    [](const DRW_TableCell& cell) {
                        return (cell.m_overrideFlags & 0x10u) != 0u;
                    })) {
                hasLegacyCellTextStyleOverride = true;
                break;
            }
        }
    }
    if (hasLegacyCellTextStyleOverride) {
        try {
            legacyCellTextStyleNames.resize(rows * columns);
        } catch (...) {
            return failDxfWrite();
        }
    }

    std::size_t mergedCellCount = 0;
    for (std::size_t rowIndex = 0; rowIndex < rows; ++rowIndex) {
        const DRW_TableRow& row = ent->m_content.m_rows[rowIndex];
        // TABLECONTENT base-style IDs are carried by DWG, but Autodesk's
        // published TABLE DXF group-code schema has no row-ID slot.
        if (row.m_styleId != 0 || row.m_overrideStyleType != 2
            || row.m_cells.size() != columns
            || !std::isfinite(row.m_height)
            || row.m_height < 0.0)
            return failDxfWrite();
        for (std::size_t columnIndex = 0u;
             columnIndex < row.m_cells.size(); ++columnIndex) {
            const DRW_TableCell& cell = row.m_cells[columnIndex];
            const bool textCell = cell.m_type == 1;
            const bool blockCell = cell.m_type == 2;
            const bool legacyCellTextStyle = version == DRW::AC1018
                && textCell && (cell.m_overrideFlags & 0x10u) != 0u
                && resolveLegacyCellTextStyle(cell,
                    legacyCellTextStyleNames[rowIndex * columns + columnIndex]);
            const bool selectedLegacyBorder =
                selectedLegacyCellOverride(cell)
                && ((cell.m_overrideFlags & 0x10u) == 0u
                    || legacyCellTextStyle);
            // AC1018 alignment/text-height use group 177 bits 0x01/0x20;
            // the bounded text-height and cell-edge profile is checked above.
            const bool legacyTextHeight = version == DRW::AC1018 && textCell
                && (cell.m_overrideFlags & 0x20u) != 0u
                && std::isfinite(cell.m_textHeight) && cell.m_textHeight > 0.0;
            const bool legacyAlignment = version == DRW::AC1018 && (textCell || blockCell)
                && (cell.m_overrideFlags & 0x01u) != 0u
                && cell.m_textAlignment >= 1 && cell.m_textAlignment <= 9;
            const bool legacyBasicOverrides = version == DRW::AC1018
                && (textCell || blockCell)
                && cell.m_overrideFlags != 0u
                && (cell.m_overrideFlags
                    & ~(textCell ? 0x3Fu : 0x01u)) == 0u
                && ((cell.m_overrideFlags & 0x20u) == 0u || legacyTextHeight)
                && ((cell.m_overrideFlags & 0x01u) == 0u || legacyAlignment)
                && ((cell.m_overrideFlags & 0x10u) == 0u
                    || legacyCellTextStyle)
                && ((cell.m_overrideFlags & 0x0Eu) == 0u || textCell)
                && ((cell.m_overrideFlags & 0x0Eu) == 0u
                    || selectedLegacyCellOverride(cell));
            const bool legacyOverrides = legacyBasicOverrides
                || selectedLegacyBorder;
            const bool cellContentMatches = cell.m_contents.size() == 1u
                && ((textCell && cell.m_contents.front().m_type == 1)
                    || (blockCell && cell.m_contents.front().m_type == 4
                        && cell.m_contents.front().m_handle
                            == cell.m_blockHandle));
            // Preserve a plain string and its retained display cache on
            // modern DXF. The older spelling can carry an identical cache
            // through its text value; a distinct cache remains fail-closed.
            const bool retainedPlainString = cellContentMatches && textCell
                && (version >= DRW::AC1021
                    || (version == DRW::AC1018
                        && cell.m_contents.front().m_value.m_valueString
                            == cell.m_contents.front().m_text))
                && cell.m_contents.front().m_value.m_dataType == 4
                && cell.m_contents.front().m_value.m_value.type() == DRW_Variant::STRING
                && cell.m_contents.front().m_value.m_value.content.s != nullptr
                && *cell.m_contents.front().m_value.m_value.content.s
                    == cell.m_contents.front().m_text;
            const bool valueMetadataWouldBeLost = cellContentMatches
                && (cell.m_contents.front().m_value.m_formatFlags != 0
                    || cell.m_contents.front().m_value.m_unitType != 0
                    || cell.m_contents.front().m_value.m_dataSize != 0u
                    || !cell.m_contents.front().m_value.m_formatString.empty()
                    || (!retainedPlainString
                        && !cell.m_contents.front().m_value.m_valueString.empty())
                    || cell.m_contents.front().m_value.m_handle != 0u
                    || !cell.m_contents.front().m_value.m_rawData.empty());
            if ((!textCell && !blockCell) || !cellContentMatches
                || valueMetadataWouldBeLost
                || (textCell && version >= DRW::AC1021
                    && cell.m_contents.front().m_value.m_value.type()
                        != DRW_Variant::INVALID
                    && !retainedPlainString)
                || cell.m_attributes.size() > maxCellAttributes
                || (!blockCell && !cell.m_attributes.empty())
                || cell.m_hasLinkedData || cell.m_dataLinkHandle != 0u
                || cell.m_linkedDataRowCount != 0
                || cell.m_linkedDataColumnCount != 0
                || cell.m_linkedDataUnknown != 0
                || !cell.m_toolTip.empty()
                // DXF TABLE has no serialized cell base-style ID field.
                || cell.m_styleId != 0 || cell.m_overrideStyleType != 1
                || cell.m_valueHandle != 0u
                || cell.m_textStyleHandle != 0u
                || (cell.m_textStyleOverrideHandle != 0u
                    && !legacyCellTextStyle)
                || (textCell && (cell.m_blockHandle != 0u
                                 || cell.m_blockScale != 1.0))
                || (blockCell
                    && (cell.m_blockHandle == 0u
                        || cell.m_blockHandle == DRW::NoHandle
                        || !std::isfinite(cell.m_blockScale)
                        || cell.m_blockScale <= 0.0))
                || cell.m_width != 0.0 || cell.m_height != 0.0
                || cell.m_geometryFlags != 0u || cell.m_geometryHandle != 0u
                || cell.m_geometryRecordFlags != 0u
                || cell.m_geometryTopLeft.x != 0.0
                || cell.m_geometryTopLeft.y != 0.0
                || cell.m_geometryTopLeft.z != 0.0
                || cell.m_geometryCenter.x != 0.0
                || cell.m_geometryCenter.y != 0.0
                || cell.m_geometryCenter.z != 0.0
                || cell.m_contentWidth != 0.0 || cell.m_contentHeight != 0.0
                || cell.m_geometryWidth != 0.0 || cell.m_geometryHeight != 0.0
                || cell.m_textColorMethod != 0u
                || cell.m_fillColorMethod != 0u
                || (!cell.m_textStyleName.empty()
                    && getTextStyleHandle(cell.m_textStyleName)
                        == DRW::NoHandle)
                || !std::isfinite(cell.m_rotation)
                || !std::isfinite(cell.m_textHeight) || cell.m_textHeight < 0.0
                || cell.m_flags < 0 || cell.m_edgeFlags < 0
                || cell.m_edgeFlags > 32767
                || cell.m_textAlignment < 0 || cell.m_textAlignment > 32767
                || cell.m_textColorRgb > 32767 || cell.m_fillColorRgb > 32767
                || cell.m_overrideFlags > static_cast<std::uint32_t>(
                       std::numeric_limits<int>::max())
                || cell.m_virtualEdgeFlags < 0 || cell.m_virtualEdgeFlags > 0xFF
                || (version < DRW::AC1021
                    && ((cell.m_overrideFlags != 0u && !legacyOverrides)
                        || cell.m_virtualEdgeFlags != 0 || cell.m_flags != 0
                        || (!cell.m_textStyleName.empty()
                            && !legacyCellTextStyle)
                        || (cell.m_textHeight != 0.0 && !legacyTextHeight)
                        || (cell.m_textAlignment != 0 && !legacyAlignment)
                        || (cell.m_textColorRgb >= 0
                            && !(textCell
                                && (cell.m_overrideFlags & 0x08u) != 0u))
                        || (cell.m_fillColorRgb >= 0
                            && !(textCell
                                && (cell.m_overrideFlags & 0x04u) != 0u))
                        || (cell.m_backgroundEnabled
                            && !(textCell
                                && (cell.m_overrideFlags & 0x02u) != 0u))))
                || (!legacyCoveredMerge && !cell.m_isMerged
                    && (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1))
                || (cell.m_isMerged
                    && (cell.m_mergedWidth <= 0 || cell.m_mergedHeight <= 0
                        || cell.m_mergedWidth > static_cast<int>(columns)
                        || cell.m_mergedHeight > static_cast<int>(rows)
                        || rowIndex + static_cast<std::size_t>(cell.m_mergedHeight) > rows))
                || (!legacyCoveredMerge && !cell.m_isMerged
                    && (!ent->m_content.m_mergedRanges.empty()
                        && cell.m_mergedWidth > 1))) {
                return failDxfWrite();
            }
            if (textCell) {
                const UTF8STRING text = tableCellText(cell);
                if (text.size() > maxTextBytes
                    || (cell.m_contents.front().m_value.m_dataType != 0
                        && cell.m_contents.front().m_value.m_dataType != 4))
                    return failDxfWrite();
            } else {
                const auto blockRecord = m_sourceBlockRecordHandles.find(
                    cell.m_blockHandle);
                if (blockRecord == m_sourceBlockRecordHandles.end()
                    || blockRecord->second == 0u
                    || cell.m_contents.front().m_value.m_dataType != 0)
                    return failDxfWrite();
                std::unordered_set<std::uint32_t> seenAttributeDefinitions;
                for (std::size_t attributeIndex = 0;
                     attributeIndex < cell.m_attributes.size();
                     ++attributeIndex) {
                    const DRW_TableCellAttribute& attribute =
                        cell.m_attributes[attributeIndex];
                    const auto emitted =
                        m_writingContext.sourceHandleToMintedMap.find(
                            attribute.m_attdefHandle);
                    const bool invalidAttribute = attribute.m_contentIndex != 0u
                        || attribute.m_index
                            != static_cast<int>(attributeIndex)
                        || attribute.m_attdefHandle == 0u
                        || attribute.m_attdefHandle == DRW::NoHandle
                        || attribute.m_text.size() > maxTextBytes
                        || !isSafeDxfRecordText(attribute.m_text)
                        || !seenAttributeDefinitions.insert(
                            attribute.m_attdefHandle).second
                        || emitted
                            == m_writingContext.sourceHandleToMintedMap.end()
                        || m_writingContext.ambiguousSourceHandles.count(
                               attribute.m_attdefHandle) != 0u
                        || m_writingContext.writtenSourceEntityHandles.count(
                               attribute.m_attdefHandle) != 1u
                        || remapObjectHandle(attribute.m_attdefHandle)
                            != emitted->second;
                    if (invalidAttribute) {
                        recordOperationDiagnostic(
                            DRW::OperationPhase::Entities,
                            DRW::OperationCause::ValidationFailure,
                            "table-cell-attribute-reference",
                            "TABLE block-cell ATTDEF handle is not uniquely emitted",
                            0, false, attribute.m_attdefHandle, true);
                        return failDxfWrite();
                    }
                }
            }
            if (cell.m_isMerged)
                ++mergedCellCount;
            for (std::size_t borderIndex = 0;
                 borderIndex < cell.m_borders.size(); ++borderIndex) {
                const DRW_TableBorder& border = cell.m_borders[borderIndex];
                const bool selectedLegacyEdge =
                    selectedLegacyBorder && borderIndex < 4u;
                if (border.m_colorMethod != 0u
                    || !isValidTableLineWeight(border.m_lineWeight)
                    || border.m_colorRgb < -1 || border.m_colorRgb > 32767
                    || (version < DRW::AC1021
                        && (border.m_colorRgb >= 0
                            || border.m_lineWeight != 0 || !border.m_visible
                            || border.m_hasDxfVisibility)
                        && !selectedLegacyEdge)
                    || (borderIndex >= 4u
                        && (border.m_lineWeight != 0 || !border.m_visible
                            || border.m_colorRgb != -1
                            || border.m_hasDxfVisibility)))
                    return failDxfWrite();
            }
        }
    }
    if (!legacyCoveredMerge) {
        if (mergedCellCount != ent->m_content.m_mergedRanges.size()
            || mergedCellCount > rows * columns)
            return failDxfWrite();
        // Explicit-anchor ranges must fit the live grid and cannot overlap.
        // Iterate occupied cells once: overlap fails immediately, bounding the
        // work and allocation by the already validated grid size.
        try {
            std::vector<std::uint8_t> occupancy(mergedCellCount == 0u ? 0u : rows * columns, 0u);
            for (const DRW_TableMergedRange& range : ent->m_content.m_mergedRanges) {
                if (range.m_topRow < 0 || range.m_leftColumn < 0
                    || range.m_bottomRow < range.m_topRow
                    || range.m_rightColumn < range.m_leftColumn
                    || static_cast<std::size_t>(range.m_bottomRow) >= rows
                    || static_cast<std::size_t>(range.m_rightColumn) >= columns)
                    return failDxfWrite();
                const std::size_t top = static_cast<std::size_t>(range.m_topRow);
                const std::size_t left = static_cast<std::size_t>(range.m_leftColumn);
                const std::size_t bottom = static_cast<std::size_t>(range.m_bottomRow);
                const std::size_t right = static_cast<std::size_t>(range.m_rightColumn);
                const DRW_TableCell& anchor = ent->m_content.m_rows[top].m_cells[left];
                if (!anchor.m_isMerged
                    || anchor.m_mergedWidth != static_cast<int>(right - left + 1u)
                    || anchor.m_mergedHeight != static_cast<int>(bottom - top + 1u))
                    return failDxfWrite();
                for (std::size_t row = top; row <= bottom; ++row) {
                    for (std::size_t column = left; column <= right; ++column) {
                        const std::size_t index = row * columns + column;
                        if (occupancy[index] != 0u)
                            return failDxfWrite();
                        occupancy[index] = 1u;
                    }
                }
            }
            // Non-anchor spans are emitted as one, so do not silently alter
            // a retained zero or other non-unit descriptor on merged grids.
            if (mergedCellCount != 0u) {
                for (const DRW_TableRow& row : ent->m_content.m_rows)
                    for (const DRW_TableCell& cell : row.m_cells)
                        if (!cell.m_isMerged
                            && (cell.m_mergedWidth != 1 || cell.m_mergedHeight != 1))
                            return failDxfWrite();
            }
        } catch (...) {
            return failDxfWrite();
        }
    }
    for (std::size_t column = 0; column < columns; ++column) {
        const DRW_TableColumn& tableColumn = ent->m_content.m_columns[column];
        // As with row and cell base-style IDs, DXF has no column-ID field.
        if (tableColumn.m_styleId != 0 || tableColumn.m_overrideStyleType != 3
            || !tableColumn.m_name.empty()
            || !std::isfinite(tableColumn.m_width)
            || tableColumn.m_width < 0.0)
            return failDxfWrite();
    }
    const auto hasDwgCmColor = [](const DRW_DwgCmColor& color) {
        return color.method != 0u || color.flags != 0u || color.index != 0u
            || color.rgb24 != -1 || color.hasRgbColor
            || !color.colorName.empty() || !color.bookName.empty()
            || color.sourceVersion != DRW::UNKNOWNV;
    };
    constexpr std::uint32_t rowAlignmentFlags[] = {
        0x00004000u, 0x00008000u, 0x00010000u
    };
    constexpr std::uint32_t rowTextColorFlags[] = {
        0x00000020u, 0x00000040u, 0x00000080u
    };
    constexpr std::uint32_t rowFillNoneFlags[] = {
        0x00000100u, 0x00000200u, 0x00000400u
    };
    constexpr std::uint32_t rowFillColorFlags[] = {
        0x00000800u, 0x00001000u, 0x00002000u
    };
    constexpr std::uint32_t rowTextStyleFlags[] = {
        0x00020000u, 0x00040000u, 0x00080000u
    };
    constexpr std::uint32_t rowTextHeightFlags[] = {
        0x00100000u, 0x00200000u, 0x00400000u
    };
    std::array<std::string, 3> rowTextStyleNames;
    const auto resolveTableRowTextStyle = [&](std::size_t index) {
        const bool selected =
            (ent->m_tableOverrideFlags & rowTextStyleFlags[index]) != 0u;
        const std::uint32_t sourceHandle =
            ent->m_tableRowTextStyleHandles[index];
        std::string name = ent->m_tableRowTextStyleNames[index];
        if (!selected)
            return sourceHandle == 0u && name.empty();
        if (sourceHandle != 0u) {
            if (sourceHandle == DRW::NoHandle
                || m_writingContext.ambiguousSourceHandles.count(sourceHandle))
                return false;
            const auto sourceName = m_sourceTextStyleNamesByHandle.find(
                sourceHandle);
            if (sourceName == m_sourceTextStyleNamesByHandle.end()
                || (!name.empty()
                    && dxfSymbolNameKey(name) != sourceName->second))
                return false;
            name = sourceName->second;
        }
        const std::string key = dxfSymbolNameKey(name);
        const auto emitted = textStyleMap.find(key);
        const std::size_t sourceNameMatches = static_cast<std::size_t>(
            std::count_if(m_sourceTextStyleNamesByHandle.begin(),
                          m_sourceTextStyleNamesByHandle.end(),
                [&key](const auto& sourceName) {
                    return sourceName.second == key;
                }));
        if (key.empty() || emitted == textStyleMap.end()
            || sourceNameMatches != 1u
            || !isSafeDxfRecordText(name))
            return false;
        rowTextStyleNames[index] = std::move(name);
        return true;
    };
    bool rowTextStylesResolved = true;
    for (std::size_t i = 0u; i < rowTextStyleNames.size(); ++i)
        rowTextStylesResolved = resolveTableRowTextStyle(i)
            && rowTextStylesResolved;
    const auto tableColorToDxf = [](const DRW_DwgCmColor& color,
                                    int& dxfColor) {
        if (color.flags != 0u || color.rgb24 != -1 || color.hasRgbColor
            || !color.colorName.empty() || !color.bookName.empty())
            return false;
        if (color.method == 0xC0u && color.index == 256u) {
            dxfColor = 256;
            return true;
        }
        if (color.method == 0xC1u && color.index == 0u) {
            dxfColor = 0;
            return true;
        }
        if (color.method == 0xC3u && color.index > 0u
            && color.index <= 255u) {
            dxfColor = static_cast<int>(color.index);
            return true;
        }
        return false;
    };
    const auto hasUnmappedTableRowAlignment = [&]() {
        for (std::size_t i = 0u; i < 3u; ++i) {
            const bool selected =
                (ent->m_tableOverrideFlags & rowAlignmentFlags[i]) != 0u;
            const int alignment = ent->m_tableRowAlignmentOverrides[i];
            if (selected ? (alignment < 1 || alignment > 9)
                         : (alignment != 0))
                return true;
        }
        return false;
    };
    const auto hasUnmappedTableRowHeights = [&]() {
        for (std::size_t i = 0u; i < 3u; ++i) {
            const bool selected =
                (ent->m_tableOverrideFlags & rowTextHeightFlags[i]) != 0u;
            const double value = ent->m_tableRowHeightOverrides[i];
            if (selected ? !std::isfinite(value)
                         : (value != 0.0 || !std::isfinite(value)))
                return true;
        }
        return false;
    };
    const auto hasUnmappedTableRowColors = [&]() {
        for (std::size_t i = 0u; i < 3u; ++i) {
            const bool textSelected =
                (ent->m_tableOverrideFlags & rowTextColorFlags[i]) != 0u;
            const bool fillSelected =
                (ent->m_tableOverrideFlags & rowFillColorFlags[i]) != 0u;
            const bool fillNoneSelected =
                (ent->m_tableOverrideFlags & rowFillNoneFlags[i]) != 0u;
            int ignoredColor = 0;
            if ((textSelected
                    ? !tableColorToDxf(ent->m_tableRowTextColors[i], ignoredColor)
                    : hasDwgCmColor(ent->m_tableRowTextColors[i]))
                || (fillSelected
                    ? !tableColorToDxf(ent->m_tableRowFillColors[i], ignoredColor)
                    : hasDwgCmColor(ent->m_tableRowFillColors[i]))
                || (!fillNoneSelected
                    && ent->m_tableRowFillNone[i]))
                return true;
        }
        return false;
    };
    const auto hasUnmappedTableBorders = [&]() {
        if (ent->m_borderLineweightOverrideFlags & ~0x0003FFFFu
            || ent->m_borderVisibilityOverrideFlags & ~0x0003FFFFu)
            return true;
        for (std::size_t i = 0u; i < 18u; ++i) {
            const bool lineweightSelected =
                (ent->m_borderLineweightOverrideFlags & (1u << i)) != 0u;
            const bool visibilitySelected =
                (ent->m_borderVisibilityOverrideFlags & (1u << i)) != 0u;
            const int rawLineweight = ent->m_tableBorderLineweights[i];
            const int signedLineweight = rawLineweight <= 32767
                ? rawLineweight : rawLineweight - 65536;
            if (lineweightSelected != ent->m_hasTableBorderLineweightOverrides[i]
                || (lineweightSelected
                    && (rawLineweight < 0 || rawLineweight > 65535
                        || !isValidTableLineWeight(signedLineweight)))
                || (!lineweightSelected && ent->m_tableBorderLineweights[i] != 0)
                || visibilitySelected != ent->m_hasTableBorderVisibilityOverrides[i]
                || (!visibilitySelected && ent->m_tableBorderVisibilities[i] != 0)
                || (visibilitySelected
                    && ent->m_tableBorderVisibilities[i] != 0
                    && ent->m_tableBorderVisibilities[i] != 1))
                return true;
        }
        return false;
    };
    if (ent->m_dataVersion < 0 || ent->m_dataVersion > 32767
        || (version < DRW::AC1024 && ent->m_dataVersion != 0)
        || ent->m_flowDirection < 0 || ent->m_flowDirection > 32767
        || ((ent->m_tableOverrideFlags & 0x00000004u) != 0u
            && ent->m_flowDirection > 1)
        || ((ent->m_tableOverrideFlags & 0x00000002u) != 0u
            && !ent->m_headerSuppressed)
        || ent->m_tableOverrideFlags > static_cast<std::uint32_t>(
               std::numeric_limits<int>::max())
        || (ent->m_tableOverrideFlags & ~0x007FFFFFu) != 0u
        || hasUnmappedTableRowAlignment()
        || hasUnmappedTableRowHeights()
        || !rowTextStylesResolved
        || hasUnmappedTableRowColors()
        || std::any_of(ent->m_tableBorderColors.begin(),
                       ent->m_tableBorderColors.end(), hasDwgCmColor)
        || ent->m_borderColorOverrideFlags > static_cast<std::uint32_t>(
               std::numeric_limits<int>::max())
        || ent->m_borderColorOverrideFlags != 0u
        || ent->m_borderLineweightOverrideFlags > static_cast<std::uint32_t>(
               std::numeric_limits<int>::max())
        || ent->m_borderVisibilityOverrideFlags > static_cast<std::uint32_t>(
               std::numeric_limits<int>::max())
        || hasUnmappedTableBorders()
        || !std::isfinite(ent->m_horizontalCellMargin)
        || !std::isfinite(ent->m_verticalCellMargin)
        || ent->m_horizontalCellMargin < 0.0
        || ent->m_verticalCellMargin < 0.0)
        return failDxfWrite();
    const std::uint32_t sourceOwnerBlockRecord =
        ent->m_ownerBlockRecordHandle;
    const std::uint32_t emittedOwnerBlockRecord =
        sourceOwnerBlockRecord == 0u ? 0u
        : (m_referenceResolver ? resolveReference(sourceOwnerBlockRecord)
                               : remapObjectHandle(sourceOwnerBlockRecord));
    if (ent->m_ownerBlockRecordHandle != 0u
        && (emittedOwnerBlockRecord == 0u
            || emittedOwnerBlockRecord == DRW::NoHandle))
        return failDxfWrite();

    if (std::any_of(ent->attlist.cbegin(), ent->attlist.cend(),
            [](const auto& attribute) {
                return attribute == nullptr
                    || !isValidDxfEntityFields(*attribute)
                    || !isSafeDxfRecordText(attribute->tag)
                    || !attribute->m_r2018OuterAnnotativeData.empty()
                    || attribute->m_r2018OuterAnnotativeUnknown != 0
                    || attribute->m_r2018OuterAnnotativeAppHandle != 0
                    || !attribute->m_r2018OuterAnnotativeAppIdName.empty();
            }))
        return failDxfWrite();

    EntityRecordScope scope(*this, ent);
    if (!preflightInsertTargetBody(ent))
        return false;
    struct AttributeHandleRollback {
        std::vector<std::pair<DRW_Attrib*, std::uint32_t>> handles;
        bool committed {false};
        ~AttributeHandleRollback() {
            if (!committed) {
                for (auto saved = handles.rbegin(); saved != handles.rend(); ++saved)
                    saved->first->handle = saved->second;
            }
        }
    } attributeState;
    if (!DRW::reserve(attributeState.handles,
                      static_cast<int>(ent->attlist.size())))
        return failDxfWrite();
    const bool hasAttribs = !ent->attlist.empty();
    const bool hasSequenceEnd = hasAttribs || ent->seqEndEntity != nullptr;
    writer->writeString(0, "ACAD_TABLE");
    if (!writeEntity(ent))
        return false;
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbBlockReference");
        if (hasSequenceEnd)
            writer->writeInt16(66, 1);
    }

    writer->writeUtf8String(2, blockName);
    writer->writeDouble(10, ent->basePoint.x);
    writer->writeDouble(20, ent->basePoint.y);
    writer->writeDouble(30, ent->basePoint.z);
    if (ent->xscale != 1.0)
        writer->writeDouble(41, ent->xscale);
    if (ent->yscale != 1.0)
        writer->writeDouble(42, ent->yscale);
    if (ent->zscale != 1.0)
        writer->writeDouble(43, ent->zscale);
    if (ent->angle != 0.0)
        writer->writeDouble(50, ent->angle * ARAD);
    if (ent->extPoint.x != 0 || ent->extPoint.y != 0 || ent->extPoint.z != 1) {
        writer->writeDouble(210, ent->extPoint.x);
        writer->writeDouble(220, ent->extPoint.y);
        writer->writeDouble(230, ent->extPoint.z);
    }

    writer->writeString(100, "AcDbTable");
    if (ent->m_tableStyleHandle != 0u) {
        const std::uint32_t emittedTableStyle = m_referenceResolver
            ? resolveReference(ent->m_tableStyleHandle)
            : remapObjectHandle(ent->m_tableStyleHandle);
        if (emittedTableStyle == 0u || emittedTableStyle == DRW::NoHandle)
            return failDxfWrite();
        writer->writeString(342,
            toHexStr(emittedTableStyle));
    }
    if (version >= DRW::AC1024)
        writer->writeInt16(280, ent->m_dataVersion);
    if (ent->m_ownerBlockRecordHandle != 0u)
        writer->writeString(343, toHexStr(emittedOwnerBlockRecord));

    DRW_Coord horizontal = ent->m_horizontalDirection;
    if (horizontal.x == 0.0 && horizontal.y == 0.0 && horizontal.z == 0.0)
        horizontal.x = 1.0;
    writer->writeDouble(11, horizontal.x);
    writer->writeDouble(21, horizontal.y);
    writer->writeDouble(31, horizontal.z);

    writer->writeInt32(90, ent->m_valueFlag);
    writer->writeInt32(91, static_cast<int>(rows));
    writer->writeInt32(92, static_cast<int>(columns));
    writer->writeInt32(93, static_cast<int>(ent->m_tableOverrideFlags));
    writer->writeInt32(94, static_cast<int>(ent->m_borderColorOverrideFlags));
    writer->writeInt32(95, static_cast<int>(ent->m_borderLineweightOverrideFlags));
    writer->writeInt32(96, static_cast<int>(ent->m_borderVisibilityOverrideFlags));

    for (const auto& row : ent->m_content.m_rows)
        writer->writeDouble(141, row.m_height);
    for (std::size_t column = 0; column < columns; ++column) {
        const double width = column < ent->m_content.m_columns.size()
            ? ent->m_content.m_columns[column].m_width
            : 0.0;
        writer->writeDouble(142, width);
    }

    for (std::size_t row = 0; row < rows; ++row) {
        for (std::size_t column = 0; column < columns; ++column) {
            const DRW_TableCell *cell = nullptr;
            cell = &ent->m_content.m_rows[row].m_cells[column];
            writer->writeInt16(171, cell->m_type);
            writer->writeInt16(172, cell->m_edgeFlags);
            writer->writeInt16(173, cell->m_isMerged ? 1 : 0);
            writer->writeInt16(174, cell->m_autoFit ? 1 : 0);
            const bool hasSpan = cell->m_isMerged
                || (legacyCoveredMerge && (cell->m_mergedWidth > 1 || cell->m_mergedHeight > 1));
            writer->writeInt16(175, hasSpan ? cell->m_mergedWidth : 1);
            writer->writeInt16(176, hasSpan ? cell->m_mergedHeight : 1);
            if (version >= DRW::AC1021) {
                writer->writeInt32(91, static_cast<int>(cell->m_overrideFlags));
                writer->writeInt16(178, cell->m_virtualEdgeFlags);
                writer->writeInt32(92, cell->m_flags);
            } else if (cell->m_overrideFlags != 0u
                       || (!legacyPresence.empty()
                           && (legacyPresence[row * columns + column] & 1u) != 0u)) {
                writer->writeInt16(177, static_cast<int>(cell->m_overrideFlags));
                writer->writeInt16(178, 0);
            }
            writer->writeDouble(145, cell->m_rotation);

            if (version >= DRW::AC1021) {
                if (!cell->m_textStyleName.empty())
                    writer->writeUtf8String(7, cell->m_textStyleName);
                if (cell->m_textHeight != 0.0)
                    writer->writeDouble(140, cell->m_textHeight);
                if (cell->m_textAlignment != 0)
                    writer->writeInt16(170, cell->m_textAlignment);
                if (cell->m_textColorRgb >= 0)
                    writer->writeInt16(64, cell->m_textColorRgb);
                if (cell->m_fillColorRgb >= 0)
                    writer->writeInt16(63, cell->m_fillColorRgb);
                if (cell->m_backgroundEnabled)
                    writer->writeInt16(283, 1);
            } else if (version == DRW::AC1018
                       && (cell->m_overrideFlags & 0x10u) != 0u) {
                writer->writeUtf8String(7,
                    legacyCellTextStyleNames[row * columns + column]);
            }

            static const int borderColorCodes[] = {69, 65, 66, 68};
            static const int borderWeightCodes[] = {279, 275, 276, 278};
            static const int borderVisibleCodes[] = {289, 285, 286, 288};
            static constexpr std::uint32_t borderColorFlags[] = {
                0x00000040u, 0x00000080u, 0x00000100u, 0x00000200u
            };
            static constexpr std::uint32_t borderLineweightFlags[] = {
                0x00000400u, 0x00000800u, 0x00001000u, 0x00002000u
            };
            static constexpr std::uint32_t borderVisibilityFlags[] = {
                0x00004000u, 0x00008000u, 0x00010000u, 0x00020000u
            };
            const bool legacyCellOverride =
                selectedLegacyCellOverride(*cell);
            for (std::size_t border = 0; border < 4u; ++border) {
                const DRW_TableBorder& value = cell->m_borders[border];
                if ((version >= DRW::AC1021
                     || (legacyCellOverride
                         && (cell->m_overrideFlags
                             & borderColorFlags[border]) != 0u))
                    && value.m_colorRgb >= 0)
                    writer->writeInt16(borderColorCodes[border],
                                       value.m_colorRgb);
                if ((version >= DRW::AC1021
                     || (legacyCellOverride
                         && (cell->m_overrideFlags
                             & borderLineweightFlags[border]) != 0u))
                    && ((legacyCellOverride
                         && (cell->m_overrideFlags
                             & borderLineweightFlags[border]) != 0u)
                        || value.m_lineWeight != 0))
                    writer->writeInt16(borderWeightCodes[border],
                                       value.m_lineWeight);
                if (version >= DRW::AC1021
                    || (legacyCellOverride
                        && (cell->m_overrideFlags
                            & borderVisibilityFlags[border]) != 0u)) {
                    if (value.m_hasDxfVisibility || !value.m_visible)
                        writer->writeInt16(borderVisibleCodes[border],
                                           value.m_visible ? 1 : 0);
                }
            }

            if (cell->m_type == 2) {
                const std::uint32_t blockHandle =
                    remapObjectHandle(cell->m_blockHandle);
                if (blockHandle == 0u)
                    return failDxfWrite();
                writer->writeString(340, toHexStr(blockHandle));
                if (cell->m_blockScale != 1.0)
                    writer->writeDouble(144, cell->m_blockScale);
                if (!cell->m_attributes.empty() || (!legacyPresence.empty()
                    && (legacyPresence[row * columns + column] & 2u) != 0u)) {
                    writer->writeInt16(179,
                        static_cast<int>(cell->m_attributes.size()));
                    for (const DRW_TableCellAttribute& attribute :
                         cell->m_attributes) {
                        writer->writeString(331, toHexStr(
                            remapObjectHandle(attribute.m_attdefHandle)));
                        writer->writeUtf8String(300, attribute.m_text);
                    }
                }
                if (version == DRW::AC1018 && (cell->m_overrideFlags & 0x01u) != 0u)
                    writer->writeInt16(170, cell->m_textAlignment);
                continue;
            }

            const UTF8STRING text = tableCellText(*cell);
            if (version >= DRW::AC1021) {
                const DRW_CadValue& value = cell->m_contents.front().m_value;
                const bool retainedString = value.m_dataType == 4
                    && value.m_value.type() == DRW_Variant::STRING
                    && value.m_value.content.s != nullptr;
                // Authored text has no source cache. For a long authored
                // value, leave that optional cache empty rather than emit an
                // oversized group 302. A retained cache is never truncated.
                const std::string& cache = retainedString ? value.m_valueString
                    : (text.size() <= 255u ? text : value.m_valueString);
                if (!writer->writeUtf8String(301, "CELL_VALUE")
                    || !writer->writeInt32(93, 0)
                    || !writer->writeInt32(90, 4)
                    || !writer->writeUtf8Chunks(text, 2, 1, 250u)
                    || !writer->writeInt32(94, 0)
                    || !writer->writeUtf8String(300, "")
                    || !writer->writeUtf8StringBounded(302, cache, 255u)
                    || !writer->writeUtf8String(304, "ACVALUE_END"))
                    return false;
            } else if (!writer->writeUtf8Chunks(text, 2, 1, 250u)) {
                return false;
            }
            if (version == DRW::AC1018) {
                if ((cell->m_overrideFlags & 0x01u) != 0u)
                    writer->writeInt16(170, cell->m_textAlignment);
                if ((cell->m_overrideFlags & 0x20u) != 0u)
                    writer->writeDouble(140, cell->m_textHeight);
                if ((cell->m_overrideFlags & 0x08u) != 0u)
                    writer->writeInt16(64, cell->m_textColorRgb);
                if ((cell->m_overrideFlags & 0x04u) != 0u)
                    writer->writeInt16(63, cell->m_fillColorRgb);
                if ((cell->m_overrideFlags & 0x02u) != 0u)
                    writer->writeInt16(283,
                        cell->m_backgroundEnabled ? 1 : 0);
            }
        }
    }

    if (ent->m_flowDirection != 0
        || (ent->m_tableOverrideFlags & 0x00000004u) != 0u)
        writer->writeInt16(70, ent->m_flowDirection);
    if (ent->m_horizontalCellMargin != 0.0
        || (ent->m_tableOverrideFlags & 0x00000008u) != 0u)
        writer->writeDouble(40, ent->m_horizontalCellMargin);
    if (ent->m_verticalCellMargin != 0.0
        || (ent->m_tableOverrideFlags & 0x00000010u) != 0u)
        writer->writeDouble(41, ent->m_verticalCellMargin);
    if (ent->m_titleSuppressed
        || (ent->m_tableOverrideFlags & 0x00000001u) != 0u)
        writer->writeInt16(280, ent->m_titleSuppressed ? 1 : 0);
    if (ent->m_headerSuppressed
        || (ent->m_tableOverrideFlags & 0x00000002u) != 0u)
        writer->writeInt16(281, ent->m_headerSuppressed ? 1 : 0);
    for (std::size_t i = 0u; i < 3u; ++i) {
        if ((ent->m_tableOverrideFlags & rowTextStyleFlags[i]) != 0u)
            writer->writeUtf8String(7, rowTextStyleNames[i]);
    }
    for (std::size_t i = 0u; i < 3u; ++i) {
        if ((ent->m_tableOverrideFlags & rowTextHeightFlags[i]) != 0u)
            writer->writeDouble(140, ent->m_tableRowHeightOverrides[i]);
    }
    for (std::size_t i = 0u; i < 3u; ++i) {
        if ((ent->m_tableOverrideFlags & rowAlignmentFlags[i]) != 0u)
            writer->writeInt16(170, ent->m_tableRowAlignmentOverrides[i]);
    }
    for (std::size_t i = 0u; i < 3u; ++i) {
        if ((ent->m_tableOverrideFlags & rowFillColorFlags[i]) != 0u) {
            int color = 0;
            if (!tableColorToDxf(ent->m_tableRowFillColors[i], color))
                return failDxfWrite();
            writer->writeInt16(63, color);
        }
    }
    for (std::size_t i = 0u; i < 3u; ++i) {
        if ((ent->m_tableOverrideFlags & rowTextColorFlags[i]) != 0u) {
            int color = 0;
            if (!tableColorToDxf(ent->m_tableRowTextColors[i], color))
                return failDxfWrite();
            writer->writeInt16(64, color);
        }
    }
    for (std::size_t i = 0u; i < 3u; ++i) {
        if ((ent->m_tableOverrideFlags & rowFillNoneFlags[i]) != 0u)
            writer->writeInt16(283,
                ent->m_tableRowFillNone[i] ? 0 : 1);
    }
    for (std::size_t slot = 0u; slot < 18u; ++slot) {
        if ((ent->m_borderLineweightOverrideFlags & (1u << slot)) == 0u)
            continue;
        const int raw = ent->m_tableBorderLineweights[slot];
        const int signedLineweight = raw <= 32767 ? raw : raw - 65536;
        writer->writeInt16(274 + static_cast<int>(slot % 6u),
                           signedLineweight);
    }
    for (std::size_t slot = 0u; slot < 18u; ++slot) {
        if ((ent->m_borderVisibilityOverrideFlags & (1u << slot)) == 0u)
            continue;
        // DWG stores 0=visible / 1=invisible; TABLE DXF stores the inverse.
        writer->writeInt16(284 + static_cast<int>(slot % 6u),
            ent->m_tableBorderVisibilities[slot] == 0 ? 1 : 0);
    }

    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (hasSequenceEnd) {
        const std::uint32_t tableHandle = ent->handle;
        for (const auto& attribute : ent->attlist) {
            attributeState.handles.emplace_back(attribute.get(),
                                                attribute->handle);
            if (!writeAttrib(attribute.get(), tableHandle))
                return false;
        }
        if (!writeSequenceEnd(ent->seqEndEntity.get(), tableHandle))
            return false;
    }
    if (writer->hasWriteError())
        return false;
    attributeState.committed = true;
    return true;
}

bool dxfRW::writeTableStyle(
    DRW_TableStyle *ent, const std::list<DRW_Textstyle>& textStyles) {
    const auto reject = [this](const char *message) {
        DRW_DBG("DXF TABLESTYLE rejected: ");
        DRW_DBG(message);
        DRW_DBG("\n");
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "tablestyle-unsupported-profile", message);
        return failDxfWrite();
    };
    const auto safeColorText = [](const std::string& value) {
        return value.size() <= 1024u * 1024u
            && isSafeDxfRecordText(value)
            && value.find('$') == std::string::npos;
    };
    const auto validR24Color = [&safeColorText](
            int value, const DRW_TableStyleCmcColor& cmc) {
        const std::uint8_t nameFlags = static_cast<std::uint8_t>(
            (cmc.m_name.empty() ? 0u : 0x01u)
            | (cmc.m_bookName.empty() ? 0u : 0x02u));
        const bool combinedNameFits = cmc.m_bookName.empty()
            || (!cmc.m_name.empty()
                && cmc.m_bookName.size() < 1024u * 1024u
                && cmc.m_name.size() <= 1024u * 1024u
                    - cmc.m_bookName.size() - 1u);
        if (value < 0 || value > 256 || cmc.m_rgb < -1
            || cmc.m_rgb > 0xFFFFFF || cmc.m_reservedIndex != 0u
            || !safeColorText(cmc.m_name)
            || !safeColorText(cmc.m_bookName) || !combinedNameFits
            || (cmc.m_flags != 0u && cmc.m_flags != nameFlags))
            return false;
        switch (cmc.m_method) {
        case 0:
            // DXF has no CMC method byte. A present RGB value selects the
            // canonical C2 form on readback; names still require that RGB
            // base so the emitted 430 tag is parseable as a color-book color.
            return cmc.m_rgb >= 0
                || (cmc.m_name.empty() && cmc.m_bookName.empty());
        case 0xC1:
            return cmc.m_rgb < 0 && cmc.m_name.empty()
                && cmc.m_bookName.empty() && value == 0;
        case 0xC2:
            return cmc.m_rgb >= 0;
        case 0xC3:
            return cmc.m_rgb < 0 && cmc.m_name.empty()
                && cmc.m_bookName.empty() && value > 0 && value < 256;
        default:
            return false;
        }
    };
    const auto validR24BackgroundColor = [&validR24Color](
            int value, const DRW_TableStyleCmcColor& cmc) {
        return validR24Color(value, cmc)
            || (value == 256
                && (cmc.m_rgb < 0 || cmc.hasRawDwgPackedValue())
                && cmc.m_name.empty()
                && cmc.m_bookName.empty() && cmc.m_method == 0xC8u
                && cmc.m_flags == 0u && cmc.m_reservedIndex == 0u);
    };
    const auto scalarColorIsDxfRepresentable = [](
            int color, const DRW_TableStyleCmcColor& cmc) {
        const std::uint8_t canonical = color == 0 ? 0xC1u
            : color >= 1 && color <= 255 ? 0xC3u : 0u;
        const bool common = cmc.m_name.empty() && cmc.m_bookName.empty()
            && cmc.m_reservedIndex == 0 && cmc.m_flags == 0;
        if (cmc.m_method == 0xC8u)
            return color == 256 && common
                && (cmc.m_rgb < 0 || cmc.hasRawDwgPackedValue());
        return cmc.m_rgb == -1 && common
            && (cmc.m_method == 0 || cmc.m_method == canonical);
    };
    const auto contentFormatColorIsDxfRepresentable =
        [&scalarColorIsDxfRepresentable](
            const DRW_TableStyleContentFormat& format) {
            return scalarColorIsDxfRepresentable(
                format.m_contentColor, format.m_contentColorCmc);
        };
    const auto validValueDataType = [](int value) {
        switch (value) {
        case 0: case 1: case 2: case 4: case 8: case 16:
        case 32: case 64: case 128: case 256: case 512:
            return true;
        default:
            return false;
        }
    };
    const auto validValueUnitType = [](int value) {
        return value == 0 || value == 1 || value == 2
            || value == 4 || value == 8 || value == 0x10
            || value == 0x20 || value == 0x10000;
    };
    const auto validR24ValueUnitType = [](int value) {
        return value == 0 || value == 1 || value == 2
            || value == 4 || value == 8;
    };
    const auto validR24ContentLayout = [](std::uint32_t value) {
        return value == 1u || value == 2u || value == 4u;
    };
    const auto validR24CellAlignment = [](int value) {
        return value >= 1 && value <= 9;
    };
    const auto validR24StyleOverrides = [](std::uint32_t value) {
        return (value & ~std::uint32_t{0x7FFFFu}) == 0u;
    };
    const auto validR24LineWeight = [](int value) {
        static constexpr std::array<int, 27> lineWeights{{
            -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
            50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200,
            211
        }};
        return std::find(lineWeights.begin(), lineWeights.end(), value)
            != lineWeights.end();
    };
    const auto validR24ContentOverrides = [](
            const DRW_TableStyleContentFormat& format) {
        return (format.m_propertyOverrideFlags
                    & ~std::uint32_t{0x1FFu}) == 0u
            && (format.m_propertyFlags & ~std::uint32_t{0x100u}) == 0u
            && (format.m_propertyFlags
                & ~format.m_propertyOverrideFlags) == 0u;
    };
    if (!preflightDxfWrite())
        return reject("TABLESTYLE writer is already in a failed state");
    if (ent == nullptr)
        return reject("TABLESTYLE object is null");
    if (version < DRW::AC1021)
        return reject("TABLESTYLE requires DXF R2007 or later");
    if (ent->handle == 0 || ent->handle == DRW::NoHandle)
        return reject("TABLESTYLE has no writable source handle");
    if (ent->parentHandle == 0 || ent->parentHandle == DRW::NoHandle)
        return reject("TABLESTYLE has no writable parent dictionary handle");
    if (ent->m_name.size() > 255u)
        return reject("TABLESTYLE name exceeds the supported byte length");
    if (!isSafeDxfRecordText(ent->m_name))
        return reject("TABLESTYLE name has unsupported DXF text");

    if (ent->m_r24PrefixPresent) {
        const auto failR24 = [&reject](const char *message) {
            return reject(message);
        };
        const auto r24TextStyleHandleSupported = [this, &textStyles](
                std::uint32_t sourceHandle) {
            if (sourceHandle == 0u)
                return true;
            const DRW_Textstyle *sourceStyle = nullptr;
            std::size_t sourceMatches = 0u;
            for (const DRW_Textstyle& style : textStyles) {
                if (style.handle == sourceHandle) {
                    sourceStyle = &style;
                    ++sourceMatches;
                }
            }
            if (sourceMatches != 1u || sourceStyle == nullptr
                || sourceStyle->name.empty()
                || !isSafeDxfRecordText(sourceStyle->name))
                return false;
            const std::string key = dxfSymbolNameKey(sourceStyle->name);
            const auto emitted = textStyleMap.find(key);
            const std::uint32_t resolved = m_referenceResolver
                ? resolveReference(sourceHandle)
                : remapObjectHandle(sourceHandle);
            return !key.empty() && emitted != textStyleMap.end()
                && emitted->second != 0u && emitted->second == resolved;
        };
        const auto r24BorderLineTypeSupported = [this](
                const DRW_TableStyleBorder& border) {
            return border.m_lineTypeHandle == 0u
                || dxfWriteSourceLinetypeTargetHandle(
                    border.m_lineTypeHandle) != 0u;
        };
        const auto validR24Margins = [](
                const DRW_TableStyleCellStyle& style) {
            const bool unflaggedValuesAreZero =
                style.m_verticalMargin == 0.0
                && style.m_horizontalMargin == 0.0
                && style.m_bottomMargin == 0.0
                && style.m_rightMargin == 0.0
                && style.m_marginHorizontalSpacing == 0.0
                && style.m_marginVerticalSpacing == 0.0;
            if (style.m_marginOverrideFlags == 0)
                return unflaggedValuesAreZero;
            const auto validMargin = [](double value) {
                return std::isfinite(value) && value >= 0.0;
            };
            return style.m_marginOverrideFlags == 1
                && validMargin(style.m_verticalMargin)
                && validMargin(style.m_horizontalMargin)
                && validMargin(style.m_bottomMargin)
                && validMargin(style.m_rightMargin)
                && validMargin(style.m_marginHorizontalSpacing)
                && validMargin(style.m_marginVerticalSpacing);
        };
        const auto validR24Style = [&](
                const DRW_TableStyleCellStyle& style,
                int expectedId, int expectedClass,
                const char *expectedName, std::size_t expectedBorderCount,
                bool hasTextStyle) {
            const DRW_TableStyleContentFormat& format =
                style.m_contentFormat;
            if (style.m_type != 5 || !style.m_hasData
                || !validR24StyleOverrides(style.m_propertyOverrideFlags)
                || (style.m_mergeFlags & ~std::uint32_t{0x18000u}) != 0u
                || !validR24BackgroundColor(style.m_backgroundColor,
                                            style.m_backgroundColorCmc)
                || !validR24ContentLayout(style.m_contentLayout)
                || !validR24ContentOverrides(format)
                || !validValueDataType(format.m_valueDataType)
                || !validR24ValueUnitType(format.m_valueUnitType)
                || format.m_valueFormatString.size() > 1024u * 1024u
                || !isSafeDxfRecordText(format.m_valueFormatString)
                || !std::isfinite(format.m_rotation)
                || !std::isfinite(format.m_blockScale)
                || !validR24CellAlignment(format.m_cellAlignment)
                || !validR24Color(format.m_contentColor,
                                  format.m_contentColorCmc)
                || !r24TextStyleHandleSupported(
                    format.m_textStyleHandle)
                || ((format.m_textStyleHandle != 0u) != hasTextStyle)
                || !std::isfinite(format.m_textHeight)
                || format.m_textHeight < 0.0
                || !validR24Margins(style)
                || style.m_id != expectedId
                || style.m_styleClass != expectedClass
                || style.m_name != expectedName
                || style.m_borders.size() != expectedBorderCount)
                return false;
            for (std::size_t index = 0; index < style.m_borders.size();
                 ++index) {
                const DRW_TableStyleBorder& border = style.m_borders[index];
                if (border.m_edgeFlags != (1 << index)
                    || (border.m_propertyOverrideFlags & ~0x3F) != 0
                    || (border.m_borderType != 1
                        && border.m_borderType != 2)
                    || !validR24Color(border.m_color, border.m_colorCmc)
                    || !validR24LineWeight(border.m_lineWeight)
                    || !r24BorderLineTypeSupported(border)
                    || (border.m_visible != 0 && border.m_visible != 1)
                    || !std::isfinite(border.m_doubleLineSpacing)
                    || border.m_doubleLineSpacing < 0.0)
                    return false;
            }
            return true;
        };
        if (version < DRW::AC1024)
            return failR24("R24 TABLESTYLE requires DXF R2010 or later");
        if (ent->m_r24ClassVersion != 0u
            || (ent->m_r24UnknownValue1 != 0
                && ent->m_r24UnknownValue1 != 8)
            || ent->m_r24UnknownValue2 != 101
            || ent->m_unknownHandle != 0u) {
            DRW_DBG("R24 TABLESTYLE prefix source values: handle=");
            DRW_DBGH(ent->handle);
            DRW_DBG(" class-version=");
            DRW_DBG(static_cast<unsigned>(ent->m_r24ClassVersion));
            DRW_DBG(" value1=");
            DRW_DBG(ent->m_r24UnknownValue1);
            DRW_DBG(" value2=");
            DRW_DBG(ent->m_r24UnknownValue2);
            DRW_DBG(" handle-ref=");
            DRW_DBGH(ent->m_unknownHandle);
            DRW_DBG("\n");
            return failR24("R24 TABLESTYLE prefix is outside the witnessed source profile");
        }
        if (ent->m_flowDirection != 0 || ent->m_flags != 0
            || ent->m_horizontalCellMargin != 0.0
            || ent->m_verticalCellMargin != 0.0
            || ent->m_titleSuppressed || ent->m_headerSuppressed
            || !ent->m_rowStyles.empty() || ent->m_cellStyles.size() != 3u)
            return failR24("R24 TABLESTYLE contains unrepresented legacy fields or style count");
        const auto& tableBorders = ent->m_tableCellStyle.m_borders;
        const bool witnessedTableBorders = tableBorders.empty()
            || (tableBorders.size() == 6u
                && std::all_of(tableBorders.begin(), tableBorders.end(),
                    [](const DRW_TableStyleBorder& border) {
                        return border.m_propertyOverrideFlags == 0
                            && border.m_borderType == 1 && border.m_color == 0
                            && border.m_colorCmc.m_method == 0xC1u
                            && border.m_lineWeight == -2
                            && border.m_lineTypeHandle == 0u
                            && border.m_visible == 0
                            && border.m_doubleLineSpacing == 0.045;
                    }));
        if (!ent->m_tableCellStyle.m_hasData
            || ent->m_tableCellStyle.m_id != 4
            || ent->m_tableCellStyle.m_styleClass != 2
            || ent->m_tableCellStyle.m_name != "Table"
            || !witnessedTableBorders
            || !validR24Style(ent->m_tableCellStyle, 4, 2, "Table",
                              tableBorders.size(), false))
            return failR24("R24 TABLESTYLE default Table cell style is outside the witnessed profile");
        constexpr int kIds[] = {1, 2, 3};
        constexpr int kClasses[] = {1, 1, 2};
        constexpr const char *kNames[] = {"_TITLE", "_HEADER", "_DATA"};
        for (std::size_t index = 0; index < ent->m_cellStyles.size();
             ++index) {
            if (!validR24Style(ent->m_cellStyles[index], kIds[index],
                               kClasses[index], kNames[index],
                               6u, true))
                return failR24("R24 TABLESTYLE cell style is outside the witnessed title/header/data profile");
        }
        for (const DRW_DwgSubrecordRange& range : ent->m_subrecordRanges) {
            if (!range.m_parseComplete)
                return failR24("R24 TABLESTYLE contains an incomplete parsed subrecord");
        }

        const std::uint32_t handle = remapObjectHandle(ent->handle);
        if (handle == 0u || isDxfFixedOutputHandle(handle)
            || !reserveHandle(handle))
            return failR24("R24 TABLESTYLE identity is not uniquely writable");
        RecordStateScope state(*this, ent);
        DxfWriterRecordScope record(*writer);
        bool written = writer->writeString(0, "TABLESTYLE")
            && writer->writeString(5, toHexStr(handle))
            && writeTableEntryAppData(*ent);
        if (!written)
            return failDxfWrite();
        writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
        written = writer->writeString(100, "AcDbTableStyle")
            && writer->writeInt16(70, ent->m_flowDirection)
            && writer->writeUtf8String(3, ent->m_name);
        const auto writeColor = [this](
                int color, const DRW_TableStyleCmcColor& cmc) {
            const int dxfColor = cmc.m_method == 0xC8u ? 257 : color;
            if (!writer->writeInt16(62,
                    static_cast<std::int16_t>(dxfColor))
                || (cmc.m_method != 0xC8u && cmc.m_rgb >= 0
                    && !writer->writeInt32(420, cmc.m_rgb)))
                return false;
            if (cmc.m_name.empty())
                return cmc.m_bookName.empty();
            std::string colorName;
            try {
                if (!cmc.m_bookName.empty()) {
                    colorName.reserve(cmc.m_bookName.size() + 1u
                        + cmc.m_name.size());
                    colorName.append(cmc.m_bookName);
                    colorName.push_back('$');
                }
                colorName.append(cmc.m_name);
            } catch (...) {
                return false;
            }
            return writer->writeUtf8String(430, colorName);
        };
        const auto writeContent = [this, &writeColor](
                const DRW_TableStyleContentFormat& format) {
            const std::uint32_t textStyleHandle =
                format.m_textStyleHandle == 0u ? 0u
                : m_referenceResolver
                    ? resolveReference(format.m_textStyleHandle)
                    : remapObjectHandle(format.m_textStyleHandle);
            if (format.m_textStyleHandle != 0u
                && textStyleHandle == DRW::NoHandle) {
                DRW_DBG("DXF R24 TABLESTYLE unresolved content text style\n");
                return false;
            }
            bool ok = true;
            const auto step = [&ok](const char *field, auto&& emit) {
                if (!ok)
                    return;
                if (!emit()) {
                    DRW_DBG("DXF R24 TABLESTYLE content-format field failed: ");
                    DRW_DBG(field); DRW_DBG("\n");
                    ok = false;
                }
            };
            step("marker", [&]() { return writer->writeString(300, "CONTENTFORMAT"); });
            step("begin", [&]() { return writer->writeString(1, "CONTENTFORMAT_BEGIN"); });
            step("property overrides", [&]() { return writer->writeInt32(90, static_cast<std::int32_t>(format.m_propertyOverrideFlags)); });
            step("property flags", [&]() { return writer->writeInt32(91, static_cast<std::int32_t>(format.m_propertyFlags)); });
            step("data type", [&]() { return writer->writeInt32(92, format.m_valueDataType); });
            step("unit type", [&]() { return writer->writeInt32(93, format.m_valueUnitType); });
            step("format string", [&]() { return writer->writeUtf8String(300, format.m_valueFormatString); });
            step("rotation", [&]() { return writer->writeDouble(40, format.m_rotation); });
            step("block scale", [&]() { return writer->writeDouble(140, format.m_blockScale); });
            step("alignment", [&]() { return writer->writeInt32(94, format.m_cellAlignment); });
            step("content color", [&]() { return writeColor(format.m_contentColor, format.m_contentColorCmc); });
            step("text style handle", [&]() { return writer->writeString(340, toHexStr(textStyleHandle)); });
            step("text height", [&]() { return writer->writeDouble(144, format.m_textHeight); });
            step("end", [&]() { return writer->writeString(309, "CONTENTFORMAT_END"); });
            return ok;
        };
        const auto writeRichCellStyle = [this, &writeColor, &writeContent](
                const DRW_TableStyleCellStyle& style) {
            bool ok = writer->writeString(1, "TABLEFORMAT_BEGIN")
                && writer->writeInt32(90, style.m_type)
                && writer->writeInt16(170, style.m_hasData ? 1 : 0)
                && writer->writeInt32(91,
                    static_cast<std::int32_t>(style.m_propertyOverrideFlags))
                && writer->writeInt32(92,
                    static_cast<std::int32_t>(style.m_mergeFlags))
                && writeColor(style.m_backgroundColor,
                              style.m_backgroundColorCmc)
                && writer->writeInt32(93,
                    static_cast<std::int32_t>(style.m_contentLayout))
                && writeContent(style.m_contentFormat)
                && writer->writeInt16(171,
                    static_cast<std::int16_t>(style.m_marginOverrideFlags));
            if (ok && style.m_marginOverrideFlags != 0) {
                ok = writer->writeString(301, "MARGIN")
                    && writer->writeString(1, "CELLMARGIN_BEGIN")
                    && writer->writeDouble(40, style.m_verticalMargin)
                    && writer->writeDouble(40, style.m_horizontalMargin)
                    && writer->writeDouble(40, style.m_bottomMargin)
                    && writer->writeDouble(40, style.m_rightMargin)
                    && writer->writeDouble(40,
                        style.m_marginHorizontalSpacing)
                    && writer->writeDouble(40,
                        style.m_marginVerticalSpacing)
                    && writer->writeString(309, "CELLMARGIN_END");
            }
            ok = ok && writer->writeInt32(94,
                static_cast<std::int32_t>(style.m_borders.size()));
            for (const DRW_TableStyleBorder& border : style.m_borders) {
                const std::uint32_t lineTypeHandle =
                    border.m_lineTypeHandle == 0u ? 0u
                    : dxfWriteSourceLinetypeTargetHandle(
                        border.m_lineTypeHandle);
                if (border.m_lineTypeHandle != 0u
                    && lineTypeHandle == 0u)
                    return failDxfWrite();
                ok = ok && writer->writeInt32(95, border.m_edgeFlags)
                    && writer->writeString(302, "GRIDFORMAT")
                    && writer->writeString(1, "GRIDFORMAT_BEGIN")
                    && writer->writeInt32(90,
                        border.m_propertyOverrideFlags)
                    && writer->writeInt32(91, border.m_borderType)
                    && writeColor(border.m_color, border.m_colorCmc)
                    && writer->writeInt32(92, border.m_lineWeight)
                    && writer->writeString(340, toHexStr(lineTypeHandle))
                    && writer->writeInt32(93, border.m_visible)
                    && writer->writeDouble(40,
                        border.m_doubleLineSpacing)
                    && writer->writeString(309, "GRIDFORMAT_END");
            }
            ok = ok && writer->writeString(309, "TABLEFORMAT_END")
                && writer->writeString(1, "CELLSTYLE_BEGIN")
                && writer->writeInt32(90, style.m_id)
                && writer->writeInt32(91, style.m_styleClass)
                && writer->writeUtf8String(300, style.m_name)
                && writer->writeString(309, "CELLSTYLE_END");
            if (!ok) {
                DRW_DBG("DXF R24 TABLESTYLE style serialization failed id=");
                DRW_DBG(style.m_id); DRW_DBG("\n");
            }
            return ok;
        };
        written = written && writeRichCellStyle(ent->m_tableCellStyle);
        for (const DRW_TableStyleCellStyle& style : ent->m_cellStyles)
            written = written && writeRichCellStyle(style);
        if (!written) {
            DRW_DBG("DXF R24 TABLESTYLE rich style serialization failed\n");
            return failDxfWrite();
        }
        if (!ent->extData.empty() && !writeExtData(ent->extData)) {
            DRW_DBG("DXF R24 TABLESTYLE XDATA serialization failed\n");
            return failDxfWrite();
        }
        if (writer->hasWriteError() || !preflightDxfWrite()
            || !promoteMintedDxfWriteObjectIdentity(ent->handle, handle)
            || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
            || !record.commit()) {
            DRW_DBG("DXF R24 TABLESTYLE final writer commit failed\n");
            return failDxfWrite();
        }
        state.commit();
        return true;
    }

    if (ent->m_flowDirection < 0 || ent->m_flowDirection > 1)
        return reject("TABLESTYLE flow direction is outside the DXF domain");
    if (ent->m_flags < 0
        || ent->m_flags > std::numeric_limits<std::uint16_t>::max())
        return reject("TABLESTYLE flags are outside the DXF domain");
    if (!std::isfinite(ent->m_horizontalCellMargin)
        || ent->m_horizontalCellMargin < 0.0)
        return reject("TABLESTYLE horizontal cell margin is invalid");
    if (!std::isfinite(ent->m_verticalCellMargin)
        || ent->m_verticalCellMargin < 0.0)
        return reject("TABLESTYLE vertical cell margin is invalid");
    if (ent->m_rowStyles.size() != 3u) {
        DRW_DBG("DXF TABLESTYLE legacyRowStyles/richCellStyles/tableHasData/tableId/tableClass=");
        DRW_DBG(ent->m_rowStyles.size()); DRW_DBG("/");
        DRW_DBG(ent->m_cellStyles.size()); DRW_DBG("/");
        DRW_DBG(ent->m_tableCellStyle.m_hasData ? 1 : 0); DRW_DBG("/");
        DRW_DBG(ent->m_tableCellStyle.m_id); DRW_DBG("/");
        DRW_DBG(ent->m_tableCellStyle.m_styleClass); DRW_DBG("/");
        DRW_DBG("\n");
        return reject("TABLESTYLE does not contain exactly three row styles");
    }
    if (!ent->m_cellStyles.empty())
        return reject("TABLESTYLE contains additional cell styles");
    if (ent->m_tableCellStyle.m_hasData)
        return reject("TABLESTYLE default cell style has represented data");
    if (ent->m_unknownHandle != 0u)
        return reject("TABLESTYLE retains an unresolved object handle");

    const DRW_TableStyleCellStyle& cellStyle = ent->m_tableCellStyle;
    const DRW_TableStyleContentFormat& contentFormat =
        cellStyle.m_contentFormat;
    if (cellStyle.m_type != 0)
        return reject("TABLESTYLE default cell style has a nondefault type");
    if (cellStyle.m_propertyOverrideFlags != 0u)
        return reject("TABLESTYLE default cell style has property overrides");
    if (cellStyle.m_mergeFlags != 0u)
        return reject("TABLESTYLE default cell style has merge flags");
    if (cellStyle.m_backgroundColor != 0)
        return reject("TABLESTYLE default cell style has a background color");
    if (cellStyle.m_contentLayout != 0u)
        return reject("TABLESTYLE default cell style has a content layout");
    if (contentFormat.m_propertyOverrideFlags != 0u)
        return reject("TABLESTYLE content format has property overrides");
    if (contentFormat.m_propertyFlags != 0u)
        return reject("TABLESTYLE content format has property flags");
    if (contentFormat.m_valueDataType != 0)
        return reject("TABLESTYLE content format has a value data type");
    if (contentFormat.m_valueUnitType != 0)
        return reject("TABLESTYLE content format has a value unit type");
    if (!contentFormat.m_valueFormatString.empty())
        return reject("TABLESTYLE content format has a value format string");
    if (contentFormat.m_rotation != 0.0)
        return reject("TABLESTYLE content format has a rotation");
    if (contentFormat.m_blockScale != 1.0)
        return reject("TABLESTYLE content format has a block scale");
    if (contentFormat.m_cellAlignment != 0)
        return reject("TABLESTYLE content format has cell alignment");
    if (contentFormat.m_contentColor != 0
        || !contentFormatColorIsDxfRepresentable(contentFormat))
        return reject("TABLESTYLE content format color is not losslessly representable");
    if (contentFormat.m_textStyleHandle != 0u)
        return reject("TABLESTYLE default content format has a text style handle");
    if (contentFormat.m_textHeight != 0.0)
        return reject("TABLESTYLE default content format has a text height");
    if (cellStyle.m_marginOverrideFlags != 0)
        return reject("TABLESTYLE default cell style has margin overrides");
    if (cellStyle.m_verticalMargin != 0.0
        || cellStyle.m_horizontalMargin != 0.0
        || cellStyle.m_bottomMargin != 0.0
        || cellStyle.m_rightMargin != 0.0
        || cellStyle.m_marginHorizontalSpacing != 0.0
        || cellStyle.m_marginVerticalSpacing != 0.0)
        return reject("TABLESTYLE default cell style has explicit margins");
    if (cellStyle.m_id != 0 || cellStyle.m_styleClass != 0)
        return reject("TABLESTYLE default cell style has an ID or style class");
    if (!cellStyle.m_name.empty())
        return reject("TABLESTYLE default cell style has a name");
    if (!cellStyle.m_borders.empty())
        return reject("TABLESTYLE default cell style has explicit borders");

    std::vector<std::string> textStyleNames;
    try {
        textStyleNames.reserve(ent->m_rowStyles.size());
        for (const DRW_TableStyleRowStyle& row : ent->m_rowStyles) {
            if (!std::isfinite(row.m_textHeight) || row.m_textHeight < 0.0
                || row.m_textAlignment < 0
                || row.m_textAlignment
                    > std::numeric_limits<std::uint16_t>::max()
                || row.m_textColor < 0 || row.m_textColor > 255
                || row.m_fillColor < 0 || row.m_fillColor > 255
                || !scalarColorIsDxfRepresentable(
                    row.m_textColor, row.m_textColorCmc)
                || !scalarColorIsDxfRepresentable(
                    row.m_fillColor, row.m_fillColorCmc)
                || !validValueDataType(row.m_valueDataType)
                || !validValueUnitType(row.m_valueUnitType)
                || !row.m_valueFormatString.empty()
                || row.m_borders.size() != 6u)
                return reject("TABLESTYLE row has unsupported or ambiguous fields");

            if (row.m_textStyleHandle == 0u
                || row.m_textStyleHandle == DRW::NoHandle)
                return reject("TABLESTYLE row has no resolved text style");
            std::size_t sourceTextStyleMatches = 0;
            std::string textStyleName;
            for (const DRW_Textstyle& textStyle : textStyles) {
                if (textStyle.handle != row.m_textStyleHandle)
                    continue;
                textStyleName = textStyle.name;
                ++sourceTextStyleMatches;
            }
            const std::string textStyleKey = dxfSymbolNameKey(textStyleName);
            const std::size_t emittedTextStyleMatches = textStyleKey.empty()
                ? 0u : textStyleMap.count(textStyleKey);
            if (sourceTextStyleMatches != 1u
                || emittedTextStyleMatches != 1u || textStyleName.empty()
                || !isSafeDxfRecordText(textStyleName))
                return reject("TABLESTYLE row text style is not uniquely emitted");
            textStyleNames.push_back(std::move(textStyleName));

            for (std::size_t index = 0; index < row.m_borders.size(); ++index) {
                const DRW_TableStyleBorder& border = row.m_borders[index];
                if (border.m_edgeFlags != (1 << index))
                    return reject("TABLESTYLE legacy border order is not representable");
                if (border.m_propertyOverrideFlags != 0)
                    return reject("TABLESTYLE legacy border has R24 property overrides");
                if (border.m_borderType != 0)
                    return reject("TABLESTYLE legacy border has an R24 border type");
                if (border.m_lineTypeHandle != 0u)
                    return reject("TABLESTYLE legacy border has an R24 linetype handle");
                if (border.m_lineWeight
                        < std::numeric_limits<std::int16_t>::min()
                    || border.m_lineWeight
                        > std::numeric_limits<std::int16_t>::max())
                    return reject("TABLESTYLE border lineweight is outside the DXF domain");
                if (border.m_color < 0 || border.m_color > 255
                    || !scalarColorIsDxfRepresentable(
                        border.m_color, border.m_colorCmc))
                    return reject("TABLESTYLE border color is not losslessly representable");
                if (border.m_visible < 0 || border.m_visible > 1)
                    return reject("TABLESTYLE border visibility is outside the DXF domain");
                if (!std::isfinite(border.m_doubleLineSpacing)
                    || border.m_doubleLineSpacing != 0.0)
                    return reject("TABLESTYLE legacy border has R24 double-line spacing");
            }
        }
    } catch (...) {
        return reject("TABLESTYLE profile validation allocation failed");
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
        return reject("TABLESTYLE identity is not uniquely writable");

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool written = writer->writeString(0, "TABLESTYLE")
        && writer->writeString(5, toHexStr(handle))
        && writeTableEntryAppData(*ent);
    if (!written)
        return failDxfWrite();
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    written = writer->writeString(100, "AcDbTableStyle")
        && writer->writeInt16(280, 0)
        && writer->writeUtf8String(3, ent->m_name)
        && writer->writeInt16(70, ent->m_flowDirection)
        && writer->writeInt16(71, ent->m_flags)
        && writer->writeDouble(40, ent->m_horizontalCellMargin)
        && writer->writeDouble(41, ent->m_verticalCellMargin)
        && writer->writeInt16(280, ent->m_titleSuppressed ? 1 : 0)
        && writer->writeInt16(281, ent->m_headerSuppressed ? 1 : 0);

    for (std::size_t index = 0; written && index < ent->m_rowStyles.size(); ++index) {
        const DRW_TableStyleRowStyle& row = ent->m_rowStyles[index];
        written = writer->writeUtf8String(7, textStyleNames[index])
            && writer->writeDouble(140, row.m_textHeight)
            && writer->writeInt16(170, row.m_textAlignment)
            && writer->writeInt16(62, row.m_textColor)
            && writer->writeInt16(63, row.m_fillColor)
            && writer->writeInt16(283, row.m_hasBackgroundColor ? 1 : 0);
        for (int border = 0; written && border < 6; ++border)
            written = writer->writeInt16(
                274 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_lineWeight);
        for (int border = 0; written && border < 6; ++border)
            written = writer->writeInt16(
                284 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_visible);
        for (int border = 0; written && border < 6; ++border)
            written = writer->writeInt16(
                64 + border,
                row.m_borders[static_cast<std::size_t>(border)].m_color);
        written = written
            && writer->writeInt32(90, row.m_valueDataType)
            && writer->writeInt32(91, row.m_valueUnitType);
    }
    if (!written || (!ent->extData.empty() && !writeExtData(ent->extData))
        || writer->hasWriteError() || !preflightDxfWrite()
        || !promoteMintedDxfWriteObjectIdentity(ent->handle, handle)
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeCellStyleMap(DRW_CellStyleMap *ent) {
    const auto reject = [this](const char *message) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "cellstylemap-unsupported-profile", message);
        return failDxfWrite();
    };
    const auto safeText = [](const std::string& value) {
        return value.size() <= 1024u * 1024u
            && isSafeDxfRecordText(value);
    };
    const auto validColor = [&safeText](
            int index, const DRW_TableStyleCmcColor& cmc) {
        const std::uint8_t nameFlags = static_cast<std::uint8_t>(
            (cmc.m_name.empty() ? 0u : 0x01u)
            | (cmc.m_bookName.empty() ? 0u : 0x02u));
        constexpr std::size_t maxColorNameBytes = 1024u * 1024u;
        const bool combinedNameFits = cmc.m_bookName.empty()
            || (!cmc.m_name.empty()
                && cmc.m_bookName.size() < maxColorNameBytes
                && cmc.m_name.size() <= maxColorNameBytes
                    - cmc.m_bookName.size() - 1u);
        if (index < 0 || index > 256 || cmc.m_rgb < -1
            || cmc.m_rgb > 0xFFFFFF || cmc.m_reservedIndex != 0u
            || !safeText(cmc.m_name) || !safeText(cmc.m_bookName)
            || cmc.m_name.find('$') != std::string::npos
            || cmc.m_bookName.find('$') != std::string::npos
            || !combinedNameFits
            || (cmc.m_flags != 0u && cmc.m_flags != nameFlags))
            return false;
        switch (cmc.m_method) {
        case 0:
            // DXF has no CMC method byte; RGB output normalizes to C2 on
            // readback. Reject only name/book extensions with no RGB base.
            return cmc.m_rgb >= 0
                || (cmc.m_name.empty() && cmc.m_bookName.empty());
        case 0xC1:
            return cmc.m_rgb < 0 && cmc.m_name.empty()
                && cmc.m_bookName.empty() && index == 0;
        case 0xC2:
            return cmc.m_rgb >= 0;
        case 0xC3:
            return cmc.m_rgb < 0 && cmc.m_name.empty()
                && cmc.m_bookName.empty() && index > 0 && index < 256;
        default:
            return false;
        }
    };
    const auto validBackgroundColor = [&validColor](
            int index, const DRW_TableStyleCmcColor& cmc) {
        return validColor(index, cmc)
            || (index == 256
                && (cmc.m_rgb < 0 || cmc.hasRawDwgPackedValue())
                && cmc.m_name.empty()
                && cmc.m_bookName.empty() && cmc.m_method == 0xC8u
                && cmc.m_flags == 0u && cmc.m_reservedIndex == 0u);
    };
    const auto colorIsDefault = [](
            const DRW_TableStyleCmcColor& color) {
        return color.m_rgb == -1 && color.m_name.empty()
            && color.m_bookName.empty() && color.m_method == 0u
            && color.m_flags == 0u && color.m_reservedIndex == 0u;
    };
    const auto validDataType = [](int value) {
        switch (value) {
        case 0: case 1: case 2: case 4: case 8: case 16:
        case 32: case 64: case 128: case 256: case 512:
            return true;
        default:
            return false;
        }
    };
    const auto validUnitType = [](int value) {
        return value == 0 || value == 1 || value == 2 || value == 4
            || value == 8 || value == 0x10 || value == 0x20
            || value == 0x10000;
    };
    const auto validLineWeight = [](int value) {
        static constexpr std::array<int, 27> lineWeights{{
            -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
            50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200,
            211
        }};
        return std::find(lineWeights.begin(), lineWeights.end(), value)
            != lineWeights.end();
    };
    const auto resolve = [this](std::uint32_t source,
                                std::uint32_t& emitted) {
        // NoHandle is represented by zero in this API. Optional text-style
        // and linetype references therefore serialize as a null handle.
        emitted = source == 0 ? 0
            : m_referenceResolver ? resolveReference(source)
                                  : remapObjectHandle(source);
        return source == 0 || emitted != 0;
    };
    const auto validContent = [&safeText, &validColor, &validDataType,
                               &validUnitType](
            const DRW_TableStyleContentFormat& format) {
        return (format.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu})
                == 0u
            && (format.m_propertyFlags & ~std::uint32_t{0x100u}) == 0u
            // AutoScale's value flag is meaningful only when selected for override.
            && (format.m_propertyFlags
                & ~format.m_propertyOverrideFlags) == 0u
            && validDataType(format.m_valueDataType)
            && validUnitType(format.m_valueUnitType)
            && safeText(format.m_valueFormatString)
            && std::isfinite(format.m_rotation)
            && std::isfinite(format.m_blockScale)
            && format.m_cellAlignment >= 1 && format.m_cellAlignment <= 9
            && validColor(format.m_contentColor,
                          format.m_contentColorCmc)
            && format.m_textStyleHandle != DRW::NoHandle
            && std::isfinite(format.m_textHeight);
    };
    const auto invalidStyleReason = [
            &colorIsDefault, &validColor, &validBackgroundColor,
            &validContent, &validLineWeight](
            const DRW_TableStyleCellStyle& style) -> const char* {
        if (style.m_type < 1 || style.m_type > 5)
            return "CELLSTYLEMAP cell-style type is outside 1-5";
        if (!style.m_hasData) {
            const DRW_TableStyleContentFormat& format = style.m_contentFormat;
            const bool noDataIsDefault = style.m_propertyOverrideFlags == 0u
                && style.m_mergeFlags == 0u
                && style.m_backgroundColor == 0
                && colorIsDefault(style.m_backgroundColorCmc)
                && style.m_contentLayout == 0u
                && format.m_propertyOverrideFlags == 0u
                && format.m_propertyFlags == 0u
                && format.m_valueDataType == 0
                && format.m_valueUnitType == 0
                && format.m_valueFormatString.empty()
                && format.m_rotation == 0.0
                && format.m_blockScale == 1.0
                && format.m_cellAlignment == 0
                && format.m_contentColor == 0
                && colorIsDefault(format.m_contentColorCmc)
                && format.m_textStyleHandle == 0u
                && format.m_textHeight == 0.0
                && style.m_marginOverrideFlags == 0
                && style.m_verticalMargin == 0.0
                && style.m_horizontalMargin == 0.0
                && style.m_bottomMargin == 0.0
                && style.m_rightMargin == 0.0
                && style.m_marginHorizontalSpacing == 0.0
                && style.m_marginVerticalSpacing == 0.0
                && style.m_borders.empty();
            return noDataIsDefault ? nullptr
                : "CELLSTYLEMAP absent cell-style data has non-default payload";
        }
        if ((style.m_propertyOverrideFlags & ~std::uint32_t{0x7FFFFu})
                != 0u
            || (style.m_mergeFlags & ~std::uint32_t{0x18000u}) != 0u
            || (style.m_contentLayout & ~std::uint32_t{0x7u}) != 0u
            || !validBackgroundColor(style.m_backgroundColor,
                                     style.m_backgroundColorCmc)
            )
            return "CELLSTYLEMAP cell-style flags or background color invalid";
        if (!validContent(style.m_contentFormat))
            return "CELLSTYLEMAP content-format fields are invalid";
        if (style.m_marginOverrideFlags < 0
            || (style.m_marginOverrideFlags & ~0x1) != 0
            || style.m_borders.size() > 6u)
            return "CELLSTYLEMAP margin flags or border count invalid";
        if (style.m_marginOverrideFlags == 0
            && (style.m_verticalMargin != 0.0
                || style.m_horizontalMargin != 0.0
                || style.m_bottomMargin != 0.0
                || style.m_rightMargin != 0.0
                || style.m_marginHorizontalSpacing != 0.0
                || style.m_marginVerticalSpacing != 0.0))
            return "CELLSTYLEMAP unflagged margins contain data";
        const auto finite = [](double value) { return std::isfinite(value); };
        if (!finite(style.m_verticalMargin)
            || !finite(style.m_horizontalMargin)
            || !finite(style.m_bottomMargin) || !finite(style.m_rightMargin)
            || !finite(style.m_marginHorizontalSpacing)
            || !finite(style.m_marginVerticalSpacing))
            return "CELLSTYLEMAP margin contains a non-finite value";
        for (const DRW_TableStyleBorder& border : style.m_borders) {
            if (border.m_edgeFlags < 0 || border.m_edgeFlags > 0x3F
                || (border.m_propertyOverrideFlags & ~0x3F) != 0)
                return "CELLSTYLEMAP border flags are invalid";
            if ((border.m_propertyOverrideFlags & 0x1) != 0
                    ? border.m_borderType < 1 || border.m_borderType > 2
                    : border.m_borderType < 0 || border.m_borderType > 2)
                return "CELLSTYLEMAP border type is invalid";
            if (!validColor(border.m_color, border.m_colorCmc))
                return "CELLSTYLEMAP border color is invalid";
            if (!validLineWeight(border.m_lineWeight))
                return "CELLSTYLEMAP border lineweight is invalid";
            if (border.m_visible < 0 || border.m_visible > 1
                || !finite(border.m_doubleLineSpacing))
                return "CELLSTYLEMAP border visibility or spacing is invalid";
            if (border.m_edgeFlags == 0
                && (border.m_propertyOverrideFlags != 0
                    || border.m_borderType != 0 || border.m_color != 0
                    || !colorIsDefault(border.m_colorCmc)
                    || border.m_lineWeight != 0
                    || border.m_lineTypeHandle != 0
                    || border.m_visible != 0
                    || border.m_doubleLineSpacing != 0.0))
                return "CELLSTYLEMAP empty border contains payload";
        }
        return nullptr;
    };

    if (!preflightDxfWrite() || ent == nullptr || version < DRW::AC1021
        || ent->handle == 0 || ent->handle == DRW::NoHandle
        || ent->parentHandle == 0 || ent->parentHandle == DRW::NoHandle
        || ent->m_cellStyles.size() > 100000u
        || ent->m_cellStyles.size()
            > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        return reject("CELLSTYLEMAP identity or count is not writable");

    std::unordered_set<int> styleIds;
    try {
        styleIds.reserve(ent->m_cellStyles.size());
    } catch (...) {
        return reject("CELLSTYLEMAP identity validation allocation failed");
    }
    for (const DRW_TableStyleCellStyle& style : ent->m_cellStyles) {
        if (const char* reason = invalidStyleReason(style))
            return reject(reason);
        if (style.m_id < 1 || (style.m_id == 4 && version < DRW::AC1024)
            || (style.m_id > 4 && style.m_id < 101)
            || style.m_styleClass < 0 || style.m_styleClass > 2
            || !safeText(style.m_name)
            || !styleIds.insert(style.m_id).second)
            return reject("CELLSTYLEMAP contains an unsupported cell style");
        std::uint32_t ignored = 0;
        if (!resolve(style.m_contentFormat.m_textStyleHandle, ignored))
            return reject("CELLSTYLEMAP content style handle is unresolved");
        for (const DRW_TableStyleBorder& border : style.m_borders) {
            if (!resolve(border.m_lineTypeHandle, ignored))
                return reject("CELLSTYLEMAP border linetype handle is unresolved");
        }
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
        return reject("CELLSTYLEMAP identity is not uniquely writable");

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    bool written = writer->writeString(0, "CELLSTYLEMAP")
        && writer->writeString(5, toHexStr(handle))
        && writeTableEntryAppData(*ent);
    if (!written)
        return failDxfWrite();
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    written = writer->writeString(100, "AcDbCellStyleMap")
        && writer->writeInt32(90,
            static_cast<std::int32_t>(ent->m_cellStyles.size()));

    const auto writeColor = [this](int index,
            const DRW_TableStyleCmcColor& cmc) {
        const int dxfIndex = cmc.m_method == 0xC8u ? 257 : index;
        if (!writer->writeInt16(62, static_cast<std::int16_t>(dxfIndex)))
            return false;
        if (cmc.m_method != 0xC8u && cmc.m_rgb >= 0
            && !writer->writeInt32(420, cmc.m_rgb))
            return false;
        if (cmc.m_name.empty())
            return cmc.m_bookName.empty();
        // DXF represents a color-book CMC as one BOOK$ENTRY group 430 string.
        std::string colorName;
        try {
            if (!cmc.m_bookName.empty()) {
                colorName.reserve(cmc.m_bookName.size() + 1u
                    + cmc.m_name.size());
                colorName.append(cmc.m_bookName);
                colorName.push_back('$');
            }
            colorName.append(cmc.m_name);
        } catch (...) {
            return false;
        }
        return writer->writeUtf8String(430, colorName);
    };
    const auto writeContent = [this, &writeColor, &resolve](
            const DRW_TableStyleContentFormat& format) {
        std::uint32_t textStyleHandle = 0;
        if (!resolve(format.m_textStyleHandle, textStyleHandle))
            return false;
        return writer->writeString(300, "CONTENTFORMAT")
            && writer->writeString(1, "CONTENTFORMAT_BEGIN")
            && writer->writeInt32(90,
                static_cast<std::int32_t>(format.m_propertyOverrideFlags))
            && writer->writeInt32(91,
                static_cast<std::int32_t>(format.m_propertyFlags))
            && writer->writeInt32(92, format.m_valueDataType)
            && writer->writeInt32(93, format.m_valueUnitType)
            && writer->writeUtf8String(300, format.m_valueFormatString)
            && writer->writeDouble(40, format.m_rotation)
            && writer->writeDouble(140, format.m_blockScale)
            && writer->writeInt32(94, format.m_cellAlignment)
            && writeColor(format.m_contentColor,
                          format.m_contentColorCmc)
            && writer->writeString(340, toHexStr(textStyleHandle))
            && writer->writeDouble(144, format.m_textHeight)
            && writer->writeString(309, "CONTENTFORMAT_END");
    };

    for (const DRW_TableStyleCellStyle& style : ent->m_cellStyles) {
        written = written && writer->writeUtf8String(300, "CELLSTYLE")
            && writer->writeString(1, "TABLEFORMAT_BEGIN")
            && writer->writeInt32(90, style.m_type)
            && writer->writeInt16(170, style.m_hasData ? 1 : 0);
        if (style.m_hasData) {
            written = written
                && writer->writeInt32(91,
                    static_cast<std::int32_t>(style.m_propertyOverrideFlags))
                && writer->writeInt32(92,
                    static_cast<std::int32_t>(style.m_mergeFlags))
                && writeColor(style.m_backgroundColor,
                              style.m_backgroundColorCmc)
                && writer->writeInt32(93,
                    static_cast<std::int32_t>(style.m_contentLayout))
                && writeContent(style.m_contentFormat)
                && writer->writeInt16(171,
                    static_cast<std::int16_t>(style.m_marginOverrideFlags));
            if (style.m_marginOverrideFlags != 0) {
                written = written && writer->writeString(301, "MARGIN")
                    && writer->writeString(1, "CELLMARGIN_BEGIN")
                    && writer->writeDouble(40, style.m_verticalMargin)
                    && writer->writeDouble(40, style.m_horizontalMargin)
                    && writer->writeDouble(40, style.m_bottomMargin)
                    && writer->writeDouble(40, style.m_rightMargin)
                    && writer->writeDouble(40,
                        style.m_marginHorizontalSpacing)
                    && writer->writeDouble(40,
                        style.m_marginVerticalSpacing)
                    && writer->writeString(309, "CELLMARGIN_END");
            }
            written = written && writer->writeInt32(94,
                static_cast<std::int32_t>(style.m_borders.size()));
            for (const DRW_TableStyleBorder& border : style.m_borders) {
                if (border.m_edgeFlags == 0) {
                    written = written && writer->writeInt32(95, 0)
                        && writer->writeString(309, "GRIDFORMAT_END");
                    continue;
                }
                std::uint32_t lineTypeHandle = 0;
                if (!resolve(border.m_lineTypeHandle, lineTypeHandle)) {
                    written = false;
                    break;
                }
                written = written && writer->writeInt32(95, border.m_edgeFlags)
                    && writer->writeString(302, "GRIDFORMAT")
                    && writer->writeString(1, "GRIDFORMAT_BEGIN")
                    && writer->writeInt32(90,
                        border.m_propertyOverrideFlags)
                    && writer->writeInt32(91, border.m_borderType)
                    && writeColor(border.m_color, border.m_colorCmc)
                    && writer->writeInt32(92, border.m_lineWeight)
                    && writer->writeString(340, toHexStr(lineTypeHandle))
                    && writer->writeInt32(93, border.m_visible)
                    && writer->writeDouble(40,
                        border.m_doubleLineSpacing)
                    && writer->writeString(309, "GRIDFORMAT_END");
            }
        }
        written = written && writer->writeString(309, "TABLEFORMAT_END")
            && writer->writeString(1, "CELLSTYLE_BEGIN")
            && writer->writeInt32(90, style.m_id)
            && writer->writeInt32(91, style.m_styleClass)
            && writer->writeUtf8String(300, style.m_name)
            && writer->writeString(309, "CELLSTYLE_END");
        if (!written)
            return failDxfWrite();
    }
    if ((!ent->extData.empty() && !writeExtData(ent->extData))
        || writer->hasWriteError() || !preflightDxfWrite())
        return failDxfWrite();
    if (!promoteMintedDxfWriteObjectIdentity(ent->handle, handle))
        return reject("CELLSTYLEMAP minted identity promotion failed");
    if (!bindDxfWriteSourceObjectHandle(ent->handle, handle))
        return reject("CELLSTYLEMAP source identity binding failed");
    if (!record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

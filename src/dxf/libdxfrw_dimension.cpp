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
#include "entities/drw_entities_detail.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"



namespace {
std::size_t tableColumnCount(const DRW_Table& table);
}
namespace {
UTF8STRING tableCellText(const DRW_TableCell& cell);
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
                    ? !drw_detail::isValidTableLineWeight(border.m_lineWeight)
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
                    || !drw_detail::isValidTableLineWeight(border.m_lineWeight)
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
                        || !drw_detail::isValidTableLineWeight(signedLineweight)))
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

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


#include "libdxfrw_preamble.h"
#include "entities/drw_entities_detail.h"

#line 83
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

namespace {
// The legacy spelling marks covered cells; the modern spelling marks anchors.
// Validate both against the same bounded grid before any bytes are emitted.
bool validateTableMergeRanges(const DRW_TableContent& content, std::size_t rows,
                              std::size_t columns, bool legacy) {
    if (content.m_mergedRanges.empty())
        return true;
    try {
        std::vector<std::uint8_t> occupied(rows * columns, 0u);
        for (const DRW_TableMergedRange& range : content.m_mergedRanges) {
            if (range.m_topRow < 0 || range.m_leftColumn < 0
                || range.m_bottomRow < range.m_topRow
                || range.m_rightColumn < range.m_leftColumn
                || static_cast<std::size_t>(range.m_bottomRow) >= rows
                || static_cast<std::size_t>(range.m_rightColumn) >= columns)
                return false;
            const auto top = static_cast<std::size_t>(range.m_topRow);
            const auto left = static_cast<std::size_t>(range.m_leftColumn);
            const auto bottom = static_cast<std::size_t>(range.m_bottomRow);
            const auto right = static_cast<std::size_t>(range.m_rightColumn);
            const DRW_TableCell& anchor = content.m_rows[top].m_cells[left];
            if (anchor.m_isMerged == legacy
                || (legacy && top == bottom && left == right)
                || anchor.m_mergedWidth != static_cast<int>(right - left + 1u)
                || anchor.m_mergedHeight != static_cast<int>(bottom - top + 1u))
                return false;
            for (std::size_t row = top; row <= bottom; ++row) {
                for (std::size_t column = left; column <= right; ++column) {
                    const auto index = row * columns + column;
                    const DRW_TableCell& cell = content.m_rows[row].m_cells[column];
                    if (occupied[index] != 0u || (legacy && (row != top || column != left)
                        && (!cell.m_isMerged || cell.m_mergedWidth != 1
                            || cell.m_mergedHeight != 1)))
                        return false;
                    occupied[index] = 1u;
                }
            }
        }
        for (std::size_t row = 0; row < rows; ++row) {
            for (std::size_t column = 0; column < columns; ++column) {
                const DRW_TableCell& cell = content.m_rows[row].m_cells[column];
                const bool unit = cell.m_mergedWidth == 1 && cell.m_mergedHeight == 1;
                if (legacy ? (occupied[row * columns + column] == 0u
                               && (cell.m_isMerged || !unit))
                           : (!cell.m_isMerged && !unit))
                    return false;
            }
        }
    } catch (...) {
        return false;
    }
    return true;
}
} // namespace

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

namespace {

bool hasUnsupportedDxfAttributes(const DRW_Insert& insert) {
    // INSERT and TABLE cannot carry the R2018 outer annotative data or APPID
    // reference. Reject the compound record before publishing its children.
    return std::any_of(insert.attlist.cbegin(), insert.attlist.cend(),
        [](const auto& attribute) {
            return !attribute || !isValidDxfEntityFields(*attribute)
                || !isSafeDxfRecordText(attribute->tag)
                || !attribute->m_r2018OuterAnnotativeData.empty()
                || attribute->m_r2018OuterAnnotativeUnknown != 0
                || attribute->m_r2018OuterAnnotativeAppHandle != 0
                || !attribute->m_r2018OuterAnnotativeAppIdName.empty();
        });
}

// Child records share their parent's transaction. Restore in reverse order
// because an attribute pointer can occur more than once in a single list.
struct AttributeHandleRollback {
    std::vector<std::pair<DRW_Attrib*, std::uint32_t>> handles;
    bool committed = false;

    ~AttributeHandleRollback() {
        if (!committed) {
            for (auto saved = handles.rbegin(); saved != handles.rend(); ++saved)
                saved->first->handle = saved->second;
        }
    }
};

} // namespace

bool dxfRW::writeInsert(DRW_Insert *ent){
    if (!preflightEntity(ent)
        || (ent->seqEndEntity != nullptr
            && !preflightEntity(ent->seqEndEntity.get()))
        || ent->name.empty()
        || !isSafeDxfRecordText(ent->name)
        || !dwgSafety::validInsertGridCounts(ent->colcount, ent->rowcount)
        || ent->attlist.size() > dwgSafety::MaxOwnedObjectCount
        || hasUnsupportedDxfAttributes(*ent))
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
    AttributeHandleRollback attributeState;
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

namespace {
bool canWriteLegacyTableCellOverride(DRW::Version version,
                                     const DRW_TableCell& cell) {
    constexpr std::uint32_t cellAlignmentFlag = 0x00000001u;
    constexpr std::uint32_t fillStateFlag = 0x00000002u;
    constexpr std::uint32_t backgroundColorFlag = 0x00000004u;
    constexpr std::uint32_t contentColorFlag = 0x00000008u;
    constexpr std::uint32_t textHeightFlag = 0x00000020u;
    if (version != DRW::AC1018 || cell.m_type != 1
        || cell.m_overrideFlags == 0u)
        return false;
    // The three four-bit bands select the same four border edges.
    const auto flags = cell.m_overrideFlags;
    const int expectedEdgeFlags = static_cast<int>(
        ((flags >> 6u) | (flags >> 10u) | (flags >> 14u)) & 0x0Fu);
    if (flags > 0x0000FFFFu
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
    for (std::size_t edge = 0u; edge < 4u; ++edge) {
        const DRW_TableBorder& border = cell.m_borders[edge];
        const bool hasColor = (cell.m_overrideFlags
            & (0x40u << edge)) != 0u;
        const bool hasLineweight = (cell.m_overrideFlags
            & (0x400u << edge)) != 0u;
        const bool hasVisibility = (cell.m_overrideFlags
            & (0x4000u << edge)) != 0u;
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
}
} // namespace

bool dxfRW::writeTable(DRW_Table *ent){
    return writeTableWithLegacyZeroOverrides(ent, {});
}

bool dxfRW::writeTableWithLegacyZeroOverrides(DRW_Table *ent, const std::vector<std::uint8_t>& legacyZeroOverrides){
    if (legacyZeroOverrides.size() > 200000u) return failDxfWrite();
    for (const auto spelling : legacyZeroOverrides)
        if (spelling > 1u) return failDxfWrite();
    return writeTableWithLegacySourcePresence(ent,legacyZeroOverrides);
}

namespace {

bool retainedTableString(const DRW_CadValue& value) {
    return value.m_dataType == 4 && value.m_value.type() == DRW_Variant::STRING
        && value.m_value.content.s != nullptr;
}

bool validTableCellValue(const DRW_TableCell& cell, DRW::Version version) {
    if (cell.m_contents.size() != 1)
        return false;
    const auto& content = cell.m_contents.front();
    const auto& value = content.m_value;
    if (cell.m_type == 1) {
        if (content.m_type != 1)
            return false;
    } else if (cell.m_type != 2 || content.m_type != 4 || content.m_handle != cell.m_blockHandle) {
        return false;
    }
    // Older TABLE text can preserve an identical display cache only.
    const bool retained = cell.m_type == 1 && retainedTableString(value)
        && *value.m_value.content.s == content.m_text
        && (version >= DRW::AC1021
            || (version == DRW::AC1018 && value.m_valueString == content.m_text));
    return value.m_formatFlags == 0 && value.m_unitType == 0 && value.m_dataSize == 0
        && value.m_formatString.empty() && (retained || value.m_valueString.empty())
        && value.m_handle == 0 && value.m_rawData.empty()
        && (cell.m_type != 1 || version < DRW::AC1021 || retained
            || value.m_value.type() == DRW_Variant::INVALID);
}

bool validTableCellGeometry(const DRW_TableCell& cell) {
    const auto origin = [](const DRW_Coord& p) {
        return p.x == 0.0 && p.y == 0.0 && p.z == 0.0;
    };
    return cell.m_width == 0.0 && cell.m_height == 0.0
        && cell.m_geometryFlags == 0 && cell.m_geometryHandle == 0
        && cell.m_geometryRecordFlags == 0 && origin(cell.m_geometryTopLeft)
        && origin(cell.m_geometryCenter) && cell.m_contentWidth == 0.0
        && cell.m_contentHeight == 0.0 && cell.m_geometryWidth == 0.0
        && cell.m_geometryHeight == 0.0;
}

bool validTableCellBorders(const DRW_TableCell& cell, bool allowEdges) {
    for (std::size_t i = 0; i < cell.m_borders.size(); ++i) {
        const auto& border = cell.m_borders[i];
        if (border.m_colorMethod != 0 || !drw_detail::isValidTableLineWeight(border.m_lineWeight)
            || border.m_colorRgb < -1 || border.m_colorRgb > 32767)
            return false;
        if ((!allowEdges || i >= 4) && (border.m_colorRgb != -1 || border.m_lineWeight != 0
            || !border.m_visible || border.m_hasDxfVisibility))
            return false;
    }
    return true;
}

bool validLegacyTableCell(const DRW_TableCell& cell, DRW::Version version,
                          bool resolvedStyle, bool selectedBorder) {
    const auto flags = cell.m_overrideFlags;
    const bool text = cell.m_type == 1;
    const bool legacy = version == DRW::AC1018;
    const bool height = legacy && text && (flags & 0x20u)
        && std::isfinite(cell.m_textHeight) && cell.m_textHeight > 0.0;
    const bool alignment = legacy && (flags & 0x01u)
        && cell.m_textAlignment >= 1 && cell.m_textAlignment <= 9;
    // The basic spelling carries alignment, text style and height. Colors
    // and fill state require the full legacy cell and edge profile.
    const bool basic = legacy && !(flags & ~(text ? 0x31u : 0x01u))
        && (!(flags & 0x20u) || height) && (!(flags & 0x01u) || alignment)
        && (!(flags & 0x10u) || resolvedStyle);
    return (!flags || basic || selectedBorder) && !cell.m_virtualEdgeFlags && !cell.m_flags
        && (cell.m_textStyleName.empty() || resolvedStyle)
        && (cell.m_textHeight == 0.0 || height) && (!cell.m_textAlignment || alignment)
        && (cell.m_textColorRgb < 0 || (text && (flags & 0x08u)))
        && (cell.m_fillColorRgb < 0 || (text && (flags & 0x04u)))
        && (!cell.m_backgroundEnabled || (text && (flags & 0x02u)));
}

template<class Remap, class Fail>
struct DxfTableOutput {
    static constexpr std::size_t maxTextBytes = 16u * 1024u * 1024u;
    const dxfRW& owner;
    const DRW_Table& table;
    const DRW::Version& version;
    const std::vector<std::uint8_t>& presence;
    const std::vector<std::uint32_t>& tableStyles;
    const std::map<std::uint32_t, std::uint32_t>& blocks;
    const std::unordered_map<std::uint32_t, std::string>& sourceStyles;
    const std::unordered_map<std::string, std::uint32_t>& styles;
    const DRW_WritingContext& context;
    const Remap& remap;
    const Fail& fail;
    const DRW_TableContent& content = table.m_content;
    std::size_t rows = content.m_rows.size();
    std::size_t columns = tableColumnCount(table);
    bool legacyMerge = false;
    std::vector<std::string> cellStyles{};
    std::array<std::string, 3> rowStyles{};
    const DRW_TableCellAttribute* badAttribute = nullptr;

    bool prepareGrid() {
        if (version < DRW::AC1018 || !table.m_hasSemanticContent || !table.m_semanticContentComplete
            || !rows || !columns || rows > 10000 || columns > 1000 || rows > 200000 / columns
            || content.m_columns.size() != columns
            || table.m_tableStyleHandle != content.m_tableStyleHandle
            || (table.m_tableStyleHandle && std::find(tableStyles.begin(), tableStyles.end(),
                    table.m_tableStyleHandle) == tableStyles.end())
            || !content.m_name.empty() || !content.m_description.empty()
            || content.m_overrideStyleType != 4 || !content.m_fieldHandles.empty()
            || !content.m_subrecordRanges.empty())
            return false;
        if (!presence.empty() && (version != DRW::AC1018 || presence.size() != rows * columns))
            return false;

        bool needsStyles = false;
        std::size_t index = 0;
        for (const auto& row : content.m_rows) {
            if (row.m_cells.size() != columns)
                return false;
            for (const auto& cell : row.m_cells) {
                if (!presence.empty()) {
                    const auto spelling = presence[index++];
                    if (spelling > 3 || ((spelling & 1u) && (cell.m_overrideFlags || cell.m_virtualEdgeFlags))
                        || ((spelling & 2u) && (cell.m_type != 2 || !cell.m_attributes.empty())))
                        return false;
                }
                if (!cell.m_isMerged && (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1))
                    legacyMerge = true;
                if (version == DRW::AC1018 && (cell.m_overrideFlags & 0x10u))
                    needsStyles = true;
            }
        }
        if (legacyMerge && (version != DRW::AC1018 || content.m_mergedRanges.empty()
            || content.m_mergedRanges.size() > rows * columns / 2
            || !validateTableMergeRanges(content, rows, columns, true)))
            return false;
        if (needsStyles) {
            try {
                cellStyles.resize(rows * columns);
            } catch (...) {
                return false;
            }
        }
        return true;
    }

    bool uniqueStyle(const std::string& key) const {
        return std::count_if(sourceStyles.begin(), sourceStyles.end(),
            [&key](const auto& item) { return item.second == key; }) == 1;
    }

    bool resolveCellStyle(const DRW_TableCell& cell, std::size_t index) {
        const auto handle = cell.m_textStyleOverrideHandle;
        if (handle && context.ambiguousSourceHandles.count(handle))
            return false;
        const auto source = handle ? sourceStyles.find(handle) : sourceStyles.end();
        if (handle && source == sourceStyles.end())
            return false;
        const auto key = dxfSymbolNameKey(handle ? source->second : cell.m_textStyleName);
        if (key.empty() || !uniqueStyle(key) || owner.getTextStyleHandle(key) == DRW::NoHandle
            || !isSafeDxfRecordText(key)
            || (!cell.m_textStyleName.empty() && dxfSymbolNameKey(cell.m_textStyleName) != key))
            return false;
        cellStyles[index] = key;
        return true;
    }

    bool validBlockCell(const DRW_TableCell& cell) {
        const auto block = blocks.find(cell.m_blockHandle);
        if (block == blocks.end() || !block->second || cell.m_contents.front().m_value.m_dataType != 0)
            return false;
        std::unordered_set<std::uint32_t> seen;
        for (std::size_t i = 0; i < cell.m_attributes.size(); ++i) {
            const auto& attribute = cell.m_attributes[i];
            const auto source = attribute.m_attdefHandle;
            const auto emitted = context.sourceHandleToMintedMap.find(source);
            if (attribute.m_contentIndex != 0 || attribute.m_index != static_cast<int>(i)
                || !source || source == DRW::NoHandle || attribute.m_text.size() > maxTextBytes
                || !isSafeDxfRecordText(attribute.m_text) || !seen.insert(source).second
                || emitted == context.sourceHandleToMintedMap.end()
                || context.ambiguousSourceHandles.count(source)
                || context.writtenSourceEntityHandles.count(source) != 1
                || remap(source) != emitted->second) {
                badAttribute = &attribute;
                return false;
            }
        }
        return true;
    }

    bool validCell(const DRW_TableCell& cell, std::size_t row, std::size_t column) {
        const bool text = cell.m_type == 1;
        const bool legacyStyle = version == DRW::AC1018 && text && (cell.m_overrideFlags & 0x10u)
            && resolveCellStyle(cell, row * columns + column);
        const bool legacyBorder = canWriteLegacyTableCellOverride(version, cell)
            && (!(cell.m_overrideFlags & 0x10u) || legacyStyle);
        if (!validTableCellValue(cell, version) || cell.m_attributes.size() > 10000
            || (text && !cell.m_attributes.empty())
            || cell.m_hasLinkedData || cell.m_dataLinkHandle || cell.m_linkedDataRowCount
            || cell.m_linkedDataColumnCount || cell.m_linkedDataUnknown || !cell.m_toolTip.empty()
            || cell.m_styleId != 0 || cell.m_overrideStyleType != 1
            || cell.m_valueHandle || cell.m_textStyleHandle
            || (cell.m_textStyleOverrideHandle && !legacyStyle)
            || (text && (cell.m_blockHandle || cell.m_blockScale != 1.0))
            || (!text && (!cell.m_blockHandle || cell.m_blockHandle == DRW::NoHandle
                || !std::isfinite(cell.m_blockScale) || cell.m_blockScale <= 0.0))
            || !validTableCellGeometry(cell) || cell.m_textColorMethod || cell.m_fillColorMethod
            || (!cell.m_textStyleName.empty() && owner.getTextStyleHandle(cell.m_textStyleName) == DRW::NoHandle)
            || !std::isfinite(cell.m_rotation) || !std::isfinite(cell.m_textHeight) || cell.m_textHeight < 0.0
            || cell.m_flags < 0 || cell.m_edgeFlags < 0 || cell.m_edgeFlags > 32767
            || cell.m_textAlignment < 0 || cell.m_textAlignment > 32767
            || cell.m_textColorRgb > 32767 || cell.m_fillColorRgb > 32767
            || cell.m_overrideFlags > static_cast<std::uint32_t>(std::numeric_limits<int>::max())
            || cell.m_virtualEdgeFlags < 0 || cell.m_virtualEdgeFlags > 0xFF
            || (version < DRW::AC1021 && !validLegacyTableCell(cell, version, legacyStyle, legacyBorder))
            || (cell.m_isMerged && (cell.m_mergedWidth <= 0 || cell.m_mergedHeight <= 0
                || cell.m_mergedWidth > static_cast<int>(columns) || cell.m_mergedHeight > static_cast<int>(rows)
                || row + static_cast<std::size_t>(cell.m_mergedHeight) > rows)))
            return false;
        if (text) {
            const auto dataType = cell.m_contents.front().m_value.m_dataType;
            if (tableCellText(cell).size() > maxTextBytes || (dataType != 0 && dataType != 4))
                return false;
        } else if (!validBlockCell(cell)) {
            return false;
        }
        return validTableCellBorders(cell, version >= DRW::AC1021 || legacyBorder);
    }

    bool validateGrid() {
        if (!prepareGrid())
            return false;
        std::size_t merged = 0;
        // TABLE DXF has no slot for row, column or cell base-style IDs.
        for (std::size_t i = 0; i < rows; ++i) {
            const auto& row = content.m_rows[i];
            if (row.m_styleId || row.m_overrideStyleType != 2 || !std::isfinite(row.m_height)
                || row.m_height < 0.0)
                return false;
            for (std::size_t j = 0; j < columns; ++j) {
                const auto& cell = row.m_cells[j];
                if (!validCell(cell, i, j))
                    return false;
                if (cell.m_isMerged)
                    ++merged;
            }
        }
        if (!legacyMerge && (merged != content.m_mergedRanges.size()
            || !validateTableMergeRanges(content, rows, columns, false)))
            return false;
        for (const auto& column : content.m_columns) {
            if (column.m_styleId || column.m_overrideStyleType != 3 || !column.m_name.empty()
                || !std::isfinite(column.m_width) || column.m_width < 0.0)
                return false;
        }
        return true;
    }

    // Each row property has three adjacent bits for title, header and data.
    enum RowProperty : std::uint32_t {
        TextColor = 0x20u, FillNone = 0x100u, FillColor = 0x800u,
        Alignment = 0x4000u, Style = 0x20000u, TextHeight = 0x100000u
    };

    bool selected(RowProperty property, std::size_t row) const {
        return (table.m_tableOverrideFlags & (property << row)) != 0;
    }

    bool resolveRowStyle(std::size_t row) {
        const auto handle = table.m_tableRowTextStyleHandles[row];
        std::string name = table.m_tableRowTextStyleNames[row];
        if (!selected(Style, row))
            return !handle && name.empty();
        if (handle) {
            if (handle == DRW::NoHandle || context.ambiguousSourceHandles.count(handle))
                return false;
            const auto source = sourceStyles.find(handle);
            if (source == sourceStyles.end() || (!name.empty() && dxfSymbolNameKey(name) != source->second))
                return false;
            name = source->second;
        }
        const auto key = dxfSymbolNameKey(name);
        if (key.empty() || styles.find(key) == styles.end() || !uniqueStyle(key) || !isSafeDxfRecordText(name))
            return false;
        rowStyles[row] = std::move(name);
        return true;
    }

    static bool hasColorMetadata(const DRW_DwgCmColor& color) {
        return color.flags || color.rgb24 != -1 || color.hasRgbColor
            || !color.colorName.empty() || !color.bookName.empty();
    }

    static bool hasColor(const DRW_DwgCmColor& color) {
        return hasColorMetadata(color) || color.method || color.index || color.sourceVersion != DRW::UNKNOWNV;
    }

    static bool indexedColor(const DRW_DwgCmColor& color) {
        return !hasColorMetadata(color)
            && ((color.method == 0xC0u && color.index == 256)
                || (color.method == 0xC1u && color.index == 0)
                || (color.method == 0xC3u && color.index > 0 && color.index <= 255));
    }

    bool validRows() const {
        for (std::size_t i = 0; i < rowStyles.size(); ++i) {
            const int align = table.m_tableRowAlignmentOverrides[i];
            const double height = table.m_tableRowHeightOverrides[i];
            const auto& text = table.m_tableRowTextColors[i];
            const auto& fill = table.m_tableRowFillColors[i];
            if ((selected(Alignment, i) ? align < 1 || align > 9 : align != 0)
                || !std::isfinite(height) || (!selected(TextHeight, i) && height != 0.0)
                || (selected(TextColor, i) ? !indexedColor(text) : hasColor(text))
                || (selected(FillColor, i) ? !indexedColor(fill) : hasColor(fill))
                || (!selected(FillNone, i) && table.m_tableRowFillNone[i]))
                return false;
        }
        return true;
    }

    static int signedLineweight(int raw) {
        return raw <= 32767 ? raw : raw - 65536;
    }

    bool validBorders() const {
        const auto weights = table.m_borderLineweightOverrideFlags;
        const auto visibility = table.m_borderVisibilityOverrideFlags;
        if (table.m_borderColorOverrideFlags || ((weights | visibility) & ~0x3FFFFu)
            || std::any_of(table.m_tableBorderColors.begin(), table.m_tableBorderColors.end(), hasColor))
            return false;
        for (std::size_t i = 0; i < 18; ++i) {
            const bool hasWeight = (weights & (1u << i)) != 0;
            const bool hasVisibility = (visibility & (1u << i)) != 0;
            const int raw = table.m_tableBorderLineweights[i];
            const int visible = table.m_tableBorderVisibilities[i];
            if (hasWeight != table.m_hasTableBorderLineweightOverrides[i]
                || (hasWeight ? raw < 0 || raw > 65535
                    || !drw_detail::isValidTableLineWeight(signedLineweight(raw)) : raw != 0)
                || hasVisibility != table.m_hasTableBorderVisibilityOverrides[i]
                || (visible != 0 && (!hasVisibility || visible != 1)))
                return false;
        }
        return true;
    }

    bool validateOverrides() {
        bool resolved = true;
        for (std::size_t i = 0; i < rowStyles.size(); ++i)
            resolved = resolveRowStyle(i) && resolved;
        const auto flags = table.m_tableOverrideFlags;
        return table.m_dataVersion >= 0 && table.m_dataVersion <= 32767
            && (version >= DRW::AC1024 || table.m_dataVersion == 0)
            && table.m_flowDirection >= 0 && table.m_flowDirection <= 32767
            && (!(flags & 4u) || table.m_flowDirection <= 1)
            && (!(flags & 2u) || table.m_headerSuppressed)
            && !(flags & ~0x007FFFFFu) && resolved && validRows() && validBorders()
            && std::isfinite(table.m_horizontalCellMargin) && std::isfinite(table.m_verticalCellMargin)
            && table.m_horizontalCellMargin >= 0.0 && table.m_verticalCellMargin >= 0.0;
    }

    void writeGrid(dxfWriter& writer) const {
        DRW_Coord horizontal = table.m_horizontalDirection;
        if (horizontal.x == 0.0 && horizontal.y == 0.0 && horizontal.z == 0.0)
            horizontal.x = 1.0;
        writer.writeDouble(11, horizontal.x);
        writer.writeDouble(21, horizontal.y);
        writer.writeDouble(31, horizontal.z);
        writer.writeInt32(90, table.m_valueFlag);
        writer.writeInt32(91, static_cast<int>(rows));
        writer.writeInt32(92, static_cast<int>(columns));
        writer.writeInt32(93, static_cast<int>(table.m_tableOverrideFlags));
        writer.writeInt32(94, static_cast<int>(table.m_borderColorOverrideFlags));
        writer.writeInt32(95, static_cast<int>(table.m_borderLineweightOverrideFlags));
        writer.writeInt32(96, static_cast<int>(table.m_borderVisibilityOverrideFlags));
        for (const auto& row : content.m_rows)
            writer.writeDouble(141, row.m_height);
        for (std::size_t i = 0; i < columns; ++i)
            writer.writeDouble(142, i < content.m_columns.size() ? content.m_columns[i].m_width : 0.0);
    }

    void writeCellBorders(dxfWriter& writer, const DRW_TableCell& cell) const {
        static constexpr int colors[] = {69, 65, 66, 68};
        static constexpr int weights[] = {279, 275, 276, 278};
        static constexpr int visibility[] = {289, 285, 286, 288};
        const bool modern = version >= DRW::AC1021;
        const auto flags = canWriteLegacyTableCellOverride(version, cell) ? cell.m_overrideFlags : 0u;
        for (std::size_t i = 0; i < 4; ++i) {
            const auto& edge = cell.m_borders[i];
            if ((modern || (flags & (0x40u << i))) && edge.m_colorRgb >= 0)
                writer.writeInt16(colors[i], edge.m_colorRgb);
            if ((modern && edge.m_lineWeight != 0) || (flags & (0x400u << i)))
                writer.writeInt16(weights[i], edge.m_lineWeight);
            if ((modern || (flags & (0x4000u << i))) && (edge.m_hasDxfVisibility || !edge.m_visible))
                writer.writeInt16(visibility[i], edge.m_visible ? 1 : 0);
        }
    }

    bool writeBlockCell(dxfWriter& writer, const DRW_TableCell& cell, std::uint8_t spelling) const {
        const auto handle = remap(cell.m_blockHandle);
        if (!handle)
            return fail();
        writer.writeString(340, dxfFieldHandleText(handle));
        if (cell.m_blockScale != 1.0)
            writer.writeDouble(144, cell.m_blockScale);
        if (!cell.m_attributes.empty() || (spelling & 2u)) {
            writer.writeInt16(179, static_cast<int>(cell.m_attributes.size()));
            for (const auto& attribute : cell.m_attributes) {
                writer.writeString(331, dxfFieldHandleText(remap(attribute.m_attdefHandle)));
                writer.writeUtf8String(300, attribute.m_text);
            }
        }
        if (version == DRW::AC1018 && (cell.m_overrideFlags & 1u))
            writer.writeInt16(170, cell.m_textAlignment);
        return true;
    }

    bool writeTextCell(dxfWriter& writer, const DRW_TableCell& cell) const {
        const auto text = tableCellText(cell);
        if (version >= DRW::AC1021) {
            const auto& value = cell.m_contents.front().m_value;
            // Keep a retained cache intact. Long authored text has no cache.
            const auto& cache = retainedTableString(value) || text.size() > 255 ? value.m_valueString : text;
            return writer.writeUtf8String(301, "CELL_VALUE")
                && writer.writeInt32(93, 0) && writer.writeInt32(90, 4)
                && writer.writeUtf8Chunks(text, 2, 1, 250u)
                && writer.writeInt32(94, 0) && writer.writeUtf8String(300, "")
                && writer.writeUtf8StringBounded(302, cache, 255u)
                && writer.writeUtf8String(304, "ACVALUE_END");
        }
        if (!writer.writeUtf8Chunks(text, 2, 1, 250u))
            return false;
        if (version == DRW::AC1018) {
            const auto flags = cell.m_overrideFlags;
            if (flags & 0x01u)
                writer.writeInt16(170, cell.m_textAlignment);
            if (flags & 0x20u)
                writer.writeDouble(140, cell.m_textHeight);
            if (flags & 0x08u)
                writer.writeInt16(64, cell.m_textColorRgb);
            if (flags & 0x04u)
                writer.writeInt16(63, cell.m_fillColorRgb);
            if (flags & 0x02u)
                writer.writeInt16(283, cell.m_backgroundEnabled ? 1 : 0);
        }
        return true;
    }

    bool writeCell(dxfWriter& writer, const DRW_TableCell& cell, std::size_t index) const {
        const auto spelling = presence.empty() ? std::uint8_t{0} : presence[index];
        writer.writeInt16(171, cell.m_type);
        writer.writeInt16(172, cell.m_edgeFlags);
        writer.writeInt16(173, cell.m_isMerged ? 1 : 0);
        writer.writeInt16(174, cell.m_autoFit ? 1 : 0);
        const bool span = cell.m_isMerged || (legacyMerge && (cell.m_mergedWidth > 1 || cell.m_mergedHeight > 1));
        writer.writeInt16(175, span ? cell.m_mergedWidth : 1);
        writer.writeInt16(176, span ? cell.m_mergedHeight : 1);
        if (version >= DRW::AC1021) {
            writer.writeInt32(91, static_cast<int>(cell.m_overrideFlags));
            writer.writeInt16(178, cell.m_virtualEdgeFlags);
            writer.writeInt32(92, cell.m_flags);
        } else if (cell.m_overrideFlags || (spelling & 1u)) {
            writer.writeInt16(177, static_cast<int>(cell.m_overrideFlags));
            writer.writeInt16(178, 0);
        }
        writer.writeDouble(145, cell.m_rotation);
        if (version >= DRW::AC1021) {
            if (!cell.m_textStyleName.empty())
                writer.writeUtf8String(7, cell.m_textStyleName);
            if (cell.m_textHeight != 0.0)
                writer.writeDouble(140, cell.m_textHeight);
            if (cell.m_textAlignment)
                writer.writeInt16(170, cell.m_textAlignment);
            if (cell.m_textColorRgb >= 0)
                writer.writeInt16(64, cell.m_textColorRgb);
            if (cell.m_fillColorRgb >= 0)
                writer.writeInt16(63, cell.m_fillColorRgb);
            if (cell.m_backgroundEnabled)
                writer.writeInt16(283, 1);
        } else if (version == DRW::AC1018 && (cell.m_overrideFlags & 0x10u)) {
            writer.writeUtf8String(7, cellStyles[index]);
        }
        writeCellBorders(writer, cell);
        return cell.m_type == 2 ? writeBlockCell(writer, cell, spelling) : writeTextCell(writer, cell);
    }

    bool writeOverrides(dxfWriter& writer) const {
        const auto flags = table.m_tableOverrideFlags;
        if (table.m_flowDirection || (flags & 4u))
            writer.writeInt16(70, table.m_flowDirection);
        if (table.m_horizontalCellMargin != 0.0 || (flags & 8u))
            writer.writeDouble(40, table.m_horizontalCellMargin);
        if (table.m_verticalCellMargin != 0.0 || (flags & 0x10u))
            writer.writeDouble(41, table.m_verticalCellMargin);
        if (table.m_titleSuppressed || (flags & 1u))
            writer.writeInt16(280, table.m_titleSuppressed ? 1 : 0);
        if (table.m_headerSuppressed || (flags & 2u))
            writer.writeInt16(281, table.m_headerSuppressed ? 1 : 0);

        // Repeated groups are ordered by property first, then by row.
        for (std::size_t i = 0; i < rowStyles.size(); ++i)
            if (selected(Style, i))
                writer.writeUtf8String(7, rowStyles[i]);
        for (std::size_t i = 0; i < rowStyles.size(); ++i)
            if (selected(TextHeight, i))
                writer.writeDouble(140, table.m_tableRowHeightOverrides[i]);
        for (std::size_t i = 0; i < rowStyles.size(); ++i)
            if (selected(Alignment, i))
                writer.writeInt16(170, table.m_tableRowAlignmentOverrides[i]);
        for (const auto property : {FillColor, TextColor}) {
            const auto& colors = property == FillColor ? table.m_tableRowFillColors : table.m_tableRowTextColors;
            for (std::size_t i = 0; i < rowStyles.size(); ++i) {
                if (!selected(property, i))
                    continue;
                if (!indexedColor(colors[i]))
                    return fail();
                writer.writeInt16(property == FillColor ? 63 : 64, static_cast<int>(colors[i].index));
            }
        }
        for (std::size_t i = 0; i < rowStyles.size(); ++i)
            if (selected(FillNone, i))
                writer.writeInt16(283, table.m_tableRowFillNone[i] ? 0 : 1);
        for (std::size_t i = 0; i < 18; ++i)
            if (table.m_borderLineweightOverrideFlags & (1u << i))
                writer.writeInt16(274 + static_cast<int>(i % 6), signedLineweight(table.m_tableBorderLineweights[i]));
        // A stored visibility of zero means visible. TABLE DXF uses one.
        for (std::size_t i = 0; i < 18; ++i)
            if (table.m_borderVisibilityOverrideFlags & (1u << i))
                writer.writeInt16(284 + static_cast<int>(i % 6), table.m_tableBorderVisibilities[i] ? 0 : 1);
        return true;
    }
};

} // namespace

bool dxfRW::writeTableWithLegacySourcePresence(
    DRW_Table *ent, const std::vector<std::uint8_t>& legacyPresence) {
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

    const auto remap = [this](std::uint32_t source) { return remapObjectHandle(source); };
    const auto fail = [this]() { return failDxfWrite(); };
    DxfTableOutput<decltype(remap), decltype(fail)> output{
        *this, *ent, version, legacyPresence, m_resolvedTableStyleHandles, m_sourceBlockRecordHandles,
        m_sourceTextStyleNamesByHandle, textStyleMap, m_writingContext, remap, fail};
    if (!output.validateGrid() || !output.validateOverrides()) {
        if (output.badAttribute)
            recordOperationDiagnostic(DRW::OperationPhase::Entities, DRW::OperationCause::ValidationFailure,
                "table-cell-attribute-reference", "TABLE block-cell ATTDEF handle is not uniquely emitted",
                0, false, output.badAttribute->m_attdefHandle, true);
        return failDxfWrite();
    }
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

    if (hasUnsupportedDxfAttributes(*ent))
        return failDxfWrite();

    EntityRecordScope scope(*this, ent);
    if (!preflightInsertTargetBody(ent))
        return false;
    AttributeHandleRollback attributeState;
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

    output.writeGrid(*writer);
    for (std::size_t row = 0; row < output.rows; ++row) {
        for (std::size_t column = 0; column < output.columns; ++column) {
            if (!output.writeCell(*writer, ent->m_content.m_rows[row].m_cells[column],
                                  row * output.columns + column))
                return false;
        }
    }
    if (!output.writeOverrides(*writer))
        return false;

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

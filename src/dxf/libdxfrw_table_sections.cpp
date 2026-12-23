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
#include "libdxfrw_detail.h"
#include "intern/dxfwriter.h"
#include "intern/dxftablecapacity.h"

#include <array>
#include <algorithm>
#include <map>
#include <sstream>
#include <string_view>
#include <type_traits>

namespace {
struct FixedSpace {
    std::uint32_t owner;
    std::uint32_t begin;
    std::uint32_t end;
    const char* name;
    const char* r12Name;
};

// Both BLOCK and ENDBLK belong to the corresponding BLOCK_RECORD.
constexpr FixedSpace fixedSpaces[] = {
    {DRW::DxfModelSpaceBlockRecordHandle, 0x20, 0x21, "*Model_Space", "$MODEL_SPACE"},
    {DRW::DxfPaperSpaceBlockRecordHandle, 0x1C, 0x1D, "*Paper_Space", "$PAPER_SPACE"}
};

void writeFixedBlockBeginFields(dxfWriter& writer, DRW::Version version,
                                const FixedSpace& space) {
    const bool modern = version > DRW::AC1009;
    const char* name = modern ? space.name : space.r12Name;
    if (modern)
        writer.writeString(100, "AcDbEntity");
    writer.writeString(8, "0");
    if (modern)
        writer.writeString(100, "AcDbBlockBegin");
    writer.writeString(2, name);
    writer.writeInt16(70, 0);
    writer.writeDouble(10, 0.0);
    writer.writeDouble(20, 0.0);
    writer.writeDouble(30, 0.0);
    writer.writeString(3, name);
    writer.writeString(1, "");
}

template <typename Row>
bool writeDefaultTableRow(dxfRW& owner, bool present, const char* name,
                          bool (dxfRW::*writeRow)(Row*)) {
    if (present)
        return true;
    Row row;
    row.name = name;
    return (owner.*writeRow)(&row);
}

template <typename T>
class ScalarRestoreScope final {
    static_assert(std::is_scalar_v<T>);
public:
    ScalarRestoreScope(T& target, T value) noexcept
        : m_target(target), m_previous(target) {
        m_target = value;
    }

    ~ScalarRestoreScope() { m_target = m_previous; }

    ScalarRestoreScope(const ScalarRestoreScope&) = delete;
    ScalarRestoreScope& operator=(const ScalarRestoreScope&) = delete;

private:
    T& m_target;
    T m_previous;
};
}

namespace {
bool appendDxfWriterBytes(dxfWriter& writer, const std::string& bytes){
    std::ostream* output = writer.stream();
    if (output == nullptr || writer.hasWriteError())
        return false;
    if (!bytes.empty())
        output->write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!output->good()) {
        writer.markWriteError();
        return false;
    }
    return true;
}
}

namespace {
bool writeDxfNonnegativeGroup70Placeholder(dxfWriter& writer,
                                      std::streampos& groupOffset){
    std::ostringstream* stream =
        dynamic_cast<std::ostringstream*>(writer.stream());
    if (stream == nullptr)
        return false;
    groupOffset = stream->tellp();
    return groupOffset != std::streampos(-1)
        && writer.writeInt16(70, 0);
}
}

namespace {
bool backpatchDxfNonnegativeGroup70(dxfWriter& writer,
                               std::streampos groupOffset,
                               std::size_t count, bool binary,
                               bool r12Binary){
    if (!DRW::intern::dxfTableCapacityFitsGroup70(count))
        return false;
    std::ostringstream* stream =
        dynamic_cast<std::ostringstream*>(writer.stream());
    if (stream == nullptr || groupOffset == std::streampos(-1))
        return false;

    const std::streampos endPosition = stream->tellp();
    if (endPosition == std::streampos(-1))
        return false;
    const std::streamoff groupStart = groupOffset - std::streampos(0);
    const std::streamoff endOffset = endPosition - std::streampos(0);
#if defined(_WIN32)
    const std::streamoff asciiCodeWidth = 5; // three code digits plus CRLF
    const std::streamoff asciiValueWidth = 7; // five value digits plus CRLF
#else
    const std::streamoff asciiCodeWidth = 4; // three code digits plus LF
    const std::streamoff asciiValueWidth = 6; // five value digits plus LF
#endif
    const std::streamoff codeWidth = !binary ? asciiCodeWidth : (r12Binary ? 1 : 2);
    const std::streamoff valueWidth = binary ? 2 : asciiValueWidth;
    const std::streamoff valueOffset = groupStart + codeWidth;
    if (groupStart < 0 || valueOffset < groupStart
        || endOffset < valueOffset + valueWidth)
        return false;

    stream->seekp(valueOffset, std::ios::beg);
    if (!stream->good())
        return false;
    if (binary) {
        const std::uint16_t value = static_cast<std::uint16_t>(count);
        const char bytes[] = {
            static_cast<char>(value & 0xFFU),
            static_cast<char>((value >> 8U) & 0xFFU)
        };
        stream->write(bytes, sizeof(bytes));
    } else {
        const std::string digits = std::to_string(count);
        if (digits.size() > 5u)
            return false;
        const std::string padded(5u - digits.size(), ' ');
        stream->write(padded.data(),
                      static_cast<std::streamsize>(padded.size()));
        stream->write(digits.data(),
                      static_cast<std::streamsize>(digits.size()));
    }
    if (!stream->good())
        return false;
    stream->seekp(endPosition);
    return stream->good();
}
}

bool dxfRW::writeTables() {
    return writeTables(nullptr);
}

bool dxfRW::writeTables(const char** outputStage) {
    const auto setOutputStage = [outputStage](const char* stage) {
        if (outputStage != nullptr)
            *outputStage = stage;
    };
    setOutputStage("TABLES preflight");
    if (!preflightDxfWrite())
        return failDxfWrite();
    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    DxfTableRowCounterScope tableRows(m_dxfTableRowCount,
                                      m_dxfTableRowCountActive);
    const auto hasWriteFailure = [this]() {
        return m_writeError || writer == nullptr || writer->hasWriteError();
    };
    const auto writeTableHeader = [this](std::string_view name, const char* handle,
                                         std::uint32_t layerDictionary) {
        writer->writeString(0, "TABLE");
        writer->writeString(2, name);
        if (version <= DRW::AC1009)
            return true;
        writer->writeString(5, handle);
        if (layerDictionary != 0u) {
            const std::uint32_t emitted = m_referenceResolver
                ? resolveReference(layerDictionary) : remapObjectHandle(layerDictionary);
            if (emitted == DRW::NoHandle)
                return failDxfWrite();
            writer->writeString(102, "{ACAD_XDICTIONARY");
            writer->writeString(360, toHexStr(emitted));
            writer->writeString(102, "}");
        }
        // LTYPE already carries an owner in R14.
        if (version > DRW::AC1014 || (version == DRW::AC1014 && name == "LTYPE"))
            writer->writeString(330, "0");
        writer->writeString(100, "AcDbSymbolTable");
        return true;
    };
    std::streampos countOffset;
    const auto beginTable = [&](const char* name, const char* handle,
                                std::uint32_t layerDictionary = 0u) {
        if (!writeTableHeader(name, handle, layerDictionary))
            return false;
        tableRows.reset();
        if (writer == nullptr || !writeDxfNonnegativeGroup70Placeholder(*writer, countOffset))
            return failDxfWrite();
        return true;
    };
    const auto endTable = [&]() {
        if (hasWriteFailure())
            return false;
        if (!backpatchDxfNonnegativeGroup70(*writer, countOffset, tableRows.value(),
                                             binFile, binFile && version <= DRW::AC1009))
            return failDxfWrite();
        writer->writeString(0, "ENDTAB");
        return !hasWriteFailure();
    };

    setOutputStage("VPORT table");
    if (!beginTable("VPORT", "8") || hasWriteFailure())
        return false;
    dimstyleStd = false;
    iface->writeVports();
    if (hasWriteFailure()
        || !writeDefaultTableRow(*this, dimstyleStd, "*ACTIVE", &dxfRW::writeVport)
        || !endTable())
        return false;

    setOutputStage("LTYPE table");
    struct MandatoryLineType {
        const char* key;
        const char* displayName;
        std::uint32_t handle;
        const char* description;
    };
    constexpr std::array<MandatoryLineType, 3> required{{
        {"BYBLOCK", "ByBlock", 0x14u, ""},
        {"BYLAYER", "ByLayer", 0x15u, ""},
        {"CONTINUOUS", "Continuous", 0x16u, "Solid line"}
    }};
    std::map<std::string, const DRW_LType*> mandatoryLinetypes;
    for (const DRW_LType& lineType : m_canonicalLineTypeMetadata) {
        const std::string key = dxfSymbolNameKey(lineType.name);
        const auto match = std::find_if(required.begin(), required.end(),
            [&key](const MandatoryLineType& item) { return key == item.key; });
        if (match == required.end())
            continue;
        if (lineType.flags < 0 || (lineType.flags & ~0x70) != 0
            || ((lineType.flags & 0x20) != 0 && (lineType.flags & 0x10) == 0))
            return failDxfWrite();
        if (lineType.size != 0 || lineType.length != 0.0 || lineType.alignment != 'A'
            || !lineType.path.empty() || !lineType.segments.empty() || !lineType.shapeHandles.empty())
            return failDxfWrite();
        if (!mandatoryLinetypes.emplace(key, &lineType).second
            || (lineType.handle != 0 && !bindSourceEntityHandle(lineType.handle, match->handle)))
            return failDxfWrite();
    }
    if (!beginTable("LTYPE", "5"))
        return false;
    for (const auto& lineType : required) {
        const auto found = mandatoryLinetypes.find(lineType.key);
        const DRW_LType* metadata = found == mandatoryLinetypes.end() ? nullptr : found->second;
        writer->writeString(0, "LTYPE");
        if (version > DRW::AC1009)
            writer->writeString(5, toHexStr(lineType.handle));
        if (metadata && !writeTableEntryAppData(*metadata))
            return false;
        if (version > DRW::AC1009) {
            if (version >= DRW::AC1014)
                writer->writeString(330, "5");
            writer->writeString(100, "AcDbSymbolTableRecord");
            writer->writeString(100, "AcDbLinetypeTableRecord");
            writer->writeString(2, lineType.displayName);
        } else {
            writer->writeString(2, lineType.key);
        }
        writer->writeInt16(70, metadata ? metadata->flags : 0);
        if (!writer->writeUtf8String(3, metadata ? std::string_view(metadata->desc)
                                                 : std::string_view(lineType.description)))
            return false;
        writer->writeInt16(72, 65);
        writer->writeInt16(73, 0);
        writer->writeDouble(40, 0.0);
        if ((metadata && !metadata->extData.empty() && !writeExtData(metadata->extData))
            || !recordDxfTableRow())
            return false;
    }
    if (hasWriteFailure())
        return false;
    iface->writeLTypes();
    if (!endTable())
        return false;

    setOutputStage("LAYER table");
    std::uint32_t sourceLayerControlHandle = 0u;
    std::uint32_t sourceLayerControlDictionary = 0u;
    auto* layerControlHandler =
        dynamic_cast<DRW_DxfLayerTableControlHandler*>(iface);
    const bool writeLayerControlExtension = layerControlHandler != nullptr
        && layerControlHandler->wantsDxfLayerTableControl();
    if (writeLayerControlExtension) {
        if (!layerControlHandler->getDxfLayerTableControl(
                sourceLayerControlHandle, sourceLayerControlDictionary)
            || sourceLayerControlHandle == 0u
            || sourceLayerControlHandle == DRW::NoHandle
            || sourceLayerControlDictionary == 0u
            || sourceLayerControlDictionary == DRW::NoHandle
            || version <= DRW::AC1009
            || !bindSourceEntityHandle(sourceLayerControlHandle, 2u))
            return failDxfWrite();
    }
    if (!beginTable("LAYER", "2", sourceLayerControlDictionary) || hasWriteFailure())
        return false;
    wlayer0 = false;
    iface->writeLayers();
    if (hasWriteFailure()
        || !writeDefaultTableRow(*this, wlayer0, "0", &dxfRW::writeLayer)
        || !endTable())
        return false;

    setOutputStage("STYLE table");
    if (!beginTable("STYLE", "3") || hasWriteFailure())
        return false;
    dimstyleStd = false;
    iface->writeTextstyles();
    if (hasWriteFailure()
        || !writeDefaultTableRow(*this, dimstyleStd, "Standard", &dxfRW::writeTextstyle)
        || !endTable())
        return false;
    for (const auto& reference : m_pendingLTypeStyleReferences) {
        const auto actual = m_writtenDxfSourceTableHandles.find(reference.first);
        if (m_sourceTextStyleNamesByHandle.count(reference.first) != 1u
            || actual == m_writtenDxfSourceTableHandles.end()
            || actual->second != reference.second
            || m_writtenDxfTableSourceHandles.count(reference.second) != 1u
            || m_writtenDxfTableSourceHandles.at(reference.second) != reference.first)
            return failDxfWrite();
    }

    setOutputStage("VIEW table");
    if (!beginTable("VIEW", "6") || hasWriteFailure())
        return false;
    iface->writeViews();
    if (!endTable())
        return false;

    setOutputStage("UCS table");
    if (!beginTable("UCS", "7") || hasWriteFailure())
        return false;
    iface->writeUCSs();
    if (!endTable())
        return false;

    setOutputStage("APPID table");
    if (!beginTable("APPID", "9"))
        return false;
    writer->writeString(0, "APPID");
    if (version > DRW::AC1009) {
        writer->writeString(5, "12");
        if (version > DRW::AC1014)
            writer->writeString(330, "9");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbRegAppTableRecord");
    }
    writer->writeString(2, "ACAD");
    std::streampos canonicalAppIdFlagOffset;
    if (!writeDxfNonnegativeGroup70Placeholder(*writer, canonicalAppIdFlagOffset))
        return failDxfWrite();
    if (!recordDxfTableRow())
        return false;
    m_registeredDxfXdataAppIds.insert("ACAD");
    if (hasWriteFailure())
        return false;
    DxfCanonicalAppIdFlagSink canonicalAppIdFlags{this, false, 0};
    {
        ScalarRestoreScope<DxfCanonicalAppIdFlagSink*> scope(
            activeDxfCanonicalAppIdFlagSink, &canonicalAppIdFlags);
        iface->writeAppId();
    }
    if (!hasWriteFailure()
        && !backpatchDxfNonnegativeGroup70(*writer, canonicalAppIdFlagOffset,
            static_cast<std::size_t>(canonicalAppIdFlags.flags), binFile,
            binFile && version <= DRW::AC1009))
        return failDxfWrite();
    if (hasWriteFailure() || !validateDxfXdataAppIdRegistrations() || !endTable())
        return false;

    setOutputStage("DIMSTYLE table");
    if (!beginTable("DIMSTYLE", "A"))
        return false;
    if (version > DRW::AC1014) {
        writer->writeString(100, "AcDbDimStyleTable");
        if (version != DRW::AC1024)
            writer->writeInt16(71, 1); // legacy table-definition marker
    }
    if (hasWriteFailure())
        return false;
    dimstyleStd = false;
    const auto writeDimstyleRows = [&]() {
        iface->writeDimstyles();
        return !hasWriteFailure()
            && writeDefaultTableRow(*this, dimstyleStd, "Standard", &dxfRW::writeDimstyle);
    };
    if (version == DRW::AC1024) {
        std::vector<std::uint32_t> dimstyleHandles;
        std::string stagedDimstyleRows;
        {
            DxfWriterStreamCaptureScope rowCapture(*writer);
            if (!rowCapture.valid())
                return failDxfWrite();
            DxfDimstyleHeaderHandleSink sink{
                this, &dimstyleHandles, activeDxfDimstyleHeaderHandleSink};
            ScalarRestoreScope<DxfDimstyleHeaderHandleSink*> handleSink(
                activeDxfDimstyleHeaderHandleSink, &sink);
            if (!writeDimstyleRows())
                return false;
            if (hasWriteFailure()
                || dimstyleHandles.size() != tableRows.value()
                || dimstyleHandles.size()
                    > static_cast<std::size_t>(
                        std::numeric_limits<std::int16_t>::max()))
                return failDxfWrite();
            stagedDimstyleRows = rowCapture.bytes();
        }
        writer->writeInt16(71, static_cast<int>(dimstyleHandles.size()));
        for (std::uint32_t handle : dimstyleHandles)
            writer->writeString(340, toHexStr(handle));
        if (hasWriteFailure()
            || !appendDxfWriterBytes(*writer, stagedDimstyleRows))
            return failDxfWrite();
    } else if (!writeDimstyleRows()) {
        return false;
    }
    if (!endTable())
        return false;

    setOutputStage("BLOCK_RECORD table");
    if (version > DRW::AC1009) {
        if (!writeTableHeader("BLOCK_RECORD", "1", 0u))
            return false;
        writer->writeInt16(70, static_cast<int>(2 + m_pendingBlockRecords.size()));
        for (const auto& space : fixedSpaces) {
            writer->writeString(0, "BLOCK_RECORD");
            writer->writeString(5, toHexStr(space.owner));
            if (!writeSourceBlockRecordExtensionDictionary(space.owner))
                return false;
            if (version > DRW::AC1014)
                writer->writeString(330, "1");
            writer->writeString(100, "AcDbSymbolTableRecord");
            writer->writeString(100, "AcDbBlockTableRecord");
            writer->writeString(2, space.name);
            if (version >= DRW::AC1015 && !writeSourceBlockRecordLayoutLink(space.owner))
                return false;
            if (version > DRW::AC1018) {
                writer->writeInt16(70, 0);
                writer->writeInt16(280, 1);
                writer->writeInt16(281, 0);
            }
        }
    }
    if (hasWriteFailure())
        return false;
    for (const PendingDxfBlockRecord& record : m_pendingBlockRecords) {
        if (!emitBlockRecord(record))
            return false;
    }
    if (version > DRW::AC1009) {
        writer->writeString(0, "ENDTAB");
    } else {
        // R12 has no BLOCK_RECORD table or record handles. Preserve the
        // historical callback order without unnecessary pre-collection.
        iface->writeBlockRecords();
        if (hasWriteFailure())
            return false;
    }
    if (hasWriteFailure() || !commitDxfWriteSection(record, [this](std::string_view bytes) {
            return inspectDxfWriteSection(m_dxfTablesWriteInspector, bytes);
        }))
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeBlocks() {
    if (!preflightDxfWrite())
        return false;
    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    const bool trackPictureBodies = m_requireResolvedBlockOwners
        && version > DRW::AC1009;
    if (trackPictureBodies
        && (m_dxfBlockSectionActive || m_dxfBlockSectionComplete
            || !m_currentDxfBlockName.empty()
            || !m_emittedDxfBlockBodyNames.empty()
            || !m_pendingDxfDimensionPictureBlocks.empty()
            || !m_pendingDxfInsertBodyTargets.empty()))
        return failDxfWrite();
    m_dxfBlockSectionActive = trackPictureBodies;
    m_dxfBlockSectionComplete = false;
    const auto writePaperContents = [this](DRW_DxfFixedPaperSpaceWriter& paperWriter) {
        struct PaperContentScope {
            dxfRW& owner;
            const bool previousWriting;
            const std::uint32_t previousHandle;
            std::string previousName;
            explicit PaperContentScope(dxfRW& o)
                : owner(o), previousWriting(o.writingBlock), previousHandle(o.currHandle),
                  previousName(o.m_currentDxfBlockName) {
                owner.m_currentDxfBlockName = "*PAPER_SPACE";
                owner.m_dxfFixedPaperContentActive = true;
                owner.writingBlock = true;
                owner.currHandle = DRW::DxfPaperSpaceBlockRecordHandle;
            }
            ~PaperContentScope() {
                owner.m_dxfFixedPaperContentActive = false;
                owner.writingBlock = previousWriting;
                owner.currHandle = previousHandle;
                owner.m_currentDxfBlockName.swap(previousName);
            }
        } scope(*this);
        if (!paperWriter.writeDxfFixedPaperSpaceContents()
            || m_writeError || writer->hasWriteError())
            return failDxfWrite();
        return true;
    };
    const auto writeIdentity = [this](std::uint32_t handle, std::uint32_t owner) {
        if (version > DRW::AC1009)
            writer->writeString(5, toHexStr(handle));
        if (version > DRW::AC1014)
            writer->writeString(330, toHexStr(owner));
    };
    for (const auto& space : fixedSpaces) {
        const bool paper = space.owner == DRW::DxfPaperSpaceBlockRecordHandle;
        const auto& begin = paper ? m_fixedPaperSpaceBlockBegin : m_fixedModelSpaceBlockBegin;
        writer->writeString(0, "BLOCK");
        if (version > DRW::AC1009) {
            if (begin && !bindSourceBlockHandle(begin.get(), space.begin, SourceBlockBoundary::Begin))
                return false;
            writeIdentity(space.begin, space.owner);
            if (begin && (!writeEntityReferenceGroups(begin.get())
                || (version >= DRW::AC1014 && !writeAppData(begin->appData))))
                return failDxfWrite();
        }
        writeFixedBlockBeginFields(*writer, version, space);
        if (paper) {
            auto* paperWriter = dynamic_cast<DRW_DxfFixedPaperSpaceWriter*>(iface);
            if (paperWriter && !writePaperContents(*paperWriter))
                return false;
        }

        const auto& end = paper ? m_fixedPaperSpaceBlockEnd : m_fixedModelSpaceBlockEnd;
        if (end && version > DRW::AC1009 && !bindSourceBlockHandle(end.get(), space.end, SourceBlockBoundary::End))
            return false;
        if (end && !validateSourceBlockEndOwner(end.get(), space.owner))
            return false;
        writer->writeString(0, "ENDBLK");
        writeIdentity(space.end, space.owner);
        if (end) {
            if (!writeBlockEndCommonFields(*end))
                return failDxfWrite();
        } else {
            if (version > DRW::AC1009)
                writer->writeString(100, "AcDbEntity");
            writer->writeString(8, "0");
            if (version > DRW::AC1009)
                writer->writeString(100, "AcDbBlockEnd");
        }
    }

    if (m_writeError || writer->hasWriteError())
        return failDxfWrite();
    if (trackPictureBodies) {
        for (const auto& space : fixedSpaces) {
            if (!recordEmittedDxfBlockBody(space.name))
                return failDxfWrite();
        }
    }
    writingBlock = false;
    {
        ScalarRestoreScope<bool> remapPhase(m_dxfWriteBlockRemapPhase, true);
        iface->writeBlocks();
    }
    if (m_writeError || writer->hasWriteError())
        return false;
    if (writingBlock && !writeBlockEnd(nullptr))
        return false;
    if (trackPictureBodies) {
        const auto requireBodies = [this](const auto& references, const char* code,
                                          const char* message) {
            for (const auto& pending : references) {
                if (m_emittedDxfBlockBodyNames.count(pending.first) != 0)
                    continue;
                recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                    DRW::OperationCause::ValidationFailure, code, message,
                    0, false, pending.second, pending.second != DRW::NoHandle);
                return failDxfWrite();
            }
            return true;
        };
        if (!requireBodies(m_pendingDxfDimensionPictureBlocks,
                "incomplete-dimension-picture-block",
                "DIMENSION picture BLOCK_RECORD has no emitted BLOCK body")
            || !requireBodies(m_pendingDxfInsertBodyTargets,
                "incomplete-insert-target-block",
                "nested INSERT BLOCK_RECORD has no emitted BLOCK body")
            || !requireBodies(m_pendingDxfDimstyleBlockResources,
                "incomplete-dimstyle-arrow-block",
                "DIMSTYLE arrow BLOCK_RECORD has no emitted BLOCK body"))
            return false;
    }
    m_dxfBlockSectionActive = false;
    m_dxfBlockSectionComplete = trackPictureBodies;
    const auto inspect = [this](std::string_view bytes) {
        if (!m_dxfEntitySectionsWriteInspector) return true;
        return inspectDxfWriteSection([this](const auto& view) {
            return m_dxfEntitySectionsWriteInspector(view, "BLOCKS");
        }, bytes);
    };
    if (m_writeError || writer->hasWriteError()
        || !commitDxfWriteSection(record, inspect))
        return failDxfWrite();
    state.commit();
    return true;
}

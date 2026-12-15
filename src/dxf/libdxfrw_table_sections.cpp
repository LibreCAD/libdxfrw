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
#include <map>
#include <sstream>
#include <string_view>

namespace {
template <typename T>
class PointerRestoreScope final {
public:
    PointerRestoreScope(T*& target, T* value) noexcept
        : m_target(target), m_previous(target) {
        m_target = value;
    }

    ~PointerRestoreScope() { m_target = m_previous; }

    PointerRestoreScope(const PointerRestoreScope&) = delete;
    PointerRestoreScope& operator=(const PointerRestoreScope&) = delete;

private:
    T*& m_target;
    T* m_previous;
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
    if (!preflightDxfWrite()) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    DxfTableRowCounterScope tableRows(m_dxfTableRowCount,
                                      m_dxfTableRowCountActive);
    const auto hasWriteFailure = [this]() {
        return m_writeError || writer == nullptr || writer->hasWriteError();
    };
    const auto writeCapacityPlaceholder = [this](std::streampos& offset) {
        if (writer == nullptr
            || !writeDxfNonnegativeGroup70Placeholder(*writer, offset)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    const auto patchCapacity = [this, &tableRows](std::streampos offset) {
        if (writer == nullptr
            || !backpatchDxfNonnegativeGroup70(
                *writer, offset, tableRows.value(), binFile,
                binFile && version <= DRW::AC1009)) {
            m_writeError = true;
            return false;
        }
        return true;
    };
    const auto writeEndTable = [&]() {
        writer->writeString(0, "ENDTAB");
        return !hasWriteFailure();
    };

    setOutputStage("VPORT table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "VPORT");
    if (version > DRW::AC1009) {
        writer->writeString(5, "8");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos vportCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(vportCountOffset))
        return false;
/*** VPORT ***/
    if (hasWriteFailure())
        return false;
    dimstyleStd =false;
    iface->writeVports();
    if (hasWriteFailure())
        return false;
    if (!dimstyleStd) {
        DRW_Vport portact;
        portact.name = "*ACTIVE";
        if (!writeVport(&portact))
            return false;
    }
    if (hasWriteFailure() || !patchCapacity(vportCountOffset))
        return false;
    if (!writeEndTable())
        return false;
/*** LTYPE ***/
    setOutputStage("LTYPE table");
    std::map<std::string, const DRW_LType*> mandatoryLinetypes;
    const auto mandatoryHandle = [](const std::string& name) {
        const std::string key = dxfSymbolNameKey(name);
        if (key == "BYBLOCK")
            return 0x14u;
        if (key == "BYLAYER")
            return 0x15u;
        if (key == "CONTINUOUS")
            return 0x16u;
        return 0u;
    };
    for (const DRW_LType& lineType : m_canonicalLineTypeMetadata) {
        const std::uint32_t fixedHandle = mandatoryHandle(lineType.name);
        if (fixedHandle == 0)
            continue;
        if (lineType.flags < 0 || (lineType.flags & ~0x70) != 0
            || ((lineType.flags & 0x20) != 0 && (lineType.flags & 0x10) == 0))
            return failDxfWrite();
        if (lineType.size != 0 || lineType.length != 0.0 || lineType.alignment != 'A'
            || !lineType.path.empty() || !lineType.segments.empty() || !lineType.shapeHandles.empty())
            return failDxfWrite();
        const std::string key = dxfSymbolNameKey(lineType.name);
        if (!mandatoryLinetypes.emplace(key, &lineType).second
            || (lineType.handle != 0
                && !bindSourceEntityHandle(lineType.handle, fixedHandle))) {
            m_writeError = true;
            return false;
        }
    }
    const auto writeMandatoryMetadata = [this, &mandatoryLinetypes](
        const char* name) {
        const auto found = mandatoryLinetypes.find(name);
        if (found == mandatoryLinetypes.end())
            return true;
        return writeTableEntryAppData(*found->second);
    };
    const auto writeMandatoryExtData = [this, &mandatoryLinetypes](
        const char* name) {
        const auto found = mandatoryLinetypes.find(name);
        return found == mandatoryLinetypes.end()
            || found->second->extData.empty()
            || writeExtData(found->second->extData);
    };
    const auto mandatoryFlags = [&mandatoryLinetypes](const char* name) {
        const auto found = mandatoryLinetypes.find(name);
        return found == mandatoryLinetypes.end()
            ? 0 : found->second->flags;
    };
    const auto writeMandatoryDescription = [this, &mandatoryLinetypes](
        const char* name, const char* fallback) {
        const auto found = mandatoryLinetypes.find(name);
        return writer->writeUtf8String(3,
            found != mandatoryLinetypes.end()
                ? std::string_view(found->second->desc) : std::string_view(fallback));
    };
    writer->writeString(0, "TABLE");
    writer->writeString(2, "LTYPE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "5");
        if (version >= DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos lineTypeCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(lineTypeCountOffset))
        return false;
    struct MandatoryLineType {
        const char* key;
        const char* displayName;
        const char* handle;
        const char* description;
    };
    const MandatoryLineType required[] = {
        {"BYBLOCK", "ByBlock", "14", ""},
        {"BYLAYER", "ByLayer", "15", ""},
        {"CONTINUOUS", "Continuous", "16", "Solid line"}
    };
    for (const auto& lineType : required) {
        writer->writeString(0, "LTYPE");
        if (version > DRW::AC1009)
            writer->writeString(5, lineType.handle);
        if (!writeMandatoryMetadata(lineType.key))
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
        writer->writeInt16(70, mandatoryFlags(lineType.key));
        if (!writeMandatoryDescription(lineType.key, lineType.description))
            return false;
        writer->writeInt16(72, 65);
        writer->writeInt16(73, 0);
        writer->writeDouble(40, 0.0);
        if (!writeMandatoryExtData(lineType.key) || !recordDxfTableRow())
            return false;
    }

//Application linetypes
    if (hasWriteFailure())
        return false;
    iface->writeLTypes();
    if (hasWriteFailure() || !patchCapacity(lineTypeCountOffset))
        return false;
    if (!writeEndTable())
        return false;
/*** LAYER ***/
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
            || !bindSourceEntityHandle(sourceLayerControlHandle, 2u)) {
            m_writeError = true;
            return false;
        }
    }
    writer->writeString(0, "TABLE");
    writer->writeString(2, "LAYER");
    if (version > DRW::AC1009) {
        writer->writeString(5, "2");
        if (writeLayerControlExtension) {
            const std::uint32_t emittedDictionary = m_referenceResolver
                ? resolveReference(sourceLayerControlDictionary)
                : remapObjectHandle(sourceLayerControlDictionary);
            if (emittedDictionary == 0u
                || emittedDictionary == DRW::NoHandle) {
                m_writeError = true;
                return false;
            }
            writer->writeString(102, "{ACAD_XDICTIONARY");
            writer->writeString(360, toHexStr(emittedDictionary));
            writer->writeString(102, "}");
        }
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos layerCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(layerCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    wlayer0 = false;
    iface->writeLayers();
    if (hasWriteFailure())
        return false;
    if (!wlayer0) {
        DRW_Layer lay0;
        lay0.name = "0";
        if (!writeLayer(&lay0))
            return false;
    }
    if (hasWriteFailure() || !patchCapacity(layerCountOffset))
        return false;
    if (!writeEndTable())
        return false;
/*** STYLE ***/
    setOutputStage("STYLE table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "STYLE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "3");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
}
        writer->writeString(100, "AcDbSymbolTable");
}
    std::streampos styleCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(styleCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    dimstyleStd =false;
    iface->writeTextstyles();
    if (hasWriteFailure())
        return false;
    if (!dimstyleStd) {
        DRW_Textstyle tsty;
        tsty.name = "Standard";
        if (!writeTextstyle(&tsty))
            return false;
    }
    if (hasWriteFailure() || !patchCapacity(styleCountOffset))
        return false;
    if (!writeEndTable())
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
    writer->writeString(0, "TABLE");
    writer->writeString(2, "VIEW");
    if (version > DRW::AC1009) {
        writer->writeString(5, "6");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
}
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos viewCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(viewCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    iface->writeViews();
    if (hasWriteFailure() || !patchCapacity(viewCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("UCS table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "UCS");
    if (version > DRW::AC1009) {
        writer->writeString(5, "7");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
    }
    std::streampos ucsCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(ucsCountOffset))
        return false;
    if (hasWriteFailure())
        return false;
    iface->writeUCSs();
    if (hasWriteFailure() || !patchCapacity(ucsCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("APPID table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "APPID");
    if (version > DRW::AC1009) {
        writer->writeString(5, "9");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
        }
    std::streampos appIdCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(appIdCountOffset))
        return false;
    writer->writeString(0, "APPID");
    if (version > DRW::AC1009) {
        writer->writeString(5, "12");
        if (version > DRW::AC1014) {
            writer->writeString(330, "9");
    }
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
        PointerRestoreScope<DxfCanonicalAppIdFlagSink> scope(
            activeDxfCanonicalAppIdFlagSink, &canonicalAppIdFlags);
        iface->writeAppId();
    }
    if (!hasWriteFailure()
        && !backpatchDxfNonnegativeGroup70(*writer, canonicalAppIdFlagOffset,
            static_cast<std::size_t>(canonicalAppIdFlags.flags), binFile,
            binFile && version <= DRW::AC1009))
        return failDxfWrite();
    if (hasWriteFailure() || !validateDxfXdataAppIdRegistrations()
        || !patchCapacity(appIdCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("DIMSTYLE table");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "DIMSTYLE");
    if (version > DRW::AC1009) {
        writer->writeString(5, "A");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
        }
    std::streampos dimStyleCountOffset;
    tableRows.reset();
    if (!writeCapacityPlaceholder(dimStyleCountOffset))
        return false;
    if (version > DRW::AC1014) {
        writer->writeString(100, "AcDbDimStyleTable");
        if (version != DRW::AC1024)
            writer->writeInt16(71, 1); // legacy table-definition marker
        }
    if (hasWriteFailure())
        return false;
    dimstyleStd =false;
    if (version == DRW::AC1024) {
        std::vector<std::uint32_t> dimstyleHandles;
        std::string stagedDimstyleRows;
        {
            DxfWriterStreamCaptureScope rowCapture(*writer);
            if (!rowCapture.valid()) {
                m_writeError = true;
                return false;
            }
            DxfDimstyleHeaderHandleSink sink{
                this, &dimstyleHandles, activeDxfDimstyleHeaderHandleSink};
            PointerRestoreScope<DxfDimstyleHeaderHandleSink> handleSink(
                activeDxfDimstyleHeaderHandleSink, &sink);
            iface->writeDimstyles();
            if (hasWriteFailure())
                return false;
            if (!dimstyleStd) {
                DRW_Dimstyle dsty;
                dsty.name = "Standard";
                if (!writeDimstyle(&dsty))
                    return false;
            }
            if (hasWriteFailure()
                || dimstyleHandles.size() != tableRows.value()
                || dimstyleHandles.size()
                    > static_cast<std::size_t>(
                        std::numeric_limits<std::int16_t>::max())) {
                m_writeError = true;
                return false;
            }
            stagedDimstyleRows = rowCapture.bytes();
        }
        writer->writeInt16(71, static_cast<int>(dimstyleHandles.size()));
        for (std::uint32_t handle : dimstyleHandles)
            writer->writeString(340, toHexStr(handle));
        if (hasWriteFailure()
            || !appendDxfWriterBytes(*writer, stagedDimstyleRows)) {
            m_writeError = true;
            return false;
        }
    } else {
        iface->writeDimstyles();
        if (hasWriteFailure())
            return false;
        if (!dimstyleStd) {
            DRW_Dimstyle dsty;
            dsty.name = "Standard";
            if (!writeDimstyle(&dsty))
                return false;
        }
    }
    if (hasWriteFailure() || !patchCapacity(dimStyleCountOffset))
        return false;
    if (!writeEndTable())
        return false;

    setOutputStage("BLOCK_RECORD table");
    if (version > DRW::AC1009) {
        writer->writeString(0, "TABLE");
        writer->writeString(2, "BLOCK_RECORD");
        writer->writeString(5, "1");
        if (version > DRW::AC1014) {
            writer->writeString(330, "0");
        }
        writer->writeString(100, "AcDbSymbolTable");
        writer->writeInt16(
            70, static_cast<int>(2 + m_pendingBlockRecords.size()));
        writer->writeString(0, "BLOCK_RECORD");
        writer->writeString(5, "1F");
        if (!writeSourceBlockRecordExtensionDictionary(
                DRW::DxfModelSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1014) {
            writer->writeString(330, "1");
        }
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbBlockTableRecord");
        writer->writeString(2, "*Model_Space");
        if (version >= DRW::AC1015
            && !writeSourceBlockRecordLayoutLink(
                DRW::DxfModelSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1018) {
            //    writer->writeInt16(340, 22);
            writer->writeInt16(70, 0);
            writer->writeInt16(280, 1);
            writer->writeInt16(281, 0);
        }
        writer->writeString(0, "BLOCK_RECORD");
        writer->writeString(5, "1E");
        if (!writeSourceBlockRecordExtensionDictionary(
                DRW::DxfPaperSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1014) {
            writer->writeString(330, "1");
        }
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbBlockTableRecord");
        writer->writeString(2, "*Paper_Space");
        if (version >= DRW::AC1015
            && !writeSourceBlockRecordLayoutLink(
                DRW::DxfPaperSpaceBlockRecordHandle))
            return false;
        if (version > DRW::AC1018) {
            //    writer->writeInt16(340, 22);
            writer->writeInt16(70, 0);
            writer->writeInt16(280, 1);
            writer->writeInt16(281, 0);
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
        })) {
        m_writeError = true;
        return false;
    }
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
            || !m_pendingDxfInsertBodyTargets.empty())) {
        m_writeError = true;
        return false;
    }
    m_dxfBlockSectionActive = trackPictureBodies;
    m_dxfBlockSectionComplete = false;
    writer->writeString(0, "BLOCK");
    if (version > DRW::AC1009) {
        if (m_fixedModelSpaceBlockBegin != nullptr
            && !bindSourceBlockBeginHandle(
                m_fixedModelSpaceBlockBegin.get(),
                DRW::DxfModelSpaceBlockRecordHandle + 1u))
            return false;
        writer->writeString(5, "20");
        if (version > DRW::AC1014) {
            writer->writeString(330, "1F");
        }
        if (m_fixedModelSpaceBlockBegin != nullptr
            && (!writeEntityReferenceGroups(
                    m_fixedModelSpaceBlockBegin.get())
                || (version >= DRW::AC1014
                    && !writeAppData(
                        m_fixedModelSpaceBlockBegin->appData)))) {
            m_writeError = true;
            return false;
        }
        writer->writeString(100, "AcDbEntity");
    }
    writer->writeString(8, "0");
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbBlockBegin");
        writer->writeString(2, "*Model_Space");
    } else
        writer->writeString(2, "$MODEL_SPACE");
    writer->writeInt16(70, 0);
    writer->writeDouble(10, 0.0);
    writer->writeDouble(20, 0.0);
    writer->writeDouble(30, 0.0);
    if (version > DRW::AC1009)
        writer->writeString(3, "*Model_Space");
    else
        writer->writeString(3, "$MODEL_SPACE");
    writer->writeString(1, "");
    if (m_fixedModelSpaceBlockEnd != nullptr) {
        if (version > DRW::AC1009
            && !bindSourceBlockEndHandle(
                m_fixedModelSpaceBlockEnd.get(),
                DRW::DxfModelSpaceBlockRecordHandle + 2u))
            return false;
        if (!validateSourceBlockEndOwner(
                m_fixedModelSpaceBlockEnd.get(),
                DRW::DxfModelSpaceBlockRecordHandle))
            return false;
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "21");
            if (version > DRW::AC1014)
                writer->writeString(330, "1F");
        }
        if (!writeBlockEndCommonFields(*m_fixedModelSpaceBlockEnd)) {
            m_writeError = true;
            return false;
        }
    } else {
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "21");
            if (version > DRW::AC1014) {
                writer->writeString(330, "1F");
            }
            writer->writeString(100, "AcDbEntity");
        }
        writer->writeString(8, "0");
        if (version > DRW::AC1009)
            writer->writeString(100, "AcDbBlockEnd");
    }

    writer->writeString(0, "BLOCK");
    if (version > DRW::AC1009) {
        if (m_fixedPaperSpaceBlockBegin != nullptr
            && !bindSourceBlockBeginHandle(
                m_fixedPaperSpaceBlockBegin.get(),
                DRW::DxfPaperSpaceBlockRecordHandle - 2u))
            return false;
        writer->writeString(5, "1C");
        if (version > DRW::AC1014) {
            // Paper_Space BLOCK (handle 1C) is owned by the Paper_Space
            // BLOCK_RECORD (1E, reserved above), not the nonexistent handle 1B.
            writer->writeString(330, "1E");
        }
        if (m_fixedPaperSpaceBlockBegin != nullptr
            && (!writeEntityReferenceGroups(
                    m_fixedPaperSpaceBlockBegin.get())
                || (version >= DRW::AC1014
                    && !writeAppData(
                        m_fixedPaperSpaceBlockBegin->appData)))) {
            m_writeError = true;
            return false;
        }
        writer->writeString(100, "AcDbEntity");
    }
    writer->writeString(8, "0");
    if (version > DRW::AC1009) {
        writer->writeString(100, "AcDbBlockBegin");
        writer->writeString(2, "*Paper_Space");
    } else
        writer->writeString(2, "$PAPER_SPACE");
    writer->writeInt16(70, 0);
    writer->writeDouble(10, 0.0);
    writer->writeDouble(20, 0.0);
    writer->writeDouble(30, 0.0);
    if (version > DRW::AC1009)
        writer->writeString(3, "*Paper_Space");
    else
        writer->writeString(3, "$PAPER_SPACE");
    writer->writeString(1, "");
    if (auto* paperWriter = dynamic_cast<DRW_DxfFixedPaperSpaceWriter*>(iface)) {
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
        if (!paperWriter->writeDxfFixedPaperSpaceContents()
            || m_writeError || writer->hasWriteError()) return failDxfWrite();
    }
    if (m_fixedPaperSpaceBlockEnd != nullptr) {
        if (version > DRW::AC1009
            && !bindSourceBlockEndHandle(
                m_fixedPaperSpaceBlockEnd.get(),
                DRW::DxfPaperSpaceBlockRecordHandle - 1u))
            return false;
        if (!validateSourceBlockEndOwner(
                m_fixedPaperSpaceBlockEnd.get(),
                DRW::DxfPaperSpaceBlockRecordHandle))
            return false;
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "1D");
            if (version > DRW::AC1014) {
                // Paper_Space ENDBLK belongs to BLOCK_RECORD 1E.
                writer->writeString(330, "1E");
            }
        }
        if (!writeBlockEndCommonFields(*m_fixedPaperSpaceBlockEnd)) {
            m_writeError = true;
            return false;
        }
    } else {
        writer->writeString(0, "ENDBLK");
        if (version > DRW::AC1009) {
            writer->writeString(5, "1D");
            if (version > DRW::AC1014) {
                // Paper_Space ENDBLK (handle 1D) is owned by the Paper_Space
                // BLOCK_RECORD (1E), not the Model_Space BLOCK_RECORD (1F).
                writer->writeString(330, "1E");
            }
            writer->writeString(100, "AcDbEntity");
        }
        writer->writeString(8, "0");
        if (version > DRW::AC1009)
            writer->writeString(100, "AcDbBlockEnd");
    }

    if (m_writeError || writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    if (trackPictureBodies
        && (!recordEmittedDxfBlockBody("*Model_Space")
            || !recordEmittedDxfBlockBody("*Paper_Space"))) {
        m_writeError = true;
        return false;
    }
    writingBlock = false;
    {
        struct BlockRemapPhaseScope final {
            explicit BlockRemapPhaseScope(bool& phase) noexcept
                : active(phase), previous(phase) {
                active = true;
            }
            ~BlockRemapPhaseScope() noexcept { active = previous; }
            bool& active;
            bool previous;
        } remapPhase(m_dxfWriteBlockRemapPhase);
        iface->writeBlocks();
    }
    if (m_writeError || writer->hasWriteError())
        return false;
    if (writingBlock && !writeBlockEnd(nullptr))
        return false;
    if (trackPictureBodies) {
        for (const auto& pending : m_pendingDxfDimensionPictureBlocks) {
            if (m_emittedDxfBlockBodyNames.count(pending.first) != 0)
                continue;
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure,
                "incomplete-dimension-picture-block",
                "DIMENSION picture BLOCK_RECORD has no emitted BLOCK body",
                0, false, pending.second,
                pending.second != DRW::NoHandle);
            m_writeError = true;
            return false;
        }
        for (const auto& pending : m_pendingDxfInsertBodyTargets) {
            if (m_emittedDxfBlockBodyNames.count(pending.first) != 0)
                continue;
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure,
                "incomplete-insert-target-block",
                "nested INSERT BLOCK_RECORD has no emitted BLOCK body",
                0, false, pending.second,
                pending.second != DRW::NoHandle);
            m_writeError = true;
            return false;
        }
        for (const auto& pending : m_pendingDxfDimstyleBlockResources) {
            if (m_emittedDxfBlockBodyNames.count(pending.first) != 0)
                continue;
            recordOperationDiagnostic(DRW::OperationPhase::Blocks,
                DRW::OperationCause::ValidationFailure,
                "incomplete-dimstyle-arrow-block",
                "DIMSTYLE arrow BLOCK_RECORD has no emitted BLOCK body",
                0, false, pending.second,
                pending.second != DRW::NoHandle);
            m_writeError = true;
            return false;
        }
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
        || !commitDxfWriteSection(record, inspect)) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

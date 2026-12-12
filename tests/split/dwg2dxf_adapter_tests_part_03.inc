#include <cstdlib>
#include "dx_iface.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxflayout.h"
#include "intern/dwgbufferw.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "intern/dxfmaterial.h"
#include "dx_raster_output.h"
#include "dx_standard_output.h"
#include "dx_symbol_output.h"
#include "dx_ac1024_material_eed_wire.h"
#include "dx_ac1024_byblock_material_wire.h"
#include "dx_ac1024_aerial_tile_wire.h"
#include "dx_ac1024_aerial_fbxasset_wire.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "../independent_dxf_scalar_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
namespace {
bool readAsciiRecords(const std::string& path,
                      std::vector<ImageGraphRecord>& records) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    std::string codeLine;
    std::string value;
    std::string currentSection;
    ImageGraphRecord* current = nullptr;
    while (std::getline(input, codeLine) && std::getline(input, value)) {
        int code = 0;
        const std::size_t first = codeLine.find_first_not_of(" \t");
        const std::size_t last = codeLine.find_last_not_of(" \t");
        if (first == std::string::npos)
            return false;
        const auto parsed = std::from_chars(
            codeLine.data() + first, codeLine.data() + last + 1, code);
        if (parsed.ec != std::errc{}
            || parsed.ptr != codeLine.data() + last + 1)
            return false;
        if (code == 0) {
            records.push_back({value, currentSection, {}});
            current = &records.back();
            if (value == "ENDSEC")
                currentSection.clear();
        } else if (current != nullptr) {
            current->groups.emplace_back(code, value);
            if (current->kind == "SECTION" && code == 2)
                currentSection = value;
        }
    }
    return input.eof() && !input.bad();
}

bool rewriteAsciiObjectGroupValue(const std::filesystem::path& path,
                                  const std::string& objectName,
                                  int targetCode,
                                  std::size_t occurrence,
                                  const std::string& replacement) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    std::ostringstream rewritten;
    std::string codeLine;
    std::string valueLine;
    std::string currentObject;
    bool foundObject = false;
    bool rewrittenValue = false;
    std::size_t targetOccurrences = 0u;
    while (std::getline(input, codeLine) && std::getline(input, valueLine)) {
        std::size_t first = codeLine.find_first_not_of(" \t\r");
        std::size_t last = codeLine.find_last_not_of(" \t\r");
        if (first == std::string::npos)
            return false;
        int code = 0;
        const auto parsed = std::from_chars(
            codeLine.data() + first, codeLine.data() + last + 1u, code);
        if (parsed.ec != std::errc{}
            || parsed.ptr != codeLine.data() + last + 1u)
            return false;
        if (code != 0 && currentObject == objectName
            && code == targetCode) {
            if (targetOccurrences == occurrence) {
                valueLine = replacement;
                rewrittenValue = true;
            }
            ++targetOccurrences;
        }
        rewritten << codeLine << '\n' << valueLine << '\n';
        if (code == 0) {
            currentObject = valueLine;
            while (!currentObject.empty()
                   && (currentObject.back() == '\r'
                       || currentObject.back() == ' '
                       || currentObject.back() == '\t'))
                currentObject.pop_back();
            const std::size_t nameStart =
                currentObject.find_first_not_of(" \t");
            if (nameStart != std::string::npos
                && nameStart != 0u)
                currentObject.erase(0u, nameStart);
            if (currentObject == objectName)
                foundObject = true;
        }
    }
    if (!input.eof() || input.bad() || !foundObject || !rewrittenValue)
        return false;
    input.close();
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    output << rewritten.str();
    return static_cast<bool>(output);
}

std::string imageGroupValue(const ImageGraphRecord& record, int code) {
    const auto found = std::find_if(
        record.groups.begin(), record.groups.end(),
        [code](const auto& group) { return group.first == code; });
    return found == record.groups.end() ? std::string{} : found->second;
}

bool readDxfObjectsRecordOrder(
    const std::filesystem::path& path, bool binary,
    std::vector<std::pair<std::string, std::string>>& records);

bool namedObjectRootCardinalityAndRetry(
    const std::filesystem::path& directory,
    const std::filesystem::path& source, const std::string& rootName,
    const std::string& route, DRW::Version version, bool binary);
bool readDxfEvaluationGraphWireGroups(
    const std::filesystem::path& path, bool binary,
    std::vector<std::pair<int, std::string>>& groups);
bool readDxfDynamicBlockPurgeWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups);
bool readDxfDynamicBlockGripWireGroups(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& groups);
bool readDxfDynamicBlockOrientedGripWireGroups(
        const std::filesystem::path& path, bool binary,
        const std::string& recordName,
        std::vector<std::pair<int, std::string>>& groups);

bool fail(const std::string& message) {
    std::cerr << message << '\n';
    return false;
}

class LegacyDataStorageSink final : public dx_iface {
public:
    DRW_DataStorageSection received;
    bool called{false};

    void addDataStorage(const DRW_DataStorageSection& data) override {
        received = data;
        called = true;
    }
};

bool dataStorageMoveCallback() {
    DRW_DataStorageSection storage;
    storage.m_version = DRW::AC1027;
    storage.signature = 0xACD50101u;
    storage.structurallyValid = true;
    storage.payloadsRetained = true;
    storage.schemaPropertyNames = {"ACIS", "BinaryFile"};
    DRW_DataStorageRecord record;
    record.handle = 0x1234u;
    record.handleKey = "1234";
    record.payload = {0x41u, 0x43u, 0x49u, 0x53u};
    storage.records.push_back(record);
    storage.recordIndexByHandle.emplace(record.handle, 0u);
    storage.recordIndexByHandleKey.emplace(record.handleKey, 0u);

    dx_data document;
    dx_iface iface;
    iface.cData = &document;
    DRW_Interface* callbacks = &iface;
    callbacks->addDataStorage(std::move(storage));

    if (document.dataStorageSections.size() != 1u)
        return fail("DataStorage move callback did not retain one section");
    if (document.dataStorageCaptureFailed
        || document.dataStorageRetainedSections != 1u
        || document.dataStorageRetainedBytes < sizeof(DRW_DataStorageSection))
        return fail("DataStorage move callback accounting was not updated");
    const DRW_DataStorageSection& retained =
        document.dataStorageSections.front();
    if (retained.m_version != DRW::AC1027
        || retained.signature != 0xACD50101u
        || !retained.structurallyValid || !retained.payloadsRetained
        || retained.schemaPropertyNames
            != std::vector<UTF8STRING>{"ACIS", "BinaryFile"}
        || retained.records.size() != 1u
        || retained.records.front().handle != 0x1234u
        || retained.records.front().payload
            != std::vector<std::uint8_t>{0x41u, 0x43u, 0x49u, 0x53u}
        || retained.recordIndexByHandle.at(0x1234u) != 0u
        || retained.recordIndexByHandleKey.at("1234") != 0u)
        return fail("DataStorage move callback changed section contents");

    DRW_DataStorageSection copied;
    copied.m_version = DRW::AC1024;
    copied.m_name = "COPY_CONTROL";
    copied.records.emplace_back();
    copied.records.front().handleKey = "ABC";
    iface.addDataStorage(copied);
    copied.m_name = "MUTATED";
    copied.records.front().handleKey = "CHANGED";
    if (document.dataStorageSections.size() != 2u
        || document.dataStorageCaptureFailed
        || document.dataStorageRetainedSections != 2u
        || document.dataStorageRetainedBytes <= sizeof(DRW_DataStorageSection)
        || document.dataStorageSections.back().m_name != "COPY_CONTROL"
        || document.dataStorageSections.back().records.front().handleKey != "ABC")
        return fail("DataStorage const callback did not retain a bounded deep copy");

    LegacyDataStorageSink legacy;
    DRW_DataStorageSection fallback;
    fallback.m_version = DRW::AC1024;
    fallback.records.emplace_back();
    fallback.records.front().handle = 0x5678u;
    fallback.records.front().payload = {0x53u, 0x41u, 0x54u};
    legacy.DRW_Interface::addDataStorage(std::move(fallback));
    if (!legacy.called || legacy.received.m_version != DRW::AC1024
        || legacy.received.records.size() != 1u
        || legacy.received.records.front().handle != 0x5678u
        || legacy.received.records.front().payload
            != std::vector<std::uint8_t>{0x53u, 0x41u, 0x54u})
        return fail("legacy const-reference DataStorage callback did not receive the moved dispatch");
    return true;
}

bool dataStorageCallbackCaptureLimitsFailClosed() {
    const auto verifyRejected = [](dx_data& rejectedData,
                                   const std::string& label,
                                   bool verifyExport) {
        dx_iface iface;
        iface.cData = &rejectedData;
        DRW_DataStorageSection section;
        section.m_version = DRW::AC1027;
        section.m_name = "GENERATED_LIMIT_CONTROL";
        iface.addDataStorage(section);
        if (!rejectedData.dataStorageCaptureFailed
            || !rejectedData.dataStorageSections.empty())
            return fail("DataStorage " + label + " limit did not refuse retention");
        if (!verifyExport)
            return true;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-datastorage-capture-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("DataStorage guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false,
                             &rejectedData, true))
            return fail("export passed after DataStorage capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected DataStorage capture published a DXF");
    };

    dx_data byteLimited;
    byteLimited.dataStorageRetainedBytes =
        dx_iface::DataStorageCaptureMaxRetainedBytes;
    if (!verifyRejected(byteLimited, "bytes", true))
        return false;

    dx_data sectionLimited;
    sectionLimited.dataStorageRetainedSections =
        dx_iface::DataStorageCaptureMaxSections;
    return verifyRejected(sectionLimited, "sections", false);
}

class LegacyModelerGeometrySink final : public dx_iface {
public:
    bool called{false};
    std::uint32_t handle{DRW::NoHandle};
    std::vector<std::uint8_t> payload;

    void addModelerGeometry(const DRW_ModelerGeometry& data) override {
        called = true;
        handle = data.handle;
        payload = data.dataStorageData;
    }
};

bool modelerGeometryMoveCallbackFallback() {
    dx_data document;
    dx_iface adapter;
    adapter.cData = &document;
    adapter.currentBlock = document.mBlock;
    DRW_ModelerGeometry transferred(DRW::E3DSOLID);
    transferred.handle = 0xA10u;
    transferred.dataStorageData = {0x53u, 0x41u, 0x42u};
    transferred.m_rawBytes = {0x01u, 0x02u, 0x03u};
    DRW_Interface* callbacks = &adapter;
    callbacks->addModelerGeometry(std::move(transferred));
    if (!transferred.dataStorageData.empty() || !transferred.m_rawBytes.empty()
        || document.mBlock->ent.size() != 1u)
        return fail("in-tree modeler move callback retained a duplicate payload/frame");
    const DRW_ModelerGeometry* retained =
        dynamic_cast<const DRW_ModelerGeometry*>(document.mBlock->ent.front());
    if (retained == nullptr || retained->handle != 0xA10u
        || retained->eType != DRW::E3DSOLID
        || retained->dataStorageData != std::vector<std::uint8_t>{0x53u, 0x41u, 0x42u}
        || retained->m_rawBytes != std::vector<std::uint8_t>{0x01u, 0x02u, 0x03u})
        return fail("in-tree modeler move callback changed the retained entity");

    LegacyModelerGeometrySink legacy;
    DRW_ModelerGeometry value(DRW::E3DSOLID);
    value.handle = 0xA20u;
    value.dataStorageData = {0x41u, 0x43u, 0x49u, 0x53u};
    legacy.DRW_Interface::addModelerGeometry(std::move(value));
    if (!legacy.called || legacy.handle != 0xA20u
        || legacy.payload != std::vector<std::uint8_t>{0x41u, 0x43u, 0x49u, 0x53u})
        return fail("legacy const-reference modeler callback did not receive the moved dispatch");
    return true;
}

class ModelerDxfMoveDispatchProbe final : public dx_iface {
public:
    bool sawConstReference{false};
    bool sawRvalue{false};

    void addModelerGeometry(const DRW_ModelerGeometry& data) override {
        sawConstReference = true;
        dx_iface::addModelerGeometry(data);
    }

    void addModelerGeometry(DRW_ModelerGeometry&& data) override {
        sawRvalue = true;
        dx_iface::addModelerGeometry(std::move(data));
    }
};

bool dxfModelerGeometryMoveDispatch() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path inputPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-modeler-move-dispatch-" + std::to_string(nonce)
           + ".dxf");
    if (std::filesystem::exists(inputPath))
        return fail("generated modeler DXF path unexpectedly exists");

    const std::string source =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
        "0\n3DSOLID\n5\n20\n160\n4\n310\n11223344\n"
        "100\nAcDbEntity\n8\n0\n100\nAcDbModelerGeometry\n"
        "70\n1\n1\nM\n3\nN\n100\nAcDb3dSolid\n350\n2A\n"
        "0\nLINE\n5\n21\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbLine\n10\n1\n20\n2\n30\n3\n"
        "11\n4\n21\n5\n31\n6\n"
        "0\nENDSEC\n0\nEOF\n";
    {
        std::ofstream output(inputPath, std::ios::binary);
        output.write(source.data(),
                     static_cast<std::streamsize>(source.size()));
        if (!output.good()) {
            std::error_code ignored;
            std::filesystem::remove(inputPath, ignored);
            return fail("failed to write generated modeler DXF");
        }
    }

    dx_data data;
    ModelerDxfMoveDispatchProbe probe;
    probe.cData = &data;
    probe.currentBlock = data.mBlock;
    const std::string inputName = inputPath.string();
    dxfRW reader(inputName.c_str());
    const bool readSucceeded = reader.read(&probe, false);
    std::error_code ignored;
    std::filesystem::remove(inputPath, ignored);
    if (!readSucceeded)
        return fail("generated modeler DXF did not parse");
    if (!probe.sawRvalue || probe.sawConstReference
        || data.mBlock->ent.size() != 2u) {
        return fail("DXF modeler parser did not dispatch its completed object by move");
    }
    const auto* retained = dynamic_cast<const DRW_ModelerGeometry*>(
        data.mBlock->ent.front());
    if (retained == nullptr || retained->eType != DRW::E3DSOLID
        || retained->handle != 0x20u || retained->m_modelerVersion != 1u
        || retained->m_rawBytes.empty()
        || retained->numProxyGraph != 4
        || retained->proxyGraphics
            != std::string("\x11\x22\x33\x44", 4u)
        || retained->m_dxfPayloadChunks.size() != 2u
        || retained->m_dxfPayloadChunks[0].m_groupCode != 1
        || retained->m_dxfPayloadChunks[0].m_length != 1u
        || retained->m_dxfPayloadChunks[1].m_groupCode != 3
        || retained->m_dxfPayloadChunks[1].m_length != 1u
        || retained->m_historyHandle != 0x2Au) {
        return fail("3DSOLID carrier fields or separated proxy/modeler bytes changed");
    }
    std::vector<std::uint8_t> modelerBody;
    for (const DRW_ModelerPayloadChunk& chunk : retained->m_dxfPayloadChunks) {
        if (chunk.m_offset > retained->m_rawBytes.size()
            || chunk.m_length > retained->m_rawBytes.size() - chunk.m_offset)
            return fail("3DSOLID modeler chunk escaped its retained body");
        modelerBody.insert(
            modelerBody.end(),
            retained->m_rawBytes.begin()
                + static_cast<std::ptrdiff_t>(chunk.m_offset),
            retained->m_rawBytes.begin()
                + static_cast<std::ptrdiff_t>(chunk.m_offset + chunk.m_length));
    }
    if (modelerBody != std::vector<std::uint8_t>{'M', 'N'})
        return fail("3DSOLID proxy bytes were conflated with ordered group-1/3 body text");
    const auto* following = dynamic_cast<const DRW_Line*>(
        data.mBlock->ent.back());
    if (following == nullptr || following->handle != 0x21u
        || following->basePoint.x != 1.0 || following->secPoint.z != 6.0)
        return fail("3DSOLID proxy/body carrier consumed the following entity");
    return true;
}

bool imageDefinitionCaptureControl() {
    dx_data data;
    data.importGeneration = 7;
    dx_iface iface;
    iface.cData = &data;
    iface.currentBlock = data.mBlock;

    DRW_Image sharedA;
    sharedA.ref = 0xD700u;
    DRW_Image sharedB;
    sharedB.ref = 0xD700u;
    DRW_Image samePathDistinctDefinition;
    samePathDistinctDefinition.ref = 0xD701u;
    iface.addImage(&sharedA);
    iface.addImage(&sharedB);
    iface.addImage(&samePathDistinctDefinition);
    const std::size_t imageBytesBeforeDefinitionPaths =
        data.typedEntityRetainedBytes;

    DRW_ImageDef first;
    first.handle = 0xD700u;
    first.parentHandle = 0xC100u;
    first.xDictHandle = 0xC200u;
    first.name = kImagePath;
    first.imgVersion = 7;
    first.u = 2048.0;
    first.v = 1024.0;
    first.up = 0.5;
    first.vp = 1.5;
    first.loaded = 1;
    first.resolution = 5;
    first.reactors.emplace("D702", "D700");
    first.appData.push_back({DRW_Variant(102, std::string("{IMAGE_CONTROL")),
                             DRW_Variant(1, std::string("first")),
                             DRW_Variant(102, std::string("}"))});
    if (!first.addExtData(std::make_unique<DRW_Variant>(
            1000, std::string("first-xdata"))))
        return fail("could not prepare IMAGEDEF XDATA control");
    iface.linkImage(&first);

    DRW_ImageDef second;
    second.handle = 0xD701u;
    second.parentHandle = 0xC100u;
    second.name = kImagePath; // Same filename, distinct source identity.
    second.imgVersion = 9;
    second.u = 4096.0;
    second.v = 512.0;
    second.up = 2.5;
    second.vp = 3.5;
    second.loaded = 0;
    second.resolution = 2;
    second.reactors.emplace("D703", "D701");
    iface.linkImage(&second);
    if (data.typedEntityCaptureFailed
        || data.typedEntityRetainedBytes
            != imageBytesBeforeDefinitionPaths
                + 3u * (std::char_traits<char>::length(kImagePath) + 1u))
        return fail("delayed IMAGEDEF path copies were not charged per IMAGE");
    if (data.imageDefinitionCaptureFailed
        || data.imageDefinitionRetainedRecords != 2u
        || data.imageDefinitionRetainedBytes
            < 2u * sizeof(DRW_ImageDef)
                + 2u * (std::char_traits<char>::length(kImagePath) + 1u))
        return fail("IMAGEDEF map copies and filenames were not byte-accounted");

    const DRW_ImageDef* retainedFirst = data.findImageDefinition(7, 0xD700u);
    const DRW_ImageDef* retainedSecond = data.findImageDefinition(7, 0xD701u);
    if (retainedFirst == nullptr || retainedSecond == nullptr
        || data.imageDefinitions.size() != 2u
        || retainedFirst->name != retainedSecond->name
        || retainedFirst->imgVersion != 7 || retainedFirst->u != 2048.0
        || retainedFirst->v != 1024.0 || retainedFirst->up != 0.5
        || retainedFirst->vp != 1.5 || retainedFirst->loaded != 1
        || retainedFirst->resolution != 5
        || retainedFirst->parentHandle != 0xC100u
        || retainedFirst->xDictHandle != 0xC200u
        || retainedFirst->reactors.size() != 1u
        || retainedFirst->appData.size() != 1u
        || retainedFirst->appData.front().size() != 3u
        || retainedFirst->appData.front().front().content.s == nullptr
        || *retainedFirst->appData.front().front().content.s != "{IMAGE_CONTROL"
        || retainedFirst->extData.size() != 1u
        || retainedFirst->extData.front()->content.s == nullptr
        || *retainedFirst->extData.front()->content.s != "first-xdata"
        || retainedSecond->imgVersion != 9 || retainedSecond->u != 4096.0
        || retainedSecond->v != 512.0 || retainedSecond->loaded != 0
        || retainedSecond->resolution != 2
        || retainedSecond->reactors.size() != 1u)
        return fail("IMAGEDEF callbacks did not retain distinct full source definitions");

    auto image = data.mBlock->ent.begin();
    const auto* firstImageA = dynamic_cast<const dx_ifaceImg*>(*image++);
    const auto* firstImageB = dynamic_cast<const dx_ifaceImg*>(*image++);
    const auto* secondImage = dynamic_cast<const dx_ifaceImg*>(*image);
    if (firstImageA == nullptr || firstImageB == nullptr
        || secondImage == nullptr
        || firstImageA->path != kImagePath || firstImageB->path != kImagePath
        || secondImage->path != kImagePath
        || firstImageA->sourceImportGeneration != 7
        || firstImageB->sourceImportGeneration != 7
        || secondImage->sourceImportGeneration != 7)
        return fail("IMAGEDEF source identity did not bind shared and same-path images");

    // A callback source may be reused or mutated after delivery; the retained
    // typed definition must own its values independently.
    first.u = 1.0;
    if (retainedFirst->u != 2048.0)
        return fail("retained IMAGEDEF aliases its callback source object");

    dx_data reused;
    reused.importGeneration = 8;
    dx_iface reusedIface;
    reusedIface.cData = &reused;
    reusedIface.currentBlock = reused.mBlock;
    DRW_Image stale;
    stale.ref = 0xD700u;
    reusedIface.addImage(&stale);
    DRW_ImageDef invalid;
    invalid.handle = DRW::NoHandle;
    invalid.name = kImagePath;
    reusedIface.linkImage(&invalid);
    reusedIface.linkImage(&invalid);
    const auto* staleImage = dynamic_cast<const dx_ifaceImg*>(
        reused.mBlock->ent.front());
    if (reused.invalidImageDefinitionGenerations.count(8u) != 1u
        || reused.imageDefinitionAuxiliaryStatusKeysRetained != 1u
        || reused.findImageDefinition(8, 0xD700u) != nullptr
        || staleImage == nullptr || staleImage->path == kImagePath)
        return fail("invalid IMAGEDEF identity was not retained as an explicit failure");

    DRW_ImageDef duplicate;
    duplicate.handle = 0xD700u;
    duplicate.name = "different-path.png";
    duplicate.u = 999.0;
    iface.linkImage(&duplicate);
    if (data.findImageDefinition(7, 0xD700u) != nullptr
        || data.imageDefinitions.at({7u, 0xD700u}).u != 2048.0
        || data.conflictingImageDefinitions.count({7u, 0xD700u}) != 1u
        || data.imageDefinitionRetainedRecords != 2u
        || firstImageA->path != kImagePath || firstImageB->path != kImagePath)
        return fail("conflicting duplicate IMAGEDEF overwrote identity or path binding");

    dx_data pathLimited;
    pathLimited.importGeneration = 9;
    dx_iface pathLimitedIface;
    pathLimitedIface.cData = &pathLimited;
    pathLimitedIface.currentBlock = pathLimited.mBlock;
    DRW_Image limitedImage;
    limitedImage.ref = 0xD710u;
    pathLimitedIface.addImage(&limitedImage);
    const std::size_t imagePathBytes =
        std::char_traits<char>::length(kImagePath) + 1u;
    pathLimited.typedEntityRetainedBytes =
        dx_iface::TypedEntityCaptureMaxRetainedBytes
        - imagePathBytes + 1u;
    DRW_ImageDef limitedDefinition;
    limitedDefinition.handle = limitedImage.ref;
    limitedDefinition.name = kImagePath;
    pathLimitedIface.linkImage(&limitedDefinition);
    const auto* retainedLimitedImage = dynamic_cast<const dx_ifaceImg*>(
        pathLimited.mBlock->ent.front());
    if (!pathLimited.typedEntityCaptureFailed
        || retainedLimitedImage == nullptr
        || !retainedLimitedImage->path.empty()
        || pathLimited.typedEntityRetainedBytes
            != dx_iface::TypedEntityCaptureMaxRetainedBytes
                - imagePathBytes + 1u)
        return fail("delayed IMAGEDEF path exceeded the aggregate byte limit");

    dx_data emptyImageDefinition;
    dx_iface emptyImageDefinitionIface;
    emptyImageDefinitionIface.cData = &emptyImageDefinition;
    DRW_ImageDef emptyDefinition;
    emptyDefinition.handle = 0xD711u;
    emptyImageDefinitionIface.linkImage(&emptyDefinition);
    if (emptyImageDefinition.imageDefinitionCaptureFailed
        || emptyImageDefinition.imageDefinitionRetainedRecords != 1u
        || emptyImageDefinition.imageDefinitionRetainedBytes == 0u)
        return fail("empty IMAGEDEF byte baseline was not retained");

    dx_data definitionByteLimited;
    const std::size_t emptyDefinitionBytes =
        emptyImageDefinition.imageDefinitionRetainedBytes;
    definitionByteLimited.imageDefinitionRetainedBytes =
        dx_iface::ImageDefinitionCaptureMaxRetainedBytes
        - emptyDefinitionBytes - 1u;
    dx_iface definitionByteLimitedIface;
    definitionByteLimitedIface.cData = &definitionByteLimited;
    DRW_ImageDef largeDefinition;
    largeDefinition.handle = 0xD712u;
    largeDefinition.name.assign(128u, 'p');
    largeDefinition.reactors.emplace("reactor-handle", "owner-handle");
    definitionByteLimitedIface.linkImage(&largeDefinition);
    if (!definitionByteLimited.imageDefinitionCaptureFailed
        || !definitionByteLimited.typedEntityCaptureFailed
        || !definitionByteLimited.imageDefinitions.empty()
        || definitionByteLimited.imageDefinitionRetainedRecords != 0u
        || definitionByteLimited.imageDefinitionRetainedBytes
            != dx_iface::ImageDefinitionCaptureMaxRetainedBytes
                - emptyDefinitionBytes - 1u)
        return fail("IMAGEDEF dynamic fields bypassed the aggregate byte limit");

    dx_data definitionCountLimited;
    definitionCountLimited.imageDefinitionRetainedRecords =
        dx_iface::ImageDefinitionCaptureMaxRecords;
    dx_iface definitionCountLimitedIface;
    definitionCountLimitedIface.cData = &definitionCountLimited;
    DRW_ImageDef countLimitedDefinition;
    countLimitedDefinition.handle = 0xD713u;
    definitionCountLimitedIface.linkImage(&countLimitedDefinition);
    if (!definitionCountLimited.imageDefinitionCaptureFailed
        || !definitionCountLimited.typedEntityCaptureFailed
        || !definitionCountLimited.imageDefinitions.empty())
        return fail("IMAGEDEF callback exceeded its record limit");

    dx_data statusKeyLimited;
    statusKeyLimited.importGeneration = 10u;
    statusKeyLimited.imageDefinitionAuxiliaryStatusKeysRetained =
        dx_data::ImageDefinitionAuxiliaryStatusKeyMax;
    dx_iface statusKeyLimitedIface;
    statusKeyLimitedIface.cData = &statusKeyLimited;
    DRW_ImageDef invalidStatusKey;
    invalidStatusKey.handle = DRW::NoHandle;
    statusKeyLimitedIface.linkImage(&invalidStatusKey);
    if (!statusKeyLimited.imageDefinitionCaptureFailed
        || !statusKeyLimited.typedEntityCaptureFailed
        || statusKeyLimited.imageDefinitionAuxiliaryStatusKeysRetained
            != dx_data::ImageDefinitionAuxiliaryStatusKeyMax
        || !statusKeyLimited.invalidImageDefinitionGenerations.empty())
        return fail("IMAGEDEF auxiliary status-key budget did not fail closed");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path rejectedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-image-status-key-limit-"
           + std::to_string(nonce) + ".dxf");
    if (std::filesystem::exists(rejectedOutput))
        return fail("IMAGEDEF status-key guard output path unexpectedly exists");
    if (statusKeyLimitedIface.fileExport(
            rejectedOutput.string(), DRW::AC1027, false,
            &statusKeyLimited, true))
        return fail("export passed after IMAGEDEF status-key capture refusal");
    if (std::filesystem::exists(rejectedOutput)) {
        std::error_code ignored;
        std::filesystem::remove(rejectedOutput, ignored);
        return fail("IMAGEDEF status-key capture refusal published a DXF");
    }
    return true;
}

bool imageDefinitionOutputIdentityControl(const std::string& path) {
    const auto expectRefusal = [&path](const std::string& suffix,
                                       bool conflictingDefinition) {
        dx_data data;
        data.importGeneration = conflictingDefinition ? 42u : 41u;
        dx_iface iface;
        iface.cData = &data;
        iface.currentBlock = data.mBlock;

        DRW_Image image;
        image.ref = 0xD720u;
        image.sizeu = 320.0;
        image.sizev = 240.0;
        iface.addImage(&image);
        if (conflictingDefinition) {
            DRW_ImageDef first;
            first.handle = image.ref;
            first.name = "identity-control.png";
            first.imgVersion = 2;
            first.u = 320.0;
            first.v = 240.0;
            first.loaded = 1;
            first.resolution = 2;
            iface.linkImage(&first);
            DRW_ImageDef duplicate(first);
            duplicate.name = "conflicting-identity.png";
            duplicate.u = 640.0;
            iface.linkImage(&duplicate);
        }

        const std::string destination = path + suffix;
        const std::string sentinel = "image identity refusal sentinel\n";
        {
            std::ofstream output(destination, std::ios::binary);
            if (!output)
                return fail("could not create IMAGE identity refusal sentinel");
            output << sentinel;
        }
        const bool exported = iface.fileExport(
            destination, DRW::AC1027, false, &data, false);
        std::ifstream input(destination, std::ios::binary);
        const std::string contents{
            std::istreambuf_iterator<char>{input},
            std::istreambuf_iterator<char>{}};
        std::error_code ignored;
        std::filesystem::remove(destination, ignored);
        if (exported || contents != sentinel)
            return fail(conflictingDefinition
                ? "conflicting IMAGEDEF identity did not refuse export atomically"
                : "missing imported IMAGEDEF did not refuse export atomically");
        return true;
    };

    return expectRefusal(".missing-image-definition.dxf", false)
        && expectRefusal(".duplicate-image-definition.dxf", true);
}

template<class StyleIterator, class ArrowNames, class HandleEquals, class ArrowRecord>
bool verifyDimensionPictureHandleReexport(std::uint64_t nonce, bool binary,
        dx_data& readback, const StyleIterator& readResourceStyle,
        const ArrowNames& arrowNames, const HandleEquals& handleEquals,
        const ArrowRecord& arrowRecord) {
    const std::string* arrowHandleFields[] = {
        &readResourceStyle->dimldrblk,
        &readResourceStyle->dimblk,
        &readResourceStyle->dimblk1,
        &readResourceStyle->dimblk2};
    for (std::size_t index = 0; index < 4; ++index) {
        const auto targetRecord = arrowRecord(arrowNames[index]);
        const auto targetBlock = std::find_if(
            readback.blocks.begin(), readback.blocks.end(),
            [name = arrowNames[index]](const dx_ifaceBlock* item) {
                return item != nullptr && item->name == name;
            });
        if (targetRecord == readback.blockRecords.end()
            || targetBlock == readback.blocks.end()
            || !handleEquals(*arrowHandleFields[index],
                             targetRecord->handle)
            || (*targetBlock)->parentHandle != targetRecord->handle
            || (*targetBlock)->ent.size() != 1u) {
            return fail("DIMSTYLE arrow resource handle/body did not resolve on readback");
        }
        const auto* targetLine = dynamic_cast<const DRW_Line*>(
            (*targetBlock)->ent.front());
        if (targetLine == nullptr
            || targetLine->parentHandle != targetRecord->handle)
            return fail("DIMSTYLE arrow resource child lost its BLOCK_RECORD owner");
    }

    const std::filesystem::path handleRoundtripPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dimension-picture-" + std::to_string(nonce)
           + (binary ? "-handle-reexport-binary.dxf"
                     : "-handle-reexport-ascii.dxf"));
    dx_iface handleRoundtripWriter;
    handleRoundtripWriter.cData = &readback;
    handleRoundtripWriter.currentBlock = readback.mBlock;
    const bool handleRoundtripExported =
        !std::filesystem::exists(handleRoundtripPath)
        && handleRoundtripWriter.fileExport(
            handleRoundtripPath.string(), DRW::AC1032, binary,
            &readback, false, true);
    std::error_code handleRoundtripIgnored;
    std::filesystem::remove(handleRoundtripPath,
                            handleRoundtripIgnored);
    if (!handleRoundtripExported)
        return fail("strict DXF re-export did not remap DIMSTYLE handle references");
    return true;
}

template<class LinetypeHandles, class LinetypeNames, class ArrowNames>
bool verifyDimensionPictureGraphProfiles(std::uint64_t nonce,
        const char* pictureName, const char* nestedName,
        const char* resourceStyleName, const char* resourceTextStyleName,
        const LinetypeHandles& linetypeSourceHandles,
        const LinetypeNames& linetypeNames, const ArrowNames& arrowNames) {
    for (const bool binary : {false, true}) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dimension-picture-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        dx_data source;
        DRW_Block_Record record;
        record.handle = 0xD800u;
        record.name = pictureName;
        source.blockRecords.push_back(record);
        DRW_Block_Record nestedRecord;
        nestedRecord.handle = 0xD810u;
        nestedRecord.name = nestedName;
        source.blockRecords.push_back(nestedRecord);
        for (std::size_t index = 0; index < 4; ++index) {
            DRW_Block_Record arrowRecord;
            arrowRecord.handle = static_cast<std::uint32_t>(
                0xD820u + index * 0x10u);
            arrowRecord.name = arrowNames[index];
            source.blockRecords.push_back(arrowRecord);

            auto* arrowBlock = new dx_ifaceBlock();
            arrowBlock->name = arrowNames[index];
            arrowBlock->handle = arrowRecord.handle + 1u;
            arrowBlock->parentHandle = arrowRecord.handle;
            DRW_Line arrowLine;
            arrowLine.handle = arrowRecord.handle + 2u;
            arrowLine.parentHandle = arrowRecord.handle;
            arrowLine.basePoint = DRW_Coord(0.0, 0.0, 0.0);
            arrowLine.secPoint = DRW_Coord(1.0, 1.0, 0.0);
            arrowBlock->ent.push_back(new DRW_Line(arrowLine));
            source.blocks.push_back(arrowBlock);
        }

        auto* pictureBlock = new dx_ifaceBlock();
        pictureBlock->name = pictureName;
        pictureBlock->handle = 0xD801u;
        pictureBlock->parentHandle = record.handle;
        DRW_Line line;
        line.handle = 0xD802u;
        line.parentHandle = record.handle;
        line.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        line.secPoint = DRW_Coord(5.0, 2.0, 0.0);
        pictureBlock->ent.push_back(new DRW_Line(line));
        auto* nestedInsert = new DRW_Insert;
        nestedInsert->handle = 0xD804u;
        nestedInsert->parentHandle = record.handle;
        nestedInsert->name = nestedName;
        nestedInsert->basePoint = DRW_Coord(7.0, 8.0, 0.0);
        pictureBlock->ent.push_back(nestedInsert);
        source.blocks.push_back(pictureBlock);

        auto* nestedBlock = new dx_ifaceBlock();
        nestedBlock->name = nestedName;
        nestedBlock->handle = 0xD811u;
        nestedBlock->parentHandle = nestedRecord.handle;
        DRW_Line nestedLine;
        nestedLine.handle = 0xD812u;
        nestedLine.parentHandle = nestedRecord.handle;
        nestedLine.basePoint = DRW_Coord(0.0, 0.0, 0.0);
        nestedLine.secPoint = DRW_Coord(0.0, 3.0, 0.0);
        nestedBlock->ent.push_back(new DRW_Line(nestedLine));
        source.blocks.push_back(nestedBlock);

        for (std::size_t index = 0; index < 3; ++index) {
            DRW_LType linetype;
            linetype.handle = linetypeSourceHandles[index];
            linetype.name = linetypeNames[index];
            linetype.path = {1.0, -1.0};
            linetype.desc = "generated DIMSTYLE linetype control";
            source.lineTypes.push_back(linetype);
        }
        DRW_LType builtinLinetype;
        builtinLinetype.handle = 0xD8A0u;
        builtinLinetype.name = "BYLAYER";
        source.lineTypes.push_back(builtinLinetype);

        DRW_Textstyle resourceTextStyle;
        resourceTextStyle.handle = 0xD860u;
        resourceTextStyle.name = resourceTextStyleName;
        source.textStyles.push_back(resourceTextStyle);
        DRW_Dimstyle resourceStyle;
        resourceStyle.handle = 0xD861u;
        resourceStyle.name = resourceStyleName;
        resourceStyle.dimtxsty = resourceTextStyleName;
        resourceStyle.dimldrblk = arrowNames[0];
        resourceStyle.dimblk = arrowNames[1];
        resourceStyle.dimblk1 = arrowNames[2];
        resourceStyle.dimblk2 = arrowNames[3];
        resourceStyle.dimltypeH.code = 5;
        resourceStyle.dimltypeH.ref = linetypeSourceHandles[0];
        resourceStyle.dimltypeH.ref64 = linetypeSourceHandles[0];
        resourceStyle.dimltex1H.code = 5;
        resourceStyle.dimltex1H.ref = linetypeSourceHandles[1];
        resourceStyle.dimltex1H.ref64 = linetypeSourceHandles[1];
        resourceStyle.dimltex2H.code = 5;
        resourceStyle.dimltex2H.ref = linetypeSourceHandles[2];
        resourceStyle.dimltex2H.ref64 = linetypeSourceHandles[2];
        source.dimStyles.push_back(resourceStyle);
        DRW_Dimstyle dynamicResourceStyle;
        dynamicResourceStyle.handle = 0xD862u;
        dynamicResourceStyle.name = "D_PICTURE_DYNAMIC_RESOURCE_STYLE";
        dynamicResourceStyle.add("$DIMTXSTY", 340,
                                 std::string(resourceTextStyleName));
        dynamicResourceStyle.add("$DIMLDRBLK", 341,
                                 std::string(arrowNames[0]));
        dynamicResourceStyle.add("$DIMBLK", 342,
                                 std::string(arrowNames[1]));
        dynamicResourceStyle.add("$DIMBLK1", 343,
                                 std::string(arrowNames[2]));
        dynamicResourceStyle.add("$DIMBLK2", 344,
                                 std::string(arrowNames[3]));
        dynamicResourceStyle.add("$DIMLTYPE", 345,
                                 std::string(linetypeNames[0]));
        dynamicResourceStyle.add("$DIMLTEX1", 346,
                                 std::string(linetypeNames[1]));
        dynamicResourceStyle.add("$DIMLTEX2", 347,
                                 std::string(linetypeNames[2]));
        source.dimStyles.push_back(dynamicResourceStyle);
        DRW_Dimstyle builtinLinetypeStyle;
        builtinLinetypeStyle.handle = 0xD864u;
        builtinLinetypeStyle.name = "D_PICTURE_BUILTIN_LINETYPE_STYLE";
        builtinLinetypeStyle.dimltypeH.code = 5;
        builtinLinetypeStyle.dimltypeH.ref = builtinLinetype.handle;
        builtinLinetypeStyle.dimltypeH.ref64 = builtinLinetype.handle;
        source.dimStyles.push_back(builtinLinetypeStyle);
        DRW_Dimstyle explicitNullLinetypeStyle;
        explicitNullLinetypeStyle.handle = 0xD865u;
        explicitNullLinetypeStyle.name = "D_PICTURE_NULL_LINETYPE_STYLE";
        explicitNullLinetypeStyle.add("$DIMLTYPE", 345, std::string("0"));
        source.dimStyles.push_back(explicitNullLinetypeStyle);
        DRW_Dimstyle closedFilledStyle;
        closedFilledStyle.handle = 0xD863u;
        closedFilledStyle.name = "D_PICTURE_CLOSED_FILLED_STYLE";
        closedFilledStyle.dimblk = "_CLOSEDFILLED";
        source.dimStyles.push_back(closedFilledStyle);

        DRW_DimAligned dimension;
        dimension.handle = 0xD803u;
        dimension.setName(pictureName);
        dimension.setStyle(resourceStyleName);
        dimension.setDimPoint(DRW_Coord(3.0, 4.0, 0.0));
        dimension.setTextPoint(DRW_Coord(3.0, 5.0, 0.0));
        dimension.setDef1Point(DRW_Coord(1.0, 2.0, 0.0));
        dimension.setDef2Point(DRW_Coord(5.0, 2.0, 0.0));
        source.mBlock->ent.push_back(new DRW_DimAligned(
            static_cast<const DRW_Dimension&>(dimension)));

        DRW_RawDxfSection opaqueSection;
        opaqueSection.m_name = "CUSTOM_SECTION";
        opaqueSection.m_version = DRW::AC1032;
        opaqueSection.m_hasRawValues = true;
        opaqueSection.m_groups.emplace_back(0, "OPAQUE_RECORD");
        opaqueSection.m_groups.emplace_back(1, "opaque-section-payload");
        opaqueSection.m_rawValues = {
            "OPAQUE_RECORD", "opaque-section-payload"};
        source.rawDxfSections.push_back(std::move(opaqueSection));
        const DRW_Variant* opaqueGroupStorage =
            source.rawDxfSections.front().m_groups.data();

        dx_iface writer;
        writer.cData = &source;
        writer.currentBlock = source.mBlock;
        if (std::filesystem::exists(output)
            || !writer.fileExport(output.string(), DRW::AC1032, binary,
                                  &source, false, true)) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("strict full conversion rejected a complete DIMENSION picture body");
        }

        std::ifstream writtenFile(output, std::ios::binary);
        const std::string writtenBytes{
            std::istreambuf_iterator<char>(writtenFile),
            std::istreambuf_iterator<char>()};
        if (writtenBytes.find("CUSTOM_SECTION") == std::string::npos
            || writtenBytes.find("opaque-section-payload")
                == std::string::npos
            || source.rawDxfSections.size() != 1u
            || source.rawDxfSections.front().m_groups.data()
                != opaqueGroupStorage) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("full conversion did not emit and restore its moved opaque-section storage");
        }

        dx_data readback;
        dx_iface reader;
        const bool imported = reader.fileImport(
            output.string(), &readback, false);
        if (!imported || readback.mBlock->ent.size() != 1u)
            return fail("strict full conversion readback status="
                + std::to_string(imported) + " modelspace entities="
                + std::to_string(readback.mBlock->ent.size()) + " output="
                + output.string());
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        auto* readDimension = dynamic_cast<DRW_Dimension*>(
            readback.mBlock->ent.front());
        const bool hasStandardDimstyle = std::any_of(
            readback.dimStyles.begin(), readback.dimStyles.end(),
            [](const DRW_Dimstyle& item) {
                return item.name == "Standard";
            });
        const auto readResourceStyle = std::find_if(
            readback.dimStyles.begin(), readback.dimStyles.end(),
            [resourceStyleName](const DRW_Dimstyle& item) {
                return item.name == resourceStyleName;
            });
        const auto readResourceTextStyle = std::find_if(
            readback.textStyles.begin(), readback.textStyles.end(),
            [resourceTextStyleName](const DRW_Textstyle& item) {
                return item.name == resourceTextStyleName;
            });
        const auto readLinetype = [&readback](const char* name) {
            return std::find_if(
                readback.lineTypes.begin(), readback.lineTypes.end(),
                [name](const DRW_LType& item) {
                    return item.name == name;
                });
        };
        const auto handleEquals = [](const std::string& text,
                                     std::uint32_t expected) {
            if (text.empty())
                return false;
            std::uint32_t parsed = 0;
            for (const unsigned char character : text) {
                std::uint32_t digit = 0;
                if (character >= '0' && character <= '9')
                    digit = character - '0';
                else if (character >= 'A' && character <= 'F')
                    digit = character - 'A' + 10u;
                else if (character >= 'a' && character <= 'f')
                    digit = character - 'a' + 10u;
                else
                    return false;
                if (parsed > (std::numeric_limits<std::uint32_t>::max()
                              >> 4u))
                    return false;
                parsed = (parsed << 4u) | digit;
            }
            return parsed == expected;
        };
        const auto arrowRecord = [&readback](const char* name) {
            return std::find_if(
                readback.blockRecords.begin(), readback.blockRecords.end(),
                [name](const DRW_Block_Record& item) {
                    return item.name == name;
                });
        };
        const auto readRecord = std::find_if(
            readback.blockRecords.begin(), readback.blockRecords.end(),
            [pictureName](const DRW_Block_Record& item) {
                return item.name == pictureName;
            });
        const auto readBlock = std::find_if(
            readback.blocks.begin(), readback.blocks.end(),
            [pictureName](const dx_ifaceBlock* item) {
                return item != nullptr && item->name == pictureName;
            });
        if (readDimension == nullptr
            || readDimension->getName() != pictureName
            || readDimension->getStyle() != resourceStyleName
            || !hasStandardDimstyle
            || readResourceStyle == readback.dimStyles.end()
            || readResourceTextStyle == readback.textStyles.end()
            || readLinetype(linetypeNames[0]) == readback.lineTypes.end()
            || readLinetype(linetypeNames[1]) == readback.lineTypes.end()
            || readLinetype(linetypeNames[2]) == readback.lineTypes.end()
            || !handleEquals(readResourceStyle->dimtxsty,
                             readResourceTextStyle->handle)
            || readResourceStyle->dimltypeH.ref
                != readLinetype(linetypeNames[0])->handle
            || readResourceStyle->dimltex1H.ref
                != readLinetype(linetypeNames[1])->handle
            || readResourceStyle->dimltex2H.ref
                != readLinetype(linetypeNames[2])->handle
            || readResourceStyle->dimltypeH.ref == linetypeSourceHandles[0]
            || readResourceStyle->dimltex1H.ref == linetypeSourceHandles[1]
            || readResourceStyle->dimltex2H.ref == linetypeSourceHandles[2]
            || readRecord == readback.blockRecords.end()
            || readBlock == readback.blocks.end()
            || (*readBlock)->parentHandle != readRecord->handle
            || (*readBlock)->ent.size() != 2u) {
            return fail("strict full conversion did not close the picture BLOCK_RECORD/body graph");
        }
        const auto dynamicResourceStyleRead = std::find_if(
            readback.dimStyles.begin(), readback.dimStyles.end(),
            [](const DRW_Dimstyle& item) {
                return item.name == "D_PICTURE_DYNAMIC_RESOURCE_STYLE";
            });
        const auto closedFilledStyleRead = std::find_if(
            readback.dimStyles.begin(), readback.dimStyles.end(),
            [](const DRW_Dimstyle& item) {
                return item.name == "D_PICTURE_CLOSED_FILLED_STYLE";
            });
        const auto builtinLinetypeStyleRead = std::find_if(
            readback.dimStyles.begin(), readback.dimStyles.end(),
            [](const DRW_Dimstyle& item) {
                return item.name == "D_PICTURE_BUILTIN_LINETYPE_STYLE";
            });
        const auto explicitNullLinetypeStyleRead = std::find_if(
            readback.dimStyles.begin(), readback.dimStyles.end(),
            [](const DRW_Dimstyle& item) {
                return item.name == "D_PICTURE_NULL_LINETYPE_STYLE";
            });
        if (dynamicResourceStyleRead == readback.dimStyles.end()
            || !handleEquals(dynamicResourceStyleRead->dimtxsty,
                             readResourceTextStyle->handle)
            || !handleEquals(dynamicResourceStyleRead->dimldrblk,
                             arrowRecord(arrowNames[0])->handle)
            || !handleEquals(dynamicResourceStyleRead->dimblk,
                             arrowRecord(arrowNames[1])->handle)
            || !handleEquals(dynamicResourceStyleRead->dimblk1,
                             arrowRecord(arrowNames[2])->handle)
            || !handleEquals(dynamicResourceStyleRead->dimblk2,
                             arrowRecord(arrowNames[3])->handle)
            || dynamicResourceStyleRead->dimltypeH.ref
                != readLinetype(linetypeNames[0])->handle
            || dynamicResourceStyleRead->dimltex1H.ref
                != readLinetype(linetypeNames[1])->handle
            || dynamicResourceStyleRead->dimltex2H.ref
                != readLinetype(linetypeNames[2])->handle
            || builtinLinetypeStyleRead == readback.dimStyles.end()
            || builtinLinetypeStyleRead->dimltypeH.ref != 0x15u
            || explicitNullLinetypeStyleRead
                == readback.dimStyles.end()
            || explicitNullLinetypeStyleRead->dimltypeH.ref != 0u
            || !explicitNullLinetypeStyleRead
                ->hasDxfDimensionLinetypeReference(345)
            || closedFilledStyleRead == readback.dimStyles.end()
            || closedFilledStyleRead
                ->hasDxfDimensionLinetypeReference(345)
            || !handleEquals(closedFilledStyleRead->dimblk, 0u)) {
            return fail("dynamic DIMSTYLE resource names or closed-filled handle-0 sentinel were not emitted correctly");
        }
        const auto* readLine = dynamic_cast<const DRW_Line*>(
            (*readBlock)->ent.front());
        if (readLine == nullptr || readLine->parentHandle != readRecord->handle)
            return fail("picture BLOCK child lost its BLOCK_RECORD owner on readback");
        const auto* readNestedInsert = dynamic_cast<const DRW_Insert*>(
            (*readBlock)->ent.back());
        const auto nestedReadBlock = std::find_if(
            readback.blocks.begin(), readback.blocks.end(),
            [nestedName](const dx_ifaceBlock* item) {
                return item != nullptr && item->name == nestedName;
            });
        if (readNestedInsert == nullptr
            || readNestedInsert->name != nestedName
            || nestedReadBlock == readback.blocks.end()
            || (*nestedReadBlock)->ent.size() != 1u) {
            return fail("picture BLOCK nested INSERT target body did not survive readback");
        }
        const auto* readNestedLine = dynamic_cast<const DRW_Line*>(
            (*nestedReadBlock)->ent.front());
        const auto nestedRecordRead = std::find_if(
            readback.blockRecords.begin(), readback.blockRecords.end(),
            [nestedName](const DRW_Block_Record& item) {
                return item.name == nestedName;
            });
        if (readNestedLine == nullptr
            || nestedRecordRead == readback.blockRecords.end()
            || (*nestedReadBlock)->parentHandle != nestedRecordRead->handle
            || readNestedLine->parentHandle != nestedRecordRead->handle) {
            return fail("nested INSERT target body lost its BLOCK_RECORD owner");
        }
        if (!verifyDimensionPictureHandleReexport(nonce, binary, readback,
                readResourceStyle, arrowNames, handleEquals, arrowRecord)) return false;
    }

    return true;
}

bool dimensionPictureBlockFullConversion(std::uint64_t nonce) {
    constexpr const char* pictureName = "*D_PICTURE_BODY_CONTROL";
    constexpr const char* nestedName = "D_PICTURE_NESTED_TARGET";
    constexpr const char* resourceStyleName = "D_PICTURE_RESOURCE_STYLE";
    constexpr const char* resourceTextStyleName = "D_PICTURE_RESOURCE_TEXT";
    const std::uint32_t linetypeSourceHandles[] = {
        0xD870u, 0xD880u, 0xD890u};
    const char* linetypeNames[] = {
        "D_DIMSTYLE_DIM_LTYPE", "D_DIMSTYLE_EXT1_LTYPE",
        "D_DIMSTYLE_EXT2_LTYPE"};
    const char* arrowNames[] = {
        "D_DIMSTYLE_LEADER_ARROW", "D_DIMSTYLE_MAIN_ARROW",
        "D_DIMSTYLE_FIRST_ARROW", "D_DIMSTYLE_SECOND_ARROW"};
    if (!verifyDimensionPictureGraphProfiles(nonce, pictureName, nestedName,
            resourceStyleName, resourceTextStyleName, linetypeSourceHandles,
            linetypeNames, arrowNames)) return false;

    dx_data downlevelSource;
    DRW_LType downlevelLinetype;
    downlevelLinetype.handle = 0xD8D0u;
    downlevelLinetype.name = "D_DOWNLEVEL_DIMSTYLE_LTYPE";
    downlevelLinetype.path = {1.0, -1.0};
    downlevelSource.lineTypes.push_back(downlevelLinetype);
    DRW_Dimstyle downlevelStyle;
    downlevelStyle.name = "D_DOWNLEVEL_DIMSTYLE_LINETYPE_STYLE";
    downlevelStyle.add("$DIMLTYPE", 345,
                       std::string(downlevelLinetype.name));
    downlevelStyle.add("$DIMLTEX1", 346,
                       std::string(downlevelLinetype.name));
    downlevelStyle.add("$DIMLTEX2", 347,
                       std::string(downlevelLinetype.name));
    downlevelSource.dimStyles.push_back(downlevelStyle);
    const std::filesystem::path downlevelPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dimension-picture-" + std::to_string(nonce)
           + "-downlevel-r2004.dxf");
    dx_iface downlevelWriter;
    downlevelWriter.cData = &downlevelSource;
    downlevelWriter.currentBlock = downlevelSource.mBlock;
    const bool downlevelExported = !std::filesystem::exists(downlevelPath)
        && downlevelWriter.fileExport(
            downlevelPath.string(), DRW::AC1018, false,
            &downlevelSource, false, true);
    dx_data downlevelReadback;
    dx_iface downlevelReader;
    const bool downlevelImported = downlevelExported
        && downlevelReader.fileImport(
            downlevelPath.string(), &downlevelReadback, false);
    std::error_code downlevelIgnored;
    std::filesystem::remove(downlevelPath, downlevelIgnored);
    const auto readDownlevelStyle = std::find_if(
        downlevelReadback.dimStyles.begin(), downlevelReadback.dimStyles.end(),
        [](const DRW_Dimstyle& item) {
            return item.name == "D_DOWNLEVEL_DIMSTYLE_LINETYPE_STYLE";
        });
    if (!downlevelImported
        || readDownlevelStyle == downlevelReadback.dimStyles.end()
        || readDownlevelStyle->hasDxfDimensionLinetypeReference(345)
        || readDownlevelStyle->hasDxfDimensionLinetypeReference(346)
        || readDownlevelStyle->hasDxfDimensionLinetypeReference(347))
        return fail("R2007+ DIMSTYLE linetype references leaked into an R2004 DXF");

    const auto expectAtomicRefusal = [nonce](const std::string& label,
                                             bool binary,
                                             dx_data& data) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dimension-picture-" + std::to_string(nonce)
               + "-" + label + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "preserve nested INSERT target destination\n";
        {
            std::ofstream output(path, std::ios::binary);
            if (!output)
                return fail("could not create " + label + " destination sentinel");
            output << sentinel;
        }
        dx_iface writer;
        writer.cData = &data;
        writer.currentBlock = data.mBlock;
        const bool exported = writer.fileExport(
            path.string(), DRW::AC1032, binary, &data, false, true);
        std::ifstream input(path, std::ios::binary);
        const std::string contents{
            std::istreambuf_iterator<char>{input},
            std::istreambuf_iterator<char>{}};
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        return !exported && contents == sentinel
            ? true
            : fail("strict full conversion accepted " + label
                   + " or replaced the destination");
    };

    for (const bool binary : {false, true}) {
        dx_data nestedMissingBody;
        DRW_Block_Record pictureRecord;
        pictureRecord.handle = 0xD900u;
        pictureRecord.name = pictureName;
        nestedMissingBody.blockRecords.push_back(pictureRecord);
        DRW_Block_Record absentRecord;
        absentRecord.handle = 0xD910u;
        absentRecord.name = "D_PICTURE_NESTED_ABSENT";
        nestedMissingBody.blockRecords.push_back(absentRecord);
        auto* parentBody = new dx_ifaceBlock();
        parentBody->name = pictureName;
        parentBody->handle = 0xD901u;
        parentBody->parentHandle = pictureRecord.handle;
        auto* absentInsert = new DRW_Insert;
        absentInsert->handle = 0xD902u;
        absentInsert->parentHandle = pictureRecord.handle;
        absentInsert->name = absentRecord.name;
        parentBody->ent.push_back(absentInsert);
        nestedMissingBody.blocks.push_back(parentBody);
        DRW_DimAligned dimension;
        dimension.setName(pictureName);
        nestedMissingBody.mBlock->ent.push_back(new DRW_DimAligned(
            static_cast<const DRW_Dimension&>(dimension)));
        if (!expectAtomicRefusal("nested-body-missing", binary,
                                 nestedMissingBody))
            return false;

        dx_data modelspaceMissingBody;
        DRW_Block_Record modelspaceTarget;
        modelspaceTarget.handle = 0xDA10u;
        modelspaceTarget.name = "D_MODELSPACE_INSERT_ABSENT";
        modelspaceMissingBody.blockRecords.push_back(modelspaceTarget);
        auto* modelspaceInsert = new DRW_Insert;
        modelspaceInsert->handle = 0xDA11u;
        modelspaceInsert->name = modelspaceTarget.name;
        modelspaceMissingBody.mBlock->ent.push_back(modelspaceInsert);
        if (!expectAtomicRefusal("modelspace-body-missing", binary,
                                 modelspaceMissingBody))
            return false;

        const char* routeNames[] = {
            "ordinary", "arc", "large-radial"};
        for (int route = 0; route < 3; ++route) {
            dx_data missingStyle;
            DRW_Block_Record stylePictureRecord;
            stylePictureRecord.handle = 0xDB00u;
            stylePictureRecord.name = pictureName;
            missingStyle.blockRecords.push_back(stylePictureRecord);
            auto* stylePicture = new dx_ifaceBlock();
            stylePicture->name = pictureName;
            stylePicture->handle = 0xDB01u;
            stylePicture->parentHandle = stylePictureRecord.handle;
            DRW_Line stylePictureLine;
            stylePictureLine.handle = 0xDB02u;
            stylePictureLine.parentHandle = stylePictureRecord.handle;
            stylePictureLine.basePoint = DRW_Coord(0.0, 0.0, 0.0);
            stylePictureLine.secPoint = DRW_Coord(2.0, 0.0, 0.0);
            stylePicture->ent.push_back(new DRW_Line(stylePictureLine));
            missingStyle.blocks.push_back(stylePicture);

            DRW_Dimension* missingStyleDimension = nullptr;
            if (route == 0)
                missingStyleDimension = new DRW_DimAligned;
            else if (route == 1)
                missingStyleDimension = new DRW_DimArc;
            else
                missingStyleDimension = new DRW_DimLargeRadial;
            missingStyleDimension->handle = 0xDB03u;
            missingStyleDimension->setName(pictureName);
            missingStyleDimension->setStyle(
                "MISSING_DIMSTYLE_" + std::string(routeNames[route]));
            missingStyle.mBlock->ent.push_back(missingStyleDimension);
            if (!expectAtomicRefusal(
                    "missing-dimstyle-" + std::string(routeNames[route]),
                    binary, missingStyle))
                return false;
        }

        dx_data missingTextStyle;
        DRW_Dimstyle unresolvedTextStyle;
        unresolvedTextStyle.name = "D_MISSING_TEXT_STYLE_OWNER";
        unresolvedTextStyle.dimtxsty = "D_ABSENT_DIMSTYLE_TEXT";
        missingTextStyle.dimStyles.push_back(unresolvedTextStyle);
        if (!expectAtomicRefusal("missing-dimstyle-text-style", binary,
                                 missingTextStyle))
            return false;

        dx_data missingArrowBlock;
        DRW_Dimstyle unresolvedArrow;
        unresolvedArrow.name = "D_MISSING_ARROW_BLOCK_OWNER";
        unresolvedArrow.dimblk = "D_ABSENT_DIMSTYLE_ARROW";
        missingArrowBlock.dimStyles.push_back(unresolvedArrow);
        if (!expectAtomicRefusal("missing-dimstyle-arrow-block", binary,
                                 missingArrowBlock))
            return false;

        dx_data missingLinetype;
        DRW_Dimstyle unresolvedLinetype;
        unresolvedLinetype.name = "D_MISSING_DIMSTYLE_LINETYPE";
        unresolvedLinetype.dimltypeH.code = 5;
        unresolvedLinetype.dimltypeH.ref = 0xD8B0u;
        unresolvedLinetype.dimltypeH.ref64 = 0xD8B0u;
        missingLinetype.dimStyles.push_back(unresolvedLinetype);
        if (!expectAtomicRefusal("missing-dimstyle-linetype-handle", binary,
                                 missingLinetype))
            return false;

        dx_data missingLinetypeName;
        DRW_Dimstyle unresolvedLinetypeName;
        unresolvedLinetypeName.name = "D_MISSING_DIMSTYLE_LINETYPE_NAME";
        unresolvedLinetypeName.add(
            "$DIMLTYPE", 345, std::string("D_ABSENT_DIMSTYLE_LINETYPE"));
        missingLinetypeName.dimStyles.push_back(unresolvedLinetypeName);
        if (!expectAtomicRefusal("missing-dimstyle-linetype-name", binary,
                                 missingLinetypeName))
            return false;

        dx_data mismatchedLinetypeIdentity;
        DRW_LType identityLinetype;
        identityLinetype.handle = 0xD8C0u;
        identityLinetype.name = "D_DIMSTYLE_LINETYPE_IDENTITY_A";
        identityLinetype.path = {1.0, -1.0};
        mismatchedLinetypeIdentity.lineTypes.push_back(identityLinetype);
        DRW_Dimstyle mismatchedLinetypeStyle;
        mismatchedLinetypeStyle.name = "D_MISMATCHED_DIMSTYLE_LINETYPE";
        mismatchedLinetypeStyle.dimltypeH.code = 5;
        mismatchedLinetypeStyle.dimltypeH.ref = identityLinetype.handle;
        mismatchedLinetypeStyle.dimltypeH.ref64 = identityLinetype.handle;
        mismatchedLinetypeStyle.add(
            "$DIMLTYPE", 345,
            std::string("D_DIMSTYLE_LINETYPE_IDENTITY_B"));
        mismatchedLinetypeIdentity.dimStyles.push_back(
            mismatchedLinetypeStyle);
        if (!expectAtomicRefusal("mismatched-dimstyle-linetype-identity",
                                 binary, mismatchedLinetypeIdentity))
            return false;

        dx_data bodylessArrowBlock;
        DRW_Block_Record bodylessArrowRecord;
        bodylessArrowRecord.handle = 0xDC10u;
        bodylessArrowRecord.name = "D_BODYLESS_DIMSTYLE_ARROW";
        bodylessArrowBlock.blockRecords.push_back(bodylessArrowRecord);
        DRW_Dimstyle bodylessArrowStyle;
        bodylessArrowStyle.name = "D_BODYLESS_ARROW_STYLE";
        bodylessArrowStyle.dimblk = bodylessArrowRecord.name;
        bodylessArrowBlock.dimStyles.push_back(bodylessArrowStyle);
        if (!expectAtomicRefusal("bodyless-dimstyle-arrow-block", binary,
                                 bodylessArrowBlock))
            return false;

        dx_data mismatchedArrowIdentity;
        DRW_Block_Record namedArrow;
        namedArrow.handle = 0xDC20u;
        namedArrow.name = "D_IDENTITY_ARROW_A";
        mismatchedArrowIdentity.blockRecords.push_back(namedArrow);
        DRW_Block_Record handledArrow;
        handledArrow.handle = 0xDC30u;
        handledArrow.name = "D_IDENTITY_ARROW_B";
        mismatchedArrowIdentity.blockRecords.push_back(handledArrow);
        for (const DRW_Block_Record* sourceRecord :
             {&namedArrow, &handledArrow}) {
            auto* emptyBody = new dx_ifaceBlock();
            emptyBody->name = sourceRecord->name;
            emptyBody->handle = sourceRecord->handle + 1u;
            emptyBody->parentHandle = sourceRecord->handle;
            mismatchedArrowIdentity.blocks.push_back(emptyBody);
        }
        DRW_Dimstyle mismatchedArrowStyle;
        mismatchedArrowStyle.name = "D_MISMATCHED_ARROW_IDENTITY_STYLE";
        mismatchedArrowStyle.dimblk = namedArrow.name;
        mismatchedArrowStyle.dimblkH.code = 5;
        mismatchedArrowStyle.dimblkH.ref = handledArrow.handle;
        mismatchedArrowStyle.dimblkH.ref64 = handledArrow.handle;
        mismatchedArrowIdentity.dimStyles.push_back(mismatchedArrowStyle);
        if (!expectAtomicRefusal("mismatched-dimstyle-arrow-identity",
                                 binary, mismatchedArrowIdentity))
            return false;
    }

    const std::filesystem::path rejected =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dimension-picture-missing-" + std::to_string(nonce)
           + ".dxf");
    const std::string sentinel = "preserve missing DIMENSION picture destination\n";
    {
        std::ofstream output(rejected, std::ios::binary);
        if (!output)
            return fail("could not create missing-picture destination sentinel");
        output << sentinel;
    }
    dx_data missingSource;
    DRW_DimAligned missingDimension;
    missingDimension.setName("*D_PICTURE_BODY_ABSENT");
    missingSource.mBlock->ent.push_back(new DRW_DimAligned(
        static_cast<const DRW_Dimension&>(missingDimension)));
    dx_iface missingWriter;
    missingWriter.cData = &missingSource;
    missingWriter.currentBlock = missingSource.mBlock;
    const bool exported = missingWriter.fileExport(
        rejected.string(), DRW::AC1032, false, &missingSource, false, true);
    std::ifstream input(rejected, std::ios::binary);
    const std::string contents{
        std::istreambuf_iterator<char>{input},
        std::istreambuf_iterator<char>{}};
    std::error_code ignored;
    std::filesystem::remove(rejected, ignored);
    if (exported || contents != sentinel)
        return fail("strict full conversion accepted a missing picture or replaced the destination");
    return true;
}

bool generatedImageDictionarySourceIdentity() {
    class Exporter final : public dx_iface {
    public:
        bool identities{false}, finalized{false};
        bool expectAmbiguousFirst{false};
        bool lateMetadata{false}, lateFailure{false}, bindingsBeforeFailure{false};
        std::uint32_t dictionarySource{0xB301u}, firstSource{0xB310u}, secondSource{0xB311u};
        std::uint32_t expectedDictionary{0u}, expectedFirst{0u}, expectedSecond{0u};
        void writeEntities() override {
            dx_iface::writeEntities();
            if (lateMetadata) (void)dxfW->setGeneratedDictionarySourceRecords(nullptr, nullptr);
        }
        void writeObjects() override {
            dx_iface::writeObjects();
            if (lateFailure) {
                bindingsBeforeFailure = dxfW->getWritingContext()->sourceHandleToWrittenObjectMap.count(dictionarySource) == 1u;
                DRW_XRecord invalid; invalid.handle = 0xB900u; invalid.m_cloning = 6;
                (void)dxfW->writeXRecord(&invalid);
            }
        }
        bool finalizeDxfWrite() override {
            finalized = true;
            if (!dx_iface::finalizeDxfWrite()) return false;
            const auto& bindings = dxfW->getWritingContext()->sourceHandleToWrittenObjectMap;
            const auto dictionary = bindings.find(dictionarySource);
            const auto first = bindings.find(firstSource), second = bindings.find(secondSource);
            if (expectAmbiguousFirst) {
                identities = dictionary != bindings.end() && first == bindings.end() && second != bindings.end()
                    && dxfW->getWritingContext()->ambiguousSourceHandles.count(firstSource) == 1u
                    && dxfW->dxfWriteSourceObjectHasIdentity(dictionarySource, dictionary->second, "DICTIONARY", "OBJECTS", 0xCu)
                    && dxfW->dxfWriteSourceObjectHasIdentity(secondSource, second->second, "IMAGEDEF", "OBJECTS", dictionary->second);
                return identities;
            }
            identities = dictionary != bindings.end() && first != bindings.end() && second != bindings.end()
                && first->second != second->second
                && (!expectedDictionary || dictionary->second == expectedDictionary)
                && (!expectedFirst || first->second == expectedFirst)
                && (!expectedSecond || second->second == expectedSecond)
                && dxfW->dxfWriteSourceObjectHasIdentity(dictionarySource, dictionary->second, "DICTIONARY", "OBJECTS", 0xCu)
                && dxfW->dxfWriteSourceObjectHasIdentity(firstSource, first->second, "IMAGEDEF", "OBJECTS", dictionary->second)
                && dxfW->dxfWriteSourceObjectHasIdentity(secondSource, second->second, "IMAGEDEF", "OBJECTS", dictionary->second);
            if (!identities) {
                for (const auto& binding : bindings)
                    std::cerr << "Image identity source=" << binding.first << " output=" << binding.second
                        << " dict=" << dxfW->dxfWriteRecordHasIdentity(binding.second, "DICTIONARY", "OBJECTS")
                        << " def=" << dxfW->dxfWriteRecordHasIdentity(binding.second, "IMAGEDEF", "OBJECTS")
                        << " owner=" << (dictionary != bindings.end()
                            && dxfW->dxfWriteRecordHasOwner(binding.second, dictionary->second))
                        << " root=" << dxfW->dxfWriteRecordHasOwner(binding.second, 0xCu) << '\n';
            }
            return true;
        }
    } exporter;
    const auto path = std::filesystem::temp_directory_path() / ("libdxfrw-image-source-identity-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    if (std::filesystem::exists(path)) return fail("image source-identity scratch path exists");
    struct Cleanup { std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } cleanup{path};
    dx_data data;
    dx_iface author;
    author.cData = &data; author.currentBlock = data.mBlock;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = 0xB300u;
    data.namedObjectDictionary.m_entries = {{"ACAD_IMAGE_DICT", 0xB301u}};
    DRW_Dictionary dictionary;
    dictionary.handle = 0xB301u; dictionary.parentHandle = 0xB300u;
    dictionary.hardOwner = 1; dictionary.cloning = 2;
    dictionary.appData.push_back({{102, std::string("{IMAGE_DICTIONARY_META")},
        {1, std::string("retained-image-dictionary")}, {102, std::string("}")}});
    dictionary.m_entries = {{"SECOND_SOURCE_KEY", 0xB311u}, {"FIRST_SOURCE_KEY", 0xB310u}};
    data.dictionaries.push_back(dictionary);
    for (unsigned index = 0; index < 2u; ++index) {
        DRW_Image image;
        image.handle = 0xB320u + index; image.ref = 0xB310u + index;
        image.sizeu = 16.0; image.sizev = 8.0;
        image.secPoint = DRW_Coord(1.0, 0.0, 0.0); image.vVector = DRW_Coord(0.0, 1.0, 0.0);
        author.addImage(&image);
        DRW_ImageDef definition;
        definition.handle = image.ref; definition.parentHandle = dictionary.handle;
        definition.name = "same-file.png"; definition.u = 16.0 + index;
        definition.v = 8.0; definition.up = 1.0; definition.vp = 1.0;
        author.linkImage(&definition);
    }
    unsigned cells = 0u, reexports = 0u, nativeCells = 0u, refusals = 0u;
    unsigned unqualifiedAc1027Refusals = 0u;
    for (const auto version : {DRW::AC1018, DRW::AC1032}) for (const bool binary : {false, true}) {
        exporter.dictionarySource = 0xB301u; exporter.firstSource = 0xB310u; exporter.secondSource = 0xB311u;
        exporter.identities = false;
        exporter.finalized = false;
        const bool wrote = exporter.fileExport(path.string(), version, binary, &data, false, true);
        if (!wrote || !exporter.identities) {
            std::cerr << "Image source identity wrote=" << wrote << " finalized=" << exporter.finalized << '\n';
            return fail("regenerated image dictionary/IMAGEDEF lack actual source identity bindings");
        }
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false))
            return fail("source-image dictionary output is unreadable");
        const auto root = std::find_if(readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(), [](const auto& entry) {
                return entry.m_name == "ACAD_IMAGE_DICT";
            });
        if (root == readback.namedObjectDictionary.m_entries.end()) return fail("source-image root edge missing");
        const auto actual = std::find_if(readback.dictionaries.begin(), readback.dictionaries.end(),
            [&](const auto& value) { return value.handle == root->m_handle; });
        if (actual == readback.dictionaries.end() || actual->parentHandle != readback.namedObjectDictionary.handle
            || actual->hardOwner != 1 || actual->cloning != 2 || actual->m_entries.size() != 2u
            || actual->m_entries[0].m_name != "SECOND_SOURCE_KEY" || actual->m_entries[1].m_name != "FIRST_SOURCE_KEY"
            || actual->appData.size() != 1u)
            return fail("source-image dictionary keys/order/flags/common metadata were regenerated from filenames");
        const auto first = readback.findImageDefinition(readback.importGeneration, actual->m_entries[1].m_handle);
        const auto second = readback.findImageDefinition(readback.importGeneration, actual->m_entries[0].m_handle);
        if (!first || !second || first == second || first->u != 16.0 || second->u != 17.0
            || first->parentHandle != actual->handle || second->parentHandle != actual->handle
            || data.dictionaries.front().m_entries[0].m_handle != 0xB311u)
            return fail("same-path source IMAGEDEF aliases merged or source ownership changed");
        exporter.dictionarySource = actual->handle;
        exporter.firstSource = first->handle; exporter.secondSource = second->handle;
        exporter.identities = false;
        if (!exporter.fileExport(path.string(), version, binary, &readback, false, true)
            || !exporter.identities) return fail("read-back source-image namespace did not survive another export");
        ++reexports;
        ++cells;
    }
    exporter.dictionarySource = 0xB301u; exporter.firstSource = 0xB310u; exporter.secondSource = 0xB311u;
    const auto originalDictionaries = data.dictionaries;
    const auto originalRoot = data.namedObjectDictionary;
    const std::vector<std::function<void()>> edits{
        [&]() { data.dictionaries.clear(); },
        [&]() { ++data.dictionaries.front().parentHandle; },
        [&]() { data.dictionaries.push_back(data.dictionaries.front()); },
        [&]() { data.dictionaries.front().m_entries.front().m_name = "first_source_key"; },
        [&]() { data.dictionaries.front().m_entries.front().m_handle = 0xB310u; },
        [&]() { data.dictionaries.front().cloning = -1; },
        [&]() { data.dictionaries.front().hardOwner = 2; },
        [&]() { data.namedObjectDictionary.m_entries.front().m_handle = 0xB310u; },
        [&]() { data.namedObjectDictionary.m_entries.push_back({"ACAD_IMAGE_DICT", 0xB301u}); },
        [&]() { data.namedObjectDictionary.m_entries.push_back({"IMAGE_ROOT_ALIAS", 0xB301u}); },
        [&]() { exporter.lateMetadata = true; },
        [&]() { exporter.lateFailure = true; },
    };
    for (const bool binary : {false, true}) for (const auto& edit : edits) {
        const std::string sentinel = "IMAGE_ALIAS_ATOMIC_DESTINATION";
        { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
        exporter.bindingsBeforeFailure = false;
        edit();
        const bool wrote = exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true);
        std::ifstream previous(path, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(previous)), {});
        previous.close();
        if (wrote || retained != sentinel || (exporter.lateFailure && !exporter.bindingsBeforeFailure))
            return fail("bad source-image metadata or late callback did not refuse atomically");
        data.dictionaries = originalDictionaries;
        data.namedObjectDictionary = originalRoot;
        exporter.lateMetadata = exporter.lateFailure = false;
        exporter.identities = false;
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true)
            || !exporter.identities) return fail("corrected source-image same-adapter retry failed");
        ++refusals;
    }
    std::size_t metadataBudget = 0u;
    for (const bool binary : {false, true}) {
        dxfRW codec(path.string().c_str());
        const auto configure = [&](std::size_t budget) {
            return codec.setGeneratedDictionarySourceRecords(
                std::make_unique<DRW_Dictionary>(originalRoot), nullptr,
                std::make_unique<DRW_Dictionary>(originalDictionaries.front()), 0u, budget);
        };
        std::size_t low = 0u, high = 65536u;
        if (!configure(high)) return fail("source-image bounded setup positive refused");
        while (low < high) {
            const auto middle = low + (high - low) / 2u;
            if (configure(middle)) high = middle; else low = middle + 1u;
        }
        if (low == 0u || !configure(low) || configure(low - 1u))
            return fail("aggregate NOD/image metadata budget boundary is not exact");
        metadataBudget = low;
        std::vector<dxfRW::ImageDefinitionPlanEntry> plan;
        for (const auto handle : {0xB310u, 0xB311u}) {
            const auto* definition = data.findImageDefinition(0u, handle);
            if (!definition) return fail("direct image alias plan definition missing");
            plan.push_back({0u, handle, *definition});
        }
        if (!codec.setImageDefinitionPlan(std::move(plan))) return fail("direct image alias plan refused");
        codec.setDxfWriteRecordInventoryEnabled(true);
        codec.setHandleRemap({{0xB300u, 0xCu}, {0xB301u, 0xB520u},
                             {0xB310u, 0xB510u}, {0xB311u, 0xB510u}});
        Exporter direct;
        direct.cData = &data; direct.currentBlock = data.mBlock; direct.dxfW = &codec;
        const std::string sentinel = "IMAGE_ALIAS_REMAP_DESTINATION";
        { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
        const bool wrong = codec.write(&direct, DRW::AC1032, binary);
        std::ifstream previous(path, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(previous)), {});
        previous.close();
        if (wrong || retained != sentinel || !codec.getWritingContext()->sourceHandleToWrittenObjectMap.empty())
            return fail("colliding explicit image alias destinations did not roll back");
        codec.setHandleRemap({{0xB300u, 0xCu}, {0xB301u, 0xB520u},
                             {0xB310u, 0xB510u}, {0xB311u, 0xB511u}});
        direct.expectedDictionary = 0xB520u; direct.expectedFirst = 0xB510u; direct.expectedSecond = 0xB511u;
        if (!codec.write(&direct, DRW::AC1032, binary) || !direct.identities)
            return fail("exact-budget prior setup or corrected explicit image remap retry lost source identities");
        ++refusals;
    }
    data.importGeneration = 2u;
    DRW_Image additional;
    additional.handle = 0xB322u; additional.ref = 0xB310u;
    additional.sizeu = 32.0; additional.sizev = 8.0;
    additional.secPoint = DRW_Coord(1.0, 0.0, 0.0); additional.vVector = DRW_Coord(0.0, 1.0, 0.0);
    author.addImage(&additional);
    DRW_ImageDef additionalDefinition;
    additionalDefinition.handle = additional.ref; additionalDefinition.name = "same-file.png";
    additionalDefinition.u = 32.0; additionalDefinition.v = 8.0;
    author.linkImage(&additionalDefinition);
    data.importGeneration = 0u;
    exporter.expectAmbiguousFirst = true;
    for (const bool binary : {false, true}) {
        exporter.identities = false;
        if (!exporter.fileExport(path.string(), DRW::AC1032, binary, &data, false, true)
            || !exporter.identities) return fail("cross-generation image source alias was guessed or ordinary images were lost");
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false)
            || readback.images.size() != 3u || readback.imageDefinitions.size() != 3u)
            return fail("cross-generation equal-handle/equal-filename image definitions merged");
    }
    exporter.expectAmbiguousFirst = false;
    class NativeAuthor final : public dx_iface {
    public:
        explicit NativeAuthor(dwgRW& writer) : output(writer) { cData = &storage; currentBlock = storage.mBlock; }
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeDwgClasses() override {
            registered = output.registerDwgNamedObjectDictionaryEntry("ACAD_IMAGE_DICT", 0xB301u);
        }
        void writeEntities() override {
            for (unsigned index = 0; index < 2u; ++index) {
                DRW_Image image;
                image.sizeu = 16.0; image.sizev = 8.0;
                image.secPoint = DRW_Coord(1.0, 0.0, 0.0); image.vVector = DRW_Coord(0.0, 1.0, 0.0);
                DRW_ImageDef definition;
                definition.parentHandle = 0xB301u; definition.u = 16.0 + index;
                definition.v = 8.0; definition.up = definition.vp = 1.0;
                const std::string filename = "same-native-file.png";
                if (!output.writeImage(&image, &filename, &definition)) return;
                definitions[index] = image.ref;
            }
        }
        void writeObjects() override {
            DRW_Dictionary source;
            source.handle = 0xB301u; source.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            source.hardOwner = 1; source.cloning = 2;
            source.m_entries = {{"SECOND_NATIVE_KEY", definitions[1]}, {"FIRST_NATIVE_KEY", definitions[0]}};
            wrote = output.writeDictionary(&source);
        }
        bool finalizeDwgWrite() override { return registered && wrote && definitions[0] && definitions[1]; }
        bool finalizeDwgWriteStructure() override { return true; }
        dwgRW& output; dx_data storage; bool registered{false}, wrote{false};
        std::array<std::uint32_t, 2> definitions{{0u, 0u}};
    };
    const auto native = std::filesystem::path(path.string() + ".dwg");
    Cleanup nativeCleanup{native};
    for (const auto version : {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        dwgRW writer(native.string().c_str());
        NativeAuthor source(writer);
        dx_data imported;
        dx_iface importer;
        if (!writer.write(&source, version, true) || !importer.fileImport(native.string(), &imported, false)
            || imported.images.size() != 2u || imported.imageDefinitions.size() != 2u)
            return fail("scratch native IMAGE/IMAGEDEF dictionary source did not import");
        exporter.dictionarySource = 0xB301u;
        exporter.firstSource = source.definitions[0]; exporter.secondSource = source.definitions[1];
        for (const auto target : {DRW::AC1018, DRW::AC1032}) for (const bool binary : {false, true}) {
            exporter.identities = false;
            if (version == DRW::AC1027) {
                const std::string sentinel = "AC1027_IMAGE_ALIAS_DESTINATION";
                {
                    std::ofstream prior(path, std::ios::binary | std::ios::trunc);
                    if (!(prior << sentinel)) return fail("could not write AC1027 image-alias refusal sentinel");
                }
                std::ostringstream diagnostics;
                bool wrote = false;
                {
                    struct Redirect {
                        std::streambuf* old;
                        ~Redirect() { std::cerr.rdbuf(old); }
                    } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                    wrote = exporter.fileExport(path.string(), target, binary, &imported, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                }
                std::ifstream previous(path, std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(previous)), {});
                if (wrote || retained != sentinel || exporter.identities
                    || !DxIfaceStandardDwgCaptureTestAccess::unchanged(importer)
                    || diagnostics.str().find("AC1027 DWG source references are not fully qualified")
                        == std::string::npos)
                    return fail("unqualified AC1027 source-image aliases did not refuse atomically");
                ++unqualifiedAc1027Refusals;
                continue;
            }
            if (!exporter.fileExport(path.string(), target, binary, &imported, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                || !exporter.identities || !DxIfaceStandardDwgCaptureTestAccess::output(exporter, 3u)
                || !DxIfaceStandardDwgCaptureTestAccess::unchanged(importer))
                return fail("native source-image aliases did not bind actual records and dictionary modeled facts");
            dx_data readback;
            dx_iface reader;
            if (!reader.fileImport(path.string(), &readback, false)) return fail("native source-image projection is unreadable");
            const auto actual = std::find_if(readback.dictionaries.begin(), readback.dictionaries.end(),
                [](const DRW_Dictionary& value) { return value.m_entries.size() == 2u
                    && value.m_entries.front().m_name == "SECOND_NATIVE_KEY"; });
            if (actual == readback.dictionaries.end() || actual->m_entries.back().m_name != "FIRST_NATIVE_KEY"
                || actual->hardOwner != 1 || actual->cloning != 2)
                return fail("native image-dictionary keys/order/flags were lost");
            const auto first = readback.findImageDefinition(readback.importGeneration, actual->m_entries.back().m_handle);
            const auto second = readback.findImageDefinition(readback.importGeneration, actual->m_entries.front().m_handle);
            if (!first || !second || first->u != 16.0 || second->u != 17.0
                || imported.imageDefinitions.size() != 2u
                || imported.dwgReadOutcome.opaqueFramesRetainedByAdapter != 0u)
                return fail("native equal-filename IMAGEDEF identities merged or promoted import completeness");
            ++nativeCells;
        }
    }
    if (nativeCells != 12u || unqualifiedAc1027Refusals != 4u)
        return fail("native source-image matrix skipped a projection or AC1027 refusal");
    std::cout << "Source-image dictionary identity cells=" << cells << " readback reexports=" << reexports
              << " native cells=" << nativeCells << " refusal/retries=" << refusals
              << " AC1027 refusals=" << unqualifiedAc1027Refusals
              << " aggregate metadata bytes=" << metadataBudget << " cross-generation cells=2\n";
    return true;
}

bool imageCommonHandleRoleControls() {
    class Definition final : public DRW_ImageDef { public: using DRW_ImageDef::encodeDwg; };
    class Reactor final : public DRW_ImageDefinitionReactor { public: using DRW_ImageDefinitionReactor::encodeDwg; };
    unsigned cells = 0u;
    for (const auto version : {DRW::AC1012, DRW::AC1014, DRW::AC1015, DRW::AC1018,
            DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool nullLinks : {false, true}) for (const bool reactor : {false, true}) {
            dwgBufferW body, strings, handles;
            Definition definition;
            Reactor sourceReactor;
            DRW_TableEntry& common = reactor ? static_cast<DRW_TableEntry&>(sourceReactor)
                : static_cast<DRW_TableEntry&>(definition);
            common.parentHandle = nullLinks ? 0u : 0xB601u;
            common.reactorHandles = {nullLinks ? 0u : 0xB631u};
            common.xDictHandle = nullLinks ? 0u : 0xB630u;
            common.setDwgCommonObjectState(1, 0, false);
            const bool encoded = reactor ? sourceReactor.encodeDwg(version, &body, &strings, &handles)
                : definition.encodeDwg(version, &body, &strings, &handles);
            if (!encoded) return fail("IMAGEDEF common handle payload refused literal control");
            auto& stream = version > DRW::AC1014 ? handles : body;
            stream.putRawChar8(0xA5u);
            const std::vector<std::uint8_t> expected = nullLinks
                ? std::vector<std::uint8_t>{0u, 0u, 0u, 0xA5u}
                : std::vector<std::uint8_t>{static_cast<std::uint8_t>(reactor ? 0x42u : 0x32u),
                    0xB6u, 0x01u, 0x42u, 0xB6u, 0x31u, 0x32u, 0xB6u, 0x30u, 0xA5u};
            const auto end = stream.size() * 8u - (stream.bitPos() ? 8u - stream.bitPos() : 0u);
            if (end < expected.size() * 8u) return fail("IMAGEDEF common handle payload is short");
            const auto start = end - expected.size() * 8u;
            for (std::size_t i = 0u; i < expected.size(); ++i) {
                std::uint8_t actual = 0u;
                for (unsigned bit = 0; bit < 8u; ++bit) {
                    const auto position = start + i * 8u + bit;
                    actual = static_cast<std::uint8_t>((actual << 1u)
                        | ((stream.data()[position / 8u] >> (7u - position % 8u)) & 1u));
                }
                if (actual != expected[i]) return fail("IMAGEDEF/REACTOR literal handle role/value mismatch");
            }
            ++cells;
        }
    }
    std::cout << "IMAGEDEF/REACTOR literal handle-role cells=" << cells << '\n';
    return true;
}

bool imageReactorCaptureControls() {
    DRW_ImageDefinitionReactor source;
    source.handle = 0xB650u; source.parentHandle = 0xB620u; source.m_classVersion = 2;
    source.appData.push_back({{102, std::string("{SOURCE_REACTOR_META")},
        {1, std::string("owned")}, {102, std::string("}")}});
    dx_data data;
    data.importGeneration = 7u;
    dx_iface receiver; receiver.cData = &data;
    receiver.addImageDefinitionReactor(source);
    const auto stored = data.imageDefinitionReactors.find({7u, source.handle});
    if (stored == data.imageDefinitionReactors.end() || data.imageDefinitionReactorCaptureFailed
        || data.imageDefinitionReactorRetainedRecords != 1u || data.imageDefinitionReactorRetainedBytes == 0u)
        return fail("IMAGEDEF_REACTOR capture did not own/count source metadata");
    const auto charge = data.imageDefinitionReactorRetainedBytes;
    source.appData.front().front().addString(102, "{EDITED");
    if (std::string(stored->second.appData.front().front().c_str()) != "{SOURCE_REACTOR_META")
        return fail("IMAGEDEF_REACTOR capture borrowed mutable metadata");
    data.importGeneration = 8u;
    receiver.addImageDefinitionReactor(source);
    if (data.imageDefinitionReactors.size() != 2u || data.imageDefinitionReactorCaptureFailed)
        return fail("IMAGEDEF_REACTOR equal handles in different generations merged");
    receiver.addImageDefinitionReactor(source);
    if (!data.imageDefinitionReactorCaptureFailed || data.imageDefinitionReactors.size() != 2u)
        return fail("duplicate IMAGEDEF_REACTOR source identity did not fail closed");
    dx_data exact;
    dx_iface bounded; bounded.cData = &exact;
    source = stored->second;
    exact.imageDefinitionReactorRetainedBytes = dx_iface::ImageDefinitionCaptureMaxRetainedBytes - charge;
    bounded.addImageDefinitionReactor(source);
    if (exact.imageDefinitionReactorCaptureFailed
        || exact.imageDefinitionReactorRetainedBytes != dx_iface::ImageDefinitionCaptureMaxRetainedBytes)
        return fail("IMAGEDEF_REACTOR exact capture byte allowance refused");
    ++source.handle;
    bounded.addImageDefinitionReactor(source);
    if (!exact.imageDefinitionReactorCaptureFailed || exact.imageDefinitionReactors.size() != 1u)
        return fail("IMAGEDEF_REACTOR byte limit grew retained owners");
    dx_data below;
    bounded.cData = &below;
    below.imageDefinitionReactorRetainedBytes = dx_iface::ImageDefinitionCaptureMaxRetainedBytes - charge + 1u;
    bounded.addImageDefinitionReactor(source);
    if (!below.imageDefinitionReactorCaptureFailed || !below.imageDefinitionReactors.empty())
        return fail("IMAGEDEF_REACTOR one-byte-short allowance admitted a copy");
    dx_data count;
    bounded.cData = &count;
    count.imageDefinitionReactorRetainedRecords = dx_iface::ImageDefinitionCaptureMaxRecords - 1u;
    bounded.addImageDefinitionReactor(source);
    if (count.imageDefinitionReactorCaptureFailed
        || count.imageDefinitionReactorRetainedRecords != dx_iface::ImageDefinitionCaptureMaxRecords)
        return fail("IMAGEDEF_REACTOR exact record allowance refused");
    ++source.handle;
    bounded.addImageDefinitionReactor(source);
    if (!count.imageDefinitionReactorCaptureFailed || count.imageDefinitionReactors.size() != 1u)
        return fail("IMAGEDEF_REACTOR record limit admitted a copy");
    dx_data invalid;
    bounded.cData = &invalid;
    source.handle = 0u;
    bounded.addImageDefinitionReactor(source);
    if (!invalid.imageDefinitionReactorCaptureFailed || !invalid.imageDefinitionReactors.empty())
        return fail("invalid IMAGEDEF_REACTOR identity was retained");
    std::cout << "IMAGEDEF_REACTOR owned/generation/duplicate/byte/count/invalid capture controls pass\n";
    return true;
}
}

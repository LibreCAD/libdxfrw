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
bool dwgTypedSunOutputProfile() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto hasTag = [](const DRW_RawDxfObject& raw, int code,
                           const std::string& value) {
        return std::any_of(raw.groups.begin(), raw.groups.end(),
            [code, &value](const DRW_Variant& group) {
                return group.code() == code && group.c_str() != nullptr
                    && value == group.c_str();
            });
    };
    const auto hasInteger = [](const DRW_RawDxfObject& raw, int code,
                               std::int32_t value) {
        return std::any_of(raw.groups.begin(), raw.groups.end(),
            [code, value](const DRW_Variant& group) {
                return group.code() == code
                    && group.type() == DRW_Variant::INTEGER
                    && group.i_val() == value;
            });
    };
    const auto hasWireGroup = [](const std::string& bytes, bool binary,
                                 std::uint16_t code,
                                 const std::string& value) {
        if (binary) {
            std::string pattern;
            pattern.push_back(static_cast<char>(code & 0xFFu));
            pattern.push_back(static_cast<char>((code >> 8u) & 0xFFu));
            pattern.append(value);
            pattern.push_back('\0');
            return bytes.find(pattern) != std::string::npos;
        }
        std::istringstream input(bytes);
        std::string codeLine;
        std::string valueLine;
        while (std::getline(input, codeLine)
               && std::getline(input, valueLine)) {
            if (!codeLine.empty() && codeLine.back() == '\r')
                codeLine.pop_back();
            if (!valueLine.empty() && valueLine.back() == '\r')
                valueLine.pop_back();
            if (codeLine == std::to_string(code) && valueLine == value)
                return true;
        }
        return false;
    };
    const auto hexHandle = [](std::uint32_t handle) {
        std::ostringstream text;
        text << std::uppercase << std::hex << handle;
        return text.str();
    };

    const DRW::Version targetVersion = DRW::AC1024;
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dwg-typed-sun-"
               + std::to_string(static_cast<unsigned>(targetVersion)) + "-"
               + encoding + "-" + std::to_string(nonce) + ".dxf");
        struct OutputCleanup {
            std::filesystem::path path;
            ~OutputCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{output};

        dx_data data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        dx_iface iface;
        iface.cData = &data;
        iface.currentBlock = data.mBlock;

        DRW_Sun sourceSun;
        sourceSun.handle = 0xA776u;
        sourceSun.parentHandle = 0xA775u;
        sourceSun.m_color = 256u;
        sourceSun.m_colorCmc.present = true;
        sourceSun.m_colorCmc.method = dwgColor::RGB;
        sourceSun.m_color24 = 0x123456;
        iface.addSun(sourceSun);

        DRW_Sun viewportSun;
        viewportSun.handle = 0xA779u;
        viewportSun.parentHandle = 0xA778u;
        viewportSun.m_color = 7u;
        viewportSun.m_colorCmc.present = true;
        viewportSun.m_colorCmc.method = dwgColor::ACI;
        iface.addSun(viewportSun);

        DRW_Sun viewSun;
        viewSun.handle = 0xA77Cu;
        viewSun.parentHandle = 0xA77Bu;
        viewSun.m_color = 8u;
        viewSun.m_colorCmc.present = true;
        viewSun.m_colorCmc.method = dwgColor::ACI;
        iface.addSun(viewSun);

        DRW_Sun dictionarySun;
        dictionarySun.handle = 0xA77Fu;
        dictionarySun.parentHandle = 0xA77Eu;
        dictionarySun.m_color = 9u;
        dictionarySun.m_colorCmc.present = true;
        dictionarySun.m_colorCmc.method = dwgColor::ACI;
        iface.addSun(dictionarySun);

        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xA780u;
        data.namedObjectDictionary.m_entries = {
            {"ACAD_SUN", 0xA77Eu}};
        DRW_Dictionary sunDictionary;
        sunDictionary.handle = 0xA77Eu;
        sunDictionary.parentHandle = data.namedObjectDictionary.handle;
        sunDictionary.hardOwner = 0;
        sunDictionary.cloning = 1;
        sunDictionary.m_entries = {{"360", dictionarySun.handle}};
        iface.addDictionary(sunDictionary);

        DRW_Vport owner;
        owner.handle = 0xA775u;
        owner.name = "SUN_OWNER";
        owner.m_sunHandle = sourceSun.handle;
        iface.addVport(owner);

        DRW_Viewport viewportOwner;
        viewportOwner.handle = 0xA778u;
        viewportOwner.m_sunHandle = viewportSun.handle;
        iface.addViewport(viewportOwner);

        DRW_View viewOwner;
        viewOwner.handle = 0xA77Bu;
        viewOwner.name = "SUN_VIEW_OWNER";
        viewOwner.m_sunHandle = viewSun.handle;
        iface.addView(viewOwner);

        const std::string sentinel = "existing SUN destination survives\n";
        {
            std::ofstream existing(output,
                                   std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not seed typed SUN output destination");
        }
        if (iface.fileExport(output.string(), targetVersion, binary, &data,
                             false, true))
            return fail("typed DWG SUN with unrepresentable RGB CMC was emitted");
        {
            std::ifstream input(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(input)),
                std::istreambuf_iterator<char>());
            if (preserved != sentinel)
                return fail("refused typed DWG SUN replaced the destination");
        }

        const auto viewSunSource = std::find_if(data.suns.begin(),
            data.suns.end(), [&viewSun](const DRW_Sun& sun) {
                return sun.handle == viewSun.handle;
            });
        if (viewSunSource == data.suns.end())
            return fail("typed DWG VIEW SUN source identity was lost");
        const std::uint32_t viewSunOwner = viewSunSource->parentHandle;
        viewSunSource->parentHandle = 0xA77Au;
        if (iface.fileExport(output.string(), targetVersion, binary, &data,
                             false, true))
            return fail("typed DWG VIEW SUN with a mismatched hard owner was emitted");
        {
            std::ifstream input(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(input)),
                std::istreambuf_iterator<char>());
            if (preserved != sentinel)
                return fail("mismatched VIEW SUN owner replaced the destination");
        }
        viewSunSource->parentHandle = viewSunOwner;

        data.suns.front().m_color = 42u;
        data.suns.front().m_color24 = -1;
        data.suns.front().m_colorCmc.method = dwgColor::ACI;
        if (!iface.fileExport(output.string(), targetVersion, binary, &data,
                              false, true))
            return fail("group-63-faithful typed DWG SUN failed export: "
                        + iface.extensionGraphFailureDetail());

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.sourceVersion != targetVersion
            || readback.suns.size() != 4u
            || readback.rawSunObjects.size() != 4u
            || std::count_if(readback.VPorts.begin(), readback.VPorts.end(),
                [](const DRW_Vport& port) { return port.name == "SUN_OWNER"; }) != 1
            || readback.views.size() != 1u)
            return fail("typed DWG SUN failed fresh DXF readback on " + encoding);
        const auto firstSun = std::find_if(readback.suns.begin(),
            readback.suns.end(), [](const DRW_Sun& sun) {
                return sun.m_color == 42u;
            });
        const auto secondSun = std::find_if(readback.suns.begin(),
            readback.suns.end(), [](const DRW_Sun& sun) {
                return sun.m_color == 7u;
            });
        const auto thirdSun = std::find_if(readback.suns.begin(),
            readback.suns.end(), [](const DRW_Sun& sun) {
                return sun.m_color == 8u;
            });
        const auto dictionaryOwnedSun = std::find_if(
            readback.suns.begin(), readback.suns.end(),
            [](const DRW_Sun& sun) { return sun.m_color == 9u; });
        if (firstSun == readback.suns.end()
            || secondSun == readback.suns.end()
            || thirdSun == readback.suns.end()
            || dictionaryOwnedSun == readback.suns.end())
            return fail("typed DWG SUN colors were not all read back on "
                        + encoding);
        const DRW_Sun& emittedSun = *firstSun;
        const DRW_Sun& emittedViewportSun = *secondSun;
        const DRW_Sun& emittedViewSun = *thirdSun;
        const DRW_Sun& emittedDictionarySun = *dictionaryOwnedSun;
        const auto sunRoot = std::find_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_SUN";
            });
        if (!readback.hasNamedObjectDictionary
            || sunRoot == readback.namedObjectDictionary.m_entries.end())
            return fail("ACAD_SUN root dictionary entry did not read back");
        const auto emittedSunDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [&sunRoot](const DRW_Dictionary& dictionary) {
                return dictionary.handle == sunRoot->m_handle;
            });
        if (emittedSunDictionary == readback.dictionaries.end()
            || emittedSunDictionary->parentHandle
                != readback.namedObjectDictionary.handle
            || sunRoot->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || emittedSunDictionary->hardOwner != 0
            || !emittedSunDictionary->hasCompleteDxfEntries()
            || emittedSunDictionary->m_entries.size() != 1u
            || emittedSunDictionary->m_entries.front().m_name != "360"
            || emittedSunDictionary->m_entries.front().m_handle
                != emittedDictionarySun.handle
            || emittedSunDictionary->m_entries.front().m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || emittedDictionarySun.parentHandle
                != emittedSunDictionary->handle)
            return fail("ACAD_SUN/360 dictionary ownership and reciprocal SUN parent did not read back");
        const auto firstRawSun = std::find_if(
            readback.rawSunObjects.begin(), readback.rawSunObjects.end(),
            [&emittedSun](const DRW_RawDxfObject& raw) {
                return raw.handle == emittedSun.handle;
            });
        const auto secondRawSun = std::find_if(
            readback.rawSunObjects.begin(), readback.rawSunObjects.end(),
            [&emittedViewportSun](const DRW_RawDxfObject& raw) {
                return raw.handle == emittedViewportSun.handle;
            });
        const auto thirdRawSun = std::find_if(
            readback.rawSunObjects.begin(), readback.rawSunObjects.end(),
            [&emittedViewSun](const DRW_RawDxfObject& raw) {
                return raw.handle == emittedViewSun.handle;
            });
        const auto dictionaryRawSun = std::find_if(
            readback.rawSunObjects.begin(), readback.rawSunObjects.end(),
            [&emittedDictionarySun](const DRW_RawDxfObject& raw) {
                return raw.handle == emittedDictionarySun.handle;
            });
        if (firstRawSun == readback.rawSunObjects.end()
            || secondRawSun == readback.rawSunObjects.end()
            || thirdRawSun == readback.rawSunObjects.end()
            || dictionaryRawSun == readback.rawSunObjects.end())
            return fail("typed DWG SUN raw carriers did not match typed handles");
        const DRW_RawDxfObject& rawSun = *firstRawSun;
        const DRW_RawDxfObject& rawViewportSun = *secondRawSun;
        const DRW_RawDxfObject& rawViewSun = *thirdRawSun;
        const DRW_RawDxfObject& rawDictionarySun = *dictionaryRawSun;
        const auto ownerIt = std::find_if(readback.VPorts.begin(), readback.VPorts.end(),
            [](const DRW_Vport& port) { return port.name == "SUN_OWNER"; });
        const DRW_Vport& emittedOwner = *ownerIt;
        const auto emittedViewOwner = std::find_if(
            readback.views.begin(), readback.views.end(),
            [](const DRW_View& view) {
                return view.name == "SUN_VIEW_OWNER";
            });
        const DRW_Viewport* emittedViewportOwner = nullptr;
        const auto findViewportOwner = [&emittedViewportOwner](
                const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                const auto* viewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport != nullptr
                    && viewport->m_sunHandle != 0u) {
                    if (emittedViewportOwner != nullptr)
                        return false;
                    emittedViewportOwner = viewport;
                }
            }
            return true;
        };
        if (readback.mBlock == nullptr
            || !findViewportOwner(readback.mBlock->ent))
            return fail("typed DWG VIEWPORT SUN owner is missing or ambiguous");
        for (const dx_ifaceBlock* block : readback.blocks) {
            if (block != nullptr && !findViewportOwner(block->ent))
                return fail("typed DWG VIEWPORT SUN owner is ambiguous");
        }
        if (emittedViewportOwner == nullptr
            || emittedViewOwner == readback.views.end())
            return fail("typed DWG VIEWPORT SUN owner was not read back");
        std::ifstream outputInput(output, std::ios::binary);
        const std::string outputBytes(
            (std::istreambuf_iterator<char>(outputInput)),
            std::istreambuf_iterator<char>());
        const std::size_t sunClassMatches = static_cast<std::size_t>(
            std::count_if(readback.dxfClasses.begin(),
                          readback.dxfClasses.end(),
                [](const DRW_Class& cls) {
                    return cls.recName == "SUN"
                        && cls.className == "AcDbSun"
                        && cls.instanceCount == 4;
                }));
        if (emittedSun.handle == 0u
            || emittedSun.parentHandle != emittedOwner.handle
            || emittedSun.m_color != 42u
            || emittedOwner.m_sunHandle != emittedSun.handle
            || rawSun.handle != emittedSun.handle
            || rawSun.parentHandle != emittedOwner.handle
            || !hasTag(rawSun, 5, hexHandle(emittedSun.handle))
            || !hasWireGroup(outputBytes, binary, 330,
                             hexHandle(emittedOwner.handle))
            || !hasWireGroup(outputBytes, binary, 361,
                             hexHandle(emittedSun.handle))
            || !hasInteger(rawSun, 63, 42)
            || emittedViewportSun.handle == 0u
            || emittedViewportSun.parentHandle != emittedViewportOwner->handle
            || emittedViewportOwner->m_sunHandle != emittedViewportSun.handle
            || rawViewportSun.parentHandle != emittedViewportOwner->handle
            || !hasTag(rawViewportSun, 5,
                       hexHandle(emittedViewportSun.handle))
            || !hasWireGroup(outputBytes, binary, 330,
                             hexHandle(emittedViewportOwner->handle))
            || !hasWireGroup(outputBytes, binary, 361,
                             hexHandle(emittedViewportSun.handle))
            || !hasInteger(rawViewportSun, 63, 7)
            || emittedViewSun.handle == 0u
            || emittedViewSun.parentHandle != emittedViewOwner->handle
            || emittedViewOwner->m_sunHandle != emittedViewSun.handle
            || rawViewSun.parentHandle != emittedViewOwner->handle
            || !hasTag(rawViewSun, 5, hexHandle(emittedViewSun.handle))
            || !hasWireGroup(outputBytes, binary, 361,
                             hexHandle(emittedViewSun.handle))
            || !hasInteger(rawViewSun, 63, 8)
            || rawDictionarySun.parentHandle
                != emittedSunDictionary->handle
            || !hasTag(rawDictionarySun, 5,
                       hexHandle(emittedDictionarySun.handle))
            || !hasWireGroup(outputBytes, binary, 330,
                             hexHandle(emittedSunDictionary->handle))
            || !hasWireGroup(outputBytes, binary, 350,
                             hexHandle(emittedSunDictionary->handle))
            || !hasWireGroup(outputBytes, binary, 350,
                             hexHandle(emittedDictionarySun.handle))
            || !hasInteger(rawDictionarySun, 63, 9)
            || sunClassMatches != 1u) {
            return fail("typed DWG SUN output mismatch on " + encoding
                        + ": sun=" + std::to_string(emittedSun.handle)
                        + "/" + std::to_string(emittedSun.parentHandle)
                        + "/" + std::to_string(emittedSun.m_color)
                        + " owner=" + std::to_string(emittedOwner.handle)
                        + "/" + std::to_string(emittedOwner.m_sunHandle)
                        + " raw=" + std::to_string(rawSun.handle)
                        + "/" + std::to_string(rawSun.parentHandle)
                        + " group5=" + (hasTag(rawSun, 5, "A776")
                            ? "yes" : "no")
                        + " wire330=" + (hasWireGroup(outputBytes, binary,
                              330, hexHandle(emittedOwner.handle))
                            ? "yes" : "no")
                        + " wire361=" + (hasWireGroup(outputBytes, binary,
                              361, hexHandle(emittedSun.handle))
                            ? "yes" : "no")
                        + " group63=" + (hasInteger(rawSun, 63, 42)
                            ? "yes" : "no")
                        + " SUNclasses=" + std::to_string(sunClassMatches));
        }
    }
    return true;
}

bool visualStyleTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_VisualStyle source;
    source.name = "generated-visual-style";
    source.desc = "generated style description";
    source.m_body.strokes = "generated strokes";
    source.m_body.m_encoding.colors[0].name = "generated color name";
    source.m_body.m_encoding.colors[0].bookName = "generated color book";
    std::size_t expectedBytes = sizeof(DRW_VisualStyle)
        + source.name.size() + 1u + source.desc.size() + 1u
        + source.m_body.strokes.size() + 1u
        + 2u * sizeof(void*);
    for (const DRW_VisualStyleColor& color : source.m_body.m_encoding.colors)
        expectedBytes += color.name.size() + 1u
            + color.bookName.size() + 1u;

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addVisualStyle(source);
    if (captured.visualStyleTypedCaptureFailed
        || captured.visualStyles.size() != 1u
        || captured.visualStyleTypedRetainedRecords != 1u
        || captured.visualStyleTypedRetainedBytes != expectedBytes
        || captured.visualStyleImport.typedRetainedRecords != 1u
        || captured.visualStyleImport.typedRetainedBytes != expectedBytes)
        return fail("typed VISUALSTYLE callback copy was not bounded and accounted");

    dx_data exact;
    exact.visualStyleTypedRetainedRecords = kMaxRecords - 1u;
    exact.visualStyleTypedRetainedBytes = kMaxBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addVisualStyle(source);
    if (exact.visualStyleTypedCaptureFailed
        || exact.visualStyleTypedRetainedRecords != kMaxRecords
        || exact.visualStyleTypedRetainedBytes != kMaxBytes
        || exact.visualStyles.size() != 1u)
        return fail("typed VISUALSTYLE exact aggregate limits were not admitted");

    dx_data overRecords;
    overRecords.visualStyleTypedRetainedRecords = kMaxRecords;
    dx_iface overRecordsIface;
    overRecordsIface.cData = &overRecords;
    overRecordsIface.addVisualStyle(source);
    if (!overRecords.visualStyleTypedCaptureFailed
        || !overRecords.visualStyleImport.typedResourceLimitExceeded
        || !overRecords.visualStyleImport.resourceLimitExceeded
        || !overRecords.visualStyles.empty())
        return fail("typed VISUALSTYLE record limit was not classified and refused");

    dx_data overBytes;
    overBytes.visualStyleTypedRetainedBytes = kMaxBytes - expectedBytes + 1u;
    dx_iface overBytesIface;
    overBytesIface.cData = &overBytes;
    overBytesIface.addVisualStyle(source);
    if (!overBytes.visualStyleTypedCaptureFailed
        || !overBytes.visualStyleImport.typedResourceLimitExceeded
        || !overBytes.visualStyles.empty())
        return fail("typed VISUALSTYLE byte overrun was not rejected");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-visual-style-typed-limit-"
           + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed VISUALSTYLE destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    if (overBytesIface.fileExport(output.string(), DRW::AC1027, false,
                                  &overBytes, true)
        || diagnostics.str().find(
            "VISUALSTYLE raw carrier capture incomplete or over budget")
            == std::string::npos)
        return fail("typed VISUALSTYLE refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed VISUALSTYLE capture refusal replaced the destination");

    source.desc = "mutated description";
    source.m_body.strokes = "mutated strokes";
    source.m_body.m_encoding.colors[0].bookName = "mutated book";
    if (captured.visualStyles.front().desc
            != "generated style description"
        || captured.visualStyles.front().m_body.strokes != "generated strokes"
        || captured.visualStyles.front().m_body.m_encoding.colors[0].bookName
            != "generated color book")
        return fail("typed VISUALSTYLE callback did not retain an owned copy");
    return true;
}

bool dictionaryTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxItems = 1000000u;
    constexpr std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_Dictionary source;
    source.name = "generated-dictionary";
    source.handle = 0xA777u;
    source.parentHandle = 0xCu;
    source.reactorHandles.push_back(0xA778u);
    source.m_entries.push_back({"generated-entry-a", 0xA779u});
    source.m_entries.push_back({"generated-entry-b", 0xA77Au});
    const std::size_t oneCopyBytes = sizeof(DRW_Dictionary)
        + source.name.size() + 1u
        + source.reactorHandles.size() * sizeof(std::uint32_t)
        + source.m_entries.size() * sizeof(DRW_Dictionary::Entry)
        + source.m_entries[0].m_name.size() + 1u
        + source.m_entries[1].m_name.size() + 1u;
    const std::size_t listCopyBytes = oneCopyBytes + 2u * sizeof(void*);
    const std::size_t totalBytes = listCopyBytes + oneCopyBytes;
    const std::size_t totalItems = source.m_entries.size() * 2u;

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addDictionary(source);
    if (captured.dictionaryCaptureFailed
        || captured.dictionaryRetainedBytes != listCopyBytes
        || captured.dictionaries.size() != 1u
        || captured.hasNamedObjectDictionary)
        return fail("typed DICTIONARY list-node storage was not charged separately");
    captureIface.addNamedObjectDictionary(source);
    if (captured.dictionaryCaptureFailed || captured.dictionaries.size() != 1u
        || !captured.hasNamedObjectDictionary
        || captured.namedObjectDictionary.m_entries.size() != 2u
        || captured.dictionaryRetainedRecords != 2u
        || captured.dictionaryRetainedEntries != totalItems
        || captured.dictionaryRetainedBytes != totalBytes)
        return fail("typed DICTIONARY callbacks were not bounded and accounted");

    DRW_Dictionary mutated = source;
    mutated.name = "mutated source";
    mutated.m_entries.front().m_name = "mutated entry";
    if (captured.dictionaries.front().name != "generated-dictionary"
        || captured.dictionaries.front().m_entries.front().m_name
            != "generated-entry-a"
        || captured.namedObjectDictionary.m_entries.front().m_name
            != "generated-entry-a")
        return fail("typed DICTIONARY callbacks did not retain owned copies");

    dx_data exact;
    exact.dictionaryRetainedRecords = kMaxRecords - 2u;
    exact.dictionaryRetainedEntries = kMaxItems - totalItems;
    exact.dictionaryRetainedBytes = kMaxBytes - totalBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addDictionary(source);
    exactIface.addNamedObjectDictionary(source);
    if (exact.dictionaryCaptureFailed
        || exact.dictionaryRetainedRecords != kMaxRecords
        || exact.dictionaryRetainedEntries != kMaxItems
        || exact.dictionaryRetainedBytes != kMaxBytes
        || exact.dictionaries.size() != 1u
        || !exact.hasNamedObjectDictionary)
        return fail("typed DICTIONARY exact aggregate limits were not admitted");

    dx_data singletonExact;
    singletonExact.dictionaryRetainedRecords = kMaxRecords - 1u;
    singletonExact.dictionaryRetainedEntries =
        kMaxItems - source.m_entries.size();
    singletonExact.dictionaryRetainedBytes = kMaxBytes - oneCopyBytes;
    dx_iface singletonExactIface;
    singletonExactIface.cData = &singletonExact;
    singletonExactIface.addNamedObjectDictionary(source);
    if (singletonExact.dictionaryCaptureFailed
        || singletonExact.dictionaryRetainedRecords != kMaxRecords
        || singletonExact.dictionaryRetainedEntries != kMaxItems
        || singletonExact.dictionaryRetainedBytes != kMaxBytes
        || !singletonExact.hasNamedObjectDictionary
        || !singletonExact.dictionaries.empty())
        return fail("typed DICTIONARY embedded singleton was overcharged as a list node");

    dx_data records;
    records.dictionaryRetainedRecords = kMaxRecords - 1u;
    dx_iface recordsIface;
    recordsIface.cData = &records;
    recordsIface.addDictionary(source);
    recordsIface.addNamedObjectDictionary(source);
    if (!records.dictionaryCaptureFailed
        || records.dictionaryRetainedRecords != kMaxRecords
        || records.dictionaries.size() != 1u
        || records.hasNamedObjectDictionary)
        return fail("typed DICTIONARY record limit was not sticky and bounded");

    dx_data items;
    items.dictionaryRetainedEntries =
        kMaxItems - source.m_entries.size() + 1u;
    dx_iface itemsIface;
    itemsIface.cData = &items;
    itemsIface.addDictionary(source);
    itemsIface.addNamedObjectDictionary(source);
    if (!items.dictionaryCaptureFailed || !items.dictionaries.empty()
        || items.hasNamedObjectDictionary)
        return fail("typed DICTIONARY entry limit was not sticky and bounded");

    dx_data overBytes;
    overBytes.dictionaryRetainedBytes = kMaxBytes - listCopyBytes + 1u;
    dx_iface overBytesIface;
    overBytesIface.cData = &overBytes;
    overBytesIface.addDictionary(source);
    if (!overBytes.dictionaryCaptureFailed || !overBytes.dictionaries.empty())
        return fail("typed DICTIONARY byte overrun was not rejected");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dictionary-typed-limit-"
           + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed DICTIONARY destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    if (overBytesIface.fileExport(output.string(), DRW::AC1027, false,
                                  &overBytes, true)
        || diagnostics.str().find(
            "DICTIONARY typed callback capture incomplete or over budget")
            == std::string::npos)
        return fail("typed DICTIONARY refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed DICTIONARY capture refusal replaced the destination");
    return true;
}

bool dxfClassTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_Class source;
    source.recName = "GENERATED_CLASS";
    source.className = "GeneratedClass";
    source.appName = "GeneratedApp";
    source.proxyFlag = 498;
    source.instanceCount = 2;
    const std::size_t expectedBytes = sizeof(DRW_Class)
        + source.recName.size() + 1u
        + source.className.size() + 1u
        + source.appName.size() + 1u;

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addDxfClass(source);
    if (captured.dxfClassCaptureFailed || captured.dxfClasses.size() != 1u
        || captured.dxfClassRetainedRecords != 1u
        || captured.dxfClassRetainedBytes != expectedBytes)
        return fail("typed CLASSES callback copy was not bounded and accounted");

    dx_data exact;
    exact.dxfClassRetainedRecords = kMaxRecords - 1u;
    exact.dxfClassRetainedBytes = kMaxBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addDxfClass(source);
    if (exact.dxfClassCaptureFailed
        || exact.dxfClassRetainedRecords != kMaxRecords
        || exact.dxfClassRetainedBytes != kMaxBytes
        || exact.dxfClasses.size() != 1u)
        return fail("typed CLASSES exact aggregate limits were not admitted");

    dx_data overRecords;
    overRecords.dxfClassRetainedRecords = kMaxRecords;
    dx_iface overRecordsIface;
    overRecordsIface.cData = &overRecords;
    overRecordsIface.addDxfClass(source);
    overRecordsIface.addDxfClass(source);
    if (!overRecords.dxfClassCaptureFailed || !overRecords.dxfClasses.empty()
        || overRecords.dxfClassRetainedRecords != kMaxRecords)
        return fail("typed CLASSES record limit was not sticky and bounded");

    dx_data overBytes;
    overBytes.dxfClassRetainedBytes = kMaxBytes - expectedBytes + 1u;
    dx_iface overBytesIface;
    overBytesIface.cData = &overBytes;
    overBytesIface.addDxfClass(source);
    if (!overBytes.dxfClassCaptureFailed || !overBytes.dxfClasses.empty())
        return fail("typed CLASSES byte overrun was not rejected");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-classes-typed-limit-"
           + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create typed CLASSES destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    if (overBytesIface.fileExport(output.string(), DRW::AC1027, false,
                                  &overBytes, true)
        || diagnostics.str().find(
            "CLASSES typed callback capture incomplete or over budget")
            == std::string::npos)
        return fail("typed CLASSES refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed CLASSES capture refusal replaced the destination");
    source.recName = "MUTATED_CLASS";
    source.className = "MutatedClass";
    if (captured.dxfClasses.front().recName != "GENERATED_CLASS"
        || captured.dxfClasses.front().className != "GeneratedClass")
        return fail("typed CLASSES callback did not retain an owned copy");
    return true;
}

bool basicTableTypedCaptureLimitsFailClosed() {
    constexpr std::size_t kMaxRecords = 100000u;
    constexpr std::size_t kMaxItems = 1000000u;
    constexpr std::size_t kMaxBytes = DRW::kMaxDxfBinaryPayloadBytes;
    DRW_AppId appId;
    appId.name = "generated-appid";
    DRW_Layer layer;
    layer.name = "generated-layer";
    layer.lineType = "generated-line-type";
    layer.colorName = "generated-layer-color";
    layer.handlePlotS = "A782";
    layer.handleMaterialS = "A783";
    DRW_View view;
    view.name = "generated-view";
    view.m_ambientColorName = "generated-view-color";
    view.reactorHandles.push_back(0xA781u);
    DRW_UCS ucs;
    ucs.name = "generated-ucs";
    ucs.orthographicOptions.push_back({1, DRW_Coord(1.0, 2.0, 3.0)});
    ucs.orthographicOptions.push_back({2, DRW_Coord(4.0, 5.0, 6.0)});
    DRW_Vport vport;
    vport.name = "generated-vport";
    vport.ambientColorName = "generated-vport-color";
    DRW_Textstyle textStyle;
    textStyle.name = "generated-style";
    textStyle.font = "generated-font.ttf";
    textStyle.bigFont = "generated-bigfont.shx";
    DRW_LType lineType;
    lineType.name = "generated-ltype";
    lineType.desc = "generated line type";
    lineType.path = {0.5, -0.25};
    lineType.segments.resize(2u);
    lineType.segments[0].length = 0.5;
    lineType.segments[1].length = -0.25;
    lineType.segments[1].text = "generated segment text";
    lineType.shapeHandles.push_back(0xA786u);
    DRW_Layout layout;
    layout.name = "generated-layout";
    layout.pageSetupName = "generated-page-setup";
    layout.printerConfig = "generated-printer.pc3";
    layout.paperSize = "generated-paper-size";
    layout.plotViewName = "generated-plot-view";
    layout.currentStyleSheet = "generated-style.ctb";
    layout.viewportCount = 2;
    layout.viewportHandles = {0xA787u, 0xA788u};
    DRW_Block_Record blockRecord;
    blockRecord.name = "generated-block-record";
    blockRecord.xrefPath = "generated-xref.dwg";
    blockRecord.description = "generated block description";
    blockRecord.previewData = {0x10u, 0x20u, 0x30u};
    blockRecord.insertCount = 2u;
    blockRecord.insertHandles = {0xA789u, 0xA78Au};
    DRW_Dimstyle dimStyle;
    dimStyle.name = "generated-dimstyle";
    dimStyle.dimpost = "generated-dimpost";
    dimStyle.dimapost = "generated-dimapost";
    dimStyle.dimblk = "generated-dimblk";
    dimStyle.dimblk1 = "generated-dimblk1";
    dimStyle.dimblk2 = "generated-dimblk2";
    dimStyle.dimtxsty = "generated-dimtxsty";
    dimStyle.dimldrblk = "generated-dimldrblk";
    dimStyle.dimaltmzs = "generated-dimaltmzs";
    dimStyle.dimmzs = "generated-dimmzs";
    dimStyle.add("CUSTOM_TEXT", 1, "generated dimstyle variable");
    dimStyle.add("CUSTOM_NUMBER", 40, 12.5);
    dimStyle.vars.emplace("CUSTOM_BINARY", new DRW_Variant(310,
        std::vector<std::uint8_t>{0x11u, 0x22u, 0x33u}));

    constexpr std::size_t basicTableListNodeLinkBytes =
        2u * sizeof(void*);
    const std::size_t appIdBytes = sizeof(DRW_AppId)
        + appId.name.size() + 1u + basicTableListNodeLinkBytes;
    const std::size_t layerBytes = sizeof(DRW_Layer)
        + layer.name.size() + 1u
        + layer.lineType.size() + 1u
        + layer.colorName.size() + 1u
        + layer.colorDwgName().size() + 1u
        + layer.colorDwgBookName().size() + 1u
        + layer.handlePlotS.size() + 1u
        + layer.handleMaterialS.size() + 1u
        + basicTableListNodeLinkBytes;
    const std::size_t viewBytes = sizeof(DRW_View)
        + view.name.size() + 1u
        + view.reactorHandles.size() * sizeof(std::uint32_t)
        + view.m_ambientColorName.size() + 1u
        + view.ambientColorDwgCmc().colorName.size() + 1u
        + view.ambientColorDwgCmc().bookName.size() + 1u
        + basicTableListNodeLinkBytes;
    const std::size_t ucsBytes = sizeof(DRW_UCS)
        + ucs.name.size() + 1u
        + ucs.orthographicOptions.size() * sizeof(DRW_UCSOrthoPoint)
        + basicTableListNodeLinkBytes;
    const std::size_t vportBytes = sizeof(DRW_Vport)
        + vport.name.size() + 1u
        + vport.ambientColorName.size() + 1u
        + vport.ambientColorDwgCmc().colorName.size() + 1u
        + vport.ambientColorDwgCmc().bookName.size() + 1u
        + basicTableListNodeLinkBytes;
    const std::size_t textStyleBytes = sizeof(DRW_Textstyle)
        + textStyle.name.size() + 1u
        + textStyle.font.size() + 1u
        + textStyle.bigFont.size() + 1u
        + basicTableListNodeLinkBytes;
    const std::size_t lineTypeBytes = sizeof(DRW_LType)
        + lineType.name.size() + 1u
        + lineType.desc.size() + 1u
        + lineType.path.size() * sizeof(double)
        + lineType.segments.size() * sizeof(DRW_LTypeSegment)
        + lineType.shapeHandles.size() * sizeof(std::uint32_t)
        + basicTableListNodeLinkBytes;
    std::size_t lineTypeTextBytes = 0u;
    for (const DRW_LTypeSegment& segment : lineType.segments)
        lineTypeTextBytes += segment.text.size() + 1u;
    const std::size_t layoutBytes = sizeof(DRW_Layout)
        + layout.name.size() + 1u
        + layout.pageSetupName.size() + 1u
        + layout.printerConfig.size() + 1u
        + layout.paperSize.size() + 1u
        + layout.plotViewName.size() + 1u
        + layout.currentStyleSheet.size() + 1u
        + layout.viewportHandles.size() * sizeof(std::uint32_t)
        + basicTableListNodeLinkBytes;
    const std::size_t blockRecordBytes = sizeof(DRW_Block_Record)
        + blockRecord.name.size() + 1u
        + blockRecord.xrefPath.size() + 1u
        + blockRecord.description.size() + 1u
        + blockRecord.previewData.size() * sizeof(std::uint8_t)
        + blockRecord.insertHandles.size() * sizeof(std::uint32_t)
        + basicTableListNodeLinkBytes;
    std::size_t dimStyleBytes = sizeof(DRW_Dimstyle)
        + dimStyle.name.size() + 1u
        + dimStyle.dimpost.size() + 1u
        + dimStyle.dimapost.size() + 1u
        + dimStyle.dimblk.size() + 1u
        + dimStyle.dimblk1.size() + 1u
        + dimStyle.dimblk2.size() + 1u
        + dimStyle.dimtxsty.size() + 1u
        + dimStyle.dimldrblk.size() + 1u
        + dimStyle.dimaltmzs.size() + 1u
        + dimStyle.dimmzs.size() + 1u
        + dimStyle.vars.size()
            * (sizeof(std::pair<const std::string, DRW_Variant*>)
                + 3u * sizeof(void*))
        + basicTableListNodeLinkBytes;
    for (const auto& entry : dimStyle.vars) {
        dimStyleBytes += entry.first.size() + 1u + sizeof(DRW_Variant);
        // These fresh variants own two strings, with no saved layer/CMC
        // metadata; include their terminators for every active union tag.
        if (entry.second != nullptr)
            dimStyleBytes += 2u;
        if (entry.second != nullptr
            && entry.second->type() == DRW_Variant::STRING) {
            dimStyleBytes += entry.second->content.s->size();
        } else if (entry.second != nullptr
                   && entry.second->type() == DRW_Variant::BINARY) {
            dimStyleBytes += entry.second->binary()->size();
        }
    }
    const std::size_t totalBytes = appIdBytes + layerBytes + viewBytes
        + ucsBytes + vportBytes + textStyleBytes + lineTypeBytes
        + lineTypeTextBytes + layoutBytes + blockRecordBytes;
    const std::size_t completeBytes = totalBytes + dimStyleBytes;
    const std::size_t lineTypeItems = lineType.path.size()
        + lineType.segments.size() + lineType.shapeHandles.size();
    const std::size_t totalItems = ucs.orthographicOptions.size()
        + lineTypeItems + layout.viewportHandles.size()
        + blockRecord.previewData.size() + blockRecord.insertHandles.size()
        + dimStyle.vars.size();

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addAppId(appId);
    captureIface.addLayer(layer);
    captureIface.addView(view);
    captureIface.addUCS(ucs);
    captureIface.addVport(vport);
    captureIface.addTextStyle(textStyle);
    captureIface.addLType(lineType);
    captureIface.addLayout(layout);
    captureIface.addBlockRecord(blockRecord);
    captureIface.addDimStyle(dimStyle);
    if (captured.basicTableCaptureFailed
        || captured.appIds.size() != 1u || captured.views.size() != 1u
        || captured.layers.size() != 1u || captured.ucsList.size() != 1u
        || captured.VPorts.size() != 1u
        || captured.textStyles.size() != 1u || captured.lineTypes.size() != 1u
        || captured.layouts.size() != 1u
        || captured.blockRecords.size() != 1u
        || captured.dimStyles.size() != 1u
        || captured.basicTableRetainedRecords != 10u
        || captured.basicTableRetainedItems != totalItems
        || captured.basicTableRetainedBytes != completeBytes)
        return fail(std::string(
            "typed APPID/BLOCK_RECORD/DIMSTYLE/LAYER/LTYPE/LAYOUT/VIEW/UCS/VPORT/STYLE callbacks were not bounded and accounted: records=")
            + std::to_string(captured.basicTableRetainedRecords)
            + " items=" + std::to_string(captured.basicTableRetainedItems)
            + " bytes=" + std::to_string(captured.basicTableRetainedBytes)
            + " expectedItems=" + std::to_string(totalItems)
            + " expectedBytes=" + std::to_string(completeBytes)
            + " layoutCount=" + std::to_string(captured.layouts.size()));

    dx_data exact;
    exact.basicTableRetainedRecords = kMaxRecords - 10u;
    exact.basicTableRetainedItems = kMaxItems - totalItems;
    exact.basicTableRetainedBytes = kMaxBytes - completeBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addAppId(appId);
    exactIface.addLayer(layer);
    exactIface.addView(view);
    exactIface.addUCS(ucs);
    exactIface.addVport(vport);
    exactIface.addTextStyle(textStyle);
    exactIface.addLType(lineType);
    exactIface.addLayout(layout);
    exactIface.addBlockRecord(blockRecord);
    exactIface.addDimStyle(dimStyle);
    if (exact.basicTableCaptureFailed
        || exact.basicTableRetainedRecords != kMaxRecords
        || exact.basicTableRetainedItems != kMaxItems
        || exact.basicTableRetainedBytes != kMaxBytes
        || exact.appIds.size() != 1u || exact.layers.size() != 1u
        || exact.views.size() != 1u
        || exact.ucsList.size() != 1u || exact.VPorts.size() != 1u
        || exact.textStyles.size() != 1u || exact.lineTypes.size() != 1u
        || exact.layouts.size() != 1u || exact.blockRecords.size() != 1u
        || exact.dimStyles.size() != 1u)
        return fail("typed APPID/BLOCK_RECORD/DIMSTYLE/LAYER/LTYPE/LAYOUT/VIEW/UCS/VPORT/STYLE exact aggregate limits were not admitted");

    dx_data overRecords;
    overRecords.basicTableRetainedRecords = kMaxRecords - 9u;
    dx_iface overRecordsIface;
    overRecordsIface.cData = &overRecords;
    overRecordsIface.addAppId(appId);
    overRecordsIface.addLayer(layer);
    overRecordsIface.addView(view);
    overRecordsIface.addUCS(ucs);
    overRecordsIface.addVport(vport);
    overRecordsIface.addTextStyle(textStyle);
    overRecordsIface.addLType(lineType);
    overRecordsIface.addLayout(layout);
    overRecordsIface.addBlockRecord(blockRecord);
    overRecordsIface.addDimStyle(dimStyle);
    if (!overRecords.basicTableCaptureFailed
        || overRecords.basicTableRetainedRecords != kMaxRecords
        || overRecords.appIds.size() != 1u || overRecords.views.size() != 1u
        || overRecords.layers.size() != 1u
        || overRecords.ucsList.size() != 1u || overRecords.VPorts.size() != 1u
        || overRecords.textStyles.size() != 1u
        || overRecords.lineTypes.size() != 1u || overRecords.layouts.size() != 1u
        || overRecords.blockRecords.size() != 1u
        || !overRecords.dimStyles.empty())
        return fail("typed APPID/BLOCK_RECORD/DIMSTYLE/LAYER/LTYPE/LAYOUT/VIEW/UCS/VPORT/STYLE record limit was not sticky and bounded");

    dx_data overItems;
    overItems.basicTableRetainedItems = kMaxItems - lineTypeItems + 1u;
    dx_iface overItemsIface;
    overItemsIface.cData = &overItems;
    overItemsIface.addLType(lineType);
    if (!overItems.basicTableCaptureFailed || !overItems.lineTypes.empty())
        return fail("typed LTYPE dynamic-array aggregate limit was not enforced");

    DRW_UCS tooManyOptions;
    tooManyOptions.orthographicOptions.resize(
        DRW_UCS::kMaxOrthographicOptions + 1u);
    dx_data parserCap;
    dx_iface parserCapIface;
    parserCapIface.cData = &parserCap;
    parserCapIface.addUCS(tooManyOptions);
    if (!parserCap.basicTableCaptureFailed || !parserCap.ucsList.empty())
        return fail("typed UCS capture exceeded its parser-side per-record option cap");

    DRW_Layout tooManyViewports;
    tooManyViewports.viewportHandles.resize(
        DRW_Layout::kMaxViewportCount + 1u);
    dx_data layoutParserCap;
    dx_iface layoutParserCapIface;
    layoutParserCapIface.cData = &layoutParserCap;
    layoutParserCapIface.addLayout(tooManyViewports);
    if (!layoutParserCap.basicTableCaptureFailed
        || !layoutParserCap.layouts.empty())
        return fail("typed LAYOUT capture exceeded its parser-side per-record viewport cap");

    dx_data overBytes;
    overBytes.basicTableRetainedBytes = kMaxBytes - appIdBytes + 1u;
    dx_iface overBytesIface;
    overBytesIface.cData = &overBytes;
    overBytesIface.addAppId(appId);
    if (!overBytes.basicTableCaptureFailed || !overBytes.appIds.empty())
        return fail("typed APPID/BLOCK_RECORD/DIMSTYLE/LAYER/LTYPE/LAYOUT/VIEW/UCS/VPORT/STYLE byte overrun was not rejected");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output = std::filesystem::temp_directory_path()
        / ("libdxfrw-basic-table-typed-limit-" + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{output};
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing << sentinel;
        if (!existing)
            return fail("could not create basic-table destination sentinel");
    }
    std::ostringstream diagnostics;
    struct CerrRestore {
        std::streambuf* previous;
        explicit CerrRestore(std::streambuf* replacement)
            : previous(std::cerr.rdbuf(replacement)) {}
        ~CerrRestore() { std::cerr.rdbuf(previous); }
    } cerrRestore(diagnostics.rdbuf());
    const bool exportSucceeded = overBytesIface.fileExport(
        output.string(), DRW::AC1027, false, &overBytes, true);
    const std::string exportDiagnostics = diagnostics.str();
    std::cerr.rdbuf(cerrRestore.previous);
    if (exportSucceeded
        || exportDiagnostics.find(
            "APPID/BLOCK_RECORD/DIMSTYLE/LAYER/LTYPE/LAYOUT/VIEW/UCS/VPORT/STYLE typed callback capture incomplete or over budget")
            == std::string::npos)
        return fail("typed basic-table refusal did not stop at export preflight");
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved{
        std::istreambuf_iterator<char>(preservedInput),
        std::istreambuf_iterator<char>()};
    if (preserved != sentinel)
        return fail("typed basic-table capture refusal replaced the destination");

    view.m_ambientColorName = "mutated-view-color";
    layer.lineType = "mutated-line-type";
    layer.colorName = "mutated-layer-color";
    layer.handlePlotS = "A784";
    layer.handleMaterialS = "A785";
    ucs.orthographicOptions.front().point.x = 99.0;
    vport.ambientColorName = "mutated-vport-color";
    textStyle.font = "mutated-font.ttf";
    textStyle.bigFont = "mutated-bigfont.shx";
    lineType.desc = "mutated line type";
    lineType.path.front() = 99.0;
    lineType.segments.back().text = "mutated segment text";
    layout.name = "mutated-layout";
    layout.pageSetupName = "mutated-page-setup";
    layout.viewportHandles.front() = 0xA789u;
    blockRecord.xrefPath = "mutated-xref.dwg";
    blockRecord.previewData.front() = 0xFFu;
    blockRecord.insertHandles.front() = 0xA78Bu;
    dimStyle.dimpost = "mutated-dimpost";
    dimStyle.add("CUSTOM_TEXT", 1, "mutated dimstyle variable");
    dimStyle.vars["CUSTOM_BINARY"]->addBinary(310,
        std::vector<std::uint8_t>{0xFFu});
    const DRW_Variant* capturedDimstyleText =
        captured.dimStyles.front().get("CUSTOM_TEXT");
    const DRW_Variant* capturedDimstyleBinary =
        captured.dimStyles.front().get("CUSTOM_BINARY");
    if (captured.views.front().m_ambientColorName != "generated-view-color"
        || captured.layers.front().lineType != "generated-line-type"
        || captured.layers.front().colorName != "generated-layer-color"
        || captured.layers.front().handlePlotS != "A782"
        || captured.layers.front().handleMaterialS != "A783"
        || captured.ucsList.front().orthographicOptions.front().point.x != 1.0
        || captured.VPorts.front().ambientColorName != "generated-vport-color"
        || captured.textStyles.front().font != "generated-font.ttf"
        || captured.textStyles.front().bigFont != "generated-bigfont.shx"
        || captured.lineTypes.front().desc != "generated line type"
        || captured.lineTypes.front().path.front() != 0.5
        || captured.lineTypes.front().segments.back().text
            != "generated segment text"
        || captured.layouts.front().name != "generated-layout"
        || captured.layouts.front().pageSetupName != "generated-page-setup"
        || captured.layouts.front().viewportHandles.front() != 0xA787u
        || captured.blockRecords.front().xrefPath != "generated-xref.dwg"
        || captured.blockRecords.front().previewData.front() != 0x10u
        || captured.blockRecords.front().insertHandles.front() != 0xA789u
        || captured.dimStyles.front().dimpost != "generated-dimpost"
        || capturedDimstyleText == nullptr
        || capturedDimstyleText->c_str() == nullptr
        || std::string(capturedDimstyleText->c_str())
            != "generated dimstyle variable"
        || capturedDimstyleBinary == nullptr
        || capturedDimstyleBinary->binary() == nullptr
        || *capturedDimstyleBinary->binary()
            != std::vector<std::uint8_t>{0x11u, 0x22u, 0x33u})
        return fail("typed basic-table callbacks did not retain owned copies");
    return true;
}

bool retainPlotSettingsCallbackAndFailClosed() {
    struct OutputCleanup {
        std::filesystem::path path;
        ~OutputCleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nACAD_PLOTSETTINGS\n350\n1E\n"
        "0\nDICTIONARY\n5\n1E\n330\nC\n100\nAcDbDictionary\n"
        "280\n1\n281\n1\n3\nGENERATED_SETUP\n350\nA720\n"
        "3\nSECOND_SETUP\n350\n1F\n"
        "0\nPLOTSETTINGS\n5\nA720\n330\n1E\n"
        "100\nAcDbObject\n100\nAcDbPlotSettings\n"
        "1\nGENERATED_SETUP\n2\nDWG To PDF.pc3\n4\nISO_A4\n"
        "40\n1.25\n41\n2.5\n44\n210.0\n45\n297.0\n"
        "70\n3\n72\n1\n73\n0\n74\n5\n"
        "0\nPLOTSETTINGS\n5\n1F\n330\n1E\n"
        "100\nAcDbObject\n100\nAcDbPlotSettings\n"
        "1\nSECOND_SETUP\n2\nDWG To PDF.pc3\n4\nISO_A4\n"
        "40\n0.5\n41\n0.75\n44\n210.0\n45\n297.0\n"
        "70\n5\n72\n1\n73\n0\n74\n5\n"
        "0\nENDSEC\n0\nEOF\n";
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    std::string input = drawing;
    dxfRW reader("generated-plotsettings-adapter-control");
    if (!reader.readAscii(&iface, true, input))
        return fail("could not parse generated standalone PLOTSETTINGS control; error="
            + std::to_string(static_cast<int>(reader.getError())));
    data.sourceFormat = dx_source_format::DXF;
    if (data.plotSettings.size() != 2u || !data.hasNamedObjectDictionary
        || data.namedObjectDictionary.handle != 0xCu
        || data.namedObjectDictionary.m_entries.size() != 1u
        || data.namedObjectDictionary.m_entries.front().m_name
            != "ACAD_PLOTSETTINGS"
        || data.namedObjectDictionary.m_entries.front().m_handle != 0x1Eu)
        return fail("standalone PLOTSETTINGS callbacks or root edge were not retained");
    const DRW_PlotSettings retained = data.plotSettings.front();
    const auto findPlotDictionary = [&data]() -> DRW_Dictionary* {
        for (DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle == 0x1Eu)
                return &dictionary;
        }
        return nullptr;
    };
    DRW_Dictionary* sourcePlotDictionary = findPlotDictionary();
    if (sourcePlotDictionary == nullptr
        || sourcePlotDictionary->parentHandle != 0xCu
        || sourcePlotDictionary->m_entries.size() != 2u
        || retained.handle != 0xA720u || retained.parentHandle != 0x1Eu
        || retained.pageSetupName != "GENERATED_SETUP"
        || retained.printerConfig != "DWG To PDF.pc3"
        || retained.paperSize != "ISO_A4" || retained.marginLeft != 1.25
        || retained.marginBottom != 2.5 || retained.paperWidth != 210.0
        || retained.paperHeight != 297.0 || retained.plotLayoutFlags != 3
        || retained.paperUnits != 1 || retained.plotRotation != 0
        || retained.plotType != 5)
        return fail("standalone PLOTSETTINGS callback lost parsed fields or owner graph");

    const DRW_Dictionary originalRoot = data.namedObjectDictionary;
    const DRW_Dictionary originalPlotDictionary = *sourcePlotDictionary;
    const std::list<DRW_PlotSettings> originalSettings = data.plotSettings;
    const auto restoreSource = [&]() {
        data.namedObjectDictionary = originalRoot;
        DRW_Dictionary* dictionary = findPlotDictionary();
        if (dictionary == nullptr)
            return false;
        *dictionary = originalPlotDictionary;
        data.plotSettings = originalSettings;
        return true;
    };

    for (const bool binary : {false, true}) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-plotsettings-graph-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        OutputCleanup cleanup{output};
        const auto verifyOutput = [&]() {
            dx_data exported;
            dx_iface exportedIface;
            if (!exportedIface.fileImport(output.string(), &exported, false))
                return fail("could not parse PLOTSETTINGS graph output");
            const auto root = std::find_if(
                exported.namedObjectDictionary.m_entries.begin(),
                exported.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_PLOTSETTINGS";
                });
            if (!exported.hasNamedObjectDictionary
                || root == exported.namedObjectDictionary.m_entries.end())
                return fail("PLOTSETTINGS NOD edge was not emitted");
            const auto dictionary = std::find_if(
                exported.dictionaries.begin(), exported.dictionaries.end(),
                [root, &exported](const DRW_Dictionary& value) {
                    return value.handle == root->m_handle
                        && value.parentHandle
                            == exported.namedObjectDictionary.handle;
                });
            if (dictionary == exported.dictionaries.end()
                || dictionary->handle == 0x1Eu
                || dictionary->m_entries.size() != 2u
                || exported.plotSettings.size() != 2u)
                return fail("PLOTSETTINGS dictionary owner or entries did not round-trip");
            for (const DRW_Dictionary::Entry& entry : dictionary->m_entries) {
                const auto settings = std::find_if(
                    exported.plotSettings.begin(), exported.plotSettings.end(),
                    [&entry](const DRW_PlotSettings& value) {
                        return value.handle == entry.m_handle;
                    });
                if (settings == exported.plotSettings.end()
                    || settings->parentHandle != dictionary->handle
                    || settings->pageSetupName != entry.m_name
                    || settings->shadePlotHandle.ref != 0)
                    return fail("PLOTSETTINGS page-setup key/owner/identity did not round-trip");
                if (entry.m_name == "SECOND_SETUP"
                    && settings->handle == 0x1Fu)
                    return fail("fixed-handle collision was not remapped for PLOTSETTINGS");
            }
            const auto first = std::find_if(
                exported.plotSettings.begin(), exported.plotSettings.end(),
                [](const DRW_PlotSettings& value) {
                    return value.pageSetupName == "GENERATED_SETUP";
                });
            if (first == exported.plotSettings.end()
                || first->printerConfig != "DWG To PDF.pc3"
                || first->paperSize != "ISO_A4" || first->marginLeft != 1.25
                || first->marginBottom != 2.5 || first->paperWidth != 210.0
                || first->paperHeight != 297.0 || first->plotLayoutFlags != 3
                || first->paperUnits != 1 || first->plotRotation != 0
                || first->plotType != 5)
                return fail("PLOTSETTINGS typed fields did not round-trip");
            return true;
        };
        if (!iface.fileExport(output.string(), DRW::AC1027, binary, &data,
                              false)
            || !verifyOutput())
            return fail("qualified standalone PLOTSETTINGS graph did not export");

        const auto rejectPreservingAndRetry = [&](const char* label) {
            const std::string sentinel = std::string(label)
                + " destination sentinel\n";
            {
                std::ofstream existing(
                    output, std::ios::binary | std::ios::trunc);
                existing << sentinel;
                if (!existing)
                    return fail("could not create PLOTSETTINGS destination sentinel");
            }
            if (iface.fileExport(output.string(), DRW::AC1027, binary, &data,
                                 false))
                return fail(std::string("unsupported PLOTSETTINGS graph accepted: ")
                            + label);
            {
                std::ifstream preservedInput(output, std::ios::binary);
                const std::string preserved{
                    std::istreambuf_iterator<char>(preservedInput),
                    std::istreambuf_iterator<char>()};
                if (preserved != sentinel)
                    return fail(std::string("rejected PLOTSETTINGS case replaced destination: ")
                                + label);
            }
            if (!restoreSource()
                || !iface.fileExport(output.string(), DRW::AC1027, binary,
                                     &data, false)
                || !verifyOutput())
                return fail(std::string("PLOTSETTINGS same-adapter retry failed after: ")
                            + label);
            return true;
        };

        data.namedObjectDictionary.m_entries.clear();
        if (!rejectPreservingAndRetry("missing-root"))
            return false;
        data.namedObjectDictionary.m_entries.push_back(
            originalRoot.m_entries.front());
        data.namedObjectDictionary.m_entries.push_back(
            originalRoot.m_entries.front());
        if (!rejectPreservingAndRetry("duplicate-root"))
            return false;
        auto settings = data.plotSettings.begin();
        settings->parentHandle = 0xCu;
        if (!rejectPreservingAndRetry("wrong-owner"))
            return false;
        settings = data.plotSettings.begin();
        settings->shadePlotHandle.ref = 0x1234u;
        if (!rejectPreservingAndRetry("unresolved-shade-handle"))
            return false;
        DRW_Dictionary* plotDictionary = findPlotDictionary();
        if (plotDictionary == nullptr)
            return fail("PLOTSETTINGS dictionary disappeared during controls");
        plotDictionary->m_entries.front().m_name = "WRONG_SETUP_NAME";
        if (!rejectPreservingAndRetry("dictionary-key-mismatch"))
            return false;
        plotDictionary = findPlotDictionary();
        plotDictionary->m_entries.back().m_handle =
            plotDictionary->m_entries.front().m_handle;
        if (!rejectPreservingAndRetry("duplicate-target"))
            return false;
    }
    return true;
}

bool retainRenderSettingsCallbackAndFailClosed() {
  struct OutputCleanup {
    std::filesystem::path path;
    ~OutputCleanup() {
      std::error_code ignored;
      std::filesystem::remove(path, ignored);
    }
  };

  const auto nonce =
      std::chrono::steady_clock::now().time_since_epoch().count();
  const std::string drawingTemplate =
      "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
      "0\nENDSEC\n"
      "0\nSECTION\n2\nOBJECTS\n"
      "0\nDICTIONARY\n5\nC\n330\n0\n100\nAcDbDictionary\n"
      "280\n1\n281\n1\n3\nACAD_RENDER_PLOT_SETTINGS\n350\n1E\n"
      "3\nACAD_PLOTSETTINGS\n350\n1F\n"
      "0\nDICTIONARY\n5\n1E\n330\nC\n100\nAcDbDictionary\n"
      "280\n1\n281\n1\n3\nGENERATED_PRESET\n350\n1C\n"
      "0\nDICTIONARY\n5\n1F\n330\nC\n100\nAcDbDictionary\n"
      "280\n1\n281\n1\n3\nGENERATED_PAGE_SETUP\n350\n1D\n"
      "0\nRAPIDRTRENDERSETTINGS\n5\n1C\n330\n1E\n"
      "100\nAcDbObject\n100\nAcDbRenderSettings\n"
      "90\n1\n1\nGENERATED_PRESET\n"
      "290\n1\n290\n1\n290\n0\n290\n1\n"
      "1\n\n1\ngenerated render preset\n90\n3\n290\n1\n"
      "100\nAcDbRapidRTRenderSettings\n90\n2\n70\n1\n70\n2\n"
      "40\n5.0\n40\n5.0\n"
      "0\nPLOTSETTINGS\n5\n1D\n330\n1F\n"
      "100\nAcDbObject\n100\nAcDbPlotSettings\n"
      "1\nGENERATED_PAGE_SETUP\n2\nDWG To PDF.pc3\n4\nISO_A4\n"
      "76\n5\n333\n1C\n"
      "0\nENDSEC\n0\nEOF\n";

  struct RenderFamily {
    const char *recordName;
    const char *subclassName;
    DRW_RenderSettings::Kind kind;
  };
  const std::array<RenderFamily, 2> renderFamilies{
      {{"RAPIDRTRENDERSETTINGS", "AcDbRapidRTRenderSettings",
        DRW_RenderSettings::RapidRT},
       {"MENTALRAYRENDERSETTINGS", "AcDbMentalRayRenderSettings",
        DRW_RenderSettings::MentalRay}}};
  const auto replaceOnce = [](std::string &value, const std::string &before,
                              const std::string &after) {
    const std::size_t position = value.find(before);
    if (position == std::string::npos)
      return false;
    value.replace(position, before.size(), after);
    return true;
  };
  for (const RenderFamily &family : renderFamilies) {
    std::string drawing = drawingTemplate;
    if (!replaceOnce(drawing, "RAPIDRTRENDERSETTINGS", family.recordName) ||
        !replaceOnce(drawing, "AcDbRapidRTRenderSettings", family.subclassName))
      return fail(
          "could not construct generated RenderSettings family control");
    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    std::string input = drawing;
    dxfRW reader("generated-render-settings-adapter-control");
    if (!reader.readAscii(&iface, true, input))
      return fail("could not parse generated RenderSettings control; error=" +
                  std::to_string(static_cast<int>(reader.getError())));
    data.sourceFormat = dx_source_format::DXF;
    data.sourceVersion = DRW::AC1027;
    if (data.renderSettings.size() != 1u ||
        data.rawRenderSettingsObjects.size() != 1u ||
        data.plotSettings.size() != 1u)
      return fail(
          "RenderSettings/PLOTSETTINGS typed/raw callbacks were not retained");
    const DRW_RenderSettings &retained = data.renderSettings.front();
    const DRW_RawDxfObject &raw = data.rawRenderSettingsObjects.front();
    if (retained.handle != 0x1Cu || retained.parentHandle != 0x1Eu ||
        retained.m_kind != family.kind || retained.m_classVersion != 1 ||
        retained.m_name != "GENERATED_PRESET" ||
        retained.m_bools.size() != 5u || retained.m_bools[0] != true ||
        retained.m_bools[1] != true || retained.m_bools[2] != false ||
        retained.m_bools[3] != true || retained.m_bools[4] != true ||
        raw.name != family.recordName || raw.handle != retained.handle ||
        raw.parentHandle != retained.parentHandle || raw.groups.size() < 15u ||
        data.plotSettings.front().shadePlotMode != 5 ||
        data.plotSettings.front().shadePlotHandle.ref != retained.handle)
      return fail("RenderSettings/PLOTSETTINGS callback lost type, identity, "
                  "or raw DXF carrier");

    const std::list<DRW_RenderSettings> originalSettings = data.renderSettings;
    const std::list<DRW_RawDxfObject> originalRawSettings =
        data.rawRenderSettingsObjects;
    const std::list<DRW_PlotSettings> originalPlotSettings = data.plotSettings;
    const std::list<DRW_Dictionary> originalDictionaries = data.dictionaries;
    const DRW_Dictionary originalNamedObjectDictionary =
        data.namedObjectDictionary;
    const auto restoreSource = [&]() {
      data.renderSettings = originalSettings;
      data.rawRenderSettingsObjects = originalRawSettings;
      data.plotSettings = originalPlotSettings;
      data.dictionaries = originalDictionaries;
      data.namedObjectDictionary = originalNamedObjectDictionary;
      data.hasNamedObjectDictionary = true;
      data.sourceFormat = dx_source_format::DXF;
      data.sourceVersion = DRW::AC1027;
    };
    for (const bool binary : {false, true}) {
      restoreSource();
      const std::filesystem::path output =
          std::filesystem::temp_directory_path() /
          ("libdxfrw-render-settings-fail-closed-" + std::to_string(nonce) +
           (family.kind == DRW_RenderSettings::RapidRT ? "-rapidrt"
                                                       : "-mentalray") +
           (binary ? "-binary.dxf" : "-ascii.dxf"));
      OutputCleanup cleanup{output};
      const std::string sentinel =
          "existing RenderSettings destination must survive\n";
      const auto exportAndVerify = [&]() {
        if (!iface.fileExport(output.string(), DRW::AC1027, binary, &data,
                              true))
          return fail("rooted same-version RenderPreset graph did not export");
        dx_data readback;
        dx_iface readIface;
        if (!readIface.fileImport(output.string(), &readback, false) ||
            readback.plotSettings.size() != 1u ||
            readback.renderSettings.size() != 1u ||
            readback.rawRenderSettingsObjects.size() != 1u ||
            !readback.hasNamedObjectDictionary)
          return fail(
              "RenderPreset graph did not re-open with typed/raw carriers");
        const DRW_PlotSettings &emittedPlot = readback.plotSettings.front();
        const DRW_RenderSettings &emittedRender =
            readback.renderSettings.front();
        const DRW_RawDxfObject &emittedRaw =
            readback.rawRenderSettingsObjects.front();
        if (emittedPlot.shadePlotMode != 5 ||
            emittedPlot.shadePlotHandle.ref == 0 ||
            emittedPlot.shadePlotHandle.ref == 0x1Cu ||
            emittedPlot.shadePlotHandle.ref != emittedRender.handle ||
            emittedRender.handle != emittedRaw.handle ||
            emittedRender.handle == 0x1Cu ||
            emittedRender.parentHandle != emittedRaw.parentHandle ||
            emittedRender.m_kind != family.kind ||
            emittedRender.m_name != "GENERATED_PRESET")
          return fail("RenderPreset reference or identity did not follow "
                      "handle remapping");
        std::uint32_t renderDictionaryHandle = 0;
        std::size_t renderRootMatches = 0;
        for (const DRW_Dictionary::Entry &entry :
             readback.namedObjectDictionary.m_entries) {
          if (entry.m_name == "ACAD_RENDER_PLOT_SETTINGS") {
            renderDictionaryHandle = entry.m_handle;
            ++renderRootMatches;
          }
        }
        const auto renderDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [renderDictionaryHandle](const DRW_Dictionary &dictionary) {
              return dictionary.handle == renderDictionaryHandle;
            });
        if (renderRootMatches != 1u || renderDictionaryHandle == 0 ||
            renderDictionary == readback.dictionaries.end() ||
            renderDictionary->parentHandle !=
                readback.namedObjectDictionary.handle ||
            renderDictionary->m_entries.size() != 1u ||
            renderDictionary->m_entries.front().m_name != "GENERATED_PRESET" ||
            renderDictionary->m_entries.front().m_handle !=
                emittedRender.handle ||
            emittedRender.parentHandle != renderDictionaryHandle ||
            emittedRaw.parentHandle != renderDictionaryHandle)
          return fail("RenderPreset NOD/dictionary/key/owner closure changed "
                      "on readback");
        std::uint32_t plotDictionaryHandle = 0;
        std::size_t plotRootMatches = 0;
        for (const DRW_Dictionary::Entry &entry :
             readback.namedObjectDictionary.m_entries) {
          if (entry.m_name == "ACAD_PLOTSETTINGS") {
            plotDictionaryHandle = entry.m_handle;
            ++plotRootMatches;
          }
        }
        const auto plotDictionary = std::find_if(
            readback.dictionaries.begin(), readback.dictionaries.end(),
            [plotDictionaryHandle](const DRW_Dictionary &dictionary) {
              return dictionary.handle == plotDictionaryHandle;
            });
        if (plotRootMatches != 1u || plotDictionaryHandle == 0u ||
            plotDictionary == readback.dictionaries.end() ||
            plotDictionary->parentHandle !=
                readback.namedObjectDictionary.handle ||
            std::count_if(plotDictionary->m_entries.begin(),
                          plotDictionary->m_entries.end(),
                [&emittedPlot](const DRW_Dictionary::Entry &entry) {
                  return entry.m_handle == emittedPlot.handle;
                }) != 1u ||
            emittedPlot.parentHandle != plotDictionaryHandle)
          return fail("RenderPreset graph lost the rooted PlotSettings owner edge");

        std::vector<std::pair<std::string, std::string>> objectRecordOrder;
        if (!readDxfObjectsRecordOrder(output, binary, objectRecordOrder) ||
            objectRecordOrder.empty() ||
            objectRecordOrder.front().first != "DICTIONARY" ||
            objectRecordOrder.front().second !=
                std::to_string(readback.namedObjectDictionary.handle) ||
            readback.namedObjectDictionary.parentHandle != 0u)
          return fail("RenderPreset output did not emit the actual NOD first");
        std::set<std::string> emittedRenderPresetObjectHandles;
        for (const auto &record : objectRecordOrder) {
          if (record.second.empty() ||
              !emittedRenderPresetObjectHandles.insert(record.second).second)
            return fail("RenderPreset output has a missing or duplicate OBJECTS handle");
        }
        const auto objectRecordIndex = [&objectRecordOrder](
            const char *recordName, std::uint32_t handle) {
          const std::string expectedHandle = std::to_string(handle);
          const auto found = std::find_if(
              objectRecordOrder.begin(), objectRecordOrder.end(),
              [&recordName, &expectedHandle](const auto &record) {
                return record.first == recordName &&
                    record.second == expectedHandle;
              });
          return found == objectRecordOrder.end()
              ? objectRecordOrder.size()
              : static_cast<std::size_t>(std::distance(
                    objectRecordOrder.begin(), found));
        };
        const std::size_t namedObjectsIndex = objectRecordIndex(
            "DICTIONARY", readback.namedObjectDictionary.handle);
        const std::size_t renderDictionaryIndex = objectRecordIndex(
            "DICTIONARY", renderDictionaryHandle);
        const std::size_t plotDictionaryIndex = objectRecordIndex(
            "DICTIONARY", plotDictionaryHandle);
        const std::size_t renderRecordIndex = objectRecordIndex(
            family.recordName, emittedRender.handle);
        const std::size_t plotRecordIndex = objectRecordIndex(
            "PLOTSETTINGS", emittedPlot.handle);
        if (namedObjectsIndex != 0u ||
            renderDictionaryIndex == objectRecordOrder.size() ||
            plotDictionaryIndex == objectRecordOrder.size() ||
            renderRecordIndex == objectRecordOrder.size() ||
            plotRecordIndex == objectRecordOrder.size() ||
            renderDictionaryIndex >= renderRecordIndex ||
            plotDictionaryIndex >= plotRecordIndex)
          return fail("RenderPreset owner dictionaries were not emitted before their records");
        return true;
      };
      if (!exportAndVerify())
        return false;

      const auto rejectedPreservingAndRetried = [&](const char *label,
                                                    const auto &mutate) {
        {
          std::ofstream existing(output, std::ios::binary | std::ios::trunc);
          existing << sentinel;
          if (!existing)
            return fail("could not create RenderPreset destination sentinel");
        }
        mutate();
        if (iface.fileExport(output.string(), DRW::AC1027, binary, &data,
                             false))
          return fail(std::string("invalid RenderPreset graph accepted: ") +
                      label);
        {
          std::ifstream preservedInput(output, std::ios::binary);
          const std::string preserved{
              std::istreambuf_iterator<char>(preservedInput),
              std::istreambuf_iterator<char>()};
          if (preserved != sentinel)
            return fail(
                std::string(
                    "rejected RenderPreset case replaced destination: ") +
                label);
        }
        restoreSource();
        if (!exportAndVerify())
          return fail(
              std::string("same-adapter RenderPreset retry failed after: ") +
              label);
        return true;
      };
      if (!rejectedPreservingAndRetried(
              "wrong-root",
              [&]() {
                data.namedObjectDictionary.m_entries.front().m_name =
                    family.kind == DRW_RenderSettings::RapidRT
                        ? "ACAD_RENDER_SETTINGS" : "ACAD_RENDER_RAPIDRT_SETTINGS";
              }) ||
          !rejectedPreservingAndRetried(
              "duplicate-render-settings-root",
              [&]() {
                const auto renderRoot = std::find_if(
                    originalNamedObjectDictionary.m_entries.begin(),
                    originalNamedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry &entry) {
                      return entry.m_name == "ACAD_RENDER_PLOT_SETTINGS";
                    });
                if (renderRoot ==
                    originalNamedObjectDictionary.m_entries.end())
                  return;
                data.namedObjectDictionary.m_entries.push_back(*renderRoot);
              }) ||
          !rejectedPreservingAndRetried(
              "render-settings-dictionary-root-alias",
              [&]() {
                const auto renderRoot = std::find_if(
                    originalNamedObjectDictionary.m_entries.begin(),
                    originalNamedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry &entry) {
                      return entry.m_name == "ACAD_RENDER_PLOT_SETTINGS";
                    });
                if (renderRoot ==
                    originalNamedObjectDictionary.m_entries.end())
                  return;
                DRW_Dictionary::Entry alias = *renderRoot;
                alias.m_name = "ACAD_RENDER_PLOT_SETTINGS_ALIAS";
                data.namedObjectDictionary.m_entries.push_back(
                    std::move(alias));
              }) ||
          !rejectedPreservingAndRetried(
              "wrong-owner",
              [&]() { data.renderSettings.front().parentHandle = 0x1Fu; }) ||
          !rejectedPreservingAndRetried(
              "dictionary-key-mismatch",
              [&]() {
                data.dictionaries.front().m_entries.front().m_name =
                    "WRONG_PRESET_NAME";
              }) ||
          !rejectedPreservingAndRetried(
              "wrong-record-family",
              [&]() {
                data.renderSettings.front().m_kind =
                    family.kind == DRW_RenderSettings::RapidRT
                        ? DRW_RenderSettings::MentalRay
                        : DRW_RenderSettings::RapidRT;
              }) ||
          !rejectedPreservingAndRetried(
              "dangling-code-333",
              [&]() {
                data.plotSettings.front().shadePlotHandle.ref = 0xF00u;
              }) ||
          !rejectedPreservingAndRetried("target-version-mismatch", [&]() {
            data.rawRenderSettingsObjects.front().m_version = DRW::AC1024;
          }))
        return false;
    }
  }
  return true;
}
}

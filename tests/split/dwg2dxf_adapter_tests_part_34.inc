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
bool physicalMLineStyleSourceProbe(
        const std::filesystem::path& sourcePath,
        bool sameVersionOutput = false,
        const std::filesystem::path& retainedOutputDirectory = {}) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || (data.sourceVersion != DRW::AC1018
            && data.sourceVersion != DRW::AC1021
            && data.sourceVersion != DRW::AC1027)
        || data.mLineStyles.size() != 1u
        || !data.hasNamedObjectDictionary)
        return fail("physical MLINESTYLE source inventory is outside the admitted AC1021/AC1027 profile");
    const bool ac1027Profile = data.sourceVersion == DRW::AC1027;
    const bool ac1018Profile = data.sourceVersion == DRW::AC1018;
    const DRW::Version targetVersion = ac1018Profile ? DRW::AC1018
        : ac1027Profile ? DRW::AC1027
        : sameVersionOutput ? DRW::AC1021 : DRW::AC1024;
    const DRW_MLineStyle& style = data.mLineStyles.front();
    const auto dictionaryByHandle = [&data](std::uint32_t handle)
            -> const DRW_Dictionary* {
        const DRW_Dictionary* result = nullptr;
        for (const DRW_Dictionary& candidate : data.dictionaries) {
            if (candidate.handle != handle)
                continue;
            if (result != nullptr)
                return nullptr;
            result = &candidate;
        }
        return result;
    };
    const DRW_Dictionary* owner = dictionaryByHandle(style.parentHandle);
    const DRW_Dictionary* extension = dictionaryByHandle(style.xDictHandle);
    const DRW_UnsupportedObject* frame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, style.handle);
    const auto nodEntry = std::find_if(
        data.namedObjectDictionary.m_entries.begin(),
        data.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLINESTYLE";
        });
    std::cout << "MLINESTYLE handle=0x" << std::hex << style.handle
              << " owner=0x" << style.parentHandle
              << " xdict=0x" << style.xDictHandle << std::dec
              << " name=" << style.name << " description=" << style.description
              << " flags=" << style.flags << " fill=" << style.fillColor
              << " xdictFlag="
              << static_cast<unsigned>(style.extensionDictionaryFlag())
              << " fillMethod=" << static_cast<unsigned>(style.fillColorMethod)
              << " start=" << style.startAngle << " end=" << style.endAngle
              << " reactors=";
    for (const std::uint32_t handle : style.reactorHandles)
        std::cout << "0x" << std::hex << handle << ',' << std::dec;
    std::cout << " ownerEntries=" << (owner == nullptr ? 0u : owner->m_entries.size())
              << " extensionEntries="
              << (extension == nullptr ? 0u : extension->m_entries.size())
              << " rawResources=" << data.rawNamedResourceObjects.size()
              << " namedResourceRetained="
              << data.namedResourceTypedRetainedRecords
              << " mlineRetained=" << data.mLineStyleRetainedRecords
              << " nodMLineStyleTarget="
              << (nodEntry == data.namedObjectDictionary.m_entries.end()
                      ? 0u : nodEntry->m_handle)
              << " sourceFrame=" << (frame != nullptr);
    if (owner != nullptr) {
        std::cout << " ownerParent=0x" << std::hex << owner->parentHandle
                  << " ownerReactors=";
        for (const std::uint32_t handle : owner->reactorHandles)
            std::cout << "0x" << handle << ',';
        std::cout << std::dec;
        for (const DRW_Dictionary::Entry& entry : owner->m_entries)
            std::cout << " ownerKey=" << entry.m_name << "->0x"
                      << std::hex << entry.m_handle << std::dec;
    }
    if (extension != nullptr) {
        std::cout << " extensionParent=0x" << std::hex
                  << extension->parentHandle << " extensionReactors=";
        for (const std::uint32_t handle : extension->reactorHandles)
            std::cout << "0x" << handle << ',';
        std::cout << std::dec;
        for (const DRW_Dictionary::Entry& entry : extension->m_entries)
            std::cout << " extensionKey=" << entry.m_name << "->0x"
                      << std::hex << entry.m_handle << std::dec;
    }
    std::cout << '\n';
    for (std::size_t index = 0u; index < style.elements.size(); ++index) {
        const DRW_MLineElement& element = style.elements[index];
        std::cout << "element=" << index << " offset=" << element.offset
                  << " color=" << element.color << " method="
                  << static_cast<unsigned>(element.colorMethod)
                  << " linetypeIndex=" << element.linetypeIndex
                  << " linetypeHandle=0x" << std::hex
                  << element.linetypeHandle << std::dec
                  << " linetype=" << element.linetype << '\n';
    }
    if (frame != nullptr)
        std::cout << "frameType=" << frame->m_objectType
                  << " frameOwner=0x" << std::hex << frame->m_parentHandle
                  << " frameXdict=0x" << frame->m_xDictHandle << std::dec
                  << " frameReactors=" << frame->m_reactorHandles.size()
                  << " linkEvidence="
                  << static_cast<unsigned>(frame->m_commonLinkEvidence) << '\n';
    const std::filesystem::path outputPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-ac1021-mline-style-probe-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count())
           + ".dxf");
    dx_iface exporter;
    std::ostringstream diagnostic;
    bool exported = false;
    {
        struct Redirect {
            std::streambuf* old;
            ~Redirect() { std::cerr.rdbuf(old); }
        } redirect{std::cerr.rdbuf(diagnostic.rdbuf())};
        exported = exporter.fileExport(
            outputPath.string(), targetVersion, false, &data, true, true,
            dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::AllowPartial);
    }
    const bool qualified =
        DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
            data, data.importGeneration, style.handle);
    std::error_code cleanupError;
    std::filesystem::remove(outputPath, cleanupError);
    std::cout << "wholePartialOutput=" << exported
              << " mlineStyleQualified=" << qualified
              << " outputDiagnostic=" << diagnostic.str() << '\n';
    dx_data selected;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            selectPhysicalMLineStyleGraph(data, selected))
        return fail("physical MLINESTYLE source graph could not be projected");
    for (const bool binary : {false, true}) {
        const auto nonce = std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        const std::filesystem::path selectedPath =
            (retainedOutputDirectory.empty()
                ? std::filesystem::temp_directory_path()
                : retainedOutputDirectory)
            / ("libdxfrw-mline-style-selected-" + nonce
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            bool remove{true};
            ~Cleanup() {
                if (remove) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } selectedCleanup{selectedPath, retainedOutputDirectory.empty()};
        dx_iface selectedWriter;
        const std::string sentinel =
            "preserve physical AC1021 MLINESTYLE destination\n";
        {
            std::ofstream existing(selectedPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
            return fail("could not seed physical MLINESTYLE destination");
        }
        const std::uint16_t originalFillIndex =
            selected.mLineStyles.front().fillColorDwgIndex;
        selected.mLineStyles.front().fillColorDwgIndex = 1u;
        std::ostringstream selectedDiagnostic;
        bool selectedOutput = false;
        {
            struct Redirect {
                std::streambuf* old;
                ~Redirect() { std::cerr.rdbuf(old); }
            } redirect{std::cerr.rdbuf(selectedDiagnostic.rdbuf())};
            selectedOutput = selectedWriter.fileExport(
                selectedPath.string(), targetVersion, binary, &selected,
                true, true,
                ac1027Profile
                    ? dx_dxfSourceTextPolicy::RequireValidSource
                    : dx_dxfSourceTextPolicy::Compatible,
                ac1027Profile
                    ? DRW::DxfTextWritePolicy::RequireLossless
                    : DRW::DxfTextWritePolicy::Compatible,
                ac1027Profile
                    ? dx_dxfProxyGraphicsPolicy::FailIfNotPreserved
                    : dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        }
        std::ifstream rejectedInput(selectedPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(rejectedInput), {}};
        selected.mLineStyles.front().fillColorDwgIndex = originalFillIndex;
        if (selectedOutput || preserved != sentinel)
            return fail("physical AC1021 MLINESTYLE mutation did not refuse atomically");
        selectedDiagnostic.str("");
        selectedDiagnostic.clear();
        {
            struct Redirect {
                std::streambuf* old;
                ~Redirect() { std::cerr.rdbuf(old); }
            } redirect{std::cerr.rdbuf(selectedDiagnostic.rdbuf())};
            selectedOutput = selectedWriter.fileExport(
                selectedPath.string(), targetVersion, binary, &selected,
                true, true,
                ac1027Profile
                    ? dx_dxfSourceTextPolicy::RequireValidSource
                    : dx_dxfSourceTextPolicy::Compatible,
                ac1027Profile
                    ? DRW::DxfTextWritePolicy::RequireLossless
                    : DRW::DxfTextWritePolicy::Compatible,
                ac1027Profile
                    ? dx_dxfProxyGraphicsPolicy::FailIfNotPreserved
                    : dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        }
        const bool selectedQualified =
            DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                selected, selected.importGeneration, style.handle);
        if (!selectedOutput || !selectedQualified) {
            std::cerr << selectedDiagnostic.str();
            return fail("physical MLINESTYLE selected output failed: "
                + selectedWriter.extensionGraphFailureDetail());
        }
        dx_iface outputReader;
        dx_data output;
        const bool read = outputReader.fileImport(
            selectedPath.string(), &output, false);
        const auto outputOwner = std::find_if(
            output.dictionaries.begin(), output.dictionaries.end(),
            [&style](const DRW_Dictionary& dictionary) {
                return dictionary.handle == style.parentHandle;
            });
        const std::size_t rootEdges = static_cast<std::size_t>(
            std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [&style](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLINESTYLE"
                        && entry.m_handle == style.parentHandle;
                }));
        const std::size_t rootNameEdges = static_cast<std::size_t>(
            std::count_if(
                output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLINESTYLE";
                }));
        const std::size_t outputOwnerMatches = static_cast<std::size_t>(
            std::count_if(output.dictionaries.begin(), output.dictionaries.end(),
                [&style](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == style.parentHandle;
                }));
        const std::size_t styleEdges = outputOwner == output.dictionaries.end()
            ? 0u : static_cast<std::size_t>(std::count_if(
                outputOwner->m_entries.begin(), outputOwner->m_entries.end(),
                [&style](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "Standard"
                        && entry.m_handle == style.handle;
                }));
        if (!read || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != targetVersion
            || output.mLineStyles.size() != 1u
            || output.mLineStyles.front().name != style.name
            || output.mLineStyles.front().elements.size() != 2u
            || output.mLineStyles.front().flags != style.flags
            || output.mLineStyles.front().fillColor != style.fillColor
            || output.mLineStyles.front().description != style.description
            || output.mLineStyles.front().startAngle != style.startAngle
            || output.mLineStyles.front().endAngle != style.endAngle
            || output.mLineStyles.front().handle != style.handle
            || output.mLineStyles.front().xDictHandle != 0u
            || output.mLineStyles.front().elements[0].offset
                != style.elements[0].offset
            || output.mLineStyles.front().elements[1].offset
                != style.elements[1].offset
            || output.mLineStyles.front().elements[0].color
                != style.elements[0].color
            || output.mLineStyles.front().elements[1].color
                != style.elements[1].color
            || output.mLineStyles.front().elements[0].linetype != "BYLAYER"
            || output.mLineStyles.front().elements[1].linetype != "BYLAYER"
            || output.mLineStyles.front().parentHandle != style.parentHandle
            || output.mLineStyles.front().reactorHandles
                != std::vector<std::uint32_t>{style.parentHandle}
            || outputOwner == output.dictionaries.end()
            || outputOwner->parentHandle != output.namedObjectDictionary.handle
            || outputOwner->cloning != owner->cloning
            || outputOwner->hardOwner != owner->hardOwner
            || outputOwner->m_entries.size() != 1u
            || outputOwner->reactorHandles
                != std::vector<std::uint32_t>{output.namedObjectDictionary.handle}
            || outputOwnerMatches != 1u || rootEdges != 1u
            || rootNameEdges != 1u || styleEdges != 1u) {
            std::cerr << "MLINESTYLE readback diagnostic: read=" << read
                      << " format=" << static_cast<int>(output.sourceFormat)
                      << " version=" << static_cast<int>(output.sourceVersion)
                      << " styles=" << output.mLineStyles.size()
                      << " NOD=" << output.namedObjectDictionary.m_entries.size();
            if (!output.mLineStyles.empty())
                std::cerr << " name=" << output.mLineStyles.front().name
                          << " elements="
                          << output.mLineStyles.front().elements.size()
                          << " handle=" << output.mLineStyles.front().handle
                          << " parent="
                          << output.mLineStyles.front().parentHandle;
            for (const DRW_Dictionary::Entry& entry :
                     output.namedObjectDictionary.m_entries)
                std::cerr << " NOD-entry=" << entry.m_name << "->"
                          << entry.m_handle;
            std::cerr << " rootEdges=" << rootEdges
                      << " rootNames=" << rootNameEdges
                      << " ownerMatches=" << outputOwnerMatches
                      << " styleReactors="
                      << (output.mLineStyles.empty() ? 0u
                          : output.mLineStyles.front().reactorHandles.size())
                      << " styleReactorCount="
                      << (output.mLineStyles.empty() ? 0
                          : output.mLineStyles.front().reactorCount());
            if (outputOwner != output.dictionaries.end()) {
                std::cerr << " ownerParent=" << outputOwner->parentHandle
                          << " nod=" << output.namedObjectDictionary.handle
                          << " ownerEntries=" << outputOwner->m_entries.size()
                          << " ownerCloning=" << outputOwner->cloning
                          << '/' << owner->cloning
                          << " ownerHard=" << outputOwner->hardOwner
                          << '/' << owner->hardOwner
                          << " ownerReactors="
                          << outputOwner->reactorHandles.size();
            }
            std::cerr << '\n';
            return fail("physical MLINESTYLE selected output readback changed the exact graph");
        }
        std::cout << "Physical "
                  << (ac1018Profile ? "AC1018"
                      : ac1027Profile ? "AC1027" : "AC1021")
                  << " MLINESTYLE "
                  << (binary ? "Binary" : "ASCII")
                  << " selected output/readback passed with source-frame qualification.\n";
        if (!retainedOutputDirectory.empty())
            std::cout << "retainedOutput=" << selectedPath.string() << '\n';
    }
    return true;
}

bool physicalAc1018MLineSourceProbe(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data data;
    if (!reader.fileImport(sourcePath.string(), &data, false)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1018)
        return fail("physical MLINE source is outside the AC1018 profile");

    std::vector<const DRW_MLine*> mlines;
    const dx_ifaceBlock* mlineContainer = nullptr;
    const auto collect = [&mlines, &mlineContainer](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return;
        for (const DRW_Entity* entity : block->ent) {
            if (entity != nullptr && entity->eType == DRW::MLINE) {
                const auto* mline = dynamic_cast<const DRW_MLine*>(entity);
                if (mline != nullptr) {
                    mlines.push_back(mline);
                    mlineContainer = block;
                }
            }
        }
    };
    collect(data.mBlock);
    for (const dx_ifaceBlock* block : data.blocks)
        collect(block);
    if (mlines.size() != 1u || mlines.front()->handle != 0x1BDu
        || mlines.front()->styleHandle != 0x18u
        || mlines.front()->numLines != 2u || mlines.front()->numVerts != 6u
        || mlines.front()->vertlist.size() != 6u
        || data.mLineStyles.size() != 1u
        || data.mLineStyles.front().handle != 0x18u
        || data.mLineStyles.front().name != "STANDARD"
        || data.mLineStyles.front().elements.size() != 2u)
        return fail("physical AC1018 MLINE source identity or style binding changed");

    const DRW_MLine& mline = *mlines.front();
    const auto point = [](std::ostream& out, const DRW_Coord& value) {
        out << '[' << value.x << ',' << value.y << ',' << value.z << ']';
    };
    std::cout << std::setprecision(17)
              << "{\"schema\":\"libdxfrw.ac1018-mline-source-probe.v1\","
              << "\"version\":\"AC1018\",\"mlineCount\":1,\"mline\":{"
              << "\"handle\":" << mline.handle
              << ",\"owner\":" << mline.parentHandle
              << ",\"containerHandle\":"
              << (mlineContainer == nullptr ? 0u : mlineContainer->handle)
              << ",\"containerName\":\""
              << (mlineContainer == nullptr ? std::string{} : mlineContainer->name)
              << "\""
              << ",\"layer\":\"" << mline.layer << "\""
              << ",\"styleHandle\":" << mline.styleHandle
              << ",\"scale\":" << mline.scale
              << ",\"justification\":"
              << static_cast<unsigned>(mline.justification)
              << ",\"basePoint\":";
    point(std::cout, mline.basePoint);
    std::cout << ",\"extrusion\":";
    point(std::cout, mline.extPoint);
    std::cout << ",\"flags\":" << mline.openClosed
              << ",\"numLines\":" << static_cast<unsigned>(mline.numLines)
              << ",\"vertices\":[";
    for (std::size_t vertexIndex = 0u;
         vertexIndex < mline.vertlist.size(); ++vertexIndex) {
        if (vertexIndex != 0u)
            std::cout << ',';
        const DRW_MLineVertex& vertex = mline.vertlist[vertexIndex];
        std::cout << "{\"position\":";
        point(std::cout, vertex.position);
        std::cout << ",\"vertexDirection\":";
        point(std::cout, vertex.vertexDir);
        std::cout << ",\"miterDirection\":";
        point(std::cout, vertex.miterDir);
        std::cout << ",\"lines\":[";
        for (std::size_t lineIndex = 0u;
             lineIndex < vertex.segParms.size(); ++lineIndex) {
            if (lineIndex != 0u)
                std::cout << ',';
            std::cout << "{\"segmentParameters\":[";
            for (std::size_t parameter = 0u;
                 parameter < vertex.segParms[lineIndex].size(); ++parameter) {
                if (parameter != 0u)
                    std::cout << ',';
                std::cout << vertex.segParms[lineIndex][parameter];
            }
            std::cout << "],\"areaFillParameters\":[";
            for (std::size_t parameter = 0u;
                 parameter < vertex.areaFillParms[lineIndex].size(); ++parameter) {
                if (parameter != 0u)
                    std::cout << ',';
                std::cout << vertex.areaFillParms[lineIndex][parameter];
            }
            std::cout << "]}";
        }
        std::cout << "]}";
    }
    const DRW_MLineStyle& style = data.mLineStyles.front();
    std::cout << "]},\"style\":{\"handle\":" << style.handle
              << ",\"owner\":" << style.parentHandle
              << ",\"name\":\"" << style.name << "\",\"flags\":"
              << style.flags << ",\"fillColor\":" << style.fillColor
              << ",\"startAngle\":" << style.startAngle
              << ",\"endAngle\":" << style.endAngle
              << ",\"elements\":[";
    for (std::size_t index = 0u; index < style.elements.size(); ++index) {
        if (index != 0u)
            std::cout << ',';
        const DRW_MLineElement& element = style.elements[index];
        std::cout << "{\"offset\":" << element.offset
                  << ",\"color\":" << element.color
                  << ",\"linetypeIndex\":" << element.linetypeIndex
                  << '}';
    }
    std::cout << "]}}\n";
    return true;
}

bool physicalAc1018MLineSelectedOutput(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& outputDirectory) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018
        || source.mLineStyles.size() != 1u)
        return fail("physical AC1018 MLINE source or style is outside the selected profile");

    const DRW_MLine* sourceMline = nullptr;
    const auto findMline = [&sourceMline](const dx_ifaceBlock* block) {
        if (block == nullptr)
            return;
        for (const DRW_Entity* entity : block->ent) {
            if (entity == nullptr || entity->eType != DRW::MLINE)
                continue;
            const auto* candidate = dynamic_cast<const DRW_MLine*>(entity);
            if (candidate == nullptr || sourceMline != nullptr) {
                sourceMline = nullptr;
                return;
            }
            sourceMline = candidate;
        }
    };
    findMline(source.mBlock);
    if (sourceMline == nullptr || sourceMline->handle != 0x1BDu
        || sourceMline->styleHandle != source.mLineStyles.front().handle
        || sourceMline->styleHandle != 0x18u
        || sourceMline->numLines != 2u || sourceMline->numVerts != 6u
        || sourceMline->vertlist.size() != 6u)
        return fail("physical AC1018 model-space MLINE source identity changed");
    const DRW_MLineStyle& sourceStyle = source.mLineStyles.front();
    if (sourceStyle.fillColor != 256
        || sourceStyle.fillColorMethod != 0xC0u
        || sourceStyle.fillColor24 != -1
        || sourceStyle.elements.size() != 2u
        || std::any_of(sourceStyle.elements.cbegin(),
                       sourceStyle.elements.cend(),
            [](const DRW_MLineElement& element) {
                return element.color != 256 || element.colorMethod != 0xC0u
                    || element.color24 != -1
                    || element.linetypeIndex != 32767;
            }))
        return fail("physical AC1018 MLINESTYLE is not the expected BYLAYER color profile");
    for (const dx_ifaceBlock* block : source.blocks) {
        if (block == nullptr)
            continue;
        for (const DRW_Entity* entity : block->ent)
            if (entity != nullptr && entity->eType == DRW::MLINE)
                return fail("physical AC1018 source has an MLINE outside model space");
    }

    dx_data selected;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            selectPhysicalMLineStyleGraph(source, selected))
        return fail("physical AC1018 MLINESTYLE dependency graph could not be selected");
    std::unique_ptr<DRW_MLine> selectedOwner(new DRW_MLine(*sourceMline));
    DRW_MLine* selectedMline = selectedOwner.get();
    selected.mBlock->ent.push_back(selectedMline);
    selectedOwner.release();
    std::error_code directoryError;
    std::filesystem::create_directories(outputDirectory, directoryError);
    if (directoryError)
        return fail("could not create physical AC1018 MLINE output directory");

    const auto close = [](double lhs, double rhs) {
        return std::isfinite(lhs) && std::isfinite(rhs)
            && std::fabs(lhs - rhs)
                <= 1e-11 * std::max({1.0, std::fabs(lhs), std::fabs(rhs)});
    };
    const auto pointEqual = [&close](const DRW_Coord& lhs,
                                     const DRW_Coord& rhs) {
        return close(lhs.x, rhs.x) && close(lhs.y, rhs.y)
            && close(lhs.z, rhs.z);
    };
    const auto geometryEqual = [&close, &pointEqual](const DRW_MLine& lhs,
                                                      const DRW_MLine& rhs) {
        if (!close(lhs.scale, rhs.scale)
            || lhs.justification != rhs.justification
            || !pointEqual(lhs.basePoint, rhs.basePoint)
            || !pointEqual(lhs.extPoint, rhs.extPoint)
            || lhs.openClosed != rhs.openClosed
            || lhs.numLines != rhs.numLines || lhs.numVerts != rhs.numVerts
            || lhs.vertlist.size() != rhs.vertlist.size())
            return false;
        for (std::size_t vertex = 0u; vertex < lhs.vertlist.size(); ++vertex) {
            const DRW_MLineVertex& a = lhs.vertlist[vertex];
            const DRW_MLineVertex& b = rhs.vertlist[vertex];
            if (!pointEqual(a.position, b.position)
                || !pointEqual(a.vertexDir, b.vertexDir)
                || !pointEqual(a.miterDir, b.miterDir)
                || a.segParms.size() != b.segParms.size()
                || a.areaFillParms.size() != b.areaFillParms.size())
                return false;
            for (std::size_t line = 0u; line < a.segParms.size(); ++line) {
                if (a.segParms[line].size() != b.segParms[line].size()
                    || a.areaFillParms[line].size() != b.areaFillParms[line].size())
                    return false;
                for (std::size_t index = 0u;
                     index < a.segParms[line].size(); ++index)
                    if (!close(a.segParms[line][index], b.segParms[line][index]))
                        return false;
                for (std::size_t index = 0u;
                     index < a.areaFillParms[line].size(); ++index)
                    if (!close(a.areaFillParms[line][index], b.areaFillParms[line][index]))
                        return false;
            }
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        const std::filesystem::path outputPath = outputDirectory
            / (binary ? "libdxfrw-mline-ac1018-binary.dxf"
                      : "libdxfrw-mline-ac1018-ascii.dxf");
        const std::string sentinel = "preserve physical AC1018 MLINE destination\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            if (!existing || !(existing << sentinel))
                return fail("could not seed physical AC1018 MLINE destination");
        }
        dx_iface writer;
        const double originalScale = selectedMline->scale;
        selectedMline->scale = std::numeric_limits<double>::quiet_NaN();
        std::ostringstream diagnostic;
        bool exported = false;
        {
            struct Redirect {
                std::streambuf* old;
                ~Redirect() { std::cerr.rdbuf(old); }
            } redirect{std::cerr.rdbuf(diagnostic.rdbuf())};
            exported = writer.fileExport(
                outputPath.string(), DRW::AC1018, binary, &selected,
                true, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        }
        std::ifstream failedOutput(outputPath, std::ios::binary);
        const std::string preserved{
            std::istreambuf_iterator<char>(failedOutput), {}};
        selectedMline->scale = originalScale;
        if (exported || preserved != sentinel)
            return fail("invalid physical AC1018 MLINE was not refused atomically");

        diagnostic.str("");
        diagnostic.clear();
        {
            struct Redirect {
                std::streambuf* old;
                ~Redirect() { std::cerr.rdbuf(old); }
            } redirect{std::cerr.rdbuf(diagnostic.rdbuf())};
            exported = writer.fileExport(
                outputPath.string(), DRW::AC1018, binary, &selected,
                true, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        }
        if (!exported) {
            std::cerr << diagnostic.str();
            return fail("corrected physical AC1018 MLINE could not retry on the same writer");
        }

        dx_iface outputReader;
        dx_data output;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1018
            || output.mLineStyles.size() != 1u
            || output.mLineStyles.front().handle != 0x18u
            || output.mLineStyles.front().name != "STANDARD")
            return fail("physical AC1018 MLINE output failed fresh style readback");
        const DRW_MLineStyle& outputStyle = output.mLineStyles.front();
        if (outputStyle.fillColor != sourceStyle.fillColor
            || outputStyle.fillColor24 != -1
            || outputStyle.elements.size() != sourceStyle.elements.size())
            return fail("physical AC1018 MLINESTYLE color indices changed on output readback");
        for (std::size_t index = 0u; index < sourceStyle.elements.size(); ++index) {
            const DRW_MLineElement& expected = sourceStyle.elements[index];
            const DRW_MLineElement& actual = outputStyle.elements[index];
            if (actual.color != expected.color || actual.color24 != -1
                || actual.offset != expected.offset
                || actual.linetype != "BYLAYER")
                return fail("physical AC1018 MLINESTYLE element color or linetype changed on output readback");
        }
        const DRW_MLine* outputMline = nullptr;
        std::size_t outputCount = 0u;
        for (const DRW_Entity* entity : output.mBlock->ent) {
            if (entity == nullptr || entity->eType != DRW::MLINE)
                continue;
            const auto* candidate = dynamic_cast<const DRW_MLine*>(entity);
            if (candidate == nullptr)
                return fail("physical AC1018 MLINE output lost its typed entity");
            outputMline = candidate;
            ++outputCount;
        }
        if (outputCount != 1u || outputMline == nullptr
            || outputMline->handle == 0u
            || outputMline->handle == DRW::NoHandle
            || outputMline->layer != sourceMline->layer
            || outputMline->styleHandle != 0x18u
            || outputMline->styleName != "STANDARD"
            || outputMline->space != sourceMline->space
            || !geometryEqual(*sourceMline, *outputMline))
            return fail("physical AC1018 MLINE source geometry or style reference changed on readback");
        std::cout << "Physical AC1018 MLINE "
                  << (binary ? "Binary" : "ASCII")
                  << " selected output/readback passed; rollback and same-writer retry passed.\n"
                  << "retainedOutput=" << outputPath.string() << '\n';
    }
    return true;
}

bool physicalAc1021CellStyleMapSelectedOutput(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& outputDirectory = {}) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceVersion != DRW::AC1021
        || source.tableStyles.size() != 1u
        || source.cellStyleMaps.size() != 1u
        || source.cellStyleMaps.front().m_cellStyles.size() != 3u)
        return fail("physical AC1021 TABLESTYLE/CELLSTYLEMAP source profile changed");
    dx_data projection;
    if (!DxIfaceStandardDwgCaptureTestAccess::
            selectPhysicalAc1021CellStyleMapGraph(source, projection)
        || projection.dictionaries.size() != 2u
        || projection.tableStyles.size() != 1u
        || projection.cellStyleMaps.size() != 1u)
        return fail("physical AC1021 TABLESTYLE/CELLSTYLEMAP selected graph is not closed");

    const std::uint32_t sourceTextStyle =
        projection.cellStyleMaps.front().m_cellStyles.front()
            .m_contentFormat.m_textStyleHandle;
    if (sourceTextStyle == 0u || sourceTextStyle == DRW::NoHandle
        || std::count_if(projection.textStyles.begin(),
                         projection.textStyles.end(),
            [sourceTextStyle](const DRW_Textstyle& candidate) {
                return candidate.handle == sourceTextStyle;
            }) != 1)
        return fail("physical AC1021 CELLSTYLEMAP text-style dependency is not unique");
    const DRW_TableStyle expectedStyle = projection.tableStyles.front();
    const std::vector<DRW_TableStyleCellStyle> expectedCells =
        projection.cellStyleMaps.front().m_cellStyles;

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const bool removeOutputs = outputDirectory.empty();
    const std::filesystem::path selectedOutputDirectory = removeOutputs
        ? std::filesystem::temp_directory_path() : outputDirectory;
    std::error_code directoryError;
    std::filesystem::create_directories(selectedOutputDirectory, directoryError);
    if (directoryError)
        return fail("could not create physical CELLSTYLEMAP output directory");
    struct Cleanup {
        std::array<std::filesystem::path, 2> paths;
        bool removeOutputs;
        ~Cleanup() {
            if (!removeOutputs)
                return;
            for (const auto& path : paths) {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        }
    } cleanup{{
        selectedOutputDirectory
            / ("libdxfrw-ac1021-cellstylemap-ascii-"
               + std::to_string(nonce) + ".dxf"),
        selectedOutputDirectory
            / ("libdxfrw-ac1021-cellstylemap-binary-"
               + std::to_string(nonce) + ".dxf")}, removeOutputs};

    for (std::size_t index = 0u; index < cleanup.paths.size(); ++index) {
        const bool binary = index != 0u;
        const auto& output = cleanup.paths[index];
        const std::string sentinel =
            "preserve physical AC1021 CELLSTYLEMAP destination\n";
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            if (!prior || !(prior << sentinel))
                return fail("could not seed physical AC1021 CELLSTYLEMAP destination");
        }
        dx_iface writer;
        const auto exportProjection = [&]() {
            return writer.fileExport(
                output.string(), DRW::AC1021, binary, &projection, false, false,
                dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible,
                dx_dwgReadCompletenessPolicy::Legacy);
        };
        const auto destinationIsSentinel = [&]() {
            std::ifstream prior(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>{prior}, {}};
            return prior.good() || prior.eof() ? contents == sentinel : false;
        };
        DRW_CellStyleMap& map = projection.cellStyleMaps.front();
        map.m_cellStyles.front().m_contentFormat.m_textStyleHandle = 0x999u;
        const bool danglingReferenceRefused = !exportProjection();
        map.m_cellStyles.front().m_contentFormat.m_textStyleHandle =
            sourceTextStyle;
        if (!danglingReferenceRefused || !destinationIsSentinel())
            return fail("physical AC1021 CELLSTYLEMAP accepted a dangling STYLE target or changed destination");
        if (!exportProjection())
            return fail("physical AC1021 CELLSTYLEMAP same-adapter retry failed: "
                + writer.extensionGraphFailureDetail());

        dx_iface outputReader;
        dx_data readback;
        if (!outputReader.fileImport(output.string(), &readback, false)
            || readback.sourceFormat != dx_source_format::DXF
            || readback.sourceVersion != DRW::AC1021
            || readback.tableStyles.size() != 1u
            || readback.cellStyleMaps.size() != 1u
            || readback.rawCellStyleMaps.size() != 1u
            || readback.cellStyleMaps.front().m_cellStyles.size() != 3u
            || readback.dictionaries.size() < 2u
            || !readback.hasNamedObjectDictionary)
            return fail(binary
                ? "physical AC1021 Binary CELLSTYLEMAP output/readback failed"
                : "physical AC1021 ASCII CELLSTYLEMAP output/readback failed");

        const DRW_TableStyle& actualStyle = readback.tableStyles.front();
        const DRW_CellStyleMap& actualMap = readback.cellStyleMaps.front();
        const DRW_Dictionary* extension = nullptr;
        const DRW_Dictionary* owner = nullptr;
        std::size_t extensionMatches = 0u;
        std::size_t ownerMatches = 0u;
        for (const DRW_Dictionary& candidate : readback.dictionaries) {
            if (candidate.handle == actualMap.parentHandle) {
                extension = &candidate;
                ++extensionMatches;
            }
            if (candidate.handle == actualStyle.parentHandle) {
                owner = &candidate;
                ++ownerMatches;
            }
        }
        const auto rootEdges = std::count_if(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [owner](const DRW_Dictionary::Entry& entry) {
                return owner != nullptr && entry.m_name == "ACAD_TABLESTYLE"
                    && entry.m_handle == owner->handle;
            });
        const auto styleEdges = owner == nullptr ? 0 : std::count_if(
            owner->m_entries.begin(), owner->m_entries.end(),
            [&actualStyle](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == actualStyle.m_name
                    && entry.m_handle == actualStyle.handle;
            });
        const auto mapEdges = extension == nullptr ? 0 : std::count_if(
            extension->m_entries.begin(), extension->m_entries.end(),
            [&actualMap](const DRW_Dictionary::Entry& entry) {
                return entry.m_name
                        == "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP"
                    && entry.m_handle == actualMap.handle;
            });
        if (actualStyle.handle == 0u || actualMap.handle == 0u
            || actualStyle.handle == actualMap.handle
            || actualStyle.handle == sourceTextStyle
            || actualMap.handle == sourceTextStyle
            || readback.rawCellStyleMaps.front().handle != actualMap.handle
            || extensionMatches != 1u || ownerMatches != 1u
            || actualStyle.xDictHandle == 0u || extension == nullptr
            || owner == nullptr
            || actualStyle.xDictHandle != extension->handle
            || extension->parentHandle != actualStyle.handle
            || extension->m_entries.size() != 1u
            || owner->parentHandle != readback.namedObjectDictionary.handle
            || owner->m_entries.size() != 1u
            || actualMap.parentHandle != extension->handle
            || actualMap.reactorHandles.size() != 1u
            || actualMap.reactorHandles.front() != extension->handle
            || rootEdges != 1 || styleEdges != 1 || mapEdges != 1)
            return fail("physical AC1021 CELLSTYLEMAP NOD/owner/xdictionary graph did not read back uniquely");
        if (actualStyle.m_name != expectedStyle.m_name
            || actualStyle.m_flowDirection != expectedStyle.m_flowDirection
            || actualStyle.m_flags != expectedStyle.m_flags
            || actualStyle.m_horizontalCellMargin
                != expectedStyle.m_horizontalCellMargin
            || actualStyle.m_verticalCellMargin
                != expectedStyle.m_verticalCellMargin
            || actualStyle.m_titleSuppressed != expectedStyle.m_titleSuppressed
            || actualStyle.m_headerSuppressed != expectedStyle.m_headerSuppressed
            || actualStyle.m_rowStyles.size() != expectedStyle.m_rowStyles.size())
            return fail("physical AC1021 TABLESTYLE fields changed on CELLSTYLEMAP readback");
        const auto expectedDxfColor = [](
                int color, const DRW_TableStyleCmcColor& cmc) {
            return cmc.m_method == 0xC8u ? 257 : color;
        };
        const auto hasTextStyleBinding = [&projection, &readback](
                std::uint32_t sourceHandle, std::uint32_t outputHandle) {
            const DRW_Textstyle* sourceStyle = nullptr;
            const DRW_Textstyle* outputStyle = nullptr;
            std::size_t sourceMatches = 0u;
            std::size_t outputMatches = 0u;
            for (const DRW_Textstyle& candidate : projection.textStyles) {
                if (candidate.handle != sourceHandle)
                    continue;
                sourceStyle = &candidate;
                ++sourceMatches;
            }
            for (const DRW_Textstyle& candidate : readback.textStyles) {
                if (candidate.handle != outputHandle)
                    continue;
                outputStyle = &candidate;
                ++outputMatches;
            }
            return sourceMatches == 1u && outputMatches == 1u
                && sourceStyle != nullptr && outputStyle != nullptr
                && sourceStyle->name == outputStyle->name;
        };
        const auto hasLineTypeBinding = [&projection, &readback](
                std::uint32_t sourceHandle, std::uint32_t outputHandle) {
            if (sourceHandle == 0u)
                return outputHandle == 0u;
            const DRW_LType* sourceLineType = nullptr;
            const DRW_LType* outputLineType = nullptr;
            std::size_t sourceMatches = 0u;
            std::size_t outputMatches = 0u;
            for (const DRW_LType& candidate : projection.lineTypes) {
                if (candidate.handle != sourceHandle)
                    continue;
                sourceLineType = &candidate;
                ++sourceMatches;
            }
            for (const DRW_LType& candidate : readback.lineTypes) {
                if (candidate.handle != outputHandle)
                    continue;
                outputLineType = &candidate;
                ++outputMatches;
            }
            return sourceMatches == 1u && outputMatches == 1u
                && sourceLineType != nullptr && outputLineType != nullptr
                && sourceLineType->name == outputLineType->name;
        };
        for (std::size_t rowIndex = 0u;
             rowIndex < expectedStyle.m_rowStyles.size(); ++rowIndex) {
            const DRW_TableStyleRowStyle& expected =
                expectedStyle.m_rowStyles[rowIndex];
            const DRW_TableStyleRowStyle& actual =
                actualStyle.m_rowStyles[rowIndex];
            std::string expectedRowTextStyleName = expected.m_textStyleName;
            if (expectedRowTextStyleName.empty()
                && expected.m_textStyleHandle != 0u) {
                const DRW_Textstyle* referencedTextStyle = nullptr;
                std::size_t referencedTextStyleCount = 0u;
                for (const DRW_Textstyle& candidate : projection.textStyles) {
                    if (candidate.handle != expected.m_textStyleHandle)
                        continue;
                    referencedTextStyle = &candidate;
                    ++referencedTextStyleCount;
                }
                if (referencedTextStyleCount == 1u
                    && referencedTextStyle != nullptr)
                    expectedRowTextStyleName = referencedTextStyle->name;
            }
            const std::size_t namedTextStyleMatches = static_cast<std::size_t>(
                std::count_if(readback.textStyles.begin(),
                    readback.textStyles.end(), [&expectedRowTextStyleName](
                        const DRW_Textstyle& candidate) {
                            return candidate.name == expectedRowTextStyleName;
                        }));
            if (expectedRowTextStyleName.empty()
                || actual.m_textStyleName != expectedRowTextStyleName
                || namedTextStyleMatches != 1u
                || actual.m_textHeight != expected.m_textHeight
                || actual.m_textAlignment != expected.m_textAlignment
                || actual.m_textColor != expectedDxfColor(
                    expected.m_textColor, expected.m_textColorCmc)
                || actual.m_fillColor != expectedDxfColor(
                    expected.m_fillColor, expected.m_fillColorCmc)
                || actual.m_hasBackgroundColor
                    != expected.m_hasBackgroundColor
                || actual.m_valueDataType != expected.m_valueDataType
                || actual.m_valueUnitType != expected.m_valueUnitType
                || actual.m_valueFormatString != expected.m_valueFormatString
                || actual.m_borders.size() != expected.m_borders.size()) {
                std::cerr << "TABLESTYLE row " << rowIndex
                    << " textStyle=" << expected.m_textStyleName << '/'
                    << actual.m_textStyleName << " handles=0x" << std::hex
                    << expected.m_textStyleHandle << "/0x"
                    << actual.m_textStyleHandle << std::dec
                    << " namedMatches=" << namedTextStyleMatches
                    << " height=" << expected.m_textHeight << '/'
                    << actual.m_textHeight
                    << " alignment=" << expected.m_textAlignment << '/'
                    << actual.m_textAlignment
                    << " textColor=" << expected.m_textColor << '/'
                    << actual.m_textColor
                    << " fillColor=" << expected.m_fillColor << '/'
                    << actual.m_fillColor
                    << " hasBackground=" << expected.m_hasBackgroundColor
                    << '/' << actual.m_hasBackgroundColor
                    << " dataType=" << expected.m_valueDataType << '/'
                    << actual.m_valueDataType
                    << " unit=" << expected.m_valueUnitType << '/'
                    << actual.m_valueUnitType
                    << " format=" << expected.m_valueFormatString << '/'
                    << actual.m_valueFormatString
                    << " borders=" << expected.m_borders.size() << '/'
                    << actual.m_borders.size() << '\n';
                return fail("physical AC1021 TABLESTYLE row changed or lost a text-style dependency");
            }
            for (std::size_t borderIndex = 0u;
                 borderIndex < expected.m_borders.size(); ++borderIndex) {
                const DRW_TableStyleBorder& expectedBorder =
                    expected.m_borders[borderIndex];
                const DRW_TableStyleBorder& actualBorder =
                    actual.m_borders[borderIndex];
                if (actualBorder.m_edgeFlags != expectedBorder.m_edgeFlags
                    || actualBorder.m_propertyOverrideFlags
                        != expectedBorder.m_propertyOverrideFlags
                    || actualBorder.m_borderType != expectedBorder.m_borderType
                    || actualBorder.m_color != expectedDxfColor(
                        expectedBorder.m_color, expectedBorder.m_colorCmc)
                    || actualBorder.m_lineWeight
                        != expectedBorder.m_lineWeight
                    || actualBorder.m_visible != expectedBorder.m_visible
                    || actualBorder.m_doubleLineSpacing
                        != expectedBorder.m_doubleLineSpacing
                    || !hasLineTypeBinding(
                        expectedBorder.m_lineTypeHandle,
                        actualBorder.m_lineTypeHandle))
                    return fail("physical AC1021 TABLESTYLE border changed or lost a linetype dependency");
            }
        }
        for (std::size_t cellIndex = 0u; cellIndex < expectedCells.size();
             ++cellIndex) {
            const DRW_TableStyleCellStyle& cell =
                actualMap.m_cellStyles[cellIndex];
            const DRW_TableStyleCellStyle& expected = expectedCells[cellIndex];
            const int expectedBackground =
                expected.m_backgroundColor == 256
                    && expected.m_backgroundColorCmc.m_method == 0xC8u
                ? 257 : expected.m_backgroundColor;
            const DRW_TableStyleContentFormat& actualContent =
                cell.m_contentFormat;
            const DRW_TableStyleContentFormat& expectedContent =
                expected.m_contentFormat;
            if (cell.m_id != expected.m_id || cell.m_name != expected.m_name
                || cell.m_styleClass != expected.m_styleClass
                || cell.m_type != expected.m_type
                || cell.m_hasData != expected.m_hasData
                || cell.m_propertyOverrideFlags
                    != expected.m_propertyOverrideFlags
                || cell.m_mergeFlags != expected.m_mergeFlags
                || cell.m_backgroundColor != expectedBackground
                || cell.m_backgroundColorCmc.m_method
                    != (expectedBackground == 257 ? 0u
                        : expected.m_backgroundColorCmc.m_method)
                || cell.m_contentLayout != expected.m_contentLayout
                || actualContent.m_propertyOverrideFlags
                    != expectedContent.m_propertyOverrideFlags
                || actualContent.m_propertyFlags
                    != expectedContent.m_propertyFlags
                || actualContent.m_valueDataType
                    != expectedContent.m_valueDataType
                || actualContent.m_valueUnitType
                    != expectedContent.m_valueUnitType
                || actualContent.m_valueFormatString
                    != expectedContent.m_valueFormatString
                || actualContent.m_rotation != expectedContent.m_rotation
                || actualContent.m_blockScale != expectedContent.m_blockScale
                || actualContent.m_cellAlignment
                    != expectedContent.m_cellAlignment
                || actualContent.m_contentColor
                    != expectedDxfColor(expectedContent.m_contentColor,
                                        expectedContent.m_contentColorCmc)
                || !hasTextStyleBinding(expectedContent.m_textStyleHandle,
                                        actualContent.m_textStyleHandle)
                || actualContent.m_textHeight != expectedContent.m_textHeight
                || cell.m_marginOverrideFlags != expected.m_marginOverrideFlags
                || cell.m_verticalMargin != expected.m_verticalMargin
                || cell.m_horizontalMargin != expected.m_horizontalMargin
                || cell.m_bottomMargin != expected.m_bottomMargin
                || cell.m_rightMargin != expected.m_rightMargin
                || cell.m_marginHorizontalSpacing
                    != expected.m_marginHorizontalSpacing
                || cell.m_marginVerticalSpacing
                    != expected.m_marginVerticalSpacing
                || cell.m_borders.size() != expected.m_borders.size())
                return fail("physical AC1021 CELLSTYLEMAP cell identity/content changed on readback");
            for (std::size_t borderIndex = 0u;
                 borderIndex < cell.m_borders.size(); ++borderIndex) {
                const DRW_TableStyleBorder& border =
                    cell.m_borders[borderIndex];
                const DRW_TableStyleBorder& expectedBorder =
                    expected.m_borders[borderIndex];
                if (border.m_edgeFlags != expectedBorder.m_edgeFlags
                    || border.m_propertyOverrideFlags
                        != expectedBorder.m_propertyOverrideFlags
                    || border.m_borderType != expectedBorder.m_borderType
                    || border.m_color != expectedDxfColor(
                        expectedBorder.m_color, expectedBorder.m_colorCmc)
                    || border.m_lineWeight != expectedBorder.m_lineWeight
                    || border.m_visible != expectedBorder.m_visible
                    || border.m_doubleLineSpacing
                        != expectedBorder.m_doubleLineSpacing
                    || !hasLineTypeBinding(
                        expectedBorder.m_lineTypeHandle,
                        border.m_lineTypeHandle))
                    return fail("physical AC1021 CELLSTYLEMAP border fields changed on readback");
            }
        }
        std::cerr << "Physical AC1021 TABLESTYLE/CELLSTYLEMAP "
                  << (binary ? "Binary" : "ASCII")
                  << " selected output/readback passed with graph closure,"
                     " dangling STYLE refusal, and same-adapter retry.\n";
    }
    return true;
}

bool physicalAc1018DictionaryVarSourceProfile(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary
        || source.dictionaryVars.size() != 3u)
        return fail("physical AC1018 DICTIONARYVAR source is not the three-record profile");

    const auto ownerEntry = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "AcDbVariableDictionary";
        });
    if (ownerEntry == source.namedObjectDictionary.m_entries.end()
        || std::count_if(source.namedObjectDictionary.m_entries.begin(),
            source.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "AcDbVariableDictionary";
            }) != 1)
        return fail("physical AC1018 DICTIONARYVAR NOD route is missing or ambiguous");

    const DRW_Dictionary* owner = nullptr;
    for (const DRW_Dictionary& dictionary : source.dictionaries) {
        if (dictionary.handle == ownerEntry->m_handle) {
            if (owner != nullptr)
                return fail("physical AC1018 DICTIONARYVAR owner handle is ambiguous");
            owner = &dictionary;
        }
    }
    if (owner == nullptr || !owner->hasCompleteDwgEntries()
        || owner->parentHandle != source.namedObjectDictionary.handle
        || owner->m_entries.size() != 3u)
        return fail("physical AC1018 AcDbVariableDictionary body is incomplete");

    const std::map<std::string, std::string> expected{
        {"CTABLESTYLE", "STANDARD"},
        {"DIMASSOC", "2"},
        {"HIDETEXT", "1"}};
    std::map<std::string, std::string> actual;
    for (const DRW_DictionaryVar& value : source.dictionaryVars) {
        if (value.handle == 0u || value.handle == DRW::NoHandle
            || value.parentHandle != owner->handle
            || !value.hasDwgCommonLinkTail()
            || value.m_schema != 0u
            || value.reactorCount() != 1
            || value.reactorHandles.size() != 1u
            || value.reactorHandles.front() != owner->handle
            || value.xDictHandle != 0u
            || !value.extData.empty() || !value.appData.empty())
            return fail("physical AC1018 DICTIONARYVAR common or typed source profile is incomplete");
        const auto key = std::find_if(owner->m_entries.begin(),
            owner->m_entries.end(), [&value](
                const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == value.handle;
                });
        if (key == owner->m_entries.end() || key->m_name.empty()
            || !actual.emplace(key->m_name, value.m_value).second)
            return fail("physical AC1018 DICTIONARYVAR owner key is missing or duplicated");
    }
    if (actual != expected)
        return fail("physical AC1018 DICTIONARYVAR key/value fields differ from the independent source profile");

    std::cerr << "Physical AC1018 DICTIONARYVAR source profile passed: three "
                 "owner-linked values, schema, reactor and legacy common-tail "
                 "frame qualification.\n";
    return true;
}

bool physicalAc1018DictionaryVarOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface reader;
    dx_data source;
    if (!reader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1018
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary
        || source.dictionaryVars.size() != 3u)
        return fail("physical AC1018 DICTIONARYVAR output source is not the qualified three-record profile");
    auto invalidTextStyle = std::find_if(
        source.textStyles.begin(), source.textStyles.end(),
        [](const DRW_Textstyle& style) { return style.name.empty(); });
    if (invalidTextStyle == source.textStyles.end()
        || invalidTextStyle->handle != 0xDFu
        || invalidTextStyle->font != "ltypeshp.shx"
        || (invalidTextStyle->flags & 0x01) != 0)
        return fail("physical AC1018 DICTIONARYVAR source empty STYLE profile changed");
    // Keep this bounded OBJECTS test independent of the unrelated invalid
    // STYLE row. Its output proof covers the DICTIONARYVAR graph only; the
    // separate empty-STYLE selector verifies refusal and corrected retry.
    invalidTextStyle->name = "ET_DICTIONARYVAR_PROFILE_ISOLATION";

    const auto ownerEntry = std::find_if(
        source.namedObjectDictionary.m_entries.begin(),
        source.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "AcDbVariableDictionary";
        });
    if (ownerEntry == source.namedObjectDictionary.m_entries.end())
        return fail("physical AC1018 DICTIONARYVAR NOD owner is missing");
    const DRW_Dictionary* owner = nullptr;
    for (const DRW_Dictionary& dictionary : source.dictionaries) {
        if (dictionary.handle != ownerEntry->m_handle)
            continue;
        if (owner != nullptr)
            return fail("physical AC1018 DICTIONARYVAR owner is ambiguous");
        owner = &dictionary;
    }
    if (owner == nullptr || owner->parentHandle
            != source.namedObjectDictionary.handle
        || owner->m_entries.size() != source.dictionaryVars.size())
        return fail("physical AC1018 DICTIONARYVAR owner membership is incomplete");

    std::map<std::string, std::string> expectedValues;
    std::vector<std::uint32_t> sourceHandles;
    for (const DRW_DictionaryVar& value : source.dictionaryVars) {
        if (value.handle == 0u || value.handle == DRW::NoHandle
            || value.parentHandle != owner->handle
            || !value.hasDwgCommonLinkTail()
            || value.reactorCount() != 1
            || value.reactorHandles.size() != 1u
            || value.reactorHandles.front() != owner->handle)
            return fail("physical AC1018 DICTIONARYVAR source common links differ from the witnessed profile");
        const auto key = std::find_if(owner->m_entries.begin(),
            owner->m_entries.end(), [&value](
                const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == value.handle;
                });
        if (key == owner->m_entries.end()
            || !expectedValues.emplace(key->m_name, value.m_value).second)
            return fail("physical AC1018 DICTIONARYVAR owner keys are missing or duplicated");
        sourceHandles.push_back(value.handle);
    }
    struct InactiveHatchStops {
        DRW_Hatch* hatch{nullptr};
        std::string ownerBlock;
        std::string pattern;
        std::vector<double> values;
    };
    std::vector<InactiveHatchStops> expectedInactiveHatches;
    const auto collectInactiveHatches = [&expectedInactiveHatches](
            dx_ifaceBlock* block) {
        if (block == nullptr)
            return;
        for (DRW_Entity* entity : block->ent) {
            auto* hatch = dynamic_cast<DRW_Hatch*>(entity);
            if (hatch == nullptr || hatch->isGradient != 0
                || hatch->gradColors.empty())
                continue;
            InactiveHatchStops profile;
            profile.hatch = hatch;
            profile.ownerBlock = block->name;
            profile.pattern = hatch->name;
            for (const DRW_Hatch::GradientStop& stop : hatch->gradColors)
                profile.values.push_back(stop.value);
            expectedInactiveHatches.push_back(std::move(profile));
        }
    };
    collectInactiveHatches(source.mBlock);
    for (dx_ifaceBlock* block : source.blocks)
        collectInactiveHatches(block);
    if (expectedInactiveHatches.empty())
        return fail("physical AC1018 source no longer contains inactive HATCH stops to resolve for the DICTIONARYVAR-only output profile");
    if (std::any_of(expectedInactiveHatches.begin(),
            expectedInactiveHatches.end(), [](const InactiveHatchStops& profile) {
                return profile.values.size() != 2u
                    || std::abs(profile.values[0]) > 1e-12
                    || std::abs(profile.values[1] - 1.0) > 1e-12;
            }))
        return fail("physical AC1018 inactive HATCH stop values differ from the bounded two-stop profile");
    if (std::none_of(expectedInactiveHatches.begin(),
            expectedInactiveHatches.end(), [](const InactiveHatchStops& profile) {
                return profile.ownerBlock == "ET Border block"
                    && profile.hatch->handle == 0x2BAu;
            }))
        return fail("physical AC1018 ET Border block HATCH handle 0x2BA profile is missing");

    const auto stamp = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-ac1018-dictionaryvar-output-"
            + std::to_string(stamp));
    std::error_code filesystemError;
    if (!std::filesystem::create_directories(directory, filesystemError)
        || filesystemError)
        return fail("could not create physical AC1018 DICTIONARYVAR output directory");
    struct TemporaryDirectory {
        std::filesystem::path path;
        ~TemporaryDirectory() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } temporaryDirectory{directory};

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const auto strictOutput = directory / ("strict-" + encoding + ".dxf");
        const std::string sentinel =
            "AC1018 incomplete source must preserve destination\n";
        { std::ofstream existing(strictOutput, std::ios::binary);
          if (!existing || !(existing << sentinel))
              return fail("could not seed physical AC1018 strict-output sentinel"); }

        dx_iface writer;
        const std::uint32_t originalOwner = source.dictionaryVars.front().parentHandle;
        source.dictionaryVars.front().parentHandle = originalOwner + 1u;
        const auto rejected = directory / ("rejected-" + encoding + ".dxf");
        { std::ofstream existing(rejected, std::ios::binary);
          if (!existing || !(existing << sentinel))
              return fail("could not seed physical AC1018 refusal sentinel"); }
        if (writer.fileExport(rejected.string(), DRW::AC1024, binary,
                &source, false, false))
            return fail("invalid AC1018 DICTIONARYVAR owner was accepted for AC1024 output");
        source.dictionaryVars.front().parentHandle = originalOwner;
        std::ifstream refused(rejected, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(refused), {})
                != sentinel)
            return fail("invalid AC1018 DICTIONARYVAR attempt replaced the destination");

        if (writer.fileExport(strictOutput.string(), DRW::AC1024, binary,
                &source, false, true))
            return fail("incomplete AC1018 source unexpectedly passed strict AC1024 complete-output admission");
        std::ifstream strictPreserved(strictOutput, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(strictPreserved), {})
                != sentinel)
            return fail("strict AC1018 refusal replaced the existing destination");

        const auto output = directory / ("qualified-" + encoding + ".dxf");
        const std::string unrepresentableHatchSentinel =
            "inactive HATCH stops must preserve the destination\n";
        { std::ofstream existing(output, std::ios::binary);
          if (!existing || !(existing << unrepresentableHatchSentinel))
              return fail("could not seed AC1018 inactive-HATCH stop refusal sentinel"); }
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                &source, false, false))
            return fail("AC1018 HATCH with inactive retained stops was accepted by the DICTIONARYVAR output selector");
        std::ifstream inactiveHatchRefused(output, std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(inactiveHatchRefused), {})
                != unrepresentableHatchSentinel)
            return fail("inactive HATCH stop refusal replaced the existing destination");

        std::vector<std::pair<DRW_Hatch*,
            std::vector<DRW_Hatch::GradientStop>>> resolvedHatchStops;
        resolvedHatchStops.reserve(expectedInactiveHatches.size());
        for (const InactiveHatchStops& profile : expectedInactiveHatches)
            resolvedHatchStops.emplace_back(profile.hatch,
                                             profile.hatch->gradColors);
        struct RestoreInactiveHatchStops {
            std::vector<std::pair<DRW_Hatch*,
                std::vector<DRW_Hatch::GradientStop>>>& snapshots;
            ~RestoreInactiveHatchStops() {
                for (auto& snapshot : snapshots)
                    snapshot.first->gradColors.swap(snapshot.second);
            }
        } restoreInactiveHatchStops{resolvedHatchStops};
        for (auto& snapshot : resolvedHatchStops)
            snapshot.first->gradColors.clear();

        if (!writer.fileExport(output.string(), DRW::AC1024, binary,
                &source, false, false))
            return fail("corrected AC1018 DICTIONARYVAR profile could not retry through the same adapter: "
                + writer.extensionGraphFailureDetail());
        const auto isQualified = [&source](std::uint32_t handle) {
            return DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualified(
                source, source.importGeneration, handle);
        };
        if (!isQualified(owner->handle)
            || !std::all_of(sourceHandles.begin(), sourceHandles.end(),
                isQualified))
            return fail("AC1018 DICTIONARYVAR/owner source identities lack output qualification");
        if (!isQualified(0x18u)
            || DxIfaceStandardDwgCaptureTestAccess::opaqueOutputQualificationCount(
                source) != 21u
            || source.dwgReadOutcome.opaqueViewCallbacks != 23u)
            return fail("AC1018 DICTIONARYVAR, MLINESTYLE owner, TABLESTYLE, complete NOD, empty-root dictionary, LAYOUT and LayerStates output profiles did not join twenty-one identities in the 23-callback source graph");
        if (binary)
            DxIfaceStandardDwgCaptureTestAccess::reportOpaqueOutputGaps(source);

        struct ObjectRow {
            std::string name;
            std::uint32_t handle{0u};
            std::uint32_t owner{0u};
            std::int32_t schema{-1};
            std::string value;
            std::map<std::string, std::uint32_t> entries;
            std::string hatchPattern;
            int hatchGradientFlag{-1};
            int hatchGradientColorCount{-1};
            std::vector<double> hatchGradientStops;
        };
        std::ifstream wire(output, std::ios::binary);
        if (!wire)
            return fail("could not reopen AC1018 DICTIONARYVAR output bytes");
        if (binary)
            wire.seekg(22);
        if (!wire)
            return fail("could not position at AC1024 binary DXF records");
        std::unique_ptr<dxfReader> dxf = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&wire))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&wire));
        std::vector<ObjectRow> objects;
        ObjectRow* current = nullptr;
        std::string pendingKey;
        unsigned reactorDepth = 0u;
        int code = 0;
        while (dxf->readRec(&code)) {
            if (code == 0) {
                objects.push_back(ObjectRow{});
                current = &objects.back();
                current->name = dxf->getString();
                pendingKey.clear();
                reactorDepth = 0u;
                continue;
            }
            if (current == nullptr)
                continue;
            switch (code) {
            case 5:
                current->handle = dxf->getHandleString();
                break;
            case 330: {
                const std::uint32_t handle = dxf->getHandleString();
                if (reactorDepth == 0u && current->owner == 0u)
                    current->owner = handle;
                break;
            }
            case 102: {
                const std::string marker = dxf->getString();
                if (marker == "{ACAD_REACTORS")
                    ++reactorDepth;
                else if (marker == "}" && reactorDepth != 0u)
                    --reactorDepth;
                break;
            }
            case 3:
                pendingKey = dxf->getUtf8String();
                break;
            case 2:
                if (current->name == "HATCH")
                    current->hatchPattern = dxf->getUtf8String();
                else
                    (void)dxf->getUtf8String();
                break;
            case 350:
            case 360: {
                const std::uint32_t target = dxf->getHandleString();
                if (!pendingKey.empty()) {
                    current->entries.emplace(pendingKey, target);
                    pendingKey.clear();
                }
                break;
            }
            case 280:
                if (current->name == "DICTIONARYVAR")
                    current->schema = dxf->getInt32();
                else
                    (void)dxf->getInt32();
                break;
            case 1:
                if (current->name == "DICTIONARYVAR")
                    current->value = dxf->getUtf8String();
                else
                    (void)dxf->getUtf8String();
                break;
            case 450:
                if (current->name == "HATCH")
                    current->hatchGradientFlag = dxf->getInt32();
                else
                    (void)dxf->getInt32();
                break;
            case 453:
                if (current->name == "HATCH")
                    current->hatchGradientColorCount = dxf->getInt32();
                else
                    (void)dxf->getInt32();
                break;
            case 463:
                if (current->name == "HATCH")
                    current->hatchGradientStops.push_back(dxf->getDouble());
                else
                    (void)dxf->getDouble();
                break;
            default:
                (void)dxf->getString();
                break;
            }
        }
        if (wire.bad())
            return fail("AC1024 output wire scan encountered an I/O error");
        std::set<const ObjectRow*> matchedInactiveHatches;
        for (const InactiveHatchStops& expected : expectedInactiveHatches) {
            const auto emitted = std::find_if(objects.begin(), objects.end(),
                [&expected, &matchedInactiveHatches](const ObjectRow& object) {
                    if (object.name != "HATCH"
                        || object.hatchPattern != expected.pattern
                        || object.hatchGradientFlag != 0
                        || object.hatchGradientColorCount != 0
                        || !object.hatchGradientStops.empty())
                        return false;
                    return matchedInactiveHatches.count(&object) == 0u;
                });
            if (emitted == objects.end())
                return fail("AC1024 wire output did not emit the explicitly resolved zero-stop HATCH companion profile");
            matchedInactiveHatches.insert(&*emitted);
        }

        dx_iface outputReader;
        dx_data outputData;
        if (!outputReader.fileImport(output.string(), &outputData, false))
            return fail("AC1024 output with inactive HATCH gradient companions did not re-import");
        std::vector<const DRW_Hatch*> outputHatches;
        const auto collectOutputHatches = [&outputHatches](
                const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent)
                if (const auto* hatch = dynamic_cast<const DRW_Hatch*>(entity))
                    outputHatches.push_back(hatch);
        };
        collectOutputHatches(outputData.mBlock);
        for (const dx_ifaceBlock* block : outputData.blocks)
            collectOutputHatches(block);
        for (const InactiveHatchStops& expected : expectedInactiveHatches) {
            const auto emitted = std::find_if(outputHatches.begin(),
                outputHatches.end(), [&expected](const DRW_Hatch* hatch) {
                    if (hatch->name != expected.pattern
                        || hatch->isGradient != 0
                        || !hatch->gradColors.empty())
                        return false;
                    return true;
                });
            if (emitted == outputHatches.end())
                return fail("AC1024 typed readback did not preserve the explicitly resolved zero-stop HATCH profile");
            outputHatches.erase(emitted);
        }
        const ObjectRow* nod = nullptr;
        const ObjectRow* emittedOwner = nullptr;
        for (const ObjectRow& object : objects) {
            if (object.name != "DICTIONARY")
                continue;
            if (object.entries.count("AcDbVariableDictionary") != 0u) {
                if (nod != nullptr)
                    return fail("AC1024 output has duplicate NOD records");
                nod = &object;
            }
        }
        if (nod == nullptr)
            return fail("AC1024 output omitted the named-object dictionary");
        const auto ownerTarget = nod->entries.find("AcDbVariableDictionary");
        if (ownerTarget == nod->entries.end())
            return fail("AC1024 output omitted the AcDbVariableDictionary edge");
        for (const ObjectRow& object : objects) {
            if (object.name == "DICTIONARY"
                && object.handle == ownerTarget->second) {
                if (emittedOwner != nullptr)
                    return fail("AC1024 output duplicates the variable owner dictionary");
                emittedOwner = &object;
            }
        }
        if (emittedOwner == nullptr
            || emittedOwner->owner != nod->handle
            || emittedOwner->entries.size() != expectedValues.size())
            return fail("AC1024 output variable dictionary owner or membership differs");

        std::map<std::string, std::string> wireValues;
        std::size_t variableCount = 0u;
        for (const ObjectRow& object : objects) {
            if (object.name != "DICTIONARYVAR")
                continue;
            ++variableCount;
            if (object.schema != 0 || object.owner != emittedOwner->handle)
                return fail("AC1024 DICTIONARYVAR output has an unexpected schema or owner");
            const auto key = std::find_if(emittedOwner->entries.begin(),
                emittedOwner->entries.end(), [&object](const auto& entry) {
                    return entry.second == object.handle;
                });
            if (key == emittedOwner->entries.end()
                || !wireValues.emplace(key->first, object.value).second)
                return fail("AC1024 output variable handle is not bound by its owner dictionary");
        }
        if (variableCount != sourceHandles.size()
            || wireValues != expectedValues)
            return fail("AC1024 DICTIONARYVAR physical wire values or owner keys differ from the AC1018 source");
    }
    for (const InactiveHatchStops& profile : expectedInactiveHatches) {
        if (profile.hatch->isGradient != 0
            || profile.hatch->gradColors.size() != profile.values.size())
            return fail("test-only HATCH stop resolution was not restored after output");
        for (std::size_t i = 0; i < profile.values.size(); ++i)
            if (std::abs(profile.hatch->gradColors[i].value
                         - profile.values[i]) > 1e-12)
                return fail("test-only HATCH stop resolution changed source stop values");
    }

    std::cerr << "Physical AC1018 DICTIONARYVAR to AC1024 ASCII/Binary output profile passed: "
                 "three values and their rooted owner were matched to emitted bytes; "
                 "strict whole-source refusal, retained-HATCH-stop refusal, "
                 "explicit stop-resolution retry, rollback and typed output "
                 "readback passed. HATCH stops remain unqualified.\n";
    return true;
}

using PhysicalDictionaryVarByHandle =
    std::map<std::uint32_t, const DRW_DictionaryVar*>;
using PhysicalDictionaryByHandle =
    std::map<std::uint32_t, const DRW_Dictionary*>;

bool indexPhysicalDictionaryVarSource(
        const dx_data& data,
        PhysicalDictionaryVarByHandle& vars,
        PhysicalDictionaryByHandle& dictionaries) {
    for (const DRW_DictionaryVar& value : data.dictionaryVars)
        if (value.handle == 0u || value.handle == DRW::NoHandle
            || !vars.emplace(value.handle, &value).second)
            return false;
    if (data.hasNamedObjectDictionary
        && (data.namedObjectDictionary.handle == 0u
            || data.namedObjectDictionary.handle == DRW::NoHandle
            || !dictionaries.emplace(data.namedObjectDictionary.handle,
                &data.namedObjectDictionary).second))
        return false;
    for (const DRW_Dictionary& dictionary : data.dictionaries)
        if (dictionary.handle == 0u || dictionary.handle == DRW::NoHandle
            || !dictionaries.emplace(dictionary.handle, &dictionary).second)
            return false;
    return true;
}

const DRW_Dictionary::Entry* uniqueDictionaryEntryByName(
        const DRW_Dictionary& dictionary, const std::string& name) {
    const auto found = std::find_if(dictionary.m_entries.begin(),
        dictionary.m_entries.end(), [&name](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == name;
        });
    const auto count = static_cast<std::size_t>(std::count_if(
        dictionary.m_entries.begin(), dictionary.m_entries.end(),
        [&name](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == name;
        }));
    return count == 1u && found != dictionary.m_entries.end()
        ? &*found : nullptr;
}

bool physicalDictionaryVarOutputReadback(
        const std::filesystem::path& sourcePath) {
    dx_iface sourceReader;
    dx_data source;
    if (!sourceReader.fileImport(sourcePath.string(), &source, false)
        || source.sourceFormat != dx_source_format::DWG
        || source.sourceVersion != DRW::AC1024
        || !source.hasSingleSuccessfulNamedResourceImport()
        || !source.hasNamedObjectDictionary
        || source.dictionaryVars.size() != 8u)
        return fail("physical DICTIONARYVAR source is not the eight-record AC1024 profile");

    PhysicalDictionaryVarByHandle sourceByHandle;
    PhysicalDictionaryByHandle sourceDictionaries;
    if (!indexPhysicalDictionaryVarSource(
            source, sourceByHandle, sourceDictionaries))
        return fail("physical DICTIONARYVAR or dictionary handles are ambiguous");

    const DRW_Dictionary::Entry* rootEntry = uniqueDictionaryEntryByName(
        source.namedObjectDictionary, "AcDbVariableDictionary");
    if (rootEntry == nullptr)
        return fail("physical DICTIONARYVAR NOD owner route is missing or ambiguous");
    const auto sourceOwnerFound = sourceDictionaries.find(rootEntry->m_handle);
    if (sourceOwnerFound == sourceDictionaries.end()
        || sourceOwnerFound->second == &source.namedObjectDictionary
        || !sourceOwnerFound->second->hasCompleteDwgEntries()
        || sourceOwnerFound->second->parentHandle
            != source.namedObjectDictionary.handle
        || sourceOwnerFound->second->m_entries.size() != sourceByHandle.size())
        return fail("physical AcDbVariableDictionary owner body is incomplete");
    const DRW_Dictionary& sourceOwner = *sourceOwnerFound->second;

    struct VariableOwner {
        const DRW_DictionaryVar* value{nullptr};
        std::string key;
    };
    std::map<std::uint32_t, VariableOwner> sourceOwners;
    std::set<std::string> sourceKeys;
    for (const DRW_DictionaryVar& value : source.dictionaryVars) {
        if (value.parentHandle != sourceOwner.handle
            || !value.hasDwgCommonLinkTail()
            || value.reactorCount()
                != static_cast<std::int32_t>(value.reactorHandles.size())
            || !value.extData.empty() || !value.appData.empty())
            return fail("physical DICTIONARYVAR has an incomplete owner/common profile or unexpected EED: handle="
                + std::to_string(value.handle) + " parent="
                + std::to_string(value.parentHandle) + "/"
                + std::to_string(sourceOwner.handle) + " common="
                + std::to_string(value.hasDwgCommonLinkTail()) + " reactors="
                + std::to_string(value.reactorCount()) + "/"
                + std::to_string(value.reactorHandles.size()) + " ext="
                + std::to_string(value.extData.size()) + " app="
                + std::to_string(value.appData.size()));
        const auto entry = std::find_if(
            sourceOwner.m_entries.begin(), sourceOwner.m_entries.end(),
            [&value](const DRW_Dictionary::Entry& candidate) {
                return candidate.m_handle == value.handle;
            });
        const auto targetCount = static_cast<std::size_t>(std::count_if(
            sourceOwner.m_entries.begin(), sourceOwner.m_entries.end(),
            [&value](const DRW_Dictionary::Entry& candidate) {
                return candidate.m_handle == value.handle;
            }));
        if (entry == sourceOwner.m_entries.end() || targetCount != 1u
            || entry->m_name.empty() || !sourceKeys.insert(entry->m_name).second
            || !sourceOwners.emplace(value.handle,
                VariableOwner{&value, entry->m_name}).second)
            return fail("physical DICTIONARYVAR lacks one unique owner key");
        for (const auto& dictionary : sourceDictionaries)
            if (dictionary.first != sourceOwner.handle
                && std::any_of(dictionary.second->m_entries.begin(),
                    dictionary.second->m_entries.end(), [&value](
                        const DRW_Dictionary::Entry& candidate) {
                        return candidate.m_handle == value.handle;
                    }))
                return fail("physical DICTIONARYVAR is aliased from another dictionary");
    }
    if (sourceOwners.size() != 8u || sourceKeys.size() != 8u)
        return fail("physical DICTIONARYVAR owner/key census differs from eight records");

    const auto outputEncoding = [&](bool binary) {
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-physical-dictionaryvars-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{outputPath};
        const std::string sentinel =
            "physical DICTIONARYVAR destination sentinel\n";
        const auto destinationEquals = [&outputPath](
                const std::string& expected) {
            std::ifstream input(outputPath, std::ios::binary);
            return input && std::string{
                std::istreambuf_iterator<char>(input), {}} == expected;
        };
        const auto seedDestination = [&]() {
            std::ofstream existing(outputPath,
                std::ios::binary | std::ios::trunc);
            return existing && static_cast<bool>(existing << sentinel);
        };
        if (!seedDestination())
            return fail("could not seed physical DICTIONARYVAR destination sentinel");

        class LateDictionaryVarMutation final : public dx_iface {
        public:
            bool mutateAfterObjects{false};
            std::uint32_t targetHandle{0u};
            std::map<std::uint32_t, std::uint32_t> objectBindings;
            std::map<std::uint32_t, std::uint32_t> tableBindings;
            std::map<std::uint32_t, std::uint32_t> entityBindings;
            std::map<std::uint32_t, std::uint32_t> remappedHandles;
            std::set<std::uint32_t> ambiguousHandles;

            void writeObjects() override {
                dx_iface::writeObjects();
                if (dxfW != nullptr) {
                    const DRW_WritingContext* context =
                        dxfW->getWritingContext();
                    if (context != nullptr) {
                        objectBindings =
                            context->sourceHandleToWrittenObjectMap;
                        tableBindings =
                            context->sourceHandleToWrittenTableMap;
                        entityBindings =
                            context->sourceHandleToMintedMap;
                        ambiguousHandles = context->ambiguousSourceHandles;
                    }
                    if (cData != nullptr) {
                        const auto capture = [this](std::uint32_t handle) {
                            const std::uint32_t mapped =
                                dxfW->remapHandle(handle);
                            if (handle != 0u && mapped != 0u
                                && mapped != DRW::NoHandle)
                                remappedHandles[handle] = mapped;
                        };
                        capture(cData->namedObjectDictionary.handle);
                        for (const DRW_Dictionary& dictionary :
                             cData->dictionaries)
                            capture(dictionary.handle);
                        for (const DRW_DictionaryVar& value :
                             cData->dictionaryVars)
                            capture(value.handle);
                    }
                }
                if (!mutateAfterObjects || cData == nullptr)
                    return;
                for (DRW_DictionaryVar& value : cData->dictionaryVars) {
                    if (value.handle != targetHandle)
                        continue;
                    value.m_value += " late mutation";
                    return;
                }
            }
        } writer;
        const DRW_DictionaryVar& first = *sourceOwners.begin()->second.value;
        const UTF8STRING originalValue = first.m_value;
        writer.targetHandle = first.handle;
        writer.mutateAfterObjects = true;
        const auto exportPartial = [&]() {
            return writer.fileExport(
                outputPath.string(), DRW::AC1024, binary, &source,
                false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                DRW::DxfTextWritePolicy::RequireLossless,
                dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                dx_dwgReadCompletenessPolicy::AllowPartial);
        };
        if (exportPartial() || !destinationEquals(sentinel))
            return fail("late physical DICTIONARYVAR mutation did not refuse atomically");
        const auto mutableFirst = std::find_if(
            source.dictionaryVars.begin(), source.dictionaryVars.end(),
            [&first](const DRW_DictionaryVar& value) {
                return value.handle == first.handle;
            });
        if (mutableFirst == source.dictionaryVars.end())
            return fail("physical DICTIONARYVAR mutation target disappeared");
        mutableFirst->m_value = originalValue;
        writer.mutateAfterObjects = false;

        const auto mutableOwner = std::find_if(
            source.dictionaries.begin(), source.dictionaries.end(),
            [&sourceOwner](const DRW_Dictionary& dictionary) {
                return dictionary.handle == sourceOwner.handle;
            });
        if (mutableOwner == source.dictionaries.end())
            return fail("physical DICTIONARYVAR owner dictionary disappeared");
        const auto rejectedGraph = [&](const char* reason) {
            if (!seedDestination())
                return fail("could not reseed physical DICTIONARYVAR sentinel");
            if (writer.fileExport(
                    outputPath.string(), DRW::AC1024, binary, &source,
                    false, true, dx_dxfSourceTextPolicy::RequireValidSource,
                    DRW::DxfTextWritePolicy::RequireLossless,
                    dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                    dx_dwgReadCompletenessPolicy::AllowPartial)
                || !destinationEquals(sentinel))
                return fail(std::string("physical DICTIONARYVAR ") + reason
                    + " was accepted or replaced the destination");
            return true;
        };

        const auto firstEntry = std::find_if(
            mutableOwner->m_entries.begin(), mutableOwner->m_entries.end(),
            [&first](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle == first.handle;
            });
        if (firstEntry == mutableOwner->m_entries.end())
            return fail("physical DICTIONARYVAR owner key disappeared");
        const std::size_t firstEntryIndex = static_cast<std::size_t>(
            firstEntry - mutableOwner->m_entries.begin());
        const DRW_Dictionary::Entry originalEntry = *firstEntry;
        auto secondOwnerEntry = std::find_if(
            mutableOwner->m_entries.begin(), mutableOwner->m_entries.end(),
            [&first](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle != first.handle;
            });
        if (secondOwnerEntry == mutableOwner->m_entries.end())
            return fail("physical DICTIONARYVAR alias target is missing");
        const std::uint32_t secondHandle = secondOwnerEntry->m_handle;
        firstEntry->m_handle = secondHandle;
        if (!rejectedGraph("owner-key alias"))
            return false;
        firstEntry->m_handle = originalEntry.m_handle;

        mutableOwner->m_entries.erase(mutableOwner->m_entries.begin()
                                      + static_cast<std::ptrdiff_t>(firstEntryIndex));
        if (!rejectedGraph("missing owner key"))
            return false;
        mutableOwner->m_entries.insert(mutableOwner->m_entries.begin()
                + static_cast<std::ptrdiff_t>(firstEntryIndex), originalEntry);

        if (!exportPartial())
            return fail("corrected physical DICTIONARYVAR set could not retry on the same adapter");

        const auto mapHandle = [&writer](std::uint32_t sourceHandle,
                                         std::uint32_t& outputHandle) {
            outputHandle = 0u;
            if (sourceHandle == 0u) {
                outputHandle = 0u;
                return true;
            }
            if (sourceHandle == DRW::NoHandle
                || writer.ambiguousHandles.count(sourceHandle) != 0u)
                return false;
            const auto found = writer.remappedHandles.find(sourceHandle);
            if (found == writer.remappedHandles.end()
                || found->second == 0u || found->second == DRW::NoHandle)
                return false;
            outputHandle = found->second;
            return true;
        };

        std::uint32_t outputRootHandle = 0u;
        std::uint32_t outputOwnerHandle = 0u;
        if (!mapHandle(source.namedObjectDictionary.handle, outputRootHandle)
            || !mapHandle(sourceOwner.handle, outputOwnerHandle))
            return fail("physical DICTIONARYVAR NOD/owner identities lack staged output bindings");
        for (const auto& sourceEntry : sourceOwners) {
            std::uint32_t outputHandle = 0u;
            if (!mapHandle(sourceEntry.first, outputHandle))
                return fail("physical DICTIONARYVAR source lacks a staged object identity");
        }

        dx_iface outputReader;
        dx_data output;
        PhysicalDictionaryVarByHandle outputByHandle;
        PhysicalDictionaryByHandle outputDictionaries;
        if (!outputReader.fileImport(outputPath.string(), &output, false)
            || output.sourceFormat != dx_source_format::DXF
            || output.sourceVersion != DRW::AC1024
            || output.dictionaryVars.size() != sourceOwners.size()
            || !indexPhysicalDictionaryVarSource(
                output, outputByHandle, outputDictionaries)
            || !output.hasNamedObjectDictionary
            || output.namedObjectDictionary.handle != outputRootHandle)
            return fail("physical DICTIONARYVAR output did not reopen with the expected rooted graph");

        const auto outputOwnerFound = outputDictionaries.find(outputOwnerHandle);
        if (outputOwnerFound == outputDictionaries.end()
            || outputOwnerFound->second == &output.namedObjectDictionary
            || outputOwnerFound->second->parentHandle != outputRootHandle
            || outputOwnerFound->second->m_entries.size()
                != sourceOwner.m_entries.size())
            return fail("physical output AcDbVariableDictionary owner is incomplete");
        const DRW_Dictionary& outputOwner = *outputOwnerFound->second;
        const auto outputRootEntry = std::find_if(
            output.namedObjectDictionary.m_entries.begin(),
            output.namedObjectDictionary.m_entries.end(),
            [outputOwnerHandle](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "AcDbVariableDictionary"
                    && entry.m_handle == outputOwnerHandle;
            });
        if (outputRootEntry == output.namedObjectDictionary.m_entries.end()
            || std::count_if(output.namedObjectDictionary.m_entries.begin(),
                output.namedObjectDictionary.m_entries.end(),
                [outputOwnerHandle](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "AcDbVariableDictionary"
                        && entry.m_handle == outputOwnerHandle;
                }) != 1)
            return fail("physical output NOD key does not uniquely bind AcDbVariableDictionary");

        std::set<std::uint32_t> outputIdentities;
        for (const auto& sourceEntry : sourceOwners) {
            const std::uint32_t sourceHandle = sourceEntry.first;
            const VariableOwner& expected = sourceEntry.second;
            std::uint32_t mappedHandle = 0u;
            if (!mapHandle(sourceHandle, mappedHandle)
                || !outputIdentities.insert(mappedHandle).second)
                return fail("physical DICTIONARYVAR source identity mapping is ambiguous");
            const auto actualFound = outputByHandle.find(mappedHandle);
            if (actualFound == outputByHandle.end())
                return fail("physical DICTIONARYVAR staged identity is absent from readback");
            const DRW_DictionaryVar& actual = *actualFound->second;
            std::uint32_t mappedParent = 0u;
            std::uint32_t mappedXdict = 0u;
            if (!mapHandle(expected.value->parentHandle, mappedParent)
                || !mapHandle(expected.value->xDictHandle, mappedXdict)
                || actual.parentHandle != mappedParent
                || actual.parentHandle != outputOwnerHandle
                || actual.m_schema != expected.value->m_schema
                || actual.m_value != expected.value->m_value
                || actual.name != expected.value->name
                || actual.flags != expected.value->flags
                || actual.xDictHandle != mappedXdict
                || actual.reactorHandles.size()
                    != expected.value->reactorHandles.size()
                || actual.extData.size() != expected.value->extData.size())
                return fail("physical DICTIONARYVAR common or typed fields changed on readback");
            for (std::size_t index = 0;
                 index < expected.value->reactorHandles.size(); ++index) {
                std::uint32_t mappedReactor = 0u;
                if (!mapHandle(expected.value->reactorHandles[index],
                               mappedReactor)
                    || actual.reactorHandles[index] != mappedReactor)
                    return fail("physical DICTIONARYVAR reactor role changed on readback");
            }
            const auto sourceKey = std::find_if(
                sourceOwner.m_entries.begin(), sourceOwner.m_entries.end(),
                [&expected](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expected.key;
                });
            const auto outputKey = std::find_if(
                outputOwner.m_entries.begin(), outputOwner.m_entries.end(),
                [&expected](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == expected.key;
                });
            if (sourceKey == sourceOwner.m_entries.end()
                || sourceKey->m_handle != sourceHandle
                || outputKey == outputOwner.m_entries.end()
                || std::count_if(outputOwner.m_entries.begin(),
                    outputOwner.m_entries.end(), [&expected](
                        const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == expected.key;
                    }) != 1
                || outputKey->m_handle != mappedHandle)
                return fail("physical DICTIONARYVAR owner key does not bind its staged identity");
        }
        const auto dictionaryVarClass = std::find_if(
            output.dxfClasses.begin(), output.dxfClasses.end(),
            [](const DRW_Class& value) {
                return value.recName == "DICTIONARYVAR"
                    && value.className == "AcDbDictionaryVar";
            });
        const std::size_t dictionaryVarClassCount =
            static_cast<std::size_t>(std::count_if(
                output.dxfClasses.begin(), output.dxfClasses.end(),
                [](const DRW_Class& value) {
                    return value.recName == "DICTIONARYVAR"
                        && value.className == "AcDbDictionaryVar";
                }));
        if (outputIdentities.size() != 8u
            || outputIdentities.size() != outputByHandle.size()
            || dictionaryVarClassCount != 1u
            || dictionaryVarClass == output.dxfClasses.end()
            || dictionaryVarClass->instanceCount != 8)
            return fail("physical DICTIONARYVAR output identity or class-instance census changed");

        std::cerr << "Physical DICTIONARYVAR "
                  << (binary ? "binary" : "ASCII")
                  << " readback passed: 8 source identities, NOD/dictionary "
                     "owner keys, schema/value fields, reactors, atomic refusal, "
                     "and same-adapter retry.\n";
        return true;
    };
    return outputEncoding(false) && outputEncoding(true);
}
}

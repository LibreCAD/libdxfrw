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
bool mLeaderStyleDuplicateSingletonFields() {
    constexpr std::array<int, 48> singletonFields{{
        2, 3, 5, 40, 41, 42, 43, 44, 45, 46, 47, 49, 70, 90, 91, 92,
        140, 141, 142, 143, 170, 171, 172, 173, 174, 175, 176, 177,
        178, 179, 271, 272, 273, 290, 291, 292, 293, 294, 295, 296,
        297, 298, 300, 330, 340, 341, 342, 343
    }};
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto scratch = std::filesystem::temp_directory_path()
        / ("libdxfrw-mleaderstyle-duplicate-fields-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error)
        return fail("could not reserve MLEADERSTYLE duplicate-field scratch");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    const auto generate = [&](const std::filesystem::path& path, int code,
                              bool binary) {
        const auto ascii = binary
            ? std::filesystem::path(path.string() + ".ascii") : path;
        if (!generateRootMLeaderStyleControl(ascii, false, true, 0, false,
                false, 0.0, 0.0, true, 25, false, true, false, true, false))
            return false;
        std::ifstream input(ascii, std::ios::binary);
        if (!input)
            return false;
        std::string drawing{
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>()};
        if (!duplicateMLeaderStyleAsciiInteger(drawing, code))
            return false;
        if (binary)
            return writeBinaryDxfControl(path.string(), drawing, "AC1027");
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        return output && static_cast<bool>(output.write(
            drawing.data(), static_cast<std::streamsize>(drawing.size())));
    };

    dx_iface reader;
    for (const int code : singletonFields) {
        for (const bool binary : {false, true}) {
            const auto path = scratch / ("duplicate-"
                + std::to_string(code)
                + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!generate(path, code, binary))
                return fail("could not create duplicate MLEADERSTYLE field "
                            + std::to_string(code));
            dx_data rejected;
            if (reader.fileImport(path.string(), &rejected, false)
                || !rejected.mLeaderStyles.empty())
                return fail("MLEADERSTYLE accepted repeated singleton group "
                            + std::to_string(code));
        }
    }

    const auto valid = scratch / "valid.dxf";
    if (!generateRootMLeaderStyleControl(valid, false, true, 0, false,
            false, 0.0, 0.0, true, 25, false, true, false, true, false))
        return fail("could not create corrected MLEADERSTYLE retry source");
    dx_data corrected;
    if (!reader.fileImport(valid.string(), &corrected, false)
        || corrected.mLeaderStyles.size() != 1u)
        return fail("corrected MLEADERSTYLE source did not retry through the same adapter");
    return true;
}

bool mLeaderStyleRootedReadbackMatches(
        const dx_data& data, bool expectTypedClass,
        double expectedTextHeight, bool expectReferences) {
        if (!data.hasNamedObjectDictionary)
            return false;
        const auto rootEntry = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MLEADERSTYLE";
            });
        const std::size_t rootEntryCount = static_cast<std::size_t>(
            std::count_if(
                data.namedObjectDictionary.m_entries.begin(),
                data.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLEADERSTYLE";
                }));
        if (rootEntry == data.namedObjectDictionary.m_entries.end()
            || rootEntryCount != 1u
            || data.namedObjectDictionary.parentHandle != 0u)
            return false;
        const auto dictionary = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [&data, &rootEntry](const DRW_Dictionary& candidate) {
                return candidate.handle == rootEntry->m_handle
                    && candidate.parentHandle
                        == data.namedObjectDictionary.handle;
            });
        if (dictionary == data.dictionaries.end()
            || dictionary->m_entries.size() != 2u
            || data.mLeaderStyles.size() != 2u)
            return false;
        for (const auto& expectedEntry : std::array<std::pair<const char*,
                                                              double>, 2>{{
                 {"STANDARD", expectedTextHeight},
                 {"SECONDARY", 0.0}}}) {
            const auto entry = std::find_if(
                dictionary->m_entries.begin(), dictionary->m_entries.end(),
                [&expectedEntry](const DRW_Dictionary::Entry& candidate) {
                    return candidate.m_name == expectedEntry.first;
                });
            if (entry == dictionary->m_entries.end())
                return false;
            const auto style = std::find_if(
                data.mLeaderStyles.begin(), data.mLeaderStyles.end(),
                [&expectedEntry, &entry, &dictionary](
                        const DRW_MLeaderStyle& candidate) {
                    return candidate.handle == entry->m_handle
                        && candidate.parentHandle == dictionary->handle
                        && (candidate.name.empty()
                            || candidate.name == expectedEntry.first);
                });
            if (style == data.mLeaderStyles.end()
                || std::count_if(data.mLeaderStyles.begin(),
                    data.mLeaderStyles.end(), [&entry, &dictionary](
                        const DRW_MLeaderStyle& candidate) {
                        return candidate.handle == entry->m_handle
                            && candidate.parentHandle == dictionary->handle;
                    }) != 1
                || style->textHeight != expectedEntry.second)
                return false;
        }
        const auto styleClass = std::find_if(
            data.dxfClasses.begin(), data.dxfClasses.end(),
            [](const DRW_Class& candidate) {
                return candidate.className == "AcDbMLeaderStyle"
                    && candidate.recName == "MLEADERSTYLE";
            });
        if (styleClass == data.dxfClasses.end()
            || styleClass->instanceCount != 2)
            return false;
        if (expectTypedClass
            && styleClass->appName != "ACDB_MLEADERSTYLE_CLASS")
            return false;
        if (expectReferences) {
            for (const DRW_MLeaderStyle& style : data.mLeaderStyles) {
                const std::size_t lineTypeMatches = static_cast<std::size_t>(
                    std::count_if(data.lineTypes.begin(), data.lineTypes.end(),
                        [&style](const DRW_LType& candidate) {
                            return candidate.handle
                                == style.leaderLineTypeHandle.ref;
                        }));
                const std::size_t textStyleMatches = static_cast<std::size_t>(
                    std::count_if(data.textStyles.begin(), data.textStyles.end(),
                        [&style](const DRW_Textstyle& candidate) {
                            return candidate.handle == style.textStyleHandle.ref;
                        }));
                const std::size_t arrowBlockMatches = static_cast<std::size_t>(
                    std::count_if(data.blockRecords.begin(), data.blockRecords.end(),
                        [&style](const DRW_Block_Record& candidate) {
                            return candidate.handle
                                == style.arrowHeadBlockHandle.ref;
                        }));
                const std::size_t contentBlockMatches = static_cast<std::size_t>(
                    std::count_if(data.blockRecords.begin(), data.blockRecords.end(),
                        [&style](const DRW_Block_Record& candidate) {
                            return candidate.handle == style.blockHandle.ref;
                        }));
                if (lineTypeMatches != 1u || textStyleMatches != 1u
                    || arrowBlockMatches != 1u || contentBlockMatches != 1u)
                    return false;
            }
        }
        return true;
}

bool rootMLeaderStyleGraphAndAdmissionControls(
        const std::filesystem::path& directory, bool binary) {
    const std::string encoding = binary ? "bin" : "ascii";
    const auto source = directory
        / ("root-mleaderstyle-source-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(source, binary, true, 0, false,
                                         true))
        return false;

    dx_data imported;
    dx_iface reader;
    if (!reader.fileImport(source.string(), &imported, false)
        || !imported.hasSingleSuccessfulNamedResourceImport()
        || !imported.hasNamedObjectDictionary
        || imported.namedObjectDictionary.handle != 0xCu
        || imported.mLeaderStyles.size() != 2u
        || imported.rawNamedResourceObjects.size() != 2u)
        return fail("NOD-rooted MLEADERSTYLE source identity did not import");
    const auto sourceStandard = std::find_if(
        imported.mLeaderStyles.begin(), imported.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& style) {
            return style.handle == 0x1Cu && style.name == "STANDARD";
        });
    const auto sourceSecondary = std::find_if(
        imported.mLeaderStyles.begin(), imported.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& style) {
            return style.handle == 0x2Cu && style.name == "SECONDARY";
        });
    const auto rawStandard = std::find_if(
        imported.rawNamedResourceObjects.begin(),
        imported.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& object) {
            return object.name == "MLEADERSTYLE" && object.handle == 0x1Cu;
        });
    const auto rawSecondary = std::find_if(
        imported.rawNamedResourceObjects.begin(),
        imported.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& object) {
            return object.name == "MLEADERSTYLE" && object.handle == 0x2Cu;
        });
    if (sourceStandard == imported.mLeaderStyles.end()
        || sourceSecondary == imported.mLeaderStyles.end()
        || sourceStandard->parentHandle != 0xAu
        || sourceSecondary->parentHandle != 0xAu
        || rawStandard == imported.rawNamedResourceObjects.end()
        || rawSecondary == imported.rawNamedResourceObjects.end()
        || rawStandard->parentHandle != 0xAu
        || rawSecondary->parentHandle != 0xAu)
        return fail("NOD-rooted MLEADERSTYLE source identity did not import");



    const auto rejectMLeaderRootConflictAndRetry =
        [&source, &directory, &encoding, binary](
                const std::string& rootName, const std::string& suffix,
                const std::string& label) {
            dx_data invalidCandidate;
            dx_iface invalidReader;
            if (!invalidReader.fileImport(source.string(), &invalidCandidate,
                                          false))
                return fail("could not reload MLEADERSTYLE source for "
                            + label);
            const auto canonicalRoot = std::find_if(
                invalidCandidate.namedObjectDictionary.m_entries.begin(),
                invalidCandidate.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_MLEADERSTYLE";
                });
            if (canonicalRoot
                == invalidCandidate.namedObjectDictionary.m_entries.end())
                return fail("could not find MLEADERSTYLE source root for "
                            + label);
            invalidCandidate.namedObjectDictionary.m_entries.push_back(
                {rootName, canonicalRoot->m_handle});

            const auto output = directory
                / ("root-mleaderstyle-cardinality-" + suffix + "-"
                   + encoding + ".dxf");
            const std::string sentinel =
                "existing MLEADERSTYLE root output survives\n";
            {
                std::ofstream previous(output,
                    std::ios::binary | std::ios::trunc);
                if (!previous || !(previous << sentinel))
                    return fail("could not seed MLEADERSTYLE root refusal for "
                                + label);
            }
            dx_iface retryWriter;
            if (retryWriter.fileExport(output.string(), DRW::AC1027, binary,
                    &invalidCandidate, false, true))
                return fail("ambiguous MLEADERSTYLE root " + label
                            + " unexpectedly exported");
            {
                std::ifstream previous(output, std::ios::binary);
                const std::string contents{
                    std::istreambuf_iterator<char>(previous),
                    std::istreambuf_iterator<char>()};
                if (previous.bad() || contents != sentinel)
                    return fail("ambiguous MLEADERSTYLE root " + label
                                + " replaced the destination");
            }

            dx_data correctedSource;
            dx_iface correctedSourceReader;
            if (!correctedSourceReader.fileImport(source.string(),
                    &correctedSource, false)
                || !retryWriter.fileExport(output.string(), DRW::AC1027,
                    binary, &correctedSource, false, true))
                return fail("corrected MLEADERSTYLE root did not retry after "
                            + label + ": "
                            + retryWriter.extensionGraphFailureDetail());
            dx_data correctedReadback;
            dx_iface correctedReader;
            if (!correctedReader.fileImport(output.string(),
                    &correctedReadback, false)
                || !mLeaderStyleRootedReadbackMatches(correctedReadback, true, 0.0, true))
                return fail("corrected MLEADERSTYLE root lost its graph after "
                            + label);
            return true;
        };
    if (!rejectMLeaderRootConflictAndRetry("acad_mleaderstyle", "duplicate",
            "a case-folded duplicate root key")
        || !rejectMLeaderRootConflictAndRetry(
            "ACAD_MLEADERSTYLE_ALIAS", "alias",
            "an alias to the same dictionary"))
        return false;

    DRW_Class staleClass;
    if (!dxfRW::dxfClassForRecordName("MLEADERSTYLE", staleClass))
        return fail("could not construct MLEADERSTYLE source CLASS row");
    staleClass.instanceCount = 73;
    const auto importedClass = std::find_if(
        imported.dxfClasses.begin(), imported.dxfClasses.end(),
        [](const DRW_Class& candidate) {
            return candidate.recName == "MLEADERSTYLE"
                || candidate.className == "AcDbMLeaderStyle";
        });
    if (importedClass == imported.dxfClasses.end())
        imported.dxfClasses.push_back(staleClass);
    else
        *importedClass = staleClass;

    const auto rawOutput = directory
        / ("root-mleaderstyle-raw-" + encoding + ".dxf");
    dx_iface rawWriter;
    if (!rawWriter.fileExport(rawOutput.string(), DRW::AC1027, binary,
                              &imported, false, true))
        return fail("strict DXF-source root MLEADERSTYLE export failed: "
            + rawWriter.extensionGraphFailureDetail());
    dx_data rawReadback;
    dx_iface rawReader;
    if (!rawReader.fileImport(rawOutput.string(), &rawReadback, false)
        || !mLeaderStyleRootedReadbackMatches(rawReadback, true, 0.0, true)
        || rawReadback.rawNamedResourceObjects.size() != 2u
        || std::none_of(rawReadback.rawNamedResourceObjects.begin(),
                        rawReadback.rawNamedResourceObjects.end(),
                        [](const DRW_RawDxfObject& object) {
                            return std::any_of(object.groups.begin(),
                                object.groups.end(),
                                [](const DRW_Variant& group) {
                                    return group.code() == 302
                                        && group.type() == DRW_Variant::STRING
                                        && group.c_str() != nullptr
                                        && (std::string(group.c_str())
                                                == "preserve-mleader-opaque-tag"
                                            || std::string(group.c_str())
                                                == "preserve-second-mleader-opaque-tag");
                                });
                        }))
        return fail("raw MLEADERSTYLE export lost rooted graph or opaque data");

    std::vector<std::pair<std::string, std::string>> objectRecordOrder;
    if (!readDxfObjectsRecordOrder(rawOutput, binary, objectRecordOrder)
        || objectRecordOrder.empty()
        || objectRecordOrder.front().first != "DICTIONARY"
        || objectRecordOrder.front().second
            != std::to_string(rawReadback.namedObjectDictionary.handle)
        || rawReadback.namedObjectDictionary.parentHandle != 0u)
        return fail("MLEADERSTYLE output did not emit the actual NOD first");
    std::set<std::string> emittedMLeaderStyleObjectHandles;
    for (const auto& record : objectRecordOrder) {
        if (record.second.empty()
            || !emittedMLeaderStyleObjectHandles.insert(record.second).second)
            return fail("MLEADERSTYLE output has a missing or duplicate OBJECTS handle");
    }
    const auto mleaderRootEntry = std::find_if(
        rawReadback.namedObjectDictionary.m_entries.begin(),
        rawReadback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLEADERSTYLE";
        });
    if (mleaderRootEntry
        == rawReadback.namedObjectDictionary.m_entries.end())
        return fail("MLEADERSTYLE output lost its NOD root entry before order check");
    const auto mleaderRootDictionary = std::find_if(
        rawReadback.dictionaries.begin(), rawReadback.dictionaries.end(),
        [&rawReadback, &mleaderRootEntry](
                const DRW_Dictionary& dictionary) {
            return dictionary.handle == mleaderRootEntry->m_handle
                && dictionary.parentHandle
                    == rawReadback.namedObjectDictionary.handle;
        });
    if (mleaderRootDictionary == rawReadback.dictionaries.end())
        return fail("MLEADERSTYLE output lost its NOD-owned dictionary before order check");
    const auto recordIndex = [&objectRecordOrder](
            const char* recordName, std::uint32_t handle) {
        const std::string handleText = std::to_string(handle);
        const auto found = std::find_if(objectRecordOrder.begin(),
            objectRecordOrder.end(), [&recordName, &handleText](
                const auto& record) {
                return record.first == recordName
                    && record.second == handleText;
            });
        return found == objectRecordOrder.end()
            ? objectRecordOrder.size()
            : static_cast<std::size_t>(found - objectRecordOrder.begin());
    };
    const std::size_t rootDictionaryIndex = recordIndex(
        "DICTIONARY", mleaderRootDictionary->handle);
    if (rootDictionaryIndex == objectRecordOrder.size())
        return fail("MLEADERSTYLE root dictionary is absent from OBJECTS order");
    for (const DRW_MLeaderStyle& style : rawReadback.mLeaderStyles) {
        const std::size_t styleIndex = recordIndex("MLEADERSTYLE",
                                                   style.handle);
        if (styleIndex == objectRecordOrder.size()
            || rootDictionaryIndex >= styleIndex)
            return fail("MLEADERSTYLE was emitted before its owning root dictionary");
    }

    dx_data filteredStyle;
    if (!reader.fileImport(source.string(), &filteredStyle, false))
        return fail("could not reload filtered MLEADERSTYLE control");
    auto filteredDictionary = std::find_if(
        filteredStyle.dictionaries.begin(), filteredStyle.dictionaries.end(),
        [](const DRW_Dictionary& candidate) {
            return candidate.handle == 0xAu;
        });
    if (filteredDictionary == filteredStyle.dictionaries.end())
        return fail("could not locate rooted MLEADERSTYLE dictionary");
    const auto filteredEntry = std::find_if(
        filteredDictionary->m_entries.begin(),
        filteredDictionary->m_entries.end(),
        [](const DRW_Dictionary::Entry& candidate) {
            return candidate.m_name == "SECONDARY"
                && candidate.m_handle == 0x2Cu;
        });
    if (filteredEntry == filteredDictionary->m_entries.end())
        return fail("could not locate SECONDARY MLEADERSTYLE root edge");
    const std::size_t filteredEntryIndex = static_cast<std::size_t>(
        std::distance(filteredDictionary->m_entries.begin(), filteredEntry));
    const DRW_Dictionary::Entry savedFilteredEntry = *filteredEntry;
    filteredDictionary->m_entries.erase(filteredEntry);
    const auto filteredOutput = directory
        / ("root-mleaderstyle-filtered-" + encoding + ".dxf");
    const std::string filteredSentinel = "existing filtered output survives\n";
    { std::ofstream previous(filteredOutput); previous << filteredSentinel; }
    dx_iface filteredWriter;
    const bool filteredExported = filteredWriter.fileExport(
        filteredOutput.string(), DRW::AC1027, binary,
        &filteredStyle, false, true);
    if (filteredExported)
        return fail("filtered MLEADERSTYLE set was emitted incompletely");
    std::ifstream filteredInput(filteredOutput, std::ios::binary);
    const std::string filteredPreserved(
        (std::istreambuf_iterator<char>(filteredInput)),
        std::istreambuf_iterator<char>());
    if (filteredPreserved != filteredSentinel)
        return fail("filtered MLEADERSTYLE refusal replaced destination");
    filteredDictionary->m_entries.insert(
        filteredDictionary->m_entries.begin()
            + static_cast<std::ptrdiff_t>(filteredEntryIndex),
        savedFilteredEntry);
    if (!filteredWriter.fileExport(filteredOutput.string(), DRW::AC1027,
            binary, &filteredStyle, false, true))
        return fail("filtered MLEADERSTYLE same-adapter retry failed: "
            + filteredWriter.extensionGraphFailureDetail());
    dx_data filteredReadback;
    dx_iface filteredReader;
    if (!filteredReader.fileImport(filteredOutput.string(), &filteredReadback,
            false)
        || !mLeaderStyleRootedReadbackMatches(filteredReadback, true, 0.0, true))
        return fail("corrected MLEADERSTYLE root retry lost exact count or graph");

    dx_data duplicateClasses;
    if (!reader.fileImport(source.string(), &duplicateClasses, false))
        return fail("could not reload duplicate MLEADERSTYLE CLASS control");
    DRW_Class canonicalClass;
    if (!dxfRW::dxfClassForRecordName("MLEADERSTYLE", canonicalClass))
        return fail("could not construct canonical MLEADERSTYLE CLASS row");
    canonicalClass.instanceCount = 73;
    duplicateClasses.dxfClasses = {canonicalClass, canonicalClass};
    const auto duplicateClassOutput = directory
        / ("root-mleaderstyle-duplicate-class-" + encoding + ".dxf");
    const std::string classSentinel = "existing class output must survive\n";
    { std::ofstream previous(duplicateClassOutput); previous << classSentinel; }
    dx_iface duplicateClassWriter;
    if (duplicateClassWriter.fileExport(duplicateClassOutput.string(),
            DRW::AC1027, binary, &duplicateClasses, false, true))
        return fail("duplicate MLEADERSTYLE CLASS rows were accepted");
    std::ifstream duplicateClassInput(duplicateClassOutput, std::ios::binary);
    const std::string duplicateClassPreserved(
        (std::istreambuf_iterator<char>(duplicateClassInput)),
        std::istreambuf_iterator<char>());
    if (duplicateClassPreserved != classSentinel)
        return fail("duplicate MLEADERSTYLE CLASS refusal replaced destination");
    duplicateClasses.dxfClasses = {canonicalClass};
    if (!duplicateClassWriter.fileExport(duplicateClassOutput.string(),
            DRW::AC1027, binary, &duplicateClasses, false, true))
        return fail("same-adapter MLEADERSTYLE CLASS retry failed after repair: "
            + duplicateClassWriter.extensionGraphFailureDetail());
    dx_data correctedClassReadback;
    dx_iface correctedClassReader;
    if (!correctedClassReader.fileImport(duplicateClassOutput.string(),
            &correctedClassReadback, false)
        || !mLeaderStyleRootedReadbackMatches(correctedClassReadback, true, 0.0, true))
        return fail("corrected MLEADERSTYLE CLASS retry did not recompute count");

    dx_data wrongClassIdentity;
    if (!reader.fileImport(source.string(), &wrongClassIdentity, false))
        return fail("could not reload MLEADERSTYLE CLASS identity control");
    DRW_Class wrongClass;
    if (!dxfRW::dxfClassForRecordName("MLEADERSTYLE", wrongClass))
        return fail("could not construct wrong MLEADERSTYLE CLASS control");
    wrongClass.className = "AcDbNotMLeaderStyle";
    wrongClassIdentity.dxfClasses = {wrongClass};
    const auto wrongClassOutput = directory
        / ("root-mleaderstyle-wrong-class-" + encoding + ".dxf");
    { std::ofstream previous(wrongClassOutput); previous << classSentinel; }
    dx_iface wrongClassWriter;
    if (wrongClassWriter.fileExport(wrongClassOutput.string(), DRW::AC1027,
            binary, &wrongClassIdentity, false, true))
        return fail("conflicting MLEADERSTYLE CLASS identity was accepted");
    std::ifstream wrongClassInput(wrongClassOutput, std::ios::binary);
    const std::string wrongClassPreserved(
        (std::istreambuf_iterator<char>(wrongClassInput)),
        std::istreambuf_iterator<char>());
    if (wrongClassPreserved != classSentinel)
        return fail("conflicting MLEADERSTYLE CLASS refusal replaced destination");

    dx_data typedSource;
    if (!reader.fileImport(source.string(), &typedSource, false))
        return fail("could not reload root MLEADERSTYLE typed-output control");
    typedSource.rawNamedResourceObjects.clear();
    typedSource.sourceFormat = dx_source_format::DWG;
    typedSource.sourceVersion = DRW::AC1027;
    // This synthetic receipt exercises the DWG typed serializer only; it is
    // not a real DWG read or external support evidence.
    setSyntheticNamedResourceDwgReceipt(typedSource, DRW::AC1027);
    typedSource.mLeaderStyles.front().textHeight = 4.5;
    const auto typedOutput = directory
        / ("root-mleaderstyle-typed-" + encoding + ".dxf");
    const std::string syntheticReadSentinel =
        "synthetic MLEADERSTYLE read must preserve destination\n";
    { std::ofstream previous(typedOutput); previous << syntheticReadSentinel; }
    dx_iface typedWriter;
    if (typedWriter.fileExport(typedOutput.string(), DRW::AC1027, binary,
                               &typedSource, false, true))
        return fail("synthetic MLEADERSTYLE receipt authorized strict DWG output");
    std::ifstream syntheticReadInput(typedOutput, std::ios::binary);
    const std::string syntheticReadPreserved(
        (std::istreambuf_iterator<char>(syntheticReadInput)),
        std::istreambuf_iterator<char>());
    if (syntheticReadPreserved != syntheticReadSentinel)
        return fail("incomplete MLEADERSTYLE DWG read refusal replaced destination");

    dx_data wrongOwner;
    if (!reader.fileImport(source.string(), &wrongOwner, false))
        return fail("could not reload MLEADERSTYLE wrong-owner control");
    wrongOwner.mLeaderStyles.front().parentHandle = 0xBu;
    const auto rejectedOutput = directory
        / ("root-mleaderstyle-rejected-" + encoding + ".dxf");
    const std::string sentinel = "existing output must survive\n";
    { std::ofstream previous(rejectedOutput); previous << sentinel; }
    dx_iface rejectingWriter;
    if (rejectingWriter.fileExport(rejectedOutput.string(), DRW::AC1027,
                                   binary, &wrongOwner, false, true))
        return fail("wrong-owner MLEADERSTYLE/raw carrier pair was accepted");
    std::ifstream preservedInput(rejectedOutput, std::ios::binary);
    const std::string preserved((std::istreambuf_iterator<char>(preservedInput)),
                                std::istreambuf_iterator<char>());
    if (preserved != sentinel)
        return fail("wrong-owner MLEADERSTYLE rejection replaced the destination");
    wrongOwner.mLeaderStyles.front().parentHandle = 0xAu;
    if (!rejectingWriter.fileExport(rejectedOutput.string(), DRW::AC1027,
                                    binary, &wrongOwner, false, true))
        return fail("same-adapter corrected MLEADERSTYLE owner retry failed: "
            + rejectingWriter.extensionGraphFailureDetail());
    dx_data correctedOwnerReadback;
    dx_iface correctedOwnerReader;
    if (!correctedOwnerReader.fileImport(rejectedOutput.string(),
                                         &correctedOwnerReadback, false)
        || !mLeaderStyleRootedReadbackMatches(correctedOwnerReadback, true, 0.0, true))
        return fail("corrected MLEADERSTYLE owner retry did not emit a closed graph");

    dx_data unresolvedReference;
    if (!reader.fileImport(source.string(), &unresolvedReference, false))
        return fail("could not reload MLEADERSTYLE reference control");
    const std::uint32_t validLeaderLineTypeHandle =
        unresolvedReference.mLeaderStyles.front().leaderLineTypeHandle.ref;
    unresolvedReference.mLeaderStyles.front().leaderLineTypeHandle.ref = 0x55u;
    const auto unresolvedOutput = directory
        / ("root-mleaderstyle-unresolved-" + encoding + ".dxf");
    { std::ofstream previous(unresolvedOutput); previous << sentinel; }
    dx_iface unresolvedWriter;
    if (unresolvedWriter.fileExport(unresolvedOutput.string(), DRW::AC1027,
                                     binary, &unresolvedReference, false, true))
        return fail("unclosed MLEADERSTYLE property reference was accepted");
    std::ifstream unresolvedInput(unresolvedOutput, std::ios::binary);
    const std::string unresolvedPreserved(
        (std::istreambuf_iterator<char>(unresolvedInput)),
        std::istreambuf_iterator<char>());
    if (unresolvedPreserved != sentinel)
        return fail("unclosed MLEADERSTYLE rejection replaced the destination");
    unresolvedReference.mLeaderStyles.front().leaderLineTypeHandle.ref =
        validLeaderLineTypeHandle;
    if (!unresolvedWriter.fileExport(unresolvedOutput.string(), DRW::AC1027,
                                     binary, &unresolvedReference, false, true))
        return fail("same-adapter corrected MLEADERSTYLE reference retry failed: "
            + unresolvedWriter.extensionGraphFailureDetail());
    dx_data correctedReferenceReadback;
    dx_iface correctedReferenceReader;
    if (!correctedReferenceReader.fileImport(unresolvedOutput.string(),
                                            &correctedReferenceReadback, false)
        || !mLeaderStyleRootedReadbackMatches(correctedReferenceReadback, true, 0.0, true))
        return fail("corrected MLEADERSTYLE reference retry did not emit a closed graph");

    for (int wrongKind = 1; wrongKind <= 4; ++wrongKind) {
        const auto wrongKindSource = directory
            / ("root-mleaderstyle-wrong-kind-source-"
               + std::to_string(wrongKind) + "-" + encoding + ".dxf");
        if (!generateRootMLeaderStyleControl(
                wrongKindSource, binary, true, wrongKind))
            return false;
        dx_data wrongKindData;
        if (!reader.fileImport(wrongKindSource.string(), &wrongKindData, false))
            return fail("could not import wrong-kind MLEADERSTYLE control ");
        const auto wrongKindOutput = directory
            / ("root-mleaderstyle-wrong-kind-" + std::to_string(wrongKind)
               + "-" + encoding + ".dxf");
        { std::ofstream previous(wrongKindOutput); previous << sentinel; }
        dx_iface wrongKindWriter;
        if (wrongKindWriter.fileExport(wrongKindOutput.string(), DRW::AC1027,
                                       binary, &wrongKindData, false, true))
            return fail("wrong-kind MLEADERSTYLE property target was accepted");
        std::ifstream wrongKindInput(wrongKindOutput, std::ios::binary);
        const std::string wrongKindPreserved(
            (std::istreambuf_iterator<char>(wrongKindInput)),
            std::istreambuf_iterator<char>());
        if (wrongKindPreserved != sentinel)
            return fail("wrong-kind MLEADERSTYLE rejection replaced destination");
    }

    return true;
}

bool rootMLeaderStyleTextHeightAndGapControls(
        const std::filesystem::path& directory,
        const std::string& encoding, bool binary) {
    const auto editSource = directory
        / ("root-mleaderstyle-text-height-source-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(editSource, binary, true, 0, false,
                                         true, 1.25))
        return false;
    dx_data editData;
    dx_iface editReader;
    if (!editReader.fileImport(editSource.string(), &editData, false)
        || !editData.hasSingleSuccessfulNamedResourceImport())
        return fail("could not import MLEADERSTYLE text-height edit source");
    auto editStyle = std::find_if(editData.mLeaderStyles.begin(),
        editData.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
            return candidate.handle == 0x1Cu
                && candidate.name == "STANDARD";
        });
    auto editRaw = std::find_if(editData.rawNamedResourceObjects.begin(),
        editData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (editStyle == editData.mLeaderStyles.end()
        || editStyle->textHeight != 1.25
        || editRaw == editData.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE text-height witness did not import as expected");
    const DRW_RawDxfObject originalEditRaw = *editRaw;
    const auto sourceHeight = std::find_if(editRaw->groups.begin(),
        editRaw->groups.end(), [](const DRW_Variant& field) {
            return field.code() == 45;
        });
    if (sourceHeight == editRaw->groups.end()
        || sourceHeight->type() != DRW_Variant::DOUBLE
        || sourceHeight->d_val() != 1.25)
        return fail("MLEADERSTYLE source has no unique group-45 witness");
    const std::size_t sourceHeightSlot = static_cast<std::size_t>(
        sourceHeight - editRaw->groups.begin());
    editStyle->textHeight = 4.5;

    const auto editOutput = directory
        / ("root-mleaderstyle-text-height-output-" + encoding + ".dxf");
    const std::string editSentinel =
        "existing MLEADERSTYLE text-height output survives\n";
    class LateMLeaderStyleWriter final : public dx_iface {
    public:
        bool mutateTextHeight{false};
        void writeObjects() override {
            if (mutateTextHeight && cData != nullptr) {
                const auto style = std::find_if(cData->mLeaderStyles.begin(),
                    cData->mLeaderStyles.end(),
                    [](const DRW_MLeaderStyle& candidate) {
                        return candidate.handle == 0x1Cu;
                    });
                if (style != cData->mLeaderStyles.end())
                    style->textHeight += 1.0;
            }
            dx_iface::writeObjects();
        }
    } editWriter;
    {
        std::ofstream previous(editOutput, std::ios::binary | std::ios::trunc);
        if (!previous || !(previous << editSentinel))
            return fail("could not seed MLEADERSTYLE text-height refusal");
    }
    editRaw->groups[sourceHeightSlot] = DRW_Variant(45, 2.25);
    if (editRaw->hasRawValues && !binary)
        editRaw->rawValues[sourceHeightSlot] = "2.25";
    if (editWriter.fileExport(editOutput.string(), DRW::AC1027, binary,
                              &editData, false, true))
        return fail("conflicting raw and typed MLEADERSTYLE group 45 was accepted");
    {
        std::ifstream previous(editOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != editSentinel)
            return fail("MLEADERSTYLE group-45 refusal replaced destination");
    }
    *editRaw = originalEditRaw;

    editWriter.mutateTextHeight = true;
    if (editWriter.fileExport(editOutput.string(), DRW::AC1027, binary,
                              &editData, false, true))
        return fail("late MLEADERSTYLE text-height mutation was published");
    {
        std::ifstream previous(editOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != editSentinel)
            return fail("late MLEADERSTYLE edit replaced destination");
    }
    editWriter.mutateTextHeight = false;
    editStyle->textHeight = 4.5;
    if (!editWriter.fileExport(editOutput.string(), DRW::AC1027, binary,
                               &editData, false, true))
        return fail("same-adapter MLEADERSTYLE text-height retry failed: "
            + editWriter.extensionGraphFailureDetail());
    dx_data editReadback;
    dx_iface editOutputReader;
    if (!editOutputReader.fileImport(editOutput.string(), &editReadback, false)
        || !mLeaderStyleRootedReadbackMatches(editReadback, true, 4.5, true))
        return fail("MLEADERSTYLE text-height output lost its rooted graph or value");
    const auto outputStyle = std::find_if(editReadback.mLeaderStyles.begin(),
        editReadback.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (outputStyle == editReadback.mLeaderStyles.end())
        return fail("MLEADERSTYLE output STANDARD identity is missing");
    const auto outputRaw = std::find_if(
        editReadback.rawNamedResourceObjects.begin(),
        editReadback.rawNamedResourceObjects.end(),
        [&outputStyle](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == outputStyle->handle;
        });
    if (outputRaw == editReadback.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE output raw body handle was not found");
    const auto emittedHeightCount = std::count_if(
        outputRaw->groups.begin(), outputRaw->groups.end(),
            [](const DRW_Variant& field) {
                return field.code() == 45
                    && field.type() == DRW_Variant::DOUBLE
                    && field.d_val() == 4.5;
            });
    const bool retainedOpaqueTag = std::any_of(
        outputRaw->groups.begin(), outputRaw->groups.end(),
            [](const DRW_Variant& field) {
                return field.code() == 302
                    && field.type() == DRW_Variant::STRING
                    && field.c_str() != nullptr
                    && std::string(field.c_str())
                        == "preserve-mleader-opaque-tag";
            });
    if (emittedHeightCount != 1 || !retainedOpaqueTag)
        return fail("MLEADERSTYLE output field/opaque-body proof failed: group45="
            + std::to_string(emittedHeightCount) + " opaque="
            + (retainedOpaqueTag ? "yes" : "no"));

    // Exercise both cross-format directions as the focused selector runs once
    // for each source encoding: ASCII→binary and binary→ASCII.
    const auto crossOutput = directory
        / ("root-mleaderstyle-text-height-cross-" + encoding + ".dxf");
    dx_iface crossWriter;
    if (!crossWriter.fileExport(crossOutput.string(), DRW::AC1027, !binary,
                                &editData, false, true))
        return fail("cross-format MLEADERSTYLE text-height export failed: "
            + crossWriter.extensionGraphFailureDetail());
    dx_data crossReadback;
    dx_iface crossReader;
    if (!crossReader.fileImport(crossOutput.string(), &crossReadback, false)
        || !mLeaderStyleRootedReadbackMatches(crossReadback, true, 4.5, true))
        return fail("cross-format MLEADERSTYLE output lost its rooted graph or value");

    // A separate witness proves the group-42 landingGap field without
    // broadening the selected transaction to multiple simultaneous edits.
    const auto gapSource = directory
        / ("root-mleaderstyle-landing-gap-source-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(gapSource, binary, true, 0, false,
                                         true, 0.0, 1.25))
        return false;
    dx_data gapData;
    dx_iface gapReader;
    if (!gapReader.fileImport(gapSource.string(), &gapData, false)
        || !gapData.hasSingleSuccessfulNamedResourceImport())
        return fail("could not import MLEADERSTYLE landing-gap source");
    auto gapStyle = std::find_if(gapData.mLeaderStyles.begin(),
        gapData.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
            return candidate.handle == 0x1Cu
                && candidate.name == "STANDARD";
        });
    auto gapRaw = std::find_if(gapData.rawNamedResourceObjects.begin(),
        gapData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (gapStyle == gapData.mLeaderStyles.end()
        || gapStyle->landingGap != 1.25
        || gapRaw == gapData.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE landing-gap witness did not import");
    const DRW_RawDxfObject originalGapRaw = *gapRaw;
    const auto sourceGap = std::find_if(gapRaw->groups.begin(),
        gapRaw->groups.end(), [](const DRW_Variant& field) {
            return field.code() == 42;
        });
    if (sourceGap == gapRaw->groups.end()
        || sourceGap->type() != DRW_Variant::DOUBLE
        || sourceGap->d_val() != 1.25)
        return fail("MLEADERSTYLE source has no unique group-42 witness");
    const std::size_t sourceGapSlot = static_cast<std::size_t>(
        sourceGap - gapRaw->groups.begin());
    gapStyle->landingGap = 4.5;

    const auto gapOutput = directory
        / ("root-mleaderstyle-landing-gap-output-" + encoding + ".dxf");
    const std::string gapSentinel =
        "existing MLEADERSTYLE landing-gap output survives\n";
    class LateMLeaderGapWriter final : public dx_iface {
    public:
        bool mutateLandingGap{false};
        void writeObjects() override {
            if (mutateLandingGap && cData != nullptr) {
                const auto style = std::find_if(cData->mLeaderStyles.begin(),
                    cData->mLeaderStyles.end(),
                    [](const DRW_MLeaderStyle& candidate) {
                        return candidate.handle == 0x1Cu;
                    });
                if (style != cData->mLeaderStyles.end())
                    style->landingGap += 1.0;
            }
            dx_iface::writeObjects();
        }
    } gapWriter;
    const auto seedGapSentinel = [&]() {
        std::ofstream previous(gapOutput,
            std::ios::binary | std::ios::trunc);
        return previous && static_cast<bool>(previous << gapSentinel);
    };
    const auto gapSentinelSurvives = [&]() {
        std::ifstream previous(gapOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == gapSentinel;
    };
    if (!seedGapSentinel())
        return fail("could not seed MLEADERSTYLE landing-gap refusal");
    gapRaw->groups[sourceGapSlot] = DRW_Variant(42, 2.25);
    if (gapRaw->hasRawValues && !binary)
        gapRaw->rawValues[sourceGapSlot] = "2.25";
    if (gapWriter.fileExport(gapOutput.string(), DRW::AC1027, binary,
                             &gapData, false, true)
        || !gapSentinelSurvives())
        return fail("conflicting MLEADERSTYLE group-42 edit was published");
    *gapRaw = originalGapRaw;

    // The narrow field selector must refuse a second typed change in the same
    // object; each witnessed field remains independently editable.
    gapStyle->textHeight = 3.0;
    if (!seedGapSentinel()
        || gapWriter.fileExport(gapOutput.string(), DRW::AC1027, binary,
                                &gapData, false, true)
        || !gapSentinelSurvives())
        return fail("combined MLEADERSTYLE scalar edits were not refused atomically");
    gapStyle->textHeight = 0.0;

    gapWriter.mutateLandingGap = true;
    if (!seedGapSentinel()
        || gapWriter.fileExport(gapOutput.string(), DRW::AC1027, binary,
                                &gapData, false, true)
        || !gapSentinelSurvives())
        return fail("late MLEADERSTYLE landing-gap mutation was published");
    gapWriter.mutateLandingGap = false;
    gapStyle->landingGap = 4.5;
    if (!gapWriter.fileExport(gapOutput.string(), DRW::AC1027, binary,
                              &gapData, false, true))
        return fail("same-adapter landing-gap retry failed: "
            + gapWriter.extensionGraphFailureDetail());
    dx_data gapReadback;
    dx_iface gapOutputReader;
    if (!gapOutputReader.fileImport(gapOutput.string(), &gapReadback, false))
        return fail("could not read back MLEADERSTYLE landing-gap output");
    const auto emittedGapStyle = std::find_if(
        gapReadback.mLeaderStyles.begin(), gapReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedGapStyle == gapReadback.mLeaderStyles.end()
        || emittedGapStyle->landingGap != 4.5)
        return fail("MLEADERSTYLE landing-gap readback lost the edited value");
    const std::uint32_t emittedGapHandle = emittedGapStyle->handle;
    const auto emittedGapRaw = std::find_if(
        gapReadback.rawNamedResourceObjects.begin(),
        gapReadback.rawNamedResourceObjects.end(),
        [emittedGapHandle](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == emittedGapHandle;
        });
    if (emittedGapRaw == gapReadback.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE landing-gap raw output was not found");
    const auto emittedGapCount = std::count_if(
        emittedGapRaw->groups.begin(), emittedGapRaw->groups.end(),
        [](const DRW_Variant& field) {
            return field.code() == 42
                && field.type() == DRW_Variant::DOUBLE
                && field.d_val() == 4.5;
        });
    const bool gapOpaqueTagRetained = std::any_of(
        emittedGapRaw->groups.begin(), emittedGapRaw->groups.end(),
        [](const DRW_Variant& field) {
            return field.code() == 302 && field.type() == DRW_Variant::STRING
                && field.c_str() != nullptr
                && std::string(field.c_str())
                    == "preserve-mleader-opaque-tag";
        });
    if (emittedGapCount != 1 || !gapOpaqueTagRetained)
        return fail("MLEADERSTYLE group-42 output/opaque proof failed");

    const auto gapCrossOutput = directory
        / ("root-mleaderstyle-landing-gap-cross-" + encoding + ".dxf");
    dx_iface gapCrossWriter;
    dx_data gapCrossReadback;
    dx_iface gapCrossReader;
    if (!gapCrossWriter.fileExport(gapCrossOutput.string(), DRW::AC1027,
                                   !binary, &gapData, false, true)
        || !gapCrossReader.fileImport(gapCrossOutput.string(),
                                      &gapCrossReadback, false))
        return fail("cross-format MLEADERSTYLE landing-gap output failed");
    const auto gapCrossStyle = std::find_if(
        gapCrossReadback.mLeaderStyles.begin(),
        gapCrossReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (gapCrossStyle == gapCrossReadback.mLeaderStyles.end()
        || gapCrossStyle->landingGap != 4.5)
        return fail("cross-format MLEADERSTYLE output lost landingGap");

    return true;
}

class LateMLeaderLineWeightWriter final : public dx_iface {
public:
    bool mutateLineWeight{false};
    bool mutateMaxLeaderPoints{false};
    bool mutateLeaderColor{false};
    bool mutateTextColor{false};
    bool mutateBlockColor{false};
    void writeObjects() override {
        if (mutateLineWeight && cData != nullptr) {
            const auto style = std::find_if(cData->mLeaderStyles.begin(),
                cData->mLeaderStyles.end(),
                [](const DRW_MLeaderStyle& candidate) {
                    return candidate.handle == 0x1Cu;
                });
            if (style != cData->mLeaderStyles.end())
                ++style->leaderLineWeight;
        }
        if (mutateMaxLeaderPoints && cData != nullptr) {
            const auto style = std::find_if(cData->mLeaderStyles.begin(),
                cData->mLeaderStyles.end(),
                [](const DRW_MLeaderStyle& candidate) {
                    return candidate.handle == 0x1Cu;
                });
            if (style != cData->mLeaderStyles.end())
                ++style->maxLeaderPoints;
        }
        if (mutateLeaderColor && cData != nullptr) {
            const auto style = std::find_if(cData->mLeaderStyles.begin(),
                cData->mLeaderStyles.end(),
                [](const DRW_MLeaderStyle& candidate) {
                    return candidate.handle == 0x1Cu;
                });
            if (style != cData->mLeaderStyles.end())
                ++style->leaderColor;
        }
        if (mutateTextColor && cData != nullptr) {
            const auto style = std::find_if(cData->mLeaderStyles.begin(),
                cData->mLeaderStyles.end(),
                [](const DRW_MLeaderStyle& candidate) {
                    return candidate.handle == 0x1Cu;
                });
            if (style != cData->mLeaderStyles.end())
                ++style->textColor;
        }
        if (mutateBlockColor && cData != nullptr) {
            const auto style = std::find_if(cData->mLeaderStyles.begin(),
                cData->mLeaderStyles.end(),
                [](const DRW_MLeaderStyle& candidate) {
                    return candidate.handle == 0x1Cu;
                });
            if (style != cData->mLeaderStyles.end())
                ++style->blockColor;
        }
        dx_iface::writeObjects();
    }
} lineWeightWriter;

bool rootMLeaderStyleDoubleAndLineWeightControls(
        const std::filesystem::path& directory,
        const std::string& encoding, bool binary) {
    const auto readDoubleField = [](const DRW_MLeaderStyle& style,
                                    int code) {
        switch (code) {
        case 40: return style.firstSegmentAngle;
        case 41: return style.secondSegmentAngle;
        case 42: return style.landingGap;
        case 43: return style.landingDistance;
        case 44: return style.arrowHeadSize;
        case 45: return style.textHeight;
        case 46: return style.alignSpace;
        case 47: return style.blockScale.x;
        case 49: return style.blockScale.y;
        case 140: return style.blockScale.z;
        case 141: return style.blockRotation;
        case 142: return style.scaleFactor;
        case 143: return style.breakSize;
        default: return std::numeric_limits<double>::quiet_NaN();
        }
    };
    const auto writeDoubleField = [](DRW_MLeaderStyle& style, int code,
                                     double value) {
        switch (code) {
        case 40: style.firstSegmentAngle = value; break;
        case 41: style.secondSegmentAngle = value; break;
        case 42: style.landingGap = value; break;
        case 43: style.landingDistance = value; break;
        case 44: style.arrowHeadSize = value; break;
        case 45: style.textHeight = value; break;
        case 46: style.alignSpace = value; break;
        case 47: style.blockScale.x = value; break;
        case 49: style.blockScale.y = value; break;
        case 140: style.blockScale.z = value; break;
        case 141: style.blockRotation = value; break;
        case 142: style.scaleFactor = value; break;
        case 143: style.breakSize = value; break;
        default: break;
        }
    };
    const std::array<std::pair<int, double>, 13> scalarWitnesses{{
        {40, 0.25}, {41, 0.5}, {42, 0.75}, {43, 1.0},
        {44, 1.25}, {45, 1.5}, {46, 1.75}, {47, 1.0},
        {49, 1.0}, {140, 1.0}, {141, 0.125}, {142, 1.0},
        {143, 0.375}
    }};
    const auto scalarSource = directory
        / ("root-mleaderstyle-all-double-source-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(scalarSource, binary, true, 0,
                                         false, true, 0.0, 0.0, true))
        return false;
    dx_data scalarData;
    dx_iface scalarReader;
    if (!scalarReader.fileImport(scalarSource.string(), &scalarData, false)
        || !scalarData.hasSingleSuccessfulNamedResourceImport())
        return fail("could not import MLEADERSTYLE scalar-field source");
    auto scalarStyle = std::find_if(scalarData.mLeaderStyles.begin(),
        scalarData.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
            return candidate.handle == 0x1Cu
                && candidate.name == "STANDARD";
        });
    auto scalarRaw = std::find_if(scalarData.rawNamedResourceObjects.begin(),
        scalarData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (scalarStyle == scalarData.mLeaderStyles.end()
        || scalarRaw == scalarData.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE scalar-field source identity is missing");
    std::vector<double> sourceScalarValues;
    sourceScalarValues.reserve(scalarWitnesses.size());
    for (const auto& witness : scalarWitnesses) {
        const double value = readDoubleField(*scalarStyle, witness.first);
        const auto count = std::count_if(
            scalarRaw->groups.begin(), scalarRaw->groups.end(),
            [&witness](const DRW_Variant& field) {
                return field.code() == witness.first
                    && field.type() == DRW_Variant::DOUBLE;
            });
        if (value != witness.second || count != 1)
            return fail("MLEADERSTYLE source scalar witness mismatch at group "
                        + std::to_string(witness.first));
        sourceScalarValues.push_back(value);
    }
    for (std::size_t index = 0u; index < scalarWitnesses.size(); ++index) {
        const int code = scalarWitnesses[index].first;
        const double sourceValue = sourceScalarValues[index];
        const double requestedValue = sourceValue + 0.25;
        writeDoubleField(*scalarStyle, code, requestedValue);
        const bool targetBinary = (index % 2u) == 0u ? !binary : binary;
        const auto scalarOutput = directory
            / ("root-mleaderstyle-double-" + std::to_string(code) + "-"
               + encoding + ".dxf");
        dx_iface scalarWriter;
        if (!scalarWriter.fileExport(scalarOutput.string(), DRW::AC1027,
                                     targetBinary, &scalarData, false, true))
            return fail("MLEADERSTYLE scalar transaction failed at group "
                        + std::to_string(code) + ": "
                        + scalarWriter.extensionGraphFailureDetail());
        dx_data scalarReadback;
        dx_iface scalarOutputReader;
        if (!scalarOutputReader.fileImport(scalarOutput.string(),
                                           &scalarReadback, false))
            return fail("could not read back MLEADERSTYLE group "
                        + std::to_string(code));
        const auto outputStyle = std::find_if(
            scalarReadback.mLeaderStyles.begin(),
            scalarReadback.mLeaderStyles.end(),
            [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        if (outputStyle == scalarReadback.mLeaderStyles.end()
            || readDoubleField(*outputStyle, code) != requestedValue)
            return fail("MLEADERSTYLE scalar readback mismatch at group "
                        + std::to_string(code));
        for (std::size_t other = 0u; other < scalarWitnesses.size(); ++other) {
            if (other != index
                && readDoubleField(*outputStyle,
                                   scalarWitnesses[other].first)
                    != sourceScalarValues[other])
                return fail("MLEADERSTYLE unrelated scalar changed at group "
                            + std::to_string(scalarWitnesses[other].first));
        }
        const auto outputRaw = std::find_if(
            scalarReadback.rawNamedResourceObjects.begin(),
            scalarReadback.rawNamedResourceObjects.end(),
            [&outputStyle](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == outputStyle->handle;
            });
        if (outputRaw == scalarReadback.rawNamedResourceObjects.end())
            return fail("MLEADERSTYLE raw scalar output is missing");
        const auto outputFieldCount = std::count_if(
            outputRaw->groups.begin(), outputRaw->groups.end(),
            [code, requestedValue](const DRW_Variant& field) {
                return field.code() == code
                    && field.type() == DRW_Variant::DOUBLE
                    && field.d_val() == requestedValue;
            });
        if (outputFieldCount != 1)
            return fail("MLEADERSTYLE literal scalar output mismatch at group "
                        + std::to_string(code));
        writeDoubleField(*scalarStyle, code, sourceValue);
    }

    const auto lineWeightSource = directory
        / ("root-mleaderstyle-lineweight-source-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(lineWeightSource, binary, true, 0,
                                         false, true, 0.0, 0.0, false, 25,
                                         false, true, false, true, false))
        return false;
    dx_data lineWeightData;
    dx_iface lineWeightReader;
    if (!lineWeightReader.fileImport(lineWeightSource.string(),
                                    &lineWeightData, false)
        || !lineWeightData.hasSingleSuccessfulNamedResourceImport())
        return fail("could not import MLEADERSTYLE lineweight source");
    auto lineWeightStyle = std::find_if(
        lineWeightData.mLeaderStyles.begin(), lineWeightData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.handle == 0x1Cu
                && candidate.name == "STANDARD";
        });
    auto lineWeightRaw = std::find_if(
        lineWeightData.rawNamedResourceObjects.begin(),
        lineWeightData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (lineWeightStyle == lineWeightData.mLeaderStyles.end()
        || lineWeightStyle->leaderLineWeight != 25
        || lineWeightRaw == lineWeightData.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE lineweight source did not import as expected");
    const DRW_RawDxfObject originalLineWeightRaw = *lineWeightRaw;
    const auto sourceLineWeight = std::find_if(
        lineWeightRaw->groups.begin(), lineWeightRaw->groups.end(),
        [](const DRW_Variant& field) {
            return field.code() == 92;
        });
    if (sourceLineWeight == lineWeightRaw->groups.end()
        || sourceLineWeight->type() != DRW_Variant::INTEGER
        || sourceLineWeight->i_val() != 25)
        return fail("MLEADERSTYLE group-92 INTEGER source is missing");
    const std::size_t sourceLineWeightSlot = static_cast<std::size_t>(
        sourceLineWeight - lineWeightRaw->groups.begin());
    lineWeightStyle->leaderLineWeight = 50;
    const auto lineWeightOutput = directory
        / ("root-mleaderstyle-lineweight-output-" + encoding + ".dxf");
    const std::string lineWeightSentinel =
        "existing MLEADERSTYLE lineweight output survives\n";
    const auto seedLineWeightSentinel = [&]() {
        std::ofstream previous(lineWeightOutput,
            std::ios::binary | std::ios::trunc);
        return previous
            && static_cast<bool>(previous << lineWeightSentinel);
    };
    const auto lineWeightSentinelSurvives = [&]() {
        std::ifstream previous(lineWeightOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == lineWeightSentinel;
    };
    LateMLeaderLineWeightWriter lineWeightWriter;
    if (!seedLineWeightSentinel())
        return fail("could not seed MLEADERSTYLE lineweight refusal");
    lineWeightRaw->groups[sourceLineWeightSlot] = DRW_Variant(92, 26);
    if (lineWeightRaw->hasRawValues && !binary)
        lineWeightRaw->rawValues[sourceLineWeightSlot] = "26";
    if (lineWeightWriter.fileExport(lineWeightOutput.string(), DRW::AC1027,
                                    binary, &lineWeightData, false, true)
        || !lineWeightSentinelSurvives())
        return fail("conflicting MLEADERSTYLE group-92 edit was published");
    *lineWeightRaw = originalLineWeightRaw;

    lineWeightStyle->textHeight = 1.0;
    if (!seedLineWeightSentinel()
        || lineWeightWriter.fileExport(lineWeightOutput.string(), DRW::AC1027,
                                       binary, &lineWeightData, false, true)
        || !lineWeightSentinelSurvives())
        return fail("mixed MLEADERSTYLE DOUBLE/INT32 edits were not refused");
    lineWeightStyle->textHeight = 0.0;

    lineWeightWriter.mutateLineWeight = true;
    if (!seedLineWeightSentinel()
        || lineWeightWriter.fileExport(lineWeightOutput.string(), DRW::AC1027,
                                       binary, &lineWeightData, false, true)
        || !lineWeightSentinelSurvives())
        return fail("late MLEADERSTYLE lineweight mutation was published");
    lineWeightWriter.mutateLineWeight = false;
    lineWeightStyle->leaderLineWeight = 50;
    if (!lineWeightWriter.fileExport(lineWeightOutput.string(), DRW::AC1027,
                                     binary, &lineWeightData, false, true))
        return fail("same-adapter MLEADERSTYLE lineweight retry failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data lineWeightReadback;
    dx_iface lineWeightOutputReader;
    if (!lineWeightOutputReader.fileImport(lineWeightOutput.string(),
                                           &lineWeightReadback, false))
        return fail("could not read back MLEADERSTYLE lineweight output");
    const auto emittedLineWeightStyle = std::find_if(
        lineWeightReadback.mLeaderStyles.begin(),
        lineWeightReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedLineWeightStyle == lineWeightReadback.mLeaderStyles.end()
        || emittedLineWeightStyle->leaderLineWeight != 50)
        return fail("MLEADERSTYLE lineweight readback lost group 92");
    const std::uint32_t emittedLineWeightHandle =
        emittedLineWeightStyle->handle;
    const auto emittedLineWeightRaw = std::find_if(
        lineWeightReadback.rawNamedResourceObjects.begin(),
        lineWeightReadback.rawNamedResourceObjects.end(),
        [emittedLineWeightHandle](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == emittedLineWeightHandle;
        });
    if (emittedLineWeightRaw
        == lineWeightReadback.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE lineweight raw output is missing");
    const auto emittedLineWeightCount = std::count_if(
        emittedLineWeightRaw->groups.begin(),
        emittedLineWeightRaw->groups.end(), [](const DRW_Variant& field) {
            return field.code() == 92
                && field.type() == DRW_Variant::INTEGER
                && field.i_val() == 50;
        });
    if (emittedLineWeightCount != 1)
        return fail("MLEADERSTYLE output does not contain group-92 INTEGER 50");

    const auto lineWeightCrossOutput = directory
        / ("root-mleaderstyle-lineweight-cross-" + encoding + ".dxf");
    dx_iface lineWeightCrossWriter;
    dx_data lineWeightCrossReadback;
    dx_iface lineWeightCrossReader;
    if (!lineWeightCrossWriter.fileExport(lineWeightCrossOutput.string(),
                                          DRW::AC1027, !binary,
                                          &lineWeightData, false, true)
        || !lineWeightCrossReader.fileImport(lineWeightCrossOutput.string(),
                                             &lineWeightCrossReadback, false))
        return fail("cross-format MLEADERSTYLE lineweight output failed");
    const auto crossLineWeightStyle = std::find_if(
        lineWeightCrossReadback.mLeaderStyles.begin(),
        lineWeightCrossReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossLineWeightStyle == lineWeightCrossReadback.mLeaderStyles.end()
        || crossLineWeightStyle->leaderLineWeight != 50)
        return fail("cross-format MLEADERSTYLE lineweight was not preserved");

    // Group 90 is the second mapped INT32 scalar on this same source profile.
    // Restore group 92 to the source value so this remains a one-field edit.
    lineWeightStyle->leaderLineWeight = 25;
    lineWeightStyle->maxLeaderPoints = 7;
    const auto sourceMaxLeaderPoints = std::find_if(
        lineWeightRaw->groups.begin(), lineWeightRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 90; });
    if (sourceMaxLeaderPoints == lineWeightRaw->groups.end()
        || sourceMaxLeaderPoints->type() != DRW_Variant::INTEGER
        || sourceMaxLeaderPoints->i_val() != 0)
        return fail("MLEADERSTYLE group-90 INTEGER source is missing");
    const std::size_t sourceMaxLeaderPointsSlot = static_cast<std::size_t>(
        sourceMaxLeaderPoints - lineWeightRaw->groups.begin());
    const auto maxLeaderPointsOutput = directory
        / ("root-mleaderstyle-max-leader-points-output-" + encoding + ".dxf");
    const std::string maxLeaderPointsSentinel =
        "existing MLEADERSTYLE max-leader-points output survives\n";
    const auto seedMaxLeaderPointsSentinel = [&]() {
        std::ofstream previous(maxLeaderPointsOutput,
            std::ios::binary | std::ios::trunc);
        return previous
            && static_cast<bool>(previous << maxLeaderPointsSentinel);
    };
    const auto maxLeaderPointsSentinelSurvives = [&]() {
        std::ifstream previous(maxLeaderPointsOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == maxLeaderPointsSentinel;
    };
    if (!seedMaxLeaderPointsSentinel())
        return fail("could not seed MLEADERSTYLE group-90 refusal");
    lineWeightRaw->groups[sourceMaxLeaderPointsSlot] = DRW_Variant(90, 1);
    if (lineWeightRaw->hasRawValues && !binary)
        lineWeightRaw->rawValues[sourceMaxLeaderPointsSlot] = "1";
    if (lineWeightWriter.fileExport(maxLeaderPointsOutput.string(),
                                    DRW::AC1027, binary, &lineWeightData,
                                    false, true)
        || !maxLeaderPointsSentinelSurvives())
        return fail("conflicting MLEADERSTYLE group-90 edit was published");
    *lineWeightRaw = originalLineWeightRaw;

    lineWeightStyle->leaderLineWeight = 50;
    if (!lineWeightWriter.fileExport(maxLeaderPointsOutput.string(),
                                     DRW::AC1027, binary, &lineWeightData,
                                     false, true))
        return fail("composed MLEADERSTYLE group-90/group-92 output failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data composedInt32Readback;
    dx_iface composedInt32Reader;
    if (!composedInt32Reader.fileImport(maxLeaderPointsOutput.string(),
            &composedInt32Readback, false))
        return fail("could not read back composed MLEADERSTYLE INT32 output");
    const auto composedInt32Style = std::find_if(
        composedInt32Readback.mLeaderStyles.begin(),
        composedInt32Readback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (composedInt32Style == composedInt32Readback.mLeaderStyles.end()
        || composedInt32Style->maxLeaderPoints != 7
        || composedInt32Style->leaderLineWeight != 50)
        return fail("composed MLEADERSTYLE INT32 readback lost edited values");
    const auto composedInt32Raw = std::find_if(
        composedInt32Readback.rawNamedResourceObjects.begin(),
        composedInt32Readback.rawNamedResourceObjects.end(),
        [handle = composedInt32Style->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (composedInt32Raw
        == composedInt32Readback.rawNamedResourceObjects.end()
        || std::count_if(composedInt32Raw->groups.begin(),
            composedInt32Raw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 90
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == 7;
            }) != 1
        || std::count_if(composedInt32Raw->groups.begin(),
            composedInt32Raw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 92
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == 50;
            }) != 1)
        return fail("composed MLEADERSTYLE INT32 physical fields mismatch");
    lineWeightStyle->leaderLineWeight = 25;

    lineWeightWriter.mutateMaxLeaderPoints = true;
    if (!seedMaxLeaderPointsSentinel()
        || lineWeightWriter.fileExport(maxLeaderPointsOutput.string(),
                                       DRW::AC1027, binary, &lineWeightData,
                                       false, true)
        || !maxLeaderPointsSentinelSurvives())
        return fail("late MLEADERSTYLE max-leader-points mutation was published");
    lineWeightWriter.mutateMaxLeaderPoints = false;
    lineWeightStyle->maxLeaderPoints = 7;
    if (!lineWeightWriter.fileExport(maxLeaderPointsOutput.string(),
                                     DRW::AC1027, binary, &lineWeightData,
                                     false, true))
        return fail("same-adapter MLEADERSTYLE group-90 retry failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data maxLeaderPointsReadback;
    dx_iface maxLeaderPointsReader;
    if (!maxLeaderPointsReader.fileImport(maxLeaderPointsOutput.string(),
                                          &maxLeaderPointsReadback, false))
        return fail("could not read back MLEADERSTYLE group-90 output");
    const auto emittedMaxLeaderPointsStyle = std::find_if(
        maxLeaderPointsReadback.mLeaderStyles.begin(),
        maxLeaderPointsReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedMaxLeaderPointsStyle == maxLeaderPointsReadback.mLeaderStyles.end()
        || emittedMaxLeaderPointsStyle->maxLeaderPoints != 7
        || emittedMaxLeaderPointsStyle->leaderLineWeight != 25)
        return fail("MLEADERSTYLE group-90 readback lost edited or unchanged values");
    const auto emittedMaxLeaderPointsRaw = std::find_if(
        maxLeaderPointsReadback.rawNamedResourceObjects.begin(),
        maxLeaderPointsReadback.rawNamedResourceObjects.end(),
        [handle = emittedMaxLeaderPointsStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedMaxLeaderPointsRaw
        == maxLeaderPointsReadback.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE group-90 raw output is missing");
    const auto emittedMaxLeaderPointsCount = std::count_if(
        emittedMaxLeaderPointsRaw->groups.begin(),
        emittedMaxLeaderPointsRaw->groups.end(), [](const DRW_Variant& field) {
            return field.code() == 90
                && field.type() == DRW_Variant::INTEGER
                && field.i_val() == 7;
        });
    if (emittedMaxLeaderPointsCount != 1)
        return fail("MLEADERSTYLE output does not contain group-90 INTEGER 7");

    const auto maxLeaderPointsCrossOutput = directory
        / ("root-mleaderstyle-max-leader-points-cross-" + encoding + ".dxf");
    dx_iface maxLeaderPointsCrossWriter;
    dx_data maxLeaderPointsCrossReadback;
    dx_iface maxLeaderPointsCrossReader;
    if (!maxLeaderPointsCrossWriter.fileExport(
            maxLeaderPointsCrossOutput.string(), DRW::AC1027, !binary,
            &lineWeightData, false, true)
        || !maxLeaderPointsCrossReader.fileImport(
            maxLeaderPointsCrossOutput.string(), &maxLeaderPointsCrossReadback,
            false))
        return fail("cross-format MLEADERSTYLE group-90 output failed");
    const auto crossMaxLeaderPointsStyle = std::find_if(
        maxLeaderPointsCrossReadback.mLeaderStyles.begin(),
        maxLeaderPointsCrossReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossMaxLeaderPointsStyle
            == maxLeaderPointsCrossReadback.mLeaderStyles.end()
        || crossMaxLeaderPointsStyle->maxLeaderPoints != 7
        || crossMaxLeaderPointsStyle->leaderLineWeight != 25)
        return fail("cross-format MLEADERSTYLE group-90 output lost values");

    return true;
}

bool rootMLeaderStyleColorControls(
        const std::filesystem::path& directory,
        const std::string& encoding, bool binary) {
    const auto lineWeightSource = directory
        / ("root-mleaderstyle-lineweight-source-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(lineWeightSource, binary, true, 0,
                                         false, true, 0.0, 0.0, false, 25,
                                         false, true, false, true, false))
        return false;
    dx_data lineWeightData;
    dx_iface lineWeightReader;
    if (!lineWeightReader.fileImport(lineWeightSource.string(),
                                    &lineWeightData, false)
        || !lineWeightData.hasSingleSuccessfulNamedResourceImport())
        return fail("could not import MLEADERSTYLE color source");
    auto lineWeightStyle = std::find_if(
        lineWeightData.mLeaderStyles.begin(), lineWeightData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.handle == 0x1Cu
                && candidate.name == "STANDARD";
        });
    auto lineWeightRaw = std::find_if(
        lineWeightData.rawNamedResourceObjects.begin(),
        lineWeightData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (lineWeightStyle == lineWeightData.mLeaderStyles.end()
        || lineWeightStyle->leaderLineWeight != 25
        || lineWeightRaw == lineWeightData.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE color source did not import as expected");
    const DRW_RawDxfObject originalLineWeightRaw = *lineWeightRaw;
    LateMLeaderLineWeightWriter lineWeightWriter;
    // Group 91 is an ACI CMC value. A separate guard refuses profiles with
    // CMC extensions that the current DXF model does not parse as typed state.
    lineWeightStyle->maxLeaderPoints = 0;
    const auto sourceLeaderColor = std::find_if(
        lineWeightRaw->groups.begin(), lineWeightRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 91; });
    if (sourceLeaderColor == lineWeightRaw->groups.end()
        || sourceLeaderColor->type() != DRW_Variant::INTEGER
        || sourceLeaderColor->i_val() != 0
        || lineWeightStyle->leaderColor != 0)
        return fail("MLEADERSTYLE group-91 ACI source is missing");
    const std::size_t sourceLeaderColorSlot = static_cast<std::size_t>(
        sourceLeaderColor - lineWeightRaw->groups.begin());
    lineWeightStyle->leaderColor = 7;
    const auto leaderColorOutput = directory
        / ("root-mleaderstyle-leader-color-output-" + encoding + ".dxf");
    const std::string leaderColorSentinel =
        "existing MLEADERSTYLE leader-color output survives\n";
    const auto seedLeaderColorSentinel = [&]() {
        std::ofstream previous(leaderColorOutput,
            std::ios::binary | std::ios::trunc);
        return previous && static_cast<bool>(previous << leaderColorSentinel);
    };
    const auto leaderColorSentinelSurvives = [&]() {
        std::ifstream previous(leaderColorOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == leaderColorSentinel;
    };
    if (!seedLeaderColorSentinel())
        return fail("could not seed MLEADERSTYLE group-91 refusal");
    lineWeightRaw->groups[sourceLeaderColorSlot] = DRW_Variant(91, 1);
    if (lineWeightRaw->hasRawValues && !binary)
        lineWeightRaw->rawValues[sourceLeaderColorSlot] = "1";
    if (lineWeightWriter.fileExport(leaderColorOutput.string(), DRW::AC1027,
                                    binary, &lineWeightData, false, true)
        || !leaderColorSentinelSurvives())
        return fail("conflicting MLEADERSTYLE group-91 edit was published");
    *lineWeightRaw = originalLineWeightRaw;

    lineWeightStyle->maxLeaderPoints = 1;
    if (!seedLeaderColorSentinel()
        || lineWeightWriter.fileExport(leaderColorOutput.string(),
                                       DRW::AC1027, binary, &lineWeightData,
                                       false, true)
        || !leaderColorSentinelSurvives())
        return fail("mixed MLEADERSTYLE group-90/group-91 edits were not refused");
    lineWeightStyle->maxLeaderPoints = 0;

    lineWeightWriter.mutateLeaderColor = true;
    if (!seedLeaderColorSentinel()
        || lineWeightWriter.fileExport(leaderColorOutput.string(),
                                       DRW::AC1027, binary, &lineWeightData,
                                       false, true)
        || !leaderColorSentinelSurvives())
        return fail("late MLEADERSTYLE group-91 mutation was published");
    lineWeightWriter.mutateLeaderColor = false;
    lineWeightStyle->leaderColor = 7;
    if (!lineWeightWriter.fileExport(leaderColorOutput.string(),
                                     DRW::AC1027, binary, &lineWeightData,
                                     false, true))
        return fail("same-adapter MLEADERSTYLE group-91 retry failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data leaderColorReadback;
    dx_iface leaderColorReader;
    if (!leaderColorReader.fileImport(leaderColorOutput.string(),
                                      &leaderColorReadback, false))
        return fail("could not read back MLEADERSTYLE group-91 output");
    const auto emittedLeaderColorStyle = std::find_if(
        leaderColorReadback.mLeaderStyles.begin(),
        leaderColorReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedLeaderColorStyle == leaderColorReadback.mLeaderStyles.end()
        || emittedLeaderColorStyle->leaderColor != 7
        || emittedLeaderColorStyle->maxLeaderPoints != 0
        || emittedLeaderColorStyle->leaderLineWeight != 25)
        return fail("MLEADERSTYLE group-91 readback lost edited or unchanged colors");
    const auto emittedLeaderColorRaw = std::find_if(
        leaderColorReadback.rawNamedResourceObjects.begin(),
        leaderColorReadback.rawNamedResourceObjects.end(),
        [handle = emittedLeaderColorStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedLeaderColorRaw
        == leaderColorReadback.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE group-91 raw output is missing");
    const auto emittedLeaderColorCount = std::count_if(
        emittedLeaderColorRaw->groups.begin(),
        emittedLeaderColorRaw->groups.end(), [](const DRW_Variant& field) {
            return field.code() == 91
                && field.type() == DRW_Variant::INTEGER
                && field.i_val() == 7;
        });
    if (emittedLeaderColorCount != 1)
        return fail("MLEADERSTYLE output does not contain group-91 INTEGER 7");

    const auto leaderColorCrossOutput = directory
        / ("root-mleaderstyle-leader-color-cross-" + encoding + ".dxf");
    dx_iface leaderColorCrossWriter;
    dx_data leaderColorCrossReadback;
    dx_iface leaderColorCrossReader;
    if (!leaderColorCrossWriter.fileExport(leaderColorCrossOutput.string(),
                                           DRW::AC1027, !binary,
                                           &lineWeightData, false, true)
        || !leaderColorCrossReader.fileImport(leaderColorCrossOutput.string(),
                                              &leaderColorCrossReadback,
                                              false))
        return fail("cross-format MLEADERSTYLE group-91 output failed");
    const auto crossLeaderColorStyle = std::find_if(
        leaderColorCrossReadback.mLeaderStyles.begin(),
        leaderColorCrossReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossLeaderColorStyle == leaderColorCrossReadback.mLeaderStyles.end()
        || crossLeaderColorStyle->leaderColor != 7
        || crossLeaderColorStyle->maxLeaderPoints != 0
        || crossLeaderColorStyle->leaderLineWeight != 25)
        return fail("cross-format MLEADERSTYLE group-91 output lost values");

    const auto extensionSource = directory
        / ("root-mleaderstyle-leader-color-extension-" + encoding + ".dxf");
    dx_data extensionData;
    dx_iface extensionReader;
    if (!generateRootMLeaderStyleControl(extensionSource, binary, true, 0,
            false, false, 0.0, 0.0, false, 25, true)
        || !extensionReader.fileImport(extensionSource.string(),
                                       &extensionData, false))
        return fail("could not import MLEADERSTYLE CMC-extension guard source");
    const auto extensionStyle = std::find_if(
        extensionData.mLeaderStyles.begin(), extensionData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (extensionStyle == extensionData.mLeaderStyles.end())
        return fail("MLEADERSTYLE CMC-extension guard style is missing");
    extensionStyle->leaderColor = 7;
    const auto extensionOutput = directory
        / ("root-mleaderstyle-leader-color-extension-output-" + encoding + ".dxf");
    const std::string extensionSentinel =
        "existing MLEADERSTYLE CMC-extension output survives\n";
    {
        std::ofstream previous(extensionOutput,
            std::ios::binary | std::ios::trunc);
        if (!previous || !(previous << extensionSentinel))
            return fail("could not seed MLEADERSTYLE CMC-extension refusal");
    }
    dx_iface extensionWriter;
    if (extensionWriter.fileExport(extensionOutput.string(), DRW::AC1027,
                                   binary, &extensionData, false, true))
        return fail("MLEADERSTYLE group-91 edit accepted a CMC extension");
    {
        std::ifstream previous(extensionOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != extensionSentinel)
            return fail("MLEADERSTYLE CMC-extension refusal replaced destination");
    }

    // Group 93 is the text CMC. Qualify its ACI form independently from the
    // leader color and keep text-color extensions on the fail-closed route.
    const auto sourceTextColor = std::find_if(
        lineWeightRaw->groups.begin(), lineWeightRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 93; });
    if (sourceTextColor == lineWeightRaw->groups.end()
        || sourceTextColor->type() != DRW_Variant::INTEGER
        || sourceTextColor->i_val() != 0
        || lineWeightStyle->textColor != 0)
        return fail("MLEADERSTYLE group-93 ACI source is missing");
    const std::size_t sourceTextColorSlot = static_cast<std::size_t>(
        sourceTextColor - lineWeightRaw->groups.begin());
    lineWeightStyle->textColor = 7;
    const auto textColorOutput = directory
        / ("root-mleaderstyle-text-color-output-" + encoding + ".dxf");
    const std::string textColorSentinel =
        "existing MLEADERSTYLE text-color output survives\n";
    const auto seedTextColorSentinel = [&]() {
        std::ofstream previous(textColorOutput,
            std::ios::binary | std::ios::trunc);
        return previous && static_cast<bool>(previous << textColorSentinel);
    };
    const auto textColorSentinelSurvives = [&]() {
        std::ifstream previous(textColorOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == textColorSentinel;
    };
    if (!seedTextColorSentinel())
        return fail("could not seed MLEADERSTYLE group-93 refusal");
    lineWeightRaw->groups[sourceTextColorSlot] = DRW_Variant(93, 1);
    if (lineWeightRaw->hasRawValues && !binary)
        lineWeightRaw->rawValues[sourceTextColorSlot] = "1";
    if (lineWeightWriter.fileExport(textColorOutput.string(), DRW::AC1027,
                                    binary, &lineWeightData, false, true)
        || !textColorSentinelSurvives())
        return fail("conflicting MLEADERSTYLE group-93 edit was published");
    *lineWeightRaw = originalLineWeightRaw;

    lineWeightStyle->leaderColor = 1;
    if (!lineWeightWriter.fileExport(textColorOutput.string(),
            DRW::AC1027, binary, &lineWeightData, false, true))
        return fail("composed MLEADERSTYLE group-91/group-93 output failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data twoAciReadback;
    dx_iface twoAciReader;
    if (!twoAciReader.fileImport(textColorOutput.string(), &twoAciReadback,
            false))
        return fail("could not read back group-91/group-93 composition");
    const auto twoAciStyle = std::find_if(twoAciReadback.mLeaderStyles.begin(),
        twoAciReadback.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (twoAciStyle == twoAciReadback.mLeaderStyles.end()
        || twoAciStyle->leaderColor != 1 || twoAciStyle->textColor != 7
        || twoAciStyle->blockColor != 0)
        return fail("group-91/group-93 typed composition mismatch");
    lineWeightStyle->leaderColor = 0;

    lineWeightWriter.mutateTextColor = true;
    if (!seedTextColorSentinel()
        || lineWeightWriter.fileExport(textColorOutput.string(), DRW::AC1027,
                                       binary, &lineWeightData, false, true)
        || !textColorSentinelSurvives())
        return fail("late MLEADERSTYLE group-93 mutation was published");
    lineWeightWriter.mutateTextColor = false;
    lineWeightStyle->textColor = 7;
    if (!lineWeightWriter.fileExport(textColorOutput.string(), DRW::AC1027,
                                     binary, &lineWeightData, false, true))
        return fail("same-adapter MLEADERSTYLE group-93 retry failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data textColorReadback;
    dx_iface textColorReader;
    if (!textColorReader.fileImport(textColorOutput.string(),
                                    &textColorReadback, false))
        return fail("could not read back MLEADERSTYLE group-93 output");
    const auto emittedTextColorStyle = std::find_if(
        textColorReadback.mLeaderStyles.begin(),
        textColorReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedTextColorStyle == textColorReadback.mLeaderStyles.end()
        || emittedTextColorStyle->textColor != 7
        || emittedTextColorStyle->leaderColor != 0
        || emittedTextColorStyle->maxLeaderPoints != 0
        || emittedTextColorStyle->leaderLineWeight != 25)
        return fail("MLEADERSTYLE group-93 readback lost edited or unchanged colors");
    const auto emittedTextColorRaw = std::find_if(
        textColorReadback.rawNamedResourceObjects.begin(),
        textColorReadback.rawNamedResourceObjects.end(),
        [handle = emittedTextColorStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedTextColorRaw
        == textColorReadback.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE group-93 raw output is missing");
    const auto emittedTextColorCount = std::count_if(
        emittedTextColorRaw->groups.begin(), emittedTextColorRaw->groups.end(),
        [](const DRW_Variant& field) {
            return field.code() == 93
                && field.type() == DRW_Variant::INTEGER
                && field.i_val() == 7;
        });
    if (emittedTextColorCount != 1)
        return fail("MLEADERSTYLE output does not contain group-93 INTEGER 7");

    const auto textColorCrossOutput = directory
        / ("root-mleaderstyle-text-color-cross-" + encoding + ".dxf");
    dx_iface textColorCrossWriter;
    dx_data textColorCrossReadback;
    dx_iface textColorCrossReader;
    if (!textColorCrossWriter.fileExport(textColorCrossOutput.string(),
                                         DRW::AC1027, !binary,
                                         &lineWeightData, false, true)
        || !textColorCrossReader.fileImport(textColorCrossOutput.string(),
                                            &textColorCrossReadback, false))
        return fail("cross-format MLEADERSTYLE group-93 output failed");
    const auto crossTextColorStyle = std::find_if(
        textColorCrossReadback.mLeaderStyles.begin(),
        textColorCrossReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossTextColorStyle == textColorCrossReadback.mLeaderStyles.end()
        || crossTextColorStyle->textColor != 7
        || crossTextColorStyle->leaderColor != 0
        || crossTextColorStyle->maxLeaderPoints != 0
        || crossTextColorStyle->leaderLineWeight != 25)
        return fail("cross-format MLEADERSTYLE group-93 output lost values");

    const auto textColorExtensionSource = directory
        / ("root-mleaderstyle-text-color-extension-" + encoding + ".dxf");
    dx_data textColorExtensionData;
    dx_iface textColorExtensionReader;
    if (!generateRootMLeaderStyleControl(textColorExtensionSource, binary,
            true, 0, false, false, 0.0, 0.0, false, 25, false, true, true)
        || !textColorExtensionReader.fileImport(
            textColorExtensionSource.string(), &textColorExtensionData, false))
        return fail("could not import MLEADERSTYLE text CMC-extension source");
    const auto textColorExtensionStyle = std::find_if(
        textColorExtensionData.mLeaderStyles.begin(),
        textColorExtensionData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (textColorExtensionStyle == textColorExtensionData.mLeaderStyles.end())
        return fail("MLEADERSTYLE text CMC-extension style is missing");
    textColorExtensionStyle->textColor = 7;
    const auto textColorExtensionOutput = directory
        / ("root-mleaderstyle-text-color-extension-output-" + encoding + ".dxf");
    const std::string textColorExtensionSentinel =
        "existing MLEADERSTYLE text CMC-extension output survives\n";
    {
        std::ofstream previous(textColorExtensionOutput,
            std::ios::binary | std::ios::trunc);
        if (!previous || !(previous << textColorExtensionSentinel))
            return fail("could not seed MLEADERSTYLE text CMC-extension refusal");
    }
    dx_iface textColorExtensionWriter;
    if (textColorExtensionWriter.fileExport(
            textColorExtensionOutput.string(), DRW::AC1027, binary,
            &textColorExtensionData, false, true))
        return fail("MLEADERSTYLE group-93 edit accepted a CMC extension");
    {
        std::ifstream previous(textColorExtensionOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != textColorExtensionSentinel)
            return fail("MLEADERSTYLE text CMC-extension refusal replaced destination");
    }

    // Group 94 is the block-content CMC, separately bound from the other
    // colors and subject to the same extension-safe ACI-only transaction.
    lineWeightStyle->textColor = 0;
    const auto sourceBlockColor = std::find_if(
        lineWeightRaw->groups.begin(), lineWeightRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 94; });
    if (sourceBlockColor == lineWeightRaw->groups.end()
        || sourceBlockColor->type() != DRW_Variant::INTEGER
        || sourceBlockColor->i_val() != 0
        || lineWeightStyle->blockColor != 0)
        return fail("MLEADERSTYLE group-94 ACI source is missing");
    const std::size_t sourceBlockColorSlot = static_cast<std::size_t>(
        sourceBlockColor - lineWeightRaw->groups.begin());
    lineWeightStyle->blockColor = 7;
    const auto blockColorOutput = directory
        / ("root-mleaderstyle-block-color-output-" + encoding + ".dxf");
    const std::string blockColorSentinel =
        "existing MLEADERSTYLE block-color output survives\n";
    const auto seedBlockColorSentinel = [&]() {
        std::ofstream previous(blockColorOutput,
            std::ios::binary | std::ios::trunc);
        return previous && static_cast<bool>(previous << blockColorSentinel);
    };
    const auto blockColorSentinelSurvives = [&]() {
        std::ifstream previous(blockColorOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == blockColorSentinel;
    };
    if (!seedBlockColorSentinel())
        return fail("could not seed MLEADERSTYLE group-94 refusal");
    lineWeightRaw->groups[sourceBlockColorSlot] = DRW_Variant(94, 1);
    if (lineWeightRaw->hasRawValues && !binary)
        lineWeightRaw->rawValues[sourceBlockColorSlot] = "1";
    if (lineWeightWriter.fileExport(blockColorOutput.string(), DRW::AC1027,
                                    binary, &lineWeightData, false, true)
        || !blockColorSentinelSurvives())
        return fail("conflicting MLEADERSTYLE group-94 edit was published");
    *lineWeightRaw = originalLineWeightRaw;

    lineWeightStyle->textColor = 1;
    if (!lineWeightWriter.fileExport(blockColorOutput.string(), DRW::AC1027,
            binary, &lineWeightData, false, true))
        return fail("composed MLEADERSTYLE group-93/group-94 output failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data textBlockAciReadback;
    dx_iface textBlockAciReader;
    if (!textBlockAciReader.fileImport(blockColorOutput.string(),
            &textBlockAciReadback, false))
        return fail("could not read back group-93/group-94 composition");
    const auto textBlockAciStyle = std::find_if(
        textBlockAciReadback.mLeaderStyles.begin(),
        textBlockAciReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (textBlockAciStyle == textBlockAciReadback.mLeaderStyles.end()
        || textBlockAciStyle->leaderColor != 0
        || textBlockAciStyle->textColor != 1
        || textBlockAciStyle->blockColor != 7)
        return fail("group-93/group-94 typed composition mismatch");
    lineWeightStyle->textColor = 0;

    lineWeightWriter.mutateBlockColor = true;
    if (!seedBlockColorSentinel()
        || lineWeightWriter.fileExport(blockColorOutput.string(),
                                       DRW::AC1027, binary, &lineWeightData,
                                       false, true)
        || !blockColorSentinelSurvives())
        return fail("late MLEADERSTYLE group-94 mutation was published");
    lineWeightWriter.mutateBlockColor = false;
    lineWeightStyle->blockColor = 7;
    if (!lineWeightWriter.fileExport(blockColorOutput.string(), DRW::AC1027,
                                     binary, &lineWeightData, false, true))
        return fail("same-adapter MLEADERSTYLE group-94 retry failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    dx_data blockColorReadback;
    dx_iface blockColorReader;
    if (!blockColorReader.fileImport(blockColorOutput.string(),
                                     &blockColorReadback, false))
        return fail("could not read back MLEADERSTYLE group-94 output");
    const auto emittedBlockColorStyle = std::find_if(
        blockColorReadback.mLeaderStyles.begin(),
        blockColorReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedBlockColorStyle == blockColorReadback.mLeaderStyles.end()
        || emittedBlockColorStyle->blockColor != 7
        || emittedBlockColorStyle->textColor != 0
        || emittedBlockColorStyle->leaderColor != 0
        || emittedBlockColorStyle->maxLeaderPoints != 0
        || emittedBlockColorStyle->leaderLineWeight != 25)
        return fail("MLEADERSTYLE group-94 readback lost edited or unchanged colors");
    const auto emittedBlockColorRaw = std::find_if(
        blockColorReadback.rawNamedResourceObjects.begin(),
        blockColorReadback.rawNamedResourceObjects.end(),
        [handle = emittedBlockColorStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedBlockColorRaw
        == blockColorReadback.rawNamedResourceObjects.end())
        return fail("MLEADERSTYLE group-94 raw output is missing");
    const auto emittedBlockColorCount = std::count_if(
        emittedBlockColorRaw->groups.begin(), emittedBlockColorRaw->groups.end(),
        [](const DRW_Variant& field) {
            return field.code() == 94
                && field.type() == DRW_Variant::INTEGER
                && field.i_val() == 7;
        });
    if (emittedBlockColorCount != 1)
        return fail("MLEADERSTYLE output does not contain group-94 INTEGER 7");

    const auto blockColorCrossOutput = directory
        / ("root-mleaderstyle-block-color-cross-" + encoding + ".dxf");
    dx_iface blockColorCrossWriter;
    dx_data blockColorCrossReadback;
    dx_iface blockColorCrossReader;
    if (!blockColorCrossWriter.fileExport(blockColorCrossOutput.string(),
                                          DRW::AC1027, !binary,
                                          &lineWeightData, false, true)
        || !blockColorCrossReader.fileImport(blockColorCrossOutput.string(),
                                             &blockColorCrossReadback, false))
        return fail("cross-format MLEADERSTYLE group-94 output failed");
    const auto crossBlockColorStyle = std::find_if(
        blockColorCrossReadback.mLeaderStyles.begin(),
        blockColorCrossReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossBlockColorStyle == blockColorCrossReadback.mLeaderStyles.end()
        || crossBlockColorStyle->blockColor != 7
        || crossBlockColorStyle->textColor != 0
        || crossBlockColorStyle->leaderColor != 0
        || crossBlockColorStyle->maxLeaderPoints != 0
        || crossBlockColorStyle->leaderLineWeight != 25)
        return fail("cross-format MLEADERSTYLE group-94 output lost values");

    const auto blockColorExtensionSource = directory
        / ("root-mleaderstyle-block-color-extension-" + encoding + ".dxf");
    dx_data blockColorExtensionData;
    dx_iface blockColorExtensionReader;
    if (!generateRootMLeaderStyleControl(blockColorExtensionSource, binary,
            true, 0, false, false, 0.0, 0.0, false, 25, false, false,
            false, true, true)
        || !blockColorExtensionReader.fileImport(
            blockColorExtensionSource.string(), &blockColorExtensionData,
            false))
        return fail("could not import MLEADERSTYLE block CMC-extension source");
    const auto blockColorExtensionStyle = std::find_if(
        blockColorExtensionData.mLeaderStyles.begin(),
        blockColorExtensionData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (blockColorExtensionStyle
        == blockColorExtensionData.mLeaderStyles.end())
        return fail("MLEADERSTYLE block CMC-extension style is missing");
    blockColorExtensionStyle->blockColor = 7;
    const auto blockColorExtensionOutput = directory
        / ("root-mleaderstyle-block-color-extension-output-" + encoding + ".dxf");
    const std::string blockColorExtensionSentinel =
        "existing MLEADERSTYLE block CMC-extension output survives\n";
    {
        std::ofstream previous(blockColorExtensionOutput,
            std::ios::binary | std::ios::trunc);
        if (!previous || !(previous << blockColorExtensionSentinel))
            return fail("could not seed MLEADERSTYLE block CMC-extension refusal");
    }
    dx_iface blockColorExtensionWriter;
    if (blockColorExtensionWriter.fileExport(
            blockColorExtensionOutput.string(), DRW::AC1027, binary,
            &blockColorExtensionData, false, true))
        return fail("MLEADERSTYLE group-94 edit accepted a CMC extension");
    {
        std::ifstream previous(blockColorExtensionOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != blockColorExtensionSentinel)
            return fail("MLEADERSTYLE block CMC-extension refusal replaced destination");
    }

    const auto verifyAciComposition = [&](const std::filesystem::path& path) {
        dx_data readback;
        dx_iface aciReader;
        if (!aciReader.fileImport(path.string(), &readback, false))
            return fail("could not read back composed MLEADERSTYLE ACI fields");
        const auto style = std::find_if(readback.mLeaderStyles.begin(),
            readback.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        if (style == readback.mLeaderStyles.end()
            || style->leaderColor != 3 || style->textColor != 5
            || style->blockColor != 7)
            return fail("composed MLEADERSTYLE ACI typed fields mismatch");
        const auto raw = std::find_if(readback.rawNamedResourceObjects.begin(),
            readback.rawNamedResourceObjects.end(), [style](
                    const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == style->handle;
            });
        if (raw == readback.rawNamedResourceObjects.end())
            return fail("composed MLEADERSTYLE ACI raw output is missing");
        for (const auto& expected :
             std::array<std::pair<int, int>, 3>{{{91, 3}, {93, 5}, {94, 7}}}) {
            if (std::count_if(raw->groups.begin(), raw->groups.end(),
                    [&expected](const DRW_Variant& field) {
                        return field.code() == expected.first
                            && field.type() == DRW_Variant::INTEGER
                            && field.i_val() == expected.second;
                    }) != 1)
                return fail("composed MLEADERSTYLE ACI physical field mismatch at group "
                    + std::to_string(expected.first));
        }
        return true;
    };
    const auto aciCompositionOutput = directory
        / ("root-mleaderstyle-aci-composition-" + encoding + ".dxf");
    const std::string aciCompositionSentinel =
        "existing composed MLEADERSTYLE ACI output survives\n";
    const auto seedAciCompositionSentinel = [&]() {
        std::ofstream previous(aciCompositionOutput,
            std::ios::binary | std::ios::trunc);
        return previous
            && static_cast<bool>(previous << aciCompositionSentinel);
    };
    const auto aciCompositionSentinelSurvives = [&]() {
        std::ifstream previous(aciCompositionOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == aciCompositionSentinel;
    };
    lineWeightStyle->leaderColor = 3;
    lineWeightStyle->textColor = 5;
    lineWeightStyle->blockColor = 7;
    if (!lineWeightWriter.fileExport(aciCompositionOutput.string(),
            DRW::AC1027, binary, &lineWeightData, false, true)
        || !verifyAciComposition(aciCompositionOutput))
        return fail("composed MLEADERSTYLE ACI export/readback failed: "
            + lineWeightWriter.extensionGraphFailureDetail());

    const auto conflictingAci = std::find_if(lineWeightRaw->groups.begin(),
        lineWeightRaw->groups.end(), [](const DRW_Variant& field) {
            return field.code() == 93;
        });
    if (conflictingAci == lineWeightRaw->groups.end())
        return fail("composed MLEADERSTYLE source lost group 93");
    const std::size_t conflictingAciSlot = static_cast<std::size_t>(
        conflictingAci - lineWeightRaw->groups.begin());
    if (!seedAciCompositionSentinel())
        return fail("could not seed composed MLEADERSTYLE ACI refusal");
    lineWeightRaw->groups[conflictingAciSlot] = DRW_Variant(93, 1);
    if (lineWeightRaw->hasRawValues && !binary)
        lineWeightRaw->rawValues[conflictingAciSlot] = "1";
    if (lineWeightWriter.fileExport(aciCompositionOutput.string(),
            DRW::AC1027, binary, &lineWeightData, false, true)
        || !aciCompositionSentinelSurvives())
        return fail("conflicting MLEADERSTYLE ACI source was published");
    *lineWeightRaw = originalLineWeightRaw;
    if (!lineWeightWriter.fileExport(aciCompositionOutput.string(),
            DRW::AC1027, binary, &lineWeightData, false, true)
        || !verifyAciComposition(aciCompositionOutput))
        return fail("same-adapter MLEADERSTYLE ACI retry failed: "
            + lineWeightWriter.extensionGraphFailureDetail());

    const auto aciCompositionCrossOutput = directory
        / ("root-mleaderstyle-aci-composition-cross-" + encoding + ".dxf");
    dx_iface aciCrossWriter;
    if (!aciCrossWriter.fileExport(aciCompositionCrossOutput.string(),
            DRW::AC1027, !binary, &lineWeightData, false, true)
        || !verifyAciComposition(aciCompositionCrossOutput))
        return fail("cross-format MLEADERSTYLE ACI composition failed: "
            + aciCrossWriter.extensionGraphFailureDetail());

    lineWeightWriter.mutateBlockColor = true;
    if (!seedAciCompositionSentinel()
        || lineWeightWriter.fileExport(aciCompositionOutput.string(),
            DRW::AC1027, binary, &lineWeightData, false, true)
        || !aciCompositionSentinelSurvives())
        return fail("late composed MLEADERSTYLE ACI mutation was published");
    lineWeightWriter.mutateBlockColor = false;
    lineWeightStyle->blockColor = 7;
    if (!lineWeightWriter.fileExport(aciCompositionOutput.string(),
            DRW::AC1027, binary, &lineWeightData, false, true)
        || !verifyAciComposition(aciCompositionOutput))
        return fail("late composed MLEADERSTYLE ACI same-adapter retry failed: "
            + lineWeightWriter.extensionGraphFailureDetail());
    lineWeightStyle->leaderColor = 0;
    lineWeightStyle->textColor = 0;
    lineWeightStyle->blockColor = 0;

    return true;
}
}

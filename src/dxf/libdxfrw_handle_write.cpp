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
class DxfTableControlIdentity {
    dxfReader& input;
    std::size_t depth{0};
    std::size_t xDictionaryDepth{0};
    std::uint32_t handle{0},xDictionaryHandleValue{0};
    bool header{true},ambiguous{false},xdata{false};
    bool handleSeen{false},xDictionaryHandleSeen{false};
public:
    explicit DxfTableControlIdentity(dxfReader& reader):input(reader) {}
    bool observe(int code) {
        if(!header)return true;
        if(code==0){header=false;return true;}
        if(code==102) {
            const auto value=input.getStringView();
            if(value=="}") {
                if(depth) {
                    if(depth==xDictionaryDepth)xDictionaryDepth=0;
                    --depth;
                } else ambiguous=true;
            }
            else if(value.size()>1u&&value.front()=='{') {
                if(depth==DRW::kMaxDxfApplicationGroupNesting)ambiguous=true;
                else {
                    ++depth;
                    if(depth==1u
                       && dxfKeywordEquals(value,
                                           "{ACAD_XDICTIONARY"))
                        xDictionaryDepth=depth;
                }
            } else ambiguous=true;
            return true;
        }
        if(ambiguous)return true;
        if(code==360&&depth==1u&&xDictionaryDepth==1u) {
            std::uint64_t parsed=0u;
            if(xDictionaryHandleSeen
               ||!parseRawDxfHandleLexeme(input.getStringView(),parsed)
               ||parsed==0u||parsed>UINT32_MAX
               ||parsed==DRW::NoHandle) {
                ambiguous=true;
                return true;
            }
            xDictionaryHandleValue=static_cast<std::uint32_t>(parsed);
            xDictionaryHandleSeen=true;
            return true;
        }
        if(depth)return true;
        if(code==1001){xdata=true;return true;}
        if(!xdata&&code==5) {
            std::uint64_t parsed=0u;
            if(handleSeen||!input.isValidHandleLexeme()
               ||!parseRawDxfHandleLexeme(input.getStringView(),parsed)) {
                ambiguous=true;
                return true;
            }
            // The reader's identity census and duplicate registry preserve
            // valid 64-bit lexemes, including the null admission. The
            // narrower table-control model still refuses to use null or
            // out-of-range handles as source-qualified control identities.
            if(!input.registerSelfHandle())return false;
            if(parsed>UINT32_MAX||parsed==DRW::NoHandle) {
                ambiguous=true;
                return true;
            }
            handle=static_cast<std::uint32_t>(parsed);
            handleSeen=true;
        }
        return true;
    }
    bool usable() const noexcept { return !ambiguous; }
    std::uint32_t tableHandle() const noexcept { return handle; }
    std::uint32_t xDictionaryHandle() const noexcept {
        return xDictionaryHandleValue;
    }
};
}

namespace {
bool dxfTableEntryComplete(const DRW_TableEntry& entry,
                           DRW::Version sourceVersion,
                           bool nameOptional = false);
}
namespace {
template<class Source,class Typed>
void publishDxfSymbol(dxfReader& reader,DRW_Interface& iface,std::uint8_t kind,const DRW_TableEntry& model,
                       DRW_RawDxfObject& raw,const DxfSymbolOriginalState& state,Source source,Typed typed);
}
namespace {
template<class Source,class Typed>
void publishDxfViewUcs(dxfReader& reader,std::uint8_t kind,const DRW_TableEntry& model,
                      DRW_RawDxfObject& raw,const DxfSymbolOriginalState& state,Source source,Typed typed);
}

namespace {
bool dxfTableEntryComplete(const DRW_TableEntry& entry,
                           DRW::Version sourceVersion,
                           bool nameOptional){
    if (entry.name.empty() && !nameOptional)
        return false;
    return sourceVersion == DRW::UNKNOWNV || sourceVersion <= DRW::AC1009
        || entry.handle != DRW::NoHandle;
}
}

bool dxfRW::planDxfGroupHandles() {
    if (!preflightDxfWrite())
        return false;
    if (m_dxfGroupsInputRejected)
        return failDxfWrite();
    if (m_groups.size() > DRW_Dictionary::kMaxEntries)
        return failDxfWrite();
    if (m_generatedGroupDictionarySource
        && m_generatedGroupDictionarySource->m_entries.size() != m_groups.size())
        return failDxfWrite();
    if (m_dxfGroupPlanFrozen)
        return m_plannedDxfGroupHandles.size() == m_groups.size()
            || failDxfWrite();
    if (m_groups.empty()) {
        m_dxfGroupPlanFrozen = true;
        return true;
    }
    try {
        std::set<std::string> names;
        std::size_t sourceNameBytes = DRW::kMaxDxfBinaryPayloadBytes;
        std::set<std::uint32_t> namedDestinations;
        // Index only GROUP destinations, not the potentially much larger
        // complete remap graph. Saturate at two: only uniqueness matters.
        std::map<std::uint32_t, unsigned char> remapDestinationCounts;
        for (const auto& group : m_groups) {
            const auto mapping = m_handleRemap.find(group.handle);
            if (group.handle != 0 && mapping != m_handleRemap.end())
                remapDestinationCounts.emplace(mapping->second, 0u);
        }
        for (const auto& mapping : m_handleRemap) {
            const auto count = remapDestinationCounts.find(mapping.second);
            if (count != remapDestinationCounts.end() && count->second < 2u)
                ++count->second;
        }
        // Named dictionaries are known before allocation; a future verbatim
        // dictionary must not collide with an early planned GROUP destination.
        if (!m_groups.empty()) {
            for (const auto& dictionary : m_namedDictObjects) {
                const auto target = remapObjectHandle(dictionary.handle);
                namedDestinations.insert(target);
                m_handleAllocator->reserveForWrite(target);
            }
        }
        std::vector<std::uint32_t> handles;
        std::map<std::uint32_t, std::uint32_t> sources;
        handles.reserve(m_groups.size());
        for (const auto& group : m_groups) {
            if (group.name.empty()
                || group.m_entityHandles.size() > DRW_Group::kMaxEntityHandles)
                return failDxfWrite();
            if (m_generatedGroupDictionarySource) {
                if (group.name.size() > sourceNameBytes)
                    return failDxfWrite();
                sourceNameBytes -= group.name.size();
            }
            std::string name = group.name;
            for (char& character : name)
                character = static_cast<char>(dxfAsciiUpper(
                    static_cast<unsigned char>(character)));
            if (!names.insert(std::move(name)).second)
                return failDxfWrite();
            std::unordered_set<std::uint32_t> members;
            members.reserve(group.m_entityHandles.size());
            for (const auto member : group.m_entityHandles) {
                if (member == 0 || member == DRW::NoHandle
                    || !members.insert(member).second)
                    return failDxfWrite();
            }
            if (group.handle != 0
                && (sources.count(group.handle) != 0
                    || group.handle == m_generatedNodSourceHandle
                    || group.handle == m_generatedGroupDictionarySourceHandle
                    || m_sourceBlockRecordHandles.count(group.handle) != 0
                    || m_writingContext.sourceHandleToWrittenTableMap.count(group.handle) != 0
                    || m_writingContext.sourceHandleToMintedMap.count(group.handle) != 0))
                return failDxfWrite();
            std::uint32_t target = 0;
            const auto explicitTarget = m_handleRemap.find(group.handle);
            if (group.handle != 0 && explicitTarget != m_handleRemap.end()) {
                target = explicitTarget->second;
                if (target == 0 || isDxfFixedOutputHandle(target)
                    || namedDestinations.count(target) != 0
                    || remapDestinationCounts.at(target) != 1u)
                    return failDxfWrite();
                m_handleAllocator->reserveForWrite(target);
            } else if (!allocateDxfHandle(target)) {
                return false;
            }
            if (group.handle != 0)
                sources.emplace(group.handle, target);
            handles.push_back(target);
        }
        m_plannedDxfGroupHandles.swap(handles);
        m_plannedDxfGroupSourceHandles.swap(sources);
        m_dxfGroupPlanFrozen = true;
    } catch (...) {
        return failDxfWrite();
    }
    return true;
}

bool dxfRW::writeObjects() {
    if (!preflightDxfWrite())
        return false;
    if (m_dxfRootDictEntriesInputRejected
        || m_dxfNamedDictObjectsInputRejected)
        return failDxfWrite();
    if (!planDxfGroupHandles())
        return false;
    for (const auto& group : m_plannedDxfGroupSourceHandles) {
        // A callback cannot redirect an already-used forward reference by
        // replacing caller remaps after GROUP planning.
        if (remapObjectHandle(group.first) != group.second)
            return failDxfWrite();
    }
    if ((m_generatedNodSourceHandle != 0u
            && remapObjectHandle(m_generatedNodSourceHandle) != 0xCu)
        || (m_generatedGroupDictionarySourceHandle != 0u
            && remapObjectHandle(m_generatedGroupDictionarySourceHandle) != 0xDu))
        return failDxfWrite();
    // Validate registered authored dictionaries before allocating generated
    // image/GROUP identities or entering the OBJECTS record transaction.
    try {
        DxfDictionaryEntryAdmission root;
        std::size_t sourceNameBytes = DRW::kMaxDxfBinaryPayloadBytes;
        root.accept("ACAD_GROUP", 0xDu);
        if (m_dxfDefaultPlotDictionary != 0u
            && !root.accept("ACAD_PLOTSTYLENAME", m_dxfDefaultPlotDictionary))
            return failDxfWrite();
        if (!imageDef.empty() || m_generatedImageDictionarySource)
            root.accept("ACAD_IMAGE_DICT", 0);
        for (const auto& entry : m_rootDictEntries) {
            if (m_generatedNodSource) {
                if (entry.first.size() > sourceNameBytes)
                    return failDxfWrite();
                sourceNameBytes -= entry.first.size();
            }
            std::uint64_t target = 0;
            if (!parseRawDxfHandleLexeme(entry.second, target)
                || !root.accept(entry.first, target)) {
                m_writeError = true;
                return false;
            }
        }
        for (const auto& dictionary : m_namedDictObjects) {
            if (dictionary.handle == 0
                || dictionary.hardOwner < 0 || dictionary.hardOwner > 1
                || dictionary.cloning < 0
                || dictionary.cloning > std::numeric_limits<std::int16_t>::max()
                || !dictionary.hasCompleteDxfEntries()) {
                m_writeError = true;
                return false;
            }
            DxfDictionaryEntryAdmission entries;
            for (const auto& entry : dictionary.m_entries) {
                const auto target = remapObjectHandle(entry.m_handle);
                if (target == 0 || !isSafeDxfRecordText(entry.m_name)
                    || !entries.accept(entry.m_name, target)) {
                    m_writeError = true;
                    return false;
                }
            }
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    if (imageDef.size() > DRW_Dictionary::kMaxEntries)
        return failDxfWrite();
    for (const DRW_ImageDef* definition : imageDef) {
        if (definition == nullptr
            || definition->reactorHandles.size() > dwgSafety::MaxReactorCount
            || definition->reactors.size() > dwgSafety::MaxReactorCount)
            return failDxfWrite();
    }
    RecordStateScope state(*this);
    DxfWriterRecordScope record(*writer);
    std::string imgDictH;
    std::uint32_t imageDictionaryHandle = 0;
    const auto& groupHandles = m_plannedDxfGroupHandles;
    std::vector<std::string> imageDictionaryKeys;
    std::vector<DxfDictionaryOutputEntry> imageDictionaryEntries;
    try {
        if (!imageDef.empty() || m_generatedImageDictionarySource) {
            imageDictionaryHandle = m_plannedImageDictionaryHandle;
            if (imageDictionaryHandle == 0u && !allocateDxfHandle(imageDictionaryHandle))
                return false;
            m_plannedImageDictionaryHandle = imageDictionaryHandle;
            imgDictH = toHexStr(imageDictionaryHandle);
            if (!DRW::reserve(imageDictionaryKeys,
                              static_cast<int>(imageDef.size())))
                return failDxfWrite();
            std::set<std::string> normalizedKeys;
            if (m_generatedImageDictionarySource) {
                for (const auto& entry : m_generatedImageDictionarySource->m_entries) {
                    if (m_plannedImageDefinitions.count({m_generatedImageDictionaryGeneration, entry.m_handle}) != 0u)
                        normalizedKeys.insert(dxfSymbolNameKey(entry.m_name));
                }
            }
            for (const DRW_ImageDef* definition : imageDef) {
                const std::string& imageName = definition->name;
                const std::size_t separator = imageName.find_last_of("/\\");
                const std::size_t basenameStart = separator == std::string::npos
                    ? 0 : separator + 1;
                const std::size_t extension = imageName.find_last_of('.');
                const std::size_t basenameEnd = extension == std::string::npos
                        || extension < basenameStart
                    ? imageName.size() : extension;
                std::string base = imageName.substr(
                    basenameStart, basenameEnd - basenameStart);
                if (base.empty())
                    base = "image";
                const auto normalize = [](std::string value) {
                    for (char& character : value) {
                        if (character >= 'a' && character <= 'z')
                            character = static_cast<char>(character - 'a' + 'A');
                    }
                    return value;
                };
                std::string key = base;
                for (std::size_t suffix = 2;
                     !normalizedKeys.insert(normalize(key)).second;
                     ++suffix) {
                    key = base + "_" + std::to_string(suffix);
                }
                imageDictionaryKeys.push_back(std::move(key));
            }
            if (m_generatedImageDictionarySource) {
                std::map<std::uint32_t, std::size_t> indices;
                for (std::size_t index = 0; index < imageDef.size(); ++index)
                    if (!indices.emplace(imageDef[index]->handle, index).second) return failDxfWrite();
                std::vector<bool> selected(imageDef.size(), false);
                if (!DRW::reserve(imageDictionaryEntries,
                                  static_cast<int>(imageDef.size())))
                    return failDxfWrite();
                for (const auto& entry : m_generatedImageDictionarySource->m_entries) {
                    const auto definition = m_plannedImageDefinitions.find(
                        {m_generatedImageDictionaryGeneration, entry.m_handle});
                    if (definition == m_plannedImageDefinitions.end()) return failDxfWrite();
                    const auto index = indices.find(definition->second->handle);
                    if (index == indices.end() || selected[index->second]) return failDxfWrite();
                    selected[index->second] = true;
                    imageDictionaryEntries.push_back({entry.m_name, definition->second->handle,
                        dictionaryEntryCode(entry, m_generatedImageDictionarySource->hardOwner == 1 ? 360 : 350)});
                }
                for (std::size_t index = 0; index < imageDef.size(); ++index)
                    if (!selected[index]) imageDictionaryEntries.push_back(
                        {imageDictionaryKeys[index], imageDef[index]->handle, 350});
            }
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }
    if (m_generatedNodSource) {
        std::vector<DxfDictionaryOutputEntry> selected;
        std::vector<DxfDictionaryOutputEntry> ordered;
        std::map<std::string, std::size_t> selectedKeys;
        std::vector<bool> used;
        try {
            const auto select = [&](std::string_view key, std::uint32_t target) {
                if (selected.size() >= DRW_Dictionary::kMaxEntries
                    || !selectedKeys.emplace(dxfSymbolNameKey(key), selected.size()).second)
                    return false;
                selected.push_back({key, target, 350});
                return true;
            };
            if (!select("ACAD_GROUP", 0xDu)
                || (m_dxfDefaultPlotDictionary != 0u
                    && !select("ACAD_PLOTSTYLENAME", m_dxfDefaultPlotDictionary))
                || ((!imageDef.empty() || m_generatedImageDictionarySource) && !select("ACAD_IMAGE_DICT", imageDictionaryHandle)))
                return failDxfWrite();
            for (const auto& entry : m_rootDictEntries) {
                std::uint64_t target = 0;
                if (!parseRawDxfHandleLexeme(entry.second, target)
                    || target > std::numeric_limits<std::uint32_t>::max()
                    || !select(entry.first, static_cast<std::uint32_t>(target)))
                    return failDxfWrite();
            }
            used.resize(selected.size(), false);
            ordered.reserve(selected.size());
            for (const auto& entry : m_generatedNodSource->m_entries) {
                const auto key = dxfSymbolNameKey(entry.m_name);
                const auto target = selectedKeys.find(key);
                if (target == selectedKeys.end())
                    continue; // Existing export projection, not source-completeness proof.
                const auto& projection = selected[target->second];
                if ((key != "ACAD_IMAGE_DICT" || imageDef.empty() || m_generatedImageDictionarySource)
                    && remapObjectHandle(entry.m_handle) != projection.target)
                    return failDxfWrite();
                ordered.push_back({entry.m_name, projection.target,
                    dictionaryEntryCode(entry, m_generatedNodSource->hardOwner == 1 ? 360 : 350)});
                used[target->second] = true;
            }
            for (std::size_t index = 0; index < selected.size(); ++index) {
                if (!used[index])
                    ordered.push_back(selected[index]); // Explicitly generated/authored entry.
            }
        } catch (...) {
            return failDxfWrite();
        }
        if (!writeDictionaryRecord(*m_generatedNodSource, 0xCu, 0u,
                !m_generatedNodSource->omitLegacyDxfCloning(version), &ordered))
            return false;
    } else {
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "C");
    if (version >= DRW::AC1014) {
        writer->writeString(330, "0");
    }
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(281, 1);
    writer->writeString(3, "ACAD_GROUP");
    writer->writeString(350, "D");
    if (m_dxfDefaultPlotDictionary != 0u) {
        writer->writeString(3, "ACAD_PLOTSTYLENAME");
        writer->writeString(350, toHexStr(m_dxfDefaultPlotDictionary));
    }
    if (!imageDef.empty() || m_generatedImageDictionarySource) {
        writer->writeString(3, "ACAD_IMAGE_DICT");
        writer->writeString(350, imgDictH);
    }
    //Slice (spine-dicts): re-attach raw-net-routed named dictionaries to the
    //regenerated root NamedObjectsDictionary so they are reachable (not pruned as
    //orphans). The filter populates (name, hex-handle) from the source root dict;
    //each handle matches the verbatim code-5 of a dictionary re-emitted later in
    //this OBJECTS section. ACAD_GROUP / root / C-D collisions are excluded there.
    for (const std::pair<std::string, std::string> &entry : m_rootDictEntries) {
        writer->writeUtf8String(3, entry.first);
        writer->writeString(350, entry.second);
    }
    }
    if (!preflightDxfWrite()
        || (m_generatedNodSourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(m_generatedNodSourceHandle, 0xCu)))
        return false;
    // GROUP identities were planned before dependent emission. Preserve the
    // source dictionary's independent entry order and per-key ownership role.
    if (m_generatedGroupDictionarySource) {
        std::vector<DxfDictionaryOutputEntry> entries;
        try {
            if (m_generatedGroupDictionarySource->m_entries.size() != m_groups.size())
                return failDxfWrite();
            std::map<std::uint32_t, const DRW_Group*> groups;
            for (const auto& group : m_groups) {
                if (group.handle == 0 || !groups.emplace(group.handle, &group).second)
                    return failDxfWrite();
            }
            entries.reserve(groups.size());
            for (const auto& entry : m_generatedGroupDictionarySource->m_entries) {
                const auto group = groups.find(entry.m_handle);
                const auto emitted = m_plannedDxfGroupSourceHandles.find(entry.m_handle);
                if (group == groups.end() || group->second->name != entry.m_name
                    || emitted == m_plannedDxfGroupSourceHandles.end())
                    return failDxfWrite();
                entries.push_back({entry.m_name, emitted->second,
                    dictionaryEntryCode(entry, m_generatedGroupDictionarySource->hardOwner == 1 ? 360 : 350)});
            }
        } catch (...) {
            return failDxfWrite();
        }
        if (!writeDictionaryRecord(*m_generatedGroupDictionarySource, 0xDu, 0xCu,
                !m_generatedGroupDictionarySource->omitLegacyDxfCloning(version), &entries))
            return false;
    } else {
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "D");
    writer->writeString(330, "C");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(281, 1);
    for (std::size_t i = 0; i < m_groups.size(); ++i) {
        //Unnamed groups carry a generated "*An" name; named groups carry their
        //real name. The D-dict entry name mirrors the GROUP's name field.
        writer->writeUtf8String(3, m_groups[i].name);
        writer->writeString(350, toHexStr(groupHandles[i]));
    }
    }
    if (!preflightDxfWrite()
        || (m_generatedGroupDictionarySourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(m_generatedGroupDictionarySourceHandle, 0xDu)))
        return false;
    if (m_dxfDefaultPlotDictionary != 0u) {
        const auto dict = toHexStr(m_dxfDefaultPlotDictionary);
        const auto placeholder = toHexStr(m_dxfDefaultPlotPlaceholder);
        if (!writer->writeString(0, m_dxfDefaultPlotDictionaryRecord)
            || !writer->writeString(5, dict)
            || !writer->writeString(330, "C")
            || !writer->writeString(100, "AcDbDictionary")
            || !writer->writeInt16(281, 1)
            || !writer->writeString(3, "Normal")
            || !writer->writeString(350, placeholder)
            || !writer->writeString(100, "AcDbDictionaryWithDefault")
            || !writer->writeString(340, placeholder)
            || !writer->writeString(0, "ACDBPLACEHOLDER")
            || !writer->writeString(5, placeholder)
            || !writer->writeString(330, dict))
            return failDxfWrite();
    }
//write IMAGEDEF_REACTOR
    for (const auto& planned : m_plannedImageDefinitions) {
        const auto source = m_imagePlanSources.find(planned.second);
        if (source == m_imagePlanSources.end()) return failDxfWrite();
        const auto replacements = m_regeneratedImageSourceReactors.find(planned.second);
        for (const auto& reactor : source->second->selectedReactors)
            if (replacements == m_regeneratedImageSourceReactors.end()
                || replacements->second.count(reactor.handle) != 1u) return failDxfWrite();
    }
    for (unsigned int i=0; i<imageDef.size(); i++) {
        DRW_ImageDef *id = imageDef.at(i);
        std::map<std::string, const DRW_ImageDefinitionReactor*> selected;
        const auto plan = m_imagePlanSources.find(id);
        const auto replacements = m_regeneratedImageSourceReactors.find(id);
        try {
            if (plan != m_imagePlanSources.end()
                && replacements != m_regeneratedImageSourceReactors.end()) {
                for (const auto& candidate : plan->second->selectedReactors) {
                    const auto replacement = replacements->second.find(candidate.handle);
                    if (replacement != replacements->second.end())
                        selected.emplace(toHexStr(replacement->second), &candidate);
                }
            }
        } catch (...) {
            return failDxfWrite();
        }
        for (auto it=id->reactors.begin() ; it != id->reactors.end(); ++it ) {
            const auto found = selected.find(it->first);
            const DRW_ImageDefinitionReactor* source = found == selected.end() ? nullptr : found->second;
            writer->writeString(0, "IMAGEDEF_REACTOR");
            writer->writeString(5, (*it).first);
            writer->writeString(330, (*it).second);
            if (source != nullptr && !writeTableEntryAppData(*source)) return false;
            writer->writeString(100, "AcDbRasterImageDefReactor");
            writer->writeInt32(90, 2); //version 2=R14 to v2010
            writer->writeString(330, (*it).second);
            if (source != nullptr && !source->extData.empty() && !writeExtData(source->extData)) return false;
        }
    }
    if (!imageDef.empty() || m_generatedImageDictionarySource) {
        if (m_generatedImageDictionarySource) {
            if (!writeDictionaryRecord(*m_generatedImageDictionarySource,
                    imageDictionaryHandle, 0xCu, true, &imageDictionaryEntries)
                || !preflightDxfWrite()
                || !bindDxfWriteSourceObjectHandle(m_generatedImageDictionarySource->handle,
                                                   imageDictionaryHandle)) return false;
        } else {
        writer->writeString(0, "DICTIONARY");
        writer->writeString(5, imgDictH);
        writer->writeString(330, "C");
        writer->writeString(100, "AcDbDictionary");
        writer->writeInt16(281, 1);
        for (unsigned int i=0; i<imageDef.size(); i++) {
            writer->writeUtf8String(3, imageDictionaryKeys.at(i));
            writer->writeString(350, toHexStr(imageDef.at(i)->handle) );
        }
        }
    }
    for (unsigned int i=0; i<imageDef.size(); i++) {
        DRW_ImageDef *id = imageDef.at(i);
        writer->writeString(0, "IMAGEDEF");
        writer->writeString(5, toHexStr(id->handle) );
        // Owner 330 = the AcDbRasterImageDef dictionary (imgDictH). A missing
        // owner triggers an INVALID_OWNER_HANDLE audit/repair in ezdxf/AutoCAD.
        // imgDictH is non-empty whenever imageDef is non-empty (set above).
        if (version > DRW::AC1014 && !imgDictH.empty()) {
            id->parentHandle = imageDictionaryHandle;
            writer->writeString(330, imgDictH);
        }
        if (!writeTableEntryAppData(*id, false))
            return false;
        const std::size_t reactorCapacity = std::min<std::size_t>(
            dwgSafety::MaxReactorCount,
            id->reactorHandles.size() + id->reactors.size());
        std::vector<std::uint32_t> emittedReactors;
        if (!DRW::reserve(emittedReactors,
                          static_cast<int>(reactorCapacity)))
            return failDxfWrite();
        const auto appendReactor = [&emittedReactors](std::uint32_t handle) {
            if (handle == 0u
                || emittedReactors.size() >= dwgSafety::MaxReactorCount)
                return false;
            emittedReactors.push_back(handle);
            return true;
        };
        const auto replacements = m_regeneratedImageSourceReactors.find(id);
        for (const auto source : id->reactorHandles) {
            if (replacements != m_regeneratedImageSourceReactors.end()
                && replacements->second.count(source) != 0u) continue;
            const auto emitted = m_referenceResolver ? resolveReference(source) : remapObjectHandle(source);
            if (source != 0u && m_referenceResolver && emitted == 0u) continue;
            if (!appendReactor(emitted))
                return failDxfWrite();
        }
        if (version < DRW::AC1014 && !emittedReactors.empty()) return failDxfWrite();
        // Minted reactor identities are final output IDs: never source-remap
        // them, even when an unrelated source has the same integer handle.
        for (const auto& reactor : id->reactors) {
            std::uint32_t emitted = 0u;
            if (!DxfHex::parse(reactor.first.data(),
                               reactor.first.data() + reactor.first.size(), emitted)
                || !appendReactor(emitted)) return failDxfWrite();
        }
        // Check collisions without reordering the retained source links or
        // charging a tree node for every reactor in a large valid record.
        std::vector<std::uint32_t> uniqueReactors;
        if (!DRW::reserve(uniqueReactors,
                          static_cast<int>(emittedReactors.size())))
            return failDxfWrite();
        uniqueReactors.assign(emittedReactors.begin(), emittedReactors.end());
        std::sort(uniqueReactors.begin(), uniqueReactors.end());
        if (std::adjacent_find(uniqueReactors.begin(), uniqueReactors.end()) != uniqueReactors.end())
            return failDxfWrite();
        writer->writeString(102, "{ACAD_REACTORS");
        for (const auto reactor : emittedReactors) {
            writer->writeString(330, toHexStr(reactor));
        }
        writer->writeString(102, "}");
        writer->writeString(100, "AcDbRasterImageDef");
        writer->writeInt32(90, id->imgVersion);
        writer->writeUtf8String(1, id->name);
        writer->writeDouble(10, id->u);
        writer->writeDouble(20, id->v);
        writer->writeDouble(11, id->up);
        // The published IMAGEDEF table lists 12, but LibreCAD's established
        // files and interoperable DXF writers encode pixel size as a 2D point
        // (11/21). The reader accepts both forms.
        writer->writeDouble(21, id->vp);
        writer->writeInt16(280, id->loaded);
        writer->writeInt16(281, id->resolution);
        if (!id->extData.empty() && !writeExtData(id->extData))
            return false;
    }
    for (const auto& source : m_plannedImageSourceHandles) {
        if (m_generatedImageDictionarySource && source.first == m_generatedImageDictionarySource->handle) continue;
        if (!preflightDxfWrite() || !bindDxfWriteSourceObjectHandle(source.first, source.second)) return false;
    }
    //F4-followup: emit the named-dictionary OBJECTS the filter routed via
    //setNamedDictObjects (DWG->DXF). The root C dict already references these by
    //handle (setRootDictEntries spliced their (name, handle) into C above); this
    //makes them exist as reachable objects with a valid owner, clearing the
    //INVALID_OWNER_HANDLE fixes ezdxf otherwise applies to the dangling 350s.
    for (const DRW_Dictionary &dict : m_namedDictObjects) {
        if (m_writingContext.sourceHandleToWrittenTableMap.count(
                dict.handle) != 0)
            return failDxfWrite();
        const std::uint32_t dictionaryHandle =
            remapObjectHandle(dict.handle);
        if (dictionaryHandle == 0
            || isDxfFixedOutputHandle(dictionaryHandle)
            || !reserveHandle(dictionaryHandle)) {
            m_writeError = true;
            return false;
        }
        if (!writeDictionaryRecord(dict, dictionaryHandle,
                dict.parentHandle ? remapObjectHandle(dict.parentHandle) : 0xCu,
                version > DRW::AC1014, nullptr, DxfDictionaryRecordPhase::Emit))
            return false;
        if (!preflightDxfWrite()
            || !bindDxfWriteSourceObjectHandle(dict.handle, dictionaryHandle))
            return false;
    }

    //F3: emit each GROUP object, owned by the ACAD_GROUP D dict (which already
    //lists it as a (name, minted-handle) entry above). Every source member must
    //resolve through the writeEntity source->minted map; silently omitting one
    //would publish a structurally valid but semantically incomplete group.
    const auto &srcToMinted = m_writingContext.sourceHandleToMintedMap;
    for (std::size_t i = 0; i < m_groups.size(); ++i) {
        const DRW_Group &grp = m_groups[i];
        writer->writeString(0, "GROUP");
        writer->writeString(5, toHexStr(groupHandles[i]));
        if (!writeTableEntryAppData(grp))
            return false;
        writer->writeString(330, "D");
        writer->writeString(100, "AcDbGroup");
        writer->writeUtf8String(300, grp.m_description);
        writer->writeInt16(70, grp.m_isUnnamed ? 1 : 0);
        writer->writeInt16(71, grp.m_selectable ? 1 : 0);
        for (std::uint32_t memberSrc : grp.m_entityHandles) {
            auto it = srcToMinted.find(memberSrc);
            if (it == srcToMinted.end())
                return failDxfWrite();
            writer->writeString(340, toHexStr(it->second));
        }
        if (!grp.extData.empty() && !writeExtData(grp.extData))
            return false;
        // An authored GROUP may have no source identity. A supplied source
        // handle must bind to the record serialized, not its allocation alone.
        // A later failure rolls back the enclosing OBJECTS state and bytes.
        if (!preflightDxfWrite()
            || (grp.handle != DRW::NoHandle
                && !bindDxfWriteSourceObjectHandle(grp.handle, groupHandles[i])))
            return false;
    }

    if (m_writeError || writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    iface->writeObjects();
    if (m_writeError || writer->hasWriteError())
        return false;
    const auto inspect = [this](std::string_view bytes) {
        return inspectDxfWriteSection(m_dxfObjectsWriteInspector, bytes);
    };
    if (!preflightDxfWrite() || !commitDxfWriteSection(record, inspect)) {
        m_writeError = true;
        return false;
    }
    state.commit();

    // IMAGEDEF pointers are owned by this write session. Keep them alive until
    // every OBJECTS byte has committed; resetDxfWriteSession discards carriers
    // from a failed attempt before the next callback traversal.
    for (DRW_ImageDef *id : imageDef)
        delete id;
    imageDef.clear();
    return true;
}

bool dxfRW::writeExtData(
    const std::vector<std::shared_ptr<DRW_Variant>> &ed) {
    if (!preflightDxfWrite())
        return false;
    // Keep the shared owners in place; materializing a second pointer array
    // does not add ownership or validation strength.
    return writeExtDataRange(ed, [](const std::shared_ptr<DRW_Variant>& value) {
        return value.get();
    });
}

bool dxfRW::writeExtData(const std::vector<DRW_Variant*> &ed){
    return writeExtDataRange(ed, [](DRW_Variant* value) { return value; });
}

bool dxfRW::processDxf() {
    DRW_DBG("dxfRW::processDxf() start processing dxf\n");
    int code {-1};
    bool inSection {false};
    auto* identityHandler=dynamic_cast<DRW_DxfIdentitySourceHandler*>(iface);
    const bool identitySelected=identityHandler&&identityHandler->wantsDxfIdentitySource();
    dxfIdentitySource::Capture identitySource(*reader);
    if(identitySelected)identitySource.start(identityHandler->dxfIdentitySourceLimits());
    auto* wholeHandler=dynamic_cast<WholeSourceV2::Handler*>(iface);
    const bool wholeSelected=wholeHandler&&wholeHandler->wholeSourceSelected(this);
    WholeSourceV2::Capture wholeCapture(*reader);
    if(wholeSelected)wholeCapture.start(wholeHandler->wholeSourceLimits());
    const auto publishIdentity=[&]() {
        if(wholeSelected)wholeCapture.finish(*wholeHandler,this);
        if(!identitySelected)return;
        identitySource.finish();
        if(m_dxfIdentityDelivery.state.enabled)captureDxfIdentityDelivery(identitySource.source());
        reader->m_identityPublication=&identitySource.source();
        struct Clear {const DRW_DxfIdentitySource*& value;~Clear(){value=nullptr;}} clear{reader->m_identityPublication};
        identityHandler->addDxfIdentitySource(identitySource.source());
    };

    reader->setIgnoreComments( false);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG(" code\n");
        /* at this level we should only get:
         999 - Comment
         0 - SECTION or EOF
         2 - section name
         everything else between "2 - section name" and "0 - ENDSEC" is handled in process() methods
        */
        switch (code) {
        case 999: // when DXF was created by libdxfrw, first record is a comment with dxfrw version info
            if (!appendDxfReadHeaderComment(reader->getRawValue()))
                return false;
            continue;

            case 0:
                // DXF comment policy: retain 999 records before the first SECTION
                // in DRW_Header; comments inside sections are deliberately skipped
                // by dxfReader and are not part of typed or raw-record replay.
                reader->setIgnoreComments(true);
                if (inSection)
                    return setError(DRW::BAD_READ_SECTION);
                {
                const std::string_view sectionstr = reader->getStringView();

                    if (dxfKeywordEquals(sectionstr, "SECTION")) {
                        DRW_DBG(sectionstr.data());
                        DRW_DBG(" new section\n");
                        inSection = true;
                        continue;
                    }
                    if (dxfKeywordEquals(sectionstr, "EOF")) {
                        publishIdentity();
                        return true; //found EOF terminate
                    }
                }
                return setError(DRW::BAD_READ_SECTION);

        case 2:
                if (!inSection)
                    return setError(DRW::BAD_READ_SECTION);
                {
                bool processed{false};
                const std::string_view sectionName = reader->getStringView();

                    DRW_DBG(sectionName.data());
                    DRW_DBG(" process section\n");
                    if (dxfKeywordEquals(sectionName, "HEADER")) {
                        processed = processHeader();
                    }
                else if (dxfKeywordEquals(sectionName, "CLASSES")) {
                    processed = processClasses();
                    }
                    else if (dxfKeywordEquals(sectionName, "TABLES")) {
                        processed = processTables();
                    }
                    else if (dxfKeywordEquals(sectionName, "BLOCKS")) {
                        processed = processBlocks();
                    }
                    else if (dxfKeywordEquals(sectionName, "ENTITIES")) {
                        processed = processEntities(false);
                        if (processed
                            && !dxfKeywordEquals(nextentity, "ENDSEC")) {
                            processed = setError(DRW::BAD_READ_ENTITIES);
                        }
                    }
                    else if (dxfKeywordEquals(sectionName, "OBJECTS")) {
                        processed = processObjects();
                    }
                    else {
                        DRW_DBG(" section unknown or not supported\n");
                        processed = processRawDxfSection(sectionName);
                        if (!processed)
                            return false;
                    }

                    if (!processed) {
                        DRW_DBG("  failed\n");
                        if (failDxfReadBudget())
                            return false;
                        // Keep the specific section error (for example
                        // BAD_READ_TABLES from a malformed table entry)
                        // instead of replacing it with the generic section
                        // failure.
                        return error == DRW::BAD_NONE
                            ? setError(DRW::BAD_READ_SECTION)
                            : false;
                    }

                    inSection = false;
                }
                continue;

            default:
                // The outer stream contains only section framing. A record
                // body outside a SECTION must not be skipped as a successful
                // read, since table/object state may be required by ENTITIES.
                return setError(DRW::BAD_READ_SECTION);
        }
    }

    if (failDxfReadBudget())
        return false;

    if (0 == code && reader->getStringView() == "EOF") {
        // in case the final EOF has no newline we end up here!
        // this is caused by filestr->good() which is false for missing newline on EOF
        publishIdentity();return true;
    }

    return setError(DRW::BAD_UNKNOWN);
}

bool dxfRW::processRawDxfSection(std::string_view sectionName) {
    if (sectionName.empty())
        return setError(DRW::BAD_READ_SECTION);

    DRW_RawDxfSection section;
    const auto& retainedBudget = reader->retainedByteBudget();
    if (retainedBudget != nullptr) {
        section.m_retainedTextLease =
            std::make_shared<DxfReadRetainedLease>(retainedBudget);
        if (!section.m_retainedTextLease->add(sectionName.size()))
            return failDxfReadRetainedBudget();
    }
    section.m_name.assign(sectionName.data(), sectionName.size());
    section.m_hasRawValues = !binFile;
    DxfRawHandleLexemeScope handleLexemes(*reader);
    int applicationDepth = 0;
    int code = 0;
    std::size_t pairCount = 0;
    while (reader->readRec(&code)) {
        if (++pairCount > DRW::kMaxDxfApplicationGroupPairs)
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 0
            && dxfKeywordEquals(reader->getStringView(), "ENDSEC")) {
            if (applicationDepth != 0)
                return setError(DRW::BAD_CODE_PARSED);
            section.m_version = reader->getSourceVersion();
            const bool captureAcds = m_dxfAcdsSourceLedger.enabled
                && dxfKeywordEquals(section.m_name,"ACDSDATA");
            if (captureAcds) (void)captureDxfAcdsSection(section);
            struct SourceScope {
                const DRW_RawDxfSection*& active;
                ~SourceScope() { active = nullptr; }
            } sourceScope{m_dxfAcdsActiveSource};
            if (captureAcds) m_dxfAcdsActiveSource = &section;
            iface->addRawDxfSection(section);
            return true;
        }

        DRW_RawDxfObject group;
        group.m_retainedTextLease = section.m_retainedTextLease;
        if (!captureRawGroup(group, code,
                             /*validateHandles=*/applicationDepth == 0 || code != 5,
                             /*selfHandle=*/applicationDepth == 0)) {
            recordInvalidRawHandleDiagnostic();
            return setError(DRW::BAD_CODE_PARSED);
        }
        if (group.groups.empty()
            || !updateRawDxfApplicationDepth(group.groups.back(),
                                               applicationDepth))
            return setError(DRW::BAD_CODE_PARSED);
        try {
            section.m_groups.push_back(std::move(group.groups.back()));
            section.m_rawValues.push_back(std::move(group.rawValues.back()));
        } catch (...) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    recordInvalidRawHandleDiagnostic();
    return setError(DRW::BAD_READ_SECTION);
}

bool dxfRW::processHeader() {
    DRW_DBG("dxfRW::processHeader\n");
    auto* materialSource = dynamic_cast<DRW_DxfHeaderMaterialSourceHandler*>(iface);
    const bool captureMaterial = materialSource && materialSource->wantsDxfHeaderMaterialSource();
    DxfHeaderMaterialCapture materialCapture(*reader, captureMaterial);
    int code;
    std::string_view sectionstr;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG(" processHeader\n");
        if (code == 0) {
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG(" processHeader\n\n");
            if (dxfKeywordEquals(sectionstr, "ENDSEC")) {
                if (!header.finalizeDxfHeader(reader))
                    return setError(DRW::BAD_CODE_PARSED);
                // Naming diagnostics must observe the original declaration,
                // not the canonical spelling reapplied during finalization.
                // R2007+ DXF uses UTF8, so legacy metadata selects no byte
                // decoder there. These bounded advisories are nonfatal.
                if (!reader->hasSourceVersion()
                    || reader->getSourceVersion() < DRW::AC1021) {
                    const auto selection = reader->declaredCodePageSelection();
                    const char* diagnosticCode = nullptr;
                    const char* diagnosticMessage = nullptr;
                    if (selection.kind == DRW_CodePageKind::CompatibilityAlias) {
                        diagnosticCode = "compatibility-codepage-alias";
                        diagnosticMessage = reader->dxfCodePagePolicy() == DRW::DxfCodePagePolicy::ExactNamed
                            ? "declared name is a historical compatibility alias; explicit exact input selection is separate"
                            : "legacy codepage alias uses a historical compatibility decoder; byte equivalence is not assured";
                    } else if (selection.kind == DRW_CodePageKind::Unavailable) {
                        diagnosticCode = "unavailable-codepage";
                        diagnosticMessage = reader->dxfCodePagePolicy() == DRW::DxfCodePagePolicy::ExactNamed
                            ? "declared spelling lacks a historical selection route; explicit exact input selection is separate"
                            : "recognized codepage has no implemented selection route; compatibility fallback retained";
                    } else if (selection.kind == DRW_CodePageKind::Unknown) {
                        diagnosticCode = "unknown-codepage";
                        diagnosticMessage = reader->dxfCodePagePolicy() == DRW::DxfCodePagePolicy::ExactNamed
                            ? "unrecognized declaration is ineligible for exact named decoding"
                            : "unrecognized codepage uses the compatibility fallback";
                    } else if (selection.selectedName != nullptr
                               && std::string_view(selection.selectedName) != reader->getCodePage()) {
                        diagnosticCode = "reapplied-codepage";
                        const bool exactUtf8 = std::string_view(selection.selectedName) == "UTF-8"
                            && reader->dxfCodePagePolicy() != DRW::DxfCodePagePolicy::Compatible;
                        diagnosticMessage = exactUtf8
                            ? "legacy codepage metadata was normalized; the explicit UTF-8 decoder remains selected for input"
                            : "legacy codepage metadata was normalized and reapplied by compatibility policy";
                    }
                    if (diagnosticCode != nullptr)
                        recordOperationDiagnostic(DRW::OperationPhase::Header,
                            DRW::OperationCause::ValidationFailure,
                            diagnosticCode, diagnosticMessage, 0, false, 0, false, true);
                }
                materialCapture.finish();
                if (captureMaterial)
                    materialSource->addDxfHeaderMaterialSource(materialCapture.result);
                iface->addHeader(&header);
                return true;  //found ENDSEC terminate
            }

            DRW_DBG("unexpected 0 code in header!\n");
            return setError(DRW::BAD_READ_HEADER);
        }

        if (!header.parseCodeImpl(code, reader, !header.m_dxfHeaderFinalized)) {
            // An unrecognised $ACADVER no longer fails here, so a failure at
            // this point is a malformed record rather than a version problem
            // and must not be reported as BAD_VERSION: the source version is
            // UNKNOWNV for every such file, and classifying on it would label
            // any unrelated header parse failure a version failure.
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_HEADER);
}

bool dxfRW::processClasses() {
    DRW_DBG("dxfRW::processClasses\n");
    int code = 0;
    bool reading = false;
    DRW_Class cls;
    std::vector<DRW_Class> pendingClasses;
    auto* classSource = dynamic_cast<DRW_DxfClassSourceHandler*>(iface);
    if (classSource && !classSource->wantsDxfClassSource()) classSource = nullptr;
    auto* classShape = dynamic_cast<DRW_DxfClassShapeHandler*>(iface);
    if (classShape && !classShape->wantsDxfClassShape()) classShape = nullptr;
    // Keep observation bounded without allocating per CLASS row. Rows beyond
    // this small inventory remain explicitly unavailable to observers.
    std::array<bool,8> pendingClassKnown{};
    std::array<bool,8> pendingClassHasInstanceCount{};
    bool classKnown = true;
    DxfReadRetainedReservation classTextReservation(
        reader->retainedByteBudget(), 0u);
    std::size_t classTextBytes = 0u;
    bool hasRecName = false;
    bool hasClassName = false;
    bool hasAppName = false;
    bool hasProxyFlag = false;
    bool hasInstanceCount = false;
    bool hasWasaProxyFlag = false;
    bool hasEntityFlag = false;

    auto retainClassText = [&](std::string value,
                               std::string& destination) -> bool {
        const std::size_t maxSize =
            (std::numeric_limits<std::size_t>::max)();
        if (value.size() > maxSize - classTextBytes)
            return failDxfReadRetainedBudget();
        const std::size_t nextBytes = classTextBytes + value.size();
        if (!classTextReservation.resize(nextBytes))
            return failDxfReadRetainedBudget();
        classTextBytes = nextBytes;
        destination = std::move(value);
        return true;
    };

    auto finishClass = [&]() -> bool {
        if (!reading)
            return true;
        // Every CLASS group defined by the DXF reference is mandatory. An
        // internal proxy class may have an empty record name, but it must still
        // carry code 1; otherwise default-initialized metadata would be
        // published as a plausible class. Group 91 was introduced with the
        // R2004 class-instance trailer and is absent from older records.
        if (!hasRecName || !hasClassName || !hasAppName || !hasProxyFlag
            || !hasWasaProxyFlag || !hasEntityFlag
            || (reader->getSourceVersion() > DRW::AC1015
                && !hasInstanceCount)) {
            DRW_DBG("malformed CLASS record: missing required group\n");
            return false;
        }
        if (pendingClasses.size() >= DRW::kMaxDxfClasses)
            return false;
        // Transfer the current row into the section batch. Copying here would
        // temporarily duplicate its three retained strings without charging
        // those bytes to the aggregate retained-text budget.
        pendingClasses.push_back(std::move(cls));
        if ((classSource || classShape) && pendingClasses.size() <= pendingClassKnown.size()) {
            pendingClassKnown[pendingClasses.size()-1u] = classKnown;
            pendingClassHasInstanceCount[pendingClasses.size()-1u] = hasInstanceCount;
        }
        cls = DRW_Class{};
        return true;
    };

    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG(" processClasses\n");
        if (code == 0) {
            if (!finishClass())
                return setError(DRW::BAD_CODE_PARSED);
            const std::string_view sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG(" processClasses\n\n");
            if (dxfKeywordEquals(sectionstr, "CLASS")) {
                reading = true;
                cls = DRW_Class{};
                classKnown = true;
                hasRecName = false;
                hasClassName = false;
                hasAppName = false;
                hasProxyFlag = false;
                hasInstanceCount = false;
                hasWasaProxyFlag = false;
                hasEntityFlag = false;
                continue;
            }
            if (dxfKeywordEquals(sectionstr, "ENDSEC")) {
                for (std::size_t i = 0u; i < pendingClasses.size(); ++i) {
                    if (classSource) classSource->addDxfClassSource(pendingClasses[i],
                        i < pendingClassKnown.size() && pendingClassKnown[i]);
                    if (classShape) classShape->addDxfClassShape(pendingClasses[i],
                        i < pendingClassKnown.size() && pendingClassKnown[i],
                        i >= pendingClassHasInstanceCount.size() ? DRW_DxfClassShapeHandler::InstanceCountShape::Unavailable
                            : pendingClassHasInstanceCount[i] ? DRW_DxfClassShapeHandler::InstanceCountShape::Present
                            : DRW_DxfClassShapeHandler::InstanceCountShape::Absent);
                    iface->addDxfClass(pendingClasses[i]);
                }
                return true;
            }

            DRW_DBG("unexpected 0 code in classes section!\n");
            return setError(DRW::BAD_READ_HEADER);
        }

        if (!reading)
            return setError(DRW::BAD_CODE_PARSED);

        switch (code) {
        case 1:
            if (hasRecName)
                return setError(DRW::BAD_CODE_PARSED);
            hasRecName = true;
            if (!retainClassText(reader->getUtf8String(), cls.recName))
                return false;
            break;
        case 2:
            if (hasClassName)
                return setError(DRW::BAD_CODE_PARSED);
            hasClassName = true;
            if (!retainClassText(reader->getUtf8String(), cls.className))
                return false;
            break;
        case 3:
            if (hasAppName)
                return setError(DRW::BAD_CODE_PARSED);
            hasAppName = true;
            if (!retainClassText(reader->getUtf8String(), cls.appName))
                return false;
            break;
        case 90:
            if (hasProxyFlag)
                return setError(DRW::BAD_CODE_PARSED);
            hasProxyFlag = true;
            cls.proxyFlag = reader->getInt32();
            // LibreDWG sets the upper 16 bits even though this is a 16-bit mask.
            if ((static_cast<std::uint32_t>(cls.proxyFlag) >> 16) == 0xFFFFu) {
                classKnown = false;
                cls.proxyFlag &= 0xFFFF;
            }
            if (cls.proxyFlag < 0)
                return setError(DRW::BAD_CODE_PARSED);
            break;
        case 91:
            if (hasInstanceCount)
                return setError(DRW::BAD_CODE_PARSED);
            hasInstanceCount = true;
            cls.instanceCount = reader->getInt32();
            if (cls.instanceCount < 0)
                return setError(DRW::BAD_CODE_PARSED);
            break;
        case 280:
            if (hasWasaProxyFlag)
                return setError(DRW::BAD_CODE_PARSED);
            hasWasaProxyFlag = true;
            cls.wasaProxyFlag = reader->getInt32();
            if (cls.wasaProxyFlag < 0 || cls.wasaProxyFlag > 1)
                return setError(DRW::BAD_CODE_PARSED);
            break;
        case 281:
            if (hasEntityFlag)
                return setError(DRW::BAD_CODE_PARSED);
            cls.entityFlag = reader->getInt32();
            if (cls.entityFlag < 0 || cls.entityFlag > 1)
                return setError(DRW::BAD_CODE_PARSED);
            hasEntityFlag = true;
            break;
        default:
            classKnown = false;
            break;
        }
    }

    return setError(DRW::BAD_READ_HEADER);
}

bool dxfRW::processTables() {
    DRW_DBG("dxfRW::processTables\n");
    int code;
    std::string_view sectionstr;
    bool more = true;
    std::uint64_t skippedUnknownTableCount = 0;
    std::vector<std::string> skippedUnknownTableNames;
    std::size_t skippedUnknownTableNameBytes = 0u;
    DxfReadRetainedReservation skippedUnknownTableReservation(
        reader->retainedByteBudget(), 0u);
    const auto recordSkippedUnknownTables = [this, &skippedUnknownTableCount,
            &skippedUnknownTableNames, &skippedUnknownTableNameBytes,
            &skippedUnknownTableReservation]() {
        if (skippedUnknownTableCount == 0)
            return true;

        const std::string countText =
            std::to_string(skippedUnknownTableCount);
        const std::string omittedText = skippedUnknownTableCount
                > skippedUnknownTableNames.size()
            ? std::to_string(skippedUnknownTableCount
                             - skippedUnknownTableNames.size())
            : std::string{};
        const auto addSize = [](std::size_t& total, std::size_t amount) {
            const std::size_t maxSize =
                (std::numeric_limits<std::size_t>::max)();
            if (amount > maxSize - total)
                return false;
            total += amount;
            return true;
        };
        std::size_t messageBytes = sizeof("skipped ") - 1u;
        if (!addSize(messageBytes, countText.size())
            || !addSize(messageBytes,
                        sizeof(" unsupported nested TABLE(s); names: ") - 1u))
            return failDxfReadRetainedBudget();
        for (std::size_t index = 0;
             index < skippedUnknownTableNames.size(); ++index) {
            if ((index != 0u && !addSize(messageBytes, 2u))
                || !addSize(messageBytes,
                            skippedUnknownTableNames[index].size()))
                return failDxfReadRetainedBudget();
        }
        if (!omittedText.empty()
            && (!addSize(messageBytes, sizeof("; ") - 1u)
                || !addSize(messageBytes, omittedText.size())
                || !addSize(messageBytes,
                            sizeof(" additional name(s) omitted") - 1u)))
            return failDxfReadRetainedBudget();

        const bool canAppendSecondary =
            m_lastDiagnostic.secondary.size()
                < DRW::OperationDiagnostic::MaxSecondaryEntries;
        auto replaceable = m_lastDiagnostic.secondary.rend();
        if (!canAppendSecondary) {
            replaceable = std::find_if(
                m_lastDiagnostic.secondary.rbegin(),
                m_lastDiagnostic.secondary.rend(),
                [](const DRW::OperationDiagnosticEntry& existing) {
                    return existing.cause == DRW::OperationCause::None;
                });
        }
        const bool recordAsPrimary = !canAppendSecondary
            && replaceable == m_lastDiagnostic.secondary.rend()
            && !m_lastDiagnostic.failed();
        std::size_t peakBytes = skippedUnknownTableNameBytes;
        if (!addSize(peakBytes, messageBytes)
            || (recordAsPrimary && !addSize(peakBytes, messageBytes)))
            return failDxfReadRetainedBudget();
        if (!skippedUnknownTableReservation.resize(peakBytes))
            return failDxfReadRetainedBudget();

        std::string message;
        message.reserve(messageBytes);
        message.append("skipped ");
        message.append(countText);
        message.append(" unsupported nested TABLE(s); names: ");
        for (std::size_t index = 0;
             index < skippedUnknownTableNames.size(); ++index) {
            if (index != 0u)
                message.append(", ");
            message.append(skippedUnknownTableNames[index]);
        }
        if (!omittedText.empty()) {
            message.append("; ");
            message.append(omittedText);
            message.append(" additional name(s) omitted");
        }

        DRW::OperationDiagnosticEntry entry;
        entry.phase = DRW::OperationPhase::Tables;
        entry.code = "unsupported-table-skipped";
        entry.message = std::move(message);
        if (m_lastDiagnostic.secondary.size()
            < DRW::OperationDiagnostic::MaxSecondaryEntries) {
            m_lastDiagnostic.secondary.push_back(std::move(entry));
        } else if (replaceable != m_lastDiagnostic.secondary.rend()) {
            // Keep the loss visible when unrelated advisory details have
            // filled the bounded secondary list. Prefer replacing a
            // non-failure advisory; if every slot contains failure evidence,
            // preserve those failures.
            *replaceable = std::move(entry);
        } else if (!m_lastDiagnostic.failed()) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Tables, DRW::OperationCause::None,
                "unsupported-table-skipped", entry.message.c_str());
        }
        const bool messageRetained = canAppendSecondary
            || replaceable != m_lastDiagnostic.secondary.rend()
            || recordAsPrimary;
        entry.message.clear();
        skippedUnknownTableNames.clear();
        skippedUnknownTableNameBytes = 0u;
        if (messageRetained) {
            if (!skippedUnknownTableReservation.resize(messageBytes))
                return failDxfReadRetainedBudget();
            skippedUnknownTableReservation.transfer();
        } else if (!skippedUnknownTableReservation.resize(0u)) {
            return failDxfReadRetainedBudget();
        }
        return true;
    };
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG(" processHeader\n\n");
            if (dxfKeywordEquals(sectionstr, "TABLE")) {
                more = reader->readRec(&code);
                DRW_DBG(code); DRW_DBG("\n");
                if (!more || code != 2) {
                    if (!recordSkippedUnknownTables())
                        return false;
                    return setError(DRW::BAD_READ_TABLES); //wrong dxf file
                }
                sectionstr = reader->getStringView();
                DRW_DBG(sectionstr.data()); DRW_DBG(" processHeader\n\n");
                //found section, process it
                bool processed = true;
                if (dxfKeywordEquals(sectionstr, "LTYPE")) {
                    processed = processLType();
                } else if (dxfKeywordEquals(sectionstr, "LAYER")) {
                    processed = processLayer();
                } else if (dxfKeywordEquals(sectionstr, "STYLE")) {
                    processed = processTextStyle();
                } else if (dxfKeywordEquals(sectionstr, "VPORT")) {
                    processed = processVports();
                } else if (dxfKeywordEquals(sectionstr, "VIEW")) {
                    processed = processView();
                } else if (dxfKeywordEquals(sectionstr, "UCS")) {
                    processed = processUCS();
                } else if (dxfKeywordEquals(sectionstr, "APPID")) {
                    processed = processAppId();
                } else if (dxfKeywordEquals(sectionstr, "DIMSTYLE")) {
                    processed = processDimStyle();
                } else if (dxfKeywordEquals(sectionstr, "BLOCK_RECORD")) {
                    processed = processBlockRecord();
                } else {
                    // Unknown tables are allowed, but their terminator still
                    // belongs to the section grammar.  Consume the table as
                    // an opaque stream and reject ENDSEC before ENDTAB so a
                    // malformed table cannot be mistaken for a valid one.
                    constexpr std::size_t MaxTableNameBytes = 64;
                    const bool retainUnknownTableName =
                        skippedUnknownTableNames.size() < 8u;
                    std::string skippedTableName;
                    if (retainUnknownTableName) {
                        const std::size_t nameBytes = std::min(
                            sectionstr.size(), MaxTableNameBytes);
                        if (nameBytes > (std::numeric_limits<std::size_t>::max)()
                                            - skippedUnknownTableNameBytes
                            || !skippedUnknownTableReservation.resize(
                                skippedUnknownTableNameBytes + nameBytes))
                            return failDxfReadRetainedBudget();
                        skippedUnknownTableNameBytes += nameBytes;
                        skippedTableName.assign(sectionstr.data(), nameBytes);
                    }
                    bool ended = false;
                    DxfTableControlIdentity tableControl(*reader);
                    while (reader->readRec(&code)) {
                        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
                        if (code != 0)
                            continue;
                        const std::string_view tableRecord =
                            reader->getStringView();
                        if (dxfKeywordEquals(tableRecord, "ENDTAB")) {
                            ended = true;
                            break;
                        }
                        if (dxfKeywordEquals(tableRecord, "ENDSEC")) {
                            if (!recordSkippedUnknownTables())
                                return false;
                            return setError(DRW::BAD_READ_TABLES);
                        }
                    }
                    if (!ended) {
                        if (!recordSkippedUnknownTables())
                            return false;
                        return setError(DRW::BAD_READ_TABLES);
                    }
                    if (skippedUnknownTableCount
                        != std::numeric_limits<std::uint64_t>::max())
                        ++skippedUnknownTableCount;
                    if (retainUnknownTableName)
                        skippedUnknownTableNames.push_back(
                            std::move(skippedTableName));
                }
                if (!processed) {
                    if (!recordSkippedUnknownTables())
                        return false;
                    return false;
                }
            } else if (dxfKeywordEquals(sectionstr, "ENDSEC")) {
                if (!recordSkippedUnknownTables())
                    return false;
                return true;  //found ENDSEC terminate
            }
        }
    }

    if (!recordSkippedUnknownTables())
        return false;
    return setError(DRW::BAD_READ_TABLES);
}

bool dxfRW::processBlockRecord() {
    DRW_DBG("dxfRW::processBlockRecord\n");
    int code = 0;
    bool reading = false;
    DRW_Block_Record publicRecord;
    DRW::internal::DxfBlockRecordDecoder decoder(publicRecord,reader);
    std::vector<DRW_Block_Record> pendingPublicBlockRecords;
    auto* sourceHandler=dynamic_cast<DRW_DxfBlockRecordSourceHandler*>(iface);
    const bool captureSource=sourceHandler&&sourceHandler->wantsDxfBlockRecordSource();
    auto* sourceSelector=dynamic_cast<const DRW_DxfBlockRecordSourceSelector*>(iface);
    DRW_RawDxfObject raw;
    std::vector<DRW_RawDxfObject> pendingSources;
    struct SourceState { bool selected; bool pending; std::uint8_t coordinateMask; };
    std::vector<SourceState> pendingSourceStates;
    DxfReadRetainedReservation sourceStateReservation(reader->retainedByteBudget(),0u);

    const auto finishRecord = [&]() -> bool {
        if (!reading)
            return true;
        if (!decoder.finish(reader->getSourceVersion()))
            return false;
        if(captureSource) {
            // Application payloads can carry code 5/330 without defining the
            // enclosing row. Its decoder, not those opaque tags, owns metadata.
            raw.handle=publicRecord.handle;raw.parentHandle=publicRecord.parentHandle;
            if(pendingSourceStates.size()>=(std::numeric_limits<std::size_t>::max)()/sizeof(pendingSourceStates.front())
                ||!sourceStateReservation.resize((pendingSourceStates.size()+1u)*sizeof(pendingSourceStates.front())))return false;
            const bool selected=!sourceSelector||sourceSelector->retainDxfBlockRecordSource(publicRecord);
            pendingSourceStates.push_back({selected,publicRecord.curr!=nullptr,publicRecord.currCoordMask});
            if (!selected) raw=DRW_RawDxfObject{};
            pendingSources.push_back(std::move(raw));
        }
        // One staged public owner; context copies are admitted at publication.
        pendingPublicBlockRecords.push_back(std::move(publicRecord));
        return decoder.reset();
    };
    const auto publishBlockRecords = [&]() -> bool {
        if(captureSource) {
            if(pendingSources.size()!=pendingPublicBlockRecords.size()||pendingSourceStates.size()!=pendingPublicBlockRecords.size())return false;
            for(std::size_t i=0;i<pendingSources.size();++i)
                if(pendingSourceStates[i].selected &&
                   !validateCapturedRawDxfObject(pendingSources[i],binFile,reader->classifierProfile()))return false;
        }
        std::size_t contextRecordCount = 0u;
        std::size_t contextCopyBytes = 0u;
        static constexpr std::size_t maxSize =
            (std::numeric_limits<std::size_t>::max)();
        const auto addContextCopyBytes = [&contextCopyBytes](
                std::size_t bytes) {
            if (bytes > maxSize - contextCopyBytes)
                return false;
            contextCopyBytes += bytes;
            return true;
        };
        for (const DRW_Block_Record& entry : pendingPublicBlockRecords) {
            if (entry.handle == DRW::NoHandle)
                continue;
            if (m_readingContext.blockRecordMap.find(entry.handle)
                    != m_readingContext.blockRecordMap.end())
                return false;
            if (entry.insertHandles.size() > maxSize / sizeof(std::uint32_t)
                || !addContextCopyBytes(entry.name.size())
                || !addContextCopyBytes(entry.previewData.size())
                || !addContextCopyBytes(
                    entry.insertHandles.size() * sizeof(std::uint32_t)))
                return failDxfReadRetainedBudget();
            ++contextRecordCount;
        }

        DxfReadRetainedReservation contextCopyReservation(
            reader->retainedByteBudget(), contextCopyBytes);
        if (!contextCopyReservation.reserved())
            return failDxfReadRetainedBudget();

        auto& contextRecords = m_readingContext.blockRecordMap;
        if (contextRecordCount > contextRecords.max_size() - contextRecords.size())
            return failDxfReadRetainedBudget();
        std::unordered_map<std::uint32_t,
                           DRW_ParsingContext::BlockRecordInfo>
            stagedContextRecords;
        stagedContextRecords.reserve(contextRecordCount);
        for (const DRW_Block_Record& entry : pendingPublicBlockRecords) {
            if (entry.handle == DRW::NoHandle)
                continue;
            DRW_ParsingContext::BlockRecordInfo contextEntry;
            contextEntry.name = entry.name;
            contextEntry.insUnits = entry.insUnits;
            contextEntry.canExplode = entry.canExplode;
            contextEntry.blockScaling = entry.blockScaling;
            contextEntry.layoutHandle = entry.layoutHandle;
            contextEntry.previewData = entry.previewData;
            contextEntry.insertHandles = entry.insertHandles;
            const auto inserted = stagedContextRecords.emplace(
                entry.handle, std::move(contextEntry));
            if (!inserted.second)
                return false;
        }
        if (contextRecordCount > contextRecords.max_size() - contextRecords.size())
            return failDxfReadRetainedBudget();
        contextRecords.reserve(contextRecords.size() + contextRecordCount);
        for (auto& entry : stagedContextRecords) {
            const auto inserted = contextRecords.emplace(
                entry.first, std::move(entry.second));
            if (!inserted.second)
                return false;
        }
        stagedContextRecords.clear();
        contextCopyReservation.transfer();

        for (std::size_t i=0;i<pendingPublicBlockRecords.size();++i) {
            if(captureSource && pendingSourceStates[i].selected) {
                const DRW_RawDxfObject original=std::move(pendingSources[i]);
                auto& view=reader->m_structuralPublication;
                view={1u,1u,pendingSourceStates[i].coordinateMask,pendingSourceStates[i].pending,&pendingPublicBlockRecords[i],&original};
                struct Clear {DxfStructuralPublication& view;~Clear(){view={};}} clear{view};
                sourceHandler->addDxfBlockRecordSource(pendingPublicBlockRecords[i],original);
                view.phase=2u;iface->addBlockRecord(pendingPublicBlockRecords[i]);
            } else iface->addBlockRecord(pendingPublicBlockRecords[i]);
        }
        return true;
    };


    DxfTableControlIdentity tableControl(*reader);
    while (reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!finishRecord())
                return setError(DRW::BAD_CODE_PARSED);
            const auto sectionstr=reader->getStringView();
            if (dxfKeywordEquals(sectionstr,"BLOCK_RECORD")) {
                reading=true;
                publicRecord.reset();
                if(captureSource) {
                    raw=DRW_RawDxfObject{};
                    if(!copyRawDxfCarrierName(raw,std::string(sectionstr)))return setError(DRW::BAD_CODE_PARSED);
                }
            } else if (dxfKeywordEquals(sectionstr,"ENDTAB")) {
                if (!publishBlockRecords())
                    return setError(DRW::BAD_CODE_PARSED);
                return true;
            } else return setError(DRW::BAD_READ_TABLES);
        } else if (reading) {
            if (captureSource && !captureRawGroup(raw, code,
                    !decoder.inApplication() || code != 5, !decoder.inApplication()))
                return setError(DRW::BAD_CODE_PARSED);
            if(!decoder.parseCode(code,reader)) {
                if (reader->retainedByteBudget() && reader->retainedByteBudget()->exceeded())
                    return failDxfReadRetainedBudget();
                return setError(DRW::BAD_CODE_PARSED);
            }
        }
    }
    return setError(DRW::BAD_READ_TABLES);
}

namespace {
template<class Source,class Typed>
void publishDxfSymbol(dxfReader& reader,DRW_Interface& iface,std::uint8_t kind,const DRW_TableEntry& model,
                       DRW_RawDxfObject& raw,const DxfSymbolOriginalState& state,Source source,Typed typed){
    const auto* handler=dynamic_cast<const DRW_DxfResourceSourceHandler*>(&iface);
    if(!handler||!handler->wantsDxfResourceSource()){source(raw);typed();return;}
    const DRW_RawDxfObject original(std::move(raw));DxfResourcePublication view;
    view.kind=kind;view.phase=3u;view.model=&model;view.source=&original;view.pendingXdata=state.pendingXdata;
    view.coordinateMask=state.coordinateMask;view.typedAvailable=true;view.payloadComplete=state.payloadComplete;
    DxfResourcePublicationScope scope(reader.resourcePublication(),view);source(original);scope.typed();typed();
}
}

bool dxfRW::processLType() {
    DRW_DBG("dxfRW::processLType\n");
    int code;
    std::string_view sectionstr;
    bool reading = false;
    DRW_LType ltype;
    auto* sourceHandler=dynamic_cast<DRW_DxfSymbolSourceHandler*>(iface);
    const bool captureSource=sourceHandler && sourceHandler->wantsDxfSymbolSource();
    DRW_RawDxfObject raw;
    std::vector<DRW_RawDxfObject> pendingSources;
    std::vector<DRW_LType> pendingLTypes;
    std::vector<DxfSymbolOriginalState> pendingSourceStates;
    DxfReadRetainedReservation sourceStateReservation(reader->retainedByteBudget(),0u);
    std::set<std::uint32_t> pendingLineTypeHandles;
    std::size_t pendingLineTypeNameBytes = 0u;
    DxfReadRetainedReservation pendingLineTypeNameMapReservation(
        reader->retainedByteBudget(), 0u);
    auto finishLType = [&]() -> bool {
        if (!reading)
            return true;
        if (!dxfTableEntryComplete(ltype, reader->getSourceVersion()))
            return false;
        if (!ltype.update() || !ltype.validateDxf())
            return false;
        if (ltype.handle != 0 && !ltype.name.empty()) {
            if (!pendingLineTypeHandles.insert(ltype.handle).second
                || m_readingContext.lineTypeNameMap.find(ltype.handle)
                    != m_readingContext.lineTypeNameMap.end())
                return false;
            const std::size_t maxSize =
                (std::numeric_limits<std::size_t>::max)();
            if (ltype.name.size() > maxSize - pendingLineTypeNameBytes)
                return failDxfReadRetainedBudget();
            pendingLineTypeNameBytes += ltype.name.size();
        }
        // This object remains staged until ENDTAB. Moving it avoids an
        // uncharged duplicate of its retained strings and shared lease.
        if(captureSource) {
            if(pendingSourceStates.size()>=(std::numeric_limits<std::size_t>::max)()/sizeof(DxfSymbolOriginalState)
                ||!sourceStateReservation.resize((pendingSourceStates.size()+1u)*sizeof(DxfSymbolOriginalState)))return false;
            pendingSourceStates.push_back({ltype.curr!=nullptr,ltype.currCoordMask,true});raw.handle=ltype.handle;raw.parentHandle=ltype.parentHandle;
            pendingSources.push_back(std::move(raw));
        }
        pendingLTypes.push_back(std::move(ltype));
        return true;
    };
    const auto publishLTypes = [&]() -> bool {
        for (const DRW_LType &entry : pendingLTypes) {
            if (entry.handle != 0 && !entry.name.empty()
                && m_readingContext.lineTypeNameMap.find(entry.handle)
                    != m_readingContext.lineTypeNameMap.end())
                return false;
        }

        // The parsing context keeps a second live name string after the table
        // batch is destroyed. Reserve for those parser-owned copies before
        // publishing callbacks, then transfer the charge to the read budget
        // for the lifetime of this read session.
        if (!pendingLineTypeNameMapReservation.resize(
                pendingLineTypeNameBytes))
            return failDxfReadRetainedBudget();
        if(captureSource) {
            if(pendingSources.size()!=pendingLTypes.size()||pendingSourceStates.size()!=pendingLTypes.size())return false;
            for(const auto& source:pendingSources)
                if(!validateCapturedRawDxfObject(source,binFile,reader->classifierProfile()))return false;
        }
        for(std::size_t i=0;i<pendingLTypes.size();++i) {
            if(captureSource)publishDxfSymbol(*reader,*iface,6u,pendingLTypes[i],pendingSources[i],pendingSourceStates[i],
                [&](const auto& original){sourceHandler->addDxfSymbolSource(pendingLTypes[i],original);},[&](){iface->addLType(pendingLTypes[i]);});
            else iface->addLType(pendingLTypes[i]);
        }
        for (const DRW_LType &entry : pendingLTypes) {
            if (entry.handle != 0 && !entry.name.empty()) {
                const auto inserted = m_readingContext.lineTypeNameMap.emplace(
                    entry.handle, entry.name);
                if (!inserted.second)
                    return false;
            }
        }
        pendingLineTypeNameMapReservation.transfer();
        return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while (reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (!finishLType())
                return setError(DRW::BAD_CODE_PARSED);
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG("\n");
            if (dxfKeywordEquals(sectionstr, "LTYPE")) {
                reading = true;
                ltype.reset();
                if(captureSource) {
                    raw=DRW_RawDxfObject{};
                    if(!copyRawDxfCarrierName(raw,std::string(sectionstr)))return setError(DRW::BAD_CODE_PARSED);
                }
            } else if (dxfKeywordEquals(sectionstr, "ENDTAB")) {
                if (!publishLTypes())
                    return setError(DRW::BAD_CODE_PARSED);
                return true;  //found ENDTAB terminate
            } else {
                return setError(DRW::BAD_READ_TABLES);
            }
        } else if (reading) {
            if (captureSource ? !captureAndParseRawDxfGroup(raw,code,ltype) : !ltype.parseCode(code, reader)) {
                return setError( DRW::BAD_CODE_PARSED);
            }
        }
    }

    return setError(DRW::BAD_READ_TABLES);
}

bool dxfRW::processLayer() {
    DRW_DBG("dxfRW::processLayer\n");
    int code;
    std::string_view sectionstr;
    bool reading = false;
    DRW_Layer layer;
    std::vector<DRW_Layer> pendingLayers;
    auto* sourceHandler=dynamic_cast<DRW_DxfNamespaceSourceHandler*>(iface);
    const bool captureSource=sourceHandler&&sourceHandler->wantsDxfNamespaceSource();
    auto* layerControlHandler =
        dynamic_cast<DRW_DxfLayerTableControlHandler*>(iface);
    DRW_RawDxfObject raw;std::vector<DRW_RawDxfObject> pendingSources;std::vector<DxfSymbolOriginalState> pendingSourceStates;
    DxfReadRetainedReservation sourceStateReservation(reader->retainedByteBudget(),0u);
    std::set<std::uint32_t> seenHandles;
    const auto publishLayer = [&]() -> bool {
        if (!dxfTableEntryComplete(layer, reader->getSourceVersion())
            || !layer.validatePayloadFields())
            return false;
        if (layer.handle != DRW::NoHandle
            && !seenHandles.insert(layer.handle).second)
            return false;
        if (!layer.validateDxf())
            recordOperationDiagnostic(
                DRW::OperationPhase::Validation,
                DRW::OperationCause::None,
                "dxf-layer-value-preserved",
                "invalid LAYER semantic value preserved on read; structured output requires explicit repair",
                0, false, layer.handle, layer.handle != DRW::NoHandle, true);
        if(captureSource) {
            if(pendingSourceStates.size()>=(std::numeric_limits<std::size_t>::max)()/sizeof(DxfSymbolOriginalState)
                ||!sourceStateReservation.resize((pendingSourceStates.size()+1u)*sizeof(DxfSymbolOriginalState)))return false;
            pendingSourceStates.push_back({layer.curr!=nullptr,layer.currCoordMask,layer.validateDxf()});raw.handle=layer.handle;raw.parentHandle=layer.parentHandle;
            pendingSources.push_back(std::move(raw));
        }
        pendingLayers.push_back(std::move(layer));
        return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while (reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (reading && !publishLayer())
                return setError(DRW::BAD_CODE_PARSED);
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG("\n");
            if (dxfKeywordEquals(sectionstr, "LAYER")) {
                reading = true;
                layer.reset();
                if(captureSource){raw=DRW_RawDxfObject{};if(!copyRawDxfCarrierName(raw,std::string(sectionstr)))return setError(DRW::BAD_CODE_PARSED);}
            } else if (dxfKeywordEquals(sectionstr, "ENDTAB")) {
                if (layerControlHandler
                    && layerControlHandler->wantsDxfLayerTableControl()) {
                    // Pre-R13 LAYER tables have no control handle or extension
                    // group. Keep that absence distinct from an ambiguous
                    // attempted capture, which must fail closed.
                    if (tableControl.usable()
                        && (tableControl.tableHandle() != 0u
                            || tableControl.xDictionaryHandle() != 0u))
                        layerControlHandler->addDxfLayerTableControl(
                            tableControl.tableHandle(),
                            tableControl.xDictionaryHandle());
                    else if (!tableControl.usable())
                        layerControlHandler->addDxfLayerTableControl(
                            DRW::NoHandle, DRW::NoHandle);
                }
                if(captureSource) {
                    if(pendingSources.size()!=pendingLayers.size()||pendingSourceStates.size()!=pendingLayers.size())return setError(DRW::BAD_CODE_PARSED);
                    for(const auto& source:pendingSources)if(!validateCapturedRawDxfObject(source,binFile,reader->classifierProfile()))return setError(DRW::BAD_CODE_PARSED);
                }
                for(std::size_t i=0;i<pendingLayers.size();++i) {
                    if(captureSource)publishDxfSymbol(*reader,*iface,7u,pendingLayers[i],pendingSources[i],pendingSourceStates[i],
                        [&](const auto& original){sourceHandler->addDxfNamespaceSource(pendingLayers[i],original);},[&](){iface->addLayer(pendingLayers[i]);});
                    else iface->addLayer(pendingLayers[i]);
                }
                return true;  //found ENDTAB terminate
            } else {
                return setError(DRW::BAD_READ_TABLES);
            }
        } else if (reading) {
            if (captureSource?!captureAndParseRawDxfGroup(raw,code,layer):!layer.parseCode(code, reader)) {
                return setError( DRW::BAD_CODE_PARSED);
            }
        }
}

    return setError(DRW::BAD_READ_TABLES);
}

bool dxfRW::processDimStyle() {
    DRW_DBG("dxfRW::processDimStyle");
    struct DimstyleNameScope {
        dxfReader& reader;
        explicit DimstyleNameScope(dxfReader& r) : reader(r) {
            reader.setAllowDimstyleNames(true);
        }
        ~DimstyleNameScope() { reader.setAllowDimstyleNames(false); }
    } dimstyleNames(*reader);
    int code;
    std::string_view sectionstr;
    bool reading = false;
    bool dimstyleIdentitySeen = false;
    DRW_Dimstyle dimSty;
    std::vector<DRW_Dimstyle> pendingDimStyles;
    std::set<std::uint32_t> seenHandles;
    const auto publishDimStyle = [&]() -> bool {
        if (!dxfTableEntryComplete(dimSty, reader->getSourceVersion()))
            return false;
        if (dimSty.handle != DRW::NoHandle
            && !seenHandles.insert(dimSty.handle).second)
            return false;
        dimSty.finalizeDxfDimensionVariables(reader->getSourceVersion());
        if (!dimSty.syncStructToVarsForDxfRead(*reader))
            return false;
        pendingDimStyles.push_back(std::move(dimSty));
        return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while (reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (reading) {
                // Phase 3A.0: populate the vars map from the parsed struct so
                // the LibreCAD createDimStyle consumer (reads $DIM* keys) gets
                // the imported values, not reset() defaults. Copy-free (called
                // on dimSty before it is reset() for the next record).
                if (!publishDimStyle())
                    return setError(DRW::BAD_CODE_PARSED);
            }
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG("\n");
            if (dxfKeywordEquals(sectionstr, "DIMSTYLE")) {
                reading = true;
                // Start from a pristine record. reset() leaves the $DIM
                // override map and the optional string codes populated, and
                // syncStructToVars() keeps whatever the map already holds, so
                // reusing it imports every style with the first one's values.
                dimSty = DRW_Dimstyle{};
                dimstyleIdentitySeen = false;
            } else if (dxfKeywordEquals(sectionstr, "ENDTAB")) {
                for (const DRW_Dimstyle &entry : pendingDimStyles)
                    iface->addDimStyle(entry);
                return true;  //found ENDTAB terminate
            } else {
                return setError(DRW::BAD_READ_TABLES);
            }
        } else if (reading) {
            // DIMSTYLE uses 105 for its self handle; code 5 is the legacy
            // DIMBLK name. Application payload is consumed inside parseCode
            // and does not pass through this top-level branch.
            if (code == 105) {
                if (dimstyleIdentitySeen || !reader->isValidHandleString()
                    || !reader->registerSelfHandle())
                    return setError(DRW::BAD_CODE_PARSED);
                dimstyleIdentitySeen = true;
            }
            if (!dimSty.parseCode(code, reader)) {
                return setError( DRW::BAD_CODE_PARSED);
            }
        }
    }
    return setError(DRW::BAD_READ_TABLES);
}

bool dxfRW::processTextStyle(){
    DRW_DBG("dxfRW::processTextStyle");
    int code;
    std::string_view sectionstr;
    bool reading = false;
    DRW_Textstyle TxtSty;
    auto* sourceHandler=dynamic_cast<DRW_DxfSymbolSourceHandler*>(iface);
    const bool captureSource=sourceHandler && sourceHandler->wantsDxfSymbolSource();
    DRW_RawDxfObject raw;
    std::vector<DRW_RawDxfObject> pendingSources;
    std::vector<DRW_Textstyle> pendingTextStyles;
    std::vector<DxfSymbolOriginalState> pendingSourceStates;
    DxfReadRetainedReservation sourceStateReservation(reader->retainedByteBudget(),0u);
    std::set<std::uint32_t> seenHandles;
    const auto publishTextStyle = [&]() -> bool {
        const bool shapeFile = (TxtSty.flags & 0x01) != 0;
        if (!dxfTableEntryComplete(TxtSty, reader->getSourceVersion(), shapeFile)
            || !TxtSty.validateDxf())
            return false;
        if (TxtSty.handle != DRW::NoHandle
            && !seenHandles.insert(TxtSty.handle).second)
            return false;
        if(captureSource) {
            if(pendingSourceStates.size()>=(std::numeric_limits<std::size_t>::max)()/sizeof(DxfSymbolOriginalState)
                ||!sourceStateReservation.resize((pendingSourceStates.size()+1u)*sizeof(DxfSymbolOriginalState)))return false;
            pendingSourceStates.push_back({TxtSty.curr!=nullptr,TxtSty.currCoordMask,true});raw.handle=TxtSty.handle;raw.parentHandle=TxtSty.parentHandle;
            pendingSources.push_back(std::move(raw));
        }
        pendingTextStyles.push_back(std::move(TxtSty));
        return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while (reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (reading && !publishTextStyle())
                return setError(DRW::BAD_CODE_PARSED);
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG("\n");
            if (dxfKeywordEquals(sectionstr, "STYLE")) {
                reading = true;
                TxtSty.reset();
                if(captureSource) {
                    raw=DRW_RawDxfObject{};
                    if(!copyRawDxfCarrierName(raw,std::string(sectionstr)))return setError(DRW::BAD_CODE_PARSED);
                }
            } else if (dxfKeywordEquals(sectionstr, "ENDTAB")) {
                if(captureSource) {
                    if(pendingSources.size()!=pendingTextStyles.size()||pendingSourceStates.size()!=pendingTextStyles.size())return setError(DRW::BAD_CODE_PARSED);
                    for(const auto& source:pendingSources)
                        if(!validateCapturedRawDxfObject(source,binFile,reader->classifierProfile()))return setError(DRW::BAD_CODE_PARSED);
                }
                for(std::size_t i=0;i<pendingTextStyles.size();++i) {
                    if(captureSource)publishDxfSymbol(*reader,*iface,5u,pendingTextStyles[i],pendingSources[i],pendingSourceStates[i],
                        [&](const auto& original){sourceHandler->addDxfSymbolSource(pendingTextStyles[i],original);},[&](){iface->addTextStyle(pendingTextStyles[i]);});
                    else iface->addTextStyle(pendingTextStyles[i]);
                }
                return true;  //found ENDTAB terminate
            } else {
                return setError(DRW::BAD_READ_TABLES);
            }
        } else if (reading) {
            if (captureSource ? !captureAndParseRawDxfGroup(raw,code,TxtSty) : !TxtSty.parseCode(code, reader)) {
                return setError( DRW::BAD_CODE_PARSED);
            }
        }
    }

    return setError(DRW::BAD_READ_TABLES);
}

bool dxfRW::processVports(){
    DRW_DBG("dxfRW::processVports");
    int code;
    std::string_view sectionstr;
    bool reading = false;
    DRW_Vport vp;
    std::vector<DRW_Vport> pendingVports;
    std::set<std::uint32_t> seenHandles;
    const auto publishVport = [&]() -> bool {
        if (!dxfTableEntryComplete(vp, reader->getSourceVersion())
            || !vp.validateDxf())
            return false;
        if (vp.handle != DRW::NoHandle
            && !seenHandles.insert(vp.handle).second)
            return false;
        pendingVports.push_back(std::move(vp));
        return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while (reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (reading && !publishVport())
                return setError(DRW::BAD_CODE_PARSED);
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG("\n");
            if (dxfKeywordEquals(sectionstr, "VPORT")) {
                reading = true;
                vp.reset();
            } else if (dxfKeywordEquals(sectionstr, "ENDTAB")) {
                for (const DRW_Vport &entry : pendingVports)
                    iface->addVport(entry);
                return true;  //found ENDTAB terminate
            } else {
                return setError(DRW::BAD_READ_TABLES);
            }
        } else if (reading) {
            if (!vp.parseCode(code, reader)) {
                return setError( DRW::BAD_CODE_PARSED);
            }
        }
    }

    return setError(DRW::BAD_READ_TABLES);
}

namespace {
template<class Source,class Typed>
void publishDxfViewUcs(dxfReader& reader,std::uint8_t kind,const DRW_TableEntry& model,
                      DRW_RawDxfObject& raw,const DxfSymbolOriginalState& state,Source source,Typed typed){
    const DRW_RawDxfObject original(std::move(raw));DxfResourcePublication view;
    view.kind=kind;view.phase=3u;view.model=&model;view.source=&original;view.pendingXdata=state.pendingXdata;
    view.coordinateMask=state.coordinateMask;view.typedAvailable=true;view.payloadComplete=state.payloadComplete;
    DxfResourcePublicationScope scope(reader.resourcePublication(),view);source(original);scope.typed();typed();
}
}

bool dxfRW::processView(){
    DRW_DBG("dxfRW::processView");
    int code=0;bool reading=false;DRW_View value;dxfViewUcs::Decoder decoder(value);
    std::vector<DRW_View> pending;std::set<std::uint32_t> handles;
    auto* handler=dynamic_cast<DRW_DxfViewUcsSourceHandler*>(iface);
    const bool selected=handler&&handler->wantsDxfViewUcsSource();
    DRW_RawDxfObject raw;std::vector<DRW_RawDxfObject> sources;std::vector<DxfSymbolOriginalState> states;
    DxfReadRetainedReservation stateReservation(reader->retainedByteBudget(),0u);
    const auto finish=[&](){
        if(!dxfTableEntryComplete(value,reader->getSourceVersion())||!decoder.finish())return false;
        if(value.handle!=DRW::NoHandle&&!handles.insert(value.handle).second)return false;
        if(selected){if(states.size()>=(std::numeric_limits<std::size_t>::max)()/sizeof(DxfSymbolOriginalState)
                ||!stateReservation.resize((states.size()+1u)*sizeof(DxfSymbolOriginalState)))return false;
            const auto state=dxfViewUcs::Decoder::observe(value);states.push_back({state.first,state.second,true});raw.handle=value.handle;raw.parentHandle=value.parentHandle;sources.push_back(std::move(raw));}
        pending.push_back(std::move(value));return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while(reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code);DRW_DBG("\n");
        if(code==0){if(reading&&!finish())return setError(DRW::BAD_CODE_PARSED);const auto name=reader->getStringView();DRW_DBG(name.data());DRW_DBG("\n");
            if(dxfKeywordEquals(name,"VIEW")){reading=true;value.reset();decoder.reset();if(selected){raw={};if(!copyRawDxfCarrierName(raw,std::string(name)))return setError(DRW::BAD_CODE_PARSED);}}
            else if(dxfKeywordEquals(name,"ENDTAB")){
                if(selected){if(sources.size()!=pending.size()||states.size()!=pending.size())return setError(DRW::BAD_CODE_PARSED);
                    for(const auto& source:sources)if(!validateCapturedRawDxfObject(source,binFile,reader->classifierProfile()))return setError(DRW::BAD_CODE_PARSED);}
                for(std::size_t i=0u;i<pending.size();++i){if(selected)publishDxfViewUcs(*reader,11u,pending[i],sources[i],states[i],
                        [&](const auto& source){handler->addDxfViewUcsSource(pending[i],source);},[&](){iface->addView(pending[i]);});else iface->addView(pending[i]);}return true;
            }else return setError(DRW::BAD_READ_TABLES);
        }else if(reading){const bool good=selected?(code==102?captureAndParseRawDxfGroup(raw,code,value):captureRawGroup(raw,code,true)&&decoder.parseCode(code,reader)):decoder.parseCode(code,reader);
            if(!good)return setError(DRW::BAD_CODE_PARSED);}
    }
    return setError(DRW::BAD_READ_TABLES);
}

bool dxfRW::processUCS(){
    DRW_DBG("dxfRW::processUCS");
    int code=0;bool reading=false;DRW_UCS value;dxfViewUcs::Decoder decoder(value);
    std::vector<DRW_UCS> pending;std::set<std::uint32_t> handles;
    auto* handler=dynamic_cast<DRW_DxfViewUcsSourceHandler*>(iface);
    const bool selected=handler&&handler->wantsDxfViewUcsSource();
    DRW_RawDxfObject raw;std::vector<DRW_RawDxfObject> sources;std::vector<DxfSymbolOriginalState> states;
    DxfReadRetainedReservation stateReservation(reader->retainedByteBudget(),0u);
    const auto finish=[&](){
        if(!decoder.finish()||!dxfTableEntryComplete(value,reader->getSourceVersion()))return false;
        if(value.handle!=DRW::NoHandle&&!handles.insert(value.handle).second)return false;
        if(selected){if(states.size()>=(std::numeric_limits<std::size_t>::max)()/sizeof(DxfSymbolOriginalState)
                ||!stateReservation.resize((states.size()+1u)*sizeof(DxfSymbolOriginalState)))return false;
            const auto state=dxfViewUcs::Decoder::observe(value);states.push_back({state.first,state.second,true});raw.handle=value.handle;raw.parentHandle=value.parentHandle;sources.push_back(std::move(raw));}
        pending.push_back(std::move(value));return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while(reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code);DRW_DBG("\n");
        if(code==0){if(reading&&!finish())return setError(DRW::BAD_CODE_PARSED);const auto name=reader->getStringView();DRW_DBG(name.data());DRW_DBG("\n");
            if(dxfKeywordEquals(name,"UCS")){reading=true;value.reset();decoder.reset();if(selected){raw={};if(!copyRawDxfCarrierName(raw,std::string(name)))return setError(DRW::BAD_CODE_PARSED);}}
            else if(dxfKeywordEquals(name,"ENDTAB")){
                if(selected){if(sources.size()!=pending.size()||states.size()!=pending.size())return setError(DRW::BAD_CODE_PARSED);
                    for(const auto& source:sources)if(!validateCapturedRawDxfObject(source,binFile,reader->classifierProfile()))return setError(DRW::BAD_CODE_PARSED);}
                for(std::size_t i=0u;i<pending.size();++i){if(selected)publishDxfViewUcs(*reader,12u,pending[i],sources[i],states[i],
                        [&](const auto& source){handler->addDxfViewUcsSource(pending[i],source);},[&](){iface->addUCS(pending[i]);});else iface->addUCS(pending[i]);}return true;
            }else return setError(DRW::BAD_READ_TABLES);
        }else if(reading){const bool good=selected?(code==102?captureAndParseRawDxfGroup(raw,code,value):captureRawGroup(raw,code,true)&&decoder.parseCode(code,reader)):decoder.parseCode(code,reader);
            if(!good)return setError(DRW::BAD_CODE_PARSED);}
    }
    return setError(DRW::BAD_READ_TABLES);
}

bool dxfRW::processAppId(){
    DRW_DBG("dxfRW::processAppId");
    int code;
    std::string_view sectionstr;
    bool reading = false;
    DRW_AppId vp;
    std::vector<DRW_AppId> pendingAppIds;
    auto* sourceHandler=dynamic_cast<DRW_DxfNamespaceSourceHandler*>(iface);
    const bool captureSource=sourceHandler&&sourceHandler->wantsDxfNamespaceSource();
    DRW_RawDxfObject raw;std::vector<DRW_RawDxfObject> pendingSources;std::vector<DxfSymbolOriginalState> pendingSourceStates;
    DxfReadRetainedReservation sourceStateReservation(reader->retainedByteBudget(),0u);
    std::set<std::uint32_t> seenHandles;
    const auto publishAppId = [&]() -> bool {
        if (!dxfTableEntryComplete(vp, reader->getSourceVersion())
            || !vp.validateDxf())
            return false;
        if (vp.handle != DRW::NoHandle
            && !seenHandles.insert(vp.handle).second)
            return false;
        if(captureSource) {
            if(pendingSourceStates.size()>=(std::numeric_limits<std::size_t>::max)()/sizeof(DxfSymbolOriginalState)
                ||!sourceStateReservation.resize((pendingSourceStates.size()+1u)*sizeof(DxfSymbolOriginalState)))return false;
            pendingSourceStates.push_back({vp.curr!=nullptr,vp.currCoordMask,true});raw.handle=vp.handle;raw.parentHandle=vp.parentHandle;
            pendingSources.push_back(std::move(raw));
        }
        pendingAppIds.push_back(std::move(vp));
        return true;
    };
    DxfTableControlIdentity tableControl(*reader);
    while (reader->readRec(&code)) {
        if(!tableControl.observe(code))return setError(DRW::BAD_CODE_PARSED);
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (reading && !publishAppId())
                return setError(DRW::BAD_CODE_PARSED);
            sectionstr = reader->getStringView();
            DRW_DBG(sectionstr.data()); DRW_DBG("\n");
            if (dxfKeywordEquals(sectionstr, "APPID")) {
                reading = true;
                vp.reset();
                if(captureSource){raw=DRW_RawDxfObject{};if(!copyRawDxfCarrierName(raw,std::string(sectionstr)))return setError(DRW::BAD_CODE_PARSED);}
            } else if (dxfKeywordEquals(sectionstr, "ENDTAB")) {
                if(captureSource) {
                    if(pendingSources.size()!=pendingAppIds.size()||pendingSourceStates.size()!=pendingAppIds.size())return setError(DRW::BAD_CODE_PARSED);
                    for(const auto& source:pendingSources)if(!validateCapturedRawDxfObject(source,binFile,reader->classifierProfile()))return setError(DRW::BAD_CODE_PARSED);
                }
                for(std::size_t i=0;i<pendingAppIds.size();++i) {
                    if(captureSource)publishDxfSymbol(*reader,*iface,8u,pendingAppIds[i],pendingSources[i],pendingSourceStates[i],
                        [&](const auto& original){sourceHandler->addDxfNamespaceSource(pendingAppIds[i],original);},[&](){iface->addAppId(pendingAppIds[i]);});
                    else iface->addAppId(pendingAppIds[i]);
                }
                return true;  //found ENDTAB terminate
            } else {
                return setError(DRW::BAD_READ_TABLES);
            }
        } else if (reading) {
            if (captureSource?!captureAndParseRawDxfGroup(raw,code,vp):!vp.parseCode(code, reader)) {
                return setError(DRW::BAD_CODE_PARSED);
            }
        }
    }

    return setError(DRW::BAD_READ_TABLES);
}

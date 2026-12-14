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
bool xrecordOwnedExtensionClosure(bool faultsOnly = false, bool plotSourceOnly = false, bool legacyOutputOnly = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-xrecord-extension-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) break;
    }
    if (directory.empty()) return fail("XRECORD-owned extension scratch directory failed");
    const auto dxf = directory / "source.dxf", dwg = directory / "source.dwg", target = directory / "target.dxf";
    struct Cleanup { std::filesystem::path a,b,c,directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(a,error); std::filesystem::remove(b,error); std::filesystem::remove(c,error); std::filesystem::remove(directory,error);
    } } cleanup{dxf,dwg,target,directory};
    class Author final : public dx_iface {
    public:
        dwgRW* native{nullptr}; bool ok{true};
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeEntities() override {}
        void writeAppId() override {}
        void collectDwgAppIds() override {}
        void writeDwgClasses() override { ok = native && native->registerDwgNamedObjectDictionaryEntry("XRECORD_EXTENSIONS",0xE010u) && ok; }
        bool finalizeDwgWrite() override { return ok; }
        static void common(DRW_TableEntry& row) {
            row.reactorHandles = {row.parentHandle}; row.setDwgCommonObjectState(1,row.xDictHandle ? 0 : 1,false);
        }
        void writeObjects() override {
            DRW_Dictionary outer; outer.handle = 0xE010u; outer.parentHandle = 0xCu; outer.cloning = 2; outer.hardOwner = 1;
            outer.m_entries = {{"SECOND",0xE050u},{"OWNER",0xE020u}}; common(outer);
            DRW_Dictionary inner; inner.handle = 0xE030u; inner.parentHandle = 0xE020u; inner.cloning = 2; inner.hardOwner = 0;
            inner.m_entries = {{"CHILD",0xE040u}}; common(inner);
            for (auto* row : {&outer,&inner}) ok = (native ? native->writeDictionary(row) : dxfW->writeDictionary(row)) && ok;
            for (unsigned n = 0u; n != 4u; ++n) {
                const std::array<std::uint32_t,4> handles{{0xE020u,0xE040u,0xE050u,0xE060u}};
                const std::array<const char*,4> labels{{"OWNER","CHILD","SECOND","UNSELECTED"}};
                const std::array<std::uint32_t,4> references{{0xE040u,0xE020u,0xE040u,0xE020u}};
                DRW_XRecord record; record.handle = handles[n]; record.parentHandle = n == 1u ? inner.handle : outer.handle;
                record.xDictHandle = n == 0u ? inner.handle : 0u; record.m_cloning = 2; common(record);
                if (!native && n == 0u) record.appData.push_back({{102,std::string("EXTENSION_APP_META")},
                    {1,std::string("literal {metadata}")},{330,std::string("E040")},{102,std::string("}")}});
                record.m_dataEntries = {{1,std::string(labels[n])},{330,static_cast<std::int64_t>(references[n])},{40,1.25 * (n + 1u)}};
                ok = (native ? native->writeXRecord(&record) : dxfW->writeXRecord(&record)) && ok;
            }
        }
    } author;
    dx_data storage; author.cData = &storage; author.currentBlock = storage.mBlock;
    class Exporter final : public dx_iface {
    public:
        std::function<void()> afterObjects,beforeFinalize;
        bool injectUnexpectedLayer{false}, injectedLayerWritten{false};
        void writeLayers() override {
            dx_iface::writeLayers();
            if(injectUnexpectedLayer) {DRW_Layer extra;extra.name="UNEXPECTED_LAYER";injectedLayerWritten=dxfW->writeLayer(&extra);}
        }
        void writeObjects() override { dx_iface::writeObjects(); if (afterObjects) afterObjects(); }
        bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
    };
    bool sourceHasCustomMetadata = false;
    const auto check = [&](const dx_data& data, bool original) {
        if (!data.hasNamedObjectDictionary || data.xRecords.size() != (original ? 4u : 3u)) return false;
        const auto root = std::find_if(data.namedObjectDictionary.m_entries.begin(),data.namedObjectDictionary.m_entries.end(),
            [](const auto& entry) { return entry.m_name == "XRECORD_EXTENSIONS"; });
        if (root == data.namedObjectDictionary.m_entries.end()) return false;
        const auto findDictionary = [&](std::uint32_t h) { return std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[&](const auto& row) { return row.handle == h; }); };
        const auto findRecord = [&](std::uint32_t h) { return std::find_if(data.xRecords.begin(),data.xRecords.end(),[&](const auto& row) { return row.handle == h; }); };
        const auto outer = findDictionary(root->m_handle);
        if (outer == data.dictionaries.end() || outer->m_entries.size() != 2u || outer->m_entries[0].m_name != "SECOND"
            || outer->m_entries[1].m_name != "OWNER" || outer->hardOwner != 1 || outer->cloning != 2) return false;
        const auto owner = findRecord(outer->m_entries[1].m_handle), second = findRecord(outer->m_entries[0].m_handle);
        if (owner == data.xRecords.end() || second == data.xRecords.end() || owner == second || !owner->xDictHandle) return false;
        const auto inner = findDictionary(owner->xDictHandle);
        if (inner == data.dictionaries.end() || inner == outer || inner->m_entries.size() != 1u || inner->m_entries.front().m_name != "CHILD"
            || inner->hardOwner != 0 || inner->cloning != 2) return false;
        const auto child = findRecord(inner->m_entries.front().m_handle);
        if (child == data.xRecords.end() || child == owner || child == second) return false;
        const bool native = original && data.sourceFormat == dx_source_format::DWG;
        const auto common = [&](const DRW_TableEntry& row, std::uint32_t parent, std::uint32_t extension) {
            if (row.parentHandle != parent || row.xDictHandle != extension || row.reactorHandles != std::vector<std::uint32_t>{parent}
                || !row.extData.empty() || row.hasDataStorageBinaryData()) return false;
            if (native) return row.appData.empty() && row.reactorCount() == 1;
            if (row.appData.size() != (extension ? sourceHasCustomMetadata ? 3u : 2u : 1u)) return false;
            auto group = row.appData.begin();
            for (unsigned n = 0u; n != (extension ? 2u : 1u); ++n,++group) {
                if (group->size() != 3u) return false;
                auto field = group->begin();
                if (field->code() != 102 || field->type() != DRW_Variant::STRING || !field->content.s
                    || *field->content.s != (n ? "ACAD_XDICTIONARY" : "ACAD_REACTORS")) return false;
                ++field;
                if (field->code() != (n ? 360 : 330) || field->type() != DRW_Variant::STRING || !field->content.s) return false;
                const auto& text = *field->content.s; std::uint32_t handle = 0u;
                const auto parsed = std::from_chars(text.data(),text.data() + text.size(),handle,16);
                if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || handle != (n ? extension : parent)) return false;
                ++field;
                if (field->code() != 102 || field->type() != DRW_Variant::STRING || !field->content.s || *field->content.s != "}") return false;
            }
            if (extension && sourceHasCustomMetadata) {
                if (group == row.appData.end() || group->size() != 4u) return false;
                auto field = group->begin();
                if (field->code() != 102 || !field->content.s || *field->content.s != "EXTENSION_APP_META") return false;
                ++field;
                if (field->code() != 1 || !field->content.s || *field->content.s != "literal {metadata}") return false;
                ++field;
                if (field->code() != 330 || field->type() != DRW_Variant::STRING || !field->content.s) return false;
                const auto& text = *field->content.s; std::uint32_t handle = 0u;
                const auto parsed = std::from_chars(text.data(),text.data() + text.size(),handle,16);
                if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || handle != child->handle) return false;
                ++field;
                if (field->code() != 102 || !field->content.s || *field->content.s != "}") return false;
            }
            return true;
        };
        if (!common(*outer,data.namedObjectDictionary.handle,0u) || !common(*inner,owner->handle,0u)) return false;
        if (!native) {
            using Role = DRW_Dictionary::Entry::DxfHandleCode;
            if (outer->m_entries[0].m_dxfHandleCode != Role::HardOwner || outer->m_entries[1].m_dxfHandleCode != Role::HardOwner
                || inner->m_entries[0].m_dxfHandleCode != Role::SoftOwner) return false;
        }
        for (const auto& record : data.xRecords) {
            const bool isOwner = &record == &*owner, isChild = &record == &*child, isSecond = &record == &*second;
            if (!original && !isOwner && !isChild && !isSecond) return false;
            const auto expectedReference = isOwner || isSecond ? child->handle : owner->handle;
            const auto number = isOwner ? 1.25 : isChild ? 2.5 : isSecond ? 3.75 : 5.0;
            const auto label = isOwner ? "OWNER" : isChild ? "CHILD" : isSecond ? "SECOND" : "UNSELECTED";
            if (!common(record,isChild ? inner->handle : outer->handle,isOwner ? inner->handle : 0u) || record.m_cloning != 2
                || record.m_dataEntries.size() != 3u || record.m_values.size() != 2u || record.m_handleValues.size() != 1u
                || record.m_handleValues.front() != std::make_pair(330,expectedReference)) return false;
            const auto& fields = record.m_dataEntries;
            if (fields[0].code() != 1 || fields[0].type() != DRW_Variant::STRING || !fields[0].content.s || *fields[0].content.s != label
                || fields[1].code() != 330 || fields[1].type() != DRW_Variant::INTEGER64 || fields[1].i64_val() != expectedReference
                || fields[2].code() != 40 || fields[2].type() != DRW_Variant::DOUBLE || fields[2].d_val() != number
                || record.m_values[0].code() != 1 || !record.m_values[0].content.s || *record.m_values[0].content.s != label
                || record.m_values[1].code() != 40 || record.m_values[1].type() != DRW_Variant::DOUBLE || record.m_values[1].d_val() != number) return false;
        }
        return true;
    };
    const auto checkLegacyPlotOutput = [](const dx_data& value, bool allowAlias=false) {
        if(!value.hasNamedObjectDictionary || value.dictionaryWithDefaults.size()!=1u || value.rawPlaceholders.size()!=1u
            || value.layers.size()!=1u || value.dxfClasses.size()!=2u) return false;
        const auto& dictionary=value.dictionaryWithDefaults.front();const auto& placeholder=value.rawPlaceholders.front();
        unsigned rootEdges=0u;
        for(const auto& entry:value.namedObjectDictionary.m_entries)
            if(entry.m_name=="ACAD_PLOTSTYLENAME" && entry.m_handle==dictionary.handle)++rootEdges;
        std::uint32_t layerTarget=0u;const auto& text=value.layers.front().handlePlotS;
        const auto parsed=std::from_chars(text.data(),text.data()+text.size(),layerTarget,16);
        if(rootEdges!=1u || dictionary.parentHandle!=value.namedObjectDictionary.handle
            || dictionary.m_entries.size()!=1u || dictionary.m_entries.front().m_name!="Normal"
            || dictionary.m_entries.front().m_handle!=placeholder.handle || dictionary.m_defaultEntryHandle!=placeholder.handle
            || placeholder.parentHandle!=dictionary.handle || text.empty() || parsed.ec!=std::errc{}
            || parsed.ptr!=text.data()+text.size() || layerTarget!=placeholder.handle) return false;
        unsigned dictionaries=0u,placeholders=0u;
        for(const auto& cls:value.dxfClasses) {
            if(cls.recName=="ACDBPLACEHOLDER" && cls.className=="AcDbPlaceHolder")++placeholders;
            else if((cls.recName=="ACDBDICTIONARYWDFLT"
                    || ((value.sourceVersion==DRW::AC1015 || allowAlias) && cls.recName=="DICTIONARYWDFLT"))
                && cls.className=="AcDbDictionaryWithDefault")++dictionaries;
            else return false;
            if(cls.instanceCount!=(value.sourceVersion==DRW::AC1015?0:1)
                || cls.proxyFlag || cls.wasaProxyFlag || cls.entityFlag) return false;
        }
        return dictionaries==1u && placeholders==1u;
    };
    unsigned sources = 0u, exports = 0u, reexports = 0u, strict = 0u, preflightRetries = 0u, lateRetries = 0u, snapshotBudgets = 0u, edgeBudgets = 0u, ac1027Refusals = 0u;
    for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (unsigned format = 0u; format != 3u; ++format) {
        const bool native = format == 2u;
        if (plotSourceOnly && native) continue;
        if (legacyOutputOnly && (version != DRW::AC1015 || native)) continue;
        if (faultsOnly && (native ? version != DRW::AC1015 && version != DRW::AC1032 : version != DRW::AC1032)) continue;
        sourceHasCustomMetadata = !native;
        dxfRW dxfCodec(dxf.string().c_str()); dwgRW dwgCodec(dwg.string().c_str());
        author.native = native ? &dwgCodec : nullptr; author.dxfW = native ? nullptr : &dxfCodec; author.ok = true;
        for (const auto h : {0xE010u,0xE020u,0xE030u,0xE040u,0xE050u,0xE060u})
            if (!(native ? dwgCodec.reserveHandle(h) : dxfCodec.reserveHandle(h))) return fail("XRECORD extension author reservation failed");
        DRW_Dictionary nod; nod.handle = 0xCu; nod.m_entries = {{"XRECORD_EXTENSIONS",0xE010u}};
        dxfCodec.setRootDictEntries({{"XRECORD_EXTENSIONS","E010"}});
        if (!(native ? dwgCodec.write(&author,version,true)
                : dxfCodec.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(nod),nullptr) && dxfCodec.write(&author,version,format == 1u))
            || !author.ok) return fail("XRECORD extension public source writer failed");
        author.native = nullptr; author.dxfW = nullptr;
        dx_data data; dx_iface importer;
        if (!importer.fileImport((native ? dwg : dxf).string(),&data,false) || !check(data,true)) return fail("XRECORD extension actual source checks failed");
        ++sources;
        if (plotSourceOnly && version!=DRW::AC1015) {
            const auto report=dx_iface::plotStyleSourceReport(data);
            const bool legacy=version==DRW::AC1018;
            if ((legacy && (dx_iface::identitySourceReport(data).state!=dx_iface::IdentitySourceState::NotCaptured
                    || dx_iface::structuralSourceReport(data).state!=dx_iface::StructuralSourceState::NotCaptured
                    || dx_iface::resourceOriginReport(data).state!=dx_iface::ResourceOriginState::NoOrigins
                    || !Access::legacyPlotRootIsIsolated(data) || !Access::legacyPlotLayerIsIsolated(data)))
                || (!legacy && (dx_iface::identitySourceReport(data).state!=dx_iface::IdentitySourceState::NamespaceReady
                    || dx_iface::resourceOriginReport(data).state!=dx_iface::ResourceOriginState::OriginsBound))
                || !report.originalSourcesMatched || !report.legacyClassRowsMatched || !report.legacyLiveClassesMatched
                || !report.legacyBodiesMatched || !report.legacyLiveBodiesMatched || !report.legacyLayerMatched
                || !report.legacyLiveLayerMatched || report.outputEligible)
                return fail("AC1018/AC1021 default plot source capture was not bound");
            const auto classes=data.dxfClasses;const auto layers=data.layers;
            const auto root=data.namedObjectDictionary;const auto dictionaries=data.dictionaryWithDefaults;
            const auto raw=data.rawDictionaryWithDefaults;const auto placeholders=data.rawPlaceholders;
            data.dxfClasses.front().instanceCount=0;
            if(dx_iface::plotStyleSourceReport(data).legacyLiveClassesMatched)return fail("AC1018 changed CLASS count was accepted");
            data.dxfClasses=classes;data.layers.front().handlePlotS="E";
            if(dx_iface::plotStyleSourceReport(data).legacyLiveLayerMatched)return fail("AC1018 changed plot target was accepted");
            data.layers=layers;data.namedObjectDictionary.m_entries.front().m_handle^=1u;
            if(dx_iface::plotStyleSourceReport(data).legacyLiveBodiesMatched)return fail("AC1018 changed root edge was accepted");
            data.namedObjectDictionary=root;data.dictionaryWithDefaults.front().m_defaultEntryHandle^=1u;
            if(dx_iface::plotStyleSourceReport(data).legacyLiveBodiesMatched)return fail("AC1018 changed default target was accepted");
            data.dictionaryWithDefaults=dictionaries;data.rawDictionaryWithDefaults.front().groups.pop_back();
            if(dx_iface::plotStyleSourceReport(data).legacyLiveBodiesMatched)return fail("AC1018 changed raw dictionary was accepted");
            data.rawDictionaryWithDefaults=raw;data.rawPlaceholders.front().groups.pop_back();
            if(dx_iface::plotStyleSourceReport(data).legacyLiveBodiesMatched)return fail("AC1018 changed raw placeholder was accepted");
            data.rawPlaceholders=placeholders;
            if(!dx_iface::plotStyleSourceReport(data).legacyLiveBodiesMatched)return fail("AC1018 source restoration failed");
            for(unsigned mode=0;mode!=2u;++mode) {
                dx_iface opted;dx_data other;
                if(!(mode?opted.enableWholeDxfSourceObservation():opted.enableLegacyDxfIdentityObservation())
                    || !opted.fileImport(dxf.string(),&other,false)
                    || dx_iface::plotStyleSourceReport(other).legacyBodiesMatched)
                    return fail("AC1018 explicit source observation was overridden");
            }
            class Derived final : public dx_iface {};
            Derived derived;dx_data derivedData;
            if(!derived.fileImport(dxf.string(),&derivedData,false)
                || dx_iface::plotStyleSourceReport(derivedData).legacyBodiesMatched)
                return fail("AC1018 source observation changed subclass behavior");
            std::ifstream input(dxf,std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(input)),{});
            const auto className=bytes.find("AcDbDictionaryWithDefault");
            const auto marker=format==0u?std::string("\n 91\n    1\n"):std::string("\x5b\0\1\0\0\0",6u);
            const auto at=className==std::string::npos?std::string::npos:bytes.find(marker,className);
            if(at==std::string::npos)return fail("AC1018 CLASS count boundary was not found");
            bytes[at+(format==0u?9u:2u)]='0';
            if(format==1u)bytes[at+2u]=0;
            {std::ofstream changed(target,std::ios::binary);changed.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));}
            dx_iface alteredImporter;dx_data altered;
            if(!alteredImporter.fileImport(target.string(),&altered,false)
                || dx_iface::plotStyleSourceReport(altered).legacyClassRowsMatched)
                return fail("AC1018 changed physical CLASS count was accepted");
            dx_data restored;
            if(!importer.fileImport(dxf.string(),&restored,false)
                || !dx_iface::plotStyleSourceReport(restored).legacyLiveClassesMatched)
                return fail("AC1018 source capture did not recover on retry");
            const std::string sentinel="AC1018_TO_AC1015_ATOMIC_DESTINATION";
            const auto seed=[&]() {std::ofstream prior(target,std::ios::binary);prior<<sentinel;};
            const auto preserved=[&]() {std::ifstream prior(target,std::ios::binary);
                return std::string((std::istreambuf_iterator<char>(prior)),{})==sentinel;};
            const auto restore=[&]() {data.dxfClasses=classes;data.layers=layers;data.namedObjectDictionary=root;
                data.dictionaryWithDefaults=dictionaries;data.rawDictionaryWithDefaults=raw;data.rawPlaceholders=placeholders;};
            Exporter exporter;
            const auto readback=[&](bool selected=true) {
                dx_data actual;dx_iface reader;
                if(!reader.fileImport(target.string(),&actual,false) || !check(actual,false)
                    || !checkLegacyPlotOutput(actual,!selected))return false;
                // Same-version AC1015 output may use DICTIONARYWDFLT, an
                // existing alias outside the selected source-audit shape.
                if(!selected || actual.sourceVersion!=DRW::AC1015)return true;
                const auto output=dx_iface::plotStyleSourceReport(actual);
                return output.legacyClassRowsMatched && output.legacyLiveClassesMatched
                    && output.legacyLiveBodiesMatched && output.legacyLiveLayerMatched;
            };
            unsigned retries=0u;
            const std::array<DRW::Version,6> outputVersions{{DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}};
            for(const auto outputVersion:outputVersions) {
            if(outputVersion==version)continue;
            for(const bool binary:{false,true}) {
                if(!exporter.fileExport(target.string(),outputVersion,binary,&data,false,true) || !readback())
                    return fail("AC1018 default plot conversion or target CLASS readback failed");
                dx_data actual;dx_iface reader;
                if(!reader.fileImport(target.string(),&actual,false)
                    || !exporter.fileExport(target.string(),outputVersion,!binary,&actual,false,true) || !readback(false))
                    return fail("AC1018 default plot opposite-encoding reexport failed");
                for(unsigned mode=0u;mode!=9u;++mode) {
                    bool injected=false;
                    const auto mutate=[&]() {injected=true;switch(mode%5u) {
                        case 0u:data.dxfClasses.front().proxyFlag=1;break;
                        case 1u:data.layers.front().handlePlotS="E";break;
                        case 2u:data.rawPlaceholders.front().groups.pop_back();break;
                        case 3u:data.dictionaryWithDefaults.front().m_defaultEntryHandle=0xEu;break;
                        case 4u:data.namedObjectDictionary.m_entries.front().m_handle^=1u;break;
                    }};
                    if(mode<5u)mutate();else if(mode==5u || mode==7u)exporter.afterObjects=mutate;
                    else exporter.beforeFinalize=mutate;
                    seed();
                    if(exporter.fileExport(target.string(),outputVersion,binary,&data,false,true) || !injected || !preserved())
                        return fail("changed AC1018 default plot did not preserve the destination");
                    restore();exporter.afterObjects={};exporter.beforeFinalize={};
                    if(!exporter.fileExport(target.string(),outputVersion,binary,&data,false,true) || !readback())
                        return fail("corrected AC1018 default plot conversion did not retry");
                    ++retries;
                }
                seed();exporter.injectUnexpectedLayer=true;exporter.injectedLayerWritten=false;
                if(exporter.fileExport(target.string(),outputVersion,binary,&data,false,true)
                    || !exporter.injectedLayerWritten || !preserved())return fail("unexpected target LAYER was published");
                exporter.injectUnexpectedLayer=false;
                if(!exporter.fileExport(target.string(),outputVersion,binary,&data,false,true) || !readback())
                    return fail("staged LAYER rejection did not retry");
            }}
            if(retries!=90u)return fail("AC1018 default plot refusal/retry matrix skipped a case");
            seed();Access::setPlotSourceCaptureFailure(data,true);
            const bool acceptedFailedCapture=exporter.fileExport(target.string(),DRW::AC1015,false,&data,false,true);
            Access::setPlotSourceCaptureFailure(data,false);
            if(acceptedFailedCapture || !preserved())return fail("failed AC1018 capture did not preserve the destination");
            if(!exporter.fileExport(target.string(),DRW::AC1015,false,&data,false,true) || !readback())
                return fail("AC1018 capture retry failed");
            continue;
        }
        if (plotSourceOnly) {
            const auto source = dx_iface::plotStyleSourceReport(data);
            if (dx_iface::identitySourceReport(data).state != dx_iface::IdentitySourceState::NotCaptured
                || dx_iface::structuralSourceReport(data).state != dx_iface::StructuralSourceState::NotCaptured
                || !source.originalSourcesMatched || !source.legacyClassRowsMatched || !source.legacyLiveClassesMatched
                || !source.legacyBodiesMatched || !source.legacyLiveBodiesMatched
                || !source.legacyLayerMatched || !source.legacyLiveLayerMatched || !Access::legacyPlotLayerIsIsolated(data)
                || source.records != 2u || source.bodyMatched != 2u
                || source.originsBound != 2u || source.namedTargets != 1u || source.defaultTarget != 0xFu
                || source.ownerTargetsResolved || source.outputEligible)
                return fail("AC1015 default plot source capture did not bind the isolated graph");
            {
                std::ifstream input(dxf, std::ios::binary);
                std::string bytes((std::istreambuf_iterator<char>(input)), {});
                const std::string canonical = "ACDBDICTIONARYWDFLT";
                const auto position = bytes.find(canonical);
                if (position == std::string::npos) return fail("plot class source alias control is missing");
                bytes.replace(position, canonical.size(), "DICTIONARYWDFLT");
                std::ofstream output(target, std::ios::binary | std::ios::trunc);
                output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                output.close();
                dx_data aliasData; dx_iface aliasReader;
                if (!aliasReader.fileImport(target.string(), &aliasData, false))
                    return fail("plot class alias source import failed");
                auto alias = std::find_if(aliasData.dxfClasses.begin(), aliasData.dxfClasses.end(),
                    [](const DRW_Class& row) { return row.recName == "DICTIONARYWDFLT"; });
                const auto aliasReport = dx_iface::plotStyleSourceReport(aliasData);
                if (alias == aliasData.dxfClasses.end() || !aliasReport.legacyClassRowsMatched
                    || !aliasReport.legacyLiveClassesMatched)
                    return fail("plot class alias source was not bound");
                alias->recName = canonical;
                if (dx_iface::plotStyleSourceReport(aliasData).legacyLiveClassesMatched)
                    return fail("changed plot class alias was accepted");
                alias->recName = "DICTIONARYWDFLT";
                if (!dx_iface::plotStyleSourceReport(aliasData).legacyLiveClassesMatched)
                    return fail("restored plot class alias did not retry");
            }
            {
                DRW_Layer extra; extra.name="EXTRA_SOURCE_LAYER"; extra.handle=0xD25Au;
                storage.layers.push_back(extra);
                dxfRW multi(target.string().c_str());
                author.dxfW=&multi; author.ok=true;
                multi.setRootDictEntries({{"XRECORD_EXTENSIONS","E010"}});
                bool prepared=multi.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(nod),nullptr);
                for (const auto h : {0xE010u,0xE020u,0xE030u,0xE040u,0xE050u,0xE060u})
                    prepared=multi.reserveHandle(h)&&prepared;
                const bool written=prepared&&multi.write(&author,version,format==1u)&&author.ok;
                author.dxfW=nullptr;storage.layers.pop_back();
                dx_data multiple;dx_iface multipleReader;
                if (!written || !multipleReader.fileImport(target.string(),&multiple,false)
                    || !Access::legacyPlotLayersAreIsolated(multiple))
                    return fail("additional legacy LAYER source was not isolated or relaxed the output gate");
                const auto originalLayers=multiple.layers;
                multiple.layers.front().color=3;
                auto changed=dx_iface::plotStyleSourceReport(multiple);
                if(!changed.legacyLayerInventoryMatched||changed.legacyLiveLayerInventoryMatched)
                    return fail("changed legacy LAYER was accepted by the source inventory");
                multiple.layers=originalLayers;multiple.layers.pop_back();
                changed=dx_iface::plotStyleSourceReport(multiple);
                if(!changed.legacyLayerInventoryMatched||changed.legacyLiveLayerInventoryMatched)
                    return fail("missing legacy LAYER was accepted by the source inventory");
                multiple.layers=originalLayers;multiple.layers.push_back(multiple.layers.front());
                changed=dx_iface::plotStyleSourceReport(multiple);
                if(!changed.legacyLayerInventoryMatched||changed.legacyLiveLayerInventoryMatched)
                    return fail("duplicate legacy LAYER was accepted by the source inventory");
                multiple.layers=originalLayers;
                if(!Access::legacyPlotLayersAreIsolated(multiple))
                    return fail("restored legacy LAYER inventory did not retry");
                {
                    std::ifstream original(target,std::ios::binary);
                    std::string bytes((std::istreambuf_iterator<char>(original)),{});
                    const auto name=bytes.find("EXTRA_SOURCE_LAYER");
                    const auto marker=format==0u?std::string("\n390\n"):std::string("\x86\x01",2u);
                    const auto at=name==std::string::npos?std::string::npos:bytes.find(marker,name);
                    const auto value=at==std::string::npos?std::string::npos:at+marker.size();
                    if(value==std::string::npos||value>=bytes.size()||(bytes[value]!='0'&&bytes[value]!='F'))
                        return fail("legacy LAYER plot reference control was not found");
                    bytes[value]='E';
                    {std::ofstream changed(target,std::ios::binary|std::ios::trunc);changed.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));}
                    dx_data wrong;dx_iface wrongReader;
                    if(!wrongReader.fileImport(target.string(),&wrong,false))return fail("wrong LAYER plot reference control did not import");
                    const auto wrongReport=dx_iface::plotStyleSourceReport(wrong);
                    if(!wrongReport.legacyLayerInventoryMatched||!wrongReport.legacyLiveLayerInventoryMatched
                        ||wrongReport.legacyLayerReferencesMatched)
                        return fail("nondefault LAYER plot reference was accepted");
                }
                {
                    storage.layers=multiple.layers;
                    for(auto& layer:storage.layers) {
                        layer.flags=64;layer.color=7;layer.color24=-1;layer.colorName.clear();
                        layer.lineType="CONTINUOUS";layer.plotF=true;layer.lWeight=DRW_LW_Conv::widthDefault;
                        layer.handlePlotS="0";layer.plotStyleHandle=dwgHandle{};
                    }
                    dxfRW probe(target.string().c_str());author.dxfW=&probe;author.ok=true;
                    probe.setDxfWriteRecordInventoryEnabled(true);
                    probe.setRootDictEntries({{"XRECORD_EXTENSIONS","E010"}});
                    bool prepared=probe.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(nod),nullptr);
                    for(const auto h:{0xE010u,0xE020u,0xE030u,0xE040u,0xE050u,0xE060u})prepared=probe.reserveHandle(h)&&prepared;
                    bool corrupt=false,called=false,checked=false;
                    prepared=probe.setDxfTablesWriteInspector([&](const dxfRW::DxfTablesWriteView& view) {
                        called=true;std::map<std::uint32_t,UTF8STRING> rows;
                        for(const auto& layer:storage.layers) {
                            const auto outputHandle=probe.dxfWriteEmittedSourceTableHandle(layer.handle);
                            if(!outputHandle||!rows.emplace(outputHandle,layer.name).second)return false;
                        }
                        if(!Access::inspectLegacyNullPlotLayers(view,rows))return false;
                        auto missing=rows;missing.erase(missing.begin());
                        auto renamed=rows;renamed.begin()->second+="_CHANGED";
                        if(Access::inspectLegacyNullPlotLayers(view,missing)||Access::inspectLegacyNullPlotLayers(view,renamed))return false;
                        checked=true;
                        if(!corrupt)return true;
                        std::string bytes(view.bytes);const auto name=bytes.find("EXTRA_SOURCE_LAYER");
                        const auto marker=format==0u?std::string("\n390\n"):std::string("\x86\x01",2u);
                        const auto at=name==std::string::npos?std::string::npos:bytes.find(marker,name);
                        const auto value=at==std::string::npos?std::string::npos:at+marker.size();
                        if(value==std::string::npos||value>=bytes.size()||bytes[value]!='0')return false;
                        bytes[value]='E';auto changed=view;changed.bytes=bytes;
                        return Access::inspectLegacyNullPlotLayers(changed,rows);
                    })&&prepared;
                    const std::string sentinel="LAYER_OUTPUT_INSPECTOR_DESTINATION";
                    {std::ofstream prior(target,std::ios::binary|std::ios::trunc);prior<<sentinel;}
                    corrupt=true;const bool accepted=prepared&&probe.write(&author,DRW::AC1018,format==1u);
                    std::ifstream prior(target,std::ios::binary);const std::string actual((std::istreambuf_iterator<char>(prior)),{});
                    if(accepted||!called||!checked||actual!=sentinel)return fail("changed legacy LAYER output was published");
                    prior.close();
                    corrupt=false;called=checked=false;author.ok=true;
                    if(!probe.write(&author,DRW::AC1018,format==1u)||!called||!checked)
                        return fail("corrected legacy LAYER output did not retry");
                    if(!probe.setDxfTablesWriteInspector({})||!probe.write(&author,DRW::AC1015,format==1u))
                        return fail("two null-plot legacy LAYER source was not generated");
                    dx_data eligible;dx_iface eligibleReader;
                    if(!eligibleReader.fileImport(target.string(),&eligible,false))return fail("null-plot LAYER source import failed");
                    Exporter eligibleExporter;
                    if(!eligibleExporter.fileExport(target.string(),DRW::AC1018,format==1u,&eligible,false,true))
                        return fail("qualified null-plot LAYER cross-version export failed");
                    dx_data readback;dx_iface readbackReader;
                    if(!readbackReader.fileImport(target.string(),&readback,false)||readback.layers.size()!=2u)
                        return fail("qualified null-plot LAYER output did not reopen");
                    for(const auto& row:readback.layers) {
                        std::uint32_t plot=0u;bool present=false;
                        if(!row.getDxfPlotStyleHandle(plot,present)||!present||plot!=0u||row.flags!=64)
                            return fail("qualified null-plot LAYER output changed its fields");
                    }
                    const auto originalEligible=eligible.layers;
                    for(unsigned fault=0u;fault!=3u;++fault) {
                        if(fault==0u)eligible.layers.front().color=3;
                        if(fault==1u)eligibleExporter.afterObjects=[&](){eligible.layers.front().handlePlotS="E";};
                        if(fault==2u)eligibleExporter.injectUnexpectedLayer=true;
                        {std::ofstream priorOutput(target,std::ios::binary|std::ios::trunc);priorOutput<<sentinel;}
                        if(eligibleExporter.fileExport(target.string(),DRW::AC1018,format==1u,&eligible,false,true))
                            return fail("changed null-plot LAYER source or output was accepted");
                        std::ifstream unchanged(target,std::ios::binary);
                        if(std::string((std::istreambuf_iterator<char>(unchanged)),{})!=sentinel)
                            return fail("changed null-plot LAYER source or output replaced the destination");
                        unchanged.close();eligible.layers=originalEligible;eligibleExporter.afterObjects={};eligibleExporter.injectUnexpectedLayer=false;
                        if(!eligibleExporter.fileExport(target.string(),DRW::AC1018,format==1u,&eligible,false,true))
                            return fail("restored null-plot LAYER source did not retry");
                    }
                    author.dxfW=nullptr;storage.layers.clear();
                }
                const std::string sentinel="MULTI_LAYER_SOURCE_MUST_NOT_REPLACE_DESTINATION";
                { std::ofstream output(target,std::ios::binary|std::ios::trunc);output<<sentinel; }
                Exporter exporter;
                if (exporter.fileExport(target.string(),DRW::AC1018,format==1u,&multiple,false,true))
                    return fail("unqualified multiple legacy LAYER output was accepted");
                std::ifstream prior(target,std::ios::binary);
                if (std::string((std::istreambuf_iterator<char>(prior)),{})!=sentinel)
                    return fail("multiple legacy LAYER refusal replaced the destination");
                prior.close();
                if (!exporter.fileExport(target.string(),DRW::AC1018,format==1u,&data,false,true))
                    return fail("single legacy LAYER source did not retry after refusal");
            }
            const auto originalClasses=data.dxfClasses;
            const auto rejectLiveClasses=[&]() {
                const auto report=dx_iface::plotStyleSourceReport(data);
                const bool rejected=report.legacyClassRowsMatched&&!report.legacyLiveClassesMatched&&!report.outputEligible;
                data.dxfClasses=originalClasses;
                return rejected&&dx_iface::plotStyleSourceReport(data).legacyLiveClassesMatched;
            };
            data.dxfClasses[0].recName="OTHER";if(!rejectLiveClasses())return fail("changed CLASS record name was accepted");
            data.dxfClasses[0].className="Other";if(!rejectLiveClasses())return fail("changed CLASS name was accepted");
            data.dxfClasses[0].appName="Other";if(!rejectLiveClasses())return fail("changed CLASS application was accepted");
            data.dxfClasses[0].proxyFlag=1;if(!rejectLiveClasses())return fail("changed CLASS proxy flags were accepted");
            data.dxfClasses[0].instanceCount=1;if(!rejectLiveClasses())return fail("changed CLASS count was accepted");
            data.dxfClasses[0].wasaProxyFlag=1;if(!rejectLiveClasses())return fail("changed CLASS zombie flag was accepted");
            data.dxfClasses[0].entityFlag=1;if(!rejectLiveClasses())return fail("changed CLASS entity flag was accepted");
            data.dxfClasses[1]=data.dxfClasses[0];if(!rejectLiveClasses())return fail("duplicate CLASS row was accepted");
            data.dxfClasses.pop_back();if(!rejectLiveClasses())return fail("missing CLASS row was accepted");
            data.dxfClasses.push_back(originalClasses[0]);if(!rejectLiveClasses())return fail("extra CLASS row was accepted");
            const auto originalRoot=data.namedObjectDictionary;
            const auto originalTyped=data.dictionaryWithDefaults;
            const auto originalRaw=data.rawDictionaryWithDefaults;
            const auto originalPlace=data.rawPlaceholders;
            const auto rejectLiveBodies=[&]() {
                const auto report=dx_iface::plotStyleSourceReport(data);
                const bool rejected=report.legacyBodiesMatched&&!report.legacyLiveBodiesMatched&&!report.outputEligible;
                data.namedObjectDictionary=originalRoot;data.dictionaryWithDefaults=originalTyped;
                data.rawDictionaryWithDefaults=originalRaw;data.rawPlaceholders=originalPlace;
                return rejected&&dx_iface::plotStyleSourceReport(data).legacyLiveBodiesMatched;
            };
            data.namedObjectDictionary.m_entries.front().m_handle^=1u;
            if(!rejectLiveBodies())return fail("changed root dictionary edge was accepted");
            data.dictionaryWithDefaults.front().m_defaultEntryHandle^=1u;
            if(!rejectLiveBodies())return fail("changed typed default target was accepted");
            data.dictionaryWithDefaults.front().cloning=2;
            if(!rejectLiveBodies())return fail("changed typed cloning flag was accepted");
            data.rawDictionaryWithDefaults.front().groups.pop_back();
            if(!rejectLiveBodies())return fail("changed raw default dictionary was accepted");
            data.rawPlaceholders.front().groups.pop_back();
            if(!rejectLiveBodies())return fail("changed raw placeholder was accepted");
            data.rawDictionaryWithDefaults.push_back(data.rawDictionaryWithDefaults.front());
            if(!rejectLiveBodies())return fail("duplicate raw default dictionary was accepted");
            data.rawPlaceholders.clear();
            if(!rejectLiveBodies())return fail("missing raw placeholder was accepted");
            if(dx_iface::resourceOriginReport(data).state!=dx_iface::ResourceOriginState::NoOrigins)
                return fail("legacy plot layer observation changed the general resource-origin report");
            const auto originalLayers=data.layers;
            const auto rejectLiveLayer=[&]() {
                const auto report=dx_iface::plotStyleSourceReport(data);
                const bool rejected=report.legacyLayerMatched&&!report.legacyLiveLayerMatched&&!report.outputEligible;
                data.layers=originalLayers;
                return rejected&&dx_iface::plotStyleSourceReport(data).legacyLiveLayerMatched;
            };
            data.layers.front().handlePlotS="E";if(!rejectLiveLayer())return fail("changed layer plot target was accepted");
            data.layers.front().color=1;if(!rejectLiveLayer())return fail("changed layer color was accepted");
            data.layers.clear();if(!rejectLiveLayer())return fail("missing layer was accepted");
            data.layers.push_back(data.layers.front());if(!rejectLiveLayer())return fail("extra layer was accepted");
            std::ifstream input(dxf,std::ios::binary);
            std::string bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
            if(format==0u) {
                // Derive a second generated input with no caller plot graph.
                // The legacy writer must still synthesize its normal default.
                std::istringstream lines(bytes);std::vector<std::pair<std::string,std::string>> groups;
                std::string code,value;while(std::getline(lines,code)&&std::getline(lines,value))groups.emplace_back(code,value);
                const auto trim=[](const std::string& s) {const auto first=s.find_first_not_of(" \t\r");
                    const auto last=s.find_last_not_of(" \t\r");return first==std::string::npos?std::string{}:s.substr(first,last-first+1u);};
                std::string section,without;unsigned removed=0u;
                for(std::size_t i=0u;i<groups.size();) {
                    const auto current=trim(groups[i].first),name=trim(groups[i].second);
                    if(current=="0" && name=="SECTION" && i+1u<groups.size())section=trim(groups[i+1u].second);
                    if(current=="0" && ((section=="CLASSES" && name=="CLASS")
                        ||(section=="OBJECTS" && (name=="ACDBDICTIONARYWDFLT" || name=="ACDBPLACEHOLDER")))) {
                        auto end=i+1u;while(end<groups.size() && trim(groups[end].first)!="0")++end;
                        bool drop=section=="OBJECTS";
                        for(auto j=i;j<end;++j)if(trim(groups[j].first)=="1"
                            &&(trim(groups[j].second)=="ACDBDICTIONARYWDFLT" || trim(groups[j].second)=="ACDBPLACEHOLDER"))drop=true;
                        if(drop){++removed;i=end;continue;}
                    }
                    if(section=="OBJECTS" && current=="3" && name=="ACAD_PLOTSTYLENAME") {
                        if(i+1u>=groups.size() || trim(groups[i+1u].first)!="350")return fail("plot-root removal boundary failed");
                        ++removed;i+=2u;continue;
                    }
                    without+=groups[i].first+"\n"+groups[i].second+"\n";++i;
                }
                if(removed!=5u)return fail("generated no-plot source was not constructed exactly");
                {std::ofstream f(target,std::ios::binary);f<<without;}
                dx_data noPlot;dx_iface noPlotReader;
                if(!noPlotReader.fileImport(target.string(),&noPlot,false)
                    || dx_iface::plotStyleSourceReport(noPlot).records!=0u) return fail("generated no-plot source did not import");
                Exporter noPlotWriter;
                if(!noPlotWriter.fileExport(target.string(),DRW::AC1018,false,&noPlot,false,true))
                    return fail("no-plot AC1015 source lost its existing export path");
                dx_data actual;dx_iface reader;
                if(!reader.fileImport(target.string(),&actual,false) || !check(actual,false) || !checkLegacyPlotOutput(actual))
                    return fail("no-plot AC1015 output did not read back");
            }
            {
                std::string alteredLayer=bytes;
                const auto layerName=alteredLayer.find("AcDbLayerTableRecord");
                const auto marker=format==0u?std::string("\n390\nF\n"):std::string("\x86\x01",2u)+"F"+std::string(1u,'\0');
                const auto at=layerName==std::string::npos?std::string::npos:alteredLayer.find(marker,layerName);
                if(at==std::string::npos)return fail("generated layer plot reference was not found");
                alteredLayer[at+(format==0u?5u:2u)]='E';
                {std::ofstream changed(target,std::ios::binary);changed.write(alteredLayer.data(),static_cast<std::streamsize>(alteredLayer.size()));}
                dx_data changedLayer;dx_iface layerImporter;
                if(!layerImporter.fileImport(target.string(),&changedLayer,false))return fail("changed layer source failed to import");
                const auto report=dx_iface::plotStyleSourceReport(changedLayer);
                if(!report.legacyBodiesMatched||report.legacyLayerMatched||report.legacyLiveLayerMatched||report.outputEligible)
                    return fail("changed source layer target earned the default-plot profile");
            }
            {
                std::string alteredClass = bytes;
                const auto className = alteredClass.find("AcDbDictionaryWithDefault");
                const auto flag = className == std::string::npos ? std::string::npos
                    : alteredClass.find(format == 0u ? std::string("\n280\n") : std::string("\x18\x01\0\0",4u),className);
                if (flag == std::string::npos) return fail("generated CLASS group boundary was not found");
                if (format == 0u) alteredClass.insert(flag + 1u," 91\n        0\n");
                else alteredClass.insert(flag,std::string("\x5b\0\0\0\0\0",6u));
                { std::ofstream changed(target,std::ios::binary); changed.write(alteredClass.data(),static_cast<std::streamsize>(alteredClass.size())); }
                dx_data alteredClassData; dx_iface classImporter;
                if (!classImporter.fileImport(target.string(),&alteredClassData,false)) return fail("explicit-zero CLASS source failed to import");
                const auto classReport = dx_iface::plotStyleSourceReport(alteredClassData);
                if (!classReport.originalSourcesMatched || classReport.legacyClassRowsMatched || classReport.outputEligible)
                    return fail("explicit-zero AC1015 CLASS count earned source-shape qualification");
            }
            const std::string key = "ACAD_PLOTSTYLENAME";
            const auto at = bytes.find(key);
            if (at == std::string::npos || bytes.find(key,at + 1u) != std::string::npos)
                return fail("generated default plot root key was not unique");
            bytes[at] = 'B';
            { std::ofstream changed(target,std::ios::binary); changed.write(bytes.data(),static_cast<std::streamsize>(bytes.size())); }
            dx_data altered; dx_iface alteredImporter;
            if (!alteredImporter.fileImport(target.string(),&altered,false)) return fail("altered plot source failed to import");
            const auto rejected = dx_iface::plotStyleSourceReport(altered);
            if (rejected.defaultTarget != 0u || rejected.ownerTargetsResolved || rejected.outputEligible)
                return fail("altered default plot root earned graph or output qualification");
            const std::string sentinel = "AC1015_DEFAULT_PLOT_ATOMIC_DESTINATION";
            Exporter exporter;
            const auto seed = [&]() {std::ofstream prior(target,std::ios::binary);prior << sentinel;};
            const auto preserved = [&]() {std::ifstream prior(target,std::ios::binary);
                return std::string((std::istreambuf_iterator<char>(prior)),std::istreambuf_iterator<char>())==sentinel;};
            const auto restore = [&]() {data.dxfClasses=originalClasses;data.layers=originalLayers;
                data.namedObjectDictionary=originalRoot;data.dictionaryWithDefaults=originalTyped;
                data.rawDictionaryWithDefaults=originalRaw;data.rawPlaceholders=originalPlace;};
            unsigned retries=0u;
            for(const auto outputVersion:{DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032})
            for(const bool binary:{false,true})for(unsigned mode=0u;mode!=9u;++mode) {
                const auto mutate=[&]() {
                    switch(mode%5u) {
                    case 0u:data.dxfClasses[0].proxyFlag=1;break;
                    case 1u:data.layers.front().handlePlotS="E";break;
                    case 2u:data.rawPlaceholders.front().groups.pop_back();break;
                    case 3u:data.dictionaryWithDefaults.front().m_defaultEntryHandle=0xEu;break;
                    case 4u:data.namedObjectDictionary.m_entries.front().m_handle^=1u;break;
                    }
                };
                if(mode<5u)mutate();
                else if(mode==5u || mode==7u)exporter.afterObjects=mutate;
                else exporter.beforeFinalize=mutate;
                seed();
                if(exporter.fileExport(target.string(),outputVersion,binary,&data,false,true) || !preserved())
                    return fail("changed default-plot source did not preserve the destination");
                restore();exporter.afterObjects={};exporter.beforeFinalize={};
                if(!exporter.fileExport(target.string(),outputVersion,binary,&data,false,true))
                    return fail("corrected default-plot source did not retry");
                dx_data actual;dx_iface reader;
                if(!reader.fileImport(target.string(),&actual,false) || !check(actual,false) || !checkLegacyPlotOutput(actual))
                    return fail("corrected default-plot output did not read back");
                ++retries;
            }
            if(retries!=90u)return fail("default-plot failure/retry matrix skipped a case");
            seed();Access::setPlotSourceCaptureFailure(data,true);
            const bool acceptedFailedCapture=exporter.fileExport(target.string(),DRW::AC1018,false,&data,false,true);
            Access::setPlotSourceCaptureFailure(data,false);
            if(acceptedFailedCapture || !preserved())return fail("failed plot capture did not preserve the destination");
            if(!exporter.fileExport(target.string(),DRW::AC1018,false,&data,false,true))return fail("plot capture retry failed");
            for(const auto outputVersion:{DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032})
            for(const bool binary:{false,true}) {
                seed();exporter.injectUnexpectedLayer=true;exporter.injectedLayerWritten=false;
                if(exporter.fileExport(target.string(),outputVersion,binary,&data,false,true)
                    || !exporter.injectedLayerWritten || !preserved())
                    return fail("unexpected staged LAYER did not preserve the destination");
                exporter.injectUnexpectedLayer=false;
                if(!exporter.fileExport(target.string(),outputVersion,binary,&data,false,true))
                    return fail("staged LAYER rejection did not retry");
                dx_data actual;dx_iface reader;
                if(!reader.fileImport(target.string(),&actual,false) || !check(actual,false) || !checkLegacyPlotOutput(actual))
                    return fail("staged LAYER retry did not read back");
            }
            for(const auto& unsupported:{std::make_pair(DRW::AC1018,false),std::make_pair(DRW::AC1014,true)}) {
                seed();
                if(exporter.fileExport(target.string(),unsupported.first,format==1u,&data,false,unsupported.second) || !preserved())
                    return fail("unqualified default-plot path did not preserve the destination");
            }
            dx_data restored;
            if (!importer.fileImport(dxf.string(),&restored,false)
                || dx_iface::plotStyleSourceReport(restored).defaultTarget != 0xFu)
                return fail("AC1015 default plot source capture failed on same-importer retry");
            continue;
        }
        Exporter exporter;
        const auto write = [&](DRW::Version outputVersion, bool binary) {
            return native ? exporter.fileExport(target.string(),outputVersion,binary,&data,false,true,
                dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,dx_dxfProxyGraphicsPolicy::Compatible,dx_dwgReadCompletenessPolicy::AllowPartial)
                : exporter.fileExport(target.string(),outputVersion,binary,&data,false,true);
        };
        const auto readback = [&]() { dx_data actual; dx_iface reader; return reader.fileImport(target.string(),&actual,false) && check(actual,false); };
        std::size_t retained = 0u; bool captured = false;
        exporter.afterObjects = [&]() {
            retained = Access::xrecordWriteSourceBytes(exporter);
            captured = Access::xrecordWriteSourceCounts(exporter) == std::make_pair(std::size_t(3),std::size_t(2));
        };
        if (!faultsOnly) for (const auto outputVersion : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false,true}) {
            if (native && outputVersion == DRW::AC1015) {
                const std::string sentinel = "XRECORD_EXTENSION_STRICT_GATE_CLOSED";
                { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
                const bool accepted = exporter.fileExport(target.string(),outputVersion,binary,&data,false,true);
                std::ifstream prior(target,std::ios::binary); const std::string bytes((std::istreambuf_iterator<char>(prior)),{});
                if (accepted || bytes != sentinel) return fail("XRECORD extension source bypassed strict admission");
                ++strict;
            }
            if (native && version==DRW::AC1027) {
                // The source-reference gate also refuses partial conversion
                // for this generated AC1027 profile. Check the actual
                // destination and source state instead of treating it as a
                // successful output or silently skipping the cell.
                const std::string sentinel="XRECORD_EXTENSION_AC1027_PARTIAL_REFUSAL";
                {std::ofstream prior(target,std::ios::binary);prior<<sentinel;}
                const bool accepted=write(outputVersion,binary);
                std::ifstream prior(target,std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(prior)),{});
                if(accepted || bytes!=sentinel || !check(data,true) || !Access::unchanged(importer))
                    return fail("AC1027 XRECORD partial refusal did not preserve state");
                ++ac1027Refusals;
                continue;
            }
            if (!write(outputVersion,binary) || !captured || !retained || !readback())
                return fail("XRECORD extension facade projection/readback failed: source="
                    + std::to_string(static_cast<int>(version)) + " output="
                    + std::to_string(static_cast<int>(outputVersion)) + " format="
                    + std::to_string(format) + " binary="
                    + std::to_string(binary));
            if (native) for (const auto h : {0xE010u,0xE020u,0xE030u,0xE040u,0xE050u,0xE060u}) {
                const bool legacyDictionary = version == DRW::AC1015
                    && (h == 0xE010u || h == 0xE030u);
                if (Access::standardSourceEligible(data,h) != (version > DRW::AC1018)
                    || Access::standardOutputHas(exporter,h)
                        != ((version > DRW::AC1018 && h != 0xE060u)
                            || legacyDictionary)) return fail("XRECORD extension source/output proof gate changed");
            }
            ++exports;
            dx_data actual; dx_iface reader;
            if (!reader.fileImport(target.string(),&actual,false)
                || (legacyOutputOnly&&outputVersion!=DRW::AC1015&&!checkLegacyPlotOutput(actual))
                || !exporter.fileExport(target.string(),outputVersion,!binary,&actual,false,true)
                || !readback() || !check(data,true) || (native && !Access::unchanged(importer))) return fail("XRECORD extension actual-import reexport failed");
            ++reexports;
        }
        if (!faultsOnly) continue;
        if (!write(DRW::AC1032,false) || !captured || !retained || !readback()) return fail("XRECORD extension fault premise failed");
        exporter.afterObjects = {};
        const auto records = data.xRecords; const auto dictionaries = data.dictionaries;
        const auto refused = [&](bool binary) {
            const std::string sentinel = "XRECORD_EXTENSION_ATOMIC_DESTINATION";
            { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
            const bool accepted = write(DRW::AC1032,binary);
            std::ifstream prior(target,std::ios::binary); const std::string bytes((std::istreambuf_iterator<char>(prior)),{});
            return !accepted && bytes == sentinel;
        };
        const auto retry = [&](bool binary) {
            return write(DRW::AC1032,binary) && readback() && check(data,true) && (!native || Access::unchanged(importer));
        };
        for (const bool binary : {false,true}) for (unsigned mode = 0u; mode != 12u; ++mode) {
            const auto owner = std::find_if(data.xRecords.begin(),data.xRecords.end(),[](const auto& row) { return row.handle == 0xE020u; });
            const auto inner = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[](const auto& row) { return row.handle == 0xE030u; });
            if (mode == 0u) inner->parentHandle = 0xE050u;
            if (mode == 1u) inner->parentHandle = 0xE010u;
            if (mode == 2u) owner->xDictHandle = 0xE070u;
            if (mode == 3u) owner->xDictHandle = 0xE040u;
            if (mode == 4u) inner->parentHandle = 0u;
            if (mode == 5u) inner->handle = 0xE010u;
            if (mode == 6u) owner->xDictHandle = 0xE010u;
            if (mode == 7u) owner->appData = {{{102,std::string("ACAD_REACTORS")},{330,std::string("E010")},{102,std::string("}")}},
                {{102,std::string("ACAD_XDICTIONARY")},{360,std::string("E010")},{102,std::string("}")}}};
            if (mode == 8u) owner->appData = {{{102,std::string("ACAD_REACTORS")},{330,std::string("E030")},{102,std::string("}")}}};
            if (mode == 9u) owner->appData.push_back({{102,std::string("ACAD_REACTORS")},{330,std::string("E010")},{102,std::string("}")}});
            if (mode == 10u) owner->appData = {{{102,std::string("ACAD_XDICTIONARY")},{330,std::string("E030")},{102,std::string("}")}}};
            if (mode == 11u) inner->reactorHandles.clear();
            if (!refused(binary)) return fail("XRECORD extension invalid reciprocal/common link published mode=" + std::to_string(mode)
                + " native=" + std::to_string(native) + " binary=" + std::to_string(binary));
            data.xRecords = records; data.dictionaries = dictionaries;
            if (!retry(binary)) return fail("XRECORD extension restored preflight source did not retry");
            ++preflightRetries;
        }
        for (const bool binary : {false,true}) for (const bool final : {false,true}) for (unsigned mode = 0u; mode != 8u; ++mode) {
            const auto edit = [&]() {
                auto owner = std::find_if(data.xRecords.begin(),data.xRecords.end(),[](const auto& row) { return row.handle == 0xE020u; });
                auto child = std::find_if(data.xRecords.begin(),data.xRecords.end(),[](const auto& row) { return row.handle == 0xE040u; });
                auto inner = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[](const auto& row) { return row.handle == 0xE030u; });
                if (mode == 0u) owner->xDictHandle = 0xE010u;
                if (mode == 1u) inner->parentHandle = 0xE050u;
                if (mode == 2u) owner->reactorHandles[0] = child->handle;
                if (mode == 3u) owner->appData.push_back({{102,std::string("LATE_APP_META")},{1,std::string("late")},{102,std::string("}")}});
                if (mode == 4u) child->m_dataEntries[1].addInt64(330,0xE010u);
                if (mode == 5u) child->parentHandle = 0xE010u;
                if (mode == 6u) data.dictionaries.erase(inner);
                if (mode == 7u) inner->setDwgCommonObjectState(1,1,true);
            };
            if (final) exporter.beforeFinalize = edit; else exporter.afterObjects = edit;
            if (!refused(binary)) return fail("late XRECORD extension source edit was published mode=" + std::to_string(mode));
            exporter.afterObjects = {}; exporter.beforeFinalize = {}; data.xRecords = records; data.dictionaries = dictionaries;
            if (!retry(binary)) return fail("restored late XRECORD extension source did not retry");
            ++lateRetries;
        }
        for (const bool binary : {false,true}) {
            for (const auto cap : {std::size_t(0),retained - 1u}) {
                Access::xrecordWriteSourceLimit(exporter,cap);
                if (!refused(binary)) return fail("XRECORD extension snapshot under-budget write succeeded");
                Access::xrecordWriteSourceLimit(exporter,retained);
                if (!retry(binary)) return fail("XRECORD extension exact snapshot budget did not retry");
                ++snapshotBudgets;
            }
            Access::xrecordWriteSourceLimit(exporter,dx_iface::ImageDefinitionCaptureMaxRetainedBytes);
            if (!DxIfaceExtensionGraphTestAccess::prepare(exporter,data,true)) return fail("XRECORD extension graph work premise failed");
            const auto edges = exporter.extensionGraphStats().examinedEdges;
            if (edges == 0u) return fail("XRECORD extension graph work was uncharged");
            dx_iface::ExtensionGraphLimits limits; limits.maxEdges = edges - 1u; exporter.setExtensionGraphLimits(limits);
            if (!refused(binary)) return fail("XRECORD extension field/edge work crossed budget");
            limits.maxEdges = edges; exporter.setExtensionGraphLimits(limits);
            if (!retry(binary)) return fail("XRECORD extension exact field/edge work budget did not retry");
            exporter.setExtensionGraphLimits({}); ++edgeBudgets;
        }
        if (Access::xrecordWriteSourceBytes(exporter) || Access::xrecordWriteSourceCounts(exporter) != std::make_pair(std::size_t(0),std::size_t(0)))
            return fail("XRECORD extension snapshots remained retained after write attempt");
    }
    if (plotSourceOnly) return sources == 12u || fail("default plot source capture skipped a version or encoding");
    if (legacyOutputOnly) return (sources==2u && exports==24u && reexports==24u)
        || fail("AC1015 default-plot output matrix skipped a cell");
    if (sources != (faultsOnly ? 4u : 18u) || exports != (faultsOnly ? 0u : 204u) || reexports != (faultsOnly ? 0u : 204u)
        || ac1027Refusals != (faultsOnly ? 0u : 12u)
        || strict != (faultsOnly ? 0u : 12u) || preflightRetries != (faultsOnly ? 96u : 0u) || lateRetries != (faultsOnly ? 128u : 0u)
        || snapshotBudgets != (faultsOnly ? 16u : 0u) || edgeBudgets != (faultsOnly ? 8u : 0u)) return fail("XRECORD extension matrix skipped a cell");
    std::cout << "XRECORD extension sources=" << sources << " exports=" << exports << " reexports=" << reexports
        << " strict refusals=" << strict << " preflight restoration retries=" << preflightRetries << " late-source retries=" << lateRetries
        << " snapshot budget retries=" << snapshotBudgets << " field/edge work retries=" << edgeBudgets << '\n';
    return true;
}

bool rasterXrecordScopeFramingControls() {
    unsigned positives = 0u, refusals = 0u, families = 0u, modeledRefusals = 0u;
    const std::array<const char*,5> markers{{"BODY_CONTROL","{literal","}","{ACAD_REACTORS","{application-pair"}};
    for (const bool binary : {false,true}) for (std::size_t profile = 0u; profile < markers.size(); ++profile) {
        std::ostringstream stream(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer;
        if (binary) writer = std::make_unique<dxfWriterBinary>(&stream); else writer = std::make_unique<dxfWriterAscii>(&stream);
        writer->setVersion("AC1032",true); writer->setCodePage("UTF-8");
        writer->writeString(0,"XRECORD"); writer->writeString(5,"A010"); writer->writeString(330,"C");
        writer->writeString(102,"{APP_META"); writer->writeString(330,"ABCD");
        const auto closeBegin = stream.str().size(); writer->writeString(102,"}"); const auto closeEnd = stream.str().size();
        const auto subclass = stream.str().size(); writer->writeString(100,"AcDbXrecord"); writer->writeInt16(280,0);
        writer->writeString(102,markers[profile]); writer->writeString(100,"AcDbXrecord"); writer->writeInt16(280,7); writer->writeString(330,"F111");
        if (profile == 4u) writer->writeString(102,"}");
        writer->writeString(1,"after-application"); writer->writeString(1001,"APP"); writer->writeString(1000,"common-tail");
        const auto end = stream.str().size();
        writer->writeString(0,"DICTIONARY"); writer->writeString(5,"F200"); writer->writeString(330,"C");
        writer->writeString(100,"AcDbDictionary"); writer->writeInt16(280,0); writer->writeInt16(281,0);
        if (writer->hasWriteError()) return fail("raw XRECORD scope scratch writer rejected a field");
        const auto bytes = stream.str();
        const auto good = [&](std::string_view source) {
            const dxfRW::DxfObjectsWriteView view{source,DRW::AC1032,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            dx_standard_output::Decoder decoder(view); unsigned records = 0u;
            return dx_raster_output::inspect(source,binary,[&](std::string_view name, std::uint32_t handle, std::string_view body) {
                ++records;
                if (records == 2u) return name == "DICTIONARY" && handle == 0xF200u;
                if (records != 1u || name != "XRECORD" || handle != 0xA010u) return false;
                return decoder.decodeRecord<DRW_XRecord>(body,[&](const auto& record) {
                    const auto& values = record.m_dataEntries;
                    return record.parentHandle == 0xCu && record.appData.size() == 1u && record.reactorHandles.empty() && !record.xDictHandle
                        && record.m_cloning == 0 && values.size() == (profile == 4u ? 6u : 5u)
                        && values[0].code() == 102 && values[0].content.s && *values[0].content.s == markers[profile]
                        && values[1].code() == 100 && values[1].content.s && *values[1].content.s == "AcDbXrecord"
                        && values[2].code() == 280 && values[2].i_val() == 7 && values[3].code() == 330 && values[3].i64_val() == 0xF111u
                        && (profile != 4u || (values[4].code() == 102 && values[4].content.s && *values[4].content.s == "}"))
                        && values.back().code() == 1 && values.back().content.s && *values.back().content.s == "after-application"
                        && record.extData.size() == 2u && record.extData[0] && record.extData[1]
                        && record.extData[0]->code() == 1001 && record.extData[1]->code() == 1000;
                });
            }) && records == 2u;
        };
        if (!good(bytes)) return fail("raw XRECORD framing changed application/common scope or following-record identity");
        ++positives;
        const auto tag = [&](const char* text) {
            std::ostringstream encoded(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> out;
            if (binary) out = std::make_unique<dxfWriterBinary>(&encoded); else out = std::make_unique<dxfWriterAscii>(&encoded);
            if (!out->writeString(102,text)) return std::string{};
            return encoded.str();
        };
        std::vector<std::string> malformed;
        for (const auto marker : {"BODY_CONTROL","}"}) { auto changed = bytes; changed.insert(subclass,tag(marker)); malformed.push_back(std::move(changed)); }
        auto missing = bytes; missing.erase(closeBegin,closeEnd - closeBegin); malformed.push_back(std::move(missing));
        auto duplicate = bytes; duplicate.insert(closeEnd,tag("}")); malformed.push_back(std::move(duplicate));
        auto late = bytes; late.insert(end,tag("{late-application")); malformed.push_back(std::move(late));
        unsigned faultIndex = 0u;
        for (const auto& changed : malformed) {
            const bool accepted = dx_raster_output::inspect(changed,binary,[](auto, auto, auto) { return true; });
            // A missing intended header closer can be balanced by a later
            // ordinary application '}'. Framing is then ambiguous, but the
            // unchanged schema/model must still reject the shifted header.
            const bool ambiguous = profile == 2u && faultIndex == 2u;
            const bool modeled = accepted && !good(changed);
            const bool restored = good(bytes);
            if ((accepted && (!ambiguous || !modeled)) || !restored)
                return fail("raw XRECORD malformed/restored control failed profile=" + std::to_string(profile) + " binary=" + std::to_string(binary)
                    + " fault=" + std::to_string(faultIndex) + " accepted=" + std::to_string(accepted) + " restored=" + std::to_string(restored)
                    + " changed=" + std::to_string(changed != bytes));
            ++faultIndex;
            if (modeled) ++modeledRefusals;
            ++refusals;
        }
        if (profile == 0u) for (const auto family : {"DICTIONARY","IMAGEDEF","IMAGEDEF_REACTOR","IMAGE"}) {
            auto changed = bytes; const auto at = changed.find("XRECORD");
            if (at == std::string::npos) return fail("raw family-isolation control lacks record name");
            changed.replace(at,7u,family);
            if (dx_raster_output::inspect(changed,binary,[](auto, auto, auto) { return true; }) || !good(bytes))
                return fail("XRECORD application exception escaped into another record family");
            ++families;
        }
    }
    if (positives != 10u || refusals != 50u || families != 8u || modeledRefusals != 2u) return fail("raw XRECORD scope framing matrix skipped a control");
    std::cout << "Raw XRECORD scope positives=" << positives << " malformed common/restored-byte controls=" << refusals << " family-isolation controls=" << families
        << " ambiguous modeled refusals=" << modeledRefusals << '\n';
    return true;
}

bool xrecordApplicationChunkControls() {
    std::vector<DRW_Variant> source{{1,std::string("before-chunks")},{330,static_cast<std::int64_t>(0xD000u)}};
    std::vector<DRW_Variant> actual{{1,std::string("before-chunks")},{330,static_cast<std::int64_t>(0xD100u)}};
    std::vector<std::size_t> binaryFields;
    std::vector<std::pair<std::size_t,std::size_t>> boundaries;
    for (int code = 310; code <= 319; ++code) {
        std::size_t left = 0u;
        for (const auto size : {0u,1u,126u,127u,128u,254u,255u}) {
            std::vector<std::uint8_t> bytes(size);
            for (std::size_t n = 0u; n < size; ++n) bytes[n] = static_cast<std::uint8_t>(17u * n + code + size);
            source.emplace_back(code,bytes);
            if (size == 126u) left = actual.size();
            if (size == 127u) boundaries.push_back({left,actual.size()});
            if (!size) { binaryFields.push_back(actual.size()); actual.emplace_back(code,std::vector<std::uint8_t>{}); }
            for (std::size_t at = 0u; at < bytes.size(); at += 127u) {
                const auto end = std::min(bytes.size(),at + 127u);
                binaryFields.push_back(actual.size());
                actual.emplace_back(code,std::vector<std::uint8_t>(bytes.begin() + at,bytes.begin() + end));
            }
        }
        source.emplace_back(40,4.25); actual.emplace_back(40,4.25);
    }
    source.emplace_back(330,static_cast<std::int64_t>(0xD001u)); actual.emplace_back(330,static_cast<std::int64_t>(0xD101u));
    const auto compare = [&](const auto& input, const auto& output, bool checkReferences = true) {
        auto map = [](std::uint32_t value, std::uint32_t& mapped) { mapped = value + 0x100u; return true; };
        std::vector<std::uint32_t> references;
        const bool matched = dx_standard_output::xrecordApplicationTransportEqual(input,output,map,references);
        return matched && (!checkReferences || references == std::vector<std::uint32_t>{0xD100u,0xD101u});
    };
    if (!compare(source,actual)) return fail("ordered XRECORD binary transport lost bytes, boundaries, following fields or mapped references");
    unsigned faults = 0u, repartitions = 0u, invalid = 0u;
    for (const auto index : binaryFields) for (unsigned mode = 0u; mode != 5u; ++mode) {
        auto changed = actual;
        if (mode == 0u) {
            auto bytes = *changed[index].binary(); if (bytes.empty()) bytes.push_back(0u); else bytes[0] ^= 1u;
            changed[index] = DRW_Variant(changed[index].code(),std::move(bytes));
        } else if (mode == 1u) changed.erase(changed.begin() + index);
        else if (mode == 2u) { const auto duplicate = changed[index]; changed.insert(changed.begin() + index,duplicate); }
        else if (mode == 3u) changed[index] = DRW_Variant(changed[index].code() + 1,*changed[index].binary());
        else changed[index] = DRW_Variant(changed[index].code(),std::string("00"));
        if (compare(source,changed,false) || !compare(source,actual)) return fail("XRECORD chunk copied-readback fault/restoration comparison failed");
        ++faults;
    }
    for (const auto& boundary : boundaries) {
        auto changed = actual;
        auto a = *changed[boundary.first].binary(), b = *changed[boundary.second].binary();
        auto before = a; before.insert(before.end(),b.begin(),b.end());
        a.push_back(b.front()); b.erase(b.begin());
        auto after = a; after.insert(after.end(),b.begin(),b.end());
        if (before != after) return fail("XRECORD repartition control changed concatenated bytes");
        changed[boundary.first] = DRW_Variant(changed[boundary.first].code(),std::move(a));
        changed[boundary.second] = DRW_Variant(changed[boundary.second].code(),std::move(b));
        if (compare(source,changed,false) || !compare(source,actual)) return fail("XRECORD chunk matcher joined adjacent source value boundaries");
        ++repartitions;
    }
    auto unused = [](std::uint32_t, std::uint32_t&) { return false; };
    for (const int code : {0,1,40,370,1004}) {
        const std::vector<DRW_Variant> bad{{code,std::vector<std::uint8_t>{0xABu}}}; std::vector<std::uint32_t> references;
        if (dx_standard_output::xrecordApplicationTransportEqual(bad,bad,unused,references)) return fail("XRECORD binary comparator accepted an invalid binary application code");
        ++invalid;
    }
    const std::vector<DRW_Variant> hex{{310,std::string("AB")}}, bytes{{310,std::vector<std::uint8_t>{0xABu}}}; std::vector<std::uint32_t> references;
    if (dx_standard_output::xrecordApplicationTransportEqual(hex,bytes,unused,references)) return fail("XRECORD binary comparator coerced an unsupported source HEX string");
    ++invalid;
    if (binaryFields.size() != 110u || faults != 550u || repartitions != 10u || invalid != 6u) return fail("XRECORD application chunk controls skipped a case");
    std::cout << "XRECORD application binary output chunks=" << binaryFields.size() << " copied-readback fault/restoration controls=" << faults
        << " same-byte source-boundary repartition refusals=" << repartitions << " invalid source kind/code refusals=" << invalid << '\n';
    return true;
}

bool xrecordDwgCompatibilityCodesOutput() {
    class DirectXRecordWriter final : public dx_iface {
    public:
        DRW_XRecord record;
        bool called{false};
        bool emitted{false};
        bool useCompatibility{false};

        void writeObjects() override {
            called = true;
            emitted = useCompatibility
                ? dxfW->writeXRecordDwgCompatibility(&record)
                : dxfW->writeXRecord(&record);
        }
    };

    for (const bool binary : {false, true}) {
        DirectXRecordWriter writer;
        writer.record.handle = 0xA620u;
        writer.record.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        writer.record.m_values = {
            DRW_Variant(1070, static_cast<std::int32_t>(3)),
            DRW_Variant(1071, static_cast<std::int32_t>(9)),
            DRW_Variant(300, std::string("GRIPLOC")),
            DRW_Variant(11, DRW_Coord(0.0, -1.0, 0.0)),
            DRW_Variant(1071, static_cast<std::int32_t>(27)),
            DRW_Variant(300, std::string("GRIPFLIP")),
            DRW_Variant(70, static_cast<std::int32_t>(1))};
        writer.record.m_dataEntries = writer.record.m_values;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-xrecord-compat-" + std::to_string(nonce) + ".dxf");
        const std::string sentinel =
            "unsupported XRECORD compatibility payload must preserve destination\n";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
            if (!existing)
                return fail("could not create XRECORD compatibility destination sentinel");
        }
        dx_data authored;
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &authored, false, true))
            return fail("ordinary XRECORD writer accepted compatibility groups");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("standard-route refusal replaced the destination");
        }
        writer.useCompatibility = true;
        writer.record.m_dataEntries[0] = DRW_Variant(1070, 3.0);
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &authored, false, true))
            return fail("non-Int16 XRECORD 1070 was emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("bad-type refusal replaced the destination");
        }
        writer.record.m_dataEntries[0] = DRW_Variant(
            1070, static_cast<std::int32_t>(3));
        writer.record.m_dataEntries[1] = DRW_Variant(1071, 9.0);
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &authored, false, true))
            return fail("non-Int32 XRECORD 1071 was emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("bad 1071 type refusal replaced the destination");
        }
        writer.record.m_dataEntries[1] = DRW_Variant(
            1071, static_cast<std::int32_t>(9));
        writer.record.m_dataEntries[0] = DRW_Variant(
            1070, static_cast<std::int32_t>(65536));
        if (writer.fileExport(output.string(), DRW::AC1024, binary,
                              &authored, false, true))
            return fail("out-of-range XRECORD 1070 was emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("out-of-range 1070 refusal replaced the destination");
        }
        writer.record.m_dataEntries[0] = DRW_Variant(
            1070, static_cast<std::int32_t>(3));
        if (writer.fileExport(output.string(), DRW::AC1018, binary,
                              &authored, false, true))
            return fail("pre-AC1021 XRECORD compatibility values were emitted");
        {
            std::ifstream existing(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(existing),
                std::istreambuf_iterator<char>()};
            if (preserved != sentinel)
                return fail("pre-AC1021 refusal replaced the destination");
        }

        writer.called = false;
        writer.emitted = false;
        if (!writer.fileExport(output.string(), DRW::AC1024, binary,
                               &authored, false, true)
            || !writer.called || !writer.emitted) {
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            return fail("AC1024 XRECORD compatibility retry failed");
        }
        dx_data readback;
        dx_iface reader;
        const bool imported = reader.fileImport(output.string(), &readback, false);
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        if (!imported || readback.xRecords.size() != 1u)
            return fail("AC1024 XRECORD compatibility output failed fresh readback");

        const auto& values = readback.xRecords.front().m_dataEntries;
        const bool exact = values.size() == 7u
            && values[0].code() == 1070
            && values[0].type() == DRW_Variant::INTEGER
            && values[0].i_val() == 3
            && values[1].code() == 1071
            && values[1].type() == DRW_Variant::INTEGER
            && values[1].i_val() == 9
            && values[2].code() == 300 && values[2].c_str() != nullptr
            && std::string(values[2].c_str()) == "GRIPLOC"
            && values[3].code() == 11
            && values[3].type() == DRW_Variant::COORD
            && values[3].content.v->x == 0.0
            && values[3].content.v->y == -1.0
            && values[3].content.v->z == 0.0
            && values[4].code() == 1071
            && values[4].type() == DRW_Variant::INTEGER
            && values[4].i_val() == 27
            && values[5].code() == 300 && values[5].c_str() != nullptr
            && std::string(values[5].c_str()) == "GRIPFLIP"
            && values[6].code() == 70 && values[6].i_val() == 1;
        if (!exact)
            return fail("XRECORD compatibility changed ordered values");
    }
    return true;
}

enum class StandardDwgProbe { BinaryTransport, ProfileIsolation, ApplicationScope, ApplicationFaults, BinaryApplication, BinaryApplicationFaults, CoordinateApplication, CoordinateApplicationFaults };

enum class StandardDwgTempDirectoryResult { Ready, CreationFailed, Exhausted };

StandardDwgTempDirectoryResult createStandardDwgTempDirectory(std::filesystem::path& directory) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-standard-chunks-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; return StandardDwgTempDirectoryResult::Ready; }
        if (error && error != std::errc::file_exists) return StandardDwgTempDirectoryResult::CreationFailed;
    }
    return StandardDwgTempDirectoryResult::Exhausted;
}

bool verifyStandardDwgBinaryTransportCoverage(
        bool scopeFaultsOnly, bool binaryApplication,
        bool coordinateApplication, bool profileIsolation,
        bool applicationScopes, bool compact, unsigned sources,
        unsigned projections, unsigned closedLegacy,
        unsigned transportFaultRetries, unsigned strictRefusals,
        unsigned strictQualified, unsigned partialRefusals,
        unsigned reexports, unsigned lateRetries, unsigned materialCells) {
    if (sources != (scopeFaultsOnly ? coordinateApplication ? 2u : binaryApplication ? 14u : 10u : binaryApplication ? 42u : profileIsolation || coordinateApplication ? 6u : 30u)
        || projections != (scopeFaultsOnly ? 0u : binaryApplication ? 420u : profileIsolation || coordinateApplication ? 60u : 300u)
        || closedLegacy != (scopeFaultsOnly ? 0u : binaryApplication ? 168u : profileIsolation || coordinateApplication ? 24u : 120u) || transportFaultRetries != (compact ? 0u : 1620u)
        || strictRefusals != (scopeFaultsOnly ? 0u : binaryApplication ? 42u : profileIsolation || coordinateApplication ? 6u : 30u)
        || strictQualified != strictRefusals || partialRefusals != (scopeFaultsOnly ? 0u : binaryApplication ? 84u : profileIsolation || coordinateApplication ? 12u : 60u) || materialCells != (profileIsolation ? 24u : 0u)
        || reexports != (scopeFaultsOnly ? 0u : binaryApplication ? 420u : coordinateApplication ? 60u : applicationScopes ? 300u : 0u)
        || lateRetries != (scopeFaultsOnly ? coordinateApplication ? 16u : binaryApplication ? 112u : 80u : 0u))
        return fail("standard chunk source matrix skipped a cell");
    std::cout << "Standard native chunk sources=" << sources << " projections=" << projections << " legacy unqualified cells=" << closedLegacy
        << " copied-readback comparison fault/restoration retries=" << transportFaultRetries << " strict refusals=" << strictRefusals
        << " strict readbacks=" << strictQualified << " AC1027 partial refusals=" << partialRefusals
        << " actual MATERIAL companion/readback cells=" << materialCells << " application-scope reexports=" << reexports << " late-source retries=" << lateRetries << '\n';
    return true;
}

bool standardDwgBinaryTransport(StandardDwgProbe probe = StandardDwgProbe::BinaryTransport) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const bool profileIsolation = probe == StandardDwgProbe::ProfileIsolation;
    const bool scopeFaultsOnly = probe == StandardDwgProbe::ApplicationFaults || probe == StandardDwgProbe::BinaryApplicationFaults || probe == StandardDwgProbe::CoordinateApplicationFaults;
    const bool applicationScopes = scopeFaultsOnly || probe == StandardDwgProbe::ApplicationScope;
    const bool binaryApplication = probe == StandardDwgProbe::BinaryApplication || probe == StandardDwgProbe::BinaryApplicationFaults;
    const bool coordinateApplication = probe == StandardDwgProbe::CoordinateApplication || probe == StandardDwgProbe::CoordinateApplicationFaults;
    std::filesystem::path directory;
    const auto directoryResult = createStandardDwgTempDirectory(directory);
    if (directoryResult == StandardDwgTempDirectoryResult::CreationFailed) return fail("standard chunk temporary directory failed");
    if (directoryResult == StandardDwgTempDirectoryResult::Exhausted) return fail("standard chunk temporary directory exhausted");
    const auto native = directory / "source.dwg", target = directory / "output.dxf";
    struct Cleanup { std::filesystem::path a, b, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(a,error); std::filesystem::remove(b,error); std::filesystem::remove(directory,error);
    } } cleanup{native,target,directory};
    class Author final : public dx_iface {
    public:
        Author(dwgRW& output, std::size_t size, unsigned scope) : output(output), payload(size), scope(scope) {
            cData = &storage; currentBlock = storage.mBlock; app.name = "STD_CHUNK_APP";
            for (std::size_t n = 0u; n < size; ++n) payload[n] = static_cast<std::uint8_t>(0xABu + 17u * n);
            for (const auto h : {0xB010u,0xB020u,0xB030u,0xB040u}) ok = output.reserveHandle(h) && ok;
        }
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeDwgClasses() override {
            ok = output.registerDwgNamedObjectDictionaryEntry("STD_TRANSPORT",0xB010u)
                && output.registerDwgGroupDictionaryEntry("STD_GROUP",0xB030u) && ok;
        }
        void collectDwgAppIds() override { ok = output.addAppId(&app) && ok; }
        void writeAppId() override {}
        void writeEntities() override {
            DRW_Line line; line.handle = 0xB040u; line.basePoint = {1,2,3}; line.secPoint = {4,5,6}; ok = output.writeLine(&line) && ok;
        }
        void common(DRW_TableEntry& value) {
            value.extData.push_back(new DRW_Variant(1001,std::string("STD_CHUNK_APP")));
            value.extData.push_back(new DRW_Variant(1004,payload));
        }
        static std::vector<DRW_Variant> application(unsigned scope, std::uint32_t group) {
            std::vector<DRW_Variant> values{{1,std::string("standard-payload")},{330,static_cast<std::int64_t>(group)},
                {160,static_cast<std::int64_t>(1234567890123LL)}};
            if (scope == 13u) {
                values.emplace_back(18,DRW_Coord(1.25,-2.5,3.75));
                values.emplace_back(38,4.25); values.emplace_back(39,-8.5);
                values.emplace_back(18,DRW_Coord(-0.0,(std::numeric_limits<double>::min)(),(std::numeric_limits<double>::max)()));
                values.emplace_back(18,DRW_Coord(std::numeric_limits<double>::denorm_min(),-2.5,0.0));
                values.emplace_back(330,static_cast<std::int64_t>(group));
                values.emplace_back(1,std::string("after-point18"));
                return values;
            }
            if (scope >= 6u) {
                const std::array<unsigned,7> sizes{{0u,1u,126u,127u,128u,254u,255u}};
                std::vector<std::uint8_t> bytes(sizes.at(scope - 6u));
                for (std::size_t n = 0u; n < bytes.size(); ++n) bytes[n] = static_cast<std::uint8_t>(0xABu + 17u * n);
                values.emplace_back(310,std::move(bytes));
                values.emplace_back(319,std::vector<std::uint8_t>(126u,0x31u));
                values.emplace_back(319,std::vector<std::uint8_t>(127u,0xE7u));
                values.emplace_back(40,4.25); values.emplace_back(70,7); values.emplace_back(90,1234567);
                values.emplace_back(330,static_cast<std::int64_t>(group));
                values.emplace_back(1,std::string("after-binary-application"));
                return values;
            }
            if (scope) {
                const char* marker = scope == 1u ? "BODY_CONTROL" : scope == 2u ? "{literal" : scope == 3u ? "}"
                    : scope == 4u ? "{ACAD_REACTORS" : "{application-pair";
                values.emplace_back(102,std::string(marker));
                values.emplace_back(100,std::string("AcDbXrecord"));
                values.emplace_back(280,7);
                values.emplace_back(330,static_cast<std::int64_t>(group));
                if (scope == 5u) values.emplace_back(102,std::string("}"));
                values.emplace_back(1,std::string("after-application-scope"));
            }
            return values;
        }
        static bool applicationEqual(const DRW_XRecord& record, unsigned scope, std::uint32_t group, bool dxf = false) {
            auto values = application(scope,group);
            if (dxf && scope >= 6u) {
                std::vector<DRW_Variant> projected;
                for (const auto& value : values) {
                    if (value.type() != DRW_Variant::BINARY) { projected.push_back(value); continue; }
                    const auto& bytes = *value.binary();
                    if (bytes.empty()) projected.emplace_back(value.code(),std::vector<std::uint8_t>{});
                    for (std::size_t at = 0u; at < bytes.size(); at += 127u) {
                        const auto end = std::min(bytes.size(),at + 127u);
                        projected.emplace_back(value.code(),std::vector<std::uint8_t>(bytes.begin() + at,bytes.begin() + end));
                    }
                }
                values = std::move(projected);
            }
            if (record.m_dataEntries.size() != values.size() || !record.appData.empty() || !record.reactorHandles.empty() || record.xDictHandle) return false;
            auto identity = [](std::uint32_t source, std::uint32_t& output) { output = source; return true; };
            std::vector<std::uint32_t> references;
            for (std::size_t n = 0u; n < values.size(); ++n)
                if (!dx_standard_output::valueEqual(values[n],record.m_dataEntries[n],identity,references)) return false;
            return true;
        }
        void writeObjects() override {
            DRW_Dictionary dictionary; dictionary.handle = 0xB010u; dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dictionary.cloning = 2; dictionary.hardOwner = 1; dictionary.m_entries = {{"STD_XRECORD",0xB020u}}; common(dictionary);
            DRW_XRecord record; record.handle = 0xB020u; record.parentHandle = dictionary.handle;
            record.m_dataEntries = application(scope,0xB030u);
            common(record);
            DRW_Group group; group.handle = 0xB030u; group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
            group.name = "STD_GROUP"; group.m_description = "standard-group"; group.m_entityHandles = {0xB040u}; common(group);
            ok = output.writeDictionary(&dictionary) && output.writeXRecord(&record) && output.writeGroup(&group) && ok;
        }
        bool finalizeDwgWrite() override { return ok; }
        dwgRW& output; dx_data storage; DRW_AppId app; std::vector<std::uint8_t> payload; unsigned scope; bool ok{true};
    };
    class MaterialFacade final : public dx_iface {
    public:
        bool enabled{false}, emitted{false};
        std::function<void()> afterObjects, beforeFinalize;
        void writeObjects() override {
            dx_iface::writeObjects();
            if (afterObjects) afterObjects();
            if (!enabled) return;
            DRW_Material material;
            material.handle = 0xB050u; material.parentHandle = cData->namedObjectDictionary.handle;
            material.m_name = "STANDARD_UNRELATED_MATERIAL";
            material.m_description = "Public writer profile-isolation control";
            material.m_ambientColorMethod = 0u; material.m_ambientColorFactor = 1.0; material.m_ambientColorValue = 0xFFFFFFFFu;
            material.m_hasAmbientColorMethod = true; material.m_hasAmbientColorFactor = true; material.m_hasAmbientColorValue = true;
            material.m_diffuseColorMethod = 1u; material.m_diffuseColorFactor = 0.75; material.m_diffuseColorValue = 0x80000001u;
            material.m_hasDiffuseColorMethod = true; material.m_hasDiffuseColorFactor = true; material.m_hasDiffuseColorValue = true;
            material.m_specularGlossFactor = 0.65; material.m_specularColorMethod = 1u; material.m_specularColorFactor = 0.8;
            material.m_specularColorValue = 0xFEDCBA98u; material.m_hasSpecularGlossFactor = true; material.m_hasSpecularColorMethod = true;
            material.m_hasSpecularColorFactor = true; material.m_hasSpecularColorValue = true;
            emitted = dxfW->writeMaterial(&material);
        }
        bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
    };
    unsigned sources = 0u, projections = 0u, closedLegacy = 0u, transportFaultRetries = 0u, strictRefusals = 0u, strictQualified = 0u, partialRefusals = 0u, materialCells = 0u, reexports = 0u, lateRetries = 0u;
    const bool compact = profileIsolation || applicationScopes || binaryApplication || coordinateApplication;
    const auto sizes = compact ? std::vector<unsigned>{128u} : std::vector<unsigned>{0u,127u,128u,254u,255u};
    const auto scopes = coordinateApplication ? std::vector<unsigned>{13u} : binaryApplication ? std::vector<unsigned>{6u,7u,8u,9u,10u,11u,12u} : applicationScopes ? std::vector<unsigned>{1u,2u,3u,4u,5u} : std::vector<unsigned>{0u};
    const auto sourceVersions = scopeFaultsOnly ? std::vector<DRW::Version>{DRW::AC1015,DRW::AC1032}
        : std::vector<DRW::Version>{DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032};
    for (const auto version : sourceVersions)
      for (const auto scope : scopes) for (const auto size : sizes) {
        dwgRW writer(native.string().c_str()); Author author(writer,size,scope);
        dx_data data; dx_iface importer;
        if (!writer.write(&author,version,true) || !importer.fileImport(native.string(),&data,false)
            || data.hasStandardDwgObjectCaptureFailure() || data.hasStandardDwgObjectPayloadFailure()
            || data.xRecords.size() != 1u || data.groups.size() != 1u || !Access::unchanged(importer)) return fail("standard chunk native source/correlation failed");
        if (!Author::applicationEqual(data.xRecords.front(),scope,0xB030u)) return fail("native XRECORD application source did not preserve exact values/scope");
        const bool modern = version > DRW::AC1018;
        for (const auto handle : {0xB010u,0xB020u,0xB030u}) {
            const bool legacyGroup = version == DRW::AC1015 && handle == 0xB030u;
            if (Access::standardSourceEligible(data,handle) != (modern || legacyGroup)) return fail("standard chunk source gate was unexpectedly closed or upgraded");
        }
        const auto originalDictionary = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[](const auto& value) { return value.handle == 0xB010u; });
        if (originalDictionary == data.dictionaries.end()) return fail("standard chunk native dictionary missing");
        const std::array<const DRW_TableEntry*,3> originals{{&*originalDictionary,&data.xRecords.front(),&data.groups.front()}};
        ++sources;
        MaterialFacade exporter;
        if (probe == StandardDwgProbe::BinaryApplicationFaults
            && version == DRW::AC1015 && scope == 6u) {
            // The generated R2000 DICTIONARY has a captured EED APPID.
            // Partial export may proceed without complete membership, but
            // that source identity must not receive an output proof.
            const auto writeLegacy = [&]() {
                return exporter.fileExport(target.string(),DRW::AC1015,false,&data,false,true,
                    dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible,dx_dwgReadCompletenessPolicy::AllowPartial);
            };
            if (!writeLegacy() || !Access::standardOutputHas(exporter,0xB010u))
                return fail("complete R2000 DICTIONARY EED source did not qualify");
            const std::string sentinel = "R2000_DICTIONARY_EED_DESTINATION";
            const auto seed = [&]() {
                std::ofstream out(target,std::ios::binary | std::ios::trunc);
                return static_cast<bool>(out << sentinel);
            };
            const auto unchangedDestination = [&]() {
                std::ifstream in(target,std::ios::binary);
                return std::string(std::istreambuf_iterator<char>(in),{}) == sentinel;
            };
            for (unsigned mode = 0u; mode < 3u; ++mode) {
                Access::setLegacyDictionaryMembershipFault(data,mode,false);
                if (!seed()) return fail("could not seed R2000 dictionary destination");
                const bool wrote = writeLegacy();
                const bool qualified = Access::standardOutputHas(exporter,0xB010u);
                const bool retained = wrote || unchangedDestination();
                Access::setLegacyDictionaryMembershipFault(data,mode,true);
                if (qualified || !retained || !writeLegacy()
                    || !Access::standardOutputHas(exporter,0xB010u))
                    return fail("R2000 dictionary incomplete membership qualified or failed retry");
            }
            const auto app = std::find_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.name == "STD_CHUNK_APP";
            });
            if (app == data.appIds.end()) return fail("R2000 dictionary source APPID is missing");
            app->name += "_changed";
            if (!seed()) return fail("could not seed R2000 APPID destination");
            const bool wrote = writeLegacy();
            const bool retained = unchangedDestination();
            app->name = "STD_CHUNK_APP";
            if (wrote || !retained || !writeLegacy()
                || !Access::standardOutputHas(exporter,0xB010u))
                return fail("R2000 dictionary changed APPID bypassed refusal or failed retry");
        }
        if (!scopeFaultsOnly) for (const auto outputVersion : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false,true}) {
            exporter.enabled = profileIsolation && modern && outputVersion > DRW::AC1018; exporter.emitted = false;
            if (outputVersion == DRW::AC1015) {
                const std::string sentinel = "STANDARD_NATIVE_TRANSPORT_STRICT_GATE_STAYS_CLOSED";
                { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
                const bool wrote = exporter.fileExport(target.string(),outputVersion,binary,&data,false,true);
                const bool admitted = version == DRW::AC1021 || version == DRW::AC1024 || version == DRW::AC1032;
                if (wrote != admitted) return fail("standard chunk strict admission changed for the generated source profile");
                if (!wrote) {
                    std::ifstream prior(target,std::ios::binary);
                    const std::string retained((std::istreambuf_iterator<char>(prior)),std::istreambuf_iterator<char>());
                    if (retained != sentinel) return fail("standard chunk strict refusal replaced destination");
                    ++strictRefusals;
                } else {
                    for (const auto handle : {0xB010u,0xB020u,0xB030u})
                        if (!Access::standardOutputHas(exporter,handle)) return fail("strict XRECORD output lost a source proof");
                    dx_data actual; dx_iface reader;
                    if (!reader.fileImport(target.string(),&actual,false) || actual.groups.size() != 1u || actual.xRecords.size() != 1u)
                        return fail("strict XRECORD output could not be read back");
                    const auto dictionary = std::find_if(actual.dictionaries.begin(),actual.dictionaries.end(),[](const auto& value) {
                        return value.m_entries.size() == 1u && value.m_entries.front().m_name == "STD_XRECORD";
                    });
                    if (dictionary == actual.dictionaries.end() || dictionary->m_entries.front().m_handle != actual.xRecords.front().handle
                        || actual.xRecords.front().parentHandle != dictionary->handle
                        || !Author::applicationEqual(actual.xRecords.front(),scope,actual.groups.front().handle,true))
                        return fail("strict XRECORD output changed its graph or application values");
                    const std::array<const DRW_TableEntry*,3> decoded{{&*dictionary,&actual.xRecords.front(),&actual.groups.front()}};
                    for (std::size_t family = 0u; family < decoded.size(); ++family) {
                        auto unusedMap = [](std::uint32_t, std::uint32_t&) { return false; };
                        dx_standard_output::NoLayerReferences noLayers;
                        std::vector<std::uint32_t> references;
                        if (!dx_standard_output::extendedDataTransportEqual(*originals[family],*decoded[family],unusedMap,references,noLayers)
                            || !references.empty()) return fail("strict XRECORD output changed its common XDATA");
                    }
                    ++strictQualified;
                }
            }
            if (version == DRW::AC1027) {
                const std::string sentinel = "STANDARD_NATIVE_TRANSPORT_PARTIAL_GATE_STAYS_CLOSED";
                { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
                const bool wrote = exporter.fileExport(target.string(),outputVersion,binary,&data,false,true,
                    dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible,dx_dwgReadCompletenessPolicy::AllowPartial);
                std::ifstream prior(target,std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(prior)),std::istreambuf_iterator<char>());
                if (wrote || retained != sentinel) return fail("unqualified AC1027 partial export replaced destination");
                ++partialRefusals;
                continue;
            }
            if (!exporter.fileExport(target.string(),outputVersion,binary,&data,false,true,
                    dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible,dx_dwgReadCompletenessPolicy::AllowPartial))
                return fail("standard compatible projection failed source=" + std::to_string(version) + " target=" + std::to_string(outputVersion)
                    + " binary=" + std::to_string(binary) + " materialEmitted=" + std::to_string(exporter.emitted) + " applicationScope=" + std::to_string(scope));
            for (const auto handle : {0xB010u,0xB020u,0xB030u}) {
                const bool legacyOutput = version == DRW::AC1015
                    && (handle == 0xB010u || handle == 0xB030u);
                if (Access::standardOutputHas(exporter,handle)
                    != (modern || legacyOutput))
                    return fail("standard chunk modeled output proof missing kind-handle=" + std::to_string(handle)
                        + " size=" + std::to_string(size) + " source=" + std::to_string(version) + " target=" + std::to_string(outputVersion)
                        + " binary=" + std::to_string(binary));
            }
            dx_data actual; dx_iface reader;
            if (!reader.fileImport(target.string(),&actual,false) || actual.groups.size() != 1u || actual.xRecords.size() != 1u)
                return fail("standard chunk actual output/readback failed");
            if (exporter.enabled) {
                if (!exporter.emitted || actual.materials.size() != 1u || actual.materials.front().m_ambientColorValue != 0xFFFFFFFFu
                    || actual.materials.front().m_diffuseColorValue != 0x80000001u || actual.materials.front().m_specularColorValue != 0xFEDCBA98u)
                    return fail("standard unrelated MATERIAL public writer/readback changed unsigned color fields");
                ++materialCells;
            }
            const auto dictionary = std::find_if(actual.dictionaries.begin(),actual.dictionaries.end(),[](const auto& value) {
                return value.m_entries.size() == 1u && value.m_entries.front().m_name == "STD_XRECORD";
            });
            if (dictionary == actual.dictionaries.end()) return fail("standard chunk rooted dictionary lost its XRECORD edge");
            if (actual.xRecords.front().parentHandle != dictionary->handle || !Author::applicationEqual(actual.xRecords.front(),scope,actual.groups.front().handle,true))
                return fail("XRECORD application fields escaped into common owners/reactors/classes or lost mapped references");
            const std::array<const DRW_TableEntry*,3> decoded{{&*dictionary,&actual.xRecords.front(),&actual.groups.front()}};
            for (std::size_t family = 0u; family < decoded.size(); ++family) {
                const auto* value = decoded[family];
                const std::size_t count = size ? (size + 126u) / 127u : 1u;
                if (value->extData.size() != count + 1u || !value->extData.front()->c_str()
                    || std::string(value->extData.front()->c_str()) != "STD_CHUNK_APP") return fail("standard chunk EED boundary/app name changed");
                for (std::size_t n = 0u; n < count; ++n) {
                    const auto* chunk = value->extData[n + 1u];
                    const auto bytes = std::min<std::size_t>(127u,size - 127u * n);
                    if (!chunk || chunk->code() != 1004 || !chunk->c_str() || std::string_view(chunk->c_str()).size() != 2u * bytes)
                        return fail("standard chunk output lengths changed");
                    for (std::size_t at = 0u; at < bytes; ++at) {
                        unsigned byte = 0u;
                        if (!dx_raster_output::integer(std::string_view(chunk->c_str()).substr(2u * at,2u),byte,16)
                            || byte != author.payload[127u * n + at]) return fail("standard chunk payload changed");
                    }
                }
                // Fault only a deep-copied readback for the shared comparison;
                // this neither fabricates source frames nor changes wire data.
                if (!compact && modern && size >= 128u) for (unsigned fault = 0u; fault < 5u; ++fault) {
                    DRW_Dictionary altered;
                    static_cast<DRW_TableEntry&>(altered) = *value;
                    auto& fields = altered.extData;
                    if (fault == 0u) (*fields[1]->content.s)[0] = fields[1]->content.s->front() == '0' ? '1' : '0';
                    if (fault == 1u) { delete fields[1]; fields.erase(fields.begin() + 1); }
                    if (fault == 2u) { auto duplicate = std::make_unique<DRW_Variant>(*fields[1]); fields.insert(fields.begin() + 1,duplicate.get()); duplicate.release(); }
                    if (fault == 3u) fields[1]->addString(1000,*fields[1]->content.s);
                    if (fault == 4u) {
                        const auto lastByte = fields[1]->content.s->substr(fields[1]->content.s->size() - 2u);
                        fields[1]->content.s->resize(fields[1]->content.s->size() - 2u);
                        fields[2]->content.s->insert(0,lastByte);
                    }
                    auto unusedMap = [](std::uint32_t, std::uint32_t&) { return false; };
                    dx_standard_output::NoLayerReferences noLayers;
                    std::vector<std::uint32_t> references;
                    if (dx_standard_output::extendedDataTransportEqual(*originals[family],altered,unusedMap,references,noLayers))
                        return fail("standard chunk shared comparison accepted a payload/boundary fault");
                    static_cast<DRW_TableEntry&>(altered) = *value;
                    if (!dx_standard_output::extendedDataTransportEqual(*originals[family],altered,unusedMap,references,noLayers) || !references.empty())
                        return fail("standard chunk restored readback comparison failed");
                    ++transportFaultRetries;
                }
            }
            if (!modern) ++closedLegacy;
            ++projections;
            if (applicationScopes || binaryApplication || coordinateApplication) {
                if (!exporter.fileExport(target.string(),outputVersion,!binary,&actual,false,true)) return fail("actual-import XRECORD application scope reexport refused");
                dx_data second; dx_iface reread;
                if (!reread.fileImport(target.string(),&second,false) || second.xRecords.size() != 1u || second.groups.size() != 1u
                    || !Author::applicationEqual(second.xRecords.front(),scope,second.groups.front().handle,true) || !Access::unchanged(importer))
                    return fail("actual-import XRECORD reexport/readback or immutable native source check failed");
                const auto secondDictionary = std::find_if(second.dictionaries.begin(),second.dictionaries.end(),[](const auto& value) {
                    return value.m_entries.size() == 1u && value.m_entries.front().m_name == "STD_XRECORD";
                });
                if (secondDictionary == second.dictionaries.end() || second.xRecords.front().parentHandle != secondDictionary->handle
                    || secondDictionary->m_entries.front().m_handle != second.xRecords.front().handle
                    || second.xRecords.front().extData.size() != actual.xRecords.front().extData.size()) return fail("reexport lost XRECORD ownership, dictionary membership or common XDATA");
                auto identity = [](std::uint32_t source, std::uint32_t& output) { output = source; return true; };
                dx_standard_output::NoLayerReferences noLayers; std::vector<std::uint32_t> references;
                if (!dx_standard_output::extendedDataTransportEqual(actual.xRecords.front(),second.xRecords.front(),identity,references,noLayers))
                    return fail("actual-import XRECORD reexport changed exact common XDATA transport");
                ++reexports;
            }
        }
        if (scopeFaultsOnly) {
            const auto original = data.xRecords.front();
            for (const bool binary : {false,true}) for (const bool final : {false,true}) for (const bool scalar : {false,true}) {
                const auto change = [&]() {
                    auto& values = data.xRecords.front().m_dataEntries;
                    if (coordinateApplication) {
                        if (scalar) values[3] = DRW_Variant(18,DRW_Coord(1.25,-2.5,99.0));
                        else values[4].addDouble(38,99.0);
                    } else if (binaryApplication) {
                        if (scalar) {
                            auto bytes = *values[3].binary();
                            if (bytes.empty()) bytes.push_back(0); else bytes[0] ^= 1u;
                            values[3] = DRW_Variant(310,std::move(bytes));
                        } else {
                            auto a = *values[4].binary(), b = *values[5].binary();
                            a.push_back(b.front()); b.erase(b.begin());
                            values[4] = DRW_Variant(319,std::move(a)); values[5] = DRW_Variant(319,std::move(b));
                        }
                    } else if (scalar) data.xRecords.front().m_dataEntries[5].addInt(280,9);
                    else data.xRecords.front().m_dataEntries[3].addString(102,"late-application-text");
                };
                if (final) exporter.beforeFinalize = change; else exporter.afterObjects = change;
                const std::string sentinel = "NATIVE_XRECORD_SCOPE_DESTINATION_UNCHANGED";
                { std::ofstream prior(target,std::ios::binary); prior << sentinel; }
                const auto write = [&]() {
                    return exporter.fileExport(target.string(),DRW::AC1032,binary,&data,false,true,
                        dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible,dx_dwgReadCompletenessPolicy::AllowPartial);
                };
                const bool wrote = write(); std::ifstream prior(target,std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(prior)),std::istreambuf_iterator<char>()); prior.close();
                if (wrote || retained != sentinel) return fail("late native XRECORD application edit was published");
                exporter.afterObjects = {}; exporter.beforeFinalize = {}; data.xRecords.front() = original;
                if (!Access::unchanged(importer) || !write()) return fail("restored native XRECORD source did not retry");
                for (const auto handle : {0xB010u,0xB020u,0xB030u}) {
                    const bool legacyOutput = version == DRW::AC1015
                        && (handle == 0xB010u || handle == 0xB030u);
                    if (Access::standardOutputHas(exporter,handle)
                        != (modern || legacyOutput))
                        return fail("restored native application retry changed source qualification");
                }
                dx_data readback; dx_iface reread;
                if (!reread.fileImport(target.string(),&readback,false) || readback.xRecords.size() != 1u || readback.groups.size() != 1u
                    || !Author::applicationEqual(readback.xRecords.front(),scope,readback.groups.front().handle,true)
                    || data.hasStandardDwgObjectCaptureFailure() || data.hasStandardDwgObjectPayloadFailure())
                    return fail("restored native XRECORD retry lost exact application values or poisoned source capture");
                ++lateRetries;
            }
        }
    }
    return verifyStandardDwgBinaryTransportCoverage(
        scopeFaultsOnly, binaryApplication, coordinateApplication,
        profileIsolation, applicationScopes, compact, sources, projections,
        closedLegacy, transportFaultRetries, strictRefusals, strictQualified,
        partialRefusals, reexports, lateRetries, materialCells);
}

bool generatedDictionaryScalarTransport(bool faultsOnly = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-dictionary-scalars-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) return fail("dictionary scalar temporary directory failed");
    }
    if (directory.empty()) return fail("dictionary scalar temporary directory exhausted");
    const auto path = directory / "scalar.dxf";
    struct Cleanup { std::filesystem::path path, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path,error); std::filesystem::remove(directory,error);
    } } cleanup{path,directory};
    const auto configure = [](dx_data& data, unsigned kind, bool wide, std::int64_t scalar) -> DRW_Dictionary* {
        dx_iface author; author.cData = &data; author.currentBlock = data.mBlock;
        DRW_AppId app; app.name = "SCALAR_APP"; author.addAppId(app);
        DRW_Layer layer; layer.name = "SCALAR_LAYER"; author.addLayer(layer);
        data.hasNamedObjectDictionary = true; data.namedObjectDictionary.handle = 0xA000u;
        DRW_Dictionary* root = &data.namedObjectDictionary;
        if (kind) {
            data.namedObjectDictionary.m_entries = {{kind == 1u ? "ACAD_GROUP" : "ACAD_IMAGE_DICT",0xA010u,DRW_Dictionary::Entry::DxfHandleCode::HardOwner}};
            DRW_Dictionary target; target.handle = 0xA010u; target.parentHandle = 0xA000u; data.dictionaries.push_back(target);
            root = &data.dictionaries.back();
        }
        root->cloning = 2; root->hardOwner = 1;
        root->extData.push_back(new DRW_Variant(1001,std::string("SCALAR_APP")));
        root->extData.push_back(new DRW_Variant(1000,std::string("before-scalar")));
        root->extData.push_back(wide ? new DRW_Variant(1071,static_cast<std::int64_t>(scalar)) : new DRW_Variant(1071,static_cast<std::int32_t>(scalar)));
        root->extData.push_back(new DRW_Variant(1000,std::string("after-scalar")));
        std::ostringstream self; self << std::uppercase << std::hex << root->handle;
        root->extData.push_back(new DRW_Variant(1005,self.str()));
        auto* layerName = new DRW_Variant(1003,std::string("SCALAR_LAYER")); layerName->setLayerRefName("SCALAR_LAYER"); root->extData.push_back(layerName);
        return root;
    };
    const auto check = [](const dx_data& data, unsigned kind, std::int64_t scalar) {
        const DRW_Dictionary* root = data.hasNamedObjectDictionary ? &data.namedObjectDictionary : nullptr;
        if (kind && root) {
            const char* key = kind == 1u ? "ACAD_GROUP" : "ACAD_IMAGE_DICT";
            const auto entry = std::find_if(root->m_entries.begin(),root->m_entries.end(),[&](const auto& value) { return value.m_name == key; });
            if (entry == root->m_entries.end()) return false;
            const auto target = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[&](const auto& value) { return value.handle == entry->m_handle; });
            if (target == data.dictionaries.end() || target->parentHandle != root->handle) return false;
            root = &*target;
        }
        if (!root || root->cloning != 2 || root->hardOwner != 1 || root->extData.size() != 6u) return false;
        const auto text = [&](std::size_t n, int code, const char* expected) {
            const auto* value = root->extData[n]; return value && value->code() == code && value->c_str() && std::string_view(value->c_str()) == expected;
        };
        std::uint32_t self = 0u;
        return text(0u,1001,"SCALAR_APP") && text(1u,1000,"before-scalar") && text(3u,1000,"after-scalar")
            && root->extData[2] && root->extData[2]->code() == 1071 && root->extData[2]->type() == DRW_Variant::INTEGER
            && root->extData[2]->i_val() == scalar && root->extData[4] && root->extData[4]->code() == 1005
            && root->extData[4]->c_str() && dx_raster_output::integer(std::string_view(root->extData[4]->c_str()),self,16) && self == root->handle
            && text(5u,1003,"SCALAR_LAYER");
    };
    if (faultsOnly) {
        class Direct final : public dx_iface {
        public:
            std::function<void()> afterObjects, beforeFinalize;
            void writeObjects() override { if (afterObjects) afterObjects(); }
            bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
        };
        unsigned ranges = 0u, wire = 0u, late = 0u, guards = 0u;
        const auto minimum = static_cast<std::int64_t>((std::numeric_limits<std::int32_t>::min)());
        const auto maximum = static_cast<std::int64_t>((std::numeric_limits<std::int32_t>::max)());
        for (unsigned kind = 0u; kind != 3u; ++kind) for (const bool binary : {false,true}) {
            dx_data data; auto* root = configure(data,kind,true,minimum); const auto baseline = *root;
            dx_iface exporter, reader;
            const auto exportedReadback = [&]() {
                dx_data actual;
                return exporter.fileExport(path.string(),DRW::AC1032,binary,&data,false,true)
                    && reader.fileImport(path.string(),&actual,false) && check(actual,kind,minimum);
            };
            const auto atomic = [&](const auto& write) {
                const std::string sentinel = "DICTIONARY_SCALAR_ATOMIC_DESTINATION";
                { std::ofstream prior(path,std::ios::binary); prior << sentinel; }
                const bool wrote = write(); std::ifstream prior(path,std::ios::binary);
                return !wrote && std::string((std::istreambuf_iterator<char>(prior)),{}) == sentinel;
            };
            for (const auto value : {minimum - 1,maximum + 1,(std::numeric_limits<std::int64_t>::min)(),(std::numeric_limits<std::int64_t>::max)()}) {
                root->extData[2]->addInt64(1071,value);
                if (!atomic([&]() { return exporter.fileExport(path.string(),DRW::AC1032,binary,&data,false,true); }))
                    return fail("dictionary scalar out-of-range source was published");
                *root = baseline;
                if (!exportedReadback()) return fail("dictionary scalar restored-range retry failed");
                ++ranges;
            }
            Direct direct; direct.cData = &data; direct.currentBlock = data.mBlock;
            dxfRW codec(path.string().c_str()); direct.dxfW = &codec;
            std::map<std::uint32_t,std::uint32_t> aliases{{0xA000u,0xCu}};
            if (kind == 1u) aliases.emplace(0xA010u,0xDu);
            codec.setHandleRemap(aliases); codec.setDxfWriteRecordInventoryEnabled(true);
            if (!codec.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(data.namedObjectDictionary),
                    kind == 1u ? std::make_unique<DRW_Dictionary>(*root) : nullptr,
                    kind == 2u ? std::make_unique<DRW_Dictionary>(*root) : nullptr,0u)) return fail("dictionary scalar direct plan setup failed");
            int fault = -1; unsigned guard = 0u; bool applied = false;
            codec.setDxfObjectsWriteInspector([&](auto view) {
                if (guard == 1u) throw std::runtime_error("dictionary scalar inspector exception");
                if (guard == 2u) (void)codec.write(&direct,DRW::AC1032,binary);
                if (guard == 3u) (void)codec.setDxfObjectsWriteInspector({});
                if (guard == 4u) (void)codec.read(&direct,false);
                if (guard == 5u) codec.setDxfWriteRecordInventoryEnabled(false);
                std::string changed(view.bytes);
                if (fault >= 0) {
                    dx_raster_output::Cursor cursor(view.bytes,view.binary); dx_raster_output::Token token;
                    const auto target = kind == 0u ? 0xCu : kind == 1u ? 0xDu : codec.dxfWriteImageDictionaryHandle();
                    bool targetRecord = false; unsigned matches = 0u;
                    std::size_t begin = 0u, end = 0u;
                    while (!cursor.done()) {
                        const auto start = cursor.position(); if (!cursor.next(token)) return false;
                        if (token.code == 0) {
                            dx_raster_output::Cursor peek(view.bytes.substr(cursor.position()),view.binary); dx_raster_output::Token self; std::uint32_t handle = 0u;
                            targetRecord = token.text == "DICTIONARY" && peek.next(self) && self.code == 5
                                && dx_raster_output::integer(self.text,handle,16) && handle == target;
                        }
                        if (targetRecord && token.code == 1071) { begin = start; end = cursor.position(); ++matches; }
                    }
                    if (matches != 1u) return false;
                    if (fault == 1) changed.erase(begin,end - begin);
                    else if (fault == 2) changed.insert(end,changed.substr(begin,end - begin));
                    else if (fault == 3) {
                        if (binary) changed[begin] = static_cast<char>(1070u & 255u);
                        else changed.replace(begin,changed.find('\n',begin) - begin,"1070");
                    } else if (binary) changed[begin + 2u] ^= 1;
                    else {
                        const auto valueStart = changed.find('\n',begin) + 1u;
                        changed.replace(valueStart,changed.find('\n',valueStart) - valueStart,std::to_string(maximum));
                    }
                    applied = true;
                }
                view.bytes = changed;
                return (kind != 2u || Access::rasterObjects(direct,view)) && Access::generatedRoots(direct,view);
            });
            if (kind == 2u) codec.setDxfEntitySectionsWriteInspector([&](const auto& view, auto section) { return Access::rasterImages(direct,view,section); });
            const auto write = [&]() { Access::resetRasterOutput(direct); return codec.write(&direct,DRW::AC1032,binary); };
            const auto readback = [&]() {
                dx_data actual;
                return reader.fileImport(path.string(),&actual,false) && check(actual,kind,minimum)
                    && Access::generatedRootsFinal(direct,kind == 1u ? 2u : 1u) && (kind != 2u || Access::rasterFinal(direct,0u));
            };
            if (!write() || !readback()) return fail("dictionary scalar direct positive/readback failed");
            for (fault = 0; fault != 4; ++fault) {
                applied = false; const bool refused = atomic(write); const auto saved = fault; fault = -1;
                if (!applied || !refused || !write() || !readback()) return fail("dictionary scalar wire refusal/restored-byte retry failed");
                fault = saved; ++wire;
            }
            fault = -1;
            for (guard = 1u; guard != 6u; ++guard) {
                const bool refused = atomic(write); const auto saved = guard; guard = 0u;
                if (!refused || !write() || !readback()) return fail("dictionary scalar inspector guard/exception retry failed");
                guard = saved; ++guards;
            }
            guard = 0u;
            for (const bool final : {false,true}) for (const bool changeType : {false,true}) {
                const auto edit = [&]() { if (changeType) root->extData[2]->addInt(1071,static_cast<int>(minimum)); else root->extData[2]->addInt64(1071,minimum + 1); };
                if (final) direct.beforeFinalize = edit; else direct.afterObjects = edit;
                if (!atomic(write)) return fail("dictionary scalar late value/type edit was published");
                direct.beforeFinalize = {}; direct.afterObjects = {}; *root = baseline;
                if (!write() || !readback()) return fail("dictionary scalar restored frozen-source retry failed");
                ++late;
            }
        }
        // Pure comparison controls complement actual publication/refusal tests.
        // No private source-frame receipt is constructed for these checks.
        auto noMap = [](std::uint32_t, std::uint32_t&) { return false; };
        std::vector<std::uint32_t> references;
        unsigned exact = 0u, refused = 0u;
        for (const auto value : std::array<std::int64_t,5>{{minimum,-1,0,1,maximum}}) {
            const DRW_Variant source(1071,static_cast<std::int64_t>(value)), actual(1071,static_cast<std::int32_t>(value));
            if (!dx_standard_output::valueEqual(source,actual,noMap,references)) return fail("dictionary scalar exact pure transport comparison failed");
            ++exact;
            for (const auto& wrong : {DRW_Variant(1071,static_cast<std::int32_t>(value == maximum ? value - 1 : value + 1)),
                    DRW_Variant(1070,static_cast<std::int32_t>(value)),DRW_Variant(1071,static_cast<double>(value)),DRW_Variant(1071,std::to_string(value)),
                    DRW_Variant(160,static_cast<std::int64_t>(value))}) {
                if (dx_standard_output::valueEqual(source,wrong,noMap,references)) return fail("dictionary scalar pure comparison accepted wrong value/type/code");
                ++refused;
            }
        }
        for (const auto value : {minimum - 1,maximum + 1,(std::numeric_limits<std::int64_t>::min)(),(std::numeric_limits<std::int64_t>::max)()}) {
            const DRW_Variant source(1071,static_cast<std::int64_t>(value)), actual(1071,static_cast<std::int32_t>(value));
            if (dx_standard_output::valueEqual(source,actual,noMap,references)) return fail("dictionary scalar pure comparison truncated an out-of-range source");
            ++refused;
        }
        for (const auto code : {90,160,1070}) {
            const DRW_Variant source(code,static_cast<std::int64_t>(1)), actual(code,static_cast<std::int32_t>(1));
            if (dx_standard_output::valueEqual(source,actual,noMap,references)) return fail("dictionary scalar bridge leaked to another group code");
            ++refused;
        }
        if (ranges != 24u || wire != 24u || late != 24u || guards != 30u || exact != 5u || refused != 32u || !references.empty())
            return fail("dictionary scalar fault matrix skipped a control");
        std::cout << "Generated dictionary scalar range retries=" << ranges << " wire retries=" << wire << " late source retries=" << late
            << " inspector retries=" << guards << " pure exact/refusal controls=" << exact << '/' << refused << '\n';
        return true;
    }
    unsigned cells = 0u, reexports = 0u;
    const std::array<std::int64_t,7> values{{(std::numeric_limits<std::int32_t>::min)(),-1234567,-1,0,1,1234567,(std::numeric_limits<std::int32_t>::max)()}};
    for (unsigned kind = 0u; kind != 3u; ++kind) for (const bool wide : {false,true}) for (const auto scalar : values) {
        dx_data data; const auto* root = configure(data,kind,wide,scalar); dx_iface exporter, reader;
        for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false,true}) {
            if (!exporter.fileExport(path.string(),version,binary,&data,false,true))
                return fail("dictionary scalar export refused kind=" + std::to_string(kind) + " wide=" + std::to_string(wide)
                    + " value=" + std::to_string(scalar) + " version=" + std::to_string(version) + " binary=" + std::to_string(binary));
            if ((kind == 2u && !Access::rasterDictionaryCommon(exporter))
                || (kind != 2u && Access::generatedRootCommonCount(exporter) != (kind == 1u ? 2u : 1u))
                || root->extData[2]->type() != (wide ? DRW_Variant::INTEGER64 : DRW_Variant::INTEGER)) return fail("dictionary scalar comparison skipped or source representation changed");
            dx_data first;
            if (!reader.fileImport(path.string(),&first,false) || !check(first,kind,scalar)) return fail("dictionary scalar output/readback changed exact value");
            ++cells;
            if (!exporter.fileExport(path.string(),version,!binary,&first,false,true)) return fail("dictionary scalar actual-import cross-encoding reexport refused");
            dx_data second;
            if (!reader.fileImport(path.string(),&second,false) || !check(second,kind,scalar)) return fail("dictionary scalar reexport/readback changed exact value");
            ++reexports;
        }
    }
    if (cells != 504u || reexports != 504u) return fail("dictionary scalar positive matrix skipped a cell");
    std::cout << "Generated dictionary scalar authored cells=" << cells << " actual-import cross-encoding reexports=" << reexports << '\n';
    return true;
}

bool generatedDictionaryBinaryChunks(bool faultsOnly = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-dictionary-chunks-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) return fail("dictionary chunk temporary directory failed");
    }
    if (directory.empty()) return fail("dictionary chunk temporary directory exhausted");
    const auto path = directory / "chunks.dxf";
    struct Cleanup { std::filesystem::path path, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path,error); std::filesystem::remove(directory,error);
    } } cleanup{path,directory};
    const auto bytes = [](std::size_t size, std::size_t fragment) {
        std::vector<std::uint8_t> result(size);
        for (std::size_t n = 0u; n < size; ++n) result[n] = static_cast<std::uint8_t>(0xABu + 17u * n + 31u * fragment);
        return result;
    };
    const auto hex = [](const std::vector<std::uint8_t>& data, bool mixed) {
        const char* digits = mixed ? "0123456789aBcDeF" : "0123456789ABCDEF";
        std::string result;
        for (const auto byte : data) { result += digits[byte >> 4u]; result += digits[byte & 15u]; }
        return result;
    };
    const auto configure = [&](dx_data& data, unsigned kind, bool hexadecimal, const std::vector<std::size_t>& sizes) -> DRW_Dictionary* {
        dx_iface author; author.cData = &data; author.currentBlock = data.mBlock;
        DRW_AppId app; app.name = "CHUNK_APP"; author.addAppId(app);
        DRW_Layer layer; layer.name = "CHUNK_LAYER"; author.addLayer(layer);
        data.hasNamedObjectDictionary = true; data.namedObjectDictionary.handle = 0xA000u;
        DRW_Dictionary* root = &data.namedObjectDictionary;
        if (kind) {
            data.namedObjectDictionary.m_entries = {{kind == 1u ? "ACAD_GROUP" : "ACAD_IMAGE_DICT",0xA010u,DRW_Dictionary::Entry::DxfHandleCode::HardOwner}};
            DRW_Dictionary target; target.handle = 0xA010u; target.parentHandle = 0xA000u; data.dictionaries.push_back(target);
            root = &data.dictionaries.back();
        }
        root->cloning = 2; root->hardOwner = 1;
        root->extData.push_back(new DRW_Variant(1001,std::string("CHUNK_APP")));
        root->extData.push_back(new DRW_Variant(1000,std::string("before-chunks")));
        for (std::size_t n = 0u; n < sizes.size(); ++n) {
            const auto payload = bytes(sizes[n],n);
            root->extData.push_back(hexadecimal ? new DRW_Variant(1004,hex(payload,true)) : new DRW_Variant(1004,payload));
        }
        root->extData.push_back(new DRW_Variant(1000,std::string("after-chunks")));
        root->extData.push_back(new DRW_Variant(1070,static_cast<std::int32_t>(-1)));
        root->extData.push_back(new DRW_Variant(1071,static_cast<std::int32_t>(-1234567)));
        std::ostringstream self; self << std::uppercase << std::hex << root->handle;
        root->extData.push_back(new DRW_Variant(1005,self.str()));
        auto* layerName = new DRW_Variant(1003,std::string("CHUNK_LAYER")); layerName->setLayerRefName("CHUNK_LAYER"); root->extData.push_back(layerName);
        return root;
    };
    const auto check = [&](const dx_data& data, unsigned kind, const std::vector<std::size_t>& sizes) {
        const DRW_Dictionary* root = data.hasNamedObjectDictionary ? &data.namedObjectDictionary : nullptr;
        if (kind && root) {
            const char* key = kind == 1u ? "ACAD_GROUP" : "ACAD_IMAGE_DICT";
            const auto entry = std::find_if(root->m_entries.begin(),root->m_entries.end(),[&](const auto& value) { return value.m_name == key; });
            if (entry == root->m_entries.end()) return false;
            const auto target = std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[&](const auto& value) { return value.handle == entry->m_handle; });
            if (target == data.dictionaries.end() || target->parentHandle != root->handle) return false;
            root = &*target;
        }
        if (!root || root->cloning != 2 || root->hardOwner != 1) return false;
        std::vector<std::string> chunks;
        for (std::size_t n = 0u; n < sizes.size(); ++n) {
            const auto payload = bytes(sizes[n],n);
            for (std::size_t offset = 0u; offset < payload.size() || (offset == 0u && payload.empty()); offset += 127u) {
                const auto count = std::min<std::size_t>(127u,payload.size() - offset);
                chunks.push_back(hex(std::vector<std::uint8_t>(payload.begin() + offset,payload.begin() + offset + count),false));
            }
        }
        if (root->extData.size() != chunks.size() + 7u) return false;
        const auto text = [&](std::size_t n, int code, const char* expected) {
            const auto* value = root->extData[n]; return value && value->code() == code && value->c_str() && std::string(value->c_str()) == expected;
        };
        if (!text(0u,1001,"CHUNK_APP") || !text(1u,1000,"before-chunks")) return false;
        for (std::size_t n = 0u; n < chunks.size(); ++n) {
            const auto* value = root->extData[n + 2u];
            if (!value || value->code() != 1004 || !value->c_str()) return false;
            std::string actual(value->c_str());
            for (auto& c : actual) if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
            if (actual != chunks[n]) return false;
        }
        const auto next = chunks.size() + 2u;
        std::uint32_t self = 0u;
        return text(next,1000,"after-chunks") && root->extData[next + 1u]->code() == 1070
            && root->extData[next + 1u]->i_val() == -1
            && root->extData[next + 2u]->code() == 1071 && root->extData[next + 2u]->i_val() == -1234567
            && root->extData[next + 3u]->code() == 1005 && root->extData[next + 3u]->c_str()
            && dx_raster_output::integer(std::string_view(root->extData[next + 3u]->c_str()),self,16) && self == root->handle
            && text(next + 4u,1003,"CHUNK_LAYER");
    };
    unsigned cells = 0u, reexports = 0u;
    std::vector<std::vector<std::size_t>> cases;
    for (const auto size : {0u,1u,126u,127u,128u,254u,255u,256u,1024u}) cases.push_back({size});
    cases.push_back({1u,0u,126u,128u,0u,2u});
    if (!faultsOnly) {
        for (unsigned kind = 0u; kind != 3u; ++kind) for (const bool hexadecimal : {false,true}) for (const auto& sizes : cases) {
            dx_data data; (void)configure(data,kind,hexadecimal,sizes); dx_iface exporter, reader;
            for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) for (const bool binary : {false,true}) {
                if (!exporter.fileExport(path.string(),version,binary,&data,false,true))
                    return fail("generated dictionary XDATA chunk export refused kind=" + std::to_string(kind) + " hex=" + std::to_string(hexadecimal)
                        + " firstSize=" + std::to_string(sizes.front()) + " version=" + std::to_string(version) + " binary=" + std::to_string(binary));
                if ((kind == 2u && !Access::rasterDictionaryCommon(exporter))
                    || (kind != 2u && Access::generatedRootCommonCount(exporter) != (kind == 1u ? 2u : 1u))) return fail("dictionary binary chunk comparison was skipped");
                dx_data first;
                if (!reader.fileImport(path.string(),&first,false) || !check(first,kind,sizes)) return fail("generated dictionary chunk output/readback changed bytes or boundaries");
                ++cells;
                if (!exporter.fileExport(path.string(),version,!binary,&first,false,true)) return fail("actual-import dictionary chunks failed cross-encoding reexport");
                dx_data second;
                if (!reader.fileImport(path.string(),&second,false) || !check(second,kind,sizes)) return fail("actual-import chunk reexport/readback changed bytes or boundaries");
                ++reexports;
            }
        }
        if (cells != 720u || reexports != 720u) return fail("generated dictionary chunk matrix skipped a cell");
        std::cout << "Generated dictionary chunk authored cells=" << cells << " actual-import cross-encoding reexports=" << reexports << '\n';
        return true;
    }
    class Direct final : public dx_iface {
    public:
        std::function<void()> afterObjects, beforeFinalize;
        void writeObjects() override { if (afterObjects) afterObjects(); }
        bool finalizeDxfWrite() override { if (beforeFinalize) beforeFinalize(); return dx_iface::finalizeDxfWrite(); }
    };
    const auto sizes = cases.back();
    unsigned wireRetries = 0u, repartitionRetries = 0u, guardRetries = 0u, lateRetries = 0u, budgets = 0u;
    unsigned numericGuardRetries = 0u;
    for (unsigned kind = 0u; kind != 3u; ++kind) for (const bool hexadecimal : {false,true}) for (const bool binary : {false,true}) {
        dx_data data; auto* root = configure(data,kind,hexadecimal,sizes); const auto baseline = *root;
        Direct direct; direct.cData = &data; direct.currentBlock = data.mBlock;
        dxfRW codec(path.string().c_str()); direct.dxfW = &codec;
        std::map<std::uint32_t,std::uint32_t> aliases{{0xA000u,0xCu}};
        if (kind == 1u) aliases.emplace(0xA010u,0xDu);
        codec.setHandleRemap(aliases); codec.setDxfWriteRecordInventoryEnabled(true);
        if (!codec.setGeneratedDictionarySourceRecords(std::make_unique<DRW_Dictionary>(data.namedObjectDictionary),
                kind == 1u ? std::make_unique<DRW_Dictionary>(*root) : nullptr,
                kind == 2u ? std::make_unique<DRW_Dictionary>(*root) : nullptr,0u)) return fail("dictionary chunk direct plan setup failed");
        int selected = -1; unsigned fault = 0u, guard = 0u; bool applied = false, repartition = false;
        codec.setDxfObjectsWriteInspector([&](auto view) {
            if (guard == 1u) throw std::runtime_error("dictionary chunk inspector exception");
            if (guard == 2u) (void)codec.write(&direct,DRW::AC1032,binary);
            if (guard == 3u) (void)codec.setDxfObjectsWriteInspector({});
            if (guard == 4u) (void)codec.read(&direct,false);
            if (guard == 5u) codec.setDxfWriteRecordInventoryEnabled(false);
            std::string changed(view.bytes);
            if (selected >= 0 || repartition) {
                struct Span { std::size_t begin, end; std::string payload; };
                std::vector<Span> chunks;
                dx_raster_output::Cursor input(view.bytes,view.binary); dx_raster_output::Token token;
                const auto target = kind == 0u ? 0xCu : kind == 1u ? 0xDu : codec.dxfWriteImageDictionaryHandle();
                bool targetRecord = false;
                while (!input.done()) {
                    const auto begin = input.position(); if (!input.next(token)) return false;
                    if (token.code == 0) {
                        dx_raster_output::Cursor peek(view.bytes.substr(input.position()),view.binary); dx_raster_output::Token self; std::uint32_t handle = 0u;
                        targetRecord = token.text == "DICTIONARY" && peek.next(self) && self.code == 5
                            && dx_raster_output::integer(self.text,handle,16) && handle == target;
                    }
                    if (targetRecord && token.code == 1004) chunks.push_back({begin,input.position(),std::string(token.text)});
                }
                if (chunks.size() != 7u) return false;
                if (repartition) {
                    // Preserve concatenated bytes and field count, but move
                    // one byte across a source boundary: 126/127 -> 127/126.
                    const auto unit = binary ? 1u : 2u;
                    const auto a = chunks[2].payload + chunks[3].payload.substr(0u,unit);
                    const auto b = chunks[3].payload.substr(unit);
                    if (a + b != chunks[2].payload + chunks[3].payload) return false;
                    const auto encode = [&](const std::string& payload) {
                        if (!binary) return std::string("1004\n") + payload + "\n";
                        std::string result; result.push_back(static_cast<char>(1004u & 255u)); result.push_back(static_cast<char>(1004u >> 8u));
                        result.push_back(static_cast<char>(payload.size())); result += payload; return result;
                    };
                    changed.replace(chunks[2].begin,chunks[3].end - chunks[2].begin,encode(a) + encode(b)); applied = true;
                } else {
                    const auto& chunk = chunks.at(static_cast<std::size_t>(selected));
                    if (fault == 1u) changed.erase(chunk.begin,chunk.end - chunk.begin);
                    else if (fault == 2u) changed.insert(chunk.end,changed.substr(chunk.begin,chunk.end - chunk.begin));
                    else if (fault == 3u) {
                        if (binary) changed[chunk.begin] = static_cast<char>(1005u & 255u);
                        else changed.replace(chunk.begin,changed.find('\n',chunk.begin) - chunk.begin,"1005");
                    } else if (binary) {
                        if (chunk.payload.empty()) { changed[chunk.begin + 2u] = 1; changed.insert(chunk.begin + 3u,1u,'\0'); }
                        else changed[chunk.begin + 3u] ^= 1;
                    } else {
                        const auto start = changed.find('\n',chunk.begin) + 1u;
                        if (chunk.payload.empty()) changed.insert(start,"00");
                        else changed[start] = changed[start] == '0' ? '1' : '0';
                    }
                    applied = true;
                }
            }
            view.bytes = changed;
            return (kind != 2u || Access::rasterObjects(direct,view)) && Access::generatedRoots(direct,view);
        });
        if (kind == 2u) codec.setDxfEntitySectionsWriteInspector([&](const auto& view, auto section) { return Access::rasterImages(direct,view,section); });
        const auto write = [&]() { Access::resetRasterOutput(direct); return codec.write(&direct,DRW::AC1032,binary); };
        dx_iface reader;
        const auto readback = [&]() {
            dx_data result;
            return reader.fileImport(path.string(),&result,false) && check(result,kind,sizes)
                && Access::generatedRootsFinal(direct,kind == 1u ? 2u : 1u)
                && (kind != 2u || Access::rasterFinal(direct,0u));
        };
        if (!write() || !readback()) return fail("dictionary chunk direct positive/readback failed");
        const auto budget = [&](std::size_t value) { if (kind == 2u) Access::rasterOutputBudget(direct,value); else Access::generatedRootBudget(direct,value); };
        std::size_t low = 0u, high = 1024u * 1024u;
        while (low < high) { const auto middle = low + (high - low) / 2u; budget(middle); if (write()) high = middle; else low = middle + 1u; }
        budget(low ? low - 1u : 0u); const bool below = write(); budget(low);
        if (!low || below || !write() || !readback()) return fail("dictionary chunk output one-under/exact budget retry failed");
        budget(dx_iface::ImageDefinitionCaptureMaxRetainedBytes); ++budgets;
        const auto atomicFailure = [&]() {
            const std::string sentinel = "DICTIONARY_CHUNK_ATOMIC_DESTINATION";
            { std::ofstream output(path,std::ios::binary); output << sentinel; }
            const bool wrote = write(); std::ifstream input(path,std::ios::binary);
            return !wrote && std::string((std::istreambuf_iterator<char>(input)),{}) == sentinel;
        };
        if (binary) {
            const auto numeric = std::find_if(root->extData.begin(), root->extData.end(),
                [](const DRW_Variant* value) {
                    return value != nullptr && value->code() == 1070;
                });
            if (numeric == root->extData.end())
                return fail("dictionary chunk signed-short boundary fixture is missing");
            const auto index = static_cast<std::size_t>(numeric - root->extData.begin());
            DRW_Variant* const validValue = *numeric;
            *numeric = new DRW_Variant(1070, static_cast<std::int32_t>(32768));
            const bool rejected = atomicFailure();
            delete root->extData[index];
            root->extData[index] = validValue;
            if (!rejected || !write() || !readback())
                return fail("binary group-1070 overflow did not refuse atomically and retry");
            ++numericGuardRetries;
        }
        for (selected = 0; selected != 7; ++selected) for (fault = 0u; fault != 4u; ++fault) {
            applied = false; const bool failed = atomicFailure(); const auto saved = selected; selected = -1;
            if (!applied || !failed || !write() || !readback()) return fail("dictionary chunk byte/framing fault or restored-byte retry failed");
            selected = saved; ++wireRetries;
        }
        selected = -1; repartition = true; applied = false; const bool failed = atomicFailure(); repartition = false;
        if (!applied || !failed || !write() || !readback()) return fail("same-byte XDATA chunk repartition was accepted or did not retry");
        ++repartitionRetries;
        for (guard = 1u; guard != 6u; ++guard) {
            const bool refused = atomicFailure(); const auto saved = guard; guard = 0u;
            if (!refused || !write() || !readback()) return fail("dictionary chunk inspector guard/exception retry failed");
            guard = saved; ++guardRetries;
        }
        guard = 0u;
        const std::vector<std::function<void()>> mutations{
            [&]() { if (hexadecimal) (*root->extData[2]->content.s)[0] = '0'; else (*root->extData[2]->content.b)[0] ^= 1; },
            [&]() { root->extData[1]->addString(1000,"late-before"); },
            [&]() { root->extData[root->extData.size() - 2u]->addString(1005,"DEAD"); },
            [&]() { delete root->extData.back(); root->extData.pop_back(); }
        };
        for (const auto& mutation : mutations) for (const bool final : {false,true}) {
            if (final) direct.beforeFinalize = mutation; else direct.afterObjects = mutation;
            if (!atomicFailure()) return fail("dictionary chunk late source mutation was published");
            direct.beforeFinalize = {}; direct.afterObjects = {}; *root = baseline;
            if (!write() || !readback()) return fail("dictionary chunk restored source did not retry");
            ++lateRetries;
        }
        direct.dxfW = nullptr;
    }
    if (wireRetries != 336u || repartitionRetries != 12u || guardRetries != 60u || lateRetries != 96u || budgets != 12u
        || numericGuardRetries != 6u)
        return fail("dictionary chunk fault matrix skipped a control");
    std::cout << "Dictionary chunk wire retries=" << wireRetries << " same-byte repartition retries=" << repartitionRetries
              << " inspector retries=" << guardRetries << " late-source retries=" << lateRetries << " output budget controls=" << budgets << '\n';
    return true;
}
}

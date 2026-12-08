/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#include <iostream>
#include <algorithm>
#include <charconv>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include "../dx_iface.h"
#include "../dx_partial_dwg_integrity.h"
#include "intern/dwgreader.h"
#include "intern/dwg_table_model.h"
#include "../dwg_table_projection_ac1018_candidate.h"
#include "../dx_ac1024_byblock_material_wire.h"
#include "../dx_ac1024_material_eed_wire.h"
#include "../dx_ac1024_aerial_appid_wire.h"
#include "../dx_ac1024_aerial_tile_wire.h"
#include "../dx_ac1024_mechanical_tile_wire.h"
#include "../dx_ac1024_aerial_fbxasset_wire.h"
#include "../dx_ac1024_aerial_advmaterial_wire.h"
#include "../dx_ac1014_dictionaryvar_wire.h"
#include "../dx_legacy_mlinestyle_wire.h"
#include "../dx_ac1021_dictionaryvar_wire.h"
#include "../dx_ac1024_dictionaryvar_wire.h"
#include "../dx_current_tablestyle_reference.h"
#include "../dx_ac1024_mentalray_wire.h"
#include "../dx_ac1024_mleaderstyle_wire.h"
#include "../dx_ac1024_mlinestyle_wire.h"
#include "../dx_ac1024_renderglobal_wire.h"
#include "../dx_ac1024_tablestyle_wire.h"
#include "../dx_ac1024_visualstyle_wire.h"
#include "../dx_ac1027_plotstyle_wire.h"
#include "../dx_ac1027_material_wire.h"
#include "../dx_ac1027_layer_wire.h"
#include "../dx_wide_dictionary_source.h"
#include "../dx_raster_dwg_wire.h"
#include "../dx_layerstates_dwg_wire.h"
#include "../dx_mline_dictionary_source_live.h"
#include "../dx_sunstudy_dxf_profile.h"
#include "../dx_mline_layer_source_live.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "../dx_mline_ltype_source_live.h"
#include "../dx_legacy_blockref_source_relation.h"
#include "../dx_layout_associations.h"
#include "../dx_legacy_layout_wire.h"
#include "../dx_legacy_block_record_wire.h"
#include "../dx_standard_output.h"
#include "../dx_material_body.h"
#include "../dx_legacy_identity_join.h"
#include "../dx_legacy_attribute_compound_join.h"
#include "../dx_raster_output.h"
#include "../dx_symbol_output.h"
#include "../dx_symbol_name_key.h"
#include "libdwgr.h"
#include "libdxfrw.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/sabheader.h"
#include "intern/dwgreader.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfmleadercolor.h"
void dx_iface::addDxfTableSource(const DRW_Table& table,
                                const DRW_RawDxfObject& raw) {
    captureTableInput(table,&raw,false);
    observeDxfBlockDeliveryValue(static_cast<std::int32_t>(table.eType),table.handle,table.parentHandle,
                                DRW_DxfBlockCallback::TableSource,&raw,&table);
    observeDxfEntitiesTyped<DRW_Table>(table,DRW_DxfEntitiesCallback::TableSource);
    observeDxfEntitiesRaw(raw,DRW_DxfEntitiesCallback::TableSource);
    if (!cData) return;
    auto& source = cData->m_tableDxfSource;
    if (!tableSourceCaptureOpen()) { source.contextFailed = true; return; }
    std::size_t bytes = 0u, rawBytes = 0u;
    if (!estimateTypedEntityRetainedBytes(table, sizeof(DRW_Table), bytes)
        || !estimateRawDxfObjectBytes(raw, rawBytes)
        || !addAssociativeRetainedBytes(rawBytes, bytes)
        || !chargeTableSource(bytes, raw.groups.size(), 2u)) {
        source.failed = true; return;
    }
    dxfRW::DxfReadContext captureContext;
    if (!source.entitiesReadInput || !source.entitiesReadInput->getDxfReadContext(captureContext)) {
        source.contextFailed = true; return;
    }
    // The active codec context is authoritative: a callback may forward a
    // copied or altered raw record, so do not select validation by raw version.
    if (captureContext.sourceVersion == DRW::AC1018) {
        if (source.selectionWork > source.maxWork
            || raw.groups.size() > (source.maxWork - source.selectionWork) / 2u) {
            source.failed = true; return;
        }
        source.selectionWork += 2u * raw.groups.size();
        dxfRW::DxfTableSourceView view;
        if (!source.entitiesReadInput || !source.entitiesReadInput->getDxfTableSourceView(view)
            || view.phase != dxfRW::DxfTableSourceView::Phase::Source
            || view.model != &table || view.source != &raw || !currentBlock
            || view.inBlock != (currentBlock != cData->mBlock)
            || raw.m_version != captureContext.sourceVersion
            || raw.handle != table.handle || raw.parentHandle != table.parentHandle) {
            source.contextFailed = true; return;
        }
        // Authenticate selected field presence against a bounded independent
        // decode before accepting any user-overridable callback's model copy.
        std::vector<std::uint8_t> presence;
        const auto profile = table.m_hasSemanticContent && table.m_semanticContentComplete
            ? legacyTableZeroPresence(raw,table,presence) : LegacyZeroPresence::None;
        if (profile != LegacyZeroPresence::None) {
            if (profile == LegacyZeroPresence::Invalid || !table.attlist.empty() || table.seqEndEntity) {
                source.failed = true; return;
            }
            // Source-body reconstruction and scalar verification walk groups
            // repeatedly; the replay/model comparison also walks retained
            // payload. Charge a conservative aggregate before either begins.
            std::size_t additionalWork = 0u;
            if (!addAssociativeSlotBytes(raw.groups.size(),8u,additionalWork)
                || !addAssociativeSlotBytes(bytes,4u,additionalWork)
                || source.selectionWork > source.maxWork
                || additionalWork > source.maxWork - source.selectionWork) {
                source.failed = true; return;
            }
            source.selectionWork += additionalWork;
            try {
                dxfRW::DxfReadContext live;
                if (!source.entitiesReadInput->getDxfReadContext(live)
                    || live.sourceVersion != DRW::AC1018 || live.applyExtrusion
                    || live.binary == raw.hasRawValues || live.codecCodePage.size() > 128u) {
                    source.failed = true; return;
                }
                std::size_t replayBytes = 0u;
                if (source.bytes > source.maxBytes
                    || !addAssociativeSlotBytes(rawBytes,3u,replayBytes)
                    || !addAssociativeSlotBytes(bytes,2u,replayBytes)
                    || !addAssociativeSlotBytes(raw.groups.size(),sizeof(DRW_TableCellContent)+sizeof(DRW_TableCellAttribute)+sizeof(DRW_Variant)+128u,replayBytes)
                    || replayBytes > source.maxBytes - source.bytes) {
                    source.failed = true; return;
                }
                const std::size_t replayCap = source.maxBytes - source.bytes;
                std::string wire;
                if (!tableResourceSourceBody(raw,replayCap,wire) || wire.size() > replayCap - replayBytes) { source.failed = true; return; }
                dxfRW::DxfObjectsWriteView replay{};
                replay.bytes=wire;replay.version=live.sourceVersion;replay.binary=live.binary;
                replay.codePage=live.codecCodePage;replay.compatibilityProfile=live.compatibilityProfile;
                dx_standard_output::InputBuffer buffer(wire);std::istream input(&buffer);
                auto budget=std::make_shared<DxfReadRetainedBudget>(replayCap - replayBytes - wire.size());
                auto reader=dx_standard_output::readerFor(input,replay,budget);
                if (!reader || reader->getSourceVersion()!=live.sourceVersion
                    || static_cast<DRW::Version>(reader->getVersion())!=live.codecVersion
                    || reader->codePageView()!=live.codecCodePage) { source.failed = true; return; }
                reader->setDxfCodePagePolicy(live.codePagePolicy);reader->setDxfTextEncoding(live.textEncoding);
                reader->setSemanticStringMode(true);reader->setRecordBudget(raw.groups.size());
                reader->setTypedVariantNodeBudget(raw.groups.size());reader->setDecodeWorkBudget(source.maxWork - source.selectionWork);
                DRW_Table parsed;dxfTable::Decoder decoder(parsed);int code=0;
                while(buffer.position()<wire.size()) {
                    if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)) {
                        source.failed = true; return;
                    }
                }
                decoder.finish();
                if (reader->decodeWorkCount() > source.maxWork - source.selectionWork) {
                    source.failed = true; return;
                }
                source.selectionWork += reader->decodeWorkCount();
                if (budget->exceeded() || reader->recordBudgetExceeded() || reader->tokenByteBudgetExceeded()
                    || reader->inputByteBudgetExceeded() || reader->decodeWorkBudgetExceeded()
                    || reader->typedVariantNodeBudgetExceeded() || reader->recordCount()!=raw.groups.size()
                    || !sameTableBodyModel(parsed,table,live.sourceVersion)) {
                    source.failed = true; return;
                }
            } catch (...) { source.failed = true; return; }
        }
    }
    try {
        if (!source.tables.try_emplace(table.handle, table, raw).second)
            source.failed = true;
    } catch (...) { source.failed = true; }
}

void dx_iface::retainTableSourceDictionary(const DRW_Dictionary& data) {
    if (!tableSourceCaptureOpen()) return;
    auto& source = cData->m_tableDxfSource;
    if (source.selectionWork > source.maxWork
        || data.m_entries.size() > source.maxWork - source.selectionWork) {
        source.failed = true; return;
    }
    source.selectionWork += data.m_entries.size();
    const bool selected = std::any_of(data.m_entries.begin(), data.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) { return entry.m_name == "ACAD_XREC_ROUNDTRIP"; });
    if (!selected) return;
    std::size_t bytes = 0u, items = 0u;
    if (!estimateDictionaryTypedBytes(data, bytes, items)
        || !addTableSourceObjectNodeBytes(data, bytes)) { source.failed = true; return; }
    if (!chargeTableSource(bytes, 0u)) return;
    try {
        if (!source.dictionaries.emplace(data.handle, data).second) source.failed = true;
    } catch (...) { source.failed = true; }
}

void dx_iface::retainTableSourceXRecord(const DRW_XRecord& data) {
    if (!tableSourceCaptureOpen()) return;
    auto& source = cData->m_tableDxfSource;
    if (source.selectionWork > source.maxWork
        || data.m_dataEntries.size() > source.maxWork - source.selectionWork) {
        source.failed = true; return;
    }
    source.selectionWork += data.m_dataEntries.size();
    const bool selected = std::any_of(data.m_dataEntries.begin(), data.m_dataEntries.end(),
        [](const DRW_Variant& value) {
            return value.code() == 102 && value.type() == DRW_Variant::STRING
                && value.content.s && *value.content.s == "ACAD_ROUNDTRIP_2008_TABLE_ENTITY";
        });
    if (!selected) return;
    std::size_t bytes = 0u, items = 0u;
    if (!estimateXRecordTypedBytes(data, bytes, items)
        || !addTableSourceObjectNodeBytes(data, bytes)) { source.failed = true; return; }
    if (!chargeTableSource(bytes, 0u)) return;
    try {
        if (!source.xrecords.emplace(data.handle, data).second) source.failed = true;
    } catch (...) { source.failed = true; }
}

bool dx_iface::retainTableSourceRaw(const DRW_RawDxfObject& data) {
    const bool content = asciiIdentifierEquals(data.name, "TABLECONTENT")
        || asciiIdentifierEquals(data.name, "ACDBTABLECONTENT");
    const bool geometry = asciiIdentifierEquals(data.name, "TABLEGEOMETRY")
        || asciiIdentifierEquals(data.name, "ACDBTABLEGEOMETRY");
    if (content) cData->standaloneTableContentPresent = true;
    if (geometry) cData->standaloneTableGeometryPresent = true;
    if (!tableSourceCaptureOpen()) return content || geometry;
    auto& source = cData->m_tableDxfSource;
    const bool selected = content || geometry
        || (asciiIdentifierEquals(data.name, "DICTIONARY") && source.dictionaries.count(data.handle))
        || (asciiIdentifierEquals(data.name, "XRECORD") && source.xrecords.count(data.handle));
    if (!selected) return false;
    std::size_t bytes = 0u;
    if (!estimateRawDxfObjectBytes(data, bytes)) { source.failed = true; return content || geometry; }
    const bool contentProof=content && source.contents.count(data.handle)!=0u;
    if (contentProof && (!addAssociativeRetainedBytes(
            sizeof(std::vector<dxfTableContent::Reference>)+8u*sizeof(void*),bytes)
        || !addAssociativeSlotBytes(data.groups.size(),sizeof(dxfTableContent::Reference),bytes))) {
        source.failed=true; return true;
    }
    if (!chargeTableSource(bytes, data.groups.size())) return content || geometry;
    try {
        if (!source.rawObjects.emplace(data.handle, data).second) source.failed = true;
        else if (contentProof) (void)proveTableContentSource(data);
    } catch (...) { source.failed = true; }
    // Wrappers still need their established editable/output lane. Children
    // have no output lane and are retained only in this private source capture.
    return content || geometry;
}

bool dx_iface::proveTableContentSource(const DRW_RawDxfObject& raw) {
    auto& source=cData->m_tableDxfSource;
    // Reserve a conservative scalar-comparison budget and the decoder's
    // pairwise merged-range checks before reparsing or allocating companions.
    const auto cap=source.maxContentProofWork;
    if (raw.groups.size()>cap/64u) {source.failed=true;return false;}
    const auto slots=raw.groups.size()*64u;
    if (source.contentProofWork>cap-slots) {source.failed=true;return false;}
    source.contentProofWork+=slots;
    std::size_t ranges=0u, end=raw.groups.size()>=2u?raw.groups.size()-2u:0u;
    while (end>=4u && raw.groups[end-4u].code()==91 && raw.groups[end-3u].code()==92
            && raw.groups[end-2u].code()==93 && raw.groups[end-1u].code()==94) {
        ++ranges; end-=4u;
    }
    if (ranges>10000u) {source.failed=true; return false;}
    const auto pairs=ranges*(ranges-std::min(ranges,std::size_t{1}))/2u;
    if (pairs>cap-source.contentProofWork) {
        source.failed=true; return false;
    }
    source.contentProofWork+=pairs;
    if (!tableSourceRawSpellingsEqual(raw,source.maxBytes)) {
        source.contentPayloadMismatch=true; return false;
    }
    struct Roles final : dxfTableContent::ReferenceSink {
        std::vector<dxfTableContent::Reference> values;
        std::size_t cap;
        explicit Roles(std::size_t size) : cap(size) {values.reserve(size);}
        bool add(const dxfTableContent::Reference& value) override {
            if (values.size()==cap) return false;
            values.push_back(value); return true;
        }
    } roles(raw.groups.size()); // capacity/overhead precharged with raw copy
    const char* version=nullptr;
    switch (raw.m_version) {
    case DRW::AC1021:version="AC1021";break;
    case DRW::AC1024:version="AC1024";break;
    case DRW::AC1027:version="AC1027";break;
    case DRW::AC1032:version="AC1032";break;
    default:source.contentPayloadMismatch=true;return false;
    }
    std::istringstream empty;
    std::unique_ptr<dxfReader> decoder;
    if (raw.hasRawValues) decoder=std::make_unique<dxfReaderAscii>(&empty);
    else decoder=std::make_unique<dxfReaderBinary>(&empty);
    auto budget=std::make_shared<DxfReadRetainedBudget>(source.maxBytes);
    decoder->setRetainedByteBudget(budget);
    decoder->setTypedVariantNodeBudget(cap);
    decoder->setVersion(version,true);
    DRW_TableContentObject parsed;
    const bool decoded=dxfTableContent::Decoder(raw,*decoder,&roles).decode(parsed);
    const auto original=source.contents.find(raw.handle);
    if (budget->exceeded() || decoder->typedVariantNodeBudgetExceeded()) {source.failed=true; return false;}
    if (!decoded || original==source.contents.end()
        || !standardDwgCommonEqual(parsed,original->second,raw.m_version)
        || parsed.m_parseComplete!=original->second.m_parseComplete
        || parsed.m_semanticContentComplete!=original->second.m_semanticContentComplete
        || !parsed.m_dxfMetadata || !original->second.m_dxfMetadata
        || !tableSourceContentCoreEqual(parsed.m_content,original->second.m_content)
        || !tableSourceMetadataEqual(*parsed.m_dxfMetadata,*original->second.m_dxfMetadata)) {
        source.contentPayloadMismatch=true; return false;
    }
    if (!source.contentReferences.emplace(raw.handle,std::move(roles.values)).second) {
        source.contentPayloadMismatch=true; return false;
    }
    return true;
}

void dx_iface::finishTableSourceRead(bool success) noexcept {
    if (!m_tableSourceReadData) return;
    auto& data = *m_tableSourceReadData;
    auto& source = data.m_tableDxfSource;
    if(!source.tablePendingInputs.empty())source.tableInputIncomplete=true;
    source.tablePendingInputs.clear();
    if(!source.resourceOriginPending.empty())source.resourceOriginCaptureFailed=true;
    source.resourceOriginPending.clear();
    if(source.attdefPending)source.resourceProofCaptureFailed=true;
    if(source.blockSourcePending||source.blockSourceActive)source.blockSourceCaptureFailed=true;
    if(source.entitiesPending.scope)source.entitiesDeliveryCaptureFailed=true;
    source.closed = true;
    source.successful = success && data.sourceFormat == dx_source_format::DXF
        && data.dxfReadOutcome.operationSucceeded && !data.dxfReadOutcome.readThrew
        && data.dxfReadOutcome.error == DRW::BAD_NONE;
    if(source.wholeSelected) {
        const auto same=[](const auto& a,const auto& b) noexcept {return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);};
        const auto& input=source.wholeInput;const auto& outcome=data.dxfReadOutcome;
        bool valid=source.successful&&!source.wholeFailed&&source.wholePending&&source.wholeFinished
            &&input&&same(input,source.wholeInputOwner)&&input->source&&same(input->source,source.wholeSourceOwner)
            &&input->container==&data&&input->generation==data.importGeneration&&input->generation==source.generation
            &&input->containerId&&input->containerId==data.m_entitiesContainerIdentity.value
            &&input->codec==source.entitiesReadInput&&source.reader==this&&cData==&data&&input->context.captured
            &&input->source->state()==WholeSourceV2::State::ThroughEof&&input->source->version()==outcome.sourceVersion
            &&input->source->version()==data.sourceVersion&&input->source->binary()==input->context.binary
            &&input->context.sourceVersion==outcome.sourceVersion&&input->context.codecVersion==outcome.codecVersion
            &&input->context.codePagePolicy==outcome.requestedCodePagePolicy&&outcome.readReturned;
        if(!valid) {source.wholeFailed=true;source.wholeInput.reset();source.wholeInputOwner.reset();source.wholeSourceOwner.reset();}
    }
    // This private diagnostic is useful only while it still belongs to the
    // completed import. No downstream authority consumes it.
    if(source.legacyIdentityObservation) {
        const auto& input=source.legacyIdentityObservation;
        const auto sameOwner=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto& snapshot=source.legacyIdentityContextSnapshot;
        const bool context=input->context&&snapshot&&input->context->captured&&snapshot->captured
            &&std::tie(input->context->sourceVersion,input->context->codecVersion,input->context->codecCodePage,
                input->context->declaration,input->context->hasDeclaration,input->context->compatibilityProfile,
                input->context->textEncoding,input->context->codePagePolicy,input->context->applyExtrusion,input->context->binary)
              ==std::tie(snapshot->sourceVersion,snapshot->codecVersion,snapshot->codecCodePage,
                snapshot->declaration,snapshot->hasDeclaration,snapshot->compatibilityProfile,
                snapshot->textEncoding,snapshot->codePagePolicy,snapshot->applyExtrusion,snapshot->binary);
        const auto& outcome=data.dxfReadOutcome;
        const bool valid=source.successful&&!source.contextFailed&&!source.legacyIdentityCaptureFailed
            &&source.reader==this&&source.entitiesReadInput
            &&source.entitiesReadInput==source.legacyIdentityReadInput&&cData==&data
            &&source.generation==1u&&source.generation==data.importGeneration
            &&sameOwner(input,source.legacyIdentityObservationOwner)
            &&input->container==&data&&input->generation==source.generation
            &&input->containerId&&input->containerId==data.m_entitiesContainerIdentity.value
            &&input->source&&sameOwner(input->source,source.legacyIdentitySourceOwner)
            &&context&&input->source->status==DRW_DxfIdentitySource::Status::Complete
            &&input->source->eofMarker.ordinal&&input->source->version==DRW::AC1018
            &&input->source->binary==snapshot->binary&&snapshot->sourceVersion==DRW::AC1018
            &&snapshot->codecVersion==DRW::AC1015&&outcome.attempted&&outcome.readReturned
            &&outcome.sourceVersion==snapshot->sourceVersion&&outcome.codecVersion==snapshot->codecVersion
            &&outcome.requestedCodePagePolicy==snapshot->codePagePolicy
            &&source.entitiesReadInput->getSourceVersion()==snapshot->sourceVersion
            &&source.entitiesReadInput->getVersion()==snapshot->codecVersion;
        if(!valid)source.legacyIdentityCaptureFailed=true;
    }
    // Preserve the actual accepted legacy revision even if a consumer omits
    // or edits the delivered HEADER and its public version falls back.
    if(!source.successful&&source.legacyIdentityObservation)source.legacyIdentityCaptureFailed=true;
    if(!source.successful||source.legacyIdentityCaptureFailed) {
        source.legacyIdentityObservation.reset();source.legacyIdentityObservationOwner.reset();
        source.legacyIdentityContextSnapshot.reset();source.legacyIdentitySourceOwner.reset();
        source.legacyIdentityReadInput=nullptr;
        source.legacyIdentityBytes=source.legacyIdentityWork=0u;
    }
    source.version = source.successful
        ? (data.dxfReadOutcome.sourceVersion == DRW::AC1018
            ? DRW::AC1018 : data.sourceVersion)
        : DRW::UNKNOWNV;
    source.legacyIdentityReadInput = nullptr;
    source.reader = nullptr;
    source.entitiesReadInput = nullptr;
    m_tableSourceReadData = nullptr;
    if(source.successful)finishTableBodies(data);
    if(source.successful)finishEntitiesCompoundAudits(data);
    if(source.layoutPendingHandle||source.layoutPendingModel)source.layoutCaptureFailed=true;
    source.layoutPendingHandle=0u;source.layoutPendingModel=nullptr;
    if(source.successful)finishLayoutSourceAudits(data);
    if(source.successful)finishIdentitySourceAudit(data);
    if(source.successful)finishResourceOrigins(data);
    if(!source.structuralPending.empty())source.structuralCaptureFailed=true;
    source.structuralPending.clear();
    if(source.successful)finishStructuralSourceAudits(data);
    if(source.successful)finishLegacyAttdefScopeJoins(data);
    if(source.successful)finishLegacyBlockRecordXDictionaryChains(data);
    if(source.successful)finishLegacyBlockRecordAppIdJoins(data);
    if(source.successful)finishLegacyEntitiesCompoundJoins(data);
    if(!source.plotSourcePending.empty())source.plotSourceCaptureFailed=true;
    source.plotSourcePending.clear();
    if(source.successful)finishPlotStyleSources(data);
    if(!source.viewUcsPending.empty())source.viewUcsCaptureFailed=true;
    source.viewUcsPending.clear();
    if(source.successful)finishViewUcsSources(data);
    if(!source.renderingPending.empty())source.renderingCaptureFailed=true;
    source.renderingPending.clear();
    if(source.successful)finishRenderingInputs(data);
    if(source.successful)finishRenderingSources(data);
    if(source.successful)finishLayoutRoleAudit(data);
    if(source.successful)finishEntitiesRoleAudit(data);
    for(auto& item:source.blockSources) {
        auto& row=item.second;
        if(row.publishedEndpoint||row.publishedEndpointRaw||row.publishedChildren||row.publishedDelivery||row.originPending)row.originFailed=true;
        row.publishedEndpoint=nullptr;row.publishedEndpointRaw=nullptr;row.publishedChildren=nullptr;row.publishedDelivery=nullptr;row.originPending=false;
    }
    if(source.successful)finishDxfBlockOriginAudits(data);
    if(source.successful)finishBlockRoleAudit(data);
    if(source.successful)finishTableReferences(data);
    if(source.successful)finishDependencies(data);
}

void dx_iface::addTableContent(const DRW_TableContentObject& data) {
    if (!cData) return;
    cData->standaloneTableContentPresent = true;
    if (cData->tableContentCaptureFailed) return;
    if (cData->tableContentRetainedRecords
        >= kMaxAdapterTableContentRecords) {
        cData->tableContentCaptureFailed = true;
        return;
    }
    std::size_t estimatedBytes = 0u;
    if (!estimateTableContentSourceBytes(data, estimatedBytes)
        || cData->tableContentRetainedBytes
            > kMaxAdapterTableContentRetainedBytes
        || estimatedBytes > kMaxAdapterTableContentRetainedBytes
                                - cData->tableContentRetainedBytes) {
        cData->tableContentCaptureFailed = true;
        return;
    }
    try {
        cData->tableContents.push_back(data);
        ++cData->tableContentRetainedRecords;
        cData->tableContentRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->tableContentCaptureFailed = true;
        return;
    }
    if (!tableSourceCaptureOpen()) return;
    auto& source = cData->m_tableDxfSource;
    std::size_t bytes = 0u;
    if (!estimateTableContentSourceBytes(data, bytes)) { source.failed = true; return; }
    if (!chargeTableSource(bytes, 0u)) return;
    try {
        auto metadata=freezeTableSourceMetadata(data.m_dxfMetadata);
        const auto captured=source.contents.emplace(data.handle,data);
        if (!captured.second) source.failed=true;
        else captured.first->second.m_dxfMetadata=std::move(metadata);
    } catch (...) { source.failed = true; }
}

void dx_iface::addTableGeometry(const DRW_TableGeometry& data) {
    if (!cData) return;
    cData->standaloneTableGeometryPresent = true;
    if (cData->tableGeometryCaptureFailed) return;
    if (cData->tableGeometryRetainedRecords
        >= kMaxAdapterTableGeometryRecords
        || std::any_of(cData->tableGeometries.cbegin(),
                       cData->tableGeometries.cend(),
                       [&data](const DRW_TableGeometry& value) {
                           return value.handle == data.handle;
                       })) {
        cData->tableGeometryCaptureFailed = true;
        return;
    }
    std::size_t estimatedBytes = 0u;
    if (!estimateTableGeometrySourceBytes(data, estimatedBytes)
        || cData->tableGeometryRetainedBytes
            > kMaxAdapterTableGeometryRetainedBytes
        || estimatedBytes > kMaxAdapterTableGeometryRetainedBytes
                                - cData->tableGeometryRetainedBytes) {
        cData->tableGeometryCaptureFailed = true;
        return;
    }
    try {
        cData->tableGeometries.push_back(data);
        ++cData->tableGeometryRetainedRecords;
        cData->tableGeometryRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->tableGeometryCaptureFailed = true;
        return;
    }
    if (!tableSourceCaptureOpen()) return;
    auto& source = cData->m_tableDxfSource;
    std::size_t bytes = 0u;
    if (!estimateTableGeometrySourceBytes(data, bytes)) { source.failed = true; return; }
    if (!chargeTableSource(bytes, 0u)) return;
    try {
        if (!source.geometries.emplace(data.handle, data).second) source.failed = true;
    } catch (...) { source.failed = true; }
}

void dx_iface::addMotionPath(const DRW_MotionPath& data) {
    if (cData != nullptr)
        retainActionPathObject(cData, cData->motionPaths, data);
}

void dx_iface::addCurvePath(const DRW_CurvePath& data) {
    if (cData != nullptr)
        retainActionPathObject(cData, cData->curvePaths, data);
}

void dx_iface::addPointPath(const DRW_PointPath& data) {
    if (cData != nullptr)
        retainActionPathObject(cData, cData->pointPaths, data);
}

void dx_iface::addObjectPtr(const DRW_ObjectPtr& data) {
    if (cData != nullptr)
        retainActionPathObject(cData, cData->objectPtrs, data);
}

void dx_iface::addSunStudy(const DRW_SunStudy& data) {
    retainSunStudy(cData, data);
    if (!cData || cData->sourceFormat != dx_source_format::DXF || cData->sunStudyCaptureFailed)
        return;
    std::size_t bytes = 0u;
    if (!estimateSunStudyTypedRetainedBytes(data, bytes)
        || bytes > SunStudyCaptureMaxRetainedBytes - SunStudyListNodeBytes
        || cData->sunStudyRetainedBytes > SunStudyCaptureMaxRetainedBytes
        || bytes + SunStudyListNodeBytes > SunStudyCaptureMaxRetainedBytes - cData->sunStudyRetainedBytes) {
        cData->sunStudyCaptureFailed = true;
        return;
    }
    try {
        cData->m_sunStudyTypedBaselines.push_back(data);
        cData->sunStudyRetainedBytes += bytes + SunStudyListNodeBytes;
    } catch (...) { cData->sunStudyCaptureFailed = true; }
}

void dx_iface::addLightList(const DRW_LightList& data) {
    retainLightList(cData, data);
}

void dx_iface::addGeoMapImage(const DRW_GeoMapImage& data) {
    retainGeoMapImage(cData, data);
}

void dx_iface::addRenderSettings(const DRW_RenderSettings& data) {
    observeRenderingInput(&data,nullptr);
    if (cData == nullptr || cData->renderSettingsCaptureFailed)
        return;
    if (cData->renderSettingsRetainedRecords
        >= kMaxAdapterRenderSettingsRecords) {
        cData->renderSettingsCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    std::size_t valueCount = 0;
    if (!estimateRenderSettingsTypedBytes(data, estimatedBytes, valueCount)
        || cData->renderSettingsRetainedValues
            > kMaxAdapterRenderSettingsValues
        || valueCount > kMaxAdapterRenderSettingsValues
                              - cData->renderSettingsRetainedValues
        || cData->renderSettingsRetainedBytes
            > kMaxAdapterRenderSettingsRetainedBytes
        || estimatedBytes > kMaxAdapterRenderSettingsRetainedBytes
                                - cData->renderSettingsRetainedBytes) {
        cData->renderSettingsCaptureFailed = true;
        return;
    }

    try {
        cData->renderSettings.push_back(data);
        ++cData->renderSettingsRetainedRecords;
        cData->renderSettingsRetainedValues += valueCount;
        cData->renderSettingsRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->renderSettingsCaptureFailed = true;
    }
}

void dx_iface::addSortEntsTable(const DRW_SortEntsTable& data) {
    if (cData == nullptr || cData->sortEntsCaptureFailed)
        return;
    if (cData->sortEntsRetainedRecords >= kMaxAdapterSortEntsRecords) {
        cData->sortEntsCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    std::size_t entryCount = 0;
    if (!estimateSortEntsTypedBytes(data, estimatedBytes, entryCount)
        || cData->sortEntsRetainedEntries > kMaxAdapterSortEntsEntries
        || entryCount > kMaxAdapterSortEntsEntries
                            - cData->sortEntsRetainedEntries
        || cData->sortEntsRetainedBytes
            > kMaxAdapterSortEntsRetainedBytes
        || estimatedBytes > kMaxAdapterSortEntsRetainedBytes
                                - cData->sortEntsRetainedBytes) {
        cData->sortEntsCaptureFailed = true;
        return;
    }

    try {
        cData->sortEntsTables.push_back(data);
        ++cData->sortEntsRetainedRecords;
        cData->sortEntsRetainedEntries += entryCount;
        cData->sortEntsRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->sortEntsCaptureFailed = true;
    }
}

void dx_iface::addDwgSortEntsMembership(
        const DRW_DwgSortEntsMembership& data) {
    if (cData == nullptr || cData->sortEntsCaptureFailed)
        return;
    if (cData->sourceFormat != dx_source_format::DWG
        || cData->dwgSortEntsMembershipRetainedRecords
            >= kMaxAdapterDwgSortEntsReceiptRecords) {
        cData->sortEntsCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    std::size_t entryCount = 0;
    if (!estimateDwgSortEntsMembershipBytes(data, estimatedBytes,
                                             entryCount)
        || cData->dwgSortEntsMembershipRetainedEntries
            > kMaxAdapterDwgSortEntsReceiptEntries
        || entryCount > kMaxAdapterDwgSortEntsReceiptEntries
                           - cData->dwgSortEntsMembershipRetainedEntries
        || cData->dwgSortEntsMembershipRetainedBytes
            > kMaxAdapterDwgSortEntsReceiptRetainedBytes
        || estimatedBytes > kMaxAdapterDwgSortEntsReceiptRetainedBytes
                               - cData->dwgSortEntsMembershipRetainedBytes) {
        cData->sortEntsCaptureFailed = true;
        return;
    }

    try {
        cData->dwgSortEntsMemberships.push_back(data);
        ++cData->dwgSortEntsMembershipRetainedRecords;
        cData->dwgSortEntsMembershipRetainedEntries += entryCount;
        cData->dwgSortEntsMembershipRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->sortEntsCaptureFailed = true;
    }
}

void dx_iface::addGroup(const DRW_Group& data) {
    if (cData == nullptr || cData->groupCaptureFailed)
        return;
    if (cData->groupRetainedRecords >= kMaxAdapterGroupRecords
        || cData->groupRetainedMembers > kMaxAdapterGroupMembers
        || data.m_entityHandles.size()
            > kMaxAdapterGroupMembers - cData->groupRetainedMembers) {
        cData->groupCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t memberCount = 0u;
    if (!estimateGroupTypedBytes(data, estimatedBytes, memberCount)
        || cData->groupRetainedBytes > kMaxAdapterGroupRetainedBytes
        || estimatedBytes > kMaxAdapterGroupRetainedBytes
                                - cData->groupRetainedBytes) {
        cData->groupCaptureFailed = true;
        return;
    }

    try {
        cData->groups.push_back(data);
        ++cData->groupRetainedRecords;
        cData->groupRetainedMembers += memberCount;
        cData->groupRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->groupCaptureFailed = true;
    }
}

void dx_iface::addTableStyle(const DRW_TableStyle& data) {
    retainTableResource(dx_tableResourceFamily::TableStyle,data);
    observeResourceOrigin(&data,nullptr);
    if (cData == nullptr || cData->tableStylesCaptureFailed)
        return;
    if (cData->tableStylesRetainedRecords >= kMaxAdapterTableStyleRecords) {
        cData->tableStylesCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0;
    std::size_t itemCount = 0;
    if (!estimateTableStyleTypedBytes(data, estimatedBytes, itemCount)
        || cData->tableStylesRetainedItems > kMaxAdapterTableStyleItems
        || itemCount > kMaxAdapterTableStyleItems
                            - cData->tableStylesRetainedItems
        || cData->tableStylesRetainedBytes
            > kMaxAdapterTableStyleRetainedBytes
        || estimatedBytes > kMaxAdapterTableStyleRetainedBytes
                                - cData->tableStylesRetainedBytes) {
        cData->tableStylesCaptureFailed = true;
        return;
    }

    try {
        cData->tableStyles.push_back(data);
        ++cData->tableStylesRetainedRecords;
        cData->tableStylesRetainedItems += itemCount;
        cData->tableStylesRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->tableStylesCaptureFailed = true;
    }
}

void dx_iface::addCellStyleMap(const DRW_CellStyleMap& data) {
    retainTableResource(dx_tableResourceFamily::CellStyleMap,data);
    if (cData == nullptr || cData->cellStyleMapsCaptureFailed)
        return;
    const bool retainDxfBaseline =
        cData->sourceFormat == dx_source_format::DXF;
    if (cData->cellStyleMapsRetainedRecords
        >= kMaxAdapterCellStyleMapRecords) {
        cData->cellStyleMapsCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateCellStyleMapTypedBytes(data, estimatedBytes, itemCount)
        || cData->cellStyleMapsRetainedItems
            > kMaxAdapterCellStyleMapItems
        || itemCount > kMaxAdapterCellStyleMapItems
                - cData->cellStyleMapsRetainedItems
        || cData->cellStyleMapsRetainedBytes
            > kMaxAdapterCellStyleMapRetainedBytes
        || estimatedBytes > kMaxAdapterCellStyleMapRetainedBytes
                - cData->cellStyleMapsRetainedBytes) {
        cData->cellStyleMapsCaptureFailed = true;
        return;
    }

    if (retainDxfBaseline) {
        const std::size_t retainedRecords =
            cData->cellStyleMapsRetainedRecords;
        const std::size_t baselineRecords =
            cData->m_cellStyleMapDxfBaselineRetainedRecords;
        const std::size_t retainedItems =
            cData->cellStyleMapsRetainedItems;
        const std::size_t baselineItems =
            cData->m_cellStyleMapDxfBaselineRetainedItems;
        const std::size_t retainedBytes =
            cData->cellStyleMapsRetainedBytes;
        const std::size_t baselineBytes =
            cData->m_cellStyleMapDxfBaselineRetainedBytes;
        const bool recordBudgetExceeded =
            retainedRecords > kMaxAdapterCellStyleMapRecords
            || baselineRecords > kMaxAdapterCellStyleMapRecords
                    - retainedRecords
            || kMaxAdapterCellStyleMapRecords - retainedRecords
                    - baselineRecords < 2u;
        const bool itemBudgetExceeded =
            retainedItems > kMaxAdapterCellStyleMapItems
            || baselineItems > kMaxAdapterCellStyleMapItems - retainedItems
            || itemCount > (kMaxAdapterCellStyleMapItems - retainedItems
                            - baselineItems) / 2u;
        const bool byteBudgetExceeded =
            retainedBytes > kMaxAdapterCellStyleMapRetainedBytes
            || baselineBytes > kMaxAdapterCellStyleMapRetainedBytes
                    - retainedBytes
            || estimatedBytes >
                (kMaxAdapterCellStyleMapRetainedBytes - retainedBytes
                 - baselineBytes) / 2u;
        if (recordBudgetExceeded || itemBudgetExceeded
            || byteBudgetExceeded) {
            cData->cellStyleMapsCaptureFailed = true;
            cData->m_cellStyleMapDxfBaselineCaptureFailed = true;
            return;
        }
    }

    bool typedRecordPushed = false;
    try {
        cData->cellStyleMaps.push_back(data);
        typedRecordPushed = true;
        if (retainDxfBaseline)
            cData->m_cellStyleMapDxfBaselines.push_back(data);
    } catch (...) {
        cData->cellStyleMapsCaptureFailed = true;
        if (retainDxfBaseline)
            cData->m_cellStyleMapDxfBaselineCaptureFailed = true;
        if (typedRecordPushed)
            cData->cellStyleMaps.pop_back();
        return;
    }
    ++cData->cellStyleMapsRetainedRecords;
    cData->cellStyleMapsRetainedItems += itemCount;
    cData->cellStyleMapsRetainedBytes += estimatedBytes;
    if (retainDxfBaseline) {
        ++cData->m_cellStyleMapDxfBaselineRetainedRecords;
        cData->m_cellStyleMapDxfBaselineRetainedItems += itemCount;
        cData->m_cellStyleMapDxfBaselineRetainedBytes += estimatedBytes;
    }
}

void dx_iface::addDetailViewStyle(const DRW_DetailViewStyle& data) {
    if (cData == nullptr)
        return;
    retainModelDocViewStyleTyped(cData, cData->detailViewStyles, data,
        [](const DRW_DetailViewStyle& value, std::size_t& retainedBytes,
           std::size_t& itemCount) {
            return estimateModelDocViewStyleTypedBytes(
                value, retainedBytes, itemCount);
        });
}

void dx_iface::addSectionViewStyle(const DRW_SectionViewStyle& data) {
    if (cData == nullptr)
        return;
    retainModelDocViewStyleTyped(cData, cData->sectionViewStyles, data,
        [](const DRW_SectionViewStyle& value, std::size_t& retainedBytes,
           std::size_t& itemCount) {
            return estimateModelDocViewStyleTypedBytes(
                value, retainedBytes, itemCount);
        });
}

void dx_iface::addMLineStyle(const DRW_MLineStyle& data) {
    if (cData == nullptr || cData->mLineStyleCaptureFailed
        || cData->namedResourceTypedCaptureFailed
        || cData->namedResourceTypedResourceLimitExceeded)
        return;
    dx_namedResourceImportReceipt& receipt = cData->namedResourceImport;
    if (cData->sourceFormat == dx_source_format::DXF
        && cData->importGeneration != 0u
        && receipt.generation != cData->importGeneration) {
        cData->mLineStyleCaptureFailed = true;
        failNamedResourceTypedCapture(*cData, false);
        return;
    }
    if (cData->mLineStyleRetainedRecords
            >= kMaxAdapterMLineStyleRecords) {
        cData->mLineStyleCaptureFailed = true;
        failNamedResourceTypedCapture(*cData, true);
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateMLineStyleTypedBytes(data, estimatedBytes, itemCount)
        || cData->mLineStyleRetainedItems > kMaxAdapterMLineStyleItems
        || itemCount > kMaxAdapterMLineStyleItems
                            - cData->mLineStyleRetainedItems
        || cData->mLineStyleRetainedBytes
            > kMaxAdapterMLineStyleRetainedBytes
        || estimatedBytes > kMaxAdapterMLineStyleRetainedBytes
                                - cData->mLineStyleRetainedBytes) {
        cData->mLineStyleCaptureFailed = true;
        failNamedResourceTypedCapture(*cData, true);
        return;
    }
    if (!admitNamedResourceTypedCopy(*cData, estimatedBytes)) {
        cData->mLineStyleCaptureFailed = true;
        return;
    }

    try {
        cData->mLineStyles.push_back(data);
    } catch (...) {
        cData->mLineStyleCaptureFailed = true;
        failNamedResourceTypedCapture(*cData, false);
        return;
    }
    ++cData->mLineStyleRetainedRecords;
    cData->mLineStyleRetainedItems += itemCount;
    cData->mLineStyleRetainedBytes += estimatedBytes;
    ++cData->namedResourceTypedRetainedRecords;
    cData->namedResourceTypedRetainedBytes += estimatedBytes;
}

void dx_iface::addMLeaderStyle(const DRW_MLeaderStyle* data) {
    if (cData == nullptr || data == nullptr)
        return;
    retainNamedResourceTyped(cData, cData->mLeaderStyles, *data,
        [](const DRW_MLeaderStyle& value, std::size_t& retainedBytes) {
            return estimateNamedResourceTypedBytes(value, retainedBytes);
        });
}

void dx_iface::addScale(const DRW_Scale& data) {
    if (cData == nullptr)
        return;
    retainNamedResourceTyped(cData, cData->scales, data,
        [](const DRW_Scale& value, std::size_t& retainedBytes) {
            return estimateNamedResourceTypedBytes(value, retainedBytes);
        });
}

void dx_iface::addDictionaryVar(const DRW_DictionaryVar& data) {
    if (cData == nullptr)
        return;
    retainNamedResourceTyped(cData, cData->dictionaryVars, data,
        [](const DRW_DictionaryVar& value, std::size_t& retainedBytes) {
            return estimateNamedResourceTypedBytes(value, retainedBytes);
        });
}

void dx_iface::addDictionaryWithDefault(
        const DRW_DictionaryWithDefault& data) {
    observePlotStyleSource(&data,nullptr);
    retainDictionaryDefaultTyped(cData, cData->dictionaryWithDefaults, data,
        [](const DRW_DictionaryWithDefault& value,
           std::size_t& retainedBytes, std::size_t& itemCount) {
            return estimateDictionaryWithDefaultTypedBytes(
                value, retainedBytes, itemCount);
        });
}

void dx_iface::addAcDbPlaceholder(const DRW_AcDbPlaceholder& data) {
    retainDictionaryDefaultTyped(cData, cData->placeholders, data,
        [](const DRW_AcDbPlaceholder& value, std::size_t& retainedBytes,
           std::size_t& itemCount) {
            return estimateAcDbPlaceholderTypedBytes(
                value, retainedBytes, itemCount);
        });
}

void dx_iface::addDataLink(const DRW_DataLink& data) {
    retainTableResource(dx_tableResourceFamily::DataLink,data);
    observeResourceOrigin(&data,nullptr);
    if (cData == nullptr || cData->dataLinkCaptureFailed)
        return;
    if (cData->dataLinkRetainedRecords >= kMaxAdapterDataLinkRecords) {
        cData->dataLinkCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateDataLinkTypedBytes(data, estimatedBytes, itemCount)
        || cData->dataLinkRetainedItems > kMaxAdapterDataLinkItems
        || itemCount > kMaxAdapterDataLinkItems
                            - cData->dataLinkRetainedItems
        || cData->dataLinkRetainedBytes
            > kMaxAdapterDataLinkRetainedBytes
        || estimatedBytes > kMaxAdapterDataLinkRetainedBytes
                                - cData->dataLinkRetainedBytes) {
        cData->dataLinkCaptureFailed = true;
        return;
    }

    try {
        cData->dataLinks.push_back(data);
        ++cData->dataLinkRetainedRecords;
        cData->dataLinkRetainedItems += itemCount;
        cData->dataLinkRetainedBytes += estimatedBytes;
    } catch (...) {
        cData->dataLinkCaptureFailed = true;
    }
}

void dx_iface::addPointCloudDef(const DRW_PointCloudDef& data) {
    observeResourceOrigin(&data, nullptr);
    if (cData == nullptr)
        return;
    if (cData->sourceFormat == dx_source_format::DXF) {
        DRW_PointCloudDef normalized(data);
        if (normalizePointCloudDefinitionReactors(normalized)) {
            retainPointCloudObjectTyped(
                cData, cData->pointCloudDefinitions, normalized,
                estimatePointCloudDefinitionBytes);
            return;
        }
    }
    retainPointCloudObjectTyped(cData, cData->pointCloudDefinitions, data,
                                estimatePointCloudDefinitionBytes);
}

void dx_iface::addDxfPointCloudDefinitionSource(
        const DRW_PointCloudDef& data, const DRW_RawDxfObject& raw,
        DRW_DxfObjectPhysicalSource::Status status,
        std::shared_ptr<const DRW_DxfObjectPhysicalSource> physical) {
    if (cData == nullptr)
        return;
    auto& sources = cData->m_pointCloudDefinitionSources;
    if (cData->m_pointCloudDefinitionSourceCaptureFailed)
        return;
    const auto fail = [this]() {
        cData->m_pointCloudDefinitionSourceCaptureFailed = true;
    };
    if (!tableSourceCaptureOpen()
        || cData->sourceFormat != dx_source_format::DXF
        || sources.size() >= kMaxAdapterPointCloudObjectRecords
        || cData->pointCloudDefinitions.empty()
        || sources.size() + 1u != cData->pointCloudDefinitions.size()) {
        fail();
        return;
    }

    DRW_PointCloudDef normalized(data);
    const bool normalizedReactors =
        normalizePointCloudDefinitionReactors(normalized);
    const DRW_PointCloudDef& retained = cData->pointCloudDefinitions.back();
    const bool typedMatched = normalizedReactors
        && pointCloudDefinitionModelEqual(
            retained, normalized, cData->sourceVersion);
    const bool physicalMatched = physical != nullptr
        && status == DRW_DxfObjectPhysicalSource::Status::Complete
        && physical->status == DRW_DxfObjectPhysicalSource::Status::Complete
        // sourceVersion is finalized only after dxfRW::read() returns; this
        // callback runs while OBJECTS records are parsed. Bind the raw
        // carrier to its physical spans here and compare revisions with the
        // completed import during output preflight.
        && pointCloudRawDxfObjectMatchesPhysical(raw, *physical);

    std::size_t typedBytes = 0u, typedItems = 0u, rawBytes = 0u;
    std::size_t sourceBytes =
        sizeof(dx_data::PointCloudDefinitionSourceInput);
    if (!estimatePointCloudDefinitionBytes(normalized, typedBytes, typedItems)
        || !estimateRawDxfObjectListNodeBytes(raw, rawBytes)
        || typedBytes > kMaxAdapterPointCloudObjectRetainedBytes
        || rawBytes > kMaxAdapterPointCloudObjectRetainedBytes - typedBytes
        || !addAssociativeRetainedBytes(typedBytes + rawBytes, sourceBytes)
        || sourceBytes > kMaxAdapterPointCloudObjectRetainedBytes
        || cData->m_pointCloudDefinitionSourceRetainedBytes
            > kMaxAdapterPointCloudObjectRetainedBytes - sourceBytes) {
        fail();
        return;
    }
    try {
        dx_data::PointCloudDefinitionSourceInput input;
        input.container = cData;
        input.generation = cData->importGeneration;
        input.containerId = cData->m_entitiesContainerIdentity.value;
        input.typed = normalizedReactors ? normalized : data;
        input.raw = raw;
        input.physical = std::move(physical);
        input.physicalOwner = input.physical;
        input.physicalStatus = status;
        input.physicalCarrierMatched = physicalMatched;
        input.typedCallbackMatched = typedMatched;
        sources.push_back(std::move(input));
        cData->m_pointCloudDefinitionSourceRetainedBytes +=
            sourceBytes;
    } catch (...) {
        fail();
    }
}

void dx_iface::addNavisworksModelDef(
        const DRW_NavisworksModelDef& data) {
    observeResourceOrigin(&data, nullptr);
    if (cData == nullptr)
        return;
    retainPointCloudObjectTyped(cData, cData->navisworksModelDefinitions,
                                data, estimateNavisworksDefinitionBytes);
}

void dx_iface::addPointCloudColorMap(
        const DRW_PointCloudColorMap& data) {
    observeResourceOrigin(&data, nullptr);
    if (cData == nullptr)
        return;
    retainPointCloudObjectTyped(cData, cData->pointCloudColorMaps, data,
                                estimatePointCloudColorMapBytes);
}

void dx_iface::addDictionary(const DRW_Dictionary& data) {
    retainTableResource(dx_tableResourceFamily::Dictionary,data);
    observeStructuralSource(data,false);
    retainTableSourceDictionary(data);
    retainDictionaryTyped(cData, data, 2u * sizeof(void*), [this, &data]() {
        cData->dictionaries.push_back(data);
    });
}

void dx_iface::addDxfClassSource(const DRW_Class& value, bool known) noexcept {
    if (!cData || typeid(*this)!=typeid(dx_iface) || !tableSourceCaptureOpen()) return;
    auto& source=cData->m_tableDxfSource;
    if (++source.repeatClassCount>3u) { source.repeatClassValid=false; return; }
    const char* records[]={"MATERIAL","ACDBDICTIONARYWDFLT","ACDBPLACEHOLDER"};
    const int counts[]={3,1,1};
    unsigned index=3u;
    for(unsigned i=0u;i<3u;++i) if(value.recName==records[i]) index=i;
    if(index==3u || source.repeatClassSeen[index]) {source.repeatClassValid=false;return;}
    source.repeatClassSeen[index]=true;
    const char* names[]={"AcDbMaterial","AcDbDictionaryWithDefault","AcDbPlaceHolder"};
    const int flags[]={1153,0,0};
    if(!known || value.className!=names[index] || value.appName!="ObjectDBX Classes"
       || value.proxyFlag!=flags[index] || value.entityFlag!=0
       || value.wasaProxyFlag!=0 || value.instanceCount!=counts[index]) source.repeatClassValid=false;
}

void dx_iface::addDxfClassShape(const DRW_Class& value, bool known, InstanceCountShape countShape) noexcept {
    if (!cData || typeid(*this)!=typeid(dx_iface) || !tableSourceCaptureOpen()) return;
    auto& source=cData->m_tableDxfSource;
    dxfRW::DxfReadContext live;
    if(!source.entitiesReadInput || !source.entitiesReadInput->getDxfReadContext(live)) {
        source.legacyPlotClassValid=false;return;
    }
    const bool modern=live.sourceVersion>=DRW::AC1021 && live.sourceVersion<=DRW::AC1032;
    if(live.sourceVersion!=DRW::AC1015 && !(live.sourceVersion==DRW::AC1018 && legacyPlotAc1018Enabled()) && !modern)return;
    if(modern && (m_legacyIdentityObservationEnabled || m_wholeEnabled))return;
    if(live.codecVersion!=(modern?DRW::AC1021:DRW::AC1015) || ++source.legacyPlotClassCount>2u) {
        source.legacyPlotClassValid=false;return;
    }
    const char* records[]={"ACDBDICTIONARYWDFLT","ACDBPLACEHOLDER"};
    const char* names[]={"AcDbDictionaryWithDefault","AcDbPlaceHolder"};
    unsigned index=2u;
    for(unsigned i=0u;i<2u;++i)if(value.recName==records[i])index=i;
    if(value.recName=="DICTIONARYWDFLT")index=0u;
    if(index==2u || source.legacyPlotClassSeen[index]) {source.legacyPlotClassValid=false;return;}
    source.legacyPlotClassSeen[index]=true;
    if(index==0u)source.legacyPlotClassDictionaryAlias=value.recName=="DICTIONARYWDFLT";
    if(!known || countShape!=(live.sourceVersion==DRW::AC1015?InstanceCountShape::Absent:InstanceCountShape::Present) || value.className!=names[index] || value.appName!="ObjectDBX Classes"
        || value.proxyFlag!=0 || value.instanceCount!=(live.sourceVersion==DRW::AC1015?0:1) || value.wasaProxyFlag!=0 || value.entityFlag!=0)
        source.legacyPlotClassValid=false;
}

void dx_iface::addDxfClass(const DRW_Class& data) {
    retainDxfClassTyped(cData, data);
}

namespace {
using ClassEvidenceState = dx_class_evidence::State;
bool classEvidenceAdd(std::size_t addition, std::size_t& bytes) noexcept {
    if (bytes > DRW::kMaxDwgClassSourceBytes || addition > DRW::kMaxDwgClassSourceBytes - bytes) return false;
    bytes += addition;
    return true;
}
bool classEvidenceFits(std::size_t retained, std::size_t addition, std::size_t cap) noexcept {
    return retained <= cap && addition <= cap - retained;
}
bool classEvidenceRowsBytes(std::size_t rows, std::size_t text, std::size_t& bytes) noexcept {
    bytes = sizeof(dx_class_evidence::Rows) + 4u * sizeof(void*);
    return rows <= DRW::kMaxDwgClassSourceBytes / sizeof(dx_class_evidence::Row)
        && classEvidenceAdd(rows * sizeof(dx_class_evidence::Row), bytes) && classEvidenceAdd(text, bytes);
}
}

bool dx_data::hasUnchangedDwgClassEvidence() const noexcept {
    if (m_classEvidenceFallback) return false;
    const auto found = m_classEvidenceImports.find(m_classEvidenceGeneration);
    if (found == m_classEvidenceImports.end()) return false;
    const auto& frame = found->second;
    return frame.closed && frame.rows && frame.result.state == ClassEvidenceState::Joined
        && frame.result.attempt == m_classEvidenceAttempt && frame.result.generation == importGeneration
        && sourceFormat == dx_source_format::DWG && sourceVersion == frame.result.version
        && dwgReadOutcome.attempted && dwgReadOutcome.operationSucceeded && dwgReadOutcome.error == DRW::BAD_NONE
        && dwgReadOutcome.sourceVersion == frame.result.version
        && dwgReadOutcome.sourceCodePageId == frame.codePage
        && dwgReadOutcome.sourceCodePageFieldPresent == frame.codePagePresent
        && dwgReadOutcome.sourceCodePageRecognized == frame.codePageRecognized
        && dx_class_evidence::matches(*frame.rows, dwgClassCoverage);
}

void dx_iface::rejectDwgClassEvidence(dx_data& data, ClassEvidenceState reason) noexcept {
    auto* result = &data.m_classEvidenceFailure;
    const auto found = data.m_classEvidenceImports.find(data.m_classEvidenceGeneration);
    if (!data.m_classEvidenceFallback && found != data.m_classEvidenceImports.end()
        && found->second.result.attempt == data.m_classEvidenceAttempt)
        result = &found->second.result;
    if (result->state == ClassEvidenceState::Pending || result->state == ClassEvidenceState::Joined
        || result->state == ClassEvidenceState::NoAttempt || result->state == ClassEvidenceState::NotDwg)
        result->state = reason;
}

dx_data::ClassEvidenceImport* dx_iface::activeDwgClassEvidence() noexcept {
    if (m_classEvidenceReadData == nullptr) {
        if (cData != nullptr) rejectDwgClassEvidence(*cData, ClassEvidenceState::LateCallback);
        return nullptr;
    }
    auto& data = *m_classEvidenceReadData;
    if (cData != &data || data.m_classEvidenceOwner != this
        || data.m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || data.importGeneration != data.m_classEvidenceGeneration || data.sourceFormat != dx_source_format::DWG) {
        rejectDwgClassEvidence(data, ClassEvidenceState::ContextMismatch);
        return nullptr;
    }
    if (data.m_classEvidenceFallback) return nullptr;
    const auto found = data.m_classEvidenceImports.find(data.m_classEvidenceGeneration);
    if (found == data.m_classEvidenceImports.end() || found->second.closed
        || found->second.result.attempt != m_classEvidenceReadAttempt) {
        rejectDwgClassEvidence(data, ClassEvidenceState::ContextMismatch);
        return nullptr;
    }
    return found->second.result.state == ClassEvidenceState::Pending ? &found->second : nullptr;
}

void dx_iface::beginDwgClassEvidenceRead(dx_data& data) noexcept {
    m_classEvidenceReadData = &data;
    m_classEvidenceReadAttempt = data.m_classEvidenceAttempt;
    data.m_classEvidenceOwner = this;
    data.m_legacyFrameTypeCensus.begin(data.importGeneration,
                                       m_classEvidenceReadAttempt);
    beginRasterDwgNamesRead(data);
    if (data.m_classEvidenceFailure.state == ClassEvidenceState::ContextMismatch) return;
    data.m_classEvidenceFailure.state = ClassEvidenceState::Pending;
    const auto base = sizeof(dx_data::ClassEvidenceImport) + 6u * sizeof(void*);
    if (data.m_classEvidenceImports.size() >= data.m_classEvidenceCountLimit
        || !classEvidenceFits(data.m_classEvidenceBytes, base, data.m_classEvidenceByteLimit)) {
        data.m_classEvidenceFailure.state = ClassEvidenceState::TooLarge; return;
    }
    try {
        const auto inserted = data.m_classEvidenceImports.emplace(data.m_classEvidenceGeneration, dx_data::ClassEvidenceImport{});
        if (!inserted.second) {
            data.m_classEvidenceFailure.state = ClassEvidenceState::ContextMismatch; return;
        }
        auto& frame = inserted.first->second;
        frame.result = data.m_classEvidenceFailure;
        frame.retainedBytes = base;
        data.m_classEvidenceBytes += base;
        data.m_classEvidenceFallback = false;
    } catch (...) { data.m_classEvidenceFailure.state = ClassEvidenceState::CaptureFailed; }
}

void dx_iface::retainDwgClassEvidenceRows(const DRW_DwgClassCoverageReport& report) noexcept {
    auto* frame = activeDwgClassEvidence();
    if (frame == nullptr) return;
    auto& data = *m_classEvidenceReadData;
    if (frame->rowsSeen) { rejectDwgClassEvidence(data, ClassEvidenceState::CaptureFailed); return; }
    frame->rowsSeen = true;
    std::size_t textBytes = 0u, bytes = 0u;
    if (report.m_entries.size() > 65036u) { rejectDwgClassEvidence(data, ClassEvidenceState::TooLarge); return; }
    for (const auto& row : report.m_entries)
        if (!classEvidenceAdd(row.m_appName.size(), textBytes) || !classEvidenceAdd(row.m_className.size(), textBytes)
            || !classEvidenceAdd(row.m_recordName.size(), textBytes)) {
            rejectDwgClassEvidence(data, ClassEvidenceState::TooLarge); return;
        }
    if (!classEvidenceRowsBytes(report.m_entries.size(), textBytes, bytes)
        || !classEvidenceFits(data.m_classEvidenceBytes, bytes, data.m_classEvidenceByteLimit)) {
        rejectDwgClassEvidence(data, ClassEvidenceState::TooLarge); return;
    }
    try {
        auto frozen = std::make_shared<dx_class_evidence::Rows>();
        frozen->status = report.m_status; frozen->complete = report.m_complete;
        frozen->entries.resize(report.m_entries.size()); frozen->text.resize(textBytes);
        std::size_t at = 0u;
        for (std::size_t n = 0; n < report.m_entries.size(); ++n) {
            const auto& input = report.m_entries[n];
            auto& output = frozen->entries[n]; output = dx_class_evidence::fields(input);
            const std::array<const std::string*, 3> names{{&input.m_appName, &input.m_className, &input.m_recordName}};
            for (unsigned index = 0u; index < names.size(); ++index) {
                const auto& name = *names[index];
                output.names[index] = {at, name.size()};
                if (!name.empty())
                    std::copy(name.begin(), name.end(), frozen->text.begin() + static_cast<std::ptrdiff_t>(at));
                at += name.size();
            }
        }
        if (!classEvidenceRowsBytes(frozen->entries.capacity(), frozen->text.capacity(), bytes)
            || !classEvidenceFits(data.m_classEvidenceBytes, bytes, data.m_classEvidenceByteLimit)) {
            rejectDwgClassEvidence(data, ClassEvidenceState::TooLarge); return;
        }
        dx_class_evidence::indexRasterRoles(*frozen);
        if (frame->result.state != ClassEvidenceState::Pending) return;
        frame->rows = std::move(frozen); frame->retainedBytes += bytes; data.m_classEvidenceBytes += bytes;
    } catch (...) { rejectDwgClassEvidence(data, ClassEvidenceState::CaptureFailed); }
}

void dx_iface::retainDwgClassEvidenceSource(const DRW_DwgClassSourceReport& source) noexcept {
    auto* frame = activeDwgClassEvidence();
    if (frame == nullptr) return;
    auto& data = *m_classEvidenceReadData;
    if (frame->sourceSeen) { rejectDwgClassEvidence(data, ClassEvidenceState::CaptureFailed); return; }
    frame->sourceSeen = true;
    const bool captured = source.m_status == DRW_DwgClassSourceStatus::Captured;
    if (static_cast<unsigned>(source.m_status) > static_cast<unsigned>(DRW_DwgClassSourceStatus::DeliveryFailed)
        || (!captured && source.m_bytes)
        || (captured && (!source.m_bytes || source.m_byteCount == 0u || source.m_byteCount != source.m_bytes->size()
            || source.m_sectionDescriptorId < 0 || source.m_declaredSectionSize == 0u
            || source.m_declaredSectionSize > source.m_byteCount
            || (source.m_offsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
                && source.m_offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
            || (source.m_offsetSpace == DRW_DwgFrameOffsetSpace::DecodedBuffer && source.m_baseByteOffset != 0u)
            || (source.m_offsetSpace == DRW_DwgFrameOffsetSpace::PhysicalFile && source.m_declaredSectionSize != source.m_byteCount)
            || source.m_baseByteOffset > (std::numeric_limits<std::uint64_t>::max)() - source.m_byteCount))) {
        rejectDwgClassEvidence(data, ClassEvidenceState::CaptureFailed); return;
    }
    std::size_t bytes = 0u;
    if (captured && (!classEvidenceAdd(sizeof(std::vector<std::uint8_t>) + 4u * sizeof(void*), bytes)
        || !classEvidenceAdd(source.m_bytes->capacity(), bytes)
        || !classEvidenceFits(data.m_classEvidenceBytes, bytes, data.m_classEvidenceByteLimit))) {
        rejectDwgClassEvidence(data, ClassEvidenceState::TooLarge); return;
    }
    frame->source = source; frame->retainedBytes += bytes; data.m_classEvidenceBytes += bytes;
}

void dx_iface::finishDwgClassEvidenceRead(bool success, DRW::Version version, std::uint16_t page,
                                        bool present, bool recognized) noexcept {
    if (m_classEvidenceReadData == nullptr) return;
    auto& data = *m_classEvidenceReadData;
    finishRasterDwgNamesRead(success, version, page, present, recognized);
    auto* frame = activeDwgClassEvidence();
    if (frame != nullptr) {
        frame->codePage = page; frame->codePagePresent = present; frame->codePageRecognized = recognized;
        if (!success || version == DRW::UNKNOWNV) frame->result.state = ClassEvidenceState::ReadFailed;
        else if (!frame->rowsSeen || !frame->rows) frame->result.state = ClassEvidenceState::MissingRows;
        else if (!frame->sourceSeen) frame->result.state = ClassEvidenceState::MissingSource;
        else if (frame->source.m_status != DRW_DwgClassSourceStatus::Captured)
            frame->result.state = ClassEvidenceState::SourceUnavailable;
        else if (frame->source.m_version != version || frame->source.m_codePageId != page
            || frame->source.m_codePagePresent != present || frame->source.m_codePageRecognized != recognized)
            frame->result.state = ClassEvidenceState::ContextMismatch;
        else frame->result = dx_class_evidence::observe(frame->source, *frame->rows);
        frame->result.version = version; frame->result.attempt = m_classEvidenceReadAttempt;
        frame->result.generation = data.m_classEvidenceGeneration;
    }
    const auto found = data.m_classEvidenceImports.find(data.m_classEvidenceGeneration);
    if (!data.m_classEvidenceFallback && found != data.m_classEvidenceImports.end()
        && found->second.result.attempt == m_classEvidenceReadAttempt) {
        auto& value = found->second;
        value.closed = true;
        if (value.result.state != ClassEvidenceState::Joined) {
            data.m_classEvidenceFailure = value.result;
            data.m_classEvidenceBytes -= value.retainedBytes;
            data.m_classEvidenceImports.erase(found);
            data.m_classEvidenceFallback = true;
        }
    }
    data.m_classEvidenceOwner = nullptr;
    m_classEvidenceReadData = nullptr; m_classEvidenceReadAttempt = 0u;
}

void dx_iface::abortDwgClassEvidenceRead() noexcept {
    if (m_classEvidenceReadData == nullptr) return;
    rejectDwgClassEvidence(*m_classEvidenceReadData, ClassEvidenceState::ReadFailed);
    finishDwgClassEvidenceRead(false, DRW::UNKNOWNV, 0u, false, false);
}

void dx_iface::addDwgClassCoverageReport(const DRW_DwgClassCoverageReport& data) {
    retainDwgClassEvidenceRows(data);
    if (cData != nullptr) cData->dwgClassCoverage = data;
}

void dx_iface::addDwgClassSourceReport(const DRW_DwgClassSourceReport& data) noexcept {
    retainDwgClassEvidenceSource(data);
    if (cData == nullptr) return;
    const auto fail = [&](DRW_DwgClassSourceStatus status) noexcept {
        cData->m_classSourceFailure = {};
        cData->m_classSourceFailure.m_version = data.m_version;
        cData->m_classSourceFailure.m_status = status;
        cData->m_classSourceFailureGeneration = cData->importGeneration;
    };
    if (cData->importGeneration == 0u || cData->sourceFormat != dx_source_format::DWG
        || !cData->dwgReadOutcome.attempted
        || cData->m_classSourceFailureGeneration == cData->importGeneration
        || cData->m_classSourceReports.count(cData->importGeneration) != 0u) {
        fail(DRW_DwgClassSourceStatus::CaptureFailed);
        return;
    }
    const bool captured = data.m_status == DRW_DwgClassSourceStatus::Captured;
    if (static_cast<unsigned>(data.m_status)
            > static_cast<unsigned>(DRW_DwgClassSourceStatus::DeliveryFailed)
        || (!captured && data.m_bytes)
        || (captured && (!data.m_bytes || data.m_byteCount == 0u
            || data.m_bytes->size() != data.m_byteCount || data.m_sectionDescriptorId < 0
            || data.m_declaredSectionSize == 0u
            || (data.m_offsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
                && data.m_offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
            || (data.m_offsetSpace == DRW_DwgFrameOffsetSpace::DecodedBuffer && data.m_baseByteOffset != 0u)
            || data.m_baseByteOffset > (std::numeric_limits<std::uint64_t>::max)() - data.m_byteCount))) {
        fail(DRW_DwgClassSourceStatus::CaptureFailed);
        return;
    }
    std::size_t bytes = sizeof(DRW_DwgClassSourceReport) + 6u * sizeof(void*);
    if ((captured && (!addAssociativeRetainedBytes(sizeof(std::vector<std::uint8_t>)
                + 4u * sizeof(void*), bytes)
            || !addAssociativeRetainedBytes(data.m_bytes->capacity(), bytes)))
        || cData->m_classSourceReports.size() >= cData->m_classSourceReportLimit
        || cData->m_classSourceRetainedBytes > cData->m_classSourceByteLimit
        || bytes > cData->m_classSourceByteLimit - cData->m_classSourceRetainedBytes) {
        fail(DRW_DwgClassSourceStatus::TooLarge);
        return;
    }
    try {
        cData->m_classSourceReports.emplace(cData->importGeneration, data);
        cData->m_classSourceRetainedBytes += bytes;
    } catch (...) {
        fail(DRW_DwgClassSourceStatus::CaptureFailed);
    }
}

void dx_iface::addVport(const DRW_Vport& data) {
    if (cData == nullptr)
        return;
    retainBasicTableTyped(cData, cData->VPorts, data,
        estimateVportTypedBytes);
}

void dx_iface::addView(const DRW_View& data) {
    observeViewUcsSource(&data,nullptr);
    if (cData == nullptr)
        return;
    retainBasicTableTyped(cData, cData->views, data, estimateViewTypedBytes);
}

void dx_iface::addUCS(const DRW_UCS& data) {
    observeViewUcsSource(&data,nullptr);
    if (cData == nullptr)
        return;
    retainBasicTableTyped(cData, cData->ucsList, data, estimateUcsTypedBytes);
}

void dx_iface::addAppId(const DRW_AppId& data) {
    retainTableResource(dx_tableResourceFamily::AppId,data);
    observeResourceOrigin(&data,nullptr);
    if (cData == nullptr)
        return;
    const auto previousSize = cData->appIds.size();
    retainBasicTableTyped(cData, cData->appIds, data,
        estimateAppIdTypedBytes);
    if (cData->appIds.size() == previousSize + 1u)
        retainStandardDwgAppIdSource(data);
    if (cData->appIds.size() == previousSize + 1u)
        retainRasterDwgName(data.handle, data.name, data.dwgNameSource(), false);
}

void dx_iface::addLayer(const DRW_Layer& data) {
    retainTableResource(dx_tableResourceFamily::Layer,data);
    observeResourceOrigin(&data,nullptr);
    if (cData == nullptr)
        return;
    const auto previousSize = cData->layers.size();
    retainBasicTableTyped(cData, cData->layers, data, estimateLayerTypedBytes);
    if (cData->layers.size() == previousSize + 1u)
        retainStandardDwgLayerSource(data);
    if (cData->layers.size() == previousSize + 1u)
        retainRasterDwgName(data.handle, data.name, data.dwgNameSource(), true);
}

void dx_iface::addLType(const DRW_LType& data) {
    retainTableResource(dx_tableResourceFamily::LineType,data);
    observeResourceOrigin(&data,nullptr);
    if (cData == nullptr)
        return;
    retainBasicTableTyped(cData, cData->lineTypes, data,
        estimateLTypeTypedBytes);
}

void dx_iface::addLayout(const DRW_Layout& data) {
    if (cData == nullptr)
        return;
    pairLayoutSource(data);
    retainBasicTableTyped(cData, cData->layouts, data, estimateLayoutTypedBytes);
}

// Classifies only the authenticated original source. This is not an export
// preflight: mutable live objects, actual output and geometry are not checked.
dx_mline_source_dependency::Proof dx_iface::mlineDependencySourceProof(
        const dx_data& data,dx_mline_source_dependency::Limits limits) const noexcept {
    using namespace dx_mline_source_dependency;
    Proof unavailable;unavailable.result=Result::NoAuthority;
    if(limits.work<4096u){unavailable.result=Result::Limit;return unavailable;}
    const auto& s=data.m_tableDxfSource;const auto& input=s.wholeInput;
    const auto same=[](const auto& a,const auto& b) noexcept {
        return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
    };
    const auto& outcome=data.dxfReadOutcome;
    if(cData!=&data||!s.closed||!s.successful||!s.wholeSelected||!s.wholePending
        ||s.wholeFailed||!s.wholeFinished||s.contextFailed||!input||!same(input,s.wholeInputOwner)
        ||input->container!=&data||input->generation!=data.importGeneration||input->generation!=s.generation
        ||!input->containerId||input->containerId!=data.m_entitiesContainerIdentity.value
        ||!input->source||!same(input->source,s.wholeSourceOwner)
        ||input->source->state()!=WholeSourceV2::State::ThroughEof||input->source->version()!=data.sourceVersion
        ||input->source->binary()!=input->context.binary||!input->context.captured
        ||input->context.sourceVersion!=outcome.sourceVersion||input->context.codecVersion!=outcome.codecVersion
        ||input->context.codePagePolicy!=outcome.requestedCodePagePolicy||!outcome.attempted||!outcome.readReturned
        ||!outcome.operationSucceeded||outcome.readThrew||data.sourceFormat!=dx_source_format::DXF)return unavailable;
    // The fixed work allowance covers this bounded map lookup and its single
    // entry check; do not scan a source dictionary before checking its size.
    if(!data.hasNamedObjectDictionary||s.structuralCaptureFailed||s.structuralAudits.size()>100000u)return unavailable;
    const auto root=data.namedObjectDictionary.handle;const auto it=s.structuralAudits.find(root);
    if(it==s.structuralAudits.end()||!it->second||!it->second->input||!it->second->originBound
        ||!it->second->bodyMatched||!it->second->stateComplete||it->second->input->container!=&data
        ||it->second->input->generation!=data.importGeneration
        ||it->second->input->containerId!=data.m_entitiesContainerIdentity.value
        ||it->second->input->kind!=dxfRW::DxfStructuralSourceView::Kind::RootDictionary)return unavailable;
    const auto* original=dynamic_cast<const DRW_Dictionary*>(it->second->input->model.get());
    if(!original||original->handle!=root||original->parentHandle||original->m_entries.size()!=1u
        ||!original->hasCompleteDxfEntries())return unavailable;
    const auto& entry=original->m_entries.front();
    if(entry.m_name!="ACAD_MLINESTYLE"||entry.m_dxfHandleCode!=DRW_Dictionary::Entry::DxfHandleCode::SoftOwner)return unavailable;
    return classify(input->source.get(),root,entry.m_handle,limits);
}

// Selected source/live root-dictionary evidence; not a write authorization.
bool dx_iface::mlineRootDictionarySourceLiveProof(const dx_data& data,
        std::size_t limit,std::size_t* charged) const noexcept {
    if(charged)*charged=0u;
    try {
        const auto& s=data.m_tableDxfSource;
        if(cData!=&data||!data.hasNamedObjectDictionary||!s.wholeInput||!s.wholeInput->source
            ||!s.identityInput||!s.identityInput->source||!s.identityAudit||s.identityCaptureFailed
            ||s.structuralCaptureFailed||s.structuralAudits.size()>64u||s.structuralInputs.size()>64u
            ||s.structuralInputOwners.size()>64u||s.structuralAuditOwners.size()>64u
            ||s.identityInput->source->records.size()>64u)return false;
        const auto& whole=*s.wholeInput->source;
        const auto& identity=*s.identityInput->source;
        if(whole.fieldCount()>4096u||whole.peakBytes()>256u*1024u
            ||data.namedObjectDictionary.m_entries.size()!=1u)return false;
        std::size_t classifierWork=0u,cost=0u,x=0u,y=0u;
        if(!WholeSourceV2::product(whole.peakBytes(),512u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),256u,y)
            ||!WholeSourceV2::sum(x,y,classifierWork)
            ||!WholeSourceV2::sum(classifierWork,64u*64u*128u+4096u,classifierWork)
            ||!WholeSourceV2::product(whole.peakBytes(),4u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),64u,y)
            ||!WholeSourceV2::sum(x,y,cost)||!WholeSourceV2::sum(cost,1024u,cost)
            ||!WholeSourceV2::sum(cost,classifierWork,cost)
            ||cost>limit)return false;
        const auto sourceProof=mlineDependencySourceProof(data,{});
        if(sourceProof.result!=dx_mline_source_dependency::Result::SourceCandidate
            ||sourceProof.work!=classifierWork)return false;
        const auto handle=data.namedObjectDictionary.handle;
        const auto found=s.structuralAudits.find(handle);
        if(found==s.structuralAudits.end()||!found->second||!found->second->input)return false;
        const auto& audit=*found->second;const auto& input=audit.input;
        const auto saved=s.structuralInputs.find(handle);
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto contextEqual=[](const auto& a,const auto& b) noexcept {
            return a.captured&&b.captured&&a.sourceVersion==b.sourceVersion&&a.codecVersion==b.codecVersion
                &&a.codecCodePage==b.codecCodePage&&a.declaration==b.declaration&&a.hasDeclaration==b.hasDeclaration
                &&a.compatibilityProfile==b.compatibilityProfile&&a.textEncoding==b.textEncoding
                &&a.codePagePolicy==b.codePagePolicy&&a.applyExtrusion==b.applyExtrusion&&a.binary==b.binary;
        };
        if(!same(s.identityInput,s.identityInputOwner)||!same(s.identityAudit,s.identityAuditOwner)
            ||!same(s.identityAudit->input,s.identityInput)||s.identityInput->container!=&data
            ||s.identityInput->generation!=data.importGeneration||s.identityInput->generation!=s.generation
            ||!s.identityInput->containerId||s.identityInput->containerId!=data.m_entitiesContainerIdentity.value
            ||identity.status!=DRW_DxfIdentitySource::Status::Complete||identity.version!=whole.version()
            ||identity.binary!=whole.binary()||saved==s.structuralInputs.end()||!same(input,saved->second)
            ||input->index>=s.structuralInputOwners.size()||!same(input,s.structuralInputOwners[input->index])
            ||audit.index>=s.structuralAuditOwners.size()||!same(found->second,s.structuralAuditOwners[audit.index])
            ||!audit.originBound||!audit.bodyMatched
            ||!audit.stateComplete||!input->raw||!input->model||!input->context||!input->physical
            ||!input->physicalOwner||!same(input->physical,input->physicalOwner)
            ||input->physicalStatus!=DRW_DxfObjectPhysicalSource::Status::Complete
            ||input->physical->status!=DRW_DxfObjectPhysicalSource::Status::Complete
            ||input->kind!=dxfRW::DxfStructuralSourceView::Kind::RootDictionary
            ||input->container!=&data||input->generation!=data.importGeneration
            ||input->containerId!=data.m_entitiesContainerIdentity.value||!same(audit.identities,s.identityAudit)
            ||audit.physical>=identity.records.size()
            ||!contextEqual(*input->context,s.wholeInput->context)||!s.identityInput->context
            ||!contextEqual(*s.identityInput->context,s.wholeInput->context)
            ||input->context->binary!=whole.binary()||input->context->sourceVersion!=whole.version())return false;
        const auto* original=dynamic_cast<const DRW_Dictionary*>(input->model.get());
        if(!original||original->handle!=handle||original->parentHandle||original->m_entries.size()!=1u
            ||!original->hasCompleteDxfEntries()||original->countCap
            ||!original->appData.empty()||!original->extData.empty()||!original->reactorHandles.empty()
            ||!original->pendingAppIdResolutions.empty()||!original->pendingLayerRefResolutions.empty()
            ||original->xDictHandle||original->hasDataStorageBinaryData()
            ||!data.namedObjectDictionary.hasCompleteDxfEntries()||data.namedObjectDictionary.countCap
            ||!data.namedObjectDictionary.appData.empty()||!data.namedObjectDictionary.extData.empty()
            ||!data.namedObjectDictionary.reactorHandles.empty()
            ||!data.namedObjectDictionary.pendingAppIdResolutions.empty()
            ||!data.namedObjectDictionary.pendingLayerRefResolutions.empty()
            ||data.namedObjectDictionary.xDictHandle||data.namedObjectDictionary.hasDataStorageBinaryData()
            ||original->name.size()>whole.peakBytes()||data.namedObjectDictionary.name.size()>whole.peakBytes()
            ||original->m_entries.front().m_name.size()>whole.peakBytes()
            ||data.namedObjectDictionary.m_entries.front().m_name.size()>whole.peakBytes()
            ||!original->sameSelectedDxfEntryState(data.namedObjectDictionary)
            ||!standardDwgCommonEqual(*original,data.namedObjectDictionary,whole.version())
            ||original->cloning!=data.namedObjectDictionary.cloning
            ||original->hardOwner!=data.namedObjectDictionary.hardOwner
            ||original->m_entries.size()!=data.namedObjectDictionary.m_entries.size())return false;
        const auto& sourceEntry=original->m_entries.front();
        const auto& liveEntry=data.namedObjectDictionary.m_entries.front();
        if(sourceEntry.m_name!=liveEntry.m_name||sourceEntry.m_handle!=liveEntry.m_handle
            ||sourceEntry.m_dxfHandleCode!=liveEntry.m_dxfHandleCode)return false;
        const auto& physical=identity.records[audit.physical];
        if(!dx_mline_dictionary_source_live::equal(whole,physical,input->physical,
                input->physicalStatus,*input->raw))return false;
        if(charged)*charged=cost;
        return true;
    }catch(...) {return false;}
}

// Selected source/live MLINESTYLE dictionary relation; not a write authorization.
bool dx_iface::mlineStyleDictionarySourceLiveProof(const dx_data& data,
        std::size_t limit,std::size_t* charged) const noexcept {
    if(charged)*charged=0u;
    try {
        const auto& s=data.m_tableDxfSource;
        if(cData!=&data||!data.hasNamedObjectDictionary||data.dictionaries.size()!=1u
            ||!s.wholeInput||!s.wholeInput->source||!s.identityInput||!s.identityInput->source
            ||!s.identityAudit||s.identityCaptureFailed||s.structuralCaptureFailed
            ||s.structuralAudits.size()>64u||s.structuralInputs.size()>64u
            ||s.structuralInputOwners.size()>64u||s.structuralAuditOwners.size()>64u
            ||s.identityInput->source->records.size()>64u)return false;
        const auto& whole=*s.wholeInput->source;
        const auto& identity=*s.identityInput->source;
        if(whole.fieldCount()>4096u||whole.peakBytes()>256u*1024u
            ||data.namedObjectDictionary.m_entries.size()!=1u)return false;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto contextEqual=[](const auto& a,const auto& b) noexcept {
            return a.captured&&b.captured&&a.sourceVersion==b.sourceVersion&&a.codecVersion==b.codecVersion
                &&a.codecCodePage==b.codecCodePage&&a.declaration==b.declaration&&a.hasDeclaration==b.hasDeclaration
                &&a.compatibilityProfile==b.compatibilityProfile&&a.textEncoding==b.textEncoding
                &&a.codePagePolicy==b.codePagePolicy&&a.applyExtrusion==b.applyExtrusion&&a.binary==b.binary;
        };
        const auto rootHandle=data.namedObjectDictionary.handle;
        const auto rootFound=s.structuralAudits.find(rootHandle);
        if(rootFound==s.structuralAudits.end()||!rootFound->second||!rootFound->second->input)return false;
        const auto* originalRoot=dynamic_cast<const DRW_Dictionary*>(rootFound->second->input->model.get());
        if(!originalRoot||originalRoot->m_entries.size()!=1u
            ||originalRoot->m_entries.front().m_name!="ACAD_MLINESTYLE")return false;
        const auto dictionaryHandle=originalRoot->m_entries.front().m_handle;
        const auto found=s.structuralAudits.find(dictionaryHandle);
        const auto saved=s.structuralInputs.find(dictionaryHandle);
        if(found==s.structuralAudits.end()||!found->second||!found->second->input
            ||saved==s.structuralInputs.end()||!saved->second)return false;
        const auto& audit=*found->second;
        const auto& input=audit.input;
        const auto* original=dynamic_cast<const DRW_Dictionary*>(input->model.get());
        const DRW_Dictionary* live=nullptr;
        std::size_t liveMatches=0u;
        for(const auto& value:data.dictionaries) {
            if(value.handle==dictionaryHandle) {live=&value;++liveMatches;}
        }
        if(!live||liveMatches!=1u||data.dictionaries.size()!=1u||!original
            ||original->m_entries.size()>16u||live->m_entries.size()>16u
            ||original->name.size()>whole.peakBytes()||live->name.size()>whole.peakBytes())return false;
        std::size_t nameBytes=0u;
        if(!WholeSourceV2::sum(original->name.size(),live->name.size(),nameBytes))return false;
        for(std::size_t i=0u;i<original->m_entries.size();++i) {
            const auto a=original->m_entries[i].m_name.size();
            if(a>whole.peakBytes()||!WholeSourceV2::sum(nameBytes,a,nameBytes))return false;
        }
        for(std::size_t i=0u;i<live->m_entries.size();++i) {
            const auto a=live->m_entries[i].m_name.size();
            if(a>whole.peakBytes()||!WholeSourceV2::sum(nameBytes,a,nameBytes))return false;
        }
        std::size_t classifierWork=0u,rootExtra=0u,rootCost=0u,dictionaryExtra=0u,total=0u,x=0u,y=0u;
        if(!WholeSourceV2::product(whole.peakBytes(),512u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),256u,y)
            ||!WholeSourceV2::sum(x,y,classifierWork)
            ||!WholeSourceV2::sum(classifierWork,64u*64u*128u+4096u,classifierWork)
            ||!WholeSourceV2::product(whole.peakBytes(),4u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),64u,y)
            ||!WholeSourceV2::sum(x,y,rootExtra)||!WholeSourceV2::sum(rootExtra,1024u,rootExtra)
            ||!WholeSourceV2::sum(classifierWork,rootExtra,rootCost)
            ||!WholeSourceV2::sum(rootCost,0u,total)
            ||!WholeSourceV2::product(whole.peakBytes(),4u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),64u,y)
            ||!WholeSourceV2::sum(x,y,dictionaryExtra)||!WholeSourceV2::sum(dictionaryExtra,1024u,dictionaryExtra)
            ||!WholeSourceV2::product(identity.records.size(),32u,x)
            ||!WholeSourceV2::sum(dictionaryExtra,x,dictionaryExtra)
            ||!WholeSourceV2::product(original->m_entries.size()+live->m_entries.size(),64u,x)
            ||!WholeSourceV2::sum(dictionaryExtra,x,dictionaryExtra)
            ||!WholeSourceV2::sum(dictionaryExtra,nameBytes,dictionaryExtra)
            ||!WholeSourceV2::sum(total,dictionaryExtra,total)||total>limit)return false;
        std::size_t rootCharged=0u;
        if(!mlineRootDictionarySourceLiveProof(data,rootCost,&rootCharged)
            ||rootCharged!=rootCost||!same(s.identityInput,s.identityInputOwner)
            ||!same(s.identityAudit,s.identityAuditOwner)||!same(s.identityAudit->input,s.identityInput)
            ||s.identityInput->container!=&data||s.identityInput->generation!=data.importGeneration
            ||s.identityInput->generation!=s.generation||!s.identityInput->containerId
            ||s.identityInput->containerId!=data.m_entitiesContainerIdentity.value
            ||identity.status!=DRW_DxfIdentitySource::Status::Complete||identity.version!=whole.version()
            ||identity.binary!=whole.binary())return false;
        const auto identityRow=s.identityAudit->identities.find(dictionaryHandle);
        if(!same(input,saved->second)||input->index>=s.structuralInputOwners.size()
            ||!same(input,s.structuralInputOwners[input->index])
            ||audit.index>=s.structuralAuditOwners.size()||!same(found->second,s.structuralAuditOwners[audit.index])
            ||!same(audit.identities,s.identityAudit)||!audit.originBound||!audit.bodyMatched||!audit.stateComplete
            ||audit.physical>=identity.records.size()
            ||!input->paired||!input->raw||!input->model||!input->context||!input->physical||!input->physicalOwner
            ||!same(input->physical,input->physicalOwner)
            ||input->physicalStatus!=DRW_DxfObjectPhysicalSource::Status::Complete
            ||input->physical->status!=DRW_DxfObjectPhysicalSource::Status::Complete
            ||input->kind!=dxfRW::DxfStructuralSourceView::Kind::Dictionary
            ||input->container!=&data||input->generation!=data.importGeneration
            ||input->containerId!=data.m_entitiesContainerIdentity.value
            ||audit.physical>=identity.records.size()
            ||!contextEqual(*input->context,s.wholeInput->context)||!s.identityInput->context
            ||!contextEqual(*s.identityInput->context,s.wholeInput->context)
            ||input->context->binary!=whole.binary()||input->context->sourceVersion!=whole.version()
            ||original->handle!=dictionaryHandle||original->parentHandle!=rootHandle
            ||original->m_entries.empty()||!original->hasCompleteDxfEntries()||original->countCap
            ||!original->appData.empty()||!original->extData.empty()||!original->reactorHandles.empty()
            ||!original->pendingAppIdResolutions.empty()||!original->pendingLayerRefResolutions.empty()
            ||original->xDictHandle||original->hasDataStorageBinaryData()
            ||!live->hasCompleteDxfEntries()||live->countCap||!live->appData.empty()||!live->extData.empty()
            ||!live->reactorHandles.empty()||!live->pendingAppIdResolutions.empty()
            ||!live->pendingLayerRefResolutions.empty()||live->xDictHandle||live->hasDataStorageBinaryData()
            ||!original->sameSelectedDxfEntryState(*live)
            ||!standardDwgCommonEqual(*original,*live,whole.version())
            ||original->cloning!=live->cloning||original->hardOwner!=live->hardOwner
            ||original->m_entries.size()!=live->m_entries.size()
            ||original->name!=live->name
            )return false;
        const auto& sourceRecord=identity.records[audit.physical];
        if(identityRow==s.identityAudit->identities.end()||identityRow->second!=audit.physical
            ||sourceRecord.kind!=DRW_DxfIdentitySource::Kind::Object||sourceRecord.name!="DICTIONARY"
            ||sourceRecord.section>=identity.sections.size()
            ||identity.sections[sourceRecord.section].kind!=DRW_DxfIdentitySource::Section::Objects
            ||!dx_mline_dictionary_source_live::equal(whole,sourceRecord,input->physical,
                input->physicalStatus,*input->raw))return false;
        for(std::size_t i=0u;i<original->m_entries.size();++i) {
            const auto& a=original->m_entries[i];const auto& b=live->m_entries[i];
            if(a.m_name!=b.m_name||a.m_handle!=b.m_handle||a.m_dxfHandleCode!=b.m_dxfHandleCode)return false;
        }
        if(charged)*charged=total;
        return true;
    }catch(...) {return false;}
}

// Selected MLINESTYLE body/source/live joins; not a write authorization.
bool dx_iface::mlineStyleBodiesSourceLiveProof(const dx_data& data,
        std::size_t limit,std::size_t* charged) const noexcept {
    if(charged)*charged=0u;
    try {
        const auto& s=data.m_tableDxfSource;
        if(cData!=&data||data.sourceFormat!=dx_source_format::DXF||!data.hasNamedObjectDictionary
            ||!s.wholeInput||!s.wholeInput->source||!s.wholeInput->context.captured
            ||!s.identityInput||!s.identityInput->source||!s.identityAudit
            ||s.identityCaptureFailed||s.structuralCaptureFailed||s.resourceCaptureFailed
            ||data.rawNamedResourceCaptureFailed||data.mLineStyleCaptureFailed
            ||s.structuralAudits.size()>64u||s.structuralInputs.size()>64u
            ||s.structuralInputOwners.size()>64u||s.structuralAuditOwners.size()>64u
            ||s.identityInput->source->sections.size()>64u
            ||s.identityInput->source->records.size()>64u
            ||data.dictionaries.size()!=1u||data.mLineStyles.empty()||data.mLineStyles.size()>16u
            ||data.rawNamedResourceObjects.size()>64u||data.m_mlineStyleBodyBaselines.size()>16u
            ||s.identityInput->source->version!=DRW::AC1027)return false;
        const auto& whole=*s.wholeInput->source;
        const auto& identity=*s.identityInput->source;
        const auto& wholeContext=s.wholeInput->context;
        if(whole.state()!=WholeSourceV2::State::ThroughEof||whole.version()!=DRW::AC1027
            ||whole.fieldCount()>4096u||whole.peakBytes()>256u*1024u
            ||identity.status!=DRW_DxfIdentitySource::Status::Complete
            ||identity.version!=whole.version()||identity.binary!=whole.binary()
            ||!wholeContext.captured||wholeContext.sourceVersion!=whole.version()
            ||wholeContext.binary!=whole.binary()||s.identityAudit->input!=s.identityInput
            ||s.identityAudit->identities.size()>64u||data.namedResourceImport.generation!=data.importGeneration
            ||data.namedResourceImport.sourceFormat!=dx_source_format::DXF
            ||data.namedResourceImport.sourceVersion!=whole.version()
            ||!data.namedResourceImport.successful||data.namedResourceImport.captureFailed
            ||data.namedResourceImport.resourceLimitExceeded||data.namedResourceImport.typedCaptureFailed
            ||data.namedResourceImport.typedResourceLimitExceeded||data.namedResourceImport.rawRange.begin!=0u
            ||data.namedResourceImport.rawRange.end!=data.rawNamedResourceObjects.size()
            ||data.namedResourceImport.mLineStyleRange.begin!=0u
            ||data.namedResourceImport.mLineStyleRange.end!=data.mLineStyles.size()
            ||data.mLineStyleRetainedRecords!=data.mLineStyles.size()
            ||data.rawNamedResourceRetainedRecords!=data.rawNamedResourceObjects.size())return false;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto rootHandle=data.namedObjectDictionary.handle;
        const auto rootAudit=s.structuralAudits.find(rootHandle);
        if(rootAudit==s.structuralAudits.end()||!rootAudit->second||!rootAudit->second->input)return false;
        const auto* originalRoot=dynamic_cast<const DRW_Dictionary*>(rootAudit->second->input->model.get());
        if(!originalRoot||originalRoot->m_entries.size()!=1u
            ||originalRoot->m_entries.front().m_name!="ACAD_MLINESTYLE")return false;
        const auto dictionaryHandle=originalRoot->m_entries.front().m_handle;
        const auto dictionaryAudit=s.structuralAudits.find(dictionaryHandle);
        if(dictionaryAudit==s.structuralAudits.end()||!dictionaryAudit->second
            ||!dictionaryAudit->second->input)return false;
        const auto* original=dynamic_cast<const DRW_Dictionary*>(dictionaryAudit->second->input->model.get());
        const auto* liveDictionary=&data.dictionaries.front();
        if(!original||liveDictionary->handle!=dictionaryHandle||original->m_entries.empty()
            ||original->m_entries.size()>16u||liveDictionary->m_entries.size()!=original->m_entries.size()
            ||data.mLineStyles.size()!=original->m_entries.size()
            ||data.m_mlineStyleBodyBaselines.size()!=original->m_entries.size())return false;

        // Live models are mutable after import. Bound every string and collection
        // that later equality/validation passes may traverse before doing those
        // passes; captured-source limits alone do not bound caller edits.
        std::size_t variableBytes=0u,preflightItems=0u;
        const auto chargeText=[&](const std::string& value) noexcept {
            return value.size()<=whole.peakBytes()
                &&WholeSourceV2::sum(variableBytes,value.size(),variableBytes)
                &&WholeSourceV2::sum(preflightItems,1u,preflightItems);
        };
        const auto chargeVariant=[&](const DRW_Variant& value) noexcept {
            if(!WholeSourceV2::sum(preflightItems,1u,preflightItems))return false;
            const auto* color=value.dwgCmColorValue();
            if(color&&(!chargeText(color->colorName)||!chargeText(color->bookName)))return false;
            if(value.type()==DRW_Variant::STRING) {
                return value.content.s&&value.content.s->size()<=whole.peakBytes()
                    &&WholeSourceV2::sum(variableBytes,value.content.s->size(),variableBytes);
            }
            if(value.type()==DRW_Variant::BINARY) {
                const auto* bytes=value.binary();
                return bytes&&bytes->size()<=whole.peakBytes()
                    &&WholeSourceV2::sum(variableBytes,bytes->size(),variableBytes);
            }
            return value.type()!=DRW_Variant::INVALID;
        };
        const auto chargeCommon=[&](const DRW_TableEntry& value) noexcept {
            if(value.appData.size()>whole.fieldCount()||value.extData.size()>whole.fieldCount()
                ||value.reactorHandles.size()>whole.fieldCount()
                ||value.pendingAppIdResolutions.size()>whole.fieldCount()
                ||value.pendingLayerRefResolutions.size()>whole.fieldCount()
                ||!chargeText(value.name))return false;
            std::size_t variants=0u;
            for(const auto& group:value.appData) {
                if(group.size()>whole.fieldCount()
                    ||!WholeSourceV2::sum(variants,group.size(),variants)
                    ||variants>whole.fieldCount())return false;
                for(const auto& field:group)if(!chargeVariant(field))return false;
            }
            for(const auto* field:value.extData)if(field&&!chargeVariant(*field))return false;
            return true;
        };
        for(const auto& record:identity.records)if(!chargeText(record.name))return false;
        std::size_t rawGroupVisits=0u;
        for(const auto& raw:data.rawNamedResourceObjects) {
            if(!chargeText(raw.name))return false;
            if(!asciiIdentifierEquals(raw.name,"MLINESTYLE"))continue;
            if(raw.groups.size()>whole.fieldCount()||raw.rawValues.size()!=raw.groups.size()
                ||!WholeSourceV2::sum(rawGroupVisits,raw.groups.size(),rawGroupVisits))return false;
            for(const auto& field:raw.groups)if(!chargeVariant(field))return false;
            for(const auto& field:raw.rawValues)if(!chargeText(field))return false;
        }
        for(const auto& value:data.mLineStyles) {
            if(value.elements.size()>UINT8_MAX||!chargeCommon(value)
                ||!chargeText(value.description)||!chargeText(value.fillColorName)
                ||!chargeText(value.fillColorBookName))return false;
            for(const auto& element:value.elements)
                if(!chargeText(element.colorName)||!chargeText(element.colorBookName)
                    ||!chargeText(element.linetype))return false;
        }
        std::size_t baselineGroupVisits=0u;
        for(const auto& entry:original->m_entries) {
            const auto found=data.m_mlineStyleBodyBaselines.find(entry.m_handle);
            if(found==data.m_mlineStyleBodyBaselines.end()||!found->second)return false;
            const auto& raw=*found->second;
            if(!chargeText(raw.name)||raw.groups.size()>whole.fieldCount()
                ||raw.rawValues.size()!=raw.groups.size()
                ||!WholeSourceV2::sum(baselineGroupVisits,raw.groups.size(),baselineGroupVisits))return false;
            for(const auto& field:raw.groups)if(!chargeVariant(field))return false;
            for(const auto& field:raw.rawValues)if(!chargeText(field))return false;
        }
        const bool preparedTransaction=!m_dxfMLineStyles.empty();
        if(preparedTransaction&&m_dxfMLineStyles.size()!=original->m_entries.size())return false;
        if(preparedTransaction)for(const auto& entry:original->m_entries) {
            const auto transaction=m_dxfMLineStyles.find(entry.m_handle);
            if(transaction==m_dxfMLineStyles.end()||!transaction->second.baseline
                ||transaction->second.baseline!=data.m_mlineStyleBodyBaselines.at(entry.m_handle))return false;
            const auto& output=transaction->second.output;
            if(output.groups.size()>kMaxAdapterMLineStyleItems
                ||output.rawValues.size()>kMaxAdapterMLineStyleItems
                ||(output.hasRawValues&&output.rawValues.size()!=output.groups.size())
                ||!WholeSourceV2::sum(rawGroupVisits,output.groups.size(),rawGroupVisits)
                ||rawGroupVisits>kMaxAdapterMLineStyleItems||!chargeText(output.name))return false;
            for(const auto& field:output.groups)if(!chargeVariant(field))return false;
            for(const auto& field:output.rawValues)if(!chargeText(field))return false;
            for(const DRW_MLineStyle* value:{&transaction->second.model,&transaction->second.projection}) {
                std::size_t modelBytes=0u,modelItems=0u;
                if(value->elements.size()>UINT8_MAX||!chargeCommon(*value)
                    ||!chargeText(value->description)||!chargeText(value->fillColorName)
                    ||!chargeText(value->fillColorBookName)
                    ||!estimateMLineStyleTypedBytes(*value,modelBytes,modelItems)
                    ||!WholeSourceV2::sum(variableBytes,modelBytes,variableBytes)
                    ||!WholeSourceV2::sum(preflightItems,modelItems,preflightItems))return false;
                for(const auto& element:value->elements)
                    if(!chargeText(element.colorName)||!chargeText(element.colorBookName)
                        ||!chargeText(element.linetype))return false;
            }
        }
        std::size_t nameBytes=0u;
        if(original->name.size()>whole.peakBytes()||liveDictionary->name.size()>whole.peakBytes()
            ||!WholeSourceV2::sum(original->name.size(),liveDictionary->name.size(),nameBytes))return false;
        for(std::size_t i=0u;i<original->m_entries.size();++i) {
            const auto a=original->m_entries[i].m_name.size();
            const auto b=liveDictionary->m_entries[i].m_name.size();
            if(a>whole.peakBytes()||b>whole.peakBytes()
                ||!WholeSourceV2::sum(nameBytes,a,nameBytes)
                ||!WholeSourceV2::sum(nameBytes,b,nameBytes))return false;
        }
        std::size_t classifierWork=0u,rootExtra=0u,rootCost=0u,dictionaryExtra=0u;
        std::size_t x=0u,y=0u,childCost=0u,bodyCost=0u,total=0u;
        if(!WholeSourceV2::product(whole.peakBytes(),512u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),256u,y)
            ||!WholeSourceV2::sum(x,y,classifierWork)
            ||!WholeSourceV2::sum(classifierWork,64u*64u*128u+4096u,classifierWork)
            ||!WholeSourceV2::product(whole.peakBytes(),4u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),64u,y)
            ||!WholeSourceV2::sum(x,y,rootExtra)||!WholeSourceV2::sum(rootExtra,1024u,rootExtra)
            ||!WholeSourceV2::sum(classifierWork,rootExtra,rootCost)
            ||!WholeSourceV2::product(whole.peakBytes(),4u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),64u,y)
            ||!WholeSourceV2::sum(x,y,dictionaryExtra)||!WholeSourceV2::sum(dictionaryExtra,1024u,dictionaryExtra)
            ||!WholeSourceV2::product(identity.records.size(),32u,x)
            ||!WholeSourceV2::sum(dictionaryExtra,x,dictionaryExtra)
            ||!WholeSourceV2::product(original->m_entries.size()+liveDictionary->m_entries.size(),64u,x)
            ||!WholeSourceV2::sum(dictionaryExtra,x,dictionaryExtra)
            ||!WholeSourceV2::sum(dictionaryExtra,nameBytes,dictionaryExtra)
            ||!WholeSourceV2::sum(rootCost,dictionaryExtra,childCost))return false;
        std::size_t sourceBodyScalars=0u;
        for(const auto& entry:original->m_entries) {
            const auto row=s.identityAudit->identities.find(entry.m_handle);
            if(row==s.identityAudit->identities.end()||row->second>=identity.records.size())return false;
            const auto& record=identity.records[row->second];
            if(record.endMarker.ordinal<=record.marker.ordinal
                ||!WholeSourceV2::sum(sourceBodyScalars,record.endMarker.ordinal-record.marker.ordinal,sourceBodyScalars))return false;
        }
        if(!WholeSourceV2::product(whole.peakBytes(),64u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),256u,y)
            ||!WholeSourceV2::sum(x,y,bodyCost)
            ||!WholeSourceV2::product(sourceBodyScalars,256u,x)
            ||!WholeSourceV2::sum(bodyCost,x,bodyCost)
            ||!WholeSourceV2::product(preflightItems,64u,x)
            ||!WholeSourceV2::sum(bodyCost,x,bodyCost)
            ||!WholeSourceV2::product(variableBytes,16u,x)
            ||!WholeSourceV2::sum(bodyCost,x,bodyCost)
            ||!WholeSourceV2::product(rawGroupVisits+baselineGroupVisits,64u,x)
            ||!WholeSourceV2::sum(bodyCost,x,bodyCost)
            ||!WholeSourceV2::product(identity.records.size(),128u,x)
            ||!WholeSourceV2::sum(bodyCost,x,bodyCost)
            ||!WholeSourceV2::product(data.mLineStyles.size()+data.rawNamedResourceObjects.size(),512u,x)
            ||!WholeSourceV2::sum(bodyCost,x,bodyCost)
            ||!WholeSourceV2::product(original->m_entries.size(),2048u,x)
            ||!WholeSourceV2::sum(bodyCost,x,bodyCost)
            ||!WholeSourceV2::sum(bodyCost,65536u,bodyCost)
            ||!WholeSourceV2::sum(childCost,bodyCost,total)||total>limit)return false;
        if(identitySourceReport(data).state!=IdentitySourceState::NamespaceReady)return false;
        std::size_t dictionaryCharged=0u;
        if(!mlineStyleDictionarySourceLiveProof(data,childCost,&dictionaryCharged)
            ||dictionaryCharged!=childCost||!same(s.identityInput,s.identityInputOwner)
            ||!same(s.identityAudit,s.identityAuditOwner)||!same(s.identityAudit->input,s.identityInput)
            ||s.identityInput->container!=&data||s.identityInput->generation!=data.importGeneration
            ||s.identityInput->generation!=s.generation||!s.identityInput->containerId
            ||s.identityInput->containerId!=data.m_entitiesContainerIdentity.value)return false;

        std::size_t styleRecords=0u,rawStyles=0u;
        for(const auto& record:identity.records) {
            if(record.kind==DRW_DxfIdentitySource::Kind::Object
                &&asciiIdentifierEquals(record.name,"MLINESTYLE"))++styleRecords;
        }
        for(const auto& raw:data.rawNamedResourceObjects) {
            if(asciiIdentifierEquals(raw.name,"MLINESTYLE"))++rawStyles;
        }
        if(styleRecords!=original->m_entries.size()||rawStyles!=original->m_entries.size())return false;
        for(std::size_t i=0u;i<original->m_entries.size();++i) {
            const auto& entry=original->m_entries[i];
            if(!entry.m_handle||entry.m_name.empty()||entry.m_name.size()>255u)return false;
            for(std::size_t j=0u;j<i;++j)
                if(original->m_entries[j].m_handle==entry.m_handle
                    ||original->m_entries[j].m_name==entry.m_name)return false;
            const auto identityRow=s.identityAudit->identities.find(entry.m_handle);
            if(identityRow==s.identityAudit->identities.end()
                ||identityRow->second>=identity.records.size())return false;
            const auto& sourceRecord=identity.records[identityRow->second];
            if(sourceRecord.kind!=DRW_DxfIdentitySource::Kind::Object
                ||sourceRecord.name!="MLINESTYLE"||sourceRecord.section>=identity.sections.size()
                ||identity.sections[sourceRecord.section].kind!=DRW_DxfIdentitySource::Section::Objects)return false;
            const auto baseline=data.m_mlineStyleBodyBaselines.find(entry.m_handle);
            if(baseline==data.m_mlineStyleBodyBaselines.end()||!baseline->second)return false;
            const auto& raw=*baseline->second;
            if(raw.handle!=entry.m_handle||raw.parentHandle!=dictionaryHandle||raw.name!="MLINESTYLE"
                ||raw.m_version!=whole.version()||raw.hasRawValues==whole.binary()
                ||raw.rawValues.size()!=raw.groups.size()
                ||baseline->second->codecVersion!=wholeContext.codecVersion
                ||baseline->second->codePage!=wholeContext.codecCodePage
                ||baseline->second->encoding!=wholeContext.textEncoding
                ||baseline->second->policy!=wholeContext.codePagePolicy
                ||baseline->second->compatibility!=wholeContext.compatibilityProfile
                ||!mlineSourceRecordMatchesRaw(whole,sourceRecord,raw))return false;

            const DRW_MLineStyle* live=nullptr;std::size_t liveMatches=0u;
            for(const auto& value:data.mLineStyles)if(value.handle==entry.m_handle) {live=&value;++liveMatches;}
            const DRW_RawDxfObject* currentRaw=nullptr;std::size_t rawMatches=0u;
            for(const auto& value:data.rawNamedResourceObjects)
                if(value.handle==entry.m_handle&&asciiIdentifierEquals(value.name,"MLINESTYLE")) {currentRaw=&value;++rawMatches;}
            if(!live||liveMatches!=1u||!currentRaw||rawMatches!=1u
                ||!retainedRawDxfObjectsEqual(*currentRaw,raw))return false;
            DRW_MLineStyle decoded;MlineSlots slots;std::size_t insertion=0u;
            if(!decodeMlineBody(raw,*baseline->second,decoded,slots,insertion)
                ||decoded.handle!=entry.m_handle||decoded.parentHandle!=dictionaryHandle
                ||decoded.name!=entry.m_name||!live->validateDxfRecord())return false;
            const auto transaction=m_dxfMLineStyles.find(entry.m_handle);
            if(transaction==m_dxfMLineStyles.end()) {
                if(!mlineFieldsEqual(*live,decoded)
                    ||!standardDwgCommonEqual(*live,decoded,whole.version()))return false;
            } else {
                const auto& planned=transaction->second;
                if(planned.baseline!=baseline->second
                    ||!retainedRawDxfObjectsEqual(planned.raw,raw)
                    ||!mlineFieldsEqual(*live,planned.model)
                    ||!standardDwgCommonEqual(*live,planned.model,whole.version()))return false;
                DRW_MLineStyle plannedBody;
                if(!dx_material_body::decodeRecord(planned.output,plannedBody,
                        m_dxfMLineStyleState.binary,m_dxfMLineStyleState.codePage)
                    ||!plannedBody.validateDxfRecord()
                    ||!mlineFieldsEqual(plannedBody,planned.projection,true,true,true))return false;
            }
        }
        if(charged)*charged=total;
        return true;
    }catch(...) {return false;}
}

// Selected source/live LAYER evidence; not a write authorization.
bool dx_iface::mlineLayerSourceLiveProof(const dx_data& data,std::size_t limit,std::size_t* charged) const noexcept {
    if(charged)*charged=0u;
    try {
        const auto& s=data.m_tableDxfSource;
        if(cData!=&data||!s.wholeInput||!s.wholeInput->source||!s.identityInput||!s.identityInput->source
            ||!s.identityAudit||s.resourceOriginAudits.size()>64u||s.resourceOriginInputs.size()>64u
            ||s.resources.size()>64u||s.identityInput->source->records.size()>64u||data.layers.size()>64u)return false;
        const auto& whole=*s.wholeInput->source;
        if(whole.fieldCount()>4096u||whole.peakBytes()>256u*1024u)return false;
        // Classifier precharge, then bounded relation/census passes. These are
        // logical work units, not CPU time or memory/RSS measurements.
        std::size_t x=0u,y=0u,cost=0u;
        if(!WholeSourceV2::product(whole.peakBytes(),512u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),256u,y)||!WholeSourceV2::sum(x,y,cost)
            ||!WholeSourceV2::sum(cost,64u*64u*256u+8192u,cost)
            ||!WholeSourceV2::product(whole.peakBytes(),2u*data.layers.size(),x)
            ||!WholeSourceV2::sum(cost,x,cost)
            ||!WholeSourceV2::product(whole.fieldCount(),32u*data.layers.size()+64u,y)
            ||!WholeSourceV2::sum(cost,y,cost)||cost>limit)return false;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        // This O(number of layers) sizing pass visits no metadata payload:
        // the selected source grammar excludes these mutable collections.
        for(const auto& live:data.layers) {
            if(!live.appData.empty()||!live.extData.empty()||!live.reactorHandles.empty()
                ||!live.pendingAppIdResolutions.empty()||!live.pendingLayerRefResolutions.empty()
                ||live.dwgNameSourceRetainedBytes())return false;
            const auto found=s.resourceOriginAudits.find(live.handle);
            if(found==s.resourceOriginAudits.end()||!found->second||!found->second->input)return false;
            const auto* original=dynamic_cast<const DRW_Layer*>(found->second->input->sourceModel.get());
            if(!original||!original->appData.empty()||!original->extData.empty()||!original->reactorHandles.empty()
                ||!original->pendingAppIdResolutions.empty()||!original->pendingLayerRefResolutions.empty()
                ||original->dwgNameSourceRetainedBytes())return false;
            std::size_t bytes=0u,items=0u;
            if(!estimateLayerTypedBytes(*original,bytes,items)||bytes>whole.peakBytes()+sizeof(DRW_Layer)+4096u
                ||!WholeSourceV2::product(bytes,4u,x)||!WholeSourceV2::sum(cost,x,cost)||cost>limit)return false;
        }
        if(charged)*charged=cost;
        const auto sourceProof=mlineDependencySourceProof(data,{});
        if(sourceProof.result!=dx_mline_source_dependency::Result::SourceCandidate)return false;
        const auto origins=resourceOriginReport(data);
        if(origins.state!=ResourceOriginState::OriginsBound)return false;
        const auto contextEqual=[](const auto& a,const auto& b) noexcept {
            return a.captured&&b.captured&&a.sourceVersion==b.sourceVersion&&a.codecVersion==b.codecVersion
                &&a.codecCodePage==b.codecCodePage&&a.declaration==b.declaration&&a.hasDeclaration==b.hasDeclaration
                &&a.compatibilityProfile==b.compatibilityProfile&&a.textEncoding==b.textEncoding
                &&a.codePagePolicy==b.codePagePolicy&&a.applyExtrusion==b.applyExtrusion&&a.binary==b.binary;
        };
        if(!s.identityInput->context||!contextEqual(*s.identityInput->context,s.wholeInput->context))return false;
        std::size_t sourceLayers=0u;
        for(std::size_t i=0;i<whole.fieldCount();++i){const auto f=whole.field(i);
            if(!f.ignored&&f.code==0&&f.kind==DxfReadRecordView::Text&&whole.bounds(f)&&whole.value(f)=="LAYER")++sourceLayers;}
        if(sourceLayers!=data.layers.size())return false;
        const auto& identity=*s.identityInput->source;
        for(auto it=data.layers.begin();it!=data.layers.end();++it) {
            const auto& live=*it;for(auto jt=std::next(it);jt!=data.layers.end();++jt)if(jt->handle==live.handle)return false;
            const auto a=s.resourceOriginAudits.find(live.handle);if(a==s.resourceOriginAudits.end()||!a->second)return false;
            const auto& audit=*a->second;const auto& input=audit.input;
            if(!input||!input->raw||!input->sourceModel||!input->context||!audit.originBound||!audit.bodyMatched||!audit.stateComplete
                ||!input->paired||audit.physical>=identity.records.size()||input->kind!=dxfRW::DxfResourceSourceView::Kind::Layer
                ||input->container!=&data||input->generation!=data.importGeneration||input->containerId!=data.m_entitiesContainerIdentity.value
                ||!same(audit.identities,s.identityAudit)||!contextEqual(*input->context,s.wholeInput->context)
                ||input->context->binary!=whole.binary()||input->context->sourceVersion!=whole.version()
                ||input->raw->handle!=live.handle)return false;
            const auto* source=dynamic_cast<const DRW_Layer*>(input->sourceModel.get());if(!source)return false;
            if(mline_layer_relation::compare(whole,identity.records[audit.physical],*input->raw).result!=mline_layer_relation::Result::Match
                ||!layerSourceEqual(*source,live,data.sourceVersion))return false;
        }
        return true;
    }catch(...) {return false;}
}

// Selected source/live LTYPE evidence; not a write authorization.
bool dx_iface::mlineLtypeSourceLiveProof(const dx_data& data,std::size_t limit,std::size_t* charged) const noexcept {
    if(charged)*charged=0u;
    try {
        const auto& s=data.m_tableDxfSource;
        if(cData!=&data||!s.wholeInput||!s.wholeInput->source||!s.identityInput||!s.identityInput->source
            ||!s.identityAudit||s.resourceOriginAudits.size()>64u||s.resourceOriginInputs.size()>64u
            ||s.resources.size()>64u||s.identityInput->source->records.size()>64u||data.lineTypes.size()>64u)return false;
        const auto& whole=*s.wholeInput->source;
        if(whole.fieldCount()>4096u||whole.peakBytes()>256u*1024u)return false;
        // Classifier precharge, then bounded relation/census passes. These are
        // logical work units, not CPU time or memory/RSS measurements.
        std::size_t x=0u,y=0u,cost=0u;
        if(!WholeSourceV2::product(whole.peakBytes(),512u,x)
            ||!WholeSourceV2::product(whole.fieldCount(),256u,y)||!WholeSourceV2::sum(x,y,cost)
            ||!WholeSourceV2::sum(cost,64u*64u*256u+8192u,cost)
            ||!WholeSourceV2::product(whole.peakBytes(),2u*data.lineTypes.size(),x)
            ||!WholeSourceV2::sum(cost,x,cost)
            ||!WholeSourceV2::product(whole.fieldCount(),32u*data.lineTypes.size()+64u,y)
            ||!WholeSourceV2::sum(cost,y,cost)||cost>limit)return false;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        // This O(number of LTYPE records) sizing pass visits no metadata payload:
        // the selected source grammar excludes these mutable collections.
        for(const auto& live:data.lineTypes) {
            if(!live.appData.empty()||!live.extData.empty()||!live.reactorHandles.empty()
                ||!live.pendingAppIdResolutions.empty()||!live.pendingLayerRefResolutions.empty()
                ||!live.path.empty()||!live.segments.empty()||!live.shapeHandles.empty()
                ||live.synchronizedLengthCount()||live.retainedSegmentTextCount())return false;
            const auto found=s.resourceOriginAudits.find(live.handle);
            if(found==s.resourceOriginAudits.end()||!found->second||!found->second->input)return false;
            const auto* original=dynamic_cast<const DRW_LType*>(found->second->input->sourceModel.get());
            if(!original||!original->appData.empty()||!original->extData.empty()||!original->reactorHandles.empty()
                ||!original->pendingAppIdResolutions.empty()||!original->pendingLayerRefResolutions.empty()
                ||!original->path.empty()||!original->segments.empty()||!original->shapeHandles.empty()
                ||original->synchronizedLengthCount()||original->retainedSegmentTextCount()
                ||!original->sameSelectedDxfEmptyPatternState(live))return false;
            std::size_t bytes=0u,items=0u;
            if(!estimateLTypeTypedBytes(*original,bytes,items)||bytes>whole.peakBytes()+sizeof(DRW_LType)+4096u
                ||!WholeSourceV2::product(bytes,4u,x)||!WholeSourceV2::sum(cost,x,cost)||cost>limit)return false;
        }
        if(charged)*charged=cost;
        if(mlineDependencySourceProof(data,{}).result!=dx_mline_source_dependency::Result::SourceCandidate
            ||resourceOriginReport(data).state!=ResourceOriginState::OriginsBound)return false;
        const auto contextEqual=[](const auto& a,const auto& b) noexcept {
            return a.captured&&b.captured&&a.sourceVersion==b.sourceVersion&&a.codecVersion==b.codecVersion
                &&a.codecCodePage==b.codecCodePage&&a.declaration==b.declaration&&a.hasDeclaration==b.hasDeclaration
                &&a.compatibilityProfile==b.compatibilityProfile&&a.textEncoding==b.textEncoding
                &&a.codePagePolicy==b.codePagePolicy&&a.applyExtrusion==b.applyExtrusion&&a.binary==b.binary;
        };
        if(!s.identityInput->context||!contextEqual(*s.identityInput->context,s.wholeInput->context))return false;
        std::size_t sourceLtypes=0u;
        for(std::size_t i=0;i<whole.fieldCount();++i){const auto f=whole.field(i);
            if(!f.ignored&&f.code==0&&f.kind==DxfReadRecordView::Text&&whole.bounds(f)&&whole.value(f)=="LTYPE")++sourceLtypes;}
        if(sourceLtypes!=data.lineTypes.size())return false;
        const auto& identity=*s.identityInput->source;
        for(auto it=data.lineTypes.begin();it!=data.lineTypes.end();++it) {
            const auto& live=*it;for(auto jt=std::next(it);jt!=data.lineTypes.end();++jt)if(jt->handle==live.handle)return false;
            const auto a=s.resourceOriginAudits.find(live.handle);if(a==s.resourceOriginAudits.end()||!a->second)return false;
            const auto& audit=*a->second;const auto& input=audit.input;
            if(!input||!input->raw||!input->sourceModel||!input->context||!audit.originBound||!audit.bodyMatched||!audit.stateComplete
                ||!input->paired||audit.physical>=identity.records.size()||input->kind!=dxfRW::DxfResourceSourceView::Kind::LineType
                ||input->container!=&data||input->generation!=data.importGeneration||input->containerId!=data.m_entitiesContainerIdentity.value
                ||!same(audit.identities,s.identityAudit)||!contextEqual(*input->context,s.wholeInput->context)
                ||input->context->binary!=whole.binary()||input->context->sourceVersion!=whole.version()
                ||input->raw->handle!=live.handle)return false;
            const auto* source=dynamic_cast<const DRW_LType*>(input->sourceModel.get());if(!source)return false;
            if(mline_ltype_relation::compare(whole,identity.records[audit.physical],*input->raw).result!=mline_ltype_relation::Result::Match
                ||!lineTypeSourceEqual(*source,live,data.sourceVersion))return false;
        }
        return true;
    }catch(...) {return false;}
}

bool dx_iface::wantsWholeSource() const noexcept {
    return m_wholeEnabled&&tableSourceCaptureOpen()&&cData->m_tableDxfSource.entitiesReadInput;
}
WholeSourceV2::Limits dx_iface::wholeSourceLimits() const noexcept {return m_wholeLimits;}
void dx_iface::wholeSourceBegin(const void* reader) noexcept {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  if (!wantsWholeSource() || s.wholeSelected || reader != s.entitiesReadInput) {
    s.wholeFailed = true;
    return;
  }
    s.wholeSelected=true;
}
bool dx_iface::wholeSourceSelected(const void* reader) const noexcept {
    return wantsWholeSource()&&cData->m_tableDxfSource.wholeSelected
        &&!cData->m_tableDxfSource.wholeFailed&&reader==cData->m_tableDxfSource.entitiesReadInput;
}
void dx_iface::wholeSourcePending(const void* reader,const WholeSourceV2::Source& source,const WholeSourceV2::Ticket& ticket) noexcept {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  const auto fail = [&]() noexcept {
    s.wholeFailed = true;
    s.wholeInput.reset();
    s.wholeInputOwner.reset();
    s.wholeSourceOwner.reset();
  };
  if (!wholeSourceSelected(reader) || s.wholePending || s.wholeFinished ||
      s.wholeInput) {
    fail();
    return;
  }
    s.wholePending=true;dxfRW::DxfReadContext live;
    if(!s.entitiesReadInput->getDxfReadContext(live)||!cData->m_entitiesContainerIdentity.value
        ||source.state()!=WholeSourceV2::State::ThroughEof||source.version()!=live.sourceVersion
        ||source.binary()!=live.binary||live.codecCodePage.size()>2048u||live.declaration.size()>2048u) {fail();return;}
    try {
        auto copy=ticket.verifiedCopy(source,reader);if(!copy) {fail();return;}
        using Input=dx_data::TableDxfSourceCapture::WholeSourceInput;
        auto input=std::make_shared<Input>();input->container=cData;input->generation=s.generation;
        input->containerId=cData->m_entitiesContainerIdentity.value;input->codec=reader;
        auto& context=input->context;context.sourceVersion=live.sourceVersion;context.codecVersion=live.codecVersion;
        context.codecCodePage=live.codecCodePage;context.declaration=live.declaration;context.hasDeclaration=live.hasDeclaration;
        context.compatibilityProfile=live.compatibilityProfile;context.textEncoding=live.textEncoding;
        context.codePagePolicy=live.codePagePolicy;context.applyExtrusion=live.applyExtrusion;context.binary=live.binary;context.captured=true;
        input->source=std::move(copy);s.wholeSourceOwner=input->source;
        s.wholeInput=std::move(input);s.wholeInputOwner=s.wholeInput;
    } catch(...) {fail();}
}
void dx_iface::wholeSourceFinished(const void* reader,const WholeSourceV2::FinishToken& token) noexcept {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  dxfRW::DxfReadContext live;
  bool context = false;
  if (s.wholeInput && s.entitiesReadInput &&
      s.entitiesReadInput->getDxfReadContext(live)) {
    const auto &saved = s.wholeInput->context;
    context = saved.captured && saved.sourceVersion == live.sourceVersion &&
              saved.codecVersion == live.codecVersion &&
              std::string_view(saved.codecCodePage) == live.codecCodePage &&
              std::string_view(saved.declaration) == live.declaration &&
              saved.hasDeclaration == live.hasDeclaration &&
              saved.compatibilityProfile == live.compatibilityProfile &&
              saved.textEncoding == live.textEncoding &&
              saved.codePagePolicy == live.codePagePolicy &&
              saved.applyExtrusion == live.applyExtrusion &&
              saved.binary == live.binary;
  }
    if(!wholeSourceSelected(reader)||s.wholeFinished||!s.wholePending||!s.wholeInput||!token.validFor(reader)||!context) {
        s.wholeFailed=true;s.wholeInput.reset();s.wholeInputOwner.reset();s.wholeSourceOwner.reset();return;
    }
    s.wholeFinished=true;
}

bool dx_iface::wantsDxfIdentitySource() const {
    return tableSourceCaptureOpen()&&cData->m_tableDxfSource.entitiesReadInput;
}

void dx_iface::addDxfIdentitySource(const DRW_DxfIdentitySource& value) {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  const auto fail = [&]() {
    s.identityCaptureFailed = true;
    if (s.legacyIdentityObservation) {
      s.legacyIdentityCaptureFailed = true;
      s.legacyIdentityObservation.reset();
      s.legacyIdentityObservationOwner.reset();
      s.legacyIdentityContextSnapshot.reset();
      s.legacyIdentitySourceOwner.reset();
      s.legacyIdentityReadInput = nullptr;
      s.legacyIdentityBytes = s.legacyIdentityWork = 0u;
    }
  };
  dxfRW::DxfReadContext live;
  if (!tableSourceCaptureOpen() || !s.entitiesReadInput ||
      !s.entitiesReadInput->getDxfReadContext(live)) {
    fail();
    return;
  }
    if(live.sourceVersion==DRW::AC1018 && m_legacyIdentityObservationEnabled) {
        const auto legacyFail=[&](){
            s.legacyIdentityCaptureFailed=true;
            s.legacyIdentityObservation.reset();s.legacyIdentityObservationOwner.reset();
            s.legacyIdentityContextSnapshot.reset();s.legacyIdentitySourceOwner.reset();
            s.legacyIdentityReadInput=nullptr;
            s.legacyIdentityBytes=s.legacyIdentityWork=0u;
        };
        const auto ticket=s.entitiesReadInput->dxfIdentityDeliveryTicket(value);
        if(s.legacyIdentityCaptureFailed||s.contextFailed||!ticket||s.generation!=1u
            ||s.generation!=cData->importGeneration||s.legacyIdentityObservation
            ||s.entitiesReadInput->getDxfIdentitySourceView()!=&value
            ||value.status!=DRW_DxfIdentitySource::Status::Complete
            ||value.version!=live.sourceVersion||value.binary!=live.binary
            ||live.codecVersion!=DRW::AC1015||live.codecCodePage.size()>128u
            ||!cData->m_entitiesContainerIdentity.value) {legacyFail();return;}
        using Input=dx_data::TableDxfSourceCapture::IdentityInput;
        using Context=dx_data::TableDxfSourceCapture::EntitiesReadContext;
        // Charge count-dependent work before iterating any producer-controlled
        // rows. The logical quota is independent of allocator capacity/RSS.
        std::size_t bytes=sizeof(Input)+sizeof(value)+2u*sizeof(Context)+32u*sizeof(void*),work=0u;
        if(!addAssociativeSlotBytes(value.sections.size(),sizeof(DRW_DxfIdentitySource::SectionSource),bytes)
            ||!addAssociativeSlotBytes(value.records.size(),sizeof(DRW_DxfIdentitySource::Record),bytes)
            ||!addAssociativeSlotBytes(value.candidates.size(),sizeof(DRW_DxfIdentitySource::Candidate),bytes)
            ||!addAssociativeSlotBytes(value.sections.size(),128u,work)
            ||!addAssociativeSlotBytes(value.records.size(),128u,work)
            ||!addAssociativeSlotBytes(value.candidates.size(),128u,work)
            ||bytes>s.maxIdentityBytes||work>s.maxIdentityWork) {legacyFail();return;}
        const auto text=[&](std::string_view v) {
            return addAssociativeRetainedBytes(v.size(),bytes)
                &&addAssociativeRetainedBytes(v.size(),work)
                &&bytes<=s.maxIdentityBytes&&work<=s.maxIdentityWork;
        };
        if(!text(live.codecCodePage)||!text(live.declaration)
            ||!text(live.codecCodePage)||!text(live.declaration)) {legacyFail();return;}
        for(const auto& row:value.sections)if(!text(row.name)) {legacyFail();return;}
        for(const auto& row:value.records)if(!text(row.name)||!text(row.tableName)) {legacyFail();return;}
        for(const auto& row:value.candidates)if(!text(row.lexeme)||!text(row.rawValue)) {legacyFail();return;}
        if(!addAssociativeRetainedBytes(bytes,work)||work>s.maxIdentityWork) {legacyFail();return;}
        try {
            auto context=std::make_shared<Context>();context->sourceVersion=live.sourceVersion;context->codecVersion=live.codecVersion;
            context->codecCodePage=live.codecCodePage;context->declaration=live.declaration;context->hasDeclaration=live.hasDeclaration;
            context->compatibilityProfile=live.compatibilityProfile;context->textEncoding=live.textEncoding;context->codePagePolicy=live.codePagePolicy;
            context->binary=live.binary;context->applyExtrusion=live.applyExtrusion;context->captured=true;
            auto snapshot=std::make_shared<const Context>(*context);
            auto input=std::make_shared<Input>();input->container=cData;input->generation=s.generation;
            input->containerId=cData->m_entitiesContainerIdentity.value;input->context=std::move(context);
            input->deliveryTicket=ticket;
            input->source=std::make_shared<const DRW_DxfIdentitySource>(value);
            s.legacyIdentityBytes=bytes;s.legacyIdentityWork=work;
            s.legacyIdentityContextSnapshot=std::move(snapshot);
            s.legacyIdentitySourceOwner=input->source;
            s.legacyIdentityReadInput=s.entitiesReadInput;
            s.legacyIdentityObservation=std::move(input);s.legacyIdentityObservationOwner=s.legacyIdentityObservation;
        }catch(...) {legacyFail();}
        return;
    }
    if(live.sourceVersion==DRW::AC1018 && !legacyPlotAc1018Enabled())return;
    if(s.entitiesReadInput->getDxfIdentitySourceView()!=&value||s.identityInput) {fail();return;}
    const bool legacyRootProfile = live.sourceVersion == DRW::AC1015 || live.sourceVersion == DRW::AC1018;
    if(live.sourceVersion==DRW::AC1018)s.legacyPlotAc1018Selected=true;
    if(!legacyRootProfile && (live.sourceVersion<DRW::AC1021||live.sourceVersion>DRW::AC1032))return;
    if(value.status!=DRW_DxfIdentitySource::Status::Complete||value.version!=live.sourceVersion||value.binary!=live.binary
        ||live.codecVersion!=(legacyRootProfile?DRW::AC1015:DRW::AC1021)||live.codecCodePage.size()>128u||!cData->m_entitiesContainerIdentity.value) {fail();return;}
    using Input=dx_data::TableDxfSourceCapture::IdentityInput;using Audit=dx_data::TableDxfSourceCapture::IdentityAudit;
    using Context=dx_data::TableDxfSourceCapture::EntitiesReadContext;
    std::size_t bytes=sizeof(Input)+sizeof(Audit)+sizeof(value)+sizeof(Context)+32u*sizeof(void*),work=0u;
    const auto text=[&](std::string_view v){return addAssociativeRetainedBytes(v.size(),bytes);};
    if(!addAssociativeSlotBytes(value.sections.size(),sizeof(DRW_DxfIdentitySource::SectionSource),bytes)
        ||!addAssociativeSlotBytes(value.records.size(),sizeof(DRW_DxfIdentitySource::Record)+sizeof(std::pair<const std::uint64_t,std::size_t>)+8u*sizeof(void*),bytes)
        ||!addAssociativeSlotBytes(value.candidates.size(),sizeof(DRW_DxfIdentitySource::Candidate),bytes)
        ||!addAssociativeSlotBytes(value.sections.size()+value.records.size()+value.candidates.size(),128u,work)
        ||!text(live.codecCodePage)||!text(live.declaration)) {fail();return;}
    for(const auto& row:value.sections)if(!text(row.name)) {fail();return;}
    for(const auto& row:value.records)if(!text(row.name)||!text(row.tableName)) {fail();return;}
    for(const auto& row:value.candidates)if(!text(row.lexeme)||!text(row.rawValue)) {fail();return;}
    if(!addAssociativeRetainedBytes(bytes,work)||bytes>s.maxIdentityBytes||work>s.maxIdentityWork) {fail();return;}
    s.identityBytes=bytes;s.identityWork=work;
    try {
        auto context=std::make_shared<Context>();context->sourceVersion=live.sourceVersion;context->codecVersion=live.codecVersion;
        context->codecCodePage=live.codecCodePage;context->declaration=live.declaration;context->hasDeclaration=live.hasDeclaration;
        context->compatibilityProfile=live.compatibilityProfile;context->textEncoding=live.textEncoding;context->codePagePolicy=live.codePagePolicy;
        context->binary=live.binary;context->applyExtrusion=live.applyExtrusion;context->captured=true;
        auto input=std::make_shared<Input>();input->container=cData;input->generation=s.generation;input->containerId=cData->m_entitiesContainerIdentity.value;
        input->context=std::move(context);input->source=std::make_shared<const DRW_DxfIdentitySource>(value);
        s.identityInput=std::move(input);s.identityInputOwner=s.identityInput;
    }catch(...) {fail();}
}

void dx_iface::finishIdentitySourceAudit(dx_data& data) noexcept {
    auto& s=data.m_tableDxfSource;if(s.identityCaptureFailed||!s.identityInput)return;
    using Source=DRW_DxfIdentitySource;using Audit=dx_data::TableDxfSourceCapture::IdentityAudit;
    try {
        const auto& source=*s.identityInput->source;auto audit=std::make_shared<Audit>();audit->input=s.identityInput;
        audit->unknown=source.unmatchedAdmissions;
        for(const auto& section:source.sections)if(section.kind==Source::Section::Other)++audit->unknown;
        std::size_t cursor=0u;
        for(std::size_t index=0u;index<source.records.size();++index) {
            const auto& record=source.records[index];
            if(record.section>=source.sections.size()||record.firstCandidate<cursor||record.firstCandidate>source.candidates.size()
                ||record.candidates>source.candidates.size()-record.firstCandidate) {++audit->unknown;continue;}
            // A section's unframed candidates cannot disappear between records.
            while(cursor<record.firstCandidate) {++audit->unknown;++cursor;}
            bool dimstyle=false;
            if(record.kind==Source::Kind::TableRecord) {
                if(record.table>=source.records.size()||source.records[record.table].kind!=Source::Kind::TableControl
                    ||source.records[record.table].section!=record.section
                    ||!dx_block_membership::equal(record.name,source.records[record.table].tableName))++audit->unknown;
                else dimstyle=asciiIdentifierEquals(record.name,"DIMSTYLE");
            }
            if(record.kind==Source::Kind::Unclassified)++audit->unknown;
            std::size_t self=0u;std::uint64_t identity=0u;
            const auto end=record.firstCandidate+record.candidates;
            for(;cursor<end;++cursor) {
                const auto& candidate=source.candidates[cursor];
                if(candidate.record!=index||candidate.section!=record.section) {++audit->unknown;continue;}
                if(candidate.scope==Source::Scope::Application) {++audit->opaque;continue;}
                if(candidate.scope!=Source::Scope::Outer) {++audit->unknown;continue;}
                if(dimstyle&&candidate.code==5) {++audit->dimstyleNames;continue;}
                if(candidate.code!=(dimstyle?105:5)) {++audit->unknown;continue;}
                ++self;std::uint64_t value=0u;
                const auto& text=candidate.lexeme;
                if(text.empty()||text.size()>16u) {++audit->unknown;continue;}
                const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value,16);
                if(parsed.ec!=std::errc{}||parsed.ptr!=text.data()+text.size()) {++audit->unknown;continue;}
                identity=value;
                if(candidate.admission==Source::Admission::Accepted)++audit->admitted;
                else if(candidate.admission==Source::Admission::None)++audit->unobserved;
                else if(candidate.admission==Source::Admission::Duplicate)++audit->duplicateAdmissions;
                else ++audit->unknown;
            }
            if(self!=1u||!identity) {++audit->missing;continue;}
            if(!audit->identities.emplace(identity,index).second)++audit->duplicates;
        }
        while(cursor<source.candidates.size()) {++audit->unknown;++cursor;}
        audit->namespaceReady=source.status==Source::Status::Complete&&source.eofMarker.ordinal&&!audit->missing&&!audit->duplicates&&!audit->duplicateAdmissions&&!audit->unknown;
        s.identityAudit=std::move(audit);s.identityAuditOwner=s.identityAudit;
    }catch(...) {s.identityCaptureFailed=true;}
}

void dx_iface::observeStructuralSource(const DRW_TableEntry& value,bool source,const DRW_RawDxfObject* raw,
                                       bool legacyBlockOptIn) noexcept {
  if (!tableSourceCaptureOpen())
    return;
  auto &s = cData->m_tableDxfSource;
  if (s.structuralCaptureFailed)
    return;
  const auto fail = [&]() { s.structuralCaptureFailed = true; };
  dxfRW::DxfStructuralSourceView view;
  dxfRW::DxfReadContext live;
  using V = dxfRW::DxfStructuralSourceView;
  if (!s.entitiesReadInput ||
      !s.entitiesReadInput->getDxfStructuralSourceView(view)) {
    if (source || s.structuralPending.count(value.handle))
      fail();
    return;
  }
    if(!s.entitiesReadInput->getDxfReadContext(live))return;
    const bool block=view.kind==V::Kind::BlockRecord;
    const bool legacyBlock=live.sourceVersion==DRW::AC1018&&block;
    const auto extensionOwner=s.legacyBlockRecordExtensionDictionaries.find(value.handle);
    const auto dictionaryOwner=s.legacyBlockRecordDictionaryOwners.find(value.handle);
    const bool legacyDictionary=live.sourceVersion==DRW::AC1018
        &&view.kind==V::Kind::Dictionary
        &&(extensionOwner!=s.legacyBlockRecordExtensionDictionaries.end()
            ||dictionaryOwner!=s.legacyBlockRecordDictionaryOwners.end());
    const std::uint32_t expectedDictionaryOwner=extensionOwner!=s.legacyBlockRecordExtensionDictionaries.end()
        ?extensionOwner->second:(dictionaryOwner!=s.legacyBlockRecordDictionaryOwners.end()?dictionaryOwner->second:0u);
    const bool legacyRoot=(live.sourceVersion==DRW::AC1015 || (live.sourceVersion==DRW::AC1018 && legacyPlotAc1018Enabled()))&&view.kind==V::Kind::RootDictionary
        &&value.handle==0xCu&&value.parentHandle==0u;
    const bool legacy=legacyBlock||legacyDictionary||legacyRoot;
    if(legacyBlock) {
        if(source?!legacyBlockOptIn:s.structuralPending.count(value.handle)==0u)return;
    } else if(!legacyDictionary&&!legacyRoot&&(live.sourceVersion<DRW::AC1021||live.sourceVersion>DRW::AC1032))return;
    if(view.model!=&value||view.phase!=(source?V::Phase::Source:V::Phase::Typed)||(source&&view.source!=raw)
        ||!value.handle||!view.source||view.source->handle!=value.handle||view.source->parentHandle!=value.parentHandle
        ||view.source->m_version!=live.sourceVersion||view.source->hasRawValues==live.binary
        ||live.codecVersion!=(legacy?DRW::AC1015:DRW::AC1021)||live.codecCodePage.size()>128u
        ||(legacyDictionary&&(!expectedDictionaryOwner||value.parentHandle!=expectedDictionaryOwner
            ||view.source->parentHandle!=expectedDictionaryOwner))
        ||(block?(typeid(value)!=typeid(DRW_Block_Record)||value.tType!=DRW::BLOCK_RECORD):
                   ((view.kind!=V::Kind::RootDictionary&&view.kind!=V::Kind::Dictionary)||typeid(value)!=typeid(DRW_Dictionary)||value.tType!=DRW::DICTIONARY))) {fail();return;}
    const bool first=block?source:!source;
    dxfRW::DxfObjectPhysicalSourceView physical;
    if(!block&&(!s.entitiesReadInput->getDxfObjectPhysicalSourceView(physical)||physical.model!=&value||physical.source!=view.source
        ||physical.kind!=(view.kind==V::Kind::RootDictionary?decltype(physical.kind)::RootDictionary:decltype(physical.kind)::Dictionary)
        ||physical.phase!=(source?decltype(physical.phase)::Source:decltype(physical.phase)::Typed))){fail();return;}
    const auto resource=s.resources.find(value.handle);
    if(resource==s.resources.end()||resource->second.family!=(block?dx_tableResourceFamily::BlockRecord:dx_tableResourceFamily::Dictionary)) {fail();return;}
    const auto& row=resource->second;
    const auto state=std::make_pair(view.originalPendingXdata,view.originalCoordinateMask);
    try {
        if(first) {
            if(s.structuralInputs.count(value.handle)||s.structuralPending.count(value.handle)||s.structuralRecords>=s.maxStructuralRecords
                ||!cData->m_entitiesContainerIdentity.value) {fail();return;}
            using Input=dx_data::TableDxfSourceCapture::StructuralInput;using Context=dx_data::TableDxfSourceCapture::EntitiesReadContext;
            std::size_t bytes=sizeof(Input)+sizeof(dx_data::TableDxfSourceCapture::StructuralPending)+sizeof(dx_data::TableDxfSourceCapture::StructuralAudit)
                +sizeof(Context)+64u*sizeof(void*);
            if(!addAssociativeRetainedBytes(live.codecCodePage.size(),bytes)||!addAssociativeRetainedBytes(live.declaration.size(),bytes)
                ||(physical.physical&&!addAssociativeRetainedBytes(physical.physical->bytes,bytes))
                ||s.structuralBytes>s.maxStructuralBytes||bytes>s.maxStructuralBytes-s.structuralBytes
                ||s.structuralWork>s.maxStructuralWork||bytes>s.maxStructuralWork-s.structuralWork) {fail();return;}
            s.structuralBytes+=bytes;s.structuralWork+=bytes;++s.structuralRecords;
            auto context=std::make_shared<Context>();context->sourceVersion=live.sourceVersion;context->codecVersion=live.codecVersion;
            context->codecCodePage=live.codecCodePage;context->declaration=live.declaration;context->hasDeclaration=live.hasDeclaration;
            context->compatibilityProfile=live.compatibilityProfile;context->textEncoding=live.textEncoding;context->codePagePolicy=live.codePagePolicy;
            context->binary=live.binary;context->applyExtrusion=live.applyExtrusion;context->captured=true;
            dx_data::TableDxfSourceCapture::StructuralPending pending;
            auto& in=pending.input;in.container=cData;in.generation=s.generation;in.containerId=cData->m_entitiesContainerIdentity.value;
            in.kind=view.kind;in.originalState=state;in.context=std::move(context);in.model=row.model;in.raw=row.raw;
            in.physical=physical.physical;in.physicalOwner=in.physical;in.physicalStatus=physical.status;
            pending.model=&value;pending.raw=view.source;s.structuralPending.emplace(value.handle,std::move(pending));return;
        }
        const auto found=s.structuralPending.find(value.handle);
        if(found==s.structuralPending.end()) {fail();return;}
        auto& pending=found->second;auto& in=pending.input;
        if(legacy&&(!in.context||!in.context->captured
            ||std::tie(in.context->sourceVersion,in.context->codecVersion,in.context->codecCodePage,in.context->declaration,
                in.context->hasDeclaration,in.context->compatibilityProfile,in.context->textEncoding,in.context->codePagePolicy,
                in.context->applyExtrusion,in.context->binary)
              !=std::tie(live.sourceVersion,live.codecVersion,live.codecCodePage,live.declaration,live.hasDeclaration,
                live.compatibilityProfile,live.textEncoding,live.codePagePolicy,live.applyExtrusion,live.binary))) {fail();return;}
        if(pending.model!=&value||pending.raw!=view.source||in.kind!=view.kind||in.originalState!=state||!row.model||!row.raw
            ||in.physicalStatus!=physical.status||in.physical.get()!=physical.physical.get()
            ||in.physical.owner_before(physical.physical)||physical.physical.owner_before(in.physical)
            ||(in.model&&(in.model.get()!=row.model.get()||in.model.owner_before(row.model)||row.model.owner_before(in.model)))
            ||(in.raw&&(in.raw.get()!=row.raw.get()||in.raw.owner_before(row.raw)||row.raw.owner_before(in.raw)))) {fail();return;}
        std::size_t modelBytes=0u,items=0u,rawBytes=0u;
        if(!estimateTableResourceBytes(row.family,value,modelBytes,items)||!estimateRawDxfObjectBytes(*view.source,rawBytes)
            ||!addAssociativeRetainedBytes(rawBytes,modelBytes)||s.structuralWork>s.maxStructuralWork
            ||modelBytes>s.maxStructuralWork-s.structuralWork) {fail();return;}
        s.structuralWork+=modelBytes;in.model=row.model;in.raw=row.raw;
        in.paired=retainedRawDxfObjectsEqual(*row.raw,*view.source)&&DRW::internal::DxfBlockRecordDecoder::observeCommonState(value)==state
            &&(block?blockRecordSourceEqual(static_cast<const DRW_Block_Record&>(value),static_cast<const DRW_Block_Record&>(*row.model),live.sourceVersion):
                standardDwgModelsEqual(value,*row.model,live.sourceVersion,dwgObjType::DICTIONARY));
        if(legacyBlock&&in.paired&&!state.first&&!state.second) {
            // Precharge reconstruction, decoder model and per-record work.
            std::size_t bytes=0u,work=8192u;
            if(!addAssociativeSlotBytes(rawBytes,3u,bytes)||!addAssociativeRetainedBytes(modelBytes,bytes)
                ||!addAssociativeRetainedBytes(bytes,work)||!addAssociativeSlotBytes(row.raw->groups.size(),64u,work)
                ||s.structuralBytes>s.maxStructuralBytes||bytes>s.maxStructuralBytes-s.structuralBytes
                ||s.structuralWork>s.maxStructuralWork||work>s.maxStructuralWork-s.structuralWork) {fail();return;}
            s.structuralBytes+=bytes;s.structuralWork+=work;
            std::string body;if(!tableResourceSourceBody(*row.raw,s.maxStructuralBytes,body)){fail();return;}
            dxfRW::DxfObjectsWriteView replayView{};replayView.bytes=body;replayView.version=row.raw->m_version;
            replayView.binary=!row.raw->hasRawValues;replayView.codePage=in.context->codecCodePage;
            replayView.compatibilityProfile=in.context->compatibilityProfile;
            dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
            auto budget=std::make_shared<DxfReadRetainedBudget>(s.maxStructuralBytes);
            auto reader=dx_standard_output::readerFor(input,replayView,budget);if(!reader){fail();return;}
            reader->setDxfTextEncoding(in.context->textEncoding);reader->setDxfCodePagePolicy(in.context->codePagePolicy);
            reader->setSemanticStringMode(true);reader->setRecordBudget(row.raw->groups.size());
            reader->setTypedVariantNodeBudget(row.raw->groups.size());reader->setDecodeWorkBudget(s.maxStructuralWork-s.structuralWork);
            DRW_Block_Record parsed;DRW::internal::DxfBlockRecordDecoder decoder(parsed,reader);int code=0;bool decoded=true;
            while(buffer.position()<body.size())
                if(!reader->readRec(&code)||code==0||!decoder.parseCode(code,reader)){decoded=false;break;}
            s.structuralWork+=reader->decodeWorkCount();
            if(budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()
                ||reader->inputByteBudgetExceeded()||reader->decodeWorkBudgetExceeded()||reader->typedVariantNodeBudgetExceeded()) {fail();return;}
            in.legacyBlockRecordReplayMatched=decoded&&reader->recordCount()==row.raw->groups.size()
                &&decoder.finish(row.raw->m_version)&&DRW::internal::DxfBlockRecordDecoder::observeCommonState(parsed)==state
                &&blockRecordSourceEqual(parsed,static_cast<const DRW_Block_Record&>(*row.model),row.raw->m_version);
            if(in.legacyBlockRecordReplayMatched) {
                // Charge the separate field inventory before any vector
                // allocation or inspection; refusal is not graph authority.
                std::size_t profileBytes=8u*sizeof(void*),profileWork=1024u;
                if(!addAssociativeSlotBytes(row.raw->groups.size(),sizeof(dx_legacy_block_record_source::Span),profileBytes)
                    ||!addAssociativeSlotBytes(rawBytes,4u,profileWork)
                    ||!addAssociativeSlotBytes(row.raw->groups.size(),64u,profileWork)
                    ||s.structuralBytes>s.maxStructuralBytes||profileBytes>s.maxStructuralBytes-s.structuralBytes
                    ||s.structuralWork>s.maxStructuralWork||profileWork>s.maxStructuralWork-s.structuralWork) {fail();return;}
                s.structuralBytes+=profileBytes;s.structuralWork+=profileWork;
                in.legacyBlockRecordProfile=dx_legacy_block_record_source::audit(*row.raw);
                if(m_legacyIdentityObservationEnabled&&in.legacyBlockRecordProfile.complete()) {
                    const auto target=std::find_if(in.legacyBlockRecordProfile.spans.begin(),in.legacyBlockRecordProfile.spans.end(),
                        [](const auto& span){return span.role==dx_legacy_block_record_source::Role::ExtensionDictionary;});
                    if(target==in.legacyBlockRecordProfile.spans.end()) {fail();return;}
                    std::size_t bindingBytes=sizeof(std::pair<const std::uint32_t,std::uint32_t>)+4u*sizeof(void*);
                    constexpr std::size_t bindingWork=128u;
                    if(s.structuralBytes>s.maxStructuralBytes||bindingBytes>s.maxStructuralBytes-s.structuralBytes
                        ||s.structuralWork>s.maxStructuralWork||bindingWork>s.maxStructuralWork-s.structuralWork) {fail();return;}
                    try {
                        const auto inserted=s.legacyBlockRecordExtensionDictionaries.emplace(target->handle,row.raw->handle);
                        if(!inserted.second)inserted.first->second=0u;
                    } catch(...) {fail();return;}
                    s.structuralBytes+=bindingBytes;s.structuralWork+=bindingWork;
                }
            }
        }
        in.index=s.structuralInputOwners.size();
        auto input=std::make_shared<const dx_data::TableDxfSourceCapture::StructuralInput>(std::move(in));
        s.structuralInputs.emplace(value.handle,input);s.structuralInputOwners.push_back(input);s.structuralPending.erase(found);
        if(legacyDictionary&&input->paired) {
            const auto* dictionary=dynamic_cast<const DRW_Dictionary*>(input->model.get());
            if(!dictionary||!dictionary->hasCompleteDxfEntries()) {fail();return;}
            for(const auto& entry:dictionary->m_entries) {
                if(entry.m_dxfHandleCode!=DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                    ||!entry.m_handle||entry.m_handle==DRW::NoHandle)continue;
                std::size_t bytes=sizeof(std::pair<const std::uint32_t,std::uint32_t>)+4u*sizeof(void*);
                constexpr std::size_t work=128u;
                if(s.structuralBytes>s.maxStructuralBytes||bytes>s.maxStructuralBytes-s.structuralBytes
                    ||s.structuralWork>s.maxStructuralWork||work>s.maxStructuralWork-s.structuralWork) {fail();return;}
                const auto inserted=s.legacyBlockRecordDictionaryOwners.emplace(entry.m_handle,dictionary->handle);
                if(!inserted.second)inserted.first->second=0u;
                s.structuralBytes+=bytes;s.structuralWork+=work;
            }
        }
    }catch(...) {fail();}
}

namespace {
bool legacyAttdefEmptyExtensionDictionaryBodyMatches(const DRW_Dictionary& model,
        const DRW_RawDxfObject& raw,std::uint32_t handle,std::uint32_t owner,bool binary) noexcept {
    if(typeid(model)!=typeid(DRW_Dictionary)||model.handle!=handle||model.parentHandle!=owner
        ||model.hardOwner!=1||model.cloning!=1||!model.m_entries.empty()||model.countCap
        ||!model.hasCompleteDxfEntries()||raw.m_version!=DRW::AC1018||raw.hasRawValues==binary
        ||raw.name!="DICTIONARY"||raw.handle!=handle||raw.parentHandle!=owner
        ||raw.groups.size()!=5u||raw.groups.size()!=raw.rawValues.size())return false;
    const std::array<int,5> codes{{5,330,100,280,281}};
    for(std::size_t i=0u;i<codes.size();++i)if(raw.groups[i].code()!=codes[i])return false;
    std::uint32_t self=0u,actualOwner=0u;
    return dx_legacy_block_record_source::handle(raw.groups[0],self)&&self==handle
        &&dx_legacy_block_record_source::handle(raw.groups[1],actualOwner)&&actualOwner==owner
        &&dx_legacy_block_record_source::text(raw.groups[2])=="AcDbDictionary"
        &&raw.groups[3].type()==DRW_Variant::INTEGER&&raw.groups[3].i_val()==model.hardOwner
        &&raw.groups[4].type()==DRW_Variant::INTEGER&&raw.groups[4].i_val()==model.cloning;
}

bool legacyAttdefEmptyExtensionDictionaryModelMatches(const DRW_Dictionary& actual,
        const DRW_Dictionary& expected,std::uint32_t handle,std::uint32_t owner) noexcept {
    const auto selectedBody=[](const DRW_Dictionary& value,std::uint32_t self,std::uint32_t parent) noexcept {
        return typeid(value)==typeid(DRW_Dictionary)&&value.tType==DRW::DICTIONARY
            &&value.handle==self&&value.parentHandle==parent&&value.name.empty()&&value.flags==0
            &&value.extData.empty()&&value.appData.empty()&&value.reactorHandles.empty()
            &&value.xDictHandle==0u&&value.extensionDictionaryFlag()==0u&&value.reactorCount()==0
            &&value.m_entries.empty()&&!value.countCap&&value.hardOwner==1&&value.cloning==1
            &&value.hasCompleteDxfEntries();
    };
    return selectedBody(actual,handle,owner)&&selectedBody(expected,handle,owner)
        &&actual.hasCompleteDwgEntries()==expected.hasCompleteDwgEntries()
        &&actual.sameSelectedDxfEntryState(expected);
}
}

bool dx_iface::legacyAttdefExtensionDictionaryLiveSource(const dx_data& data,
        std::uint32_t attdefHandle) noexcept {
    try {
        const auto& source=data.m_tableDxfSource;
        const auto same=[](const auto& a,const auto& b) noexcept {
            return a.get()==b.get()&&!a.owner_before(b)&&!b.owner_before(a);
        };
        const auto sameContext=[](const auto& a,const auto& b) noexcept {
            return a.captured&&b.captured&&std::tie(a.sourceVersion,a.codecVersion,a.codecCodePage,
                a.declaration,a.hasDeclaration,a.compatibilityProfile,a.textEncoding,a.codePagePolicy,
                a.binary,a.applyExtrusion)==std::tie(b.sourceVersion,b.codecVersion,b.codecCodePage,
                b.declaration,b.hasDeclaration,b.compatibilityProfile,b.textEncoding,b.codePagePolicy,
                b.binary,b.applyExtrusion);
        };
        if(source.version!=DRW::AC1018||source.generation!=data.importGeneration
            ||data.importGeneration!=1u||!source.successful||!source.closed||source.contextFailed
            ||source.legacyIdentityCaptureFailed||source.legacyAttdefScopeFailed
            ||source.resourceCaptureFailed||source.resourceProofCaptureFailed
            ||source.structuralCaptureFailed||data.dictionaryCaptureFailed
            ||data.dictionaries.size()>100000u||!source.legacyIdentityObservation
            ||source.reader||source.entitiesReadInput||!source.legacyIdentityContextSnapshot
            ||!same(source.legacyIdentityObservation,source.legacyIdentityObservationOwner)
            ||!same(source.legacyIdentityObservation->source,source.legacyIdentitySourceOwner))return false;
        const auto joined=source.legacyAttdefScopeJoins.find(attdefHandle);
        if(joined==source.legacyAttdefScopeJoins.end()||!joined->second)return false;
        const auto& join=*joined->second;
        const auto& identity=source.legacyIdentityObservation;
        if(!same(join.identity,identity)||!join.identity->source||!join.origin
            ||!identity->context||!identity->deliveryTicket||identity->container!=&data
            ||identity->generation!=source.generation||identity->containerId!=data.m_entitiesContainerIdentity.value
            ||identity->context->sourceVersion!=DRW::AC1018||identity->context->codecVersion!=DRW::AC1015
            ||identity->context->binary!=identity->source->binary
            ||!sameContext(*identity->context,*source.legacyIdentityContextSnapshot)
            ||join.origin->handle!=attdefHandle||!join.origin->blockRecord
            ||!join.extensionDictionaryModel||!join.extensionDictionaryStructural)return false;
        const auto handle=join.extensionDictionaryHandle;
        const auto owner=join.origin->blockRecord;
        if(!handle||join.extensionDictionary>=identity->source->records.size())return false;
        const auto edge=source.legacyBlockRecordExtensionDictionaries.find(handle);
        const auto structural=source.structuralInputs.find(handle);
        const auto resource=source.resources.find(handle);
        if(edge==source.legacyBlockRecordExtensionDictionaries.end()||edge->second!=owner
            ||structural==source.structuralInputs.end()||!same(structural->second,join.extensionDictionaryStructural)
            ||!structural->second||!structural->second->paired
            ||structural->second->kind!=dxfRW::DxfStructuralSourceView::Kind::Dictionary
            ||structural->second->physicalStatus!=DRW_DxfObjectPhysicalSource::Status::Complete
            ||structural->second->container!=&data||structural->second->generation!=source.generation
            ||structural->second->containerId!=identity->containerId||!structural->second->context
            ||!sameContext(*structural->second->context,*identity->context)
            ||structural->second->index>=source.structuralInputOwners.size()
            ||!same(structural->second,source.structuralInputOwners[structural->second->index])
            ||resource==source.resources.end()||resource->second.family!=dx_tableResourceFamily::Dictionary
            ||!same(structural->second->model,resource->second.model)
            ||!same(structural->second->raw,resource->second.raw)||!resource->second.raw)return false;
        if(structural->second->raw->handle!=handle||structural->second->raw->parentHandle!=owner)return false;
        const auto* structuralModel=dynamic_cast<const DRW_Dictionary*>(structural->second->model.get());
        const auto* resourceModel=dynamic_cast<const DRW_Dictionary*>(resource->second.model.get());
        const bool binary=identity->source->binary;
        if(!structuralModel||!resourceModel
            ||!legacyAttdefEmptyExtensionDictionaryBodyMatches(*join.extensionDictionaryModel,
                *resource->second.raw,handle,owner,binary)
            ||!legacyAttdefEmptyExtensionDictionaryModelMatches(*structuralModel,
                *join.extensionDictionaryModel,handle,owner)
            ||!legacyAttdefEmptyExtensionDictionaryModelMatches(*resourceModel,
                *join.extensionDictionaryModel,handle,owner))return false;
        const auto& physical=structural->second->physical;
        if(!physical||!same(physical,structural->second->physicalOwner)
            ||physical->version!=DRW::AC1018||physical->binary!=binary
            ||physical->name!="DICTIONARY"||physical->fields.size()!=5u)return false;
        std::size_t found=0u;
        for(const auto& dictionary:data.dictionaries)if(dictionary.handle==handle) {
            ++found;
            if(!legacyAttdefEmptyExtensionDictionaryModelMatches(dictionary,
                    *join.extensionDictionaryModel,handle,owner))return false;
        }
        return found==1u;
    } catch(...) {return false;}
}

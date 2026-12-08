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

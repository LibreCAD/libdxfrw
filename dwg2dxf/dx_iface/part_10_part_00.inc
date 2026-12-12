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
bool dx_iface::enableVerifiedTableCandidates(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable) noexcept {
    if (m_verifiedXRecordReadData || m_verifiedStyleControlSelected != 0u
        || m_verifiedLTypeControlSelected != 0u
        || xrecords.empty() || xrecords.size()>64u
        || tableContent==0u || tableContent==DRW::NoHandle
        || dataTable==0u || dataTable==DRW::NoHandle || tableContent==dataTable) return false;
    try {
        auto selected=xrecords;
        std::sort(selected.begin(),selected.end());
        if (std::any_of(selected.cbegin(),selected.cend(),[&](std::uint32_t h) {
                return h==0u || h==DRW::NoHandle || h==tableContent || h==dataTable;
            }) || std::adjacent_find(selected.cbegin(),selected.cend())!=selected.cend()) return false;
        m_verifiedXRecordSelected.swap(selected);
        m_verifiedTableContentSelected=tableContent;m_verifiedDataTableSelected=dataTable;
        m_verifiedTableGeometrySelected=0u;m_verifiedTableRoundtripSelected=false;m_verifiedTableRoundtripChildrenSelected=false;
        m_verifiedTableEntitySelected=0u;m_verifiedTableDictionarySelected=0u;m_verifiedReciprocalTableSelected=false;m_verifiedTableModelSelected=false;m_verifiedTableProjectionSelected=false;m_verifiedTableStyleSelected=0u;
        m_verifiedStyleDictionarySelected=0u;m_verifiedStyleXRecordSelected=0u;m_verifiedCellStyleMapSelected=0u;m_verifiedStyleXRecordRequired=false;m_verifiedCellStyleMapRequired=false;
        return true;
    } catch (...) {return false;}
}

bool dx_iface::enableVerifiedTableCandidates(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry) noexcept {
    if (m_verifiedXRecordReadData || m_verifiedLTypeControlSelected != 0u
        || xrecords.empty() || xrecords.size()>64u
        || tableContent==0u || tableContent==DRW::NoHandle
        || dataTable==0u || dataTable==DRW::NoHandle
        || tableGeometry==0u || tableGeometry==DRW::NoHandle
        || tableContent==dataTable || tableContent==tableGeometry || dataTable==tableGeometry) return false;
    try {
        auto selected=xrecords;std::sort(selected.begin(),selected.end());
        if (std::any_of(selected.cbegin(),selected.cend(),[&](std::uint32_t h) {
                return h==0u || h==DRW::NoHandle || h==tableContent || h==dataTable || h==tableGeometry;
            }) || std::adjacent_find(selected.cbegin(),selected.cend())!=selected.cend()) return false;
        m_verifiedXRecordSelected.swap(selected);
        m_verifiedTableContentSelected=tableContent;m_verifiedDataTableSelected=dataTable;
        m_verifiedTableGeometrySelected=tableGeometry;m_verifiedTableRoundtripSelected=false;m_verifiedTableRoundtripChildrenSelected=false;
        m_verifiedTableEntitySelected=0u;m_verifiedTableDictionarySelected=0u;m_verifiedReciprocalTableSelected=false;m_verifiedTableModelSelected=false;m_verifiedTableProjectionSelected=false;m_verifiedTableStyleSelected=0u;
        m_verifiedStyleDictionarySelected=0u;m_verifiedStyleXRecordSelected=0u;m_verifiedCellStyleMapSelected=0u;m_verifiedStyleXRecordRequired=false;m_verifiedCellStyleMapRequired=false;
        return true;
    } catch (...) {return false;}
}

bool dx_iface::enableVerifiedTableRoundtripCandidates(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry) noexcept {
    if (!enableVerifiedTableCandidates(xrecords,tableContent,dataTable,tableGeometry)) return false;
    m_verifiedTableRoundtripSelected=true;
    return true;
}

bool dx_iface::enableVerifiedTableRoundtripChildren(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t tableContent,std::uint32_t dataTable,std::uint32_t tableGeometry) noexcept {
    if (xrecords.size()!=10u || !enableVerifiedTableRoundtripCandidates(xrecords,tableContent,dataTable,tableGeometry))return false;
    m_verifiedTableRoundtripChildrenSelected=true;
    return true;
}

bool dx_iface::enableVerifiedTableExtensionDictionary(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary) noexcept {
    if(!entity || entity==DRW::NoHandle || !dictionary || dictionary==DRW::NoHandle
        || entity==dictionary || entity==content || entity==table || entity==geometry
        || dictionary==content || dictionary==table || dictionary==geometry
        || std::find(xrecords.cbegin(),xrecords.cend(),entity)!=xrecords.cend()
        || std::find(xrecords.cbegin(),xrecords.cend(),dictionary)!=xrecords.cend())return false;
    if(!enableVerifiedTableRoundtripChildren(xrecords,content,table,geometry))return false;
    m_verifiedTableEntitySelected=entity;m_verifiedTableDictionarySelected=dictionary;return true;
}

bool dx_iface::enableVerifiedTableReciprocalSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary) noexcept {
    if(!enableVerifiedTableExtensionDictionary(xrecords,content,table,geometry,entity,dictionary))return false;
    m_verifiedReciprocalTableSelected=true;return true;
}

bool dx_iface::enableVerifiedTableModelSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary) noexcept {
    if(!enableVerifiedTableReciprocalSource(xrecords,content,table,geometry,entity,dictionary))return false;
    m_verifiedTableModelSelected=true;return true;
}

bool dx_iface::wantsLegacyBlockRecordSource(DRW::Version version) const noexcept {
    return cData != nullptr && !cData->m_legacyBlockRecordSourceFailed
        && dx_legacy_dwg_wire::supported(version);
}

void dx_iface::legacyBlockRecordSourceFailed() noexcept {
    if (cData == nullptr) return;
    cData->m_legacyBlockRecordSourceFailed = true;
    cData->m_legacyBlockRecordSources.clear();
    cData->m_legacyBlockRecordSourceBytes = 0u;
}

void dx_iface::legacyBlockRecordSource(
        const DwgLegacyBlockRecordSourceTicket& ticket) noexcept {
    if (cData == nullptr || cData->m_legacyBlockRecordSourceFailed) return;
    constexpr std::size_t maxRecords = 10000u;
    constexpr std::size_t maxBytes = 16u * 1024u * 1024u;
    constexpr std::size_t perRecordOverhead = 256u;
    const auto size = ticket.frame().body().size();
    if (!dx_legacy_dwg_wire::supported(ticket.version())
        || cData->importGeneration == 0u || ticket.handle() == 0u
        || ticket.handle() == DRW::NoHandle || ticket.offset() != ticket.frame().offset()
        || ticket.space() != DRW_DwgFrameOffsetSpace::PhysicalFile
        || size == 0u || size > DwgLegacyBlockRecordSourceSink::MaxFrameBytes
        || cData->m_legacyBlockRecordSources.size() >= maxRecords
        || cData->m_legacyBlockRecordSourceBytes > maxBytes
        || size + perRecordOverhead > maxBytes - cData->m_legacyBlockRecordSourceBytes) {
        legacyBlockRecordSourceFailed();
        return;
    }
    try {
        dx_data::LegacyBlockRecordSource source;
        source.generation = cData->importGeneration;
        source.version = ticket.version(); source.handle = ticket.handle();
        source.offset = ticket.offset(); source.ordinal = ticket.ordinal();
        source.space = ticket.space(); source.body = ticket.frame().body();
        if (!cData->m_legacyBlockRecordSources.emplace(ticket.handle(), std::move(source)).second) {
            legacyBlockRecordSourceFailed();
            return;
        }
        cData->m_legacyBlockRecordSourceBytes += size + perRecordOverhead;
    } catch (...) {
        legacyBlockRecordSourceFailed();
    }
}

std::uint32_t dx_iface::verifiedTableCacheBlockRecordSelection()
        const noexcept {
    return m_verifiedTableProjectionSelected
        ? m_verifiedTableCacheBlockRecordSelected : 0u;
}

std::uint32_t dx_iface::verifiedTableCacheBlockSelection() const noexcept {
    return m_verifiedTableProjectionSelected
        ? m_verifiedTableCacheBlockSelected : 0u;
}

void dx_iface::verifiedTableCacheSource(
        const DwgVerifiedTableCacheSourceTicket& ticket) noexcept {
    auto *data = cData;
    const auto fail = [data]() noexcept {
        if (!data)
            return;
        try {
            auto capture = data->m_verifiedTableCacheSource
                ? std::make_shared<dx_data::VerifiedTableCacheSource>(
                    *data->m_verifiedTableCacheSource)
                : std::make_shared<dx_data::VerifiedTableCacheSource>();
            capture->failed = true;
            data->m_verifiedTableCacheSource = std::move(capture);
        } catch (...) {
            data->m_verifiedTableCacheSource.reset();
        }
    };
    if (!data || data->sourceFormat != dx_source_format::DWG
        || !m_verifiedTableProjectionSelected
        || m_verifiedTableCacheBlockRecordSelected == 0u
        || m_verifiedTableCacheBlockSelected == 0u
        || !data->m_verifiedXRecordImportToken
        || data->importGeneration == 0u || ticket.version() != DRW::AC1018
        || ticket.space() != DRW_DwgFrameOffsetSpace::DecodedBuffer
        || ticket.offset() != ticket.frame().offset()
        || ticket.frame().body().empty()
        || ticket.frame().body().size() > 64u * 1024u) {
        fail();
        return;
    }
    try {
        auto capture = data->m_verifiedTableCacheSource
            ? std::make_shared<dx_data::VerifiedTableCacheSource>(
                *data->m_verifiedTableCacheSource)
            : std::make_shared<dx_data::VerifiedTableCacheSource>();
        if (capture->failed
            || (capture->generation != 0u
                && (capture->generation != data->importGeneration
                    || capture->importToken != data->m_verifiedXRecordImportToken
                    || capture->selectedBlockRecord
                        != m_verifiedTableCacheBlockRecordSelected
                    || capture->selectedBlock
                        != m_verifiedTableCacheBlockSelected))
            || capture->frames.size() >= 2u) {
            capture->failed = true;
            data->m_verifiedTableCacheSource = std::move(capture);
            return;
        }
        if (capture->generation == 0u) {
            capture->generation = data->importGeneration;
            capture->importToken = data->m_verifiedXRecordImportToken;
            capture->selectedBlockRecord =
                m_verifiedTableCacheBlockRecordSelected;
            capture->selectedBlock = m_verifiedTableCacheBlockSelected;
        }
        dx_data::VerifiedTableCacheSourceFrame row;
        row.kind = ticket.kind();
        row.version = ticket.version();
        row.handle = ticket.handle();
        row.offset = ticket.offset();
        row.ordinal = ticket.ordinal();
        row.space = ticket.space();
        row.objectDataBitSize = ticket.frame().objectDataBitSize();
        row.handleStreamBitSize = ticket.frame().handleStreamBitSize();
        row.body = ticket.frame().body();
        if (ticket.kind() == DwgVerifiedTableCacheSourceKind::BlockRecord) {
            if (ticket.handle() != capture->selectedBlockRecord
                || ticket.blockRecordModel() == nullptr
                || ticket.blockModel() != nullptr
                || ticket.blockRecordModel()->handle != ticket.handle()
                || ticket.blockRecordModel()->name != "*T1"
                || ticket.blockRecordModel()->entityMapCount() != 15u) {
                capture->failed = true;
                data->m_verifiedTableCacheSource = std::move(capture);
                return;
            }
            row.blockRecordModel =
                std::make_shared<const DRW_Block_Record>(
                    *ticket.blockRecordModel());
        } else if (ticket.kind()
                   == DwgVerifiedTableCacheSourceKind::BlockEntity) {
            if (ticket.handle() != capture->selectedBlock
                || ticket.blockModel() == nullptr
                || ticket.blockRecordModel() != nullptr
                || ticket.blockModel()->handle != ticket.handle()
                || ticket.blockModel()->name != "*T1"
                || ticket.blockModel()->parentHandle
                    != capture->selectedBlockRecord) {
                capture->failed = true;
                data->m_verifiedTableCacheSource = std::move(capture);
                return;
            }
            row.blockModel = std::make_shared<const DRW_Block>(
                *ticket.blockModel());
        } else {
            capture->failed = true;
            data->m_verifiedTableCacheSource = std::move(capture);
            return;
        }
        for (const auto& prior : capture->frames) {
            if (prior.kind == row.kind || prior.handle == row.handle
                || prior.ordinal == row.ordinal
                || (prior.space == row.space && prior.offset == row.offset)) {
                capture->failed = true;
                data->m_verifiedTableCacheSource = std::move(capture);
                return;
            }
        }
        constexpr std::size_t maxBytes = 128u * 1024u;
        if (capture->retainedBytes > maxBytes
            || row.body.size() > maxBytes - capture->retainedBytes) {
            capture->failed = true;
            data->m_verifiedTableCacheSource = std::move(capture);
            return;
        }
        capture->retainedBytes += row.body.size();
        capture->frames.push_back(std::move(row));
        data->m_verifiedTableCacheSource = std::move(capture);
    } catch (...) {
        fail();
    }
}

bool dx_iface::enableVerifiedTableStyleSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style) noexcept {
    if(!style || style==DRW::NoHandle || style==content || style==table || style==geometry
        || style==entity || style==dictionary || std::find(xrecords.cbegin(),xrecords.cend(),style)!=xrecords.cend())return false;
    if(!enableVerifiedTableReciprocalSource(xrecords,content,table,geometry,entity,dictionary))return false;
    m_verifiedTableStyleSelected=style;return true;
}

bool dx_iface::enableVerifiedTableStyleDictionarySource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap) noexcept {
    const std::array<std::uint32_t,3> extra{{styleDictionary,styleXRecord,cellStyleMap}};
    for(std::size_t i=0;i<extra.size();++i) {
        const auto h=extra[i];if(!h || h==DRW::NoHandle || h==content || h==table || h==geometry
            || h==entity || h==dictionary || h==style || std::find(xrecords.cbegin(),xrecords.cend(),h)!=xrecords.cend())return false;
        for(std::size_t j=0;j<i;++j)if(h==extra[j])return false;
    }
    if(!enableVerifiedTableStyleSource(xrecords,content,table,geometry,entity,dictionary,style))return false;
    m_verifiedStyleDictionarySelected=styleDictionary;m_verifiedStyleXRecordSelected=styleXRecord;
    m_verifiedCellStyleMapSelected=cellStyleMap;return true;
}
bool dx_iface::enableVerifiedTableStyleXRecordSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap) noexcept {
    if(m_verifiedXRecordReadData || xrecords.size()!=10u || !styleXRecord
        || styleXRecord==DRW::NoHandle || std::find(xrecords.cbegin(),xrecords.cend(),styleXRecord)!=xrecords.cend())return false;
    try {
        auto selected=xrecords;selected.push_back(styleXRecord);std::sort(selected.begin(),selected.end());
        if(!enableVerifiedTableStyleDictionarySource(xrecords,content,table,geometry,entity,dictionary,style,
            styleDictionary,styleXRecord,cellStyleMap))return false;
        m_verifiedXRecordSelected.swap(selected);m_verifiedStyleXRecordRequired=true;return true;
    } catch(...) {return false;}
}
bool dx_iface::enableVerifiedTableCellStyleMapSource(const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,std::uint32_t cellStyleMap) noexcept {
    if(!enableVerifiedTableStyleXRecordSource(xrecords,content,table,geometry,entity,dictionary,style,
        styleDictionary,styleXRecord,cellStyleMap))return false;
    m_verifiedCellStyleMapRequired=true;return true;
}

bool dx_iface::enableVerifiedTableCellStyleResourceSource(
        const std::vector<std::uint32_t>& xrecords,
        std::uint32_t content,std::uint32_t table,std::uint32_t geometry,
        std::uint32_t entity,std::uint32_t dictionary,std::uint32_t style,
        std::uint32_t styleDictionary,std::uint32_t styleXRecord,
        std::uint32_t cellStyleMap,std::uint32_t styleControl,
        std::uint32_t styleRecord,std::uint32_t ltypeControl,
        std::uint32_t ordinaryLtype,std::uint32_t byBlockLtype,
        std::uint32_t byLayerLtype) noexcept {
    const std::array<std::uint32_t,6> resources{{styleControl,styleRecord,
        ltypeControl,ordinaryLtype,byBlockLtype,byLayerLtype}};
    const std::array<std::uint32_t,10> selected{{content,table,geometry,entity,
        dictionary,style,styleDictionary,styleXRecord,cellStyleMap,
        DRW::DwgNamedObjectsDictionaryHandle}};
    for(std::size_t i=0;i<resources.size();++i) {
        const auto handle=resources[i];
        if(!handle || handle==DRW::NoHandle
            || std::find(selected.cbegin(),selected.cend(),handle)!=selected.cend()
            || std::find(xrecords.cbegin(),xrecords.cend(),handle)!=xrecords.cend())
            return false;
        for(std::size_t j=0;j<i;++j)
            if(handle==resources[j])return false;
    }
    const bool noPriorResourceSelection=m_verifiedStyleControlSelected==0u
        &&m_verifiedStyleRecordSelected==0u&&m_verifiedLTypeControlSelected==0u
        &&m_verifiedLTypeOrdinarySelected==0u&&m_verifiedLTypeByBlockSelected==0u
        &&m_verifiedLTypeByLayerSelected==0u;
    const bool samePriorResourceSelection=m_verifiedStyleControlSelected==styleControl
        &&m_verifiedStyleRecordSelected==styleRecord
        &&m_verifiedLTypeControlSelected==ltypeControl
        &&m_verifiedLTypeOrdinarySelected==ordinaryLtype
        &&m_verifiedLTypeByBlockSelected==byBlockLtype
        &&m_verifiedLTypeByLayerSelected==byLayerLtype;
    if(!noPriorResourceSelection&&!samePriorResourceSelection)
        return false;
    m_verifiedStyleControlSelected=0u;m_verifiedStyleRecordSelected=0u;
    m_verifiedLTypeControlSelected=0u;m_verifiedLTypeOrdinarySelected=0u;
    m_verifiedLTypeByBlockSelected=0u;m_verifiedLTypeByLayerSelected=0u;
    if(!enableVerifiedTableCellStyleMapSource(xrecords,content,table,geometry,
            entity,dictionary,style,styleDictionary,styleXRecord,cellStyleMap)) {
        m_verifiedStyleControlSelected=styleControl;
        m_verifiedStyleRecordSelected=styleRecord;
        m_verifiedLTypeControlSelected=ltypeControl;
        m_verifiedLTypeOrdinarySelected=ordinaryLtype;
        m_verifiedLTypeByBlockSelected=byBlockLtype;
        m_verifiedLTypeByLayerSelected=byLayerLtype;
        return false;
    }
    m_verifiedStyleControlSelected=styleControl;
    m_verifiedStyleRecordSelected=styleRecord;
    m_verifiedLTypeControlSelected=ltypeControl;
    m_verifiedLTypeOrdinarySelected=ordinaryLtype;
    m_verifiedLTypeByBlockSelected=byBlockLtype;
    m_verifiedLTypeByLayerSelected=byLayerLtype;
    return true;
}
std::uint32_t dx_iface::verifiedStyleExtensionDictionarySelection() const noexcept {
    return m_verifiedStyleDictionarySelected && m_verifiedXRecordReadData && !m_verifiedXRecordFailed
        && m_verifiedXRecordReadToken && m_verifiedXRecordReadData->m_verifiedXRecordImportToken==m_verifiedXRecordReadToken
        && m_verifiedXRecordReadData->importGeneration==m_verifiedXRecordReadGeneration ? m_verifiedStyleDictionarySelected:0u;
}

bool dx_iface::wantsVerifiedTableEntityModel() const noexcept {
    return m_verifiedTableModelSelected && verifiedTableEntitySelection()!=0u;
}

std::uint32_t dx_iface::verifiedTableEntitySelection() const noexcept {
    return m_verifiedReciprocalTableSelected && m_verifiedXRecordReadData && !m_verifiedXRecordFailed
        && m_verifiedXRecordReadToken && m_verifiedXRecordReadData->m_verifiedXRecordImportToken==m_verifiedXRecordReadToken
        && m_verifiedXRecordReadData->importGeneration==m_verifiedXRecordReadGeneration ? m_verifiedTableEntitySelected:0u;
}

bool dx_iface::enableVerifiedXRecordSource(std::uint32_t handle) noexcept {
    try {
        return enableVerifiedXRecordSources(handle==0u ? std::vector<std::uint32_t>{}
                                                        : std::vector<std::uint32_t>{handle});
    } catch (...) { return false; }
}

bool dx_iface::wantsVerifiedXRecord(std::uint32_t handle) const noexcept {
    return m_verifiedXRecordReadData != nullptr && !m_verifiedXRecordFailed
        && m_verifiedXRecordReadToken
        && m_verifiedXRecordReadData->m_verifiedXRecordImportToken == m_verifiedXRecordReadToken
        && m_verifiedXRecordReadData->importGeneration == m_verifiedXRecordReadGeneration
        && std::binary_search(m_verifiedXRecordSelected.cbegin(),m_verifiedXRecordSelected.cend(),handle);
}

void dx_iface::verifiedXRecord(const DwgVerifiedXRecordTicket& ticket) noexcept {
    auto* data = m_verifiedXRecordReadData;
    if (!data || !wantsVerifiedXRecord(ticket.handle())
        || !std::binary_search(m_verifiedXRecordSelected.cbegin(),m_verifiedXRecordSelected.cend(),ticket.handle())
        || m_verifiedXRecordPending.size()>=m_verifiedXRecordSelected.size()
        || std::any_of(m_verifiedXRecordPending.cbegin(),m_verifiedXRecordPending.cend(),
            [&ticket](const dx_data::VerifiedXRecordSource& p) {
                return p.raw.m_handle==ticket.handle()
                    || p.publication.m_sourceMapOrdinal==ticket.ordinal()
                    || (p.publication.m_sourceOffsetSpace==ticket.space()
                        && p.publication.m_sourceOffset==ticket.offset());
            })) {
        m_verifiedXRecordFailed = true;
        return;
    }
    const auto found = data->m_standardDwgObjectFrames.find({data->importGeneration, ticket.handle()});
    if (found == data->m_standardDwgObjectFrames.end()) { m_verifiedXRecordFailed = true; return; }
    const auto& frame = found->second;
    const auto& raw = frame.raw;
    const auto& pub = frame.publication;
    constexpr std::size_t maxBody = 1024u * 1024u;
    std::size_t retainedBytes = 0u;
    if (!data->m_verifiedXRecordImportToken || !frame.publicationSeen
        || frame.generation != data->importGeneration || raw.m_objectType != dwgObjType::XRECORD
        || raw.m_version != ticket.version() || raw.m_handle != ticket.handle()
        || raw.m_objectOffset != ticket.offset() || raw.m_bodyBitSize != ticket.frame().bodyBitSize()
        || raw.m_objectSize != ticket.frame().body().size() || raw.m_rawBytes != ticket.frame().body()
        || raw.m_rawBytes.size() > maxBody || pub.m_version != ticket.version()
        || pub.m_handle != ticket.handle() || !pub.m_hasSourceLocation
        || pub.m_sourceOffset != ticket.offset() || pub.m_sourceMapOrdinal != ticket.ordinal()
        || pub.m_sourceOffsetSpace != ticket.space()
        || !estimateAcDsHistoryDwgFrameBytes(raw, retainedBytes)
        || !addVectorPayloadBytes(pub.m_reactorHandles, retainedBytes)
        || !addVectorPayloadBytes(pub.m_controlHandles, retainedBytes)
        || !addStringPayloadBytes(pub.m_recordName, retainedBytes)
        || !addStringPayloadBytes(pub.m_className, retainedBytes)
        || m_verifiedXRecordPendingBytes > 2u*maxBody
        || m_verifiedTableCandidatePendingBytes>2u*maxBody-m_verifiedXRecordPendingBytes
        || retainedBytes > 2u*maxBody-m_verifiedXRecordPendingBytes-m_verifiedTableCandidatePendingBytes
        || pub.m_encodedType != dwgObjType::XRECORD || pub.m_resolvedType != dwgObjType::XRECORD
        || pub.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw) {
        m_verifiedXRecordFailed = true; return;
    }
    try {
        dx_data::VerifiedXRecordSource pending;
        pending.importToken = data->m_verifiedXRecordImportToken;
        pending.generation = data->importGeneration;
        pending.raw = raw;
        pending.publication = pub;
        m_verifiedXRecordPending.push_back(std::move(pending));
        m_verifiedXRecordPendingBytes+=retainedBytes;
    } catch (...) { m_verifiedXRecordFailed = true; }
}

bool dx_iface::wantsVerifiedTableCandidate(std::uint32_t handle) const noexcept {
    return m_verifiedXRecordReadData && !m_verifiedXRecordFailed
        && m_verifiedXRecordReadToken
        && m_verifiedXRecordReadData->m_verifiedXRecordImportToken==m_verifiedXRecordReadToken
        && m_verifiedXRecordReadData->importGeneration==m_verifiedXRecordReadGeneration
        && (handle==m_verifiedTableContentSelected || handle==m_verifiedDataTableSelected
            || handle==m_verifiedTableGeometrySelected || handle==m_verifiedTableDictionarySelected
            || (m_verifiedReciprocalTableSelected && handle==m_verifiedTableEntitySelected)
            || handle==m_verifiedTableStyleSelected || handle==m_verifiedStyleDictionarySelected
            || (m_verifiedCellStyleMapRequired && handle==m_verifiedCellStyleMapSelected)
            || handle==m_verifiedStyleControlSelected
            || handle==m_verifiedStyleRecordSelected
            || handle==m_verifiedLTypeControlSelected
            || handle==m_verifiedLTypeOrdinarySelected
            || handle==m_verifiedLTypeByBlockSelected
            || handle==m_verifiedLTypeByLayerSelected)
        && handle!=0u;
}

namespace {
bool verifiedStyleSourceModelMatches(const DRW_Textstyle& source,
                                     const DRW_Textstyle& live,
                                     const dx_data& data) noexcept {
    if (source.tType != live.tType || source.handle != live.handle
        || source.name != live.name
        || source.parentHandle != live.parentHandle
        || source.flags != live.flags || source.xDictHandle != live.xDictHandle
        || source.reactorHandles != live.reactorHandles
        || source.reactorCount() != live.reactorCount()
        || source.extensionDictionaryFlag() != live.extensionDictionaryFlag()
        || source.hasDataStorageBinaryData() != live.hasDataStorageBinaryData()
        || source.hasDwgCommonLinkTail() != live.hasDwgCommonLinkTail()
        || source.pendingLayerRefResolutions.size() != 0u
        || live.pendingLayerRefResolutions.size() != 0u
        || !live.pendingAppIdResolutions.empty()
        || source.extData.size() != live.extData.size()
        || source.appData.size() != live.appData.size()
        || source.height != live.height || source.width != live.width
        || source.oblique != live.oblique || source.genFlag != live.genFlag
        || source.lastHeight != live.lastHeight || source.font != live.font
        || source.bigFont != live.bigFont || source.fontFamily != live.fontFamily
        || source.xrefBlockHandle.code != live.xrefBlockHandle.code
        || source.xrefBlockHandle.rawCode != live.xrefBlockHandle.rawCode
        || source.xrefBlockHandle.ref != live.xrefBlockHandle.ref)
        return false;

    for (std::size_t index = 0u; index < source.pendingAppIdResolutions.size();
         ++index) {
        const auto& reference = source.pendingAppIdResolutions[index];
        if (reference.useRawHandleRef
            || reference.indexInExtData >= source.extData.size()
            || source.extData[reference.indexInExtData] == nullptr
            || live.extData[reference.indexInExtData] == nullptr
            || source.extData[reference.indexInExtData]->code() != 1001
            || live.extData[reference.indexInExtData]->code() != 1001)
            return false;
        for (std::size_t prior = 0u; prior < index; ++prior) {
            if (source.pendingAppIdResolutions[prior].indexInExtData
                == reference.indexInExtData)
                return false;
        }
        const DRW_AppId* appId = nullptr;
        for (const auto& candidate : data.appIds) {
            if (candidate.handle != reference.handleRef)
                continue;
            if (appId != nullptr)
                return false;
            appId = &candidate;
        }
        if (appId == nullptr
            || !live.extData[reference.indexInExtData]->stringEquals(appId->name))
            return false;
    }
    for (std::size_t index = 0u; index < source.extData.size(); ++index) {
        const auto resolvedAppId = std::any_of(
            source.pendingAppIdResolutions.cbegin(),
            source.pendingAppIdResolutions.cend(),
            [index](const auto& reference) {
                return reference.indexInExtData == index;
            });
        if (!resolvedAppId
            && ((source.extData[index] == nullptr) != (live.extData[index] == nullptr)
                || (source.extData[index] != nullptr
                    && !standardDwgVariantEqual(*source.extData[index],
                                                *live.extData[index],
                                                DRW::AC1018))))
            return false;
    }
    auto sourceGroup = source.appData.cbegin();
    auto liveGroup = live.appData.cbegin();
    for (; sourceGroup != source.appData.cend(); ++sourceGroup, ++liveGroup) {
        if (sourceGroup->size() != liveGroup->size())
            return false;
        auto sourceValue = sourceGroup->cbegin();
        auto liveValue = liveGroup->cbegin();
        for (; sourceValue != sourceGroup->cend(); ++sourceValue, ++liveValue) {
            if (!standardDwgVariantEqual(*sourceValue, *liveValue,
                                         DRW::AC1018))
                return false;
        }
    }
    return true;
}
}

void dx_iface::verifiedTableCandidate(const DwgVerifiedTableCandidateTicket& ticket) noexcept {
    auto* data=m_verifiedXRecordReadData;
    using Kind=dx_data::VerifiedTableCandidateSource::Kind;
    if (ticket.kind() == DwgVerifiedTableCandidateKind::LTypeControl
        || ticket.kind() == DwgVerifiedTableCandidateKind::LTypeRecord) {
        const bool isControl =
            ticket.kind() == DwgVerifiedTableCandidateKind::LTypeControl;
        const auto expected = isControl ? m_verifiedLTypeControlSelected
            : ticket.handle() == m_verifiedLTypeOrdinarySelected
                ? m_verifiedLTypeOrdinarySelected
                : ticket.handle() == m_verifiedLTypeByBlockSelected
                    ? m_verifiedLTypeByBlockSelected
                    : m_verifiedLTypeByLayerSelected;
        const auto expectedType = isControl ? DRW::DwgLTypeControlObjectType
                                            : DRW::DwgLTypeObjectType;
        const DRW_LType* model = isControl ? nullptr : ticket.ltypeModel();
        std::size_t modelBytes = 0u;
        std::size_t modelItems = 0u;
        const bool modelBounded = isControl
            || (model != nullptr
                && estimateLTypeTypedBytes(*model, modelBytes, modelItems));
        const std::string expectedName = ticket.handle()
                == m_verifiedLTypeOrdinarySelected ? "Continuous"
            : ticket.handle() == m_verifiedLTypeByBlockSelected ? "ByBlock"
                : "ByLayer";
        const bool nameMatches = model == nullptr
            || model->name == expectedName
            || model->name == (expectedName == "Continuous" ? "CONTINUOUS"
                : expectedName == "ByBlock" ? "BYBLOCK" : "BYLAYER");
        constexpr std::size_t maxLTypeResourceBytes = 16384u;
        const std::size_t ticketBytes = ticket.frame().body().size()
            + modelBytes;
        if (data == nullptr || m_verifiedLTypeControlSelected == 0u
            || expected == 0u || ticket.handle() != expected
            || ticket.version() != DRW::AC1018
            || ticket.classNumber() != expectedType
            || ticket.space() != DRW_DwgFrameOffsetSpace::DecodedBuffer
            || ticket.frame().body().empty()
            || ticket.frame().body().size() > 4096u
            || !modelBounded
            || (!isControl && (model == nullptr || model->handle != expected
                || model->parentHandle != m_verifiedLTypeControlSelected
                || model->tType != DRW::LTYPE || !nameMatches
                || !model->extData.empty() || !model->appData.empty()
                || !model->pendingAppIdResolutions.empty()
                || !model->pendingLayerRefResolutions.empty()))
            || m_verifiedLTypeResourcePending.size() >= 4u
            || m_verifiedLTypeResourcePendingBytes > maxLTypeResourceBytes
            || ticketBytes > maxLTypeResourceBytes
                - m_verifiedLTypeResourcePendingBytes) {
            m_verifiedXRecordFailed = true;
            return;
        }
        try {
            const auto duplicate = std::any_of(
                m_verifiedLTypeResourcePending.cbegin(),
                m_verifiedLTypeResourcePending.cend(),
                [&ticket](const dx_data::VerifiedTableCandidateSource& prior) {
                    return prior.raw.m_handle == ticket.handle()
                        || prior.ordinal == ticket.ordinal()
                        || (prior.space == ticket.space()
                            && prior.raw.m_objectOffset == ticket.offset());
                });
            if (duplicate) {
                m_verifiedXRecordFailed = true;
                return;
            }
            dx_data::VerifiedTableCandidateSource pending;
            pending.kind = isControl ? Kind::LTypeControl : Kind::LTypeRecord;
            pending.ordinal = ticket.ordinal();
            pending.space = ticket.space();
            auto& raw = pending.raw;
            raw.m_version = ticket.version();
            raw.m_handle = ticket.handle();
            raw.m_objectType = ticket.classNumber();
            raw.m_objectOffset = ticket.offset();
            raw.m_objectSize = static_cast<std::uint32_t>(
                ticket.frame().body().size());
            raw.m_bodyBitSize = ticket.frame().bodyBitSize();
            raw.m_isEntity = false;
            raw.m_isCustomClass = false;
            raw.m_rawBytes = ticket.frame().body();
            if (model != nullptr)
                pending.ltypeModel = std::make_shared<DRW_LType>(*model);
            m_verifiedLTypeResourcePendingBytes += ticketBytes;
            m_verifiedLTypeResourcePending.push_back(std::move(pending));
            return;
        } catch (...) {
            m_verifiedXRecordFailed = true;
            return;
        }
    }
    if (ticket.kind() == DwgVerifiedTableCandidateKind::StyleControl
        || ticket.kind() == DwgVerifiedTableCandidateKind::StyleRecord) {
        const bool isControl =
            ticket.kind() == DwgVerifiedTableCandidateKind::StyleControl;
        const auto expected = isControl ? m_verifiedStyleControlSelected
                                        : m_verifiedStyleRecordSelected;
        const auto expectedType = isControl ? DRW::DwgStyleControlObjectType
                                            : DRW::DwgStyleObjectType;
        constexpr std::size_t maxStyleResourceBytes = 16384u;
        std::size_t styleModelBytes = 0u;
        std::size_t styleModelItems = 0u;
        const bool styleModelBounded = isControl
            || (ticket.styleModel() != nullptr
                && estimateTextStyleTypedBytes(*ticket.styleModel(),
                                               styleModelBytes,
                                               styleModelItems));
        const std::size_t ticketBytes = ticket.frame().body().size()
            + (isControl ? 0u : styleModelBytes);
        if (data == nullptr || expected == 0u || ticket.handle() != expected
            || ticket.version() != DRW::AC1018
            || ticket.classNumber() != expectedType
            || ticket.space() != DRW_DwgFrameOffsetSpace::DecodedBuffer
            || ticket.frame().body().empty()
            || ticket.frame().body().size() > 4096u
            || !styleModelBounded
            || m_verifiedStyleResourcePending.size() >= 2u
            || m_verifiedStyleResourcePendingBytes > maxStyleResourceBytes
            || ticketBytes > maxStyleResourceBytes
                - m_verifiedStyleResourcePendingBytes) {
            m_verifiedXRecordFailed = true;
            return;
        }
        try {
            dx_data::VerifiedTableCandidateSource pending;
            pending.kind = isControl ? Kind::StyleControl : Kind::StyleRecord;
            pending.ordinal = ticket.ordinal();
            pending.space = ticket.space();
            auto& raw = pending.raw;
            raw.m_version = ticket.version();
            raw.m_handle = ticket.handle();
            raw.m_objectType = ticket.classNumber();
            raw.m_objectOffset = ticket.offset();
            raw.m_objectSize = static_cast<std::uint32_t>(
                ticket.frame().body().size());
            raw.m_bodyBitSize = ticket.frame().bodyBitSize();
            raw.m_isEntity = false;
            raw.m_isCustomClass = false;
            raw.m_rawBytes = ticket.frame().body();
            if (isControl) {
                dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(),
                               nullptr);
                DRW_ObjControl control;
                if (!control.parseDwg(ticket.version(), &body,
                                      ticket.frame().bodyBitSize())
                    || !body.isGood() || control.handle != expected
                    || control.orderedHandleSlots.size() != 1u
                    || control.orderedHandleSlots.front()
                        != m_verifiedStyleRecordSelected
                    || control.orderedHandleRoles.size() != 1u
                    || control.orderedHandleRoles.front() != 2u) {
                    m_verifiedXRecordFailed = true;
                    return;
                }
            } else {
                if (ticket.styleModel() == nullptr
                    || ticket.styleModel()->handle != expected
                    || ticket.styleModel()->pendingLayerRefResolutions.size() != 0u) {
                    m_verifiedXRecordFailed = true;
                    return;
                }
                pending.styleModel = std::make_shared<DRW_Textstyle>(
                    *ticket.styleModel());
            }
            const auto duplicate = std::any_of(
                m_verifiedStyleResourcePending.cbegin(),
                m_verifiedStyleResourcePending.cend(),
                [expected](const auto& prior) {
                    return prior.raw.m_handle == expected;
                });
            if (duplicate) {
                m_verifiedXRecordFailed = true;
                return;
            }
            m_verifiedStyleResourcePending.push_back(std::move(pending));
            m_verifiedStyleResourcePendingBytes += ticketBytes;
            return;
        } catch (...) {
            m_verifiedXRecordFailed = true;
            return;
        }
    }
    const Kind kind=ticket.kind()==DwgVerifiedTableCandidateKind::TableContent?Kind::TableContent:
        ticket.kind()==DwgVerifiedTableCandidateKind::DataTable?Kind::DataTable:
        ticket.kind()==DwgVerifiedTableCandidateKind::TableGeometry?Kind::TableGeometry:
        ticket.kind()==DwgVerifiedTableCandidateKind::ExtensionDictionary?Kind::ExtensionDictionary:
        ticket.kind()==DwgVerifiedTableCandidateKind::TableStyle?Kind::TableStyle:
        ticket.kind()==DwgVerifiedTableCandidateKind::StyleExtensionDictionary?Kind::StyleExtensionDictionary:
        ticket.kind()==DwgVerifiedTableCandidateKind::CellStyleMap?Kind::CellStyleMap:Kind::TableEntity;
    const auto selected=kind==Kind::TableContent?m_verifiedTableContentSelected:
        kind==Kind::DataTable?m_verifiedDataTableSelected:
        kind==Kind::TableGeometry?m_verifiedTableGeometrySelected:
        kind==Kind::ExtensionDictionary?m_verifiedTableDictionarySelected:
        kind==Kind::TableStyle?m_verifiedTableStyleSelected:
        kind==Kind::StyleExtensionDictionary?m_verifiedStyleDictionarySelected:
        kind==Kind::CellStyleMap?m_verifiedCellStyleMapSelected:m_verifiedTableEntitySelected;
    const char* recordName=kind==Kind::TableContent?"TABLECONTENT":kind==Kind::DataTable?"DATATABLE":kind==Kind::TableStyle?"TABLESTYLE":kind==Kind::CellStyleMap?"CELLSTYLEMAP":"TABLEGEOMETRY";
    const char* className=kind==Kind::TableContent?"AcDbTableContent":kind==Kind::DataTable?"AcDbDataTable":kind==Kind::TableStyle?"AcDbTableStyle":kind==Kind::CellStyleMap?"AcDbCellStyleMap":"AcDbTableGeometry";
    if (!data || !wantsVerifiedTableCandidate(ticket.handle())
        || ticket.handle()!=selected || selected==0u
        || m_verifiedTableCandidatePending.size()>=(m_verifiedCellStyleMapRequired?8u:m_verifiedStyleDictionarySelected?7u:m_verifiedTableStyleSelected?6u:m_verifiedReciprocalTableSelected?5u:m_verifiedTableDictionarySelected?4u:m_verifiedTableGeometrySelected?3u:2u)
        || std::any_of(m_verifiedTableCandidatePending.cbegin(),m_verifiedTableCandidatePending.cend(),
            [&ticket,kind](const dx_data::VerifiedTableCandidateSource& p) {
                return p.kind==kind || p.raw.m_handle==ticket.handle()
                    || p.ordinal==ticket.ordinal()
                    || (p.space==ticket.space() && p.raw.m_objectOffset==ticket.offset());
            })
        || std::any_of(m_verifiedXRecordPending.cbegin(),m_verifiedXRecordPending.cend(),
            [&ticket](const dx_data::VerifiedXRecordSource& p) {
                return p.raw.m_handle==ticket.handle() || p.publication.m_sourceMapOrdinal==ticket.ordinal()
                    || (p.publication.m_sourceOffsetSpace==ticket.space()
                        && p.publication.m_sourceOffset==ticket.offset());
            })) {m_verifiedXRecordFailed=true;return;}
    const dx_data::StandardDwgFrameKey key{data->importGeneration,ticket.handle()};
    if(kind==Kind::TableEntity) {
        constexpr std::size_t maxTotal=2u*1024u*1024u;std::size_t retained=0u;
        if(!m_verifiedReciprocalTableSelected || ticket.version()!=DRW::AC1018
            || ticket.classNumber()<500u || ticket.space()!=DRW_DwgFrameOffsetSpace::DecodedBuffer
            || ticket.frame().body().size()>65536u || ticket.frame().bodyBitSize()!=0u
            || m_verifiedXRecordPendingBytes>maxTotal || m_verifiedTableCandidatePendingBytes>maxTotal-m_verifiedXRecordPendingBytes) {
            m_verifiedXRecordFailed=true;return;
        }
        try {
            dx_data::VerifiedTableCandidateSource pending;pending.kind=kind;pending.ordinal=ticket.ordinal();pending.space=ticket.space();
            auto& raw=pending.raw;raw.m_version=ticket.version();raw.m_handle=ticket.handle();raw.m_objectType=ticket.classNumber();
            raw.m_objectOffset=ticket.offset();raw.m_objectSize=static_cast<std::uint32_t>(ticket.frame().body().size());
            raw.m_isEntity=true;raw.m_isCustomClass=true;raw.m_hasClassDefinition=true;
            raw.m_recordName="ACAD_TABLE";raw.m_className="AcDbTable";
            // Charge before copying the selected frame body.
            if(!estimateAcDsHistoryDwgFrameBytes(raw,retained) || retained>maxTotal
                || ticket.frame().body().size()>maxTotal-retained){m_verifiedXRecordFailed=true;return;}
            retained+=ticket.frame().body().size();
            if(m_verifiedTableModelSelected) {
                if(!ticket.tableModel() || !DwgTableModelAc1018Candidate::bounded(*ticket.tableModel())
                    || DwgTableModelAc1018Candidate::ModelReservation>maxTotal-retained){m_verifiedXRecordFailed=true;return;}
                retained+=DwgTableModelAc1018Candidate::ModelReservation;
            } else if(ticket.tableModel()) {m_verifiedXRecordFailed=true;return;}
            if(retained>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidatePendingBytes){m_verifiedXRecordFailed=true;return;}
            raw.m_rawBytes=ticket.frame().body();
            if(m_verifiedTableModelSelected) {
                auto model=std::make_shared<DRW_Table>(*ticket.tableModel());
                if(model->proxyGraphicsProvenance().origin!=DRW_ProxyGraphicsOrigin::ParsedDwg
                    || model->proxyGraphicsProvenance().replayAuthorized
                    || model->proxyGraphicsProvenance().resourceIndicesRemappedForDxf
                    || !model->authorizeParsedDwgProxyGraphicsReplay()) {m_verifiedXRecordFailed=true;return;}
                pending.tableModel=std::move(model);
            }
            m_verifiedTableCandidatePending.push_back(std::move(pending));
            m_verifiedTableCandidatePendingBytes+=retained;
        } catch(...) {m_verifiedXRecordFailed=true;}return;
    }
    if(kind==Kind::ExtensionDictionary || kind==Kind::StyleExtensionDictionary) {
        const auto frame=data->m_standardDwgObjectFrames.find(key);
        if(frame==data->m_standardDwgObjectFrames.end()) {m_verifiedXRecordFailed=true;return;}
        const auto& raw=frame->second.raw;const auto& pub=frame->second.publication;
        constexpr std::size_t maxTotal=2u*1024u*1024u;std::size_t retained=0u;
        if(ticket.version()!=DRW::AC1018 || ticket.classNumber()!=dwgObjType::DICTIONARY
            || !frame->second.publicationSeen || frame->second.generation!=data->importGeneration
            || raw.m_version!=ticket.version() || raw.m_objectType!=dwgObjType::DICTIONARY
            || raw.m_isEntity || raw.m_isCustomClass || raw.m_handle!=ticket.handle()
            || raw.m_objectOffset!=ticket.offset() || raw.m_bodyBitSize!=ticket.frame().bodyBitSize()
            || raw.m_objectSize!=ticket.frame().body().size() || raw.m_rawBytes!=ticket.frame().body()
            || pub.m_version!=ticket.version() || pub.m_handle!=ticket.handle() || !pub.m_hasSourceLocation
            || pub.m_sourceOffset!=ticket.offset() || pub.m_sourceMapOrdinal!=ticket.ordinal()
            || pub.m_sourceOffsetSpace!=ticket.space() || pub.m_encodedType!=dwgObjType::DICTIONARY
            || pub.m_resolvedType!=dwgObjType::DICTIONARY || pub.m_carrier!=DRW_DwgFramePublication::Carrier::TypedAndRaw
            || !estimateAcDsHistoryDwgFrameBytes(raw,retained)
            || !addVectorPayloadBytes(pub.m_reactorHandles,retained) || !addVectorPayloadBytes(pub.m_controlHandles,retained)
            || !addStringPayloadBytes(pub.m_recordName,retained) || !addStringPayloadBytes(pub.m_className,retained)
            || m_verifiedXRecordPendingBytes>maxTotal || m_verifiedTableCandidatePendingBytes>maxTotal-m_verifiedXRecordPendingBytes
            || retained>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidatePendingBytes) {
            m_verifiedXRecordFailed=true;return;
        }
        try {dx_data::VerifiedTableCandidateSource pending;pending.raw=raw;pending.publication=pub;
            pending.ordinal=ticket.ordinal();pending.space=ticket.space();pending.kind=kind;
            m_verifiedTableCandidatePending.push_back(std::move(pending));m_verifiedTableCandidatePendingBytes+=retained;
        } catch(...) {m_verifiedXRecordFailed=true;}return;
    }
    const auto found=data->m_opaqueDwgSourceFrames.find(key);
    if (found==data->m_opaqueDwgSourceFrames.end()
        || data->m_opaqueDwgSourceFrameIdentities.count(key)!=1u) {m_verifiedXRecordFailed=true;return;}
    const auto& raw=found->second;
    std::size_t retained=0u;
    constexpr std::size_t maxTotal=2u*1024u*1024u;
    if (ticket.version()!=DRW::AC1018 || raw.m_version!=ticket.version()
        || raw.m_objectType!=ticket.classNumber() || raw.m_handle!=ticket.handle()
        || raw.m_objectOffset!=ticket.offset() || raw.m_isEntity || !raw.m_isCustomClass
        || !raw.m_hasClassDefinition || raw.m_hasDataStorage
        || raw.m_recordName!=recordName || raw.m_className!=className
        || raw.m_bodyBitSize!=ticket.frame().bodyBitSize()
        || raw.m_objectSize!=ticket.frame().body().size() || raw.m_rawBytes!=ticket.frame().body()
        || (kind==Kind::TableStyle && (ticket.space()!=DRW_DwgFrameOffsetSpace::DecodedBuffer
            || ticket.frame().body().size()>4096u || data->tableStylesCaptureFailed))
        || (kind==Kind::CellStyleMap && (ticket.space()!=DRW_DwgFrameOffsetSpace::DecodedBuffer
            || ticket.frame().body().size()>4096u || data->cellStyleMapsCaptureFailed))
        || !estimateAcDsHistoryDwgFrameBytes(raw,retained)
        || m_verifiedXRecordPendingBytes>maxTotal
        || m_verifiedTableCandidatePendingBytes>maxTotal-m_verifiedXRecordPendingBytes
        || retained>maxTotal-m_verifiedXRecordPendingBytes-m_verifiedTableCandidatePendingBytes) {
        m_verifiedXRecordFailed=true;return;
    }
    try {
        dx_data::VerifiedTableCandidateSource pending;
        pending.raw=raw;pending.ordinal=ticket.ordinal();pending.space=ticket.space();pending.kind=kind;
        m_verifiedTableCandidatePending.push_back(std::move(pending));
        m_verifiedTableCandidatePendingBytes+=retained;
    } catch (...) {m_verifiedXRecordFailed=true;}
}

bool dx_iface::verifiedXRecordMemberUnchanged(const dx_data& data,
        const dx_data::VerifiedXRecordSource& source) noexcept {
    const auto handle=source.raw.m_handle;
    if (!source.importToken || source.importToken!=data.m_verifiedXRecordImportToken
        || source.generation!=data.importGeneration) return false;
    const auto found = data.m_standardDwgObjectFrames.find({source.generation, handle});
    if (found == data.m_standardDwgObjectFrames.end()) return false;
    const auto& frame = found->second;
    if (!frame.publicationSeen || !frame.payloadMatched || !frame.sourceProfileBound
        || frame.generation != source.generation || frame.typedBaseline != source.typedBaseline
        || !source.typedBaseline || frame.sourceCodePageId != source.codePage
        || frame.sourceCodePageFieldPresent != source.codePagePresent
        || frame.sourceCodePageRecognized != source.codePageRecognized
        || frame.textDecodeObserved != source.textObserved || frame.textDecodeIssues != source.textIssues
        || !sameVerifiedXRecordRaw(frame.raw, source.raw)
        || !sameVerifiedXRecordPublication(frame.publication, source.publication)) return false;
    const DRW_XRecord* model = nullptr;
    for (const auto& item : data.xRecords) {
        if (item.handle != handle) continue;
        if (model) return false;
        model = &item;
    }
    return model && standardDwgModelsEqual(*source.typedBaseline, *model,
                                            source.raw.m_version, dwgObjType::XRECORD);
}

bool dx_iface::hasUnchangedVerifiedXRecordSource(const dx_data& data,
                                                std::uint32_t handle) noexcept {
    const auto& source=data.m_verifiedXRecordSource;
    if (!source || !source->importToken || source->importToken!=data.m_verifiedXRecordImportToken
        || source->generation!=data.importGeneration || source->records.empty()
        || !data.dwgReadOutcome.operationSucceeded || data.m_standardDwgObjectCaptureFailed
        || data.m_standardDwgObjectPayloadFailed) return false;
    bool found=false;
    for (const auto& member:source->records) {
        if (!verifiedXRecordMemberUnchanged(data,member)) return false;
        if (member.raw.m_handle==handle) found=true;
    }
    if (source->requiresTableCandidates) {
        const auto& candidates=data.m_verifiedTableCandidateSource;
        if (!candidates || (candidates->records.size()!=2u && candidates->records.size()!=3u && candidates->records.size()!=4u && candidates->records.size()!=5u && candidates->records.size()!=6u && candidates->records.size()!=7u && candidates->records.size()!=8u)) return false;
        std::uint32_t contentHandle=0u,dataHandle=0u,geometryHandle=0u;
        for(const auto& row:candidates->records) {
            using Kind=dx_data::VerifiedTableCandidateSource::Kind;
            if(row.kind==Kind::TableContent)contentHandle=row.raw.m_handle;
            else if(row.kind==Kind::DataTable)dataHandle=row.raw.m_handle;
            else if(row.kind==Kind::TableGeometry)geometryHandle=row.raw.m_handle;
            else if(row.kind==Kind::ExtensionDictionary) {if(row.raw.m_handle!=source->selectedExtensionDictionary)return false;}
            else if(row.kind==Kind::TableEntity) {if(!source->requiresReciprocalTableSource || row.raw.m_handle!=source->selectedTableEntity)return false;}
            else if(row.kind==Kind::TableStyle) {if(!source->selectedTableStyle || row.raw.m_handle!=source->selectedTableStyle)return false;}
            else if(row.kind==Kind::StyleExtensionDictionary) {if(!source->selectedStyleDictionary || row.raw.m_handle!=source->selectedStyleDictionary)return false;}
            else if(row.kind==Kind::CellStyleMap) {if(!source->requiresVerifiedCellStyleMap || row.raw.m_handle!=source->selectedCellStyleMap)return false;}
            else return false;
        }
        DwgTableContentAc1018Candidate::Result content;
        DwgDataTableAc1018Candidate::Result table;
        DwgTableGeometryAc1018Candidate::Result geometry;
        if (!validateVerifiedTableCandidates(data,*source,*candidates,contentHandle,dataHandle,geometryHandle,
                content,table,geometryHandle?&geometry:nullptr)) return false;
    } else if (data.m_verifiedTableCandidateSource) return false;
    return found;
}

bool dx_iface::verifiedXRecordSelectionMatches(const dx_data::VerifiedXRecordSources& bundle,
        const std::vector<std::uint32_t>& handles) noexcept {
    if (handles.empty() || handles.size()>64u || handles.size()!=bundle.records.size()) return false;
    for (std::size_t i=0;i<handles.size();++i) {
        if (handles[i]==0u || handles[i]==DRW::NoHandle) return false;
        for (std::size_t j=0;j<i;++j) if (handles[i]==handles[j]) return false;
        if (std::none_of(bundle.records.cbegin(),bundle.records.cend(),
            [&handles,i](const dx_data::VerifiedXRecordSource& row) {
                return row.raw.m_handle==handles[i];
            })) return false;
    }
    return true;
}

bool dx_iface::hasUnchangedVerifiedXRecordSources(const dx_data& data,
        const std::vector<std::uint32_t>& handles) noexcept {
    const auto& bundle=data.m_verifiedXRecordSource;
    return bundle && verifiedXRecordSelectionMatches(*bundle,handles)
        && hasUnchangedVerifiedXRecordSource(data,handles.front());
}

bool dx_iface::hasUnchangedVerifiedSourceObservations(
        const dx_data& data) const noexcept {
    if (m_verifiedXRecordSelected.empty()) {
        if (data.m_verifiedXRecordSource || data.m_verifiedTableCandidateSource)
            return false;
    } else if (!hasUnchangedVerifiedXRecordSources(
                   data, m_verifiedXRecordSelected)) {
        return false;
    }

    if (m_verifiedStyleControlSelected == 0u) {
        if (data.m_verifiedStyleResourceSource)
            return false;
    } else if (!hasUnchangedVerifiedStyleResourceSource(
                   data, m_verifiedStyleControlSelected,
                   m_verifiedStyleRecordSelected)) {
        return false;
    }

    if (m_verifiedLTypeControlSelected == 0u) {
        if (data.m_verifiedLTypeResourceSource)
            return false;
    } else if (!hasUnchangedVerifiedLTypeResourceSource(
                   data, m_verifiedLTypeControlSelected,
                   m_verifiedLTypeOrdinarySelected,
                   m_verifiedLTypeByBlockSelected,
                   m_verifiedLTypeByLayerSelected)) {
        return false;
    }
    return true;
}

bool dx_iface::hasUnchangedVerifiedStyleResourceSource(
        const dx_data& data, std::uint32_t styleControl,
        std::uint32_t styleRecord) noexcept {
    const auto& bundle = data.m_verifiedStyleResourceSource;
    if (!bundle || !bundle->importToken
        || bundle->importToken != data.m_verifiedXRecordImportToken
        || bundle->generation != data.importGeneration
        || bundle->records.size() != 2u
        || !data.dwgReadOutcome.operationSucceeded
        || styleControl == 0u || styleRecord == 0u
        || styleControl == styleRecord)
        return false;
    const dx_data::VerifiedTableCandidateSource* controlSource = nullptr;
    const dx_data::VerifiedTableCandidateSource* styleSource = nullptr;
    for (const auto& candidate : bundle->records) {
        if (candidate.kind
                == dx_data::VerifiedTableCandidateSource::Kind::StyleControl
            && candidate.raw.m_handle == styleControl && controlSource == nullptr)
            controlSource = &candidate;
        else if (candidate.kind
                == dx_data::VerifiedTableCandidateSource::Kind::StyleRecord
            && candidate.raw.m_handle == styleRecord && styleSource == nullptr)
            styleSource = &candidate;
        else
            return false;
    }
    if (controlSource == nullptr || styleSource == nullptr
        || controlSource->raw.m_version != DRW::AC1018
        || controlSource->raw.m_objectType != DRW::DwgStyleControlObjectType
        || controlSource->raw.m_rawBytes.empty()
        || controlSource->raw.m_objectSize
            != controlSource->raw.m_rawBytes.size()
        || controlSource->raw.m_rawBytes.size() > 4096u
        || controlSource->space != DRW_DwgFrameOffsetSpace::DecodedBuffer
        || controlSource->raw.m_objectOffset == styleSource->raw.m_objectOffset
        || controlSource->ordinal == styleSource->ordinal
        || styleSource->raw.m_version != DRW::AC1018
        || styleSource->raw.m_objectType != DRW::DwgStyleObjectType
        || styleSource->raw.m_handle != styleRecord
        || styleSource->raw.m_rawBytes.empty()
        || styleSource->raw.m_objectSize != styleSource->raw.m_rawBytes.size()
        || styleSource->raw.m_rawBytes.size() > 4096u
        || styleSource->space != DRW_DwgFrameOffsetSpace::DecodedBuffer
        || styleSource->styleModel == nullptr)
        return false;
    dwgBuffer body(controlSource->raw.m_rawBytes.data(),
                   controlSource->raw.m_rawBytes.size(), nullptr);
    DRW_ObjControl control;
    if (!control.parseDwg(DRW::AC1018, &body,
                          controlSource->raw.m_bodyBitSize)
        || !body.isGood() || control.handle != styleControl
        || control.orderedHandleSlots.size() != 1u
        || control.orderedHandleSlots.front() != styleRecord
        || control.orderedHandleRoles.size() != 1u
        || control.orderedHandleRoles.front() != 2u)
        return false;
    const DRW_Textstyle* liveStyle = nullptr;
    for (const auto& candidate : data.textStyles) {
        if (candidate.handle != styleRecord)
            continue;
        if (liveStyle != nullptr)
            return false;
        liveStyle = &candidate;
    }
    if (liveStyle == nullptr
        || !verifiedStyleSourceModelMatches(*styleSource->styleModel,
                                            *liveStyle, data))
        return false;
    for (const auto& reference : styleSource->styleModel->pendingAppIdResolutions) {
        const DRW_AppId* liveAppId = nullptr;
        for (const auto& candidate : data.appIds) {
            if (candidate.handle != reference.handleRef)
                continue;
            if (liveAppId != nullptr)
                return false;
            liveAppId = &candidate;
        }
        const auto sourceAppId = data.m_standardDwgAppIdSources.find(
            {data.importGeneration, reference.handleRef});
        if (liveAppId == nullptr
            || sourceAppId == data.m_standardDwgAppIdSources.end()
            || !sourceAppId->second
            || sourceAppId->second->handle != liveAppId->handle
            || !standardDwgCommonEqual(*sourceAppId->second, *liveAppId,
                                       DRW::AC1018)
            || sourceAppId->second->unknown71 != liveAppId->unknown71
            || !sourceAppId->second->sameDwgNameSource(*liveAppId))
            return false;
    }
    return true;
}

bool dx_iface::hasUnchangedVerifiedLTypeResourceSource(
        const dx_data& data, std::uint32_t controlHandle,
        std::uint32_t ordinaryHandle, std::uint32_t byBlockHandle,
        std::uint32_t byLayerHandle) noexcept {
    const auto& bundle = data.m_verifiedLTypeResourceSource;
    if (!bundle || !bundle->importToken
        || bundle->importToken != data.m_verifiedXRecordImportToken
        || bundle->generation != data.importGeneration
        || bundle->controlHandle != controlHandle
        || bundle->ordinaryHandle != ordinaryHandle
        || bundle->byBlockHandle != byBlockHandle
        || bundle->byLayerHandle != byLayerHandle
        || bundle->records.size() != 4u
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1018
        || !data.dwgReadOutcome.operationSucceeded)
        return false;

    const dx_data::VerifiedTableCandidateSource* controlSource = nullptr;
    const dx_data::VerifiedTableCandidateSource* ordinarySource = nullptr;
    const dx_data::VerifiedTableCandidateSource* byBlockSource = nullptr;
    const dx_data::VerifiedTableCandidateSource* byLayerSource = nullptr;
    for (const auto& row : bundle->records) {
        using Kind = dx_data::VerifiedTableCandidateSource::Kind;
        if (row.kind == Kind::LTypeControl && row.raw.m_handle == controlHandle
            && controlSource == nullptr)
            controlSource = &row;
        else if (row.kind == Kind::LTypeRecord
            && row.raw.m_handle == ordinaryHandle && ordinarySource == nullptr)
            ordinarySource = &row;
        else if (row.kind == Kind::LTypeRecord
            && row.raw.m_handle == byBlockHandle && byBlockSource == nullptr)
            byBlockSource = &row;
        else if (row.kind == Kind::LTypeRecord
            && row.raw.m_handle == byLayerHandle && byLayerSource == nullptr)
            byLayerSource = &row;
        else
            return false;
    }
    if (controlSource == nullptr || ordinarySource == nullptr
        || byBlockSource == nullptr || byLayerSource == nullptr)
        return false;
    const std::array<const dx_data::VerifiedTableCandidateSource*, 4> sources{
        controlSource, ordinarySource, byBlockSource, byLayerSource};
    std::set<std::uint64_t> ordinals;
    std::set<std::uint32_t> offsets;
    for (const auto* source : sources) {
        const bool isControl = source == controlSource;
        if (source->raw.m_version != DRW::AC1018
            || source->raw.m_objectType != (isControl
                ? DRW::DwgLTypeControlObjectType : DRW::DwgLTypeObjectType)
            || source->space != DRW_DwgFrameOffsetSpace::DecodedBuffer
            || source->raw.m_rawBytes.empty()
            || source->raw.m_rawBytes.size() > 4096u
            || source->raw.m_objectSize != source->raw.m_rawBytes.size()
            || !ordinals.insert(source->ordinal).second
            || !offsets.insert(source->raw.m_objectOffset).second)
            return false;
        if (isControl) {
            if (source->ltypeModel != nullptr)
                return false;
        } else if (source->ltypeModel == nullptr
            || source->ltypeModel->handle != source->raw.m_handle
            || source->ltypeModel->parentHandle != controlHandle
            || source->ltypeModel->tType != DRW::LTYPE
            || !source->ltypeModel->extData.empty()
            || !source->ltypeModel->appData.empty()
            || !source->ltypeModel->pendingAppIdResolutions.empty()
            || !source->ltypeModel->pendingLayerRefResolutions.empty()) {
            return false;
        }
    }

    dwgBuffer controlBody(controlSource->raw.m_rawBytes.data(),
                          controlSource->raw.m_rawBytes.size(), nullptr);
    DRW_ObjControl control;
    if (!control.parseDwg(DRW::AC1018, &controlBody,
                          controlSource->raw.m_bodyBitSize)
        || !controlBody.isGood() || control.handle != controlHandle
        || control.orderedHandleSlots.size() != 3u
        || control.orderedHandleRoles.size() != 3u
        || control.orderedHandleSlots[0] != ordinaryHandle
        || control.orderedHandleRoles[0] != 2u
        || control.orderedHandleRoles[1] != 3u
        || control.orderedHandleRoles[2] != 3u)
        return false;
    const bool normativeOrder =
        control.orderedHandleSlots[1] == byLayerHandle
        && control.orderedHandleSlots[2] == byBlockHandle;
    const bool sourceOrder =
        control.orderedHandleSlots[1] == byBlockHandle
        && control.orderedHandleSlots[2] == byLayerHandle;
    if ((!normativeOrder && !sourceOrder)
        || bundle->normativePhantomOrder != normativeOrder)
        return false;

    const std::array<const dx_data::VerifiedTableCandidateSource*, 3> rows{
        ordinarySource, byBlockSource, byLayerSource};
    for (const auto* source : rows) {
        const DRW_LType* live = nullptr;
        for (const auto& candidate : data.lineTypes) {
            if (candidate.handle != source->raw.m_handle)
                continue;
            if (live != nullptr)
                return false;
            live = &candidate;
        }
        if (live == nullptr
            || !lineTypeSourceEqual(*source->ltypeModel, *live, DRW::AC1018))
            return false;
    }
    return true;
}

// SPDX-License-Identifier: GPL-2.0-or-later
#include "dx_iface.h"
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dwgbufferw.h"
#include "intern/dwgreader18.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwg_xrecord_verified_source.h"
#include "intern/dxf_raster_output.h"
#include "intern/drw_textcodec.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <stdexcept>
#include <utility>

namespace lc_layer_binding_fault {
extern long captureAllocationCountdown;
extern bool captureAllocationFailed;
}
using lc_layer_binding_fault::captureAllocationCountdown;
using lc_layer_binding_fault::captureAllocationFailed;

class DwgWriteFailureTestAccess {
public:
    static void armAfterEmptyGroupFrame(dwgRW& writer) {
        writer.setDwgWriteFailurePointForTest(
            dwgRW::DwgWriteFailurePoint::AfterEmptyGroupFrame);
    }
    static void armAfterSelectedPlanarLineFrame(dwgRW& writer) {
        writer.setDwgWriteFailurePointForTest(
            dwgRW::DwgWriteFailurePoint::AfterSelectedPlanarLineFrame);
    }
    static void armAfterSelectedLtypeControlFrame(dwgRW& writer) {
        writer.setDwgWriteFailurePointForTest(
            dwgRW::DwgWriteFailurePoint::AfterSelectedLtypeControlFrame);
    }
    static void armAfterSelectedBlockRecordFrame(dwgRW& writer) {
        writer.setDwgWriteFailurePointForTest(
            dwgRW::DwgWriteFailurePoint::AfterSelectedBlockRecordFrame);
    }
};

class DwgBlockOwnershipTestAccess {
public:
    static std::uint32_t blockHandle(const DRW_Block_Record& record) {
        return record.block;
    }
};

class DRW_DwgBlockRecordWireAccess {
public:
    static bool parse(DRW_Block_Record& record,
                      const std::vector<std::uint8_t>& bytes, std::uint32_t handleBits) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer buffer(bytes.data(), bytes.size(), &codec);
        if (!record.parseDwg(DRW::AC1024, &buffer, handleBits) || !buffer.isGood()) return false;
        record.setDwgCommonLinkTailValidated(true);
        return true;
    }
    static void changeBlockHandle(DRW_Block_Record& record) { ++record.block; }
    static void changeEndHandle(DRW_Block_Record& record) { ++record.endBlock; }
    static void changeEntityHandle(DRW_Block_Record& record) {
        if (!record.entMap.empty()) ++record.entMap.front();
    }
    static std::uint32_t block(const DRW_Block_Record& record) { return record.block; }
    static std::uint32_t end(const DRW_Block_Record& record) { return record.endBlock; }
    static std::uint32_t entity(const DRW_Block_Record& record) {
        return record.entMap.empty() ? 0u : record.entMap.front();
    }
};

class DrwEntityEncodeTestAccess {
public:
    static std::uint8_t linetypeFlags(const DRW_Entity& entity) { return entity.ltFlags; }
    static void setLinetypeFlags(DRW_Entity& entity, std::uint8_t value) { entity.ltFlags = value; }
    static dwgHandle linetypeHandle(const DRW_Entity& entity) { return entity.lTypeH; }
    static void setLinetypeHandle(DRW_Entity& entity, const dwgHandle& value) { entity.lTypeH = value; }
    static void changeWideLinetype(DRW_Line& line) {
        line.lTypeH.ref64 += (std::uint64_t{1} << 32u);
    }
    static void changeLayerHandleSize(DRW_Line& line) { ++line.layerH.size; }
    static void changeLinetypeHandleCode(DRW_Line& line) { ++line.lTypeH.code; }
    static void toggleWireField(DRW_Line& line, int field) {
        switch (field) {
        case 0: line.plotFlags ^= 1u; break;
        case 1: line.materialFlag ^= 1u; break;
        case 2: line.shadowFlag ^= 1u; break;
        case 3: line.hasFullVisualStyle ^= 1u; break;
        case 4: line.hasFaceVisualStyle ^= 1u; break;
        case 5: line.hasEdgeVisualStyle ^= 1u; break;
        case 6: line.nextEntLink ^= 1u; break;
        case 7: line.prevEntLink ^= 1u; break;
        case 8: line.ownerHandle = !line.ownerHandle; break;
        case 9: line.layerH.size ^= 1u; break;
        case 10: line.lTypeH.rawCode ^= 1u; break;
        }
    }
};

class DwgReadObservationTestAccess {
public:
    // Keep the same framed length and reseal the CRC of one generated LINE.
    static bool changeGeneratedLineBit(dwgRW& facade, std::size_t bit) {
        return changeGeneratedFrameBit(facade,dwgType::LINE,45u,31u,bit);
    }
    static bool changeGeneratedFrameBit(dwgRW& facade, int expectedType,
                                        std::size_t expectedSize, std::uint32_t expectedBits,
                                        std::size_t bit) {
        auto* reader=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!reader || !reader->objData || reader->uncompSize>INT32_MAX) return false;
        dwgBuffer data(reader->objData.get(),reader->uncompSize);
        for (const auto& object:reader->ObjectMap) {
            DwgObjectFrame frame;
            if (!frame.readAt(data,DRW::AC1024,object.second.loc) || frame.body().size()!=expectedSize
                || frame.bodyBitSize()!=expectedBits) continue;
            dwgBuffer type(frame.body().data(),frame.body().size());
            if (type.getObjType(DRW::AC1024)!=expectedType || !type.isGood()) continue;
            if (bit>=frame.body().size()*8u || !data.setPosition(object.second.loc)
                || data.getModularShort()!=static_cast<std::int32_t>(frame.body().size())) return false;
            (void)data.getUModularChar();
            if (!data.isGood() || data.getBitPos()!=0) return false;
            const auto body=data.getPosition(), end=body+frame.body().size();
            if (end+2u>reader->uncompSize) return false;
            reader->objData[body+bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
            const auto crc=data.crc8(0xC0C1,object.second.loc,static_cast<std::int32_t>(end));
            reader->objData[end]=static_cast<std::uint8_t>(crc);
            reader->objData[end+1u]=static_cast<std::uint8_t>(crc>>8u);
            DwgObjectFrame check;
            return check.readAt(data,DRW::AC1024,object.second.loc)
                && check.body().size()==expectedSize && check.bodyBitSize()==expectedBits;
        }
        return false;
    }
    // Mutate only the CRC-validated BLOCK body after TABLES has been read.
    // This supplies a deliberately different BLOCK name without a fixture.
    static bool changeModelBlockName(dwgRW& facade) {
        auto* reader = dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!reader || !reader->objData || reader->uncompSize > INT32_MAX) return false;
        auto record = std::find_if(reader->blockRecordmap.begin(), reader->blockRecordmap.end(),
            [](const auto& item) { return item.second && item.second->name == "*Model_Space"; });
        if (record == reader->blockRecordmap.end()) return false;
        const auto handle = DwgBlockOwnershipTestAccess::blockHandle(*record->second);
        const auto object = reader->ObjectMap.find(handle);
        if (object == reader->ObjectMap.end()) return false;
        dwgBuffer data(reader->objData.get(), reader->uncompSize);
        DwgObjectFrame frame;
        if (!frame.readAt(data, DRW::AC1024, object->second.loc)) return false;
        dwgBuffer type(frame.body().data(), frame.body().size());
        if (type.getObjType(DRW::AC1024) != dwgType::BLOCK || !type.isGood()) return false;
        const std::string before = "*Model_Space", after = "*model_Space";
        auto bit = [](const std::vector<std::uint8_t>& bytes, std::size_t n) {
            return (bytes[n / 8u] >> (7u - n % 8u)) & 1u;
        };
        std::vector<std::uint8_t> pattern;
        for (unsigned char c : before) { pattern.push_back(c); pattern.push_back(0); }
        std::size_t found = 0u, matches = 0u;
        for (std::size_t pos = 0; pos + pattern.size() * 8u <= frame.body().size() * 8u; ++pos) {
            bool same = true;
            for (std::size_t i = 0; i < pattern.size() * 8u && same; ++i)
                same = bit(frame.body(), pos + i) == bit(pattern, i);
            if (same) { found = pos; ++matches; }
        }
        if (matches != 1u || !data.setPosition(object->second.loc)) return false;
        if (data.getModularShort() != static_cast<std::int32_t>(frame.body().size())) return false;
        (void)data.getUModularChar();
        if (!data.isGood() || data.getBitPos() != 0) return false;
        const auto bodyOffset = data.getPosition();
        const auto end = bodyOffset + frame.body().size();
        if (end + 2u > reader->uncompSize) return false;
        for (std::size_t i = 0; i < 8u; ++i) {
            const std::size_t dst = static_cast<std::size_t>(bodyOffset) * 8u + found + 16u + i;
            const auto mask = static_cast<std::uint8_t>(1u << (7u - dst % 8u));
            if ((static_cast<unsigned char>(after[1]) >> (7u - i)) & 1u)
                reader->objData[dst / 8u] |= mask;
            else
                reader->objData[dst / 8u] &= static_cast<std::uint8_t>(~mask);
        }
        const auto crc = data.crc8(0xC0C1, object->second.loc, static_cast<std::int32_t>(end));
        reader->objData[end] = static_cast<std::uint8_t>(crc);
        reader->objData[end + 1u] = static_cast<std::uint8_t>(crc >> 8);
        DwgObjectFrame check;
        if (!check.readAt(data, DRW::AC1024, object->second.loc)) return false;
        for (std::size_t i = 0; i < 8u; ++i)
            if (bit(check.body(), found + 16u + i) !=
                ((static_cast<unsigned char>(after[1]) >> (7u - i)) & 1u)) return false;
        return true;
    }
};

// The production validator is linked from the in-tree adapter, not public library API.
bool dwgNativeAc1024SelectedBlockBody(const DwgVerifiedLineLayerRead::BlockWitness&,
                                      const DRW_Block_Record&, const DRW_DwgFramePublication&);

// Force the first private model-record snapshot allocation to fail. This
// exercises the normal reader capture path while preserving parsing.
class BlockCaptureAllocationAdapter : public dx_iface {
public:
    mutable bool inject{true};
private:
    bool selectDwgAc1024PlanarSource(DRW_DwgAc1024PlanarSource::Kind kind,
                                     std::uint32_t handle) const override {
        if (inject && kind == DRW_DwgAc1024PlanarSource::Kind::BlockRecord && handle == 0x17u) {
            inject = false;
            captureAllocationCountdown = 0;
        }
        return kind == DRW_DwgAc1024PlanarSource::Kind::Line;
    }
};

class DxIfaceStandardDwgCaptureTestAccess {
public:
    static bool lineLayer(const dx_iface& iface, const dx_data& data) {
        return iface.hasAc1024LineLayerObservation(data);
    }
    static bool lineLayerMutations(dx_iface& iface, dx_data& data) {
        if (!lineLayer(iface, data) || data.layers.size() != 2u
            || !data.m_ac1024NoExtensionLayerControlSource) return false;
        const auto token = data.m_ac1024LineLayerReadToken;
        if (!token) return false;
        data.m_ac1024LineLayerReadToken.reset();
        if (lineLayer(iface, data)) return false;
        data.m_ac1024LineLayerReadToken = token;
        if (!lineLayer(iface, data)) return false;
        auto layer = std::find_if(data.layers.begin(), data.layers.end(),
            [](const DRW_Layer& item) { return item.name == "0"; });
        if (layer == data.layers.end()) return false;
        const auto name = layer->name;
        layer->name = "wrong";
        if (lineLayer(iface, data)) return false;
        layer->name = name;
        auto& control = data.m_dwgLayerControlPublication;
        const auto handles = control.m_controlHandles;
        if (handles.size() != 2u) return false;
        control.m_controlHandles[0] = control.m_controlHandles[1];
        if (lineLayer(iface, data)) return false;
        control.m_controlHandles = handles;
        control.m_controlHandles.erase(std::remove(control.m_controlHandles.begin(),
            control.m_controlHandles.end(), layer->handle), control.m_controlHandles.end());
        if (lineLayer(iface, data)) return false;
        control.m_controlHandles = handles;
        auto& source = *data.m_ac1024NoExtensionLayerControlSource;
        const auto start = source.m_raw.m_rawBytes.size() * 8u - source.m_raw.m_bodyBitSize;
        const auto bit = start + 8u; // first member role after compact null owner
        if (bit >= source.m_raw.m_rawBytes.size() * 8u) return false;
        auto& byte = source.m_raw.m_rawBytes[bit / 8u];
        const auto saved = byte;
        byte ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        if (lineLayer(iface, data)) return false;
        byte = saved;
        const auto parent = layer->parentHandle;
        layer->parentHandle++;
        if (lineLayer(iface, data)) return false;
        layer->parentHandle = parent;
        iface.m_ac1024LineLayerObservation.sources = 0u;
        if (lineLayer(iface, data)) return false;
        iface.m_ac1024LineLayerObservation.sources = 2u;
        if (lineLayer(iface, data)) return false;
        iface.m_ac1024LineLayerObservation.sources = 1u;
        iface.m_ac1024LineLayerObservation.publications = 0u;
        if (lineLayer(iface, data)) return false;
        iface.m_ac1024LineLayerObservation.publications = 2u;
        if (lineLayer(iface, data)) return false;
        iface.m_ac1024LineLayerObservation.publications = 1u;
        return lineLayer(iface, data);
    }
    static std::shared_ptr<const DwgVerifiedLineLayerRead> blockToken(const dx_data& data) {
        return data.m_ac1024LineLayerReadToken;
    }
    static bool rejectsStaleBlockToken(dx_data& data,
            const std::shared_ptr<const DwgVerifiedLineLayerRead>& stale) {
        if (!stale || !data.hasCompleteDwgBlockRecordControlMembership()) return false;
        const auto current=data.m_ac1024LineLayerReadToken;
        data.m_ac1024LineLayerReadToken=stale;
        const bool rejected=!data.hasCompleteDwgBlockRecordControlMembership();
        data.m_ac1024LineLayerReadToken=current;
        return rejected && data.hasCompleteDwgBlockRecordControlMembership();
    }
    static bool verifiedSelectedBlock(const dx_data& data) {
        return data.m_ac1024BlockWitnessRequired && data.m_ac1024LineLayerReadToken
            && data.m_ac1024LineLayerReadToken->blockWitness().present
            && data.hasCompleteDwgBlockRecordControlMembership();
    }
    static bool selectedBlockMutations(dx_data& data) {
        if (!data.m_ac1024BlockWitnessRequired || !data.m_ac1024LineLayerReadToken
            || !data.m_ac1024LineLayerReadToken->blockWitness().present
            || !data.hasCompleteDwgBlockRecordControlMembership()) return false;
        const auto witness=data.m_ac1024LineLayerReadToken->blockWitness();
        auto model=std::find_if(data.blockRecords.begin(),data.blockRecords.end(),
            [&](const DRW_Block_Record& item){return item.handle==witness.record.m_handle;});
        if (model==data.blockRecords.end() || !data.mBlock) return false;
        const auto& control=data.m_dwgBlockControlPublication;
        if (!dwgNativeAc1024SelectedBlockBody(witness,*model,control)) return false;
        for (const std::size_t bit : {298u,306u}) {
            auto damaged=witness;
            damaged.recordBody[bit/8u] ^= static_cast<std::uint8_t>(0x80u >> (bit%8u));
            if (dwgNativeAc1024SelectedBlockBody(damaged,*model,control)) return false;
        }

        DRW_Line* line=nullptr;
        for (auto* entity:data.mBlock->ent) if (entity && entity->handle==witness.line.m_handle)
            line=dynamic_cast<DRW_Line*>(entity);
        if (!line) return false;
        const auto savedToken=data.m_ac1024LineLayerReadToken;
        data.m_ac1024LineLayerReadToken.reset();
        if (data.hasCompleteDwgBlockRecordControlMembership()) return false;
        data.m_ac1024LineLayerReadToken=savedToken;
        ++data.m_ac1024BlockWitnessGeneration;
        if (data.hasCompleteDwgBlockRecordControlMembership()) return false;
        --data.m_ac1024BlockWitnessGeneration;
        const auto oldCanExplode=model->canExplode;model->canExplode=!oldCanExplode;
        if (data.hasCompleteDwgBlockRecordControlMembership()) return false;
        model->canExplode=oldCanExplode;
        const auto oldLayout=model->layoutHandle;model->layoutHandle^=1u;
        if (data.hasCompleteDwgBlockRecordControlMembership()) return false;
        model->layoutHandle=oldLayout;
        const auto oldParent=line->parentHandle;line->parentHandle=0xF1u;
        if (data.hasCompleteDwgBlockRecordControlMembership()) return false;
        line->parentHandle=oldParent;
        auto& handles=data.m_dwgBlockControlPublication.m_controlHandles;
        if (handles.size()!=2u) return false;
        std::swap(handles[0],handles[1]);
        if (data.hasCompleteDwgBlockRecordControlMembership()) return false;
        std::swap(handles[0],handles[1]);
        const auto offset=data.m_dwgBlockControlPublication.m_sourceOffset;
        ++data.m_dwgBlockControlPublication.m_sourceOffset;
        if (data.hasCompleteDwgBlockRecordControlMembership()) return false;
        data.m_dwgBlockControlPublication.m_sourceOffset=offset;
        return data.hasCompleteDwgBlockRecordControlMembership();
    }
    static bool complete(const dx_iface& iface, const dx_data& data) {
        return iface.hasCompleteAc1024LayerSourceEvidence(data);
    }
    static bool headerLayer(const dx_iface& iface, const dx_data& data) {
        if (!iface.hasAc1024LineLayerObservation(data)
            || !data.m_ac1024LineLayerReadToken) return false;
        const auto& witness = data.m_ac1024LineLayerReadToken->headerLayerWitness();
        return witness.present && witness.bitOffset == 739u * 8u
            && witness.target == 0x27u && witness.envelopeCrc == 0x3a94u;
    }
    static void diagnose(const dx_iface& iface, const dx_data& data) {
        const auto& control = data.m_dwgLayerControlPublication;
        std::cerr << "layers=" << data.layers.size()
                  << " sources=" << data.m_ac1024LayerSources.size()
                  << " publications=" << data.m_ac1024LayerPublications.size()
                  << " control_seen=" << data.m_dwgLayerControlPublicationSeen
                  << " control_failed=" << data.m_dwgLayerControlCaptureFailed
                  << " noext_failed=" << data.m_ac1024NoExtensionLayerControlCaptureFailed
                  << " noext_seen=" << data.m_ac1024NoExtensionLayerControlSource.has_value()
                  << " members=" << control.m_controlHandles.size()
                  << " xdictflag=" << unsigned(control.m_xDictFlag)
                  << " xdict=" << control.m_xDictHandle
                  << " complete=" << complete(iface, data) << '\n';
        for (const auto& layer : data.layers)
            std::cerr << "layer " << layer.name << " handle=" << layer.handle
                      << " parent=" << layer.parentHandle << " control=" << control.m_handle << '\n';
    }
    static bool materialComplete(const dx_iface& iface, const dx_data& data) {
        return iface.hasCompleteAc1024DefaultMaterialSourceEvidence(data);
    }
    static bool outputInspected(const dx_iface& iface) {
        return iface.m_ac1024DefaultLayersInspected;
    }
    static DwgVerifiedLineLayerRead::BlockWitness* mutableWitness(dx_data& data) {
        if (!data.m_ac1024LineLayerReadToken) return nullptr;
        // The reader allocated a mutable object before publishing it as const;
        // mutation is confined to this test and restored before retry.
        return const_cast<DwgVerifiedLineLayerRead::BlockWitness*>(
            &data.m_ac1024LineLayerReadToken->blockWitness());
    }
    static void setBlockWitnessRequired(dx_data& data, bool value) {
        data.m_ac1024BlockWitnessRequired=value;
    }
    // Exercise the actual private staged LAYER inspector using malformed
    // copies of its current TABLES view. The real destination is untouched
    // when the inspector rejects; the writer is retried without this hook.
    static bool installBoundProviderMutation(dx_iface& iface, int mode,
                                             bool& inspected, bool& changed) {
        if (!iface.dxfW || !iface.m_ac1024BoundLineRequired
            || !iface.dxfW->m_dxfTablesWriteInspector) return false;
        iface.dxfW->m_dxfTablesWriteInspector = [&iface,mode,&inspected,&changed](const auto& view) {
            std::string bytes(view.bytes);
            const auto profile=view.compatibilityProfile==dxfRW::DxfCompatibilityProfile::StandaloneSafe
                ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy;
            dx_raster_output::Cursor cursor(bytes,view.binary,profile);
            dx_raster_output::Token token;
            std::size_t begin=std::string::npos, end=std::string::npos;
            std::size_t typeAt=std::string::npos, nameAt=std::string::npos, handleAt=std::string::npos;
            bool layer=false, selected=false;
            while (!cursor.done()) {
                const auto start=cursor.position();
                if (!cursor.next(token)) return false;
                if (token.code==0) {
                    if (layer && selected) { end=start; break; }
                    layer=token.text=="LAYER"; selected=false;
                    if (layer) { begin=start; typeAt=static_cast<std::size_t>(token.text.data()-bytes.data()); handleAt=std::string::npos; }
                } else if (layer && token.code==5 && token.text=="10") {
                    handleAt=static_cast<std::size_t>(token.text.data()-bytes.data());
                } else if (layer && token.code==2 && token.text=="0") {
                    selected=true; nameAt=static_cast<std::size_t>(token.text.data()-bytes.data());
                }
            }
            if (!selected || begin==std::string::npos || end==std::string::npos
                || typeAt==std::string::npos || nameAt==std::string::npos || handleAt==std::string::npos || end<=begin) return false;
            switch (mode) {
            case 1: bytes.replace(typeAt,5u,"STYLE"); break; // wrong kind
            case 2: bytes.insert(end,bytes.substr(begin,end-begin)); break; // duplicate
            case 3: bytes.erase(begin,end-begin); break; // missing
            case 4: bytes[nameAt]='X'; break; // renamed
            case 5: bytes[handleAt+1u]='1'; break; // wrong target
            default: return false;
            }
            // Keep the altered view structurally tokenizable so the target
            // must reject the selected provider change itself.
            if (!dx_raster_output::inspect(bytes,view.binary,
                    [](std::string_view,std::uint32_t,std::string_view){return true;},profile)) return false;
            changed=true;
            // Exercise this target directly, rather than relying on a prior
            // general table inspector to reject the manipulated bytes.
            auto mutated=view; mutated.bytes=bytes; inspected=true;
            return iface.inspectAc1024BoundLineLayer(mutated);
        };
        return true;
    }
    static bool boundLineRequired(const dx_iface& iface) { return iface.m_ac1024BoundLineRequired; }
    static bool boundLineInspected(const dx_iface& iface) {
        return iface.m_ac1024BoundLineRequired && iface.m_ac1024BoundLineLayerInspected
            && iface.m_ac1024BoundLineEntitiesInspected && iface.m_ac1024BoundLineEmitted
            && iface.m_ac1024BoundLayerEmitted;
    }
    static std::shared_ptr<const DwgVerifiedLineLayerRead> replaceLineToken(
            dx_data& data, std::shared_ptr<const DwgVerifiedLineLayerRead> replacement) {
        auto old=data.m_ac1024LineLayerReadToken;
        data.m_ac1024LineLayerReadToken=std::move(replacement);
        return old;
    }

    static DRW_UnsupportedObject& materialFrame(dx_data& data) {
        return data.m_opaqueDwgSourceFrames.at({data.importGeneration, data.materials.front().handle});
    }
    static DRW_UnsupportedObject& plotFrame(dx_data& data) {
        return data.m_opaqueDwgSourceFrames.at(
            {data.importGeneration, data.dictionaryWithDefaults.front().handle});
    }
    static DRW_UnsupportedObject& placeholderFrame(dx_data& data) {
        return data.m_opaqueDwgSourceFrames.at(
            {data.importGeneration, data.placeholders.front().handle});
    }
    static std::optional<dwgHandle>& headerMaterial(dx_data& data) {
        return data.m_ac1024HeaderMaterialSource;
    }
    static bool headerDuplicate(const dx_data& data) {
        return data.m_ac1024HeaderMaterialDuplicate;
    }
    static auto& layerPublication(dx_data& data) {
        return data.m_ac1024LayerPublications.begin()->second;
    }
    static DRW_DwgAc1024LayerControlSource* layerControl(dx_data& data) {
        return data.m_ac1024NoExtensionLayerControlSource
            ? &*data.m_ac1024NoExtensionLayerControlSource : nullptr;
    }
    static bool checkMaterialMutations(dx_iface& iface, dx_data& data) {
        if (!materialComplete(iface, data) || data.materials.size() != 3u) {
            std::cerr << "AC1024 material source evidence missing; count=" << data.materials.size() << '\n';
            return false;
        }
        auto& material = data.materials.front();
        auto source = data.m_opaqueDwgSourceFrames.find({data.importGeneration, material.handle});
        if (source == data.m_opaqueDwgSourceFrames.end() || source->second.m_rawBytes.empty()) return false;
        auto& raw = source->second.m_rawBytes.front();
        const auto savedRaw = raw;
        raw ^= 0x80u;
        if (materialComplete(iface, data)) return false;
        raw = savedRaw;
        const auto savedName = material.m_name;
        material.m_name += "-edited";
        if (materialComplete(iface, data)) return false;
        material.m_name = savedName;
        auto dictionary = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [&material](const DRW_Dictionary& item) { return item.handle == material.parentHandle; });
        if (dictionary == data.dictionaries.end() || dictionary->m_entries.empty()) return false;
        const auto savedHandle = dictionary->m_entries.front().m_handle;
        dictionary->m_entries.front().m_handle ^= 1u;
        if (materialComplete(iface, data)) return false;
        dictionary->m_entries.front().m_handle = savedHandle;
        auto root = std::find_if(data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_MATERIAL";
            });
        if (root == data.namedObjectDictionary.m_entries.end()) return false;
        const auto savedRoot = root->m_handle;
        root->m_handle ^= 1u;
        if (materialComplete(iface, data)) return false;
        root->m_handle = savedRoot;
        auto frame = data.m_standardDwgObjectFrames.find({data.importGeneration, dictionary->handle});
        if (frame == data.m_standardDwgObjectFrames.end() || frame->second.raw.m_rawBytes.empty()) return false;
        auto& dictionaryByte = frame->second.raw.m_rawBytes.front();
        const auto savedDictionaryByte = dictionaryByte;
        dictionaryByte ^= 0x80u;
        if (materialComplete(iface, data)) return false;
        dictionaryByte = savedDictionaryByte;
        frame->second.payloadMatched = false;
        if (materialComplete(iface, data)) return false;
        frame->second.payloadMatched = true;
        auto classEntry = std::find_if(data.dwgClassCoverage.m_entries.begin(),
            data.dwgClassCoverage.m_entries.end(), [](const DRW_DwgClassCoverageEntry& entry) {
                return entry.m_recordName == "MATERIAL";
            });
        if (classEntry == data.dwgClassCoverage.m_entries.end()) return false;
        const auto savedCount = classEntry->m_instanceCount;
        ++classEntry->m_instanceCount;
        if (materialComplete(iface, data)) return false;
        classEntry->m_instanceCount = savedCount;
        return materialComplete(iface, data);
    }
    static bool checkMutations(dx_iface& iface, dx_data& data) {
        if (!complete(iface, data) || data.m_ac1024LayerSources.empty()
            || data.m_ac1024LayerPublications.empty() || data.layers.empty()) return false;
        if (data.layers.size() != 2u) {
            if (!data.m_ac1024NoExtensionLayerControlSource) return false;
            auto& control = *data.m_ac1024NoExtensionLayerControlSource;
            auto& publication = data.m_dwgLayerControlPublication;
            if (!control.matchesAc1024LayerControlWithoutDictionaryFrame(publication)
                || control.matchesAc1024LayerControlFrame(publication)
                || control.m_raw.m_rawBytes.empty() || publication.m_controlHandles.empty()) return false;
            const auto byte = control.m_raw.m_rawBytes.front();
            control.m_raw.m_rawBytes.front() ^= 0x80u;
            if (complete(iface, data)) return false;
            control.m_raw.m_rawBytes.front() = byte;
            const std::uint64_t roleBit = control.m_raw.m_rawBytes.size() * 8u
                - control.m_raw.m_bodyBitSize + (control.m_raw.m_xDictFlag == 0u ? 16u : 8u);
            if (roleBit >= control.m_raw.m_rawBytes.size() * 8u) return false;
            auto& roleByte = control.m_raw.m_rawBytes[roleBit / 8u];
            const auto savedRole = roleByte;
            roleByte ^= static_cast<std::uint8_t>(0x80u >> (roleBit % 8u));
            if (complete(iface, data)) return false;
            roleByte = savedRole;
            const auto handle = publication.m_controlHandles.front();
            publication.m_controlHandles.front() ^= 1u;
            if (complete(iface, data)) return false;
            publication.m_controlHandles.front() = handle;
            if (!complete(iface, data)) return false;
        }
        for (auto& item : data.m_ac1024LayerSources) {
            auto& raw = item.second.m_raw.m_rawBytes;
            if (raw.empty()) return false;
            const auto saved = raw.front();
            raw.front() ^= 0x80u;
            if (complete(iface, data)) return false;
            raw.front() = saved;
            if (!complete(iface, data)) return false;
        }
        auto& source = data.m_ac1024LayerSources.begin()->second;
        auto& publication = data.m_ac1024LayerPublications.at(source.m_raw.m_handle);
        const auto oldOffset = publication.offset;
        ++publication.offset;
        if (complete(iface, data)) return false;
        publication.offset = oldOffset;
        const auto oldByte = source.m_raw.m_rawBytes.front();
        source.m_raw.m_rawBytes.front() ^= 0x80u;
        if (complete(iface, data)) return false;
        source.m_raw.m_rawBytes.front() = oldByte;
        auto layer = std::find_if(data.layers.begin(), data.layers.end(),
            [&source](const DRW_Layer& item) { return item.handle == source.m_raw.m_handle; });
        if (layer == data.layers.end()) return false;
        const auto oldName = layer->name;
        layer->name += "-edited";
        if (complete(iface, data)) return false;
        layer->name = oldName;
        data.m_ac1024LayerEvidenceFailed = true;
        if (complete(iface, data)) return false;
        data.m_ac1024LayerEvidenceFailed = false;
        return complete(iface, data);
    }
};

class BindingAuthor final : public LC3CompatCheck, public DRW_DwgDefaultMaterialProvider,
                            public DRW_DwgCanonicalLayerProvider,
                            public DRW_DwgDefaultPlotStyleProvider {
public:
    explicit BindingAuthor(dwgRW& output, bool material = false, int layerShape = 3,
                           int extraLayers = 0, bool autoPlot = false)
        : output_(output), material_(material), layerShape_(layerShape),
          extraLayers_(extraLayers), autoPlot_(autoPlot) {}
    void writeAppId() override {
        if (failAfterEmptyGroupFrame)
            DwgWriteFailureTestAccess::armAfterEmptyGroupFrame(output_);
    }
    bool failAfterEmptyGroupFrame{false};
    bool failAfterPlanarLineFrame{false};
    bool failAfterLtypeControlFrame{false};
    bool failAfterBlockRecordFrame{false};
    int lineCount{1};
    std::string lineTypeName{"BYLAYER"};
    std::uint32_t linePresetHandle{0};
    std::uint8_t linePresetFlags{0};
    bool linePresetWide{false};
    bool lineLinetypeUnchanged{true};
    void writeLTypes() override {
        if (lineTypeName == "USER_DASH" || lineTypeName == "user_dash") {
            DRW_LType custom;
            custom.name = "USER_DASH";
            output_.addLType(&custom);
        }
    }
    bool wantsDwgDefaultMaterialGraph() const override { return material_; }
    bool wantsDwgDefaultPlotStyleGraph() const override { return autoPlot_; }
    void dwgDefaultPlotStyleGraphPlanned(std::uint32_t, std::uint32_t placeholder) override {
        autoPlotPlaceholder_ = placeholder;
    }
    void writeHeader(DRW_Header& header) override {
        header_ = &header;
        if (extraLayers_ <= 0) return;
        header.addDouble("$DIMJOGANG", 0.73, 40);
        header.addInt("$DIMLWD", -2, 70);
        header.addInt("$DIMLWE", -3, 70);
    }
    bool wantsDwgCanonicalLayerNulls(const DRW_Layer&) const override {
        ++canonicalCalls;
        return material_ && layerShape_ == 3;
    }
    bool dwgDefaultMaterialOpaqueReferencesAbsent(std::uint32_t dictionary,
        std::uint32_t byBlock, std::uint32_t byLayer, std::uint32_t global) const override {
        return dictionary && byBlock && byLayer && global;
    }
    void dwgDefaultMaterialGraphPlanned(std::uint32_t, std::uint32_t,
        std::uint32_t, std::uint32_t global) override {
        global_ = global;
        if (autoPlot_ && header_ != nullptr) header_->addStr("$CMATERIAL", DRW::toHexStr(global), 347);
    }
    void writeDwgClasses() override {
        if (failAfterLtypeControlFrame)
            DwgWriteFailureTestAccess::armAfterSelectedLtypeControlFrame(output_);
        if (!material_) return;
        if (autoPlot_) { registered_ = true; return; }
        plotDictionary_ = DRW_DictionaryWithDefault{};
        plotPlaceholder_ = DRW_AcDbPlaceholder{};
        plotDictionary_.handle = 0xA10u;
        plotDictionary_.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        plotDictionary_.cloning = 1; plotDictionary_.hardOwner = 0;
        plotDictionary_.m_entries.push_back({"Normal", 0xA11u});
        plotDictionary_.m_defaultEntryHandle = 0xA11u;
        plotDictionary_.setDwgCommonObjectState(0, 1u, false);
        plotPlaceholder_.handle = 0xA11u;
        plotPlaceholder_.parentHandle = plotDictionary_.handle;
        plotPlaceholder_.setDwgCommonObjectState(0, 1u, false);
        registered_ = output_.registerDictionaryWithDefaultObjectClass(&plotDictionary_)
            && output_.registerDwgNamedObjectDictionaryEntry(
                graphFailure == 4 ? "ALT_PLOT" : "ACAD_PLOTSTYLENAME", plotDictionary_.handle);
    }
    void writeLayers() override {
        DRW_Layer layer;
        if (material_) {
            layer.name = "0"; layer.materialHandle.ref = global_;
            layer.plotStyleHandle.ref = autoPlot_ ? autoPlotPlaceholder_ : plotPlaceholder_.handle;
            if (layerShape_ != 3 && (layerShape_ & 1) != 0)
                layer.setDwgCommonObjectState(0, 1u, false);
            if (layerShape_ != 3 && (layerShape_ & 2) != 0)
                layer.xrefBlockHandle.code = DRW::DwgHardPointer;
            if (incompatible == 1) layer.xrefBlockHandle.ref = 0xB200u;
            if (incompatible == 2) layer.setDwgCommonLinkTailValidated(true);
            if (incompatible == 3) layer.handlePlotS = "BAD";
            if (incompatible == 4) layer.name = "bad:name";
            if (incompatible == 5) layer.materialHandle.ref ^= 1u;
            if (incompatible == 6) layer.unknownHandle.ref = 0xB201u;
            if (incompatible == 7) layer.unknownHandle.code = DRW::DwgHardPointer;
            if (incompatible == 8) layer.unknownHandle.rawCode = DRW::DwgHardPointer;
            const bool layerZeroAdded = output_.addLayer(&layer);
            if (layerShape_ == 3)
                callerUnchanged = layer.extensionDictionaryFlag() == 0u
                    && layer.xrefBlockHandle.code == 0u
                    && layer.xrefBlockHandle.ref == (incompatible == 1 ? 0xB200u : 0u)
                    && layer.hasDwgCommonLinkTail() == (incompatible == 2)
                    && layer.handlePlotS == (incompatible == 3 ? "BAD" : "")
                    && layer.name == (incompatible == 4 ? "bad:name" : "0")
                    && layer.materialHandle.ref == (incompatible == 5 ? (global_ ^ 1u) : global_)
                    && layer.unknownHandle.ref == (incompatible == 6 ? 0xB201u : 0u)
                    && layer.unknownHandle.code == (incompatible == 7 ? static_cast<unsigned>(DRW::DwgHardPointer) : 0u)
                    && layer.unknownHandle.rawCode == (incompatible == 8 ? static_cast<unsigned>(DRW::DwgHardPointer) : 0u);
            if (!layerZeroAdded) return;
            if (extraLayers_ < 0) { added = true; return; }
            layer.handle = 0u;
        }
        layer.name = "Defpoints"; added = output_.addLayer(&layer);
        if (material_ && layerShape_ == 3)
            callerUnchanged = callerUnchanged && layer.extensionDictionaryFlag() == 0u
                && layer.xrefBlockHandle.code == 0u && layer.xrefBlockHandle.ref == 0u;
        for (int i = 0; added && i < extraLayers_; ++i) {
            layer.handle = 0u;
            layer.name = "TEST_LAYER_" + std::to_string(i);
            layer.color = 3;
            added = output_.addLayer(&layer);
        }
    }
    void writeTextstyles() override {
        if (extraLayers_ <= 0) return;
        textStyle_.name = "P6_CUSTOM_TEXT";
        textStyleAdded_ = output_.addTextstyle(&textStyle_);
    }
    void writeDimstyles() override {
        if (extraLayers_ <= 0 || !textStyleAdded_) return;
        dimStyle_.name = "P6_CUSTOM_DIM";
        dimStyle_.dimtxstyH.ref = textStyle_.handle;
        dimStyleAdded_ = output_.addDimstyle(&dimStyle_);
    }
    void writeEntities() override {
        if (!autoPlot_) return;
        if (failAfterBlockRecordFrame)
            DwgWriteFailureTestAccess::armAfterSelectedBlockRecordFrame(output_);
        if (failAfterPlanarLineFrame)
            DwgWriteFailureTestAccess::armAfterSelectedPlanarLineFrame(output_);
        DRW_Line line;
        line.lineType = lineTypeName;
        dwgHandle initial;
        if (linePresetHandle) {
            initial.ref = linePresetHandle;
            initial.ref64 = linePresetHandle;
            initial.code = DRW::DwgHardPointer;
            initial.rawCode = 0xau;
            initial.size = 7u;
            if (linePresetWide) initial.ref64 += (std::uint64_t{1} << 32u);
        }
        DrwEntityEncodeTestAccess::setLinetypeHandle(line, initial);
        DrwEntityEncodeTestAccess::setLinetypeFlags(line, linePresetFlags);
        line.basePoint = {1., 2., 0.};
        line.secPoint = {4., 5., 0.};
        lineWritten_ = true;
        for (int i = 0; i < lineCount; ++i) {
            line.handle = 0u;
            lineWritten_ = output_.writeLine(&line) && lineWritten_;
            const auto after = DrwEntityEncodeTestAccess::linetypeHandle(line);
            lineLinetypeUnchanged = lineLinetypeUnchanged && line.lineType == lineTypeName
                && after.ref == initial.ref && after.ref64 == initial.ref64
                && after.code == initial.code && after.rawCode == initial.rawCode
                && after.size == initial.size
                && DrwEntityEncodeTestAccess::linetypeFlags(line) == linePresetFlags;
        }
    }
    void writeObjects() override {
        ++objectCalls;
        if (autoPlot_) { objects_ = true; return; }
        if (material_) {
            auto dictionary = plotDictionary_;
            auto placeholder = plotPlaceholder_;
            if (graphFailure == 2) placeholder.parentHandle ^= 1u;
            if (graphFailure == 3) dictionary.m_defaultEntryHandle = 0u;
            if (graphFailure == 5) dictionary.m_entries.front().m_name = "Other";
            if (graphFailure == 6) dictionary.m_entries.front().m_handle ^= 1u;
            if (graphFailure == 7) placeholder.setDwgCommonObjectState(0, 0u, false);
            if (graphFailure == 8) dictionary.parentHandle ^= 1u;
            if (graphFailure == 11) placeholder.setDwgCommonObjectState(1, 1u, false);
            if (graphFailure == 12) dictionary.setDwgCommonObjectState(1, 1u, false);
            if (graphFailure == 9) {
                auto bad = dictionary;
                bad.m_entries.front().m_name = "Other";
                if (output_.writeDictionaryWithDefault(&bad)) { objects_ = false; return; }
            }
            if (graphFailure == 10) {
                if (!output_.writeDictionaryWithDefault(&dictionary)) { objects_ = false; return; }
                auto bad = placeholder;
                bad.setDwgCommonObjectState(0, 0u, false);
                if (output_.writeAcDbPlaceholder(&bad)) { objects_ = false; return; }
                objects_ = output_.writeAcDbPlaceholder(&placeholder);
                return;
            }
            objects_ = output_.writeDictionaryWithDefault(&dictionary)
                && (graphFailure == 1 || output_.writeAcDbPlaceholder(&placeholder));
        }
    }
    bool added = false;
    bool registered_ = false, objects_ = false;
    bool textStyleAdded_ = false, dimStyleAdded_ = false;
    bool lineWritten_ = false;
    int incompatible = 0;
    int graphFailure = 0;
    bool callerUnchanged = false;
    mutable unsigned canonicalCalls = 0u;
    unsigned objectCalls = 0u;
private:
    dwgRW& output_;
    DRW_Header* header_ = nullptr;
    bool material_;
    int layerShape_;
    int extraLayers_;
    bool autoPlot_;
    std::uint32_t autoPlotPlaceholder_ = 0u;
    DRW_Textstyle textStyle_;
    DRW_Dimstyle dimStyle_;
    std::uint32_t global_ = 0u;
    DRW_DictionaryWithDefault plotDictionary_;
    DRW_AcDbPlaceholder plotPlaceholder_;
};

class LinetypeReadback final : public LC3CompatCheck {
public:
    void addLine(const DRW_Line& line) override {
        ++count;
        flags = DrwEntityEncodeTestAccess::linetypeFlags(line);
        name = line.lineType;
        handle = line.dwgLinetypeHandle();
        wire = DrwEntityEncodeTestAccess::linetypeHandle(line);
        snapshot = std::make_unique<DRW_Line>(line);
    }
    void addLType(const DRW_LType& record) override {
        if (record.name == "USER_DASH") customHandle = record.handle;
    }
    unsigned count{0};
    std::uint8_t flags{255u};
    std::string name;
    std::uint32_t handle{0}, customHandle{0};
    dwgHandle wire;
    std::unique_ptr<DRW_Line> snapshot;
};

class LinetypeReplayAuthor final : public LC3CompatCheck {
public:
    LinetypeReplayAuthor(dwgRW& writer, DRW_Line& value) : output(writer), line(value) {}
    void writeEntities() override {
        const auto before = DrwEntityEncodeTestAccess::linetypeHandle(line);
        const auto oldFlags = DrwEntityEncodeTestAccess::linetypeFlags(line);
        accepted = output.writeLine(&line);
        const auto after = DrwEntityEncodeTestAccess::linetypeHandle(line);
        unchanged = before.ref == after.ref && before.ref64 == after.ref64
            && before.code == after.code && before.rawCode == after.rawCode
            && before.size == after.size && DrwEntityEncodeTestAccess::linetypeFlags(line) == oldFlags;
    }
    dwgRW& output;
    DRW_Line& line;
    bool accepted{false}, unchanged{false};
};

class LinetypeMinimalAuthor final : public LC3CompatCheck {
public:
    enum class ExplicitTarget { None, Registered, WrongKind, Missing };

    explicit LinetypeMinimalAuthor(dwgRW& writer, const char* linetype)
        : output(writer), name(linetype) {}
    void writeLTypes() override {
        if (name == "USER_DASH" || explicitTarget != ExplicitTarget::None) {
            DRW_LType record;
            record.name = "USER_DASH";
            accepted = output.addLType(&record);
            registeredHandle = record.handle;
        }
    }
    void writeEntities() override {
        DRW_Line line;
        line.lineType = name;
        std::uint32_t handle = 0u;
        switch (explicitTarget) {
        case ExplicitTarget::None: break;
        case ExplicitTarget::Registered: handle = registeredHandle; break;
        case ExplicitTarget::WrongKind: handle = DRW::DwgLayer0Handle; break;
        case ExplicitTarget::Missing: handle = 0x1234u; break;
        }
        line.setDwgLinetypeHandle(handle);
        DrwEntityEncodeTestAccess::setLinetypeFlags(line, presetFlags);
        line.basePoint = {1., 2., 0.}; line.secPoint = {4., 5., 0.};
        const auto before = DrwEntityEncodeTestAccess::linetypeHandle(line);
        accepted = output.writeLine(&line) && accepted;
        const auto after = DrwEntityEncodeTestAccess::linetypeHandle(line);
        unchanged = before.ref == after.ref && before.ref64 == after.ref64
            && before.code == after.code && before.rawCode == after.rawCode
            && before.size == after.size
            && DrwEntityEncodeTestAccess::linetypeFlags(line) == presetFlags;
    }
    dwgRW& output;
    std::string name;
    ExplicitTarget explicitTarget{ExplicitTarget::None};
    std::uint32_t registeredHandle{0u};
    std::uint8_t presetFlags{0};
    bool accepted{true}, unchanged{false};
};

static bool checkPlanarCapture(const std::filesystem::path& path);

static bool checkLinetypeWrites(const std::filesystem::path& scratch, bool keep) {
    struct Example { const char *name; std::uint8_t flags; std::uint32_t preset; std::uint8_t oldFlags; };
    for (const auto& example : {Example{"BYLAYER", 0u, 0u, 0u}, Example{"BYBLOCK", 1u, 0u, 0u},
                                Example{"CONTINUOUS", 2u, 0u, 0u}, Example{"USER_DASH", 3u, 0u, 0u},
                                Example{"user_dash", 3u, 0u, 0u},
                                Example{"BYBLOCK", 3u, DRW::DwgLtypeContinuousHandle, 1u},
                                Example{"MISSING_DASH", 3u, DRW::DwgLtypeContinuousHandle, 0u}}) {
        const auto file = scratch / (std::string("line-") + example.name + "-"
                                     + std::to_string(example.preset) + ".dwg");
        dwgRW writer(file.string().c_str());
        BindingAuthor author(writer, true, 3, -1, true);
        author.lineTypeName = example.name;
        author.linePresetHandle = example.preset;
        author.linePresetFlags = example.oldFlags;
        if (!writer.write(&author, DRW::AC1024, false) || !author.lineWritten_
            || !author.lineLinetypeUnchanged) return false;
        dwgRW reader(file.string().c_str());
        LinetypeReadback capture;
        if (!reader.read(&capture, false) || capture.count != 1u || capture.flags != example.flags)
            return false;
        if (example.flags == 3u) {
            const auto expectedHandle = example.preset ? example.preset : capture.customHandle;
            if (!expectedHandle || capture.handle != expectedHandle || capture.wire.ref64 != expectedHandle
                || capture.wire.code != DRW::DwgHardPointer || capture.wire.rawCode != DRW::DwgHardPointer
                || capture.wire.size != 1u) return false;
        } else if (capture.name != example.name || capture.handle != 0u) {
            return false;
        }
        if (std::string(example.name) == "CONTINUOUS" && example.preset == 0u) {
            if (!checkPlanarCapture(file)) return false;
            const std::string sentinel = "preserve continuous frame destination\n";
            { std::ofstream out(file, std::ios::binary | std::ios::trunc); out << sentinel; }
            author.failAfterPlanarLineFrame = true;
            if (writer.write(&author, DRW::AC1024, false) || !author.lineLinetypeUnchanged) return false;
            { std::ifstream in(file, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {}) != sentinel) return false; }
            author.failAfterPlanarLineFrame = false;
            if (!writer.write(&author, DRW::AC1024, false) || !author.lineLinetypeUnchanged
                || !checkPlanarCapture(file)) return false;
        }
        if (!keep) { std::error_code ignored; std::filesystem::remove(file, ignored); }
    }
    const auto file = scratch / "line-wide-retry.dwg";
    const std::string sentinel = "preserve wide linetype destination\n";
    { std::ofstream out(file, std::ios::binary | std::ios::trunc); out << sentinel; }
    dwgRW writer(file.string().c_str());
    BindingAuthor author(writer, true, 3, -1, true);
    author.lineTypeName = "BYBLOCK";
    author.linePresetHandle = DRW::DwgLtypeContinuousHandle;
    author.linePresetFlags = 1u;
    author.linePresetWide = true;
    if (writer.write(&author, DRW::AC1024, false) || !author.lineLinetypeUnchanged)
        return false;
    { std::ifstream in(file, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(in), {}) != sentinel) return false; }
    author.linePresetWide = false;
    if (!writer.write(&author, DRW::AC1024, false) || !author.lineLinetypeUnchanged)
        return false;
    dwgRW reader(file.string().c_str());
    LinetypeReadback capture;
    if (!reader.read(&capture, false) || capture.count != 1u || capture.flags != 3u
        || capture.handle != DRW::DwgLtypeContinuousHandle || !capture.snapshot) return false;
    auto& parsed = *capture.snapshot;
    auto relativeWide = DrwEntityEncodeTestAccess::linetypeHandle(parsed);
    relativeWide.ref64 += (std::uint64_t{1} << 32u);
    relativeWide.rawCode = 10u;
    relativeWide.size = 5u;
    DrwEntityEncodeTestAccess::setLinetypeHandle(parsed, relativeWide);
    const auto replayFile = scratch / "line-setter-retry.dwg";
    const std::string replaySentinel = "preserve setter retry destination\n";
    { std::ofstream out(replayFile, std::ios::binary | std::ios::trunc); out << replaySentinel; }
    dwgRW replayWriter(replayFile.string().c_str());
    LinetypeReplayAuthor replayAuthor(replayWriter, parsed);
    if (replayWriter.write(&replayAuthor, DRW::AC1024, false)
        || replayAuthor.accepted || !replayAuthor.unchanged) return false;
    { std::ifstream in(replayFile, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(in), {}) != replaySentinel) return false; }
    parsed.setDwgLinetypeHandle(DRW::DwgLtypeContinuousHandle);
    auto reset = DrwEntityEncodeTestAccess::linetypeHandle(parsed);
    if (reset.ref != DRW::DwgLtypeContinuousHandle || reset.ref64 != reset.ref
        || reset.code != DRW::DwgHardPointer || reset.rawCode != DRW::DwgHardPointer
        || reset.size != 0u) return false;
    if (!replayWriter.write(&replayAuthor, DRW::AC1024, false)
        || !replayAuthor.accepted || !replayAuthor.unchanged) return false;
    parsed.lineType = "BYLAYER";
    parsed.setDwgLinetypeHandle(0u);
    reset = DrwEntityEncodeTestAccess::linetypeHandle(parsed);
    if (reset.ref || reset.ref64 || reset.code || reset.rawCode || reset.size
        || DrwEntityEncodeTestAccess::linetypeFlags(parsed) != 0u) return false;
    if (!replayWriter.write(&replayAuthor, DRW::AC1024, false)
        || !replayAuthor.accepted || !replayAuthor.unchanged) return false;
    dwgRW clearReader(replayFile.string().c_str());
    LinetypeReadback clearCapture;
    if (!clearReader.read(&clearCapture, false) || clearCapture.count != 1u
        || clearCapture.flags != 0u || clearCapture.name != "BYLAYER" || clearCapture.handle)
        return false;
    std::string savedOutput;
    { std::ifstream in(replayFile, std::ios::binary);
      savedOutput.assign(std::istreambuf_iterator<char>(in), {}); }
    DrwEntityEncodeTestAccess::setLinetypeFlags(parsed, 3u);
    if (replayWriter.write(&replayAuthor, DRW::AC1024, false)
        || replayAuthor.accepted || !replayAuthor.unchanged) return false;
    { std::ifstream in(replayFile, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(in), {}) != savedOutput) return false; }
    parsed.setDwgLinetypeHandle(DRW::DwgLtypeContinuousHandle);
    if (!replayWriter.write(&replayAuthor, DRW::AC1024, false)
        || !replayAuthor.accepted || !replayAuthor.unchanged) return false;
    for (const auto& item : {std::pair<const char*, std::uint8_t>{"BYBLOCK", 1u},
                             {"CONTINUOUS", 2u}}) {
        parsed.lineType = item.first;
        DrwEntityEncodeTestAccess::setLinetypeFlags(parsed, 3u);
        parsed.setDwgLinetypeHandle(0u);
        if (DrwEntityEncodeTestAccess::linetypeFlags(parsed) != 0u
            || !replayWriter.write(&replayAuthor, DRW::AC1024, false)
            || !replayAuthor.accepted || !replayAuthor.unchanged) return false;
        dwgRW derivedReader(replayFile.string().c_str());
        LinetypeReadback derived;
        if (!derivedReader.read(&derived, false) || derived.count != 1u
            || derived.flags != item.second || derived.name != item.first || derived.handle)
            return false;
        parsed.setDwgLinetypeHandle(DRW::DwgLtypeContinuousHandle);
    }
    if (!keep) { std::error_code ignored; std::filesystem::remove(replayFile, ignored); }
    if (!keep) { std::error_code ignored; std::filesystem::remove(file, ignored); }
    for (const auto version : {DRW::AC1015, DRW::AC1027}) {
        for (const auto& example : {Example{"BYLAYER", 0u, 0u, 0u},
                                    Example{"BYBLOCK", 1u, 0u, 0u},
                                    Example{"CONTINUOUS", 2u, 0u, 0u},
                                    Example{"USER_DASH", 3u, 0u, 0u}}) {
            const auto versionFile = scratch / ("line-version-" + std::to_string(version)
                                                 + "-" + example.name + ".dwg");
            dwgRW versionWriter(versionFile.string().c_str());
            LinetypeMinimalAuthor versionAuthor(versionWriter, example.name);
            if (!versionWriter.write(&versionAuthor, version, false)
                || !versionAuthor.accepted || !versionAuthor.unchanged) return false;
            dwgRW versionReader(versionFile.string().c_str());
            LinetypeReadback versionCapture;
            if (!versionReader.read(&versionCapture, false) || versionCapture.count != 1u
                || versionCapture.flags != example.flags) return false;
            if (example.flags == 3u) {
                if (!versionCapture.customHandle || versionCapture.handle != versionCapture.customHandle)
                    return false;
            } else if (versionCapture.name != example.name || versionCapture.handle != 0u) {
                return false;
            }
            if (!keep) { std::error_code ignored; std::filesystem::remove(versionFile, ignored); }
        }
    }
    // Refuse names with no table record and explicit-handle flags with no
    // handle. Each refusal must preserve both caller state and destination,
    // then allow a corrected write using the same public facade.
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool staleFlags : {false, true}) {
            const auto failureFile = scratch / ("line-missing-" + std::to_string(version)
                                                 + (staleFlags ? "-flag.dwg" : "-name.dwg"));
            const std::string original = "preserve missing linetype destination\n";
            { std::ofstream out(failureFile, std::ios::binary | std::ios::trunc); out << original; }
            dwgRW retryWriter(failureFile.string().c_str());
            LinetypeMinimalAuthor retryAuthor(retryWriter, staleFlags ? "BYLAYER" : "MISSING_DASH");
            retryAuthor.presetFlags = staleFlags ? 3u : 0u;
            if (retryWriter.write(&retryAuthor, version, false)
                || retryAuthor.accepted || !retryAuthor.unchanged) return false;
            { std::ifstream in(failureFile, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(in), {}) != original) return false; }
            retryAuthor.name = "BYLAYER";
            retryAuthor.presetFlags = 0u;
            retryAuthor.accepted = true;
            if (!retryWriter.write(&retryAuthor, version, false)
                || !retryAuthor.accepted || !retryAuthor.unchanged) return false;
            dwgRW retryReader(failureFile.string().c_str());
            LinetypeReadback retryCapture;
            if (!retryReader.read(&retryCapture, false) || retryCapture.count != 1u
                || retryCapture.flags != 0u || retryCapture.name != "BYLAYER"
                || retryCapture.handle != 0u) return false;
            if (!keep) { std::error_code ignored; std::filesystem::remove(failureFile, ignored); }
        }
        using Target = LinetypeMinimalAuthor::ExplicitTarget;
        for (const auto target : {Target::WrongKind, Target::Missing}) {
            const auto file = scratch / ("line-invalid-explicit-" + std::to_string(version)
                + (target == Target::WrongKind ? "-wrong-kind.dwg" : "-missing.dwg"));
            const std::string sentinel = "preserve invalid explicit linetype destination\n";
            { std::ofstream destination(file, std::ios::binary); destination << sentinel; }
            dwgRW writer(file.string().c_str());
            LinetypeMinimalAuthor author(writer, "BYLAYER");
            author.explicitTarget = target;
            if (writer.write(&author, version, false) || author.accepted || !author.unchanged)
                return false;
            {
                std::ifstream destination(file, std::ios::binary);
                if (std::string(std::istreambuf_iterator<char>(destination), {}) != sentinel)
                    return false;
            }
            author.explicitTarget = Target::Registered;
            if (!writer.write(&author, version, false) || !author.accepted || !author.unchanged)
                return false;
            dwgRW reader(file.string().c_str());
            LinetypeReadback capture;
            if (!reader.read(&capture, false) || capture.count != 1u || capture.flags != 3u
                || capture.name != "USER_DASH" || capture.handle != author.registeredHandle
                || capture.handle != capture.customHandle
                || capture.wire.rawCode != DRW::DwgHardPointer)
                return false;
            if (!keep) { std::error_code ignored; std::filesystem::remove(file, ignored); }
        }
    }
    return true;
}

class LayerReferenceAuthor final : public LC3CompatCheck {
public:
    explicit LayerReferenceAuthor(dwgRW& writer) : output(writer) {
        target.name = "REFERENCE_LAYER";
        line.layer = "0";
        line.basePoint = {1., 2., 0.};
        line.secPoint = {4., 5., 0.};
    }

    void writeLayers() override { registered = output.addLayer(&target); }
    void writeEntities() override {
        const auto low = repair ? target.handle : static_cast<std::uint32_t>(reference);
        const auto full = repair ? target.handle : reference;
        line.setDwgLayerHandleWireState(low, full, DRW::DwgHardPointer);
        written = output.writeLine(&line);
        unchanged = line.dwgLayerHandle() == low && line.dwgLayerHandle64() == full
            && line.dwgLayerHandleRole() == DRW::DwgHardPointer && line.layer == "0";
    }

    dwgRW& output;
    DRW_Layer target;
    DRW_Line line;
    std::uint64_t reference{0u};
    bool registered{false}, written{false}, unchanged{false}, repair{false};
};

static bool checkEntityLayerReferences(const std::filesystem::path& scratch, bool keep) {
    constexpr std::uint64_t upper = std::uint64_t{1} << 32u;
    const std::array<std::uint64_t, 4> invalid{{DRW::DwgLtypeContinuousHandle, 0x1234u,
        upper, upper | DRW::DwgLayer0Handle}};
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto reference : invalid) {
            const auto file = scratch / ("line-layer-target-" + std::to_string(version)
                + "-" + std::to_string(reference) + ".dwg");
            const std::string sentinel = "preserve invalid entity layer destination\n";
            { std::ofstream destination(file, std::ios::binary); destination << sentinel; }
            dwgRW writer(file.string().c_str());
            LayerReferenceAuthor author(writer);
            author.reference = reference;
            if (writer.write(&author, version, false) || !author.registered
                || author.written || !author.unchanged)
                return false;
            {
                std::ifstream destination(file, std::ios::binary);
                if (std::string(std::istreambuf_iterator<char>(destination), {}) != sentinel)
                    return false;
            }
            author.repair = true;
            if (!writer.write(&author, version, false) || !author.registered
                || !author.written || !author.unchanged)
                return false;
            dwgRW reader(file.string().c_str());
            LinetypeReadback capture;
            if (!reader.read(&capture, false) || capture.count != 1u || !capture.snapshot
                || capture.snapshot->layer != author.target.name
                || capture.snapshot->dwgLayerHandle() != author.target.handle
                || capture.snapshot->dwgLayerHandle64() != author.target.handle
                || capture.snapshot->dwgLayerHandleRole() != DRW::DwgHardPointer)
                return false;
            if (!keep) { std::error_code ignored; std::filesystem::remove(file, ignored); }
        }
    }
    return true;
}

static bool hasCustomDimStyle(const dx_data& data) {
    const auto style = std::find_if(data.textStyles.begin(), data.textStyles.end(),
        [](const DRW_Textstyle& item) { return item.name == "P6_CUSTOM_TEXT"; });
    const auto dim = std::find_if(data.dimStyles.begin(), data.dimStyles.end(),
        [](const DRW_Dimstyle& item) { return item.name == "P6_CUSTOM_DIM"; });
    return style != data.textStyles.end() && dim != data.dimStyles.end()
        && dim->dimtxstyH.ref == style->handle && dim->dimtxsty == style->name
        && dim->get("$DIMTXSTY") != nullptr && dim->get("$DIMTXSTY")->c_str() != nullptr
        && dim->get("$DIMTXSTY")->c_str() == style->name;
}

static bool hasDimensionHeaderValues(const DRW_Header& header, bool hasJogAngle) {
    const auto get = [&header](const std::string& key) -> const DRW_Variant* {
        auto found = header.vars.find(key);
        if (found == header.vars.end()) found = header.vars.find("$" + key);
        return found == header.vars.end() ? nullptr : found->second;
    };
    const auto* dimLwd = get("DIMLWD");
    const auto* dimLwe = get("DIMLWE");
    const auto* dimJog = get("DIMJOGANG");
    return dimLwd && dimLwd->type() == DRW_Variant::INTEGER && dimLwd->i_val() == -2
        && dimLwe && dimLwe->type() == DRW_Variant::INTEGER && dimLwe->i_val() == -3
        && (!hasJogAngle || (dimJog && dimJog->type() == DRW_Variant::DOUBLE
            && std::abs(dimJog->d_val() - 0.73) < 1e-12));
}

// ODA 27.10 independently resaves this generated empty ACAD_GROUP in this
// exact AC1024 wire form. The owner starts immediately after the no-string
// flag and the final four bits belong to the handle-stream alignment.
static bool checkEmptyGroupFrame(const std::filesystem::path& path) {
    struct Capture final : LC3CompatCheck {
        std::map<std::uint32_t, DRW_Dictionary> dictionaries;
        std::map<std::uint32_t, DRW_UnsupportedObject> raw;
        std::map<std::uint32_t, DRW_DwgFramePublication> publications;
        std::map<std::uint32_t, DRW_DwgDictionaryMembership> memberships;
        void addDictionary(const DRW_Dictionary& v) override { dictionaries.emplace(v.handle, v); }
        void addUnsupportedObject(const DRW_UnsupportedObject& v) override { raw.emplace(v.m_handle, v); }
        void addDwgFramePublication(const DRW_DwgFramePublication& v) override { publications.emplace(v.m_handle, v); }
        void addDwgDictionaryMembership(const DRW_DwgDictionaryMembership& v) override { memberships.emplace(v.m_dictionaryHandle, v); }
    } capture;
    const std::string filename = path.string();
    dwgR reader(filename.c_str());
    if (!reader.read(&capture, false) || reader.getVersion() != DRW::AC1024)
        return false;
    const auto group = capture.dictionaries.find(DRW::DwgAcadGroupDictionaryHandle);
    const auto root = capture.dictionaries.find(DRW::DwgNamedObjectsDictionaryHandle);
    const auto raw = capture.raw.find(DRW::DwgAcadGroupDictionaryHandle);
    const auto publication = capture.publications.find(DRW::DwgAcadGroupDictionaryHandle);
    const auto membership = capture.memberships.find(DRW::DwgAcadGroupDictionaryHandle);
    if (group == capture.dictionaries.end() || root == capture.dictionaries.end()
        || raw == capture.raw.end() || publication == capture.publications.end()
        || membership == capture.memberships.end()) return false;
    const auto groupEntry = std::find_if(root->second.m_entries.begin(), root->second.m_entries.end(),
        [](const DRW_Dictionary::Entry& e) { return e.m_name == "ACAD_GROUP"; });
    const std::vector<std::uint8_t> expected{0x0a, 0x80, 0x43, 0x6b, 0x20, 0x20, 0x04, 0x10, 0xc0};
    if (groupEntry == root->second.m_entries.end()
        || groupEntry->m_handle != group->first || !group->second.m_entries.empty()
        || group->second.parentHandle != root->first || group->second.cloning != 1
        || group->second.hardOwner != 0 || raw->second.m_rawBytes != expected
        || raw->second.m_bodyBitSize != 20u
        || !group->second.matchesAc1024DwgFrame(raw->second, publication->second, membership->second)
        || !group->second.matchesAc1024EmptyDwgFrameExact(raw->second, publication->second, membership->second))
        return false;
    // A historical locally generated frame has 28 extra pre-flag bits. Keep
    // the original correlation API compatible while the exact proof refuses it.
    auto historical = raw->second;
    historical.m_rawBytes = {0x0a, 0x80, 0x43, 0x6b, 0x20, 0x20, 0, 0, 0, 0, 0x41, 0x0c};
    historical.m_objectSize = static_cast<std::uint32_t>(historical.m_rawBytes.size());
    historical.m_bodyBitSize = 16u;
    if (!group->second.matchesAc1024DwgFrame(historical, publication->second, membership->second)
        || group->second.matchesAc1024EmptyDwgFrameExact(historical, publication->second, membership->second))
        return false;
    // BS cloning value 1 is legal in a two-byte payload too, but that longer
    // wire profile has no independent witness and must not qualify as exact.
    dwgBufferW alternative;
    alternative.putObjType(DRW::AC1024, DRW_Dictionary::kDwgFixedType);
    dwgHandle self; self.code = 0u; self.ref = group->first; self.ref64 = group->first;
    alternative.putHandle(self);
    alternative.putBitShort(0u); alternative.putBitLong(0); alternative.putBit(1u);
    alternative.putBitLong(0); alternative.put2Bits(0u); alternative.putRawShort16(1u);
    alternative.putRawChar8(0u); alternative.putBit(0u);
    dwgHandle owner; owner.code = 4u; owner.ref = root->first; owner.ref64 = root->first;
    alternative.putHandle(owner); alternative.alignToByte();
    auto alternateFrame = raw->second;
    alternateFrame.m_rawBytes = alternative.data();
    alternateFrame.m_objectSize = static_cast<std::uint32_t>(alternateFrame.m_rawBytes.size());
    if (!alternative.isGood() || alternateFrame.m_objectSize != 10u
        || !group->second.matchesAc1024DwgFrame(alternateFrame, publication->second, membership->second)
        || group->second.matchesAc1024EmptyDwgFrameExact(alternateFrame, publication->second, membership->second))
        return false;
    // Every bit in this exact selected frame is covered, including the flag,
    // soft-pointer role and terminal padding. A corrected original retries.
    for (std::size_t bit = 0; bit < raw->second.m_rawBytes.size() * 8u; ++bit) {
        auto mutation = raw->second;
        mutation.m_rawBytes[bit / 8u] ^= static_cast<std::uint8_t>(1u << (7u - bit % 8u));
        if (group->second.matchesAc1024EmptyDwgFrameExact(mutation, publication->second, membership->second))
            return false;
    }
    auto changedMembership = membership->second;
    ++changedMembership.m_sourceMapOrdinal;
    if (group->second.matchesAc1024EmptyDwgFrameExact(raw->second, publication->second, changedMembership)
        || !group->second.matchesAc1024EmptyDwgFrameExact(raw->second, publication->second, membership->second))
        return false;

    // The ODA-produced empty group uses a different self/owner pair. Rebind
    // synthetic receipts to its independently observed frame bytes to ensure
    // the exact check is not tied to one drawing's handles.
    auto odaTyped = group->second;
    odaTyped.handle = 0x0cu; odaTyped.parentHandle = 0x0au;
    auto odaRaw = raw->second;
    odaRaw.m_handle = 0x0cu; odaRaw.m_parentHandle = 0x0au;
    odaRaw.m_rawBytes = {0x0a, 0x80, 0x43, 0x2b, 0x20, 0x20, 0x04, 0x10, 0xa0};
    auto odaPublication = publication->second;
    odaPublication.m_handle = 0x0cu; odaPublication.m_parentHandle = 0x0au;
    auto odaMembership = membership->second;
    odaMembership.m_dictionaryHandle = 0x0cu;
    if (!odaTyped.matchesAc1024EmptyDwgFrameExact(odaRaw, odaPublication, odaMembership))
        return false;
    // Refuse a corrupted owner role, and prove the original is still usable.
    auto bad = raw->second;
    bad.m_rawBytes[6] ^= 0x08u;
    if (group->second.matchesAc1024DwgFrame(bad, publication->second, membership->second)
        || !group->second.matchesAc1024DwgFrame(raw->second, publication->second, membership->second))
        return false;
    // The source ordinal directly after the group frame must still publish.
    return std::any_of(capture.publications.begin(), capture.publications.end(),
        [&](const auto& item) { return item.second.m_sourceMapOrdinal == publication->second.m_sourceMapOrdinal + 1u; });
}

static bool checkFile(const std::filesystem::path& path, bool expectMaterial,
                      bool expectCustomDimStyle = false) {
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false)
        || !DxIfaceStandardDwgCaptureTestAccess::checkMutations(reader, data)
        || (expectMaterial
            ? !DxIfaceStandardDwgCaptureTestAccess::checkMaterialMutations(reader, data)
            : DxIfaceStandardDwgCaptureTestAccess::materialComplete(reader, data))) {
        std::cerr << "AC1024 layer source/publication binding failed\n";
        DxIfaceStandardDwgCaptureTestAccess::diagnose(reader, data);
        return false;
    }
    if (expectCustomDimStyle && !hasCustomDimStyle(data)) {
        std::cerr << "DWG DIMSTYLE text-style reference was not resolved\n";
        return false;
    }
    return true;
}

static bool checkDimStyleVersions(const std::filesystem::path& directory, bool keep) {
    for (const auto version : {DRW::AC1015, DRW::AC1021, DRW::AC1024, DRW::AC1027}) {
        const auto path = directory / ("dimstyle-" + std::to_string(version) + ".dwg");
        dwgRW output(path.string().c_str());
        BindingAuthor author(output, false, 3, 1);
        const bool written = output.write(&author, version, false)
            && author.textStyleAdded_ && author.dimStyleAdded_;
        dx_data data;
        dx_iface reader;
        bool resolved = written && reader.fileImport(path.string(), &data, false)
            && hasCustomDimStyle(data);
        resolved = resolved && hasDimensionHeaderValues(data.headerC, version > DRW::AC1018);
        std::error_code error;
        if (!keep) std::filesystem::remove(path, error);
        if (!resolved) {
            std::cerr << "DWG DIMSTYLE text-style resolution failed for version " << version << '\n';
            return false;
        }
    }
    return true;
}

static bool checkOutput(const std::filesystem::path& input,
                        const std::filesystem::path& output, bool binary,
                        std::size_t expectedLayers = 2u, bool expectReactors = false) {
    dx_data source; dx_iface reader;
    if (!reader.fileImport(input.string(), &source, false)) return false;
    auto& capturedHeader = DxIfaceStandardDwgCaptureTestAccess::headerMaterial(source);
    if (!capturedHeader) return false;
    const auto originalHeader = *capturedHeader;
    auto forgedHeader = originalHeader;
    forgedHeader.ref ^= 1u;
    reader.addDwgAc1024HeaderMaterialSource(forgedHeader);
    if (DxIfaceStandardDwgCaptureTestAccess::headerDuplicate(source)
        || capturedHeader->ref != originalHeader.ref) return false;
    class Writer final : public dx_iface {
    public:
        bool mutate = false, mutated = false, mutateLine = false;
        int providerMutation=0;
        bool providerHookInstalled=false, providerInspected=false, providerChanged=false;
        void writeHeader(DRW_Header& header) override {
            if (providerMutation) providerHookInstalled=DxIfaceStandardDwgCaptureTestAccess::installBoundProviderMutation(
                *this,providerMutation,providerInspected,providerChanged);
            dx_iface::writeHeader(header);
        }
        void writeObjects() override {
            dx_iface::writeObjects();
            if (mutateLine && cData && cData->mBlock && !cData->mBlock->ent.empty()) {
                auto* line=dynamic_cast<DRW_Line*>(cData->mBlock->ent.front());
                if (line) { line->layer="wrong"; mutated=true; }
            }
            if (mutate && cData != nullptr) {
                DxIfaceStandardDwgCaptureTestAccess::materialFrame(*cData).m_rawBytes.front() ^= 0x80u;
                mutated = true;
            }
        }
    } writer;
    const auto write = [&]() {
        return writer.fileExport(output.string(), DRW::AC1024, binary, &source,
            false, true, dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::Legacy);
    };
    const auto verify = [&]() {
        dx_data actual; dx_iface imported;
        if (!imported.fileImport(output.string(), &actual, false)
            || actual.layers.size() != expectedLayers || actual.dictionaryWithDefaults.size() != 1u
            || actual.rawDictionaryWithDefaults.size() != 1u
            || actual.rawDictionaryWithDefaults.front().name != "ACDBDICTIONARYWDFLT"
            || actual.rawPlaceholders.size() != 1u || actual.materials.size() != 3u
            || !actual.hasNamedObjectDictionary) return false;
        const auto& plot = actual.rawPlaceholders.front();
        const auto& dict = actual.dictionaryWithDefaults.front();
        const auto global = std::find_if(actual.materials.begin(), actual.materials.end(),
            [](const DRW_Material& item) { return item.m_name == "Global"; });
        const auto byLayer = std::find_if(actual.materials.begin(), actual.materials.end(),
            [](const DRW_Material& item) { return item.m_name == "ByLayer"; });
        std::uint32_t currentMaterial = 0u; bool currentPresent = false;
        if (global == actual.materials.end() || dict.m_defaultEntryHandle != plot.handle
            || byLayer == actual.materials.end()
            || !actual.headerC.getDxfMaterialReferenceHandle(currentMaterial, currentPresent)
            || !currentPresent || currentMaterial != (expectReactors ? global->handle : byLayer->handle)
            || plot.parentHandle != dict.handle
            || dict.reactorHandles != (expectReactors
                ? std::vector<std::uint32_t>{actual.namedObjectDictionary.handle}
                : std::vector<std::uint32_t>{})
            || std::count_if(plot.groups.begin(), plot.groups.end(), [](const DRW_Variant& value) {
                return value.code() == 102;
            }) != (expectReactors ? 2 : 0)
            || std::count_if(actual.namedObjectDictionary.m_entries.begin(),
                actual.namedObjectDictionary.m_entries.end(), [&dict](const auto& entry) {
                    return entry.m_name == "ACAD_PLOTSTYLENAME" && entry.m_handle == dict.handle;
                }) != 1) return false;
        if (expectedLayers > 2u) {
            if (!hasDimensionHeaderValues(actual.headerC, true)) return false;
            const auto style = std::find_if(actual.textStyles.begin(), actual.textStyles.end(),
                [](const DRW_Textstyle& item) { return item.name == "P6_CUSTOM_TEXT"; });
            const auto dim = std::find_if(actual.dimStyles.begin(), actual.dimStyles.end(),
                [](const DRW_Dimstyle& item) { return item.name == "P6_CUSTOM_DIM"; });
            if (style == actual.textStyles.end() || dim == actual.dimStyles.end()
                || dim->dimtxstyH.ref != style->handle) return false;
        }
        for (const auto& layer : actual.layers) {
            std::uint32_t material = 0u, plotStyle = 0u; bool hasMaterial = false, hasPlot = false;
            if (!layer.getDxfMaterialHandle(material, hasMaterial) || !hasMaterial
                || !layer.getDxfPlotStyleHandle(plotStyle, hasPlot) || !hasPlot
                || material != global->handle || plotStyle != plot.handle) return false;
        }
        if (expectReactors) {
            std::size_t lines = 0u;
            if (actual.mBlock == nullptr) return false;
            for (const auto* entity : actual.mBlock->ent) {
                const auto* line = dynamic_cast<const DRW_Line*>(entity);
                if (line == nullptr || line->basePoint.x != 1. || line->basePoint.y != 2.
                    || line->basePoint.z != 0. || line->secPoint.x != 4.
                    || line->secPoint.y != 5. || line->secPoint.z != 0.
                    || line->layer != "0") return false;
                ++lines;
            }
            if (lines != 1u) return false;
        }
        return true;
    };
    if (!write() || !DxIfaceStandardDwgCaptureTestAccess::outputInspected(writer)
        || (expectReactors && !DxIfaceStandardDwgCaptureTestAccess::boundLineInspected(writer))
        || !verify()) {
        std::cerr << "AC1024 selected layer output failed\n"; return false;
    }
    const std::string sentinel = "keep AC1024 layer destination\n";
    const auto refuse = [&]() {
        { std::ofstream f(output, std::ios::binary | std::ios::trunc); f << sentinel; }
        if (write()) return false;
        std::ifstream f(output, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), {}) == sentinel;
    };
    if (expectReactors) {
        if (!source.mBlock || source.mBlock->ent.size()!=1u) return false;
        auto* selected=dynamic_cast<DRW_Line*>(source.mBlock->ent.front());
        if (!selected) return false;
        auto* witness=DxIfaceStandardDwgCaptureTestAccess::mutableWitness(source);
        if (!witness || !witness->present || !witness->generated) return false;
        const auto savedWitness=*witness;
        for (int mode=1; mode<=5; ++mode) {
            writer.providerMutation=mode;
            writer.providerHookInstalled=writer.providerInspected=writer.providerChanged=false;
            if (!refuse() || !writer.providerHookInstalled || !writer.providerInspected
                || !writer.providerChanged) {
                std::cerr << "staged provider mutation not inspected, mode=" << mode << '\n';
                return false;
            }
            writer.providerMutation=0;
            if (!write() || !DxIfaceStandardDwgCaptureTestAccess::boundLineInspected(writer)
                || !verify()) return false;
        }
        witness->present=false;
        if (!refuse()) return false;
        *witness=savedWitness;
        DxIfaceStandardDwgCaptureTestAccess::setBlockWitnessRequired(source,false);
        if (!refuse()) return false;
        DxIfaceStandardDwgCaptureTestAccess::setBlockWitnessRequired(source,true);
        ++witness->line.m_sourceOffset;
        if (!refuse()) return false;
        *witness=savedWitness;
        ++witness->record.m_handle;
        if (!refuse()) return false;
        *witness=savedWitness;
        ++witness->control.m_sourceMapOrdinal;
        if (!refuse()) return false;
        *witness=savedWitness;
        // Role and target controls: mutate source evidence only after capture,
        // then require the staged writer to refuse before publication.
        for (const std::size_t bit : {64u,72u,80u,88u,96u,104u}) {
            witness->generatedControlBody[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
            if (!refuse()) return false;
            *witness=savedWitness;
        }
        for (const std::size_t bit : {298u,306u,314u,322u,330u,338u,346u,354u,362u,370u,378u}) {
            witness->recordBody[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
            if (!refuse()) return false;
            *witness=savedWitness;
        }
        const auto originalAngle=selected->xAxisAngle;
        selected->xAxisAngle=1.0;
        if (!refuse()) return false;
        selected->xAxisAngle=originalAngle;
        const auto originalFlags=DrwEntityEncodeTestAccess::linetypeFlags(*selected);
        DrwEntityEncodeTestAccess::setLinetypeFlags(*selected,static_cast<std::uint8_t>(originalFlags^1u));
        if (!refuse()) return false;
        DrwEntityEncodeTestAccess::setLinetypeFlags(*selected,originalFlags);
        for (int field=0; field<=10; ++field) {
            DrwEntityEncodeTestAccess::toggleWireField(*selected,field);
            if (!refuse()) return false;
            DrwEntityEncodeTestAccess::toggleWireField(*selected,field);
        }
        const auto name=selected->layer;
        selected->layer="wrong";
        if (!refuse()) return false;
        selected->layer=name;
        const auto saved=selected->basePoint.x;
        selected->basePoint.x+=1.0;
        if (!refuse()) return false;
        selected->basePoint.x=saved;
        writer.mutateLine=true; writer.mutated=false;
        if (!refuse() || !writer.mutated) return false;
        writer.mutateLine=false; selected->layer=name;
        source.layers.push_back(source.layers.front());
        if (!refuse()) return false;
        source.layers.pop_back();
        dx_iface otherReader; dx_data other;
        if (!otherReader.fileImport(input.string(), &other, false)) return false;
        const auto otherToken=DxIfaceStandardDwgCaptureTestAccess::blockToken(other);
        const auto currentToken=DxIfaceStandardDwgCaptureTestAccess::replaceLineToken(source,otherToken);
        if (!refuse()) return false;
        DxIfaceStandardDwgCaptureTestAccess::replaceLineToken(source,currentToken);
        if (!write() || !DxIfaceStandardDwgCaptureTestAccess::boundLineInspected(writer)) return false;
    }
    auto& layer = source.layers.front();
    const auto savedPlot = layer.plotStyleHandle.ref;
    layer.plotStyleHandle.ref ^= 1u;
    if (!refuse()) return false;
    layer.plotStyleHandle.ref = savedPlot;
    const auto savedMaterial = layer.materialHandle.ref;
    layer.materialHandle.ref ^= 1u;
    if (!refuse()) return false;
    layer.materialHandle.ref = savedMaterial;
    auto& header = DxIfaceStandardDwgCaptureTestAccess::headerMaterial(source);
    if (!header) return false;
    const auto savedHeader = *header;
    header->ref ^= 1u;
    if (!refuse()) return false;
    *header = savedHeader;
    header->rawCode ^= 1u;
    if (!refuse()) return false;
    *header = savedHeader;
    const auto alternate = std::find_if(source.materials.begin(), source.materials.end(),
        [&](const DRW_Material& material) { return material.handle != savedHeader.ref; });
    if (alternate == source.materials.end()) return false;
    header->ref = alternate->handle;
    header->ref64 = alternate->handle;
    if (!refuse()) return false;
    *header = savedHeader;
    auto& publication = DxIfaceStandardDwgCaptureTestAccess::layerPublication(source);
    const auto savedOffset = publication.offset;
    ++publication.offset;
    if (!refuse()) return false;
    publication.offset = savedOffset;
    if (expectedLayers != 2u) {
        auto* control = DxIfaceStandardDwgCaptureTestAccess::layerControl(source);
        if (control == nullptr || control->m_raw.m_rawBytes.empty()) return false;
        auto& controlByte = control->m_raw.m_rawBytes.front();
        const auto savedControlByte = controlByte;
        controlByte ^= 0x80u;
        if (!refuse()) return false;
        controlByte = savedControlByte;
    }
    if (expectedLayers > 2u) {
        auto dim = std::find_if(source.dimStyles.begin(), source.dimStyles.end(),
            [](const DRW_Dimstyle& item) { return item.name == "P6_CUSTOM_DIM"; });
        if (dim == source.dimStyles.end()) return false;
        const auto savedTextHandle = dim->dimtxstyH.ref;
        dim->dimtxstyH.ref = 0xEFFFu;
        dim->dimtxstyH.ref64 = 0xEFFFu;
        if (!refuse()) return false;
        dim->dimtxstyH.ref = savedTextHandle;
        dim->dimtxstyH.ref64 = savedTextHandle;
        dim->add("$DIMTXSTY", 340, "WRONG_STYLE");
        if (!refuse()) return false;
        dim->add("$DIMTXSTY", 340, dim->dimtxsty);
    }
    auto& plotRaw = DxIfaceStandardDwgCaptureTestAccess::plotFrame(source).m_rawBytes.front();
    const auto savedPlotRaw = plotRaw;
    plotRaw ^= 0x80u;
    if (!refuse()) return false;
    plotRaw = savedPlotRaw;
    if (expectReactors) {
        auto& placeholderRaw = DxIfaceStandardDwgCaptureTestAccess::placeholderFrame(source).m_rawBytes;
        if (placeholderRaw.empty()) return false;
        const auto saved = placeholderRaw.back();
        placeholderRaw.back() ^= 1u;
        if (!refuse()) return false;
        placeholderRaw.back() = saved;
    }
    auto& raw = DxIfaceStandardDwgCaptureTestAccess::materialFrame(source).m_rawBytes.front();
    const auto savedRaw = raw;
    writer.mutate = true;
    if (!refuse() || !writer.mutated) return false;
    raw = savedRaw; writer.mutate = false;
    return write() && DxIfaceStandardDwgCaptureTestAccess::outputInspected(writer)
        && (!expectReactors || DxIfaceStandardDwgCaptureTestAccess::boundLineInspected(writer)) && verify();
}
static bool checkMultiLineDefaultExport(const std::filesystem::path& input,
                                        const std::filesystem::path& output, bool binary) {
    dx_iface reader; dx_data source;
    if (!reader.fileImport(input.string(),&source,false) || !source.mBlock || source.mBlock->ent.size()!=17u) return false;
    dx_iface writer;
    if (!writer.fileExport(output.string(),DRW::AC1024,binary,&source,false,true,
            dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible,dx_dwgReadCompletenessPolicy::RequireComplete)
        || DxIfaceStandardDwgCaptureTestAccess::boundLineRequired(writer)) return false;
    dx_iface importer; dx_data actual;
    return importer.fileImport(output.string(),&actual,false) && actual.mBlock && actual.mBlock->ent.size()==17u;
}
class GeneratedLineReaderCapture final : public LC3CompatCheck,
        public DRW_DwgAc1024PlanarSourceHandler, public DwgVerifiedLineLayerSink {
public:
    dwgRW* facade{nullptr};
    bool mutate{false}, mutationWorked{false}, complete{false}, qualifiedBlock{false};
    DwgVerifiedLineLayerRead::BlockWitness witness;
    std::shared_ptr<const DwgVerifiedLineLayerRead> readToken;
    std::optional<DRW_Block_Record> model;
    DRW_DwgFramePublication blockControl;
    mutable bool injectAllocation{false};
    unsigned tickets{0u}; bool generated{false}; std::uint32_t control{0u};
    void addHeader(const DRW_Header*) override {
        if (mutate && facade) mutationWorked=DwgReadObservationTestAccess::changeGeneratedLineBit(*facade,39u);
    }
    void addBlockRecord(const DRW_Block_Record& value) override {
        if (value.name=="*Model_Space") model=value;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& p) override {
        if (p.m_encodedType==DRW::DwgLayerControlObjectType) control=p.m_handle;
        if (p.m_encodedType==DRW::DwgBlockControlObjectType) blockControl=p;
    }
    bool wantsDwgAc1024PlanarSource() const override { return true; }
    bool selectDwgAc1024PlanarSource(DRW_DwgAc1024PlanarSource::Kind kind,std::uint32_t) const override {
        return kind==DRW_DwgAc1024PlanarSource::Kind::Line;
    }
    void addDwgAc1024PlanarSource(const DRW_DwgAc1024PlanarSource&) override {}
    void endDwgAc1024PlanarSource(bool value) override { complete=value; }
    std::uint32_t dwgLineLayerControl(std::uint32_t,std::uint32_t) const noexcept override {
        if (injectAllocation) { injectAllocation=false; captureAllocationCountdown=0; }
        return control;
    }
    void verifiedDwgLineLayer(const DwgVerifiedLineLayerTicket& ticket) noexcept override {
        ++tickets; readToken=ticket.read();
        generated=readToken && readToken->generatedLineProfile();
        try {
            if (ticket.read()) witness=ticket.read()->blockWitness();
            qualifiedBlock=ticket.read() && model && ticket.read()->blockWitness().generated
                && dwgNativeAc1024SelectedBlockBody(ticket.read()->blockWitness(),*model,blockControl);
        } catch (...) { qualifiedBlock=false; }
    }
};

// Mutate one source body bit in the uncompressed generated OBJECTS page,
// reseal that frame and its enclosing page. Reject ambiguous matches; these
// are source-file role controls rather than edits to the published witness.
template <std::size_t N>
static bool mutateGeneratedBlockSource(const std::vector<std::uint8_t>& original,
        const std::array<std::uint8_t,N>& body, std::size_t bit,
        std::vector<std::uint8_t>& output) {
    if (bit>=N*8u) return false;
    const auto hit=std::search(original.cbegin(),original.cend(),body.cbegin(),body.cend());
    if (hit==original.cend() || std::search(std::next(hit),original.cend(),body.cbegin(),body.cend())!=original.cend()) return false;
    const auto at=static_cast<std::size_t>(hit-original.cbegin());
    dwgBuffer input(original.data(),original.size()); DwgObjectFrame frame;
    bool found=false; std::size_t frameOffset=0u;
    for (std::size_t prefix=2u; prefix<=10u; ++prefix) {
        if (at>=prefix && frame.readAt(input,DRW::AC1024,at-prefix)
            && frame.body().size()==N && std::equal(frame.body().begin(),frame.body().end(),body.begin())
            && input.getPosition()==at+N+2u) {found=true;frameOffset=at-prefix;break;}
    }
    if (!found) return false;
    const auto get32=[](const std::uint8_t* p){ return static_cast<std::uint32_t>(p[0])
        | static_cast<std::uint32_t>(p[1])<<8u | static_cast<std::uint32_t>(p[2])<<16u
        | static_cast<std::uint32_t>(p[3])<<24u;};
    const auto put32=[](std::uint8_t* p,std::uint32_t n){for(unsigned i=0;i<4u;++i)p[i]=static_cast<std::uint8_t>(n>>(i*8u));};
    std::size_t page=0u; std::vector<std::uint8_t> header(32u);
    for (std::size_t p=0x100u;p+32u<=at;p+=0x20u) {
        std::copy_n(original.data()+p,32u,header.data());dwgCompressor::decrypt18Hdr(header.data(),32u,p);
        const auto size=get32(header.data()+8u);
        if(get32(header.data())!=0x4163043bu || size!=get32(header.data()+12u)
            || size>original.size()-(p+32u) || at<p+32u || at+N+2u>p+32u+size) continue;
        const auto dataCrc=dwgUtil::checksum18(0u,original.data()+p+32u,size);
        const auto headerCrc=get32(header.data()+24u);put32(header.data()+24u,0u);
        if(dataCrc!=get32(header.data()+28u) || dwgUtil::checksum18(dataCrc,header.data(),32u)!=headerCrc) continue;
        if(page) return false;
        page=p;
    }
    if (!page) return false;
    output=original; output[at+bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
    dwgBuffer changed(output.data(),output.size());
    const auto crc=changed.crc8(0xC0C1,static_cast<std::int32_t>(frameOffset),static_cast<std::int32_t>(at+N));
    output[at+N]=static_cast<std::uint8_t>(crc); output[at+N+1u]=static_cast<std::uint8_t>(crc>>8u);
    std::copy_n(output.data()+page,32u,header.data());dwgCompressor::decrypt18Hdr(header.data(),32u,page);
    const auto size=get32(header.data()+8u), pageCrc=dwgUtil::checksum18(0u,output.data()+page+32u,size);
    put32(header.data()+28u,pageCrc);put32(header.data()+24u,0u);
    put32(header.data()+24u,dwgUtil::checksum18(pageCrc,header.data(),32u));
    dwgCompressor::decrypt18Hdr(header.data(),32u,page);std::copy(header.begin(),header.end(),output.begin()+static_cast<std::ptrdiff_t>(page));
    dwgBuffer verified(output.data(),output.size());
    return frame.readAt(verified,DRW::AC1024,frameOffset) && frame.body().size()==N;
}

static bool checkGeneratedLineCapabilityCollision(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),{});
    if (bytes.empty()) return false;
    dwgRW reader(path.string().c_str()); GeneratedLineReaderCapture sink; sink.facade=&reader;
    if (!reader.readBuffer(bytes.data(),bytes.size(),&sink,false)
        || !sink.complete || sink.tickets!=1u || !sink.generated) return false;
    sink.mutate=true; sink.tickets=0u; sink.generated=false;
    const bool read=reader.readBuffer(bytes.data(),bytes.size(),&sink,false);
    if (!sink.mutationWorked || !read || !sink.complete || sink.tickets!=1u || sink.generated) {
        std::cerr << "collision control: mutation=" << sink.mutationWorked << " read=" << read
                  << " complete=" << sink.complete << " tickets=" << sink.tickets
                  << " generated=" << sink.generated << '\n'; return false;
    }
    sink.mutate=false; sink.tickets=0u; sink.generated=false;
    if (!reader.readBuffer(bytes.data(),bytes.size(),&sink,false)
        || !sink.complete || sink.tickets!=1u || !sink.generated) return false;
    sink.injectAllocation=true; captureAllocationFailed=false; sink.tickets=0u;
    if (!reader.readBuffer(bytes.data(),bytes.size(),&sink,false)
        || !captureAllocationFailed || sink.complete || sink.tickets!=0u) return false;
    sink.tickets=0u; sink.generated=false; sink.qualifiedBlock=false;
    if (!reader.readBuffer(bytes.data(),bytes.size(),&sink,false)
        || !sink.complete || sink.tickets!=1u || !sink.generated || !sink.qualifiedBlock) return false;
    // Independently alter each selected role/target in the source file and
    // repair frame/page checksums; the positive bytes are retried each time.
    const auto witness=sink.witness;
    for (const int kind : {1,2}) {
        const std::vector<std::size_t> bits=kind==1
            ? std::vector<std::size_t>{64u,72u,80u,88u,96u,104u}
            : std::vector<std::size_t>{298u,306u,314u,322u,330u,338u,346u,354u,362u,370u,378u};
        for (const auto bit : bits) {
            std::vector<std::uint8_t> damaged;
            const bool changed=kind==1
                ? mutateGeneratedBlockSource(bytes,witness.generatedControlBody,bit,damaged)
                : mutateGeneratedBlockSource(bytes,witness.recordBody,bit,damaged);
            if (!changed) { std::cerr << "source mutation failed kind=" << kind << " bit=" << bit << '\n'; return false; }
            sink.model.reset(); sink.blockControl={}; sink.tickets=0u; sink.qualifiedBlock=false;
            (void)reader.readBuffer(damaged.data(),damaged.size(),&sink,false);
            if (sink.qualifiedBlock) { std::cerr << "source mutation qualified kind=" << kind << " bit=" << bit << '\n'; return false; }
            sink.model.reset(); sink.blockControl={}; sink.tickets=0u; sink.generated=false; sink.qualifiedBlock=false;
            if (!reader.readBuffer(bytes.data(),bytes.size(),&sink,false)
                || !sink.complete || sink.tickets!=1u || !sink.generated || !sink.qualifiedBlock) {
                std::cerr << "source retry failed kind=" << kind << " bit=" << bit << '\n'; return false;
            }
        }
    }
    return true;
}

class PlanarCapture final : public LC3CompatCheck,
                            public DRW_DwgAc1024PlanarSourceHandler {
public:
    bool enabled{true};
    bool throwOnLine{false};
    int throwAtSource{0};
    bool throwInSelector{false};
    bool throwInWants{false};
    bool throwInEnd{false};
    bool failCaptureAllocation{false};
    bool lineOnly{false};
    bool mutateModelName{false};
    bool mutationWorked{false};
    bool sawOriginalName{false};
    dwgRW* facade{nullptr};
    int lineCallbacks{0};
    int sourceCalls{0};
    int lineSources{0};
    int blockSources{0};
    int endCalls{0};
    bool complete{false};
    bool valid{true};
    bool checkedExactMutations{false};
    bool checkedBlockRecord{false};
    mutable std::size_t selections{0};
    std::map<std::uint32_t, std::string> publishedBlockNames;
    std::map<std::uint32_t, DRW_DwgFramePublication> publications;
    bool wantsDwgAc1024PlanarSource() const override {
        if (throwInWants) throw std::runtime_error("opt-in failure");
        return enabled;
    }
    bool selectDwgAc1024PlanarSource(DRW_DwgAc1024PlanarSource::Kind kind,
                                     std::uint32_t) const override {
        ++selections;
        if (throwInSelector) throw std::runtime_error("selection failure");
        if (failCaptureAllocation && kind == DRW_DwgAc1024PlanarSource::Kind::Line)
            captureAllocationCountdown = 0;
        return !lineOnly || kind == DRW_DwgAc1024PlanarSource::Kind::Line;
    }
    void addHeader(const DRW_Header*) override {
        if (mutateModelName && facade)
            mutationWorked = DwgReadObservationTestAccess::changeModelBlockName(*facade);
    }
    void addLine(const DRW_Line&) override {
        ++lineCallbacks;
        if (throwOnLine) throw std::runtime_error("abort line transaction");
    }
    void addBlockRecord(const DRW_Block_Record& record) override {
        publishedBlockNames[record.handle] = record.name;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& publication) override {
        publications[publication.m_handle] = publication;
    }
    void addDwgAc1024PlanarSource(const DRW_DwgAc1024PlanarSource& source) override {
        ++sourceCalls;
        if (sourceCalls == throwAtSource) throw std::runtime_error("observer failure");
        valid = valid && source.body && !source.body->empty() && source.handle != 0u
            && source.offsetSpace == DRW_DwgFrameOffsetSpace::DecodedBuffer;
        if (source.kind == DRW_DwgAc1024PlanarSource::Kind::Line) {
            ++lineSources;
            valid = valid && source.line && !source.blockRecord
                && source.line->handle == source.handle && lineCallbacks > 0;
            const auto publication = publications.find(source.handle);
            if (publication == publications.end() || !source.line ||
                !source.line->matchesAc1024PlanarDwgSourceExact(source, publication->second)) {
                valid = false;
            } else if (!checkedExactMutations) {
                checkedExactMutations = true;
                // Fixed bytes come from the independently peer-read canonical
                // generated frame; the production classifier is not the oracle.
                const std::vector<std::uint8_t> explicitExpected{
                    0x04,0xc0,0x4d,0xa5,0x37,0x00,0x01,0x0e,0xc0,0x00,0x00,0x00,0x00,0x00,
                    0x3c,0x0f,0xf0,0x00,0x00,0x00,0x00,0x00,0x01,0x04,0x00,0x00,0x00,0x00,
                    0x00,0x00,0x00,0x04,0x0c,0x00,0x00,0x00,0x00,0x00,0x00,0x51,0x03,0x18,
                    0x28,0x89,0x28,0x88,0x00};
                const std::vector<std::uint8_t> implicitExpected{
                    0x04,0xc0,0x4d,0xa5,0x34,0x00,0x01,0x0e,0xc0,0x00,0x00,0x00,0x00,0x00,
                    0x3c,0x0f,0xf0,0x00,0x00,0x00,0x00,0x00,0x01,0x04,0x00,0x00,0x00,0x00,
                    0x00,0x00,0x00,0x04,0x0c,0x00,0x00,0x00,0x00,0x00,0x00,0x51,0x03,0x18,
                    0x28,0x89,0x00};
                auto continuousExpected = implicitExpected;
                continuousExpected[4] = 0x36;
                valid = valid && (*source.body == implicitExpected || *source.body == explicitExpected
                                  || *source.body == continuousExpected);
                auto changed = source;
                auto body = *source.body;
                changed.body = &body;
                for (const std::size_t bit : std::array<std::size_t, 10>{
                         26u, 33u, 38u, 39u, 66u, 328u, 329u, 337u, 353u, source.body->size() * 8u - 1u}) {
                    body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
                    valid = valid && !source.line->matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                    body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
                }
                body = *source.body;
                body.insert(body.begin() + 41, 3u, 0u); // historical extra 24-bit gap
                changed.bodyBitSize = 40u;
                valid = valid && !source.line->matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                changed = source;
                ++changed.ordinal;
                valid = valid && !source.line->matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                auto alteredPublication = publication->second;
                alteredPublication.m_encodedType = 18;
                valid = valid && !source.line->matchesAc1024PlanarDwgSourceExact(source, alteredPublication);
                DRW_Line alteredLine = *source.line;
                alteredLine.basePoint.x += 1.0;
                changed = source;
                changed.line = &alteredLine;
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                alteredLine.layer = "other";
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                alteredLine.lineType = source.line->lineType == "CONTINUOUS" ? "BYLAYER" : "CONTINUOUS";
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                DrwEntityEncodeTestAccess::setLinetypeFlags(alteredLine,
                    source.line->lineType == "CONTINUOUS" ? 0u : 2u);
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                alteredLine.xAxisAngle = 1.0;
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                alteredLine.setDwgLayerHandleWireState(
                    alteredLine.dwgLayerHandle(), alteredLine.dwgLayerHandle64() + (std::uint64_t{1} << 32u),
                    alteredLine.dwgLayerHandleRole());
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                DrwEntityEncodeTestAccess::changeWideLinetype(alteredLine);
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                DrwEntityEncodeTestAccess::changeLayerHandleSize(alteredLine);
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                DrwEntityEncodeTestAccess::changeLinetypeHandleCode(alteredLine);
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                alteredLine = *source.line;
                alteredLine.thickness = -0.0;
                valid = valid && !alteredLine.matchesAc1024PlanarDwgSourceExact(changed, publication->second);
                valid = valid && source.line->matchesAc1024PlanarDwgSourceExact(source, publication->second);
            }
        } else {
            ++blockSources;
            valid = valid && source.blockRecord && !source.line
                && source.blockRecord->handle == source.handle
                && publishedBlockNames.count(source.handle) == 1u
                && !source.blockRecord->name.empty();
            const auto publication = publications.find(source.handle);
            if (publication == publications.end() || !source.blockRecord ||
                source.blockRecord->inspectAc1024DwgSourceName(source, publication->second) !=
                    DRW_DwgAc1024BlockNameProfile::UnterminatedNoTail)
                valid = false;
            if (publication != publications.end() && source.blockRecord) {
                checkedBlockRecord = true;
                valid = valid && source.blockRecord->matchesAc1024DwgObservedRecord(source, publication->second);
            }
            if (mutateModelName && source.blockRecord->name == "*Model_Space") {
                sawOriginalName = publishedBlockNames[source.handle] == "*model_Space";
            }
        }
    }
    void endDwgAc1024PlanarSource(bool value) override {
        ++endCalls;
        complete = value;
        if (throwInEnd) throw std::runtime_error("completion failure");
    }
};

// An internal source-built consumer; this proves publication binding only.
class LtypeControlCapture final : public LC3CompatCheck, public DwgVerifiedTableCandidateSink,
                                  public DRW_DwgPhysicalSourceEvidenceHandler {
public:
    bool enabled{true};
    bool publicEnabled{false};
    unsigned publicCalls{0u};
    bool failCaptureAllocation{false};
    bool sawControl{false};
    bool valid{true};
    unsigned tickets{0u};
    DRW_DwgFramePublication publication;
    bool selectDwgPhysicalSourceEvidence(std::uint16_t schema, std::uint16_t kind) const override {
        return publicEnabled && schema == DRW_DWG_PHYSICAL_SOURCE_SCHEMA_1
            && kind == DRW_DWG_PHYSICAL_SOURCE_AC1024_LTYPE_CONTROL;
    }
    void addDwgPhysicalSourceEvidence(const DRW_DwgPhysicalSourceEvidence& value) override {
        ++publicCalls;
        valid = valid && sawControl && value.handle == publication.m_handle
            && value.offset == publication.m_sourceOffset && value.ordinal == publication.m_sourceMapOrdinal;
    }
    bool wantsVerifiedAc1024LTypeControl() const noexcept override {
        if (enabled && failCaptureAllocation) captureAllocationCountdown = 0;
        return enabled;
    }
    bool wantsVerifiedTableCandidate(std::uint32_t handle) const noexcept override {
        return handle == DRW::DwgLtypeControlHandle;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_handle == DRW::DwgLtypeControlHandle) {
            sawControl = true;
            publication = value;
        }
    }
    void verifiedTableCandidate(const DwgVerifiedTableCandidateTicket& ticket) noexcept override {
        ++tickets;
        valid = valid && sawControl && ticket.kind() == DwgVerifiedTableCandidateKind::LTypeControl
            && ticket.version() == DRW::AC1024 && ticket.classNumber() == DRW::DwgLTypeControlObjectType
            && ticket.handle() == publication.m_handle && ticket.offset() == publication.m_sourceOffset
            && ticket.ordinal() == publication.m_sourceMapOrdinal && ticket.space() == publication.m_sourceOffsetSpace
            && ticket.frame().offset() == ticket.offset() && ticket.frame().body().size() == 14u
            && ticket.frame().objectDataBitSize() == 42u && ticket.frame().handleStreamBitSize() == 70u
            && publication.m_carrier == DRW_DwgFramePublication::Carrier::Control && ticket.batch()
            && publication.m_controlHandles.size() == 3u
            && publication.m_controlHandles[0] == DRW::DwgLtypeContinuousHandle
            && publication.m_controlHandles[1] == DRW::DwgLtypeByLayerHandle
            && publication.m_controlHandles[2] == DRW::DwgLtypeByBlockHandle;
    }
};
bool checkPublicPhysicalSourceConsumer(const char* path);

static bool checkLtypeControlCapture(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.empty()) return false;
    dwgRW reader(path.string().c_str());
    LtypeControlCapture capture;
    capture.enabled = false;
    if (!reader.readBuffer(bytes.data(), bytes.size(), &capture, false) || capture.tickets != 0u) return false;
    capture.enabled = true;
    capture.publicEnabled = true;
    capture.sawControl = false;
    if (!reader.readBuffer(bytes.data(), bytes.size(), &capture, false) || capture.tickets != 1u || capture.publicCalls != 1u || !capture.valid) {
        std::cerr << "LTYPE control ticket missing or invalid: " << capture.tickets << " " << capture.valid << "\n";
        return false;
    }
    capture.publicEnabled = false;
    capture.failCaptureAllocation = true;
    captureAllocationFailed = false;
    if (!reader.readBuffer(bytes.data(), bytes.size(), &capture, false)
        || !captureAllocationFailed || capture.tickets != 1u) return false;
    capture.failCaptureAllocation = false;
    if (reader.readBuffer(nullptr, 0u, &capture, false) || capture.tickets != 1u) return false;
    capture.publicEnabled = true;
    capture.sawControl = false;
    return reader.readBuffer(bytes.data(), bytes.size(), &capture, false)
        && capture.tickets == 2u && capture.publicCalls == 2u && capture.valid;
}

static bool checkPlanarCapture(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.empty()) return false;
    dwgRW reader(path.string().c_str());
    PlanarCapture capture;
    capture.facade = &reader;
    struct Trace {
        PlanarCapture& capture;
        int stage{0};
        bool success{false};
        ~Trace() { if (!success) std::cerr << "planar capture failed at " << stage
            << " end=" << capture.endCalls << " complete=" << capture.complete
            << " valid=" << capture.valid << " source=" << capture.sourceCalls
            << " lines=" << capture.lineSources << " blocks=" << capture.blockSources
            << " mutation=" << capture.mutationWorked << "/" << capture.sawOriginalName << '\n'; }
    } trace{capture};
    auto read = [&] { return reader.readBuffer(bytes.data(), bytes.size(), &capture, false); };
    trace.stage = 1;
    if (!read() || !capture.complete || !capture.valid || capture.endCalls != 1
        || capture.lineSources != 1 || capture.blockSources == 0 || !capture.checkedExactMutations
        || !capture.checkedBlockRecord) return false;
    const int previousSources = capture.sourceCalls;
    trace.stage = 2;
    if (reader.readBuffer(nullptr, 0, &capture, false) || capture.complete
        || capture.endCalls != 2 || capture.sourceCalls != previousSources) return false;
    trace.stage = 3;
    if (!read() || !capture.complete || capture.endCalls != 3) return false;
    trace.stage = 4;
    capture.enabled = false;
    const int beforeOptOut = capture.sourceCalls;
    if (!read() || capture.sourceCalls != beforeOptOut || capture.endCalls != 3) return false;
    capture.enabled = true;
    capture.throwAtSource = capture.sourceCalls + 2;
    trace.stage = 5;
    if (!read() || capture.complete || capture.endCalls != 4) return false;
    capture.throwAtSource = 0;
    trace.stage = 6;
    if (!read() || !capture.complete || capture.endCalls != 5) return false;
    const int beforeAbort = capture.sourceCalls;
    capture.throwOnLine = true;
    trace.stage = 7;
    if (read() || capture.complete || capture.sourceCalls != beforeAbort
        || capture.endCalls != 6) return false;
    capture.throwOnLine = false;
    trace.stage = 8;
    if (!read() || !capture.complete || capture.endCalls != 7) return false;
    capture.throwInSelector = true;
    trace.stage = 9;
    if (!read() || capture.complete || capture.endCalls != 8) return false;
    capture.throwInSelector = false;
    capture.lineOnly = true;
    const int oldBlocks = capture.blockSources;
    const int oldLines = capture.lineSources;
    trace.stage = 10;
    if (!read() || !capture.complete || capture.endCalls != 9
        || capture.blockSources != oldBlocks || capture.lineSources != oldLines + 1) return false;
    capture.failCaptureAllocation = true;
    trace.stage = 11;
    if (!read() || !captureAllocationFailed || capture.complete || capture.endCalls != 10)
        return false;
    capture.failCaptureAllocation = false;
    trace.stage = 12;
    if (!read() || !capture.complete || capture.endCalls != 11) return false;
    capture.lineOnly = false;
    capture.mutateModelName = true;
    trace.stage = 13;
    const bool mutationRead = read();
    if (!mutationRead || !capture.complete) std::cerr << "mutation read=" << mutationRead
        << " error=" << reader.getError() << " entity=" << reader.getEntityParseFailures()
        << " object=" << reader.getObjectParseFailures() << '\n';
    trace.success = mutationRead && capture.complete && capture.endCalls == 12
        && capture.mutationWorked && capture.sawOriginalName;
    if (!trace.success) return false;
    capture.mutateModelName = false;
    capture.throwInWants = true;
    trace.stage = 14;
    trace.success = read() && !capture.complete && capture.endCalls == 13;
    if (!trace.success) return false;
    capture.throwInWants = false;
    capture.throwInEnd = true;
    trace.stage = 15;
    trace.success = read() && capture.endCalls == 14;
    if (!trace.success) return false;
    capture.throwInEnd = false;
    trace.stage = 16;
    trace.success = read() && capture.complete && capture.endCalls == 15;
    if (!trace.success) return false;
    PlanarCapture missing;
    dwgRW missingReader((path.string() + ".missing").c_str());
    trace.stage = 17;
    trace.success = !missingReader.read(&missing, false) && missing.endCalls == 1
        && !missing.complete && missing.sourceCalls == 0;
    return trace.success;
}

static bool checkPlanarQuota(const std::filesystem::path& path) {
    dwgRW reader(path.string().c_str());
    PlanarCapture capture;
    if (!reader.read(&capture, false) || capture.complete || capture.sourceCalls != 0
        || capture.endCalls != 1 || capture.lineCallbacks != 17 || capture.selections != 17u) return false;
    capture.lineOnly = false;
    capture.enabled = false;
    return reader.read(&capture, false) && capture.endCalls == 1;
}

static bool checkBlockNameWitnesses() {
    using Profile = DRW_DwgAc1024BlockNameProfile;
    struct Witness {
        const char* hex;
        const char* name;
        std::uint32_t handle, handleBits, dataEnd, stringStart;
        Profile profile;
    };
    // Bounded body vectors recorded in the independent LibreDWG/ODA source
    // receipt. They are not complete DWG files or producer-identity proofs.
    const Witness witnesses[] = {
        {"0c4045e90101a802800869500268037803200328036002f80298038003080318032800000501c80141013050311b3136311c50",
         "*Model_Space", 0x17u, 88u, 320u, 75u, Profile::TerminatedSixZeroTail},
        {"0c40462902a802800869500280030803800328039002f80298038003080318032800000501c80141013050311d311e50",
         "*Paper_Space", 0x18u, 72u, 312u, 67u, Profile::TerminatedSixZeroTail},
        {"0c4045eb0101a802800861500268037803200328036002f8029803800308031803280567005040540c46ccac81cc4714ac8e00",
         "*Model_Space", 0x17u, 110u, 298u, 75u, Profile::UnterminatedNoTail},
        {"0c40462b02a802800861500280030803800328039002f8029803800308031803280567005040540c474c4794ac8e40",
         "*Paper_Space", 0x18u, 86u, 290u, 67u, Profile::UnterminatedNoTail},
        {"0c4045e90101a802800861500268037803200328036002f80298038003080318032805670050404c140c46cc4d8c471400",
         "*Model_Space", 0x17u, 94u, 298u, 75u, Profile::UnterminatedNoTail},
        {"0c40462902a802800861500280030803800328039002f80298038003080318032805670050404c140c474c479400",
         "*Paper_Space", 0x18u, 78u, 290u, 67u, Profile::UnterminatedNoTail}
    };
    const auto nibble = [](char c) -> unsigned {
        return c <= '9' ? static_cast<unsigned>(c - '0') : static_cast<unsigned>(c - 'a' + 10);
    };
    for (const auto& witness : witnesses) {
        struct WitnessTrace {
            const Witness& witness;
            int stage{0};
            bool success{false};
            ~WitnessTrace() { if (!success) std::cerr << "block witness=" << witness.name
                << " profile=" << static_cast<int>(witness.profile) << " stage=" << stage << '\n'; }
        } trace{witness};
        std::vector<std::uint8_t> body;
        const std::string hex = witness.hex;
        for (std::size_t i = 0; i < hex.size(); i += 2u)
            body.push_back(static_cast<std::uint8_t>((nibble(hex[i]) << 4u) | nibble(hex[i + 1u])));
        DRW_Block_Record record;
        trace.stage = 1;
        if (!DRW_DwgBlockRecordWireAccess::parse(record, body, witness.handleBits) ||
            record.handle != witness.handle || record.name != witness.name) return false;
        const bool model = witness.handle == 0x17u;
        const bool terminated = witness.profile == Profile::TerminatedSixZeroTail;
        const bool explicitXdict = terminated || witness.handleBits == (model ? 94u : 78u);
        if (record.parentHandle != 1u || record.flags != 64 || record.reactorCount() != 0 ||
            record.extensionDictionaryFlag() != (explicitXdict ? 0u : 1u) || record.xDictHandle != 0u ||
            record.xrefBlockHandle.rawCode != DRW::DwgHardPointer || record.xrefBlockHandle.ref != 0u ||
            record.xrefBlockHandle.size != 0u || record.basePoint.x != 0.0 || record.basePoint.y != 0.0 ||
            record.basePoint.z != 0.0 || record.insUnits != 0 || record.canExplode || record.blockScaling != 0u ||
            DRW_DwgBlockRecordWireAccess::block(record) != (model ? 0x1bu : 0x1du) ||
            DRW_DwgBlockRecordWireAccess::end(record) != (model ? 0x1cu : 0x1eu) ||
            record.entityMapCount() != (model ? 1u : 0u) ||
            DRW_DwgBlockRecordWireAccess::entity(record) != (model ? (explicitXdict ? 0x36u : 0xb207u) : 0u) ||
            record.layoutHandle != (explicitXdict ? 0u : (model ? 0xb238u : 0xb239u))) return false;
        DRW_DwgFramePublication publication;
        publication.m_version = DRW::AC1024;
        publication.m_handle = witness.handle;
        publication.m_hasSourceLocation = true;
        publication.m_sourceOffset = 123u;
        publication.m_sourceMapOrdinal = 9u;
        publication.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        publication.m_encodedType = publication.m_resolvedType = DRW::DwgBlockRecordObjectType;
        publication.m_recordName = "block record";
        publication.m_carrier = DRW_DwgFramePublication::Carrier::Typed;
        publication.m_commonHandleDataValidated = true;
        publication.m_commonLinkEvidence = DRW_DwgCommonLinkEvidence::Validated;
        publication.m_parentHandle = record.parentHandle;
        publication.m_numReactors = record.reactorCount();
        publication.m_reactorHandles = record.reactorHandles;
        publication.m_xDictFlag = record.extensionDictionaryFlag();
        publication.m_xDictHandle = record.xDictHandle;
        DRW_DwgAc1024PlanarSource source{DRW_DwgAc1024PlanarSource::Kind::BlockRecord,
            witness.handle, 123u, 9u, DRW_DwgFrameOffsetSpace::DecodedBuffer,
            witness.handleBits, &body, nullptr, &record};
        const auto inspect = [&] { return record.inspectAc1024DwgSourceName(source, publication); };
        const auto observed = [&] { return record.matchesAc1024DwgObservedRecord(source, publication); };
        trace.stage = 2;
        if (inspect() != witness.profile || !observed()) return false;
        for (std::uint32_t bit = 0u; bit < witness.stringStart; ++bit) {
            trace.stage = 3;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            if (inspect() != Profile::Unmatched || observed()) return false;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        }
        for (const auto bit : {witness.stringStart, witness.stringStart + 10u,
                               witness.dataEnd - 17u, witness.dataEnd - 1u}) {
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            if (inspect() != Profile::Unmatched) return false;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        }
        const std::uint32_t tailBit = witness.dataEnd - 18u;
        trace.stage = 4;
        body[tailBit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (tailBit % 8u));
        if (inspect() != Profile::Unmatched) return false;
        body[tailBit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (tailBit % 8u));
        for (std::uint32_t bit = witness.dataEnd; bit < body.size() * 8u; ++bit) {
            trace.stage = 5;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
            // The separate name-only proof intentionally ignores handle bytes.
            if (inspect() != witness.profile || observed()) return false;
            body[bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        }
        ++source.ordinal;
        trace.stage = 6;
        if (inspect() != Profile::Unmatched) return false;
        --source.ordinal;
        ++source.offset;
        if (inspect() != Profile::Unmatched) return false;
        --source.offset;
        ++source.handle;
        if (inspect() != Profile::Unmatched) return false;
        --source.handle;
        source.offsetSpace = DRW_DwgFrameOffsetSpace::Unknown;
        if (inspect() != Profile::Unmatched) return false;
        source.offsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        ++source.bodyBitSize;
        if (inspect() != Profile::Unmatched) return false;
        --source.bodyBitSize;
        publication.m_version = DRW::AC1027;
        if (inspect() != Profile::Unmatched) return false;
        publication.m_version = DRW::AC1024;
        publication.m_encodedType = DRW::DwgLayerObjectType;
        if (inspect() != Profile::Unmatched) return false;
        publication.m_encodedType = DRW::DwgBlockRecordObjectType;
        publication.m_isCustomClass = true;
        if (inspect() != Profile::Unmatched) return false;
        publication.m_isCustomClass = false;
        record.name[1] = static_cast<char>(record.name[1] + ('a' - 'A'));
        if (inspect() != Profile::Unmatched) return false;
        record.name = witness.name;
        ++record.flags;
        trace.stage = 7;
        if (observed()) return false;
        --record.flags;
        record.basePoint.x = -0.0;
        if (observed()) return false;
        record.basePoint.x = 0.0;
        ++record.insUnits;
        if (observed()) return false;
        --record.insUnits;
        record.previewData.push_back(0u);
        if (observed()) return false;
        record.previewData.clear();
        DRW_DwgBlockRecordWireAccess::changeBlockHandle(record);
        if (observed()) return false;
        if (!DRW_DwgBlockRecordWireAccess::parse(record, body, witness.handleBits)) return false;
        DRW_DwgBlockRecordWireAccess::changeEndHandle(record);
        if (observed()) return false;
        // Reset by reparsing after destructive test-only mutations.
        if (!DRW_DwgBlockRecordWireAccess::parse(record, body, witness.handleBits)) return false;
        if (record.entityMapCount() != 0u) {
            DRW_DwgBlockRecordWireAccess::changeEntityHandle(record);
            if (observed()) return false;
            if (!DRW_DwgBlockRecordWireAccess::parse(record, body, witness.handleBits)) return false;
        }
        const auto last = body.back();
        body.pop_back();
        if (inspect() != Profile::Unmatched) return false;
        body.push_back(last);
        captureAllocationFailed = false;
        trace.stage = 8;
        captureAllocationCountdown = 0;
        const auto failed = inspect();
        captureAllocationCountdown = -1;
        if (!captureAllocationFailed || failed != Profile::Unmatched || inspect() != witness.profile)
            return false;
        trace.stage = 9;
        for (long offset : {0L, 1L, 2L, 4L, 8L, 16L, 32L}) {
            captureAllocationFailed = false;
            captureAllocationCountdown = offset;
            const bool accepted = observed();
            captureAllocationCountdown = -1;
            if (!captureAllocationFailed || accepted || !observed()) {
                std::cerr << "block observed allocation offset=" << offset
                          << " accepted=" << accepted << '\n';
                return false;
            }
        }
        trace.success = true;
    }
    return true;
}

static bool checkMechanicalCurrentMaterial(const std::array<const char*, 4>& sources,
                                           const std::filesystem::path& directory) {
    if (!std::filesystem::is_directory(directory)) return false;
    const auto read = [](dx_iface& adapter, const char* path, dx_data& data) {
        return adapter.fileImport(path, &data, false)
            && data.sourceFormat == dx_source_format::DWG && data.sourceVersion == DRW::AC1024;
    };
    const auto write = [](dx_iface& adapter, dx_data& data, const std::filesystem::path& path,
                          bool binary) {
        return adapter.fileExport(path.string(), DRW::AC1024, binary, &data, false, true,
                                  dx_dxfSourceTextPolicy::RequireValidSource,
                                  DRW::DxfTextWritePolicy::RequireLossless,
                                  dx_dxfProxyGraphicsPolicy::FailIfNotPreserved,
                                  dx_dwgReadCompletenessPolicy::RequireComplete);
    };
    const std::array<std::string, 3> labels{{"original", "global", "byblock"}};
    const std::string sentinel = "preserve current-material destination";
    for (const bool binary : {false, true}) {
        const char* suffix = binary ? "-binary.dxf" : "-ascii.dxf";
        for (std::size_t i = 0; i < labels.size(); ++i) {
            dx_data data;
            dx_iface adapter;
            if (!adapter.enableDxfWideGraphProjection() || !read(adapter, sources[i], data)
                || !write(adapter, data, directory / (labels[i] + suffix), binary)) {
                std::cerr << "Strict mechanical HEADER export failed for " << labels[i] << suffix << '\n';
                return false;
            }
        }

        const auto output = directory / (std::string("retry") + suffix);
        dx_data wrongKind, corrected;
        dx_iface adapter;
        if (!adapter.enableDxfWideGraphProjection() || !read(adapter, sources[3], wrongKind))
            return false;
        const auto refuses = [&](dx_data& data) {
            {
                std::ofstream file(output, std::ios::binary | std::ios::trunc);
                file << sentinel;
                if (!file) return false;
            }
            if (write(adapter, data, output, binary)) return false;
            std::ifstream file(output, std::ios::binary);
            const std::string saved{std::istreambuf_iterator<char>(file), {}};
            return saved == sentinel;
        };
        if (!refuses(wrongKind) || !read(adapter, sources[1], corrected)
            || !write(adapter, corrected, output, binary)) {
            std::cerr << "Mechanical HEADER material refusal or retry failed" << suffix << '\n';
            return false;
        }

        const auto center = std::find_if(corrected.layers.begin(), corrected.layers.end(),
            [](const DRW_Layer& layer) { return layer.name == "Center"; });
        if (center == corrected.layers.end()) return false;
        const auto sourceHandle = center->materialHandle;
        const auto sourceText = center->handleMaterialS;
        for (const auto target : {0x15u, 0x97u}) {
            center->materialHandle.ref = target;
            center->materialHandle.ref64 = target;
            center->handleMaterialS = DRW::toHexStr(target);
            const bool refused = refuses(corrected);
            center->materialHandle = sourceHandle;
            center->handleMaterialS = sourceText;
            if (!refused || !write(adapter, corrected, output, binary)) {
                std::cerr << "Mechanical LAYER material refusal or retry failed" << suffix
                          << " target=" << DRW::toHexStr(target) << '\n';
                return false;
            }
        }
    }
    return true;
}

int main(int argc, char** argv) {
    if (argc == 5 && std::string(argv[1]) == "--native-observation-shapes") {
        for (int i=2; i<argc; ++i) {
            dx_iface adapter;
            dx_data data;
            if (!adapter.fileImport(argv[i], &data, false) || !data.mBlock) return 1;
            const std::size_t expected = static_cast<std::size_t>(i-2);
            const bool selected = expected == 2u;
            if (data.mBlock->ent.size()!=expected
                || data.dwgReadOutcome.firstLineLayerSourceSelected != selected
                || data.dwgReadOutcome.firstLineLayerSourceVerified != selected
                || DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(data)) return 1;
            std::cout << argv[i] << " entities=" << data.mBlock->ent.size()
                      << " lineSelected=" << data.dwgReadOutcome.firstLineLayerSourceSelected
                      << " lineVerified=" << data.dwgReadOutcome.firstLineLayerSourceVerified << '\n';
        }
        return 0;
    }
    if (argc >= 4 && std::string(argv[1]) == "--native-block-mutants") {
        dx_iface adapter;
        dx_data initial;
        if (!adapter.fileImport(argv[2], &initial, false)
            || !DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(initial)) return 1;
        for (int i = 3; i < argc; ++i) {
            dx_data altered;
            (void)adapter.fileImport(argv[i], &altered, false);
            const bool proof = DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(altered);
            std::cout << argv[i] << " proof=" << proof << " generic="
                      << altered.hasCompleteDwgBlockRecordControlMembership() << '\n';
            if (proof) return 1;
            dx_data retry;
            if (!adapter.fileImport(argv[2], &retry, false)
                || !DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(retry)) return 1;
        }
        return 0;
    }
    if (argc == 6 && std::string(argv[1]) == "--native-clayer") {
        const auto load = [](const char* path) {
            std::ifstream input(path, std::ios::binary);
            return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(input)), {});
        };
        const auto source = load(argv[2]);
        if (source.empty()) return 1;
        dwgRW reader("");
        const auto correct = [&](GeneratedLineReaderCapture& sink) {
            return reader.readBuffer(source.data(),source.size(),&sink,false)
                && sink.complete && sink.tickets == 1u && sink.readToken
                && sink.readToken->headerLayerWitness().present
                && sink.readToken->headerLayerWitness().bitOffset == 739u * 8u
                && sink.readToken->headerLayerWitness().target == 0x27u
                && sink.readToken->headerLayerWitness().envelopeCrc == 0x3a94u;
        };
        GeneratedLineReaderCapture original;
        if (!correct(original)) return 1;
        const auto old = original.readToken;
        dx_iface adapter; dx_data selected;
        if (!adapter.fileImport(argv[2],&selected,false)
            || !DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,selected)) return 1;
        for (int index = 3; index < 6; ++index) {
            const auto damaged = load(argv[index]);
            if (damaged.empty()) return 1;
            GeneratedLineReaderCapture changed;
            (void)reader.readBuffer(damaged.data(),damaged.size(),&changed,false);
            if (changed.readToken && changed.readToken->headerLayerWitness().present) return 1;
            const auto diagnostics = reader.getIntegrityDiagnostics();
            const auto expectedKind = index == 5 ? DwgIntegrityCheckKind::HeaderSectionBounds
                : DwgIntegrityCheckKind::HeaderCurrentLayerReference;
            if (std::none_of(diagnostics.begin(), diagnostics.end(),
                    [expectedKind](const auto& item) { return item.kind == expectedKind; })) {
                std::cerr << "CLAYER negative diagnostic mismatch index=" << index;
                for (const auto& row : diagnostics) std::cerr << " kind=" << int(row.kind);
                std::cerr << '\n';
                return 1;
            }
            dx_data altered;
            (void)adapter.fileImport(argv[index],&altered,false);
            if (DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,altered)
                || DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,selected)) return 1;
            GeneratedLineReaderCapture retry;
            if (!correct(retry) || retry.readToken == old
                || !old->headerLayerWitness().present) return 1;
            dx_data corrected;
            if (!adapter.fileImport(argv[2],&corrected,false)
                || !DxIfaceStandardDwgCaptureTestAccess::headerLayer(adapter,corrected)) return 1;
        }
        return 0;
    }
    if (argc == 5 && std::string(argv[1]) == "--native-bound-line") {
        static_assert(!std::is_default_constructible<DwgVerifiedLineLayerRead>::value,
                      "reader identity is not constructible by consumers");
        static_assert(!std::is_copy_constructible<DwgVerifiedLineLayerRead>::value
                      && !std::is_move_constructible<DwgVerifiedLineLayerRead>::value
                      && !std::is_copy_assignable<DwgVerifiedLineLayerRead>::value
                      && !std::is_move_assignable<DwgVerifiedLineLayerRead>::value,
                      "reader identity cannot be replicated by consumers");
        static_assert(!std::is_copy_constructible<DwgVerifiedLineLayerTicket>::value
                      && !std::is_move_constructible<DwgVerifiedLineLayerTicket>::value,
                      "reader ticket cannot escape by copy or move");
        static_assert(!std::is_constructible<DwgVerifiedLineLayerTicket,
                      DRW_DwgFrameCoverageEntry, DRW_DwgFrameCoverageEntry,
                      DRW_DwgFrameCoverageEntry,
                      std::shared_ptr<const DwgVerifiedLineLayerRead>>::value,
                      "consumer cannot create a reader ticket");
        BlockCaptureAllocationAdapter failedCapture;
        dx_data failedCaptureData;
        captureAllocationFailed = false;
        if (!failedCapture.fileImport(argv[2], &failedCaptureData, false)
            || !captureAllocationFailed || failedCapture.inject
            || DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(failedCaptureData)) return 1;
        dx_iface correctedCapture;
        dx_data correctedCaptureData;
        if (!correctedCapture.fileImport(argv[2], &correctedCaptureData, false)
            || !DxIfaceStandardDwgCaptureTestAccess::verifiedSelectedBlock(correctedCaptureData)) return 1;
        dx_iface guardedAdapter;
        dx_data guarded;
        guarded.importGeneration = (std::numeric_limits<std::uint64_t>::max)();
        guarded.dwgReadOutcome.firstLineLayerSourceSelected = true;
        guarded.dwgReadOutcome.firstLineLayerSourceVerified = true;
        if (guardedAdapter.fileImport(argv[2], &guarded, true)
            || guarded.dwgReadOutcome.firstLineLayerSourceSelected
            || guarded.dwgReadOutcome.firstLineLayerSourceVerified) return 1;
        guarded.importGeneration = 0u;
        if (!guardedAdapter.fileImport(argv[2], &guarded, true)
            || !guarded.dwgReadOutcome.firstLineLayerSourceVerified) return 1;
        dx_iface adapter;
        dx_data original;
        if (!adapter.fileImport(argv[2], &original, true)
            || !original.dwgReadOutcome.firstLineLayerSourceSelected
            || !original.dwgReadOutcome.firstLineLayerSourceVerified
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayerMutations(adapter, original)
            || !DxIfaceStandardDwgCaptureTestAccess::selectedBlockMutations(original)) return 1;
        dx_iface quietAdapter;
        dx_data quiet;
        if (!quietAdapter.fileImport(argv[2], &quiet, false)
            || !quiet.dwgReadOutcome.firstLineLayerSourceSelected
            || !quiet.dwgReadOutcome.firstLineLayerSourceVerified
            || !DxIfaceStandardDwgCaptureTestAccess::selectedBlockMutations(quiet)) return 1;
        for (int index = 3; index < 5; ++index) {
            dx_data changed;
            (void)adapter.fileImport(argv[index], &changed, true);
            if (!changed.dwgReadOutcome.firstLineLayerSourceSelected
                || changed.dwgReadOutcome.firstLineLayerSourceVerified
                || DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, changed)
                || DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, original)) return 1;
            dx_data retry;
            if (!adapter.fileImport(argv[2], &retry, true)
                || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, retry)) return 1;
        }
        dx_data beforeOpenFailure;
        if (!adapter.fileImport(argv[2], &beforeOpenFailure, true)
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, beforeOpenFailure)) return 1;
        dx_data badPath;
        if (adapter.fileImport(std::string(argv[2]) + ".missing.dwg", &badPath, true)
            || DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, beforeOpenFailure)) return 1;
        dx_data afterOpenFailure;
        if (!adapter.fileImport(argv[2], &afterOpenFailure, true)
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, afterOpenFailure)) return 1;
        alignas(dx_data) unsigned char storage[sizeof(dx_data)];
        auto* first = new (storage) dx_data;
        if (!adapter.fileImport(argv[2], first, true)
            || !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, *first)) {
            first->~dx_data(); return 1;
        }
        const auto previousToken=DxIfaceStandardDwgCaptureTestAccess::blockToken(*first);
        first->~dx_data();
        auto* second = new (storage) dx_data;
        dx_iface other;
        const bool safe = other.fileImport(argv[2], second, true)
            && DxIfaceStandardDwgCaptureTestAccess::lineLayer(other, *second)
            && !DxIfaceStandardDwgCaptureTestAccess::lineLayer(adapter, *second)
            && DxIfaceStandardDwgCaptureTestAccess::rejectsStaleBlockToken(*second, previousToken);
        second->~dx_data();
        if (!safe) return 1;
        std::cout << "native same-read LINE/LAYER/CONTROL binding and retries passed\n";
        return 0;
    }
    if (argc == 7 && std::string(argv[1]) == "--mechanical-current-material")
        return checkMechanicalCurrentMaterial({{argv[2], argv[3], argv[4], argv[5]}}, argv[6]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--planar-capture")
        return checkPlanarCapture(argv[2]) ? 0 : 1;
    if (argc == 3 && std::string(argv[1]) == "--physical")
        return checkFile(argv[2], true) ? 0 : 1;
    if (argc == 4 && std::string(argv[1]) == "--physical-output") {
        const std::filesystem::path directory = argv[3];
        std::filesystem::create_directories(directory);
        return checkOutput(argv[2], directory / "layers-ascii.dxf", false)
            && checkOutput(argv[2], directory / "layers-binary.dxf", true) ? 0 : 1;
    }
    const bool keep = (argc >= 3 && argc <= 5) && std::string(argv[1]) == "--keep";
    if ((argc != 2 && !keep) || (argc == 5 && std::string(argv[4]) != "explicit-bylayer")) return 2;
    if (!checkBlockNameWitnesses()) {
        std::cerr << "AC1024 block name witness failure\n";
        return 1;
    }
    const std::string mode = argc >= 4 ? argv[3] : "3";
    if (mode.size() != 1u || mode[0] < '0' || mode[0] > '3') return 2;
    const int layerShape = mode[0] - '0';
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory = argv[keep ? 2 : 1];
    std::filesystem::create_directories(directory);
    const auto scratch = directory / ("layer-binding-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error)) return 1;
    if (!checkLinetypeWrites(scratch, keep)) {
        std::cerr << "DWG entity linetype write/readback failed\n";
        return 1;
    }
    if (!checkEntityLayerReferences(scratch, keep)) {
        std::cerr << "DWG entity layer reference write/readback failed\n";
        return 1;
    }
    if (!checkDimStyleVersions(scratch, keep)) return 1;
    const auto path = scratch / "generated.dwg";
    const auto materialPath = scratch / "material.dwg";
    const auto extraPath = scratch / "extra-layer.dwg";
    const auto singlePath = scratch / "single-layer.dwg";
    const auto reactorPath = scratch / "single-layer-reactors.dwg";
    const auto asciiPath = scratch / "layers-ascii.dxf";
    const auto binaryPath = scratch / "layers-binary.dxf";
    struct Cleanup { std::filesystem::path file,materialFile,extra,single,reactor,ascii,binary,dir; bool keep; ~Cleanup() {
        if (keep) return;
        std::error_code e; std::filesystem::remove(file,e);
        std::filesystem::remove(materialFile,e); std::filesystem::remove(extra,e); std::filesystem::remove(single,e); std::filesystem::remove(reactor,e); std::filesystem::remove(ascii,e);
        std::filesystem::remove(binary,e); std::filesystem::remove(dir,e);
    }} cleanup{path,materialPath,extraPath,singlePath,reactorPath,asciiPath,binaryPath,scratch,keep};
    dwgRW writer(path.string().c_str());
    BindingAuthor author(writer);
    const std::string sentinel = "preserve empty-group destination\n";
    { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << sentinel; }
    author.failAfterLtypeControlFrame = true;
    if (writer.write(&author, DRW::AC1024, false)) return 1;
    { std::ifstream f(path, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
    author.failAfterLtypeControlFrame = false;
    if (!writer.write(&author, DRW::AC1024, false) || !checkFile(path, false)) return 1;
    { std::ofstream f(path, std::ios::binary | std::ios::trunc); f << sentinel; }
    author.failAfterEmptyGroupFrame = true;
    if (writer.write(&author, DRW::AC1024, false)) return 1;
    { std::ifstream f(path, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
    author.failAfterEmptyGroupFrame = false;
    if (!writer.write(&author, DRW::AC1024, false) || !author.added
        || !checkFile(path, false) || !checkEmptyGroupFrame(path)) return 1;
    dwgRW materialWriter(materialPath.string().c_str());
    BindingAuthor materialAuthor(materialWriter, true, layerShape);
    if (!materialWriter.reserveHandle(0xA11u)) return 1;
    if (layerShape == 3) {
        const std::string sentinel = "keep canonical layer destination\n";
        for (int failure = 1; failure <= 8; ++failure) {
            { std::ofstream f(materialPath, std::ios::binary | std::ios::trunc); f << sentinel; }
            materialAuthor.incompatible = failure;
            const auto calls = materialAuthor.canonicalCalls;
            if (materialWriter.write(&materialAuthor, DRW::AC1024, false)
                || materialAuthor.canonicalCalls == calls || !materialAuthor.callerUnchanged) return 1;
            { std::ifstream f(materialPath, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
        }
        materialAuthor.incompatible = 0;
        { std::ofstream f(materialPath, std::ios::binary | std::ios::trunc); f << sentinel; }
        const auto calls = materialAuthor.canonicalCalls;
        if (materialWriter.write(&materialAuthor, DRW::AC1021, false)
            || materialAuthor.canonicalCalls == calls || !materialAuthor.callerUnchanged) return 1;
        { std::ifstream f(materialPath, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
        for (int failure : {1, 2, 3, 4, 5, 6, 7, 8, 11, 12}) {
            { std::ofstream f(materialPath, std::ios::binary | std::ios::trunc); f << sentinel; }
            materialAuthor.graphFailure = failure;
            const auto calls = materialAuthor.objectCalls;
            if (materialWriter.write(&materialAuthor, DRW::AC1024, false)
                || materialAuthor.objectCalls == calls) return 1;
            { std::ifstream f(materialPath, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(f), {}) != sentinel) return 1; }
        }
        for (int retry = 9; retry <= 10; ++retry) {
            materialAuthor.graphFailure = retry;
            if (!materialWriter.write(&materialAuthor, DRW::AC1024, false)
                || !materialAuthor.objects_) return 1;
        }
        materialAuthor.graphFailure = 0;
    }
    const bool materialWritten = materialWriter.write(&materialAuthor, DRW::AC1024, false);
    if (!materialWritten || !materialAuthor.added || !materialAuthor.registered_ || !materialAuthor.objects_
        || (layerShape == 3 && !materialAuthor.callerUnchanged)) {
        std::cerr << "material author failed: write=" << materialWritten << " layers=" << materialAuthor.added
            << " class=" << materialAuthor.registered_ << " objects=" << materialAuthor.objects_
            << " diagnostic=" << materialWriter.getLastDiagnostic().code << '\n';
        return 1;
    }
    if (!checkFile(materialPath, true) || !checkOutput(materialPath, asciiPath, false)
        || !checkOutput(materialPath, binaryPath, true)) return 1;
    dwgRW extraWriter(extraPath.string().c_str());
    BindingAuthor extraAuthor(extraWriter, true, 3, 1);
    if (!extraWriter.reserveHandle(0xA11u) || !extraWriter.write(&extraAuthor, DRW::AC1024, false)
        || !extraAuthor.added || !extraAuthor.registered_ || !extraAuthor.objects_
        || !extraAuthor.textStyleAdded_ || !extraAuthor.dimStyleAdded_
        || !checkFile(extraPath, true, true) || !checkOutput(extraPath, asciiPath, false, 3u)
        || !checkOutput(extraPath, binaryPath, true, 3u)) return 1;
    dwgRW singleWriter(singlePath.string().c_str());
    BindingAuthor singleAuthor(singleWriter, true, 3, -1);
    if (!singleWriter.reserveHandle(0xA11u) || !singleWriter.write(&singleAuthor, DRW::AC1024, false)
        || !singleAuthor.added || !singleAuthor.registered_ || !singleAuthor.objects_
        || !checkFile(singlePath, true) || !checkOutput(singlePath, asciiPath, false, 1u)
        || !checkOutput(singlePath, binaryPath, true, 1u)) return 1;
    dwgRW reactorWriter(reactorPath.string().c_str());
    BindingAuthor reactorAuthor(reactorWriter, true, 3, -1, true);
    if (argc == 5) reactorAuthor.linePresetHandle = DRW::DwgLtypeByLayerHandle;
    const std::string lineSentinel = "preserve selected-line destination\n";
    { std::ofstream f(reactorPath, std::ios::binary | std::ios::trunc); f << lineSentinel; }
    reactorAuthor.failAfterPlanarLineFrame = true;
    if (reactorWriter.write(&reactorAuthor, DRW::AC1024, false)
        || !reactorAuthor.lineLinetypeUnchanged) return 1;
    { std::ifstream f(reactorPath, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != lineSentinel) return 1; }
    reactorAuthor.failAfterPlanarLineFrame = false;
    reactorAuthor.failAfterBlockRecordFrame = true;
    if (reactorWriter.write(&reactorAuthor, DRW::AC1024, false)) return 1;
    { std::ifstream f(reactorPath, std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(f), {}) != lineSentinel) return 1; }
    reactorAuthor.failAfterBlockRecordFrame = false;
    if (!reactorWriter.write(&reactorAuthor, DRW::AC1024, false)
        || !reactorAuthor.added || !reactorAuthor.registered_ || !reactorAuthor.objects_ || !reactorAuthor.lineWritten_
        || !reactorAuthor.lineLinetypeUnchanged
        || !checkFile(reactorPath, true) || !checkOutput(reactorPath, asciiPath, false, 1u, true)
        || !checkOutput(reactorPath, binaryPath, true, 1u, true)
        || !checkPlanarCapture(reactorPath) || !checkGeneratedLineCapabilityCollision(reactorPath) || !checkLtypeControlCapture(reactorPath)
        || !checkPublicPhysicalSourceConsumer(reactorPath.string().c_str())) return 1;
    if (keep && !std::filesystem::copy_file(reactorPath, scratch / "selected-block-record.dwg", error)) return 1;
    reactorAuthor.lineCount = 17;
    if (!reactorWriter.write(&reactorAuthor, DRW::AC1024, false)
        || !checkPlanarQuota(reactorPath)) return 1;
    const auto multiAscii=scratch/"multi-ascii.dxf", multiBinary=scratch/"multi-binary.dxf";
    if (!checkMultiLineDefaultExport(reactorPath,multiAscii,false)
        || !checkMultiLineDefaultExport(reactorPath,multiBinary,true)) return 1;
    if (!keep) { std::filesystem::remove(multiAscii,error); std::filesystem::remove(multiBinary,error); }
    if (keep) std::cout << "AC1024_OUTPUT " << scratch.string() << '\n';
    return 0;
}

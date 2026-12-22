// SPDX-License-Identifier: GPL-2.0-or-later
// Deterministic AC1024 control. This exercises our writer and reader together;
// the separately pinned producer lane remains the interoperability witness.
#include "intern/dwgwriter24.h"
#include "intern/dwgwriter15_detail.h"

#include <algorithm>
#include <fstream>
#include <iostream>

namespace {
constexpr std::uint32_t layerDictionary = 0xb100u;

class SourceWriter final : public dwgWriter24 {
public:
    using dwgWriter24::dwgWriter24;

    bool writeDwgObjects() override {
        if (!dwgWriter24::writeDwgObjects()) return false;
        // Replace the default layer control with a frame owning an extension
        // dictionary. Keep the old frame unreachable from the object map.
        const auto handle = DRW::DwgLayerControlHandle;
        const auto entry = std::find_if(m_objectMap.begin(), m_objectMap.end(),
            [handle](const auto &item) { return item.first == handle; });
        if (entry == m_objectMap.end()) return false;
        m_objectMap.erase(entry);
        m_emittedDwgObjectHandles.erase(handle);
        auto &body = beginObject(handle);
        body.putObjType(DRW::AC1024, DRW::DwgLayerControlObjectType);
        body.putHandle(drw_detail::makeOwnHandle(handle));
        body.putBitShort(0);
        body.putBitLong(0);
        body.putBit(0);
        body.putBitShort(1);
        body.putBit(0);
        m_objectHandles.putHandle(drw_detail::makeSoftPointer(0));
        m_objectHandles.putHandle(drw_detail::makeHardOwner(layerDictionary));
        m_objectHandles.putHandle(drw_detail::makeSoftOwner(DRW::DwgLayer0Handle));
        finishObject();
        return !objectWriteFailed();
    }

    bool writeControls() {
        DRW_Block_Record block;
        block.name = "Title_Block-ISO";
        block.previewData.assign(2088u, 0x5au);
        const auto blockHandle = defineBlock(block);
        if (!blockHandle || !beginBlockContent(blockHandle) || !endBlockContent())
            return false;

        for (std::uint32_t i = 0; i < 3u; ++i) {
            DRW_Dictionary dictionary;
            dictionary.handle = layerDictionary + 2u * i;
            dictionary.parentHandle = i == 0u ? DRW::DwgLayerControlHandle : layerDictionary;
            dictionary.cloning = 1;
            dictionary.setDwgCommonObjectState(0, 1, false);
            dictionary.m_entries = {{i == 0u ? "ACAD_LAYERSTATES" : i == 1u ? "SECOND" : "THIRD",
                                     dictionary.handle + 1u}};
            DRW_Dictionary child;
            child.handle = dictionary.handle + 1u;
            child.parentHandle = dictionary.handle;
            if (!writeDictionary(dictionary) || !writeDictionary(child)) return false;
        }
        DRW_SortEntsTable sort;
        sort.handle = 0xb200u;
        sort.setDwgCommonObjectState(0, 1, false);
        sort.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        sort.m_blockOwnerHandle = DRW::DwgModelSpaceBlockRecordHandle;
        return writeSortEntsTable(sort) && emitDeferredBlockControl();
    }
};
}

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    std::ofstream output(argv[1], std::ios::binary | std::ios::trunc);
    DRW_Header header;
    SourceWriter writer(&output, &header);
    const bool ok = output && writer.registerSortEntsTableObjectClass(0xb200u)
        && writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
        && writer.writeDwgHeader() && writer.writeDwgClasses()
        && writer.writeDwgObjects() && writer.writeControls()
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    if (!ok) std::cerr << "AC1024 control generation failed\n";
    return ok ? 0 : 1;
}

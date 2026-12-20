// SPDX-License-Identifier: GPL-2.0-or-later
// ODA §§20.4.44, 20.4.54 and 20.4.104. R2000 keeps the XDic owner slot.
#include "lc3_compat_check.cpp"
#include "intern/dwgwriter15.h"

#include <iostream>

namespace {
constexpr std::uint32_t dictionaryHandle = 0x100, recordHandle = 0x101;
using Link = std::pair<std::uint8_t, std::uint32_t>;

struct Writer final : dwgWriter15 {
    using dwgWriter15::dwgWriter15;
    using dwgWriter15::emitLayerRecord;

    bool links(std::uint32_t handle, std::initializer_list<Link> expected) const {
        DRW::DwgObjectFrameReceipt frame;
        if (!getLastDwgObjectFrame(frame) || !frame.valid || frame.version != DRW::AC1015
            || frame.objectHandle != handle || frame.occurrences.size() != expected.size() + 1)
            return false;
        std::size_t i = 1;
        for (const auto& link : expected) {
            const auto& item = frame.occurrences[i++];
            if (item.stream != DRW::DwgObjectHandleStream::Handles
                || item.token.code != link.first || item.token.reference != link.second)
                return false;
        }
        return true;
    }
};

struct Source final : LC3CompatCheck {
    explicit Source(dwgRW& output) : writer(output) {
        layer.name = "Witness";
        layer.color = 5;
        dictionary.handle = dictionaryHandle;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.m_entries.push_back({"RECORD", recordHandle});
        record.handle = recordHandle;
        record.parentHandle = dictionaryHandle;
        record.m_values.emplace_back(1, UTF8STRING("Payload"));
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        ok = writer.registerDwgNamedObjectDictionaryEntry("EXTRA", dictionaryHandle);
    }
    void writeLayers() override { ok = writer.addLayer(&layer) && ok; }
    void writeObjects() override {
        ok = writer.writeDictionary(&dictionary) && writer.writeXRecord(&record) && ok;
    }
    dwgRW& writer;
    DRW_Layer layer;
    DRW_Dictionary dictionary;
    DRW_XRecord record;
    bool ok = false;
};

struct RawRecord : DRW_XRecord { using DRW_XRecord::encodeDwg; };

bool checkRoles() {
    dwgRW output("");
    Source source(output);
    DRW_Header header;
    Writer writer(nullptr, &header);
    if (!writer.emitLayerRecord(0x30u, source.layer)
        || !writer.links(0x30u, {{4, DRW::DwgLayerControlHandle}, {3, 0},
                                 {5, 0}, {5, 0}, {5, 0x11u}})) {
        std::cerr << "Unexpected R2000 layer handles\n";
        return false;
    }
    if (!writer.writeDictionary(source.dictionary)
        || !writer.links(dictionaryHandle, {{4, DRW::DwgNamedObjectsDictionaryHandle},
                                            {3, 0}, {2, recordHandle}})) {
        std::cerr << "Unexpected R2000 dictionary handles\n";
        return false;
    }
    if (!writer.writeXRecord(source.record)
        || !writer.links(recordHandle, {{4, dictionaryHandle}, {3, 0}})) {
        std::cerr << "Unexpected R2000 XRECORD handles\n";
        return false;
    }
    // A present XDic must keep its actual reference, even after reactors.
    source.record.handle++;
    source.record.reactorHandles.push_back(0x200u);
    source.record.xDictHandle = 0x201u;
    if (!writer.writeXRecord(source.record)
        || !writer.links(source.record.handle, {{4, dictionaryHandle}, {4, 0x200u}, {3, 0x201u}}))
        return false;
    // The standalone low-level encoder retains its original spelling.
    RawRecord raw;
    raw.parentHandle = dictionaryHandle;
    dwgBufferW body, handles;
    return raw.encodeDwg(DRW::AC1015, &body, nullptr, &handles)
        && handles.handleOccurrences().size() == 2u
        && handles.handleOccurrences().back().code == 0u
        && handles.handleOccurrences().back().reference == 0u;
}
}

int main(int argc, char** argv) {
    if (argc == 1) return checkRoles() ? 0 : 1;
    if (argc != 2) return 2;
    dwgRW writer(argv[1]);
    Source source(writer);
    return writer.reserveHandle(recordHandle) && writer.write(&source, DRW::AC1015, true)
        && source.ok ? 0 : 1;
}

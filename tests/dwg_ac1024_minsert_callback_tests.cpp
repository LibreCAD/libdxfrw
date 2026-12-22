// Optional regression for the separately authored ODA AC1024 producer witness.
// Source ownership is independently observed by the companion LibreDWG check;
// these callbacks do not establish physical-frame identity or export support.
#include "lc3_compat_check.cpp"
#include "intern/dwgreader18.h"
#include "intern/dwgobjectframe.h"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

// Test-only decoded-buffer mutation: the ODA DWG on disk is not modified.
class DwgReadObservationTestAccess {
public:
    static bool mutate(dwgRW& facade, bool role) {
        auto* reader = dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!reader || !reader->objData) return false;
        const auto item = reader->ObjectMap.find(0x8eu);
        const auto section = reader->sections.find(secEnum::OBJECTS);
        if (item == reader->ObjectMap.end() || section == reader->sections.end()
            || section->second.size > reader->uncompSize) return false;
        dwgBuffer buffer(reader->objData.get(), section->second.size, &reader->decoder);
        DwgObjectFrame frame;
        if (!frame.readAt(buffer, DRW::AC1024, item->second.loc)
            || frame.body().size() != 50u || frame.objectDataBitSize() != 363u) return false;
        const auto crcAt = buffer.getPosition() - 2u;
        const auto bodyAt = crcAt - frame.body().size();
        dwgBuffer handles(frame.body().data(),frame.body().size(),&reader->decoder);
        const auto start = frame.objectDataBitSize();
        if (!handles.setPosition(start/8u)) return false;
        handles.setBitPos(static_cast<std::uint8_t>(start%8u));
        const auto layer=handles.getHandle(), target=handles.getHandle();
        if (!handles.isGood() || layer.rawCode!=5u || layer.ref64!=0x27u
            || target.rawCode!=5u || target.ref64!=0x8au) return false;
        const std::size_t bit = start + 16u + (role ? 3u : 15u);
        reader->objData[bodyAt+bit/8u] ^= static_cast<std::uint8_t>(0x80u >> (bit%8u));
        const auto crc=buffer.crc8(0xc0c1,static_cast<std::int32_t>(item->second.loc),
                                   static_cast<std::int32_t>(crcAt));
        reader->objData[crcAt]=static_cast<std::uint8_t>(crc);
        reader->objData[crcAt+1u]=static_cast<std::uint8_t>(crc>>8u);
        DwgObjectFrame verify;
        return verify.readAt(buffer,DRW::AC1024,item->second.loc);
    }
};
namespace {
class MInsertCallbacks : public LC3CompatCheck {
public:
    void addBlock(const DRW_Block& data) override {
        names[data.handle] = data.name;
        current = data.name;
    }
    void setBlock(int handle) override {
        const auto it = names.find(static_cast<std::uint32_t>(handle));
        current = it == names.end() ? "<unknown>" : it->second;
    }
    void endBlock() override { current.clear(); }
    void addInsert(const DRW_Insert& data) override {
        ++inserts;
        if (data.handle == 142u && current.empty() && data.isMInsert()
            && data.colcount == 4 && data.rowcount == 3) ++selectedInserts;
        if (current.empty() && data.handle == 142u && data.name == "M_ARRAY"
            && data.isMInsert() && data.colcount == 4 && data.rowcount == 3
            && data.colspace == 4.5 && data.rowspace == 5.5
            && data.basePoint.x == 11.0 && data.basePoint.y == 12.0
            && data.basePoint.z == 0.0 && data.xscale == 1.0
            && data.yscale == 1.0 && data.zscale == 1.0 && data.angle == 0.0
            && data.extPoint.x == 0.0 && data.extPoint.y == 0.0
            && data.extPoint.z == 1.0 && data.attlist.empty())
            ++matchingInserts;
    }
    void addLine(const DRW_Line& data) override {
        ++lines;
        if (data.handle == 141u && current == "M_ARRAY"
            && data.basePoint.x == 0.0 && data.basePoint.y == 0.0
            && data.basePoint.z == 0.0 && data.secPoint.x == 2.0
            && data.secPoint.y == 1.0 && data.secPoint.z == 0.0)
            ++blockLines;
        if (data.handle == 144u && current.empty()
            && data.basePoint.x == 21.0 && data.basePoint.y == 22.0
            && data.basePoint.z == 0.0 && data.secPoint.x == 23.0
            && data.secPoint.y == 24.0 && data.secPoint.z == 0.0)
            ++followingLines;
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& data) override {
        if (data.m_handle == 0x8eu) ++selectedRaw;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& data) override {
        if (data.m_handle == 0x8eu) ++selectedPublications;
    }
    bool matches() const {
        return inserts == 1u && matchingInserts == 1u && lines == 2u
            && blockLines == 1u && followingLines == 1u;
    }
    std::map<std::uint32_t, std::string> names;
    std::string current;
    unsigned inserts = 0, matchingInserts = 0, selectedInserts = 0, lines = 0;
    unsigned blockLines = 0, followingLines = 0;
    unsigned selectedRaw = 0, selectedPublications = 0;
};

class MutationCallbacks final : public MInsertCallbacks {
public:
    MutationCallbacks(dwgRW& reader, bool role) : reader(reader), role(role) {}
    void addLayer(const DRW_Layer&) override {
        if (!attempted) { attempted=true; mutated=DwgReadObservationTestAccess::mutate(reader,role); }
    }
    dwgRW& reader;
    bool role,attempted=false,mutated=false;
};

bool mutationControls(bool ext, const std::vector<std::uint8_t>& original) {
    dwgRW reader("");
    for (bool role : {true,false}) {
        MutationCallbacks changed(reader,role);
        if (!reader.readBuffer(original.data(),original.size(),&changed,ext)
            || !changed.mutated || reader.getError()!=DRW::BAD_NONE
            || changed.selectedInserts!=1u || changed.followingLines!=1u
            || changed.selectedRaw!=0u || changed.selectedPublications!=1u
            || changed.matchingInserts!=(role ? 1u : 0u)) return false;
        unsigned found=0u;
        for (const auto& row : reader.getIntegrityDiagnostics()) {
            if (row.kind != (role ? DwgIntegrityCheckKind::MInsertBlockRecordHandleRole
                                  : DwgIntegrityCheckKind::MInsertBlockRecordReference)) continue;
            if (row.severity!=DwgIntegritySeverity::Error || !row.hasLogicalHandle
                || row.logicalHandle!=0x8eu || !row.hasExpected || !row.hasObserved
                || row.expected!=(role ? 5u : 0x8bu) || row.observed!=(role ? 4u : 0u)) return false;
            ++found;
        }
        if (found!=1u) return false;
        MInsertCallbacks retry;
        if (!reader.readBuffer(original.data(),original.size(),&retry,ext)
            || !retry.matches()) return false;
        for (const auto& row : reader.getIntegrityDiagnostics())
            if (row.kind==DwgIntegrityCheckKind::MInsertBlockRecordHandleRole
                || row.kind==DwgIntegrityCheckKind::MInsertBlockRecordReference) return false;
    }
    return true;
}

bool run(bool ext, const std::vector<std::uint8_t>& original) {
    dwgR reader("");
    MInsertCallbacks positive;
    if (!reader.readBuffer(original.data(), original.size(), &positive, ext)
        || reader.getError() != DRW::BAD_NONE || !positive.matches()) {
        std::cerr << "positive callback mismatch, extrusion=" << ext << '\n';
        return false;
    }
    auto corrupt = original;
    corrupt[0] = 'X';
    for (unsigned which = 0; which != 2u; ++which) {
        const auto& bytes = which == 0u ? corrupt : original;
        const std::size_t size = which == 0u ? bytes.size() : bytes.size() / 2u;
        MInsertCallbacks damaged;
        const bool readOk = reader.readBuffer(bytes.data(), size, &damaged, ext);
        std::cout << (which == 0u ? "bad magic" : "truncated")
                  << " extrusion=" << ext << " read=" << readOk
                  << " error=" << int(reader.getError())
                  << " inserts=" << damaged.inserts << '\n';
        if (damaged.inserts != 0u || damaged.matchingInserts != 0u)
            return false;
        MInsertCallbacks retry;
        if (!reader.readBuffer(original.data(), original.size(), &retry, ext)
            || reader.getError() != DRW::BAD_NONE || !retry.matches()) {
            std::cerr << "same-reader retry mismatch, extrusion=" << ext << '\n';
            return false;
        }
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    std::ifstream in(argv[1], std::ios::binary);
    if (!in) return 2;
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    if (bytes.size() <= 64u) return 2;
    const bool ok = run(false, bytes) && run(true, bytes)
        && mutationControls(false,bytes) && mutationControls(true,bytes);
    std::cout << "AC1024 ODA MINSERT callback and same-reader retry: "
              << (ok ? "PASS" : "FAIL") << '\n';
    return ok ? 0 : 1;
}

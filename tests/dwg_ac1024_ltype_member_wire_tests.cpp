// SPDX-License-Identifier: GPL-2.0-or-later
#include "intern/dwg_ac1024_ltype_member_wire.h"
#include "intern/dwg_ac1024_oda_line_source.h"
#include "intern/dxf_source_continuous_transaction.h"
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

using dwg_ac1024_ltype_member_wire::Proof;
static const std::vector<std::uint8_t> source{
    0x0d,0x00,0x3e,0x0e,0x00,0x40,0xaa,0x80,0x90,0x08,0x49,0x8c,0x49,0x0c,0x49,0x40,0xd1,0xc5,
    0xff,0xff,0xff,0xff,0xff,
    0x21,0x00,0x18,0x0e,0x40,0x49,0xab,0x48,0x20,0x08,0x52,0x18,0x03,0x78,0x03,0x70,0x03,0xa0,0x03,
    0x48,0x03,0x70,0x03,0xa8,0x03,0x78,0x03,0xa8,0x03,0x98,0x05,0x58,0x01,0x41,0x02,0x50,0x7f,0xd0};
static constexpr std::size_t memberOffset = 23u;
static void changeBit(std::vector<std::uint8_t>& data, std::size_t frame, std::size_t bit) {
    data[frame + 3u + bit / 8u] ^= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
}
static void reseal(std::vector<std::uint8_t>& data, std::size_t start, std::size_t end) {
    dwgBuffer bytes(data.data(), data.size(), nullptr);
    const auto crc = bytes.crc8(0xc0c1, static_cast<std::int32_t>(start), static_cast<std::int32_t>(end));
    data[end] = static_cast<std::uint8_t>(crc);
    data[end + 1u] = static_cast<std::uint8_t>(crc >> 8u);
}
static bool check(const std::vector<std::uint8_t>& bytes, Proof& result,
                  DRW::Version version = DRW::AC1024) {
    dwgBuffer buffer(bytes.data(), bytes.size(), nullptr);
    return dwg_ac1024_ltype_member_wire::inspect(buffer, version, 0u, memberOffset, Proof{2u,38u,36u,37u}, result);
}
static bool good(const Proof& p) { return p.control == 2u && p.member == 38u && p.special1 == 36u && p.special2 == 37u; }
static DRW_LType typedContinuous() {
    DRW_LType value; value.handle = 38u; value.parentHandle = 2u;
    value.name = "Continuous"; value.flags = 0x40;
    value.setDwgCommonObjectState(0, 1u, false);
    value.xrefBlockHandle.rawCode = 5u; value.xrefBlockHandle.code = 5u;
    return value;
}
static bool checkContinuous(const std::vector<std::uint8_t>& bytes,
                            const DRW_LType& typed, Proof& result) {
    dwgBuffer buffer(bytes.data(), bytes.size(), nullptr);
    return dwg_ac1024_ltype_member_wire::inspectContinuous(
        buffer, DRW::AC1024, 0u, memberOffset, Proof{2u,38u,36u,37u}, typed, result);
}
class LiveCapture final : public LC3CompatCheck,
                          public dwg_ac1024_ltype_member_wire::LiveSink {
public:
    std::uint32_t selection{38u};
    bool alterCallback{false}, throwCallback{false}, changeSelection{false};
    unsigned callbacks{0u}, receipts{0u}, coverageCount{0u}, controlCount{0u}, memberCount{0u};
    std::uint64_t generation{1u}, evidenceGen{0u}, coverageGen{0u}, controlGen{0u}, memberGen{0u}, modelGen{0u};
    bool gotCoverage{false}, gotModel{false};
    unsigned lineCount{0u}, linePublicationCount{0u};
    std::uint64_t lineGen{0u}, linePublicationGen{0u};
    DRW_Line selectedLine;
    DRW_DwgFramePublication selectedLinePublication;
    DRW_DwgFrameCoverageReport coverage;
    DRW_LType selectedModel;
    dwg_ac1024_ltype_member_wire::LiveEvidence selectedEvidence;
    bool receiptValid{false};
    std::vector<DRW_DwgFramePublication> publications;
    DRW_DwgFramePublication special1, special2;
    std::uint64_t special1Gen{0u}, special2Gen{0u};
    unsigned special1Count{0u}, special2Count{0u};
    std::uint32_t selectedContinuousLtype() const noexcept override { return selection; }
    void addLType(const DRW_LType& value) override {
        if (value.handle != 38u) return;
        ++callbacks;
        selectedModel = value; gotModel = true; modelGen = generation;
        if (throwCallback) throw std::runtime_error("callback control");
        if (changeSelection) selection = 0u;
        if (alterCallback) const_cast<DRW_LType&>(value).name = "changed";
    }
    void addLine(const DRW_Line& value) override {
        if (value.handle != 47u) return;
        selectedLine = value; lineGen = generation; ++lineCount;
    }
    void addDwgFrameCoverageReport(const DRW_DwgFrameCoverageReport& value) override { coverage = value; gotCoverage = true; coverageGen = generation; ++coverageCount; }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_handle == 47u) {
            selectedLinePublication=value;linePublicationGen=generation;++linePublicationCount;
        }
        if (value.m_handle == 36u) { special1=value; special1Gen=generation; ++special1Count; }
        if (value.m_handle == 37u) { special2=value; special2Gen=generation; ++special2Count; }
        if (value.m_handle == 2u || value.m_handle == 38u) {
            publications.push_back(value);
            if (value.m_handle == 2u) {controlGen = generation; ++controlCount;}
            else {memberGen = generation; ++memberCount;}
        }
    }
    void verifiedContinuousLtype(const dwg_ac1024_ltype_member_wire::LiveEvidence& e) noexcept override {
        ++receipts; selectedEvidence = e; evidenceGen = generation;
        bool control = false, member = false;
        for (const auto& row : publications) {
            if (row.m_handle == 2u) control = row.m_sourceOffset == e.controlOffset
                && row.m_sourceMapOrdinal == e.controlOrdinal && row.m_sourceOffsetSpace == e.offsetSpace;
            if (row.m_handle == 38u) member = row.m_sourceOffset == e.memberOffset
                && row.m_sourceMapOrdinal == e.memberOrdinal && row.m_sourceOffsetSpace == e.offsetSpace;
        }
        receiptValid = callbacks == 1u && control && member && good(e.edge)
            && e.controlOffset == 49u && e.memberOffset == 895u
            && e.offsetSpace == DRW_DwgFrameOffsetSpace::DecodedBuffer;
    }
    void clear() {++generation;callbacks=0u;receipts=0u;coverageCount=controlCount=memberCount=0u;receiptValid=false;publications.clear();
        gotCoverage=false;gotModel=false;coverage={};selectedModel.reset();selectedEvidence={};
        lineCount=linePublicationCount=0u;lineGen=linePublicationGen=0u;selectedLine.reset();selectedLinePublication={};
        evidenceGen=coverageGen=controlGen=memberGen=modelGen=0u;
        special1={};special2={};special1Gen=special2Gen=0u;special1Count=special2Count=0u;}
    bool checkCensus() const {
        if (!gotCoverage || !gotModel || receipts != 1u || publications.size() != 2u) return false;
        const DRW_DwgFramePublication* control = nullptr; const DRW_DwgFramePublication* member = nullptr;
        for (const auto& row : publications) {
            if (row.m_handle == 2u) control = &row;
            if (row.m_handle == 38u) member = &row;
        }
        using namespace dwg_ac1024_ltype_member_wire;
        CensusInput input{generation,evidenceGen,coverageGen,controlGen,memberGen,modelGen,true,
                          receipts,coverageCount,controlCount,memberCount,callbacks, &selectedEvidence,&coverage,control,member,&selectedModel};
        CensusProof proof;
        if (!inspectCensus(input, proof) || proof.generation != generation || proof.control != 2u
            || proof.member != 38u || proof.frameCount != coverage.m_entries.size()) return false;
        const auto reject = [&](const CensusInput& changed) {
            CensusProof p{99u,99u,99u,99u};
            return !inspectCensus(changed,p) && p.generation == 0u && p.control == 0u && p.member == 0u
                && inspectCensus(input,p) && p.generation == generation;
        };
        auto changed = input; changed.evidenceGeneration++; if (!reject(changed)) return false;
        changed = input; changed.coverageGeneration++; if (!reject(changed)) return false;
        changed = input; changed.controlGeneration++; if (!reject(changed)) return false;
        changed = input; changed.memberGeneration++; if (!reject(changed)) return false;
        changed = input; changed.modelGeneration++; if (!reject(changed)) return false;
        changed = input; changed.readSucceeded=false; if (!reject(changed)) return false;
        changed = input; changed.evidenceCount=2u; if (!reject(changed)) return false;
        changed = input; changed.coverageCount=2u; if (!reject(changed)) return false;
        changed = input; changed.controlCount=2u; if (!reject(changed)) return false;
        changed = input; changed.memberCount=2u; if (!reject(changed)) return false;
        changed = input; changed.modelCount=2u; if (!reject(changed)) return false;
        auto report = coverage; report.m_complete=false; changed=input;changed.coverage=&report;
        if (!reject(changed)) return false;
        report=coverage; report.m_entries.push_back(report.m_entries.front()); changed.coverage=&report;
        // Duplicate one of the selected entries even if source ledger order changes.
        for (const auto& row : coverage.m_entries) if (row.m_handle == 2u) {report.m_entries.back()=row;break;}
        if (!reject(changed)) return false;
        report=coverage; for (auto& row : report.m_entries) if (row.m_handle==38u) {row.m_sourceOffset++;break;}
        if (!reject(changed)) return false;
        // An unrelated frame cannot share either selected source-map ordinal
        // or decoded-buffer offset: the selected identity would be ambiguous.
        for (unsigned mutation = 0u; mutation < 4u; ++mutation) {
            report = coverage;
            bool changedOther = false;
            for (auto& row : report.m_entries) {
                if (row.m_handle == selectedEvidence.edge.control ||
                    row.m_handle == selectedEvidence.edge.member) continue;
                if (mutation == 0u) row.m_sourceMapOrdinal = selectedEvidence.controlOrdinal;
                if (mutation == 1u) row.m_sourceMapOrdinal = selectedEvidence.memberOrdinal;
                if (mutation == 2u) row.m_sourceOffset = selectedEvidence.controlOffset;
                if (mutation == 3u) row.m_sourceOffset = selectedEvidence.memberOffset;
                row.m_sourceOffsetSpace = selectedEvidence.offsetSpace;
                changedOther = true;
                break;
            }
            changed = input; changed.coverage = &report;
            if (!changedOther || !reject(changed)) return false;
        }
        report=coverage; report.m_entries.front().m_publicationCount=0u;
        if (!reject(changed)) return false;
        // Census order is not semantically significant.
        report = coverage;
        std::reverse(report.m_entries.begin(), report.m_entries.end());
        changed = input; changed.coverage = &report;
        if (!inspectCensus(changed, proof) || proof.generation != generation) return false;
        // Equal numeric offsets in distinct coordinate spaces do not alias.
        report = coverage;
        bool changedSpace = false;
        for (auto& row : report.m_entries) {
            if (row.m_handle == selectedEvidence.edge.control ||
                row.m_handle == selectedEvidence.edge.member) continue;
            row.m_sourceOffset = selectedEvidence.controlOffset;
            row.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::PhysicalFile;
            changedSpace = true;
            break;
        }
        changed = input; changed.coverage = &report;
        if (!changedSpace || !inspectCensus(changed, proof) || proof.generation != generation) return false;
        // The two recorded special targets must each exist exactly once in
        // the same finalized publication census, without assigning meanings.
        for (const auto special : {selectedEvidence.edge.special1, selectedEvidence.edge.special2}) {
            report = coverage;
            report.m_entries.erase(std::remove_if(report.m_entries.begin(), report.m_entries.end(),
                [special](const DRW_DwgFrameCoverageEntry& row) { return row.m_handle == special; }),
                report.m_entries.end());
            changed = input; changed.coverage = &report;
            if (report.m_entries.size() + 1u != coverage.m_entries.size() || !reject(changed)) return false;
            report = coverage;
            const auto found = std::find_if(report.m_entries.begin(), report.m_entries.end(),
                [special](const DRW_DwgFrameCoverageEntry& row) { return row.m_handle == special; });
            if (found == report.m_entries.end()) return false;
            const auto duplicate = *found;
            report.m_entries.push_back(duplicate);
            if (!reject(changed)) return false;
        }
        auto swappedEvidence = selectedEvidence;
        std::swap(swappedEvidence.edge.special1, swappedEvidence.edge.special2);
        auto swappedControl = *control;
        std::swap(swappedControl.m_controlHandles[1], swappedControl.m_controlHandles[2]);
        changed = input; changed.evidence = &swappedEvidence; changed.control = &swappedControl;
        if (!inspectCensus(changed, proof) || proof.generation != generation) return false;
        auto controlCopy=*control; controlCopy.m_controlHandles[0]++;changed=input;changed.control=&controlCopy;
        if (!reject(changed)) return false;
        auto memberCopy=*member; memberCopy.m_parentHandle++;changed=input;changed.member=&memberCopy;
        if (!reject(changed)) return false;
        auto modelCopy=selectedModel; modelCopy.name="changed";changed=input;changed.model=&modelCopy;
        if (!reject(changed)) return false;
        auto evidenceCopy=selectedEvidence; evidenceCopy.memberOrdinal++;changed=input;changed.evidence=&evidenceCopy;
        if (!reject(changed)) return false;
        evidenceCopy=selectedEvidence; evidenceCopy.edge.special2=evidenceCopy.edge.special1;
        return reject(changed);
    }
    bool checkSpecialTargets() const {
        using namespace dwg_ac1024_ltype_member_wire;
        if (!gotCoverage || !gotModel || publications.size() != 2u) return false;
        const DRW_DwgFramePublication* control = nullptr;
        const DRW_DwgFramePublication* member = nullptr;
        for (const auto& row : publications) {
            if (row.m_handle == 2u) control = &row;
            if (row.m_handle == 38u) member = &row;
        }
        CensusInput input{generation,evidenceGen,coverageGen,controlGen,memberGen,modelGen,true,
                          receipts,coverageCount,controlCount,memberCount,callbacks,
                          &selectedEvidence,&coverage,control,member,&selectedModel};
        SpecialTargetPublications targets{special1Gen,special2Gen,special1Count,special2Count,
                                           &special1,&special2};
        SpecialTargetProof proof;
        const auto good = [&](const SpecialTargetProof& p) {
            return p.generation == generation && p.control == 2u && p.member == 38u
                && p.first == 36u && p.second == 37u && p.frameCount == coverage.m_entries.size();
        };
        if (!inspectSpecialTargetPublications(input,targets,proof) || !good(proof)) return false;
        const auto reject = [&](const CensusInput& changedInput, const SpecialTargetPublications& changedTargets) {
            SpecialTargetProof p{99u,99u,99u,99u,99u,99u};
            return !inspectSpecialTargetPublications(changedInput,changedTargets,p)
                && p.generation==0u && p.control==0u && p.member==0u && p.first==0u && p.second==0u && p.frameCount==0u
                && inspectSpecialTargetPublications(input,targets,p) && good(p);
        };
        auto altered = targets; altered.firstGeneration++; if (!reject(input,altered)) return false;
        altered = targets; altered.secondGeneration++; if (!reject(input,altered)) return false;
        altered = targets; altered.firstCount=0u; if (!reject(input,altered)) return false;
        altered = targets; altered.secondCount=0u; if (!reject(input,altered)) return false;
        altered = targets; altered.firstCount=2u; if (!reject(input,altered)) return false;
        altered = targets; altered.secondCount=2u; if (!reject(input,altered)) return false;
        altered = targets; altered.first=nullptr; if (!reject(input,altered)) return false;
        altered = targets; altered.second=nullptr; if (!reject(input,altered)) return false;
        for (unsigned slot=0u; slot<2u; ++slot) for (unsigned field=0u; field<17u; ++field) {
            auto publication = slot == 0u ? special1 : special2;
            switch (field) {
            case 0: publication.m_handle++; break;
            case 1: publication.m_sourceOffset++; break;
            case 2: publication.m_sourceMapOrdinal++; break;
            case 3: publication.m_sourceOffsetSpace=DRW_DwgFrameOffsetSpace::PhysicalFile; break;
            case 4: publication.m_hasSourceLocation=false; break;
            case 5: publication.m_encodedType++; break;
            case 6: publication.m_resolvedType++; break;
            case 7: publication.m_version=DRW::AC1027; break;
            case 8: publication.m_isEntity=true; break;
            case 9: publication.m_isCustomClass=true; break;
            case 10: publication.m_classStreamOrdinal=0u; break;
            case 11: publication.m_className="unexpected"; break;
            case 12: publication.m_recordName="other"; break;
            case 13: publication.m_carrier=DRW_DwgFramePublication::Carrier::Raw; break;
            case 14: publication.m_commonHandleDataValidated=false; break;
            case 15: publication.m_commonLinkEvidence=DRW_DwgCommonLinkEvidence::Unknown; break;
            case 16: publication.m_parentHandle++; break;
            }
            altered=targets; if (slot==0u) altered.first=&publication; else altered.second=&publication;
            if (!reject(input,altered)) return false;
        }
        // A third frame may not alias either target's source-map position.
        for (unsigned mutation=0u;mutation<4u;++mutation) {
            auto report=coverage; bool changedOther=false;
            for (auto& row : report.m_entries) {
                if (row.m_handle==2u || row.m_handle==38u || row.m_handle==36u || row.m_handle==37u) continue;
                const auto& p = mutation < 2u ? special1 : special2;
                if (mutation % 2u == 0u) row.m_sourceMapOrdinal=p.m_sourceMapOrdinal;
                else { row.m_sourceOffset=p.m_sourceOffset; row.m_sourceOffsetSpace=p.m_sourceOffsetSpace; }
                changedOther=true; break;
            }
            auto changed=input; changed.coverage=&report;
            if (!changedOther || !reject(changed,targets)) return false;
        }
        for (unsigned mutation=0u;mutation<2u;++mutation) {
            auto report=coverage;
            auto publication=special1;
            if (mutation==0u) publication.m_sourceMapOrdinal=special2.m_sourceMapOrdinal;
            else publication.m_sourceOffset=special2.m_sourceOffset;
            for (auto& row : report.m_entries) if (row.m_handle==36u) {
                row.m_sourceMapOrdinal=publication.m_sourceMapOrdinal;
                row.m_sourceOffset=publication.m_sourceOffset;
                break;
            }
            auto changed=input;changed.coverage=&report;
            altered=targets;altered.first=&publication;
            if (!reject(changed,altered)) return false;
        }
        auto reordered=coverage;
        std::reverse(reordered.m_entries.begin(),reordered.m_entries.end());
        auto reorderedInput=input;reorderedInput.coverage=&reordered;
        if (!inspectSpecialTargetPublications(reorderedInput,targets,proof) || !good(proof)) return false;
        // Consistently swapping evidence, control order and publications keeps
        // the join valid, with no claim about which slot is BYBLOCK/BYLAYER.
        auto swappedEvidence=selectedEvidence;
        std::swap(swappedEvidence.edge.special1,swappedEvidence.edge.special2);
        auto swappedControl=*control;
        std::swap(swappedControl.m_controlHandles[1],swappedControl.m_controlHandles[2]);
        auto changed=input;changed.evidence=&swappedEvidence;changed.control=&swappedControl;
        altered=targets;std::swap(altered.first,altered.second);
        std::swap(altered.firstGeneration,altered.secondGeneration);
        std::swap(altered.firstCount,altered.secondCount);
        if (!inspectSpecialTargetPublications(changed,altered,proof)
            || proof.generation!=generation || proof.first!=37u || proof.second!=36u) return false;
        return true;
    }
};
// Exercise physical source frames against the same caller-owned census and
// publication snapshots. The supplied bytes are deliberately not retained.
static bool checkSpecialFrames(const LiveCapture& capture, std::vector<std::uint8_t> bytes) {
    using namespace dwg_ac1024_ltype_member_wire;
    const DRW_DwgFramePublication* control=nullptr; const DRW_DwgFramePublication* member=nullptr;
    for (const auto& row : capture.publications) {
        if (row.m_handle==2u) control=&row;
        if (row.m_handle==38u) member=&row;
    }
    CensusInput input{capture.generation,capture.evidenceGen,capture.coverageGen,capture.controlGen,
        capture.memberGen,capture.modelGen,true,capture.receipts,capture.coverageCount,
        capture.controlCount,capture.memberCount,capture.callbacks,&capture.selectedEvidence,
        &capture.coverage,control,member,&capture.selectedModel};
    SpecialTargetPublications targets{capture.special1Gen,capture.special2Gen,capture.special1Count,
        capture.special2Count,&capture.special1,&capture.special2};
    const auto first=static_cast<std::size_t>(capture.special1.m_sourceOffset);
    const auto second=static_cast<std::size_t>(capture.special2.m_sourceOffset);
    if (bytes.size()<second+32u || bytes.size()<first+32u) return false;
    const auto original=bytes;
    dwgBuffer buffer(bytes.data(),bytes.size(),nullptr);
    if (!buffer.setPosition(1u)) return false;
    buffer.setBitPos(3u);
    SpecialFrameProof proof;
    const auto valid = [&]() {
        return inspectSpecialCommonFrames(buffer,DRW::AC1024,input,targets,proof)
            && proof.generation==capture.generation && proof.control==2u && proof.member==38u
            && proof.first==36u && proof.second==37u && buffer.getPosition()==1u
            && buffer.getBitPos()==3u && buffer.isGood();
    };
    const auto rejectAndRetry = [&]() {
        proof={99u,99u,99u,99u,99u};
        if (inspectSpecialCommonFrames(buffer,DRW::AC1024,input,targets,proof)
            || proof.generation || proof.control || proof.member || proof.first || proof.second
            || buffer.getPosition()!=1u || buffer.getBitPos()!=3u || !buffer.isGood()) return false;
        std::copy(original.begin(),original.end(),bytes.begin());
        return valid();
    };
    if (!valid()) return false;
    // Each changed common field is individually resealed. No output is
    // published until the same borrowed buffer has been restored and retried.
    for (const auto offset : {first,second}) {
        for (const auto bit : {2u,18u,26u,28u,30u,192u,200u,208u}) {
            changeBit(bytes,offset,bit); reseal(bytes,offset,offset+30u);
            if (!rejectAndRetry()) return false;
        }
        // These inner-body bytes are outside this common-frame proof.
        changeBit(bytes,offset,100u); reseal(bytes,offset,offset+30u);
        if (!valid()) return false;
        std::copy(original.begin(),original.end(),bytes.begin());
        bytes[offset+30u]^=1u;
        if (!rejectAndRetry()) return false;
    }
    // Place the second valid frame over the first frame's CRC. The two
    // uninspected bytes below make the first CRC exactly 0x001b, so both
    // frames independently pass framing/CRC while their ranges overlap.
    if (second!=first+32u) return false;
    auto overlapping=original;
    std::copy(original.begin()+second,original.begin()+second+32u,overlapping.begin()+first+30u);
    overlapping[first+11u]=0x1eu;overlapping[first+12u]=0x0cu;
    const auto overlapOffset=static_cast<std::uint32_t>(first+30u);
    auto report=capture.coverage;
    for (auto& row : report.m_entries) if (row.m_handle==37u) {row.m_sourceOffset=overlapOffset;break;}
    auto secondPublication=capture.special2;secondPublication.m_sourceOffset=overlapOffset;
    auto overlapInput=input;overlapInput.coverage=&report;
    auto overlapTargets=targets;overlapTargets.second=&secondPublication;
    SpecialTargetProof joined;
    if (!inspectSpecialTargetPublications(overlapInput,overlapTargets,joined)) return false;
    dwgBuffer overlapBuffer(overlapping.data(),overlapping.size(),nullptr);
    Proof selected;
    if (!inspectContinuous(overlapBuffer,DRW::AC1024,input.evidence->controlOffset,
                           input.evidence->memberOffset,input.evidence->edge,*input.model,selected)) return false;
    DwgObjectFrame firstFrame,secondFrame;
    auto firstCursor=overlapBuffer.forkIndependent();auto secondCursor=overlapBuffer.forkIndependent();
    if (!firstFrame.readAt(firstCursor,DRW::AC1024,first)
        || !secondFrame.readAt(secondCursor,DRW::AC1024,overlapOffset)) return false;
    proof={99u,99u,99u,99u,99u};
    if (inspectSpecialCommonFrames(overlapBuffer,DRW::AC1024,overlapInput,overlapTargets,proof)
        || proof.generation || proof.control || proof.member || proof.first || proof.second || !valid()) return false;
    const auto cleared=[&]() { return !proof.generation && !proof.control
        && !proof.member && !proof.first && !proof.second; };
    proof={99u,99u,99u,99u,99u};
    if (inspectSpecialCommonFrames(buffer,DRW::AC1027,input,targets,proof)
        || !cleared() || !valid()) return false;
    auto truncated=original;truncated.resize(second+31u);
    dwgBuffer shortBuffer(truncated.data(),truncated.size(),nullptr);
    proof={99u,99u,99u,99u,99u};
    if (inspectSpecialCommonFrames(shortBuffer,DRW::AC1024,input,targets,proof)
        || !cleared() || !valid()) return false;
    return true;
}

static bool selectedTransaction(LiveCapture& capture, const std::filesystem::path& path,
                                bool binary, dxfRW::DxfCompatibilityProfile profile) {
    using namespace dwg_ac1024_ltype_member_wire;
    using namespace dxf_source_continuous_transaction;
    if (!capture.checkCensus() || capture.lineCount != 1u || capture.linePublicationCount != 1u) return false;
    const DRW_DwgFramePublication* control=nullptr;const DRW_DwgFramePublication* member=nullptr;
    for(const auto& row:capture.publications){if(row.m_handle==2u)control=&row;if(row.m_handle==38u)member=&row;}
    CensusInput input{capture.generation,capture.evidenceGen,capture.coverageGen,capture.controlGen,
                      capture.memberGen,capture.modelGen,true,capture.receipts,capture.coverageCount,
                      capture.controlCount,capture.memberCount,capture.callbacks,&capture.selectedEvidence,
                      &capture.coverage,control,member,&capture.selectedModel};
    const std::uint64_t sourceGeneration=capture.generation;
    Source source{input,&capture.generation,&capture.selectedLine,&capture.selectedLinePublication,
                  capture.lineGen,capture.linePublicationGen,capture.lineCount,capture.linePublicationCount};
    auto alteredLinePublication=capture.selectedLinePublication;
    dxfRW writer(path.string().c_str());writer.setDxfCompatibilityProfile(profile);
    Selected tx(writer);tx.outputProfile(binary,profile);
    unsigned mode=0u;
    struct Author final : LC3CompatCheck {
        dxfRW& writer;Selected& tx;LiveCapture& source;unsigned& mode;bool wrote{false};
        Author(dxfRW& w,Selected& t,LiveCapture& s,unsigned& m):writer(w),tx(t),source(s),mode(m){}
        void writeEntities() override {if(mode==3u)source.selectedLine.basePoint.x+=1.0;
            auto copy=tx.lineSnapshot();wrote=writer.writeLine(&copy);}
        void writeObjects() override {if(mode==4u)source.selectedLine.secPoint.x+=1.0;
            if(mode==12u)source.selectedModel.flags=0;
            if(mode==17u)++source.generation;
            if(mode==18u){auto* ctx=writer.getWritingContext();if(ctx){auto it=ctx->sourceHandleToMintedMap.find(47u);
                if(it!=ctx->sourceHandleToMintedMap.end())it->second=0x17u;}}
            if(mode==19u)++source.selectedLinePublication.m_sourceOffset;
            if(mode==20u)for(auto& row:source.coverage.m_entries)if(row.m_handle==47u){++row.m_sourceMapOrdinal;break;}}
        bool finalizeDxfWrite() override {return wrote && tx.finish();}
    } author(writer,tx,capture,mode);
    if(!writer.setDxfTablesWriteInspector([&](const auto& view){
        if(mode==1u)++capture.generation;
        if(mode==2u)capture.selectedModel.desc="changed";
        if(mode==10u)capture.coverage.m_complete=false;
        if(mode==7u){auto* ctx=writer.getWritingContext();if(!ctx)return false;
            auto it=ctx->sourceHandleToMintedMap.find(38u);if(it==ctx->sourceHandleToMintedMap.end())return false;it->second=0x17u;}
        if(mode==8u||mode==15u){
            std::string bytes(view.bytes);dx_raster_output::Cursor cursor(bytes,binary,
                profile==dxfRW::DxfCompatibilityProfile::StandaloneSafe ? dx_raster_output::Profile::StandaloneSafe : dx_raster_output::Profile::LibreCadMasterLegacy);
            dx_raster_output::Token t;bool ltype=false,selected=false;
            while(!cursor.done()){const auto at=cursor.position();if(!cursor.next(t))return false;
                if(t.code==0){ltype=t.text=="LTYPE";selected=false;}
                else if(ltype&&t.code==2&&t.text=="Continuous")selected=true;
                else if(selected&&((mode==8u&&t.code==3)||(mode==15u&&t.code==70))){std::string changed;
                    if(binary){changed.push_back(static_cast<char>(t.code));changed.push_back(0);
                        if(mode==8u){changed+="wrong";changed.push_back(0);}else{changed.push_back(0);changed.push_back(0);}}
                    else changed=mode==8u?"  3\nwrong\n":" 70\n0\n";
                    bytes.replace(at,cursor.position()-at,changed);auto altered=view;altered.bytes=bytes;return tx.tables(altered);}}
            return false;
        }
        return tx.tables(view);
    }))return false;
    if(!writer.setDxfEntitySectionsWriteInspector([&](const auto& view,std::string_view section){
        if(mode==16u&&section=="ENTITIES"){auto* ctx=writer.getWritingContext();if(!ctx)return false;
            auto it=ctx->sourceHandleToMintedMap.find(47u);if(it==ctx->sourceHandleToMintedMap.end())return false;it->second=0x16u;}
        return tx.section(view,mode==11u&&section=="ENTITIES"?"OBJECTS":section);}))return false;
    const auto savedLine=capture.selectedLine;const auto savedType=capture.selectedModel;
    const auto savedCoverage=capture.coverage;const auto savedLinePublication=capture.selectedLinePublication;
    const auto bytes=[&](){std::ifstream f(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(f)),{});};
    const auto attempt=[&](){author.wrote=false;if(!tx.prepare(source))return false;return writer.write(&author,DRW::AC1024,binary);};
    if(!attempt())return false;
    for(mode=1u;mode<=20u;++mode){
        {std::ofstream f(path,std::ios::binary|std::ios::trunc);f<<"prior destination";}
        if(mode==5u)source.census.evidenceGeneration++;
        if(mode==6u)source.linePublicationGeneration++;
        if(mode==9u){alteredLinePublication.m_sourceOffset++;source.linePublication=&alteredLinePublication;}
        if(mode==13u)source.lineCount=2u;
        if(mode==14u)source.lineGeneration++;
        if(attempt()||bytes()!="prior destination")return false;
        source.census.evidenceGeneration=capture.evidenceGen;source.linePublicationGeneration=capture.linePublicationGen;
        source.linePublication=&capture.selectedLinePublication;capture.coverage=savedCoverage;
        capture.selectedLinePublication=savedLinePublication;
        source.lineCount=capture.lineCount;source.lineGeneration=capture.lineGen;
        capture.generation=sourceGeneration;capture.selectedLine=savedLine;capture.selectedModel=savedType;
        const auto rejected=mode;mode=0u;if(!attempt())return false;mode=rejected;
    }
    return true;
}
static bool generatedCensusControls() {
    LiveCapture capture; capture.callbacks=1u;capture.receipts=1u;capture.gotCoverage=true;
    capture.coverageCount=capture.controlCount=capture.memberCount=1u;
    capture.evidenceGen=capture.coverageGen=capture.controlGen=capture.memberGen=capture.modelGen=capture.generation;
    capture.gotModel=true;capture.selectedModel=typedContinuous();
    capture.selectedEvidence={Proof{2u,38u,36u,37u},49u,895u,7u,8u,
                              DRW_DwgFrameOffsetSpace::DecodedBuffer};
    DRW_DwgFramePublication control;
    control.m_version=DRW::AC1024;control.m_handle=2u;control.m_sourceOffset=49u;
    control.m_sourceMapOrdinal=7u;control.m_sourceOffsetSpace=DRW_DwgFrameOffsetSpace::DecodedBuffer;
    control.m_hasSourceLocation=true;control.m_encodedType=DRW::DwgLTypeControlObjectType;
    control.m_resolvedType=DRW::DwgLTypeControlObjectType;control.m_recordName="LTYPE_CONTROL";
    control.m_controlHandles={38u,36u,37u};control.m_carrier=DRW_DwgFramePublication::Carrier::Control;
    DRW_DwgFramePublication member;
    member.m_version=DRW::AC1024;member.m_handle=38u;member.m_sourceOffset=895u;
    member.m_sourceMapOrdinal=8u;member.m_sourceOffsetSpace=DRW_DwgFrameOffsetSpace::DecodedBuffer;
    member.m_hasSourceLocation=true;member.m_encodedType=DRW::DwgLTypeObjectType;
    member.m_resolvedType=DRW::DwgLTypeObjectType;member.m_parentHandle=2u;member.m_recordName="linetype";
    member.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);member.m_xDictFlag=1u;member.m_xDictHandle=0u;
    member.m_carrier=DRW_DwgFramePublication::Carrier::Typed;
    capture.publications={control,member};
    capture.special1=member;capture.special1.m_handle=36u;
    capture.special1.m_sourceOffset=110u;capture.special1.m_sourceMapOrdinal=10u;
    capture.special2=member;capture.special2.m_handle=37u;
    capture.special2.m_sourceOffset=120u;capture.special2.m_sourceMapOrdinal=11u;
    capture.special1Gen=capture.special2Gen=capture.generation;
    capture.special1Count=capture.special2Count=1u;
    capture.coverage.m_status=DRW_DwgFrameCoverageStatus::FinalizedComplete;
    capture.coverage.m_complete=true;
    DRW_DwgFrameCoverageEntry controlEntry;controlEntry.m_handle=2u;controlEntry.m_sourceOffset=49u;
    controlEntry.m_sourceMapOrdinal=7u;controlEntry.m_sourceOffsetSpace=DRW_DwgFrameOffsetSpace::DecodedBuffer;
    controlEntry.m_disposition=DRW_DwgFrameDisposition::Published;controlEntry.m_publicationCount=1u;
    auto memberEntry=controlEntry;memberEntry.m_handle=38u;memberEntry.m_sourceOffset=895u;memberEntry.m_sourceMapOrdinal=8u;
    auto otherEntry=controlEntry;otherEntry.m_handle=3u;otherEntry.m_sourceOffset=100u;otherEntry.m_sourceMapOrdinal=9u;
    auto special1Entry=controlEntry;special1Entry.m_handle=36u;special1Entry.m_sourceOffset=110u;special1Entry.m_sourceMapOrdinal=10u;
    auto special2Entry=controlEntry;special2Entry.m_handle=37u;special2Entry.m_sourceOffset=120u;special2Entry.m_sourceMapOrdinal=11u;
    capture.coverage.m_entries={controlEntry,memberEntry,otherEntry,special1Entry,special2Entry};
    capture.lineCount=capture.linePublicationCount=1u;
    capture.lineGen=capture.linePublicationGen=capture.generation;
    capture.selectedLine.handle=47u;capture.selectedLine.parentHandle=0u;
    capture.selectedLine.lineType="CONTINUOUS";capture.selectedLine.layer="0";
    capture.selectedLine.basePoint={1.25,-2.5,0.0};capture.selectedLine.secPoint={7.0,11.0,0.0};
    auto& linePub=capture.selectedLinePublication;linePub.m_version=DRW::AC1024;linePub.m_handle=47u;
    linePub.m_sourceOffset=2857u;linePub.m_sourceMapOrdinal=45u;linePub.m_hasSourceLocation=true;
    linePub.m_sourceOffsetSpace=DRW_DwgFrameOffsetSpace::DecodedBuffer;
    linePub.m_encodedType=dwgType::LINE;linePub.m_resolvedType=dwgType::LINE;linePub.m_isEntity=true;
    linePub.m_parentHandle=0u;linePub.m_carrier=DRW_DwgFramePublication::Carrier::Typed;
    auto lineEntry=controlEntry;lineEntry.m_handle=47u;lineEntry.m_sourceOffset=2857u;lineEntry.m_sourceMapOrdinal=45u;
    capture.coverage.m_entries.push_back(lineEntry);
    if(!capture.checkCensus() || !capture.checkSpecialTargets())return false;
    const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory=std::filesystem::temp_directory_path()/
        ("libdxfrw-selected-source-tx-"+std::to_string(stamp));
    if(!std::filesystem::create_directory(directory))return false;
    const bool ok=selectedTransaction(capture,directory/"out.dxf",false,dxfRW::DxfCompatibilityProfile::StandaloneSafe);
    std::filesystem::remove_all(directory);
    if (!ok) return false;
    // Relocate four separately captured producer frames into one synthetic
    // byte buffer while keeping the stamped map/publication identities joined.
    auto bytes=source;
    const std::uint8_t firstFrame[]={0x1b,0x00,0x18,0x0e,0x40,0x49,0x2b,0x48,0x20,0x08,0x3a,0x10,0x03,0xc8,0x02,0x10,0x03,0x60,0x03,0x78,0x03,0x18,0x03,0x58,0x04,0xf8,0x01,0x41,0x02,0x50,0x42,0xfe};
    const std::uint8_t secondFrame[]={0x1b,0x00,0x18,0x0e,0x40,0x49,0x6b,0x48,0x20,0x08,0x3a,0x10,0x03,0xc8,0x02,0x60,0x03,0x08,0x03,0xc8,0x03,0x28,0x03,0x90,0x04,0xf8,0x01,0x41,0x02,0x50,0xd5,0xea};
    bytes.insert(bytes.end(),std::begin(firstFrame),std::end(firstFrame));
    bytes.insert(bytes.end(),std::begin(secondFrame),std::end(secondFrame));
    capture.selectedEvidence.controlOffset=0u;capture.selectedEvidence.memberOffset=23u;
    for (auto& row : capture.publications) row.m_sourceOffset=row.m_handle==2u?0u:23u;
    capture.special1.m_sourceOffset=61u;capture.special2.m_sourceOffset=93u;
    for (auto& row : capture.coverage.m_entries) {
        if (row.m_handle==2u) row.m_sourceOffset=0u;
        if (row.m_handle==38u) row.m_sourceOffset=23u;
        if (row.m_handle==36u) row.m_sourceOffset=61u;
        if (row.m_handle==37u) row.m_sourceOffset=93u;
    }
    return checkSpecialFrames(capture,std::move(bytes));
}
static bool liveReadControls(int argc, char** argv) {
    if (argc != 6 && argc != 7) return false;
    const auto load = [](const char* path) {
        std::ifstream file(path, std::ios::binary);
        return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(file)), {});
    };
    const auto original = load(argv[2]);
    if (original.empty()) return false;
    dwgRW reader("unused"); LiveCapture capture;
    const auto read = [&](const std::vector<std::uint8_t>& bytes) {
        return reader.readBuffer(bytes.data(), bytes.size(), &capture, false);
    };
    if (!read(original) || capture.receipts != 1u || !capture.receiptValid || !capture.checkCensus() || !capture.checkSpecialTargets()) return false;
    std::cout << "selected census frames=" << capture.coverage.m_entries.size()
              << " generation=" << capture.generation << " joined=1\n";
    if (argc == 7) {
        const std::filesystem::path output(argv[6]);
        for (bool binary : {false,true}) for (const auto profile : {
                dxfRW::DxfCompatibilityProfile::StandaloneSafe,
                dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy}) {
            const auto name=std::string(binary?"binary-":"ascii-")+
                (profile==dxfRW::DxfCompatibilityProfile::StandaloneSafe?"standalone":"librecad")+".dxf";
            if (!selectedTransaction(capture,output/name,binary,profile)) return false;
        }
    }
    const auto staleEvidence = capture.selectedEvidence; const auto staleGeneration = capture.evidenceGen;
    capture.clear();
    if (!read(original) || !capture.checkCensus() || !capture.checkSpecialTargets()) return false;
    const auto currentEvidence = capture.selectedEvidence; const auto currentGeneration = capture.evidenceGen;
    capture.selectedEvidence = staleEvidence; capture.evidenceGen = staleGeneration;
    if (capture.checkCensus()) return false;
    capture.selectedEvidence = currentEvidence; capture.evidenceGen = currentGeneration;
    if (!capture.checkCensus() || !capture.checkSpecialTargets()) return false;
    capture.clear(); capture.selection = 0u;
    if (!read(original) || capture.receipts != 0u) return false;
    capture.clear(); capture.selection = 36u;
    if (!read(original) || capture.receipts != 0u) return false;
    capture.clear(); capture.selection = 38u; capture.alterCallback = true;
    if (!read(original) || capture.receipts != 0u) return false;
    capture.alterCallback = false;
    capture.clear(); capture.throwCallback = true;
    if (read(original) || capture.receipts != 0u) return false;
    capture.throwCallback = false;
    capture.clear();
    if (!read(original) || capture.receipts != 1u || !capture.receiptValid || !capture.checkSpecialTargets()) return false;
    capture.clear(); capture.changeSelection = true;
    if (!read(original) || capture.receipts != 0u) return false;
    capture.changeSelection = false; capture.selection = 38u;
    for (int index = 3; index < 6; ++index) {
        const auto mutant = load(argv[index]); if (mutant.empty()) return false;
        capture.clear(); const bool mutatedRead = read(mutant);
        if (capture.receipts != 0u) return false;
        std::cout << "mutation=" << (index - 2) << " read=" << mutatedRead
                  << " callbacks=" << capture.callbacks << " receipts=" << capture.receipts << '\n';
        capture.clear();
        if (!read(original) || capture.receipts != 1u || !capture.receiptValid || !capture.checkSpecialTargets()) return false;
    }
    capture.clear();
    if (reader.readBuffer(nullptr, 0u, &capture, false) || capture.receipts != 0u) return false;
    if (!read(original) || capture.receipts != 1u || !capture.receiptValid || !capture.checkSpecialTargets()) return false;
    std::cout << "producer live map/callback binding and same-reader retries passed\n";
    return true;
}
class NativeLineCapture final : public LC3CompatCheck, public DRW_DwgAc1024PlanarSourceHandler {
public:
    bool enabled{true}, havePublication{false}, matched{false}, mutationsPassed{false}, completed{false};
    std::uint32_t expectedLayer{39u};
    unsigned sources{0u}, ends{0u};
    DRW_DwgFramePublication publication;
    bool wantsDwgAc1024PlanarSource() const override {return enabled;}
    bool selectDwgAc1024PlanarSource(DRW_DwgAc1024PlanarSource::Kind kind,std::uint32_t handle) const override {
        return kind==DRW_DwgAc1024PlanarSource::Kind::Line && handle==47u;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if(value.m_handle==47u){publication=value;havePublication=true;}
    }
    void addDwgAc1024PlanarSource(const DRW_DwgAc1024PlanarSource& source) override {
        ++sources;
        if(!havePublication || !source.line || !source.body)return;
        matched=dwg_ac1024_oda_line_source::matches(source,publication,expectedLayer);
        if(!matched)return;
        auto changed=source;auto body=*source.body;changed.body=&body;
        bool ok=true;
        for(const std::size_t bit:{18u,26u,29u,31u,33u,34u,38u,40u,42u,52u,55u,57u,
                                   65u,66u,130u,328u,329u,337u,345u,351u}) {
            body[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
            ok=ok&&!dwg_ac1024_oda_line_source::matches(changed,publication,expectedLayer);
            body[bit/8u]^=static_cast<std::uint8_t>(0x80u>>(bit%8u));
            ok=ok&&dwg_ac1024_oda_line_source::matches(changed,publication,expectedLayer);
        }
        auto model=*source.line;changed.line=&model;
        model.setDwgLayerHandleWireState(40u,40u,DRW::DwgHardPointer);
        ok=ok&&!dwg_ac1024_oda_line_source::matches(changed,publication,expectedLayer);
        model=*source.line;model.setDwgLayerHandleWireState(39u,39u,DRW::DwgSoftPointer);
        ok=ok&&!dwg_ac1024_oda_line_source::matches(changed,publication,expectedLayer);
        model=*source.line;model.basePoint.x+=1.0;
        ok=ok&&!dwg_ac1024_oda_line_source::matches(changed,publication,expectedLayer);
        model=*source.line;model.lineType="BYLAYER";
        ok=ok&&!dwg_ac1024_oda_line_source::matches(changed,publication,expectedLayer);
        model=*source.line;auto pub=publication;pub.m_xDictFlag=0u;
        ok=ok&&!dwg_ac1024_oda_line_source::matches(changed,pub,expectedLayer);
        ok=ok&&!dwg_ac1024_oda_line_source::matches(source,publication,expectedLayer+1u);
        mutationsPassed=ok;
    }
    void endDwgAc1024PlanarSource(bool value) override {completed=value;++ends;}
    void clear(){havePublication=matched=mutationsPassed=completed=false;sources=ends=0u;publication={};}
};
static bool nativeLineReadControls(int argc,char**argv) {
    if(argc!=8)return false;
    const auto load=[](const char* path){std::ifstream f(path,std::ios::binary);
        return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(f)),{});};
    const auto original=load(argv[2]);if(original.empty())return false;
    dwgRW reader("unused");NativeLineCapture capture;
    const auto read=[&](const std::vector<std::uint8_t>& b){return reader.readBuffer(b.data(),b.size(),&capture,false);};
    if(!read(original)||capture.sources!=1u||capture.ends!=1u||!capture.completed
        ||!capture.matched||!capture.mutationsPassed)return false;
    capture.clear();capture.enabled=false;
    if(!read(original)||capture.sources||capture.ends)return false;
    capture.enabled=true;
    for(int i=3;i<argc;++i){const auto mutant=load(argv[i]);if(mutant.empty())return false;
        capture.clear();const bool readOk=read(mutant);
        std::cout<<"native mutation="<<(i-2)<<" read="<<readOk<<" matched="<<capture.matched<<'\n';
        if(capture.matched)return false;
        capture.clear();if(!read(original)||capture.sources!=1u||!capture.completed
            ||!capture.matched||!capture.mutationsPassed)return false;}
    // A fabricated expected target can make the unresolved-layer fallback
    // match. The observer intentionally does not authenticate that target.
    capture.clear();capture.expectedLayer=167u;const auto unbound=load(argv[7]);
    if(!read(unbound)||!capture.matched)return false;
    std::cout<<"unbound expected target matched=1; separate layer proof required\n";
    capture.expectedLayer=39u;
    capture.clear();if(reader.readBuffer(nullptr,0u,&capture,false)||capture.matched)return false;
    capture.clear();return read(original)&&capture.sources==1u&&capture.completed
        &&capture.matched&&capture.mutationsPassed;
}
int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--frames") {
        const auto load=[](const char* path) {std::ifstream file(path,std::ios::binary);
            return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(file)),{});};
        const auto drawing=load(argv[2]);auto bytes=load(argv[3]);
        if (drawing.empty() || bytes.empty()) return 1;
        dwgRW reader("unused");LiveCapture capture;
        if (!reader.readBuffer(drawing.data(),drawing.size(),&capture,false)
            || !capture.receiptValid || !capture.checkCensus() || !capture.checkSpecialTargets()
            || !checkSpecialFrames(capture,std::move(bytes))) return 1;
        std::cout << "selected physical special frames joined and mutation/retry passed\n";
        return 0;
    }
    if (argc > 1) {
        const std::string mode(argv[1]);
        return (mode=="--live" ? liveReadControls(argc,argv)
                : mode=="--native-line" ? nativeLineReadControls(argc,argv) : false) ? 0 : 1;
    }
    if (!generatedCensusControls()) return 1;
    Proof result;
    if (!check(source, result) || !good(result)) return 1;
    // Resealed mutations cover object type/self, common fields, count, owner,
    // member role/target, special roles/targets/padding, and provider identity/owner/xref.
    for (const auto bit : {2u, 18u, 26u, 28u, 30u, 32u, 41u, 42u, 50u, 58u, 66u, 74u, 82u, 90u, 98u}) {
        auto mutated = source; changeBit(mutated, 0u, bit); reseal(mutated, 0u, 16u);
        result = {99u,99u,99u,99u};
        if (check(mutated, result) || result.control || result.member || result.special1 || result.special2
            || !check(source, result) || !good(result)) {
            std::cerr << "control mutation accepted or retry failed: " << bit << '\n'; return 1;
        }
    }
    for (const auto bit : {2u, 18u, 26u, 28u, 30u, 240u, 248u, 256u}) {
        auto mutated = source; changeBit(mutated, memberOffset, bit); reseal(mutated, memberOffset, memberOffset + 36u);
        result = {99u,99u,99u,99u};
        if (check(mutated, result) || result.control || result.member || result.special1 || result.special2
            || !check(source, result) || !good(result)) {
            std::cerr << "member mutation accepted or retry failed: " << bit << '\n'; return 1;
        }
    }
    // The name and non-common LTYPE body are deliberately outside this proof.
    // A successful edge observation must never be treated as full payload proof.
    auto uninspected = source;
    changeBit(uninspected, memberOffset, 100u);
    reseal(uninspected, memberOffset, memberOffset + 36u);
    if (!check(uninspected, result) || !good(result)) return 1;
    auto invalid = source; invalid[16] ^= 1u;
    result = {99u,99u,99u,99u};
    if (check(invalid, result) || result.control || check(source, result, DRW::AC1027)) return 1;
    invalid = source; invalid.pop_back();
    if (check(invalid, result) || !check(source, result) || !good(result)) return 1;
    auto reusable = source;
    changeBit(reusable, memberOffset, 248u);
    reseal(reusable, memberOffset, memberOffset + 36u);
    dwgBuffer buffer(reusable.data(), reusable.size(), nullptr);
    const Proof expected{2u,38u,36u,37u};
    if (dwg_ac1024_ltype_member_wire::inspect(buffer, DRW::AC1024, 0u, memberOffset, expected, result)
        || result.control || buffer.getPosition() != 0u || !buffer.isGood()) return 1;
    std::copy(source.begin(), source.end(), reusable.begin());
    if (!dwg_ac1024_ltype_member_wire::inspect(buffer, DRW::AC1024, 0u, memberOffset, expected, result)
        || !good(result) || buffer.getPosition() != 0u) return 1;
    Proof aliased = expected;
    if (!dwg_ac1024_ltype_member_wire::inspect(buffer, DRW::AC1024, 0u, memberOffset, aliased, aliased)
        || !good(aliased)) return 1;
    const Proof wrong{2u,39u,36u,37u};
    if (dwg_ac1024_ltype_member_wire::inspect(buffer, DRW::AC1024, 0u, memberOffset, wrong, result)
        || result.control) return 1;
    const auto typed = typedContinuous();
    if (!checkContinuous(source, typed, result) || !good(result)) return 1;
    // Every physical scalar, string and footer bit participates in this profile.
    for (std::size_t bit = 31u; bit < 240u; ++bit) {
        auto mutated = source; changeBit(mutated, memberOffset, bit);
        reseal(mutated, memberOffset, memberOffset + 36u);
        result = {99u,99u,99u,99u};
        if (checkContinuous(mutated, typed, result) || result.control || result.member
            || !checkContinuous(source, typed, result) || !good(result)) {
            std::cerr << "body mutation accepted or retry failed: " << bit << '\n'; return 1;
        }
    }
    auto correctedBody = source;
    changeBit(correctedBody, memberOffset, 100u);
    reseal(correctedBody, memberOffset, memberOffset + 36u);
    dwgBuffer sameBuffer(correctedBody.data(), correctedBody.size(), nullptr);
    if (dwg_ac1024_ltype_member_wire::inspectContinuous(sameBuffer, DRW::AC1024,
            0u, memberOffset, expected, typed, result) || result.control) return 1;
    std::copy(source.begin(), source.end(), correctedBody.begin());
    if (!dwg_ac1024_ltype_member_wire::inspectContinuous(sameBuffer, DRW::AC1024,
            0u, memberOffset, expected, typed, result) || !good(result)
        || sameBuffer.getPosition() != 0u || !sameBuffer.isGood()) return 1;
    for (int field = 0; field < 10; ++field) {
        auto altered = typed;
        switch (field) {
        case 0: altered.handle++; break;
        case 1: altered.parentHandle++; break;
        case 2: altered.name = "CONTINUOUS"; break;
        case 3: altered.desc = "changed"; break;
        case 4: altered.flags = 0; break;
        case 5: altered.size = 1; break;
        case 6: altered.length = -0.0; break;
        case 7: altered.alignment = 0; break;
        case 8: altered.xrefBlockHandle.rawCode = 0u; break;
        case 9: altered.setDwgCommonObjectState(0, 0u, false); break;
        }
        result = {99u,99u,99u,99u};
        if (checkContinuous(source, altered, result) || result.control
            || !checkContinuous(source, typed, result) || !good(result)) return 1;
    }
    std::cout << "AC1024 selected LTYPE member physical edge and Continuous body passed\n";
}

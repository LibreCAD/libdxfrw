// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef DWG_VERIFIED_LINE_LAYER_SOURCE_H
#define DWG_VERIFIED_LINE_LAYER_SOURCE_H

#include "drw_objects.h"
#include "drw_entities.h"
#include <array>
#include <memory>
#include <utility>

class dwgReader;

// Reader-owned identity for one finalized delivery. Holding it prevents
// identity reuse after the reader itself has been destroyed.
class DwgVerifiedLineLayerRead final {
    friend class dwgReader;
    DwgVerifiedLineLayerRead() = default;
public:
    DwgVerifiedLineLayerRead(const DwgVerifiedLineLayerRead&) = delete;
    DwgVerifiedLineLayerRead& operator=(const DwgVerifiedLineLayerRead&) = delete;
    DwgVerifiedLineLayerRead(DwgVerifiedLineLayerRead&&) = delete;
    DwgVerifiedLineLayerRead& operator=(DwgVerifiedLineLayerRead&&) = delete;
    struct HeaderLayerWitness {
        bool present{false};
        std::uint64_t bitOffset{0u};
        std::uint32_t target{0u};
        std::uint16_t envelopeCrc{0u};
    };
    struct BlockWitness {
        bool present{false}, generated{false};
        std::array<std::uint8_t, 10> controlBody{};
        std::array<std::uint8_t, 14> generatedControlBody{};
        std::array<std::uint8_t, 49> recordBody{};
        DRW_DwgSourceFrame control{}, record{}, block{}, line{}, endBlock{};
        std::uint32_t paperRecord{0u};
    };
    const BlockWitness& blockWitness() const noexcept { return block_; }
    const HeaderLayerWitness& headerLayerWitness() const noexcept { return headerLayer_; }
    const DRW_Line* lineSnapshot() const noexcept { return line_.get(); }
    bool generatedLineProfile() const noexcept { return generatedLineProfile_; }
    bool generatedBlockCandidate() const noexcept { return generatedBlockCandidate_; }
    const std::vector<std::uint8_t>& lineBody() const noexcept { return lineBody_; }
    std::uint32_t lineBodyBitSize() const noexcept { return lineBodyBitSize_; }
    const DRW_DwgFramePublication& linePublication() const noexcept { return linePublication_; }
    const DRW_DwgFrameCoverageEntry& lineSource() const noexcept { return lineSource_; }
    const DRW_DwgFrameCoverageEntry& layerSource() const noexcept { return layerSource_; }
    const DRW_DwgFrameCoverageEntry& layerControlSource() const noexcept { return layerControlSource_; }
private:
    BlockWitness block_{};
    HeaderLayerWitness headerLayer_{};
    std::unique_ptr<const DRW_Line> line_;
    bool generatedLineProfile_{false}, generatedBlockCandidate_{false};
    std::vector<std::uint8_t> lineBody_;
    std::uint32_t lineBodyBitSize_{0};
    DRW_DwgFramePublication linePublication_{};
    DRW_DwgFrameCoverageEntry lineSource_{}, layerSource_{}, layerControlSource_{};
};

// Each ticket is constructed only by the DWG reader after its own completed
// frame ledger has accepted the three source identities. It carries no output
// or graph-closure authority; the consumer must verify the physical bodies,
// names, role and membership against the same-reader source callbacks.
class DwgVerifiedLineLayerTicket final {
    friend class dwgReader;
    DwgVerifiedLineLayerTicket(DRW_DwgFrameCoverageEntry line,
                               DRW_DwgFrameCoverageEntry layer,
                               DRW_DwgFrameCoverageEntry control,
                               std::shared_ptr<const DwgVerifiedLineLayerRead> read) noexcept
        : line_(line), layer_(layer), control_(control), read_(std::move(read)) {}
public:
    DwgVerifiedLineLayerTicket(const DwgVerifiedLineLayerTicket&) = delete;
    DwgVerifiedLineLayerTicket& operator=(const DwgVerifiedLineLayerTicket&) = delete;
    const DRW_DwgFrameCoverageEntry& line() const noexcept { return line_; }
    const DRW_DwgFrameCoverageEntry& layer() const noexcept { return layer_; }
    const DRW_DwgFrameCoverageEntry& control() const noexcept { return control_; }
    std::shared_ptr<const DwgVerifiedLineLayerRead> read() const noexcept { return read_; }
private:
    DRW_DwgFrameCoverageEntry line_, layer_, control_;
    std::shared_ptr<const DwgVerifiedLineLayerRead> read_;
};

class DwgVerifiedLineLayerSink {
public:
    virtual ~DwgVerifiedLineLayerSink() = default;
    // The target is derived from the selected LINE; the sink proposes only a
    // control handle. The reader verifies the proposed identities in its own
    // finalized ledger, and the sink must independently match the bodies.
    virtual std::uint32_t dwgLineLayerControl(std::uint32_t line,
                                              std::uint32_t layer) const noexcept = 0;
    virtual void verifiedDwgLineLayer(const DwgVerifiedLineLayerTicket&) noexcept = 0;
};
#endif

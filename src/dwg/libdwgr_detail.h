/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef LIBDWGR_DETAIL_H
#define LIBDWGR_DETAIL_H

#include "libdwgr.h"
#include "intern/dwgwriter.h"
#include "intern/dwgwriter15.h"

#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <vector>

namespace drw_detail {
// A consumer may catch a frame-write exception inside its callback. Record
// that incomplete attempt without allocating; explicit writer transactions
// snapshot and restore the TABLE extension failure state on rollback.
class DwgFrameExceptionScope {
public:
    explicit DwgFrameExceptionScope(std::unique_ptr<dwgWriter>& writer) noexcept
        : m_writer(writer)
#if __cplusplus >= 201703L
        , m_exceptionDepth(std::uncaught_exceptions())
#endif
    {
#if __cplusplus < 201703L
        // C++14 cannot count nested exceptions; conservatively record calls
        // made while an earlier exception is already unwinding.
        if (std::uncaught_exception())
            note();
#endif
    }
    ~DwgFrameExceptionScope() noexcept {
#if __cplusplus >= 201703L
        if (std::uncaught_exceptions() > m_exceptionDepth)
            note();
#else
        if (std::uncaught_exception())
            note();
#endif
    }
    DwgFrameExceptionScope(const DwgFrameExceptionScope&) = delete;
    DwgFrameExceptionScope& operator=(const DwgFrameExceptionScope&) = delete;

private:
    void note() noexcept {
        if (auto* native = dynamic_cast<dwgWriter15*>(m_writer.get()))
            native->recordUntrackedDwgObjectFailure();
    }
    std::unique_ptr<dwgWriter>& m_writer;
#if __cplusplus >= 201703L
    int m_exceptionDepth;
#endif
};

} // namespace drw_detail

struct dwgRW::DwgEntityWriteState {
    DRW_Entity *entity {nullptr};
    bool scalarsOnly {false};
    std::uint32_t handle {DRW::NoHandle};
    std::uint32_t parentHandle {DRW::NoHandle};
    DRW::Space space {DRW::ModelSpace};
    std::uint8_t haveNextLinks {0};
    std::uint8_t hasDsData {0};
    std::uint8_t plotFlags {0};
    std::uint8_t ltFlags {0};
    std::uint8_t materialFlag {0};
    std::uint8_t shadowFlag {0};
    std::uint8_t hasFullVisualStyle {0};
    std::uint8_t hasFaceVisualStyle {0};
    std::uint8_t hasEdgeVisualStyle {0};
    bool hasAcDbColorH {false};
    std::uint32_t acDbColorHandle {0};
    dwgHandle lTypeH;
    dwgHandle layerH;
    std::uint32_t nextEntLink {0};
    std::uint32_t prevEntLink {0};
    bool ownerHandle {false};
    std::uint8_t xDictFlag {0};
    std::int32_t numReactors {0};
    std::uint32_t objSize {0};
    std::uint64_t dwgDataEndBit {0};
    std::int16_t oType {0};
    std::vector<DRW_Entity::PendingHandleRef> eedAppIdRefs;
    std::vector<DRW_Entity::PendingHandleRef> eedLayerRefs;
    std::uint16_t eedCodePage {30};

    bool hasInsertState {false};
    dwgHandle insertBlockRecordHandle;
    dwgHandle insertSeqEndHandle;
    std::vector<dwgHandle> insertAttributeHandles;

    bool hasPolylineState {false};
    dwgHandle polylineSeqEndHandle;

    bool hasVertexState {false};
    DRW_Vertex::DwgSubtype vertexSubtype {DRW_Vertex::DwgSubtype::Auto};

    bool hasMLineState {false};
    std::uint32_t mlineStyleHandle {0};

    // IMAGE writes stage a local copy and publish it to the caller only after
    // all auxiliary frames succeed. Keep a complete copy for later rollback.
    std::shared_ptr<DRW_Image> imageSnapshot;
};

struct dwgRW::DwgTableWriteState {
    DRW_TableEntry *entry {nullptr};
    std::uint32_t handle {0};
    std::uint32_t parentHandle {0};
    int flags {0};
    std::vector<std::uint32_t> reactorHandles;
    std::uint32_t xDictHandle {0};
    std::vector<DRW_TableEntry::PendingHandleRef> pendingAppIdResolutions;
    std::vector<DRW_TableEntry::PendingHandleRef> pendingLayerRefResolutions;
    std::uint8_t xDictFlag {0};
    std::int32_t numReactors {0};
    std::uint8_t hasDsData {0};
    std::int16_t oType {0};
    std::uint32_t objSize {0};
    std::uint32_t handleStreamBitSize {0};
};

struct dwgRW::DwgWriteTransaction {
    dwgWriter::CompoundWriteCheckpoint checkpoint;
    bool usesWriterEntityRollback {false};
    std::function<bool()> entityFrameBatchRollback;
    std::uint64_t token {0};
    std::size_t successfulEntityWrites {0};
    std::size_t pendingTableGraphCount {std::numeric_limits<std::size_t>::max()};
    std::size_t rejectedDwgHandleCount {0};
    bool rejectedDwgHandleOverflow {false};
    WriteSkipCounters writeSkipCounters;
    bool requiredWriteFailure {false};
    bool suppressFailureCounters {false};
    bool trackCallerMutations {false};
    std::vector<DwgEntityWriteState> entityMutations;
    std::vector<DwgTableWriteState> tableMutations;
};

// Public entries acquire this before diagnostics or session mutation. Private
// read delegation and callback-driven record operations share the admitted
// lifetime without acquiring a second scope.
class dwgRW::WholeOperationScope final {
public:
    explicit WholeOperationScope(dwgRW& owner) noexcept
        : m_owner(owner), m_admitted(!owner.m_wholeOperationActive) {
        if (m_admitted)
            m_owner.m_wholeOperationActive = true;
    }
    ~WholeOperationScope() noexcept {
        if (m_admitted)
            m_owner.m_wholeOperationActive = false;
    }
    bool admitted() const noexcept { return m_admitted; }
    WholeOperationScope(const WholeOperationScope&) = delete;
    WholeOperationScope& operator=(const WholeOperationScope&) = delete;

private:
    dwgRW& m_owner;
    const bool m_admitted;
};

#endif

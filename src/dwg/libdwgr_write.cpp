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


#include "libdwgr.h"
#include <cstdio>
#include <cmath>
#include <typeinfo>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <cstring>
#include <exception>
#include <functional>
#include <limits>
#include <sstream>
#include <set>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>
#include "intern/drw_dbg.h"
#include "intern/drw_textcodec.h"
#include "intern/dwgreader.h"
#include "intern/dwgreaderR1_40.h"
#include "intern/dwgreaderR11.h"
#include "intern/dwgwriter.h"
#include "intern/dwgwriter15.h"
#include "intern/dwgwriter18.h"
#include "intern/dwgwriter21.h"
#include "intern/dwgwriter24.h"
#include "intern/dwgwriter27.h"
#include "intern/dwgwriter32.h"
#include "intern/dwgreader15.h"
#include "intern/dwgreader18.h"
#include "intern/dwgreader21.h"
#include "intern/dwgreader24.h"
#include "intern/dwgreader27.h"
#include "intern/dwgreader32.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/drw_reserve.h"
#include "intern/dwgutil.h"
#include "intern/dx_ac1027_material_wire.h"
#include "intern/dx_ac1027_plotstyle_wire.h"
#include "intern/dxfmaterial.h"

#include "libdwgr_detail.h"

using drw_detail::DwgFrameExceptionScope;

// Internal shared preflight, also enforced by the SOLID/TRACE DWG codecs.
bool drwHasDwgSingleElevation(const DRW_Trace& entity) noexcept;
bool drwHasDwgTextAlignmentElevation(const DRW_Text& text) noexcept;
bool drwHasEncodableDwgViewportAngles(const DRW_Viewport& entity) noexcept;
bool drwHasEncodableDwgHatchPatternAngles(const DRW_Hatch& entity) noexcept;

#define FIRSTHANDLE 48

namespace {

thread_local bool g_throwNextLegacyPolylineForTest = false;
thread_local bool g_throwNextLegacyPolylineLateForTest = false;
thread_local bool g_throwNextAc1021PolylineForTest = false;
thread_local bool g_throwNextAc1021PolylineLateForTest = false;
thread_local bool g_throwNextLegacyInsertForTest = false;
thread_local bool g_throwNextLegacyInsertLateForTest = false;
thread_local bool g_throwNextLegacyBlockEntityForTest = false;
thread_local bool g_throwNextLegacyBlockEntityLateForTest = false;
thread_local bool g_throwNextFixedObjectAfterFrameForTest = false;
}
// Internal test seams: no dwgRW or consumer class layout changes.
void drwThrowNextLegacyPolylineForTest() { g_throwNextLegacyPolylineForTest = true; }
void drwThrowNextLegacyPolylineLateForTest() { g_throwNextLegacyPolylineLateForTest = true; }
void drwThrowNextAc1021PolylineForTest() { g_throwNextAc1021PolylineForTest = true; }
void drwThrowNextAc1021PolylineLateForTest() { g_throwNextAc1021PolylineLateForTest = true; }
void drwThrowNextLegacyInsertForTest() { g_throwNextLegacyInsertForTest = true; }
void drwThrowNextLegacyInsertLateForTest() { g_throwNextLegacyInsertLateForTest = true; }
void drwThrowNextLegacyBlockEntityForTest() { g_throwNextLegacyBlockEntityForTest = true; }
void drwThrowNextLegacyBlockEntityLateForTest() { g_throwNextLegacyBlockEntityLateForTest = true; }
void drwThrowNextFixedObjectAfterFrameForTest() { g_throwNextFixedObjectAfterFrameForTest = true; }

dwgRW::DwgEntityWriteState dwgRW::captureEntityWriteState(
    DRW_Entity *entity) const {
    DwgEntityWriteState state;
    state.entity = entity;
    if (entity == nullptr)
        return state;

    state.handle = entity->handle;
    state.parentHandle = entity->parentHandle;
    state.space = entity->space;
    state.haveNextLinks = entity->haveNextLinks;
    state.hasDsData = entity->hasDsData;
    state.plotFlags = entity->plotFlags;
    state.ltFlags = entity->ltFlags;
    state.materialFlag = entity->materialFlag;
    state.shadowFlag = entity->shadowFlag;
    state.hasFullVisualStyle = entity->hasFullVisualStyle;
    state.hasFaceVisualStyle = entity->hasFaceVisualStyle;
    state.hasEdgeVisualStyle = entity->hasEdgeVisualStyle;
    state.hasAcDbColorH = entity->hasAcDbColorH;
    state.acDbColorHandle = entity->acDbColorHandle;
    state.lTypeH = entity->lTypeH;
    state.layerH = entity->layerH;
    state.nextEntLink = entity->nextEntLink;
    state.prevEntLink = entity->prevEntLink;
    state.ownerHandle = entity->ownerHandle;
    state.xDictFlag = entity->xDictFlag;
    state.numReactors = entity->numReactors;
    state.objSize = entity->objSize;
    state.dwgDataEndBit = entity->dwgDataEndBit;
    state.oType = entity->oType;
    state.eedAppIdRefs = entity->dwgEedAppIdWriteRefs;
    state.eedLayerRefs = entity->dwgEedLayerWriteRefs;
    state.eedCodePage = entity->dwgEedCodePage;

    if (auto *insert = dynamic_cast<DRW_Insert *>(entity)) {
        state.hasInsertState = true;
        state.insertBlockRecordHandle = insert->blockRecH;
        state.insertSeqEndHandle = insert->seqendH;
        state.insertAttributeHandles = insert->attribHandles;
    }
    if (auto *polyline = dynamic_cast<DRW_Polyline *>(entity)) {
        state.hasPolylineState = true;
        state.polylineSeqEndHandle = polyline->seqEndH;
    }
    if (auto *vertex = dynamic_cast<DRW_Vertex *>(entity)) {
        state.hasVertexState = true;
        state.vertexSubtype = vertex->m_dwgSubtype;
    }
    if (auto *mline = dynamic_cast<DRW_MLine *>(entity)) {
        state.hasMLineState = true;
        state.mlineStyleHandle = mline->styleHandle;
    }
    if (auto *image = dynamic_cast<DRW_Image *>(entity))
        state.imageSnapshot = std::make_shared<DRW_Image>(*image);
    return state;
}

dwgRW::DwgTableWriteState dwgRW::captureTableWriteState(
    DRW_TableEntry *entry) const {
    DwgTableWriteState state;
    state.entry = entry;
    if (entry != nullptr) {
        state.handle = entry->handle;
        state.parentHandle = entry->parentHandle;
        state.flags = entry->flags;
        state.reactorHandles = entry->reactorHandles;
        state.xDictHandle = entry->xDictHandle;
        state.pendingAppIdResolutions = entry->pendingAppIdResolutions;
        state.pendingLayerRefResolutions = entry->pendingLayerRefResolutions;
        state.xDictFlag = entry->xDictFlag;
        state.numReactors = entry->numReactors;
        state.hasDsData = entry->hasDsData;
        state.oType = entry->oType;
        state.objSize = entry->objSize;
        state.handleStreamBitSize = entry->handleStreamBitSize;
    }
    return state;
}

void dwgRW::restoreEntityWriteState(const DwgEntityWriteState& state) {
    DRW_Entity *entity = state.entity;
    if (entity == nullptr)
        return;

    if (state.imageSnapshot) {
        if (auto *image = dynamic_cast<DRW_Image *>(entity)) {
            *image = *state.imageSnapshot;
            return;
        }
    }

    entity->handle = state.handle;
    entity->parentHandle = state.parentHandle;
    entity->space = state.space;
    entity->haveNextLinks = state.haveNextLinks;
    entity->hasDsData = state.hasDsData;
    entity->plotFlags = state.plotFlags;
    entity->ltFlags = state.ltFlags;
    entity->materialFlag = state.materialFlag;
    entity->shadowFlag = state.shadowFlag;
    entity->hasFullVisualStyle = state.hasFullVisualStyle;
    entity->hasFaceVisualStyle = state.hasFaceVisualStyle;
    entity->hasEdgeVisualStyle = state.hasEdgeVisualStyle;
    entity->hasAcDbColorH = state.hasAcDbColorH;
    entity->acDbColorHandle = state.acDbColorHandle;
    entity->lTypeH = state.lTypeH;
    entity->layerH = state.layerH;
    entity->nextEntLink = state.nextEntLink;
    entity->prevEntLink = state.prevEntLink;
    entity->ownerHandle = state.ownerHandle;
    entity->xDictFlag = state.xDictFlag;
    entity->numReactors = state.numReactors;
    entity->objSize = state.objSize;
    entity->dwgDataEndBit = state.dwgDataEndBit;
    entity->oType = state.oType;
    entity->dwgEedAppIdWriteRefs = state.eedAppIdRefs;
    entity->dwgEedLayerWriteRefs = state.eedLayerRefs;
    entity->dwgEedCodePage = state.eedCodePage;

    if (state.hasInsertState) {
        if (auto *insert = dynamic_cast<DRW_Insert *>(entity)) {
            insert->blockRecH = state.insertBlockRecordHandle;
            insert->seqendH = state.insertSeqEndHandle;
            insert->attribHandles = state.insertAttributeHandles;
        }
    }
    if (state.hasPolylineState) {
        if (auto *polyline = dynamic_cast<DRW_Polyline *>(entity))
            polyline->seqEndH = state.polylineSeqEndHandle;
    }
    if (state.hasVertexState) {
        if (auto *vertex = dynamic_cast<DRW_Vertex *>(entity))
            vertex->m_dwgSubtype = state.vertexSubtype;
    }
    if (state.hasMLineState) {
        if (auto *mline = dynamic_cast<DRW_MLine *>(entity))
            mline->styleHandle = state.mlineStyleHandle;
    }
}

void dwgRW::restoreTableWriteState(const DwgTableWriteState& state) {
    if (state.entry == nullptr)
        return;
    state.entry->handle = state.handle;
    state.entry->parentHandle = state.parentHandle;
    state.entry->flags = state.flags;
    state.entry->reactorHandles = state.reactorHandles;
    state.entry->xDictHandle = state.xDictHandle;
    state.entry->pendingAppIdResolutions = state.pendingAppIdResolutions;
    state.entry->pendingLayerRefResolutions = state.pendingLayerRefResolutions;
    state.entry->xDictFlag = state.xDictFlag;
    state.entry->numReactors = state.numReactors;
    state.entry->hasDsData = state.hasDsData;
    state.entry->oType = state.oType;
    state.entry->objSize = state.objSize;
    state.entry->handleStreamBitSize = state.handleStreamBitSize;
}

void dwgRW::restoreEntityWriteStates(
    const std::vector<DwgEntityWriteState>& states) {
    for (auto it = states.crbegin(); it != states.crend(); ++it)
        restoreEntityWriteState(*it);
}

void dwgRW::restoreTableCallerWriteStatesNoAlloc() noexcept {
    for (auto it = m_pendingTableCallerWriteStates.rbegin();
         it != m_pendingTableCallerWriteStates.rend(); ++it) {
        DwgEntityWriteState& state = *it;
        DRW_Entity* entity = state.entity;
        if (entity == nullptr)
            continue;

        entity->handle = state.handle;
        entity->parentHandle = state.parentHandle;
        entity->space = state.space;
        entity->haveNextLinks = state.haveNextLinks;
        entity->hasDsData = state.hasDsData;
        entity->plotFlags = state.plotFlags;
        entity->ltFlags = state.ltFlags;
        entity->materialFlag = state.materialFlag;
        entity->shadowFlag = state.shadowFlag;
        entity->hasFullVisualStyle = state.hasFullVisualStyle;
        entity->hasFaceVisualStyle = state.hasFaceVisualStyle;
        entity->hasEdgeVisualStyle = state.hasEdgeVisualStyle;
        entity->hasAcDbColorH = state.hasAcDbColorH;
        entity->acDbColorHandle = state.acDbColorHandle;
        entity->lTypeH = state.lTypeH;
        entity->layerH = state.layerH;
        entity->nextEntLink = state.nextEntLink;
        entity->prevEntLink = state.prevEntLink;
        entity->ownerHandle = state.ownerHandle;
        entity->xDictFlag = state.xDictFlag;
        entity->numReactors = state.numReactors;
        entity->objSize = state.objSize;
        entity->dwgDataEndBit = state.dwgDataEndBit;
        entity->oType = state.oType;
        entity->dwgEedAppIdWriteRefs.swap(state.eedAppIdRefs);
        entity->dwgEedLayerWriteRefs.swap(state.eedLayerRefs);
        entity->dwgEedCodePage = state.eedCodePage;

        if (state.hasInsertState) {
            auto* insert = dynamic_cast<DRW_Insert*>(entity);
            if (insert != nullptr) {
                insert->blockRecH = state.insertBlockRecordHandle;
                insert->seqendH = state.insertSeqEndHandle;
                insert->attribHandles.swap(state.insertAttributeHandles);
            }
        }
    }
    m_pendingTableCallerWriteStates.clear();
}

void dwgRW::restoreTableWriteStates(
    const std::vector<DwgTableWriteState>& states) {
    for (auto it = states.crbegin(); it != states.crend(); ++it)
        restoreTableWriteState(*it);
}

void dwgRW::rememberCallerMutations(
    const std::vector<DwgEntityWriteState>& states) {
    if (states.empty() || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return;
    auto& mutations = m_dwgWriteTransactions.back()->entityMutations;
    mutations.insert(mutations.end(), states.cbegin(), states.cend());
}

void dwgRW::rememberCallerMutation(const DwgTableWriteState& state) {
    if (state.entry == nullptr || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return;
    m_dwgWriteTransactions.back()->tableMutations.push_back(state);
}

void dwgRW::forgetCallerMutations(
    const std::vector<DwgEntityWriteState>& states) {
    if (states.empty() || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return;
    auto& mutations = m_dwgWriteTransactions.back()->entityMutations;
    for (auto state = states.crbegin(); state != states.crend(); ++state) {
        const auto it = std::find_if(
            mutations.rbegin(), mutations.rend(),
            [&state](const DwgEntityWriteState& candidate) {
                return candidate.entity == state->entity;
            });
        if (it != mutations.rend())
            mutations.erase(std::next(it).base());
    }
}

void dwgRW::resetWriteSkipCounters() {
    m_writeSkipCounters = {};
    m_requiredWriteFailure = false;
    m_successfulEntityWrites = 0;
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    m_dwgWriteTransactions.clear();
    m_pendingTableGraphValidation.clear();
    m_pendingTableCallerWriteStates.clear();
}

std::uint32_t dwgRW::allocNextHandle() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return writer != nullptr ? writer->allocNextHandle() : 0;
}

bool dwgRW::getEmittedDwgTableRecordHandles(
    std::vector<std::uint32_t>& handles) const {
    handles.clear();
    return writer != nullptr
        && writer->getEmittedDwgTableRecordHandles(handles);
}

bool dwgRW::getEmittedDwgTableControlHandles(
    std::vector<std::uint32_t>& handles) const {
    handles.clear();
    return writer != nullptr
        && writer->getEmittedDwgTableControlHandles(handles);
}

bool dwgRW::registerDwgNamedObjectDictionaryEntry(
    const std::string& name, std::uint32_t childHandle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool accepted = writer != nullptr
        && writer->registerDwgNamedObjectDictionaryEntry(name, childHandle);
    if (!accepted)
        markDwgWriteFailure();
    return accepted;
}

bool dwgRW::registerDwgGroupDictionaryEntry(
    const std::string& name, std::uint32_t groupHandle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool accepted = writer != nullptr
        && writer->registerDwgGroupDictionaryEntry(name, groupHandle);
    if (!accepted)
        markDwgWriteFailure();
    return accepted;
}

bool dwgRW::getEmittedDwgNamedObjectDictionaryEntries(
    std::vector<DRW::DwgNamedObjectDictionaryEntry>& entries) const {
    entries.clear();
    return writer != nullptr
        && writer->getEmittedDwgNamedObjectDictionaryEntries(entries);
}

bool dwgRW::getEmittedDwgBlockWriteResult(
    DRW::DwgBlockWriteResult& result) const {
    result = {};
    return writer != nullptr
        && writer->getEmittedDwgBlockWriteResult(result);
}

bool dwgRW::getLastDwgObjectHandleOccurrences(
    std::vector<DRW::DwgObjectHandleOccurrence>& occurrences) const {
    occurrences.clear();
    if (m_lastDwgObjectFrameValid) {
        occurrences = m_lastDwgObjectFrame.occurrences;
        return true;
    }
    return writer != nullptr
        && writer->getLastDwgObjectHandleOccurrences(occurrences);
}

bool dwgRW::getLastDwgObjectFrame(
    DRW::DwgObjectFrameReceipt& frame) const {
    frame = {};
    if (m_lastDwgObjectFrameValid) {
        frame = m_lastDwgObjectFrame;
        return true;
    }
    return writer != nullptr && writer->getLastDwgObjectFrame(frame);
}

bool dwgRW::getLastDwgCompoundEntityWriteReceipt(
    DRW::DwgCompoundEntityWriteReceipt& receipt) const {
    receipt = {};
    if (!m_lastDwgCompoundEntityWriteReceipt.valid)
        return false;
    receipt = m_lastDwgCompoundEntityWriteReceipt;
    return true;
}

bool dwgRW::setDwgObjectFrameProvenance(
    std::uint16_t classNumber, std::uint16_t writerOperation,
    std::uint64_t admissionToken) {
    if (writer == nullptr)
        return false;
    writer->setDwgObjectFrameProvenance(
        classNumber, writerOperation, admissionToken);
    return true;
}

std::uint16_t dwgRW::getDwgTypedClassNumber(
    const char* className, const char* recordName,
    std::uint16_t fallback) const {
    if (writer == nullptr || className == nullptr || recordName == nullptr)
        return fallback;
    return writer->typedDwgClassNum(className, recordName, fallback);
}

bool dwgRW::getDwgClassInstanceClass(
    std::uint32_t handle, std::uint16_t& classNumber) const {
    classNumber = 0;
    return writer != nullptr
        && writer->getDwgClassInstanceClass(handle, classNumber);
}

bool dwgRW::hasDwgClassDefinition(std::uint16_t classNumber) const {
    return writer != nullptr && writer->hasDwgClassDefinition(classNumber);
}

void dwgRW::clearDwgObjectFrameProvenance() {
    if (writer != nullptr)
        writer->clearDwgObjectFrameProvenance();
}

bool dwgRW::rollbackLastDwgObjectWrite(bool restoreCallerState) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || !m_lastWriteTransaction)
        return false;

    const auto& transaction = *m_lastWriteTransaction;
    if (transaction.entityFrameBatchRollback) {
        if (!transaction.entityFrameBatchRollback())
            return false;
    } else if (transaction.usesWriterEntityRollback) {
        if (!writer->rollbackLastEntityWrite())
            return false;
    } else {
        writer->rollbackCompoundWrite(transaction.checkpoint);
    }
    if (restoreCallerState)
        restoreEntityWriteStates(transaction.entityMutations);
    if (transaction.pendingTableGraphCount <= m_pendingTableGraphValidation.size())
        m_pendingTableGraphValidation.resize(transaction.pendingTableGraphCount);
    forgetCallerMutations(transaction.entityMutations);
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    if (m_successfulEntityWrites != 0)
        --m_successfulEntityWrites;
    return true;
}

std::uint64_t dwgRW::beginDwgWriteTransaction(bool suppressFailureCounters,
                                              bool trackCallerMutations,
                                              bool includeAdmissionState) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || m_nextDwgWriteTransaction == 0)
        return 0;

    const std::uint64_t token = m_nextDwgWriteTransaction++;
    auto transaction = std::make_unique<DwgWriteTransaction>();
    transaction->checkpoint = includeAdmissionState
        ? writer->checkpointPublicTransaction()
        : writer->checkpointCompoundWrite();
    transaction->token = token;
    transaction->successfulEntityWrites = m_successfulEntityWrites;
    transaction->pendingTableGraphCount = m_pendingTableGraphValidation.size();
    if (const auto* native = dynamic_cast<const dwgWriter15*>(writer.get())) {
        transaction->rejectedDwgHandleCount = native->rejectedDwgHandleCount();
        transaction->rejectedDwgHandleOverflow = native->rejectedDwgHandleOverflow();
    }
    transaction->writeSkipCounters = m_writeSkipCounters;
    transaction->requiredWriteFailure = m_requiredWriteFailure;
    transaction->suppressFailureCounters = suppressFailureCounters;
    transaction->trackCallerMutations = trackCallerMutations;
    m_dwgWriteTransactions.push_back(std::move(transaction));

    // An explicit scope supersedes any implicit last-write scope. The
    // transaction stack owns the rollback boundary while it is active.
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    return token;
}

bool dwgRW::commitDwgWriteTransaction(std::uint64_t token) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (token == 0 || m_dwgWriteTransactions.empty()
        || m_dwgWriteTransactions.back()->token != token)
        return false;

    auto transaction = std::move(m_dwgWriteTransactions.back());
    m_dwgWriteTransactions.pop_back();
    if (!m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations) {
        auto& parent = *m_dwgWriteTransactions.back();
        parent.entityMutations.insert(parent.entityMutations.end(),
                                      transaction->entityMutations.cbegin(),
                                      transaction->entityMutations.cend());
        parent.tableMutations.insert(parent.tableMutations.end(),
                                     transaction->tableMutations.cbegin(),
                                     transaction->tableMutations.cend());
    }
    m_lastWriteTransaction.reset();
    return true;
}

bool dwgRW::rollbackDwgWriteTransaction(std::uint64_t token) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (token == 0 || m_dwgWriteTransactions.empty()
        || m_dwgWriteTransactions.back()->token != token)
        return false;

    const DwgWriteTransaction& transaction = *m_dwgWriteTransactions.back();
    const std::size_t successfulEntityWrites =
        transaction.successfulEntityWrites;
    const WriteSkipCounters writeSkipCounters = transaction.writeSkipCounters;
    const bool requiredWriteFailure = transaction.requiredWriteFailure;
    const bool suppressFailureCounters = transaction.suppressFailureCounters;
    const bool trackCallerMutations = transaction.trackCallerMutations;
    const std::size_t pendingTableGraphCount = transaction.pendingTableGraphCount;
    const std::size_t rejectedDwgHandleCount = transaction.rejectedDwgHandleCount;
    const bool rejectedDwgHandleOverflow = transaction.rejectedDwgHandleOverflow;
    const auto entityMutations = transaction.entityMutations;
    const auto tableMutations = transaction.tableMutations;
    writer->rollbackCompoundWrite(transaction.checkpoint);
    if (auto* native = dynamic_cast<dwgWriter15*>(writer.get()))
        native->restoreRejectedDwgHandles(rejectedDwgHandleCount,
                                           rejectedDwgHandleOverflow);
    if (pendingTableGraphCount <= m_pendingTableGraphValidation.size())
        m_pendingTableGraphValidation.resize(pendingTableGraphCount);
    m_dwgWriteTransactions.pop_back();
    m_lastWriteTransaction.reset();
    if (suppressFailureCounters)
        m_writeSkipCounters = writeSkipCounters;
    m_requiredWriteFailure = requiredWriteFailure;
    m_successfulEntityWrites = successfulEntityWrites;
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    if (trackCallerMutations) {
        restoreTableWriteStates(tableMutations);
        restoreEntityWriteStates(entityMutations);
    }
    return true;
}

bool dwgRW::recordWriteResult(WriteSkipKind kind, bool ok,
                              bool knownObjectFailure) {
    if (ok)
        return true;

    // The bounded legacy chain cannot tolerate skipped callbacks, including
    // malformed compounds rejected before they reach encodeEntity().
    const auto* native = dynamic_cast<const dwgWriter15*>(writer.get());
    if (native != nullptr && native->legacyModelChainActive())
        markDwgWriteFailure();
    // A failed public write without captured identity may have targeted a
    // TABLE extension handle before the common frame boundary. Keep that
    // profile fail-closed while preserving ordinary soft-failure behavior.
    if (!knownObjectFailure) {
        if (auto* mutableNative = dynamic_cast<dwgWriter15*>(writer.get()))
            mutableNative->recordUntrackedDwgObjectFailure();
    }

    switch (kind) {
    case WriteSkipKind::Entity:
        ++m_writeSkipCounters.entityWrites;
        break;
    case WriteSkipKind::TableRecord:
        ++m_writeSkipCounters.tableRecordWrites;
        break;
    case WriteSkipKind::Object:
        ++m_writeSkipCounters.objectWrites;
        break;
    case WriteSkipKind::ClassRegistration:
        ++m_writeSkipCounters.classRegistrations;
        break;
    case WriteSkipKind::RawObject:
        ++m_writeSkipCounters.rawObjectWrites;
        break;
    case WriteSkipKind::RawSection:
        ++m_writeSkipCounters.rawSectionWrites;
        break;
    case WriteSkipKind::BlockDefinition:
        ++m_writeSkipCounters.blockDefinitions;
        break;
    }
    return false;
}

bool dwgRW::writeObjectTransaction(
    WriteSkipKind kind, const std::function<bool()>& write,
    bool allowIdempotentNoFrame) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return writeObjectTransaction(
        kind, nullptr, write, allowIdempotentNoFrame);
}

bool dwgRW::writeObjectTransaction(
    WriteSkipKind kind, DRW_TableEntry *mutationTarget,
    const std::function<bool()>& write, bool allowIdempotentNoFrame) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || !write)
        return recordWriteResult(kind, false);

    // A direct OBJECT call starts a new implicit scope. Do not leave an
    // earlier entity checkpoint armed for rollback after this object.
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    const auto checkpoint = writer->checkpointCompoundWrite();
    const std::vector<DwgTableWriteState> mutations = mutationTarget != nullptr
        ? std::vector<DwgTableWriteState>{captureTableWriteState(mutationTarget)}
        : std::vector<DwgTableWriteState>{};
    DRW::DwgObjectFrameReceipt frame;
    const bool wrote = write();
    const bool hasFrame = wrote && writer->getLastDwgObjectFrame(frame);
    const std::size_t outputSize = writer->buffer().size();
    // Receipts describe the most recently committed frame, so a no-op may
    // leave an older receipt available. Ordinary OBJECT writes must append
    // bytes and publish a new generation in this transaction; the only
    // current idempotent no-frame writer is MLINESTYLE's duplicate-name path.
    const bool emittedFrame = hasFrame && frame.valid
        && frame.generation != 0
        && frame.generation != checkpoint.lastDwgObjectFrameGeneration
        && outputSize > checkpoint.bufferSize;
    const bool acceptedNoFrame = allowIdempotentNoFrame && wrote
        && outputSize == checkpoint.bufferSize;
    const bool ok = emittedFrame || acceptedNoFrame;
    if (!ok) {
        writer->rollbackCompoundWrite(checkpoint);
        restoreTableWriteStates(mutations);
    } else if (!mutations.empty()) {
        rememberCallerMutation(mutations.front());
    }
    return recordWriteResult(kind, ok);
}

bool dwgRW::writeFixedObjectFrameTransaction(
    WriteSkipKind kind, dwgWriter15 *objectWriter,
    const DRW_TableEntry *object, DRW_TableEntry *mutationTarget,
    const std::function<bool()>& write) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (objectWriter == nullptr || object == nullptr || !write)
        return recordWriteResult(kind, false);

    // Fixed, single-frame OBJECTs have no deferred object/GROUP/style ledger
    // effects. For a registered custom-class handle, retain only its small
    // class-instance ledger state rather than cloning the document-wide maps.
    const dwgWriter::DwgClassInstanceCheckpoint classCheckpoint =
        objectWriter->checkpointDwgClassInstance(object->handle);
    if (object->handle != 0
        && objectWriter->m_dwgClassInstanceHandleOwners.find(object->handle)
               != objectWriter->m_dwgClassInstanceHandleOwners.end()
        && !classCheckpoint.valid) {
        return mutationTarget != nullptr
            ? writeObjectTransaction(kind, mutationTarget, write)
            : writeObjectTransaction(kind, write);
    }

    // A direct OBJECT call starts a new implicit scope. Do not leave an
    // earlier entity checkpoint armed for rollback after this object.
    m_lastWriteTransaction.reset();
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    const DwgTableWriteState mutation = mutationTarget != nullptr
        ? captureTableWriteState(mutationTarget)
        : DwgTableWriteState{};
    const dwgWriter15::EntityFrameCheckpoint checkpoint =
        objectWriter->checkpointEntityFrame();
    DRW::DwgObjectFrameReceipt frame;
    const bool wrote = write();
    if (wrote && g_throwNextFixedObjectAfterFrameForTest) {
        g_throwNextFixedObjectAfterFrameForTest = false;
        throw std::bad_alloc();
    }
    const bool hasFrame = wrote
        && objectWriter->getLastDwgObjectFrame(frame);
    const bool ok = hasFrame && frame.valid
        && frame.generation != 0
        && frame.generation != checkpoint.lastDwgObjectFrameGeneration
        && objectWriter->buffer().size() > checkpoint.bufferSize;
    if (!ok) {
        objectWriter->rollbackEntityFrame(checkpoint, true);
        if (object->handle != 0u && object->handle != DRW::NoHandle)
            objectWriter->recordRejectedDwgHandle(object->handle);
        else
            objectWriter->recordUntrackedDwgObjectFailure();
        objectWriter->rollbackDwgClassInstance(classCheckpoint);
        if (mutationTarget != nullptr)
            restoreTableWriteState(mutation);
    } else if (mutationTarget != nullptr) {
        rememberCallerMutation(mutation);
    }
    return recordWriteResult(kind, ok, true);
}

bool dwgRW::encodeEntityForWrite(DRW_Entity *ent,
                                 DRW_Entity *mutationTarget) {
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);

    // The legacy MTEXT column carrier is intentionally not serializable yet.
    // Latch the whole operation even if a consumer ignores an entity-write
    // failure; this also covers inherited point/line/text entry points.
    if (dynamic_cast<const DRW_MTextLegacyColumns*>(ent) != nullptr) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // SOLID/TRACE encode only one elevation. A rejected mismatch must not
    // disappear from the document when a legacy callback ignores false.
    if ((typeid(*ent) == typeid(DRW_Trace) || typeid(*ent) == typeid(DRW_Solid))
        && !drwHasDwgSingleElevation(static_cast<const DRW_Trace&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // 3DFACE stores its four edge-visibility flags in a bounded BS field.
    // Keep this in the DWG route as well as the DXF writer: the encoder's
    // unsigned narrowing cast must not turn invalid caller values into a
    // different, apparently valid edge mask.
    if (typeid(*ent) == typeid(DRW_3Dface)) {
        const int flags = static_cast<const DRW_3Dface*>(ent)->invisibleflag;
        if (flags < DRW_3Dface::NoEdge || flags > DRW_3Dface::AllEdges) {
            markDwgWriteFailure();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
    }

    // TEXT's active alignment point shares the encoded elevation.  Preserve
    // custom subclass codecs while latching refusal for the built-in codec,
    // including calls through the inherited point and line facade entries.
    if (typeid(*ent) == typeid(DRW_Text)
        && !drwHasDwgTextAlignmentElevation(static_cast<const DRW_Text&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // The same built-in HATCH codec can be reached through writeHatch or
    // the inherited writePoint route. Do not let an ignored failed write
    // silently omit a pattern whose angle cannot be represented.
    if (typeid(*ent) == typeid(DRW_Hatch)
        && !drwHasEncodableDwgHatchPatternAngles(static_cast<const DRW_Hatch&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    // VIEWPORT has a separate virtual codec, also reachable via writePoint.
    // Preserve custom derived codecs while latching the built-in refusal.
    if (version > DRW::AC1014 && typeid(*ent) == typeid(DRW_Viewport)
        && !drwHasEncodableDwgViewportAngles(static_cast<const DRW_Viewport&>(*ent))) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    if (mutationTarget == nullptr)
        mutationTarget = ent;
    std::vector<DwgEntityWriteState> mutations {
        captureEntityWriteState(mutationTarget)
    };
    auto* native = dynamic_cast<dwgWriter15*>(writer.get());
    const bool legacyBlock = native != nullptr && native->legacyBlockContentWriting();
    dwgWriter::CompoundWriteCheckpoint legacyCheckpoint;
    if (legacyBlock) legacyCheckpoint = writer->checkpointCompoundWrite();
    const bool tracksMutations = legacyBlock && !m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations;
    const std::size_t originalMutationCount = tracksMutations
        ? m_dwgWriteTransactions.back()->entityMutations.size() : 0u;
    const auto undoLegacyException = [&]() noexcept {
        try { writer->rollbackCompoundWrite(legacyCheckpoint); }
        catch (...) { writer->markObjectWriteFailure(); }
        for (auto it = mutations.rbegin(); it != mutations.rend(); ++it) {
            auto appRefs = std::move(it->eedAppIdRefs);
            auto layerRefs = std::move(it->eedLayerRefs);
            try { restoreEntityWriteState(*it); }
            catch (...) { writer->markObjectWriteFailure(); }
            if (it->entity != nullptr) {
                it->entity->dwgEedAppIdWriteRefs.swap(appRefs);
                it->entity->dwgEedLayerWriteRefs.swap(layerRefs);
            }
        }
        if (tracksMutations && !m_dwgWriteTransactions.empty()) {
            auto& tracked = m_dwgWriteTransactions.back()->entityMutations;
            if (tracked.size() >= originalMutationCount) tracked.resize(originalMutationCount);
        }
        m_lastWriteTransaction.reset();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        m_lastSuccessfulEntityHandle = 0;
        markDwgWriteFailure();
    };
    struct LegacyBlockExceptionGuard {
        const decltype(undoLegacyException)& undo; bool enabled; int depth;
        ~LegacyBlockExceptionGuard() noexcept {
            if (enabled && std::uncaught_exceptions() > depth) undo();
        }
    } exceptionGuard{undoLegacyException, legacyBlock, std::uncaught_exceptions()};
    const bool usesWriterEntityRollback =
        writer->supportsLastEntityWriteRollback();
    dwgWriter::CompoundWriteCheckpoint checkpoint;
    if (!usesWriterEntityRollback)
        checkpoint = writer->checkpointCompoundWrite();
    if (!writer->encodeEntity(ent)) {
        // Writers advertising retained entity rollback own the atomic frame
        // contract. Unknown/custom writers keep the facade's full fallback.
        if (!usesWriterEntityRollback)
            writer->rollbackCompoundWrite(checkpoint);
        restoreEntityWriteStates(mutations);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    if (legacyBlock && g_throwNextLegacyBlockEntityForTest) {
        g_throwNextLegacyBlockEntityForTest = false;
        throw std::bad_alloc();
    }

    if (!writer->getLastDwgObjectFrame(m_lastDwgObjectFrame)) {
        if (usesWriterEntityRollback)
            writer->rollbackLastEntityWrite();
        else
            writer->rollbackCompoundWrite(checkpoint);
        restoreEntityWriteStates(mutations);
        writer->markObjectWriteFailure();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    if (m_failAfterFirstBlockOwnedEntityForTest) {
        m_failAfterFirstBlockOwnedEntityForTest = false;
        if (usesWriterEntityRollback)
            writer->rollbackLastEntityWrite();
        else
            writer->rollbackCompoundWrite(checkpoint);
        restoreEntityWriteStates(mutations);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    auto transaction = std::make_unique<DwgWriteTransaction>();
    transaction->usesWriterEntityRollback = usesWriterEntityRollback;
    transaction->pendingTableGraphCount = m_pendingTableGraphValidation.size();
    if (!usesWriterEntityRollback)
        transaction->checkpoint = std::move(checkpoint);
    transaction->entityMutations = mutations;
    rememberCallerMutations(mutations);
    if (legacyBlock && g_throwNextLegacyBlockEntityLateForTest) {
        g_throwNextLegacyBlockEntityLateForTest = false;
        throw std::bad_alloc();
    }
    m_lastWriteTransaction = std::move(transaction);
    m_lastDwgObjectFrameValid = true;
    ++m_successfulEntityWrites;
    m_lastSuccessfulEntityHandle = ent->handle;
    return recordWriteResult(WriteSkipKind::Entity, true);
}

bool dwgRW::write(DRW_Interface *interface_, DRW::Version ver, bool bin) {
    WholeOperationScope operation(*this);
    if (!operation.admitted())
        return false;
    try {
    // The 'bin' parameter is accepted only for signature symmetry with
    // dxfRW::write — DWG is always binary on disk.
    (void)bin;
    beginOperationDiagnostic(DRW::OperationKind::Write);
    const auto eedLayerByteOrder = m_dwgWriteEedLayerByteOrder;
    resetWriteSkipCounters();
    struct TableCallerStateRollback final {
        std::function<void()> rollback;
        bool committed {false};
        ~TableCallerStateRollback() noexcept {
            if (!committed && rollback) {
                try {
                    rollback();
                } catch (...) {
                    // The stored states are bounded to TABLE common/handle
                    // fields; a rollback allocation failure must not escape
                    // while unwinding a failed file operation.
                }
            }
        }
    } tableCallerStateRollback{
        [this] {
            restoreTableCallerWriteStatesNoAlloc();
        }};
    if (ver != DRW::AC1015 && ver != DRW::AC1018 && ver != DRW::AC1021 &&
        ver != DRW::AC1024 && ver != DRW::AC1027 &&
        ver != DRW::AC1032) {
        error = DRW::BAD_VERSION;
        recordOperationDiagnosticForError(error);
        return false;
    }
    if (eedLayerByteOrder == DRW::DwgEedLayerByteOrder::BigEndian && ver != DRW::AC1015) {
        error = DRW::BAD_VERSION;
        recordOperationDiagnostic(DRW::OperationPhase::Argument,
            DRW::OperationCause::UnsupportedVersion, "dwg-eed-layer-byte-order",
            "big-endian EED layer output is currently supported only for R2000");
        return false;
    }
    if (interface_ == nullptr) {
        error = DRW::BAD_UNKNOWN;
        recordOperationDiagnosticForError(error);
        return false;
    }
    if (m_handleReservationFailed) {
        error = DRW::BAD_OPEN;
        recordOperationDiagnostic(
            DRW::OperationPhase::Argument,
            DRW::OperationCause::ResourceLimit,
            "handle-reservation", "a reserved DWG handle could not be allocated");
        return false;
    }
    iface = interface_;
    version = ver;
    error = DRW::BAD_NONE;

    DwgDxfOutputTransaction output(fileName, std::ios::binary);
    if (!output.open()) {
        error = DRW::BAD_OPEN;
        recordOperationDiagnosticForError(error);
        return false;
    }
    std::ofstream& filestr = output.stream();

    // Let the caller populate the header vars first.  Mirror of
    // dxfRW::write handles publication after the shared write path.  The iface is allowed to
    // ignore the callback — in that case `header` keeps its default
    // (empty) state and the encoder emits per-var defaults.
    iface->writeHeader(header);
    if (m_requiredWriteFailure) {
        error = DRW::BAD_OPEN;
        recordOperationDiagnostic(
            DRW::OperationPhase::Callback, DRW::OperationCause::WriteFailure,
            "header-callback-failure", "the header callback rejected DWG output");
        return false;
    }

    if (ver == DRW::AC1032)
        writer = std::make_unique<dwgWriter32>(&filestr, &header);
    else if (ver == DRW::AC1027)
        writer = std::make_unique<dwgWriter27>(&filestr, &header);
    else if (ver == DRW::AC1024)
        writer = std::make_unique<dwgWriter24>(&filestr, &header);
    else if (ver == DRW::AC1021)
        writer = std::make_unique<dwgWriter21>(&filestr, &header);
    else if (ver == DRW::AC1018)
        writer = std::make_unique<dwgWriter18>(&filestr, &header);
    else
        writer = std::make_unique<dwgWriter15>(&filestr, &header);

    writer->setEedLayerByteOrder(eedLayerByteOrder);

    // Seed caller-reserved handles into the writer's HandleAllocator BEFORE
    // any defineBlock()/next() mint (writeBlocks runs below).  Without this a
    // block-record handle minted from 0x30 can collide with a fixed-type
    // OBJECT's preserved low handle → duplicate object-map entry →
    // writeDwgHandles() fails → BAD_OPEN aborts the whole save. (P3 #1)
    for (std::uint32_t h : m_reservedHandles)
        writer->reserveHandle(h);

    iface->writeDwgClasses();
    // Plan legacy entity neighbors before any graph allocates output handles.
    auto* legacyChainProvider = dynamic_cast<DRW_DwgLegacyModelChainProvider*>(iface);
    auto* legacyPolylineProvider = dynamic_cast<DRW_DwgLegacyPolylineChainProvider*>(iface);
    auto* legacyInsertProvider = dynamic_cast<DRW_DwgLegacyInsertChainProvider*>(iface);
    auto* legacyBlockProvider = dynamic_cast<DRW_DwgLegacyBlockContentProvider*>(iface);
    if (!m_requiredWriteFailure && (legacyPolylineProvider || legacyInsertProvider) && !legacyChainProvider)
        markDwgWriteFailure();
    if (!m_requiredWriteFailure && legacyBlockProvider && (!legacyChainProvider || !legacyInsertProvider))
        markDwgWriteFailure();
    if (!m_requiredWriteFailure && legacyChainProvider) {
        auto* native = dynamic_cast<dwgWriter15*>(writer.get());
        const auto polylines = legacyPolylineProvider
            ? legacyPolylineProvider->dwgLegacyPolylineChains()
            : std::vector<DRW_DwgLegacyPolylineChain>{};
        const auto block = legacyInsertProvider
            ? legacyInsertProvider->dwgLegacyEmptyBlock() : DRW_DwgLegacyEmptyBlock{};
        const auto inserts = legacyInsertProvider
            ? legacyInsertProvider->dwgLegacyInsertChains() : std::vector<DRW_DwgLegacyInsertChain>{};
        const auto blockContent = legacyBlockProvider
            ? legacyBlockProvider->dwgLegacyBlockContent() : std::vector<DRW_DwgLegacyModelChainEntry>{};
        if (legacyBlockProvider && blockContent.empty()) markDwgWriteFailure();
        if (native == nullptr || !native->stageLegacyModelChain(
                legacyChainProvider->dwgLegacyModelChain(), polylines, block, inserts, blockContent))
            markDwgWriteFailure();
    }

    // A separate provider interface makes synthesis explicit and preserves
    // existing consumers' class/NOD registration timing and default output.
    auto* plotStyleProvider =
        dynamic_cast<DRW_DwgDefaultPlotStyleProvider*>(iface);
    if (!m_requiredWriteFailure && plotStyleProvider
        && plotStyleProvider->wantsDwgDefaultPlotStyleGraph()) {
        auto* native = dynamic_cast<dwgWriter15*>(writer.get());
        std::uint32_t dictionary = 0, placeholder = 0;
        if (native == nullptr || !native->stageDefaultDwgPlotStyleGraph()
            || !native->defaultDwgPlotStyleGraphHandles(dictionary, placeholder)) {
            markDwgWriteFailure();
        } else {
            plotStyleProvider->dwgDefaultPlotStyleGraphPlanned(dictionary, placeholder);
        }
    }

    auto* materialProvider = dynamic_cast<DRW_DwgDefaultMaterialProvider*>(iface);
    if (!m_requiredWriteFailure && materialProvider
        && materialProvider->wantsDwgDefaultMaterialGraph()) {
        auto* native = dynamic_cast<dwgWriter15*>(writer.get());
        if (native == nullptr || !native->stageDefaultDwgMaterialGraph()) {
            markDwgWriteFailure();
        } else {
            const auto& h = native->defaultDwgMaterialGraphHandles();
            if (!materialProvider->dwgDefaultMaterialOpaqueReferencesAbsent(
                    h[0], h[1], h[2], h[3]))
                markDwgWriteFailure();
            else
                materialProvider->dwgDefaultMaterialGraphPlanned(h[0], h[1], h[2], h[3]);
        }
    }

    // Section emit order (mirror of dxfRW::write).  Per-section helpers
    // emit framing; the iface callbacks drive caller-side enumeration
    // of entities/blocks/objects into the object stream between
    // writeDwgObjects (control objects + table records) and
    // writeDwgHandles (object map).
    const auto recordEmitStageFailure = [this](const char* code,
                                                const char* message) {
        if (!m_lastDiagnostic.failed())
            recordOperationDiagnostic(
                DRW::OperationPhase::Emit, DRW::OperationCause::WriteFailure,
                code, message);
    };
    bool ok = true;
    if (m_requiredWriteFailure) {
        ok = false;
        recordEmitStageFailure(
            "dwg-required-callback",
            "a required DWG write callback failed before section emission");
    }
    if (ok && !writer->prepareDwgClassManifest()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-class-manifest",
            "DWG class manifest preparation failed");
    }
    if (ok && !writer->writeFileHeaderStub()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-file-header",
            "DWG file header generation failed");
    }
    if (ok && (ver == DRW::AC1021 || ver == DRW::AC1024 || ver == DRW::AC1027)
        && dynamic_cast<DRW_DwgCanonicalLayerProvider*>(iface) != nullptr) {
        auto* canonicalWriter = dynamic_cast<dwgWriter15*>(writer.get());
        if (canonicalWriter == nullptr || !canonicalWriter->freezeCanonicalLayerNameMode()) {
            ok = false;
            recordEmitStageFailure("dwg-layer-name-mode", "DWG layer name mode could not be frozen");
        }
    }
    if (ok && !writer->writeDwgHeader()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-header",
            "DWG HEADER section generation failed");
    }
    if (ok && !writer->writeDwgClasses()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-classes",
            "DWG CLASSES section generation failed");
    }
    if (ok)
        writer->freezeDwgClasses();
    if (ok) {
        // Collect user-defined table records before emitting the objects
        // section.  Each iface callback calls back into dwgRW::add*() which
        // forwards to the writer's pending lists.  Order matters: LTypes
        // before Layers so ltype→handle resolution works in emitLayerRecord.
        iface->writeLTypes();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeLayers();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeTextstyles();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeViews();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeUCSs();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeVports();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeDimstyles();
        if (m_requiredWriteFailure)
            ok = false;
        ok = ok && writer->collectPendingTableEedAppIds();
        if (ok)
            iface->collectDwgAppIds();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            iface->writeAppId();
        if (m_requiredWriteFailure)
            ok = false;
        if (ok)
            ok = writer->writeDwgObjects();
    }
    if (!ok)
        recordEmitStageFailure(
            "dwg-table-emission",
            "DWG table and control-object emission failed");
    if (ok) {
        // Caller-driven object-stream content. writeBlocks fires first so the
        // caller can define and populate user blocks. The object callback
        // must also run before BLOCK_RECORD objects are emitted: raw entity
        // replay records its handle in the owning block list.
        iface->writeBlocks();
        ok = !m_requiredWriteFailure;
        if (!ok)
            recordEmitStageFailure(
                "dwg-block-callback",
                "DWG block callback reported a required write failure");
        if (ok)
            iface->writeEntities();
        ok = ok && !m_requiredWriteFailure;
        if (!ok)
            recordEmitStageFailure(
                "dwg-entity-callback",
                "DWG entity callback reported a required write failure");
        if (ok)
            iface->writeObjects();
        ok = ok && !m_requiredWriteFailure;
        if (!ok)
            recordEmitStageFailure(
                "dwg-object-callback",
                "DWG object callback reported a required write failure");
        if (ok && !writer->completeDeferredDwgObjects()) {
            ok = false;
            recordEmitStageFailure(
                "dwg-deferred-objects",
                "DWG deferred object graph completion failed");
        }
        if (ok && !m_pendingTableGraphValidation.empty()) {
            const auto* native = dynamic_cast<const dwgWriter15*>(writer.get());
            const bool tableGraphsClosed = native != nullptr
                && std::all_of(
                    m_pendingTableGraphValidation.cbegin(),
                    m_pendingTableGraphValidation.cend(),
                    [native](const DRW_Table& table) {
                        return native->hasClosedAc1018TableBlockGraph(table);
                    });
            if (!tableGraphsClosed) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-table-graph-closure",
                    "TABLE output is missing its closed *T block or TABLESTYLE dictionary graph");
            }
        }
        if (ok) {
            const bool filterFinalized = iface->finalizeDwgWrite();
            if (!filterFinalized || m_requiredWriteFailure) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-filter-finalize",
                    "DWG adapter finalization rejected the write");
            }
            DwgClassInstanceCountFailure classCountFailure;
            if (ok && !writer->validateDwgClassInstanceCounts(
                          &classCountFailure)) {
                ok = false;
                char detail[192]{};
                switch (classCountFailure.kind) {
                case DwgClassInstanceCountFailure::Kind::RawInstanceHandlesPending:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG raw class %u instance handle 0x%X was not consumed",
                        static_cast<unsigned>(classCountFailure.classNum),
                        static_cast<unsigned>(classCountFailure.handle));
                    break;
                case DwgClassInstanceCountFailure::Kind::MissingClassDefinition:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG class %u handle 0x%X has no enabled definition",
                        static_cast<unsigned>(classCountFailure.classNum),
                        static_cast<unsigned>(classCountFailure.handle));
                    break;
                case DwgClassInstanceCountFailure::Kind::UnemittedRegisteredHandle:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG class %u handle 0x%X was registered but not emitted",
                        static_cast<unsigned>(classCountFailure.classNum),
                        static_cast<unsigned>(classCountFailure.handle));
                    break;
                case DwgClassInstanceCountFailure::Kind::DeclaredCountMismatch:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG class %u declares %d instances but emitted %u",
                        static_cast<unsigned>(classCountFailure.classNum),
                        classCountFailure.declaredCount,
                        static_cast<unsigned>(classCountFailure.emittedCount));
                    break;
                case DwgClassInstanceCountFailure::Kind::None:
                    std::snprintf(
                        detail, sizeof(detail),
                        "DWG registered class instance counts are inconsistent");
                    break;
                }
                recordEmitStageFailure("dwg-class-counts", detail);
            }
            if (ok && !writer->validateDwgClassInstanceFrames()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-class-frames",
                    "DWG registered class instance frames are inconsistent");
            }
            if (ok && writer->hasEntityEedWriteFailure()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-entity-eed",
                    "DWG entity extended data could not be emitted");
            }
            if (ok && writer->hasObjectEedWriteFailure()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-object-eed",
                    "DWG object extended data could not be emitted");
            }
            if (ok && !writer->emitDeferredBlockControl()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-block-control",
                    "DWG deferred block control could not be emitted");
            }
        }
        if (ok) {
            const bool structureFinalized = iface->finalizeDwgWriteStructure();
            if (!structureFinalized || m_requiredWriteFailure) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-structure-finalize",
                    "DWG adapter structure finalization rejected the write");
            }
            if (ok && !writer->validateDwgNamedObjectDictionaryEntries()) {
                ok = false;
                recordEmitStageFailure(
                    "dwg-nod-entries",
                    "DWG named-object dictionary entries are inconsistent");
            }
        }
    }
    if (!ok)
        recordEmitStageFailure(
            "dwg-content-emission",
            "DWG block, entity, or object emission failed");
    if (ok && !writer->finalizeHeaderHandseed()) {
        ok = false;
        recordEmitStageFailure(
            "dwg-header-handseed",
            "DWG HEADER handseed finalization failed");
    }
    const bool handlesOk = ok && writer->writeDwgHandles();
    if (ok && !handlesOk)
        recordEmitStageFailure(
            "dwg-handles",
            "DWG handle-map generation failed");
    const bool secondHeaderOk = handlesOk && writer->writeSecondHeader();
    if (handlesOk && !secondHeaderOk)
        recordEmitStageFailure(
            "dwg-second-header",
            "DWG auxiliary header generation failed");
    const bool finalOk = secondHeaderOk && writer->finalize();
    if (secondHeaderOk && !finalOk)
        recordEmitStageFailure(
            "dwg-finalize",
            "DWG file finalization failed");
    ok = finalOk;
    writer.reset();
    if (ok && !filestr.fail()) {
        if (!output.commit()) {
            recordOperationDiagnostic(
                DRW::OperationPhase::Commit,
                DRW::OperationCause::CommitFailure,
                "commit-failure", "DWG output could not be published");
            ok = false;
        }
    } else {
        output.abort();
    }
    if (!ok)
    {
        if (!m_lastDiagnostic.failed())
            recordOperationDiagnostic(
                DRW::OperationPhase::Emit, DRW::OperationCause::WriteFailure,
                "emit-failure", "DWG output generation failed");
        error = DRW::BAD_OPEN;
    }
    tableCallerStateRollback.committed = ok;
    return ok;
}
catch (const std::exception&) {
    writer.reset();
    recordOperationDiagnostic(
        DRW::OperationPhase::Callback, DRW::OperationCause::CallbackException,
        "callback-exception", "a consumer callback threw during DWG write");
    error = DRW::BAD_OPEN;
    return false;
}
catch (...) {
    writer.reset();
    recordOperationDiagnostic(
        DRW::OperationPhase::Callback, DRW::OperationCause::CallbackException,
        "callback-exception", "a consumer callback threw during DWG write");
    error = DRW::BAD_OPEN;
    return false;
}

}

// Per-entity write API — invoked from the caller's `writeEntities`
// iface callback.  Each forwards to the writer's `encodeEntity` (a
// virtual on the base `dwgWriter`).  Returns false if the writer isn't
// ready (e.g., caller invoked outside `writeEntities`).
bool dwgRW::writePoint(DRW_Point *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLine(DRW_Line *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::write3DLine(DRW_3DLine *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeCircle(DRW_Circle *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeArc(DRW_Arc *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeEllipse(DRW_Ellipse *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeText(DRW_Text *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeRText(DRW_RText *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeArcAlignedText(DRW_ArcAlignedText *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLWPolyline(DRW_LWPolyline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeRay(DRW_Ray *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeXline(DRW_Xline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeTrace(DRW_Trace *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSolid(DRW_Solid *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::write3dface(DRW_3Dface *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeInsert(DRW_Insert *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);

    auto* legacyWriter = dynamic_cast<dwgWriter15*>(writer.get());
    const bool legacyChain = legacyWriter != nullptr && legacyWriter->legacyModelChainActive();
    const auto* legacyPlan = legacyChain ? legacyWriter->legacyInsertPlan(ent->handle) : nullptr;
    if (legacyChain) {
        const auto& block = legacyWriter->m_legacyEmptyBlock;
        const auto finiteCoord = [](const DRW_Coord& p) {
            return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
        };
        const auto plainAscii = [](const std::string& value) {
            return std::all_of(value.begin(), value.end(), [](unsigned char c) {
                return c >= 0x20u && c <= 0x7eu;
            });
        };
        if (legacyPlan == nullptr || !legacyWriter->m_legacyEmptyBlockActive
            || legacyWriter->findUserBlock(block.blockRecordHandle) == nullptr
            || ent->name != block.name || ent->space != DRW::ModelSpace
            || ent->parentHandle != DRW::NoHandle || ent->seqEndEntity != nullptr
            || !ent->attribHandles.empty() || ent->attlist.size() != legacyPlan->attributeHandles.size()
            || (ent->blockRecH.ref != 0u && ent->blockRecH.ref != block.blockRecordHandle)
            || (ent->blockRecH.ref64 != 0u && ent->blockRecH.ref64 != block.blockRecordHandle)
            || (ent->seqendH.ref != 0u && ent->seqendH.ref != legacyPlan->seqendHandle)
            || (ent->seqendH.ref64 != 0u && ent->seqendH.ref64 != legacyPlan->seqendHandle)
            || ent->colcount != 1 || ent->rowcount != 1 || ent->colspace != 0.0 || ent->rowspace != 0.0
            || !std::isfinite(ent->xscale) || ent->xscale <= 0.0
            || !std::isfinite(ent->yscale) || ent->yscale <= 0.0
            || !std::isfinite(ent->zscale) || ent->zscale <= 0.0
            || !(ent->extPoint.x == 0.0
                 && ((ent->extPoint.y == 0.0 && (ent->extPoint.z == 1.0 || ent->extPoint.z == -1.0))
                     || (ent->extPoint.y == 1.0 && ent->extPoint.z == 0.0)))
            || !finiteCoord(ent->basePoint) || ent->basePoint.z != 0.0 || !std::isfinite(ent->angle))
            return recordWriteResult(WriteSkipKind::Entity, false);
        const auto plainTag = [](const std::string& value) {
            return !value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) {
                return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                    || c == '_' || c == '-' || c == '$';
            });
        };
        std::set<std::string> tags;
        for (std::size_t i = 0; i < ent->attlist.size(); ++i) {
            const auto& attrib = ent->attlist[i];
            const DRW_Attrib* attribPtr = attrib.get();
            if (!attribPtr || typeid(*attribPtr) != typeid(DRW_Attrib)
                || attrib->handle != legacyPlan->attributeHandles[i]
                || (attrib->parentHandle != DRW::NoHandle && attrib->parentHandle != ent->handle)
                || attrib->space != DRW::ModelSpace || !plainTag(attrib->tag)
                || !plainAscii(attrib->text)
                || attrib->style != "STANDARD"
                || (attrib->styleH.ref != 0u && attrib->styleH.ref != DRW::DwgStandardTextStyleHandle)
                || (attrib->styleH.ref64 != 0u && attrib->styleH.ref64 != DRW::DwgStandardTextStyleHandle)
                || attrib->lockPosition || attrib->attVersion != 0u || attrib->m_attributeType != 1u
                || attrib->attribFlags != 0u || attrib->m_fieldLength != 0 || attrib->textgen != 0
                || attrib->alignH != DRW_Text::HLeft || attrib->alignV != DRW_Text::VBaseLine
                || attrib->mtext != nullptr || !attrib->m_r2018OuterAnnotativeData.empty()
                || attrib->m_r2018OuterAnnotativeUnknown != 0u
                || attrib->m_r2018OuterAnnotativeAppHandle != 0u
                || !attrib->m_r2018OuterAnnotativeAppIdName.empty()
                || attrib->keepDuplicateRecords != 0u || attrib->hasDxfXrecord
                || !finiteCoord(attrib->basePoint) || !finiteCoord(attrib->secPoint)
                || attrib->basePoint.z != 0.0
                || attrib->secPoint.x != attrib->basePoint.x
                || attrib->secPoint.y != attrib->basePoint.y
                || attrib->secPoint.z != attrib->basePoint.z
                || attrib->extPoint.x != 0.0 || attrib->extPoint.y != 0.0 || attrib->extPoint.z != 1.0
                || !std::isfinite(attrib->height) || attrib->height <= 0.0
                || attrib->widthscale != 1.0 || !std::isfinite(attrib->angle)
                || attrib->oblique != 0.0 || attrib->thickness != 0.0)
                return recordWriteResult(WriteSkipKind::Entity, false);
            std::string upper = attrib->tag;
            std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) {
                return static_cast<char>(c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c);
            });
            if (!tags.insert(std::move(upper)).second)
                return recordWriteResult(WriteSkipKind::Entity, false);
        }
        if (legacyWriter->m_legacyInsertWriting)
            return recordWriteResult(WriteSkipKind::Entity, false);
    }
    struct LegacyInsertScope {
        bool* active;
        ~LegacyInsertScope() { if (active != nullptr) *active = false; }
    } legacyScope{legacyChain ? &legacyWriter->m_legacyInsertWriting : nullptr};
    if (legacyScope.active != nullptr) *legacyScope.active = true;

    const bool hasCallerAttributes = !ent->attlist.empty();
    const bool hasEmptyLegacySequence =
        !hasCallerAttributes && ent->attribHandles.size() == 2u
        && ent->attribHandles[0].ref == DRW::NoHandle
        && ent->attribHandles[1].ref == DRW::NoHandle
        && ent->seqendH.ref != DRW::NoHandle;
    const bool hasNoSequence =
        !hasCallerAttributes && ent->attribHandles.empty()
        && ent->seqendH.ref == DRW::NoHandle;
    const bool preserveEmptyLegacy = hasEmptyLegacySequence
        && version < DRW::AC1018;

    // A modern/ordinary INSERT without ATTRIB or SEQEND is one entity frame.
    // The writer already retains bounded frame rollback including block-owner
    // and insert-reference membership; avoid a full document-ledger snapshot
    // while preserving the pre-allocation caller state for both implicit and
    // explicit outer transaction rollback.
    if (hasNoSequence && writer->supportsLastEntityWriteRollback()) {
        const DwgEntityWriteState originalState =
            captureEntityWriteState(ent);
        if (ent->handle == 0)
            ent->handle = writer->allocNextHandle();
        else
            writer->reserveHandle(ent->handle);
        if (ent->handle == DRW::NoHandle) {
            restoreEntityWriteState(originalState);
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
        ent->seqendH = {};
        if (!encodeEntityForWrite(ent)) {
            restoreEntityWriteState(originalState);
            return false;
        }

        const std::vector<DwgEntityWriteState> emittedMutations =
            m_lastWriteTransaction->entityMutations;
        forgetCallerMutations(emittedMutations);
        m_lastWriteTransaction->entityMutations = {originalState};
        rememberCallerMutations(m_lastWriteTransaction->entityMutations);
        return true;
    }

    std::vector<DwgEntityWriteState> mutations;
    mutations.reserve(1 + ent->attlist.size());
    mutations.push_back(captureEntityWriteState(ent));
    for (const auto& attrib : ent->attlist) {
        if (attrib != nullptr)
            mutations.push_back(captureEntityWriteState(attrib.get()));
    }
    auto *objectWriter = dynamic_cast<dwgWriter15 *>(writer.get());
    bool useEntityFrameBatchRollback =
        !legacyChain && (hasCallerAttributes || preserveEmptyLegacy)
        && objectWriter != nullptr
        && writer->supportsLastEntityWriteRollback();
    std::vector<dwgWriter15::EntityFrameCheckpoint> frameCheckpoints;
    if (useEntityFrameBatchRollback)
        frameCheckpoints.reserve(ent->attlist.size() + 2u);

    dwgWriter::CompoundWriteCheckpoint checkpoint;
    bool hasCheckpoint = false;
    if (!useEntityFrameBatchRollback) {
        checkpoint = writer->checkpointCompoundWrite();
        hasCheckpoint = true;
    }
    const bool tracksMutations = legacyChain && !m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations;
    const std::size_t originalMutationCount = tracksMutations
        ? m_dwgWriteTransactions.back()->entityMutations.size() : 0u;
    const auto undoLegacyException = [&]() noexcept {
        try { writer->rollbackCompoundWrite(checkpoint); }
        catch (...) { writer->markObjectWriteFailure(); }
        for (auto it = mutations.rbegin(); it != mutations.rend(); ++it) {
            auto appRefs = std::move(it->eedAppIdRefs);
            auto layerRefs = std::move(it->eedLayerRefs);
            auto attribHandles = std::move(it->insertAttributeHandles);
            try { restoreEntityWriteState(*it); }
            catch (...) { writer->markObjectWriteFailure(); }
            if (it->entity != nullptr) {
                it->entity->dwgEedAppIdWriteRefs.swap(appRefs);
                it->entity->dwgEedLayerWriteRefs.swap(layerRefs);
                if (it->hasInsertState) {
                    auto* insert = dynamic_cast<DRW_Insert*>(it->entity);
                    if (insert != nullptr) insert->attribHandles.swap(attribHandles);
                }
            }
        }
        if (tracksMutations && !m_dwgWriteTransactions.empty()) {
            auto& tracked = m_dwgWriteTransactions.back()->entityMutations;
            if (tracked.size() >= originalMutationCount) tracked.resize(originalMutationCount);
        }
        m_lastWriteTransaction.reset();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        markDwgWriteFailure();
    };
    struct LegacyExceptionGuard {
        const decltype(undoLegacyException)& undo; bool enabled; int depth;
        ~LegacyExceptionGuard() noexcept {
            if (enabled && std::uncaught_exceptions() > depth) undo();
        }
    } exceptionGuard{undoLegacyException, legacyChain, std::uncaught_exceptions()};
    const auto fail = [&]() {
        if (useEntityFrameBatchRollback) {
            if (!frameCheckpoints.empty()
                && !objectWriter->rollbackEntityFrameBatch(frameCheckpoints))
                writer->markObjectWriteFailure();
        } else if (hasCheckpoint) {
            writer->rollbackCompoundWrite(checkpoint);
        }
        restoreEntityWriteStates(mutations);
        m_lastWriteTransaction.reset();
        m_lastDwgCompoundEntityWriteReceipt = {};
        return recordWriteResult(WriteSkipKind::Entity, false);
    };

    if (hasEmptyLegacySequence && version >= DRW::AC1018)
        return fail();
    if (!hasCallerAttributes && !preserveEmptyLegacy && !hasNoSequence)
        return fail();

    if (ent->handle == 0)
        ent->handle = writer->allocNextHandle();
    else
        writer->reserveHandle(ent->handle);

    if (ent->handle == DRW::NoHandle)
        return fail();
    if (preserveEmptyLegacy && ent->seqendH.ref == ent->handle)
        return fail();

    if (ent->attlist.size() > dwgSafety::MaxOwnedObjectCount)
        return fail();

    if (hasCallerAttributes) {
        ent->attribHandles.clear();
        std::vector<dwgHandle> actualAttribHandles;
        actualAttribHandles.reserve(ent->attlist.size());
        std::unordered_set<std::uint32_t> childHandles;
        childHandles.reserve(ent->attlist.size());
        for (const auto& attrib : ent->attlist) {
            if (!attrib)
                return fail();
            if (attrib->handle == 0)
                attrib->handle = writer->allocNextHandle();
            else
                writer->reserveHandle(attrib->handle);
            if (attrib->handle == ent->handle
                || !childHandles.insert(attrib->handle).second)
                return fail();
            attrib->parentHandle = ent->handle;
            attrib->space = ent->space;
            dwgHandle handle;
            handle.code = 5;
            handle.ref = attrib->handle;
            handle.ref64 = attrib->handle;
            for (std::uint32_t value = attrib->handle; value != 0; value >>= 8)
                ++handle.size;
            actualAttribHandles.push_back(handle);
        }

        if (ent->seqendH.ref == DRW::NoHandle)
            ent->seqendH.ref = legacyChain ? legacyPlan->seqendHandle : writer->allocNextHandle();
        else
            writer->reserveHandle(ent->seqendH.ref);
        if (ent->seqendH.ref == ent->handle
            || std::any_of(actualAttribHandles.cbegin(), actualAttribHandles.cend(),
                           [&](const dwgHandle& handle) {
                               return handle.ref == ent->seqendH.ref;
                           }))
            return fail();

        if (version < DRW::AC1018) {
            // R13-R2000 stores only the first and last ATTRIB handles. A
            // single attribute therefore appears twice on the wire.
            ent->attribHandles.push_back(actualAttribHandles.front());
            ent->attribHandles.push_back(actualAttribHandles.back());
        } else {
            ent->attribHandles = std::move(actualAttribHandles);
        }
    } else if (!preserveEmptyLegacy) {
        ent->seqendH = {};
    }

    if (useEntityFrameBatchRollback) {
        const auto hasClassAssociatedFrame = [objectWriter](
                std::uint32_t handle) {
            if (objectWriter == nullptr || handle == 0)
                return false;
            std::uint16_t classNumber = 0;
            return objectWriter->getDwgClassInstanceClass(handle, classNumber);
        };
        useEntityFrameBatchRollback =
            !hasClassAssociatedFrame(ent->handle)
            && !hasClassAssociatedFrame(ent->seqendH.ref);
        for (const auto& attrib : ent->attlist) {
            if (useEntityFrameBatchRollback
                && hasClassAssociatedFrame(attrib->handle))
                useEntityFrameBatchRollback = false;
        }
    }
    if (!useEntityFrameBatchRollback && !hasCheckpoint) {
        // Class-associated frames mutate the class-instance ledger, which the
        // bounded per-frame rollback does not own. Retain the comprehensive
        // fallback for that less common route.
        checkpoint = writer->checkpointCompoundWrite();
        hasCheckpoint = true;
    }

    DRW::DwgCompoundEntityWriteReceipt receipt;
    receipt.parentHandle = ent->handle;
    receipt.parentOwnerHandle = ent->parentHandle;
    const auto appendFrame = [&receipt](
            DRW::DwgCompoundEntityFrameRole role,
            const DRW::DwgObjectFrameReceipt& frame,
            std::uint32_t expectedHandle) {
        if (!frame.valid || frame.generation == 0 || expectedHandle == 0
            || frame.objectHandle != expectedHandle)
            return false;
        for (const DRW::DwgCompoundEntityFrameReceipt& existing :
             receipt.frames) {
            if (existing.frame.objectHandle == expectedHandle)
                return false;
        }
        receipt.frames.push_back({role, frame});
        return true;
    };

    // BLOCK_RECORD.entMap is an ordered ownership list in R2004+.  Emit the
    // owner before its ATTRIB children so a reader can consume the sequence
    // transactionally instead of encountering orphan children first.
    if (!writer->encodeEntity(ent))
        return fail();
    DRW::DwgObjectFrameReceipt parentFrame;
    if (useEntityFrameBatchRollback)
        frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
    if (!writer->getLastDwgObjectFrame(parentFrame)
        || !appendFrame(DRW::DwgCompoundEntityFrameRole::Parent,
                        parentFrame, ent->handle))
        return fail();

    for (const auto& attrib : ent->attlist) {
        if (!writer->encodeEntity(attrib.get()))
            return fail();
        if (useEntityFrameBatchRollback)
            frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
        DRW::DwgObjectFrameReceipt attributeFrame;
        if (!writer->getLastDwgObjectFrame(attributeFrame)
            || !appendFrame(DRW::DwgCompoundEntityFrameRole::Attribute,
                            attributeFrame, attrib->handle))
            return fail();
    }
    if (legacyChain && g_throwNextLegacyInsertForTest) {
        g_throwNextLegacyInsertForTest = false;
        throw std::bad_alloc();
    }
    if (hasCallerAttributes || preserveEmptyLegacy) {
        DRW_SeqEnd seqEnd;
        seqEnd.handle = ent->seqendH.ref;
        seqEnd.parentHandle = ent->handle;
        seqEnd.space = ent->space;
        if (consumeCompoundSeqEndFailureForTest()
            || !writer->encodeEntity(&seqEnd))
            return fail();
        if (useEntityFrameBatchRollback)
            frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
        DRW::DwgObjectFrameReceipt seqEndFrame;
        if (!writer->getLastDwgObjectFrame(seqEndFrame)
            || !appendFrame(DRW::DwgCompoundEntityFrameRole::SeqEnd,
                            seqEndFrame, ent->seqendH.ref))
            return fail();
    }
    receipt.valid = true;
    if (legacyChain) {
        auto transaction = std::make_unique<DwgWriteTransaction>();
        transaction->entityMutations = mutations;
        rememberCallerMutations(mutations);
        if (g_throwNextLegacyInsertLateForTest) {
            g_throwNextLegacyInsertLateForTest = false;
            throw std::bad_alloc();
        }
        static_assert(std::is_nothrow_move_assignable<dwgWriter::CompoundWriteCheckpoint>::value,
                      "legacy INSERT transaction commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgObjectFrameReceipt>::value,
                      "legacy INSERT frame receipt commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgCompoundEntityWriteReceipt>::value,
                      "legacy INSERT compound receipt commit must not throw");
        transaction->checkpoint = std::move(checkpoint);
        m_lastDwgObjectFrame = std::move(parentFrame);
        m_lastDwgObjectFrameValid = true;
        m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
        m_lastWriteTransaction = std::move(transaction);
        ++m_successfulEntityWrites;
        m_lastSuccessfulEntityHandle = ent->handle;
        return recordWriteResult(WriteSkipKind::Entity, true);
    }
    ++m_successfulEntityWrites;
    m_lastSuccessfulEntityHandle = ent->handle;
    m_lastDwgObjectFrame = std::move(parentFrame);
    m_lastDwgObjectFrameValid = true;
    m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
    auto transaction = std::make_unique<DwgWriteTransaction>();
    if (useEntityFrameBatchRollback) {
        transaction->entityFrameBatchRollback =
            [objectWriter, frameCheckpoints = std::move(frameCheckpoints)]() {
                return objectWriter->rollbackEntityFrameBatch(frameCheckpoints);
            };
    } else {
        transaction->checkpoint = std::move(checkpoint);
    }
    transaction->entityMutations = mutations;
    rememberCallerMutations(mutations);
    m_lastWriteTransaction = std::move(transaction);
    return recordWriteResult(WriteSkipKind::Entity, true);
}

bool dwgRW::registerTableEntityClassForWrite(DRW_Table *table) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    auto* native = dynamic_cast<dwgWriter15*>(writer.get());
    if (table == nullptr || native == nullptr || m_dwgWriteTransactions.empty()
        || !m_dwgWriteTransactions.back()->trackCallerMutations)
        return false;

    const auto checkpoint = writer->checkpointCompoundWrite();
    std::vector<DwgEntityWriteState> mutations;
    mutations.push_back(captureEntityWriteState(table));
    try {
        if (!native->registerTableEntityClass(table)) {
            writer->rollbackCompoundWrite(checkpoint);
            restoreEntityWriteStates(mutations);
            return false;
        }
        rememberCallerMutations(mutations);
        return true;
    } catch (...) {
        try {
            writer->rollbackCompoundWrite(checkpoint);
        } catch (...) {
            writer->markObjectWriteFailure();
        }
        restoreEntityWriteStates(mutations);
        throw;
    }
}

bool dwgRW::registerTableEntityClass(DRW_Table *table) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || table == nullptr || version != DRW::AC1018)
        return false;
    const auto callerState = std::find_if(
        m_pendingTableCallerWriteStates.cbegin(),
        m_pendingTableCallerWriteStates.cend(),
        [table](const DwgEntityWriteState& state) {
            return state.entity == table;
        });
    if (callerState == m_pendingTableCallerWriteStates.cend()) {
        try {
            m_pendingTableCallerWriteStates.push_back(
                captureEntityWriteState(table));
        } catch (...) {
            return false;
        }
    }
    const std::uint64_t transaction = beginDwgWriteTransaction(
        true, true, true);
    if (transaction == 0u)
        return false;
    try {
        if (!registerTableEntityClassForWrite(table)) {
            (void)rollbackDwgWriteTransaction(transaction);
            return false;
        }
        if (!commitDwgWriteTransaction(transaction)) {
            (void)rollbackDwgWriteTransaction(transaction);
            return false;
        }
        return true;
    } catch (...) {
        if (!m_dwgWriteTransactions.empty()
            && m_dwgWriteTransactions.back()->token == transaction)
            (void)rollbackDwgWriteTransaction(transaction);
        throw;
    }
}

// Writer-only codec: ordinary direct TABLE encoding keeps rejecting non-null
// extension dictionaries. Final publication still requires graph closure.
class DRW_DwgTableExtensionWriterAccess final : public DRW_Table {
public:
    explicit DRW_DwgTableExtensionWriterAccess(const DRW_Table& source)
        : DRW_Table(source) {}
    bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                   std::uint32_t bs, dwgBufferW *strBuf,
                   dwgBufferW *handleBuf) override {
        return encodeDwgWithExtension(version, buf, bs, strBuf, handleBuf, true);
    }
};

bool dwgRW::writeTable(DRW_Table *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    auto* native = dynamic_cast<dwgWriter15*>(writer.get());
    if (native == nullptr || version != DRW::AC1018
        || !ent->m_hasSemanticContent || !ent->m_semanticContentComplete
        || ent->getDwgClassNum() < 500u
        || !writer->hasDwgClassDefinition(ent->getDwgClassNum())) {
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "unsupported-table-dwg-profile",
            "DWG TABLE output requires a complete AC1018 table and a class registered before manifest freeze",
            0, false, ent->handle, ent->handle != 0);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }

    if (ent->xDictHandle == 0u) {
        if (!encodeEntityForWrite(ent))
            return false;
    } else {
        // The TABLE codec admits only the exact AC1018 empty-mask range
        // signature; it reconstructs those known zero bits from typed fields.
        // Unknown, handle-bearing, or incomplete retained ranges are rejected
        // by the codec before any frame is staged.
        if (typeid(*ent) != typeid(DRW_Table)) {
            markDwgWriteFailure();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
        bool stagedWritten = false;
        bool encodingStarted = false;
        bool checkpointReady = false;
        dwgWriter::CompoundWriteCheckpoint checkpoint;
        try {
            DRW_DwgTableExtensionWriterAccess staged(*ent);
            checkpoint = writer->checkpointCompoundWrite();
            checkpointReady = true;
            // Retained rollback pointers always refer to the caller, not the
            // short-lived codec copy.
            encodingStarted = true;
            if (!encodeEntityForWrite(&staged, ent)) {
                markDwgWriteFailure();
                return false;
            }
            stagedWritten = true;
            DwgEntityWriteState written = captureEntityWriteState(&staged);
            written.entity = ent;
            restoreEntityWriteState(written);
        } catch (...) {
            if (stagedWritten)
                (void)rollbackLastDwgObjectWrite(true);
            else if (encodingStarted && checkpointReady)
                writer->rollbackCompoundWrite(checkpoint);
            markDwgWriteFailure();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
    }
    try {
        m_pendingTableGraphValidation.push_back(*ent);
    } catch (...) {
        (void)rollbackLastDwgObjectWrite(true);
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ResourceLimit,
            "table-graph-validation-staging",
            "TABLE graph closure could not be retained for final validation",
            0, false, ent->handle, ent->handle != 0);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    return true;
}

bool dwgRW::writeMText(DRW_MText *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSpline(DRW_Spline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeHelix(DRW_Helix *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeAttrib(DRW_Attrib *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    (void)ent;
    markDwgWriteFailure();
    return recordWriteResult(WriteSkipKind::Entity, false);
}

bool dwgRW::writeAttdef(DRW_Attdef *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || !writer->hasActiveBlockContent()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeHatch(DRW_Hatch *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool written = encodeEntityForWrite(ent);
    // A gradient is a semantic color payload, not an optional decoration. If
    // its supported CMC projection fails, fail the whole staged DWG write so
    // an adapter cannot publish the rest of the drawing with the HATCH
    // silently omitted. Non-gradient entity skip behavior remains unchanged.
    if (!written && ent != nullptr && ent->isGradient != 0)
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeMPolygon(DRW_MPolygon *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool written = encodeEntityForWrite(ent);
    const bool hasFillColorState = ent != nullptr
        && (ent->fillColorAci < 0 || ent->fillColorAci > 256
            || ent->fillColorRgb != -1
            || !ent->fillColorName.empty()
            || !ent->fillColorBookName.empty());
    if (!written && ent != nullptr
        && (ent->isGradient != 0 || hasFillColorState))
        // Do not publish an otherwise successful drawing after an MPOLYGON's
        // required fill-color state was refused (e.g. a legacy target cannot
        // represent CMC names/RGB, or its scalar/RGB pair is inconsistent).
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeDimension(DRW_Dimension *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeTolerance(DRW_Tolerance *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeLight(DRW_Light *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeCamera(DRW_Camera *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeGeoPositionMarker(DRW_GeoPositionMarker *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSectionObject(DRW_SectionObject *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeMLine(DRW_MLine *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeUnderlay(DRW_Underlay *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    // Entity custom class must be in CLASSES before the body is encoded.
    if (!registerUnderlayEntityClass(ent->kind))
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return encodeEntityForWrite(ent);
}

bool dwgRW::registerNavisworksModelEntityClass() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerNavisworksModelEntityClass());
}

bool dwgRW::registerUnderlayEntityClass(DRW_Underlay::Kind kind) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerUnderlayEntityClass(kind));
}

bool dwgRW::writePolyline(DRW_Polyline *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    m_lastSuccessfulEntityHandle = 0;
    m_lastDwgObjectFrame = {};
    m_lastDwgObjectFrameValid = false;
    m_lastDwgCompoundEntityWriteReceipt = {};
    m_lastWriteTransaction.reset();
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    std::vector<DwgEntityWriteState> mutations;
    mutations.reserve(1 + ent->vertlist.size());
    mutations.push_back(captureEntityWriteState(ent));
    for (const auto& vertex : ent->vertlist) {
        if (vertex != nullptr)
            mutations.push_back(captureEntityWriteState(vertex.get()));
    }
    auto *objectWriter = dynamic_cast<dwgWriter15 *>(writer.get());
    const bool legacyChain = objectWriter != nullptr && objectWriter->legacyModelChainActive();
    const DRW_DwgLegacyPolylineChain* legacyPlan = legacyChain
        ? objectWriter->legacyPolylinePlan(ent->handle) : nullptr;
    if (legacyChain) {
        const bool is3d = (ent->flags & 8) != 0;
        if (legacyPlan == nullptr || ent->space != DRW::ModelSpace
            || ent->parentHandle != DRW::NoHandle || (ent->flags & ~(1 | 8)) != 0
            || ent->seqEndEntity != nullptr || ent->curvetype != 0 || ent->basePoint.x != 0.0 || ent->basePoint.y != 0.0
            || ent->vertexcount != 0 || ent->facecount != 0 || ent->smoothM != 0 || ent->smoothN != 0
            || (is3d && (ent->basePoint.z != 0.0 || ent->extPoint.x != 0.0
                         || ent->extPoint.y != 0.0 || ent->extPoint.z != 1.0
                         || ent->defstawidth != 0.0 || ent->defendwidth != 0.0
                         || ent->thickness != 0.0))
            || ent->vertlist.size() != legacyPlan->vertexHandles.size()
            || (ent->dwgSeqEndHandle() != 0u
                && ent->dwgSeqEndHandle() != legacyPlan->seqendHandle))
            return recordWriteResult(WriteSkipKind::Entity, false);
        for (std::size_t i = 0; i < ent->vertlist.size(); ++i) {
            const auto& vertex = ent->vertlist[i];
            if (!vertex || vertex->handle != legacyPlan->vertexHandles[i]
                || (vertex->parentHandle != DRW::NoHandle
                    && vertex->parentHandle != ent->handle)
                || vertex->space != DRW::ModelSpace || vertex->identifier != 0
                || vertex->vindex1 != 0 || vertex->vindex2 != 0
                || vertex->vindex3 != 0 || vertex->vindex4 != 0
                || (is3d ? ((vertex->flags != 0 && vertex->flags != 32)
                             || vertex->stawidth != 0.0 || vertex->endwidth != 0.0
                             || vertex->bulge != 0.0 || vertex->tgdir != 0.0)
                         : (vertex->flags != 0 || vertex->stawidth < 0.0
                            || vertex->basePoint.z != ent->basePoint.z)))
                return recordWriteResult(WriteSkipKind::Entity, false);
        }
    }
    if (legacyChain && objectWriter->m_legacyPolylineWriting)
        return recordWriteResult(WriteSkipKind::Entity, false);
    struct LegacyPolylineScope {
        bool* active;
        ~LegacyPolylineScope() { if (active != nullptr) *active = false; }
    } legacyScope{legacyChain ? &objectWriter->m_legacyPolylineWriting : nullptr};
    if (legacyScope.active != nullptr) *legacyScope.active = true;
    const bool ac1021ModelChildProfile = version == DRW::AC1021
        && objectWriter != nullptr && !legacyChain
        && objectWriter->m_activeUserBlockRecordHandle == 0u
        && ent->space == DRW::ModelSpace
        && (ent->flags & (16 | 64)) == 0
        && (ent->parentHandle == DRW::NoHandle
            || ent->parentHandle == DRW::DwgModelSpaceBlockRecordHandle);
    const auto activeBlock = objectWriter != nullptr
        ? objectWriter->m_activeUserBlockRecordHandle : 0u;
    const bool modelScope = activeBlock == 0u && ent->space == DRW::ModelSpace
        && (ent->parentHandle == DRW::NoHandle
            || ent->parentHandle == DRW::DwgModelSpaceBlockRecordHandle);
    const bool paperScope = activeBlock == 0u && ent->space == DRW::PaperSpace
        && (ent->parentHandle == DRW::NoHandle
            || ent->parentHandle == DRW::DwgPaperSpaceBlockRecordHandle);
    const auto* activeOwner = activeBlock != 0u ? objectWriter->findUserBlock(activeBlock) : nullptr;
    const bool namedScope = activeOwner != nullptr
        && activeOwner->ownerKind == dwgWriter15::BlockOwnerKind::OrdinaryBlock
        && ent->space == DRW::ModelSpace
        && (ent->parentHandle == DRW::NoHandle || ent->parentHandle == activeBlock);
    // GROUP vertex qualification remains tied to the model-only predicate;
    // these additional scopes qualify only the compound membership treatment.
    const bool ac1021ChildProfile = ac1021ModelChildProfile
        || (version == DRW::AC1021 && objectWriter != nullptr && !legacyChain
            && (ent->flags & (16 | 64)) == 0 && (paperScope || namedScope));
    // ODA §§20.2 and 20.4.52 give these children to their compound parent.
    // Producer frames confirm this for MESH and PFACE in the built-in spaces
    // and ordinary named blocks.
    const bool surfaceChildProfile = (version == DRW::AC1018
        || version == DRW::AC1021 || version == DRW::AC1024 || version == DRW::AC1027
        || version == DRW::AC1032)
        && objectWriter != nullptr && !legacyChain
        && (modelScope || paperScope || namedScope)
        && (ent->flags & (16 | 64)) != 0 && typeid(*ent) == typeid(DRW_Polyline)
        && !ent->vertlist.empty()
        && std::all_of(ent->vertlist.cbegin(), ent->vertlist.cend(), [](const auto& vertex) {
            return vertex && typeid(*vertex) == typeid(DRW_Vertex);
        });
    const bool modernChildProfile = (version == DRW::AC1018 || version == DRW::AC1024)
        && objectWriter != nullptr && !legacyChain
        && (ent->flags & (16 | 64)) == 0 && (modelScope || paperScope || namedScope);
    const bool guardedChildProfile = ac1021ChildProfile || modernChildProfile || surfaceChildProfile;
    bool useEntityFrameBatchRollback = !legacyChain && objectWriter != nullptr
        && writer->supportsLastEntityWriteRollback() && !guardedChildProfile;
    dwgWriter::CompoundWriteCheckpoint checkpoint;
    if (legacyChain) checkpoint = writer->checkpointCompoundWrite();
    bool checkpointSet = legacyChain;
    if (!useEntityFrameBatchRollback && !checkpointSet) {
        checkpoint = writer->checkpointCompoundWrite();
        checkpointSet = true;
    }
    const bool guardedPolyline = legacyChain || guardedChildProfile;
    const bool tracksMutations = guardedPolyline && !m_dwgWriteTransactions.empty()
        && m_dwgWriteTransactions.back()->trackCallerMutations;
    const std::size_t originalMutationCount = tracksMutations
        ? m_dwgWriteTransactions.back()->entityMutations.size() : 0u;
    const auto undoPolylineException = [&]() noexcept {
        try { writer->rollbackCompoundWrite(checkpoint); }
        catch (...) { writer->markObjectWriteFailure(); }
        // POLYLINE/VERTEX snapshots contain no image or INSERT state. Move
        // their saved EED vectors aside so primitive restoration needs no
        // allocation, then swap the complete original raw references back.
        for (auto it = mutations.rbegin(); it != mutations.rend(); ++it) {
            auto appRefs = std::move(it->eedAppIdRefs);
            auto layerRefs = std::move(it->eedLayerRefs);
            try { restoreEntityWriteState(*it); }
            catch (...) { writer->markObjectWriteFailure(); }
            if (it->entity != nullptr) {
                it->entity->dwgEedAppIdWriteRefs.swap(appRefs);
                it->entity->dwgEedLayerWriteRefs.swap(layerRefs);
            }
        }
        if (tracksMutations && !m_dwgWriteTransactions.empty()) {
            auto& tracked = m_dwgWriteTransactions.back()->entityMutations;
            if (tracked.size() >= originalMutationCount) tracked.resize(originalMutationCount);
        }
        m_lastWriteTransaction.reset();
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        markDwgWriteFailure();
    };
    struct PolylineExceptionGuard {
        const decltype(undoPolylineException)& undo;
        bool enabled;
        int depth;
        ~PolylineExceptionGuard() noexcept {
            if (enabled && std::uncaught_exceptions() > depth) undo();
        }
    } exceptionGuard{undoPolylineException, guardedPolyline, std::uncaught_exceptions()};
    std::vector<dwgWriter15::EntityFrameCheckpoint> frameCheckpoints;
    if (useEntityFrameBatchRollback)
        frameCheckpoints.reserve(ent->vertlist.size() + 2u);
    const auto fail = [&]() {
        if (useEntityFrameBatchRollback) {
            if (!frameCheckpoints.empty()
                && !objectWriter->rollbackEntityFrameBatch(frameCheckpoints))
                writer->markObjectWriteFailure();
        } else {
            writer->rollbackCompoundWrite(checkpoint);
        }
        restoreEntityWriteStates(mutations);
        m_lastWriteTransaction.reset();
        m_lastDwgCompoundEntityWriteReceipt = {};
        return recordWriteResult(WriteSkipKind::Entity, false);
    };
    if (ent->vertlist.size() > dwgSafety::MaxOwnedObjectCount
        || ent->vertlist.size()
               > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        return fail();

    // Pre-allocate the polyline handle before vertex handles so entity-sweep
    // ordering can stage the parent and its owned children as one aggregate.
    if (ent->handle == 0)
        ent->handle = writer->allocNextHandle();
    else
        writer->reserveHandle(ent->handle);
    const bool isPolyface = (ent->flags & 64) != 0;
    const bool isMesh = (ent->flags & 16) != 0;
    const bool is3D = (ent->flags & 8) != 0;
    std::unordered_set<std::uint32_t> childHandles;
    childHandles.reserve(ent->vertlist.size() + 1);
    // Reserve all child handles before encoding the parent. This preserves the
    // owner-first BLOCK_RECORD.entMap order without changing caller handles.
    for (auto& v : ent->vertlist) {
        if (!v)
            return fail();
        v->parentHandle = ent->handle;
        v->space = ent->space;
        if (v->dwgSubtype() == DRW_Vertex::DwgSubtype::Auto) {
            if (isPolyface) {
                v->setDwgSubtype((v->flags & 64) != 0
                    ? DRW_Vertex::DwgSubtype::Polyface
                    : DRW_Vertex::DwgSubtype::PolyfaceFace);
            } else if (isMesh) {
                v->setDwgSubtype(DRW_Vertex::DwgSubtype::Mesh);
            } else if (is3D) {
                v->setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex3D);
            } else {
                v->setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
            }
        }
        if (!ent->isDwgVertexCompatible(*v))
            return fail();
        if (v->handle == 0)
            v->handle = writer->allocNextHandle();
        else
            writer->reserveHandle(v->handle);
        if (v->handle == ent->handle
            || !childHandles.insert(v->handle).second)
            return fail();
    }
    DRW_SeqEnd seqEnd;
    seqEnd.handle = legacyChain ? legacyPlan->seqendHandle : writer->allocNextHandle();
    seqEnd.parentHandle = ent->handle;
    seqEnd.space = ent->space;
    if (seqEnd.handle == ent->handle
        || !childHandles.insert(seqEnd.handle).second)
        return fail();
    ent->setDwgSeqEndHandle(seqEnd.handle);

    const auto hasClassAssociatedFrame = [objectWriter](std::uint32_t handle) {
        if (objectWriter == nullptr || handle == 0)
            return false;
        std::uint16_t classNumber = 0;
        return objectWriter->getDwgClassInstanceClass(handle, classNumber);
    };
    if (useEntityFrameBatchRollback
        && hasClassAssociatedFrame(ent->handle))
        useEntityFrameBatchRollback = false;
    if (useEntityFrameBatchRollback) {
        for (const auto& vertex : ent->vertlist) {
            if (hasClassAssociatedFrame(vertex->handle)) {
                useEntityFrameBatchRollback = false;
                break;
            }
        }
    }
    if (useEntityFrameBatchRollback
        && hasClassAssociatedFrame(seqEnd.handle))
        useEntityFrameBatchRollback = false;
    if (!useEntityFrameBatchRollback && !checkpointSet)
        checkpoint = writer->checkpointCompoundWrite();

    // The parent must be the first entry in a modern BLOCK_RECORD ownership
    // list; its handle references are already complete because all children
    // and the SEQEND were reserved above.
    DRW::DwgCompoundEntityWriteReceipt receipt;
    receipt.parentHandle = ent->handle;
    receipt.parentOwnerHandle = ent->parentHandle;
    const auto appendFrame = [&receipt](
        DRW::DwgCompoundEntityFrameRole role,
        const DRW::DwgObjectFrameReceipt& frame, std::uint32_t expectedHandle) {
        if (!frame.valid || frame.generation == 0 || expectedHandle == 0
            || frame.objectHandle != expectedHandle) {
            return false;
        }
        for (const auto& existing : receipt.frames) {
            if (existing.frame.objectHandle == expectedHandle)
                return false;
        }
        receipt.frames.push_back({role, frame});
        return true;
    };

    bool parentEncoded;
    if (!surfaceChildProfile) {
        parentEncoded = writer->encodeEntity(ent);
    } else if (version == DRW::AC1018) {
        parentEncoded = objectWriter->encodeEntityWithSurface(ent, ent);
    } else {
        auto* surfaceWriter = dynamic_cast<dwgWriter24*>(objectWriter);
        parentEncoded = surfaceWriter != nullptr && surfaceWriter->encodeEntity(ent, true);
    }
    if (!parentEncoded)
        return fail();
    if (useEntityFrameBatchRollback)
        frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
    DRW::DwgObjectFrameReceipt parentFrame;
    if (!writer->getLastDwgObjectFrame(parentFrame)
        || !appendFrame(DRW::DwgCompoundEntityFrameRole::Parent, parentFrame,
                        ent->handle))
        return fail();
    const auto parentOwnsEmittedChildren = [&]() {
        if (!ac1021ModelChildProfile || typeid(*ent) != typeid(DRW_Polyline)
            || parentFrame.version != DRW::AC1021)
            return false;
        auto token = parentFrame.occurrences.crbegin();
        const auto nextOwned = [&token, &parentFrame](std::uint32_t handle) {
            while (token != parentFrame.occurrences.crend()
                   && token->stream != DRW::DwgObjectHandleStream::Handles)
                ++token;
            if (token == parentFrame.occurrences.crend()
                || token->token.code != 3u || token->token.reference != handle)
                return false;
            ++token;
            return true;
        };
        if (!nextOwned(seqEnd.handle)) return false;
        for (auto vertex = ent->vertlist.crbegin(); vertex != ent->vertlist.crend(); ++vertex) {
            const DRW_Vertex* const entry = vertex->get();
            if (!entry || typeid(*entry) != typeid(DRW_Vertex)
                || !nextOwned(entry->handle)) return false;
        }
        return true;
    };
    const bool qualifyGroupVertices = parentOwnsEmittedChildren()
        && !objectWriter->m_pendingDwgGroupDictionaryEntries.empty()
        && objectWriter->ensurePendingDwgDictionaryIndexes()
        && !objectWriter->m_pendingDwgGroupHandles.empty();
    std::vector<std::pair<std::uint32_t, std::uint32_t>> qualifiedGroupVertices;
    const auto encodePolylineChild = [&](DRW_Entity* child) {
        // Bind the permit to this writer and exact child, only for the
        // duration of encoding. The modern writer consumes it before any
        // callbacks so a reentrant write cannot inherit it.
        struct ScopedChildPermit {
            DRW_Entity*& slot;
            DRW_Entity* previous;
            ~ScopedChildPermit() { slot = previous; }
        };
        if (!guardedChildProfile)
            return writer->encodeEntity(child);
        ScopedChildPermit permit{objectWriter->m_ac1021PolylineChildPermit,
                                 objectWriter->m_ac1021PolylineChildPermit};
        permit.slot = child;
        return writer->encodeEntity(child);
    };
    for (auto& v : ent->vertlist) {
        const bool hasEmittedReactor = qualifyGroupVertices
            && v->reactorHandles.size() == 1u;
        // Keep the pre-encode snapshot without copying a vector just to retain
        // its sole element; child encoding may mutate reactorHandles.
        const std::uint32_t emittedReactorHandle = hasEmittedReactor
            ? v->reactorHandles.front()
            : static_cast<std::uint32_t>(DRW::NoHandle);
        if (!encodePolylineChild(v.get()))
            return fail();
        if (useEntityFrameBatchRollback)
            frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
        DRW::DwgObjectFrameReceipt vertexFrame;
        if (!writer->getLastDwgObjectFrame(vertexFrame)
            || !appendFrame(DRW::DwgCompoundEntityFrameRole::Vertex,
                            vertexFrame, v->handle)) {
            return fail();
        }
        if (qualifyGroupVertices && hasEmittedReactor
            && v->reactorHandles.size() == 1u
            && v->reactorHandles.front() == emittedReactorHandle
            && vertexFrame.version == DRW::AC1021) {
            std::size_t ordinal = 0u;
            bool exactCommonHandles = true;
            for (const auto& occurrence : vertexFrame.occurrences) {
                if (occurrence.stream != DRW::DwgObjectHandleStream::Handles)
                    continue;
                if (ordinal <= 1u) {
                    const auto expected = ordinal == 0u ? ent->handle
                        : emittedReactorHandle;
                    if (occurrence.token.code != 4u
                        || occurrence.token.reference != expected)
                        exactCommonHandles = false;
                }
                ++ordinal;
            }
            if (exactCommonHandles && ordinal > 1u) {
                const auto group = emittedReactorHandle;
                if (objectWriter->m_pendingDwgGroupHandles.count(group) == 1u
                    && group != v->handle && group != ent->handle
                    && objectWriter->m_pendingDwgGroupHandles.count(v->handle) == 0u) {
                    if (objectWriter->m_ac1021PolylineGroupVertexLedger.size()
                            >= dwgSafety::MaxDwgReadObjectCount
                        || qualifiedGroupVertices.size()
                        >= dwgSafety::MaxDwgReadObjectCount
                            - objectWriter->m_ac1021PolylineGroupVertexLedger.size())
                        return fail();
                    qualifiedGroupVertices.emplace_back(v->handle, group);
                }
            }
        }
    }
    if (legacyChain && g_throwNextLegacyPolylineForTest) {
        g_throwNextLegacyPolylineForTest = false;
        throw std::bad_alloc();
    }
    if (guardedChildProfile && g_throwNextAc1021PolylineForTest) {
        g_throwNextAc1021PolylineForTest = false;
        throw std::bad_alloc();
    }
    if (consumeCompoundSeqEndFailureForTest()
        || !encodePolylineChild(&seqEnd))
        return fail();
    if (useEntityFrameBatchRollback)
        frameCheckpoints.push_back(objectWriter->m_lastEntityFrameCheckpoint);
    DRW::DwgObjectFrameReceipt seqEndFrame;
    if (!writer->getLastDwgObjectFrame(seqEndFrame)
        || !appendFrame(DRW::DwgCompoundEntityFrameRole::SeqEnd,
                        seqEndFrame, seqEnd.handle)
        || receipt.frames.size() != ent->vertlist.size() + 2) {
        return fail();
    }
    receipt.valid = true;
    for (const auto& edge : qualifiedGroupVertices) {
        objectWriter->m_ac1021PolylineGroupVertexLedger.push_back(edge);
        if (!objectWriter->m_ac1021PolylineGroupVertexIndex.insert(edge).second) {
            objectWriter->m_ac1021PolylineGroupVertexLedger.pop_back();
            return fail();
        }
    }
    if (guardedPolyline) {
        // All potentially throwing work precedes moving the rollback
        // checkpoint or publishing success/receipt state.
        auto transaction = std::make_unique<DwgWriteTransaction>();
        transaction->entityMutations = mutations;
        rememberCallerMutations(mutations);
        if (legacyChain && g_throwNextLegacyPolylineLateForTest) {
            g_throwNextLegacyPolylineLateForTest = false;
            throw std::bad_alloc();
        }
        if (guardedChildProfile && g_throwNextAc1021PolylineLateForTest) {
            g_throwNextAc1021PolylineLateForTest = false;
            throw std::bad_alloc();
        }
        static_assert(std::is_nothrow_move_assignable<dwgWriter::CompoundWriteCheckpoint>::value,
                      "polyline transaction commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgObjectFrameReceipt>::value,
                      "polyline frame receipt commit must not throw");
        static_assert(std::is_nothrow_move_assignable<DRW::DwgCompoundEntityWriteReceipt>::value,
                      "polyline compound receipt commit must not throw");
        transaction->checkpoint = std::move(checkpoint);
        m_lastDwgObjectFrame = std::move(parentFrame);
        m_lastDwgObjectFrameValid = true;
        m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
        m_lastWriteTransaction = std::move(transaction);
        ++m_successfulEntityWrites;
        m_lastSuccessfulEntityHandle = ent->handle;
        return recordWriteResult(WriteSkipKind::Entity, true);
    }
    ++m_successfulEntityWrites;
    m_lastSuccessfulEntityHandle = ent->handle;
    m_lastDwgObjectFrame = std::move(parentFrame);
    m_lastDwgObjectFrameValid = true;
    m_lastDwgCompoundEntityWriteReceipt = std::move(receipt);
    auto transaction = std::make_unique<DwgWriteTransaction>();
    if (useEntityFrameBatchRollback) {
        transaction->entityFrameBatchRollback =
            [objectWriter, frameCheckpoints = std::move(frameCheckpoints)]() {
                return objectWriter->rollbackEntityFrameBatch(frameCheckpoints);
            };
    } else {
        transaction->checkpoint = std::move(checkpoint);
    }
    transaction->entityMutations = mutations;
    rememberCallerMutations(mutations);
    m_lastWriteTransaction = std::move(transaction);
    return recordWriteResult(WriteSkipKind::Entity, true);
}

bool dwgRW::writeLeader(DRW_Leader *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeMLeader(DRW_MLeader *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeViewport(DRW_Viewport *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

// Phase 6.1 — SHAPE passthrough (no native LibreCAD entity).
bool dwgRW::writeShape(DRW_Shape *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

// Phase 6.2 — OLE2FRAME passthrough (opaque payload preserved by encodeDwg).
bool dwgRW::writeOle2Frame(DRW_Ole2Frame *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

// Legacy OLEFRAME passthrough. The typed encoder retains the bounded opaque
// payload while the raw unsupported carrier keeps exact source bytes available
// for same-version replay when the high-level filter needs it.
bool dwgRW::writeOleFrame(DRW_OleFrame *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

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

// Table-record add* methods — forward to dwgWriter15 via dynamic_cast since
// the add*() API lives on dwgWriter15 (all concrete writers derive from it).
// Declared early so entity writers (IMAGE / IMAGEDEF) can reuse it.
static dwgWriter15 *asWriter15(std::unique_ptr<dwgWriter> &w) {
    return dynamic_cast<dwgWriter15 *>(w.get());
}

void dwgRW::setDwgWriteFailurePointForTest(
    DwgWriteFailurePoint point) {
    if (point == DwgWriteFailurePoint::AfterFirstBlockOwnedEntity) {
        m_failAfterFirstBlockOwnedEntityForTest = true;
        return;
    }
    if (auto *w = asWriter15(writer); w != nullptr)
        w->setWriteFailurePointForTest(static_cast<std::uint8_t>(point));
}

bool dwgRW::writeDwgObjectsForTest() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return writer != nullptr && writer->writeDwgObjects();
}

bool dwgRW::emitDeferredBlockControlForTest() {
    return writer != nullptr && writer->emitDeferredBlockControl();
}

bool dwgRW::writeMesh(DRW_Mesh *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent != nullptr && !ent->propertyOverrides.empty()) {
        // The current DWG encoder only has a verified base-cage mapping.
        // Abort the entire save as well as this entity call so a consumer
        // cannot ignore the per-entity result and publish a lossy file.
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure,
            "unsupported-mesh-property-overrides",
            "DWG MESH property overrides have no verified encoding",
            0, false, ent->handle, ent->handle != 0);
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeWipeout(DRW_Wipeout *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    // WIPEOUT is fixed entity type 1109; no CLASSES registration is needed.
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeImageDef(DRW_ImageDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    auto *w = asWriter15(writer);
    if (w == nullptr || object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, object,
        [w, object] { return w->writeImageDef(*object); });
}

bool dwgRW::writeImageDefinitionReactor(DRW_ImageDefinitionReactor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    auto *w = asWriter15(writer);
    if (w == nullptr || object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writeImageDefinitionReactor(*object); });
}

bool dwgRW::registerPointCloudDefObjectClass(DRW_PointCloudDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPointCloudDefObjectClass(object->m_kind,
                                                  object->handle));
}

bool dwgRW::writePointCloudDef(DRW_PointCloudDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writePointCloudDef(*object); });
}

bool dwgRW::registerNavisworksModelDefObjectClass(
    DRW_NavisworksModelDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerNavisworksModelDefObjectClass(object->handle));
}

bool dwgRW::writeNavisworksModelDef(DRW_NavisworksModelDef *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writeNavisworksModelDef(*object); });
}

bool dwgRW::registerPointCloudColorMapObjectClass(
    DRW_PointCloudColorMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPointCloudColorMapObjectClass(object->handle));
}

bool dwgRW::writePointCloudColorMap(DRW_PointCloudColorMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, object,
        [w, object] { return w->writePointCloudColorMap(*object); });
}

bool dwgRW::registerImageDefReactorObjectClass(
    DRW_ImageDefinitionReactor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    const std::uint32_t handle = object != nullptr ? object->handle : 0;
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerImageDefReactorObjectClass(handle));
}

bool dwgRW::writeImage(DRW_Image *ent, const std::string *fileName, const DRW_ImageDef *definition,
                       const DRW_ImageDefinitionReactor *reactorDefinition) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);

    dwgWriter::CompoundWriteCheckpoint compoundCheckpoint;
    bool hasCompoundWrite = false;
    bool hasImageFrame = false;
    bool imageEncodingStarted = false;
    dwgWriter15::EntityFrameCheckpoint entityCheckpoint;
    dwgWriter15 *entityCheckpointWriter = nullptr;
    std::uint64_t precedingFrameGeneration = 0u;
    const auto successfulWritesBefore = m_successfulEntityWrites;
    const auto rollbackCompoundImage = [&]() {
        if (writer == nullptr)
            return;
        if (hasCompoundWrite)
            writer->rollbackCompoundWrite(compoundCheckpoint);
        else if (entityCheckpointWriter != nullptr)
            entityCheckpointWriter->rollbackEntityFrame(entityCheckpoint, true);
        else
            return;
        if (hasImageFrame && m_lastWriteTransaction) {
            restoreEntityWriteStates(m_lastWriteTransaction->entityMutations);
            forgetCallerMutations(m_lastWriteTransaction->entityMutations);
        }
        m_lastWriteTransaction.reset();
        m_lastSuccessfulEntityHandle = 0;
        m_lastDwgObjectFrame = {};
        m_lastDwgObjectFrameValid = false;
        m_lastDwgCompoundEntityWriteReceipt = {};
        m_successfulEntityWrites = successfulWritesBefore;
        hasCompoundWrite = false;
        entityCheckpointWriter = nullptr;
    };

    try {
        // Keep caller-visible handle/reference and inferred clip fields staged
        // until the complete IMAGE transaction has been accepted.
        DRW_Image image = *ent;

        // When a path is provided, emit IMAGEDEF + reactor and wire handles so
        // re-read delivers both the entity frame and linkImage().
        if (fileName != nullptr && !fileName->empty()) {
            auto *w = asWriter15(writer);
            if (w == nullptr)
                return recordWriteResult(WriteSkipKind::Entity, false);

            // Reject unsupported retained DataStorage state before taking the
            // document-wide compound snapshot; this preflight cannot mutate the
            // writer and should not copy its existing ledgers on a known refusal.
            if ((definition != nullptr && definition->hasDataStorageBinaryData()) ||
                (reactorDefinition != nullptr && reactorDefinition->hasDataStorageBinaryData()) ||
                (definition != nullptr &&
                 definition->reactorHandles.size() >= dwgSafety::MaxReactorCount) ||
                (reactorDefinition != nullptr &&
                 reactorDefinition->reactorHandles.size() > dwgSafety::MaxReactorCount))
                return recordWriteResult(WriteSkipKind::Object, false);

            // IMAGE is a compound write: IMAGEDEF and IMAGEDEF_REACTOR must not
            // survive if the final IMAGE frame is rejected. Keep one boundary
            // around all three frames and retain it for the public rollback API.
            compoundCheckpoint = writer->checkpointCompoundWrite();
            hasCompoundWrite = true;

            DRW_ImageDef imageDef;
            if (definition != nullptr)
                imageDef = *definition;
            imageDef.handle = 0;
            imageDef.name = *fileName;
            if (definition == nullptr) {
                imageDef.u = image.sizeu;
                imageDef.v = image.sizev;
                imageDef.up = 1.0;
                imageDef.vp = 1.0;
                imageDef.loaded = 1;
                imageDef.resolution = 0;
            }
            if (imageDef.parentHandle == 0)
                imageDef.parentHandle = 0xC; // named object dictionary default owner

            DRW_ImageDefinitionReactor reactor;
            if (reactorDefinition != nullptr)
                reactor = *reactorDefinition;
            if (reactorDefinition == nullptr)
                reactor.m_classVersion = 2;

            // Reserve retained targets before minting any companion identities.
            // A forward reference is not an emitted record, but it must not be
            // reused as the new IMAGE/IMAGEDEF/REACTOR's own identity.
            auto sourceReactors = imageDef.reactorHandles;
            std::sort(sourceReactors.begin(), sourceReactors.end());
            if ((!sourceReactors.empty() && sourceReactors.front() == 0u) ||
                std::adjacent_find(sourceReactors.begin(), sourceReactors.end()) !=
                    sourceReactors.end()) {
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }
            const auto reserveReference = [w](std::uint32_t reference) {
                if (reference != 0u)
                    w->reserveHandle(reference);
            };
            reserveReference(image.handle);
            reserveReference(imageDef.parentHandle);
            reserveReference(imageDef.xDictHandle);
            reserveReference(reactor.xDictHandle);
            for (const auto reference : sourceReactors)
                reserveReference(reference);
            for (const auto reference : reactor.reactorHandles)
                reserveReference(reference);

            // IMAGEDEF's common preamble must count its generated reactor. Keep
            // the original definition/IMAGE/reactor allocation order, but allocate
            // all three before emitting the first frame or any common count.
            imageDef.handle = w->allocNextHandle();
            if (image.handle == 0u)
                image.handle = w->allocNextHandle();
            reactor.handle = w->allocNextHandle();
            reactor.parentHandle = image.handle;
            imageDef.reactorHandles.push_back(reactor.handle);
            DRW::DwgObjectFrameReceipt imageDefFrame;
            if (!w->writeImageDef(imageDef) || !w->getLastDwgObjectFrame(imageDefFrame) ||
                !imageDefFrame.valid || imageDefFrame.objectHandle != imageDef.handle ||
                imageDefFrame.version != version || imageDefFrame.generation == 0u ||
                imageDefFrame.generation == compoundCheckpoint.lastDwgObjectFrameGeneration) {
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }

            if (!w->writeImageDefinitionReactor(reactor)) {
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }
            DRW::DwgObjectFrameReceipt reactorFrame;
            if (!w->getLastDwgObjectFrame(reactorFrame) || !reactorFrame.valid ||
                reactorFrame.objectHandle != reactor.handle || reactorFrame.version != version ||
                reactorFrame.generation == 0u ||
                reactorFrame.generation == imageDefFrame.generation) {
                // The outer IMAGE checkpoint already owns the complete
                // IMAGEDEF/REACTOR/IMAGE rollback, including the class-instance
                // ledgers registered by the reactor. Require the intermediate
                // frame receipt here without taking a second full snapshot.
                rollbackCompoundImage();
                return recordWriteResult(WriteSkipKind::Object, false);
            }

            image.ref = imageDef.handle;
            image.m_imageDefReactorHandle = reactor.handle;
            precedingFrameGeneration = reactorFrame.generation;
        } else if (image.ref == 0u || image.m_imageDefReactorHandle == 0u) {
            return recordWriteResult(WriteSkipKind::Entity, false);
        }

        // IMAGE uses fixed oType 101 — no custom class registration.
        if (image.m_clipBoundaryType == 0 && image.clipPath.empty()) {
            // Default full-image rectangle so encodeDwg accepts a fresh IMAGE.
            image.m_clipBoundaryType = 1;
            image.clipPath = {DRW_Coord{-0.5, -0.5, 0.0},
                              DRW_Coord{image.sizeu - 0.5, image.sizev - 0.5, 0.0}};
        }
        // Unknown writers without the compact entity rollback contract need an
        // outer fallback boundary even when companions were supplied separately.
        if (!hasCompoundWrite && writer != nullptr && !writer->supportsLastEntityWriteRollback()) {
            compoundCheckpoint = writer->checkpointCompoundWrite();
            hasCompoundWrite = true;
        }
        if (!hasCompoundWrite && asWriter15(writer) != nullptr) {
            entityCheckpointWriter = asWriter15(writer);
            entityCheckpoint = entityCheckpointWriter->checkpointEntityFrame();
        }
        imageEncodingStarted = true;
        if (!encodeEntityForWrite(&image, ent)) {
            rollbackCompoundImage();
            return false;
        }
        hasImageFrame = true;
        if (!m_lastWriteTransaction || !m_lastDwgObjectFrameValid || !m_lastDwgObjectFrame.valid ||
            m_lastDwgObjectFrame.objectHandle != image.handle ||
            m_lastDwgObjectFrame.version != version || m_lastDwgObjectFrame.generation == 0u ||
            m_lastDwgObjectFrame.generation == precedingFrameGeneration) {
            if (!hasCompoundWrite)
                (void)rollbackLastDwgObjectWrite();
            rollbackCompoundImage();
            return recordWriteResult(WriteSkipKind::Entity, false);
        }
        *ent = image;
        if (hasCompoundWrite) {
            // The companions precede the entity, so retain the outer boundary
            // instead of the entity-only rollback. Move only after publication.
            m_lastWriteTransaction->checkpoint = std::move(compoundCheckpoint);
            m_lastWriteTransaction->usesWriterEntityRollback = false;
        }
        hasCompoundWrite = false;
        entityCheckpointWriter = nullptr;
        return true;
    } catch (...) {
        if (!hasCompoundWrite && imageEncodingStarted) {
            if (hasImageFrame || m_lastWriteTransaction)
                (void)rollbackLastDwgObjectWrite();
            else if (writer != nullptr && writer->supportsLastEntityWriteRollback())
                writer->rollbackLastEntityWrite();
        }
        rollbackCompoundImage();
        return recordWriteResult(WriteSkipKind::Entity, false);
    }
}

bool dwgRW::writePointCloud(DRW_PointCloud *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writePointCloudEx(DRW_PointCloudEx *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeNavisworksModel(DRW_NavisworksModel *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::Entity, false);
    if (!registerNavisworksModelEntityClass())
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return encodeEntityForWrite(ent);
}

bool dwgRW::writeSurface(DRW_Surface *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr || ent->getDwgClassNum() == 0)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return encodeEntityForWrite(ent);
}

bool dwgRW::registerSurfaceEntityClass(DRW_Surface *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || ent == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSurfaceEntityClass(ent));
}

bool dwgRW::registerDwgEntityClassInstance(std::uint16_t classNumber,
                                           std::uint32_t handle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr || handle == 0)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (handle == std::numeric_limits<std::uint32_t>::max())
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    writer->reserveHandle(handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerDwgEntityClassInstance(classNumber, handle));
}

std::uint32_t dwgRW::defineBlock(const std::string& name, const DRW_Coord& basePoint,
                           int insUnits) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr) {
        (void)recordWriteResult(WriteSkipKind::BlockDefinition, false);
        return 0;
    }
    const std::uint32_t handle = writer->defineBlock(name, basePoint, insUnits);
    (void)recordWriteResult(WriteSkipKind::BlockDefinition, handle != 0);
    return handle;
}

std::uint32_t dwgRW::defineBlock(const DRW_Block_Record& record) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr) {
        (void)recordWriteResult(WriteSkipKind::BlockDefinition, false);
        return 0;
    }
    const std::uint32_t handle = writer->defineBlock(record);
    (void)recordWriteResult(WriteSkipKind::BlockDefinition, handle != 0);
    return handle;
}

bool dwgRW::beginBlockContent(std::uint32_t blockRecordHandle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool ok = writer != nullptr && writer->beginBlockContent(blockRecordHandle);
    if (!ok) {
        if (auto* native = dynamic_cast<dwgWriter15*>(writer.get()))
            native->recordUntrackedDwgObjectFailure();
    }
    return ok;
}

bool dwgRW::endBlockContent() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    const bool ok = writer != nullptr && writer->endBlockContent();
    if (!ok) {
        if (auto* native = dynamic_cast<dwgWriter15*>(writer.get()))
            native->recordUntrackedDwgObjectFailure();
    }
    return ok;
}

bool dwgRW::addLType(DRW_LType *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addLType(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addLayer(DRW_Layer *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    std::uint32_t handle = 0u;
    bool canonicalRequested = false;
    try {
        auto* provider = dynamic_cast<DRW_DwgCanonicalLayerProvider*>(iface);
        canonicalRequested = provider != nullptr && provider->wantsDwgCanonicalLayerNulls(*ent);
        if (canonicalRequested) {
            const auto& xref = ent->xrefBlockHandle;
            std::uint32_t material = 0u, plot = 0u;
            bool hasMaterial = false, hasPlot = false;
            const bool r2007 = version == DRW::AC1021;
            const bool r2013 = version == DRW::AC1027;
            std::uint32_t stagedPlotDictionary = 0u, stagedPlotPlaceholder = 0u;
            const auto& unknown = ent->unknownHandle;
            if ((version != DRW::AC1024 && !r2007 && !r2013)
                || !w->canonicalLayerNameValid(ent->name)
                || !w->canonicalLayerNameAvailable(ent->name)
                || unknown.ref != 0u || unknown.ref64 != 0u || unknown.size != 0u
                || (unknown.code != 0u && unknown.code != DRW::DwgHardPointer)
                || (unknown.rawCode != 0u && unknown.rawCode != DRW::DwgHardPointer)
                || (!r2013 && (unknown.code != 0u || unknown.rawCode != 0u))
                || ent->hasDwgCommonLinkTail()
                || !ent->dwgHandleFieldSpans().empty()
                || ent->reactorCount() != 0 || !ent->reactorHandles.empty()
                || ent->xDictHandle != 0u || ent->extensionDictionaryFlag() > 1u
                || ent->hasDataStorageBinaryData() || !ent->appData.empty()
                || !ent->extData.empty() || !ent->pendingAppIdResolutions.empty()
                || !ent->pendingLayerRefResolutions.empty()
                || xref.ref != 0u || xref.ref64 != 0u || xref.size != 0u
                || (xref.code != 0u && xref.code != DRW::DwgHardPointer)
                || (xref.rawCode != 0u && xref.rawCode != DRW::DwgHardPointer)
                || !ent->getDxfMaterialHandle(material, hasMaterial) || !hasMaterial
                || !ent->getDxfPlotStyleHandle(plot, hasPlot) || !hasPlot
                || ((r2007 || r2013) && (!w->defaultDwgPlotStyleGraphHandles(
                                  stagedPlotDictionary, stagedPlotPlaceholder)
                              || stagedPlotDictionary == 0u
                              || stagedPlotPlaceholder != plot))
                || material == 0u || material == DRW::NoHandle
                || plot == 0u || plot == DRW::NoHandle || material == plot
                || material != ent->materialHandle.ref || plot != ent->plotStyleHandle.ref
                || !w->defaultDwgMaterialGraphActive()
                || material != w->defaultDwgMaterialGraphHandles()[3]) {
                markDwgWriteFailure();
                return recordWriteResult(WriteSkipKind::TableRecord, false);
            }
            DRW_Layer canonical(*ent);
            canonical.setDwgCommonObjectState(0, 1u, false);
            canonical.xrefBlockHandle.code = DRW::DwgHardPointer;
            if (r2013)
                canonical.unknownHandle.code = DRW::DwgHardPointer;
            handle = w->addLayer(canonical);
            if (handle != 0u && !w->bindCanonicalLayer(handle, plot)) {
                markDwgWriteFailure();
                handle = 0u;
            }
        } else {
            if (w->hasCanonicalLayers() && !w->canonicalLayerNameAvailable(ent->name)) {
                markDwgWriteFailure();
                return recordWriteResult(WriteSkipKind::TableRecord, false);
            }
            handle = w->addLayer(*ent);
        }
    } catch (...) {
        restoreTableWriteState(mutation);
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    }
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
        if (canonicalRequested) markDwgWriteFailure();
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addTextstyle(DRW_Textstyle *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addTextstyle(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addUCS(DRW_UCS *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addUcs(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addView(DRW_View *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addView(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addVport(DRW_Vport *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addVport(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addViewportEntityHeader(DRW_ViewportEntityHeader *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const bool ok = w->addViewportEntityHeader(*ent);
    if (ok)
        rememberCallerMutation(mutation);
    else
        restoreTableWriteState(mutation);
    return recordWriteResult(WriteSkipKind::TableRecord, ok);
}
bool dwgRW::addDimstyle(DRW_Dimstyle *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addDimstyle(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}
bool dwgRW::addAppId(DRW_AppId *ent) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (ent == nullptr)
        return recordWriteResult(WriteSkipKind::TableRecord, false);
    auto *w = asWriter15(writer);
    if (w == nullptr) return recordWriteResult(WriteSkipKind::TableRecord, false);
    const auto mutation = captureTableWriteState(ent);
    const std::uint32_t handle = w->addAppId(*ent);
    if (handle != 0) {
        ent->handle = handle;
        rememberCallerMutation(mutation);
    } else {
        restoreTableWriteState(mutation);
    }
    return recordWriteResult(WriteSkipKind::TableRecord, handle != 0);
}

bool dwgRW::writeAcDbPlaceholder(DRW_AcDbPlaceholder *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);

    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeAcDbPlaceholder(*object); });
}

bool dwgRW::writeVbaProject(DRW_VbaProject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeVbaProject(*object); });
}

bool dwgRW::writeDbColor(DRW_DbColor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeDbColor(*object); });
}

bool dwgRW::registerDbColorObjectClass(DRW_DbColor *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerDbColorObjectClass(object->handle));
}

bool dwgRW::registerPlotSettingsObjectClass(std::uint32_t handle) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (handle != 0)
        writer->reserveHandle(handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerPlotSettingsObjectClass(handle));
}

bool dwgRW::validateDwgClassInstanceCounts() const {
    return writer != nullptr && writer->validateDwgClassInstanceCounts();
}

bool dwgRW::registerDimensionAssociationObjectClass(
    DRW_DimensionAssociation *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerDimensionAssociationObjectClass(object->handle));
}

bool dwgRW::writeDimensionAssociation(DRW_DimensionAssociation *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeDimensionAssociation(*object); });
}

bool dwgRW::registerEvaluationGraphObjectClass(
    DRW_EvaluationGraph *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerEvaluationGraphObjectClass(object->handle));
}

bool dwgRW::writeEvaluationGraph(DRW_EvaluationGraph *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeEvaluationGraph(*object); });
}

bool dwgRW::writeBlockRepresentationData(
    DRW_BlockRepresentationData *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeBlockRepresentationData(*object); });
}

bool dwgRW::registerSunObjectClass(DRW_Sun *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSunObjectClass(object->handle));
}

bool dwgRW::writeSun(DRW_Sun *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeSun(*object); });
}

bool dwgRW::registerMLeaderStyleObjectClass(DRW_MLeaderStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerMLeaderStyleObjectClass(object->handle));
}

bool dwgRW::writeMLeaderStyle(DRW_MLeaderStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeMLeaderStyle(*object); });
}

bool dwgRW::registerTableStyleObjectClass(DRW_TableStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerTableStyleObjectClass(object->handle));
}

bool dwgRW::writeTableStyle(DRW_TableStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeTableStyle(*object); });
}

bool dwgRW::registerCellStyleMapObjectClass(DRW_CellStyleMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerCellStyleMapObjectClass(object->handle));
}

bool dwgRW::writeCellStyleMap(DRW_CellStyleMap *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeCellStyleMap(*object); });
}

bool dwgRW::registerTableContentObjectClass(DRW_TableContentObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr || getVersion() != DRW::AC1021)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerTableContentObjectClass(object->handle));
}

bool dwgRW::writeTableContent(DRW_TableContentObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || getVersion() != DRW::AC1021)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeTableContent(*object); });
}

bool dwgRW::writeTableStyleCellStyleMapGraph(
    DRW_TableStyle *tableStyle, DRW_Dictionary *extensionDictionary,
    DRW_CellStyleMap *cellStyleMap) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (tableStyle == nullptr || extensionDictionary == nullptr
        || cellStyleMap == nullptr || writer == nullptr
        || getVersion() != DRW::AC1021) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }

    static constexpr char kCellStyleMapKey[] =
        "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
    const std::uint32_t tableStyleHandle = tableStyle->handle;
    const std::uint32_t dictionaryHandle = extensionDictionary->handle;
    const std::uint32_t cellStyleMapHandle = cellStyleMap->handle;
    if (tableStyleHandle == 0u || dictionaryHandle == 0u
        || cellStyleMapHandle == 0u
        || tableStyleHandle == dictionaryHandle
        || tableStyleHandle == cellStyleMapHandle
        || dictionaryHandle == cellStyleMapHandle
        || tableStyle->parentHandle == 0u
        || tableStyle->xDictHandle != dictionaryHandle
        // In the DWG common-object header, zero means the hard xdictionary
        // handle follows; one suppresses it.
        || tableStyle->extensionDictionaryFlag() != 0u
        || extensionDictionary->parentHandle != tableStyleHandle
        || extensionDictionary->hardOwner != 1
        || cellStyleMap->parentHandle != dictionaryHandle) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }

    const auto canonicalKeyCount = std::count_if(
        extensionDictionary->m_entries.cbegin(),
        extensionDictionary->m_entries.cend(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == kCellStyleMapKey;
        });
    const auto targetHandleCount = std::count_if(
        extensionDictionary->m_entries.cbegin(),
        extensionDictionary->m_entries.cend(),
        [cellStyleMapHandle](const DRW_Dictionary::Entry& entry) {
            return entry.m_handle == cellStyleMapHandle;
        });
    if (canonicalKeyCount != 1 || targetHandleCount != 1) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    const auto canonicalEntry = std::find_if(
        extensionDictionary->m_entries.cbegin(),
        extensionDictionary->m_entries.cend(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == kCellStyleMapKey;
        });
    if (canonicalEntry == extensionDictionary->m_entries.cend()
        || canonicalEntry->m_handle != cellStyleMapHandle) {
        return recordWriteResult(WriteSkipKind::Object, false);
    }

    auto *objectWriter = asWriter15(writer);
    if (objectWriter == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [objectWriter, tableStyle, extensionDictionary, cellStyleMap] {
            return objectWriter->writeTableStyle(*tableStyle)
                && objectWriter->writeDictionary(*extensionDictionary)
                && objectWriter->writeCellStyleMap(*cellStyleMap);
        });
}

bool dwgRW::registerMaterialObjectClass(DRW_Material *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    }
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerMaterialObjectClass(object->handle));
}

bool dwgRW::writeMaterial(DRW_Material *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    if (object->requiresRawDxfMaterialReplay()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    if (version > DRW::AC1018
        && !((version == DRW::AC1024
              && object->canReplayAc1024AutoCad2016DefaultDwgBody())
             || (version == DRW::AC1027
                 && object->canReplayAc1027DefaultDwgBody()))) {
        // A caller that ignores this per-object refusal must not publish a
        // drawing missing a modern MATERIAL body or detached map strings.
        markDwgWriteFailure();
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::WriteFailure,
            "material-modern-profile",
            "MATERIAL output is outside the exact source-bound replay profiles",
            0, false, object->handle, object->handle != 0);
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeMaterial(*object); });
}

bool dwgRW::registerLightListObjectClass(DRW_LightList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerLightListObjectClass(object->handle));
}

bool dwgRW::writeLightList(DRW_LightList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeLightList(*object); });
}

bool dwgRW::registerBackgroundObjectClass(DRW_Background *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerBackgroundObjectClass(object->m_kind, object->handle));
}

bool dwgRW::writeBackground(DRW_Background *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeBackground(*object); });
}

bool dwgRW::registerSunStudyObjectClass(DRW_SunStudy *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerSunStudyObjectClass(object->handle));
}

bool dwgRW::writeSunStudy(DRW_SunStudy *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSunStudy(*object); });
}

bool dwgRW::registerMotionPathObjectClass(DRW_MotionPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerMotionPathObjectClass(object->handle));
}

bool dwgRW::writeMotionPath(DRW_MotionPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeMotionPath(*object); });
}

bool dwgRW::registerCurvePathObjectClass(DRW_CurvePath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerCurvePathObjectClass(object->handle));
}

bool dwgRW::writeCurvePath(DRW_CurvePath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeCurvePath(*object); });
}

bool dwgRW::registerPointPathObjectClass(DRW_PointPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPointPathObjectClass(object->handle));
}

bool dwgRW::writePointPath(DRW_PointPath *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writePointPath(*object); });
}

bool dwgRW::registerObjectPtrObjectClass(DRW_ObjectPtr *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerObjectPtrObjectClass(object->handle));
}

bool dwgRW::writeObjectPtr(DRW_ObjectPtr *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeObjectPtr(*object); });
}

bool dwgRW::registerPartialViewingIndexObjectClass(
    DRW_PartialViewingIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerPartialViewingIndexObjectClass(object->handle));
}

bool dwgRW::writePartialViewingIndex(DRW_PartialViewingIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writePartialViewingIndex(*object); });
}

bool dwgRW::registerRenderSettingsObjectClass(DRW_RenderSettings *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerRenderSettingsObjectClass(object->m_kind,
                                                   object->handle));
}

bool dwgRW::writeRenderSettings(DRW_RenderSettings *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeRenderSettings(*object); });
}

bool dwgRW::registerVisualStyleObjectClass(DRW_VisualStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerVisualStyleObjectClass(object->handle));
}

bool dwgRW::writeVisualStyle(DRW_VisualStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeVisualStyle(*object); });
}

bool dwgRW::writeDictionary(DRW_Dictionary *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    if (w->conflictsDefaultDwgPlotStyleDictionary(*object)
        || w->conflictsDefaultDwgMaterialDictionary(*object)) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    const bool wrote = writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeDictionary(*object); });
    if (!wrote && object->handle != 0u
        && std::any_of(m_pendingTableGraphValidation.cbegin(),
                       m_pendingTableGraphValidation.cend(),
                       [object](const DRW_Table& table) {
                           return table.xDictHandle == object->handle;
                       }))
        markDwgWriteFailure();
    return wrote;
}

bool dwgRW::writeXRecord(DRW_XRecord *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeXRecord(*object); });
}

bool dwgRW::writePlotSettings(DRW_PlotSettings *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    // The explicit-handle path emits one frame, consumes its registered class
    // instance, and may append one deferred dictionary entry. Its compact
    // checkpoint captures both effects. The zero-handle path records a
    // class-wide emission count with no handle key, so retain the comprehensive
    // transaction until that count has a bounded checkpoint.
    if (object->handle != 0) {
        return writeFixedObjectFrameTransaction(
            WriteSkipKind::Object, w, object, nullptr,
            [w, object] { return w->writePlotSettings(*object); });
    }
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writePlotSettings(*object); });
}

bool dwgRW::writeLayout(DRW_Layout *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeFixedObjectFrameTransaction(
        WriteSkipKind::Object, w, object, nullptr,
        [w, object] { return w->writeLayout(*object); });
}

bool dwgRW::writeGroup(DRW_Group *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    const bool written = writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeGroup(*object); });
    if (!written)
        markDwgWriteFailure();
    return written;
}

bool dwgRW::writeMLineStyle(DRW_MLineStyle *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeMLineStyle(*object); }, true);
}

bool dwgRW::registerRasterVariablesObjectClass(DRW_RasterVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerRasterVariablesObjectClass(object->handle));
}

bool dwgRW::writeRasterVariables(DRW_RasterVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeRasterVariables(*object); });
}

bool dwgRW::registerWipeoutVariablesObjectClass(DRW_WipeoutVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerWipeoutVariablesObjectClass(object->handle));
}

bool dwgRW::registerWipeoutEntityClass() {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerWipeoutEntityClass());
}

bool dwgRW::writeWipeoutVariables(DRW_WipeoutVariables *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeWipeoutVariables(*object); });
}

bool dwgRW::registerGeoDataObjectClass(DRW_GeoData *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerGeoDataObjectClass(object->handle));
}

bool dwgRW::writeGeoData(DRW_GeoData *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeGeoData(*object); });
}

bool dwgRW::registerSpatialFilterObjectClass(DRW_SpatialFilter *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSpatialFilterObjectClass(object->handle));
}

bool dwgRW::writeSpatialFilter(DRW_SpatialFilter *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSpatialFilter(*object); });
}

// PR 8d.2a — five small no-storage OBJECTS families.  Same wrapper shape as
// the PR 8d.1b/c/d trio (RasterVariables/GeoData/SpatialFilter).
bool dwgRW::registerScaleObjectClass(DRW_Scale *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerScaleObjectClass(object->handle));
}

bool dwgRW::writeScale(DRW_Scale *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeScale(*object); });
}

bool dwgRW::registerIDBufferObjectClass(DRW_IDBuffer *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerIDBufferObjectClass(object->handle));
}

bool dwgRW::writeIDBuffer(DRW_IDBuffer *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeIDBuffer(*object); });
}

bool dwgRW::registerLayerIndexObjectClass(DRW_LayerIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerLayerIndexObjectClass(object->handle));
}

bool dwgRW::writeLayerIndex(DRW_LayerIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeLayerIndex(*object); });
}

bool dwgRW::registerSpatialIndexObjectClass(DRW_SpatialIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSpatialIndexObjectClass(object->handle));
}

bool dwgRW::writeSpatialIndex(DRW_SpatialIndex *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSpatialIndex(*object); });
}

bool dwgRW::registerDictionaryVarObjectClass(DRW_DictionaryVar *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerDictionaryVarObjectClass(object->handle));
}

bool dwgRW::writeDictionaryVar(DRW_DictionaryVar *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeDictionaryVar(*object); });
}

// PR 8d.2b — four larger no-storage OBJECTS families.  Same wrapper shape as
// the PR 8d.2a trio.
bool dwgRW::registerDictionaryWithDefaultObjectClass(DRW_DictionaryWithDefault *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerDictionaryWithDefaultObjectClass(object->handle));
}

bool dwgRW::writeDictionaryWithDefault(DRW_DictionaryWithDefault *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    if (w->conflictsDefaultDwgPlotStyleDictionary(
            *object, object->m_defaultEntryHandle, true)
        || w->conflictsDefaultDwgMaterialDictionary(*object, object->m_defaultEntryHandle)) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::Object, false);
    }
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeDictionaryWithDefault(*object); });
}

bool dwgRW::registerSortEntsTableObjectClass(DRW_SortEntsTable *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerSortEntsTableObjectClass(object->handle));
}

bool dwgRW::writeSortEntsTable(DRW_SortEntsTable *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeSortEntsTable(*object); });
}

bool dwgRW::registerFieldListObjectClass(DRW_FieldList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerFieldListObjectClass(object->handle));
}

bool dwgRW::writeFieldList(DRW_FieldList *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeFieldList(*object); });
}

bool dwgRW::registerFieldObjectClass(DRW_Field *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (consumeFieldClassRegistrationFailureForTest())
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration,
                             writer->registerFieldObjectClass(object->handle));
}

bool dwgRW::writeField(DRW_Field *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, object] { return w->writeField(*object); });
}

bool dwgRW::registerUnderlayDefinitionObjectClass(
    DRW_UnderlayDefinition *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerUnderlayDefinitionObjectClass(object->kind,
                                                      object->handle));
}

bool dwgRW::writeUnderlayDefinition(DRW_UnderlayDefinition *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeUnderlayDefinition(*object); });
}

bool dwgRW::registerRawDwgObjectClass(const DRW_UnsupportedObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    const bool registered = writer->registerRawObjectClass(*object);
    if (registered && object->m_handle != 0)
        writer->reserveHandle(object->m_handle);
    return recordWriteResult(WriteSkipKind::ClassRegistration, registered);
}

bool dwgRW::writeRawDwgObject(DRW_UnsupportedObject *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::RawObject, false);
    }
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    const bool written = w->replayRawObject(*object, nullptr);
    if (!written)
        w->rollbackRawObjectClassInstance(*object);
    return recordWriteResult(WriteSkipKind::RawObject, written);
}

bool dwgRW::writeRawDwgObject(
    DRW_UnsupportedObject *object,
    const DRW_ModelerGeometry *typedModeler) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::RawObject, false);
    }
    if (object == nullptr || typedModeler == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::RawObject, false);
    const bool written = w->replayRawObject(*object, typedModeler);
    if (!written)
        w->rollbackRawObjectClassInstance(*object);
    return recordWriteResult(WriteSkipKind::RawObject, written);
}

bool dwgRW::writeRawDwgSection(const DRW_RawDwgSection *section) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (auto* w = asWriter15(writer); w && w->defaultDwgMaterialGraphActive()) {
        markDwgWriteFailure();
        return recordWriteResult(WriteSkipKind::RawSection, false);
    }
    if (section == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::RawSection, false);
    return recordWriteResult(WriteSkipKind::RawSection,
                             writer->addRawDwgSection(*section));
}

bool dwgRW::registerSectionObjectClass(DRW_Section *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerSectionObjectClass(object->m_kind, object->handle));
}

bool dwgRW::writeSection(const DRW_Section *section) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (section == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object, [w, section] { return w->writeSection(*section); });
}

bool dwgRW::registerTvDevicePropertiesObjectClass(
    DRW_TvDeviceProperties *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerTvDevicePropertiesObjectClass(object->handle));
}

bool dwgRW::writeTvDeviceProperties(DRW_TvDeviceProperties *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeTvDeviceProperties(*object); });
}

bool dwgRW::registerVxControlObjectClass(DRW_VxControl *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerVxControlObjectClass(object->handle));
}

bool dwgRW::writeVxControl(DRW_VxControl *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeVxControl(*object); });
}

bool dwgRW::registerVxTableRecordObjectClass(DRW_VxTableRecord *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr || writer == nullptr)
        return recordWriteResult(WriteSkipKind::ClassRegistration, false);
    if (object->handle != 0)
        writer->reserveHandle(object->handle);
    return recordWriteResult(
        WriteSkipKind::ClassRegistration,
        writer->registerVxTableRecordObjectClass(object->handle));
}

bool dwgRW::writeVxTableRecord(DRW_VxTableRecord *object) {
    DwgFrameExceptionScope frameExceptionScope(writer);
    if (object == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    auto *w = asWriter15(writer);
    if (w == nullptr)
        return recordWriteResult(WriteSkipKind::Object, false);
    return writeObjectTransaction(
        WriteSkipKind::Object,
        [w, object] { return w->writeVxTableRecord(*object); });
}

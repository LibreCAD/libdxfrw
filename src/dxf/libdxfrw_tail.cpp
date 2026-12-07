/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"

namespace {
struct OperationErrorMapping {
    DRW::OperationPhase phase;
    DRW::OperationCause cause;
    const char* code;
    const char* message;
};
}

namespace {
OperationErrorMapping mapOperationError(DRW::error value);
}

namespace {
OperationErrorMapping mapOperationError(DRW::error value){
    switch (value) {
    case DRW::BAD_UNKNOWN:
        return {DRW::OperationPhase::Argument,
                DRW::OperationCause::InvalidArgument,
                "invalid-argument", "an operation argument is invalid"};
    case DRW::BAD_OPEN:
        return {DRW::OperationPhase::Open, DRW::OperationCause::OpenFailure,
                "open-failure", "the input or output path could not be opened"};
    case DRW::BAD_VERSION:
        return {DRW::OperationPhase::Validation,
                DRW::OperationCause::UnsupportedVersion,
                "unsupported-version", "the requested or detected version is unsupported"};
    case DRW::BAD_READ_METADATA:
        return {DRW::OperationPhase::Metadata, DRW::OperationCause::ReadFailure,
                "read-metadata", "DWG metadata could not be read"};
    case DRW::BAD_READ_FILE_HEADER:
        return {DRW::OperationPhase::FileHeader, DRW::OperationCause::ReadFailure,
                "read-file-header", "the DWG file header could not be read"};
    case DRW::BAD_READ_HEADER:
        return {DRW::OperationPhase::Header, DRW::OperationCause::ReadFailure,
                "read-header", "the drawing header could not be read"};
    case DRW::BAD_READ_HANDLES:
        return {DRW::OperationPhase::Handles, DRW::OperationCause::ReadFailure,
                "read-handles", "the DWG handle map could not be read"};
    case DRW::BAD_READ_CLASSES:
        return {DRW::OperationPhase::Classes, DRW::OperationCause::ReadFailure,
                "read-classes", "the DWG classes section could not be read"};
    case DRW::BAD_READ_TABLES:
        return {DRW::OperationPhase::Tables, DRW::OperationCause::ReadFailure,
                "read-tables", "the drawing tables could not be read"};
    case DRW::BAD_READ_BLOCKS:
        return {DRW::OperationPhase::Blocks, DRW::OperationCause::ReadFailure,
                "read-blocks", "the drawing blocks could not be read"};
    case DRW::BAD_READ_ENTITIES:
        return {DRW::OperationPhase::Entities, DRW::OperationCause::ReadFailure,
                "read-entities", "the drawing entities could not be read"};
    case DRW::BAD_READ_OBJECTS:
        return {DRW::OperationPhase::Objects, DRW::OperationCause::ReadFailure,
                "read-objects", "the drawing objects could not be read"};
    case DRW::BAD_READ_SECTION:
        return {DRW::OperationPhase::RawSection, DRW::OperationCause::ReadFailure,
                "read-section", "a drawing section could not be read"};
    case DRW::BAD_CODE_PARSED:
        return {DRW::OperationPhase::Internal, DRW::OperationCause::ReadFailure,
                "code-parsed", "a group-code parser rejected the input"};
    case DRW::BAD_NONE:
        break;
    }
    return {DRW::OperationPhase::Internal,
            DRW::OperationCause::InternalFailure,
            "internal-failure", "an internal operation failure occurred"};
}
}

std::string dxfRW::toHexStr(std::uint32_t n){
    return DxfNumeric::formatHex(n);
}

std::string dxfRW::toHexStr(int n){
    return toHexStr(static_cast<std::uint32_t>(n));
}

DRW::Version dxfRW::getVersion() const {
    return version;
}

DRW::Version dxfRW::getSourceVersion() const {
    return m_sourceVersion;
}

bool dxfRW::getDxfReadContext(DxfReadContext& out) const noexcept {
    out={};
    if(!m_readTextObservationsActive||!reader)return false;
    out.sourceVersion=reader->getSourceVersion();out.codecVersion=static_cast<DRW::Version>(reader->getVersion());
    out.codecCodePage=reader->codePageView();out.binary=reader->isBinary();out.applyExtrusion=applyExt;
    out.textEncoding=reader->dxfTextEncoding();out.codePagePolicy=reader->dxfCodePagePolicy();
    out.hasDeclaration=header.hasDxfCodePageDeclaration();out.declaration=header.dxfCodePageDeclaration();
    out.compatibilityProfile=reader->classifierProfile()==DxfClassifierProfile::LibreCadMasterLegacy
        ?DxfCompatibilityProfile::LibreCadMasterLegacy:DxfCompatibilityProfile::StandaloneSafe;
    return true;
}

bool dxfRW::getDxfBlockSourceView(DxfBlockSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader)return false;
    const auto& p=reader->m_blockPublication;if(!p.phase||p.phase>11u)return false;
    out={static_cast<DxfBlockSourceView::Phase>(p.phase),p.blockHandle,p.blockRecord,p.scope,p.index,
        p.block,p.source,p.physical,p.delivery,p.event,p.entity,p.raw,p.pendingXdata,p.coordinateMask};return true;
}

bool dxfRW::getDxfLayoutSourceView(DxfLayoutSourceView& out) const noexcept {
    out={};
    if(!m_readTextObservationsActive||!reader)return false;
    const auto& view=reader->layoutPublication();if(!view.phase||view.phase>2u)return false;
    out={static_cast<DxfLayoutSourceView::Phase>(view.phase),view.model,view.source};return true;
}

bool dxfRW::getDxfTableSourceView(DxfTableSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader)return false;
    const auto& v=reader->tablePublication();if(!v.phase||v.phase>2u||!v.model||!v.source)return false;
    out={static_cast<DxfTableSourceView::Phase>(v.phase),v.model,v.source,v.inBlock};return true;
}

bool dxfRW::getDxfViewportSourceView(DxfViewportSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader)return false;
    const auto& p=reader->m_viewportPublication;const auto* model=dynamic_cast<const DRW_Viewport*>(p.model);
    if(!model||model->eType!=DRW::VIEWPORT)return false;
    out={model,p.inBlock,p.pendingXdata,p.coordinateMask};return true;
}

bool dxfRW::getDxfStructuralSourceView(DxfStructuralSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader)return false;
    const auto& view=reader->m_structuralPublication;
    if(!view.kind||view.kind>3u||!view.phase||view.phase>3u||!view.model||!view.source)return false;
    out={static_cast<DxfStructuralSourceView::Kind>(view.kind),static_cast<DxfStructuralSourceView::Phase>(view.phase),
        view.model,view.source,view.pendingXdata,view.coordinateMask};return true;
}

bool dxfRW::getDxfResourceSourceView(DxfResourceSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader)return false;
    const auto& v=reader->resourcePublication();
    if(!v.kind||v.kind>8u||!v.phase||v.phase>3u||!v.model||!v.source)return false;
    out={static_cast<DxfResourceSourceView::Kind>(v.kind),static_cast<DxfResourceSourceView::Phase>(v.phase),v.model,v.source,
        v.pendingXdata,v.coordinateMask,v.typedAvailable,v.payloadComplete};return true;
}

bool dxfRW::getDxfPlotStyleSourceView(DxfPlotStyleSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader)return false;
    const auto& v=reader->resourcePublication();
    if((v.kind!=9u&&v.kind!=10u)||!v.phase||v.phase>2u||!v.source)return false;
    if(v.kind==10u?(v.model||v.typedAvailable||v.phase!=2u):(!v.model||!v.typedAvailable))return false;
    out={v.kind==9u?DxfPlotStyleSourceView::Kind::DictionaryWithDefault:DxfPlotStyleSourceView::Kind::Placeholder,
        static_cast<DxfPlotStyleSourceView::Phase>(v.phase),v.model,v.source,v.pendingXdata,v.coordinateMask,v.typedAvailable,v.payloadComplete};return true;
}

bool dxfRW::getDxfRenderingSourceView(DxfRenderingSourceView& out) const noexcept {
    out={};
    if(!m_readTextObservationsActive||!reader||!reader->renderingPublication())return false;
    const auto& view=static_cast<const DxfRenderingPublication*>(reader->renderingPublication())->view;
    if((view.kind!=DxfRenderingSourceView::Kind::VisualStyle
        &&view.kind!=DxfRenderingSourceView::Kind::RenderSettings)
        ||(view.phase!=DxfRenderingSourceView::Phase::Typed
            &&view.phase!=DxfRenderingSourceView::Phase::Raw)
        ||!view.model||!view.source)return false;
    out=view;return true;
}

bool dxfRW::getDxfVisualStylePropertiesView(DxfVisualStylePropertiesView& out) const noexcept {
    out={};DxfRenderingSourceView view;
    if(!getDxfRenderingSourceView(view)||view.kind!=DxfRenderingSourceView::Kind::VisualStyle)return false;
    const auto* properties=static_cast<const DxfRenderingPublication*>(reader->renderingPublication())->visualProperties;
    if(!properties)return false;
    out={view.phase,static_cast<const DRW_VisualStyle*>(view.model),view.source,properties};return true;
}

bool dxfRW::getDxfObjectPhysicalSourceView(DxfObjectPhysicalSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader||!reader->objectPhysicalPublication())return false;
    DxfRenderingSourceView rendering;DxfStructuralSourceView structural;
    using V=DxfObjectPhysicalSourceView;
    if(getDxfRenderingSourceView(rendering)){
        out.kind=rendering.kind==DxfRenderingSourceView::Kind::VisualStyle?V::Kind::VisualStyle:V::Kind::RenderSettings;
        out.phase=rendering.phase==DxfRenderingSourceView::Phase::Typed?V::Phase::Typed:V::Phase::Raw;
        out.model=rendering.model;out.source=rendering.source;
    }else if(getDxfStructuralSourceView(structural)
        &&(structural.kind==DxfStructuralSourceView::Kind::RootDictionary||structural.kind==DxfStructuralSourceView::Kind::Dictionary)){
        out.kind=structural.kind==DxfStructuralSourceView::Kind::RootDictionary?V::Kind::RootDictionary:V::Kind::Dictionary;
        out.phase=structural.phase==DxfStructuralSourceView::Phase::Typed?V::Phase::Typed:
            structural.phase==DxfStructuralSourceView::Phase::Raw?V::Phase::Raw:V::Phase::Source;
        out.model=structural.model;out.source=structural.source;
    }else return false;
    const auto& capture=*static_cast<const dxfObjectPhysicalSource::Capture*>(reader->objectPhysicalPublication());
    out.status=capture.sourceStatus();out.physical=capture.source();
    if(out.status==DRW_DxfObjectPhysicalSource::Status::Complete
        &&(!out.physical||out.physical->name!=out.source->name)){out={};return false;}
    return true;
}

bool dxfRW::getDxfViewUcsSourceView(DxfViewUcsSourceView& out) const noexcept {
    out={};if(!m_readTextObservationsActive||!reader)return false;const auto& v=reader->resourcePublication();
    if((v.kind!=11u&&v.kind!=12u)||(v.phase!=1u&&v.phase!=3u)||!v.model||!v.source||!v.typedAvailable)return false;
    out={v.kind==11u?DxfViewUcsSourceView::Kind::View:DxfViewUcsSourceView::Kind::Ucs,
        static_cast<DxfViewUcsSourceView::Phase>(v.phase),v.model,v.source,v.pendingXdata,v.coordinateMask,v.payloadComplete};return true;
}

bool dxfRW::getDxfDictionaryRawDelivery(bool& delivered) const noexcept {
    delivered=false;
    if(!m_readTextObservationsActive||!reader)return false;
    const auto& view=reader->m_structuralPublication;
    if(view.kind!=3u||view.phase!=1u||!view.model||!view.source)return false;
    delivered=view.rawCallbackDelivered;return true;
}

const DRW_DxfIdentitySource* dxfRW::getDxfIdentitySourceView() const noexcept {
    return m_readTextObservationsActive&&reader?reader->m_identityPublication:nullptr;
}

DRW::error dxfRW::getError() const{
    return error;
}

void dxfRW::beginOperationDiagnostic(DRW::OperationKind kind) {
    m_lastDiagnostic = {};
    m_lastDiagnostic.operation = kind;
}

void dxfRW::recordOperationDiagnostic(
    DRW::OperationPhase phase, DRW::OperationCause cause, const char* code,
    const char* message, std::uint64_t offset, bool hasOffset,
    std::uint32_t handle, bool hasHandle, bool secondary) {
    if ((!secondary && m_lastDiagnostic.failed())
        || (secondary && m_lastDiagnostic.secondary.size()
            >= DRW::OperationDiagnostic::MaxSecondaryEntries))
        return;
    try {
        DRW::OperationDiagnosticEntry entry;
        entry.phase = phase;
        entry.cause = cause;
        entry.code = code == nullptr ? std::string{} : std::string{code};
        entry.message = message == nullptr ? std::string{} : std::string{message};
        entry.offset = offset;
        entry.handle = handle;
        entry.hasOffset = hasOffset;
        entry.hasHandle = hasHandle;
        if (secondary) {
            if (m_lastDiagnostic.secondary.size()
                < DRW::OperationDiagnostic::MaxSecondaryEntries)
                m_lastDiagnostic.secondary.push_back(std::move(entry));
            return;
        }
        m_lastDiagnostic.phase = phase;
        m_lastDiagnostic.cause = cause;
        m_lastDiagnostic.code = std::move(entry.code);
        m_lastDiagnostic.message = std::move(entry.message);
        m_lastDiagnostic.offset = offset;
        m_lastDiagnostic.handle = handle;
        m_lastDiagnostic.hasOffset = hasOffset;
        m_lastDiagnostic.hasHandle = hasHandle;
    } catch (...) {
        // Diagnostic text is optional under allocation pressure. Preserve the
        // first failure's scalar evidence without allocating while reporting
        // the original error (including from write()'s exception handlers).
        if (!secondary && !m_lastDiagnostic.failed()) {
            m_lastDiagnostic.phase = phase;
            m_lastDiagnostic.cause = cause;
            m_lastDiagnostic.code.clear();
            m_lastDiagnostic.message.clear();
            m_lastDiagnostic.offset = offset;
            m_lastDiagnostic.handle = handle;
            m_lastDiagnostic.hasOffset = hasOffset;
            m_lastDiagnostic.hasHandle = hasHandle;
        }
    }
}

void dxfRW::recordOperationDiagnosticForError(DRW::error value) {
    if (value == DRW::BAD_NONE)
        return;
    const OperationErrorMapping mapped = mapOperationError(value);
    recordOperationDiagnostic(mapped.phase, mapped.cause, mapped.code,
                              mapped.message);
}

void dxfRW::recordInvalidRawHandleDiagnostic() {
    if (reader == nullptr)
        return;
    const int invalidHandleCode = reader->lastInvalidHandleCode();
    if (invalidHandleCode == 0)
        return;
    recordOperationDiagnostic(
        DRW::OperationPhase::Validation,
        DRW::OperationCause::ValidationFailure,
        "invalid-handle",
        invalidHandleCode == DRW::dxfCode::HANDLE
            ? "a DXF raw record contains an invalid self handle"
            : "a DXF raw record contains an invalid handle reference");
}

DRW_OperationDiagnostic dxfRW::getLastDiagnostic() const {
    DRW_OperationDiagnostic result = m_lastDiagnostic;
    if (!result.failed() && error != DRW::BAD_NONE) {
        const OperationErrorMapping mapped = mapOperationError(error);
        result.phase = mapped.phase;
        result.cause = mapped.cause;
        result.code = mapped.code;
        result.message = mapped.message;
    }
    return result;
}

DRW_DxfTextReadObservations dxfRW::getTextReadObservations() const noexcept {
    return m_readTextObservationsActive && reader != nullptr
        ? reader->textReadObservations() : m_textReadObservations;
}

bool dxfRW::setError(const DRW::error lastError){
    if (reader != nullptr && reader->retainedByteBudget() != nullptr
        && reader->retainedByteBudget()->exceeded()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation, DRW::OperationCause::ResourceLimit,
            "dxf-retained-byte-budget",
            "the aggregate DXF retained-byte budget was exhausted");
        error = DRW::BAD_CODE_PARSED;
    } else if (m_readTokenBudgetActive && reader != nullptr
        && reader->tokenByteBudgetExceeded()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation, DRW::OperationCause::ResourceLimit,
            "dxf-token-byte-budget", "a DXF token exceeded its raw-byte budget");
        error = DRW::BAD_CODE_PARSED;
    } else if (m_readInputByteBudgetActive && reader != nullptr
               && reader->inputByteBudgetExceeded()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation, DRW::OperationCause::ResourceLimit,
            "dxf-input-byte-budget",
            "the aggregate DXF logical-input byte budget was exhausted");
        error = DRW::BAD_CODE_PARSED;
    } else if (m_readDecodeWorkBudgetActive && reader != nullptr
               && reader->decodeWorkBudgetExceeded()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation, DRW::OperationCause::ResourceLimit,
            "dxf-decode-work-budget",
            "the aggregate deterministic DXF decode-work budget was exhausted");
        error = DRW::BAD_CODE_PARSED;
    } else if (reader != nullptr
               && reader->typedVariantNodeBudgetExceeded()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation, DRW::OperationCause::ResourceLimit,
            "dxf-typed-variant-node-budget",
            "the aggregate typed DXF variant-node budget was exhausted");
        error = DRW::BAD_CODE_PARSED;
    } else {
        error = lastError;
    }
    recordOperationDiagnosticForError(error);
    return (DRW::BAD_NONE == error);
}

bool dxfRW::failDxfReadBudget() {
    if (reader == nullptr)
        return false;
    if (m_readTokenBudgetActive && reader->tokenByteBudgetExceeded()) {
        setError(DRW::BAD_CODE_PARSED);
        return true;
    }
    if (m_readInputByteBudgetActive && reader->inputByteBudgetExceeded()) {
        setError(DRW::BAD_CODE_PARSED);
        return true;
    }
    if (m_readDecodeWorkBudgetActive && reader->decodeWorkBudgetExceeded()) {
        setError(DRW::BAD_CODE_PARSED);
        return true;
    }
    if (reader->typedVariantNodeBudgetExceeded()) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ResourceLimit,
            "dxf-typed-variant-node-budget",
            "the aggregate typed DXF variant-node budget was exhausted");
        setError(DRW::BAD_CODE_PARSED);
        return true;
    }
    if (!reader->recordBudgetExceeded())
        return false;
    recordOperationDiagnostic(
        DRW::OperationPhase::Validation,
        DRW::OperationCause::ResourceLimit,
        "dxf-record-budget",
        "the aggregate DXF read-record budget was exhausted");
    setError(DRW::BAD_CODE_PARSED);
    return true;
}

bool dxfRW::failDxfReadRetainedBudget() {
    recordOperationDiagnostic(
        DRW::OperationPhase::Validation,
        DRW::OperationCause::ResourceLimit,
        "dxf-retained-byte-budget",
        "the aggregate DXF retained-byte budget was exhausted");
    setError(DRW::BAD_CODE_PARSED);
    return false;
}

void dxfRW::beginDxfReadRetainedBudget() {
    auto nextBudget = std::make_shared<DxfReadRetainedBudget>(
        m_dxfReadRetainedByteBudget);
    if (m_activeDxfReadRetainedBudget != nullptr
        && m_dxfHeaderCommentRetainedBytes != 0) {
        m_activeDxfReadRetainedBudget->release(
            m_dxfHeaderCommentRetainedBytes);
    }
    m_dxfHeaderCommentRetainedBytes = 0;
    m_activeDxfReadRetainedBudget = std::move(nextBudget);
}

bool dxfRW::appendDxfReadHeaderComment(const std::string& comment) {
    if (reader == nullptr || m_activeDxfReadRetainedBudget == nullptr) {
        header.addComment(comment);
        return true;
    }

    const std::size_t maxSize = std::numeric_limits<std::size_t>::max();
    if (comment.size() > maxSize / 2u)
        return failDxfReadRetainedBudget();
    const std::size_t oldSize = m_dxfHeaderCommentRetainedBytes;
    const std::size_t separator = oldSize == 0 ? 0u : 1u;
    if (oldSize > maxSize - separator
        || comment.size() > maxSize - oldSize - separator)
        return failDxfReadRetainedBudget();
    const std::size_t newSize = oldSize + separator + comment.size();

    // readRec has already charged the decoded value and original spelling.
    // Reserve the separately accumulated header copy before constructing it.
    if (!m_activeDxfReadRetainedBudget->reserve(newSize))
        return failDxfReadRetainedBudget();
    try {
        header.appendComment(comment);
    } catch (...) {
        m_activeDxfReadRetainedBudget->release(newSize);
        throw;
    }
    if (oldSize != 0)
        m_activeDxfReadRetainedBudget->release(oldSize);
    m_dxfHeaderCommentRetainedBytes = newSize;
    return true;
}

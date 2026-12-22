// SPDX-License-Identifier: GPL-2.0-or-later
#include "support/dwg_source_verifiers.h"
#include "dx_dwg_source_verifiers.h"
#include "drw_interface.h"
#include "intern/dwgreader.h"
#include "intern/dwgbuffer.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwg_ac1024_planar_line_wire.h"
#include "intern/dwg_ac1024_space_block_wire.h"
#include "intern/dx_raster_dwg_wire.h"
#include "intern/dwgsafety.h"
#include "intern/drw_textcodec.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

bool DRW_DwgBlockRecordTestAccess::parse(
    DRW_Block_Record &record, const std::vector<std::uint8_t> &bytes,
    std::uint32_t handleBits) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBuffer buffer(bytes.data(), bytes.size(), &codec);
    if (!record.parseDwg(DRW::AC1024, &buffer, handleBits) || !buffer.isGood())
        return false;
    record.setDwgCommonLinkTailValidated(true);
    return true;
}
bool DRW_DwgBlockRecordTestAccess::sameFrameLayout(
    const DRW_Block_Record &left, const DRW_Block_Record &right) noexcept {
    return left.oType == right.oType && left.objSize == right.objSize &&
           left.handleStreamBitSize == right.handleStreamBitSize;
}
void DRW_DwgBlockRecordTestAccess::changeBlockHandle(DRW_Block_Record &record) {
    ++record.block;
}
void DRW_DwgBlockRecordTestAccess::changeEndHandle(DRW_Block_Record &record) {
    ++record.endBlock;
}
void DRW_DwgBlockRecordTestAccess::changeEntityHandle(DRW_Block_Record &record) {
    if (!record.entMap.empty()) ++record.entMap.front();
}
std::uint32_t DRW_DwgBlockRecordTestAccess::block(
    const DRW_Block_Record &record) { return record.block; }
std::uint32_t DRW_DwgBlockRecordTestAccess::end(
    const DRW_Block_Record &record) { return record.endBlock; }
std::uint32_t DRW_DwgBlockRecordTestAccess::entity(
    const DRW_Block_Record &record) {
    return record.entMap.empty() ? 0u : record.entMap.front();
}
std::uint32_t DRW_DwgBlockRecordTestAccess::firstEntity(
    const DRW_Block_Record &record) { return record.firstEH; }
std::uint32_t DRW_DwgBlockRecordTestAccess::lastEntity(
    const DRW_Block_Record &record) { return record.lastEH; }
const std::vector<std::uint32_t> &DRW_DwgBlockRecordTestAccess::entities(
    const DRW_Block_Record &record) { return record.entMap; }
const std::vector<DRW_DwgSubrecordRange> &DRW_DwgBlockRecordTestAccess::handleSpans(
    const DRW_Block_Record &record) { return record.m_dwgHandleFieldSpans; }

namespace dwgEvidenceTests {

namespace {
class BlockRecordParser final : public DRW_Block_Record {
public:
    using DRW_Block_Record::parseDwg;
};
class PlotSettingsParser final : public DRW_PlotSettings {
public:
    using DRW_PlotSettings::parseDwg;
};
class DictionaryParser final : public DRW_Dictionary {
public:
    using DRW_Dictionary::parseDwg;
};
class XRecordParser final : public DRW_XRecord {
public:
    using DRW_XRecord::parseDwg;
};
class SortEntsParser final : public DRW_SortEntsTable {
public:
    using DRW_SortEntsTable::parseDwg;
};
} // namespace

Ac1024BlockNameProfile inspectAc1024DwgSourceName(
    const DRW_Block_Record &record,
    const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
    using Profile = Ac1024BlockNameProfile;
    using dx_raster_wire::detail::Bits;
    const auto fail = Profile::Unmatched;
    if (source.kind != DRW_DwgAc1024PlanarSource::Kind::BlockRecord ||
        source.blockRecord != &record || source.line || !source.body ||
        record.handle == DRW::NoHandle || record.handle != source.handle || record.tType != DRW::BLOCK_RECORD ||
        (source.offsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile &&
         source.offsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer) ||
        publication.m_version != DRW::AC1024 || !publication.m_hasSourceLocation ||
        publication.m_handle != record.handle || publication.m_sourceOffset != source.offset ||
        publication.m_sourceMapOrdinal != source.ordinal ||
        publication.m_sourceOffsetSpace != source.offsetSpace ||
        publication.m_encodedType != DRW::DwgBlockRecordObjectType ||
        publication.m_resolvedType != DRW::DwgBlockRecordObjectType ||
        publication.m_isEntity || publication.m_isCustomClass ||
        publication.m_recordName != "block record" || !publication.m_className.empty() ||
        publication.m_classStreamOrdinal || !publication.m_controlHandles.empty() ||
        publication.m_carrier != DRW_DwgFramePublication::Carrier::Typed)
        return fail;
    const bool model = record.name == "*Model_Space";
    const bool paper = record.name == "*Paper_Space";
    if (!model && !paper) return fail;

    Profile profile = fail;
    std::uint32_t dataEnd = 0u, stringStart = 0u;
    // These exact pre-string prefixes are observed controls, not a claim to
    // classify arbitrary BLOCK_HEADER bodies. The self value is checked
    // separately below, so its one-byte payload may differ.
    bool prefixExplicit = false;
    if (model && source.body->size() == 51u && source.bodyBitSize == 88u) {
        profile = Profile::TerminatedSixZeroTail; dataEnd = 320u; stringStart = 75u;
        prefixExplicit = true;
    } else if (paper && source.body->size() == 48u && source.bodyBitSize == 72u) {
        profile = Profile::TerminatedSixZeroTail; dataEnd = 312u; stringStart = 67u;
        prefixExplicit = true;
    } else if (model && source.body->size() == 51u && source.bodyBitSize == 110u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 298u; stringStart = 75u;
    } else if (paper && source.body->size() == 47u && source.bodyBitSize == 86u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 290u; stringStart = 67u;
    } else if (model && source.body->size() == 49u && source.bodyBitSize == 94u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 298u; stringStart = 75u;
        prefixExplicit = true;
    } else if (paper && source.body->size() == 46u && source.bodyBitSize == 78u) {
        profile = Profile::UnterminatedNoTail; dataEnd = 290u; stringStart = 67u;
        prefixExplicit = true;
    } else return fail;
    if (source.body->size() * 8u - source.bodyBitSize != dataEnd) return fail;
    const auto *bytes = source.body->data();
    Bits prefix{bytes, 0u, stringStart};
    const auto tag = prefix.take(2u);
    const auto type = tag == 0u ? prefix.take(8u) : 0u;
    const auto self = dx_raster_wire::detail::handle(prefix, 0u, 0u, true);
    if (!prefix.good || tag != 0u || type != DRW::DwgBlockRecordObjectType ||
        self.length != 1u || self.value != record.handle || prefix.pos != 26u)
        return fail;
    if (!dwg_ac1024_space_block_wire::matchesPrefix(bytes, stringStart,
            model, prefixExplicit, true)) return fail;
    try {
        dwgBuffer buffer(bytes, source.body->size());
        std::uint64_t start = 0u, end = 0u;
        if (!buffer.getR2007StringStreamBounds(dataEnd, start, end) ||
            start != stringStart || end != dataEnd - 17u)
            return fail;
        Bits footer{bytes, dataEnd - 17u, dataEnd};
        const auto expectedSize = profile == Profile::TerminatedSixZeroTail ? 228u : 206u;
        if (footer.little(2u) != expectedSize || footer.take(1u) != 1u || !footer.good)
            return fail;
        Bits strings{bytes, stringStart, dataEnd - 17u};
        const bool terminated = profile == Profile::TerminatedSixZeroTail;
        if (strings.take(2u) != 1u || strings.take(8u) != (terminated ? 13u : 12u))
            return fail;
        for (const char c : record.name)
            if (strings.little(2u) != static_cast<unsigned char>(c)) return fail;
        if ((terminated && strings.little(2u) != 0u) ||
            strings.take(2u) != 2u || strings.take(2u) != 2u ||
            (terminated && strings.take(6u) != 0u) || !strings.good || strings.pos != strings.end)
            return fail;
        return profile;
    } catch (...) { return fail; }
}

bool matchesAc1024DwgObservedRecord(
    const DRW_Block_Record &record,
    const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
    using Profile = Ac1024BlockNameProfile;
    using dx_raster_wire::detail::Bits;
    const auto &entityHandles = DRW_DwgBlockRecordTestAccess::entities(record);
    const auto &handleSpans = DRW_DwgBlockRecordTestAccess::handleSpans(record);
    if (!source.body || source.body->size() > 51u || !record.extData.empty() ||
        !record.appData.empty() || !record.reactorHandles.empty() || !record.pendingAppIdResolutions.empty() ||
        !record.pendingLayerRefResolutions.empty() || !record.previewData.empty() ||
        !record.insertHandles.empty() || entityHandles.size() > 1u || handleSpans.size() > 6u ||
        !std::all_of(handleSpans.begin(), handleSpans.end(),
                     [](const DRW_DwgSubrecordRange &span) { return span.m_name.size() <= 16u; }))
        return false;
    const auto profile = inspectAc1024DwgSourceName(record, source, publication);
    if (profile == Profile::Unmatched) return false;
    const bool terminated = profile == Profile::TerminatedSixZeroTail;
    const bool model = record.name == "*Model_Space";
    const bool explicitXdict = terminated ||
        (model ? source.body->size() == 49u : source.body->size() == 46u);
    if (!record.hasDwgCommonLinkTail() || !publication.m_commonHandleDataValidated ||
        publication.m_commonLinkEvidence != DRW_DwgCommonLinkEvidence::Validated ||
        record.parentHandle == DRW::NoHandle || publication.m_parentHandle != record.parentHandle ||
        record.reactorCount() != 0 || publication.m_numReactors != 0 ||
        !publication.m_reactorHandles.empty() || record.extensionDictionaryFlag() != (explicitXdict ? 0u : 1u) ||
        publication.m_xDictFlag != record.extensionDictionaryFlag() || record.xDictHandle != DRW::NoHandle ||
        publication.m_xDictHandle != DRW::NoHandle || record.hasDataStorageBinaryData() ||
        entityHandles.size() != (model ? 1u : 0u) ||
        DRW_DwgBlockRecordTestAccess::block(record) == DRW::NoHandle ||
        DRW_DwgBlockRecordTestAccess::end(record) == DRW::NoHandle ||
        (model && entityHandles.front() == DRW::NoHandle) ||
        (explicitXdict ? record.layoutHandle != DRW::NoHandle : record.layoutHandle == DRW::NoHandle))
        return false;
    try {
        // Reuse the ordinary typed decoder; the separate fixed-span checks
        // below close its intentionally permissive pre-handle/handle ends.
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        codec.resetAccumulatedDecodeIssues();
        dwgBuffer body(source.body->data(), source.body->size(), &codec);
        BlockRecordParser parsed;
        if (!parsed.parseDwg(DRW::AC1024, &body, source.bodyBitSize) || !body.isGood() ||
            codec.accumulatedDecodeIssues() != 0u)
            return false;
        const auto sameDouble = [](double a, double b) noexcept {
            return std::memcmp(&a, &b, sizeof(a)) == 0;
        };
        const auto sameHandle = [](const dwgHandle &a, const dwgHandle &b) noexcept {
            return a.code == b.code && a.rawCode == b.rawCode && a.size == b.size &&
                   a.ref == b.ref && a.ref64 == b.ref64;
        };
        if (parsed.tType != record.tType || parsed.handle != record.handle || parsed.parentHandle != record.parentHandle ||
            !parsed.extData.empty() || !parsed.appData.empty() ||
            !parsed.pendingAppIdResolutions.empty() || !parsed.pendingLayerRefResolutions.empty() ||
            parsed.name != record.name || parsed.flags != record.flags || parsed.xrefUnloaded != record.xrefUnloaded ||
            parsed.xrefIndex != record.xrefIndex || !sameDouble(parsed.basePoint.x, record.basePoint.x) ||
            !sameDouble(parsed.basePoint.y, record.basePoint.y) || !sameDouble(parsed.basePoint.z, record.basePoint.z) ||
            parsed.xrefPath != record.xrefPath || parsed.description != record.description ||
            parsed.previewData != record.previewData || parsed.insUnits != record.insUnits ||
            parsed.canExplode != record.canExplode || parsed.blockScaling != record.blockScaling ||
            parsed.layoutHandle != record.layoutHandle || !sameHandle(parsed.xrefBlockHandle, record.xrefBlockHandle) ||
            parsed.insertCount != record.insertCount || parsed.insertHandles != record.insertHandles ||
            DRW_DwgBlockRecordTestAccess::block(parsed) !=
                DRW_DwgBlockRecordTestAccess::block(record) ||
            DRW_DwgBlockRecordTestAccess::end(parsed) !=
                DRW_DwgBlockRecordTestAccess::end(record) ||
            DRW_DwgBlockRecordTestAccess::entities(parsed) != entityHandles ||
            DRW_DwgBlockRecordTestAccess::firstEntity(parsed) !=
                DRW_DwgBlockRecordTestAccess::firstEntity(record) ||
            DRW_DwgBlockRecordTestAccess::lastEntity(parsed) !=
                DRW_DwgBlockRecordTestAccess::lastEntity(record) ||
            parsed.reactorHandles != record.reactorHandles || parsed.reactorCount() != record.reactorCount() ||
            parsed.xDictHandle != record.xDictHandle || parsed.extensionDictionaryFlag() != record.extensionDictionaryFlag() ||
            parsed.hasDataStorageBinaryData() != record.hasDataStorageBinaryData() ||
            !DRW_DwgBlockRecordTestAccess::sameFrameLayout(parsed, record) ||
            DRW_DwgBlockRecordTestAccess::handleSpans(parsed).size() !=
                handleSpans.size())
            return false;
        for (std::size_t i = 0; i < handleSpans.size(); ++i) {
            const auto &a = DRW_DwgBlockRecordTestAccess::handleSpans(parsed)[i];
            const auto &b = handleSpans[i];
            if (a.m_name != b.m_name || a.m_startBit != b.m_startBit || a.m_bitSize != b.m_bitSize ||
                a.m_version != b.m_version || a.m_count != b.m_count ||
                a.m_parseComplete != b.m_parseComplete || a.m_rawHandleCode != b.m_rawHandleCode)
                return false;
        }
        const auto total = static_cast<std::uint32_t>(source.body->size() * 8u);
        Bits refs{source.body->data(), total - source.bodyBitSize, total};
        const auto token = [&](std::uint8_t role, std::uint8_t size, std::uint32_t expected) {
            const auto value = dx_raster_wire::detail::handle(refs, role, record.handle);
            return refs.good && value.role == role && value.length == size && value.value == expected;
        };
        if (!token(DRW::DwgSoftPointer, 1u, record.parentHandle) ||
            (explicitXdict && !token(DRW::DwgHardOwnership, 0u, 0u)) ||
            !token(DRW::DwgHardPointer, 0u, 0u) ||
            !token(DRW::DwgHardOwnership, 1u,
                   DRW_DwgBlockRecordTestAccess::block(record)) ||
            (model && !token(DRW::DwgHardOwnership, explicitXdict ? 1u : 2u,
                             entityHandles.front())) ||
            !token(DRW::DwgHardOwnership, 1u,
                   DRW_DwgBlockRecordTestAccess::end(record)) ||
            !token(DRW::DwgHardPointer, explicitXdict ? 0u : 2u, record.layoutHandle))
            return false;
        const auto padding = refs.end - refs.pos;
        return padding == (terminated ? 0u : 6u) && refs.take(padding) == 0u && refs.good;
    } catch (...) { return false; }
}

bool matchesAc1015RawNoEed(
    const DRW_PlotSettings &settings,
        const DRW_UnsupportedObject& raw) noexcept {
    const auto asciiText = [](const std::string& text) {
        return std::all_of(text.begin(), text.end(), [](unsigned char ch) {
            return ch >= 0x20u && ch <= 0x7eu;
        });
    };
    if (raw.m_version != DRW::AC1015 || raw.m_isEntity || !raw.m_isCustomClass
        || !raw.m_hasClassDefinition || raw.m_recordName != "PLOTSETTINGS"
        || raw.m_className != "AcDbPlotSettings" || raw.m_objectType < 500
        || raw.m_objectType > std::numeric_limits<std::uint16_t>::max()
        || raw.m_handle == 0 || raw.m_handle != settings.handle
        || raw.m_parentHandle == 0 || raw.m_parentHandle != settings.parentHandle
        || !drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
        || !raw.m_commonHandleDataValidated || !settings.hasDwgCommonLinkTail()
        || raw.m_numReactors != 0 || !raw.m_reactorHandles.empty()
        || settings.reactorCount() != 0 || !settings.reactorHandles.empty()
        || raw.m_xDictHandle != 0 || settings.xDictHandle != 0
        || raw.m_xDictFlag != settings.extensionDictionaryFlag()
        || raw.m_hasDataStorage || settings.hasDataStorageBinaryData()
        || !settings.extData.empty() || !settings.appData.empty()
        || !settings.dwgEedAppIdReferences.empty() || !settings.dwgEedLayerReferences.empty()
        || !settings.pendingAppIdResolutions.empty() || !settings.pendingLayerRefResolutions.empty()
        || raw.m_rawBytes.empty() || raw.m_objectSize != raw.m_rawBytes.size()
        || !asciiText(settings.pageSetupName) || !asciiText(settings.printerConfig)
        || !asciiText(settings.paperSize) || !asciiText(settings.plotViewName)
        || !asciiText(settings.currentStyleSheet))
        return false;
    try {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1015, false);
        codec.resetAccumulatedDecodeIssues();
        dwgBuffer input(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
        dwgBuffer typeProbe = input.forkIndependent();
        if (typeProbe.getObjType(DRW::AC1015) != raw.m_objectType
            || !typeProbe.isGood())
            return false;
        PlotSettingsParser parsed;
        if (!parsed.parseDwg(DRW::AC1015, &input, raw.m_bodyBitSize)
            || !input.isGood() || codec.accumulatedDecodeIssues() != 0u
            || !parsed.hasDwgCommonLinkTail() || parsed.handle != settings.handle
            || parsed.parentHandle != settings.parentHandle || parsed.xDictHandle != 0
            || parsed.reactorCount() != 0 || !parsed.reactorHandles.empty()
            || parsed.extensionDictionaryFlag() != settings.extensionDictionaryFlag()
            || parsed.hasDataStorageBinaryData() || !parsed.extData.empty()
            || !parsed.appData.empty() || !parsed.pendingAppIdResolutions.empty()
            || !parsed.pendingLayerRefResolutions.empty())
            return false;
        return parsed.name == settings.name && parsed.flags == settings.flags
            && parsed.pageSetupName == settings.pageSetupName
            && parsed.printerConfig == settings.printerConfig
            && parsed.plotLayoutFlags == settings.plotLayoutFlags
            && parsed.marginLeft == settings.marginLeft && parsed.marginBottom == settings.marginBottom
            && parsed.marginRight == settings.marginRight && parsed.marginTop == settings.marginTop
            && parsed.paperWidth == settings.paperWidth && parsed.paperHeight == settings.paperHeight
            && parsed.paperSize == settings.paperSize
            && parsed.plotOriginX == settings.plotOriginX && parsed.plotOriginY == settings.plotOriginY
            && parsed.paperUnits == settings.paperUnits && parsed.plotRotation == settings.plotRotation
            && parsed.plotType == settings.plotType
            && parsed.windowMinX == settings.windowMinX && parsed.windowMinY == settings.windowMinY
            && parsed.windowMaxX == settings.windowMaxX && parsed.windowMaxY == settings.windowMaxY
            && parsed.plotViewName == settings.plotViewName
            && parsed.realWorldUnits == settings.realWorldUnits && parsed.drawingUnits == settings.drawingUnits
            && parsed.currentStyleSheet == settings.currentStyleSheet
            && parsed.scaleType == settings.scaleType && parsed.scaleFactor == settings.scaleFactor
            && parsed.paperImageOriginX == settings.paperImageOriginX
            && parsed.paperImageOriginY == settings.paperImageOriginY
            && parsed.shadePlotMode == settings.shadePlotMode
            && parsed.shadePlotResLevel == settings.shadePlotResLevel
            && parsed.shadePlotCustomDPI == settings.shadePlotCustomDPI
            && parsed.plotViewHandle.ref == settings.plotViewHandle.ref
            && parsed.shadePlotHandle.ref == settings.shadePlotHandle.ref;
    } catch (...) {
        return false;
    }
}

bool matchesAc1024DwgFrame(
    const DRW_Dictionary &dictionary,
    const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication,
    const DRW_DwgDictionaryMembership &membership) noexcept {
    // Bound this public verifier independently of the caller's allocations.
    // EED, reactors, extension dictionaries and DataStorage need additional
    // dependency evidence and are deliberately outside this first profile.
    constexpr std::size_t maxFrameBytes = 4u * 1024u * 1024u;
    if (raw.m_version != DRW::AC1024 || raw.m_objectType != DRW_Dictionary::kDwgFixedType
        || raw.m_handle == 0u || raw.m_handle == DRW::NoHandle
        || raw.m_isEntity || raw.m_isCustomClass || raw.m_hasClassDefinition
        || !raw.m_recordName.empty() || !raw.m_className.empty()
        || !raw.m_classAppName.empty() || raw.m_hasDataStorage
        || raw.m_rawBytes.empty() || raw.m_rawBytes.size() > maxFrameBytes
        || raw.m_rawBytes.size() != raw.m_objectSize
        || raw.m_bodyBitSize > static_cast<std::uint64_t>(raw.m_objectSize) * 8u
        || raw.m_objectOffset > (std::numeric_limits<std::uint32_t>::max)()
        || !raw.m_commonHandleDataValidated
        || !drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
        || raw.m_parentHandle == 0u || raw.m_parentHandle == DRW::NoHandle
        || raw.m_numReactors != 0 || !raw.m_reactorHandles.empty()
        || raw.m_xDictFlag != 1u || raw.m_xDictHandle != 0u)
        return false;

    if (publication.m_version != raw.m_version
        || publication.m_handle != raw.m_handle
        || !publication.m_hasSourceLocation
        || (publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
            && publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || publication.m_sourceOffset != raw.m_objectOffset
        || publication.m_encodedType != DRW_Dictionary::kDwgFixedType
        || publication.m_resolvedType != DRW_Dictionary::kDwgFixedType
        || publication.m_isEntity || publication.m_isCustomClass
        || !publication.m_recordName.empty() || !publication.m_className.empty()
        || publication.m_classStreamOrdinal.has_value()
        || !publication.m_controlHandles.empty()
        || publication.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
        || !publication.m_commonHandleDataValidated
        || publication.m_commonLinkEvidence != raw.m_commonLinkEvidence
        || publication.m_parentHandle != raw.m_parentHandle
        || publication.m_numReactors != 0 || !publication.m_reactorHandles.empty()
        || publication.m_xDictFlag != 1u || publication.m_xDictHandle != 0u)
        return false;

    if (membership.m_version != raw.m_version
        || membership.m_dictionaryHandle != raw.m_handle
        || !membership.m_complete || !membership.m_hasSourceLocation
        || membership.m_sourceOffset != publication.m_sourceOffset
        || membership.m_sourceMapOrdinal != publication.m_sourceMapOrdinal
        || membership.m_sourceOffsetSpace != publication.m_sourceOffsetSpace
        || membership.m_entries.size() > DRW_Dictionary::kMaxEntries
        || dictionary.tType != DRW::DICTIONARY || !dictionary.hasCompleteDwgEntries() || dictionary.countCap
        || !dictionary.appData.empty() || !dictionary.extData.empty()
        || !dictionary.pendingAppIdResolutions.empty() || !dictionary.pendingLayerRefResolutions.empty())
        return false;

    try {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        codec.resetAccumulatedDecodeIssues();
        dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
        dwgBuffer typeProbe = body.forkIndependent();
        if (typeProbe.getObjType(DRW::AC1024) != DRW_Dictionary::kDwgFixedType
            || !typeProbe.isGood())
            return false;
        DictionaryParser parsed;
        if (!parsed.parseDwg(DRW::AC1024, &body, raw.m_bodyBitSize)
            || !body.isGood() || codec.accumulatedDecodeIssues() != 0u
            || parsed.tType != dictionary.tType || parsed.handle != dictionary.handle
            || parsed.handle != raw.m_handle || parsed.parentHandle != dictionary.parentHandle
            || static_cast<std::uint32_t>(parsed.parentHandle) != raw.m_parentHandle
            || parsed.name != dictionary.name || parsed.flags != dictionary.flags
            || parsed.xDictHandle != dictionary.xDictHandle || parsed.xDictHandle != raw.m_xDictHandle
            || !parsed.reactorHandles.empty() || parsed.reactorCount() != 0
            || parsed.reactorHandles != dictionary.reactorHandles || parsed.reactorCount() != dictionary.reactorCount()
            || parsed.extensionDictionaryFlag() != 1u
            || parsed.extensionDictionaryFlag() != dictionary.extensionDictionaryFlag()
            || parsed.hasDataStorageBinaryData() || dictionary.hasDataStorageBinaryData()
            || parsed.hasDwgCommonLinkTail() != dictionary.hasDwgCommonLinkTail()
            || !parsed.appData.empty() || !parsed.extData.empty()
            || !parsed.pendingAppIdResolutions.empty()
            || !parsed.pendingLayerRefResolutions.empty()
            || !parsed.hasCompleteDwgEntries() || parsed.countCap
            || parsed.cloning != dictionary.cloning || parsed.hardOwner != dictionary.hardOwner
            || parsed.m_entries.size() != dictionary.m_entries.size()
            || parsed.m_entries.size() != membership.m_entries.size())
            return false;
        for (std::size_t i = 0; i < parsed.m_entries.size(); ++i) {
            const auto &a = parsed.m_entries[i];
            const auto &b = dictionary.m_entries[i];
            const auto &receipt = membership.m_entries[i];
            if (a.m_name != b.m_name || a.m_handle != b.m_handle
                || a.m_dxfHandleCode != b.m_dxfHandleCode
                || a.m_name != receipt.m_name || a.m_handle != receipt.m_handle)
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool matchesAc1024EmptyDwgFrameExact(
    const DRW_Dictionary &dictionary,
    const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication,
    const DRW_DwgDictionaryMembership &membership) noexcept {
    // Keep the broader correlation API unchanged. This additional proof is
    // limited to the independently observed empty AC1024 shape with an
    // absolute soft-pointer parent.
    if (!dictionary.m_entries.empty() || dictionary.cloning != 1 || dictionary.hardOwner != 0
        || raw.m_rawBytes.size() != 9u || raw.m_bodyBitSize != 20u
        || !matchesAc1024DwgFrame(dictionary, raw, publication, membership))
        return false;

    using namespace dx_raster_wire::detail;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    if (raw.m_bodyBitSize >= total) return false;
    const auto bodyEnd = total - raw.m_bodyBitSize;
    Bits body{raw.m_rawBytes.data(), 0u, bodyEnd};
    const auto tag = body.take(2u);
    const auto type = tag == 0u ? body.take(8u)
        : tag == 1u ? body.take(8u) + 0x1f0u : body.little(2u);
    const auto self = dx_raster_wire::detail::handle(body, 0u, 0u, true);
    if (!body.good || tag != 0u || type != DRW_Dictionary::kDwgFixedType
        || self.length != 1u || self.value != raw.m_handle || body.pos != 26u
        || body.shortValue() != 0u || body.pos != 28u
        || body.longValue() != 0u || body.pos != 30u
        || body.take(1u) != 1u || body.pos != 31u
        || body.longValue() != 0u || body.pos != 33u
        || body.shortValue() != 1u || body.pos != 43u
        || body.take(8u) != 0u || body.pos != 51u
        || body.take(1u) != 0u || !body.good
        || body.pos != 52u || body.pos != bodyEnd)
        return false;
    Bits handles{raw.m_rawBytes.data(), bodyEnd, total};
    const auto owner = dx_raster_wire::detail::handle(handles, 4u, raw.m_handle);
    if (!handles.good || owner.role != 4u || owner.length != 1u
        || owner.value != raw.m_parentHandle)
        return false;
    const auto padding = handles.end - handles.pos;
    return padding < 8u && handles.take(padding) == 0u && handles.good;
}

bool matchesAc1024EmptyDwgFrame(
    const DRW_XRecord &record,
    const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication) noexcept {
    // This profile is deliberately limited to an empty fixed-type record
    // with no extended data, reactors, extension dictionary or references.
    constexpr std::size_t maxFrameBytes = 4096u;
    if (raw.m_version != DRW::AC1024 || raw.m_objectType != dwgObjType::XRECORD
        || raw.m_handle == 0u || raw.m_handle == DRW::NoHandle
        || raw.m_parentHandle == 0u || raw.m_parentHandle == DRW::NoHandle
        || raw.m_isEntity || raw.m_isCustomClass || raw.m_hasClassDefinition
        || !raw.m_recordName.empty() || !raw.m_className.empty()
        || !raw.m_classAppName.empty() || raw.m_hasDataStorage
        || raw.m_rawBytes.empty() || raw.m_rawBytes.size() > maxFrameBytes
        || raw.m_rawBytes.size() != raw.m_objectSize
        || raw.m_bodyBitSize > static_cast<std::uint64_t>(raw.m_objectSize) * 8u
        || raw.m_objectOffset > (std::numeric_limits<std::uint32_t>::max)()
        || !raw.m_commonHandleDataValidated
        || !drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
        || raw.m_numReactors != 0 || !raw.m_reactorHandles.empty()
        || raw.m_xDictFlag != 1u || raw.m_xDictHandle != 0u)
        return false;
    if (publication.m_version != raw.m_version || publication.m_handle != raw.m_handle
        || !publication.m_hasSourceLocation
        || (publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
            && publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || publication.m_sourceOffset != raw.m_objectOffset
        || publication.m_encodedType != dwgObjType::XRECORD
        || publication.m_resolvedType != dwgObjType::XRECORD
        || publication.m_isEntity || publication.m_isCustomClass
        || !publication.m_recordName.empty() || !publication.m_className.empty()
        || publication.m_classStreamOrdinal.has_value()
        || !publication.m_controlHandles.empty()
        || publication.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
        || !publication.m_commonHandleDataValidated
        || publication.m_commonLinkEvidence != raw.m_commonLinkEvidence
        || publication.m_parentHandle != raw.m_parentHandle
        || publication.m_numReactors != 0 || !publication.m_reactorHandles.empty()
        || publication.m_xDictFlag != 1u || publication.m_xDictHandle != 0u)
        return false;
    const auto emptyProfile = [](const DRW_XRecord &record) noexcept {
        return record.tType == DRW::XRECORD && record.name.empty() && record.flags == 0
            && record.m_cloning == 0 && record.m_values.empty()
            && record.m_handleValues.empty() && record.m_dataEntries.empty()
            && !record.m_rawDataValid && record.m_rawData.empty()
            && !record.hasDwgRawDataSourceRecord() && record.appData.empty()
            && record.extData.empty() && record.pendingAppIdResolutions.empty()
            && record.pendingLayerRefResolutions.empty() && record.reactorCount() == 0
            && record.reactorHandles.empty() && record.xDictHandle == 0u
            && record.extensionDictionaryFlag() == 1u
            && !record.hasDataStorageBinaryData() && record.hasDwgCommonLinkTail();
    };
    if (!emptyProfile(record))
        return false;
    try {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        codec.resetAccumulatedDecodeIssues();
        dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
        dwgBuffer typeProbe = body.forkIndependent();
        if (typeProbe.getObjType(DRW::AC1024) != dwgObjType::XRECORD
            || !typeProbe.isGood())
            return false;
        XRecordParser parsed;
        return parsed.parseDwg(DRW::AC1024, &body, raw.m_bodyBitSize)
            && body.isGood() && codec.accumulatedDecodeIssues() == 0u
            && emptyProfile(parsed) && parsed.handle == record.handle
            && parsed.handle == raw.m_handle && parsed.parentHandle == record.parentHandle
            && static_cast<std::uint32_t>(parsed.parentHandle) == raw.m_parentHandle;
    } catch (...) {
        return false;
    }
}

bool matchesAc1024EmptyDwgFrame(
    const DRW_SortEntsTable &table,
    const DRW_UnsupportedObject &raw,
    const DRW_DwgFramePublication &publication,
    const DRW_DwgSortEntsMembership &membership) noexcept {
    // Selected empty-table profiles: no reactors, or one reactor pointing
    // back to the owning extension dictionary.
    constexpr std::size_t maxFrameBytes = 4u * 1024u * 1024u;
    if (raw.m_version != DRW::AC1024 || raw.m_objectType <= 499
        || raw.m_handle == 0u || raw.m_handle == DRW::NoHandle
        || raw.m_parentHandle == 0u || raw.m_parentHandle == DRW::NoHandle
        || raw.m_isEntity || !raw.m_isCustomClass || !raw.m_hasClassDefinition
        || raw.m_recordName != "SORTENTSTABLE"
        || raw.m_className != "AcDbSortentsTable" || raw.m_hasDataStorage
        || raw.m_rawBytes.empty() || raw.m_rawBytes.size() > maxFrameBytes
        || raw.m_rawBytes.size() != raw.m_objectSize
        || raw.m_bodyBitSize > static_cast<std::uint64_t>(raw.m_objectSize) * 8u
        || raw.m_objectOffset > (std::numeric_limits<std::uint32_t>::max)()
        || !raw.m_commonHandleDataValidated
        || !drwDwgCommonLinkEvidenceValidated(raw.m_commonLinkEvidence)
        || raw.m_numReactors < 0 || raw.m_numReactors > 1
        || raw.m_reactorHandles.size() != static_cast<std::size_t>(raw.m_numReactors)
        || (raw.m_numReactors == 1 && raw.m_reactorHandles[0] != raw.m_parentHandle)
        || raw.m_xDictFlag != 1u || raw.m_xDictHandle != 0u)
        return false;
    if (publication.m_version != raw.m_version
        || publication.m_handle != raw.m_handle || !publication.m_hasSourceLocation
        || (publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::PhysicalFile
            && publication.m_sourceOffsetSpace != DRW_DwgFrameOffsetSpace::DecodedBuffer)
        || publication.m_sourceOffset != raw.m_objectOffset
        || publication.m_encodedType != raw.m_objectType
        || publication.m_resolvedType != raw.m_objectType
        || publication.m_isEntity || !publication.m_isCustomClass
        || publication.m_recordName != raw.m_recordName
        || publication.m_className != raw.m_className
        || !publication.m_classStreamOrdinal.has_value()
        || !publication.m_controlHandles.empty()
        || publication.m_carrier != DRW_DwgFramePublication::Carrier::TypedAndRaw
        || !publication.m_commonHandleDataValidated
        || publication.m_commonLinkEvidence != raw.m_commonLinkEvidence
        || publication.m_parentHandle != raw.m_parentHandle
        || publication.m_numReactors != raw.m_numReactors
        || publication.m_reactorHandles != raw.m_reactorHandles
        || publication.m_xDictFlag != raw.m_xDictFlag
        || publication.m_xDictHandle != raw.m_xDictHandle)
        return false;
    if (membership.m_version != raw.m_version
        || membership.m_tableHandle != raw.m_handle || !membership.m_complete
        || !membership.m_hasSourceLocation
        || membership.m_sourceOffset != publication.m_sourceOffset
        || membership.m_sourceMapOrdinal != publication.m_sourceMapOrdinal
        || membership.m_sourceOffsetSpace != publication.m_sourceOffsetSpace
        || membership.m_encodedType != publication.m_encodedType
        || membership.m_resolvedType != publication.m_resolvedType
        || membership.m_recordName != publication.m_recordName
        || membership.m_className != publication.m_className
        || membership.m_classStreamOrdinal != publication.m_classStreamOrdinal
        || !membership.m_entries.empty()
        || membership.m_blockOwnerHandle == 0u
        || membership.m_blockOwnerHandle == DRW::NoHandle
        || table.tType != DRW::SORTENTSTABLE || !table.hasCompleteDwgEntries()
        || !table.m_sortHandles.empty() || !table.m_entityHandles.empty()
        || !table.appData.empty() || !table.extData.empty()
        || !table.pendingAppIdResolutions.empty() || !table.pendingLayerRefResolutions.empty())
        return false;
    try {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        codec.resetAccumulatedDecodeIssues();
        dwgBuffer body(raw.m_rawBytes.data(), raw.m_rawBytes.size(), &codec);
        dwgBuffer typeProbe = body.forkIndependent();
        if (typeProbe.getObjType(DRW::AC1024) != raw.m_objectType
            || !typeProbe.isGood())
            return false;
        SortEntsParser parsed;
        if (!parsed.parseDwg(DRW::AC1024, &body, raw.m_bodyBitSize)
            || !body.isGood() || codec.accumulatedDecodeIssues() != 0u
            || parsed.tType != table.tType || parsed.handle != table.handle
            || parsed.handle != raw.m_handle || parsed.parentHandle != table.parentHandle
            || static_cast<std::uint32_t>(parsed.parentHandle) != raw.m_parentHandle
            || parsed.name != table.name || parsed.flags != table.flags
            || parsed.reactorHandles != table.reactorHandles
            || parsed.reactorHandles != raw.m_reactorHandles
            || parsed.reactorCount() != table.reactorCount()
            || parsed.reactorCount() != raw.m_numReactors
            || parsed.xDictHandle != table.xDictHandle || parsed.xDictHandle != raw.m_xDictHandle
            || parsed.extensionDictionaryFlag() != table.extensionDictionaryFlag()
            || parsed.extensionDictionaryFlag() != raw.m_xDictFlag
            || parsed.hasDwgCommonLinkTail() != table.hasDwgCommonLinkTail()
            || parsed.hasDataStorageBinaryData() || table.hasDataStorageBinaryData()
            || !parsed.appData.empty() || !parsed.extData.empty()
            || !parsed.pendingAppIdResolutions.empty()
            || !parsed.pendingLayerRefResolutions.empty()
            || !parsed.hasCompleteDwgEntries() || !parsed.m_sortHandles.empty()
            || !parsed.m_entityHandles.empty()
            || parsed.m_blockOwnerHandle != table.m_blockOwnerHandle
            || parsed.m_blockOwnerHandle != membership.m_blockOwnerHandle)
            return false;
        return true;
    } catch (...) {
        return false;
    }
}



bool matchesAc1024LayerControlFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
  return dxDwgSourceVerifiers::matchesAc1024LayerControlFrame(source, publication);
}

bool matchesAc1024LayerControlWithoutDictionaryFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
  return dxDwgSourceVerifiers::matchesAc1024LayerControlWithoutDictionaryFrame(source, publication);
}


bool matchesAc1024PlanarDwgSourceExact(
    const DRW_Line &line, const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept {
    return dxDwgSourceVerifiers::matchesAc1024PlanarDwgSourceExact(
        line, source, publication);
}

} // namespace dwgEvidenceTests

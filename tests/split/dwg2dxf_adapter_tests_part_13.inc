#include <cstdlib>
#include "dx_iface.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "intern/dxflayout.h"
#include "intern/dwgbufferw.h"
#include "intern/proxygraphicdecoder.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgsortentsdiagnostic.h"
#include "intern/drw_textcodec.h"
#include "libdxfrw.h"
#include "libdwgr.h"
#include "../xrecord_test_helpers.h"
#include "../appid_test_helpers.h"
#include "../layer_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "intern/dxfmaterial.h"
#include "dx_raster_output.h"
#include "dx_standard_output.h"
#include "dx_symbol_output.h"
#include "dx_ac1024_material_eed_wire.h"
#include "dx_ac1024_byblock_material_wire.h"
#include "dx_ac1024_aerial_tile_wire.h"
#include "dx_ac1024_aerial_fbxasset_wire.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "../independent_dxf_scalar_walker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <charconv>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
namespace {
void reportOpaqueSourceIdentity(dx_data& data) {
  const char *versionName =
      data.sourceVersion == DRW::AC1021 ? "AC1021" : "AC1027";
  std::cout
      << "opaqueSourceFrameInventory schema=2 sourceVersion=" << versionName
      << " sourceCallbacks=" << data.dwgReadOutcome.opaqueViewCallbacks
      << " captured=" << data.dwgReadOutcome.opaqueSourceFramesCaptured
              << " retained="
      << DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrameCount(data)
              << " standardCaptured="
              << DxIfaceStandardDwgCaptureTestAccess::frames(data)
              << " acdsHistoryCaptured=" << data.acdsHistoryDwgFrames.size()
      << " inventoryScope=identity-common-header-and-selected-typed-models"
      << " bodyReferenceCoverage=partial-typed-models"
              << " sourceHashBoundByUtility=0\n";
  // Publish the captured source identity rows before profile-specific typed
  // checks can fail. This keeps partial diagnostics useful without changing
  // the fail-closed result or omitting the later mismatch.
  DxIfaceStandardDwgCaptureTestAccess::printOpaqueSourceFrames(
      data, data.importGeneration);
  DxIfaceStandardDwgCaptureTestAccess::printStandardSourceFrames(
      data, data.importGeneration);
  DxIfaceStandardDwgCaptureTestAccess::printAcDsHistorySourceFrames(data);
  DxIfaceStandardDwgCaptureTestAccess::printUnrepresentedSourceFrameIdentities(
      data, data.importGeneration);
  std::size_t sortEntsEntryCount = 0u;
  for (const DRW_DwgSortEntsMembership& membership :
       data.dwgSortEntsMemberships)
    sortEntsEntryCount += membership.m_entries.size();
  std::cout << "opaqueSortEntsMembershipInventory tables="
            << data.dwgSortEntsMemberships.size()
            << " entries=" << sortEntsEntryCount << '\n';
  for (const DRW_DwgSortEntsMembership& membership :
       data.dwgSortEntsMemberships) {
    std::cout << " sortentsSource table=" << membership.m_tableHandle
              << " version=" << versionName
              << " encodedType=" << membership.m_encodedType
              << " owner=" << membership.m_blockOwnerHandle
              << " complete=" << membership.m_complete
              << " entries=" << membership.m_entries.size() << '\n';
    for (const DRW_DwgSortEntsMembership::Entry& entry : membership.m_entries)
      std::cout << " sortentsEntry table=" << membership.m_tableHandle
                << " ordinal=" << entry.m_ordinal
                << " entity=" << entry.m_entityHandle
                << " sort=" << entry.m_sortHandle
                << " fallback=" << entry.m_sortFallsBackToEntity << '\n';
  }
  std::cout << " opaqueTypedBodyModels"
            << " dictionaryWithDefault=" << data.dictionaryWithDefaults.size()
            << " layouts=" << data.layouts.size()
            << " tableStyles=" << data.tableStyles.size()
            << " mLeaderStyles=" << data.mLeaderStyles.size()
            << " layers=" << data.layers.size()
            << " dimStyles=" << data.dimStyles.size()
            << " vports=" << data.VPorts.size() << '\n';
}

bool reportOpaqueTypedObjects(dx_data& data) {
  for (const DRW_AcDbPlaceholder& placeholder : data.placeholders) {
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, placeholder.handle);
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || rawFrame->m_objectType != 80 || rawFrame->m_isEntity
        || !drwDwgCommonLinkEvidenceValidated(
            rawFrame->m_commonLinkEvidence)
        || rawFrame->m_handle != placeholder.handle
        || rawFrame->m_parentHandle != placeholder.parentHandle
        || rawFrame->m_reactorHandles != placeholder.reactorHandles
        || rawFrame->m_xDictHandle != placeholder.xDictHandle
        || placeholder.tType != DRW::ACDBPLACEHOLDER) {
      std::cerr << "ACDBPLACEHOLDER typed identity or common-link mismatch at handle "
                << placeholder.handle << '\n';
      return false;
    }
    const DRW_DictionaryWithDefault* owner = nullptr;
    for (const DRW_DictionaryWithDefault& dictionary :
         data.dictionaryWithDefaults) {
      if (dictionary.handle != placeholder.parentHandle)
        continue;
      if (owner != nullptr) {
        std::cerr << "ACDBPLACEHOLDER owner dictionary is ambiguous\n";
        return false;
      }
      owner = &dictionary;
    }
    const DRW_Dictionary::Entry* membership = nullptr;
    std::size_t membershipMatches = 0u;
    if (owner != nullptr) {
      for (const DRW_Dictionary::Entry& entry : owner->m_entries) {
        if (entry.m_handle == placeholder.handle) {
          membership = &entry;
          ++membershipMatches;
        }
      }
    }
    const bool peerProfile = data.sourceVersion == DRW::AC1027
        && placeholder.handle == 15u && rawFrame->m_objectSize == 10u
        && placeholder.parentHandle == 14u
        && placeholder.reactorHandles == std::vector<std::uint32_t>{14u}
        && placeholder.xDictHandle == 0u
        && owner != nullptr && owner->m_defaultEntryHandle == placeholder.handle
        && membershipMatches == 1u && membership != nullptr
        && membership->m_name == "Normal";
    std::cout << " typedBodyFrame type=ACDBPLACEHOLDER handle="
              << placeholder.handle << " owner=" << placeholder.parentHandle
              << " reactors=" << placeholder.reactorHandles.size()
              << " xdict=" << placeholder.xDictHandle;
    if (peerProfile) {
      std::cout << " defaultEntry=" << owner->m_defaultEntryHandle
                << " dictionaryOwner=" << owner->handle
                << " dictionaryKey=" << membership->m_name
                << " bodyHandleFields=0"
                   " bodyReferenceRule=LIBREDWG-dwg2.spec-PLACEHOLDER";
    }
    std::cout << '\n';
  }
  for (const DRW_VisualStyle& style : data.visualStyles) {
    const DRW_UnsupportedObject* rawFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, style.handle);
    const std::size_t matchingClassBindings = rawFrame == nullptr
        ? 0u : static_cast<std::size_t>(std::count_if(
            data.dwgClassCoverage.m_entries.begin(),
            data.dwgClassCoverage.m_entries.end(),
            [rawFrame](const DRW_DwgClassCoverageEntry& entry) {
                return entry.m_state == DRW_DwgClassCoverageState::Published
                    && entry.m_classNumber == rawFrame->m_objectType
                    && entry.m_className == rawFrame->m_className;
            }));
    if (rawFrame == nullptr || rawFrame->m_version != data.sourceVersion
        || matchingClassBindings != 1u || !rawFrame->m_isCustomClass
        || rawFrame->m_recordName != "VISUALSTYLE"
        || rawFrame->m_className != "AcDbVisualStyle"
        || rawFrame->m_isEntity
        || !drwDwgCommonLinkEvidenceValidated(
            rawFrame->m_commonLinkEvidence)
        || rawFrame->m_handle != style.handle
        || rawFrame->m_parentHandle != style.parentHandle
        || rawFrame->m_reactorHandles != style.reactorHandles
        || rawFrame->m_xDictHandle != style.xDictHandle
        || style.tType != DRW::VISUALSTYLE) {
      std::cerr << "VISUALSTYLE source identity or common-link mismatch at handle "
                << style.handle << '\n';
      return false;
    }
    std::cout << " typedBodyFrame type=VISUALSTYLE handle=" << style.handle
              << " owner=" << style.parentHandle
              << " reactors=" << style.reactorHandles.size()
              << " xdict=" << style.xDictHandle
              << " bodyHandleFields=0"
                 " bodyReferenceRule=LIBREDWG-dwg2.spec-VISUALSTYLE\n";
  }
  if (!data.materials.empty() && data.sourceVersion == DRW::AC1027) {
    if (!data.hasNamedObjectDictionary
        || !data.namedObjectDictionary.hasCompleteDwgEntries()) {
      std::cerr << "AC1027 MATERIAL source inventory lacks a complete NOD\n";
      return false;
    }
    const DRW_Dictionary* materialDictionary = nullptr;
    std::size_t rootMatches = 0u;
    for (const DRW_Dictionary::Entry& entry :
         data.namedObjectDictionary.m_entries) {
      if (entry.m_name != "ACAD_MATERIAL")
        continue;
      ++rootMatches;
      for (const DRW_Dictionary& dictionary : data.dictionaries) {
        if (dictionary.handle != entry.m_handle)
          continue;
        if (materialDictionary != nullptr) {
          std::cerr << "AC1027 MATERIAL owner dictionary is ambiguous\n";
          return false;
        }
        materialDictionary = &dictionary;
      }
    }
    if (rootMatches != 1u || materialDictionary == nullptr
        || !materialDictionary->hasCompleteDwgEntries()
        || materialDictionary->m_entries.size() != data.materials.size()
        || materialDictionary->parentHandle
            != data.namedObjectDictionary.handle
        || materialDictionary->reactorHandles
            != std::vector<std::uint32_t>{
                data.namedObjectDictionary.handle}) {
      std::cerr << "AC1027 MATERIAL source inventory has incomplete ACAD_MATERIAL owner closure\n";
      return false;
    }
    std::set<std::uint32_t> materialHandles;
    std::set<UTF8STRING> materialNames;
    for (const DRW_Material& material : data.materials) {
      const DRW_UnsupportedObject* rawFrame =
          DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
              data, data.importGeneration, material.handle);
      const DRW_Dictionary::Entry* membership = nullptr;
      std::size_t membershipMatches = 0u;
      for (const DRW_Dictionary::Entry& entry :
           materialDictionary->m_entries) {
        if (entry.m_handle == material.handle) {
          membership = &entry;
          ++membershipMatches;
        }
      }
      if (rawFrame == nullptr || rawFrame->m_version != DRW::AC1027
          || rawFrame->m_objectType != 502 || !rawFrame->m_isCustomClass
          || rawFrame->m_recordName != "MATERIAL"
          || rawFrame->m_className != "AcDbMaterial" || rawFrame->m_isEntity
          || !drwDwgCommonLinkEvidenceValidated(
              rawFrame->m_commonLinkEvidence)
          || rawFrame->m_handle != material.handle
          || rawFrame->m_parentHandle != material.parentHandle
          || rawFrame->m_reactorHandles != material.reactorHandles
          || rawFrame->m_xDictHandle != material.xDictHandle
          || material.tType != DRW::MATERIAL
          || !material.hasCompleteDwgSemanticFields()
          || !material.hasDwgRawData()
          || material.dwgRawDataVersion() != DRW::AC1027
          || material.parentHandle != materialDictionary->handle
          || material.reactorHandles
              != std::vector<std::uint32_t>{materialDictionary->handle}
          || material.xDictHandle != 0u || membershipMatches != 1u
          || membership == nullptr || membership->m_name != material.m_name
          || material.m_ambientColorMethod != 0u
          || material.m_diffuseColorMethod != 0u
          || material.m_refractionMapSource != 0u
          || material.m_channelFlags != 127
          || !materialHandles.insert(material.handle).second
          || !materialNames.insert(material.m_name).second) {
        std::cerr << "AC1027 MATERIAL typed/source/dictionary identity mismatch at handle "
                  << material.handle << '\n';
        return false;
      }
      std::cout << " typedBodyFrame type=MATERIAL handle=" << material.handle
                << " owner=" << material.parentHandle
                << " reactors=" << material.reactorHandles.size()
                << " xdict=" << material.xDictHandle
                << " semanticFieldsComplete="
                << (material.hasCompleteDwgSemanticFields() ? 1 : 0)
                << " rawTailValidated=1"
                << " dictionaryOwner=" << materialDictionary->handle
                << " dictionaryKey=" << membership->m_name
                << " bodyHandleFields=0"
                   " bodyReferenceRule=LIBREDWG-dwg2.spec-MATERIAL\n";
      std::cout << " typedMaterialFields handle=" << material.handle
                << " name=" << material.m_name
                << " rawVersion=" << static_cast<unsigned>(
                       material.dwgRawDataVersion())
                << " ambient=" << static_cast<unsigned>(
                       material.m_ambientColorMethod) << '/'
                << material.m_ambientColorFactor << '/'
                << material.m_ambientColorValue
                << " diffuse=" << static_cast<unsigned>(
                       material.m_diffuseColorMethod) << '/'
                << material.m_diffuseColorFactor << '/'
                << material.m_diffuseColorValue
                << " refractionSource=" << static_cast<unsigned>(
                       material.m_refractionMapSource)
                << " channelFlags=" << material.m_channelFlags
                << " mapModels=diffuse,specular,reflection,opacity,bump,refraction\n";
    }
  }
  if (data.sourceVersion == DRW::AC1027) {
    const DRW_UnsupportedObject* sunFrame =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            data, data.importGeneration, 109u);
    const auto sunOwners = static_cast<std::size_t>(std::count_if(
        data.VPorts.begin(), data.VPorts.end(), [](const DRW_Vport& vport) {
          return vport.handle == 41u && vport.m_sunHandle == 109u;
        }));
    if (sunFrame == nullptr || sunFrame->m_version != DRW::AC1027
        || sunFrame->m_objectType != 506 || !sunFrame->m_isCustomClass
        || sunFrame->m_recordName != "SUN"
        || sunFrame->m_className != "AcDbSun" || sunFrame->m_isEntity
        || !drwDwgCommonLinkEvidenceValidated(
            sunFrame->m_commonLinkEvidence)
        || sunFrame->m_handle != 109u || sunFrame->m_parentHandle != 41u
        || !sunFrame->m_reactorHandles.empty()
        || sunFrame->m_xDictHandle != 0u || sunOwners != 1u) {
      std::cerr << "AC1027 SUN source identity or VPORT owner role mismatch\n";
      return false;
    }
    std::cout << " typedBodyFrame type=SUN handle=109 owner=41 reactors=0"
                 " xdict=0 bodyHandleFields=0"
                 " bodyReferenceRule=LIBREDWG-dwg2.spec-SUN\n";
  }
  return true;
}

bool reportOpaqueStyleObjects(dx_data& data) {
  for (const DRW_TableStyle &style : data.tableStyles) {
    std::cout << " typedBodyFrame type=TABLESTYLE handle=" << style.handle
              << " rows=" << style.m_rowStyles.size()
              << " cells=" << style.m_cellStyles.size()
              << " commonReactors=" << style.reactorHandles.size()
              << " commonOwner=" << style.parentHandle
              << " xdict=" << style.xDictHandle
              << " xdictFlag=" << static_cast<unsigned>(
                     style.extensionDictionaryFlag())
              << " name=" << style.m_name
              << " prefix=" << style.m_r24PrefixPresent
              << " classVersion="
              << static_cast<unsigned>(style.m_r24ClassVersion)
              << " unknown=" << style.m_r24UnknownValue1 << '/'
              << style.m_r24UnknownValue2
              << " unknownHandle=" << style.m_unknownHandle << '\n';
    const auto reportCellSummary = [&style](
            const DRW_TableStyleCellStyle& cell, const std::string& path) {
      std::cout << " typedBodyCellStyle owner=" << style.handle
                << " path=" << path << " id=" << cell.m_id
                << " class=" << cell.m_styleClass << " type=" << cell.m_type
                << " hasData=" << cell.m_hasData << " name=" << cell.m_name
                << " contentLayout=" << cell.m_contentLayout
                << " background=" << cell.m_backgroundColor
                << " contentColor=" << cell.m_contentFormat.m_contentColor
                << " textStyle="
                << cell.m_contentFormat.m_textStyleHandle
                << " textHeight=" << cell.m_contentFormat.m_textHeight
                << " alignment=" << cell.m_contentFormat.m_cellAlignment
                << " valueType="
                << cell.m_contentFormat.m_valueDataType
                << " valueUnit="
                << cell.m_contentFormat.m_valueUnitType
                << " marginFlags=" << cell.m_marginOverrideFlags
                << " borders=" << cell.m_borders.size() << '\n';
      for (std::size_t index = 0u; index < cell.m_borders.size(); ++index) {
        const DRW_TableStyleBorder& border = cell.m_borders[index];
        std::cout << " typedBodyBorder owner=" << style.handle
                  << " path=" << path << " index=" << index
                  << " edge=" << border.m_edgeFlags
                  << " type=" << border.m_borderType
                  << " color=" << border.m_color
                  << " lineWeight=" << border.m_lineWeight
                  << " lineType=" << border.m_lineTypeHandle
                  << " visible=" << border.m_visible
                  << " doubleLineSpacing=" << border.m_doubleLineSpacing
                  << '\n';
      }
    };
    reportCellSummary(style.m_tableCellStyle, "tableCellStyle");
    for (std::size_t index = 0u; index < style.m_cellStyles.size(); ++index)
      reportCellSummary(style.m_cellStyles[index],
                        "cellStyle[" + std::to_string(index) + "]");
    const auto reportCell = [&style](const DRW_TableStyleCellStyle &cell,
                                     const std::string &path) {
      if (cell.m_contentFormat.m_textStyleHandle != 0u)
        std::cout << " typedBodyReference owner=" << style.handle
                  << " role=" << path << ".textStyle target="
                  << cell.m_contentFormat.m_textStyleHandle << '\n';
      for (std::size_t index = 0u; index < cell.m_borders.size(); ++index)
        if (cell.m_borders[index].m_lineTypeHandle != 0u)
          std::cout << " typedBodyReference owner=" << style.handle
                    << " role=" << path << ".border[" << index
                    << "].lineType target="
                    << cell.m_borders[index].m_lineTypeHandle << '\n';
    };
    reportCell(style.m_tableCellStyle, "tableCellStyle");
    for (std::size_t index = 0u; index < style.m_rowStyles.size(); ++index) {
      const DRW_TableStyleRowStyle &row = style.m_rowStyles[index];
      if (row.m_textStyleHandle != 0u)
        std::cout << " typedBodyReference owner=" << style.handle
                  << " role=rowStyle[" << index
                  << "].textStyle target=" << row.m_textStyleHandle << '\n';
      for (std::size_t border = 0u; border < row.m_borders.size(); ++border)
        if (row.m_borders[border].m_lineTypeHandle != 0u)
          std::cout << " typedBodyReference owner=" << style.handle
                    << " role=rowStyle[" << index << "].border[" << border
                    << "].lineType target="
                    << row.m_borders[border].m_lineTypeHandle << '\n';
    }
    for (std::size_t index = 0u; index < style.m_cellStyles.size(); ++index)
      reportCell(style.m_cellStyles[index],
                 "cellStyle[" + std::to_string(index) + "]");
    if (style.m_r24PrefixPresent) {
      const auto spanCount = [&style](const std::string& name) {
        return static_cast<std::size_t>(std::count_if(
            style.m_subrecordRanges.begin(), style.m_subrecordRanges.end(),
            [&name](const DRW_DwgSubrecordRange& range) {
              return range.m_name == name;
            }));
      };
      const std::size_t borderHandleSpans = static_cast<std::size_t>(
          std::count_if(
              style.m_subrecordRanges.begin(), style.m_subrecordRanges.end(),
              [](const DRW_DwgSubrecordRange& range) {
                  return range.m_name.find(
                      "table-style-handle-border-line-type[") == 0u;
              }));
      const std::size_t tableCellOwnerSpans =
          spanCount("table-style-handle-table-cell-style-owner");
      if (style.handle != 106u
          || style.m_unknownHandle != 0u
          || spanCount("table-style-body-table-cell-record") != 1u
          || spanCount("table-style-body-repeated-cell-record") != 3u
          || spanCount("table-style-body-table-cell-id") != 1u
          || spanCount("table-style-body-table-cell-class") != 1u
          || spanCount("table-style-body-cell-index") != 3u
          || spanCount("table-style-body-cell-id") != 3u
          || spanCount("table-style-body-cell-class") != 3u
          || spanCount("table-style-string-table-cell-name") != 1u
          || spanCount("table-style-string-cell-name") != 3u
          || tableCellOwnerSpans != 1u
          || spanCount("table-style-handle-text-style") != 4u
          || borderHandleSpans != 24u
          || std::any_of(
              style.m_subrecordRanges.begin(),
              style.m_subrecordRanges.end(),
              [](const DRW_DwgSubrecordRange& range) {
                  return !range.m_parseComplete || range.m_bitSize == 0u;
              })) {
        std::cerr << "AC1027 TABLESTYLE field-span inventory is incomplete\n";
        return false;
      }
      std::cout << " typedBodySpanCheck owner=" << style.handle
                << " bodyRecords=4 identityFields=16 textStyleHandles=4"
                   " borderLineTypeHandles=" << borderHandleSpans
                << " tableCellStyleOwnerHandles=" << tableCellOwnerSpans
                << " bodyHandleFields="
                << tableCellOwnerSpans + 4u + borderHandleSpans
                << " complete=1\n";
      if (data.sourceVersion == DRW::AC1027) {
        std::cout << " typedBodyProfile type=TABLESTYLE handle="
                  << style.handle << " bodyHandleFields="
                  << tableCellOwnerSpans + 4u + borderHandleSpans
                  << " tableCellStyleOwnerRole=hard-owner"
                  << " tableCellStyleOwnerTarget=" << style.m_unknownHandle
                  << " nestedTextStyleFields=4"
                  << " nestedBorderLineTypeFields=" << borderHandleSpans
                  << " rule=ODA-20.4.101.2+ODA-20.4.101.3"
                     "+ODA-20.4.101.4"
                  << " complete=1\n";
      }
      const DRW_UnsupportedObject* rawFrame =
          DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
              data, data.importGeneration, style.handle);
      if (rawFrame == nullptr)
        rawFrame = DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
            data, data.importGeneration, style.handle);
      if (rawFrame == nullptr || rawFrame->m_version != DRW::AC1027
          || rawFrame->m_handle != style.handle
          || rawFrame->m_rawBytes.size() != rawFrame->m_objectSize
          || rawFrame->m_rawBytes.empty()
          || rawFrame->m_bodyBitSize
              > static_cast<std::uint64_t>(rawFrame->m_rawBytes.size()) * 8u) {
        std::cerr << "AC1027 TABLESTYLE raw frame capture is incomplete\n";
        return false;
      }
      dwgBuffer headerProbe(rawFrame->m_rawBytes.data(),
                            rawFrame->m_rawBytes.size());
      const std::uint16_t encodedType =
          headerProbe.getObjType(DRW::AC1027);
      const dwgHandle encodedHandle = headerProbe.getHandle();
      const std::uint16_t eedBytes = headerProbe.getBitShort();
      const std::int32_t commonReactors = headerProbe.getBitLong();
      const std::uint8_t xdictFlag = headerProbe.getBit();
      const std::uint8_t hasDataStorage = headerProbe.getBit();
      if (!headerProbe.isGood() || encodedType != 504u
          || encodedHandle.ref != style.handle || eedBytes != 0u
          || commonReactors != 1 || xdictFlag != 1u
          || hasDataStorage != 0u) {
        std::cerr << "AC1027 TABLESTYLE raw object header is not independently readable\n";
        return false;
      }
      dwgBuffer stringBoundsProbe(rawFrame->m_rawBytes.data(),
                                  rawFrame->m_rawBytes.size());
      std::uint64_t stringStartBit = 0u;
      std::uint64_t stringEndBit = 0u;
      const std::uint64_t dataBits =
          static_cast<std::uint64_t>(rawFrame->m_objectSize) * 8u
          - rawFrame->m_bodyBitSize;
      if (!stringBoundsProbe.getR2007StringStreamBounds(
              dataBits, stringStartBit, stringEndBit)) {
        std::cerr << "AC1027 TABLESTYLE string stream bounds are invalid\n";
        return false;
      }
      std::cout << " typedBodyRawFrame owner=" << style.handle
                << " byteSize=" << rawFrame->m_objectSize
                << " handleStreamBits=" << rawFrame->m_bodyBitSize
                << " dataStreamBits="
                << dataBits << " stringStartBit=" << stringStartBit
                << " stringEndBit=" << stringEndBit
                << " hex=";
      for (std::uint8_t byte : rawFrame->m_rawBytes)
        std::cout << std::hex << std::setw(2) << std::setfill('0')
                  << static_cast<unsigned>(byte);
      std::cout << std::dec << std::setfill(' ') << '\n';
    }
    for (const DRW_DwgSubrecordRange& range : style.m_subrecordRanges) {
      std::cout << " typedBodySpan owner=" << style.handle
                << " streamField=" << range.m_name
                << " startBit=" << range.m_startBit
                << " bitSize=" << range.m_bitSize
                << " valueOrIndex=" << range.m_count
                << " complete=" << range.m_parseComplete << '\n';
    }
  }
  for (const DRW_MLeaderStyle &style : data.mLeaderStyles) {
    std::cout << " typedBodyFrame type=MLEADERSTYLE handle=" << style.handle
              << '\n';
    if (data.sourceVersion == DRW::AC1027 && style.handle == 108u) {
      const DRW_UnsupportedObject* frame =
          DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
              data, data.importGeneration, style.handle);
      const std::array<std::pair<const char*, const dwgHandle*>, 4> fields{{
          {"lineType", &style.leaderLineTypeHandle},
          {"arrowHead", &style.arrowHeadBlockHandle},
          {"textStyle", &style.textStyleHandle},
          {"block", &style.blockHandle},
      }};
      bool spansComplete = style.m_dwgHandleFieldSpans.size() == fields.size();
      const auto rootEntryCount = std::count_if(
          data.namedObjectDictionary.m_entries.begin(),
          data.namedObjectDictionary.m_entries.end(),
          [](const DRW_Dictionary::Entry& entry) {
              return entry.m_name == "ACAD_MLEADERSTYLE"
                  && entry.m_handle == 107u;
          });
      for (std::size_t index = 0u;
           spansComplete && index < fields.size(); ++index) {
        const DRW_DwgSubrecordRange& span =
            style.m_dwgHandleFieldSpans[index];
        spansComplete = span.m_name
                == std::string("mleader-style-handle-")
                    + (index == 0u ? "line-type"
                       : index == 1u ? "arrow-head"
                       : index == 2u ? "text-style" : "block")
            && span.m_version == DRW::AC1027
            && span.m_count == 1u && span.m_parseComplete
            && span.m_bitSize != 0u
            && fields[index].second->ref
                == (index == 0u ? 20u : index == 2u ? 17u : 0u)
            && (fields[index].second->code == DRW::DwgHardPointer
                || (fields[index].second->ref == 0u
                    && fields[index].second->code == 0u));
      }
      if (!spansComplete || frame == nullptr
          || frame->m_version != DRW::AC1027
          || frame->m_objectType != 505u || !frame->m_isCustomClass
          || frame->m_recordName != "MLEADERSTYLE"
          || frame->m_className != "AcDbMLeaderStyle"
          || frame->m_handle != 108u || frame->m_parentHandle != 107u
          || frame->m_reactorHandles != std::vector<std::uint32_t>{107u}
          || frame->m_xDictHandle != 0u
          || style.parentHandle != 107u
          || style.reactorHandles != std::vector<std::uint32_t>{107u}
          || style.xDictHandle != 0u
          || rootEntryCount != 1) {
        std::cerr << "AC1027 MLEADERSTYLE source handle profile mismatch\n";
        return false;
      }
      std::cout << " typedBodyProfile type=MLEADERSTYLE handle=108"
                   " bodyHandleFields=4 rule=ODA-20.4.87"
                   " dictionaryKey=ACAD_MLEADERSTYLE"
                   " dictionaryHandle=107 complete=1\n";
      for (std::size_t index = 0u; index < fields.size(); ++index) {
        const DRW_DwgSubrecordRange& span =
            style.m_dwgHandleFieldSpans[index];
        std::cout << " typedBodyHandleField owner=108 role="
                  << fields[index].first
                  << " code="
                  << static_cast<unsigned>(fields[index].second->code)
                  << " target=" << fields[index].second->ref
                  << " startBit=" << span.m_startBit
                  << " bitSize=" << span.m_bitSize
                  << " complete=1\n";
      }
    }
    if (style.leaderLineTypeHandle.ref != 0u)
      std::cout << " typedBodyReference owner=" << style.handle
                << " role=lineType target=" << style.leaderLineTypeHandle.ref
                << '\n';
    if (style.textStyleHandle.ref != 0u)
      std::cout << " typedBodyReference owner=" << style.handle
                << " role=textStyle target=" << style.textStyleHandle.ref
                << '\n';
  }
  return true;
}

bool opaqueDwgSourceInventory(const std::string& sourcePath) {
    struct SortEntsSpanCaptureScope {
        SortEntsSpanCaptureScope() {
            DRW::setSortEntsSpanDiagnostic(true);
        }
        ~SortEntsSpanCaptureScope() {
            DRW::setSortEntsSpanDiagnostic(false);
        }
    } spanCaptureScope;
    dx_data data;
    dx_iface importer;
  if (!importer.fileImport(sourcePath, &data, false) ||
      data.sourceFormat != dx_source_format::DWG ||
      (data.sourceVersion != DRW::AC1021 &&
       data.sourceVersion != DRW::AC1027) ||
      !data.hasCompleteOpaqueDwgSourceCapture()) {
        std::cerr << "opaque DWG inventory: source import/capture incomplete\n";
        return false;
    }
  reportOpaqueSourceIdentity(data);
  if (!reportOpaqueScaleAndDictionaryInventory(data)
      || !reportOpaqueLayoutRasterAndMlineInventory(data))
    return false;
  if (!reportOpaqueTypedObjects(data) || !reportOpaqueStyleObjects(data))
    return false;
  const auto reportHandle = [](std::uint32_t owner, const char *role,
                               std::uint32_t target) {
    if (target != 0u)
      std::cout << " typedBodyReference owner=" << owner << " role=" << role
                << " target=" << target << '\n';
  };
  for (const DRW_Layer &layer : data.layers) {
    std::cout << " typedBodyFrame type=LAYER handle=" << layer.handle
              << " name=" << layer.name << '\n';
    reportHandle(layer.handle, "xrefBlock", layer.xrefBlockHandle.ref);
    reportHandle(layer.handle, "plotStyle", layer.plotStyleHandle.ref);
    reportHandle(layer.handle, "material", layer.materialHandle.ref);
    reportHandle(layer.handle, "lineType", layer.lTypeH.ref);
    reportHandle(layer.handle, "unknown", layer.unknownHandle.ref);
    const std::array<std::pair<const char*, const dwgHandle*>, 5> fields{{
        {"xrefBlock", &layer.xrefBlockHandle},
        {"plotStyle", &layer.plotStyleHandle},
        {"material", &layer.materialHandle},
        {"lineType", &layer.lTypeH},
        {"unknown", &layer.unknownHandle},
    }};
    for (const DRW_DwgSubrecordRange& span : layer.dwgHandleFieldSpans()) {
      const auto field = std::find_if(
          fields.begin(), fields.end(), [&span](const auto& item) {
            return span.m_name == item.first;
          });
      if (field == fields.end() || !span.m_parseComplete
          || span.m_version != data.sourceVersion || span.m_bitSize == 0u) {
        std::cerr << "LAYER handle span inventory is incomplete for handle "
                  << layer.handle << '\n';
        return false;
      }
      std::cout << " typedLayerHandleField owner=" << layer.handle
                << " role=" << field->first
                << " code="
                << static_cast<unsigned>(field->second->rawCode)
                << " target=" << field->second->ref
                << " startBit=" << span.m_startBit
                << " bitSize=" << span.m_bitSize
                << " complete=1\n";
    }
    std::size_t expectedSpanCount = 2u;
    if (data.sourceVersion > DRW::AC1014)
      ++expectedSpanCount;
    if (data.sourceVersion > DRW::AC1018)
      ++expectedSpanCount;
    if (data.sourceVersion >= DRW::AC1027)
      ++expectedSpanCount;
    if (layer.dwgHandleFieldSpans().size() != expectedSpanCount) {
      std::cerr << "LAYER handle span count differs from its version profile for handle "
                << layer.handle << '\n';
      return false;
    }
  }
  for (const DRW_Dimstyle &style : data.dimStyles) {
    std::cout << " typedBodyFrame type=DIMSTYLE handle=" << style.handle
              << " name=" << style.name << '\n';
    reportHandle(style.handle, "textStyle", style.dimtxstyH.ref);
    reportHandle(style.handle, "leaderBlock", style.dimldrblkH.ref);
    reportHandle(style.handle, "arrowBlock", style.dimblkH.ref);
    reportHandle(style.handle, "firstArrowBlock", style.dimblk1H.ref);
    reportHandle(style.handle, "secondArrowBlock", style.dimblk2H.ref);
    reportHandle(style.handle, "dimensionLtype", style.dimltypeH.ref);
    reportHandle(style.handle, "extension1Ltype", style.dimltex1H.ref);
    reportHandle(style.handle, "extension2Ltype", style.dimltex2H.ref);
    std::vector<std::pair<const char*, const dwgHandle*>> fields{
        {"xrefBlock", &style.xrefBlockHandle},
        {"dimtxsty", &style.dimtxstyH},
    };
    if (data.sourceVersion >= DRW::AC1015) {
      fields.emplace_back("leaderBlock", &style.dimldrblkH);
      fields.emplace_back("dimblk", &style.dimblkH);
      fields.emplace_back("dimblk1", &style.dimblk1H);
      fields.emplace_back("dimblk2", &style.dimblk2H);
    }
    if (data.sourceVersion >= DRW::AC1021) {
      fields.emplace_back("dimltype", &style.dimltypeH);
      fields.emplace_back("dimltex1", &style.dimltex1H);
      fields.emplace_back("dimltex2", &style.dimltex2H);
    }
    for (const DRW_DwgSubrecordRange &span : style.dwgHandleFieldSpans()) {
      const auto field = std::find_if(
          fields.begin(), fields.end(), [&span](const auto &item) {
            return span.m_name == item.first;
          });
      if (field == fields.end() || !span.m_parseComplete
          || span.m_version != data.sourceVersion || span.m_bitSize == 0u) {
        std::cerr << "DIMSTYLE handle span inventory is incomplete for handle "
                  << style.handle << '\n';
        return false;
      }
      std::cout << " typedDimstyleHandleField owner=" << style.handle
                << " role=" << field->first
                << " code="
                << static_cast<unsigned>(field->second->rawCode)
                << " target=" << field->second->ref
                << " startBit=" << span.m_startBit
                << " bitSize=" << span.m_bitSize
                << " complete=1\n";
    }
    std::size_t expectedSpanCount = 2u;
    if (data.sourceVersion >= DRW::AC1015)
      expectedSpanCount += 4u;
    if (data.sourceVersion >= DRW::AC1021)
      expectedSpanCount += 3u;
    if (style.dwgHandleFieldSpans().size() != expectedSpanCount) {
      std::cerr << "DIMSTYLE handle span count differs from its version profile for handle "
                << style.handle << '\n';
      return false;
    }
  }
  for (const DRW_Vport &vport : data.VPorts) {
    std::cout << " typedBodyFrame type=VPORT handle=" << vport.handle << '\n';
    reportHandle(vport.handle, "visualStyle", vport.visualStyleHandle);
    reportHandle(vport.handle, "sun", vport.m_sunHandle);
    reportHandle(vport.handle, "background", vport.backgroundHandle);
    reportHandle(vport.handle, "namedUcs", vport.namedUcsHandle);
    reportHandle(vport.handle, "baseUcs", vport.baseUcsHandle);
    reportHandle(vport.handle, "xrefBlock", vport.xrefBlockHandle.ref);
    const auto targetFor = [&vport](const DRW_DwgSubrecordRange& span,
                                    std::uint32_t& target) {
      if (span.m_name == "control") {
        target = vport.parentHandle;
      } else if (span.m_name == "xdict") {
        target = vport.xDictHandle;
      } else if (span.m_name == "xrefBlock") {
        target = vport.xrefBlockHandle.ref;
      } else if (span.m_name == "background") {
        target = vport.backgroundHandle;
      } else if (span.m_name == "visualStyle") {
        target = vport.visualStyleHandle;
      } else if (span.m_name == "sun") {
        target = vport.m_sunHandle;
      } else if (span.m_name == "namedUcs") {
        target = vport.namedUcsHandle;
      } else if (span.m_name == "baseUcs") {
        target = vport.baseUcsHandle;
      } else if (span.m_name.compare(0u, 7u, "reactor[") == 0u
                 && span.m_name.back() == ']') {
        const std::string indexText = span.m_name.substr(
            7u, span.m_name.size() - 8u);
        std::size_t index = 0u;
        const auto parsed = std::from_chars(indexText.data(),
                                            indexText.data() + indexText.size(),
                                            index);
        if (parsed.ec != std::errc{}
            || parsed.ptr != indexText.data() + indexText.size()
            || index >= vport.reactorHandles.size())
          return false;
        target = vport.reactorHandles[index];
      } else {
        return false;
      }
      return true;
    };
    for (const DRW_DwgSubrecordRange& span : vport.dwgHandleFieldSpans()) {
      std::uint32_t target = 0u;
      if (!targetFor(span, target) || !span.m_parseComplete
          || span.m_bitSize == 0u || span.m_version != data.sourceVersion) {
        std::cerr << "VPORT handle span inventory is incomplete for handle "
                  << vport.handle << '\n';
        return false;
      }
      std::cout << " typedVportHandleField owner=" << vport.handle
                << " role=" << span.m_name
                << " code=" << static_cast<unsigned>(span.m_rawHandleCode)
                << " target=" << target << " startBit=" << span.m_startBit
                << " bitSize=" << span.m_bitSize << " complete=1\n";
    }
    if (data.sourceVersion == DRW::AC1027) {
      const std::size_t expectedFields =
          1u + (vport.extensionDictionaryFlag() == 1u ? 0u : 1u)
          + vport.reactorHandles.size() + 1u + 3u + 2u;
      if (vport.dwgHandleFieldSpans().size() != expectedFields) {
        std::cerr << "VPORT handle span count differs from its version profile for handle "
                  << vport.handle << '\n';
        return false;
      }
    }
  }
  std::vector<const dx_ifaceBlock *> bodyBlocks{data.mBlock};
  for (const dx_ifaceBlock *block : data.blocks)
    if (std::find(bodyBlocks.begin(), bodyBlocks.end(), block) ==
        bodyBlocks.end())
      bodyBlocks.push_back(block);
  for (const dx_ifaceBlock *block : bodyBlocks) {
    if (block == nullptr)
      continue;
    for (const DRW_Entity *entity : block->ent) {
      const auto *modeler = dynamic_cast<const DRW_ModelerGeometry *>(entity);
      if (modeler == nullptr)
        continue;
      const char *type = modeler->eType == DRW::E3DSOLID ? "3DSOLID"
          : modeler->eType == DRW::REGION ? "REGION"
          : modeler->eType == DRW::BODY ? "BODY" : "OTHER";
      const DRW_Layer *layerMatch = nullptr;
      std::size_t layerMatches = 0u;
      for (const DRW_Layer &layer : data.layers) {
        if (layer.name == modeler->layer) {
          layerMatch = &layer;
          ++layerMatches;
        }
      }
      std::cout << " typedBodyFrame type=" << type
                << " handle=" << modeler->handle
                << " layerName=" << modeler->layer
                << " layerMatches=" << layerMatches;
      if (modeler->eType == DRW::E3DSOLID) {
        const DRW_DwgSubrecordRange& historySpan =
            modeler->m_dwgHistoryHandleFieldSpan;
        std::cout << " historyPresent="
                  << modeler->m_hasDwgHistoryHandleField
                  << " historyCode="
                  << static_cast<unsigned>(modeler->m_dwgHistoryHandleField.code)
                  << " historySize="
                  << static_cast<unsigned>(modeler->m_dwgHistoryHandleField.size)
                  << " historyTarget="
                  << modeler->m_dwgHistoryHandleField.ref
                  << " historyStartBit=" << historySpan.m_startBit
                  << " historyBitSize=" << historySpan.m_bitSize
                  << " historyComplete=" << historySpan.m_parseComplete;
      }
      std::cout << '\n';
      if (layerMatches == 1u)
        std::cout << " typedBodyReference owner=" << modeler->handle
                  << " role=layer target=" << layerMatch->handle << '\n';
    }
  }
    DxIfaceStandardDwgCaptureTestAccess::printStandardObjectPayloadSummaries(
        data, data.importGeneration);
    for (const DRW_Dictionary::Entry& entry :
            data.namedObjectDictionary.m_entries) {
        std::cout << " NOD key=" << entry.m_name
                  << " target=" << entry.m_handle;
        const auto dictionary = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [&entry](const DRW_Dictionary& value) {
                return value.handle == entry.m_handle;
            });
        if (dictionary != data.dictionaries.end())
            std::cout << " dictionaryEntries="
                      << dictionary->m_entries.size();
        std::cout << '\n';
    }
    std::cout << " GROUP callbacks=" << data.groups.size() << '\n';
    for (const DRW_Group& group : data.groups) {
        std::cout << "  GROUP handle=" << group.handle
                  << " owner=" << group.parentHandle
                  << " name=" << group.name
                  << " members=" << group.m_entityHandles.size()
                  << " reactors=" << group.reactorHandles.size() << '\n';
    }
    for (const DRW_VisualStyle& style : data.visualStyles) {
        std::size_t dictionaryMatches = 0u;
        const DRW_Dictionary* dictionary = nullptr;
        for (const DRW_Dictionary& candidate : data.dictionaries) {
            if (candidate.handle != style.xDictHandle)
                continue;
            dictionary = &candidate;
            ++dictionaryMatches;
        }
        std::cout << " visualStyle handle=" << style.handle
                  << " owner=" << style.parentHandle
              << " xdict=" << style.xDictHandle << " xdictFlag="
                  << static_cast<unsigned>(style.extensionDictionaryFlag())
                  << " dictionaryMatches=" << dictionaryMatches;
        if (dictionary == nullptr) {
            std::cout << "\n";
            continue;
        }
        std::cout << " dictionaryOwner=" << dictionary->parentHandle
                  << " dictionaryClone=" << dictionary->cloning
                  << " dictionaryHardOwner=" << dictionary->hardOwner
                  << " dictionaryXdict=" << dictionary->xDictHandle
                  << " reactors=" << dictionary->reactorHandles.size()
              << " entries=" << dictionary->m_entries.size() << " styleColors=";
    for (std::size_t index = 0u; index < style.m_body.m_encoding.colorCount;
         ++index)
      std::cout << std::hex << style.m_body.m_encoding.colors[index].rawRgb
                      << ',' << std::dec;
        std::cout << '\n';
        for (const DRW_Dictionary::Entry& entry : dictionary->m_entries) {
            const DRW_UnsupportedObject* opaque =
                DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
                    data, data.importGeneration, entry.m_handle);
            const DRW_UnsupportedObject* standard =
                DxIfaceStandardDwgCaptureTestAccess::standardSourceFrame(
                    data, data.importGeneration, entry.m_handle);
            std::cout << "  xdictEntry key=" << entry.m_name
                      << " handle=" << entry.m_handle;
            if (opaque != nullptr)
                std::cout << " record=" << opaque->m_recordName
                          << " class=" << opaque->m_className;
            else if (standard != nullptr) {
                std::cout << " standardType=" << standard->m_objectType;
                const auto xrecord = std::find_if(
                    data.xRecords.begin(), data.xRecords.end(),
                    [&entry](const DRW_XRecord& candidate) {
                        return candidate.handle == entry.m_handle;
                    });
                if (xrecord != data.xRecords.end()) {
                    const auto& values = xrecord->m_dataEntries.empty()
                        ? xrecord->m_values : xrecord->m_dataEntries;
                    std::cout << " xrecordOwner=" << xrecord->parentHandle
                              << " xrecordClone=" << xrecord->m_cloning
                              << " xrecordXdict=" << xrecord->xDictHandle
                              << " reactors=" << xrecord->reactorHandles.size()
                              << " xrecordReactors=";
                    for (std::uint32_t reactor : xrecord->reactorHandles)
                        std::cout << reactor << ',';
          std::cout << " xrecordHandleValues=" << xrecord->m_handleValues.size()
                              << " xrecordRaw=" << xrecord->m_rawDataValid
                              << " xrecordEED=" << xrecord->extData.size()
                              << " xrecordAppData=" << xrecord->appData.size()
                              << " values=" << values.size() << " codes=";
                    for (const DRW_Variant& value : values)
                        std::cout << value.code() << ',';
                }
            } else
                std::cout << " target=unobserved";
            std::cout << '\n';
        }
    }
    return true;
}

bool opaqueDwgSourceCaptureAndStrictOutputGate() {
    const auto configure = [](dx_data& data, std::uint64_t generation) {
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1024;
        data.importGeneration = generation;
        data.dwgReadOutcome = {};
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.operationSucceeded = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1024;
        data.dwgReadOutcome.observations.frames.status =
            DRW_DwgFrameCoverageStatus::FinalizedComplete;
    };
    const auto rawFrame = []() {
        DRW_UnsupportedObject frame;
        frame.m_version = DRW::AC1024;
        frame.m_handle = 0x7A001u;
        frame.m_objectOffset = 0x120u;
        frame.m_objectSize = 4u;
        frame.m_bodyBitSize = 32u;
        frame.m_recordName = "UNMODELED_TEST_OBJECT";
        frame.m_rawBytes = {0x11u, 0x22u, 0x33u, 0x44u};
        return frame;
    };

    dx_data retained;
    dx_iface importer;
    importer.cData = &retained;
    configure(retained, 7u);
    auto source = rawFrame();
    importer.addUnsupportedObject(source);
    const DRW_UnsupportedObject* captured =
        DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
            retained, 7u, source.m_handle);
    if (captured == nullptr || captured->m_rawBytes != source.m_rawBytes
        || DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrameRetainedBytes(
               retained)
               < source.m_rawBytes.size()
        || retained.dwgReadOutcome.opaqueViewCallbacks != 1u
        || retained.dwgReadOutcome.opaqueSourceFramesCaptured != 1u
        || !retained.hasCompleteOpaqueDwgSourceCapture()
        || retained.dwgReadOutcome.opaqueSourceCaptureFailed
        || retained.dwgReadOutcome.opaqueFramesOutputQualified != 0u)
        return fail("opaque DWG callback was not source-bound and retained");
    source.m_rawBytes.front() = 0xFEu;
    if (captured->m_rawBytes.front() != 0x11u)
        return fail("opaque DWG source retention aliased callback memory");
    importer.addUnsupportedObject(rawFrame());
    if (!retained.dwgReadOutcome.opaqueSourceCaptureFailed
        || retained.dwgReadOutcome.opaqueSourceFramesCaptured != 1u
        || DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrameCount(
               retained) != 1u)
        return fail("duplicate opaque source identity did not fail closed");

    // Exact source bytes complete only the read-retention lane. Strict export
    // remains closed until a separate serializer proof qualifies this frame.
    dx_data strict;
    dx_iface exporter;
    exporter.cData = &strict;
    configure(strict, 8u);
    const std::uint32_t ltypeControlHandle = 0x7A100u;
    const std::pair<std::uint32_t, const char*> ltypeRows[] = {
        {DRW::DwgLtypeContinuousHandle, "CONTINUOUS"},
        {DRW::DwgLtypeByBlockHandle, "BYBLOCK"},
        {DRW::DwgLtypeByLayerHandle, "BYLAYER"}};
    DRW_DwgFramePublication ltypeControl;
    ltypeControl.m_version = DRW::AC1024;
    ltypeControl.m_handle = ltypeControlHandle;
    ltypeControl.m_sourceOffset = 0x80u;
    ltypeControl.m_sourceMapOrdinal = 4u;
    ltypeControl.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::PhysicalFile;
    ltypeControl.m_hasSourceLocation = true;
    ltypeControl.m_encodedType = DRW::DwgLTypeControlObjectType;
    ltypeControl.m_resolvedType = DRW::DwgLTypeControlObjectType;
    ltypeControl.m_recordName = "LTYPE_CONTROL";
    ltypeControl.m_commonLinkEvidence =
        DRW_DwgCommonLinkEvidence::NotApplicable;
    ltypeControl.m_carrier = DRW_DwgFramePublication::Carrier::Control;
    for (const auto& row : ltypeRows) {
        DRW_LType lineType;
        lineType.handle = row.first;
        lineType.parentHandle = ltypeControlHandle;
        lineType.name = row.second;
        strict.lineTypes.push_back(std::move(lineType));
        ltypeControl.m_controlHandles.push_back(row.first);
    }
    exporter.addDwgFramePublication(ltypeControl);
    auto strictSource = rawFrame();
    strictSource.m_handle = 0x7A002u;
    strictSource.m_objectOffset = 0x240u;
    exporter.addUnsupportedObject(strictSource);
    if (!strict.hasCompleteOpaqueDwgSourceCapture())
        return fail("complete source frame identity set was not recognized");
    // Exercise the per-attempt registry in isolation. The staged value is not
    // persisted to dx_data and fileExport must start a fresh writer attempt.
    if (!DxIfaceStandardDwgCaptureTestAccess::stageOpaqueOutputQualification(
            exporter, strictSource.m_handle)
        || DxIfaceStandardDwgCaptureTestAccess::pendingOpaqueOutputQualificationCount(
               exporter) != 1u
        || !DxIfaceStandardDwgCaptureTestAccess::pendingOpaqueOutputQualificationComplete(
               exporter)
        || strict.dwgReadOutcome.opaqueFramesOutputQualified != 0u
        || strict.hasCompleteOpaqueDwgOutputQualification())
        return fail("opaque output identity escaped per-attempt staging");
    // A forged aggregate count is not enough: strict output admission checks
    // the identities qualified by the current write after serialization.
    strict.dwgReadOutcome.opaqueFramesOutputQualified = 1u;
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-opaque-dwg-output-gate-"
           + std::to_string(nonce) + ".dxf");
    if (std::filesystem::exists(output))
        return fail("opaque DWG output-gate path unexpectedly exists");
    const std::string destinationSentinel =
        "strict opaque DWG output gate preserves prior destination\n";
    {
        std::ofstream prior(output, std::ios::binary);
        if (!prior)
            return fail("could not create opaque DWG output-gate destination");
        prior << destinationSentinel;
    }
    std::ostringstream diagnostics;
    std::streambuf* const oldError = std::cerr.rdbuf(diagnostics.rdbuf());
    const bool wrote = exporter.fileExport(
        output.string(), DRW::AC1024, false, &strict, false, true,
        dx_dxfSourceTextPolicy::Compatible,
        DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible,
        dx_dwgReadCompletenessPolicy::RequireComplete);
    std::cerr.rdbuf(oldError);
    std::ifstream retainedOutput(output, std::ios::binary);
    const std::string retainedBytes{
        std::istreambuf_iterator<char>{retainedOutput},
        std::istreambuf_iterator<char>{}};
    if (wrote)
        return fail("strict opaque DWG export unexpectedly succeeded");
    if (retainedBytes != destinationSentinel)
        return fail("strict opaque DWG refusal changed destination bytes");
    if (diagnostics.str().find(
            "strict-complete conversion requires output qualification for every opaque DWG callback")
            == std::string::npos) {
        std::cerr << "strict opaque DWG diagnostic: " << diagnostics.str() << '\n';
        return fail("strict opaque DWG refusal diagnostic changed");
    }

    const bool legacyRetry = exporter.fileExport(
        output.string(), DRW::AC1024, false, &strict, false, false,
        dx_dxfSourceTextPolicy::Compatible,
        DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible,
        dx_dwgReadCompletenessPolicy::Legacy);
    std::error_code outputRemovalError;
    std::filesystem::remove(output, outputRemovalError);
    if (!legacyRetry || outputRemovalError
        || strict.dwgReadOutcome.opaqueFramesOutputQualified != 0u
        || strict.hasCompleteOpaqueDwgOutputQualification())
        return fail("non-strict output retry did not recover after strict rollback");

    dx_data unsupportedTemplate;
    dx_iface templateExporter;
    templateExporter.cData = &unsupportedTemplate;
    configure(unsupportedTemplate, 10u);
    auto& templateIntegrity =
        unsupportedTemplate.dwgReadOutcome.observations.integrity;
    templateIntegrity.rows[0].severity = DwgIntegritySeverity::Warning;
    templateIntegrity.rows[0].kind =
        DwgIntegrityCheckKind::TemplateDescriptionUnsupported;
    templateIntegrity.retained = 1u;
    templateIntegrity.sourceRecorded = 1u;
    const std::string templateSentinel =
        "unsupported Template description preserves prior destination\n";
    {
        std::ofstream prior(output, std::ios::binary);
        if (!prior)
            return fail("could not create Template strict-gate destination");
        prior << templateSentinel;
    }
    std::ostringstream templateDiagnostics;
    std::streambuf* const templateOldError =
        std::cerr.rdbuf(templateDiagnostics.rdbuf());
    const bool templateWrote = templateExporter.fileExport(
        output.string(), DRW::AC1024, false, &unsupportedTemplate, false,
        true, dx_dxfSourceTextPolicy::Compatible,
        DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible,
        dx_dwgReadCompletenessPolicy::RequireComplete);
    std::cerr.rdbuf(templateOldError);
    std::ifstream templateRetainedOutput(output, std::ios::binary);
    const std::string templateRetainedBytes{
        std::istreambuf_iterator<char>{templateRetainedOutput},
        std::istreambuf_iterator<char>{}};
    std::filesystem::remove(output, outputRemovalError);
    if (templateWrote || outputRemovalError
        || templateRetainedBytes != templateSentinel
        || templateDiagnostics.str().find(
               "strict-complete conversion requires successful, complete DWG read disposition")
               == std::string::npos)
        return fail("unsupported Template description passed strict-complete output or replaced the destination");

    dx_data missingTemplate;
    dx_iface missingTemplateExporter;
    missingTemplateExporter.cData = &missingTemplate;
    configure(missingTemplate, 10u);
    auto& missingTemplateIntegrity =
        missingTemplate.dwgReadOutcome.observations.integrity;
    missingTemplateIntegrity.rows[0].severity = DwgIntegritySeverity::Warning;
    missingTemplateIntegrity.rows[0].kind =
        DwgIntegrityCheckKind::TemplateMissing;
    missingTemplateIntegrity.retained = 1u;
    missingTemplateIntegrity.sourceRecorded = 1u;
    const std::string missingTemplateSentinel =
        "missing mandatory Template preserves prior destination\n";
    {
        std::ofstream prior(output, std::ios::binary);
        if (!prior)
            return fail("could not create missing Template strict-gate destination");
        prior << missingTemplateSentinel;
    }
    std::ostringstream missingTemplateDiagnostics;
    std::streambuf* const missingTemplateOldError =
        std::cerr.rdbuf(missingTemplateDiagnostics.rdbuf());
    const bool missingTemplateWrote = missingTemplateExporter.fileExport(
        output.string(), DRW::AC1024, false, &missingTemplate, false, true,
        dx_dxfSourceTextPolicy::Compatible,
        DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible,
        dx_dwgReadCompletenessPolicy::RequireComplete);
    std::cerr.rdbuf(missingTemplateOldError);
    std::ifstream missingTemplateRetainedOutput(output, std::ios::binary);
    const std::string missingTemplateRetainedBytes{
        std::istreambuf_iterator<char>{missingTemplateRetainedOutput},
        std::istreambuf_iterator<char>{}};
    std::filesystem::remove(output, outputRemovalError);
    if (missingTemplateWrote || outputRemovalError
        || missingTemplateRetainedBytes != missingTemplateSentinel
        || missingTemplateDiagnostics.str().find(
               "strict-complete conversion requires successful, complete DWG read disposition")
               == std::string::npos)
        return fail("missing mandatory Template section passed strict-complete output or replaced the destination");

    dx_data rejected;
    dx_iface retry;
    retry.cData = &rejected;
    configure(rejected, 9u);
    auto malformed = rawFrame();
    malformed.m_handle = 0x7A003u;
    malformed.m_rawBytes.pop_back();
    retry.addUnsupportedObject(malformed);
    auto correctedSameAttempt = rawFrame();
    correctedSameAttempt.m_handle = malformed.m_handle;
    if (!rejected.dwgReadOutcome.opaqueSourceCaptureFailed
        || rejected.dwgReadOutcome.opaqueSourceFramesCaptured != 0u
        || DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrameCount(
               rejected) != 0u)
        return fail("malformed opaque source frame was retained");
    retry.addUnsupportedObject(correctedSameAttempt);
    if (!rejected.dwgReadOutcome.opaqueSourceCaptureFailed
        || rejected.dwgReadOutcome.opaqueSourceFramesCaptured != 0u)
        return fail("opaque source capture failure was not sticky within an import");

    configure(rejected, 10u);
    correctedSameAttempt.m_objectOffset = 0x360u;
    retry.addUnsupportedObject(correctedSameAttempt);
    if (rejected.dwgReadOutcome.opaqueSourceCaptureFailed
        || rejected.dwgReadOutcome.opaqueSourceFramesCaptured != 1u
        || DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrame(
               rejected, 10u, malformed.m_handle) == nullptr)
        return fail("corrected opaque frame did not recover on the next import generation");

    dx_data overBudget;
    dx_iface bounded;
    bounded.cData = &overBudget;
    configure(overBudget, 11u);
    DxIfaceStandardDwgCaptureTestAccess::seedOpaqueSourceFrameRetainedBytes(
        overBudget,
        dx_iface::OpaqueDwgSourceFrameCaptureMaxRetainedBytes);
    auto boundedFrame = rawFrame();
    boundedFrame.m_handle = 0x7A004u;
    bounded.addUnsupportedObject(boundedFrame);
    if (!overBudget.dwgReadOutcome.opaqueSourceCaptureFailed
        || overBudget.dwgReadOutcome.opaqueSourceFramesCaptured != 0u
        || DxIfaceStandardDwgCaptureTestAccess::opaqueSourceFrameCount(
               overBudget) != 0u)
        return fail("opaque DWG source byte limit did not fail closed");
    return true;
}

bool rawDxfEntityAdapterCaptureLimitsFailClosed() {
    DRW_RawDxfObject raw;
    raw.name = "CUSTOM_ENTITY";
    raw.handle = 0xE7701u;
    raw.groups.emplace_back(1000, UTF8STRING("opaque-text"));
    raw.groups.emplace_back(310, std::vector<std::uint8_t>{0x11u, 0x22u});
    raw.rawValues.emplace_back("source-spelling");
    const std::size_t expectedBytes = sizeof(dx_ifaceRawEntityEvent)
        + raw.name.size() + 1u
        + raw.groups.size() * sizeof(DRW_Variant)
        + raw.rawValues.size() * sizeof(UTF8STRING)
        + UTF8STRING("opaque-text").size() + 1u
        + 2u
        + raw.rawValues.front().size() + 1u;

    dx_data data;
    dx_iface iface;
    dx_ifaceBlock block;
    iface.cData = &data;
    iface.currentBlock = &block;
    iface.addRawDxfEntity(raw);
    if (data.rawDxfEntityCaptureFailed
        || data.rawDxfEntityRetainedRecords != 1u
        || data.rawDxfEntityRawGroups != raw.groups.size()
        || data.rawDxfEntityRetainedBytes != expectedBytes
        || block.rawEntities.size() != 1u
        || block.rawEntities.front().typedEntityIndex != 0u
        || block.rawEntities.front().record.handle != raw.handle) {
        return fail("raw DXF entity event was not bounded and retained in order");
    }

    const auto verifyRejected = [&raw](dx_data& rejectedData,
                                      const std::string& label,
                                      bool verifyExport) {
        dx_iface rejectedIface;
        dx_ifaceBlock rejectedBlock;
        rejectedIface.cData = &rejectedData;
        rejectedIface.currentBlock = &rejectedBlock;
        rejectedIface.addRawDxfEntity(raw);
        if (!rejectedData.rawDxfEntityCaptureFailed
            || !rejectedBlock.rawEntities.empty())
            return fail("raw DXF entity " + label + " limit did not refuse copy");
        if (!verifyExport)
            return true;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-raw-dxf-entity-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("raw DXF entity guard output path unexpectedly exists");
        if (rejectedIface.fileExport(output.string(), DRW::AC1027, false,
                                     &rejectedData, true))
            return fail("export passed after raw DXF entity capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected raw DXF entity capture published a DXF");
    };

    dx_data byteLimited;
    byteLimited.rawDxfEntityRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes;
    if (!verifyRejected(byteLimited, "bytes", true))
        return false;

    dx_data recordLimited;
    recordLimited.rawDxfEntityRetainedRecords = 100000u;
    if (!verifyRejected(recordLimited, "records", false))
        return false;

    dx_data groupLimited;
    groupLimited.rawDxfEntityRawGroups = 4000000u;
    if (!verifyRejected(groupLimited, "groups", false))
        return false;

    dx_data ownerless;
    dx_iface ownerlessIface;
    ownerlessIface.cData = &ownerless;
    ownerlessIface.addRawDxfEntity(raw);
    if (!ownerless.rawDxfEntityCaptureFailed
        || ownerless.rawDxfEntityRetainedRecords != 0u)
        return fail("ownerless raw DXF entity event was not rejected");
    return true;
}

bool rawDxfEntityTableNameReferencesCloseAtOutput() {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-raw-entity-table-refs-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{output};

        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.sourceVersion = DRW::AC1027;
        dx_iface iface;
        iface.cData = &data;
        iface.currentBlock = data.mBlock;

        DRW_RawDxfObject raw;
        raw.name = "CUSTOM_ENTITY";
        raw.handle = 0xA701u;
        raw.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
        raw.m_version = DRW::AC1027;
        raw.hasRawValues = !binary;
        raw.groups = {
            {5, std::string("A701")},
            {330, std::string("1F")},
            {100, std::string("AcDbEntity")},
            {102, std::string("{RAW_REFERENCE_TEST")},
            {8, std::string("NO_SUCH_NESTED_LAYER")},
            {6, std::string("NO_SUCH_NESTED_LTYPE")},
            {102, std::string("}")},
            {8, std::string("NO_SUCH_LAYER")},
            {6, std::string("NO_SUCH_LTYPE")},
            {1001, std::string("MISSING_XDATA_APP")},
            {1000, std::string("retained-xdata")},
            {1003, std::string("MISSING_XDATA_LAYER")}};
        if (raw.hasRawValues) {
            for (const DRW_Variant& group : raw.groups)
                raw.rawValues.emplace_back(group.c_str());
        }
        iface.addRawDxfEntity(raw);
        if (data.rawDxfEntityCaptureFailed
            || data.mBlock->rawEntities.size() != 1u)
            return fail("raw entity reference fixture was not retained");

        const auto replaceString = [&](std::size_t index,
                                       const std::string& value) {
            DRW_Variant& group =
                data.mBlock->rawEntities.front().record.groups[index];
            if (group.type() != DRW_Variant::STRING)
                return false;
            group = DRW_Variant(group.code(), value);
            if (data.mBlock->rawEntities.front().record.hasRawValues)
                data.mBlock->rawEntities.front().record.rawValues[index] = value;
            return true;
        };
        const auto writeSentinel = [&]() {
            std::ofstream stream(output, std::ios::binary | std::ios::trunc);
            stream << "RAW_ENTITY_TABLE_REFERENCE_SENTINEL\n";
            return static_cast<bool>(stream);
        };
        const auto sentinelUnchanged = [&]() {
            std::ifstream stream(output, std::ios::binary);
            return std::string{std::istreambuf_iterator<char>(stream), {}}
                == "RAW_ENTITY_TABLE_REFERENCE_SENTINEL\n";
        };
        const auto refusesAtomically = [&]() {
            return writeSentinel()
                && !iface.fileExport(output.string(), DRW::AC1027, binary,
                                     &data, false)
                && sentinelUnchanged();
        };
        if (!refusesAtomically())
            return fail("unresolved raw entity layer/linetype references were published");
        if (!replaceString(7u, "0") || !refusesAtomically())
            return fail("unresolved raw entity linetype did not refuse atomically");
        if (!replaceString(8u, "continuous")
            || !refusesAtomically())
            return fail("unresolved XDATA APPID did not refuse atomically");
        if (!replaceString(9u, "ACAD") || !refusesAtomically())
            return fail("unresolved XDATA layer did not refuse atomically");
        if (!replaceString(11u, "0"))
            return fail("could not repair raw XDATA layer name");
        DRW_RawDxfObject& corrected =
            data.mBlock->rawEntities.front().record;
        corrected.groups.emplace_back(1001, std::string("ACAD"));
        if (corrected.hasRawValues)
            corrected.rawValues.emplace_back("ACAD");
        if (!refusesAtomically())
            return fail("duplicate XDATA APPID groups were not refused atomically");
        corrected.groups.pop_back();
        if (corrected.hasRawValues)
            corrected.rawValues.pop_back();
        if (!iface.fileExport(output.string(), DRW::AC1027, binary,
                              &data, false))
            return fail("corrected raw entity/XDATA table names did not retry successfully");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.mBlock->rawEntities.size() != 1u)
            return fail("raw entity table-name output failed readback");
        const DRW_RawDxfObject& actual =
            readback.mBlock->rawEntities.front().record;
        unsigned layerReferences = 0u;
        unsigned lineTypeReferences = 0u;
        bool nestedLayerPreserved = false;
        bool nestedLineTypePreserved = false;
        bool appIdPreserved = false;
        bool xdataLayerPreserved = false;
        bool xdataPayloadPreserved = false;
        for (const DRW_Variant& group : actual.groups) {
            if (group.code() == 8 && group.c_str() != nullptr
                && std::string_view(group.c_str()) == "0")
                ++layerReferences;
            if (group.code() == 6 && group.c_str() != nullptr
                && std::string_view(group.c_str()) == "continuous")
                ++lineTypeReferences;
            nestedLayerPreserved = nestedLayerPreserved
                || (group.code() == 8 && group.c_str() != nullptr
                    && std::string_view(group.c_str())
                        == "NO_SUCH_NESTED_LAYER");
            nestedLineTypePreserved = nestedLineTypePreserved
                || (group.code() == 6 && group.c_str() != nullptr
                    && std::string_view(group.c_str())
                        == "NO_SUCH_NESTED_LTYPE");
            appIdPreserved = appIdPreserved
                || (group.code() == 1001 && group.c_str() != nullptr
                    && std::string_view(group.c_str()) == "ACAD");
            xdataLayerPreserved = xdataLayerPreserved
                || (group.code() == 1003 && group.c_str() != nullptr
                    && std::string_view(group.c_str()) == "0");
            xdataPayloadPreserved = xdataPayloadPreserved
                || (group.code() == 1000 && group.c_str() != nullptr
                    && std::string_view(group.c_str())
                        == "retained-xdata");
        }
        if (layerReferences != 1u || lineTypeReferences != 1u
            || !nestedLayerPreserved || !nestedLineTypePreserved
            || !appIdPreserved || !xdataLayerPreserved
            || !xdataPayloadPreserved) {
            std::ostringstream detail;
            detail << "raw entity table names or nested raw payload changed on readback: layer="
                   << layerReferences << " ltype=" << lineTypeReferences
                   << " groups=" << actual.groups.size()
                   << " nestedLayer=" << nestedLayerPreserved
                   << " nestedLtype=" << nestedLineTypePreserved
                   << " xdataApp=" << appIdPreserved
                   << " xdataLayer=" << xdataLayerPreserved
                   << " xdataPayload=" << xdataPayloadPreserved;
            return fail(detail.str());
        }
    }
    // Legacy DXF names are stored as source-codepage bytes in raw carriers.
    // Exercise the staged name gate with a CP1252 name that is not ASCII so
    // the comparison must decode the raw group and the emitted TABLES row to
    // the same Unicode symbol in both output encodings.
    const std::string utf8LayerName("Caf\xC3\xA9", 5u);
    const std::string cp1252LayerName("Caf\xE9", 4u);
    const std::string utf8LineTypeName("Caf\xC3\xA9Type", 9u);
    const std::string cp1252LineTypeName("Caf\xE9Type", 8u);
    const std::string utf8AppIdName("Caf\xC3\xA9" "App", 8u);
    const std::string cp1252AppIdName("Caf\xE9" "App", 7u);
    for (const bool binary : {false, true}) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-raw-entity-cp1252-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{output};

        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.sourceVersion = DRW::AC1018;
        data.headerC.vars["$DWGCODEPAGE"] =
            new DRW_Variant(3, std::string("ANSI_1252"));
        dx_iface iface;
        iface.cData = &data;
        iface.currentBlock = data.mBlock;

        DRW_Layer layer;
        layer.name = utf8LayerName;
        layer.handle = 0xA718u;
        iface.addLayer(layer);
        DRW_LType lineType;
        lineType.name = utf8LineTypeName;
        lineType.handle = 0xA71Au;
        lineType.desc = "legacy codepage linetype";
        lineType.size = 1;
        lineType.length = 1.0;
        lineType.path = {1.0};
        iface.addLType(lineType);
        DRW_AppId appId;
        appId.name = utf8AppIdName;
        appId.handle = 0xA71Bu;
        iface.addAppId(appId);

        DRW_RawDxfObject raw;
        raw.name = "CUSTOM_ENTITY";
        raw.handle = 0xA719u;
        raw.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
        raw.m_version = DRW::AC1018;
        raw.hasRawValues = true;
        raw.groups = {
            {5, std::string("A719")},
            {330, std::string("1F")},
            {100, std::string("AcDbEntity")},
            {8, cp1252LayerName},
            {6, cp1252LineTypeName},
            {1001, cp1252AppIdName},
            {1000, std::string("retained-cp1252-xdata")},
            {1003, cp1252LayerName}};
        for (const DRW_Variant& group : raw.groups)
            raw.rawValues.emplace_back(group.c_str());
        iface.addRawDxfEntity(raw);
        if (data.rawDxfEntityCaptureFailed
            || data.mBlock->rawEntities.size() != 1u)
            return fail("CP1252 raw entity was not retained");

        if (!iface.fileExport(output.string(), DRW::AC1018, binary,
                              &data, false))
            return fail("CP1252 raw entity table names did not bind at output");

        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(output.string(), &readback, false)
            || readback.mBlock->rawEntities.size() != 1u)
            return fail("CP1252 raw entity table names failed readback");
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1018, true);
        codec.setCodePage("ANSI_1252", true);
        unsigned layerReferences = 0u, lineTypeReferences = 0u;
        unsigned appIdReferences = 0u, xdataLayerReferences = 0u;
        bool layerTableRowPreserved = false;
        bool lineTypeTableRowPreserved = false;
        bool appIdTableRowPreserved = false;
        for (const DRW_Layer& actualLayer : readback.layers)
            layerTableRowPreserved = layerTableRowPreserved
                || actualLayer.name == utf8LayerName;
        for (const DRW_LType& actualLineType : readback.lineTypes)
            lineTypeTableRowPreserved = lineTypeTableRowPreserved
                || actualLineType.name == utf8LineTypeName;
        for (const DRW_AppId& actualAppId : readback.appIds)
            appIdTableRowPreserved = appIdTableRowPreserved
                || actualAppId.name == utf8AppIdName;
        for (const DRW_Variant& group :
             readback.mBlock->rawEntities.front().record.groups) {
            if ((group.code() == 6 || group.code() == 8
                 || group.code() == 1001 || group.code() == 1003)
                && group.type() == DRW_Variant::STRING
                && group.c_str() != nullptr) {
                const std::string decoded = codec.toUtf8(group.c_str());
                if (codec.lastDecodeObservation().issues != 0u)
                    return fail("CP1252 raw entity name had a decode issue");
                if (group.code() == 8 && decoded == utf8LayerName)
                    ++layerReferences;
                if (group.code() == 6 && decoded == utf8LineTypeName)
                    ++lineTypeReferences;
                if (group.code() == 1001 && decoded == utf8AppIdName)
                    ++appIdReferences;
                if (group.code() == 1003 && decoded == utf8LayerName)
                    ++xdataLayerReferences;
            }
        }
        if (!layerTableRowPreserved || !lineTypeTableRowPreserved
            || !appIdTableRowPreserved || layerReferences != 1u
            || lineTypeReferences != 1u || appIdReferences != 1u
            || xdataLayerReferences != 1u)
            return fail("CP1252 raw entity/table names changed on readback");
    }
    return true;
}

bool rawDxfSectionAdapterCaptureLimitsFailClosed() {
    DRW_RawDxfSection section;
    section.m_name = "CUSTOM_SECTION";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups.emplace_back(1, UTF8STRING("opaque-section-text"));
    section.m_groups.emplace_back(70, std::int32_t{7});
    section.m_groups.emplace_back(
        310, std::vector<std::uint8_t>{0x21u, 0x22u, 0x23u});
    section.m_rawValues.emplace_back("original-source-spelling");
    const std::size_t expectedBytes = sizeof(DRW_RawDxfSection)
        + section.m_name.size() + 1u
        + section.m_groups.size() * sizeof(DRW_Variant)
        + section.m_rawValues.size() * sizeof(UTF8STRING)
        + UTF8STRING("opaque-section-text").size() + 1u
        + 3u
        + section.m_rawValues.front().size() + 1u;

    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    iface.addRawDxfSection(section);
    if (data.rawDxfSectionCaptureFailed
        || data.rawDxfSectionRetainedRecords != 1u
        || data.rawDxfSectionRetainedGroups != section.m_groups.size()
        || data.rawDxfSectionRetainedBytes != expectedBytes
        || data.rawDxfSections.size() != 1u)
        return fail("raw DXF section callback did not retain exact bounded copy");

    section.m_groups.front().addString(1, "mutated-after-callback");
    section.m_rawValues.front() = "mutated-source-spelling";
    const DRW_RawDxfSection& retained = data.rawDxfSections.front();
    if (retained.m_name != "CUSTOM_SECTION"
        || retained.m_groups.size() != 3u
        || retained.m_groups.front().c_str() == nullptr
        || UTF8STRING(retained.m_groups.front().c_str())
            != "opaque-section-text"
        || retained.m_groups[1].i_val() != 7
        || retained.m_groups[2].binary() == nullptr
        || *retained.m_groups[2].binary()
            != std::vector<std::uint8_t>{0x21u, 0x22u, 0x23u}
        || retained.m_rawValues
            != std::vector<UTF8STRING>{"original-source-spelling"})
        return fail("raw DXF section callback did not deep-copy retained values");

    const auto verifyRejected = [](dx_data& rejectedData,
                                   const std::string& label,
                                   bool verifyExport) {
        dx_iface rejectedIface;
        rejectedIface.cData = &rejectedData;
        DRW_RawDxfSection rejectedSection;
        rejectedSection.m_name = "LIMIT_CONTROL";
        rejectedSection.m_groups.emplace_back(1, UTF8STRING("value"));
        rejectedSection.m_rawValues.emplace_back("raw-value");
        rejectedIface.addRawDxfSection(rejectedSection);
        if (!rejectedData.rawDxfSectionCaptureFailed
            || !rejectedData.rawDxfSections.empty())
            return fail("raw DXF section " + label
                        + " limit did not refuse copy");
        if (!verifyExport)
            return true;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-raw-dxf-section-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("raw DXF section guard output path unexpectedly exists");
        if (rejectedIface.fileExport(output.string(), DRW::AC1027, false,
                                     &rejectedData, true))
            return fail("export passed after raw DXF section capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected raw DXF section capture published a DXF");
    };

    dx_data byteLimited;
    byteLimited.rawDxfSectionRetainedBytes =
        dx_iface::RawDxfSectionCaptureMaxRetainedBytes;
    if (!verifyRejected(byteLimited, "bytes", true))
        return false;

    dx_data recordLimited;
    recordLimited.rawDxfSectionRetainedRecords =
        dx_iface::RawDxfSectionCaptureMaxRecords;
    if (!verifyRejected(recordLimited, "records", false))
        return false;

    dx_data groupLimited;
    groupLimited.rawDxfSectionRetainedGroups =
        dx_iface::RawDxfSectionCaptureMaxGroups;
    if (!verifyRejected(groupLimited, "groups", false))
        return false;
    return true;
}

bool plotSettingsCallbackCaptureLimitsFailClosed() {
    DRW_PlotSettings settings;
    settings.name = "PLOT_SETTINGS_RECORD";
    settings.pageSetupName = "Generated Page Setup";
    settings.printerConfig = "PDF.pc3";
    settings.paperSize = "ISO_A4";
    settings.plotViewName = "Model";
    settings.currentStyleSheet = "monochrome.ctb";
    const std::size_t expectedBytes = sizeof(DRW_PlotSettings)
        + 2u * sizeof(void*)
        + settings.name.size() + 1u
        + settings.pageSetupName.size() + 1u
        + settings.printerConfig.size() + 1u
        + settings.paperSize.size() + 1u
        + settings.plotViewName.size() + 1u
        + settings.currentStyleSheet.size() + 1u;

    dx_data data;
    dx_iface iface;
    iface.cData = &data;
    iface.addPlotSettings(&settings);
    if (data.plotSettingsCaptureFailed
        || data.plotSettingsRetainedRecords != 1u
        || data.plotSettingsRetainedBytes != expectedBytes
        || data.plotSettings.size() != 1u)
        return fail("PLOTSETTINGS callback did not retain exact bounded copy");

    settings.pageSetupName = "mutated-after-callback";
    const DRW_PlotSettings& retained = data.plotSettings.front();
    if (retained.name != "PLOT_SETTINGS_RECORD"
        || retained.pageSetupName != "Generated Page Setup"
        || retained.printerConfig != "PDF.pc3"
        || retained.paperSize != "ISO_A4"
        || retained.plotViewName != "Model"
        || retained.currentStyleSheet != "monochrome.ctb")
        return fail("PLOTSETTINGS callback did not deep-copy dynamic strings");

    const auto verifyRejected = [](dx_data& rejectedData,
                                   const std::string& label,
                                   bool verifyExport) {
        dx_iface rejectedIface;
        rejectedIface.cData = &rejectedData;
        DRW_PlotSettings rejectedSettings;
        rejectedSettings.name = "LIMITED_PLOT_SETTINGS";
        rejectedSettings.pageSetupName = "Boundary Setup";
        rejectedIface.addPlotSettings(&rejectedSettings);
        if (!rejectedData.plotSettingsCaptureFailed
            || !rejectedData.plotSettings.empty())
            return fail("PLOTSETTINGS " + label
                        + " limit did not refuse copy");
        if (!verifyExport)
            return true;

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-plotsettings-capture-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("PLOTSETTINGS guard output path unexpectedly exists");
        if (rejectedIface.fileExport(output.string(), DRW::AC1027, false,
                                     &rejectedData, true))
            return fail("export passed after PLOTSETTINGS capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected PLOTSETTINGS capture published a DXF");
    };

    dx_data byteLimited;
    byteLimited.plotSettingsRetainedBytes =
        dx_iface::PlotSettingsCaptureMaxRetainedBytes;
    if (!verifyRejected(byteLimited, "bytes", true))
        return false;

    dx_data recordLimited;
    recordLimited.plotSettingsRetainedRecords =
        dx_iface::PlotSettingsCaptureMaxRecords;
    if (!verifyRejected(recordLimited, "records", false))
        return false;
    return true;
}

bool adapterRefusesUnqualifiedCapturedObjects(
        dx_data& data, const std::string& diagnosticToken,
        const std::string& fileStem) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / (fileStem + "-" + std::to_string(nonce) + ".dxf");
    const std::string sentinel = "existing unqualified-object destination\n";
    {
        std::ofstream existing(output, std::ios::binary | std::ios::trunc);
        existing.write(sentinel.data(),
                       static_cast<std::streamsize>(sentinel.size()));
        if (!existing)
            return false;
    }

    std::ostringstream diagnostics;
    std::streambuf* previousErrorBuffer =
        std::cerr.rdbuf(diagnostics.rdbuf());
    dx_iface writer;
    const bool outputSucceeded = writer.fileExport(
        output.string(), DRW::AC1027, false, &data, true);
    std::cerr.rdbuf(previousErrorBuffer);

    std::string actualDestination;
    {
        std::ifstream existing(output, std::ios::binary);
        actualDestination.assign(std::istreambuf_iterator<char>(existing),
                                 std::istreambuf_iterator<char>());
    }
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    return !outputSucceeded && actualDestination == sentinel
        && diagnostics.str().find(diagnosticToken) != std::string::npos;
}

bool actionPathObjectCallbackCaptureLimitsFailClosed() {
    const auto expectedBytes = [](const DRW_TableEntry& value,
                                  std::size_t inlineBytes) {
        return inlineBytes + value.name.size() + 1u
            + value.reactorHandles.size() * sizeof(std::uint32_t)
            + dx_iface::ActionPathObjectListNodeBytes;
    };

    DRW_MotionPath motionPath;
    motionPath.handle = 0xF001u;
    motionPath.parentHandle = 0xF0F0u;
    motionPath.name = "camera-path";
    motionPath.reactorHandles.push_back(0xF002u);
    motionPath.m_classVersion = 7;
    motionPath.m_cameraPathHandle = 0xA101u;
    motionPath.m_targetPathHandle = 0xA102u;
    motionPath.m_viewTableHandle = 0xA103u;
    motionPath.m_frames = 240;
    motionPath.m_frameRate = 60;
    motionPath.m_cornerDeceleration = true;

    DRW_CurvePath curvePath;
    curvePath.handle = 0xF003u;
    curvePath.name = "curve-path";
    curvePath.m_classVersion = 9;
    curvePath.m_entityHandle = 0xB101u;

    DRW_PointPath pointPath;
    pointPath.handle = 0xF004u;
    pointPath.name = "point-path";
    pointPath.m_classVersion = 11;
    pointPath.m_point = DRW_Coord{1.25, -2.5, 3.75};

    DRW_ObjectPtr objectPtr;
    objectPtr.handle = 0xF005u;
    objectPtr.name = "object-pointer";
    objectPtr.reactorHandles.push_back(0xF006u);

    dx_data captured;
    dx_iface receiver;
    receiver.cData = &captured;
    receiver.addMotionPath(motionPath);
    receiver.addCurvePath(curvePath);
    receiver.addPointPath(pointPath);
    receiver.addObjectPtr(objectPtr);

    const std::size_t expectedTotalBytes =
        expectedBytes(motionPath, sizeof(DRW_MotionPath))
        + expectedBytes(curvePath, sizeof(DRW_CurvePath))
        + expectedBytes(pointPath, sizeof(DRW_PointPath))
        + expectedBytes(objectPtr, sizeof(DRW_ObjectPtr));
    if (captured.actionPathObjectCaptureFailed
        || captured.actionPathObjectRetainedRecords != 4u
        || captured.actionPathObjectRetainedBytes != expectedTotalBytes
        || captured.motionPaths.size() != 1u
        || captured.curvePaths.size() != 1u
        || captured.pointPaths.size() != 1u
        || captured.objectPtrs.size() != 1u)
        return fail("action-path OBJECTS callbacks were not retained within the aggregate budget");

    const DRW_MotionPath& retainedMotionPath = captured.motionPaths.front();
    const DRW_CurvePath& retainedCurvePath = captured.curvePaths.front();
    const DRW_PointPath& retainedPointPath = captured.pointPaths.front();
    const DRW_ObjectPtr& retainedObjectPtr = captured.objectPtrs.front();
    if (retainedMotionPath.handle != motionPath.handle
        || retainedMotionPath.parentHandle != motionPath.parentHandle
        || retainedMotionPath.name != motionPath.name
        || retainedMotionPath.reactorHandles != motionPath.reactorHandles
        || retainedMotionPath.m_classVersion != motionPath.m_classVersion
        || retainedMotionPath.m_cameraPathHandle
            != motionPath.m_cameraPathHandle
        || retainedMotionPath.m_targetPathHandle
            != motionPath.m_targetPathHandle
        || retainedMotionPath.m_viewTableHandle
            != motionPath.m_viewTableHandle
        || retainedMotionPath.m_frames != motionPath.m_frames
        || retainedMotionPath.m_frameRate != motionPath.m_frameRate
        || retainedMotionPath.m_cornerDeceleration
            != motionPath.m_cornerDeceleration
        || retainedCurvePath.handle != curvePath.handle
        || retainedCurvePath.name != curvePath.name
        || retainedCurvePath.m_classVersion != curvePath.m_classVersion
        || retainedCurvePath.m_entityHandle != curvePath.m_entityHandle
        || retainedPointPath.handle != pointPath.handle
        || retainedPointPath.name != pointPath.name
        || retainedPointPath.m_classVersion != pointPath.m_classVersion
        || retainedPointPath.m_point.x != pointPath.m_point.x
        || retainedPointPath.m_point.y != pointPath.m_point.y
        || retainedPointPath.m_point.z != pointPath.m_point.z
        || retainedObjectPtr.handle != objectPtr.handle
        || retainedObjectPtr.name != objectPtr.name
        || retainedObjectPtr.reactorHandles != objectPtr.reactorHandles)
        return fail("action-path OBJECTS callback values or common table-entry fields changed during capture");

    dx_data recordLimited;
    recordLimited.actionPathObjectRetainedRecords =
        dx_iface::ActionPathObjectCaptureMaxRecords - 1u;
    dx_iface recordLimitedReceiver;
    recordLimitedReceiver.cData = &recordLimited;
    recordLimitedReceiver.addMotionPath(motionPath);
    recordLimitedReceiver.addCurvePath(curvePath);
    if (!recordLimited.actionPathObjectCaptureFailed
        || recordLimited.actionPathObjectRetainedRecords
            != dx_iface::ActionPathObjectCaptureMaxRecords
        || recordLimited.motionPaths.size() != 1u
        || !recordLimited.curvePaths.empty())
        return fail("action-path OBJECTS exact record bound or sticky refusal changed");

    const std::size_t onePointPathBytes =
        expectedBytes(pointPath, sizeof(DRW_PointPath));
    dx_data byteLimited;
    byteLimited.actionPathObjectRetainedBytes =
        dx_iface::ActionPathObjectCaptureMaxRetainedBytes
        - onePointPathBytes + 1u;
    dx_iface byteLimitedReceiver;
    byteLimitedReceiver.cData = &byteLimited;
    byteLimitedReceiver.addPointPath(pointPath);
    byteLimitedReceiver.addObjectPtr(objectPtr);
    if (!byteLimited.actionPathObjectCaptureFailed
        || byteLimited.actionPathObjectRetainedRecords != 0u
        || byteLimited.actionPathObjectRetainedBytes
            != dx_iface::ActionPathObjectCaptureMaxRetainedBytes
                - onePointPathBytes + 1u
        || !byteLimited.pointPaths.empty()
        || !byteLimited.objectPtrs.empty())
        return fail("action-path OBJECTS byte-limit failure did not remain atomic and sticky");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path refusedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-action-path-capture-refusal-"
           + std::to_string(nonce) + ".dxf");
    std::ostringstream diagnostics;
    std::streambuf* previousErrorBuffer = std::cerr.rdbuf(diagnostics.rdbuf());
    dx_iface refusingWriter;
    const bool outputSucceeded = refusingWriter.fileExport(
        refusedOutput.string(), DRW::AC1027, false, &byteLimited, true);
    std::cerr.rdbuf(previousErrorBuffer);
    const bool outputWasPublished = std::filesystem::exists(refusedOutput);
    if (outputWasPublished) {
        std::error_code ignored;
        std::filesystem::remove(refusedOutput, ignored);
    }
    if (outputSucceeded || outputWasPublished
        || diagnostics.str().find("MotionPath/CurvePath/PointPath/ObjectPtr")
            == std::string::npos)
        return fail("action-path OBJECTS capture failure did not block output with a specific diagnostic");

    if (!adapterRefusesUnqualifiedCapturedObjects(
            captured, "no source- and graph-qualified adapter output path",
            "libdxfrw-action-path-unqualified"))
        return fail("retained action-path OBJECTS records were dropped or changed an existing destination instead of refusing output");

    std::cout << "bounded MotionPath/CurvePath/PointPath/ObjectPtr typed callback capture passes; output qualification remains separate\n";
    return true;
}

bool sunStudyCallbackCaptureLimitsFailClosed() {
    DRW_SunStudy study;
    study.handle = 0xF101u;
    study.parentHandle = 0xF1F0u;
    study.name = "sun-study";
    study.reactorHandles.push_back(0xF102u);
    study.m_classVersion = 4;
    study.m_setupName = "morning";
    study.m_description = "winter-light";
    study.m_sheetSetName = "site-plan";
    study.m_sheetSubsetName = "north-wing";
    study.m_outputType = 2;
    study.m_useSubset = true;
    study.m_selectDatesFromCalendar = true;
    study.m_selectRangeOfDates = true;
    study.m_lockViewports = true;
    study.m_labelViewports = false;
    study.m_startTime = 100;
    study.m_endTime = 400;
    study.m_interval = 15;
    study.m_shadePlotType = 6;
    study.m_viewportCount = 3;
    study.m_rowCount = 2;
    study.m_columnCount = 4;
    study.m_spacing = 1.5;
    study.m_dates = {{2460000, 3600000}, {2460001, 7200000}};
    study.m_hours = {true, false, true, true};
    study.m_pageSetupWizardHandle = 0xA101u;
    study.m_viewHandle = 0xA102u;
    study.m_visualStyleHandle = 0xA103u;
    study.m_textStyleHandle = 0xA104u;

    const std::size_t expectedBytes = sizeof(DRW_SunStudy)
        + study.name.size() + 1u
        + study.reactorHandles.size() * sizeof(std::uint32_t)
        + study.m_setupName.size() + 1u
        + study.m_description.size() + 1u
        + study.m_sheetSetName.size() + 1u
        + study.m_sheetSubsetName.size() + 1u
        + study.m_dates.size() * sizeof(DRW_SunStudyDate)
        + study.m_hours.size() * sizeof(bool)
        + dx_iface::SunStudyListNodeBytes;

    dx_data captured;
    dx_iface receiver;
    receiver.cData = &captured;
    receiver.addSunStudy(study);
    if (captured.sunStudyCaptureFailed
        || captured.sunStudyRetainedRecords != 1u
        || captured.sunStudyRetainedBytes != expectedBytes
        || captured.sunStudies.size() != 1u)
        return fail("SUNSTUDY typed callback did not retain its bounded payload");

    const DRW_SunStudy& retained = captured.sunStudies.front();
    if (retained.handle != study.handle
        || retained.parentHandle != study.parentHandle
        || retained.name != study.name
        || retained.reactorHandles != study.reactorHandles
        || retained.m_classVersion != study.m_classVersion
        || retained.m_setupName != study.m_setupName
        || retained.m_description != study.m_description
        || retained.m_sheetSetName != study.m_sheetSetName
        || retained.m_sheetSubsetName != study.m_sheetSubsetName
        || retained.m_outputType != study.m_outputType
        || retained.m_useSubset != study.m_useSubset
        || retained.m_selectDatesFromCalendar
            != study.m_selectDatesFromCalendar
        || retained.m_selectRangeOfDates != study.m_selectRangeOfDates
        || retained.m_lockViewports != study.m_lockViewports
        || retained.m_labelViewports != study.m_labelViewports
        || retained.m_startTime != study.m_startTime
        || retained.m_endTime != study.m_endTime
        || retained.m_interval != study.m_interval
        || retained.m_shadePlotType != study.m_shadePlotType
        || retained.m_viewportCount != study.m_viewportCount
        || retained.m_rowCount != study.m_rowCount
        || retained.m_columnCount != study.m_columnCount
        || retained.m_spacing != study.m_spacing
        || retained.m_dates.size() != study.m_dates.size()
        || retained.m_dates[0].m_julianDay != study.m_dates[0].m_julianDay
        || retained.m_dates[0].m_milliseconds
            != study.m_dates[0].m_milliseconds
        || retained.m_dates[1].m_julianDay != study.m_dates[1].m_julianDay
        || retained.m_dates[1].m_milliseconds
            != study.m_dates[1].m_milliseconds
        || retained.m_hours != study.m_hours
        || retained.m_pageSetupWizardHandle
            != study.m_pageSetupWizardHandle
        || retained.m_viewHandle != study.m_viewHandle
        || retained.m_visualStyleHandle != study.m_visualStyleHandle
        || retained.m_textStyleHandle != study.m_textStyleHandle)
        return fail("SUNSTUDY typed callback fields changed during retention");

    dx_data recordLimited;
    recordLimited.sunStudyRetainedRecords =
        dx_iface::SunStudyCaptureMaxRecords - 1u;
    dx_iface recordLimitedReceiver;
    recordLimitedReceiver.cData = &recordLimited;
    recordLimitedReceiver.addSunStudy(study);
    recordLimitedReceiver.addSunStudy(study);
    if (!recordLimited.sunStudyCaptureFailed
        || recordLimited.sunStudyRetainedRecords
            != dx_iface::SunStudyCaptureMaxRecords
        || recordLimited.sunStudies.size() != 1u)
        return fail("SUNSTUDY exact record limit or sticky refusal changed");

    dx_data byteLimited;
    byteLimited.sunStudyRetainedBytes =
        dx_iface::SunStudyCaptureMaxRetainedBytes - expectedBytes + 1u;
    dx_iface byteLimitedReceiver;
    byteLimitedReceiver.cData = &byteLimited;
    byteLimitedReceiver.addSunStudy(study);
    if (!byteLimited.sunStudyCaptureFailed
        || byteLimited.sunStudyRetainedRecords != 0u
        || byteLimited.sunStudyRetainedBytes
            != dx_iface::SunStudyCaptureMaxRetainedBytes - expectedBytes + 1u
        || !byteLimited.sunStudies.empty())
        return fail("SUNSTUDY over-budget copy was not rejected atomically");

    dx_data itemLimited;
    dx_iface itemLimitedReceiver;
    itemLimitedReceiver.cData = &itemLimited;
    DRW_SunStudy tooManyHours = study;
    tooManyHours.m_hours.resize(
        static_cast<std::size_t>(DRW_SunStudy::kMaxHourCount) + 1u, true);
    itemLimitedReceiver.addSunStudy(tooManyHours);
    if (!itemLimited.sunStudyCaptureFailed
        || itemLimited.sunStudyRetainedRecords != 0u
        || !itemLimited.sunStudies.empty())
        return fail("SUNSTUDY typed callback exceeded its bounded hour vector");

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::filesystem::path refusedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-sunstudy-capture-refusal-"
           + std::to_string(nonce) + ".dxf");
    std::ostringstream diagnostics;
    std::streambuf* previousErrorBuffer = std::cerr.rdbuf(diagnostics.rdbuf());
    dx_iface refusingWriter;
    const bool outputSucceeded = refusingWriter.fileExport(
        refusedOutput.string(), DRW::AC1027, false, &byteLimited, true);
    std::cerr.rdbuf(previousErrorBuffer);
    const bool outputWasPublished = std::filesystem::exists(refusedOutput);
    if (outputWasPublished) {
        std::error_code ignored;
        std::filesystem::remove(refusedOutput, ignored);
    }
    if (outputSucceeded || outputWasPublished
        || diagnostics.str().find("SUNSTUDY callback capture")
            == std::string::npos)
        return fail("SUNSTUDY callback capture failure did not block output before publication");

    if (!adapterRefusesUnqualifiedCapturedObjects(
            captured, "SUNSTUDY records are retained",
            "libdxfrw-sunstudy-unqualified"))
        return fail("retained SUNSTUDY record changed the destination instead of refusing unqualified output");

    std::cout << "bounded SUNSTUDY typed callback retention and limits pass; graph/output qualification remains separate\n";
    return true;
}
}

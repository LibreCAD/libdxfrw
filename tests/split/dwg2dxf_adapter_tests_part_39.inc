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
bool fieldCarrierTypedCaptureLimitsFailClosed() {
    DRW_Field field;
    field.name = "field-entry";
    field.m_evaluatorId = "Text";
    field.m_fieldCode = "generated-code";
    field.m_formatString = "generated-format";
    field.m_evaluationErrorMessage = "generated-error";
    field.m_valueString = "generated-cache";
    field.m_childHandles = {0x11u, 0x12u};
    field.m_objectHandles = {0x21u};
    field.m_value.m_value = DRW_Variant(1, UTF8STRING("root-value"));
    field.m_value.m_formatString = "root-format";
    field.m_value.m_valueString = "root-text";
    field.m_value.m_rawData = {1u, 2u, 3u};
    DRW_Field::ChildValue child;
    child.m_key = "child-key";
    child.m_value.m_value = DRW_Variant(1, UTF8STRING("child-value"));
    child.m_value.m_formatString = "child-format";
    child.m_value.m_valueString = "child-text";
    child.m_value.m_rawData = {4u, 5u};
    field.m_childValues.push_back(child);

    DRW_FieldList fieldList;
    fieldList.name = "field-list-entry";
    fieldList.m_fieldHandles = {0x31u, 0x32u};

    const std::size_t expectedItems = field.m_childHandles.size()
        + field.m_objectHandles.size() + field.m_childValues.size()
        + fieldList.m_fieldHandles.size();
    const auto variantBytes = [](const DRW_Variant& value) {
        return value.type() == DRW_Variant::STRING
            ? value.content.s->size() + 2u : 2u;
    };
    const auto cadValueBytes = [&variantBytes](const DRW_CadValue& value) {
        return sizeof(DRW_Variant) + variantBytes(value.m_value)
            + value.m_formatString.size() + 1u
            + value.m_valueString.size() + 1u + value.m_rawData.size();
    };
    const std::size_t expectedFieldBytes = sizeof(DRW_Field)
        + field.name.size() + 1u
        + field.m_evaluatorId.size() + 1u
        + field.m_fieldCode.size() + 1u
        + field.m_formatString.size() + 1u
        + field.m_evaluationErrorMessage.size() + 1u
        + field.m_valueString.size() + 1u
        + field.m_childHandles.size() * sizeof(std::uint32_t)
        + field.m_objectHandles.size() * sizeof(std::uint32_t)
        + field.m_childValues.size() * sizeof(DRW_Field::ChildValue)
        + cadValueBytes(field.m_value)
        + child.m_key.size() + 1u + cadValueBytes(child.m_value)
        + 2u * sizeof(void*);
    const std::size_t expectedFieldListBytes = sizeof(DRW_FieldList)
        + fieldList.name.size() + 1u
        + fieldList.m_fieldHandles.size() * sizeof(std::uint32_t)
        + 2u * sizeof(void*);
    const std::size_t expectedBytes =
        expectedFieldBytes + expectedFieldListBytes;

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addField(field);
    captureIface.addFieldList(fieldList);
    if (captured.fieldCarrierTypedCaptureFailed
        || captured.fields.size() != 1u || captured.fieldLists.size() != 1u
        || captured.fieldCarrierTypedRetainedRecords != 2u
        || captured.fieldCarrierTypedItemCount != expectedItems
        || captured.fieldCarrierTypedRetainedBytes != expectedBytes)
        return fail("typed FIELD/FIELDLIST callback copies were not bounded and accounted: failed="
            + std::to_string(captured.fieldCarrierTypedCaptureFailed)
            + " fields=" + std::to_string(captured.fields.size())
            + " lists=" + std::to_string(captured.fieldLists.size())
            + " records="
            + std::to_string(captured.fieldCarrierTypedRetainedRecords)
            + " items=" + std::to_string(captured.fieldCarrierTypedItemCount)
            + " expected-items=" + std::to_string(expectedItems)
            + " bytes="
            + std::to_string(captured.fieldCarrierTypedRetainedBytes)
            + " expected-bytes=" + std::to_string(expectedBytes));

    dx_data exact;
    exact.fieldCarrierTypedRetainedRecords = 100000u - 2u;
    exact.fieldCarrierTypedItemCount = 1000000u - expectedItems;
    exact.fieldCarrierTypedRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - expectedBytes;
    dx_iface exactIface;
    exactIface.cData = &exact;
    exactIface.addField(field);
    exactIface.addFieldList(fieldList);
    if (exact.fieldCarrierTypedCaptureFailed
        || exact.fieldCarrierTypedRetainedRecords != 100000u
        || exact.fieldCarrierTypedItemCount != 1000000u
        || exact.fieldCarrierTypedRetainedBytes
            != DRW::kMaxDxfBinaryPayloadBytes
        || exact.fields.size() != 1u || exact.fieldLists.size() != 1u)
        return fail("typed FIELD/FIELDLIST exact aggregate limits were not admitted");

    field.m_fieldCode = "mutated-after-callback";
    fieldList.m_fieldHandles.clear();
    if (captured.fields.front().m_fieldCode != "generated-code"
        || captured.fieldLists.front().m_fieldHandles.size() != 2u)
        return fail("typed FIELD/FIELDLIST callbacks did not retain deep copies");

    const auto rejected = [&field](const std::string& label,
                                   std::size_t retainedBytes,
                                   std::size_t retainedRecords,
                                   std::size_t retainedItems) {
        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.importGeneration = 1u;
        data.fieldCarrierImport.generation = 1u;
        data.fieldCarrierTypedRetainedBytes = retainedBytes;
        data.fieldCarrierTypedRetainedRecords = retainedRecords;
        data.fieldCarrierTypedItemCount = retainedItems;
        dx_iface iface;
        iface.cData = &data;
        iface.addField(field);
        iface.addField(field);
        if (!data.fieldCarrierTypedCaptureFailed || !data.fields.empty()
            || data.fieldCarrierTypedRetainedRecords != retainedRecords
            || data.fieldCarrierTypedItemCount != retainedItems
            || data.fieldCarrierTypedRetainedBytes != retainedBytes)
            return fail("typed FIELD/FIELDLIST " + label
                        + " limit did not refuse copy and remain sticky");
        if (!data.fieldCarrierImport.typedResourceLimitExceeded
            || data.fieldCarrierImport.typedCaptureFailed)
            return fail("typed FIELD/FIELDLIST " + label
                        + " limit was not classified as a resource refusal");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-field-carrier-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("typed FIELD/FIELDLIST guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after typed FIELD/FIELDLIST capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected typed FIELD/FIELDLIST capture published a DXF");
    };
    field.m_fieldCode = "generated-code";
    if (!rejected("bytes-one-over",
                  DRW::kMaxDxfBinaryPayloadBytes - expectedFieldBytes + 1u,
                  0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("items", 0u, 0u, 1000000u))
        return false;

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2u;
    stale.fieldCarrierImport.generation = 1u;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addField(field);
    stale.fieldCarrierImport.generation = 2u;
    staleIface.addField(field);
    if (!stale.fieldCarrierTypedCaptureFailed
        || !stale.fieldCarrierImport.typedCaptureFailed
        || !stale.fields.empty())
        return fail("stale typed FIELD capture did not remain sticky on retry");

    dx_data tracked;
    tracked.sourceFormat = dx_source_format::DXF;
    tracked.importGeneration = 1u;
    tracked.fieldCarrierImport.generation = 1u;
    field.m_fieldCode = "generated-code";
    fieldList.m_fieldHandles = {0x31u, 0x32u};
    dx_iface trackedIface;
    trackedIface.cData = &tracked;
    trackedIface.addField(field);
    trackedIface.addFieldList(fieldList);
    if (tracked.fieldCarrierTypedCaptureFailed
        || tracked.fieldCarrierImport.typedCallbacks != 2u
        || tracked.fieldCarrierImport.typedItemCount != expectedItems
        || tracked.fieldCarrierImport.typedRetainedBytes != expectedBytes)
        return fail("tracked FIELD/FIELDLIST receipt did not match typed captures");
    return true;
}

bool mLineStyleTypedCaptureLimitsFailClosed() {
    DRW_MLineStyle style;
    style.name = "generated-mline-style";
    style.description = "generated description";
    style.fillColorName = "fill-name";
    style.fillColorBookName = "fill-book";
    DRW_MLineElement element;
    element.offset = 0.75;
    element.colorName = "line-color";
    element.colorBookName = "line-book";
    element.linetype = "DASHED";
    style.elements.push_back(element);
    const std::size_t expectedItems = style.elements.size() * 2u;
    const std::size_t expectedBytes = sizeof(DRW_MLineStyle)
        + style.name.size() + 1u
        + style.description.size() + 1u
        + style.fillColorName.size() + 1u
        + style.fillColorBookName.size() + 1u
        + style.elements.size() * sizeof(DRW_MLineElement)
        + style.elements.size()
        + element.colorName.size() + 1u
        + element.colorBookName.size() + 1u
        + element.linetype.size() + 1u
        + 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addMLineStyle(style);
    if (captured.mLineStyleCaptureFailed || captured.mLineStyles.size() != 1u
        || captured.mLineStyleRetainedRecords != 1u
        || captured.mLineStyleRetainedItems != expectedItems
        || captured.mLineStyleRetainedBytes != expectedBytes
        || captured.namedResourceTypedRetainedRecords != 1u
        || captured.namedResourceTypedRetainedBytes != expectedBytes)
        return fail("typed MLineStyle callback copy was not bounded and accounted: failed="
            + std::to_string(captured.mLineStyleCaptureFailed)
            + " records=" + std::to_string(captured.mLineStyleRetainedRecords)
            + " items=" + std::to_string(captured.mLineStyleRetainedItems)
            + " expected-items=" + std::to_string(expectedItems)
            + " bytes=" + std::to_string(captured.mLineStyleRetainedBytes)
            + " expected-bytes=" + std::to_string(expectedBytes)
            + " named-records="
            + std::to_string(captured.namedResourceTypedRetainedRecords)
            + " named-bytes="
            + std::to_string(captured.namedResourceTypedRetainedBytes));
    style.elements.front().linetype = "mutated-after-callback";
    if (captured.mLineStyles.front().elements.front().linetype != "DASHED")
        return fail("typed MLineStyle callback did not retain a deep copy");

    const auto rejected = [&style](const std::string& label,
                                   std::size_t retainedBytes,
                                   std::size_t retainedRecords,
                                   std::size_t retainedItems) {
        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.importGeneration = 1u;
        data.namedResourceImport.generation = 1u;
        data.mLineStyleRetainedBytes = retainedBytes;
        data.mLineStyleRetainedRecords = retainedRecords;
        data.mLineStyleRetainedItems = retainedItems;
        dx_iface iface;
        iface.cData = &data;
        iface.addMLineStyle(style);
        iface.addMLineStyle(style);
        if (!data.mLineStyleCaptureFailed || !data.mLineStyles.empty()
            || data.mLineStyleRetainedRecords != retainedRecords
            || data.mLineStyleRetainedItems != retainedItems
            || data.mLineStyleRetainedBytes != retainedBytes)
            return fail("typed MLineStyle " + label
                        + " limit did not refuse copy and remain sticky");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-mline-style-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("typed MLineStyle guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after typed MLineStyle capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected typed MLineStyle capture published a DXF");
    };
    if (!rejected("bytes", DRW::kMaxDxfBinaryPayloadBytes, 0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("items", 0u, 0u, 1000000u))
        return false;

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2u;
    stale.namedResourceImport.generation = 1u;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addMLineStyle(style);
    stale.namedResourceImport.generation = 2u;
    staleIface.addMLineStyle(style);
    if (!stale.mLineStyleCaptureFailed || !stale.mLineStyles.empty())
        return fail("stale typed MLineStyle capture did not remain sticky on retry");

    dx_data tracked;
    tracked.sourceFormat = dx_source_format::DXF;
    tracked.importGeneration = 1u;
    tracked.namedResourceImport.generation = 1u;
    dx_iface trackedIface;
    trackedIface.cData = &tracked;
    trackedIface.addMLineStyle(style);
    if (tracked.mLineStyleCaptureFailed || tracked.mLineStyles.size() != 1u
        || tracked.mLineStyleRetainedRecords != 1u
        || tracked.namedResourceTypedRetainedRecords != 1u)
        return fail("tracked MLineStyle callback did not retain its bounded copy");
    return true;
}

bool namedResourceTypedCaptureLimitsFailClosed() {
    DRW_Scale scale;
    scale.name = "generated-scale";
    scale.handle = 0x101u;
    scale.parentHandle = 0xCu;
    scale.paperUnits = 2.0;
    scale.drawingUnits = 7.0;
    const std::size_t scaleBytes = sizeof(DRW_Scale)
        + scale.name.size() + 1u + 2u * sizeof(void*);

    DRW_DictionaryVar dictionaryVar;
    dictionaryVar.name = "generated-dictionaryvar";
    dictionaryVar.m_value = "generated-value";
    dictionaryVar.handle = 0x102u;
    dictionaryVar.parentHandle = 0xCu;
    const std::size_t dictionaryVarBytes = sizeof(DRW_DictionaryVar)
        + dictionaryVar.name.size() + 1u
        + dictionaryVar.m_value.size() + 1u + 2u * sizeof(void*);

    DRW_MLeaderStyle mleader;
    mleader.name = "generated-mleaderstyle";
    mleader.description = "generated-description";
    mleader.textDefault = "generated-text";
    mleader.handle = 0x103u;
    mleader.parentHandle = 0xCu;
    const std::size_t mleaderBytes = sizeof(DRW_MLeaderStyle)
        + mleader.name.size() + 1u
        + mleader.description.size() + 1u
        + mleader.textDefault.size() + 1u + 2u * sizeof(void*);

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addScale(scale);
    captureIface.addDictionaryVar(dictionaryVar);
    captureIface.addMLeaderStyle(&mleader);
    captureIface.addMLeaderStyle(nullptr);
    const std::size_t expectedBytes = scaleBytes + dictionaryVarBytes
        + mleaderBytes;
    if (captured.namedResourceTypedCaptureFailed
        || captured.namedResourceTypedResourceLimitExceeded
        || captured.namedResourceTypedRetainedRecords != 3u
        || captured.namedResourceTypedRetainedBytes != expectedBytes
        || captured.scales.size() != 1u || captured.dictionaryVars.size() != 1u
        || captured.mLeaderStyles.size() != 1u)
        return fail("typed SCALE/DICTIONARYVAR/MLEADERSTYLE copies were not bounded and accounted");
    scale.name = "mutated-scale";
    dictionaryVar.m_value = "mutated-value";
    mleader.description = "mutated-description";
    mleader.textDefault = "mutated-text";
    if (captured.scales.front().name != "generated-scale"
        || captured.dictionaryVars.front().m_value != "generated-value"
        || captured.mLeaderStyles.front().description != "generated-description"
        || captured.mLeaderStyles.front().textDefault != "generated-text")
        return fail("typed named-resource callbacks did not retain deep copies");

    const auto rejectAndCheckExport = [](const std::string& label,
                                         dx_data& data,
                                         std::size_t expectedRecords,
                                         std::size_t expectedBytes,
                                         const std::function<void(dx_iface&)>& capture) {
        dx_iface iface;
        iface.cData = &data;
        capture(iface);
        capture(iface);
        if ((!data.namedResourceTypedCaptureFailed
             && !data.namedResourceTypedResourceLimitExceeded)
            || data.namedResourceTypedRetainedRecords != expectedRecords
            || data.namedResourceTypedRetainedBytes != expectedBytes
            || !data.scales.empty() || !data.dictionaryVars.empty()
            || !data.mLeaderStyles.empty() || !data.mLineStyles.empty())
            return fail("typed named-resource " + label
                        + " limit did not refuse copy and remain sticky");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-named-resource-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("typed named-resource guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after typed named-resource capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected typed named-resource capture published a DXF");
    };

    dx_data recordLimited;
    recordLimited.namedResourceTypedRetainedRecords = 100000u;
    if (!rejectAndCheckExport("records", recordLimited, 100000u, 0u,
            [&scale](dx_iface& iface) { iface.addScale(scale); }))
        return false;

    dx_data byteLimited;
    byteLimited.namedResourceTypedRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes;
    if (!rejectAndCheckExport("bytes", byteLimited, 0u,
            DRW::kMaxDxfBinaryPayloadBytes,
            [&dictionaryVar](dx_iface& iface) {
                iface.addDictionaryVar(dictionaryVar);
            }))
        return false;

    dx_data crossFamilyLimit;
    crossFamilyLimit.namedResourceTypedRetainedRecords = 99999u;
    dx_iface crossFamilyIface;
    crossFamilyIface.cData = &crossFamilyLimit;
    DRW_MLineStyle oneMLine;
    crossFamilyIface.addMLineStyle(oneMLine);
    crossFamilyIface.addScale(scale);
    if (!crossFamilyLimit.namedResourceTypedResourceLimitExceeded
        || crossFamilyLimit.namedResourceTypedRetainedRecords != 100000u
        || crossFamilyLimit.mLineStyles.size() != 1u
        || !crossFamilyLimit.scales.empty())
        return fail("named-resource typed record budget was not shared across families");

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2u;
    stale.namedResourceImport.generation = 1u;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addMLeaderStyle(&mleader);
    stale.namedResourceImport.generation = 2u;
    staleIface.addMLeaderStyle(&mleader);
    if (!stale.namedResourceTypedCaptureFailed || !stale.mLeaderStyles.empty())
        return fail("stale typed MLEADERSTYLE capture did not remain sticky on retry");

    dx_data mixed;
    dx_iface mixedIface;
    mixedIface.cData = &mixed;
    DRW_MLineStyle mline;
    mline.name = "generated-mline";
    mixedIface.addMLineStyle(mline);
    mixedIface.addScale(scale);
    mixedIface.addDictionaryVar(dictionaryVar);
    mixedIface.addMLeaderStyle(&mleader);
    if (mixed.namedResourceTypedCaptureFailed
        || mixed.namedResourceTypedResourceLimitExceeded
        || mixed.namedResourceTypedRetainedRecords != 4u
        || mixed.mLineStyles.size() != 1u || mixed.scales.size() != 1u
        || mixed.dictionaryVars.size() != 1u || mixed.mLeaderStyles.size() != 1u)
        return fail("typed named-resource shared aggregate did not cover all four families");
    return true;
}

bool modelDocViewStyleTypedCaptureLimitsFailClosed() {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    DRW_DetailViewStyle detail;
    detail.name = "generated-detail-style";
    detail.m_modelDoc.m_description = "detail-description";
    detail.m_modelDoc.m_displayName = "detail-display";
    detail.m_identifierExcludeCharacters = "detail-exclude";
    detail.m_viewLabelPattern = "detail-label";
    const std::size_t detailBytes = sizeof(DRW_DetailViewStyle)
        + detail.name.size() + 1u
        + detail.m_modelDoc.m_description.size() + 1u
        + detail.m_modelDoc.m_displayName.size() + 1u
        + detail.m_identifierExcludeCharacters.size() + 1u
        + detail.m_viewLabelPattern.size() + 1u;
    const std::size_t detailRetainedBytes = detailBytes + listNodeLinkBytes;

    DRW_SectionViewStyle section;
    section.name = "generated-section-style";
    section.m_modelDoc.m_description = "section-description";
    section.m_modelDoc.m_displayName = "section-display";
    section.m_identifierExcludeCharacters = "section-exclude";
    section.m_viewLabelPattern = "section-label";
    section.m_hatchPattern = "generated-hatch";
    section.m_hatchAngles = {0.25, 0.75};
    const std::size_t sectionBytes = sizeof(DRW_SectionViewStyle)
        + section.name.size() + 1u
        + section.m_modelDoc.m_description.size() + 1u
        + section.m_modelDoc.m_displayName.size() + 1u
        + section.m_identifierExcludeCharacters.size() + 1u
        + section.m_viewLabelPattern.size() + 1u
        + section.m_hatchPattern.size() + 1u
        + section.m_hatchAngles.size() * sizeof(double);
    const std::size_t sectionRetainedBytes =
        sectionBytes + listNodeLinkBytes;

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    captureIface.addDetailViewStyle(detail);
    captureIface.addSectionViewStyle(section);
    if (captured.modelDocViewStyleTypedCaptureFailed
        || captured.modelDocViewStyleTypedResourceLimitExceeded
        || captured.modelDocViewStyleTypedRetainedRecords != 2u
        || captured.modelDocViewStyleTypedRetainedItems != 2u
        || captured.modelDocViewStyleTypedRetainedBytes
            != detailRetainedBytes + sectionRetainedBytes
        || captured.detailViewStyles.size() != 1u
        || captured.sectionViewStyles.size() != 1u)
        return fail("typed detail/section style copies were not bounded and accounted");
    detail.m_modelDoc.m_description = "mutated-detail";
    section.m_modelDoc.m_description = "mutated-section";
    section.m_hatchAngles.front() = 99.0;
    if (captured.detailViewStyles.front().m_modelDoc.m_description
            != "detail-description"
        || captured.sectionViewStyles.front().m_modelDoc.m_description
            != "section-description"
        || captured.sectionViewStyles.front().m_hatchAngles.front() != 0.25)
        return fail("typed detail/section callback copies were not deep");
    detail.m_modelDoc.m_description = "detail-description";
    section.m_modelDoc.m_description = "section-description";
    section.m_hatchAngles.front() = 0.25;

    dx_data detailNodeProbe;
    dx_iface detailNodeProbeIface;
    detailNodeProbeIface.cData = &detailNodeProbe;
    detailNodeProbeIface.addDetailViewStyle(detail);
    if (detailNodeProbe.modelDocViewStyleTypedCaptureFailed
        || detailNodeProbe.modelDocViewStyleTypedResourceLimitExceeded
        || detailNodeProbe.modelDocViewStyleTypedRetainedRecords != 1u
        || detailNodeProbe.detailViewStyles.size() != 1u)
        return fail("could not measure generated DetailViewStyle retained-byte delta");
    const std::size_t measuredDetailRetainedBytes =
        detailNodeProbe.modelDocViewStyleTypedRetainedBytes;
    if (measuredDetailRetainedBytes != detailRetainedBytes)
        return fail("DetailViewStyle logical bytes omitted or miscounted list-node links");

    const auto rejectAndCheckExport = [](const std::string& label,
                                         dx_data& data,
                                         std::size_t expectedRecords,
                                         std::size_t expectedItems,
                                         std::size_t expectedBytes,
                                         const std::function<void(dx_iface&)>& capture) {
        dx_iface iface;
        iface.cData = &data;
        capture(iface);
        capture(iface);
        if ((!data.modelDocViewStyleTypedCaptureFailed
             && !data.modelDocViewStyleTypedResourceLimitExceeded)
            || data.modelDocViewStyleTypedRetainedRecords != expectedRecords
            || data.modelDocViewStyleTypedRetainedItems != expectedItems
            || data.modelDocViewStyleTypedRetainedBytes != expectedBytes
            || !data.detailViewStyles.empty()
            || !data.sectionViewStyles.empty())
            return fail("typed ModelDocViewStyle " + label
                        + " limit did not refuse copy and remain sticky");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-modeldoc-style-typed-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("ModelDocViewStyle guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after typed ModelDocViewStyle capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected ModelDocViewStyle capture published a DXF");
    };

    dx_data recordLimited;
    recordLimited.modelDocViewStyleTypedRetainedRecords = 100000u;
    if (!rejectAndCheckExport("records", recordLimited, 100000u, 0u, 0u,
            [&detail](dx_iface& iface) { iface.addDetailViewStyle(detail); }))
        return false;

    dx_data itemLimited;
    itemLimited.modelDocViewStyleTypedRetainedItems = 1000000u;
    if (!rejectAndCheckExport("items", itemLimited, 0u, 1000000u, 0u,
            [&section](dx_iface& iface) { iface.addSectionViewStyle(section); }))
        return false;

    dx_data byteLimited;
    byteLimited.modelDocViewStyleTypedRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes;
    if (!rejectAndCheckExport("bytes", byteLimited, 0u, 0u,
            DRW::kMaxDxfBinaryPayloadBytes,
            [&detail](dx_iface& iface) { iface.addDetailViewStyle(detail); }))
        return false;

    dx_data exactListNodeLimit;
    exactListNodeLimit.modelDocViewStyleTypedRetainedBytes =
        DRW::kMaxDxfBinaryPayloadBytes - measuredDetailRetainedBytes;
    dx_iface exactListNodeIface;
    exactListNodeIface.cData = &exactListNodeLimit;
    exactListNodeIface.addDetailViewStyle(detail);
    if (exactListNodeLimit.modelDocViewStyleTypedCaptureFailed
        || exactListNodeLimit.modelDocViewStyleTypedResourceLimitExceeded
        || exactListNodeLimit.modelDocViewStyleTypedRetainedBytes
            != DRW::kMaxDxfBinaryPayloadBytes
        || exactListNodeLimit.detailViewStyles.size() != 1u)
        return fail("ModelDocViewStyle list-node charge rejected an exact-cap record");

    dx_data oneByteOverListNodeLimit;
    const std::size_t oneByteOverPriorBytes =
        DRW::kMaxDxfBinaryPayloadBytes - measuredDetailRetainedBytes + 1u;
    oneByteOverListNodeLimit.modelDocViewStyleTypedRetainedBytes =
        oneByteOverPriorBytes;
    if (!rejectAndCheckExport("list-node-one-byte-over",
            oneByteOverListNodeLimit, 0u, 0u, oneByteOverPriorBytes,
            [&detail](dx_iface& iface) { iface.addDetailViewStyle(detail); }))
        return false;

    dx_data crossFamilyLimit;
    crossFamilyLimit.modelDocViewStyleTypedRetainedRecords = 99999u;
    dx_iface crossFamilyIface;
    crossFamilyIface.cData = &crossFamilyLimit;
    crossFamilyIface.addDetailViewStyle(detail);
    crossFamilyIface.addSectionViewStyle(section);
    if (!crossFamilyLimit.modelDocViewStyleTypedResourceLimitExceeded
        || crossFamilyLimit.modelDocViewStyleTypedRetainedRecords != 100000u
        || crossFamilyLimit.detailViewStyles.size() != 1u
        || !crossFamilyLimit.sectionViewStyles.empty())
        return fail("ModelDocViewStyle record budget was not shared across families");

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2u;
    stale.modelDocViewStyleImport.generation = 1u;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addSectionViewStyle(section);
    stale.modelDocViewStyleImport.generation = 2u;
    staleIface.addSectionViewStyle(section);
    if (!stale.modelDocViewStyleTypedCaptureFailed
        || !stale.sectionViewStyles.empty())
        return fail("stale typed SECTIONVIEWSTYLE capture did not remain sticky");
    return true;
}

bool namedResourceRawCaptureLimitsFailClosed() {
    const auto makeRaw = [](const std::string& name, std::uint32_t handle) {
        DRW_RawDxfObject raw;
        raw.name = name;
        raw.handle = handle;
        raw.parentHandle = 0xCu;
        raw.m_version = DRW::AC1027;
        raw.groups.emplace_back(5, std::string("101"));
        raw.groups.emplace_back(330, std::string("C"));
        raw.groups.emplace_back(100, std::string("AcDbObject"));
        raw.rawValues = {"101", "C", "AcDbObject"};
        raw.hasRawValues = true;
        return raw;
    };
    const auto retainedBytes = [](const DRW_RawDxfObject& raw) {
        std::size_t bytes = sizeof(DRW_RawDxfObject)
            + raw.name.size() + 1u
            + raw.groups.size() * sizeof(DRW_Variant)
            + raw.rawValues.size() * sizeof(UTF8STRING);
        for (const DRW_Variant& group : raw.groups) {
            if (group.type() == DRW_Variant::STRING && group.c_str() != nullptr)
                bytes += std::char_traits<char>::length(group.c_str()) + 1u;
        }
        for (const UTF8STRING& value : raw.rawValues)
            bytes += value.size() + 1u;
        return bytes + 2u * sizeof(void*);
    };
    const std::array<DRW_RawDxfObject, 4> rawObjects{{
        makeRaw("SCALE", 0x101u),
        makeRaw("DICTIONARYVAR", 0x102u),
        makeRaw("MLINESTYLE", 0x103u),
        makeRaw("MLEADERSTYLE", 0x104u)}};

    dx_data captured;
    dx_iface captureIface;
    captureIface.cData = &captured;
    for (const DRW_RawDxfObject& raw : rawObjects)
        captureIface.addRawDxfObject(raw);
    std::size_t expectedGroups = 0u;
    std::size_t expectedBytes = 0u;
    for (const DRW_RawDxfObject& raw : rawObjects) {
        expectedGroups += raw.groups.size();
        expectedBytes += retainedBytes(raw);
    }
    if (captured.rawNamedResourceCaptureFailed
        || captured.rawNamedResourceObjects.size() != rawObjects.size()
        || captured.rawNamedResourceRetainedRecords != rawObjects.size()
        || captured.rawNamedResourceRawGroups != expectedGroups
        || captured.rawNamedResourceRetainedBytes != expectedBytes)
        return fail("named-resource raw callback copies were not bounded and accounted");

    // Appended-import raw accounting is separate from first-import body proof.
    dx_data tracked;
    tracked.sourceFormat = dx_source_format::DXF;
    tracked.importGeneration = 2u;
    tracked.namedResourceImport.generation = 2u;
    dx_iface trackedIface;
    trackedIface.cData = &tracked;
    trackedIface.addRawDxfObject(rawObjects.front());
    if (tracked.rawNamedResourceCaptureFailed
        || tracked.namedResourceImport.rawCallbacks != 1u
        || tracked.namedResourceImport.rawGroupCount
            != rawObjects.front().groups.size()
        || tracked.namedResourceImport.retainedBytes
            != retainedBytes(rawObjects.front()))
        return fail("tracked named-resource raw receipt did not match capture");

    // A fabricated public import receipt cannot supply the live source codec
    // required by the immutable scalar-body baseline. Ordinary untracked raw
    // callback storage above remains independently supported and accounted.
    for (std::size_t scalar : {0u, 1u}) {
        dx_data missingContext;
        missingContext.sourceFormat = dx_source_format::DXF;
        missingContext.importGeneration = 1u;
        missingContext.namedResourceImport.generation = 1u;
        dx_iface scalarIface;
        scalarIface.cData = &missingContext;
        scalarIface.addRawDxfObject(rawObjects[scalar]);
        if (!missingContext.rawNamedResourceCaptureFailed
            || !missingContext.namedResourceImport.captureFailed
            || missingContext.namedResourceImport.resourceLimitExceeded
            || !missingContext.rawNamedResourceObjects.empty())
            return fail("scalar baseline accepted a fabricated source context");
    }

    const auto rejected = [&makeRaw](const std::string& label,
                                     std::size_t retainedBytes,
                                     std::size_t retainedRecords,
                                     std::size_t rawGroups) {
        const DRW_RawDxfObject raw = makeRaw("SCALE", 0x201u);
        dx_data data;
        data.sourceFormat = dx_source_format::DXF;
        data.importGeneration = 1u;
        data.namedResourceImport.generation = 1u;
        data.rawNamedResourceRetainedBytes = retainedBytes;
        data.rawNamedResourceRetainedRecords = retainedRecords;
        data.rawNamedResourceRawGroups = rawGroups;
        dx_iface iface;
        iface.cData = &data;
        iface.addRawDxfObject(raw);
        if (!data.rawNamedResourceCaptureFailed
            || !data.rawNamedResourceObjects.empty()
            || !data.namedResourceImport.resourceLimitExceeded
            || data.namedResourceImport.captureFailed
            || data.rawNamedResourceRetainedRecords != retainedRecords
            || data.rawNamedResourceRawGroups != rawGroups
            || data.rawNamedResourceRetainedBytes != retainedBytes)
            return fail("named-resource raw " + label
                        + " limit did not refuse copy and remain sticky: failed="
                        + std::to_string(data.rawNamedResourceCaptureFailed)
                        + " records="
                        + std::to_string(data.rawNamedResourceRetainedRecords)
                        + " expected-records=" + std::to_string(retainedRecords)
                        + " groups="
                        + std::to_string(data.rawNamedResourceRawGroups)
                        + " expected-groups=" + std::to_string(rawGroups)
                        + " bytes="
                        + std::to_string(data.rawNamedResourceRetainedBytes)
                        + " expected-bytes=" + std::to_string(retainedBytes)
                        + " receipt-limit="
                        + std::to_string(data.namedResourceImport.resourceLimitExceeded)
                        + " receipt-failed="
                        + std::to_string(data.namedResourceImport.captureFailed));
        iface.addRawDxfObject(raw);
        if (!data.rawNamedResourceCaptureFailed
            || !data.rawNamedResourceObjects.empty())
            return fail("named-resource raw " + label
                        + " refusal was not sticky on retry");

        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-named-resource-raw-limit-" + label + "-"
               + std::to_string(nonce) + ".dxf");
        if (std::filesystem::exists(output))
            return fail("named-resource raw guard output path unexpectedly exists");
        if (iface.fileExport(output.string(), DRW::AC1027, false, &data, true))
            return fail("export passed after named-resource raw capture rejection");
        if (!std::filesystem::exists(output))
            return true;
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        return fail("rejected named-resource raw capture published a DXF");
    };
    if (!rejected("bytes", DRW::kMaxDxfBinaryPayloadBytes, 0u, 0u)
        || !rejected("records", 0u, 100000u, 0u)
        || !rejected("groups", 0u, 0u, 4000000u))
        return false;

    dx_data stale;
    stale.sourceFormat = dx_source_format::DXF;
    stale.importGeneration = 2u;
    stale.namedResourceImport.generation = 1u;
    dx_iface staleIface;
    staleIface.cData = &stale;
    staleIface.addRawDxfObject(rawObjects.front());
    stale.namedResourceImport.generation = 2u;
    staleIface.addRawDxfObject(rawObjects.front());
    if (!stale.rawNamedResourceCaptureFailed
        || !stale.namedResourceImport.captureFailed
        || !stale.rawNamedResourceObjects.empty())
        return fail("stale named-resource raw capture did not remain sticky on retry");
    return true;
}

bool generateNamedResourceImportControl(const std::filesystem::path& path,
                                        bool binary) {
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create named-resource import control");
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writer->setVersion("AC1027", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1027");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "OBJECTS");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "C");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    for (const auto& entry : std::array<std::pair<const char*, const char*>, 4>{{
             {"ACAD_SCALELIST", "A"}, {"AcDbVariableDictionary", "B"},
             {"ACAD_MLINESTYLE", "D"}, {"ACAD_MLEADERSTYLE", "E"}}}) {
        writer->writeString(3, entry.first);
        writer->writeString(350, entry.second);
    }
    const auto writeChildDictionary = [&writer](const char* handle,
                                                  const char* key,
                                                  const char* child) {
        writer->writeString(0, "DICTIONARY");
        writer->writeString(5, handle);
        writer->writeString(330, "C");
        writer->writeString(100, "AcDbDictionary");
        writer->writeInt16(280, 1);
        writer->writeInt16(281, 1);
        writer->writeString(3, key);
        writer->writeString(350, child);
    };
    writeChildDictionary("A", "1:10", "11");
    writeChildDictionary("B", "LIGHTINGUNITS", "12");
    writeChildDictionary("D", "STANDARD", "13");
    writeChildDictionary("E", "STANDARD", "14");

    writer->writeString(0, "SCALE");
    writer->writeString(5, "11");
    writer->writeString(330, "A");
    writer->writeString(100, "AcDbScale");
    writer->writeInt16(70, 0);
    writer->writeString(300, "1:10");
    writer->writeDouble(140, 1.0);
    writer->writeDouble(141, 10.0);
    writer->writeBool(290, false);

    writer->writeString(0, "DICTIONARYVAR");
    writer->writeString(5, "12");
    writer->writeString(330, "B");
    writer->writeString(100, "DictionaryVariables");
    writer->writeInt16(280, 0);
    writer->writeString(1, "1");

    writer->writeString(0, "MLINESTYLE");
    writer->writeString(5, "13");
    writer->writeString(330, "D");
    writer->writeString(100, "AcDbMlineStyle");
    writer->writeString(2, "STANDARD");
    writer->writeInt16(70, 0);
    writer->writeString(3, "generated mline style");
    writer->writeInt16(62, 256);
    writer->writeDouble(51, 0.0);
    writer->writeDouble(52, 0.0);
    writer->writeInt16(71, 0);

    writer->writeString(0, "MLEADERSTYLE");
    writer->writeString(5, "14");
    writer->writeString(330, "E");
    writer->writeString(100, "AcDbMLeaderStyle");
    writer->writeInt16(179, 2);
    writer->writeInt16(170, 0);
    writer->writeInt32(90, 0);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

enum class RootDictionaryVarTarget {
    ChildDictionary,
    FirstVariable,
    Missing
};

struct RootDictionaryVarControlOptions {
    bool canonicalOwnerRoute{true};
    bool genericRootDictionary{false};
    bool genericNestedDictionary{false};
    std::string genericDictionaryOwner{"C"};
    std::string nestedDictionaryOwner{"A"};
    bool duplicateVariableDictionaryRoot{false};
    bool aliasVariableDictionaryRoot{false};
    bool deferChildDictionaryAfterVariables{false};
    int hardOwner{0};
    int namedRootEntryCode{350};
    int firstVariableEntryCode{350};
    int secondVariableEntryCode{350};
    RootDictionaryVarTarget namedRootTarget{
        RootDictionaryVarTarget::ChildDictionary};
};

bool generateRootDictionaryVarControl(
    const std::filesystem::path& path, bool binary,
    const RootDictionaryVarControlOptions& options = {}) {
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create root DICTIONARYVAR control");
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writer->setVersion("AC1027", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1027");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "OBJECTS");
    const auto writeNamedObjectDictionary = [&]() {
        writer->writeString(0, "DICTIONARY");
        writer->writeString(5, "C");
        writer->writeString(330, "0");
        writer->writeString(100, "AcDbDictionary");
        writer->writeInt16(280, options.hardOwner);
        writer->writeInt16(281, 1);
        if (options.genericRootDictionary) {
            writer->writeString(3, "CUSTOM_ROOT");
            writer->writeString(options.namedRootEntryCode, "A");
        } else if (options.canonicalOwnerRoute) {
            const char* rootTarget = "A";
            if (options.namedRootTarget
                == RootDictionaryVarTarget::FirstVariable)
                rootTarget = "1C";
            else if (options.namedRootTarget
                     == RootDictionaryVarTarget::Missing)
                rootTarget = "DEAD";
            writer->writeString(3, "AcDbVariableDictionary");
            writer->writeString(options.namedRootEntryCode, rootTarget);
            if (options.duplicateVariableDictionaryRoot) {
                writer->writeString(3, "acdbvariabledictionary");
                writer->writeString(options.namedRootEntryCode, rootTarget);
            }
            if (options.aliasVariableDictionaryRoot) {
                writer->writeString(3, "VARIABLE_DICTIONARY_ALIAS");
                writer->writeString(options.namedRootEntryCode, rootTarget);
            }
        } else {
            const int entryCode = options.hardOwner == 1 ? 360 : 350;
            writer->writeString(3, "ROOT_VARIABLE");
            writer->writeString(entryCode, "1C");
            writer->writeString(3, "ROOT_VARIABLE_2");
            writer->writeString(entryCode, "2C");
        }
    };
    const auto writeVariableDictionary = [&]() {
        if (!options.canonicalOwnerRoute
            && !options.genericRootDictionary)
            return;
        writer->writeString(0, "DICTIONARY");
        writer->writeString(5, "A");
        writer->writeString(330, options.genericRootDictionary
            ? options.genericDictionaryOwner : std::string("C"));
        writer->writeString(100, "AcDbDictionary");
        writer->writeInt16(280, options.hardOwner);
        writer->writeInt16(281, 1);
        if (!options.genericRootDictionary) {
            writer->writeString(3, "ROOT_VARIABLE");
            writer->writeString(options.firstVariableEntryCode, "1C");
            writer->writeString(3, "ROOT_VARIABLE_2");
            writer->writeString(options.secondVariableEntryCode, "2C");
        } else if (options.genericNestedDictionary) {
            writer->writeString(3, "SUBDICT");
            writer->writeString(options.hardOwner == 1 ? 360 : 350, "B");
        }
    };
    const auto writeNestedDictionary = [&]() {
        if (!options.genericNestedDictionary)
            return;
        writer->writeString(0, "DICTIONARY");
        writer->writeString(5, "B");
        writer->writeString(330, options.nestedDictionaryOwner);
        writer->writeString(100, "AcDbDictionary");
        writer->writeInt16(280, options.hardOwner);
        writer->writeInt16(281, 1);
    };
    const auto writeVariable = [&](const char* handle, const char* value,
                                   bool opaque) {
        if (options.genericRootDictionary)
            return;
        writer->writeString(0, "DICTIONARYVAR");
        writer->writeString(5, handle);
        writer->writeString(330,
            options.canonicalOwnerRoute ? "A" : "C");
        writer->writeString(100, "DictionaryVariables");
        writer->writeInt16(280, 1);
        writer->writeString(1, value);
        if (opaque)
            writer->writeString(300, "preserve-this-opaque-tag");
    };
    const auto writeVariables = [&]() {
        writeVariable("1C", "ROOT_SOURCE_VALUE", true);
        writeVariable("2C", "ROOT_SOURCE_VALUE_2", false);
    };
    // DXF requires the NOD to be the first OBJECTS record. Permute only its
    // subordinate objects so forward references remain a valid test input.
    writeNamedObjectDictionary();
    if (options.genericNestedDictionary) {
        // Deliberately place the nested child before its owning dictionary;
        // export must schedule the emitted records by their owner edges.
        writeNestedDictionary();
        writeVariableDictionary();
    } else if (options.deferChildDictionaryAfterVariables) {
        writeVariables();
        writeVariableDictionary();
    } else {
        writeVariableDictionary();
        writeVariables();
    }
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

int dxfClassInstanceCount(const dx_data& data, const char* recordName,
                          const char* className) {
    const DRW_Class* matching = nullptr;
    for (const DRW_Class& candidate : data.dxfClasses) {
        if (candidate.recName != recordName
            && candidate.className != className)
            continue;
        if (candidate.recName != recordName
            || candidate.className != className || matching != nullptr)
            return -1;
        matching = &candidate;
    }
    return matching == nullptr ? -1 : matching->instanceCount;
}

bool classInstanceCountFieldIsWritten(DRW::Version version,
                                      bool expectedPresent) {
    std::ostringstream bytes;
    dxfWriterAscii writer(&bytes);
    writer.setVersion(version == DRW::AC1015 ? "AC1015" : "AC1018", true);
    DRW_Class record;
    record.recName = "SCALE";
    record.className = "AcDbScale";
    record.appName = "ObjectDBX Classes";
    record.instanceCount = 1;
    if (!record.write(&writer, version) || writer.hasWriteError())
        return false;

    std::istringstream input(bytes.str());
    std::string groupCode;
    std::string value;
    bool present = false;
    const auto trim = [](std::string& text) {
        const std::size_t first = text.find_first_not_of(" \t\r");
        if (first == std::string::npos) {
            text.clear();
            return;
        }
        const std::size_t last = text.find_last_not_of(" \t\r");
        text = text.substr(first, last - first + 1u);
    };
    while (std::getline(input, groupCode) && std::getline(input, value)) {
        trim(groupCode);
        trim(value);
        if (groupCode == "91") {
            if (present || value != "1")
                return false;
            present = true;
        }
    }
    return present == expectedPresent;
}

void setSyntheticNamedResourceDwgReceipt(dx_data& data,
                                         DRW::Version sourceVersion) {
    data.rawNamedResourceObjects.clear();
    data.rawNamedResourceRetainedRecords = 0u;
    data.rawNamedResourceRawGroups = 0u;
    data.rawNamedResourceRetainedBytes = 0u;
    data.importGeneration = 1;
    data.sourceFormat = dx_source_format::DWG;
    data.sourceVersion = sourceVersion;
    dx_namedResourceImportReceipt& receipt = data.namedResourceImport;
    receipt = {};
    receipt.generation = 1;
    receipt.sourceFormat = dx_source_format::DWG;
    receipt.sourceVersion = sourceVersion;
    receipt.scaleRange = {0u, data.scales.size()};
    receipt.dictionaryVarRange = {0u, data.dictionaryVars.size()};
    receipt.mLineStyleRange = {0u, data.mLineStyles.size()};
    receipt.mLeaderStyleRange = {0u, data.mLeaderStyles.size()};
    receipt.rawRange = {0u, 0u};
    receipt.typedRetainedRecords = data.namedResourceTypedRetainedRecords;
    receipt.typedRetainedBytes = data.namedResourceTypedRetainedBytes;
    receipt.successful = true;
    data.dwgReadOutcome = {};
    data.dwgReadOutcome.attempted = true;
    data.dwgReadOutcome.operationSucceeded = true;
    data.dwgReadOutcome.sourceVersion = sourceVersion;
    data.dwgReadOutcome.observations.frames.status =
        DRW_DwgFrameCoverageStatus::FinalizedComplete;
}

template<class FindVariableDictionary, class FindVariableEntry>
bool verifyRootDictionaryVarTypedAndOwnerControls(
        const std::filesystem::path& directory, bool binary,
        const std::string& encoding, const std::filesystem::path& source,
        const FindVariableDictionary& findVariableDictionary,
        const FindVariableEntry& findVariableEntry) {
    RootDictionaryVarControlOptions hardOwnerOptions;
    hardOwnerOptions.hardOwner = 1;
    hardOwnerOptions.namedRootEntryCode = 360;
    hardOwnerOptions.firstVariableEntryCode = 360;
    hardOwnerOptions.secondVariableEntryCode = 360;
    const auto hardOwnerSource = directory
        / ("root-dictvar-hard-owner-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(hardOwnerSource, binary,
                                          hardOwnerOptions))
        return false;
    dx_data hardOwnerInput;
    dx_iface hardOwnerReader;
    const DRW_Dictionary* hardOwnerVariableDictionary = nullptr;
    if (!hardOwnerReader.fileImport(hardOwnerSource.string(), &hardOwnerInput,
                                    false)
        || (hardOwnerVariableDictionary =
                findVariableDictionary(hardOwnerInput)) == nullptr
        || hardOwnerInput.namedObjectDictionary.hardOwner != 1
        || hardOwnerVariableDictionary->hardOwner != 1
        || hardOwnerInput.dictionaryVars.size() != 2u
        || hardOwnerInput.dictionaryVars.front().parentHandle
            != hardOwnerVariableDictionary->handle
        || hardOwnerInput.dictionaryVars.back().parentHandle
            != hardOwnerVariableDictionary->handle)
        return fail("hard-owner DICTIONARYVAR input lost its owner graph");
    const auto hardOwnerOutput = directory
        / ("root-dictvar-hard-owner-rewritten-" + encoding + ".dxf");
    dx_iface hardOwnerWriter;
    if (!hardOwnerWriter.fileExport(hardOwnerOutput.string(), DRW::AC1027,
            binary, &hardOwnerInput, false, true))
        return fail("strict export rejected hard-owner DICTIONARYVAR graph: "
            + hardOwnerWriter.extensionGraphFailureDetail());
    std::vector<int> rootHardOwnerOutputCodes;
    std::vector<int> firstHardOwnerOutputCodes;
    std::vector<int> secondHardOwnerOutputCodes;
    if (!readDictionaryEntryReferenceCodes(hardOwnerOutput, binary,
            "AcDbVariableDictionary", rootHardOwnerOutputCodes)
        || !readDictionaryEntryReferenceCodes(hardOwnerOutput, binary,
            "ROOT_VARIABLE", firstHardOwnerOutputCodes)
        || !readDictionaryEntryReferenceCodes(hardOwnerOutput, binary,
            "ROOT_VARIABLE_2", secondHardOwnerOutputCodes)
        || rootHardOwnerOutputCodes != std::vector<int>{360}
        || firstHardOwnerOutputCodes != std::vector<int>{360}
        || secondHardOwnerOutputCodes != std::vector<int>{360})
        return fail("libdxfrw output did not preserve source NOD and hard-owner entry-code rules");
    dx_data hardOwnerReadback;
    dx_iface hardOwnerOutputReader;
    const DRW_Dictionary* hardOwnerOutputDictionary = nullptr;
    if (!hardOwnerOutputReader.fileImport(hardOwnerOutput.string(),
                                         &hardOwnerReadback, false)
        || !hardOwnerReadback.hasNamedObjectDictionary
        || hardOwnerReadback.namedObjectDictionary.hardOwner != 1
        || (hardOwnerOutputDictionary =
                findVariableDictionary(hardOwnerReadback)) == nullptr
        || hardOwnerOutputDictionary->hardOwner != 1
        || hardOwnerOutputDictionary->parentHandle
            != hardOwnerReadback.namedObjectDictionary.handle)
        return fail("hard-owner DICTIONARYVAR output lost its source flags or owner closure");

    dx_data imported;
    dx_iface reader;
    if (!reader.fileImport(source.string(), &imported, false))
        return fail("canonical DICTIONARYVAR source control did not import");
    const DRW_Dictionary* importedVariableDictionary =
        findVariableDictionary(imported);
    const DRW_Dictionary::Entry* importedFirstEntry =
        findVariableEntry(imported, "ROOT_VARIABLE");
    const DRW_Dictionary::Entry* importedSecondEntry =
        findVariableEntry(imported, "ROOT_VARIABLE_2");
    if (!imported.hasNamedObjectDictionary
        || imported.namedObjectDictionary.handle != 0xCu
        || imported.namedObjectDictionary.m_entries.size() != 1u
        || imported.namedObjectDictionary.m_entries.front().m_name
            != "AcDbVariableDictionary"
        || importedVariableDictionary == nullptr
        || importedVariableDictionary->parentHandle != 0xCu
        || importedVariableDictionary->m_entries.size() != 2u
        || importedFirstEntry == nullptr || importedFirstEntry->m_handle != 0x1Cu
        || importedSecondEntry == nullptr || importedSecondEntry->m_handle != 0x2Cu
        || imported.dictionaryVars.size() != 2u
        || imported.dictionaryVars.front().handle != 0x1Cu
        || imported.dictionaryVars.front().parentHandle
            != importedVariableDictionary->handle
        || imported.dictionaryVars.back().handle != 0x2Cu
        || imported.dictionaryVars.back().parentHandle
            != importedVariableDictionary->handle
        || imported.rawNamedResourceObjects.size() != 2u
        || imported.rawNamedResourceObjects.front().handle != 0x1Cu
        || imported.rawNamedResourceObjects.front().parentHandle
            != importedVariableDictionary->handle
        || imported.rawNamedResourceObjects.back().handle != 0x2Cu
        || imported.rawNamedResourceObjects.back().parentHandle
            != importedVariableDictionary->handle
        || std::none_of(imported.rawNamedResourceObjects.front().groups.begin(),
                        imported.rawNamedResourceObjects.front().groups.end(),
                        [](const DRW_Variant& group) {
                            return group.code() == 300
                                && group.type() == DRW_Variant::STRING
                                && std::string(group.c_str())
                                    == "preserve-this-opaque-tag";
                        }))
        return fail("NOD -> AcDbVariableDictionary -> DICTIONARYVAR graph did not import");

    const auto rawOutput = directory / ("root-dictvar-raw-" + encoding + ".dxf");
    dx_iface rawWriter;
    if (!rawWriter.fileExport(rawOutput.string(), DRW::AC1027, binary,
                              &imported, false, true))
        return fail("strict DXF-source root DICTIONARYVAR export failed: "
            + rawWriter.extensionGraphFailureDetail());
    // RPP-5ao preserves selected source NOD roles, not a universal 350 or
    // 360 normalization. Check the soft-owner counterpart independently of
    // the mixed/hard-owner controls above, in both ASCII and Binary DXF.
    std::vector<int> canonicalRootCodes;
    if (!readDictionaryEntryReferenceCodes(rawOutput, binary,
            "AcDbVariableDictionary", canonicalRootCodes)
        || canonicalRootCodes != std::vector<int>{350})
        return fail("source soft-owner NOD entry was not preserved");

    dx_data rawReadback;
    dx_iface rawReader;
    const auto rawRootEntry = [&rawReadback, &findVariableEntry]() {
        return findVariableEntry(rawReadback, "ROOT_VARIABLE");
    };
    const auto rawSecondRootEntry = [&rawReadback, &findVariableEntry]() {
        return findVariableEntry(rawReadback, "ROOT_VARIABLE_2");
    };
    if (!rawReader.fileImport(rawOutput.string(), &rawReadback, false)
        || !rawReadback.hasNamedObjectDictionary
        || findVariableDictionary(rawReadback) == nullptr
        || rawRootEntry() == nullptr
        || rawSecondRootEntry() == nullptr
        || rawReadback.dictionaryVars.size() != 2u
        || rawReadback.dictionaryVars.front().handle == 0x1Cu
        || rawReadback.dictionaryVars.front().handle
            != rawRootEntry()->m_handle
        || rawReadback.dictionaryVars.front().parentHandle
            != findVariableDictionary(rawReadback)->handle
        || rawReadback.dictionaryVars.back().handle
            != rawSecondRootEntry()->m_handle
        || rawReadback.dictionaryVars.back().parentHandle
            != findVariableDictionary(rawReadback)->handle
        || rawReadback.rawNamedResourceObjects.size() != 2u
        || rawReadback.rawNamedResourceObjects.front().handle
            != rawReadback.dictionaryVars.front().handle
        || rawReadback.rawNamedResourceObjects.back().handle
            != rawReadback.dictionaryVars.back().handle
        || rawReadback.rawNamedResourceObjects.back().parentHandle
            != findVariableDictionary(rawReadback)->handle
        || dxfClassInstanceCount(rawReadback, "DICTIONARYVAR",
                                 "AcDbDictionaryVar") != 2
        || std::none_of(rawReadback.rawNamedResourceObjects.begin(),
                        rawReadback.rawNamedResourceObjects.end(),
                        [](const DRW_RawDxfObject& object) {
                            return std::any_of(object.groups.begin(),
                                object.groups.end(),
                                [](const DRW_Variant& group) {
                                    return group.code() == 300
                                        && group.type() == DRW_Variant::STRING
                                        && std::string(group.c_str())
                                            == "preserve-this-opaque-tag";
                                });
                        }))
        return fail("raw root DICTIONARYVAR output lost identity or opaque tags");

    dx_data typedSource;
    if (!reader.fileImport(source.string(), &typedSource, false))
        return fail("could not reload root DICTIONARYVAR typed-output control");
    typedSource.rawNamedResourceObjects.clear();
    typedSource.sourceFormat = dx_source_format::DWG;
    // A generated typed-output route is not evidence of a DWG read.
    typedSource.dictionaryVars.front().m_value = "TYPED_OUTPUT_VALUE";
    const auto typedOutput = directory
        / ("root-dictvar-typed-" + encoding + ".dxf");
    dx_iface typedWriter;
    const std::string forgedSentinel =
        "forged DWG provenance must preserve destination\n";
    { std::ofstream previous(typedOutput); previous << forgedSentinel; }
    if (typedWriter.fileExport(typedOutput.string(), DRW::AC1027, binary,
                               &typedSource, false, true))
        return fail("forged DICTIONARYVAR DWG provenance was accepted");
    std::ifstream forgedInput(typedOutput, std::ios::binary);
    const std::string forgedPreserved(
        (std::istreambuf_iterator<char>(forgedInput)),
        std::istreambuf_iterator<char>());
    if (forgedPreserved != forgedSentinel)
        return fail("forged DICTIONARYVAR provenance rejection replaced destination");
    dx_data validTypedSource;
    if (!reader.fileImport(source.string(), &validTypedSource, false))
        return fail("could not reload root DICTIONARYVAR synthetic DWG control");
    validTypedSource.rawNamedResourceObjects.clear();
    validTypedSource.dictionaryVars.front().m_value = "TYPED_OUTPUT_VALUE";
    setSyntheticNamedResourceDwgReceipt(validTypedSource, DRW::AC1027);
    if (!validTypedSource.hasSingleSuccessfulNamedResourceImport())
        return fail("synthetic DICTIONARYVAR DWG import receipt is internally invalid");
    // The receipt below is synthesized from a DXF import and is only an
    // internal model control. It cannot authorize strict-complete DWG output.
    if (typedWriter.fileExport(typedOutput.string(), DRW::AC1027, binary,
                               &validTypedSource, false, true))
        return fail("synthetic DICTIONARYVAR DWG read receipt authorized strict output");
    std::ifstream incompleteReadInput(typedOutput, std::ios::binary);
    const std::string incompleteReadPreserved(
        (std::istreambuf_iterator<char>(incompleteReadInput)),
        std::istreambuf_iterator<char>());
    if (incompleteReadPreserved != forgedSentinel)
        return fail("incomplete DICTIONARYVAR DWG read refusal replaced destination");

    dx_data wrongOwner;
    if (!reader.fileImport(source.string(), &wrongOwner, false))
        return fail("could not reload DICTIONARYVAR wrong-owner control");
    wrongOwner.dictionaryVars.front().parentHandle = 0x777u;
    const auto rejectedOutput = directory
        / ("root-dictvar-rejected-" + encoding + ".dxf");
    const std::string sentinel = "existing DICTIONARYVAR output must survive\n";
    { std::ofstream previous(rejectedOutput); previous << sentinel; }
    dx_iface retryWriter;
    if (retryWriter.fileExport(rejectedOutput.string(), DRW::AC1027, binary,
                               &wrongOwner, false, true))
        return fail("wrong-owner DICTIONARYVAR graph was accepted");
    std::ifstream preservedInput(rejectedOutput, std::ios::binary);
    const std::string preserved(
        (std::istreambuf_iterator<char>(preservedInput)),
        std::istreambuf_iterator<char>());
    if (preserved != sentinel)
        return fail("wrong-owner DICTIONARYVAR rejection replaced destination");
    wrongOwner.dictionaryVars.front().parentHandle =
        wrongOwner.rawNamedResourceObjects.front().parentHandle;
    const auto correctedOutput = directory
        / ("root-dictvar-retry-" + encoding + ".dxf");
    if (!retryWriter.fileExport(correctedOutput.string(), DRW::AC1027, binary,
                                &wrongOwner, false, true))
        return fail("corrected DICTIONARYVAR graph did not retry on the same adapter");
    dx_data retryReadback;
    dx_iface retryReader;
    if (!retryReader.fileImport(correctedOutput.string(), &retryReadback, false)
        || retryReadback.dictionaryVars.size() != 2u
        || findVariableDictionary(retryReadback) == nullptr
        || retryReadback.dictionaryVars.front().parentHandle
            != findVariableDictionary(retryReadback)->handle
        || retryReadback.dictionaryVars.back().parentHandle
            != findVariableDictionary(retryReadback)->handle
        || dxfClassInstanceCount(retryReadback, "DICTIONARYVAR",
                                 "AcDbDictionaryVar") != 2)
        return fail("DICTIONARYVAR retry output did not preserve its owner/class graph");

    dx_data unresolvedPointerInput;
    if (!reader.fileImport(source.string(), &unresolvedPointerInput, false))
        return fail("could not reload unresolved XRECORD-pointer control");
    DRW_XRecord unresolvedPointerRecord;
    unresolvedPointerRecord.handle = 0xFFFFFF00u;
    unresolvedPointerRecord.parentHandle =
        unresolvedPointerInput.namedObjectDictionary.handle;
    unresolvedPointerRecord.m_dataEntries.emplace_back(
        340, std::uint64_t{0xDEADu});
    unresolvedPointerInput.xRecords.push_back(unresolvedPointerRecord);
    unresolvedPointerInput.namedObjectDictionary.m_entries.push_back(
        {"UNRESOLVED_XRECORD_TARGET", unresolvedPointerRecord.handle});
    const auto unresolvedPointerOutput = directory
        / ("root-dictvar-unresolved-xrecord-pointer-" + encoding + ".dxf");
    const std::string unresolvedPointerSentinel =
        "unresolved XRECORD target must preserve destination\n";
    { std::ofstream previous(unresolvedPointerOutput);
      previous << unresolvedPointerSentinel; }
    dx_iface unresolvedPointerWriter;
    if (unresolvedPointerWriter.fileExport(unresolvedPointerOutput.string(),
            DRW::AC1027, binary, &unresolvedPointerInput, false, true))
        return fail("strict export accepted an XRECORD hard pointer to a missing object");
    std::ifstream unresolvedPointerPrevious(unresolvedPointerOutput);
    if (std::string(std::istreambuf_iterator<char>(unresolvedPointerPrevious),
                    std::istreambuf_iterator<char>())
        != unresolvedPointerSentinel)
        return fail("unresolved XRECORD hard pointer replaced destination");

    dx_data pointerInput;
    if (!reader.fileImport(source.string(), &pointerInput, false)
        || findVariableEntry(pointerInput, "ROOT_VARIABLE") == nullptr)
        return fail("could not reload DICTIONARYVAR XRECORD-pointer control");
    DRW_XRecord pointerRecord;
    pointerRecord.handle = 0xFFFFFF00u;
    pointerRecord.parentHandle = pointerInput.namedObjectDictionary.handle;
    pointerRecord.m_dataEntries.emplace_back(340, std::uint64_t{0x1Cu});
    const auto sourcePointerTarget = std::find_if(
        pointerInput.dictionaryVars.begin(), pointerInput.dictionaryVars.end(),
        [](const DRW_DictionaryVar& value) {
            return value.handle == 0x1Cu
                && value.m_value == "ROOT_SOURCE_VALUE";
        });
    if (sourcePointerTarget == pointerInput.dictionaryVars.end())
        return fail("XRECORD pointer target DICTIONARYVAR was not uniquely identified");
    pointerInput.xRecords.push_back(pointerRecord);
    pointerInput.namedObjectDictionary.m_entries.push_back(
        {"XRECORD_TO_DVAR", pointerRecord.handle});
    const auto pointerOutput = directory
        / ("root-dictvar-xrecord-pointer-" + encoding + ".dxf");
    dx_iface pointerWriter;
    if (!pointerWriter.fileExport(pointerOutput.string(), DRW::AC1027, binary,
                                  &pointerInput, false, true))
        return fail(std::string(
            "strict export rejected XRECORD hard pointer to an emitted DICTIONARYVAR: ")
            + pointerWriter.extensionGraphFailureName() + ": "
            + pointerWriter.extensionGraphFailureDetail() + " (source records="
            + std::to_string(pointerWriter.extensionGraphStats().sourceRecords)
            + ", visited nodes="
            + std::to_string(pointerWriter.extensionGraphStats().visitedNodes)
            + ", examined edges="
            + std::to_string(pointerWriter.extensionGraphStats().examinedEdges)
            + ", block delimiters="
            + std::to_string(pointerInput.blocks.size()) + ")");
    dx_data pointerReadback;
    dx_iface pointerReader;
    const DRW_XRecord* pointerRecordReadback = nullptr;
    const DRW_Dictionary::Entry* pointerRootEntry = nullptr;
    const DRW_DictionaryVar* pointerTargetReadback = nullptr;
    if (!pointerReader.fileImport(pointerOutput.string(), &pointerReadback, false)
        || pointerReadback.xRecords.size() != 1u
        || (pointerRecordReadback = &pointerReadback.xRecords.front())->parentHandle
            != pointerReadback.namedObjectDictionary.handle
        || (pointerRootEntry = [&pointerReadback]()
                -> const DRW_Dictionary::Entry* {
                const auto found = std::find_if(
                    pointerReadback.namedObjectDictionary.m_entries.begin(),
                    pointerReadback.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "XRECORD_TO_DVAR";
                    });
                return found == pointerReadback.namedObjectDictionary.m_entries.end()
                    ? nullptr : &*found;
            }()) == nullptr
        || pointerRootEntry->m_handle != pointerRecordReadback->handle
        || pointerReadback.dictionaryVars.size() != 2u
        || (pointerTargetReadback = [&pointerReadback]()
                -> const DRW_DictionaryVar* {
                const auto found = std::find_if(
                    pointerReadback.dictionaryVars.begin(),
                    pointerReadback.dictionaryVars.end(),
                    [](const DRW_DictionaryVar& value) {
                        return value.m_value == "ROOT_SOURCE_VALUE";
                    });
                return found == pointerReadback.dictionaryVars.end()
                    ? nullptr : &*found;
            }()) == nullptr
        || pointerTargetReadback->handle == 0x1Cu)
        return fail("XRECORD/DICTIONARYVAR graph did not remap and read back");
    const auto pointerValue = std::find_if(
        pointerRecordReadback->m_dataEntries.begin(),
        pointerRecordReadback->m_dataEntries.end(),
        [](const DRW_Variant& value) { return value.code() == 340; });
    if (pointerValue == pointerRecordReadback->m_dataEntries.end()
        || pointerValue->type() != DRW_Variant::INTEGER64
        || pointerValue->i64_val() < 0
        || static_cast<std::uint32_t>(pointerValue->i64_val())
            != pointerTargetReadback->handle)
        return fail("XRECORD hard pointer did not target the remapped DICTIONARYVAR");
    return true;
}

bool verifyRootDictionaryVarCompatibilityControls(
        const std::filesystem::path& directory, bool binary,
        const std::string& encoding, const std::filesystem::path& source) {
    const auto findVariableDictionary = [](const dx_data& data)
            -> const DRW_Dictionary* {
        if (!data.hasNamedObjectDictionary)
            return nullptr;
        const auto root = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "AcDbVariableDictionary";
            });
        if (root == data.namedObjectDictionary.m_entries.end())
            return nullptr;
        const auto dictionary = std::find_if(data.dictionaries.begin(),
            data.dictionaries.end(), [&root](const DRW_Dictionary& item) {
                return item.handle == root->m_handle;
            });
        return dictionary == data.dictionaries.end() ? nullptr : &*dictionary;
    };
    const auto findVariableEntry = [&findVariableDictionary](
            const dx_data& data, const char* key)
            -> const DRW_Dictionary::Entry* {
        const DRW_Dictionary* dictionary = findVariableDictionary(data);
        if (dictionary == nullptr)
            return nullptr;
        const auto entry = std::find_if(dictionary->m_entries.begin(),
            dictionary->m_entries.end(), [key](const DRW_Dictionary::Entry& item) {
                return item.m_name == key;
            });
        return entry == dictionary->m_entries.end() ? nullptr : &*entry;
    };

    RootDictionaryVarControlOptions compatibilityOptions;
    compatibilityOptions.namedRootEntryCode = 360;
    compatibilityOptions.firstVariableEntryCode = 350;
    compatibilityOptions.secondVariableEntryCode = 360;
    compatibilityOptions.deferChildDictionaryAfterVariables = true;
    const auto compatibilitySource = directory
        / ("root-dictvar-mixed-owner-codes-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(compatibilitySource, binary,
                                          compatibilityOptions))
        return false;
    dx_data compatibilityInput;
    dx_iface compatibilityReader;
    const DRW_Dictionary* compatibilityVariableDictionary = nullptr;
    if (!compatibilityReader.fileImport(compatibilitySource.string(),
                                        &compatibilityInput, false))
        return fail("reordered mixed-code DICTIONARYVAR source import failed");
    compatibilityVariableDictionary =
        findVariableDictionary(compatibilityInput);
    if (compatibilityVariableDictionary == nullptr)
        return fail("reordered source did not resolve its NOD child dictionary");
    if (compatibilityVariableDictionary->parentHandle
        != compatibilityInput.namedObjectDictionary.handle)
        return fail("reordered NOD child dictionary has wrong owner handle");
    if (compatibilityInput.dictionaryVars.size() != 2u)
        return fail("reordered source did not retain both DICTIONARYVAR records");
    if (compatibilityInput.dictionaryVars.front().parentHandle
            != compatibilityVariableDictionary->handle
        || compatibilityInput.dictionaryVars.back().parentHandle
            != compatibilityVariableDictionary->handle)
        return fail("reordered DICTIONARYVAR records have wrong owner handles");
    std::vector<int> rootInputCodes;
    std::vector<int> firstInputCodes;
    std::vector<int> secondInputCodes;
    if (!readDictionaryEntryReferenceCodes(compatibilitySource, binary,
            "AcDbVariableDictionary", rootInputCodes)
        || !readDictionaryEntryReferenceCodes(compatibilitySource, binary,
            "ROOT_VARIABLE", firstInputCodes)
        || !readDictionaryEntryReferenceCodes(compatibilitySource, binary,
            "ROOT_VARIABLE_2", secondInputCodes)
        || rootInputCodes != std::vector<int>{360}
        || firstInputCodes != std::vector<int>{350}
        || secondInputCodes != std::vector<int>{360})
        return fail("generated compatibility source did not contain the requested 350/360 mix");
    const auto compatibilityOutput = directory
        / ("root-dictvar-mixed-owner-codes-rewritten-" + encoding + ".dxf");
    dx_iface compatibilityWriter;
    if (!compatibilityWriter.fileExport(compatibilityOutput.string(),
            DRW::AC1027, binary, &compatibilityInput, false, true))
        return fail("strict export rejected reordered mixed-code DICTIONARYVAR graph: "
            + compatibilityWriter.extensionGraphFailureDetail());
    std::vector<int> rootOutputCodes;
    std::vector<int> firstOutputCodes;
    std::vector<int> secondOutputCodes;
    if (!readDictionaryEntryReferenceCodes(compatibilityOutput, binary,
            "AcDbVariableDictionary", rootOutputCodes)
        || !readDictionaryEntryReferenceCodes(compatibilityOutput, binary,
            "ROOT_VARIABLE", firstOutputCodes)
        || !readDictionaryEntryReferenceCodes(compatibilityOutput, binary,
            "ROOT_VARIABLE_2", secondOutputCodes)
        || rootOutputCodes != rootInputCodes
        || firstOutputCodes != std::vector<int>{350}
        || secondOutputCodes != std::vector<int>{360})
        return fail("libdxfrw output did not preserve the source NOD and mixed child edge codes");
    dx_data compatibilityReadback;
    dx_iface compatibilityOutputReader;
    const DRW_Dictionary* compatibilityReadbackDictionary = nullptr;
    if (!compatibilityOutputReader.fileImport(compatibilityOutput.string(),
            &compatibilityReadback, false)
        || (compatibilityReadbackDictionary =
                findVariableDictionary(compatibilityReadback)) == nullptr
        || compatibilityReadback.dictionaryVars.size() != 2u
        || compatibilityReadback.dictionaryVars.front().parentHandle
            != compatibilityReadbackDictionary->handle
        || compatibilityReadback.dictionaryVars.back().parentHandle
            != compatibilityReadbackDictionary->handle)
        return fail("rewritten mixed-code DICTIONARYVAR graph lost owner closure");
    const DRW_Dictionary::Entry* firstReadbackEntry =
        findVariableEntry(compatibilityReadback, "ROOT_VARIABLE");
    const DRW_Dictionary::Entry* secondReadbackEntry =
        findVariableEntry(compatibilityReadback, "ROOT_VARIABLE_2");
    const auto emittedNodEntry = std::find_if(
        compatibilityReadback.namedObjectDictionary.m_entries.begin(),
        compatibilityReadback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "AcDbVariableDictionary";
        });
    const std::size_t emittedNodEntryCount =
        static_cast<std::size_t>(std::count_if(
            compatibilityReadback.namedObjectDictionary.m_entries.begin(),
            compatibilityReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "AcDbVariableDictionary";
            }));
    if (firstReadbackEntry == nullptr || secondReadbackEntry == nullptr
        || firstReadbackEntry->m_dxfHandleCode
            != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
        || secondReadbackEntry->m_dxfHandleCode
            != DRW_Dictionary::Entry::DxfHandleCode::HardOwner
        || emittedNodEntry
            == compatibilityReadback.namedObjectDictionary.m_entries.end()
        || emittedNodEntryCount != 1u
        || emittedNodEntry->m_dxfHandleCode
            != DRW_Dictionary::Entry::DxfHandleCode::HardOwner)
        return fail("strict adapter readback lost the source NOD or mixed per-entry edge-code metadata");
    std::vector<std::pair<std::string, std::string>> objectRecordOrder;
    if (!readDxfObjectsRecordOrder(compatibilityOutput, binary,
                                   objectRecordOrder)
        || objectRecordOrder.empty()
        || objectRecordOrder.front().first != "DICTIONARY"
        || compatibilityReadback.namedObjectDictionary.handle != 0xCu
        || objectRecordOrder.front().second != std::to_string(0xCu)
        || compatibilityReadback.namedObjectDictionary.parentHandle != 0u) {
        const std::string firstObject = objectRecordOrder.empty()
            ? "<empty>"
            : objectRecordOrder.front().first + "/"
                + objectRecordOrder.front().second;
        return fail("rewritten OBJECTS section did not start with the named-object dictionary: first="
            + firstObject + " root="
            + std::to_string(compatibilityReadback.namedObjectDictionary.handle));
    }
    std::set<std::string> emittedDictionaryVarObjectHandles;
    for (const auto& record : objectRecordOrder) {
        if (record.second.empty()
            || !emittedDictionaryVarObjectHandles.insert(record.second).second)
            return fail("DICTIONARYVAR output has a missing or duplicate OBJECTS handle");
    }
    const auto recordIndex = [&objectRecordOrder](
            std::uint32_t handle, const char* type) {
        const std::string lexeme = std::to_string(handle);
        const auto found = std::find_if(objectRecordOrder.begin(),
            objectRecordOrder.end(), [&lexeme, type](const auto& record) {
                return record.first == type && record.second == lexeme;
            });
        return found == objectRecordOrder.end()
            ? objectRecordOrder.size()
            : static_cast<std::size_t>(found - objectRecordOrder.begin());
    };
    const std::size_t ownerDictionaryIndex =
        recordIndex(compatibilityReadbackDictionary->handle, "DICTIONARY");
    const std::size_t firstVariableIndex = recordIndex(
        compatibilityReadback.dictionaryVars.front().handle, "DICTIONARYVAR");
    const std::size_t secondVariableIndex = recordIndex(
        compatibilityReadback.dictionaryVars.back().handle, "DICTIONARYVAR");
    if (ownerDictionaryIndex == objectRecordOrder.size()
        || firstVariableIndex == objectRecordOrder.size()
        || secondVariableIndex == objectRecordOrder.size()
        || ownerDictionaryIndex >= firstVariableIndex
        || ownerDictionaryIndex >= secondVariableIndex)
        return fail("rewritten OBJECTS section emitted DICTIONARYVAR before its owner DICTIONARY");

    return verifyRootDictionaryVarTypedAndOwnerControls(directory, binary,
        encoding, source, findVariableDictionary, findVariableEntry);
}

bool rootDictionaryVarWriterClosure(const std::filesystem::path& directory,
                                    bool binary) {
    const std::string encoding = binary ? "bin" : "ascii";
    const auto noncanonicalSource = directory
        / ("root-dictvar-direct-nod-" + encoding + ".dxf");
    RootDictionaryVarControlOptions directNodOptions;
    directNodOptions.canonicalOwnerRoute = false;
    if (!generateRootDictionaryVarControl(noncanonicalSource, binary,
                                          directNodOptions))
        return false;
    dx_data noncanonical;
    dx_iface noncanonicalReader;
    if (!noncanonicalReader.fileImport(noncanonicalSource.string(),
                                       &noncanonical, false)
        || noncanonical.dictionaryVars.size() != 2u
        || noncanonical.dictionaryVars.front().parentHandle != 0xCu
        || noncanonical.dictionaryVars.back().parentHandle != 0xCu)
        return fail("could not import the direct-NOD DICTIONARYVAR negative control");
    const auto noncanonicalOutput = directory
        / ("root-dictvar-direct-nod-rejected-" + encoding + ".dxf");
    const std::string noncanonicalSentinel =
        "direct-NOD DICTIONARYVAR must preserve destination\n";
    { std::ofstream previous(noncanonicalOutput); previous << noncanonicalSentinel; }
    dx_iface noncanonicalWriter;
    if (noncanonicalWriter.fileExport(noncanonicalOutput.string(),
            DRW::AC1027, binary, &noncanonical, false, true)
        || noncanonicalWriter.extensionGraphFailureDetail().find(
            "DICTIONARYVAR records require the NOD AcDbVariableDictionary route: handle=") != 0)
        return fail("direct-NOD DICTIONARYVAR graph did not fail at the canonical-owner gate");
    std::ifstream noncanonicalInput(noncanonicalOutput, std::ios::binary);
    const std::string noncanonicalPreserved(
        (std::istreambuf_iterator<char>(noncanonicalInput)),
        std::istreambuf_iterator<char>());
    if (noncanonicalPreserved != noncanonicalSentinel)
        return fail("direct-NOD DICTIONARYVAR refusal replaced the destination");

    const auto expectRejectedRootRoute = [&directory, binary, &encoding](
            const std::string& label,
            const RootDictionaryVarControlOptions& options) {
        const auto sourcePath = directory
            / ("root-dictvar-invalid-" + label + "-" + encoding + ".dxf");
        if (!generateRootDictionaryVarControl(sourcePath, binary, options))
            return false;
        dx_data sourceData;
        dx_iface reader;
        if (!reader.fileImport(sourcePath.string(), &sourceData, false))
            return fail("generated invalid DICTIONARYVAR root route did not import: "
                + label);
        const auto outputPath = directory
            / ("root-dictvar-invalid-rejected-" + label + "-" + encoding
               + ".dxf");
        const std::string sentinel = "invalid DICTIONARYVAR graph survives\n";
        { std::ofstream previous(outputPath); previous << sentinel; }
        dx_iface writer;
        const std::string expectedFailure = options.aliasVariableDictionaryRoot
            ? "AcDbVariableDictionary NOD target is aliased by another key"
            : "AcDbVariableDictionary NOD entry must uniquely target a NOD-owned DICTIONARY";
        if (writer.fileExport(outputPath.string(), DRW::AC1027, binary,
                              &sourceData, false, true)
            || writer.extensionGraphFailureDetail()
                != expectedFailure)
            return fail("strict export accepted invalid DICTIONARYVAR root route: "
                + label);
        std::ifstream input(outputPath, std::ios::binary);
        const std::string preserved((std::istreambuf_iterator<char>(input)),
                                    std::istreambuf_iterator<char>());
        if (preserved != sentinel)
            return fail("invalid DICTIONARYVAR route replaced destination: "
                + label);
        return true;
    };
    RootDictionaryVarControlOptions duplicateRootOptions;
    duplicateRootOptions.duplicateVariableDictionaryRoot = true;
    if (!expectRejectedRootRoute("duplicate-root-key", duplicateRootOptions))
        return false;
    RootDictionaryVarControlOptions wrongKindOptions;
    wrongKindOptions.namedRootTarget =
        RootDictionaryVarTarget::FirstVariable;
    if (!expectRejectedRootRoute("wrong-target-kind", wrongKindOptions))
        return false;
    RootDictionaryVarControlOptions missingTargetOptions;
    missingTargetOptions.namedRootTarget = RootDictionaryVarTarget::Missing;
    if (!expectRejectedRootRoute("missing-target", missingTargetOptions))
        return false;
    RootDictionaryVarControlOptions aliasRootOptions;
    aliasRootOptions.aliasVariableDictionaryRoot = true;
    if (!expectRejectedRootRoute("aliased-root-target", aliasRootOptions))
        return false;

    const auto aliasRetrySource = directory
        / ("root-dictvar-alias-retry-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(aliasRetrySource, binary,
                                          aliasRootOptions))
        return false;
    dx_data aliasRetryData;
    dx_iface aliasRetryReader;
    if (!aliasRetryReader.fileImport(aliasRetrySource.string(),
                                     &aliasRetryData, false)
        || aliasRetryData.namedObjectDictionary.m_entries.size() != 2u)
        return fail("generated AcDbVariableDictionary alias control did not import");
    const auto aliasRetryOutput = directory
        / ("root-dictvar-alias-retry-output-" + encoding + ".dxf");
    const std::string aliasRetrySentinel =
        "AcDbVariableDictionary alias must preserve destination\n";
    { std::ofstream previous(aliasRetryOutput); previous << aliasRetrySentinel; }
    dx_iface aliasRetryWriter;
    if (aliasRetryWriter.fileExport(aliasRetryOutput.string(), DRW::AC1027,
                                    binary, &aliasRetryData, false, true)
        || aliasRetryWriter.extensionGraphFailureDetail()
            != "AcDbVariableDictionary NOD target is aliased by another key")
        return fail("strict export accepted aliased AcDbVariableDictionary root");
    std::ifstream aliasRetryInput(aliasRetryOutput, std::ios::binary);
    const std::string aliasRetryPreserved(
        (std::istreambuf_iterator<char>(aliasRetryInput)),
        std::istreambuf_iterator<char>());
    if (aliasRetryPreserved != aliasRetrySentinel)
        return fail("AcDbVariableDictionary alias refusal replaced destination");
    auto& aliasEntries = aliasRetryData.namedObjectDictionary.m_entries;
    aliasEntries.erase(std::remove_if(aliasEntries.begin(), aliasEntries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "VARIABLE_DICTIONARY_ALIAS";
        }), aliasEntries.end());
    if (aliasEntries.size() != 1u
        || !aliasRetryWriter.fileExport(aliasRetryOutput.string(),
            DRW::AC1027, binary, &aliasRetryData, false, true))
        return fail("corrected AcDbVariableDictionary alias graph did not retry: "
            + aliasRetryWriter.extensionGraphFailureDetail());
    dx_data aliasRetryReadback;
    dx_iface aliasRetryReadbackReader;
    if (!aliasRetryReadbackReader.fileImport(aliasRetryOutput.string(),
            &aliasRetryReadback, false))
        return fail("corrected AcDbVariableDictionary retry did not parse");
    const auto canonicalVariableRootCount = std::count_if(
        aliasRetryReadback.namedObjectDictionary.m_entries.begin(),
        aliasRetryReadback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            std::string key = entry.m_name;
            for (char& character : key) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            return key == "ACDBVARIABLEDICTIONARY";
        });
    const auto variableRoot = std::find_if(
        aliasRetryReadback.namedObjectDictionary.m_entries.begin(),
        aliasRetryReadback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "AcDbVariableDictionary";
        });
    const auto variableRootDictionary = variableRoot
        == aliasRetryReadback.namedObjectDictionary.m_entries.end()
        ? aliasRetryReadback.dictionaries.end()
        : std::find_if(aliasRetryReadback.dictionaries.begin(),
            aliasRetryReadback.dictionaries.end(),
            [&aliasRetryReadback, &variableRoot](
                const DRW_Dictionary& dictionary) {
                return dictionary.handle == variableRoot->m_handle
                    && dictionary.parentHandle
                        == aliasRetryReadback.namedObjectDictionary.handle;
            });
    if (!aliasRetryReadback.hasNamedObjectDictionary
        || canonicalVariableRootCount != 1u
        || variableRoot
            == aliasRetryReadback.namedObjectDictionary.m_entries.end()
        || variableRootDictionary == aliasRetryReadback.dictionaries.end()
        || aliasRetryReadback.dictionaryVars.size() != 2u)
        return fail("corrected AcDbVariableDictionary retry did not read back uniquely");

    RootDictionaryVarControlOptions validGenericRootOptions;
    validGenericRootOptions.genericRootDictionary = true;
    const auto validGenericRootSource = directory
        / ("root-dictionary-generic-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(validGenericRootSource, binary,
                                          validGenericRootOptions))
        return false;
    dx_data validGenericRoot;
    dx_iface validGenericRootReader;
    if (!validGenericRootReader.fileImport(validGenericRootSource.string(),
                                           &validGenericRoot, false)
        || validGenericRoot.dictionaries.size() != 1u
        || validGenericRoot.dictionaries.front().parentHandle
            != validGenericRoot.namedObjectDictionary.handle)
        return fail("generated valid generic NOD dictionary did not import");
    const auto validGenericRootOutput = directory
        / ("root-dictionary-generic-rewritten-" + encoding + ".dxf");
    dx_iface validGenericRootWriter;
    if (!validGenericRootWriter.fileExport(validGenericRootOutput.string(),
            DRW::AC1027, binary, &validGenericRoot, false, true))
        return fail("strict export rejected the valid generic NOD dictionary: "
            + validGenericRootWriter.extensionGraphFailureDetail());

    RootDictionaryVarControlOptions ownerlessGenericRootOptions;
    ownerlessGenericRootOptions.genericRootDictionary = true;
    ownerlessGenericRootOptions.genericDictionaryOwner = "0";
    const auto ownerlessGenericRootSource = directory
        / ("root-dictionary-ownerless-generic-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(ownerlessGenericRootSource, binary,
                                          ownerlessGenericRootOptions))
        return false;
    dx_data ownerlessGenericRoot;
    dx_iface ownerlessGenericRootReader;
    if (!ownerlessGenericRootReader.fileImport(
            ownerlessGenericRootSource.string(), &ownerlessGenericRoot, false)
        || !ownerlessGenericRoot.hasNamedObjectDictionary
        || ownerlessGenericRoot.namedObjectDictionary.m_entries.size() != 1u
        || ownerlessGenericRoot.namedObjectDictionary.m_entries.front().m_name
            != "CUSTOM_ROOT"
        || ownerlessGenericRoot.dictionaries.size() != 1u
        || ownerlessGenericRoot.dictionaries.front().parentHandle != 0u)
        return fail("generated ownerless generic-root dictionary did not import as intended");
    const auto ownerlessGenericRootOutput = directory
        / ("root-dictionary-ownerless-generic-rejected-" + encoding + ".dxf");
    const std::string ownerlessGenericRootSentinel =
        "ownerless NOD child dictionary must preserve destination\n";
    { std::ofstream previous(ownerlessGenericRootOutput);
      previous << ownerlessGenericRootSentinel; }
    dx_iface ownerlessGenericRootWriter;
    const bool ownerlessGenericRootExported =
        ownerlessGenericRootWriter.fileExport(
            ownerlessGenericRootOutput.string(), DRW::AC1027, binary,
            &ownerlessGenericRoot, false, true);
    if (ownerlessGenericRootExported)
        return fail("strict export accepted a non-root DICTIONARY with owner 0");
    if (ownerlessGenericRootWriter.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph
        || ownerlessGenericRootWriter.extensionGraphFailureDetail()
            != "NOD dictionary entry target does not name the NOD as its owner")
        return fail("ownerless NOD child rejection did not come from the root-owner closure gate");
    std::ifstream ownerlessGenericRootInput(ownerlessGenericRootOutput,
                                            std::ios::binary);
    const std::string ownerlessGenericRootPreserved(
        (std::istreambuf_iterator<char>(ownerlessGenericRootInput)),
        std::istreambuf_iterator<char>());
    if (ownerlessGenericRootPreserved != ownerlessGenericRootSentinel)
        return fail("ownerless NOD child dictionary refusal replaced the destination");

    const auto findDictionaryByHandle = [](const dx_data& data,
                                           std::uint32_t handle)
            -> const DRW_Dictionary* {
        const auto found = std::find_if(data.dictionaries.begin(),
            data.dictionaries.end(), [handle](const DRW_Dictionary& dictionary) {
                return dictionary.handle == handle;
            });
        return found == data.dictionaries.end() ? nullptr : &*found;
    };
    RootDictionaryVarControlOptions nestedDictionaryOptions;
    nestedDictionaryOptions.genericRootDictionary = true;
    nestedDictionaryOptions.genericNestedDictionary = true;
    const auto nestedDictionarySource = directory
        / ("root-dictionary-nested-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(nestedDictionarySource, binary,
                                          nestedDictionaryOptions))
        return false;
    dx_data nestedDictionaryInput;
    dx_iface nestedDictionaryReader;
    if (!nestedDictionaryReader.fileImport(nestedDictionarySource.string(),
                                           &nestedDictionaryInput, false)
        || !nestedDictionaryInput.hasNamedObjectDictionary
        || nestedDictionaryInput.namedObjectDictionary.m_entries.size() != 1u)
        return fail("generated nested dictionary graph did not import");
    const DRW_Dictionary* outerDictionary = findDictionaryByHandle(
        nestedDictionaryInput,
        nestedDictionaryInput.namedObjectDictionary.m_entries.front().m_handle);
    if (outerDictionary == nullptr || outerDictionary->m_entries.size() != 1u
        || outerDictionary->m_entries.front().m_name != "SUBDICT")
        return fail("generated NOD child did not retain its nested dictionary key");
    const DRW_Dictionary* nestedDictionary = findDictionaryByHandle(
        nestedDictionaryInput, outerDictionary->m_entries.front().m_handle);
    if (nestedDictionary == nullptr
        || outerDictionary->parentHandle
            != nestedDictionaryInput.namedObjectDictionary.handle
        || nestedDictionary->parentHandle != outerDictionary->handle)
        return fail("generated nested dictionary did not retain exact owner reciprocity");

    const auto nestedDictionaryOutput = directory
        / ("root-dictionary-nested-rewritten-" + encoding + ".dxf");
    dx_iface nestedDictionaryWriter;
    if (!nestedDictionaryWriter.fileExport(nestedDictionaryOutput.string(),
            DRW::AC1027, binary, &nestedDictionaryInput, false, true))
        return fail("strict export rejected the owner-closed nested dictionary graph: "
            + nestedDictionaryWriter.extensionGraphFailureDetail());
    dx_data nestedDictionaryReadback;
    dx_iface nestedDictionaryOutputReader;
    if (!nestedDictionaryOutputReader.fileImport(
            nestedDictionaryOutput.string(), &nestedDictionaryReadback, false)
        || !nestedDictionaryReadback.hasNamedObjectDictionary)
        return fail("owner-closed nested dictionary output did not read back");
    const auto customRootEntry = std::find_if(
        nestedDictionaryReadback.namedObjectDictionary.m_entries.begin(),
        nestedDictionaryReadback.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "CUSTOM_ROOT";
        });
    if (customRootEntry
        == nestedDictionaryReadback.namedObjectDictionary.m_entries.end())
        return fail("nested dictionary NOD key was not retained on output readback");
    const DRW_Dictionary* outerDictionaryReadback = findDictionaryByHandle(
        nestedDictionaryReadback, customRootEntry->m_handle);
    if (outerDictionaryReadback == nullptr
        || outerDictionaryReadback->m_entries.size() != 1u
        || outerDictionaryReadback->m_entries.front().m_name != "SUBDICT")
        return fail("nested dictionary key/target was not remapped on output");
    const DRW_Dictionary* nestedDictionaryReadbackRecord =
        findDictionaryByHandle(nestedDictionaryReadback,
            outerDictionaryReadback->m_entries.front().m_handle);
    if (outerDictionaryReadback->parentHandle
            != nestedDictionaryReadback.namedObjectDictionary.handle
        || nestedDictionaryReadbackRecord == nullptr
        || nestedDictionaryReadbackRecord->parentHandle
            != outerDictionaryReadback->handle)
        return fail("nested dictionary owner/key closure changed after output readback");
    std::vector<std::pair<std::string, std::string>> nestedObjectRecordOrder;
    if (!readDxfObjectsRecordOrder(nestedDictionaryOutput, binary,
                                   nestedObjectRecordOrder)
        || nestedObjectRecordOrder.empty()
        || nestedObjectRecordOrder.front().first != "DICTIONARY"
        || nestedObjectRecordOrder.front().second
            != std::to_string(nestedDictionaryReadback.namedObjectDictionary.handle))
        return fail("nested graph output did not emit the NOD as the first OBJECTS record");
    const auto nestedRecordIndex = [&nestedObjectRecordOrder](
            std::uint32_t handle) {
        const std::string expectedHandle = std::to_string(handle);
        const auto found = std::find_if(nestedObjectRecordOrder.begin(),
            nestedObjectRecordOrder.end(), [&expectedHandle](const auto& record) {
                return record.first == "DICTIONARY"
                    && record.second == expectedHandle;
            });
        return found == nestedObjectRecordOrder.end()
            ? nestedObjectRecordOrder.size()
            : static_cast<std::size_t>(found - nestedObjectRecordOrder.begin());
    };
    const std::size_t outerDictionaryRecordIndex =
        nestedRecordIndex(outerDictionaryReadback->handle);
    const std::size_t nestedDictionaryRecordIndex =
        nestedRecordIndex(nestedDictionaryReadbackRecord->handle);
    if (outerDictionaryRecordIndex == nestedObjectRecordOrder.size()
        || nestedDictionaryRecordIndex == nestedObjectRecordOrder.size()
        || outerDictionaryRecordIndex >= nestedDictionaryRecordIndex)
        return fail("nested DICTIONARY was emitted before its owning DICTIONARY");

    RootDictionaryVarControlOptions wrongNestedOwnerOptions =
        nestedDictionaryOptions;
    wrongNestedOwnerOptions.nestedDictionaryOwner = "C";
    const auto wrongNestedOwnerSource = directory
        / ("root-dictionary-wrong-nested-owner-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(wrongNestedOwnerSource, binary,
                                          wrongNestedOwnerOptions))
        return false;
    dx_data wrongNestedOwnerInput;
    dx_iface wrongNestedOwnerReader;
    if (!wrongNestedOwnerReader.fileImport(wrongNestedOwnerSource.string(),
                                          &wrongNestedOwnerInput, false))
        return fail("generated wrong-parent nested dictionary did not import");
    const auto wrongNestedOwnerOutput = directory
        / ("root-dictionary-wrong-nested-owner-rejected-" + encoding + ".dxf");
    const std::string wrongNestedOwnerSentinel =
        "wrong-parent nested dictionary must preserve destination\n";
    { std::ofstream previous(wrongNestedOwnerOutput);
      previous << wrongNestedOwnerSentinel; }
    dx_iface wrongNestedOwnerWriter;
    if (wrongNestedOwnerWriter.fileExport(wrongNestedOwnerOutput.string(),
            DRW::AC1027, binary, &wrongNestedOwnerInput, false, true)
        || wrongNestedOwnerWriter.extensionGraphFailure()
            != dx_iface::ExtensionGraphFailure::InvalidGraph
        || wrongNestedOwnerWriter.extensionGraphFailureDetail()
            != "dictionary entry target does not name its containing dictionary as owner")
        return fail("strict export did not reject the non-reciprocal nested dictionary owner");
    std::ifstream wrongNestedOwnerInputFile(wrongNestedOwnerOutput,
                                             std::ios::binary);
    const std::string wrongNestedOwnerPreserved(
        (std::istreambuf_iterator<char>(wrongNestedOwnerInputFile)),
        std::istreambuf_iterator<char>());
    if (wrongNestedOwnerPreserved != wrongNestedOwnerSentinel)
        return fail("wrong-parent nested dictionary refusal replaced the destination");

    const auto source = directory / ("root-dictvar-source-" + encoding + ".dxf");
    if (!generateRootDictionaryVarControl(source, binary))
        return false;

    return verifyRootDictionaryVarCompatibilityControls(directory, binary,
        encoding, source);
}

bool generateRootScaleControl(const std::filesystem::path& path, bool binary) {
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return fail("could not create root SCALE control");
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else {
        writer = std::make_unique<dxfWriterAscii>(&output);
    }
    writer->setVersion("AC1027", true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    writer->writeString(9, "$ACADVER");
    writer->writeString(1, "AC1027");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "OBJECTS");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "C");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(3, "ACAD_SCALELIST");
    writer->writeString(350, "A");
    writer->writeString(0, "DICTIONARY");
    writer->writeString(5, "A");
    writer->writeString(330, "C");
    writer->writeString(100, "AcDbDictionary");
    writer->writeInt16(280, 1);
    writer->writeInt16(281, 1);
    writer->writeString(3, "1:10");
    writer->writeString(350, "1C");
    writer->writeString(3, "1:20");
    writer->writeString(350, "2C");
    writer->writeString(0, "SCALE");
    writer->writeString(5, "1C");
    writer->writeString(330, "A");
    writer->writeString(100, "AcDbScale");
    writer->writeInt16(70, 0);
    writer->writeString(300, "1:10");
    writer->writeDouble(140, 1.0);
    writer->writeDouble(141, 10.0);
    writer->writeBool(290, false);
    writer->writeString(302, "preserve-scale-opaque-tag");
    writer->writeString(0, "SCALE");
    writer->writeString(5, "2C");
    writer->writeString(330, "A");
    writer->writeString(100, "AcDbScale");
    writer->writeInt16(70, 0);
    writer->writeString(300, "1:20");
    writer->writeDouble(140, 1.0);
    writer->writeDouble(141, 20.0);
    writer->writeBool(290, false);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

bool namedObjectRootCardinalityAndRetry(
        const std::filesystem::path& directory,
        const std::filesystem::path& source, const std::string& rootName,
        const std::string& route, DRW::Version version, bool binary) {
    const auto normalize = [](std::string key) {
        for (char& character : key) {
            if (character >= 'a' && character <= 'z')
                character = static_cast<char>(character - 'a' + 'A');
        }
        return key;
    };
    dx_data baseline;
    dx_iface baselineReader;
    if (!baselineReader.fileImport(source.string(), &baseline, false)
        || !baseline.hasNamedObjectDictionary
        || baseline.namedObjectDictionary.handle == 0u
        || baseline.namedObjectDictionary.handle == DRW::NoHandle
        || baseline.namedObjectDictionary.parentHandle != 0u)
        return fail(route + " source has no valid owner-zero NOD");
    const std::string canonicalRoot = normalize(rootName);
    const auto root = std::find_if(
        baseline.namedObjectDictionary.m_entries.begin(),
        baseline.namedObjectDictionary.m_entries.end(),
        [&normalize, &canonicalRoot](const DRW_Dictionary::Entry& entry) {
            return normalize(entry.m_name) == canonicalRoot;
        });
    if (root == baseline.namedObjectDictionary.m_entries.end())
        return fail(route + " source has no canonical NOD root");
    const std::uint32_t rootTarget = root->m_handle;

    for (const std::pair<std::string, std::string>& conflict : {
             std::pair<std::string, std::string>{
                 std::string(rootName.begin(), rootName.end()),
                 "duplicate"},
             std::pair<std::string, std::string>{
                 rootName + "_ALIAS", "alias"}}) {
        std::string conflictingName = conflict.first;
        if (conflict.second == "duplicate") {
            for (char& character : conflictingName) {
                if (character >= 'A' && character <= 'Z')
                    character = static_cast<char>(character - 'A' + 'a');
            }
        }
        dx_data invalidCandidate;
        dx_iface invalidReader;
        if (!invalidReader.fileImport(source.string(), &invalidCandidate,
                                      false))
            return fail("could not reload " + route + " source for "
                        + conflict.second);
        invalidCandidate.namedObjectDictionary.m_entries.push_back(
            {conflictingName, rootTarget});

        const auto output = directory
            / ("root-cardinality-" + route + "-" + conflict.second
               + (binary ? "-bin.dxf" : "-ascii.dxf"));
        const std::string sentinel =
            "existing named-root destination survives\n";
        {
            std::ofstream previous(output,
                std::ios::binary | std::ios::trunc);
            if (!previous || !(previous << sentinel))
                return fail("could not seed " + route + " root "
                            + conflict.second + " refusal");
        }
        dx_iface retryWriter;
        if (retryWriter.fileExport(output.string(), version, binary,
                &invalidCandidate, false, true))
            return fail(route + " root " + conflict.second
                        + " unexpectedly exported");
        {
            std::ifstream previous(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(previous),
                std::istreambuf_iterator<char>()};
            if (previous.bad() || contents != sentinel)
                return fail(route + " root " + conflict.second
                            + " replaced the destination");
        }

        dx_data correctedSource;
        dx_iface correctedSourceReader;
        if (!correctedSourceReader.fileImport(source.string(),
                &correctedSource, false)
            || !retryWriter.fileExport(output.string(), version, binary,
                &correctedSource, false, true))
            return fail("corrected " + route + " root did not retry after "
                        + conflict.second + ": "
                        + retryWriter.extensionGraphFailureDetail());

        dx_data readback;
        dx_iface readbackReader;
        if (!readbackReader.fileImport(output.string(), &readback, false)
            || !readback.hasNamedObjectDictionary
            || readback.namedObjectDictionary.parentHandle != 0u)
            return fail("corrected " + route + " root did not read back");
        std::size_t rootCount = 0u;
        std::uint32_t emittedTarget = 0u;
        for (const DRW_Dictionary::Entry& entry :
             readback.namedObjectDictionary.m_entries) {
            if (normalize(entry.m_name) == canonicalRoot) {
                ++rootCount;
                emittedTarget = entry.m_handle;
            }
        }
        const std::size_t targetCount = static_cast<std::size_t>(
            std::count_if(readback.dictionaries.begin(),
                readback.dictionaries.end(),
                [&readback, emittedTarget](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == emittedTarget
                        && dictionary.parentHandle
                            == readback.namedObjectDictionary.handle;
                }));
        const bool hasAlias = std::any_of(
            readback.namedObjectDictionary.m_entries.begin(),
            readback.namedObjectDictionary.m_entries.end(),
            [&normalize, &canonicalRoot, emittedTarget](
                    const DRW_Dictionary::Entry& entry) {
                return normalize(entry.m_name) != canonicalRoot
                    && entry.m_handle == emittedTarget;
            });
        if (rootCount != 1u || emittedTarget == 0u
            || emittedTarget == DRW::NoHandle || targetCount != 1u
            || hasAlias)
            return fail("corrected " + route
                        + " root readback is not unique and unaliased");
    }
    return true;
}
}

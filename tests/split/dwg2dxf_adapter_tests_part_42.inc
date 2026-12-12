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
bool verifyMLeaderStyleTextAngleAndAlignment(
        const std::filesystem::path& directory,
        const std::string& encoding, bool binary) {
    const auto textAngleSource = directory
        / ("root-mleaderstyle-text-angle-source-" + encoding + ".dxf");
    dx_data textAngleData;
    dx_iface textAngleReader;
    if (!generateRootMLeaderStyleControl(textAngleSource, binary)
        || !textAngleReader.fileImport(textAngleSource.string(),
            &textAngleData, false))
        return fail("could not import MLEADERSTYLE text-angle source");
    auto textAngleStyle = std::find_if(textAngleData.mLeaderStyles.begin(),
        textAngleData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    auto textAngleRaw = std::find_if(textAngleData.rawNamedResourceObjects.begin(),
        textAngleData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (textAngleStyle == textAngleData.mLeaderStyles.end()
        || textAngleRaw == textAngleData.rawNamedResourceObjects.end()
        || textAngleStyle->textAngleType != 0u)
        return fail("MLEADERSTYLE group-175 source identity/value is missing");
    const auto sourceTextAngle = std::find_if(textAngleRaw->groups.begin(),
        textAngleRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 175; });
    if (sourceTextAngle == textAngleRaw->groups.end()
        || sourceTextAngle->type() != DRW_Variant::INTEGER
        || sourceTextAngle->i_val() != 0)
        return fail("MLEADERSTYLE source has no group-175 INTEGER witness");
    const std::size_t sourceTextAngleSlot = static_cast<std::size_t>(
        sourceTextAngle - textAngleRaw->groups.begin());
    const DRW_RawDxfObject originalTextAngleRaw = *textAngleRaw;
    textAngleStyle->textAngleType = 2u;
    const auto textAngleOutput = directory
        / ("root-mleaderstyle-text-angle-output-" + encoding + ".dxf");
    const std::string textAngleSentinel =
        "existing MLEADERSTYLE text-angle output survives\n";
    const auto seedTextAngleSentinel = [&]() {
        std::ofstream previous(textAngleOutput,
            std::ios::binary | std::ios::trunc);
        return previous && static_cast<bool>(previous << textAngleSentinel);
    };
    const auto textAngleSentinelSurvives = [&]() {
        std::ifstream previous(textAngleOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == textAngleSentinel;
    };
    if (!seedTextAngleSentinel())
        return fail("could not seed MLEADERSTYLE group-175 refusal");
    textAngleRaw->groups[sourceTextAngleSlot] = DRW_Variant(175, 1);
    if (textAngleRaw->hasRawValues && !binary)
        textAngleRaw->rawValues[sourceTextAngleSlot] = "1";
    dx_iface textAngleWriter;
    if (textAngleWriter.fileExport(textAngleOutput.string(), DRW::AC1027,
            binary, &textAngleData, false, true)
        || !textAngleSentinelSurvives())
        return fail("conflicting raw and typed MLEADERSTYLE group 175 was accepted");
    *textAngleRaw = originalTextAngleRaw;

    textAngleStyle->textAngleType = 3u;
    if (!seedTextAngleSentinel()
        || textAngleWriter.fileExport(textAngleOutput.string(), DRW::AC1027,
            binary, &textAngleData, false, true)
        || !textAngleSentinelSurvives())
        return fail("out-of-range MLEADERSTYLE group-175 value was accepted");
    textAngleStyle->textAngleType = 2u;
    if (!textAngleWriter.fileExport(textAngleOutput.string(), DRW::AC1027,
            binary, &textAngleData, false, true))
        return fail("same-adapter MLEADERSTYLE group-175 retry failed: "
            + textAngleWriter.extensionGraphFailureDetail());
    dx_data textAngleReadback;
    dx_iface textAngleOutputReader;
    if (!textAngleOutputReader.fileImport(textAngleOutput.string(),
            &textAngleReadback, false))
        return fail("could not read back MLEADERSTYLE group-175 output");
    const auto emittedTextAngleStyle = std::find_if(
        textAngleReadback.mLeaderStyles.begin(), textAngleReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedTextAngleStyle == textAngleReadback.mLeaderStyles.end()
        || emittedTextAngleStyle->textAngleType != 2u
        || emittedTextAngleStyle->leftAttachment != 0u
        || emittedTextAngleStyle->rightAttachment != 0u)
        return fail("MLEADERSTYLE group-175 typed readback mismatch");
    const auto emittedTextAngleRaw = std::find_if(
        textAngleReadback.rawNamedResourceObjects.begin(),
        textAngleReadback.rawNamedResourceObjects.end(),
        [handle = emittedTextAngleStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedTextAngleRaw == textAngleReadback.rawNamedResourceObjects.end()
        || std::count_if(emittedTextAngleRaw->groups.begin(),
            emittedTextAngleRaw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 175
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == 2;
            }) != 1)
        return fail("MLEADERSTYLE group-175 literal output proof failed");
    const auto crossTextAngleOutput = directory
        / ("root-mleaderstyle-text-angle-cross-" + encoding + ".dxf");
    dx_iface crossTextAngleWriter;
    dx_data crossTextAngleReadback;
    dx_iface crossTextAngleReader;
    if (!crossTextAngleWriter.fileExport(crossTextAngleOutput.string(),
            DRW::AC1027, !binary, &textAngleData, false, true)
        || !crossTextAngleReader.fileImport(crossTextAngleOutput.string(),
            &crossTextAngleReadback, false))
        return fail("cross-format MLEADERSTYLE group-175 output failed");
    const auto crossTextAngleStyle = std::find_if(
        crossTextAngleReadback.mLeaderStyles.begin(),
        crossTextAngleReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossTextAngleStyle == crossTextAngleReadback.mLeaderStyles.end()
        || crossTextAngleStyle->textAngleType != 2u)
        return fail("cross-format MLEADERSTYLE group-175 readback mismatch");

    const auto textAlignmentSource = directory
        / ("root-mleaderstyle-text-alignment-source-" + encoding + ".dxf");
    dx_data textAlignmentData;
    dx_iface textAlignmentReader;
    if (!generateRootMLeaderStyleControl(textAlignmentSource, binary)
        || !textAlignmentReader.fileImport(textAlignmentSource.string(),
            &textAlignmentData, false))
        return fail("could not import MLEADERSTYLE text-alignment source");
    auto textAlignmentStyle = std::find_if(textAlignmentData.mLeaderStyles.begin(),
        textAlignmentData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    auto textAlignmentRaw = std::find_if(
        textAlignmentData.rawNamedResourceObjects.begin(),
        textAlignmentData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (textAlignmentStyle == textAlignmentData.mLeaderStyles.end()
        || textAlignmentRaw == textAlignmentData.rawNamedResourceObjects.end()
        || textAlignmentStyle->textAlignmentType != 0u)
        return fail("MLEADERSTYLE group-176 source identity/value is missing");
    const auto sourceTextAlignment = std::find_if(
        textAlignmentRaw->groups.begin(), textAlignmentRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 176; });
    if (sourceTextAlignment == textAlignmentRaw->groups.end()
        || sourceTextAlignment->type() != DRW_Variant::INTEGER
        || sourceTextAlignment->i_val() != 0)
        return fail("MLEADERSTYLE source has no group-176 INTEGER witness");
    const std::size_t sourceTextAlignmentSlot = static_cast<std::size_t>(
        sourceTextAlignment - textAlignmentRaw->groups.begin());
    const DRW_RawDxfObject originalTextAlignmentRaw = *textAlignmentRaw;
    textAlignmentStyle->textAlignmentType = 2u;
    const auto textAlignmentOutput = directory
        / ("root-mleaderstyle-text-alignment-output-" + encoding + ".dxf");
    const std::string textAlignmentSentinel =
        "existing MLEADERSTYLE text-alignment output survives\n";
    const auto seedTextAlignmentSentinel = [&]() {
        std::ofstream previous(textAlignmentOutput,
            std::ios::binary | std::ios::trunc);
        return previous && static_cast<bool>(previous << textAlignmentSentinel);
    };
    const auto textAlignmentSentinelSurvives = [&]() {
        std::ifstream previous(textAlignmentOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == textAlignmentSentinel;
    };
    if (!seedTextAlignmentSentinel())
        return fail("could not seed MLEADERSTYLE group-176 refusal");
    textAlignmentRaw->groups[sourceTextAlignmentSlot] = DRW_Variant(176, 1);
    if (textAlignmentRaw->hasRawValues && !binary)
        textAlignmentRaw->rawValues[sourceTextAlignmentSlot] = "1";
    dx_iface textAlignmentWriter;
    if (textAlignmentWriter.fileExport(textAlignmentOutput.string(),
            DRW::AC1027, binary, &textAlignmentData, false, true)
        || !textAlignmentSentinelSurvives())
        return fail("conflicting raw and typed MLEADERSTYLE group 176 was accepted");
    *textAlignmentRaw = originalTextAlignmentRaw;

    textAlignmentStyle->textAlignmentType = 3u;
    if (!seedTextAlignmentSentinel()
        || textAlignmentWriter.fileExport(textAlignmentOutput.string(),
            DRW::AC1027, binary, &textAlignmentData, false, true)
        || !textAlignmentSentinelSurvives())
        return fail("out-of-range MLEADERSTYLE group-176 value was accepted");
    textAlignmentStyle->textAlignmentType = 2u;
    if (!textAlignmentWriter.fileExport(textAlignmentOutput.string(),
            DRW::AC1027, binary, &textAlignmentData, false, true))
        return fail("same-adapter MLEADERSTYLE group-176 retry failed: "
            + textAlignmentWriter.extensionGraphFailureDetail());
    dx_data textAlignmentReadback;
    dx_iface textAlignmentOutputReader;
    if (!textAlignmentOutputReader.fileImport(textAlignmentOutput.string(),
            &textAlignmentReadback, false))
        return fail("could not read back MLEADERSTYLE group-176 output");
    const auto emittedTextAlignmentStyle = std::find_if(
        textAlignmentReadback.mLeaderStyles.begin(),
        textAlignmentReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedTextAlignmentStyle == textAlignmentReadback.mLeaderStyles.end()
        || emittedTextAlignmentStyle->textAlignmentType != 2u
        || emittedTextAlignmentStyle->textAngleType != 0u)
        return fail("MLEADERSTYLE group-176 typed readback mismatch");
    const auto emittedTextAlignmentRaw = std::find_if(
        textAlignmentReadback.rawNamedResourceObjects.begin(),
        textAlignmentReadback.rawNamedResourceObjects.end(),
        [handle = emittedTextAlignmentStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedTextAlignmentRaw
            == textAlignmentReadback.rawNamedResourceObjects.end()
        || std::count_if(emittedTextAlignmentRaw->groups.begin(),
            emittedTextAlignmentRaw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 176
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == 2;
            }) != 1)
        return fail("MLEADERSTYLE group-176 literal output proof failed");
    const auto crossTextAlignmentOutput = directory
        / ("root-mleaderstyle-text-alignment-cross-" + encoding + ".dxf");
    dx_iface crossTextAlignmentWriter;
    dx_data crossTextAlignmentReadback;
    dx_iface crossTextAlignmentReader;
    if (!crossTextAlignmentWriter.fileExport(crossTextAlignmentOutput.string(),
            DRW::AC1027, !binary, &textAlignmentData, false, true)
        || !crossTextAlignmentReader.fileImport(
            crossTextAlignmentOutput.string(), &crossTextAlignmentReadback,
            false))
        return fail("cross-format MLEADERSTYLE group-176 output failed");
    const auto crossTextAlignmentStyle = std::find_if(
        crossTextAlignmentReadback.mLeaderStyles.begin(),
        crossTextAlignmentReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossTextAlignmentStyle
            == crossTextAlignmentReadback.mLeaderStyles.end()
        || crossTextAlignmentStyle->textAlignmentType != 2u)
        return fail("cross-format MLEADERSTYLE group-176 readback mismatch");

    return true;
}

bool rootMLeaderStyleAttachmentControls(
        const std::filesystem::path& directory,
        const std::string& encoding, bool binary) {
    // Group 174 is the left text attachment enum. Its bounded 0..8 domain is
    // confirmed by Autodesk's AcTextAttachmentType reference; this transaction
    // edits only this one existing AC1027 field.
    const auto attachmentSource = directory
        / ("root-mleaderstyle-left-attachment-source-" + encoding + ".dxf");
    dx_data attachmentData;
    dx_iface attachmentReader;
    if (!generateRootMLeaderStyleControl(attachmentSource, binary)
        || !attachmentReader.fileImport(attachmentSource.string(),
                                        &attachmentData, false))
        return fail("could not import MLEADERSTYLE left-attachment source");
    auto attachmentStyle = std::find_if(
        attachmentData.mLeaderStyles.begin(), attachmentData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    auto attachmentRaw = std::find_if(
        attachmentData.rawNamedResourceObjects.begin(),
        attachmentData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (attachmentStyle == attachmentData.mLeaderStyles.end()
        || attachmentRaw == attachmentData.rawNamedResourceObjects.end()
        || attachmentStyle->leftAttachment != 0u)
        return fail("MLEADERSTYLE group-174 source identity/value is missing");
    const auto sourceAttachment = std::find_if(
        attachmentRaw->groups.begin(), attachmentRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 174; });
    if (sourceAttachment == attachmentRaw->groups.end()
        || sourceAttachment->type() != DRW_Variant::INTEGER
        || sourceAttachment->i_val() != 0)
        return fail("MLEADERSTYLE source has no group-174 INTEGER witness");
    const std::size_t sourceAttachmentSlot = static_cast<std::size_t>(
        sourceAttachment - attachmentRaw->groups.begin());
    const DRW_RawDxfObject originalAttachmentRaw = *attachmentRaw;
    attachmentStyle->leftAttachment = 7u;
    const auto attachmentOutput = directory
        / ("root-mleaderstyle-left-attachment-output-" + encoding + ".dxf");
    const std::string attachmentSentinel =
        "existing MLEADERSTYLE attachment output survives\n";
    const auto seedAttachmentSentinel = [&]() {
        std::ofstream previous(attachmentOutput,
            std::ios::binary | std::ios::trunc);
        return previous
            && static_cast<bool>(previous << attachmentSentinel);
    };
    const auto attachmentSentinelSurvives = [&]() {
        std::ifstream previous(attachmentOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == attachmentSentinel;
    };
    if (!seedAttachmentSentinel())
        return fail("could not seed MLEADERSTYLE group-174 refusal");
    attachmentRaw->groups[sourceAttachmentSlot] = DRW_Variant(174, 1);
    if (attachmentRaw->hasRawValues && !binary)
        attachmentRaw->rawValues[sourceAttachmentSlot] = "1";
    dx_iface attachmentWriter;
    if (attachmentWriter.fileExport(attachmentOutput.string(), DRW::AC1027,
            binary, &attachmentData, false, true)
        || !attachmentSentinelSurvives())
        return fail("conflicting raw and typed MLEADERSTYLE group 174 was accepted");
    *attachmentRaw = originalAttachmentRaw;

    attachmentStyle->leftAttachment = 9u;
    if (!seedAttachmentSentinel()
        || attachmentWriter.fileExport(attachmentOutput.string(),
            DRW::AC1027, binary, &attachmentData, false, true)
        || !attachmentSentinelSurvives())
        return fail("out-of-range MLEADERSTYLE group-174 value was accepted");
    attachmentStyle->leftAttachment = 7u;
    attachmentStyle->maxLeaderPoints = 1;
    if (!seedAttachmentSentinel()
        || attachmentWriter.fileExport(attachmentOutput.string(),
            DRW::AC1027, binary, &attachmentData, false, true)
        || !attachmentSentinelSurvives())
        return fail("simultaneous MLEADERSTYLE edits were not refused");
    attachmentStyle->maxLeaderPoints = 0;

    class LateAttachmentWriter final : public dx_iface {
    public:
        bool mutate{false};
        void writeObjects() override {
            if (mutate && cData != nullptr) {
                const auto style = std::find_if(cData->mLeaderStyles.begin(),
                    cData->mLeaderStyles.end(),
                    [](const DRW_MLeaderStyle& candidate) {
                        return candidate.name == "STANDARD";
                    });
                if (style != cData->mLeaderStyles.end())
                    style->leftAttachment = 8u;
            }
            dx_iface::writeObjects();
        }
    } lateAttachmentWriter;
    lateAttachmentWriter.mutate = true;
    if (!seedAttachmentSentinel()
        || lateAttachmentWriter.fileExport(attachmentOutput.string(),
            DRW::AC1027, binary, &attachmentData, false, true)
        || !attachmentSentinelSurvives())
        return fail("late MLEADERSTYLE group-174 mutation was published");
    lateAttachmentWriter.mutate = false;
    attachmentStyle->leftAttachment = 7u;
    if (!lateAttachmentWriter.fileExport(attachmentOutput.string(),
            DRW::AC1027, binary, &attachmentData, false, true))
        return fail("same-adapter MLEADERSTYLE group-174 retry failed: "
            + lateAttachmentWriter.extensionGraphFailureDetail());
    dx_data attachmentReadback;
    dx_iface attachmentOutputReader;
    if (!attachmentOutputReader.fileImport(attachmentOutput.string(),
            &attachmentReadback, false))
        return fail("could not read back MLEADERSTYLE group-174 output");
    const auto emittedAttachmentStyle = std::find_if(
        attachmentReadback.mLeaderStyles.begin(),
        attachmentReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedAttachmentStyle == attachmentReadback.mLeaderStyles.end()
        || emittedAttachmentStyle->leftAttachment != 7u
        || emittedAttachmentStyle->maxLeaderPoints != 0)
        return fail("MLEADERSTYLE group-174 typed readback mismatch");
    const auto emittedAttachmentRaw = std::find_if(
        attachmentReadback.rawNamedResourceObjects.begin(),
        attachmentReadback.rawNamedResourceObjects.end(),
        [handle = emittedAttachmentStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedAttachmentRaw
        == attachmentReadback.rawNamedResourceObjects.end()
        || std::count_if(emittedAttachmentRaw->groups.begin(),
            emittedAttachmentRaw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 174
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == 7;
            }) != 1)
        return fail("MLEADERSTYLE group-174 literal output proof failed");

    const auto crossAttachmentOutput = directory
        / ("root-mleaderstyle-left-attachment-cross-" + encoding + ".dxf");
    dx_iface crossAttachmentWriter;
    dx_data crossAttachmentReadback;
    dx_iface crossAttachmentReader;
    if (!crossAttachmentWriter.fileExport(crossAttachmentOutput.string(),
            DRW::AC1027, !binary, &attachmentData, false, true)
        || !crossAttachmentReader.fileImport(crossAttachmentOutput.string(),
            &crossAttachmentReadback, false))
        return fail("cross-format MLEADERSTYLE group-174 output failed");
    const auto crossAttachmentStyle = std::find_if(
        crossAttachmentReadback.mLeaderStyles.begin(),
        crossAttachmentReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossAttachmentStyle == crossAttachmentReadback.mLeaderStyles.end()
        || crossAttachmentStyle->leftAttachment != 7u)
        return fail("cross-format MLEADERSTYLE group-174 readback mismatch");

    const auto rightAttachmentSource = directory
        / ("root-mleaderstyle-right-attachment-source-" + encoding + ".dxf");
    dx_data rightAttachmentData;
    dx_iface rightAttachmentReader;
    if (!generateRootMLeaderStyleControl(rightAttachmentSource, binary)
        || !rightAttachmentReader.fileImport(rightAttachmentSource.string(),
            &rightAttachmentData, false))
        return fail("could not import MLEADERSTYLE right-attachment source");
    auto rightAttachmentStyle = std::find_if(
        rightAttachmentData.mLeaderStyles.begin(),
        rightAttachmentData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    auto rightAttachmentRaw = std::find_if(
        rightAttachmentData.rawNamedResourceObjects.begin(),
        rightAttachmentData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (rightAttachmentStyle == rightAttachmentData.mLeaderStyles.end()
        || rightAttachmentRaw == rightAttachmentData.rawNamedResourceObjects.end()
        || rightAttachmentStyle->rightAttachment != 0u)
        return fail("MLEADERSTYLE group-178 source identity/value is missing");
    const auto sourceRightAttachment = std::find_if(
        rightAttachmentRaw->groups.begin(), rightAttachmentRaw->groups.end(),
        [](const DRW_Variant& field) { return field.code() == 178; });
    if (sourceRightAttachment == rightAttachmentRaw->groups.end()
        || sourceRightAttachment->type() != DRW_Variant::INTEGER
        || sourceRightAttachment->i_val() != 0)
        return fail("MLEADERSTYLE source has no group-178 INTEGER witness");
    const std::size_t sourceRightAttachmentSlot = static_cast<std::size_t>(
        sourceRightAttachment - rightAttachmentRaw->groups.begin());
    const DRW_RawDxfObject originalRightAttachmentRaw = *rightAttachmentRaw;
    rightAttachmentStyle->rightAttachment = 6u;
    const auto rightAttachmentOutput = directory
        / ("root-mleaderstyle-right-attachment-output-" + encoding + ".dxf");
    const std::string rightAttachmentSentinel =
        "existing MLEADERSTYLE right-attachment output survives\n";
    const auto seedRightAttachmentSentinel = [&]() {
        std::ofstream previous(rightAttachmentOutput,
            std::ios::binary | std::ios::trunc);
        return previous && static_cast<bool>(previous << rightAttachmentSentinel);
    };
    const auto rightAttachmentSentinelSurvives = [&]() {
        std::ifstream previous(rightAttachmentOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == rightAttachmentSentinel;
    };
    if (!seedRightAttachmentSentinel())
        return fail("could not seed MLEADERSTYLE group-178 refusal");
    rightAttachmentRaw->groups[sourceRightAttachmentSlot] =
        DRW_Variant(178, 1);
    if (rightAttachmentRaw->hasRawValues && !binary)
        rightAttachmentRaw->rawValues[sourceRightAttachmentSlot] = "1";
    dx_iface rightAttachmentWriter;
    if (rightAttachmentWriter.fileExport(rightAttachmentOutput.string(),
            DRW::AC1027, binary, &rightAttachmentData, false, true)
        || !rightAttachmentSentinelSurvives())
        return fail("conflicting raw and typed MLEADERSTYLE group 178 was accepted");
    *rightAttachmentRaw = originalRightAttachmentRaw;

    rightAttachmentStyle->rightAttachment = 9u;
    if (!seedRightAttachmentSentinel()
        || rightAttachmentWriter.fileExport(rightAttachmentOutput.string(),
            DRW::AC1027, binary, &rightAttachmentData, false, true)
        || !rightAttachmentSentinelSurvives())
        return fail("out-of-range MLEADERSTYLE group-178 value was accepted");
    rightAttachmentStyle->rightAttachment = 6u;
    if (!rightAttachmentWriter.fileExport(rightAttachmentOutput.string(),
            DRW::AC1027, binary, &rightAttachmentData, false, true))
        return fail("same-adapter MLEADERSTYLE group-178 retry failed: "
            + rightAttachmentWriter.extensionGraphFailureDetail());
    dx_data rightAttachmentReadback;
    dx_iface rightAttachmentOutputReader;
    if (!rightAttachmentOutputReader.fileImport(rightAttachmentOutput.string(),
            &rightAttachmentReadback, false))
        return fail("could not read back MLEADERSTYLE group-178 output");
    const auto emittedRightAttachmentStyle = std::find_if(
        rightAttachmentReadback.mLeaderStyles.begin(),
        rightAttachmentReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (emittedRightAttachmentStyle
            == rightAttachmentReadback.mLeaderStyles.end()
        || emittedRightAttachmentStyle->rightAttachment != 6u
        || emittedRightAttachmentStyle->leftAttachment != 0u)
        return fail("MLEADERSTYLE group-178 typed readback mismatch");
    const auto emittedRightAttachmentRaw = std::find_if(
        rightAttachmentReadback.rawNamedResourceObjects.begin(),
        rightAttachmentReadback.rawNamedResourceObjects.end(),
        [handle = emittedRightAttachmentStyle->handle](
            const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == handle;
        });
    if (emittedRightAttachmentRaw
            == rightAttachmentReadback.rawNamedResourceObjects.end()
        || std::count_if(emittedRightAttachmentRaw->groups.begin(),
            emittedRightAttachmentRaw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 178
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == 6;
            }) != 1)
        return fail("MLEADERSTYLE group-178 literal output proof failed");
    const auto crossRightAttachmentOutput = directory
        / ("root-mleaderstyle-right-attachment-cross-" + encoding + ".dxf");
    dx_iface crossRightAttachmentWriter;
    dx_data crossRightAttachmentReadback;
    dx_iface crossRightAttachmentReader;
    if (!crossRightAttachmentWriter.fileExport(crossRightAttachmentOutput.string(),
            DRW::AC1027, !binary, &rightAttachmentData, false, true)
        || !crossRightAttachmentReader.fileImport(
            crossRightAttachmentOutput.string(), &crossRightAttachmentReadback,
            false))
        return fail("cross-format MLEADERSTYLE group-178 output failed");
    const auto crossRightAttachmentStyle = std::find_if(
        crossRightAttachmentReadback.mLeaderStyles.begin(),
        crossRightAttachmentReadback.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    if (crossRightAttachmentStyle
            == crossRightAttachmentReadback.mLeaderStyles.end()
        || crossRightAttachmentStyle->rightAttachment != 6u)
        return fail("cross-format MLEADERSTYLE group-178 readback mismatch");

    return verifyMLeaderStyleTextAngleAndAlignment(directory, encoding, binary);
}

bool verifyMLeaderStyleStringControls(
        const std::filesystem::path& directory,
        const std::string& encoding, bool binary) {
    const auto verifyStringField = [&](int code, const char* name,
            std::string DRW_MLeaderStyle::*member,
            const std::string& sourceValue,
            const std::string& requestedValue) {
        const auto stringSource = directory
            / (std::string("root-mleaderstyle-") + name + "-source-"
                + encoding + ".dxf");
        dx_data stringData;
        dx_iface stringReader;
        if (!generateRootMLeaderStyleControl(stringSource, binary)
            || !stringReader.fileImport(stringSource.string(), &stringData,
                false))
            return fail(std::string("could not import MLEADERSTYLE ")
                + name + " source");
        auto stringStyle = std::find_if(stringData.mLeaderStyles.begin(),
            stringData.mLeaderStyles.end(),
            [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        auto stringRaw = std::find_if(stringData.rawNamedResourceObjects.begin(),
            stringData.rawNamedResourceObjects.end(),
            [](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == 0x1Cu;
            });
        if (stringStyle == stringData.mLeaderStyles.end()
            || stringRaw == stringData.rawNamedResourceObjects.end()
            || (*stringStyle).*member != sourceValue)
            return fail(std::string("MLEADERSTYLE ") + name
                + " source value/body is missing");
        const auto sourceField = std::find_if(stringRaw->groups.begin(),
            stringRaw->groups.end(), [code](const DRW_Variant& field) {
                return field.code() == code;
            });
        if (sourceField == stringRaw->groups.end())
            return fail(std::string("MLEADERSTYLE ") + name
                + " raw group is missing");
        if (sourceField->type() != DRW_Variant::STRING
            || sourceField->content.s == nullptr
            || *sourceField->content.s != sourceValue)
            return fail(std::string("MLEADERSTYLE ") + name
                + " raw string does not match its typed source");
        if (std::count_if(stringRaw->groups.begin(), stringRaw->groups.end(),
                [code](const DRW_Variant& field) {
                    return field.code() == code;
                }) != 1)
            return fail(std::string("MLEADERSTYLE ") + name
                + " raw group is repeated");
        const std::size_t fieldSlot = static_cast<std::size_t>(
            sourceField - stringRaw->groups.begin());
        const DRW_RawDxfObject originalRaw = *stringRaw;
        (*stringStyle).*member = requestedValue;
        const auto stringOutput = directory
            / (std::string("root-mleaderstyle-") + name + "-output-"
                + encoding + ".dxf");
        const std::string sentinel = std::string(
            "existing MLEADERSTYLE ") + name + " output survives\n";
        const auto seedSentinel = [&]() {
            std::ofstream previous(stringOutput,
                std::ios::binary | std::ios::trunc);
            return previous && static_cast<bool>(previous << sentinel);
        };
        const auto sentinelSurvives = [&]() {
            std::ifstream previous(stringOutput, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(previous)),
                std::istreambuf_iterator<char>());
            return !previous.bad() && preserved == sentinel;
        };
        if (!seedSentinel())
            return fail(std::string("could not seed MLEADERSTYLE ")
                + name + " refusal");
        stringRaw->groups[fieldSlot] = DRW_Variant(
            code, UTF8STRING(requestedValue));
        if (stringRaw->hasRawValues && !binary)
            stringRaw->rawValues[fieldSlot] = requestedValue;
        dx_iface stringWriter;
        if (stringWriter.fileExport(stringOutput.string(), DRW::AC1027,
                binary, &stringData, false, true)
            || !sentinelSurvives())
            return fail(std::string("conflicting raw and typed MLEADERSTYLE ")
                + name + " was accepted");
        *stringRaw = originalRaw;

        const std::array<std::string, 5> invalidValues{{
            std::string("\xC3", 1u), "line\nbreak",
            std::string("nul\0byte", 8u), std::string("\x7F", 1u),
            std::string("\xC2\x85", 2u)
        }};
        for (const std::string& invalidValue : invalidValues) {
            (*stringStyle).*member = invalidValue;
            if (!seedSentinel()
                || stringWriter.fileExport(stringOutput.string(),
                    DRW::AC1027, binary, &stringData, false, true)
                || !sentinelSurvives())
                return fail(std::string("unsupported MLEADERSTYLE ") + name
                    + " malformed/control text was accepted");
        }
        (*stringStyle).*member = requestedValue;
        if (!stringWriter.fileExport(stringOutput.string(), DRW::AC1027,
                binary, &stringData, false, true))
            return fail(std::string("same-adapter MLEADERSTYLE ") + name
                + " retry failed: "
                + stringWriter.extensionGraphFailureDetail());

        dx_data stringReadback;
        dx_iface stringOutputReader;
        if (!stringOutputReader.fileImport(stringOutput.string(),
                &stringReadback, false))
            return fail(std::string("could not read back MLEADERSTYLE ")
                + name + " output");
        const auto emittedStyle = std::find_if(
            stringReadback.mLeaderStyles.begin(),
            stringReadback.mLeaderStyles.end(),
            [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        if (emittedStyle == stringReadback.mLeaderStyles.end()
            || (*emittedStyle).*member != requestedValue)
            return fail(std::string("MLEADERSTYLE ") + name
                + " typed readback mismatch");
        const auto emittedRaw = std::find_if(
            stringReadback.rawNamedResourceObjects.begin(),
            stringReadback.rawNamedResourceObjects.end(),
            [handle = emittedStyle->handle](
                    const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == handle;
            });
        if (emittedRaw == stringReadback.rawNamedResourceObjects.end()
            || std::count_if(emittedRaw->groups.begin(), emittedRaw->groups.end(),
                [code, &requestedValue](const DRW_Variant& field) {
                    return field.code() == code
                        && field.type() == DRW_Variant::STRING
                        && field.content.s != nullptr
                        && *field.content.s == requestedValue;
                }) != 1)
            return fail(std::string("MLEADERSTYLE ") + name
                + " exact output field proof failed");

        const auto crossOutput = directory
            / (std::string("root-mleaderstyle-") + name + "-cross-"
                + encoding + ".dxf");
        dx_iface crossWriter;
        dx_data crossReadback;
        dx_iface crossReader;
        if (!crossWriter.fileExport(crossOutput.string(), DRW::AC1027,
                !binary, &stringData, false, true)
            || !crossReader.fileImport(crossOutput.string(), &crossReadback,
                false))
            return fail(std::string("cross-format MLEADERSTYLE ") + name
                + " output failed");
        const auto crossStyle = std::find_if(crossReadback.mLeaderStyles.begin(),
            crossReadback.mLeaderStyles.end(),
            [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        return crossStyle != crossReadback.mLeaderStyles.end()
            && (*crossStyle).*member == requestedValue;
    };
    if (!verifyStringField(3, "description",
            &DRW_MLeaderStyle::description, "source-style-description",
            std::string("edited-style-") + "\xC3\xA9"
                + "-\xE2\x80\x94-" + "\xF0\x9F\xA7\xAD")
        || !verifyStringField(300, "default-text",
            &DRW_MLeaderStyle::textDefault, "source-default-text",
            std::string("edited-default-") + "\xE6\x96\x87"
                + "-" + "\xF0\x9F\x94\xA7"))
        return false;

    const auto stringCompositionSource = directory
        / ("root-mleaderstyle-string-composition-source-" + encoding + ".dxf");
    dx_data stringCompositionData;
    dx_iface stringCompositionReader;
    if (!generateRootMLeaderStyleControl(stringCompositionSource, binary)
        || !stringCompositionReader.fileImport(
            stringCompositionSource.string(), &stringCompositionData, false))
        return fail("could not import MLEADERSTYLE string-composition source");
    auto stringCompositionStyle = std::find_if(
        stringCompositionData.mLeaderStyles.begin(),
        stringCompositionData.mLeaderStyles.end(),
        [](const DRW_MLeaderStyle& candidate) {
            return candidate.name == "STANDARD";
        });
    auto stringCompositionRaw = std::find_if(
        stringCompositionData.rawNamedResourceObjects.begin(),
        stringCompositionData.rawNamedResourceObjects.end(),
        [](const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == 0x1Cu;
        });
    if (stringCompositionStyle == stringCompositionData.mLeaderStyles.end()
        || stringCompositionRaw
            == stringCompositionData.rawNamedResourceObjects.end()
        || stringCompositionStyle->description != "source-style-description"
        || stringCompositionStyle->textDefault != "source-default-text")
        return fail("MLEADERSTYLE string-composition source fields are missing");
    const auto findStringSlot = [&stringCompositionRaw](int code,
            const std::string& expected) {
        const auto found = std::find_if(stringCompositionRaw->groups.begin(),
            stringCompositionRaw->groups.end(), [code, &expected](
                    const DRW_Variant& field) {
                return field.code() == code
                    && field.type() == DRW_Variant::STRING
                    && field.content.s != nullptr
                    && *field.content.s == expected;
            });
        return found == stringCompositionRaw->groups.end()
            ? stringCompositionRaw->groups.size()
            : static_cast<std::size_t>(
                found - stringCompositionRaw->groups.begin());
    };
    const std::size_t descriptionSlot = findStringSlot(
        3, "source-style-description");
    const std::size_t defaultTextSlot = findStringSlot(
        300, "source-default-text");
    if (descriptionSlot == stringCompositionRaw->groups.size()
        || defaultTextSlot == stringCompositionRaw->groups.size()
        || descriptionSlot >= defaultTextSlot
        || std::count_if(stringCompositionRaw->groups.begin(),
            stringCompositionRaw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 3 || field.code() == 300;
            }) != 2)
        return fail("MLEADERSTYLE string-composition source spans are ambiguous");
    const DRW_RawDxfObject originalStringCompositionRaw =
        *stringCompositionRaw;
    const std::string composedDescription =
        "combined-description-\xC3\xA9-\xE2\x80\x94";
    const std::string composedDefaultText =
        "combined-default-\xE6\x96\x87-\xF0\x9F\x94\xA7";
    stringCompositionStyle->description = composedDescription;
    stringCompositionStyle->textDefault = composedDefaultText;
    const auto verifyStringComposition = [&](const std::filesystem::path& path) {
        dx_data readback;
        dx_iface readerForOutput;
        if (!readerForOutput.fileImport(path.string(), &readback, false))
            return fail("could not read back composed MLEADERSTYLE strings");
        const auto style = std::find_if(readback.mLeaderStyles.begin(),
            readback.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        if (style == readback.mLeaderStyles.end()
            || style->description != composedDescription
            || style->textDefault != composedDefaultText)
            return fail("composed MLEADERSTYLE typed strings mismatch");
        const auto raw = std::find_if(readback.rawNamedResourceObjects.begin(),
            readback.rawNamedResourceObjects.end(), [style](
                    const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == style->handle;
            });
        if (raw == readback.rawNamedResourceObjects.end())
            return fail("composed MLEADERSTYLE raw strings are missing");
        const auto description = std::find_if(raw->groups.begin(),
            raw->groups.end(), [&composedDescription](
                    const DRW_Variant& field) {
                return field.code() == 3
                    && field.type() == DRW_Variant::STRING
                    && field.content.s != nullptr
                    && *field.content.s == composedDescription;
            });
        const auto defaultText = std::find_if(raw->groups.begin(),
            raw->groups.end(), [&composedDefaultText](
                    const DRW_Variant& field) {
                return field.code() == 300
                    && field.type() == DRW_Variant::STRING
                    && field.content.s != nullptr
                    && *field.content.s == composedDefaultText;
            });
        const bool matches = description != raw->groups.end()
            && defaultText != raw->groups.end()
            && description < defaultText
            && std::count_if(raw->groups.begin(), raw->groups.end(),
                [](const DRW_Variant& field) {
                    return field.code() == 3 || field.code() == 300;
                }) == 2;
        return matches
            || fail("composed MLEADERSTYLE physical string order/values mismatch");
    };
    const auto stringCompositionOutput = directory
        / ("root-mleaderstyle-string-composition-output-" + encoding + ".dxf");
    const std::string stringCompositionSentinel =
        "existing composed MLEADERSTYLE string output survives\n";
    const auto seedStringCompositionSentinel = [&]() {
        std::ofstream previous(stringCompositionOutput,
            std::ios::binary | std::ios::trunc);
        return previous
            && static_cast<bool>(previous << stringCompositionSentinel);
    };
    const auto stringCompositionSentinelSurvives = [&]() {
        std::ifstream previous(stringCompositionOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        return !previous.bad() && preserved == stringCompositionSentinel;
    };
    dx_iface stringCompositionWriter;
    if (!stringCompositionWriter.fileExport(stringCompositionOutput.string(),
            DRW::AC1027, binary, &stringCompositionData, false, true)
        || !verifyStringComposition(stringCompositionOutput))
        return fail("composed MLEADERSTYLE string output failed: "
            + stringCompositionWriter.extensionGraphFailureDetail());

    if (!seedStringCompositionSentinel())
        return fail("could not seed composed MLEADERSTYLE string refusal");
    stringCompositionRaw->groups[defaultTextSlot] =
        DRW_Variant(300, UTF8STRING("conflicting-source-default"));
    if (stringCompositionRaw->hasRawValues && !binary)
        stringCompositionRaw->rawValues[defaultTextSlot]
            = "conflicting-source-default";
    if (stringCompositionWriter.fileExport(stringCompositionOutput.string(),
            DRW::AC1027, binary, &stringCompositionData, false, true)
        || !stringCompositionSentinelSurvives())
        return fail("conflicting MLEADERSTYLE string source was published");
    *stringCompositionRaw = originalStringCompositionRaw;
    if (!stringCompositionWriter.fileExport(stringCompositionOutput.string(),
            DRW::AC1027, binary, &stringCompositionData, false, true)
        || !verifyStringComposition(stringCompositionOutput))
        return fail("same-adapter MLEADERSTYLE string retry failed: "
            + stringCompositionWriter.extensionGraphFailureDetail());

    const auto stringCompositionCrossOutput = directory
        / ("root-mleaderstyle-string-composition-cross-" + encoding + ".dxf");
    dx_iface stringCompositionCrossWriter;
    if (!stringCompositionCrossWriter.fileExport(
            stringCompositionCrossOutput.string(), DRW::AC1027, !binary,
            &stringCompositionData, false, true)
        || !verifyStringComposition(stringCompositionCrossOutput))
        return fail("cross-format MLEADERSTYLE string composition failed: "
            + stringCompositionCrossWriter.extensionGraphFailureDetail());

    class LateStringCompositionWriter final : public dx_iface {
    public:
        bool mutate{true};
        void writeObjects() override {
            if (mutate && cData != nullptr) {
                for (DRW_MLeaderStyle& style : cData->mLeaderStyles)
                    if (style.handle == 0x1Cu) {
                        style.textDefault = "late-mutated-default";
                        break;
                    }
            }
            dx_iface::writeObjects();
        }
    } lateStringCompositionWriter;
    const auto lateStringOutput = directory
        / ("root-mleaderstyle-string-composition-late-" + encoding + ".dxf");
    const std::string lateStringSentinel =
        "existing late MLEADERSTYLE string output survives\n";
    {
        std::ofstream previous(lateStringOutput,
            std::ios::binary | std::ios::trunc);
        if (!previous || !(previous << lateStringSentinel))
            return fail("could not seed late MLEADERSTYLE string refusal");
    }
    if (lateStringCompositionWriter.fileExport(lateStringOutput.string(),
            DRW::AC1027, binary, &stringCompositionData, false, true))
        return fail("late composed MLEADERSTYLE string mutation was published");
    {
        std::ifstream previous(lateStringOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != lateStringSentinel)
            return fail("late MLEADERSTYLE string refusal replaced destination");
    }
    stringCompositionStyle->textDefault = composedDefaultText;
    lateStringCompositionWriter.mutate = false;
    if (!lateStringCompositionWriter.fileExport(lateStringOutput.string(),
            DRW::AC1027, binary, &stringCompositionData, false, true)
        || !verifyStringComposition(lateStringOutput))
        return fail("late MLEADERSTYLE string same-adapter retry failed: "
            + lateStringCompositionWriter.extensionGraphFailureDetail());

    return true;
}

bool rootMLeaderStyleEnumBooleanStringControls(
        const std::filesystem::path& directory,
        const std::string& encoding, bool binary) {
    const auto verifyControlEnum = [&](int code, const char* name,
            std::uint16_t DRW_MLeaderStyle::*member,
            std::uint16_t sourceValue, std::uint16_t requestedValue,
            std::array<std::uint16_t, 2> invalidValues) {
        const auto enumSource = directory
            / (std::string("root-mleaderstyle-") + name + "-source-"
                + encoding + ".dxf");
        dx_data enumData;
        dx_iface enumReader;
        if (!generateRootMLeaderStyleControl(enumSource, binary)
            || !enumReader.fileImport(enumSource.string(), &enumData, false))
            return fail(std::string("could not import MLEADERSTYLE ")
                + name + " source");
        auto enumStyle = std::find_if(enumData.mLeaderStyles.begin(),
            enumData.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        auto enumRaw = std::find_if(enumData.rawNamedResourceObjects.begin(),
            enumData.rawNamedResourceObjects.end(),
            [](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == 0x1Cu;
            });
        if (enumStyle == enumData.mLeaderStyles.end()
            || enumRaw == enumData.rawNamedResourceObjects.end()
            || (*enumStyle).*member != sourceValue)
            return fail(std::string("MLEADERSTYLE ") + name
                + " typed source value mismatch");
        const auto sourceField = std::find_if(enumRaw->groups.begin(),
            enumRaw->groups.end(), [code](const DRW_Variant& field) {
                return field.code() == code;
            });
        if (sourceField == enumRaw->groups.end()
            || sourceField->type() != DRW_Variant::INTEGER
            || sourceField->i_val() != sourceValue
            || std::count_if(enumRaw->groups.begin(), enumRaw->groups.end(),
                [code](const DRW_Variant& field) {
                    return field.code() == code;
                }) != 1)
            return fail(std::string("MLEADERSTYLE ") + name
                + " source has no unique INTEGER field");
        const std::size_t fieldSlot = static_cast<std::size_t>(
            sourceField - enumRaw->groups.begin());
        const DRW_RawDxfObject originalRaw = *enumRaw;
        const DRW_MLeaderStyle originalStyle = *enumStyle;
        (*enumStyle).*member = requestedValue;
        const auto enumOutput = directory
            / (std::string("root-mleaderstyle-") + name + "-output-"
                + encoding + ".dxf");
        const std::string sentinel = std::string("existing MLEADERSTYLE ")
            + name + " output survives\n";
        const auto seedSentinel = [&]() {
            std::ofstream previous(enumOutput,
                std::ios::binary | std::ios::trunc);
            return previous && static_cast<bool>(previous << sentinel);
        };
        const auto sentinelSurvives = [&]() {
            std::ifstream previous(enumOutput, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(previous)),
                std::istreambuf_iterator<char>());
            return !previous.bad() && preserved == sentinel;
        };
        if (!seedSentinel())
            return fail(std::string("could not seed MLEADERSTYLE ")
                + name + " refusal");
        const std::uint16_t conflictingRawValue = sourceValue == 0u ? 1u : 0u;
        enumRaw->groups[fieldSlot] = DRW_Variant(code, conflictingRawValue);
        if (enumRaw->hasRawValues && !binary)
            enumRaw->rawValues[fieldSlot] = std::to_string(conflictingRawValue);
        dx_iface enumWriter;
        if (enumWriter.fileExport(enumOutput.string(), DRW::AC1027, binary,
                &enumData, false, true)
            || !sentinelSurvives())
            return fail(std::string("conflicting raw and typed MLEADERSTYLE ")
                + name + " edit was accepted");
        *enumRaw = originalRaw;

        for (const std::uint16_t invalidValue : invalidValues) {
            (*enumStyle).*member = invalidValue;
            if (!seedSentinel()
                || enumWriter.fileExport(enumOutput.string(), DRW::AC1027,
                    binary, &enumData, false, true)
                || !sentinelSurvives())
                return fail(std::string("out-of-range MLEADERSTYLE ")
                    + name + " value was accepted");
        }
        (*enumStyle).*member = requestedValue;
        if (!enumWriter.fileExport(enumOutput.string(), DRW::AC1027, binary,
                &enumData, false, true))
            return fail(std::string("same-adapter MLEADERSTYLE ") + name
                + " retry failed: " + enumWriter.extensionGraphFailureDetail());

        dx_data enumReadback;
        dx_iface enumOutputReader;
        if (!enumOutputReader.fileImport(enumOutput.string(), &enumReadback,
                false))
            return fail(std::string("could not read back MLEADERSTYLE ")
                + name + " output");
        const auto emittedStyle = std::find_if(enumReadback.mLeaderStyles.begin(),
            enumReadback.mLeaderStyles.end(),
            [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        if (emittedStyle == enumReadback.mLeaderStyles.end()
            || (*emittedStyle).*member != requestedValue)
            return fail(std::string("MLEADERSTYLE ") + name
                + " typed output/readback mismatch");
        const auto emittedRaw = std::find_if(
            enumReadback.rawNamedResourceObjects.begin(),
            enumReadback.rawNamedResourceObjects.end(),
            [handle = emittedStyle->handle](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == handle;
            });
        if (emittedRaw == enumReadback.rawNamedResourceObjects.end()
            || std::count_if(emittedRaw->groups.begin(), emittedRaw->groups.end(),
                [code, requestedValue](const DRW_Variant& field) {
                    return field.code() == code
                        && field.type() == DRW_Variant::INTEGER
                        && field.i_val() == requestedValue;
                }) != 1)
            return fail(std::string("MLEADERSTYLE ") + name
                + " exact output field proof failed");
        const auto crossOutput = directory
            / (std::string("root-mleaderstyle-") + name + "-cross-"
                + encoding + ".dxf");
        dx_iface crossWriter;
        dx_data crossReadback;
        dx_iface crossReader;
        if (!crossWriter.fileExport(crossOutput.string(), DRW::AC1027, !binary,
                &enumData, false, true)
            || !crossReader.fileImport(crossOutput.string(), &crossReadback,
                false))
            return fail(std::string("cross-format MLEADERSTYLE ") + name
                + " output failed");
        const auto crossStyle = std::find_if(crossReadback.mLeaderStyles.begin(),
            crossReadback.mLeaderStyles.end(),
            [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        return crossStyle != crossReadback.mLeaderStyles.end()
            && (*crossStyle).*member == requestedValue;
    };
    if (!verifyControlEnum(170, "content-type",
            &DRW_MLeaderStyle::contentType, 0u, 3u, {{4u, 65535u}})
        || !verifyControlEnum(171, "draw-mleader-order",
            &DRW_MLeaderStyle::drawMLeaderOrder, 0u, 1u, {{2u, 65535u}})
        || !verifyControlEnum(172, "draw-leader-order",
            &DRW_MLeaderStyle::drawLeaderOrder, 0u, 1u, {{2u, 65535u}})
        || !verifyControlEnum(173, "leader-type",
            &DRW_MLeaderStyle::leaderType, 1u, 2u, {{3u, 65535u}})
        || !verifyControlEnum(177, "block-connection",
            &DRW_MLeaderStyle::blockConnectionType, 0u, 1u, {{2u, 65535u}})
        || !verifyControlEnum(271, "attachment-direction",
            &DRW_MLeaderStyle::attachmentDirection, 0u, 1u,
            {{2u, 65535u}})
        || !verifyControlEnum(272, "bottom-attachment",
            &DRW_MLeaderStyle::bottomAttachment, 9u, 10u, {{8u, 11u}})
        || !verifyControlEnum(273, "top-attachment",
            &DRW_MLeaderStyle::topAttachment, 9u, 10u, {{8u, 11u}}))
        return false;

    const auto verifyBooleanField = [&](int code, const char* name,
            bool DRW_MLeaderStyle::*member) {
        const auto boolSource = directory
            / (std::string("root-mleaderstyle-") + name + "-source-"
                + encoding + ".dxf");
        dx_data boolData;
        dx_iface boolReader;
        if (!generateRootMLeaderStyleControl(boolSource, binary)
            || !boolReader.fileImport(boolSource.string(), &boolData, false))
            return fail(std::string("could not import MLEADERSTYLE ")
                + name + " source");
        auto boolStyle = std::find_if(boolData.mLeaderStyles.begin(),
            boolData.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        auto boolRaw = std::find_if(boolData.rawNamedResourceObjects.begin(),
            boolData.rawNamedResourceObjects.end(),
            [](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == 0x1Cu;
            });
        if (boolStyle == boolData.mLeaderStyles.end()
            || boolRaw == boolData.rawNamedResourceObjects.end())
            return fail(std::string("MLEADERSTYLE ") + name
                + " typed source or raw body is missing");
        const bool sourceValue = (*boolStyle).*member;
        const bool requestedValue = !sourceValue;
        const auto sourceField = std::find_if(boolRaw->groups.begin(),
            boolRaw->groups.end(), [code](const DRW_Variant& field) {
                return field.code() == code;
            });
        if (sourceField == boolRaw->groups.end()
            || sourceField->type() != DRW_Variant::INTEGER
            || sourceField->i_val() != static_cast<int>(sourceValue)
            || std::count_if(boolRaw->groups.begin(), boolRaw->groups.end(),
                [code](const DRW_Variant& field) {
                    return field.code() == code;
                }) != 1)
            return fail(std::string("MLEADERSTYLE ") + name
                + " source has no unique Boolean-coded INTEGER field");
        const std::size_t fieldSlot = static_cast<std::size_t>(
            sourceField - boolRaw->groups.begin());
        const DRW_RawDxfObject originalRaw = *boolRaw;
        (*boolStyle).*member = requestedValue;
        const auto boolOutput = directory
            / (std::string("root-mleaderstyle-") + name + "-output-"
                + encoding + ".dxf");
        const std::string sentinel = std::string("existing MLEADERSTYLE ")
            + name + " output survives\n";
        const auto seedSentinel = [&]() {
            std::ofstream previous(boolOutput,
                std::ios::binary | std::ios::trunc);
            return previous && static_cast<bool>(previous << sentinel);
        };
        const auto sentinelSurvives = [&]() {
            std::ifstream previous(boolOutput, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(previous)),
                std::istreambuf_iterator<char>());
            return !previous.bad() && preserved == sentinel;
        };
        if (!seedSentinel())
            return fail(std::string("could not seed MLEADERSTYLE ")
                + name + " refusal");
        boolRaw->groups[fieldSlot] = DRW_Variant(code,
            static_cast<std::int32_t>(requestedValue));
        if (boolRaw->hasRawValues && !binary)
            boolRaw->rawValues[fieldSlot] = requestedValue ? "1" : "0";
        dx_iface boolWriter;
        if (boolWriter.fileExport(boolOutput.string(), DRW::AC1027, binary,
                &boolData, false, true)
            || !sentinelSurvives())
            return fail(std::string("conflicting raw and typed MLEADERSTYLE ")
                + name + " edit was accepted");
        *boolRaw = originalRaw;
        if (!boolWriter.fileExport(boolOutput.string(), DRW::AC1027, binary,
                &boolData, false, true))
            return fail(std::string("same-adapter MLEADERSTYLE ") + name
                + " retry failed: "
                + boolWriter.extensionGraphFailureDetail());

        dx_data boolReadback;
        dx_iface boolOutputReader;
        if (!boolOutputReader.fileImport(boolOutput.string(), &boolReadback,
                false))
            return fail(std::string("could not read back MLEADERSTYLE ")
                + name + " output");
        const auto emittedStyle = std::find_if(boolReadback.mLeaderStyles.begin(),
            boolReadback.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        if (emittedStyle == boolReadback.mLeaderStyles.end()
            || (*emittedStyle).*member != requestedValue)
            return fail(std::string("MLEADERSTYLE ") + name
                + " typed output/readback mismatch");
        const auto emittedRaw = std::find_if(
            boolReadback.rawNamedResourceObjects.begin(),
            boolReadback.rawNamedResourceObjects.end(),
            [handle = emittedStyle->handle](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == handle;
            });
        if (emittedRaw == boolReadback.rawNamedResourceObjects.end()
            || std::count_if(emittedRaw->groups.begin(), emittedRaw->groups.end(),
                [code, requestedValue](const DRW_Variant& field) {
                    return field.code() == code
                        && field.type() == DRW_Variant::INTEGER
                        && field.i_val() == static_cast<int>(requestedValue);
                }) != 1)
            return fail(std::string("MLEADERSTYLE ") + name
                + " exact Boolean output field proof failed");

        const auto crossOutput = directory
            / (std::string("root-mleaderstyle-") + name + "-cross-"
                + encoding + ".dxf");
        dx_iface crossWriter;
        dx_data crossReadback;
        dx_iface crossReader;
        if (!crossWriter.fileExport(crossOutput.string(), DRW::AC1027, !binary,
                &boolData, false, true)
            || !crossReader.fileImport(crossOutput.string(), &crossReadback,
                false))
            return fail(std::string("cross-format MLEADERSTYLE ") + name
                + " output failed");
        const auto crossStyle = std::find_if(crossReadback.mLeaderStyles.begin(),
            crossReadback.mLeaderStyles.end(), [](const DRW_MLeaderStyle& candidate) {
                return candidate.name == "STANDARD";
            });
        return crossStyle != crossReadback.mLeaderStyles.end()
            && (*crossStyle).*member == requestedValue;
    };
    if (!verifyBooleanField(290, "landing-enabled",
            &DRW_MLeaderStyle::landingEnabled)
        || !verifyBooleanField(291, "auto-include-landing",
            &DRW_MLeaderStyle::autoIncludeLanding)
        || !verifyBooleanField(292, "text-frame-enabled",
            &DRW_MLeaderStyle::textFrameEnabled)
        || !verifyBooleanField(293, "block-scale-enabled",
            &DRW_MLeaderStyle::blockScaleEnabled)
        || !verifyBooleanField(294, "block-rotation-enabled",
            &DRW_MLeaderStyle::blockRotationEnabled)
        || !verifyBooleanField(295, "property-changed",
            &DRW_MLeaderStyle::propertyChanged)
        || !verifyBooleanField(296, "annotative",
            &DRW_MLeaderStyle::isAnnotative)
        || !verifyBooleanField(297, "always-align-text-left",
            &DRW_MLeaderStyle::alwaysAlignTextLeft)
        || !verifyBooleanField(298, "text-extended",
            &DRW_MLeaderStyle::textExtended))
        return false;

    return verifyMLeaderStyleStringControls(directory, encoding, binary);
}

bool rootMLeaderStyleWriterClosure(const std::filesystem::path& directory,
                                   bool binary) {
    const std::string encoding = binary ? "bin" : "ascii";
    if (!rootMLeaderStyleGraphAndAdmissionControls(directory, binary))
        return false;
    if (!rootMLeaderStyleTextHeightAndGapControls(
            directory, encoding, binary))
        return false;
    if (!rootMLeaderStyleDoubleAndLineWeightControls(
            directory, encoding, binary)
        || !rootMLeaderStyleColorControls(directory, encoding, binary)
        || !rootMLeaderStyleAttachmentControls(directory, encoding, binary)
        || !rootMLeaderStyleEnumBooleanStringControls(
            directory, encoding, binary))
        return false;
    return true;
}

bool namedResourceImportEvidence(const std::filesystem::path& directory,
                                 const std::string& dwgFixture) {
    if (!classInstanceCountFieldIsWritten(DRW::AC1015, false)
        || !classInstanceCountFieldIsWritten(DRW::AC1018, true))
        return fail("CLASS group-91 instance count version boundary is incorrect");
    std::filesystem::create_directories(directory);
    for (const bool binary : {false, true}) {
        if (!rootDictionaryVarWriterClosure(directory, binary))
            return false;
        if (!rootScaleWriterClosure(directory, binary))
            return false;
        if (!rootMLineStyleWriterClosure(directory, binary))
            return false;
        if (!rootMLeaderStyleWriterClosure(directory, binary))
            return false;
        const auto path = directory / (binary ? "named-resource-import-bin.dxf"
                                              : "named-resource-import-ascii.dxf");
        if (!generateNamedResourceImportControl(path, binary))
            return false;

        dx_data imported;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &imported, false)
            || !imported.hasSingleSuccessfulNamedResourceImport()
            || imported.namedResourceImport.generation != 1
            || imported.namedResourceImport.sourceFormat != dx_source_format::DXF
            || imported.namedResourceImport.sourceVersion != DRW::AC1027
            || imported.scales.size() != 1u
            || imported.dictionaryVars.size() != 1u
            || imported.mLineStyles.size() != 1u
            || imported.mLeaderStyles.size() != 1u
            || imported.rawNamedResourceObjects.size() != 4u
            || imported.namedResourceImport.scaleRange.begin != 0u
            || imported.namedResourceImport.scaleRange.end != 1u
            || imported.namedResourceImport.dictionaryVarRange.begin != 0u
            || imported.namedResourceImport.dictionaryVarRange.end != 1u
            || imported.namedResourceImport.mLineStyleRange.begin != 0u
            || imported.namedResourceImport.mLineStyleRange.end != 1u
            || imported.namedResourceImport.mLeaderStyleRange.begin != 0u
            || imported.namedResourceImport.mLeaderStyleRange.end != 1u
            || imported.namedResourceImport.rawRange.begin != 0u
            || imported.namedResourceImport.rawRange.end != 4u)
            return fail("single-import typed/raw named-resource ranges did not close");

        imported.rawNamedResourceObjects.front().parentHandle++;
        if (imported.hasSingleSuccessfulNamedResourceImport())
            return fail("named-resource carrier with a mismatched owner was admitted");

        dx_data missingRaw;
        if (!reader.fileImport(path.string(), &missingRaw, false)
            || !missingRaw.hasSingleSuccessfulNamedResourceImport())
            return fail("fresh named-resource provenance retry was not admitted");
        missingRaw.rawNamedResourceObjects.pop_back();
        if (missingRaw.hasSingleSuccessfulNamedResourceImport())
            return fail("named-resource set missing a raw carrier was admitted");

        dx_data wrongFamily;
        if (!reader.fileImport(path.string(), &wrongFamily, false))
            return fail("could not create wrong-family named-resource control");
        wrongFamily.rawNamedResourceObjects.front().name = "UNRELATED_OBJECT";
        if (wrongFamily.hasSingleSuccessfulNamedResourceImport())
            return fail("named-resource carrier joined through a wrong family");

        dx_data duplicateRaw;
        if (!reader.fileImport(path.string(), &duplicateRaw, false))
            return fail("could not create duplicate named-resource control");
        duplicateRaw.rawNamedResourceObjects.push_back(
            duplicateRaw.rawNamedResourceObjects.front());
        if (duplicateRaw.hasSingleSuccessfulNamedResourceImport())
            return fail("duplicate named-resource raw carrier was admitted");

        dx_data reused;
        if (!reader.fileImport(path.string(), &reused, false)
            || !reader.fileImport(path.string(), &reused, false)
            || reused.hasSingleSuccessfulNamedResourceImport()
            || reused.namedResourceImport.generation != 2)
            return fail("reused named-resource container mixed import generations");

        const std::size_t rawCountBeforeFailure = reused.rawNamedResourceObjects.size();
        const auto badPath = directory / (binary ? "bad-named-resource-bin.dxf"
                                                 : "bad-named-resource-ascii.dxf");
        { std::ofstream invalid(badPath); invalid << "not a DXF drawing\n"; }
        if (reader.fileImport(badPath.string(), &reused, false)
            || reused.hasSingleSuccessfulNamedResourceImport()
            || reused.sourceVersion != DRW::UNKNOWNV
            || reused.rawNamedResourceObjects.size() != rawCountBeforeFailure)
            return fail("failed named-resource retry retained stale provenance or erased carriers");
    }

    dx_data authored;
    DRW_Scale scale;
    scale.handle = 0x11u;
    scale.parentHandle = 0x10u;
    authored.scales.push_back(scale);
    if (authored.hasSingleSuccessfulNamedResourceImport())
        return fail("authored named-resource data incorrectly gained import provenance");

    if (!dwgFixture.empty()) {
        dx_data dwgImported;
        dx_iface dwgReader;
        if (!dwgReader.fileImport(dwgFixture, &dwgImported, false)
            || !dwgImported.hasSingleSuccessfulNamedResourceImport()
            || dwgImported.sourceFormat != dx_source_format::DWG
            || dwgImported.rawNamedResourceObjects.size() != 0u
            || dwgImported.scales.empty() || dwgImported.dictionaryVars.empty()
            || dwgImported.mLineStyles.empty() || dwgImported.mLeaderStyles.empty())
            return fail("existing DWG fixture did not retain one typed-only named-resource generation");

        if (dwgImported.layouts.empty())
            return fail("existing DWG fixture did not retain its LAYOUT records");
        for (const DRW_Layout& layout : dwgImported.layouts) {
            const auto record = std::find_if(
                dwgImported.blockRecords.begin(), dwgImported.blockRecords.end(),
                [&layout](const DRW_Block_Record& candidate) {
                    return candidate.handle
                        == layout.paperSpaceBlockRecordHandle.ref;
                });
            if (layout.paperSpaceBlockRecordHandle.ref == 0
                || record == dwgImported.blockRecords.end()
                || record->layoutHandle != layout.handle
                || record->name.empty())
                return fail("DWG LAYOUT callback graph did not retain its BLOCK_RECORD target");
        }

        if (!dwgImported.hasCompleteAc1032VisualStyleSourceProfile())
            return fail("existing AC1032 styles did not satisfy the structural 58/8 source-capture profile");

        DRW_VisualStyle& profile = dwgImported.visualStyles.front();
        const DRW_VisualStyle originalProfile = profile;
        const auto rejectsMutation = [&dwgImported, &profile,
                                      &originalProfile](auto mutate) {
            profile = originalProfile;
            mutate(profile);
            const bool rejected =
                !dwgImported.hasCompleteAc1032VisualStyleSourceProfile();
            profile = originalProfile;
            return rejected;
        };
        if (!rejectsMutation([](DRW_VisualStyle& style) {
                style.m_bodyDecoded = false;
            })
            || !rejectsMutation([](DRW_VisualStyle& style) {
                style.m_body.m_encoding.companionCount = 57u;
            })
            || !rejectsMutation([](DRW_VisualStyle& style) {
                style.m_body.hasR2013bExpansion = false;
            })
            || !rejectsMutation([](DRW_VisualStyle& style) {
                style.m_body.m_encoding.colorCount = 7u;
            })
            || !rejectsMutation([](DRW_VisualStyle& style) {
                style.m_body.m_encoding.colors[0].present = false;
            })
            || !rejectsMutation([](DRW_VisualStyle& style) {
                style.m_body.m_encoding.colors[0].modern = false;
            })
            || !rejectsMutation([](DRW_VisualStyle& style) {
                style.m_body.m_encoding.sourceIsolines =
                    DRW_VisualStyleBody::kMaxEdgeIsolines + 1;
                style.m_body.edgeIsolines =
                    DRW_VisualStyleBody::kMaxEdgeIsolines;
            }))
            return fail("incomplete or clamped VisualStyle body passed the structural profile gate");

        profile.m_body.m_encoding.colors[0].rawRgb = 0xFF123456u;
        const bool opaqueColorMethodRemainsStructurallyCaptured =
            dwgImported.hasCompleteAc1032VisualStyleSourceProfile();
        profile = originalProfile;
        if (!opaqueColorMethodRemainsStructurallyCaptured
            || !dwgImported.hasCompleteAc1032VisualStyleSourceProfile())
            return fail("source completeness was conflated with an unqualified CMC output policy");
    }
    return true;
}

bool mleaderStyleDoubleCompositionTransaction(
        const std::filesystem::path& directory) {
    const std::array<std::pair<int, double>, 13> requested{{
        {40, 0.35}, {41, 0.65}, {42, 0.85}, {43, 1.15}, {44, 1.35},
        {45, 1.65}, {46, 1.85}, {47, 1.1}, {49, 1.2}, {140, 1.3},
        {141, 0.225}, {142, 1.4}, {143, 0.475}
    }};
    const auto setValue = [](DRW_MLeaderStyle& style, int code, double value) {
        switch (code) {
        case 40: style.firstSegmentAngle = value; break;
        case 41: style.secondSegmentAngle = value; break;
        case 42: style.landingGap = value; break;
        case 43: style.landingDistance = value; break;
        case 44: style.arrowHeadSize = value; break;
        case 45: style.textHeight = value; break;
        case 46: style.alignSpace = value; break;
        case 47: style.blockScale.x = value; break;
        case 49: style.blockScale.y = value; break;
        case 140: style.blockScale.z = value; break;
        case 141: style.blockRotation = value; break;
        case 142: style.scaleFactor = value; break;
        case 143: style.breakSize = value; break;
        default: break;
        }
    };
    const auto getValue = [](const DRW_MLeaderStyle& style, int code) {
        switch (code) {
        case 40: return style.firstSegmentAngle;
        case 41: return style.secondSegmentAngle;
        case 42: return style.landingGap;
        case 43: return style.landingDistance;
        case 44: return style.arrowHeadSize;
        case 45: return style.textHeight;
        case 46: return style.alignSpace;
        case 47: return style.blockScale.x;
        case 49: return style.blockScale.y;
        case 140: return style.blockScale.z;
        case 141: return style.blockRotation;
        case 142: return style.scaleFactor;
        case 143: return style.breakSize;
        default: return std::numeric_limits<double>::quiet_NaN();
        }
    };
    const auto findStyle = [](dx_data& data) -> DRW_MLeaderStyle* {
        const auto found = std::find_if(data.mLeaderStyles.begin(),
            data.mLeaderStyles.end(), [](const DRW_MLeaderStyle& style) {
                return style.name == "STANDARD";
            });
        return found == data.mLeaderStyles.end() ? nullptr : &*found;
    };
    const auto verifyOutput = [&](const std::filesystem::path& path,
                                  std::int32_t expectedMaxLeaderPoints,
                                  std::int32_t expectedLeaderLineWeight) {
        dx_data readback;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &readback, false))
            return fail("could not read back composed MLEADERSTYLE output");
        DRW_MLeaderStyle* style = findStyle(readback);
        if (style == nullptr)
            return fail("composed MLEADERSTYLE is missing after readback");
        const auto raw = std::find_if(
            readback.rawNamedResourceObjects.begin(),
            readback.rawNamedResourceObjects.end(),
            [style](const DRW_RawDxfObject& object) {
                return object.name == "MLEADERSTYLE"
                    && object.handle == style->handle;
            });
        if (raw == readback.rawNamedResourceObjects.end())
            return fail("composed MLEADERSTYLE raw output is missing");
        if (style->maxLeaderPoints != expectedMaxLeaderPoints
            || std::count_if(raw->groups.begin(), raw->groups.end(),
                [expectedMaxLeaderPoints](const DRW_Variant& candidate) {
                    return candidate.code() == 90
                        && candidate.type() == DRW_Variant::INTEGER
                        && candidate.i_val() == expectedMaxLeaderPoints;
                }) != 1)
            return fail("composed MLEADERSTYLE group-90 output/readback mismatch");
        if (style->leaderLineWeight != expectedLeaderLineWeight
            || std::count_if(raw->groups.begin(), raw->groups.end(),
                [expectedLeaderLineWeight](const DRW_Variant& candidate) {
                    return candidate.code() == 92
                        && candidate.type() == DRW_Variant::INTEGER
                        && candidate.i_val() == expectedLeaderLineWeight;
                }) != 1)
            return fail("composed MLEADERSTYLE group-92 output/readback mismatch");
        for (const auto& field : requested) {
            if (getValue(*style, field.first) != field.second
                || std::count_if(raw->groups.begin(), raw->groups.end(),
                    [&field](const DRW_Variant& candidate) {
                        return candidate.code() == field.first
                            && candidate.type() == DRW_Variant::DOUBLE
                            && candidate.d_val() == field.second;
                    }) != 1)
                return fail("composed MLEADERSTYLE field/readback mismatch at group "
                    + std::to_string(field.first));
        }
        const bool retainedOpaque = std::any_of(
            raw->groups.begin(), raw->groups.end(),
            [](const DRW_Variant& field) {
                return field.code() == 302
                    && field.type() == DRW_Variant::STRING
                    && field.c_str() != nullptr
                    && std::string(field.c_str())
                        == "preserve-mleader-opaque-tag";
            });
        return retainedOpaque
            || fail("composed MLEADERSTYLE did not retain its opaque group");
    };

    bool exercisedLateRollback = false;
    for (const bool sourceBinary : {false, true}) {
        for (const bool outputBinary : {false, true}) {
            const std::string sourceEncoding = sourceBinary ? "bin" : "ascii";
            const std::string outputEncoding = outputBinary ? "bin" : "ascii";
            const auto source = directory
                / ("mleaderstyle-double-composition-source-"
                    + sourceEncoding + ".dxf");
            if (!generateRootMLeaderStyleControl(source, sourceBinary, true,
                    0, false, false, 0.0, 0.0, true, 25))
                return fail("could not author composed MLEADERSTYLE source");
            dx_data data;
            dx_iface reader;
            if (!reader.fileImport(source.string(), &data, false)
                || data.mLeaderStyles.size() != 1u)
                return fail("could not import composed MLEADERSTYLE source");
            DRW_MLeaderStyle* style = findStyle(data);
            auto raw = std::find_if(data.rawNamedResourceObjects.begin(),
                data.rawNamedResourceObjects.end(),
                [](const DRW_RawDxfObject& object) {
                    return object.name == "MLEADERSTYLE"
                        && object.handle == 0x1Cu;
                });
            if (style == nullptr || style->handle != 0x1Cu
                || raw == data.rawNamedResourceObjects.end())
                return fail("composed MLEADERSTYLE source identity is missing");
            const auto sourceMaxLeaderPoints = std::find_if(
                raw->groups.begin(), raw->groups.end(),
                [](const DRW_Variant& candidate) {
                    return candidate.code() == 90;
                });
            if (style->maxLeaderPoints != 0
                || sourceMaxLeaderPoints == raw->groups.end()
                || sourceMaxLeaderPoints->type() != DRW_Variant::INTEGER
                || sourceMaxLeaderPoints->i_val() != 0
                || std::count_if(raw->groups.begin(), raw->groups.end(),
                    [](const DRW_Variant& candidate) {
                        return candidate.code() == 90;
                    }) != 1)
                return fail("authored MLEADERSTYLE source lacks unique group-90 INT32");
            const auto sourceLeaderLineWeight = std::find_if(
                raw->groups.begin(), raw->groups.end(),
                [](const DRW_Variant& candidate) {
                    return candidate.code() == 92;
                });
            if (style->leaderLineWeight != 25
                || sourceLeaderLineWeight == raw->groups.end()
                || sourceLeaderLineWeight->type() != DRW_Variant::INTEGER
                || sourceLeaderLineWeight->i_val() != 25
                || std::count_if(raw->groups.begin(), raw->groups.end(),
                    [](const DRW_Variant& candidate) {
                        return candidate.code() == 92;
                    }) != 1)
                return fail("authored MLEADERSTYLE source lacks unique group-92 INT32");
            for (const auto& field : requested) {
                const auto sourceField = std::find_if(raw->groups.begin(),
                    raw->groups.end(), [&field](const DRW_Variant& candidate) {
                        return candidate.code() == field.first;
                    });
                if (sourceField == raw->groups.end()
                    || sourceField->type() != DRW_Variant::DOUBLE
                    || std::count_if(raw->groups.begin(), raw->groups.end(),
                        [&field](const DRW_Variant& candidate) {
                            return candidate.code() == field.first;
                        }) != 1)
                    return fail("authored MLEADERSTYLE source lacks unique group "
                        + std::to_string(field.first));
                setValue(*style, field.first, field.second);
            }

            const DRW_RawDxfObject baselineRaw = *raw;
            const auto output = directory
                / ("mleaderstyle-double-composition-output-"
                    + sourceEncoding + "-" + outputEncoding + ".dxf");
            const std::string sentinel =
                "existing composed MLEADERSTYLE output survives\n";
            const auto seedSentinel = [&]() {
                std::ofstream previous(output,
                    std::ios::binary | std::ios::trunc);
                return previous && static_cast<bool>(previous << sentinel);
            };
            const auto sentinelSurvives = [&]() {
                std::ifstream previous(output, std::ios::binary);
                const std::string contents(
                    (std::istreambuf_iterator<char>(previous)),
                    std::istreambuf_iterator<char>());
                return !previous.bad() && contents == sentinel;
            };
            if (!seedSentinel())
                return fail("could not seed composed MLEADERSTYLE refusal");
            const auto conflict = std::find_if(raw->groups.begin(),
                raw->groups.end(), [](const DRW_Variant& candidate) {
                    return candidate.code() == 45;
                });
            if (conflict == raw->groups.end())
                return fail("MLEADERSTYLE conflict control lacks group 45");
            const std::size_t conflictSlot = static_cast<std::size_t>(
                conflict - raw->groups.begin());
            raw->groups[conflictSlot] = DRW_Variant(45, 99.25);
            if (raw->hasRawValues && !sourceBinary)
                raw->rawValues[conflictSlot] = "99.25";
            dx_iface writer;
            if (writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true)
                || !sentinelSurvives())
                return fail("conflicting composed MLEADERSTYLE source was published");
            *raw = baselineRaw;
            if (!writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true)
                || !verifyOutput(output, 0, 25))
                return fail("composed MLEADERSTYLE DOUBLE retry failed: "
                    + writer.extensionGraphFailureDetail());

            style->maxLeaderPoints = 5;
            if (!writer.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !verifyOutput(output, 5, 25))
                return fail("composed MLEADERSTYLE DOUBLE/group-90 edit failed: "
                    + writer.extensionGraphFailureDetail());

            style->leaderColor = 7;
            if (!seedSentinel()
                || writer.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !sentinelSurvives())
                return fail("unqualified mixed DOUBLE/group-90/ACI MLEADERSTYLE edits were accepted");
            style->leaderColor = 0;
            if (!writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true)
                || !verifyOutput(output, 5, 25))
                return fail("composed MLEADERSTYLE same-adapter mixed retry failed: "
                    + writer.extensionGraphFailureDetail());

            style->maxLeaderPoints = 0;
            style->leaderLineWeight = 50;
            if (!writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true)
                || !verifyOutput(output, 0, 50))
                return fail("composed MLEADERSTYLE DOUBLE/group-92 edit failed: "
                    + writer.extensionGraphFailureDetail());

            style->maxLeaderPoints = 5;
            if (!writer.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !verifyOutput(output, 5, 50))
                return fail("simultaneous MLEADERSTYLE group-90/group-92 composition failed: "
                    + writer.extensionGraphFailureDetail());

            const auto conflictingLineWeight = std::find_if(
                raw->groups.begin(), raw->groups.end(),
                [](const DRW_Variant& candidate) {
                    return candidate.code() == 92;
                });
            if (conflictingLineWeight == raw->groups.end())
                return fail("composed MLEADERSTYLE source lost group 92");
            const std::size_t conflictingLineWeightSlot =
                static_cast<std::size_t>(
                    conflictingLineWeight - raw->groups.begin());
            if (!seedSentinel())
                return fail("could not seed mixed-scalar MLEADERSTYLE refusal");
            raw->groups[conflictingLineWeightSlot] = DRW_Variant(92, 26);
            if (raw->hasRawValues && !sourceBinary)
                raw->rawValues[conflictingLineWeightSlot] = "26";
            if (writer.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !sentinelSurvives())
                return fail("conflicting group-92 mixed-scalar source was published");
            *raw = baselineRaw;
            if (!writer.fileExport(output.string(), DRW::AC1027,
                    outputBinary, &data, false, true)
                || !verifyOutput(output, 5, 50))
                return fail("same-adapter mixed-scalar MLEADERSTYLE retry failed: "
                    + writer.extensionGraphFailureDetail());

            style->maxLeaderPoints = 0;
            if (!writer.fileExport(output.string(), DRW::AC1027, outputBinary,
                    &data, false, true)
                || !verifyOutput(output, 0, 50))
                return fail("composed MLEADERSTYLE group-92 same-adapter retry failed: "
                    + writer.extensionGraphFailureDetail());

            if (!exercisedLateRollback) {
                style->maxLeaderPoints = 5;
                style->leaderLineWeight = 25;
                const auto lateOutput = directory
                    / ("mleaderstyle-double-composition-late-output-"
                        + outputEncoding + ".dxf");
                const std::string lateSentinel =
                    "existing late composed MLEADERSTYLE output survives\n";
                {
                    std::ofstream previous(lateOutput,
                        std::ios::binary | std::ios::trunc);
                    if (!previous || !(previous << lateSentinel))
                        return fail("could not seed late composition refusal");
                }
                class LateMutationWriter final : public dx_iface {
                public:
                    bool mutate{true};
                    void writeObjects() override {
                        if (mutate && cData != nullptr) {
                            for (DRW_MLeaderStyle& candidate :
                                 cData->mLeaderStyles) {
                                if (candidate.handle == 0x1Cu) {
                                    candidate.landingGap = 7.75;
                                    break;
                                }
                            }
                        }
                        dx_iface::writeObjects();
                    }
                } lateWriter;
                if (lateWriter.fileExport(lateOutput.string(), DRW::AC1027,
                        outputBinary, &data, false, true))
                    return fail("late composed MLEADERSTYLE mutation was published");
                {
                    std::ifstream previous(lateOutput, std::ios::binary);
                    const std::string contents(
                        (std::istreambuf_iterator<char>(previous)),
                        std::istreambuf_iterator<char>());
                    if (previous.bad() || contents != lateSentinel)
                        return fail("late composition refusal replaced destination");
                }
                style->landingGap = 0.85;
                lateWriter.mutate = false;
                if (!lateWriter.fileExport(lateOutput.string(), DRW::AC1027,
                        outputBinary, &data, false, true)
                    || !verifyOutput(lateOutput, 5, 25))
                    return fail("late composed MLEADERSTYLE same-adapter retry failed: "
                        + lateWriter.extensionGraphFailureDetail());
                exercisedLateRollback = true;
            }
        }
    }
    return exercisedLateRollback
        || fail("composed MLEADERSTYLE late-failure control did not run");
}

DRW_MLeaderStyle* findRootMLeaderStyle(dx_data& data) {
    if (!data.hasNamedObjectDictionary)
        return nullptr;
    const auto rootEntry = std::find_if(
        data.namedObjectDictionary.m_entries.begin(),
        data.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_MLEADERSTYLE";
        });
    if (rootEntry == data.namedObjectDictionary.m_entries.end()
        || std::count_if(data.namedObjectDictionary.m_entries.begin(),
               data.namedObjectDictionary.m_entries.end(),
               [](const DRW_Dictionary::Entry& entry) {
                   return entry.m_name == "ACAD_MLEADERSTYLE";
               }) != 1)
        return nullptr;
    const auto dictionary = std::find_if(data.dictionaries.begin(),
        data.dictionaries.end(), [&data, rootEntry](
                const DRW_Dictionary& candidate) {
            return candidate.handle == rootEntry->m_handle
                && candidate.parentHandle
                    == data.namedObjectDictionary.handle;
        });
    if (dictionary == data.dictionaries.end()
        || std::count_if(data.dictionaries.begin(), data.dictionaries.end(),
               [&data, rootEntry](const DRW_Dictionary& candidate) {
                   return candidate.handle == rootEntry->m_handle
                       && candidate.parentHandle
                           == data.namedObjectDictionary.handle;
               }) != 1)
        return nullptr;
    const auto styleEntry = std::find_if(dictionary->m_entries.begin(),
        dictionary->m_entries.end(), [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "STANDARD"
                || entry.m_name == "Standard";
        });
    if (styleEntry == dictionary->m_entries.end()
        || std::count_if(dictionary->m_entries.begin(),
               dictionary->m_entries.end(),
               [](const DRW_Dictionary::Entry& entry) {
                   return entry.m_name == "STANDARD"
                       || entry.m_name == "Standard";
               }) != 1)
        return nullptr;
    const auto style = std::find_if(data.mLeaderStyles.begin(),
        data.mLeaderStyles.end(), [dictionary, styleEntry](
                const DRW_MLeaderStyle& candidate) {
            return candidate.handle == styleEntry->m_handle
                && candidate.parentHandle == dictionary->handle
                && (candidate.name.empty()
                    || candidate.name == styleEntry->m_name);
        });
    if (style == data.mLeaderStyles.end()
        || std::count_if(data.mLeaderStyles.begin(),
               data.mLeaderStyles.end(), [dictionary, styleEntry](
                   const DRW_MLeaderStyle& candidate) {
                   return candidate.handle == styleEntry->m_handle
                       && candidate.parentHandle == dictionary->handle;
               }) != 1)
        return nullptr;
    return &*style;
}

bool mleaderStylePackedColorProjection(
        const std::filesystem::path& directory, bool binary) {
    constexpr std::int32_t byBlock = -1056959948;
    constexpr std::int32_t canonicalByBlock = -1056964608;
    constexpr std::int32_t rgbColor = -1038994346;
    constexpr std::int32_t editedRgbColor = -1028928017;
    constexpr std::int32_t aciColor = -1022217209;
    constexpr std::int32_t canonicalAciColor = -1023410169;
    const std::string encoding = binary ? "bin" : "ascii";
    const auto source = directory
        / ("root-mleaderstyle-packed-color-source-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(source, binary, true, 0, false,
            false, 0.0, 0.0, false, 25, false, true, false, true, false,
            false, false, false, byBlock, rgbColor, aciColor))
        return false;

    const auto findStyle = findRootMLeaderStyle;
    const auto verifyColors = [&findStyle](dx_data& data,
            int leaderIndex, std::int32_t leaderRgb,
            std::uint8_t leaderMethod, std::int32_t expectedLeaderRaw,
            std::int32_t textRgb, std::int32_t expectedTextRaw,
            std::int32_t expectedBlockRaw) {
        const DRW_MLeaderStyle* style = findStyle(data);
        if (style == nullptr || style->leaderColor != leaderIndex
            || style->leaderColorRgb != leaderRgb
            || style->leaderColorDwgMethod != leaderMethod
            || style->textColor != 256
            || style->textColorRgb != textRgb
            || style->textColorDwgMethod != 0xC2u
            || style->blockColor != 7
            || style->blockColorRgb != -1
            || style->blockColorDwgMethod != 0xC3u
            || style->maxLeaderPoints != 0
            || style->leaderLineWeight != 25)
            return fail("MLEADERSTYLE packed color typed fields changed: leader="
                + std::to_string(style == nullptr ? -999 : style->leaderColor)
                + "/" + std::to_string(leaderIndex) + " rgb="
                + std::to_string(style == nullptr ? -999 : style->leaderColorRgb)
                + "/" + std::to_string(leaderRgb) + " method="
                + std::to_string(style == nullptr ? 0u
                    : static_cast<unsigned>(style->leaderColorDwgMethod))
                + "/" + std::to_string(static_cast<unsigned>(leaderMethod))
                + " text=" + std::to_string(style == nullptr ? -999
                    : style->textColor) + "/"
                + std::to_string(style == nullptr ? -999 : style->textColorRgb)
                + " block=" + std::to_string(style == nullptr ? -999
                    : style->blockColor) + "/"
                + std::to_string(style == nullptr ? -999 : style->blockColorRgb));
        const auto raw = std::find_if(data.rawNamedResourceObjects.begin(),
            data.rawNamedResourceObjects.end(), [style](
                    const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == style->handle;
            });
        if (raw == data.rawNamedResourceObjects.end())
            return fail("MLEADERSTYLE packed color raw source is missing");
        const std::array<std::pair<int, std::int32_t>, 3> expected{{
            {91, expectedLeaderRaw}, {93, expectedTextRaw},
            {94, expectedBlockRaw}}};
        for (const auto& field : expected) {
            const auto count = std::count_if(raw->groups.begin(),
                raw->groups.end(), [&field](const DRW_Variant& candidate) {
                    return candidate.code() == field.first
                        && candidate.type() == DRW_Variant::INTEGER
                        && candidate.i_val() == field.second;
                });
            if (count != 1)
                return fail("MLEADERSTYLE packed color raw field mismatch at group "
                    + std::to_string(field.first) + " count="
                    + std::to_string(count) + " expected="
                    + std::to_string(field.second));
        }
        return true;
    };

    dx_iface reader;
    dx_data imported;
    if (!reader.fileImport(source.string(), &imported, false)
        || !imported.hasSingleSuccessfulNamedResourceImport()
        || !verifyColors(imported, 0, -1, 0xC1u, byBlock,
                         0x00123456, rgbColor, aciColor))
        return fail("could not import the witnessed MLEADERSTYLE raw colors");

    const auto verifyExport = [&verifyColors](
            const std::filesystem::path& output,
            int leaderIndex, std::int32_t leaderRgb,
            std::uint8_t leaderMethod, std::int32_t expectedLeaderRaw,
            std::int32_t textRgb, std::int32_t expectedTextRaw,
            std::int32_t expectedBlockRaw) {
        dx_data readback;
        dx_iface outputReader;
        if (!outputReader.fileImport(output.string(), &readback, false)
            || !verifyColors(readback, leaderIndex, leaderRgb, leaderMethod,
                             expectedLeaderRaw, textRgb, expectedTextRaw,
                             expectedBlockRaw))
            return fail("MLEADERSTYLE packed colors failed output readback");
        return true;
    };
    const auto untouchedOutput = directory
        / ("root-mleaderstyle-packed-color-untouched-" + encoding + ".dxf");
    dx_iface untouchedWriter;
    if (!untouchedWriter.fileExport(untouchedOutput.string(), DRW::AC1027,
                                    binary, &imported, false, true))
        return fail("untouched MLEADERSTYLE packed colors did not round trip: "
            + untouchedWriter.extensionGraphFailureDetail());
    if (!verifyExport(untouchedOutput, 0, -1, 0xC1u, byBlock,
                      0x00123456, rgbColor, aciColor))
        return false;
    const auto crossOutput = directory
        / ("root-mleaderstyle-packed-color-cross-" + encoding + ".dxf");
    dx_iface crossWriter;
    if (!crossWriter.fileExport(crossOutput.string(), DRW::AC1027,
                                !binary, &imported, false, true))
        return fail("cross-format MLEADERSTYLE packed colors failed: "
            + crossWriter.extensionGraphFailureDetail());
    if (!verifyExport(crossOutput, 0, -1, 0xC1u, byBlock,
                      0x00123456, rgbColor, aciColor))
        return false;

    dx_data editedData;
    if (!reader.fileImport(source.string(), &editedData, false))
        return fail("could not reload packed-color edit source");
    DRW_MLeaderStyle* editedStyle = findStyle(editedData);
    if (editedStyle == nullptr)
        return fail("packed-color edit source lost STANDARD style");
    editedStyle->leaderColor = 7;
    const auto editedOutput = directory
        / ("root-mleaderstyle-packed-color-edited-" + encoding + ".dxf");
    dx_iface editedWriter;
    if (!editedWriter.fileExport(editedOutput.string(), DRW::AC1027, binary,
                                 &editedData, false, true))
        return fail("one-field MLEADERSTYLE packed-color edit lost other colors: "
            + editedWriter.extensionGraphFailureDetail());
    if (!verifyExport(editedOutput, 7, -1, 0u, 7,
                      0x00123456, rgbColor, aciColor))
        return false;

    dx_data rgbEditedData;
    if (!reader.fileImport(source.string(), &rgbEditedData, false))
        return fail("could not reload packed RGB edit source");
    DRW_MLeaderStyle* rgbEditedStyle = findStyle(rgbEditedData);
    if (rgbEditedStyle == nullptr)
        return fail("packed RGB edit source lost STANDARD style");
    rgbEditedStyle->textColorRgb = 0x00ABCDEF;
    const auto rgbEditedOutput = directory
        / ("root-mleaderstyle-packed-color-rgb-edited-" + encoding + ".dxf");
    dx_iface rgbEditedWriter;
    if (!rgbEditedWriter.fileExport(rgbEditedOutput.string(), DRW::AC1027,
                                    binary, &rgbEditedData, false, true))
        return fail("MLEADERSTYLE packed RGB edit was rejected: "
            + rgbEditedWriter.extensionGraphFailureDetail());
    if (!verifyExport(rgbEditedOutput, 0, -1, 0xC1u, byBlock,
                      0x00ABCDEF, editedRgbColor, aciColor))
        return false;

    dx_data typedSource;
    if (!reader.fileImport(source.string(), &typedSource, false))
        return fail("could not reload typed MLEADERSTYLE color source");
    typedSource.rawNamedResourceObjects.clear();
    typedSource.sourceFormat = dx_source_format::DWG;
    typedSource.sourceVersion = DRW::AC1027;
    setSyntheticNamedResourceDwgReceipt(typedSource, DRW::AC1027);
    const auto typedOutput = directory
        / ("root-mleaderstyle-packed-color-typed-" + encoding + ".dxf");
    dx_iface typedWriter;
    const std::string typedSentinel =
        "synthetic DWG receipt cannot authorize strict output\n";
    {
        std::ofstream previous(typedOutput, std::ios::binary | std::ios::trunc);
        if (!previous || !(previous << typedSentinel))
            return fail("could not seed synthetic-receipt refusal sentinel");
    }
    if (typedWriter.fileExport(typedOutput.string(), DRW::AC1027, binary,
            &typedSource, false, true))
        return fail("synthetic DWG receipt incorrectly authorized strict output");
    {
        std::ifstream previous(typedOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != typedSentinel)
            return fail("synthetic-receipt refusal replaced destination");
    }
    if (!typedWriter.fileExport(typedOutput.string(), DRW::AC1027, binary,
            &typedSource, false, false))
        return fail("typed MLEADERSTYLE generated control failed: "
            + typedWriter.extensionGraphFailureDetail());
    if (!verifyExport(typedOutput, 0, -1, 0xC1u, canonicalByBlock,
                      0x00123456, rgbColor, canonicalAciColor))
        return false;

    constexpr std::int32_t aciZeroSourceRaw = -1022217216;
    constexpr std::int32_t aciZeroCanonicalRaw = -1023410176;
    const auto aciZeroSource = directory
        / ("root-mleaderstyle-packed-color-aci-zero-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(aciZeroSource, binary, true, 0,
            false, false, 0.0, 0.0, false, 25, false, false, false, true,
            false, false, false, false, 0, 0, aciZeroSourceRaw))
        return false;
    dx_data aciZeroData;
    if (!reader.fileImport(aciZeroSource.string(), &aciZeroData, false))
        return fail("could not import MLEADERSTYLE ACI-zero packed color");
    DRW_MLeaderStyle* aciZeroStyle = findStyle(aciZeroData);
    const auto aciZeroRaw = aciZeroStyle == nullptr
        ? aciZeroData.rawNamedResourceObjects.end()
        : std::find_if(aciZeroData.rawNamedResourceObjects.begin(),
            aciZeroData.rawNamedResourceObjects.end(),
            [aciZeroStyle](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == aciZeroStyle->handle;
            });
    if (aciZeroStyle == nullptr || aciZeroStyle->blockColor != 0
        || aciZeroStyle->blockColorRgb != -1
        || aciZeroStyle->blockColorDwgMethod != 0xC3u
        || aciZeroRaw == aciZeroData.rawNamedResourceObjects.end()
        || std::count_if(aciZeroRaw->groups.begin(), aciZeroRaw->groups.end(),
            [](const DRW_Variant& field) {
                return field.code() == 94
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == aciZeroSourceRaw;
            }) != 1)
        return fail("MLEADERSTYLE ACI-zero source color changed");
    aciZeroData.rawNamedResourceObjects.clear();
    aciZeroData.sourceFormat = dx_source_format::DWG;
    aciZeroData.sourceVersion = DRW::AC1027;
    setSyntheticNamedResourceDwgReceipt(aciZeroData, DRW::AC1027);
    const auto aciZeroOutput = directory
        / ("root-mleaderstyle-packed-color-aci-zero-output-" + encoding
            + ".dxf");
    dx_iface aciZeroWriter;
    if (!aciZeroWriter.fileExport(aciZeroOutput.string(), DRW::AC1027,
            binary, &aciZeroData, false, false))
        return fail("typed MLEADERSTYLE ACI-zero color was rejected: "
            + aciZeroWriter.extensionGraphFailureDetail());
    dx_data aciZeroReadback;
    dx_iface aciZeroReader;
    if (!aciZeroReader.fileImport(aciZeroOutput.string(), &aciZeroReadback,
            false))
        return fail("could not read back typed MLEADERSTYLE ACI-zero color");
    DRW_MLeaderStyle* aciZeroOutputStyle = findStyle(aciZeroReadback);
    const auto aciZeroOutputRaw = aciZeroOutputStyle == nullptr
        ? aciZeroReadback.rawNamedResourceObjects.end()
        : std::find_if(aciZeroReadback.rawNamedResourceObjects.begin(),
            aciZeroReadback.rawNamedResourceObjects.end(),
            [aciZeroOutputStyle](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == aciZeroOutputStyle->handle;
            });
    if (aciZeroOutputStyle == nullptr || aciZeroOutputStyle->blockColor != 0
        || aciZeroOutputStyle->blockColorDwgMethod != 0xC3u
        || aciZeroOutputRaw == aciZeroReadback.rawNamedResourceObjects.end()
        || std::count_if(aciZeroOutputRaw->groups.begin(),
            aciZeroOutputRaw->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 94
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == aciZeroCanonicalRaw;
            }) != 1)
        return fail("typed MLEADERSTYLE ACI-zero color changed on output");

    constexpr std::int32_t byLayer = -1073741824;
    constexpr std::int32_t byLayerSourceRaw = -1073737164;
    const auto byLayerSource = directory
        / ("root-mleaderstyle-packed-color-bylayer-" + encoding + ".dxf");
    if (!generateRootMLeaderStyleControl(byLayerSource, binary, true, 0,
            false, false, 0.0, 0.0, false, 25, false, false, false, false,
            false, false, false, false, byLayerSourceRaw, 0, 0))
        return false;
    dx_data byLayerData;
    if (!reader.fileImport(byLayerSource.string(), &byLayerData, false))
        return fail("could not import MLEADERSTYLE BYLAYER packed color");
    DRW_MLeaderStyle* byLayerStyle = findStyle(byLayerData);
    if (byLayerStyle == nullptr || byLayerStyle->leaderColor != 256
        || byLayerStyle->leaderColorRgb != -1
        || byLayerStyle->leaderColorDwgMethod != 0xC0u)
        return fail("MLEADERSTYLE BYLAYER packed color typed fields changed");
    const auto byLayerSourceRawObject = std::find_if(
        byLayerData.rawNamedResourceObjects.begin(),
        byLayerData.rawNamedResourceObjects.end(), [byLayerStyle](
                const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == byLayerStyle->handle;
        });
    if (byLayerSourceRawObject == byLayerData.rawNamedResourceObjects.end()
        || std::count_if(byLayerSourceRawObject->groups.begin(),
            byLayerSourceRawObject->groups.end(), [](const DRW_Variant& field) {
                return field.code() == 91
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == byLayerSourceRaw;
            }) != 1)
        return fail("MLEADERSTYLE BYLAYER source payload was not retained");
    byLayerData.rawNamedResourceObjects.clear();
    byLayerData.sourceFormat = dx_source_format::DWG;
    byLayerData.sourceVersion = DRW::AC1027;
    setSyntheticNamedResourceDwgReceipt(byLayerData, DRW::AC1027);
    const auto byLayerOutput = directory
        / ("root-mleaderstyle-packed-color-bylayer-output-" + encoding + ".dxf");
    dx_iface byLayerWriter;
    if (!byLayerWriter.fileExport(byLayerOutput.string(), DRW::AC1027,
            binary, &byLayerData, false, false))
        return fail("typed MLEADERSTYLE BYLAYER color was rejected: "
            + byLayerWriter.extensionGraphFailureDetail());
    dx_data byLayerReadback;
    dx_iface byLayerOutputReader;
    if (!byLayerOutputReader.fileImport(byLayerOutput.string(),
            &byLayerReadback, false))
        return fail("could not read back typed MLEADERSTYLE BYLAYER color");
    DRW_MLeaderStyle* byLayerOutputStyle = findStyle(byLayerReadback);
    const auto byLayerRaw = byLayerOutputStyle == nullptr
        ? byLayerReadback.rawNamedResourceObjects.end()
        : std::find_if(byLayerReadback.rawNamedResourceObjects.begin(),
            byLayerReadback.rawNamedResourceObjects.end(),
            [byLayerOutputStyle](const DRW_RawDxfObject& candidate) {
                return candidate.name == "MLEADERSTYLE"
                    && candidate.handle == byLayerOutputStyle->handle;
            });
    if (byLayerOutputStyle == nullptr
        || byLayerOutputStyle->leaderColor != 256
        || byLayerOutputStyle->leaderColorDwgMethod != 0xC0u
        || byLayerRaw == byLayerReadback.rawNamedResourceObjects.end()
        || std::count_if(byLayerRaw->groups.begin(), byLayerRaw->groups.end(),
            [](const DRW_Variant& field) {
                return field.code() == 91
                    && field.type() == DRW_Variant::INTEGER
                    && field.i_val() == byLayer;
            }) != 1)
        return fail("typed MLEADERSTYLE BYLAYER packed color changed on output");

    dx_data retryData;
    if (!reader.fileImport(source.string(), &retryData, false))
        return fail("could not reload packed-color failure/retry source");
    DRW_MLeaderStyle* retryStyle = findStyle(retryData);
    if (retryStyle == nullptr)
        return fail("packed-color retry source lost STANDARD style");
    auto retryRaw = std::find_if(retryData.rawNamedResourceObjects.begin(),
        retryData.rawNamedResourceObjects.end(), [retryStyle](
                const DRW_RawDxfObject& candidate) {
            return candidate.name == "MLEADERSTYLE"
                && candidate.handle == retryStyle->handle;
        });
    if (retryRaw == retryData.rawNamedResourceObjects.end())
        return fail("packed-color retry source has no raw body");
    const DRW_RawDxfObject originalRaw = *retryRaw;
    const auto rawLeader = std::find_if(retryRaw->groups.begin(),
        retryRaw->groups.end(), [](const DRW_Variant& field) {
            return field.code() == 91;
        });
    if (rawLeader == retryRaw->groups.end()
        || rawLeader->type() != DRW_Variant::INTEGER
        || rawLeader->i_val() != byBlock)
        return fail("packed-color retry source has no exact group-91 witness");
    const std::size_t leaderSlot = static_cast<std::size_t>(
        rawLeader - retryRaw->groups.begin());
    retryRaw->groups[leaderSlot] = DRW_Variant(91, 7);
    if (retryRaw->hasRawValues && !binary)
        retryRaw->rawValues[leaderSlot] = "7";
    retryStyle->leaderColor = 7;
    const auto retryOutput = directory
        / ("root-mleaderstyle-packed-color-retry-" + encoding + ".dxf");
    const std::string sentinel =
        "existing packed-color output must survive refusal\n";
    {
        std::ofstream previous(retryOutput,
            std::ios::binary | std::ios::trunc);
        if (!previous || !(previous << sentinel))
            return fail("could not seed packed-color output sentinel");
    }
    dx_iface retryWriter;
    if (retryWriter.fileExport(retryOutput.string(), DRW::AC1027, binary,
                               &retryData, false, true))
        return fail("mutated packed-color source and typed edit were accepted");
    {
        std::ifstream previous(retryOutput, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(previous)),
            std::istreambuf_iterator<char>());
        if (previous.bad() || preserved != sentinel)
            return fail("packed-color refusal replaced the existing destination");
    }
    *retryRaw = originalRaw;
    if (!retryWriter.fileExport(retryOutput.string(), DRW::AC1027, binary,
                                &retryData, false, true))
        return fail("same-adapter packed-color corrected retry failed: "
            + retryWriter.extensionGraphFailureDetail());
    if (!verifyExport(retryOutput, 7, -1, 0u, 7,
                      0x00123456, rgbColor, aciColor))
        return false;
    return true;
}
}

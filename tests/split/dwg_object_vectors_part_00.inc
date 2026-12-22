#include "../support/dwg_source_verifiers.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "drw_entities.h"
#include "drw_objects.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"
#include "intern/dxfreader.h"
#define private public
#include "libdxfrw.h"
#include "libdwgr.h"
#undef private
#include "entities/drw_entities_detail.h"
#include "intern/dxfwriter.h"
#include "intern/dwgreader.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgwriter21.h"
#include "intern/dwgwriter27.h"
#include "intern/dwgwriter32.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgutil.h"
#include "dx_dwg_class_section_wire.h"
#include "intern/dwgvaluekind.h"
#include "intern/dxftransparency.h"
#include "intern/drw_textcodec.h"
#include "../ltype_string_area_test_helpers.h"
#include "../xrecord_test_helpers.h"
#include "../persistent_manager_test_helpers.h"
#include "../material_dwg_test_helpers.h"
#include "../generated_raw_dwg_object.h"

namespace {

std::atomic<long> allocationFailureCountdown{-1};

bool shouldFailAllocation() noexcept {
    long remaining = allocationFailureCountdown.load();
    while (remaining >= 0) {
        if (allocationFailureCountdown.compare_exchange_weak(
                remaining, remaining - 1))
            return remaining == 0;
    }
    return false;
}

} // namespace

void* operator new(std::size_t size) {
    if (shouldFailAllocation())
        throw std::bad_alloc();
    if (void* memory = std::malloc(size == 0u ? 1u : size))
        return memory;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    if (shouldFailAllocation())
        throw std::bad_alloc();
    if (void* memory = std::malloc(size == 0u ? 1u : size))
        return memory;
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

class DrwEntityEncodeTestAccess {
public:
    static void markParsedProxyGraphics(DRW_Entity& entity,
                                        DRW::Version version) {
        entity.m_proxyGraphicsProvenance = {
            DRW_ProxyGraphicsOrigin::ParsedDwg,
            DRW_ProxyGraphicsEncoding::DwgBitStream,
            version, "", 0,
            static_cast<std::uint64_t>(entity.proxyGraphics.size()),
            false, false};
    }
};

namespace {

struct TestContext {
    int failures {0};

    void expect(bool condition, const std::string& label) {
        if (!condition) {
            ++failures;
            std::cerr << "FAIL: " << label << '\n';
        }
    }
};

class ImageDefBitLongProbe final : public DRW_ImageDef {
public:
    using DRW_ImageDef::parseDwg;
    bool inspectClassField(const DRW_UnsupportedObject& source, DRW_TextCodec& codec,
                           std::uint64_t& remaining, std::uint8_t& selector) {
        dwgBuffer body(source.m_rawBytes.data(),source.m_rawBytes.size(),&codec);
        dwgBuffer strings=body;
        if (!DRW_TableEntry::parseDwg(DRW::AC1027,&body,&strings,source.m_bodyBitSize)) return false;
        std::uint64_t stringStart=0,stringEnd=0;
        if (!strings.getR2007StringStreamBounds(objSize,stringStart,stringEnd)) return false;
        const auto field=body.getPosition()*8u+body.getBitPos();
        if (field>stringStart || stringStart-field<2u) return false;
        remaining=stringStart-field;
        selector=body.get2Bits();
        return body.isGood() && stringEnd>=stringStart;
    }
};

void testImageDefBitLongSelectorContracts(TestContext& t) {
    constexpr DRW::Version version=DRW::AC1027;
    const auto makeBody=[](unsigned variant) {
        return libdxfrw_test::makeRawCustomObject(
            version, 102u, 0x940u, "IMAGEDEF", "AcDbRasterImageDef", "ACAD", 0u, {},
            [variant](dwgBufferW& body, dwgBufferW& strings, DRW::Version v) {
                if (variant==1u) body.put2Bits(3u); // reserved selector
                else if (variant==2u) body.put2Bits(0u); // 32-bit payload absent
                else if (variant==3u) body.putBitLong(0); // selector 10
                else if (variant==4u) { body.put2Bits(0u);body.putRawLong32(2u); }
                else body.putBitLong(2); // selector 01
                strings.putVariableText(v,"images/probe.png");
                if (variant!=2u) {
                    body.putRawDouble(640.0);body.putRawDouble(480.0);
                    body.putBit(1);body.putRawChar8(5u);
                    body.putRawDouble(0.5);body.putRawDouble(0.25);
                }
            });
    };
    auto valid=makeBody(0u);
    DRW_TextCodec codec;codec.setVersion(version,false);
    for(unsigned variant:{0u,3u,4u}) {
        auto source=makeBody(variant);ImageDefBitLongProbe object;
        dwgBuffer input(source.m_rawBytes.data(),source.m_rawBytes.size(),&codec);
        t.expect(object.parseDwg(version,&input,source.m_bodyBitSize) && input.isGood()
                     && object.imgVersion==(variant==3u?0:2),
                 "IMAGEDEF valid BL selector preserves class version");
    }
    for(unsigned variant:{1u,2u}) {
        auto bad=makeBody(variant);
        ImageDefBitLongProbe inspector;
        std::uint64_t remaining=0;std::uint8_t selector=0;
        const bool fieldLocated=inspector.inspectClassField(bad,codec,remaining,selector);
        t.expect(fieldLocated && selector==(variant==1u?3u:0u)
                     && (variant==1u || remaining<34u),
                 "IMAGEDEF common prefix and selected BL window independently located");
        ImageDefBitLongProbe object;
        object.imgVersion=9;object.name="stale";object.u=123.0;
        dwgBuffer input(bad.m_rawBytes.data(),bad.m_rawBytes.size(),&codec);
        const bool rejected=!object.parseDwg(version,&input,bad.m_bodyBitSize);
        t.expect(rejected && !input.isGood() && object.imgVersion==0
                     && object.name.empty() && object.u==0.0,
                 variant==1u ? "IMAGEDEF reserved BL rejects and resets" : "IMAGEDEF short BL window rejects and resets");
        dwgBuffer retry(valid.m_rawBytes.data(),valid.m_rawBytes.size(),&codec);
        const bool retryOk=object.parseDwg(version,&retry,valid.m_bodyBitSize);
        t.expect(retryOk
                     && retry.isGood() && object.imgVersion==2
                     && object.u==640.0 && object.v==480.0
                     && object.name=="images/probe.png" && object.loaded==1
                     && object.resolution==5 && object.up==0.5 && object.vp==0.25,
                 "IMAGEDEF corrected same-instance retry retains payload");
    }
}

class ProxyObjectBitLongProbe final : public DRW_ProxyObject {
public:
    using DRW_ProxyObject::parseDwg;
};

// Hand-authored handle octets keep this control independent of putHandle().
// ODA §2.13 permits code 6/8 only with a zero counter. The nonzero-counter
// cases below deliberately document the existing tolerant parser behavior;
// they are not evidence that a producer emits those malformed tokens.
void testProxyObjectRelativeHandleTokens(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                      DRW::AC1021, DRW::AC1024,
                                      DRW::AC1027, DRW::AC1032}) {
        for (const std::uint8_t token : {0x60u, 0x80u, 0x61u, 0x81u}) {
            const auto makeFrame = [&](bool truncated) {
                auto frame = libdxfrw_test::makeRawProxyObject(version, 0x940u);
                frame.m_rawBytes.push_back(token);
                if ((token & 0x0fu) != 0u && !truncated)
                    frame.m_rawBytes.push_back(0xA5u);
                if (!truncated) {
                    // Independent following hard-pointer reference proves
                    // the first token consumed its entire declared payload.
                    frame.m_rawBytes.push_back(0x51u);
                    frame.m_rawBytes.push_back(0x77u);
                }
                frame.m_bodyBitSize += static_cast<std::uint32_t>(
                    (frame.m_rawBytes.size() - frame.m_objectSize) * 8u);
                frame.m_objectSize = static_cast<std::uint32_t>(frame.m_rawBytes.size());
                return frame;
            };
            const auto valid = makeFrame(false);
            ProxyObjectBitLongProbe object;
            const auto readValid = [&]() {
                dwgBuffer input(valid.m_rawBytes.data(), valid.m_rawBytes.size());
                if (!object.parseDwg(version, &input, valid.m_bodyBitSize)
                    || !input.isGood() || object.m_objectIdRefs.size() != 2u)
                    return false;
                const auto& first = object.m_objectIdRefs[0];
                const auto& next = object.m_objectIdRefs[1];
                const bool plus = (token >> 4u) == 6u;
                return first.m_handleCode == (token >> 4u)
                    && first.m_dxfCode == 330
                    && first.m_rawHandle == ((token & 0x0fu) ? 0xA5u : 0u)
                    && first.m_handle == (plus ? 0x941u : 0x93Fu)
                    && next.m_handleCode == 5u && next.m_dxfCode == 340
                    && next.m_rawHandle == 0x77u && next.m_handle == 0x77u;
            };
            t.expect(readValid(), "PROXY_OBJECT preserves relative token and following handle");
            auto cutFollowing = valid;
            cutFollowing.m_rawBytes.pop_back();
            cutFollowing.m_bodyBitSize -= 8u;
            --cutFollowing.m_objectSize;
            dwgBuffer cut(cutFollowing.m_rawBytes.data(), cutFollowing.m_rawBytes.size());
            t.expect(!object.parseDwg(version, &cut, cutFollowing.m_bodyBitSize)
                         && !cut.isGood() && object.m_objectIdRefs.empty(),
                     "PROXY_OBJECT truncated following token clears all references");
            t.expect(readValid(), "PROXY_OBJECT retries after following token truncation");
            if (version > DRW::AC1021) {
                dwgBuffer bounded(valid.m_rawBytes.data(), valid.m_rawBytes.size());
                t.expect(!object.parseDwg(version, &bounded, valid.m_bodyBitSize - 1u)
                             && !bounded.isGood() && object.m_objectIdRefs.empty(),
                         "PROXY_OBJECT rejects a mismatched handle-bit-size declaration");
                t.expect(readValid(), "PROXY_OBJECT retries after corrected handle-bit-size metadata");
            }
            if ((token & 0x0fu) != 0u) {
                const auto truncated = makeFrame(true);
                dwgBuffer bad(truncated.m_rawBytes.data(), truncated.m_rawBytes.size());
                t.expect(!object.parseDwg(version, &bad, truncated.m_bodyBitSize)
                             && !bad.isGood() && object.m_objectIdRefs.empty()
                             && !object.m_hasProxyClassId,
                         "PROXY_OBJECT truncation rejects and clears parsed state");
                t.expect(readValid(), "PROXY_OBJECT succeeds on corrected same-instance retry");
            }
        }
    }
}

void testProxyObjectBitLongSelectors(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                      DRW::AC1021, DRW::AC1024,
                                      DRW::AC1027, DRW::AC1032}) {
        const int fieldCount = version >= DRW::AC1032 ? 3 : 2;
        const auto makeBody = [&](int malformedField, int value) {
            return libdxfrw_test::makeRawCustomObject(
                version, DRW_ProxyObject::kDwgType, 0x940u,
                "ACAD_PROXY_OBJECT", "AcDbProxyObject", "ACAD", 0u, {},
                [&](dwgBufferW& body, dwgBufferW& strings, DRW::Version v) {
                    const auto field = [&](int index) {
                        if (index == malformedField) body.put2Bits(3u);
                        else body.putBitLong(value);
                    };
                    field(1);
                    if (v >= DRW::AC1018) {
                        if (v > DRW::AC1018) strings.putVariableText(v, {});
                        else body.putVariableText(v, {});
                    }
                    field(2);
                    if (v >= DRW::AC1032) field(3);
                    body.putBit(0);
                });
        };
        for (int value : {0, 37, 0x1234}) {
            auto valid = makeBody(0, value);
            ProxyObjectBitLongProbe object;
            dwgBuffer input(valid.m_rawBytes.data(), valid.m_rawBytes.size());
            const bool parsed = object.parseDwg(version, &input, valid.m_bodyBitSize);
            const std::uint32_t format = version >= DRW::AC1032
                ? static_cast<std::uint32_t>(value | (value << 16))
                : static_cast<std::uint32_t>(value);
            t.expect(parsed && input.isGood() && object.m_hasProxyClassId
                         && object.m_proxyClassId == value
                         && object.m_hasProxyDrawingFormat
                         && object.m_proxyDrawingFormat == format,
                     "valid proxy object BL selectors retain metadata");
        }
        for (int field = 1; field <= fieldCount; ++field) {
            auto invalid = makeBody(field, 37);
            auto valid = makeBody(0, 37);
            ProxyObjectBitLongProbe object;
            dwgBuffer bad(invalid.m_rawBytes.data(), invalid.m_rawBytes.size());
            const bool rejected = !object.parseDwg(version, &bad, invalid.m_bodyBitSize);
            t.expect(rejected && !bad.isGood() && !object.m_hasProxyClassId
                         && !object.m_hasProxyDrawingFormat
                         && object.m_objectIdRefs.empty(),
                     "reserved proxy object BL rejects and resets state");
            dwgBuffer retry(valid.m_rawBytes.data(), valid.m_rawBytes.size());
            t.expect(object.parseDwg(version, &retry, valid.m_bodyBitSize)
                         && retry.isGood() && object.m_hasProxyClassId
                         && object.m_proxyClassId == 37,
                     "corrected proxy object succeeds on the same instance");
        }
    }
}

// The production object encoders are intentionally protected: only the DWG
// writer and the object dispatcher should call them.  These narrow probes
// expose the existing API to an in-memory vector harness without changing the
// public ABI or registering objects in a full NOD/object stream.
class GroupEncodeProbe final : public DRW_Group {
public:
    using DRW_Group::encodeDwg;
    using DRW_Group::parseDwg;
};

class CommonObjectHandleProbe final : public DRW_Group {
public:
    void configure(std::int32_t reactors, std::uint8_t xDictFlag) {
        DRW_Group::reset();
        handle = 0x40u;
        objSize = 0u;
        handleStreamBitSize = 0u;
        setDwgCommonObjectState(reactors, xDictFlag, false);
    }

    bool parseCommonHandles(dwgBuffer& buffer, std::uint32_t& parent,
                            std::vector<std::uint32_t>& reactors,
                            std::uint32_t& xDict) const {
        return readDwgObjectCommonHandles(DRW::AC1027, &buffer, &parent,
                                          &reactors, &xDict);
    }
};

class LayerHandleRoleProbe final : public DRW_Layer {
public:
    using DRW_Layer::parseDwg;
    using DRW_Layer::validateDxf;
};

class DictionaryEncodeProbe final : public DRW_Dictionary {
public:
    using DRW_Dictionary::encodeDwg;
    using DRW_Dictionary::parseDwg;
};

class DictionaryWithDefaultCodecProbe final
    : public DRW_DictionaryWithDefault {
public:
    using DRW_DictionaryWithDefault::encodeDwg;
    using DRW_DictionaryWithDefault::parseDwg;
};

using XRecordEncodeProbe = xrecord_test::CodecProbe;

class FieldCodecProbe final : public DRW_Field {
public:
    using DRW_Field::encodeDwg;
    using DRW_Field::parseDwg;
};

class FieldListCodecProbe final : public DRW_FieldList {
public:
    using DRW_FieldList::encodeDwg;
    using DRW_FieldList::parseDwg;
};

class DbColorCodecProbe final : public DRW_DbColor {
public:
    using DRW_DbColor::encodeDwg;
    using DRW_DbColor::parseDwg;
};

class MLineStyleCodecProbe final : public DRW_MLineStyle {
public:
    using DRW_MLineStyle::encodeDwg;
    using DRW_MLineStyle::parseDwg;
};

class SunCodecProbe final : public DRW_Sun {
public:
    using DRW_Sun::encodeDwg;
    using DRW_Sun::parseDwg;
};

class ScaleCodecProbe final : public DRW_Scale {
public:
    using DRW_Scale::encodeDwg;
    using DRW_Scale::parseDwg;
};

class MLeaderStyleCodecProbe final : public DRW_MLeaderStyle {
public:
    using DRW_MLeaderStyle::parseCode;
    using DRW_MLeaderStyle::encodeDwg;
    using DRW_MLeaderStyle::parseDwg;
};

class TableStyleCodecProbe final : public DRW_TableStyle {
public:
    using DRW_TableStyle::encodeDwg;
    using DRW_TableStyle::parseDwg;
    void setR24AllocationProfile() {
        reset();
        m_r24PrefixPresent = true;
        m_r24ClassVersion = 1u;
        handle = 0xA100u;
        parentHandle = 0xA200u;
        m_name = "Generated TABLESTYLE rollback profile";
        m_tableCellStyle.m_type = 5;
        m_tableCellStyle.m_id = 4;
        m_tableCellStyle.m_styleClass = 0;
        m_tableCellStyle.m_name = "Table";
        for (std::int32_t id = 1; id <= 3; ++id) {
            DRW_TableStyleCellStyle style;
            style.m_type = 5;
            style.m_id = id;
            style.m_styleClass = 0;
            style.m_name = "Generated style " + std::to_string(id);
            m_cellStyles.push_back(std::move(style));
        }
    }
};

class CellStyleMapCodecProbe final : public DRW_CellStyleMap {
public:
    using DRW_CellStyleMap::encodeDwg;
    using DRW_CellStyleMap::parseDwg;
};

class DetailViewStyleCodecProbe final : public DRW_DetailViewStyle {
public:
    using DRW_DetailViewStyle::parseDwg;
};

class SectionViewStyleCodecProbe final : public DRW_SectionViewStyle {
public:
    using DRW_SectionViewStyle::parseDwg;
};

class DimstyleCodecProbe final : public DRW_Dimstyle {
public:
    using DRW_Dimstyle::encodeDwg;
    using DRW_Dimstyle::parseDwg;
};

class CommonHandleShellProbe final : public DRW_TableEntry {
public:
    bool parse(DRW::Version version, dwgBuffer* buffer, std::uint32_t handleBits) {
        dwgBuffer strings = buffer->forkIndependent();
        return DRW_TableEntry::parseDwg(version, buffer,
                    version > DRW::AC1018 ? &strings : nullptr, handleBits)
            && DRW_TableEntry::parseDwgCommonHandleData(version, buffer);
    }
    bool parseDwg(DRW::Version version, dwgBuffer* buffer,
                  std::uint32_t handleBits = 0) override {
        return parse(version, buffer, handleBits);
    }
};

class VportCodecProbe final : public DRW_Vport {
public:
    using DRW_Vport::encodeDwg;
    using DRW_Vport::parseDwg;
};

class UcsCodecProbe final : public DRW_UCS {
public:
    using DRW_UCS::encodeDwg;
    using DRW_UCS::parseDwg;
};

class ViewCodecProbe final : public DRW_View {
public:
    using DRW_View::encodeDwg;
    using DRW_View::parseDwg;
};

class PlotSettingsEncodeProbe final : public DRW_PlotSettings {
public:
    using DRW_PlotSettings::encodeDwg;
    using DRW_PlotSettings::parseDwg;
};

class DimensionAssociationCodecProbe final
    : public DRW_DimensionAssociation {
public:
    using DRW_DimensionAssociation::parseCode;
    using DRW_DimensionAssociation::encodeDwg;
    using DRW_DimensionAssociation::parseDwg;
};

class LayoutEncodeProbe final : public DRW_Layout {
public:
    using DRW_Layout::encodeDwg;
};

class GeoDataCodecProbe final : public DRW_GeoData {
public:
    using DRW_GeoData::encodeDwg;
    using DRW_GeoData::parseDwg;
};

class VisualStyleCodecProbe final : public DRW_VisualStyle {
public:
    using DRW_VisualStyle::encodeDwg;
    using DRW_VisualStyle::parseDwg;
};

class BackgroundCodecProbe final : public DRW_Background {
public:
    using DRW_Background::encodeDwg;
    using DRW_Background::parseDwg;
    bool encodeDwg(DRW::Version version, dwgBufferW* buf, std::uint32_t,
                   dwgBufferW* strBuf, dwgBufferW* handleBuf) const {
        return DRW_Background::encodeDwg(version, buf, strBuf, handleBuf);
    }
    std::uint16_t dwgType() const {
        switch (m_kind) {
        case Solid: return kDwgClassNumSolid;
        case Gradient: return kDwgClassNumGradient;
        case GroundPlane: return kDwgClassNumGroundPlane;
        case Image: return kDwgClassNumImage;
        case Ibl: return kDwgClassNumIbl;
        case Skylight: return kDwgClassNumSkylight;
        }
        return 0u;
    }
};

class ObjectContextCodecProbe final : public DRW_ObjectContextData {
public:
    using DRW_ObjectContextData::DRW_ObjectContextData;
    using DRW_ObjectContextData::parseDwg;
};

class AssociativeCodecProbe final : public DRW_AssociativeObject {
public:
    using DRW_AssociativeObject::DRW_AssociativeObject;
    using DRW_AssociativeObject::parseDwg;
};

class AcShHistoryCodecProbe final : public DRW_AcShHistoryObject {
public:
    using DRW_AcShHistoryObject::DRW_AcShHistoryObject;
    using DRW_AcShHistoryObject::parseDwg;
    using DRW_AcShHistoryObject::reset;
};

class MTextCodecProbe final : public DRW_MText {
public:
  using DRW_MText::encodeDwg;
  using DRW_MText::parseDwg;
  using DRW_MText::resetDwgState;

  bool encodeCommonPrefix(DRW::Version version, dwgBufferW *body,
                          dwgBufferW *strings) {
    oType = 44;
    return encodeDwgCommon(version, body, strings);
  }

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class TextCodecProbe final : public DRW_Text {
public:
  using DRW_Text::encodeDwg;
  using DRW_Text::parseDwg;

  bool encodeCommonPrefix(DRW::Version version, dwgBufferW* body,
                          dwgBufferW* strings) {
    oType = 1;
    return encodeDwgCommon(version, body, strings);
  }

  bool encodeCommonHandles(DRW::Version version, dwgBufferW* body,
                           dwgBufferW* handles) {
    return encodeDwgEntHandle(version, body, handles);
  }

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class LineCodecProbe final : public DRW_Line {
public:
  using DRW_Line::encodeDwg;
  using DRW_Line::parseDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class CircleCodecProbe final : public DRW_Circle {
public:
  using DRW_Circle::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class ArcCodecProbe final : public DRW_Arc {
public:
  using DRW_Arc::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class EllipseCodecProbe final : public DRW_Ellipse {
public:
  using DRW_Ellipse::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class PointCodecProbe final : public DRW_Point {
public:
  using DRW_Point::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class RayCodecProbe final : public DRW_Ray {
public:
  using DRW_Ray::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class XlineCodecProbe final : public DRW_Xline {
public:
  using DRW_Ray::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class TraceCodecProbe final : public DRW_Trace {
public:
  using DRW_Trace::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class SolidCodecProbe final : public DRW_Solid {
public:
  using DRW_Solid::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class Face3dCodecProbe final : public DRW_3Dface {
public:
  using DRW_3Dface::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class Line3dCodecProbe final : public DRW_3DLine {
public:
  using DRW_3DLine::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class LWPolylineCodecProbe final : public DRW_LWPolyline {
public:
  using DRW_LWPolyline::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class SplineCodecProbe final : public DRW_Spline {
public:
  using DRW_Spline::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class HelixCodecProbe final : public DRW_Helix {
public:
  using DRW_Helix::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class BlockCodecProbe final : public DRW_Block {
public:
  using DRW_Block::encodeDwg;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class InsertCodecProbe final : public DRW_Insert {
public:
  using DRW_Insert::encodeDwg;
  using DRW_Entity::encodeDwgCommon;

  void setDwgType(std::uint16_t value) { oType = value; }
  std::uint16_t dwgType() const { return oType; }
};

class PointCloudExCodecProbe final : public DRW_PointCloudEx {
public:
  using DRW_PointCloudEx::encodeDwg;
  void setDwgType(std::int16_t value) { oType = value; }
  std::int16_t dwgType() const { return oType; }
};

class PointCloudCodecProbe final : public DRW_PointCloud {
public:
  using DRW_PointCloud::encodeDwg;
  void setDwgType(std::int16_t value) { oType = value; }
  std::int16_t dwgType() const { return oType; }
};

class UnderlayCodecProbe final : public DRW_Underlay {
public:
  using DRW_Underlay::encodeDwg;
  void setDwgType(std::int16_t value) { oType = value; }
  std::int16_t dwgType() const { return oType; }
};

class ViewportCodecProbe final : public DRW_Viewport {
public:
  using DRW_Viewport::encodeDwg;
  using DRW_Viewport::parseDwg;
  using DRW_Viewport::resetDwgState;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }

  bool encodeCommonPrefix(DRW::Version version, dwgBufferW *body,
                          dwgBufferW *strings) {
    oType = 34;
    return encodeDwgCommon(version, body, strings);
  }
};

class LightCodecProbe final : public DRW_Light {
public:
    using DRW_Light::encodeDwg;
    using DRW_Light::parseDwg;
    using DRW_Light::resetDwgState;
    using DRW_Entity::encodeDwgCommon;

    bool encodeCommonPrefix(DRW::Version version, dwgBufferW *buf,
                            dwgBufferW *strBuf = nullptr) {
        oType = DRW_Light::kDwgClassNum;
        return encodeDwgCommon(version, buf, strBuf);
    }
};

class SectionObjectCodecProbe final : public DRW_SectionObject {
public:
    using DRW_SectionObject::encodeDwg;
    using DRW_SectionObject::parseDwg;
    using DRW_SectionObject::resetDwgState;
    using DRW_Entity::encodeDwgCommon;

    bool encodeCommonPrefix(DRW::Version version, dwgBufferW *buf,
                            dwgBufferW *strBuf = nullptr) {
        oType = DRW_SectionObject::kDwgClassNum;
        return encodeDwgCommon(version, buf, strBuf);
    }
};

class MLeaderCodecProbe final : public DRW_MLeader {
public:
    using DRW_MLeader::encodeDwg;
    using DRW_MLeader::parseDwg;
    using DRW_MLeader::resetDwgState;
    using DRW_Entity::encodeDwgCommon;
};

class AttribCodecProbe final : public DRW_Attrib {
public:
    using DRW_Attrib::encodeDwg;
    using DRW_Attrib::parseDwg;
    using DRW_Attrib::resetAttribDwgState;

    void setDwgType(std::uint16_t value) { oType = value; }
    std::uint16_t dwgType() const { return oType; }
};

class AttdefCodecProbe final : public DRW_Attdef {
public:
    using DRW_Attdef::encodeDwg;
    using DRW_Attdef::parseDwg;
    using DRW_Attdef::resetDwgState;

    void setDwgType(std::uint16_t value) { oType = value; }
    std::uint16_t dwgType() const { return oType; }
};

class VertexCodecProbe final : public DRW_Vertex {
public:
    using DRW_Vertex::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class SeqEndCodecProbe final : public DRW_SeqEnd {
public:
    using DRW_SeqEnd::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class PolylineCodecProbe final : public DRW_Polyline {
public:
    using DRW_Polyline::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class LeaderCodecProbe final : public DRW_Leader {
public:
    using DRW_Leader::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class MLineCodecProbe final : public DRW_MLine {
public:
    using DRW_MLine::encodeDwg;
    using DRW_MLine::encodeDwgCommon;
    using DRW_MLine::encodeDwgEntHandle;
    using DRW_MLine::parseDwg;
    using DRW_MLine::parseDwgForReader;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class ShapeCodecProbe final : public DRW_Shape {
public:
    using DRW_Shape::encodeDwg;
    using DRW_Shape::encodeDwgCommon;
    using DRW_Shape::encodeDwgEntHandle;
    using DRW_Shape::parseDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class Ole2FrameCodecProbe final : public DRW_Ole2Frame {
public:
    using DRW_Ole2Frame::encodeDwg;
    using DRW_Ole2Frame::parseDwg;

    bool encodeCommonPrefix(DRW::Version version, dwgBufferW* body,
                            dwgBufferW* strings) {
        oType = 74;
        return encodeDwgCommon(version, body, strings);
    }

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class OleFrameCodecProbe final : public DRW_OleFrame {
public:
    using DRW_OleFrame::encodeDwg;
    using DRW_OleFrame::parseDwg;

    bool encodeCommonPrefix(DRW::Version version, dwgBufferW* body,
                            dwgBufferW* strings) {
        oType = 43;
        return encodeDwgCommon(version, body, strings);
    }

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class ToleranceCodecProbe final : public DRW_Tolerance {
public:
    using DRW_Tolerance::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class RTextCodecProbe final : public DRW_RText {
public:
    using DRW_RText::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class DimAlignedCodecProbe final : public DRW_DimAligned {
public:
    using DRW_DimAligned::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
    void setOblique(double value) { setOb52(value); }
};

class DimLinearCodecProbe final : public DRW_DimLinear {
public:
    using DRW_DimLinear::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
    void setAngles(double oblique, double rotation) {
        setOb52(oblique);
        setAn50(rotation);
    }
};

class DimRadialCodecProbe final : public DRW_DimRadial {
public:
    using DRW_DimRadial::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
};

class DimLargeRadialCodecProbe final : public DRW_DimLargeRadial {
public:
    using DRW_DimLargeRadial::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
};

class DimDiametricCodecProbe final : public DRW_DimDiametric {
public:
    using DRW_DimDiametric::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
};

class DimAngularCodecProbe final : public DRW_DimAngular {
public:
    using DRW_DimAngular::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
};

class DimAngular3pCodecProbe final : public DRW_DimAngular3p {
public:
    using DRW_DimAngular3p::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
};

class DimArcCodecProbe final : public DRW_DimArc {
public:
    using DRW_DimArc::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
};

class DimOrdinateCodecProbe final : public DRW_DimOrdinate {
public:
    using DRW_DimOrdinate::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
    void setHandles(std::uint32_t dimStyle, std::uint32_t block) {
        dimStyleH.code = DRW::DwgHardPointer;
        dimStyleH.ref = dimStyle;
        blockH.code = DRW::DwgHardPointer;
        blockH.ref = block;
    }
};

class ImageCodecProbe final : public DRW_Image {
public:
    using DRW_Image::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class WipeoutCodecProbe final : public DRW_Wipeout {
public:
    using DRW_Wipeout::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class NavisworksModelCodecProbe final : public DRW_NavisworksModel {
public:
    using DRW_NavisworksModel::encodeDwg;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }
};

class MeshCodecProbe final : public DRW_Mesh {
public:
    using DRW_Mesh::encodeDwg;
    using DRW_Mesh::parseDwg;
    using DRW_Mesh::resetDwgState;
    using DRW_Entity::encodeDwgCommon;
    using DRW_Entity::encodeDwgEntHandle;

    void setDwgType(std::int16_t value) { oType = value; }
    std::int16_t dwgType() const { return oType; }

    bool encodeCommonPrefix(DRW::Version version, dwgBufferW *body,
                            dwgBufferW *strings) {
        oType = DRW_Mesh::kDwgClassNum;
        return encodeDwgCommon(version, body, strings);
    }
};

struct GeoDataFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t bodyEndBit {0};
    std::uint64_t civilTailStartBit {0};
    std::uint64_t handleStartBit {0};
};

void appendBits(dwgBufferW& destination, const dwgBufferW& source) {
    for (std::uint64_t bit = 0; bit < source.bitCount(); ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
        destination.putBit(value);
    }
}

bool patchRawLong32AtAnyBit(std::vector<std::uint8_t>& bytes,
                            std::uint64_t startBit,
                            std::uint32_t value) {
    if (startBit > static_cast<std::uint64_t>(bytes.size()) * 8u
        || 32u > static_cast<std::uint64_t>(bytes.size()) * 8u - startBit)
        return false;
    for (unsigned byteIndex = 0u; byteIndex < 4u; ++byteIndex) {
        const std::uint8_t byte = static_cast<std::uint8_t>(
            (value >> (byteIndex * 8u)) & 0xFFu);
        for (unsigned bitIndex = 0u; bitIndex < 8u; ++bitIndex) {
            const std::uint64_t bit = startBit + byteIndex * 8u + bitIndex;
            const std::uint8_t mask = static_cast<std::uint8_t>(
                1u << (7u - static_cast<unsigned>(bit & 7u)));
            std::uint8_t& target = bytes[static_cast<std::size_t>(bit >> 3u)];
            const bool set = (byte & (1u << (7u - bitIndex))) != 0u;
            target = set ? static_cast<std::uint8_t>(target | mask)
                         : static_cast<std::uint8_t>(target & ~mask);
        }
    }
    return true;
}

struct LayerHandleFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t handleStartBit {0};
};

bool makeAc1018PlusLayerHandleFrame(DRW::Version version,
                                    LayerHandleFrame& frame,
                                    bool includeBodyTargets = true,
                                    DRW_LW_Conv::lineWidth lineWeight =
                                        DRW_LW_Conv::widthDefault,
                                    bool typedUnknownNull = false) {
    if (version < DRW::AC1018)
        return false;
    DRW_Layer layer;
    layer.handle = 0x100u;
    layer.name = "LAYER0";
    layer.lWeight = lineWeight;
    if (includeBodyTargets) {
        layer.xrefBlockHandle.ref = 0x21u;
        layer.plotStyleHandle.ref = 0x31u;
        layer.lTypeH.ref = 0x51u;
        if (version > DRW::AC1018)
            layer.materialHandle.ref = 0x41u;
        if (version >= DRW::AC1027)
            layer.unknownHandle.ref = 0x61u;
    }
    if (typedUnknownNull && version >= DRW::AC1027) {
        layer.unknownHandle.ref = 0u;
        layer.unknownHandle.code = DRW::DwgHardPointer;
    }
    dwgBufferW body, strings, handles;
    if (!layer.encodeDwg(version, &body, &strings, &handles))
        return false;

    dwgBufferW object;
    object.putObjType(version, DRW::DwgLayerObjectType);
    const bool explicitObjectSize =
        version > DRW::AC1014 && version < DRW::AC1024;
    const std::uint64_t objectSizeBit = object.bitCount();
    if (explicitObjectSize)
        object.putRawLong32(0u);
    dwgHandle own;
    own.code = DRW::DwgHardPointer;
    own.rawCode = own.code;
    own.ref = layer.handle;
    own.ref64 = own.ref;
    own.size = 2u;
    object.putHandle(own);
    object.putBitShort(0u); // EED size
    object.putBitLong(0); // reactors
    object.putBit(0u); // xdictionary handle is present
    if (version > DRW::AC1024)
        object.putBit(0u); // no AC1027 DS data
    appendBits(object, body);

    if (version > DRW::AC1018) {
        object.alignToByte();
        strings.alignToByte();
        object.putBytes(strings.data().data(), strings.size());
        for (int i = 0; i < 7; ++i)
            object.putBit(0u);
        object.putRawShort16(
            static_cast<std::uint16_t>(strings.size() * 8u + 7u));
        object.putBit(1u);
    }
    if (explicitObjectSize)
        object.patchRawLong32AtBit(
            objectSizeBit, static_cast<std::uint32_t>(object.bitCount()));
    frame.handleStartBit = object.bitCount();
    handles.alignToByte();
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    if (!object.isGood() || !strings.isGood() || !handles.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

struct AcShHistoryFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

struct MeshDwgFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

bool makeMeshDwgFrame(std::uint32_t creaseCount, MeshDwgFrame& frame,
                      bool includeFace = false,
                      std::int32_t faceVertexCount = 3,
                      std::uint8_t trailingFlags = 1u) {
    if (trailingFlags > 3u)
        return false;
    constexpr DRW::Version version = DRW::AC1024;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), full(&codec), handles(&codec);

    MeshCodecProbe source;
    source.handle = 0xA300u;
    if (!source.encodeCommonPrefix(version, &body, &strings))
        return false;

    // Generated, bounded AC1024 SubDMesh body: two vertices, no faces, and
    // one level-0 edge by default. The malformed control deliberately declares
    // two crease values for that one edge. An optional face exercises the
    // bounded face-record vector path; its count can be reduced to construct
    // a malformed face-count control.
    body.putBitShort(2u); // mesh version
    body.putBit(0u); // blend crease
    body.putBitLong(0); // subdivision level
    body.putBitLong(includeFace ? 3 : 2); // level-0 vertex count
    body.put3BitDouble(DRW_Coord{0.0, 0.0, 0.0});
    body.put3BitDouble(DRW_Coord{1.0, 0.0, 0.0});
    if (includeFace)
        body.put3BitDouble(DRW_Coord{0.0, 1.0, 0.0});
    body.putBitLong(includeFace ? faceVertexCount + 1 : 0); // face stream item count
    if (includeFace) {
        body.putBitLong(faceVertexCount);
        for (std::int32_t index = 0; index < faceVertexCount; ++index)
            body.putBitLong(index % 3);
    }
    body.putBitLong(1); // level-0 edge count
    body.putBitLong(0);
    body.putBitLong(1);
    body.putBitLong(static_cast<std::int32_t>(creaseCount));
    for (std::uint32_t index = 0; index < creaseCount; ++index)
        body.putBitDouble(index == 0u ? 0.25 : 0.75);
    body.putBit(trailingFlags & 1u); // unknown_b1
    body.putBit((trailingFlags >> 1u) & 1u); // unknown_b2

    if (!source.encodeDwgEntHandle(version, &body, &handles)
        || !body.isGood())
        return false;
    body.alignToByte();
    full.putBytes(body.data().data(), body.size());

    // Empty R2007+ string stream: seven framing bits, a size of seven bits,
    // and a present flag. This locates the object-body end before the footer.
    for (int bit = 0; bit < 7; ++bit)
        full.putBit(0u);
    full.putRawShort16(7u);
    full.putBit(1u);
    full.alignToByte();

    handles.alignToByte();
    if (!full.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    full.putBytes(handles.data().data(), handles.size());
    if (!full.isGood())
        return false;
    frame.bytes = full.data();
    return true;
}

bool makeAcShBoxFrame(DRW::Version version, std::uint8_t colorMethod,
                      std::uint16_t colorIndex, std::int32_t rgb,
                      std::uint16_t reservedIndex,
                      const UTF8STRING& colorName,
                      const UTF8STRING& colorBookName,
                      AcShHistoryFrame& frame,
                      std::uint8_t flagsOverride = 0xFFu) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), object(&codec), handles(&codec);

    // Generated AcDbEvalExpr prefix with no optional evaluated value.
    body.putBitLong(0);
    body.putBitLong(33);
    body.putBitLong(329);
    body.putSBitShort(0);
    body.putBitLong(1);

    body.putBitLong(33); // AcDbShHistoryNode major
    body.putBitLong(329); // AcDbShHistoryNode minor
    for (std::size_t index = 0; index < 16u; ++index)
        body.putBitDouble(index % 5u == 0u ? 1.0 : 0.0);

    body.putBitShort(reservedIndex);
    std::uint32_t colorPayload = 0;
    switch (colorMethod) {
    case dwgColor::BYLAYER:
    case dwgColor::BYBLOCK:
        colorPayload = 0;
        break;
    case dwgColor::RGB:
        if (rgb < 0 || rgb > 0xFFFFFF)
            return false;
        colorPayload = static_cast<std::uint32_t>(rgb);
        break;
    case dwgColor::ACI:
        if (colorIndex == 0u || colorIndex > 255u)
            return false;
        colorPayload = colorIndex;
        break;
    case dwgColor::FOREGROUND:
        colorPayload = 7u;
        break;
    default:
        return false;
    }
    body.putBitLong(static_cast<std::int32_t>(
        (static_cast<std::uint32_t>(colorMethod) << 24u) | colorPayload));
    const std::uint8_t nameFlags = static_cast<std::uint8_t>(
        (colorName.empty() ? 0u : 1u)
        | (colorBookName.empty() ? 0u : 2u));
    const std::uint8_t flags = flagsOverride == 0xFFu
        ? nameFlags : flagsOverride;
    body.putRawChar8(flags);
    if ((flags & 1u) != 0u)
        strings.putVariableText(version, colorName);
    if ((flags & 2u) != 0u)
        strings.putVariableText(version, colorBookName);

    body.putBitLong(3); // history-node value
    body.putBitLong(33); // BOX action major
    body.putBitLong(329); // BOX action minor
    body.putBitDouble(5.0);
    body.putBitDouble(6.0);
    body.putBitDouble(7.0);

    object.putObjType(version, 521u); // synthetic object type for direct parser coverage
    dwgHandle ownHandle;
    ownHandle.ref = 0xA100u;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
    appendBits(object, body);
    object.alignToByte();

    strings.alignToByte();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    const std::uint64_t stringBitSize = strings.size() * 8u + 7u;
    if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    object.putBit(1u); // bounded R2007+ string stream
    object.alignToByte();

    const auto putHandle = [&handles](std::uint8_t code, std::uint32_t ref) {
        dwgHandle value;
        value.code = code;
        value.size = 2;
        value.ref = ref;
        value.ref64 = ref;
        handles.putHandle(value);
    };
    putHandle(DRW::DwgSoftPointer, 0xA200u); // common owner
    putHandle(DRW::DwgHardPointer, 0xA201u); // history-node material
    putHandle(DRW::DwgHardPointer, 0xCAFEu); // following-field sentinel
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

void appendLiteralGeoCivilTail(dwgBufferW& tail, bool hasCivilData,
                               bool truncateLastValue) {
    // Literal ODA §20.4.78 field order. Values are deliberately distinctive
    // while the reserved vectors retain their documented zero controls.
    tail.putBit(hasCivilData ? 1u : 0u);
    tail.putBit(0u);
    for (const double value : {11.25, 22.5, 33.75, 44.125})
        tail.putRawDouble(value);
    tail.putBitLong(0);
    tail.putBitLong(0);
    for (int i = 0; i < 4; ++i)
        tail.putRawDouble(0.0);
    tail.putBit(0u);
    tail.putBitDouble(30.0);
    tail.putBitDouble(M_PI / 6.0);
    tail.putBitLong(3);
    tail.putBitDouble(2.75);
    tail.putBit(1u);
    tail.putBitDouble(123.5);
    if (!truncateLastValue)
        tail.putBitDouble(456.75);
}

void setLiteralGeoCivilTail(DRW_GeoData& geoData, bool hasCivilData = true) {
    geoData.m_civilTail.m_present = true;
    geoData.m_civilTail.m_hasCivilData = hasCivilData;
    geoData.m_civilTail.m_reservedFlag1 = false;
    geoData.m_civilTail.m_referenceCoordinates =
        {{11.25, 22.5, 33.75, 44.125}};
    geoData.m_civilTail.m_reservedLongs = {{0, 0}};
    geoData.m_civilTail.m_reservedCoordinates = {{0.0, 0.0, 0.0, 0.0}};
    geoData.m_civilTail.m_reservedFlag2 = false;
    geoData.m_civilTail.m_northDirectionDegrees = 30.0;
    geoData.m_civilTail.m_northDirectionRadians = M_PI / 6.0;
    geoData.m_civilTail.m_scaleEstimationMethod = 3;
    geoData.m_civilTail.m_userSpecifiedScaleFactor = 2.75;
    geoData.m_civilTail.m_enableSeaLevelCorrection = true;
    geoData.m_civilTail.m_seaLevelElevation = 123.5;
    geoData.m_civilTail.m_coordinateProjectionRadius = 456.75;
}

bool equalBitRange(const dwgBufferW& left, std::uint64_t leftOffset,
                   const dwgBufferW& right, std::uint64_t rightOffset,
                   std::uint64_t length) {
    if (leftOffset > left.bitCount() || rightOffset > right.bitCount()
        || length > left.bitCount() - leftOffset
        || length > right.bitCount() - rightOffset)
        return false;
    for (std::uint64_t index = 0; index < length; ++index) {
        const auto bitAt = [](const dwgBufferW& buffer, std::uint64_t bit) {
            return static_cast<std::uint8_t>(
                (buffer.data()[static_cast<std::size_t>(bit / 8u)]
                 >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
        };
        if (bitAt(left, leftOffset + index)
            != bitAt(right, rightOffset + index))
            return false;
    }
    return true;
}

bool makeLiteralGeoDataFrame(DRW::Version targetVersion,
                             std::int32_t objectVersion, bool includeMesh,
                             bool includeCivilTail, bool hasCivilData,
                             bool truncateLastTailValue, GeoDataFrame& frame) {
    GeoDataCodecProbe geoData;
    geoData.handle = 0xA100u;
    geoData.parentHandle = 0xA200u;
    geoData.setDwgCommonObjectState(0, 1, false);
    geoData.m_version = objectVersion;
    geoData.m_hostBlockHandle = 0xA300u;
    geoData.m_coordinatesType = 2;
    geoData.m_designPoint = DRW_Coord{101.25, 202.5, 303.75};
    geoData.m_referencePoint = DRW_Coord{10.5, 20.25, 30.75};
    geoData.m_upDirection = DRW_Coord{0.0, 0.0, 1.0};
    geoData.m_northDirection = DRW_Coord{0.25, 0.75, 0.0};
    geoData.m_horizontalUnitScale = 1.125;
    geoData.m_horizontalUnits = 4;
    geoData.m_verticalUnitScale = 2.25;
    geoData.m_verticalUnits = 7;
    geoData.m_scaleEstimationMethod = objectVersion == 1 ? 1 : 2;
    geoData.m_userSpecifiedScaleFactor = 1.75;
    geoData.m_enableSeaLevelCorrection = true;
    geoData.m_seaLevelElevation = 8.5;
    geoData.m_coordinateProjectionRadius = 16.25;
    geoData.m_coordinateSystemDefinition = "LOCAL_COORD_SYS";
    geoData.m_geoRssTag = "LOCAL_GEO_TAG";
    geoData.m_observationFromTag = "FROM_TAG";
    geoData.m_observationToTag = "TO_TAG";
    geoData.m_observationCoverageTag = "COVERAGE_TAG";
    if (includeMesh) {
        geoData.m_points.push_back({DRW_Coord{1.5, 2.5, 0.0},
                                    DRW_Coord{3.5, 4.5, 0.0}});
        geoData.m_faces.push_back({0, 1, 2});
    }

    // Use the production encoder only for the common GEODATA prefix and
    // pre-tail body. The literal tail below is separately authored, making
    // this a reader control rather than a writer/readback tautology.
    dwgBufferW baseBody;
    dwgBufferW strings;
    dwgBufferW handles;
    if (!geoData.encodeDwg(DRW::AC1032, &baseBody, &strings, &handles))
        return false;

    dwgBufferW full;
    full.putObjType(targetVersion, DRW_GeoData::kDwgClassNum);
    std::size_t objectSizeBit = 0;
    const bool hasLegacyObjectSize =
        targetVersion > DRW::AC1014 && targetVersion < DRW::AC1024;
    if (hasLegacyObjectSize) {
        objectSizeBit = full.bitCount();
        full.putRawLong32(0u);
    }
    dwgHandle ownHandle;
    ownHandle.code = 0;
    ownHandle.size = 2;
    ownHandle.ref = geoData.handle;
    ownHandle.ref64 = geoData.handle;
    full.putHandle(ownHandle);
    full.putBitShort(0u); // no EED
    full.putBitLong(0);   // no persistent reactors
    if (targetVersion > DRW::AC1015)
        full.putBit(1u); // no extension-dictionary handle follows
    if (targetVersion > DRW::AC1024)
        full.putBit(0u); // no data-storage payload

    appendBits(full, baseBody);
    frame.civilTailStartBit = full.bitCount();
    dwgBufferW literalTail;
    if (includeCivilTail)
        appendLiteralGeoCivilTail(literalTail, hasCivilData,
                                  truncateLastTailValue);
    appendBits(full, literalTail);
    frame.bodyEndBit = full.bitCount();

    full.alignToByte();
    strings.alignToByte();
    if (targetVersion > DRW::AC1018) {
        if (!strings.data().empty()) {
            full.putBytes(strings.data().data(), strings.size());
            for (int bit = 0; bit < 7; ++bit)
                full.putBit(0u);
            const std::uint64_t stringBitSize =
                static_cast<std::uint64_t>(strings.size()) * 8u + 7u;
            if (stringBitSize > 0x7fffu)
                return false;
            full.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
            full.putBit(1u);
        } else if (targetVersion >= DRW::AC1024) {
            for (int bit = 0; bit < 7; ++bit)
                full.putBit(0u);
            full.putRawShort16(0u);
            full.putBit(0u);
        }
    }
    full.alignToByte();
    if (!full.isGood())
        return false;
    if (hasLegacyObjectSize)
        full.patchRawLong32AtBit(objectSizeBit,
                                 static_cast<std::uint32_t>(full.bitCount()));

    dwgHandle followingHandle;
    followingHandle.code = DRW::DwgSoftPointer;
    followingHandle.size = 2;
    followingHandle.ref = 0xA400u;
    followingHandle.ref64 = followingHandle.ref;
    handles.putHandle(followingHandle);
    handles.alignToByte();
    frame.handleStartBit = full.bitCount();
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    full.putBytes(handles.data().data(), handles.size());
    if (!full.isGood())
        return false;
    frame.bytes = full.data();
    return true;
}

const std::vector<DRW::Version> kVersions {
    DRW::AC1015, DRW::AC1018, DRW::AC1021,
    DRW::AC1024, DRW::AC1027, DRW::AC1032};

enum class StyleField { Long, Short, Double, Color, Bit, Text };
struct StyleSlot {
    StyleField field;
    const char* name;
};
// Decoder/model order, not a normative DXF group-code map. Names are kept
// beside primitive families so the synthetic vector checks cannot silently
// lose one of the 58 typed destinations.
const std::array<StyleSlot, 58> kStyleSlots{{
    {StyleField::Long, "faceLightingModel"},
    {StyleField::Long, "faceLightingQuality"},
    {StyleField::Long, "faceColorMode"},
    {StyleField::Short, "faceModifier"},
    {StyleField::Double, "faceOpacity"},
    {StyleField::Double, "faceSpecular"},
    {StyleField::Color, "faceMonoColor"},
    {StyleField::Long, "edgeModel"},
    {StyleField::Long, "edgeStyle"},
    {StyleField::Color, "edgeIntersectionColor"},
    {StyleField::Color, "edgeObscuredColor"},
    {StyleField::Long, "edgeObscuredLtype"},
    {StyleField::Long, "edgeIntersectionLtype"},
    {StyleField::Double, "edgeCreaseAngle"},
    {StyleField::Long, "edgeModifier"},
    {StyleField::Color, "edgeColor"},
    {StyleField::Double, "edgeOpacity"},
    {StyleField::Long, "edgeWidth"},
    {StyleField::Long, "edgeOverhang"},
    {StyleField::Long, "edgeJitter"},
    {StyleField::Color, "edgeSilhouetteColor"},
    {StyleField::Long, "edgeSilhouetteWidth"},
    {StyleField::Long, "edgeHaloGap"},
    {StyleField::Long, "edgeIsolines"},
    {StyleField::Bit, "edgeDoHidePrecision"},
    {StyleField::Long, "displaySettings"},
    {StyleField::Double, "displayBrightness"},
    {StyleField::Long, "displayShadowType"},
    {StyleField::Bit, "bProp1c"},
    {StyleField::Bit, "bProp1d"},
    {StyleField::Bit, "bProp1e"},
    {StyleField::Bit, "bProp1f"},
    {StyleField::Bit, "bProp20"},
    {StyleField::Bit, "bProp21"},
    {StyleField::Bit, "bProp22"},
    {StyleField::Bit, "bProp23"},
    {StyleField::Bit, "bProp24"},
    {StyleField::Long, "blProp25"},
    {StyleField::Double, "bdProp26"},
    {StyleField::Double, "bdProp27"},
    {StyleField::Long, "blProp28"},
    {StyleField::Color, "cProp29"},
    {StyleField::Long, "blProp2a"},
    {StyleField::Long, "blProp2b"},
    {StyleField::Color, "cProp2c"},
    {StyleField::Bit, "bProp2d"},
    {StyleField::Long, "blProp2e"},
    {StyleField::Long, "blProp2f"},
    {StyleField::Long, "blProp30"},
    {StyleField::Bit, "bProp31"},
    {StyleField::Long, "blProp32"},
    {StyleField::Color, "cProp33"},
    {StyleField::Double, "bdProp34"},
    {StyleField::Long, "edgeWiggle"},
    {StyleField::Text, "strokes"},
    {StyleField::Bit, "bProp37"},
    {StyleField::Double, "bdProp38"},
    {StyleField::Double, "bdProp39"}
}};
const std::array<std::uint16_t, 8> kStyleColorIndexes{{7, 256, 0, 0, 0, 5, 0, 7}};
const std::array<std::uint32_t, 8> kStyleColorWords{{
    0xC2FFFFFFu, 0xC3000007u, 0xC8000000u, 0xC5000007u,
    0xC0000000u, 0xC20000FFu, 0xC1000000u, 0xC3000005u}};

std::uint16_t styleCompanion(std::size_t index) {
    return index == 57u ? 0xFFFFu : static_cast<std::uint16_t>(index % 3u);
}

double visualStyleSlotValue(const DRW_VisualStyleBody& body,
                            std::size_t index) {
    switch (index) {
    case 0: return body.faceLightingModel;
    case 1: return body.faceLightingQuality;
    case 2: return body.faceColorMode;
    case 3: return body.faceModifier;
    case 4: return body.faceOpacity;
    case 5: return body.faceSpecular;
    case 6: return body.faceMonoColor;
    case 7: return body.edgeModel;
    case 8: return body.edgeStyle;
    case 9: return body.edgeIntersectionColor;
    case 10: return body.edgeObscuredColor;
    case 11: return body.edgeObscuredLtype;
    case 12: return body.edgeIntersectionLtype;
    case 13: return body.edgeCreaseAngle;
    case 14: return body.edgeModifier;
    case 15: return body.edgeColor;
    case 16: return body.edgeOpacity;
    case 17: return body.edgeWidth;
    case 18: return body.edgeOverhang;
    case 19: return body.edgeJitter;
    case 20: return body.edgeSilhouetteColor;
    case 21: return body.edgeSilhouetteWidth;
    case 22: return body.edgeHaloGap;
    case 23: return body.edgeIsolines;
    case 24: return body.edgeDoHidePrecision ? 1.0 : 0.0;
    case 25: return body.displaySettings;
    case 26: return body.displayBrightness;
    case 27: return body.displayShadowType;
    case 28: return body.bProp1c ? 1.0 : 0.0;
    case 29: return body.bProp1d ? 1.0 : 0.0;
    case 30: return body.bProp1e ? 1.0 : 0.0;
    case 31: return body.bProp1f ? 1.0 : 0.0;
    case 32: return body.bProp20 ? 1.0 : 0.0;
    case 33: return body.bProp21 ? 1.0 : 0.0;
    case 34: return body.bProp22 ? 1.0 : 0.0;
    case 35: return body.bProp23 ? 1.0 : 0.0;
    case 36: return body.bProp24 ? 1.0 : 0.0;
    case 37: return body.blProp25;
    case 38: return body.bdProp26;
    case 39: return body.bdProp27;
    case 40: return body.blProp28;
    case 41: return body.cProp29;
    case 42: return body.blProp2a;
    case 43: return body.blProp2b;
    case 44: return body.cProp2c;
    case 45: return body.bProp2d ? 1.0 : 0.0;
    case 46: return body.blProp2e;
    case 47: return body.blProp2f;
    case 48: return body.blProp30;
    case 49: return body.bProp31 ? 1.0 : 0.0;
    case 50: return body.blProp32;
    case 51: return body.cProp33;
    case 52: return body.bdProp34;
    case 53: return body.edgeWiggle;
    case 55: return body.bProp37 ? 1.0 : 0.0;
    case 56: return body.bdProp38;
    case 57: return body.bdProp39;
    default: return std::numeric_limits<double>::quiet_NaN();
    }
}

double literalStyleSlotValue(std::size_t index) {
    switch (kStyleSlots[index].field) {
    case StyleField::Long:
        return index == 23u ? 3.0 : static_cast<double>(index + 17u);
    case StyleField::Short:
        return static_cast<double>(index + 17u);
    case StyleField::Double:
        return static_cast<double>(index + 1u) / 8.0;
    case StyleField::Bit:
        return static_cast<double>(index & 1u);
    case StyleField::Color:
    case StyleField::Text:
        break;
    }
    return std::numeric_limits<double>::quiet_NaN();
}

void literalStyleBody(DRW::Version version, dwgBufferW& body,
                       dwgBufferW& strings, bool truncatedCompanion = false,
                       std::int32_t isolines = 3) {
    // An authored field/type vector for the existing decoder order, not a
    // claim that every deliberately distinctive property is producer-valid.
    strings.putVariableText(version, "literal-visual-style");
    body.putBitLong(1);
    body.putBitShort(2);
    body.putBit(1u);
    const auto count = version >= DRW::AC1027 ? 58u : 28u;
    std::size_t color = 0;
    for (std::size_t i = 0; i < count; ++i) {
        switch (kStyleSlots[i].field) {
        case StyleField::Long: body.putBitLong(i == 23u ? isolines : static_cast<int>(i + 17u)); break;
        case StyleField::Short: body.putBitShort(static_cast<std::uint16_t>(i + 17u)); break;
        case StyleField::Double: body.putBitDouble(static_cast<double>(i + 1u) / 8.0); break;
        case StyleField::Bit: body.putBit(static_cast<std::uint8_t>(i & 1u)); break;
        case StyleField::Text: strings.putVariableText(version, "local-strokes.tif"); break;
        case StyleField::Color:
            body.putBitShort(kStyleColorIndexes[color]);
            body.putBitLong(static_cast<std::int32_t>(kStyleColorWords[color]));
            body.putRawChar8(color == 0u ? 3u : 0u);
            if (color == 0u) {
                strings.putVariableText(version, "STYLE-\xCE\xA9");
                strings.putVariableText(version, "LOCAL_BOOK");
            }
            ++color;
            break;
        }
        if (truncatedCompanion && i + 1u == count) {
            body.putBit(0u); body.putBit(0u); body.putRawChar8(0x34u);
        } else {
            body.putBitShort(styleCompanion(i));
        }
    }
}

void literalAc1021VisualStyleBody(dwgBufferW& body, dwgBufferW& strings) {
    strings.putVariableText(DRW::AC1021, "literal-ac1021-visual-style");
    body.putBitLong(8); // type
    body.putBitLong(2); // faceLightingModel
    body.putBitLong(1); // faceLightingQuality
    body.putBitLong(3); // faceColorMode
    body.putBitDouble(0.625);
    body.putBitDouble(4.5);
    const auto putColor = [&body](std::uint32_t rawRgb) {
        body.putBitShort(0); // CMC color index
        body.putBitLong(static_cast<std::int32_t>(rawRgb));
        body.putRawChar8(0); // no color/book names
    };
    putColor(0xC2FFFFFFu);
    body.putBitLong(2); // faceModifier
    body.putBitLong(1); // edgeModel
    body.putBitLong(4); // edgeStyle
    putColor(0xC3000007u);
    putColor(0xC8000000u);
    body.putBitLong(1); // edgeObscuredLtype
    body.putBitDouble(1.0); // edgeCreaseAngle
    body.putBitLong(8); // edgeModifier
    putColor(0xC2787878u);
    body.putBitDouble(0.875); // edgeOpacity
    body.putBitShort(1); // edgeWidth
    body.putBitShort(2); // edgeOverhang
    body.putBitLong(3); // edgeJitter
    putColor(0xC2808080u);
    body.putBitShort(4); // edgeSilhouetteWidth
    body.putRawChar8(5); // edgeHaloGap
    body.putBitShort(6); // edgeIsolines
    body.putBit(1); // edgeDoHidePrecision
    body.putBitShort(2); // edgeStyleApply
    body.putBitShort(7); // edgeIntersectionLtype
    body.putBitLong(9); // displaySettings
    body.putBitLong(10); // displayBrightness
    body.putBitLong(1); // displayShadowType
    body.putBitDouble(12.5); // R2007 reserved field 45
    body.putBit(1); // internalOnly
}

struct VisualStyleFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits{0};
};

VisualStyleFrame styleFrame(DRW::Version version, const dwgBufferW& body,
                         const dwgBufferW& strings, const dwgBufferW& handles) {
    dwgBufferW full;
    full.putObjType(version, DRW_VisualStyle::kDwgClassNum);
    const bool hasExplicitObjectSize =
        version > DRW::AC1014 && version < DRW::AC1024;
    const std::size_t objectSizeBit = full.bitCount();
    if (hasExplicitObjectSize)
        full.putRawLong32(0u);
    dwgHandle own;
    own.ref = 0xA100u;
    full.putHandle(own);
    full.putBitShort(0u);
    full.putBitLong(1);
    full.putBit(0u); // An extension dictionary follows the reactor.
    if (version > DRW::AC1024) full.putBit(0u);
    appendBits(full, body);
    full.alignToByte();
    dwgBufferW text = strings;
    text.alignToByte();
    full.putBytes(text.data().data(), text.size());
    for (int i = 0; i < 7; ++i) full.putBit(0u);
    full.putRawShort16(static_cast<std::uint16_t>(text.size() * 8u + 7u));
    full.putBit(1u);
    if (hasExplicitObjectSize)
        full.patchRawLong32AtBit(
            objectSizeBit, static_cast<std::uint32_t>(full.bitCount()));
    dwgBufferW links = handles;
    links.alignToByte();
    VisualStyleFrame result;
    result.handleBits = static_cast<std::uint32_t>(links.bitCount());
    full.putBytes(links.data().data(), links.size());
    result.bytes = full.data();
    return result;
}

struct BackgroundFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t objectEndBit {0};
};

struct ObjectContextFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t bodyStartBit {0};
    std::uint64_t bodyEndBit {0};
    std::uint64_t objectEndBit {0};
};

void testPersistentManagerExactFooter(TestContext& t) {
    using namespace persistent_manager_test;
    using Status = DRW_AssociativePrefixStatus::ParseStatus;
    const auto check = [&t](const Options& options, bool expectedRead,
                            bool expectedComplete, const char* label) {
        Frame frame;
        const bool built = makeFrame(options, frame);
        t.expect(built, std::string(label) + " vector builds from scratch");
        if (!built)
            return;
        DRW_TextCodec codec;
        codec.setVersion(options.version, false);
        dwgBuffer input(frame.payload.data(), frame.payload.size(), &codec);
        AssociativeCodecProbe parsed("ACDBPERSSUBENTMANAGER");
        const bool read = parsed.parseDwg(options.version, &input, frame.handleBits);
        t.expect(read == expectedRead && input.isGood() == expectedRead,
                 std::string(label) + " has the intended bounded read disposition");
        if (expectedRead) {
            const bool prefixMatches = parsed.m_prefixStatuses.size() == 1u
                && parsed.m_prefixStatuses[0].m_status
                    == (expectedComplete ? Status::Complete : Status::Partial)
                && parsed.m_prefixStatuses[0].m_startBit == frame.bodyStartBit
                && parsed.m_prefixStatuses[0].m_bitSize == frame.scalarEndBit - frame.bodyStartBit
                && parsed.m_prefixStatuses[0].m_decodedValueCount
                    == options.steps.size() + options.subentities.size()
                && parsed.m_prefixStatuses[0].m_decodedCountValue
                    == (expectedComplete ? options.subentityCount : -1);
            t.expect(prefixMatches && parsed.m_classVersion == 2u
                         && parsed.m_persistentSteps == std::vector<std::uint32_t>{3u, 4u}
                         && parsed.m_persistentAssocSubentityCount
                              == static_cast<std::uint32_t>(options.associationSubentities)
                         && parsed.m_persistentSubentityIds
                              == std::vector<std::uint32_t>(options.subentities.begin(), options.subentities.end())
                         && parsed.parentHandle == 0xCu
                         && parsed.reactorHandles == std::vector<std::uint32_t>{0xCu}
                         && input.getPosition() * 8u + input.getBitPos()
                                == frame.scalarEndBit,
                     std::string(label) + " preserves prefix, owner/reactor, and exact pre-footer cursor");
            if (!expectedComplete)
                t.expect(!parsed.m_prefixStatuses[0].m_sourceAssumption.empty(),
                         "Abbreviated source profile is explicitly recorded, not complete semantics");
        } else {
            t.expect(parsed.m_classVersion == 0u && parsed.m_persistentSteps.empty()
                         && parsed.m_prefixStatuses.empty(),
                     std::string(label) + " cannot leak partial typed fields on failure");
        }
    };

    Options options;
    check(options, true, false, "AC1021 source eight-scalar profile");
    options.hasSubentityCount = true;
    check(options, true, true, "AC1021 explicit zero final count");
    options.version = DRW::AC1024;
    check(options, true, true, "AC1024 explicit zero final count");
    options = Options{};
    options.version = DRW::AC1024;
    check(options, true, false,
          "AC1024 exact abbreviated source prefix remains partial");
    options = Options{};
    options.hasSubentityCount = true;
    options.associationSubentities = 2;
    options.subentityCount = 2;
    options.subentities = {11, 12};
    check(options, true, true, "Explicit subentity scalars stay distinct from common handles");
    for (const auto version : {DRW::AC1027, DRW::AC1032}) {
        options = Options{};
        options.version = version;
        check(options, false, false, "Later-version omitted count is not the observed R21 profile");
    }
    for (const int classVersion : {1, 3}) {
        options = Options{};
        options.classVersion = classVersion;
        check(options, false, false, "Wrong class version cannot use abbreviated profile");
    }
    options = Options{};
    options.associationSubentities = 1;
    check(options, false, false, "Nonzero association subentities require the final vector");
    options = Options{};
    options.unknown0 = 1;
    check(options, false, false, "Unobserved prefix cannot use abbreviated profile");
    options = Options{};
    options.unknown2 = 3;
    check(options, false, false, "Unobserved second prefix cannot use abbreviated profile");
    options = Options{};
    options.steps.pop_back();
    check(options, false, false, "Truncated step vector remains an error");
    for (const std::int32_t count : {-1, std::numeric_limits<std::int32_t>::max()}) {
        options = Options{};
        options.stepCount = count;
        check(options, false, false, "Malformed step count remains an error");
    }
    options = Options{};
    options.singleCountBit = true;
    check(options, false, false, "One-bit count cannot borrow the string-presence bit");
}

struct AssociativeActionFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t bodyStartBit {0};
    std::uint64_t valueCodeStartBit {0};
    std::uint64_t bodySentinelBit {0};
};

struct AssociativeDimensionDependencyBodyFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t bodyStartBit {0};
};

struct AssociativeDependencyFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t bodyStartBit {0};
    std::uint64_t valueDependencyStartBit {0};
    std::uint64_t valueCodeStartBit {0};
    std::uint64_t valueEndBit {0};
};

bool makeAssociativeDependencyFrame(
        bool isReadDependency, bool isWriteDependency,
        bool isAttachedToObject, bool isDelegatingToOwningAction,
        bool namePresent, const UTF8STRING& name, std::int32_t bodyId,
        AssociativeDependencyFrame& frame, bool malformedName = false,
        bool includeSentinels = true,
        std::array<std::uint8_t, 4> dependencyHandleCodes = {{
            DRW::DwgSoftPointer, DRW::DwgSoftPointer,
            DRW::DwgSoftPointer, DRW::DwgHardOwnership}},
        bool includeValueDependencyFields = false,
        std::int32_t valueDependencyClassVersion = 0,
        const UTF8STRING& valueDependencyName = UTF8STRING(),
        std::int16_t valueCode = 90,
        std::int32_t valueInt32 = 42,
        double valueReal = 42.0) {
    const DRW::Version version = DRW::AC1024;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);
    std::uint64_t valueDependencyStartOffset = 0u;
    std::uint64_t valueCodeStartOffset = 0u;
    std::uint64_t valueEndOffset = 0u;

    body.putBitShort(2u); // dependency class version
    body.putBitLong(0x123456); // status
    body.putBit(isReadDependency ? 1u : 0u);
    body.putBit(isWriteDependency ? 1u : 0u);
    body.putBit(isAttachedToObject ? 1u : 0u);
    body.putBit(isDelegatingToOwningAction ? 1u : 0u);
    body.putBitLong(17); // order
    body.putBit(namePresent ? 1u : 0u);
    if (namePresent) {
        if (malformedName)
            strings.putBitShort(512); // truncated detached UTF-16 string
        else
            strings.putVariableText(version, name);
    }
    body.putBitLong(bodyId);
    if (includeValueDependencyFields) {
        valueDependencyStartOffset = body.bitCount();
        body.putBitShort(static_cast<std::int16_t>(
            valueDependencyClassVersion));
        strings.putVariableText(version, valueDependencyName);
        valueCodeStartOffset = body.bitCount();
        body.putBitShort(valueCode);
        if (valueCode == 40)
            body.putBitDouble(valueReal);
        else if (valueCode == 90)
            body.putBitLong(valueInt32);
        else
            return false;
        valueEndOffset = body.bitCount();
    }
    if (includeSentinels && !includeValueDependencyFields)
        body.put3Bits(0b101u);

    object.putObjType(version, 518u);
    dwgHandle objectHandle;
    objectHandle.ref = 0xA100u;
    object.putHandle(objectHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    frame.bodyStartBit = object.bitCount();
    if (includeValueDependencyFields) {
        frame.valueDependencyStartBit =
            frame.bodyStartBit + valueDependencyStartOffset;
        frame.valueCodeStartBit = frame.bodyStartBit + valueCodeStartOffset;
        frame.valueEndBit = frame.bodyStartBit + valueEndOffset;
    }
    appendBits(object, body);
    object.alignToByte();

    std::uint64_t stringBitSize = 0u;
    if (includeValueDependencyFields) {
        stringBitSize = strings.bitCount();
        appendBits(object, strings);
    } else {
        strings.alignToByte();
        object.putBytes(strings.data().data(), strings.size());
        for (int bit = 0; bit < 7; ++bit)
            object.putBit(0u);
        stringBitSize = strings.size() * 8u + 7u;
    }
    if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    object.putBit(1u); // bounded R2007+ string stream

    const auto putHandle = [&handles](std::uint8_t code,
                                      std::uint32_t reference) {
        dwgHandle handle;
        handle.code = code;
        handle.size = 2u;
        handle.ref = reference;
        handle.ref64 = reference;
        handles.putHandle(handle);
    };
    putHandle(DRW::DwgSoftPointer, 0xA200u); // common owner
    putHandle(dependencyHandleCodes[0], 0xA210u); // dependent_on
    putHandle(dependencyHandleCodes[1], 0xA211u); // read_dependency
    putHandle(dependencyHandleCodes[2], 0xA212u); // node
    putHandle(dependencyHandleCodes[3], 0xA213u); // dependency_body
    if (includeSentinels && !includeValueDependencyFields)
        putHandle(DRW::DwgSoftPointer, 0xA214u); // following-handle sentinel
    if (includeValueDependencyFields) {
        while (((object.bitCount() + handles.bitCount()) & 7u) != 0u)
            handles.putBit(1u); // ODA B* alignment padding need not be zero.
    } else {
        handles.alignToByte();
    }
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    frame.bytes = object.data();
    return object.isGood();
}

bool makeAssociativeDimensionDependencyBodyFrame(
        DRW::Version version, std::int16_t dependencyBodyVersion,
        std::int16_t dimBaseVersion, const UTF8STRING& name,
        std::int16_t classVersion,
        AssociativeDimensionDependencyBodyFrame& frame,
        bool malformedName = false) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    body.putBitShort(dependencyBodyVersion);
    body.putBitShort(dimBaseVersion);
    if (malformedName)
        strings.putBitShort(512); // Declares UTF-16 data beyond this stream.
    else
        strings.putVariableText(version, name);
    body.putBitShort(classVersion);
    body.put3Bits(0b101u);

    object.putObjType(version, 1u);
    dwgHandle objectHandle;
    objectHandle.ref = 0xA100u;
    object.putHandle(objectHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
    frame.bodyStartBit = object.bitCount();
    appendBits(object, body);
    object.alignToByte();

    strings.alignToByte();
    object.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    const std::uint64_t stringBitSize = strings.size() * 8u + 7u;
    if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    object.putBit(1u); // bounded R2007+ string stream

    const auto putHandle = [&handles](std::uint8_t code, std::uint32_t ref) {
        dwgHandle handle;
        handle.code = code;
        handle.size = 2;
        handle.ref = ref;
        handle.ref64 = ref;
        handles.putHandle(handle);
    };
    putHandle(DRW::DwgSoftPointer, 0xA200u); // common owner
    putHandle(DRW::DwgSoftPointer, 0xA201u); // following-handle sentinel
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    frame.bytes = object.data();
    return object.isGood();
}
}

// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdwgr.h"
#include "intern/dwg_fixed_handles.h"
#include "intern/dwgwriter32.h"
#include "intern/dwgbuffer.h"
#include "intern/drw_textcodec.h"
#include "lc3_compat_check.cpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <new>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>
#include <iostream>
#include <map>
#include <string>
class DwgBlockRecordXrefWireTestAccess {
public:
    static bool rejected(const dwgWriter15& writer, const DRW_Entity& entity) {
        return writer.targetsWrongStyleKind(entity);
    }
    static bool mlineStyles() {
        DRW_Header header;
        dwgWriter15 writer(nullptr, &header);
        writer.m_writingCtx.mlineStyleMap["CUSTOM"] = 0x123u;
        DRW_MLine line;
        line.styleName = "Custom";
        writer.resolveEntityMlineStyle(line);
        if (line.styleHandle != 0x123u) return false;
        line.styleHandle = 0x456u;
        writer.resolveEntityMlineStyle(line);
        if (line.styleHandle != 0x456u) return false;
        line.styleHandle = 0u;
        line.styleName = "Missing";
        writer.resolveEntityMlineStyle(line);
        return line.styleHandle == 0u;
    }
};

namespace { bool failLongStyleAllocation=false; bool longStyleAllocationTriggered=false; }
void* operator new(std::size_t size) {
    if (failLongStyleAllocation && size>=2049u && size<=2100u) {
        failLongStyleAllocation=false; longStyleAllocationTriggered=true; throw std::bad_alloc();
    }
    if (void* result=std::malloc(size ? size : 1u)) return result;
    throw std::bad_alloc();
}
void operator delete(void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }
namespace {
bool sameHandle(const dwgHandle& a, const dwgHandle& b) {
    return a.code==b.code && a.size==b.size && a.ref==b.ref && a.ref64==b.ref64;
}
class InspectText final : public DRW_Text {
public: std::uint32_t observed=0u; dwgHandle layerHandle() const { return layerH; } dwgHandle ltypeHandle() const { return lTypeH; } std::uint16_t eedPage() const { return dwgEedCodePage; }
protected: bool encodeDwg(DRW::Version v,dwgBufferW* b,std::uint32_t n,dwgBufferW* t,dwgBufferW* h) override {
        observed=styleH.ref; return DRW_Text::encodeDwg(v,b,n,t,h);
    }
};
class InspectRText final : public DRW_RText {
public: std::uint32_t observed=999u;
protected: bool encodeDwg(DRW::Version v,dwgBufferW* b,std::uint32_t n,dwgBufferW* t,dwgBufferW* h) override {
        observed=styleH.ref; return DRW_RText::encodeDwg(v,b,n,t,h);
    }
};
bool arcTextLinks() {
    struct ArcCodec : DRW_ArcAlignedText {
        using DRW_ArcAlignedText::encodeDwg;
        using DRW_ArcAlignedText::parseDwg;
        using DRW_ArcAlignedText::layerH;
    };
    for (const auto version : {DRW::AC1015, DRW::AC1018}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        for (const auto target : {0u, 0xED10u}) {
            ArcCodec source, parsed;
            source.handle = 0xED01;
            source.layerH.ref = 0x12;
            source.m_arcHandle = target;
            source.text = "arc";
            for (const bool detached : {false, true}) {
                dwgBufferW data(&codec), tail(&codec);
                if (!source.encodeDwg(version, &data, 0, nullptr, detached ? &tail : &data))
                    return false;
                const auto& body = data.handleOccurrences();
                const auto& refs = tail.handleOccurrences();
                if (detached ? (body.size() != 1 || refs.size() != 3 || refs[0].code != 3
                        || refs[1].reference != 0x12 || refs[2].code != 4 || refs[2].reference != target)
                    : (body.size() != 4 || body[1].code != (target ? 5 : 0) || body[1].reference != target))
                    return false;
                const auto end = detached ? data.bitCount() : body[2].startBit;
                for (std::size_t i = 0; i < tail.bitCount(); ++i)
                    data.putBit((tail.data()[i / 8] >> (7 - i % 8)) & 1);
                const auto read = [&](std::size_t count, bool valid) {
                    dwgBuffer input(data.data().data(), count, &codec);
                    if (!valid)
                        return !parsed.parseDwg(version, &input) && !input.isGood() && !parsed.m_arcHandle;
                    return parsed.parseDwg(version, &input) && input.isGood() && parsed.m_arcHandle == target
                        && parsed.layerH.ref == 0x12 && !parsed.xDictHandle && parsed.text == source.text;
                };
                if (!read(data.size(), true)) return false;
                data.patchRawLong32AtBit(body.front().startBit - 32, static_cast<std::uint32_t>(end));
                if ((target && !read(data.size() - 1, false)) || !read(data.size(), true)) return false;
                if (target && detached) {
                    const auto start = end + refs.back().startBit;
                    const std::uint8_t owner = 0x32, hard = 0x52;
                    if (!data.patchRawBytesAtBit(start, &owner, 1) || !read(data.size(), false)
                        || !data.patchRawBytesAtBit(start, &hard, 1) || !read(data.size(), true))
                        return false;
                }
            }
        }
    }
    return true;
}
class InspectArcText final : public DRW_ArcAlignedText {
public: std::uint32_t observed=999u;
protected: bool encodeDwg(DRW::Version v,dwgBufferW* b,std::uint32_t n,dwgBufferW* t,dwgBufferW* h) override {
        observed=styleH.ref; return DRW_ArcAlignedText::encodeDwg(v,b,n,t,h);
    }
};
class InspectAttrib final : public DRW_Attrib {
public: std::uint32_t observed=999u;
protected: bool encodeDwg(DRW::Version,dwgBufferW*,std::uint32_t,dwgBufferW*,dwgBufferW*) override { observed=styleH.ref; return false; }
};
class InspectAttdef final : public DRW_Attdef {
public: std::uint32_t observed=999u;
protected: bool encodeDwg(DRW::Version,dwgBufferW*,std::uint32_t,dwgBufferW*,dwgBufferW*) override { observed=styleH.ref; return false; }
};
class InspectMText final : public DRW_MText {
public: std::uint32_t observed=999u;
protected: bool encodeDwg(DRW::Version,dwgBufferW*,std::uint32_t,dwgBufferW*,dwgBufferW*) override { observed=styleH.ref; return false; }
};
class Writer final: public LC3CompatCheck {
public:
    explicit Writer(dwgRW& w,DRW::Version v):out(w),revision(v) {
        style.name="CUSTOM"; style.font="arial.ttf";
        style.xrefBlockHandle.code=DRW::DwgHardPointer;
        style.setDwgCommonObjectState(0,1,false);
        const std::array<std::string,4> names{{"CUSTOM","CuStOm","CUSTOM","MISSING"}};
        for(std::size_t i=0;i<items.size();++i) {
            items[i].style=names[i]; items[i].height=2.; items[i].text=std::to_string(i);
            items[i].basePoint={3.,4.,0.};items[i].secPoint={6.,7.,0.};
            items[i].styleH.code=DRW::DwgHardPointer;
        }
        items[3].style=std::string(2048u,'q');
        items[2].styleH.ref=DRW::DwgStandardTextStyleHandle;
        items[2].styleH.size=1u;
    }
    void writeDwgClasses() override {
        if (revision==DRW::AC1024)
            classesOk=out.registerDwgEntityClassInstance(DRW_RText::kDwgClassNum,0xed00u)
                && out.registerDwgEntityClassInstance(DRW_ArcAlignedText::kDwgClassNum,0xed01u);
        else classesOk=true;
    }
    void writeTextstyles() override { styleOk=out.addTextstyle(&style); }
    void writeEntities() override {
        ok=false;
        auto& first=items[0]; const dwgHandle original=first.styleH;
        first.parentHandle=0x0BADu;
        if(out.writeText(&first) || !sameHandle(first.styleH,original)) return;
        first.parentHandle=DRW::NoHandle;
        auto& longName=items[3]; const auto oldHandle=longName.handle;
        const auto oldLayer=longName.layerHandle(), oldLtype=longName.ltypeHandle(), oldStyle=longName.styleH;
        const auto oldOwner=longName.parentHandle; const auto oldEed=longName.eedPage();
        bool caught=false; failLongStyleAllocation=true; longStyleAllocationTriggered=false;
        try { (void)out.writeText(&longName); } catch (const std::bad_alloc&) { caught=true; }
        failLongStyleAllocation=false;
        if(!caught || !longStyleAllocationTriggered || longName.handle!=oldHandle
           || longName.parentHandle!=oldOwner || longName.eedPage()!=oldEed
           || !sameHandle(longName.layerHandle(),oldLayer) || !sameHandle(longName.ltypeHandle(),oldLtype)
           || !sameHandle(longName.styleH,oldStyle)) { std::cerr<<"allocation control caught="<<caught<<" triggered="<<longStyleAllocationTriggered<<" handle="<<longName.handle<<" old="<<oldHandle<<"\n"; return; }
        for(auto* spoof : {static_cast<DRW_Text*>(&attrib),static_cast<DRW_Text*>(&attdef),static_cast<DRW_Text*>(&mtext)}) {
            spoof->eType=DRW::TEXT;spoof->style="CUSTOM";
            if(out.writeText(spoof) || spoof->styleH.ref!=0u) {std::cerr<<"spoof write unexpected\n"; return;}
        }
        if(attrib.observed!=0u || attdef.observed!=0u || mtext.observed!=0u) {std::cerr<<"spoof observed "<<attrib.observed<<" "<<attdef.observed<<" "<<mtext.observed<<"\n"; return;}
        for(auto& item:items) {
            const dwgHandle before=item.styleH;
            if(!out.writeText(&item) || !sameHandle(item.styleH,before)) return;
        }
        custom.style="CUSTOM"; custom.text="custom-subclass";custom.height=2.;
        if(!out.writeText(&custom) || custom.observed!=style.handle || custom.styleH.ref!=0u) return;
        if(revision==DRW::AC1024) {
            rtext.handle=0xed00u; rtext.style="CUSTOM";rtext.text="rtext";rtext.height=2.;
            arctext.handle=0xed01u; arctext.style="CUSTOM";arctext.text="arctext";arctext.m_radius=3.;
            DRW::DwgObjectFrameReceipt frame;
            if(!out.writeRText(&rtext) || !out.writeArcAlignedText(&arctext)
               || !out.getLastDwgObjectFrame(frame) || frame.occurrences.empty()
               || frame.occurrences.back().token.code != 4u || frame.occurrences.back().token.reference
               || rtext.observed!=0u || arctext.observed!=0u
               || rtext.styleH.ref!=0u || arctext.styleH.ref!=0u) return;
        }
        DRW_Line line;line.basePoint={10.,11.,0.};line.secPoint={12.,13.,0.};
        ok=out.writeLine(&line);
    }
    bool finalizeDwgWrite() override {return styleOk && classesOk && ok;}
    dwgRW& out;DRW::Version revision;DRW_Textstyle style;std::array<InspectText,4> items;InspectText custom;InspectRText rtext;InspectArcText arctext;InspectAttrib attrib;InspectAttdef attdef;InspectMText mtext;bool styleOk=false,classesOk=false,ok=false;
};
class Reader final: public LC3CompatCheck {
public:
    void addTextStyle(const DRW_Textstyle& v) override {styles[v.handle]=v.name;}
    void addText(const DRW_Text& v) override {if(v.text=="0"||v.text=="1"||v.text=="2"||v.text=="3") texts[v.text]=v.styleH.ref;}
    void addLine(const DRW_Line& v) override {if(v.basePoint.x==10. && v.secPoint.y==13.)++lines;}
    std::map<std::uint32_t,std::string> styles;
    std::map<std::string,std::uint32_t> texts;
    int lines=0;
};

class ShapeStyleWriter final : public LC3CompatCheck {
public:
    explicit ShapeStyleWriter(dwgRW& writer, DRW::Version v): out(writer), revision(v) {
        styles[0].handle = 0x887u; styles[1].handle = 0x987u;
        for (auto& style : styles) {
            style.name.clear(); style.flags = 1;
            style.xrefBlockHandle.code = DRW::DwgHardPointer;
            style.setDwgCommonObjectState(0, 1, false);
        }
        styles[0].font = "first.shx"; styles[1].font = "second.shx";
        namedShape.name = "NAMED_SHAPE"; namedShape.flags = 1; namedShape.font = "named.shx";
        namedText.name = "NAMED_TEXT"; namedText.font = "text.ttf";
        failingStyle.flags = 1; failingStyle.font = std::string(2048u, 'q');
        emptyText.handle = 0xabcu;
    }
    void writeDwgClasses() override {
        if (revision == DRW::AC1024)
            classesOk = out.registerDwgEntityClassInstance(DRW_RText::kDwgClassNum, 0xed00u)
                && out.registerDwgEntityClassInstance(DRW_ArcAlignedText::kDwgClassNum, 0xed01u);
    }
    void writeTextstyles() override {
        stylesOk = false;
        if (rejectEmptyText) {
            const auto original = emptyText.handle;
            emptyRejected = !out.addTextstyle(&emptyText) && emptyText.handle == original;
            return;
        }
        if (rejectWrongKind) {
            outerTransaction = out.beginDwgWriteTransaction(true, true, true);
            if (!outerTransaction) return;
        }
        if (injectAllocation) {
            const auto transaction = out.beginDwgWriteTransaction(true, true, true);
            if (!transaction) return;
            bool caught = false;
            failLongStyleAllocation = true; longStyleAllocationTriggered = false;
            try { (void)out.addTextstyle(&failingStyle); }
            catch (const std::bad_alloc&) { caught = true; }
            failLongStyleAllocation = false;
            if (!caught || !longStyleAllocationTriggered || !out.rollbackDwgWriteTransaction(transaction)
                || failingStyle.handle != 0u || failingStyle.name != "" || failingStyle.flags != 1)
                return;
            allocationRolledBack = true;
        }
        DRW_Textstyle badStandard; badStandard.name = "STANDARD"; badStandard.flags = 1;
        badStandard.handle = 0x1357u;
        if (out.addTextstyle(&badStandard) || badStandard.handle != 0x1357u) return;
        stylesOk = out.addTextstyle(&styles[0]) && out.addTextstyle(&styles[1])
            && out.addTextstyle(&namedShape) && out.addTextstyle(&namedText)
            && styles[0].handle != 0u && styles[1].handle != 0u
            && styles[0].handle != styles[1].handle;
        DRW_Textstyle wrongShape; wrongShape.name = "named_shape"; wrongShape.handle = 0x2468u;
        DRW_Textstyle wrongText; wrongText.name = "named_text"; wrongText.flags = 1; wrongText.handle = 0x369au;
        if (out.addTextstyle(&wrongShape) || wrongShape.handle != 0x2468u
            || out.addTextstyle(&wrongText) || wrongText.handle != 0x369au) stylesOk = false;
    }
    void writeBlocks() override {
        blocksOk = false;
        if (!stylesOk || rejectWrongKind) return;
        const auto block = out.defineBlock("SHAPE_STYLE_CONTROL", DRW_Coord(0., 0., 0.));
        if (!block || !out.beginBlockContent(block)) return;
        DRW_Attdef attr;
        attr.tag = "STYLE_CONTROL"; attr.text = "value"; attr.prompt = "prompt"; attr.height = 2.;
        attr.styleH.ref = styles[0].handle;
        if (out.writeAttdef(&attr) || attr.handle != 0u) return;
        attr.styleH.ref = DRW::DwgStandardTextStyleHandle;
        if (!out.writeAttdef(&attr)) return;
        if (revision >= DRW::AC1032) {
            DRW_Attdef nested;
            nested.tag = "NESTED_STYLE"; nested.text = "value"; nested.prompt = "nested prompt"; nested.height = 2.;
            nested.attVersion = 1; nested.m_attributeType = 4; nested.attribFlags = 2;
            nested.mtext = std::make_unique<DRW_MText>();
            nested.mtext->text = "nested style"; nested.mtext->height = 1.;
            nested.mtext->styleH.ref = styles[0].handle;
            if (out.writeAttdef(&nested) || nested.handle != 0u) return;
            nested.mtext->styleH.ref = DRW::DwgStandardTextStyleHandle;
            if (!out.writeAttdef(&nested)) return;
        }
        blocksOk = out.endBlockContent();
    }
    void writeEntities() override {
        entitiesOk = false;
        if (!stylesOk) return;
        DRW_Text text;
        text.text = "text-style-control"; text.height = 2.;
        text.styleH.code = DRW::DwgHardPointer;
        const auto originalHandle = text.handle;
        text.styleH.ref = styles[0].handle; text.styleH.ref64 = 0u;
        const auto saved = text.styleH;
        if (out.writeText(&text) || text.handle != originalHandle || !sameHandle(text.styleH, saved)) return;
        text.styleH.ref = namedShape.handle;
        const auto namedSaved = text.styleH;
        if (out.writeText(&text) || text.handle != originalHandle || !sameHandle(text.styleH, namedSaved)) return;
        text.styleH.ref = 0u; text.style = "named_shape";
        const auto byNameSaved = text.styleH;
        if (out.writeText(&text) || text.handle != originalHandle || !sameHandle(text.styleH, byNameSaved)) return;
        DRW_MText wrongMText; wrongMText.style = "named_shape";
        const auto wrongMTextStyle = wrongMText.styleH;
        if (out.writeMText(&wrongMText) || wrongMText.handle != 0u
            || !sameHandle(wrongMText.styleH, wrongMTextStyle)) return;
        DRW_Shape wrongShape; wrongShape.m_shapeIndex = 8u;
        for (const auto handle : {DRW::DwgStandardTextStyleHandle, namedText.handle}) {
            wrongShape.m_shapeFileHandle = handle;
            if (out.writeShape(&wrongShape) || wrongShape.handle != 0u
                || wrongShape.m_shapeFileHandle != handle) return;
        }
        wrongKindRejected = true;
        if (rejectWrongKind) {
            wrongKindRejected = out.rollbackDwgWriteTransaction(outerTransaction);
            return;
        }
        text.style = "STANDARD"; text.styleH.ref = DRW::DwgStandardTextStyleHandle;
        text.styleH.ref64 = styles[0].handle; // Not serialized; keep existing compatibility.
        const auto staleWide = text.styleH;
        if (!out.writeText(&text) || !sameHandle(text.styleH, staleWide)) return;
        DRW_Text named; named.text = "named-text-control"; named.height = 2.; named.style = "named_text";
        if (!out.writeText(&named) || named.styleH.ref != 0u) return;
        DRW_Text unknown; unknown.text = "unknown-text-control"; unknown.height = 2.; unknown.styleH.ref = 0xbeeeu;
        if (!out.writeText(&unknown) || unknown.styleH.ref != 0xbeeeu) return;
        DRW_MText mtext; mtext.text = "mtext-style-control"; mtext.height = 2.;
        mtext.styleH.ref = styles[0].handle;
        if (out.writeMText(&mtext) || mtext.handle != 0u) return;
        mtext.styleH.ref = DRW::DwgStandardTextStyleHandle;
        if (!out.writeMText(&mtext)) return;
        DRW_MText namedMText; namedMText.text = "named-mtext-control";
        namedMText.height = 2.; namedMText.style = "named_text";
        if (!out.writeMText(&namedMText) || namedMText.styleH.ref != 0u) return;
        if (revision == DRW::AC1024) {
            DRW_RText rtext; rtext.handle = 0xed00u; rtext.text = "rtext-style-control"; rtext.height = 2.;
            rtext.styleH.ref = styles[0].handle;
            if (out.writeRText(&rtext) || rtext.handle != 0xed00u) return;
            rtext.styleH.ref = DRW::DwgStandardTextStyleHandle;
            if (!out.writeRText(&rtext)) return;
            DRW_ArcAlignedText arc; arc.handle = 0xed01u; arc.text = "arc-style-control";
            arc.m_radius = 3.; arc.styleH.ref = styles[0].handle;
            if (!out.writeArcAlignedText(&arc)) return; // Inherited handle is not serialized.
        }
        for (std::size_t i = 0; i < styles.size(); ++i) {
            shapes[i].m_shapeIndex = static_cast<std::uint16_t>(130u + i);
            shapes[i].m_shapeFileHandle = styles[i].handle;
            shapes[i].m_insertionPoint = {static_cast<double>(i + 1u), 2.0, 0.0};
            if (!out.writeShape(&shapes[i])) return;
        }
        DRW_Shape namedShapeEntity; namedShapeEntity.m_shapeIndex = 132u;
        namedShapeEntity.m_shapeFileHandle = namedShape.handle;
        if (!out.writeShape(&namedShapeEntity)) return;
        DRW_Shape unknownShape; unknownShape.m_shapeIndex = 133u; unknownShape.m_shapeFileHandle = 0xbeefu;
        if (!out.writeShape(&unknownShape)) return;
        entitiesOk = true;
    }
    bool finalizeDwgWrite() override { return !rejectEmptyText && stylesOk && blocksOk && entitiesOk && classesOk; }
    dwgRW& out; DRW::Version revision;
    std::array<DRW_Textstyle, 2> styles;
    std::array<DRW_Shape, 2> shapes;
    DRW_Textstyle failingStyle, emptyText, namedShape, namedText;
    bool rejectEmptyText{true}, rejectWrongKind{true}, injectAllocation{true}, allocationRolledBack{false};
    bool emptyRejected{false}, wrongKindRejected{false}, stylesOk{false}, blocksOk{false}, entitiesOk{false}, classesOk{true};
    std::uint64_t outerTransaction{0u};
};
class ShapeStyleReader final : public LC3CompatCheck {
public:
    void addTextStyle(const DRW_Textstyle& value) override {
        if (value.flags & 1) styles.emplace(value.handle, value);
    }
    void addShape(const DRW_Shape& value) override { shapes.push_back(value); }
    void addMText(const DRW_MText& value) override {
        if (value.text == "mtext-style-control" && value.styleH.ref == DRW::DwgStandardTextStyleHandle)
            ++validMTexts;
        if (value.text == "named-mtext-control") namedMTextHandle = value.styleH.ref;
    }
    void addAttDef(const DRW_Attdef& value) override {
        if (value.tag == "STYLE_CONTROL" && value.prompt == "prompt"
            && value.text == "value" && value.styleH.ref == DRW::DwgStandardTextStyleHandle)
            ++validAttdefs;
        if (value.tag == "NESTED_STYLE" && value.prompt == "nested prompt" && value.mtext
            && value.mtext->styleH.ref == DRW::DwgStandardTextStyleHandle)
            ++validNestedAttdefs;
    }
    void addText(const DRW_Text& value) override {
        if (value.text == "text-style-control" && value.styleH.ref == DRW::DwgStandardTextStyleHandle)
            ++validTexts;
        if (value.text == "named-text-control") namedTextHandle = value.styleH.ref;
        if (value.text == "unknown-text-control") unknownTextHandle = value.styleH.ref;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_recordName == "STYLE_CONTROL") { control = value; ++controls; }
    }
    unsigned validTexts{0u}, validMTexts{0u}, validAttdefs{0u}, validNestedAttdefs{0u}, controls{0u};
    std::uint32_t namedTextHandle{0u}, namedMTextHandle{0u}, unknownTextHandle{0u};
    DRW_DwgFramePublication control;
    std::map<std::uint32_t, DRW_Textstyle> styles;
    std::vector<DRW_Shape> shapes;
};

class HeaderStyleWriter final : public LC3CompatCheck {
public:
    explicit HeaderStyleWriter(dwgRW& writer) : out(writer) {
        shape.name = "HEADER_SHAPE"; shape.flags = 1; shape.font = "shape.shx";
        text.name = "HEADER_TEXT"; text.font = "text.ttf";
    }
    void writeHeader(DRW_Header& header) override {
        header.addStr(key, bad ? "header_shape" : "header_text", 7);
    }
    void writeTextstyles() override {
        stylesOk = out.addTextstyle(&shape) && out.addTextstyle(&text);
    }
    bool finalizeDwgWrite() override { return stylesOk; }
    dwgRW& out;
    DRW_Textstyle shape, text;
    std::string key;
    bool bad{true}, stylesOk{false};
};

class HeaderStyleReader final : public LC3CompatCheck {
public:
    void addHeader(const DRW_Header* header) override {
        if (!header) return;
        for (const auto& key : {"TEXTSTYLE", "DIMTXSTY"}) {
            const auto it = header->vars.find(key);
            if (it != header->vars.end() && it->second && it->second->c_str())
                values[key] = it->second->c_str();
        }
    }
    std::map<std::string, std::string> values;
};

bool headerStyleKinds(const std::filesystem::path& path) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const auto& key : {"$TEXTSTYLE", "$DIMTXSTY"}) {
            const std::string sentinel = "preserve wrong-kind header destination";
            { std::ofstream prior(path, std::ios::binary | std::ios::trunc); prior << sentinel; }
            dwgRW writer(path.string().c_str());
            HeaderStyleWriter author(writer); author.key = key;
            if (writer.write(&author, version, false) || !author.stylesOk
                || writer.getLastDiagnostic().code != "dwg-header-handseed") return false;
            { std::ifstream input(path, std::ios::binary);
              if (std::string(std::istreambuf_iterator<char>(input), {}) != sentinel) return false; }
            author.bad = false;
            if (!writer.write(&author, version, false)) return false;
            dwgRW reader(path.string().c_str());
            HeaderStyleReader actual;
            if (!reader.read(&actual, false) || actual.values[key + 1] != "HEADER_TEXT") {
                std::cerr << "header style retry/readback failed version="
                          << static_cast<int>(version) << " key=" << key << "\n";
                return false;
            }
        }
    }
    return true;
}
bool unnamedShapeStyleReferenceGuards() {
    std::ofstream unused; DRW_Header header; dwgWriter32 writer(&unused, &header);
    DRW_Textstyle style; style.flags = 1; style.font = "guard.shx";
    const auto handle = writer.addTextstyle(style);
    if (!handle) return false;
    const auto reject = [&](const DRW_Entity& entity) {
        return DwgBlockRecordXrefWireTestAccess::rejected(writer, entity);
    };
    const auto checkText = [&](DRW_Text& text) {
        text.styleH.ref = handle; text.styleH.ref64 = 0u;
        if (!reject(text)) return false;
        text.styleH.ref = 0u; text.styleH.ref64 = handle;
        if (reject(text)) return false;
        text.styleH.ref = DRW::DwgStandardTextStyleHandle;
        return !reject(text);
    };
    DRW_Text text; DRW_MText mtext; DRW_RText rtext; DRW_Attrib attrib; DRW_Attdef attdef;
    if (!checkText(text) || !checkText(mtext) || !checkText(rtext)
        || !checkText(attrib) || !checkText(attdef)) return false;
    DRW_ArcAlignedText arc; arc.styleH.ref = handle;
    if (reject(arc)) return false;
    for (DRW_Attrib* attr : {&attrib, static_cast<DRW_Attrib*>(&attdef)}) {
        attr->mtext = std::make_unique<DRW_MText>(); attr->mtext->styleH.ref = handle;
        attr->m_attributeType = 1u;
        if (reject(*attr)) return false; // Suppressed nested payload.
        attr->m_attributeType = attr == &attrib ? 2u : 4u;
        if (!reject(*attr)) return false;
        attr->mtext->styleH.ref = DRW::DwgStandardTextStyleHandle;
        if (reject(*attr)) return false;
    }
    DRW_GeoPositionMarker marker; marker.mtext = std::make_unique<DRW_MText>();
    marker.mtext->styleH.ref = handle;
    if (reject(marker)) return false; // No nested frame requested.
    marker.m_enableFrameText = true;
    if (!reject(marker)) return false;
    marker.mtext->styleH.ref = DRW::DwgStandardTextStyleHandle;
    return !reject(marker);
}

bool unnamedShapeStyles(const std::filesystem::path& path) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        struct Trace { DRW::Version version; int stage{0}; bool ok{false}; ~Trace() {
            if (!ok) std::cerr << "shape style failure version=" << static_cast<int>(version) << " stage=" << stage << "\n";
        } } trace{version};
        dwgRW writer(path.string().c_str());
        ShapeStyleWriter author(writer, version);
        const std::string sentinel = "preserve failed unnamed-style destination";
        { std::ofstream prior(path, std::ios::binary | std::ios::trunc); prior << sentinel; }
        trace.stage = 1;
        if (writer.write(&author, version, false) || !author.emptyRejected) return false;
        { std::ifstream input(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(input), {}) != sentinel) return false; }
        if (author.styles[0].handle != 0x887u || author.styles[1].handle != 0x987u) return false;
        author.rejectEmptyText = false;
        trace.stage = 2;
        const bool badResult = writer.write(&author, version, false);
        if (badResult || !author.wrongKindRejected) {
            std::cerr << "wrong-kind result=" << badResult << " rejected=" << author.wrongKindRejected
                      << " styles=" << author.stylesOk << " allocation=" << author.allocationRolledBack << "\n";
            return false;
        }
        { std::ifstream input(path, std::ios::binary);
          if (std::string(std::istreambuf_iterator<char>(input), {}) != sentinel) return false; }
        if (author.styles[0].handle != 0x887u || author.styles[1].handle != 0x987u) {
            std::cerr << "caller STYLE handles after failure=" << author.styles[0].handle << "," << author.styles[1].handle << "\n";
            return false;
        }
        author.rejectWrongKind = false;
        if (!writer.write(&author, version, false) || !author.allocationRolledBack) {
            std::cerr << "unnamed shape STYLE write failed version=" << static_cast<int>(version) << "\n";
            return false;
        }
        const auto first = author.styles[0].handle, second = author.styles[1].handle;
        trace.stage = 3;
        dwgRW reader(path.string().c_str());
        ShapeStyleReader actual;
        const bool readOk = reader.read(&actual, false);
        if (!readOk || actual.styles.size() != 3u || actual.shapes.size() != 4u
            || actual.namedTextHandle != author.namedText.handle
            || actual.namedMTextHandle != author.namedText.handle || actual.unknownTextHandle != 0xbeeeu
            || actual.validTexts != 1u || actual.validMTexts != 1u || actual.validAttdefs != 1u
            || actual.validNestedAttdefs != (version >= DRW::AC1032 ? 1u : 0u) || actual.controls != 1u
            || actual.control.m_carrier != DRW_DwgFramePublication::Carrier::Control
            || actual.control.m_controlHandles.size() != 5u
            || std::count(actual.control.m_controlHandles.begin(), actual.control.m_controlHandles.end(), first) != 1
            || std::count(actual.control.m_controlHandles.begin(), actual.control.m_controlHandles.end(), second) != 1
            || std::count(actual.control.m_controlHandles.begin(), actual.control.m_controlHandles.end(), DRW::DwgStandardTextStyleHandle) != 1) {
            std::cerr << "read=" << readOk << " error=" << static_cast<int>(reader.getError()) << " styles=" << actual.styles.size() << " shapes=" << actual.shapes.size() << " texts=" << actual.validTexts << " mtexts=" << actual.validMTexts << " attdefs=" << actual.validAttdefs << " nested=" << actual.validNestedAttdefs << " controls=" << actual.controls << " control members=" << actual.control.m_controlHandles.size() << "\n";
            return false;
        }
        for (std::size_t i = 0; i < author.styles.size(); ++i) {
            const auto& shape = actual.shapes[i];
            const auto style = actual.styles.find(shape.m_shapeFileHandle);
            if (style == actual.styles.end() || !style->second.name.empty()
                || style->second.parentHandle != DRW::DwgStyleControlHandle
                || shape.m_shapeIndex != 130u + i || shape.m_shapeFileHandle != author.styles[i].handle
                || style->second.font != author.styles[i].font) return false;
        }
        if (actual.shapes[2].m_shapeIndex != 132u || actual.shapes[2].m_shapeFileHandle != author.namedShape.handle
            || actual.styles[author.namedShape.handle].name != "NAMED_SHAPE"
            || actual.shapes[3].m_shapeIndex != 133u || actual.shapes[3].m_shapeFileHandle != 0xbeefu) return false;
        trace.ok = true;
    }
    return true;
}
}
int main(){
    auto path=std::filesystem::temp_directory_path()/("dwg-text-style-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".dwg");
    struct Cleanup{std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove(p,e);}} cleanup{path};
    if (!DwgBlockRecordXrefWireTestAccess::mlineStyles()) {
        std::cerr << "MLINE style resolution failed\n"; return 1;
    }
    if (!arcTextLinks()) { std::cerr << "ARCALIGNEDTEXT link boundary failed\n"; return 1; }
    if (!unnamedShapeStyleReferenceGuards() || !unnamedShapeStyles(path)
        || !headerStyleKinds(path)) return 1;
    for(auto version:{DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) {
        dwgRW w(path.string().c_str());Writer author(w,version);
        if(!w.write(&author,version,true)||!author.ok){std::cerr<<"write failed "<<static_cast<int>(version)<<'\n';return 1;}
        dwgRW r(path.string().c_str());Reader reader;
        if(!r.read(&reader,false)||reader.texts.size()!=4 || reader.lines!=1 || reader.styles[reader.texts["0"]]!="CUSTOM" || reader.styles[reader.texts["1"]]!="CUSTOM" || reader.styles[reader.texts["2"]]!="STANDARD" || reader.styles[reader.texts["3"]]!="STANDARD") {
            std::cerr<<"readback failed "<<static_cast<int>(version)<<'\n';return 1;
        }
    }
}

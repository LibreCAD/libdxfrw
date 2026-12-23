// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "geometry_display_profile.h"

#include <array>
#include <iomanip>
#include <string>
#include <type_traits>
#include <vector>

namespace {
using namespace geometry_profile;

static void annotationPoint(const DRW_Coord& p) {
    std::cout << '[' << p.x << ',' << p.y << ',' << p.z << ']';
}
static void annotationHex(const std::string& s) {
    const char* digits = "0123456789abcdef";
    std::cout << '"';
    for (unsigned char c : s) std::cout << digits[c >> 4] << digits[c & 15];
    std::cout << '"';
}
class AnnotationProbe final : public LC3CompatCheck {
    static void common(const DRW_Entity& e) {
        std::cout << "\"handle\":" << e.handle << ",\"owner\":" << e.parentHandle
                  << ",\"layer\":" << e.dwgLayerHandle()
                  << ",\"layer_role\":" << unsigned(e.dwgLayerHandleRole())
                  << ",\"layer_name\":";
        annotationHex(e.layer);
    }
public:
    void addLeader(const DRW_Leader* e) override {
        if (!e) return;
        std::cout << "{\"kind\":\"leader\",";
        common(*e);
        std::cout << ",\"style\":"; annotationHex(e->style);
        std::cout << ",\"annotation\":" << e->annotHandle
                  << ",\"arrow\":" << e->arrow << ",\"path\":" << e->leadertype
                  << ",\"flag\":" << e->flag << ",\"hook\":" << e->hookline
                  << ",\"hookflag\":" << e->hookflag << ",\"color\":" << e->coloruse
                  << ",\"origin\":"; annotationPoint(e->origin);
        std::cout << ",\"extrusion\":"; annotationPoint(e->extrusionPoint);
        std::cout << ",\"direction\":"; annotationPoint(e->horizdir);
        std::cout << ",\"offsetblock\":"; annotationPoint(e->offsetblock);
        std::cout << ",\"offsettext\":"; annotationPoint(e->offsettext);
        std::cout << ",\"vertices\":[";
        bool first = true;
        for (const auto& p : e->vertexlist) {
            if (!first) std::cout << ',';
            first = false;
            if (p) annotationPoint(*p); else std::cout << "null";
        }
        std::cout << "]}\n";
    }
    void addTolerance(const DRW_Tolerance& e) override {
        std::cout << "{\"kind\":\"tolerance\",";
        common(e);
        std::cout << ",\"style\":"; annotationHex(e.dimStyleName);
        std::cout << ",\"style_handle\":" << e.dimStyleH.ref
                  << ",\"style_role\":" << unsigned(e.dimStyleH.rawCode)
                  << ",\"text\":"; annotationHex(e.text);
        std::cout << ",\"insertion\":"; annotationPoint(e.insertionPoint);
        std::cout << ",\"direction\":"; annotationPoint(e.xAxisDirectionVector);
        std::cout << ",\"extrusion\":"; annotationPoint(e.extPoint);
        std::cout << "}\n";
    }
};

class MLeaderStyleProbe final : public LC3CompatCheck {
public:
    void addMLeaderStyle(const DRW_MLeaderStyle* p) override {
        if (!p) return;
        std::cout << "{\"handle\":" << p->handle << ",\"owner\":" << p->parentHandle;
        std::cout << ",\"version\":" << p->styleVersion;
        std::cout << ",\"content\":" << p->contentType;
        std::cout << ",\"order\":" << p->drawMLeaderOrder;
        std::cout << ",\"leader_order\":" << p->drawLeaderOrder;
        std::cout << ",\"max_points\":" << p->maxLeaderPoints;
        std::cout << ",\"first_angle\":" << p->firstSegmentAngle;
        std::cout << ",\"second_angle\":" << p->secondSegmentAngle;
        std::cout << ",\"type\":" << p->leaderType;
        std::cout << ",\"line_weight\":" << p->leaderLineWeight;
        std::cout << ",\"landing\":" << p->landingEnabled;
        std::cout << ",\"gap\":" << p->landingGap;
        std::cout << ",\"dogleg\":" << p->autoIncludeLanding;
        std::cout << ",\"distance\":" << p->landingDistance;
        std::cout << ",\"arrow_size\":" << p->arrowHeadSize;
        std::cout << ",\"left\":" << p->leftAttachment;
        std::cout << ",\"right\":" << p->rightAttachment;
        std::cout << ",\"angle\":" << p->textAngleType;
        std::cout << ",\"alignment\":" << p->textAlignmentType;
        std::cout << ",\"height\":" << p->textHeight;
        std::cout << ",\"frame\":" << p->textFrameEnabled;
        std::cout << ",\"always_left\":" << p->alwaysAlignTextLeft;
        std::cout << ",\"align_space\":" << p->alignSpace;
        std::cout << ",\"scale_enabled\":" << p->blockScaleEnabled;
        std::cout << ",\"rotation\":" << p->blockRotation;
        std::cout << ",\"rotation_enabled\":" << p->blockRotationEnabled;
        std::cout << ",\"connection\":" << p->blockConnectionType;
        std::cout << ",\"scale\":" << p->scaleFactor;
        std::cout << ",\"changed\":" << p->propertyChanged;
        std::cout << ",\"annotative\":" << p->isAnnotative;
        std::cout << ",\"break_size\":" << p->breakSize;
        std::cout << ",\"attach_dir\":" << p->attachmentDirection;
        std::cout << ",\"top\":" << p->topAttachment;
        std::cout << ",\"bottom\":" << p->bottomAttachment;
        std::cout << ",\"description\":"; annotationHex(p->description);
        std::cout << ",\"text\":"; annotationHex(p->textDefault);
        std::cout << ",\"block_scale\":"; annotationPoint(p->blockScale);
        std::cout << ",\"line_type\":[" << unsigned(p->leaderLineTypeHandle.rawCode)
                  << ',' << p->leaderLineTypeHandle.ref << ']';
        std::cout << ",\"arrow\":[" << unsigned(p->arrowHeadBlockHandle.rawCode)
                  << ',' << p->arrowHeadBlockHandle.ref << ']';
        std::cout << ",\"text_style\":[" << unsigned(p->textStyleHandle.rawCode)
                  << ',' << p->textStyleHandle.ref << ']';
        std::cout << ",\"colors\":[";
        const auto color = [](int value, int rgb, unsigned method, unsigned index) {
            std::cout << '[' << value << ',' << rgb << ',' << method << ',' << index << ']';
        };
        color(p->leaderColor, p->leaderColorRgb, p->leaderColorDwgMethod, p->leaderColorDwgIndex);
        std::cout << ',';
        color(p->textColor, p->textColorRgb, p->textColorDwgMethod, p->textColorDwgIndex);
        std::cout << ',';
        color(p->blockColor, p->blockColorRgb, p->blockColorDwgMethod, p->blockColorDwgIndex);
        std::cout << ']';
        std::cout << ",\"block\":[" << unsigned(p->blockHandle.rawCode)
                  << ',' << p->blockHandle.ref << "]}\n";
    }
};

class MLeaderProbe final : public LC3CompatCheck {
    static void breaks(const std::vector<std::pair<DRW_Coord, DRW_Coord>>& values) {
        std::cout << '[';
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (i) std::cout << ',';
            std::cout << '['; annotationPoint(values[i].first);
            std::cout << ','; annotationPoint(values[i].second); std::cout << ']';
        }
        std::cout << ']';
    }
public:
    void addMLeader(const DRW_MLeader* p) override {
        if (!p) return;
        const auto& c = p->context;
        std::cout << "{\"handle\":" << p->handle << ",\"layer\":" << p->dwgLayerHandle()
                  << ",\"layer_role\":" << unsigned(p->dwgLayerHandleRole())
                  << ",\"style\":" << p->styleHandle.ref
                  << ",\"style_role\":" << unsigned(p->styleHandle.rawCode)
                  << ",\"version\":" << p->classVersion
                  << ",\"scale\":" << c.overallScale << ",\"base\":";
        annotationPoint(c.contentBasePoint);
        std::cout << ",\"height\":" << c.textHeight << ",\"arrow\":" << c.arrowHeadSize
                  << ",\"gap\":" << c.landingGap;
        std::cout << ",\"ctx_left\":" << c.styleLeftAttach;
        std::cout << ",\"ctx_right\":" << c.styleRightAttach;
        std::cout << ",\"ctx_angle\":" << c.textAlignType;
        std::cout << ",\"ctx_attachment\":" << c.attachmentType;
        std::cout << ",\"has_text\":" << c.hasTextContents;
        std::cout << ",\"line_spacing\":" << c.lineSpacingFactor;
        std::cout << ",\"line_spacing_style\":" << c.lineSpacingStyle;
        std::cout << ",\"alignment\":" << c.alignment;
        std::cout << ",\"flow\":" << c.flowDirection;
        std::cout << ",\"rotation\":" << c.textRotation;
        std::cout << ",\"width\":" << c.boundaryWidth;
        std::cout << ",\"text_height\":" << c.boundaryHeight;
        std::cout << ",\"bg_scale\":" << c.bgScaleFactor;
        std::cout << ",\"bg_transparency\":" << c.bgTransparency;
        std::cout << ",\"bg_fill\":" << c.bgFillEnabled;
        std::cout << ",\"bg_mask\":" << c.bgMaskFillOn;
        std::cout << ",\"column_type\":" << c.columnType;
        std::cout << ",\"auto_height\":" << c.textHeightAuto;
        std::cout << ",\"column_width\":" << c.columnWidth;
        std::cout << ",\"column_gutter\":" << c.columnGutter;
        std::cout << ",\"column_reversed\":" << c.columnFlowReversed;
        std::cout << ",\"word_break\":" << c.wordBreak;
        std::cout << ",\"normal_reversed\":" << c.isNormalReversed;
        std::cout << ",\"flags\":" << p->overrideFlags;
        std::cout << ",\"leader_type\":" << p->leaderType;
        std::cout << ",\"line_weight\":" << p->leaderLineWeight;
        std::cout << ",\"landing\":" << p->landingEnabled;
        std::cout << ",\"dogleg\":" << p->doglegEnabled;
        std::cout << ",\"landing_dist\":" << p->landingDistance;
        std::cout << ",\"default_arrow\":" << p->defaultArrowHeadSize;
        std::cout << ",\"style_content\":" << p->styleContentType;
        std::cout << ",\"left\":" << p->styleLeftAttach;
        std::cout << ",\"right\":" << p->styleRightAttach;
        std::cout << ",\"angle\":" << p->styleTextAngleType;
        std::cout << ",\"unknown175\":" << p->unknown175;
        std::cout << ",\"frame\":" << p->styleTextFrameEnabled;
        std::cout << ",\"block_rotation\":" << p->styleBlockRotation;
        std::cout << ",\"attachment\":" << p->styleAttachmentType;
        std::cout << ",\"annotative\":" << p->isAnnotative;
        std::cout << ",\"negative\":" << p->isTextDirectionNegative;
        std::cout << ",\"ipe\":" << p->ipeAlign;
        std::cout << ",\"justification\":" << p->justification;
        std::cout << ",\"entity_scale\":" << p->scaleFactor;
        std::cout << ",\"attach_dir\":" << p->attachmentDirection;
        std::cout << ",\"top\":" << p->styleTopAttach;
        std::cout << ",\"bottom\":" << p->styleBottomAttach;
        std::cout << ",\"extended\":" << p->leaderExtendedToText;
        std::cout << ",\"base_point\":"; annotationPoint(c.basePoint);
        std::cout << ",\"base_direction\":"; annotationPoint(c.baseDirection);
        std::cout << ",\"base_vertical\":"; annotationPoint(c.baseVertical);
        std::cout << ",\"normal\":"; annotationPoint(c.textNormal);
        std::cout << ",\"location\":"; annotationPoint(c.textLocation);
        std::cout << ",\"direction\":"; annotationPoint(c.textDirection);
        std::cout << ",\"block_scale\":"; annotationPoint(p->styleBlockScale);
        std::cout << ",\"text_style\":[" << unsigned(c.textStyleHandle.rawCode) << ',' << c.textStyleHandle.ref << ']';
        std::cout << ",\"line_type\":[" << unsigned(p->leaderLineTypeHandle.rawCode) << ',' << p->leaderLineTypeHandle.ref << ']';
        std::cout << ",\"arrow_handle\":[" << unsigned(p->arrowHeadHandle.rawCode) << ',' << p->arrowHeadHandle.ref << ']';
        std::cout << ",\"entity_text_style\":[" << unsigned(p->styleTextStyleHandle.rawCode) << ',' << p->styleTextStyleHandle.ref << ']';
        std::cout << ",\"block_style\":[" << unsigned(p->styleBlockHandle.rawCode) << ',' << p->styleBlockHandle.ref << ']';
        std::cout << ",\"text\":"; annotationHex(c.textLabel);
        std::cout << ",\"ctx_top\":" << c.styleTopAttach
                  << ",\"ctx_bottom\":" << c.styleBottomAttach
                  << ",\"labels\":[";
        for (std::size_t i = 0; i < p->blockLabels.size(); ++i) {
            if (i) std::cout << ',';
            const auto& label = p->blockLabels[i];
            std::cout << "{\"text\":"; annotationHex(label.labelText);
            std::cout << ",\"index\":" << label.uiIndex << ",\"width\":" << label.width
                      << ",\"handle\":[" << unsigned(label.attDefHandle.rawCode)
                      << ',' << label.attDefHandle.ref << "]}";
        }
        std::cout << ']';
        std::cout << ",\"column_sizes\":[";
        for (std::size_t i = 0; i < c.columnSizes.size(); ++i) {
            if (i) std::cout << ',';
            std::cout << c.columnSizes[i];
        }
        std::cout << "],\"roots\":[";
        bool first = true;
        for (const auto& root : c.roots) {
            if (!first) std::cout << ',';
            first = false;
            std::cout << "{\"connection\":"; annotationPoint(root.connectionPoint);
            std::cout << ",\"direction\":"; annotationPoint(root.direction);
            std::cout << ",\"valid\":" << root.isContentValid << ",\"dogleg\":" << root.unknown291
                      << ",\"attach_dir\":" << root.attachmentDirection << ",\"breaks\":";
            breaks(root.breaks);
            std::cout << ",\"index\":" << root.leaderIndex << ",\"distance\":" << root.landingDistance
                      << ",\"lines\":[";
            bool firstLine = true;
            for (const auto& line : root.leaderLines) {
                if (!firstLine) std::cout << ',';
                firstLine = false;
                std::cout << "{\"index\":" << line.leaderLineIndex
                          << ",\"type\":" << line.leaderType
                          << ",\"weight\":" << line.lineWeight
                          << ",\"arrow\":" << line.arrowSize
                          << ",\"flags\":" << line.overrideFlags
                          << ",\"ltype\":[" << unsigned(line.lineTypeHandle.rawCode)
                          << ',' << line.lineTypeHandle.ref << ']'
                          << ",\"arrow_handle\":[" << unsigned(line.arrowHandle.rawCode)
                          << ',' << line.arrowHandle.ref << ']'
                          << ",\"breaks\":";
                breaks(line.breaks);
                std::cout << ",\"points\":[";
                bool firstPoint = true;
                for (const auto& pnt : line.points) {
                    if (!firstPoint) std::cout << ',';
                    firstPoint = false; annotationPoint(pnt);
                }
                std::cout << "]}";
            }
            std::cout << "]}";
        }
        std::cout << "]}\n";
    }
};

// A wire-only control with deliberately distinct context and entity values.
// The label reference is synthetic and does not qualify the ownership graph.
struct MLeaderTailSource final : LC3CompatCheck {
    explicit MLeaderTailSource(dwgRW& writer) : writer(writer) {}
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeEntities() override {
        DRW_MLeader m;
        m.context.hasTextContents = true;
        m.context.textLabel = "Test label";
        m.context.styleTopAttach = 9;
        m.context.styleBottomAttach = 10;
        m.context.basePoint = {1, 2, 3};
        m.context.textLocation = {4, 5, 6};
        m.isTextDirectionNegative = true;
        m.ipeAlign = 2;
        m.justification = 3;
        m.scaleFactor = 2.5;
        m.attachmentDirection = 1;
        m.styleTopAttach = 7;
        m.styleBottomAttach = 8;
        m.leaderExtendedToText = true;
        DRW_MLeader::BlockLabelEntry label;
        label.labelText = "Attribute";
        label.uiIndex = 4;
        label.width = 3.5;
        label.attDefHandle.ref = 0x123;
        m.blockLabels.push_back(label);
        accepted = writer.writeMLeader(&m);
    }
    dwgRW& writer;
    bool accepted = false;
};


// Generated graph with a named MLEADERSTYLE and standard text style.
struct MLeaderGraphSource final : LC3CompatCheck {
    explicit MLeaderGraphSource(dwgRW& writer) : writer(writer) {
        dictionary.handle = 0xA601u;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.cloning = 1;
        dictionary.hardOwner = 1;
        dictionary.m_entries = {{"TAIL_STYLE", 0xA900u}};
        style.handle = 0xA900u;
        style.parentHandle = dictionary.handle;
        style.name = "TAIL_STYLE";
        style.setDwgCommonObjectState(0, 1, false);
        style.textStyleHandle.ref = 0x13u;
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        accepted = writer.registerDwgNamedObjectDictionaryEntry(
            "ACAD_MLEADERSTYLE", dictionary.handle) && accepted;
        accepted = writer.registerMLeaderStyleObjectClass(&style) && accepted;
    }
    void writeObjects() override {
        accepted = writer.writeDictionary(&dictionary) && accepted;
        accepted = writer.writeMLeaderStyle(&style) && accepted;
    }
    void writeEntities() override {
        DRW_MLeader m;
        m.styleHandle.ref = style.handle;
        m.context.textStyleHandle.ref = 0x13u;
        m.styleTextStyleHandle.ref = 0x13u;
        m.context.hasTextContents = true;
        m.context.textLabel = "Graph label";
        m.context.roots.emplace_back();
        m.context.roots.back().leaderLines.emplace_back();
        m.context.roots.back().leaderLines.back().points = {{1, 2, 0}, {3, 4, 0}};
        accepted = writer.writeMLeader(&m) && accepted;
    }
    dwgRW& writer;
    DRW_Dictionary dictionary;
    DRW_MLeaderStyle style;
    bool accepted = true;
};

struct MLeaderGraphCapture final : LC3CompatCheck {
    DRW_MLeader entity;
    DRW_MLeaderStyle style;
    unsigned entityCount = 0, styleCount = 0;
    void addMLeader(const DRW_MLeader* p) override {
        if (p) { entity = *p; ++entityCount; }
    }
    void addMLeaderStyle(const DRW_MLeaderStyle* p) override {
        if (p) { style = *p; ++styleCount; }
    }
};

struct MLeaderGraphReplay final : LC3CompatCheck {
    MLeaderGraphReplay(dwgRW& writer, MLeaderGraphCapture& capture)
        : writer(writer), capture(capture) {
        dictionary.handle = 0xA601u;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.cloning = 1;
        dictionary.hardOwner = 1;
        dictionary.m_entries = {{"TAIL_STYLE", 0xB900u}};
        capture.style.handle = 0xB900u;
        capture.style.parentHandle = dictionary.handle;
        capture.style.setDwgCommonObjectState(0, 1, false);
        capture.entity.handle = 0;
        capture.entity.parentHandle = 0;
        // The caller supplies the destination style mapping.
        capture.entity.styleHandle.ref = capture.style.handle;
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        accepted = writer.registerDwgNamedObjectDictionaryEntry(
            "ACAD_MLEADERSTYLE", dictionary.handle) && accepted;
        accepted = writer.registerMLeaderStyleObjectClass(&capture.style) && accepted;
    }
    void writeObjects() override {
        accepted = writer.writeDictionary(&dictionary) && accepted;
        accepted = writer.writeMLeaderStyle(&capture.style) && accepted;
    }
    void writeEntities() override {
        accepted = writer.writeMLeader(&capture.entity) && accepted;
    }
    dwgRW& writer;
    MLeaderGraphCapture& capture;
    DRW_Dictionary dictionary;
    bool accepted = true;
};

template<class Dimension>
struct Source final : LC3CompatCheck {
    Source(dwgRW& writer, DRW::Version version) : writer(writer), version(version) {
        for (unsigned i = 0; i < dimensions.size(); ++i) {
            auto& d = dimensions[i];
            const double n = i + 1;
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>) d.type = 0xA0;
            else if constexpr (std::is_same_v<Dimension, DRW_DimAligned>) d.type = 0xA1;
            else if constexpr (std::is_same_v<Dimension, DRW_DimRadial>) d.type = 0xA4;
            else if constexpr (std::is_same_v<Dimension, DRW_DimDiametric>) d.type = 0xA3;
            else if constexpr (std::is_same_v<Dimension, DRW_DimAngular>) d.type = 0xA2;
            else if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>) d.type = 0xA5;
            else d.type = i == 1 ? 0xE6 : 0xA6;
            d.setStyle(i == 2 ? "STANDARD" : "DIM_CUSTOM");
            d.setText("DIM " + std::to_string(i + 1));
            d.setDefPoint({10*n, 5*n, 0});
            d.setTextPoint({5*n, 5*n, 0});
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>
                || std::is_same_v<Dimension, DRW_DimAligned>) {
                d.setDef1Point({0, 0, 0});
                d.setDef2Point({10*n, 0, 0});
            } else if constexpr (std::is_same_v<Dimension, DRW_DimRadial>
                || std::is_same_v<Dimension, DRW_DimDiametric>) {
                if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
                    d.setDiameterPoint({20*n, 5*n, 0});
                else d.setDiameter1Point({20*n, 5*n, 0});
                d.setLeaderLength(n + 0.5);
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular>) {
                d.setFirstLine1({0, 0, 0});
                d.setFirstLine2({10*n, 0, 0});
                d.setSecondLine1({0, 0, 0});
                d.setDimPoint({15*n, 10*n, 0});
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>) {
                d.setFirstLine({10*n, 0, 0});
                d.setSecondLine({0, 10*n, 0});
                d.SetVertexPoint({0, 0, 0});
            } else {
                d.setFirstLine({20*n, 5*n, 0});
                d.setSecondLine({25*n, 10*n, 0});
            }
        }
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDimstyles() override {
        DRW_Dimstyle s;
        s.name = "DIM_CUSTOM";
        if (version >= DRW::AC1018) s.setDwgCommonObjectState(0, 1, false);
        s.syncStructToVars();
        accepted = writer.addDimstyle(&s) && accepted;
    }
    void writeEntities() override {
        for (auto& d : dimensions)
            accepted = writer.writeDimension(&d) && accepted;
    }
    dwgRW& writer;
    DRW::Version version;
    std::array<Dimension, 3> dimensions;
    bool accepted = true;
};

template<class Dimension>
struct Capture final : LC3CompatCheck {
    std::vector<Dimension> dimensions;
    void addDimLinear(const DRW_DimLinear* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimLinear>)
            if (d) dimensions.push_back(*d);
    }
    void addDimAlign(const DRW_DimAligned* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimAligned>)
            if (d) dimensions.push_back(*d);
    }
    void addDimRadial(const DRW_DimRadial* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
            if (d) dimensions.push_back(*d);
    }
    void addDimDiametric(const DRW_DimDiametric* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimDiametric>)
            if (d) dimensions.push_back(*d);
    }
    void addDimAngular(const DRW_DimAngular* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimAngular>)
            if (d) dimensions.push_back(*d);
    }
    void addDimAngular3P(const DRW_DimAngular3p* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>)
            if (d) dimensions.push_back(*d);
    }
    void addDimOrdinate(const DRW_DimOrdinate* d) override {
        if constexpr (std::is_same_v<Dimension, DRW_DimOrdinate>)
            if (d) dimensions.push_back(*d);
    }
    static void point(const DRW_Coord& p) {
        std::cout << "[" << p.x << "," << p.y << "," << p.z << "]";
    }
    void report(bool includeHandle = false) const {
        for (const auto& d : dimensions) {
            std::cout << "{";
            if (includeHandle) {
                const auto& style = d.dwgDimensionStyleHandle();
                const auto& block = d.dwgDimensionBlockHandle();
                std::cout << "\"handle\":" << d.handle
                          << ",\"owner\":" << d.parentHandle
                          << ",\"layer\":" << d.dwgLayerHandle()
                          << ",\"layer_role\":" << unsigned(d.dwgLayerHandleRole())
                          << ",\"layer_name\":" << std::quoted(d.layer)
                          << ",\"style_handle\":" << style.ref
                          << ",\"style_role\":" << unsigned(style.rawCode)
                          << ",\"block_handle\":" << block.ref
                          << ",\"block_role\":" << unsigned(block.rawCode) << ",";
            }
            std::cout << "\"style\":" << std::quoted(d.getStyle())
                      << ",\"text\":" << std::quoted(d.getText()) << ",\"def\":";
            point(d.getDefPoint());
            std::cout << ",\"mid\":";
            point(d.getTextPoint());
            if constexpr (std::is_same_v<Dimension, DRW_DimLinear>
                || std::is_same_v<Dimension, DRW_DimAligned>) {
                std::cout << ",\"first\":";
                point(d.getDef1Point());
                std::cout << ",\"second\":";
                point(d.getDef2Point());
            } else if constexpr (std::is_same_v<Dimension, DRW_DimRadial>
                || std::is_same_v<Dimension, DRW_DimDiametric>) {
                std::cout << ",\"chord\":";
                if constexpr (std::is_same_v<Dimension, DRW_DimRadial>)
                    point(d.getDiameterPoint());
                else point(d.getDiameter1Point());
                std::cout << ",\"leader\":" << d.getLeaderLength();
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular>) {
                std::cout << ",\"first\":"; point(d.getFirstLine1());
                std::cout << ",\"second\":"; point(d.getFirstLine2());
                std::cout << ",\"third\":"; point(d.getSecondLine1());
                std::cout << ",\"arc\":"; point(d.getDimPoint());
            } else if constexpr (std::is_same_v<Dimension, DRW_DimAngular3p>) {
                std::cout << ",\"first\":"; point(d.getFirstLine());
                std::cout << ",\"second\":"; point(d.getSecondLine());
                std::cout << ",\"third\":"; point(d.getVertexPoint());
            } else {
                std::cout << ",\"first\":"; point(d.getFirstLine());
                std::cout << ",\"second\":"; point(d.getSecondLine());
                std::cout << ",\"x_axis\":" << ((d.type & 0x40) ? 1 : 0);
            }
            std::cout << "}\n";
        }
    }
};

template<class Dimension>
struct Replay final : LC3CompatCheck {
    Replay(dwgRW& writer, std::vector<Dimension>& dimensions)
        : writer(writer), dimensions(dimensions) {}
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDimstyles() override {
        for (const char* name : {"DIM_DECOY", "DIM_CUSTOM"}) {
            DRW_Dimstyle s;
            s.name = name;
            s.setDwgCommonObjectState(0, 1, false);
            s.syncStructToVars();
            accepted = writer.addDimstyle(&s) && accepted;
        }
    }
    void writeEntities() override {
        for (auto& d : dimensions) {
            d.handle = DRW::NoHandle;
            d.parentHandle = DRW::NoHandle;
            accepted = writer.writeDimension(&d) && accepted;
        }
    }
    dwgRW& writer;
    std::vector<Dimension>& dimensions;
    bool accepted = true;
};
template<class Dimension>
int process(int argc, char** argv, const std::string& mode) {
    if (argc == 3 && mode == "write") {
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto path = std::string(argv[2]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str());
            Source<Dimension> source(writer, versions[i]);
            if (!writer.write(&source, versions[i], true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (argc == 3 && (mode == "read" || mode == "inspect")) {
        dwgRW reader(argv[2]);
        Capture<Dimension> capture;
        const bool ok = reader.read(&capture, false);
        capture.report(mode == "inspect");
        return ok && (mode == "inspect" || capture.dimensions.size() == 3) ? 0 : 1;
    }
    if (argc == 5 && mode == "replay") {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW input(argv[3]), output(argv[4]);
        Capture<Dimension> capture;
        if (!input.read(&capture, false) || capture.dimensions.size() != 3) return 1;
        Replay<Dimension> replay(output, capture.dimensions);
        return output.write(&replay, version, true) && replay.accepted ? 0 : 1;
    }
    return 2;
}
}

int main(int argc, char** argv) {
    std::cout << std::setprecision(17);
    if (argc < 2) return 2;
    const std::string mode = argv[1];
    if (mode == "--replay-mleader-graph" && argc == 5) {
        const auto version = versionFor(argv[2]);
        if (version == DRW::UNKNOWNV) return 2;
        dwgRW input(argv[3]), output(argv[4]);
        MLeaderGraphCapture capture;
        if (!input.read(&capture, false) || capture.entityCount != 1
            || capture.styleCount != 1) return 1;
        MLeaderGraphReplay replay(output, capture);
        return output.write(&replay, version, true) && replay.accepted ? 0 : 1;
    }
    if (mode == "--write-mleader-graphs" && argc == 3) {
        for (const auto version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
            const char* name = version == DRW::AC1024 ? "AC1024"
                : version == DRW::AC1027 ? "AC1027" : "AC1032";
            const auto path = std::string(argv[2]) + "/" + name + ".dwg";
            dwgRW writer(path.c_str());
            MLeaderGraphSource source(writer);
            if (!writer.write(&source, version, true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (mode == "--write-mleaders" && argc == 3) {
        for (const auto version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
            const char* name = version == DRW::AC1024 ? "AC1024"
                : version == DRW::AC1027 ? "AC1027" : "AC1032";
            const auto path = std::string(argv[2]) + "/" + name + ".dwg";
            dwgRW writer(path.c_str());
            MLeaderTailSource source(writer);
            if (!writer.write(&source, version, true) || !source.accepted) return 1;
        }
        return 0;
    }
    if (mode == "--inspect-mleaderstyles" && argc == 3) {
        dwgRW input(argv[2]);
        MLeaderStyleProbe probe;
        return input.read(&probe, false) ? 0 : 1;
    }
    if (mode == "--inspect-mleaders" && argc == 3) {
        dwgRW input(argv[2]);
        MLeaderProbe probe;
        return input.read(&probe, false) ? 0 : 1;
    }
    if (mode == "--inspect-annotations" && argc == 3) {
        dwgRW input(argv[2]);
        AnnotationProbe probe;
        return input.read(&probe, false) ? 0 : 1;
    }
    if (mode == "--inspect" && argc == 4) {
        const std::string kind = argv[2];
        if (kind == "linear") return process<DRW_DimLinear>(3, argv + 1, "inspect");
        if (kind == "aligned") return process<DRW_DimAligned>(3, argv + 1, "inspect");
        if (kind == "radial") return process<DRW_DimRadial>(3, argv + 1, "inspect");
        if (kind == "diametric") return process<DRW_DimDiametric>(3, argv + 1, "inspect");
        if (kind == "angular") return process<DRW_DimAngular>(3, argv + 1, "inspect");
        if (kind == "angular3p") return process<DRW_DimAngular3p>(3, argv + 1, "inspect");
        if (kind == "ordinate") return process<DRW_DimOrdinate>(3, argv + 1, "inspect");
        return 2;
    }
    if (mode == "--write-dwg") return process<DRW_DimLinear>(argc, argv, "write");
    if (mode == "--read-dwg") return process<DRW_DimLinear>(argc, argv, "read");
    if (mode == "--replay-dwg") return process<DRW_DimLinear>(argc, argv, "replay");
    if (mode == "--write-aligned") return process<DRW_DimAligned>(argc, argv, "write");
    if (mode == "--read-aligned") return process<DRW_DimAligned>(argc, argv, "read");
    if (mode == "--replay-aligned") return process<DRW_DimAligned>(argc, argv, "replay");
    if (mode == "--write-radial") return process<DRW_DimRadial>(argc, argv, "write");
    if (mode == "--read-radial") return process<DRW_DimRadial>(argc, argv, "read");
    if (mode == "--replay-radial") return process<DRW_DimRadial>(argc, argv, "replay");
    if (mode == "--write-diametric") return process<DRW_DimDiametric>(argc, argv, "write");
    if (mode == "--read-diametric") return process<DRW_DimDiametric>(argc, argv, "read");
    if (mode == "--replay-diametric") return process<DRW_DimDiametric>(argc, argv, "replay");
    if (mode == "--write-angular") return process<DRW_DimAngular>(argc, argv, "write");
    if (mode == "--read-angular") return process<DRW_DimAngular>(argc, argv, "read");
    if (mode == "--replay-angular") return process<DRW_DimAngular>(argc, argv, "replay");
    if (mode == "--write-angular3p") return process<DRW_DimAngular3p>(argc, argv, "write");
    if (mode == "--read-angular3p") return process<DRW_DimAngular3p>(argc, argv, "read");
    if (mode == "--replay-angular3p") return process<DRW_DimAngular3p>(argc, argv, "replay");
    if (mode == "--write-ordinate") return process<DRW_DimOrdinate>(argc, argv, "write");
    if (mode == "--read-ordinate") return process<DRW_DimOrdinate>(argc, argv, "read");
    if (mode == "--replay-ordinate") return process<DRW_DimOrdinate>(argc, argv, "replay");
    return 2;
}

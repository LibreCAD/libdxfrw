// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include "intern/dwgwriter15.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

class DwgBlockRecordXrefWireTestAccess {
public:
    static dwgWriter15& failLinkAdmission(dwgRW& writer) {
        auto& file = dynamic_cast<dwgWriter15&>(*writer.writer);
        file.setWriteFailurePointForTest(dwgWriter15::kBeforeLegacyLinkAdmission);
        return file;
    }
    static bool rolledBack(const dwgWriter15& file, std::uint32_t handle) {
        return !file.m_writeFailurePointForTest && !file.hasEmittedDwgObjectHandle(handle);
    }
};

namespace {
struct GeometrySource : LC3CompatCheck {
    explicit GeometrySource(dwgRW& output) : writer(output) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }

    void writeEntities() override {
        std::uint32_t nextHandle = firstHandle;
        for (bool defaults : {false, true}) {
            const auto assign = [&](DRW_Entity& entity) {
                if (explicitLegacy) {
                    entity.handle = nextHandle;
                    nextHandle += 0x100u;
                }
                if (graphProfile) {
                    entity.layer = defaults ? "GEOM_B" : "GEOM_A";
                    entity.space = graphSpace;
                    entity.parentHandle = graphOwner;
                }
            };
            DRW_Line line;
            line.basePoint = defaults ? DRW_Coord{-1, -2, 0} : DRW_Coord{1, 2, 3};
            line.secPoint = defaults ? DRW_Coord{3, 4, 0} : DRW_Coord{4, 5, 6};
            line.thickness = defaults ? 0 : 0.5;
            line.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};

            DRW_Point point;
            point.basePoint = defaults ? DRW_Coord{-11, -12, 0} : DRW_Coord{11, 12, 13};
            point.thickness = defaults ? 0 : 0.75;
            point.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{1, 0, 0};
            point.xAxisAngle = defaults ? 0 : 0.375;

            DRW_Circle circle;
            circle.basePoint = defaults ? DRW_Coord{-21, -22, 0} : DRW_Coord{21, 22, 23};
            circle.radious = defaults ? 2.5 : 4.5;
            circle.thickness = defaults ? 0 : 1.25;
            circle.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};

            DRW_Arc arc;
            arc.basePoint = defaults ? DRW_Coord{-31, -32, 0} : DRW_Coord{31, 32, 33};
            arc.radious = defaults ? 3.5 : 5.5;
            arc.thickness = defaults ? 0 : 1.5;
            arc.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{1, 0, 0};
            arc.staangle = defaults ? 0 : 0.375;
            arc.endangle = defaults ? 1.25 : 2.25;

            DRW_Ellipse ellipse;
            ellipse.basePoint = defaults ? DRW_Coord{-1, -2, 0} : DRW_Coord{1, 2, 3};
            ellipse.secPoint = defaults ? DRW_Coord{4, 0, 0} : DRW_Coord{2, 0, 0};
            ellipse.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};
            ellipse.ratio = defaults ? 0.5 : 0.25;
            ellipse.staparam = defaults ? 0 : 0.375;
            ellipse.endparam = defaults ? 6.283185307179586 : 2.25;
            DRW_Ray ray;
            DRW_Xline xline;
            ray.basePoint = xline.basePoint = defaults ? DRW_Coord{-2, -3, 0} : DRW_Coord{4, 5, 6};
            ray.secPoint = xline.secPoint = defaults ? DRW_Coord{0, 1, 0} : DRW_Coord{1, 2, 3};
            DRW_Solid solid;
            solid.basePoint = defaults ? DRW_Coord{-1, -2, 0} : DRW_Coord{1, 2, 3};
            solid.secPoint = defaults ? DRW_Coord{-3, -4, 0} : DRW_Coord{4, 2, 3};
            solid.thirdPoint = defaults ? DRW_Coord{-5, -6, 0} : DRW_Coord{1, 5, 3};
            solid.fourPoint = defaults ? DRW_Coord{-7, -8, 0} : DRW_Coord{4, 5, 3};
            solid.thickness = defaults ? 0 : 0.5;
            solid.extPoint = defaults ? DRW_Coord{0, 0, 1} : DRW_Coord{0, 1, 0};
            DRW_3Dface face;
            face.basePoint = solid.basePoint;
            face.secPoint = solid.secPoint;
            face.thirdPoint = solid.thirdPoint;
            face.fourPoint = solid.fourPoint;
            face.invisibleflag = defaults ? 0 : 5;
            assign(ellipse);
            assign(ray);
            assign(xline);
            assign(solid);
            assign(face);
            assign(line);
            assign(point);
            assign(circle);
            assign(arc);
            ok = writer.writeEllipse(&ellipse) && writer.writeRay(&ray)
                && writer.writeXline(&xline) && writer.writeSolid(&solid)
                && writer.write3dface(&face) && ok;
            ok = writer.writeLine(&line) && writer.writePoint(&point)
                && writer.writeCircle(&circle) && writer.writeArc(&arc) && ok;
        }
    }

    dwgRW& writer;
    bool ok = true;
    bool explicitLegacy = false;
    bool graphProfile = false;
    std::uint32_t firstHandle = 0x100u;
    DRW::Space graphSpace = DRW::ModelSpace;
    std::uint32_t graphOwner = 0;
};

// Exercise distinct model, paper and named-block ownership with named layers.
struct ModernGeometryGraph final : GeometrySource {
    explicit ModernGeometryGraph(dwgRW& output) : GeometrySource(output) { graphProfile = true; }

    void writeLayers() override {
        for (const char* name : {"GEOM_A", "GEOM_B"}) {
            DRW_Layer layer;
            layer.name = name;
            ok = writer.addLayer(&layer) && ok;
        }
    }
    void writeBlocks() override {
        graphOwner = writer.defineBlock("GEOMETRY", DRW_Coord{});
        if (!graphOwner || !writer.beginBlockContent(graphOwner)) { ok = false; return; }
        GeometrySource::writeEntities();
        ok = writer.endBlockContent() && ok;
        graphOwner = 0;
    }
    void writeEntities() override {
        GeometrySource::writeEntities();
        graphSpace = DRW::PaperSpace;
        GeometrySource::writeEntities();
        graphSpace = DRW::ModelSpace;
    }
};

// The explicit R2000 chain fixes both boundary links before each frame is
// emitted. Use nonconsecutive handles to exercise the actual link roles.
struct LegacyGeometrySource : GeometrySource, DRW_DwgLegacyModelChainProvider {
    explicit LegacyGeometrySource(dwgRW& output) : GeometrySource(output) {
        explicitLegacy = true;
    }

    std::vector<DRW_DwgLegacyModelChainEntry> dwgLegacyModelChain() const override {
        const DRW::ETYPE types[] = {DRW::ELLIPSE, DRW::RAY, DRW::XLINE, DRW::SOLID,
            DRW::E3DFACE, DRW::LINE, DRW::POINT, DRW::CIRCLE, DRW::ARC};
        std::vector<DRW_DwgLegacyModelChainEntry> plan;
        std::uint32_t handle = 0x100u;
        for (int repeat = 0; repeat < 2; ++repeat) {
            for (auto type : types) {
                plan.push_back({handle, type});
                handle += 0x100u;
            }
        }
        return plan;
    }
};

// Named layers must also resolve in the planned R2000 model-space profile.
struct LegacyNamedGeometrySource : LegacyGeometrySource {
    explicit LegacyNamedGeometrySource(dwgRW& output) : LegacyGeometrySource(output) {
        graphProfile = true;
    }

    void writeLayers() override {
        for (const char* name : {"GEOM_A", "GEOM_B"}) {
            DRW_Layer layer;
            layer.name = name;
            ok = writer.addLayer(&layer) && ok;
        }
    }

};

// Exercise every basic geometry type inside the explicitly planned block.
struct LegacyBlockGeometrySource : LegacyNamedGeometrySource,
        DRW_DwgLegacyInsertChainProvider, DRW_DwgLegacyBlockContentProvider,
        DRW_DwgDefaultPlotStyleProvider {
    static constexpr std::uint32_t record = 0x8000u, block = 0x8010u, end = 0x8001u;
    static constexpr std::uint32_t insert = 0x3000u, attribute = 0x3010u, seqend = 0x3011u;
    static constexpr std::uint32_t textHandle = 0x5200u, mtextHandle = 0x5300u;
    enum class Fault { None, UnsupportedPlan, DerivedEntity };
    explicit LegacyBlockGeometrySource(dwgRW& output, Fault fault = Fault::None)
        : LegacyNamedGeometrySource(output), fault(fault) {
        style.name = "CHAIN_STYLE";
        style.font = "txt";
        style.handle = 0x9000u;
    }
    const Fault fault;
    bool sawDerivedRefusal = false;
    DRW_Textstyle style;

    void writeTextstyles() override { ok = writer.addTextstyle(&style) && ok; }

    std::vector<DRW_DwgLegacyModelChainEntry> dwgLegacyModelChain() const override {
        auto plan = LegacyGeometrySource::dwgLegacyModelChain();
        plan.push_back({insert, DRW::INSERT});
        return plan;
    }
    DRW_DwgLegacyEmptyBlock dwgLegacyEmptyBlock() const override {
        return {"GEOMETRY", record, block, end};
    }
    std::vector<DRW_DwgLegacyInsertChain> dwgLegacyInsertChains() const override {
        return {{insert, record, {attribute}, seqend}};
    }
    std::vector<DRW_DwgLegacyModelChainEntry> dwgLegacyBlockContent() const override {
        auto plan = LegacyGeometrySource::dwgLegacyModelChain();
        for (auto& entry : plan) entry.handle += 0x3F00u;
        plan.push_back({textHandle, DRW::TEXT});
        plan.push_back({mtextHandle, DRW::MTEXT});
        if (fault == Fault::UnsupportedPlan) plan.front().type = DRW::ATTRIB;
        return plan;
    }
    void writeBlocks() override {
        graphOwner = writer.defineBlock("GEOMETRY", DRW_Coord{});
        if (graphOwner != record || !writer.beginBlockContent(graphOwner)) { ok = false; return; }
        if (fault == Fault::DerivedEntity) {
            struct DerivedEllipse : DRW_Ellipse {} entity;
            entity.handle = 0x4000u;
            sawDerivedRefusal = !writer.writeEllipse(&entity);
            ok = sawDerivedRefusal && !writer.endBlockContent();
            return;
        }
        firstHandle = 0x4000u;
        GeometrySource::writeEntities();
        DRW_Text text;
        text.handle = textHandle; text.parentHandle = record; text.style = style.name;
        text.layer = "GEOM_A"; text.text = "single"; text.height = 2.5; text.basePoint = {1, 2, 0};
        DRW_MText multi;
        multi.handle = mtextHandle; multi.parentHandle = record; multi.style = style.name;
        multi.layer = "GEOM_B"; multi.text = "first\\Psecond"; multi.height = 3.0; multi.basePoint = {4, 5, 0};
        ok = writer.writeText(&text) && writer.writeMText(&multi) && ok;
        ok = writer.endBlockContent() && ok;
        firstHandle = 0x100u;
        graphOwner = 0;
    }
    void writeEntities() override {
        GeometrySource::writeEntities();
        DRW_Insert entity;
        entity.handle = insert;
        entity.name = "GEOMETRY";
        auto attr = std::make_shared<DRW_Attrib>();
        attr->handle = attribute;
        attr->tag = "FIRST";
        attr->text = "ONE";
        attr->height = 0.5;
        attr->secPoint = attr->basePoint;
        entity.attlist = {attr};
        ok = writer.writeInsert(&entity) && ok;
    }
};

struct LegacyPaperGeometrySource : LegacyBlockGeometrySource, DRW_DwgLegacyPaperSpaceChainProvider {
    enum class PaperFault { None, Collision, WrongOrder, WrongSpace, Missing, Unsupported };
    explicit LegacyPaperGeometrySource(dwgRW& output, PaperFault fault = PaperFault::None)
        : LegacyBlockGeometrySource(output), paperFault(fault) {}
    const PaperFault paperFault;

    std::vector<DRW_DwgLegacyModelChainEntry> dwgLegacyPaperSpaceChain() const override {
        auto plan = dwgLegacyBlockContent();
        for (auto& entry : plan) entry.handle += 0x6000u;
        if (paperFault == PaperFault::Collision) plan.front().handle = 0x100u;
        if (paperFault == PaperFault::Unsupported) plan.front().type = DRW::ATTRIB;
        return plan;
    }
    void writeEntities() override {
        LegacyBlockGeometrySource::writeEntities();
        graphSpace = DRW::PaperSpace;
        firstHandle = 0xA000u;
        if (paperFault == PaperFault::WrongOrder) firstHandle += 0x100u;
        if (paperFault == PaperFault::WrongSpace) graphSpace = DRW::ModelSpace;
        GeometrySource::writeEntities();
        DRW_Text text;
        text.handle = textHandle + 0x6000u; text.space = graphSpace; text.style = style.name;
        text.layer = "GEOM_A"; text.text = "single"; text.height = 2.5; text.basePoint = {1, 2, 0};
        DRW_MText multi;
        multi.handle = mtextHandle + 0x6000u; multi.space = graphSpace; multi.style = style.name;
        multi.layer = "GEOM_B"; multi.text = "first\\Psecond"; multi.height = 3.0; multi.basePoint = {4, 5, 0};
        ok = writer.writeText(&text) && ok;
        if (paperFault != PaperFault::Missing) ok = writer.writeMText(&multi) && ok;
        graphSpace = DRW::ModelSpace;
        firstHandle = 0x100u;
    }
};

bool legacyPaperRefusals(const std::string& directory) {
    using Fault = LegacyPaperGeometrySource::PaperFault;
    for (auto fault : {Fault::Collision, Fault::WrongOrder, Fault::WrongSpace, Fault::Missing, Fault::Unsupported}) {
        const auto path = directory + "/paper-refusal.tmp";
        std::ofstream(path) << "original";
        dwgRW writer(path.c_str());
        LegacyPaperGeometrySource source(writer, fault);
        DRW::DwgObjectFrameReceipt frame;
        std::string contents;
        const bool written = writer.write(&source, DRW::AC1015, true);
        const bool hasFrame = writer.getLastDwgObjectFrame(frame);
        const bool preserved = std::getline(std::ifstream(path), contents) && contents == "original";
        if (written || hasFrame || !preserved) {
            std::cerr << "paper refusal " << static_cast<int>(fault) << " written=" << written
                      << " frame=" << hasFrame << " handle=" << frame.objectHandle
                      << " preserved=" << preserved << '\n';
            return false;
        }
    }
    // A destination changed after staging must not be overwritten or leave a
    // receipt for a file that was never published.
    struct ChangedDestination final : LegacyPaperGeometrySource {
        std::string path;
        ChangedDestination(dwgRW& writer, const std::string& target)
            : LegacyPaperGeometrySource(writer), path(target) {}
        bool finalizeDwgWriteStructure() override {
            std::ofstream(path) << "changed externally";
            return true;
        }
    };
    const auto path = directory + "/paper-commit-refusal.tmp";
    std::ofstream(path) << "original";
    dwgRW writer(path.c_str());
    ChangedDestination source(writer, path);
    DRW::DwgObjectFrameReceipt frame;
    std::string contents;
    if (writer.write(&source, DRW::AC1015, true) || writer.getLastDwgObjectFrame(frame)
        || writer.getLastSuccessfulEntityHandle() != 0
        || !std::getline(std::ifstream(path), contents) || contents != "changed externally")
        return false;
    return true;
}

bool legacyBlockRefusals(const std::string& directory) {
    const auto path = directory + "/refusal.tmp";
    for (auto fault : {LegacyBlockGeometrySource::Fault::UnsupportedPlan,
                       LegacyBlockGeometrySource::Fault::DerivedEntity}) {
        std::ofstream(path) << "original";
        dwgRW writer(path.c_str());
        LegacyBlockGeometrySource source(writer, fault);
        DRW::DwgObjectFrameReceipt frame;
        std::string contents;
        if (writer.write(&source, DRW::AC1015, true) || !source.ok
            || (fault == LegacyBlockGeometrySource::Fault::DerivedEntity && !source.sawDerivedRefusal)
            || writer.getLastDwgObjectFrame(frame)
            || !std::getline(std::ifstream(path), contents) || contents != "original")
            return false;
    }
    return true;
}

// R2000 implicitly follows handle + 1. Exercise each owner independently,
// including a rolled-back speculative frame and an out-of-order callback.
struct BoundarySource final : LC3CompatCheck {
    dwgRW& writer;
    const std::string mode;
    bool ok = true;
    std::uint32_t highest = 0, seed = 0;

    void addHeader(const DRW_Header* header) override { seed = header->getHandSeed(); }

    explicit BoundarySource(dwgRW& output, std::string profile)
        : writer(output), mode(std::move(profile)) {}

    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        if (mode == "seed") header.setHandSeed(0x500u);
    }

    bool custom() const {
        return mode == "custom" || mode == "frozen" || mode == "frozen-late";
    }

    bool finalizeDwgWriteStructure() override {
        if (mode == "frozen-late") {
            std::vector<DRW::DwgObjectHandleOccurrence> tokens;
            ok = ok && writer.getLastDwgObjectHandleOccurrences(tokens) && !tokens.empty();
        }
        return ok;
    }

    void writeDwgClasses() override {
        if (custom())
            ok = writer.registerDwgEntityClassInstance(DRW_RText::kDwgClassNum, 0x201u);
    }

    void line(unsigned id, std::uint32_t handle = 0, bool paper = false) {
        DRW_Line value;
        value.handle = handle;
        value.space = paper ? DRW::PaperSpace : DRW::ModelSpace;
        value.basePoint = {static_cast<double>(id), 2, 3};
        value.secPoint = {4, 5, 6};
        DRW::DwgObjectFrameReceipt frame;
        ok = ok && writer.writeLine(&value);
        if (mode == "custom" || mode == "chain" || mode == "frozen-late") {
            highest = std::max(highest, value.handle);
            return;
        }
        ok = ok && writer.getLastDwgObjectFrame(frame)
            && frame.valid && frame.objectHandle == value.handle
            && frame.version == DRW::AC1015 && frame.generation != 0;
        if (mode == "retry" && id == 9u) {
            ok = ok && writer.rollbackLastDwgObjectWrite()
                && !writer.getLastDwgObjectFrame(frame) && value.handle == handle;
        } else {
            ok = ok && (!handle || value.handle == handle);
            highest = std::max(highest, value.handle);
        }
    }

    void writeBlocks() override {
        if (mode != "mixed" && mode != "auto" && mode != "insert" && mode != "attrib") return;
        const auto block = writer.defineBlock("BOUNDARY", DRW_Coord{});
        ok = ok && block && writer.beginBlockContent(block);
        line(5, mode == "mixed" ? 0x300u : 0u);
        ok = writer.endBlockContent() && ok;
        if (mode == "auto") {
            const auto other = writer.defineBlock("OTHER", DRW_Coord{});
            ok = ok && other && writer.beginBlockContent(other);
            line(6);
            ok = writer.endBlockContent() && ok;
        }
    }

    void writeObjects() override {
        if (mode != "object" && mode != "reverse") return;
        DRW_AcDbPlaceholder placeholder;
        placeholder.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        DRW::DwgObjectFrameReceipt frame;
        ok = ok && writer.writeAcDbPlaceholder(&placeholder)
            && writer.getLastDwgObjectFrame(frame) && frame.objectHandle > highest + 1u;
    }

    void compound(std::uint32_t parent, DRW::DwgCompoundEntityFrameRole child, unsigned count) {
        using Role = DRW::DwgCompoundEntityFrameRole;
        DRW::DwgCompoundEntityWriteReceipt receipt;
        ok = ok && parent == highest + 2u && writer.getLastDwgCompoundEntityWriteReceipt(receipt)
            && receipt.valid && receipt.parentHandle == parent && receipt.frames.size() == count;
        for (unsigned i = 0; ok && i < count; ++i) {
            const auto& frame = receipt.frames[i];
            ok = frame.frame.valid && frame.frame.objectHandle == parent + i
                && frame.role == (i == 0 ? Role::Parent : i + 1u == count ? Role::SeqEnd : child);
        }
        highest = parent + count - 1u;
    }

    void writeEntities() override {
        if (custom()) {
            // Registered before the ordinary frame, emitted after it.
            line(1, 0x301u);
            DRW_RText text;
            text.handle = 0x201u;
            text.text = "RTEXT";
            text.basePoint = {1, 2, 0};
            text.height = 2;
            text.m_rTextFlags = 1;
            ok = ok && writer.writeRText(&text);
        } else if (mode == "chain" || mode == "frozen-parent" || mode == "restored"
                   || mode == "tail" || mode == "allocation") {
            if (mode == "tail") line(1, 0x300u);
            DRW_Polyline polyline;
            polyline.handle = 0x301u;
            polyline.addVertex(DRW_Vertex(1, 2, 0, 0));
            polyline.addVertex(DRW_Vertex(3, 4, 0, 0));
            if (mode == "allocation") {
                auto& file = DwgBlockRecordXrefWireTestAccess::failLinkAdmission(writer);
                ok = false;
                try { writer.writePolyline(&polyline); }
                catch (const std::bad_alloc&) {
                    ok = DwgBlockRecordXrefWireTestAccess::rolledBack(file, 0x301u);
                    throw;
                }
                return;
            }
            ok = ok && writer.writePolyline(&polyline);
            if (mode == "tail") return;
            if (mode == "frozen-parent" || mode == "restored") {
                DRW::DwgCompoundEntityWriteReceipt receipt;
                ok = ok && writer.getLastDwgCompoundEntityWriteReceipt(receipt)
                    && receipt.parentHandle == polyline.handle && receipt.frames.size() == 4;
                if (mode == "restored") {
                    ok = ok && writer.rollbackLastDwgObjectWrite()
                        && !writer.getLastDwgCompoundEntityWriteReceipt(receipt);
                    line(1, 0x301u);
                    line(2, 0x302u);
                    return;
                }
            }
            line(1);
        } else if (mode == "reverse") {
            line(2, 0x101u);
            line(1, 0x100u);
        } else if (mode == "insert" || mode == "attrib") {
            DRW_Insert insert;
            insert.name = "BOUNDARY";
            insert.basePoint = {7, 8, 0};
            if (mode == "attrib") {
                auto attribute = std::make_shared<DRW_Attrib>();
                attribute->tag = "TAG";
                attribute->text = "Value";
                attribute->height = 1;
                insert.attlist.push_back(attribute);
            }
            ok = ok && writer.writeInsert(&insert) && insert.handle == highest + 2u;
            if (mode == "attrib")
                compound(insert.handle, DRW::DwgCompoundEntityFrameRole::Attribute, 3);
            else
                highest = insert.handle;
        } else if (mode == "polyline") {
            line(1, 0, true);
            DRW_Polyline polyline;
            DRW_Vertex vertex;
            for (int i : {1, 2, 3}) {
                vertex.basePoint = {static_cast<double>(i), 2, 0};
                polyline.addVertex(vertex);
            }
            ok = ok && writer.writePolyline(&polyline);
            compound(polyline.handle, DRW::DwgCompoundEntityFrameRole::Vertex, 5);
        } else if (mode == "mixed") {
            line(2, 0x101u);
            line(3, 0x200u, true);
            line(1, 0x100u);
            line(4, 0x201u, true);
        } else if (mode == "auto") {
            line(1);
            line(2);
            line(3, 0, true);
            line(4, 0, true);
        } else if (mode == "adjacent") {
            line(1, 0x100u);
            line(2, 0x101u, true);
        } else if (mode == "fixed") {
            line(1, 0x0eu); // 0x0f is a fixed LTYPE
        } else if (mode == "limit") {
            line(1, 0xfffffffeu);
        } else {
            if (mode == "retry") line(9);
            line(1);
        }
    }
};

bool staleFrame(const dwgRW& writer) {
    DRW::DwgObjectFrameReceipt frame;
    DRW::DwgCompoundEntityWriteReceipt compound;
    std::vector<DRW::DwgObjectHandleOccurrence> tokens;
    return writer.getLastDwgObjectFrame(frame) || writer.getLastDwgCompoundEntityWriteReceipt(compound)
        || writer.getLastDwgObjectHandleOccurrences(tokens);
}

bool boundaries(const std::string& directory) {
    for (const char* mode : {"adjacent", "fixed", "limit", "frozen", "frozen-parent",
                             "frozen-late", "allocation"}) {
        const auto path = directory + "/refusal.tmp";
        std::ofstream(path) << "original";
        dwgRW writer(path.c_str());
        BoundarySource source(writer, mode);
        std::string contents;
        if (writer.write(&source, DRW::AC1015, true) || !source.ok || staleFrame(writer)
            || !std::getline(std::ifstream(path), contents) || contents != "original") {
            std::cerr << "AC1015 expected atomic refusal for " << mode << '\n';
            return false;
        }
        BoundarySource retry(writer, "single");
        if (!writer.write(&retry, DRW::AC1015, true) || !retry.ok) {
            std::cerr << "AC1015 retry failed for " << mode << '\n';
            return false;
        }
    }
    for (const char* mode : {"single", "mixed", "auto", "retry", "seed", "object",
                             "reverse", "insert", "attrib", "polyline", "custom", "chain",
                             "tail", "restored"}) {
        const auto path = directory + "/" + mode + ".dwg";
        dwgRW writer(path.c_str());
        BoundarySource source(writer, mode);
        dwgRW reader(path.c_str());
        if (!writer.write(&source, DRW::AC1015, true) || !source.ok
            || ((source.mode == "chain" || source.mode == "custom" || source.mode == "tail")
                && staleFrame(writer))
            || !reader.read(&source, false) || source.seed <= source.highest + 1u
            || (source.mode == "seed" && source.seed != 0x500u)) {
            std::cerr << "AC1015 boundary write failed for " << mode << '\n';
            return false;
        }
    }
    return true;
}
}

// Exercise HEADER values through the complete DWG file writer and reader.
enum class HeaderProfile { Units, Flags, Drafting };

struct HeaderFields {
    const char* const* names;
    unsigned count;
};

static HeaderFields headerFields(HeaderProfile profile) {
    static const char* const units[] = {"LUNITS", "LUPREC", "AUNITS", "AUPREC"};
    static const char* const flags[] = {"ORTHOMODE", "REGENMODE", "FILLMODE", "QTEXTMODE",
                                       "MIRRTEXT", "LIMCHECK", "ATTMODE"};
    static const char* const drafting[] = {"PLINEGEN", "PSLTSCALE", "USRTIMER", "SKPOLY",
                                         "ANGDIR", "SPLFRAME", "PLIMCHECK", "VISRETAIN", "DISPSILH"};
    if (profile == HeaderProfile::Drafting) return {drafting, 9u};
    if (profile == HeaderProfile::Flags) return {flags, 7u};
    return {units, 4u};
}

struct UnitHeaderSource final : GeometrySource {
    UnitHeaderSource(dwgRW& output, const int* values, HeaderProfile profile)
        : GeometrySource(output), units(values), fields(headerFields(profile)) {}
    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        for (unsigned i = 0; i < fields.count; ++i)
            header.addInt(fields.names[i], units[i], 70);
    }
    const int* units;
    HeaderFields fields;
};

struct UnitHeaderReader final : LC3CompatCheck {
    explicit UnitHeaderReader(HeaderProfile profile) : fields(headerFields(profile)) {}
    bool received = false;
    HeaderFields fields;
    void addHeader(const DRW_Header* header) override {
        for (unsigned i = 0; i < fields.count; ++i) {
            const char* name = fields.names[i];
            auto found = header->vars.find(name);
            if (found == header->vars.end()) found = header->vars.find(std::string("$") + name);
            if (found == header->vars.end() || !found->second
                || found->second->type() != DRW_Variant::INTEGER) return;
            std::cout << name << "=" << found->second->i_val() << "\n";
        }
        received = true;
    }
};

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    const HeaderProfile profile = mode.find("--more-header") == 0 ? HeaderProfile::Drafting
        : mode.find("--flag-header") == 0 ? HeaderProfile::Flags : HeaderProfile::Units;
    if (argc == 3 && (mode == "--unit-header-read" || mode == "--flag-header-read"
                      || mode == "--more-header-read")) {
        dwgRW reader(argv[2]);
        UnitHeaderReader source(profile);
        return reader.read(&source, true) && source.received ? 0 : 1;
    }
    if (argc == 3 && (mode == "--unit-header-write" || mode == "--flag-header-write"
                      || mode == "--more-header-write")) {
        const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                        DRW::AC1024, DRW::AC1027, DRW::AC1032};
        const char* names[] = {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};
        const int units[][4] = {{2, 4, 0, 2}, {1, 0, 1, 8}, {3, 8, 2, 0},
            {4, 1, 3, 7}, {5, 7, 4, 1}, {2, 2, 0, 6}, {3, 3, 1, 5},
            {4, 5, 2, 4}, {5, 6, 3, 3}};
        const int flagValues[][7] = {{0, 1, 0, 1, 0, 1, 0}, {1, 0, 1, 0, 1, 0, 1},
            {0, 0, 1, 1, 1, 0, 2}, {1, 1, 0, 0, 0, 1, 2}};
        const int draftingValues[][9] = {{0, 1, 0, 1, 0, 1, 0, 1, 0},
            {1, 0, 1, 0, 1, 0, 1, 0, 1}, {0, 0, 1, 1, 0, 0, 1, 1, 0}};
        const unsigned count = profile == HeaderProfile::Drafting ? 3u
            : profile == HeaderProfile::Flags ? 4u : 9u;
        for (unsigned i = 0; i < 6; ++i) {
            for (unsigned j = 0; j < count; ++j) {
                const auto path = std::string(argv[2]) + "/" + names[i] + "-" + std::to_string(j) + ".dwg";
                dwgRW writer(path.c_str());
                const int* values = profile == HeaderProfile::Drafting ? draftingValues[j]
                    : profile == HeaderProfile::Flags ? flagValues[j] : units[j];
                UnitHeaderSource source(writer, values, profile);
                if (!writer.write(&source, versions[i], true) || !source.ok) return 1;
            }
        }
        return 0;
    }

    if (argc == 3 && std::string(argv[2]) == "--legacy-paper-refusals")
        return legacyPaperRefusals(argv[1]) ? 0 : 1;
    if (argc == 3 && std::string(argv[2]) == "--legacy-paper-graph") {
        const auto path = std::string(argv[1]) + "/AC1015.dwg";
        dwgRW writer(path.c_str());
        LegacyPaperGeometrySource source(writer);
        return writer.write(&source, DRW::AC1015, true) && source.ok ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[2]) == "--legacy-block-refusals")
        return legacyBlockRefusals(argv[1]) ? 0 : 1;
    if (argc == 3 && std::string(argv[2]) == "--legacy-block-graph") {
        const auto path = std::string(argv[1]) + "/AC1015.dwg";
        dwgRW writer(path.c_str());
        LegacyBlockGeometrySource source(writer);
        return writer.write(&source, DRW::AC1015, true) && source.ok ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[2]) == "--legacy-named-graph") {
        const auto path = std::string(argv[1]) + "/AC1015.dwg";
        dwgRW writer(path.c_str());
        LegacyNamedGeometrySource source(writer);
        return writer.write(&source, DRW::AC1015, true) && source.ok ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[2]) == "--modern-graph") {
        const DRW::Version versions[] = {DRW::AC1018, DRW::AC1021, DRW::AC1024,
                                        DRW::AC1027, DRW::AC1032};
        const char* names[] = {"AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};
        for (unsigned i = 0; i < 5; ++i) {
            const auto path = std::string(argv[1]) + "/" + names[i] + ".dwg";
            dwgRW writer(path.c_str());
            ModernGeometryGraph source(writer);
            if (!writer.write(&source, versions[i], true) || !source.ok) {
                std::cerr << "DWG graph write failed: " << names[i] << '\n';
                return 1;
            }
        }
        return 0;
    }
    if (argc == 3 && std::string(argv[2]) == "--legacy-boundaries")
        return boundaries(argv[1]) ? 0 : 1;
    if (argc == 3 && std::string(argv[2]) == "--legacy-chain") {
        const auto path = std::string(argv[1]) + "/AC1015.dwg";
        dwgRW writer(path.c_str());
        LegacyGeometrySource source(writer);
        return writer.write(&source, DRW::AC1015, true) && source.ok ? 0 : 1;
    }
    if (argc != 2)
        return 2;
    const DRW::Version versions[] = {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                    DRW::AC1024, DRW::AC1027, DRW::AC1032};
    const char* names[] = {"AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"};
    for (unsigned i = 0; i < 6; ++i) {
        const auto path = std::string(argv[1]) + "/" + names[i] + ".dwg";
        dwgRW writer(path.c_str());
        GeometrySource source(writer);
        if (!writer.write(&source, versions[i], true) || !source.ok) {
            std::cerr << "DWG write failed: " << names[i] << '\n';
            return 1;
        }
    }
}

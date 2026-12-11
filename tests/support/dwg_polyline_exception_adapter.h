// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

class ExceptionAdapter final : public LC3CompatCheck {
public:
    explicit ExceptionAdapter(dwgRW& out) : output(out) {}
    void writeBlocks() override {
        if (!named) return;
        const auto block = output.defineBlock("EXCEPTION_BLOCK", DRW_Coord(0., 0., 0.));
        if (!block || !output.beginBlockContent(block)) return;
        emitPolyline();
        (void)output.endBlockContent();
    }
    void writeEntities() override { if (!named) emitPolyline(); }
    void emitPolyline() {
        DRW_Polyline poly;
        if (paper) poly.space = DRW::PaperSpace;
        if (threeD) poly.flags = 8;
        poly.addVertex(DRW_Vertex(1., 2., 0., 0.));
        poly.addVertex(DRW_Vertex(3., 4., threeD ? 1. : 0., 0.));
        const auto parentOwner = poly.parentHandle;
        const auto parentSpace = poly.space;
        const auto seqend = poly.dwgSeqEndHandle();
        const auto childOwner = poly.vertlist[0]->parentHandle;
        const auto childSpace = poly.vertlist[0]->space;
        const auto childSubtype = poly.vertlist[0]->dwgSubtype();
        DrwEntityEncodeTestAccess::seed(poly);
        for (auto& v : poly.vertlist) DrwEntityEncodeTestAccess::seed(*v);
        if (!inject) {
            ok = output.writePolyline(&poly);
            return;
        }
        if (late) drwThrowNextAc1021PolylineLateForTest();
        else drwThrowNextAc1021PolylineForTest();
        try { (void)output.writePolyline(&poly); }
        catch (const std::bad_alloc&) { caught = true; }
        DRW::DwgCompoundEntityWriteReceipt receipt;
        restored = poly.handle == 0u && poly.vertlist[0]->handle == 0u
            && poly.vertlist[1]->handle == 0u
            && poly.parentHandle == parentOwner && poly.space == parentSpace
            && poly.dwgSeqEndHandle() == seqend
            && poly.vertlist[0]->parentHandle == childOwner
            && poly.vertlist[1]->parentHandle == childOwner
            && poly.vertlist[0]->space == childSpace && poly.vertlist[1]->space == childSpace
            && poly.vertlist[0]->dwgSubtype() == childSubtype
            && poly.vertlist[1]->dwgSubtype() == childSubtype
            && DrwEntityEncodeTestAccess::preserved(poly)
            && DrwEntityEncodeTestAccess::preserved(*poly.vertlist[0])
            && DrwEntityEncodeTestAccess::preserved(*poly.vertlist[1])
            && !output.getLastDwgCompoundEntityWriteReceipt(receipt);
    }
    // A caller that catches and ignores the exception must not publish a
    // document missing its required POLYLINE.
    bool finalizeDwgWrite() override { return true; }
    dwgRW& output;
    bool inject {true}, late {false}, threeD {false}, paper {false}, named {false};
    bool caught {false}, restored {false}, ok {false};
};

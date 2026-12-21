// SPDX-License-Identifier: GPL-2.0-or-later
// Emit the SPLINE fields covered by the independent source witness.
#include "libdwgr.h"
#include "libdxfrw.h"
#include <iomanip>
#include <iostream>
class NullInterface : public DRW_Interface {
  public:
    void addHeader(const DRW_Header *) override {}
    void addLType(const DRW_LType &) override {}
    void addLayer(const DRW_Layer &) override {}
    void addDimStyle(const DRW_Dimstyle &) override {}
    void addVport(const DRW_Vport &) override {}
    void addTextStyle(const DRW_Textstyle &) override {}
    void addAppId(const DRW_AppId &) override {}
    void addBlock(const DRW_Block &) override {}
    void setBlock(int) override {}
    void endBlock() override {}
    void addPoint(const DRW_Point &) override {}
    void addLine(const DRW_Line &) override {}
    void addRay(const DRW_Ray &) override {}
    void addXline(const DRW_Xline &) override {}
    void addArc(const DRW_Arc &) override {}
    void addCircle(const DRW_Circle &) override {}
    void addEllipse(const DRW_Ellipse &) override {}
    void addLWPolyline(const DRW_LWPolyline &) override {}
    void addPolyline(const DRW_Polyline &) override {}
    void addSpline(const DRW_Spline *) override {}
    void addKnot(const DRW_Entity &) override {}
    void addInsert(const DRW_Insert &) override {}
    void addTrace(const DRW_Trace &) override {}
    void add3dFace(const DRW_3Dface &) override {}
    void addSolid(const DRW_Solid &) override {}
    void addMText(const DRW_MText &) override {}
    void addText(const DRW_Text &) override {}
    void addDimAlign(const DRW_DimAligned *) override {}
    void addDimLinear(const DRW_DimLinear *) override {}
    void addDimRadial(const DRW_DimRadial *) override {}
    void addDimDiametric(const DRW_DimDiametric *) override {}
    void addDimAngular(const DRW_DimAngular *) override {}
    void addDimAngular3P(const DRW_DimAngular3p *) override {}
    void addDimOrdinate(const DRW_DimOrdinate *) override {}
    void addLeader(const DRW_Leader *) override {}
    void addHatch(const DRW_Hatch *) override {}
    void addViewport(const DRW_Viewport &) override {}
    void addImage(const DRW_Image *) override {}
    void linkImage(const DRW_ImageDef *) override {}
    void addComment(const char *) override {}
    void writeHeader(DRW_Header &) override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}
};


class Probe final : public NullInterface {
  public:
    void addSpline(const DRW_Spline *s) override {
        if (!s)
            return;
        std::cout << std::setprecision(17) << "{\"handle\":" << s->handle
                  << ",\"flags\":" << s->flags << ",\"scenario\":" << s->m_scenario
                  << ",\"splineflags\":" << s->m_splineFlags1
                  << ",\"knotparam\":" << s->m_knotParam
                  << ",\"degree\":" << s->degree
                  << ",\"counts\":[" << s->nknots << "," << s->ncontrol << "," << s->nfit
                  << "],\"tolerances\":[" << s->tolknot << "," << s->tolcontrol << "," << s->tolfit
                  << "],\"tangents\":[[" << s->tgStart.x << "," << s->tgStart.y << "," << s->tgStart.z
                  << "],[" << s->tgEnd.x << "," << s->tgEnd.y << "," << s->tgEnd.z
                  << "]],\"knots\":";
        writeNumbers(s->knotslist);
        std::cout << ",\"weights\":";
        writeNumbers(s->weightlist);
        std::cout << ",\"control\":";
        writePoints(s->controllist);
        std::cout << ",\"fit\":";
        writePoints(s->fitlist);
        std::cout << "}\n";
    }

  private:
    template <typename Values> static void writeNumbers(const Values &values) {
        std::cout << "[";
        bool first = true;
        for (const auto &value : values) {
            if (!first)
                std::cout << ",";
            first = false;
            std::cout << value;
        }
        std::cout << "]";
    }

    template <typename Points> static void writePoints(const Points &points) {
        std::cout << "[";
        bool first = true;
        for (const auto &point : points) {
            if (!first)
                std::cout << ",";
            first = false;
            if (!point)
                std::cout << "null";
            else
                std::cout << "[" << point->x << "," << point->y << "," << point->z << "]";
        }
        std::cout << "]";
    }
};

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    Probe probe;
    dwgR reader(argv[1]);
    return reader.read(&probe, false) ? 0 : 1;
}

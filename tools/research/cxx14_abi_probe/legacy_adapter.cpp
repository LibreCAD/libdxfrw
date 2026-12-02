// SPDX-License-Identifier: GPL-2.0-or-later
// Research only: a bounded adapter usable with the selected old and current headers.
#include <libdxfrw.h>
#include <cstdio>
#include <cmath>
class Adapter final : public DRW_Interface {
public:
 dxfRW* writer = nullptr; unsigned lines = 0; bool matches = false; bool wrote = false;
 void addHeader(const DRW_Header* ) override {}
 void addLType(const DRW_LType& ) override {}
 void addLayer(const DRW_Layer& ) override {}
 void addDimStyle(const DRW_Dimstyle& ) override {}
 void addVport(const DRW_Vport& ) override {}
 void addTextStyle(const DRW_Textstyle& ) override {}
 void addAppId(const DRW_AppId& ) override {}
 void addBlock(const DRW_Block& ) override {}
 void setBlock(const int ) override {}
 void endBlock() override {}
 void addPoint(const DRW_Point& ) override {}
 void addLine(const DRW_Line& data) override { ++lines; matches = data.basePoint.x == 1.25 && data.basePoint.y == -2.5 && data.secPoint.x == 3.75 && data.secPoint.y == 4.5; }
 void addRay(const DRW_Ray& ) override {}
 void addXline(const DRW_Xline& ) override {}
 void addArc(const DRW_Arc& ) override {}
 void addCircle(const DRW_Circle& ) override {}
 void addEllipse(const DRW_Ellipse& ) override {}
 void addLWPolyline(const DRW_LWPolyline& ) override {}
 void addPolyline(const DRW_Polyline& ) override {}
 void addSpline(const DRW_Spline* ) override {}
 void addKnot(const DRW_Entity& ) override {}
 void addInsert(const DRW_Insert& ) override {}
 void addTrace(const DRW_Trace& ) override {}
 void add3dFace(const DRW_3Dface& ) override {}
 void addSolid(const DRW_Solid& ) override {}
 void addMText(const DRW_MText& ) override {}
 void addText(const DRW_Text& ) override {}
 void addDimAlign(const DRW_DimAligned *) override {}
 void addDimLinear(const DRW_DimLinear *) override {}
 void addDimRadial(const DRW_DimRadial *) override {}
 void addDimDiametric(const DRW_DimDiametric *) override {}
 void addDimAngular(const DRW_DimAngular *) override {}
 void addDimAngular3P(const DRW_DimAngular3p *) override {}
 void addDimOrdinate(const DRW_DimOrdinate *) override {}
 void addLeader(const DRW_Leader *) override {}
 void addHatch(const DRW_Hatch *) override {}
 void addViewport(const DRW_Viewport& ) override {}
 void addImage(const DRW_Image *) override {}
 void linkImage(const DRW_ImageDef *) override {}
 void addComment(const char* ) override {}
 void addPlotSettings(const DRW_PlotSettings *) override {}
 void writeHeader(DRW_Header& ) override {}
 void writeBlocks() override {}
 void writeBlockRecords() override {}
 void writeEntities() override { DRW_Line line; line.basePoint.x=1.25; line.basePoint.y=-2.5; line.secPoint.x=3.75; line.secPoint.y=4.5; wrote=writer && writer->writeLine(&line); }
 void writeLTypes() override {}
 void writeLayers() override {}
 void writeTextstyles() override {}
 void writeVports() override {}
 void writeDimstyles() override {}
 void writeObjects() override {}
 void writeAppId() override {}
};
int main(int argc,char** argv) {
 if (argc != 2) return 2;
 Adapter a; { dxfRW writer(argv[1]); a.writer=&writer; if (!writer.write(&a, DRW::AC1015, false) || !a.wrote) return 3; }
 Adapter b; { dxfRW reader(argv[1]); if (!reader.read(&b, false)) return 4; }
 if (b.lines != 1 || !b.matches) return 5;
 std::puts("PASS: linked provider wrote and read one AC1015 LINE");
}

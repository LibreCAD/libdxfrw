// SPDX-License-Identifier: GPL-2.0-or-later
// Research prototype only; not an installed API or binary-compatibility claim.
#include "bridge.h"
#include "libdxfrw.h"
class Adapter final : public DRW_Interface {
public:
 dxfRW* writer = nullptr; dxf_line value{}; unsigned lines = 0; bool wrote = false;
 void addHeader(const DRW_Header *) override {}
 void addLType(const DRW_LType &) override {}
 void addLayer(const DRW_Layer &) override {}
 void addDimStyle(const DRW_Dimstyle &) override {}
 void addVport(const DRW_Vport &) override {}
 void addTextStyle(const DRW_Textstyle &) override {}
 void addAppId(const DRW_AppId &) override {}
 void addBlock(const DRW_Block &) override {}
 void setBlock(int ) override {}
 void endBlock() override {}
 void addPoint(const DRW_Point &) override {}
 void addLine(const DRW_Line &data) override { ++lines; value = {data.basePoint.x, data.basePoint.y, data.secPoint.x, data.secPoint.y}; }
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
 void writeEntities() override { DRW_Line line; line.basePoint.x=value.x1; line.basePoint.y=value.y1; line.secPoint.x=value.x2; line.secPoint.y=value.y2; wrote=writer && writer->writeLine(&line); }
 void writeLTypes() override {}
 void writeLayers() override {}
 void writeTextstyles() override {}
 void writeVports() override {}
 void writeDimstyles() override {}
 void writeObjects() override {}
 void writeAppId() override {}
};
extern "C" int dxf_line_write(const char* path, const dxf_line* line) {
 try { if (!path || !line) return 1; Adapter a; a.value=*line; dxfRW writer(path); a.writer=&writer; return writer.write(&a, DRW::AC1015, false) && a.wrote ? 0 : 2; } catch (...) { return 3; }
}
extern "C" int dxf_line_read(const char* path, dxf_line* line) {
 try { if (!path || !line) return 1; Adapter a; dxfRW reader(path); if (!reader.read(&a, false) || a.lines != 1) return 2; *line=a.value; return 0; } catch (...) { return 3; }
}

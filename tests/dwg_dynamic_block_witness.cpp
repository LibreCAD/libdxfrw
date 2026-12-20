// SPDX-License-Identifier: GPL-2.0-or-later
// Dump the bounded dynamic-block fields covered by the independent witness.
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

namespace {
std::string jsonString(const std::string &value) {
    constexpr char hex[] = "0123456789abcdef";
    std::string result = "\"";
    for (unsigned char c : value) {
        if (c == '\\' || c == '"') {
            result += '\\';
            result += static_cast<char>(c);
        } else if (c < 0x20) {
            result += "\\u00";
            result += hex[c >> 4];
            result += hex[c & 15];
        } else {
            result += static_cast<char>(c);
        }
    }
    result += '"';
    return result;
}

template <typename Values> void writeNumbers(const Values &values) {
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

class Probe final : public NullInterface {
  public:
    void addEvaluationGraph(const DRW_EvaluationGraph &g) override {
        std::cout << "{\"kind\":\"EVALUATION_GRAPH\",\"handle\":" << g.handle
                  << ",\"owner\":" << g.parentHandle << ",\"v96\":" << g.m_value96
                  << ",\"v97\":" << g.m_value97 << ",\"nodes\":[";
        bool first = true;
        for (const auto &n : g.m_nodes) {
            if (!first)
                std::cout << ",";
            first = false;
            std::cout << "[" << n.m_index << "," << n.m_flags << "," << n.m_nextNodeIndex << ","
                      << n.m_expressionHandle << "," << n.m_data1 << "," << n.m_data2 << ","
                      << n.m_data3 << "," << n.m_data4 << "]";
        }
        std::cout << "],\"edges\":[";
        first = true;
        for (const auto &e : g.m_edges) {
            if (!first)
                std::cout << ",";
            first = false;
            std::cout << "[" << e.m_value92 << "," << e.m_value93 << "," << e.m_value94 << ","
                      << e.m_value91a << "," << e.m_value91b << "," << e.m_value92a << ","
                      << e.m_value92b << "," << e.m_value92c << "," << e.m_value92d << ","
                      << e.m_value92e << "]";
        }
        std::cout << "]}\n";
    }

    void addDynamicBlockObject(const DRW_DynamicBlockObject &o) override {
        const bool action =
            o.m_recordName == "BLOCKSTRETCHACTION" || o.m_recordName == "BLOCKFLIPACTION";
        if (!action && o.m_recordName != "BLOCKLINEARPARAMETER" &&
            o.m_recordName != "BLOCKLINEARGRIP")
            return;
        auto point = [](const DRW_Coord &p) {
            std::cout << "[" << p.x << "," << p.y << "," << p.z << "]";
        };
        std::cout << std::setprecision(17) << "{\"kind\":" << jsonString(o.m_recordName)
                  << ",\"owner\":" << o.parentHandle << ",\"handle\":" << o.handle
                  << ",\"eval\":" << o.m_evalExprParsed << ",\"complete\":" << o.m_bodyFullyDecoded
                  << ",\"element\":" << o.m_elementParsed << ",\"parent\":"
                  << (static_cast<std::int64_t>(o.m_parentId) -
                      (o.m_parentId > 0x7fffffffu ? 0x100000000LL : 0LL))
                  << ",\"major\":" << o.m_major << ",\"minor\":" << o.m_minor
                  << ",\"value_code\":" << o.m_valueCode << ",\"node\":" << o.m_nodeId
                  << ",\"name\":" << jsonString(o.m_elementName) << ",\"eed\":" << o.m_eed1071;
        if (o.m_recordName == "BLOCKLINEARPARAMETER") {
            std::cout << ",\"show\":" << o.m_showProperties << ",\"chain\":" << o.m_chainActions
                      << ",\"first\":";
            point(o.m_firstPoint);
            std::cout << ",\"second\":";
            point(o.m_secondPoint);
            std::cout << ",\"base\":" << o.m_parameterBaseLocation
                      << ",\"distance_name\":" << jsonString(o.m_linearDistanceName)
                      << ",\"distance_desc\":" << jsonString(o.m_linearDistanceDescription)
                      << ",\"distance\":" << o.m_linearDistance
                      << ",\"flags\":" << o.m_linearValue96 << ",\"minimum\":" << o.m_linearValue141
                      << ",\"maximum\":" << o.m_linearValue142
                      << ",\"increment\":" << o.m_linearValue143 << ",\"states\":[";
            for (std::size_t i = 0; i < o.m_propertyStates.size(); ++i) {
                if (i)
                    std::cout << ",";
                std::cout << o.m_propertyStates[i];
            }
            std::cout << "],\"connections\":[";
            for (std::size_t group = 0; group < o.m_twoPointPropertyCodes.size(); ++group) {
                if (group)
                    std::cout << ",";
                std::cout << "[";
                const auto &codes = o.m_twoPointPropertyCodes[group];
                const auto &names = o.m_twoPointPropertyNames[group];
                if (codes.size() != names.size()) {
                    std::cout << "null";
                } else
                    for (std::size_t i = 0; i < codes.size(); ++i) {
                        if (i)
                            std::cout << ",";
                        std::cout << "{\"code\":" << codes[i]
                                  << ",\"name\":" << jsonString(names[i]) << "}";
                    }
                std::cout << "]";
            }
            std::cout << "],\"values\":[";

            for (std::size_t i = 0; i < o.m_linearValues.size(); ++i) {
                if (i)
                    std::cout << ",";
                std::cout << o.m_linearValues[i];
            }
            std::cout << "]";
        } else if (action) {
            std::cout << ",\"location\":";
            point(o.m_displayLocation);
            std::cout << ",\"deps\":";
            writeNumbers(o.m_dependencyHandles);
            std::cout << ",\"actions\":";
            writeNumbers(o.m_actionIndexes);
            std::cout << ",\"connection_codes\":";
            writeNumbers(o.m_connectionCodes);
            std::cout << ",\"connection_names\":[";
            for (std::size_t i = 0; i < o.m_connectionNames.size(); ++i) {
                if (i)
                    std::cout << ",";
                std::cout << jsonString(o.m_connectionNames[i]);
            }
            std::cout << "],\"points\":[";
            for (std::size_t i = 0; i < o.m_stretchPoints.size(); ++i) {
                if (i)
                    std::cout << ",";
                point(o.m_stretchPoints[i]);
            }
            std::cout << "],\"handles\":";
            writeNumbers(o.m_handleReferenceHandles);
            std::cout << ",\"handle_indexes\":[";
            for (std::size_t i = 0; i < o.m_handleReferenceIndexes.size(); ++i) {
                if (i)
                    std::cout << ",";
                writeNumbers(o.m_handleReferenceIndexes[i]);
            }
            std::cout << "],\"codes\":";
            writeNumbers(o.m_codeReferenceCodes);
            std::cout << ",\"code_indexes\":[";
            for (std::size_t i = 0; i < o.m_codeReferenceIndexes.size(); ++i) {
                if (i)
                    std::cout << ",";
                writeNumbers(o.m_codeReferenceIndexes[i]);
            }
            std::cout << "],\"offset_x\":" << o.m_actionOffsetX
                      << ",\"offset_y\":" << o.m_actionOffsetY;
        } else {
            std::cout << ",\"v91\":" << o.m_gripValue91 << ",\"v92\":" << o.m_gripValue92
                      << ",\"location\":";
            point(o.m_gripLocation);
            std::cout << ",\"v280\":" << o.m_gripValue280 << ",\"v93\":" << o.m_gripValue93
                      << ",\"has_orientation\":" << o.m_gripHasOrientation << ",\"orientation\":";
            point(o.m_gripOrientation);
        }
        std::cout << "}\n";
    }
};
} // namespace

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    Probe p;
    dwgR reader(argv[1]);
    return reader.read(&p, false) ? 0 : 1;
}

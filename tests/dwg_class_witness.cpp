// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <iomanip>
#include <iostream>
#include <string>

namespace {
struct ClassCapture final : LC3CompatCheck {
    explicit ClassCapture(bool layers) : layersOnly(layers) {}
    bool layersOnly;

    static void hex(const std::string& value) {
        std::cout << '\t';
        for (unsigned char byte : value)
            std::cout << std::hex << std::setw(2) << std::setfill('0') << int(byte);
        std::cout << std::dec;
    }

    void addDwgClassCoverageReport(const DRW_DwgClassCoverageReport& report) override {
        if (layersOnly)
            return;
        std::cout << "status\t" << int(report.m_status) << '\t' << report.m_complete << '\n';
        for (const auto& entry : report.m_entries) {
            std::cout << entry.m_streamOrdinal << '\t' << entry.m_classNumber;
            hex(entry.m_recordName);
            hex(entry.m_className);
            hex(entry.m_appName);
            std::cout << '\t' << entry.m_proxyFlag << '\t' << entry.m_instanceCount
                      << '\t' << entry.m_wasAProxyFlag << '\t' << entry.m_entityFlagRaw
                      << '\t' << entry.m_dwgVersion << '\t' << entry.m_maintenanceVersion
                      << '\t' << int(entry.m_state) << '\n';
        }
    }

    void addLayer(const DRW_Layer& entry) override {
        if (!layersOnly)
            return;
        std::cout << entry.handle;
        hex(entry.name);
        std::cout << '\t' << entry.flags << '\t' << entry.color << '\t' << entry.color24
                  << '\t' << unsigned(entry.colorDwgMethod()) << '\t' << entry.plotF
                  << '\t' << int(entry.lWeight) << '\t' << entry.parentHandle
                  << '\t' << entry.xrefBlockHandle.ref << '\t' << entry.lTypeH.ref
                  << '\t' << entry.plotStyleHandle.ref << '\t' << entry.materialHandle.ref
                  << '\n';
    }
};
// Emit the shared geometric fields of VIEW and VPORT without projecting
// source graph identities into a new drawing.
struct TableCapture final : LC3CompatCheck {
    bool ucsOnly = false, viewUcsOnly = false, viewResourcesOnly = false;
    void point(const DRW_Coord& p) {
        std::cout << ' ' << p.x << ' ' << p.y << ' ' << p.z;
    }

    void prefix(const char* kind, const DRW_TableEntry& entry) {
        std::cout << kind << ' ' << entry.handle << ' ' << entry.parentHandle
                  << ' ' << std::quoted(entry.name);
    }

    void addUCS(const DRW_UCS& e) override {
        if (!ucsOnly) return;
        prefix("UCS", e);
        point(e.origin); point(e.xAxisDirection); point(e.yAxisDirection);
        std::cout << ' ' << e.elevation << ' ' << e.orthoType
                  << ' ' << e.xrefBlockHandle.ref << ' ' << e.baseUcsHandle.ref
                  << ' ' << e.namedUcsHandle.ref << ' ' << e.orthographicOptions.size();
        for (const auto& option : e.orthographicOptions) {
            std::cout << ' ' << option.type;
            point(option.point);
        }
        std::cout << '\n';
    }

    void addVport(const DRW_Vport& e) override {
        if (ucsOnly) return;
        prefix("VPORT", e);
        if (viewResourcesOnly) {
            std::cout << ' ' << e.backgroundHandle << ' ' << e.visualStyleHandle
                      << ' ' << e.m_sunHandle << " 0\n";
            return;
        }
        if (viewUcsOnly) {
            std::cout << ' ' << e.ucsPerVP;
            point(e.ucsOrigin); point(e.ucsXAxis); point(e.ucsYAxis);
            std::cout << ' ' << e.ucsElevation << ' ' << e.ucsOrthoType
                      << ' ' << e.baseUcsHandle << ' ' << e.namedUcsHandle << '\n';
            return;
        }
        point(e.center); point(e.viewTarget); point(e.viewDir);
        std::cout << ' ' << e.height << ' ' << e.ratio << ' ' << e.lensHeight
                  << ' ' << e.frontClip << ' ' << e.backClip << ' ' << e.twistAngle
                  << ' ' << e.viewMode << ' ' << e.renderMode << '\n';
    }

    void addView(const DRW_View& e) override {
        if (ucsOnly) return;
        prefix("VIEW", e);
        if (viewResourcesOnly) {
            std::cout << ' ' << e.m_backgroundHandle << ' ' << e.m_visualStyleHandle
                      << ' ' << e.m_sunHandle << ' ' << e.m_liveSectionHandle << '\n';
            return;
        }
        if (viewUcsOnly) {
            std::cout << ' ' << e.hasUCS;
            point(e.ucsOrigin); point(e.ucsXAxis); point(e.ucsYAxis);
            std::cout << ' ' << e.ucsElevation << ' ' << e.ucsOrthoType
                      << ' ' << e.baseUCS_ID << ' ' << e.namedUCS_ID << '\n';
            return;
        }
        point(e.center); point(e.targetPoint); point(e.viewDirectionFromTarget);
        std::cout << ' ' << e.size.y << ' ' << e.size.x << ' ' << e.lensLen
                  << ' ' << e.frontClippingPlaneOffset
                  << ' ' << e.backClippingPlaneOffset << ' ' << e.twistAngle
                  << ' ' << e.viewMode << ' ' << e.renderMode << '\n';
    }
};

}

int main(int argc, char** argv) {
    if (argc == 3 && (std::string(argv[1]) == "--views"
                      || std::string(argv[1]) == "--ucs"
                      || std::string(argv[1]) == "--view-ucs"
                      || std::string(argv[1]) == "--view-resources")) {
        TableCapture capture;
        capture.ucsOnly = std::string(argv[1]) == "--ucs";
        capture.viewUcsOnly = std::string(argv[1]) == "--view-ucs";
        capture.viewResourcesOnly = std::string(argv[1]) == "--view-resources";
        std::cout << std::setprecision(17);
        dwgR reader(argv[2]);
        return reader.read(&capture, false) ? 0 : 1;
    }
    const bool layers = argc == 3 && std::string(argv[1]) == "--layers";
    if (argc != 2 && !layers)
        return 2;
    ClassCapture capture(layers);
    dwgR reader(argv[layers ? 2 : 1]);
    return reader.read(&capture, false) ? 0 : 1;
}

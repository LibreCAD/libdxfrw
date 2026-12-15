// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <iomanip>
#include <iostream>

namespace {
struct ClassCapture final : LC3CompatCheck {
    static void hex(const std::string& value) {
        std::cout << '\t';
        for (unsigned char byte : value)
            std::cout << std::hex << std::setw(2) << std::setfill('0') << int(byte);
        std::cout << std::dec;
    }

    void addDwgClassCoverageReport(const DRW_DwgClassCoverageReport& report) override {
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
};
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    ClassCapture capture;
    dwgR reader(argv[1]);
    return reader.read(&capture, false) ? 0 : 1;
}

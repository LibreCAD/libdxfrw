// SPDX-License-Identifier: GPL-2.0-or-later
// Generated marker controls for real dx_iface modeler export transactions.
#include "dx_iface.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {
std::string readFile(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}
bool writeFile(const std::filesystem::path& path, const std::string& bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream << bytes;
    return stream.good();
}
bool exportMode(dx_iface& adapter, dx_data& source, const std::filesystem::path& path,
                bool binary, dx_dwgReadCompletenessPolicy policy) {
    return adapter.fileExport(path.string(), DRW::AC1021, binary, &source, false, false,
        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
        dx_dxfProxyGraphicsPolicy::Compatible, policy);
}
bool run(const std::filesystem::path& output, DRW::ETYPE type) {
    dx_data source;
    auto* modeler = new DRW_ModelerGeometry(type);
    modeler->handle = 0xFC00u;
    modeler->m_modelerVersion = 7;
    modeler->m_rawBytes = {'t', 'e', 's', 't'};
    source.mBlock->ent.push_back(modeler);
    auto* line = new DRW_Line;
    line->basePoint = {11, 12, 0}; line->secPoint = {21, 22, 0};
    source.mBlock->ent.push_back(line);
    dx_iface adapter;
    const std::string sentinel = "unchanged destination";
    // Establish that the generated source can be written before adding the
    // exact incomplete-tail disposition recorded by the DWG parser.
    for (bool binary : {false, true}) {
        for (auto policy : {dx_dwgReadCompletenessPolicy::RequireComplete,
                            dx_dwgReadCompletenessPolicy::AllowPartial}) {
            if (!exportMode(adapter, source, output, binary, policy)) return false;
            modeler->m_dwgHistoryHandleFieldSpan = {
                {}, 72u, 8u, DRW::AC1021, 0u, false};
            if (!writeFile(output, sentinel) || exportMode(adapter, source, output, binary, policy)
                || readFile(output) != sentinel) return false;
            modeler->m_dwgHistoryHandleFieldSpan = {};
            if (!exportMode(adapter, source, output, binary, policy)) return false;
            dx_iface reader; dx_data reopened;
            if (!reader.fileImport(output.string(), &reopened, false)) return false;
            std::size_t modelers = 0, lines = 0;
            for (const auto* entity : reopened.mBlock->ent) {
                if (entity && entity->eType == type) ++modelers;
                if (entity && entity->eType == DRW::LINE) ++lines;
            }
            if (modelers != 1 || lines != 1) return false;
        }
    }
    return true;
}
}
int main() {
    const auto path = std::filesystem::temp_directory_path() /
        ("modeler-tail-adapter-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup { std::filesystem::path path; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path, error);
    }} cleanup{path};
    if (!run(path, DRW::REGION) || !run(path, DRW::BODY)) return 1;
    std::cout << "REGION/BODY marker refusal and corrected adapter retry passed\n";
}

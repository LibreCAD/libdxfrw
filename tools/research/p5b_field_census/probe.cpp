#include "dx_iface.h"
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <map>
struct Probe : dx_iface {
    std::map<std::uint32_t, DRW_DwgFramePublication::Carrier> seen;
    bool duplicate = false;
    void addDwgFramePublication(const DRW_DwgFramePublication& p) override {
        if (p.m_recordName == "FIELD" && p.m_className == "AcDbField") {
            if (!seen.emplace(p.m_handle,p.m_carrier).second) duplicate=true;
            std::cout << "OWNER " << std::hex << std::uppercase << p.m_handle
                      << " " << p.m_parentHandle << " " << std::dec
                      << drwDwgCommonLinkEvidenceValidated(p.m_commonLinkEvidence) << "\n";
        }
        dx_iface::addDwgFramePublication(p);
    }
};
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    dx_data data; Probe p; const bool ok=p.fileImport(argv[1],&data,false);
    std::cerr << "import " << ok << " duplicate " << p.duplicate << " fields " << data.fields.size() << " lists " << data.fieldLists.size() << " frames " << p.seen.size() << "\n";
    if (!ok || p.duplicate || data.sourceVersion!=DRW::AC1021 || data.fieldLists.size()!=1u) return 3;
    const auto& list=data.fieldLists.front();
    std::cout << "LIST " << std::hex << std::uppercase << list.handle << " " << list.parentHandle << " " << std::dec << list.m_fieldHandles.size() << "\n";
    for (const auto handle:list.m_fieldHandles) std::cout << "MEMBER " << std::hex << std::uppercase << handle << "\n";
    for (const auto &f:data.fields) std::cout << "TYPED " << std::hex << std::uppercase << f.handle << "\n";
    for (const auto &kv:p.seen) std::cout<<"FIELD "<<std::hex<<std::uppercase<<kv.first<<' '<<static_cast<int>(kv.second)<<'\n';
}

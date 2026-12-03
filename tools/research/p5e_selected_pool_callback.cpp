#include "dx_iface.h"
#include <iostream>
#include <memory>
class Capture final : public dx_iface {
 public:
 void addDictionary(const DRW_Dictionary& x) override { dx_iface::addDictionary(x); if(x.handle==0x33ddu||x.handle==0x77bbfu) {std::cout<<"DICT "<<std::hex<<x.handle<<' '<<x.parentHandle<<std::dec;for(const auto &e:x.m_entries)std::cout<<' '<<e.m_name<<'='<<std::hex<<e.m_handle<<std::dec;std::cout<<'\n';} }
 void addTableStyle(const DRW_TableStyle& x) override { dx_iface::addTableStyle(x);if(x.handle==0x33deu)std::cout<<"TABLESTYLE "<<std::hex<<x.handle<<' '<<x.parentHandle<<' '<<x.xDictHandle<<std::dec<<' '<<x.m_name<<" rows="<<x.m_rowStyles.size()<<'\n'; }
 void addCellStyleMap(const DRW_CellStyleMap& x) override { dx_iface::addCellStyleMap(x);if(x.handle!=0x77bc0u)return;std::cout<<"CELLSTYLEMAP "<<std::hex<<x.handle<<' '<<x.parentHandle<<std::dec<<" cells="<<x.m_cellStyles.size()<<'\n';for(const auto& c:x.m_cellStyles)std::cout<<"CELL "<<c.m_id<<' '<<c.m_name<<' '<<c.m_contentFormat.m_valueDataType<<' '<<c.m_contentFormat.m_cellAlignment<<' '<<c.m_contentFormat.m_textHeight<<' '<<std::hex<<c.m_contentFormat.m_textStyleHandle<<std::dec<<'\n';}
 void addUnsupportedObject(const DRW_UnsupportedObject& x) override { dx_iface::addUnsupportedObject(x);if(x.m_handle==0x33ddu||x.m_handle==0x33deu||x.m_handle==0x77bbfu||x.m_handle==0x77bc0u)std::cout<<"RAW "<<std::hex<<x.m_handle<<std::dec<<' '<<x.m_className<<" bytes="<<x.m_rawBytes.size()<<'\n'; }
};
int main(int argc,char**argv){if(argc!=2)return 2;auto data=std::make_unique<dx_data>();auto cap=std::make_unique<Capture>();bool ok=cap->fileImport(argv[1],data.get(),false);std::cout<<"READ "<<ok<<'\n';return ok?0:1;}

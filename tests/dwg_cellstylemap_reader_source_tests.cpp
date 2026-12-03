// Scratch-generated CRC frame exercises actual object classification and
// typed/raw source dispatch and reader-created ticket eligibility.
#include "dx_iface.h"
#include "drw_classes.h"
#include "intern/dwgreader15.h"
#include "intern/dwg_cellstylemap_ac1018_candidate.h"
#include "intern/dwgbufferw.h"
#include <array>
#include <cstdlib>
#include <new>
namespace fault { long remaining=-1; }
void* operator new(std::size_t n){if(fault::remaining==0){fault::remaining=-1;throw std::bad_alloc();}if(fault::remaining>0)--fault::remaining;if(auto p=std::malloc(n?n:1u))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}void operator delete(void* p) noexcept{std::free(p);}void operator delete[](void* p) noexcept{std::free(p);}void operator delete(void* p,std::size_t) noexcept{std::free(p);}void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>
class CellStyleSourceSink final : public dx_iface {
public:
    void addCellStyleMap(const DRW_CellStyleMap& t) override {if(model)duplicate=true;model=t;}
    void addUnsupportedObject(const DRW_UnsupportedObject& r) override {if(raw)duplicate=true;raw=r;}
    void addDwgFramePublication(const DRW_DwgFramePublication& p) override {if(publication)duplicate=true;publication=p;}
    std::optional<DRW_CellStyleMap> model;
    std::optional<DRW_UnsupportedObject> raw;
    std::optional<DRW_DwgFramePublication> publication;
    bool duplicate=false;
    bool selected=true,legacyEnabled=false,bindingGood=false;int tickets=0;
    DRW::Version expectedVersion=DRW::AC1018;
    bool wantsVerifiedLegacyCellStyleMap() const noexcept override {return legacyEnabled;}
    bool wantsVerifiedTableCandidate(std::uint32_t h) const noexcept override {return selected && h==0xddu;}
    void verifiedTableCandidate(const DwgVerifiedTableCandidateTicket& t) noexcept override {
        if(t.kind()==DwgVerifiedTableCandidateKind::CellStyleMap && t.handle()==0xddu
            && t.version()==expectedVersion && t.classNumber()==508u && t.offset()==0u && t.ordinal()==7u
            && t.space()==DRW_DwgFrameOffsetSpace::DecodedBuffer && raw
            && t.frame().body()==raw->m_rawBytes){
            ++tickets;
            if(expectedVersion==DRW::AC1012 || expectedVersion==DRW::AC1014)try {
                DwgCellStyleMapAc1018Candidate::Result r;
                auto good=DwgCellStyleMapAc1018Candidate::decodeLegacyFromTicket(t,*raw,r);
                if(!good || r.handle!=t.handle())return;
                auto bad=*raw;bad.m_rawBytes.back()^=1u;
                if(DwgCellStyleMapAc1018Candidate::decodeLegacyFromTicket(t,bad,r)||r.handle)return;
                bad=*raw;bad.m_handle++;if(DwgCellStyleMapAc1018Candidate::decodeLegacyFromTicket(t,bad,r)||r.handle)return;
                bad=*raw;bad.m_objectType++;if(DwgCellStyleMapAc1018Candidate::decodeLegacyFromTicket(t,bad,r)||r.handle)return;
                bad=*raw;bad.m_objectOffset++;if(DwgCellStyleMapAc1018Candidate::decodeLegacyFromTicket(t,bad,r)||r.handle)return;
                bad=*raw;bad.m_version=DRW::AC1018;if(DwgCellStyleMapAc1018Candidate::decodeLegacyFromTicket(t,bad,r)||r.handle)return;
                bindingGood=static_cast<bool>(DwgCellStyleMapAc1018Candidate::decodeLegacyFromTicket(t,*raw,r));
            } catch(...) {bindingGood=false;}
        }
    }
};
class LegacyPairSink final:public dx_iface {
public:
    bool wantMap=true,wantDictionary=true,wantStyle=true,wantXRecord=true,allowStyle=true,allowXRecord=true,duplicateMap=false,failMapAllocation=false,tamperXRecord=false,stagesOk=true;
    std::optional<DRW_Dictionary> dictionary;std::optional<DRW_TableStyle> style;std::optional<DRW_XRecord> xrecord;
    std::optional<DRW_UnsupportedObject> dictionaryRaw,mapRaw,styleRaw,xrecordRaw;
    DwgCellStyleMapAc1018Candidate::LegacyStylePair pair;
    bool wantsVerifiedLegacyCellStyleMap() const noexcept override{return true;}
    bool wantsVerifiedLegacyStyleDictionary() const noexcept override{return true;}
    bool wantsVerifiedLegacyTableStyle() const noexcept override{return allowStyle;}
    bool wantsVerifiedLegacyStyleXRecord() const noexcept override{return allowXRecord;}
    std::uint32_t verifiedStyleExtensionDictionarySelection() const noexcept override{return 0xdbu;}
    bool wantsVerifiedTableCandidate(std::uint32_t h) const noexcept override {
        return (h==0xdbu && wantDictionary)||(h==0xddu && wantMap)||(h==0x6bu && wantStyle)||(h==0xdcu && wantXRecord);
    }
    void addDictionary(const DRW_Dictionary& value) override {if(value.handle==0xdbu)dictionary=value;}
    void addTableStyle(const DRW_TableStyle& value) override {if(value.handle==0x6bu)style=value;}
    void addXRecord(const DRW_XRecord& value) override {if(value.handle==0xdcu)xrecord=value;}
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if(value.m_handle==0xdbu)dictionaryRaw=value;else if(value.m_handle==0xddu)mapRaw=value;else if(value.m_handle==0x6bu)styleRaw=value;else if(value.m_handle==0xdcu)xrecordRaw=value;
    }
    void verifiedTableCandidate(const DwgVerifiedTableCandidateTicket& ticket) noexcept override {
        if(ticket.handle()==0xdbu && dictionary && dictionaryRaw)
            stagesOk=pair.stageDictionary(ticket,*dictionaryRaw,*dictionary) && stagesOk;
        else if(ticket.handle()==0x6bu && style && styleRaw)
            stagesOk=pair.stageStyle(ticket,*styleRaw,*style) && stagesOk;
        else if(ticket.handle()==0xdcu && xrecord && xrecordRaw) {
            if(tamperXRecord)try {auto bad=*xrecordRaw;bad.m_rawBytes.back()^=1u;
                stagesOk=pair.stageXRecord(ticket,bad,*xrecord) && stagesOk;
            } catch(...) {stagesOk=false;}
            else stagesOk=pair.stageXRecord(ticket,*xrecordRaw,*xrecord) && stagesOk;
        }
        else if(ticket.handle()==0xddu && mapRaw) {
            if(failMapAllocation)fault::remaining=0;
            const bool first=pair.stageMap(ticket,*mapRaw);fault::remaining=-1;stagesOk=first && stagesOk;
            if(duplicateMap)stagesOk=pair.stageMap(ticket,*mapRaw) && stagesOk;
        } else stagesOk=false;
    }
};
class DwgCodePageTestAccess {
public:
    static bool runPair(dwgReader& reader,LegacyPairSink& sink,std::vector<std::uint8_t>& bytes,
                        std::uint32_t mapOffset,std::uint32_t styleOffset,std::uint32_t xrecordOffset,DRW::Version version,bool reverseDelivery=false) {
        reader.version=version;reader.decoder.setVersion(version,false);
        auto* cls=new DRW_Class;cls->classNum=508;cls->dwgType=508;cls->entityFlag=0;
        cls->recName="CELLSTYLEMAP";cls->className="AcDbCellStyleMap";reader.classesmap.emplace(508,cls);
        auto* styleClass=new DRW_Class;styleClass->classNum=505;styleClass->dwgType=505;styleClass->entityFlag=0;
        styleClass->recName="TABLESTYLE";styleClass->className="AcDbTableStyle";reader.classesmap.emplace(505,styleClass);
        auto* xrecordClass=new DRW_Class;xrecordClass->classNum=515;xrecordClass->dwgType=515;xrecordClass->entityFlag=0;
        xrecordClass->recName="XRECORD";xrecordClass->className="AcDbXrecord";reader.classesmap.emplace(515,xrecordClass);
        const std::array<objHandle,4> objects{{objHandle(42u,0xdbu,0u,1u,DRW_DwgFrameOffsetSpace::DecodedBuffer),
            objHandle(508u,0xddu,mapOffset,2u,DRW_DwgFrameOffsetSpace::DecodedBuffer),
            objHandle(505u,0x6bu,styleOffset,3u,DRW_DwgFrameOffsetSpace::DecodedBuffer),
            objHandle(515u,0xdcu,xrecordOffset,4u,DRW_DwgFrameOffsetSpace::DecodedBuffer)}};
        dwgBuffer buffer(bytes.data(),bytes.size(),nullptr);
        for(const auto& object:objects) {
            reader.objObjectMap.emplace(object.handle,object);
            DRW_DwgFrameCoverageEntry e;e.m_handle=object.handle;e.m_sourceOffset=object.loc;e.m_sourceMapOrdinal=object.sourceOrdinal;
            e.m_sourceOffsetSpace=object.sourceOffsetSpace;e.m_disposition=DRW_DwgFrameDisposition::Pending;
            reader.m_dwgSourceFrameIndexes.emplace(object.handle,reader.m_dwgSourceFrameLedger.size());reader.m_dwgSourceFrameLedger.push_back(e);
            dwgReader::DwgFrameClassification c;if(!reader.classifyDwgSourceFrame(&buffer,object,c))return false;
            reader.m_deferredFrameClassifications.emplace(object.handle,c);
        }
        reader.m_dwgFrameCoverageStatus=DRW_DwgFrameCoverageStatus::InProgress;
        if(!reader.readDwgObjects(sink,&buffer,DwgIntegrityAddressSpace::DecodedBuffer))return false;
        reader.m_dwgFrameCoverageStatus=DRW_DwgFrameCoverageStatus::FinalizedComplete;
        if(reverseDelivery)std::reverse(reader.m_verifiedTableCandidates.begin(),reader.m_verifiedTableCandidates.end());
        reader.deliverVerifiedTableCandidates(sink);return true;
    }
    static bool run(dwgReader& reader,CellStyleSourceSink& sink,dwgBuffer& b,int mode,
                    DRW::Version version=DRW::AC1018) {
        reader.version=version;reader.decoder.setVersion(reader.version,false);
        const bool legacy=version==DRW::AC1012 || version==DRW::AC1014;
        sink.legacyEnabled=legacy && mode!=0;sink.expectedVersion=version;
        if(mode==5)sink.selected=false;
        if(mode==7)reader.m_verifiedXRecordPendingBytes=2u*1024u*1024u;
        if(mode==11 || mode==12) {
            dwgReader::VerifiedTableCandidatePending prior;
            prior.kind=mode==11?DwgVerifiedTableCandidateKind::CellStyleMap:DwgVerifiedTableCandidateKind::TableStyle;
            prior.handle=mode==11?0xddu:0xeeu;prior.ordinal=7u;prior.space=DRW_DwgFrameOffsetSpace::DecodedBuffer;
            reader.m_verifiedTableCandidates.push_back(std::move(prior));
        }
        auto* cls=new DRW_Class;cls->classNum=508;cls->dwgType=508;cls->entityFlag=mode==1?1:0;
        cls->recName=mode==2?"OTHER":"CELLSTYLEMAP";cls->className=mode==3?"Other":"AcDbCellStyleMap";
        reader.classesmap.emplace(508,cls);
        objHandle o(508u,0xddu,0u,7u,DRW_DwgFrameOffsetSpace::DecodedBuffer);
        reader.objObjectMap.emplace(o.handle,o);
        DRW_DwgFrameCoverageEntry e;e.m_handle=o.handle;e.m_sourceOffset=o.loc;e.m_sourceMapOrdinal=o.sourceOrdinal;
        e.m_sourceOffsetSpace=o.sourceOffsetSpace;e.m_disposition=DRW_DwgFrameDisposition::Pending;
        reader.m_dwgSourceFrameLedger.push_back(e);reader.m_dwgSourceFrameIndexes.emplace(o.handle,0u);
        reader.m_dwgFrameCoverageStatus=DRW_DwgFrameCoverageStatus::InProgress;
        dwgReader::DwgFrameClassification c;
        if(!reader.classifyDwgSourceFrame(&b,o,c))return mode==4;
        reader.m_deferredFrameClassifications.emplace(o.handle,c);
        const bool read=reader.readDwgObjects(sink,&b,DwgIntegrityAddressSpace::DecodedBuffer);
        const auto& status=reader.m_dwgSourceFrameLedger[0];
        if(mode==1)return !read && !sink.model && !sink.raw && !sink.publication;
        if(mode==11 || mode==12) {
            if(!reader.m_verifiedTableCandidateFailed || !reader.m_verifiedTableCandidates.empty())return false;
            reader.m_dwgFrameCoverageStatus=DRW_DwgFrameCoverageStatus::FinalizedComplete;
            reader.deliverVerifiedTableCandidates(sink);return sink.tickets==0;
        }
        reader.m_dwgFrameCoverageStatus=mode==6?DRW_DwgFrameCoverageStatus::FinalizedPartial:DRW_DwgFrameCoverageStatus::FinalizedComplete;
        if(mode==8)reader.m_dwgFrameCoverageIntegrityViolation=true;
        if(mode==9)reader.m_entityParseFailures=1u;
        if(mode==10)reader.m_objectParseFailures=1u;
        reader.deliverVerifiedTableCandidates(sink);
        if(legacy) {
            if(mode==2 || mode==3)return read && !sink.model && !sink.raw && sink.tickets==0
                && reader.m_objectParseFailures==1u;
            if(!read || sink.model || !sink.raw || !sink.publication || sink.duplicate
                || status.m_disposition!=DRW_DwgFrameDisposition::Published || status.m_publicationCount!=1u)
                return false;
            DwgCellStyleMapAc1018Candidate::Result result;
            const auto decoded=DwgCellStyleMapAc1018Candidate::decodeLegacy(*sink.raw,result);
            if(!decoded || result.handle!=0xddu || result.owner!=0xdbu)return false;
            if(mode==0 || (mode>=5 && mode<=10))return sink.tickets==0;
            return mode==13 && sink.tickets==1 && sink.bindingGood;
        }
        if(!read || !sink.model || !sink.raw || !sink.publication || sink.duplicate
            || status.m_disposition!=DRW_DwgFrameDisposition::Published || status.m_publicationCount!=1u)return false;
        DwgCellStyleMapAc1018Candidate::Result result;
        const bool accepted=DwgCellStyleMapAc1018Candidate::inspect(*sink.raw,*sink.model,result);
        // Dispatch recognizes either class spelling, whereas source admission
        // requires both reader-owned spellings and the object-class route.
        if(mode==2 || mode==3)return !accepted && sink.tickets==0;
        if(mode>=5 && mode<=10)return accepted && sink.tickets==0;
        return mode==0 && sink.tickets==1 && accepted && result.handle==0xddu && result.owner==0xdbu
            && result.styles[0].id==3 && result.styles[1].id==1 && result.styles[2].id==2
            && result.styles[0].textStyle.target==0x11u && result.styles[2].linetypes[5].target==0x14u
            && sink.publication->m_hasSourceLocation && sink.publication->m_sourceMapOrdinal==7u
            && sink.publication->m_sourceOffset==0u
            && sink.publication->m_sourceOffsetSpace==DRW_DwgFrameOffsetSpace::DecodedBuffer;
    }
};
bool resourceSelectorGuards() {
    const std::vector<std::uint32_t> xrecords{
        0xbcu,0xbeu,0xbfu,0xc0u,0xc1u,0xc2u,0xc3u,0xc4u,0xc5u,0xc6u};
    const auto select=[&xrecords](dx_iface& adapter,const std::array<std::uint32_t,6>& r) {
        return adapter.enableVerifiedTableCellStyleResourceSource(xrecords,
            0xb9u,0xbdu,0xbau,0x9cu,0xbbu,0x6bu,0xdbu,0xdcu,0xddu,
            r[0],r[1],r[2],r[3],r[4],r[5]);
    };
    const std::array<std::uint32_t,6> valid{{0x3u,0x11u,0x5u,0x16u,0x14u,0x15u}};
    dx_iface adapter;
    if(!select(adapter,valid))return false;
    auto invalid=valid;invalid[1]=invalid[0];
    if(select(adapter,invalid))return false;
    invalid=valid;invalid[4]=0xddu;
    if(select(adapter,invalid))return false;
    invalid=valid;invalid[1]=0xbcu;
    if(select(adapter,invalid))return false;
    invalid=valid;invalid[0]=DRW::NoHandle;
    if(select(adapter,invalid))return false;
    auto conflict=valid;conflict[5]=0x17u;
    if(select(adapter,conflict)||!select(adapter,valid))return false;
    dx_iface duplicate;
    invalid=valid;invalid[4]=invalid[3];
    return !select(duplicate,invalid)&&select(duplicate,valid);
}
std::vector<std::uint8_t> sourceFrame(const std::vector<std::uint8_t>& body) {
    dwgBufferW b;b.putModularShort(static_cast<std::int32_t>(body.size()));b.putBytes(body.data(),body.size());
    b.putRawShort16(b.crc16(0xc0c1u,0u,b.size()));return b.data();
}
int main(int argc,char** argv) {
    if(argc==7 && std::string(argv[1])=="--join") {
        std::ifstream mapFile(argv[2],std::ios::binary),dictFile(argv[3],std::ios::binary),styleFile(argv[4],std::ios::binary),xrecordFile(argv[5],std::ios::binary);
        const std::vector<std::uint8_t> mapBody((std::istreambuf_iterator<char>(mapFile)),{}),
            dictBody((std::istreambuf_iterator<char>(dictFile)),{}),styleBody((std::istreambuf_iterator<char>(styleFile)),{}),xrecordBody((std::istreambuf_iterator<char>(xrecordFile)),{});
        if(!mapFile||!dictFile||!styleFile||!xrecordFile||mapBody.empty()||dictBody.empty()||styleBody.empty()||xrecordBody.empty())return 30;
        const auto version=std::string(argv[6])=="r13"?DRW::AC1012:std::string(argv[6])=="r14"?DRW::AC1014:DRW::UNKNOWNV;
        if(version==DRW::UNKNOWNV)return 31;
        auto dict=sourceFrame(dictBody);auto map=sourceFrame(mapBody);const auto mapOffset=static_cast<std::uint32_t>(dict.size());
        dict.insert(dict.end(),map.begin(),map.end());const auto styleOffset=static_cast<std::uint32_t>(dict.size());
        auto style=sourceFrame(styleBody);dict.insert(dict.end(),style.begin(),style.end());const auto xrecordOffset=static_cast<std::uint32_t>(dict.size());
        auto xrecord=sourceFrame(xrecordBody);dict.insert(dict.end(),xrecord.begin(),xrecord.end());LegacyPairSink sink;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||!sink.stagesOk||!sink.pair.matchesXRecord()||sink.pair.matchesStyle(0xdeu)||sink.pair.matches(0x6cu,0xdcu))return 32;}
        sink.pair.reset();sink.stagesOk=true;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version,true)
            ||!sink.stagesOk||!sink.pair.matchesXRecord())return 38;}
        sink.pair.reset();sink.stagesOk=true;sink.wantDictionary=false;sink.wantStyle=false;sink.wantXRecord=false;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)||!sink.stagesOk)return 33;}
        sink.wantDictionary=true;sink.wantMap=false;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)||sink.stagesOk||sink.pair.matches(0x6bu,0xdcu))return 34;}
        sink.pair.reset();sink.stagesOk=true;sink.wantMap=true;sink.wantStyle=false;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||!sink.stagesOk||!sink.pair.matches(0x6bu,0xdcu)||sink.pair.matchesStyle(0xdcu))return 40;}
        sink.wantMap=false;sink.wantDictionary=false;sink.wantStyle=true;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||sink.stagesOk||sink.pair.matchesStyle(0xdcu))return 41;}
        sink.pair.reset();sink.stagesOk=true;sink.wantMap=true;sink.wantDictionary=true;sink.wantStyle=false;sink.duplicateMap=true;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)||sink.stagesOk||sink.pair.matches(0x6bu,0xdcu))return 35;}
        sink.pair.reset();sink.stagesOk=true;sink.duplicateMap=false;sink.failMapAllocation=true;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)||sink.stagesOk||sink.pair.matches(0x6bu,0xdcu))return 36;}
        sink.pair.reset();sink.stagesOk=true;sink.failMapAllocation=false;sink.wantStyle=true;sink.allowStyle=false;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||!sink.stagesOk||!sink.pair.matches(0x6bu,0xdcu)||sink.pair.matchesStyle(0xdcu))return 39;}
        sink.pair.reset();sink.stagesOk=true;sink.allowStyle=true;sink.wantXRecord=true;sink.allowXRecord=false;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||!sink.stagesOk||!sink.pair.matchesStyle(0xdcu)||sink.pair.matchesXRecord())return 42;}
        sink.pair.reset();sink.stagesOk=true;sink.allowXRecord=true;sink.wantXRecord=false;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||!sink.stagesOk||!sink.pair.matchesStyle(0xdcu)||sink.pair.matchesXRecord())return 43;}
        sink.wantMap=false;sink.wantDictionary=false;sink.wantStyle=false;sink.wantXRecord=true;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||sink.stagesOk||sink.pair.matchesXRecord())return 44;}
        sink.pair.reset();sink.stagesOk=true;sink.wantMap=sink.wantDictionary=sink.wantStyle=true;sink.tamperXRecord=true;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)
            ||sink.stagesOk||sink.pair.matchesXRecord())return 45;}
        sink.pair.reset();sink.stagesOk=true;sink.tamperXRecord=false;
        {dwgReader15 reader(nullptr,nullptr);if(!DwgCodePageTestAccess::runPair(reader,sink,dict,mapOffset,styleOffset,xrecordOffset,version)||!sink.stagesOk||!sink.pair.matchesXRecord())return 37;}
        return 0;
    }
    if(argc!=2 && argc!=3)return 2;if(!resourceSelectorGuards())return 20;
    const auto version=argc==3 && std::string(argv[2])=="r13" ? DRW::AC1012
        : argc==3 && std::string(argv[2])=="r14" ? DRW::AC1014 : DRW::AC1018;
    if(argc==3 && version==DRW::AC1018)return 2;
    std::ifstream in(argv[1],std::ios::binary);
    const std::vector<std::uint8_t> body((std::istreambuf_iterator<char>(in)),{});
    if(!in || body.empty())return 3;
    const std::vector<int> modes=version==DRW::AC1018
        ? std::vector<int>{0,1,2,3,4,5,6,7,8,9,10,11,12}
        : std::vector<int>{0,2,3,4,5,6,7,8,9,10,11,12,13};
    for(const int mode:modes){dwgReader15 reader(nullptr,nullptr);CellStyleSourceSink sink;auto bytes=sourceFrame(body);
        if(mode==4)bytes.back()^=1u;dwgBuffer b(bytes.data(),bytes.size(),nullptr);
        if(!DwgCodePageTestAccess::run(reader,sink,b,mode,version))return 10+mode;}
    return 0;
}

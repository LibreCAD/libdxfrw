#include "intern/dxfwholesource.h"
#include "intern/dxfwriter.h"
#include "dx_iface.h"
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <chrono>
#include <filesystem>
#include <iterator>
#include <sstream>
#include <type_traits>
using namespace WholeSourceV2;
// Evidence minting belongs exclusively to dxfRW, never an adapter callback.
static_assert(!std::is_constructible<Completion,Handler*,const void*>::value,"completion must not be externally constructible");
static_assert(!std::is_constructible<Capture,dxfReader&>::value,"capture must not be externally constructible");
static_assert(!std::is_constructible<FinishToken,const void*,bool>::value,"finish proof must not be externally constructible");
static_assert(!std::is_constructible<Ticket,const Source*,std::shared_ptr<Pool>,const void*>::value,"source ticket must not be externally constructible");
static_assert(!std::is_copy_constructible<Ticket>::value&&!std::is_copy_assignable<Ticket>::value
    &&!std::is_move_constructible<Ticket>::value&&!std::is_move_assignable<Ticket>::value,"source ticket must not be transferable");
static_assert(!std::is_copy_constructible<FinishToken>::value&&!std::is_copy_assignable<FinishToken>::value
    &&!std::is_move_constructible<FinishToken>::value&&!std::is_move_assignable<FinishToken>::value,"finish proof must not be transferable");
template<class T,class=void>struct ExposesFinish:std::false_type{};
template<class T>struct ExposesFinish<T,std::void_t<decltype(std::declval<T&>().finish(true))>>:std::true_type{};
template<class T,class=void>struct ExposesCaptureFinish:std::false_type{};
template<class T>struct ExposesCaptureFinish<T,std::void_t<decltype(std::declval<T&>().finish(std::declval<Handler&>(),nullptr))>>:std::true_type{};
static_assert(!ExposesFinish<Completion>::value,"completion minting must be private");
static_assert(!ExposesCaptureFinish<Capture>::value,"capture minting must be private");
template<class T,class=void>struct ExposesCaptureStart:std::false_type{};
template<class T>struct ExposesCaptureStart<T,std::void_t<decltype(std::declval<T&>().start(Limits{}))>>:std::true_type{};
static_assert(!ExposesCaptureStart<Capture>::value,"capture start must be private");
class DxWholeSourceTestAccess {
public:
    static void limits(dx_iface& a,Limits value){a.m_wholeLimits=value;}
    static std::shared_ptr<const Source> get(const dx_iface& a,const dx_data& d){
        const auto& s=d.m_tableDxfSource;const auto& p=s.wholeInput;
        if(!s.closed||!s.successful||s.wholeFailed||!s.wholeFinished||!p
            ||p.get()!=s.wholeInputOwner.get()||p->container!=&d||p->generation!=d.importGeneration
            ||p->containerId!=d.m_entitiesContainerIdentity.value||!p->source
            ||p->source.get()!=s.wholeSourceOwner.get()||p->source->version()!=d.sourceVersion
            ||d.sourceFormat!=dx_source_format::DXF)return {};
        (void)a;return p->source;
    }
};
struct ConsumerAccess {static std::shared_ptr<const Source> get(const dx_iface& c,const dx_data& d){return DxWholeSourceTestAccess::get(c,d);}};
class Consumer:public dx_iface {
public: bool import(const std::string& path,dx_data& data){return fileImport(path,&data,false);}
};
class Adversary;
static bool substituteForeign(Adversary&,const void*,const std::string&,bool&,bool) noexcept;
class Adversary:public Consumer {
public:
    enum class Mode{None,Before,After,CopyField,Skip,Duplicate,Cross,CrossTicket,CrossFinish,WrongData,Generation,SkipFinish,DuplicateFinish,QuotaPoison,ThrowRecord,Reentry};Mode mode=Mode::None;std::string reentryPath;bool reentryHit=false,reentryAccepted=false,foreignHit=false,foreignRead=false;
    void addLayer(const DRW_Layer& layer) override {
        if(mode==Mode::ThrowRecord)throw std::runtime_error("scratch callback fault");
        if(mode==Mode::Reentry&&!reentryHit) {reentryHit=true;auto nested=std::make_unique<dx_data>();reentryAccepted=import(reentryPath,*nested);}
        dx_iface::addLayer(layer);
    }
    void wholeSourcePending(const void* id,const Source& value,const Ticket& t) noexcept override {
        auto& delivery=const_cast<Source&>(value);
        if(mode==Mode::Skip)return;
        if(mode==Mode::CrossTicket||mode==Mode::CrossFinish){
            const bool finishAttack=mode==Mode::CrossFinish;
            if(finishAttack)Consumer::wholeSourcePending(id,value,t);
            foreignRead=substituteForeign(*this,id,reentryPath,foreignHit,finishAttack);return;
        }
        if(mode==Mode::Before){const auto f=delivery.field(0);const_cast<char*>(delivery.value(f).data())[0]^=1;}
        if(mode==Mode::CopyField){auto copy=delivery.field(0);++copy.code;if(copy.code==delivery.field(0).code)return;}
        if(mode==Mode::QuotaPoison){(void)t.verifiedCopy(value,id);(void)t.verifiedCopy(value,id);}
        if(mode==Mode::Cross)Consumer::wholeSourcePending(nullptr,value,t);
        auto* originalData=cData;const auto originalGeneration=originalData?originalData->importGeneration:0;
        if(mode==Mode::WrongData)cData=nullptr;
        if(mode==Mode::Generation&&originalData)++originalData->importGeneration;
        Consumer::wholeSourcePending(id,value,t);
        if(mode==Mode::WrongData)cData=originalData;
        if(mode==Mode::Generation&&originalData)originalData->importGeneration=originalGeneration;
        if(mode==Mode::Duplicate)Consumer::wholeSourcePending(id,value,t);
        if(mode==Mode::After){const auto f=delivery.field(0);const_cast<char*>(delivery.value(f).data())[0]^=1;}
    }
    void wholeSourceFinished(const void* id,const FinishToken& token)noexcept override {
        if(mode==Mode::SkipFinish)return;
        Consumer::wholeSourceFinished(id,token);
        if(mode==Mode::DuplicateFinish)Consumer::wholeSourceFinished(id,token);
    }
};
class Bare:public DRW_Interface,public Handler {
    const void* active=nullptr;std::shared_ptr<const Source> pending,finished;bool invalid=false;unsigned calls=0;
public:
    bool enabled=true;
    unsigned pointCallbacks=0u,lineCallbacks=0u,polylineCallbacks=0u;
    bool wantsWholeSource()const noexcept override{return enabled;}
    void wholeSourceBegin(const void* id)noexcept override {active=id;pending.reset();finished.reset();invalid=false;calls=0;}
    bool wholeSourceSelected(const void* id)const noexcept override{return active==id&&id;}
    void wholeSourcePending(const void* id,const Source& source,const Ticket& ticket)noexcept override {
        if(id!=active||++calls!=1u){invalid=true;return;}pending=ticket.verifiedCopy(source,id);if(!pending)invalid=true;
    }
    void wholeSourceFinished(const void* id,const FinishToken& proof)noexcept override {
        if(id==active&&!invalid&&calls==1u&&proof.validFor(id)&&pending&&pending->state()==State::ThroughEof)finished=pending;
        else finished.reset();
        active=nullptr;
    }
    bool hasAuthority()const noexcept{return static_cast<bool>(finished);}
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
    void addPoint(const DRW_Point &) override {++pointCallbacks;}
    void addLine(const DRW_Line &) override {++lineCallbacks;}
    void addRay(const DRW_Ray &) override {}
    void addXline(const DRW_Xline &) override {}
    void addArc(const DRW_Arc &) override {}
    void addCircle(const DRW_Circle &) override {}
    void addEllipse(const DRW_Ellipse &) override {}
    void addLWPolyline(const DRW_LWPolyline &) override {++polylineCallbacks;}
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
static bool substituteForeign(Adversary& target,const void* outer,const std::string& path,bool& hit,bool finishAttack) noexcept {
    class Forwarder:public Bare {
        Adversary& target;const void* outer;bool& hit;bool finishAttack;
    public:
        Forwarder(Adversary& t,const void* o,bool& h,bool f):target(t),outer(o),hit(h),finishAttack(f){}
        void wholeSourcePending(const void* id,const Source& foreign,const Ticket& ticket) noexcept override {
            if(finishAttack)Bare::wholeSourcePending(id,foreign,ticket);
            else {hit=true;target.Consumer::wholeSourcePending(outer,foreign,ticket);}
        }
        void wholeSourceFinished(const void* id,const FinishToken& token) noexcept override {
            Bare::wholeSourceFinished(id,token);
            if(finishAttack){hit=true;target.Consumer::wholeSourceFinished(outer,token);}
        }
    };
    try {Forwarder f(target,outer,hit,finishAttack);dxfRW reader(path.c_str());return reader.read(&f,false);}
    catch(...) {return false;}
}
bool hidden(const Source& s) {
    bool layer=false,application=false;
    for(std::size_t i=0;i<s.fieldCount();++i) {const auto& f=s.field(i);if(!s.bounds(f))return false;
        if(f.code==0&&f.kind==DxfReadRecordView::Text){layer=s.value(f)=="LAYER";application=false;}
        if(layer&&f.code==102&&s.value(f)=="{TEST_HIDDEN")application=true;
        if(layer&&application&&f.code==340&&s.value(f)=="D")return true;
    }return false;
}
// Locally authored at test runtime; no DWG/DXF fixture is installed.
static std::string sourceText() {
    const std::pair<int,const char*> tags[] = {
        {  0, "SECTION"}, {  2, "HEADER"}, {  9, "$ACADVER"}, {  1, "AC1027"},
        {  9, "$DWGCODEPAGE"}, {  3, "ANSI_1252"}, {  0, "ENDSEC"}, {  0, "SECTION"},
        {  2, "TABLES"}, {  0, "TABLE"}, {  2, "LTYPE"}, {  5, "100"},
        {100, "AcDbSymbolTable"}, { 70, "    2"}, {  0, "LTYPE"}, {  5, "101"},
        {330, "100"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbLinetypeTableRecord"}, {  2, "ByLayer"},
        { 70, "    0"}, {  3, ""}, { 72, "   65"}, { 73, "    0"},
        { 40, "0"}, {  0, "LTYPE"}, {  5, "102"}, {330, "100"},
        {100, "AcDbSymbolTableRecord"}, {100, "AcDbLinetypeTableRecord"}, {  2, "Continuous"}, { 70, "    0"},
        {  3, ""}, { 72, "   65"}, { 73, "    0"}, { 40, "0"},
        {  0, "ENDTAB"}, {  0, "TABLE"}, {  2, "LAYER"}, {  5, "1E0"},
        {100, "AcDbSymbolTable"}, { 70, "    1"}, {  0, "LAYER"}, {  5, "1E1"},
        {330, "1E0"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbLayerTableRecord"}, {  2, "0"},
        { 70, "    0"}, { 62, "    7"}, {  6, "Continuous"}, {  0, "ENDTAB"},
        {  0, "TABLE"}, {  2, "BLOCK_RECORD"}, {  5, "200"}, {100, "AcDbSymbolTable"},
        { 70, "    3"}, {  0, "BLOCK_RECORD"}, {  5, "201"}, {330, "200"},
        {100, "AcDbSymbolTableRecord"}, {100, "AcDbBlockTableRecord"}, {  2, "*Model_Space"}, { 70, "    0"},
        {  0, "BLOCK_RECORD"}, {  5, "202"}, {330, "200"}, {100, "AcDbSymbolTableRecord"},
        {100, "AcDbBlockTableRecord"}, {  2, "*Paper_Space"}, { 70, "    0"}, {  0, "BLOCK_RECORD"},
        {  5, "203"}, {330, "200"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbBlockTableRecord"},
        {  2, "AuthorityBlock"}, { 70, "    0"}, {  0, "ENDTAB"}, {  0, "ENDSEC"},
        {  0, "SECTION"}, {  2, "BLOCKS"}, {  0, "BLOCK"}, {  5, "310"},
        {330, "201"}, {100, "AcDbEntity"}, {  8, "0"}, {100, "AcDbBlockBegin"},
        {  2, "*Model_Space"}, { 70, "    0"}, { 10, "0"}, { 20, "0"},
        { 30, "0"}, {  3, "*Model_Space"}, {  1, ""}, {  0, "ENDBLK"},
        {  5, "311"}, {330, "201"}, {100, "AcDbEntity"}, {  8, "0"},
        {100, "AcDbBlockEnd"}, {  0, "BLOCK"}, {  5, "312"}, {330, "202"},
        {100, "AcDbEntity"}, {  8, "0"}, {100, "AcDbBlockBegin"}, {  2, "*Paper_Space"},
        { 70, "    0"}, { 10, "0"}, { 20, "0"}, { 30, "0"},
        {  3, "*Paper_Space"}, {  1, ""}, {  0, "ENDBLK"}, {  5, "313"},
        {330, "202"}, {100, "AcDbEntity"}, {  8, "0"}, {100, "AcDbBlockEnd"},
        {  0, "BLOCK"}, {  5, "300"}, {330, "203"}, {100, "AcDbEntity"},
        {  8, "0"}, {100, "AcDbBlockBegin"}, {  2, "AuthorityBlock"}, { 70, "    0"},
        { 10, "0"}, { 20, "0"}, { 30, "0"}, {  3, "AuthorityBlock"},
        {  1, ""}, {  0, "MLINE"}, {  5, "D101"}, {330, "203"},
        {100, "AcDbEntity"}, { 62, "    2"}, { 48, "1.25"}, {  8, "0"},
        {100, "AcDbMline"}, {  2, "OLD_ENTITY_NAME"}, {340, "D"}, { 40, "1"},
        { 70, "    1"}, { 71, "    1"}, { 72, "    2"}, { 73, "    2"},
        { 10, "4"}, { 20, "2"}, { 30, "3"}, {210, "0"},
        {220, "0"}, {230, "1"}, { 11, "4"}, { 21, "2"},
        { 31, "3"}, { 12, "1"}, { 22, "0"}, { 32, "0"},
        { 13, "0"}, { 23, "1"}, { 33, "0"}, { 74, "    2"},
        { 41, "0.5"}, { 41, "0"}, { 75, "    0"}, { 74, "    2"},
        { 41, "-0.25"}, { 41, "0"}, { 75, "    0"}, { 11, "14"},
        { 21, "2"}, { 31, "3"}, { 12, "1"}, { 22, "0"},
        { 32, "0"}, { 13, "0"}, { 23, "1"}, { 33, "0"},
        { 74, "    2"}, { 41, "0.5"}, { 41, "0"}, { 75, "    0"},
        { 74, "    2"}, { 41, "-0.25"}, { 41, "0"}, { 75, "    0"},
        {  0, "ENDBLK"}, {  5, "301"}, {330, "203"}, {100, "AcDbEntity"},
        {  8, "0"}, {100, "AcDbBlockEnd"}, {  0, "ENDSEC"}, {  0, "SECTION"},
        {  2, "ENTITIES"}, {  0, "MLINE"}, {  5, "D100"}, {330, "201"},
        {100, "AcDbEntity"}, { 62, "    2"}, { 48, "1.25"}, {  8, "0"},
        {100, "AcDbMline"}, {  2, "OLD_ENTITY_NAME"}, {340, "D"}, { 40, "1"},
        { 70, "    1"}, { 71, "    1"}, { 72, "    2"}, { 73, "    2"},
        { 10, "1"}, { 20, "2"}, { 30, "3"}, {210, "0"},
        {220, "0"}, {230, "1"}, { 11, "1"}, { 21, "2"},
        { 31, "3"}, { 12, "1"}, { 22, "0"}, { 32, "0"},
        { 13, "0"}, { 23, "1"}, { 33, "0"}, { 74, "    2"},
        { 41, "0.5"}, { 41, "0"}, { 75, "    0"}, { 74, "    2"},
        { 41, "-0.25"}, { 41, "0"}, { 75, "    0"}, { 11, "11"},
        { 21, "2"}, { 31, "3"}, { 12, "1"}, { 22, "0"},
        { 32, "0"}, { 13, "0"}, { 23, "1"}, { 33, "0"},
        { 74, "    2"}, { 41, "0.5"}, { 41, "0"}, { 75, "    0"},
        { 74, "    2"}, { 41, "-0.25"}, { 41, "0"}, { 75, "    0"},
        {  0, "ENDSEC"}, {  0, "SECTION"}, {  2, "OBJECTS"}, {  0, "DICTIONARY"},
        {  5, "C"}, {330, "0"}, {100, "AcDbDictionary"}, {280, "    0"},
        {281, "    1"}, {  3, "ACAD_MLINESTYLE"}, {350, "A"}, {  0, "DICTIONARY"},
        {  5, "A"}, {330, "C"}, {100, "AcDbDictionary"}, {280, "    0"},
        {281, "    1"}, {  3, "EFFECTIVE_STYLE"}, {350, "D"}, {  3, "RETARGET_STYLE"},
        {350, "D2"}, {  0, "MLINESTYLE"}, {  5, "D"}, {102, "{ACAD_REACTORS"},
        {330, "A"}, {102, "}"}, {330, "A"}, {100, "AcDbMlineStyle"},
        {  2, "OLD_BODY_NAME"}, { 70, "    2"}, {  3, "source description caf\u00e9^ A\\U+005CU+1234"}, { 62, "  256"},
        { 51, "90"}, { 52, "90"}, { 71, "    2"}, { 49, "0.5"},
        { 62, "    1"}, {  6, "ByLayer"}, { 49, "-0.25"}, { 62, "    3"},
        {  6, "Continuous"}, {  0, "MLINESTYLE"}, {  5, "D2"}, {102, "{ACAD_REACTORS"},
        {330, "A"}, {102, "}"}, {330, "A"}, {100, "AcDbMlineStyle"},
        {  2, "RETARGET_BODY"}, { 70, "    0"}, {  3, "retarget description"}, { 62, "    6"},
        { 51, "90"}, { 52, "90"}, { 71, "    2"}, { 49, "0.5"},
        { 62, "    5"}, {  6, "ByLayer"}, { 49, "-0.25"}, { 62, "    7"},
        {  6, "Continuous"}, {  0, "ENDSEC"}, {  0, "EOF"},
    };
    std::ostringstream out;for(const auto& tag:tags)out<<tag.first<<'\n'<<tag.second<<'\n';return out.str();
}
static bool writeFile(const std::filesystem::path& path,const std::string& bytes){
    std::ofstream out(path,std::ios::binary);out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));return static_cast<bool>(out);
}
static bool encodeBinary(const std::string& text,std::string& result){
    std::ostringstream bytes(std::ios::binary);bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    const bool r12=text.find("AC1009")!=std::string::npos;
    std::unique_ptr<dxfWriter> writer=r12?std::unique_ptr<dxfWriter>(new dxfWriterBinaryR12(&bytes))
        :std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes));
    std::istringstream input(text);std::string code,value;
    while(std::getline(input,code)&&std::getline(input,value)) {
        const auto n=std::stoi(code);bool ok=false;
        // The production binary writer deliberately rejects 999. This local
        // physical decoder probe emits the two-byte code directly; it does not
        // establish native validity of binary 999 comments.
        if(n==999&&!r12){const char marker[]={static_cast<char>(0xe7),static_cast<char>(0x03)};
            bytes.write(marker,2);bytes.write(value.c_str(),static_cast<std::streamsize>(value.size()+1u));continue;}
        switch(dxfValueKindForCode(n)) {
        case DxfValueKind::Str:ok=writer->writeString(n,value);break;
        case DxfValueKind::Dbl:ok=writer->writeDouble(n,std::stod(value));break;
        case DxfValueKind::I16:ok=writer->writeInt16(n,std::stoi(value));break;
        case DxfValueKind::I32:ok=writer->writeInt32(n,std::stoi(value));break;
        case DxfValueKind::I64:ok=writer->writeInt64(n,std::stoll(value));break;
        case DxfValueKind::Bln:ok=writer->writeBool(n,std::stoi(value)!=0);break;
        default:return false;
        }
        if(!ok)return false;
    }
    result=bytes.str();return static_cast<bool>(bytes);
}
static bool binaryGroup90FileCallbackBoundary(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLWPOLYLINE\n5\n2\n8\n0\n90\n1\n70\n0\n10\n4\n20\n5\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete))return false;
    const char countRecord[]={static_cast<char>(90),'\0',1,0,0,0};
    const std::string marker(countRecord,sizeof(countRecord));
    const auto at=complete.find(marker);
    if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)return false;

    Bare sink;sink.enabled=false;dxfRW reader("");unsigned deliveredPoints=0u;
    for(std::size_t valueBytes=0u;valueBytes<4u;++valueBytes){
        const std::string truncated=complete.substr(0u,at+2u+valueBytes);
        const unsigned previousPoints=sink.pointCallbacks;
        if(reader.readBuffer(&sink,false,truncated)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.polylineCallbacks!=0u)return false;
        ++deliveredPoints;
    }
    if(!reader.readBuffer(&sink,false,complete)
        ||sink.pointCallbacks!=deliveredPoints+1u
        ||sink.polylineCallbacks!=1u)return false;

    const auto filePath=directory/"binary-group90-callback-boundary.dxf";
    if(!writeFile(filePath,complete))return false;
    Bare fileSink;fileSink.enabled=false;
    dxfRW fileReader(filePath.string().c_str());
    deliveredPoints=0u;
    for(std::size_t valueBytes=0u;valueBytes<4u;++valueBytes){
        const std::string truncated=complete.substr(0u,at+2u+valueBytes);
        const unsigned previousPoints=fileSink.pointCallbacks;
        if(!writeFile(filePath,truncated)
            ||fileReader.read(&fileSink,false)
            ||fileSink.pointCallbacks!=previousPoints+1u
            ||fileSink.polylineCallbacks!=0u)return false;
        ++deliveredPoints;
    }
    return writeFile(filePath,complete)
        &&fileReader.read(&fileSink,false)
        &&fileSink.pointCallbacks==deliveredPoints+1u
        &&fileSink.polylineCallbacks==1u;
}
static bool writeBinaryGroup90CliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLWPOLYLINE\n5\n2\n8\n0\n90\n1\n70\n0\n10\n4\n20\n5\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete))return false;
    const char countRecord[]={static_cast<char>(90),'\0',1,0,0,0};
    const std::string marker(countRecord,sizeof(countRecord));
    const auto at=complete.find(marker);
    if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos
        ||!writeFile(directory/"group90-complete.dxf",complete))return false;
    for(std::size_t valueBytes=0u;valueBytes<4u;++valueBytes){
        const auto truncated=complete.substr(0u,at+2u+valueBytes);
        if(!writeFile(directory/("group90-truncated-"
                +std::to_string(valueBytes)+".dxf"),truncated))return false;
    }
    return true;
}
static bool writeAsciiGroup10CliCorpus(
    const std::filesystem::path& directory){
    const std::string complete=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n0\nENDSEC\n0\nEOF\n";
    const std::string marker="10\n4e+2\n20\n";
    const auto at=complete.find(marker);
    if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos
        ||!writeFile(directory/"group10-complete.dxf",complete))return false;

    std::string truncatedValue=complete;
    truncatedValue.replace(at,marker.size(),"10\n4e+\n20\n");
    const std::string truncatedEof=complete.substr(0u,at)+"10\n4e+";
    return writeFile(directory/"group10-truncated-value.dxf",truncatedValue)
        &&writeFile(directory/"group10-truncated-eof.dxf",truncatedEof);
}
static bool asciiGroup10FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeAsciiGroup10CliCorpus(directory))return false;
    const auto path=directory/"group10-file-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    for(const char* name:{"group10-truncated-value.dxf",
                          "group10-truncated-eof.dxf"}){
        const auto input=directory/name;
        std::ifstream stream(input,std::ios::binary);
        if(!stream)return false;
        const std::string bytes((std::istreambuf_iterator<char>(stream)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        if(!writeFile(path,bytes)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=0u)return false;
    }
    std::ifstream completeInput(directory/"group10-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const unsigned previousPoints=sink.pointCallbacks;
    return writeFile(path,complete)&&reader.read(&sink,false)
        &&sink.pointCallbacks==previousPoints+1u
        &&sink.lineCallbacks==1u;
}
static bool writeBinaryGroup10CliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"group10-complete.dxf",complete))return false;

    const double value=400.0;
    std::uint64_t bits=0u;
    static_assert(sizeof(value)==sizeof(bits),"Binary DXF real size must be 64-bit");
    std::memcpy(&bits,&value,sizeof(bits));
    const char groupCode[]{10,'\0'};
    std::string marker(groupCode,sizeof(groupCode));
    for(unsigned int index=0u;index<8u;++index)
        marker.push_back(static_cast<char>((bits>>(index*8u))&0xffu));
    const auto at=complete.find(marker);
    if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
        return false;
    for(std::size_t valueBytes=0u;valueBytes<8u;++valueBytes){
        const auto truncated=complete.substr(0u,at+2u+valueBytes);
        if(!writeFile(directory/("group10-truncated-"
                +std::to_string(valueBytes)+".dxf"),truncated))return false;
    }
    return true;
}
static bool binaryGroup10FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryGroup10CliCorpus(directory))return false;
    const auto path=directory/"binary-group10-file-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    for(std::size_t valueBytes=0u;valueBytes<8u;++valueBytes){
        const auto input=directory/("group10-truncated-"
            +std::to_string(valueBytes)+".dxf");
        std::ifstream stream(input,std::ios::binary);
        if(!stream)return false;
        const std::string bytes((std::istreambuf_iterator<char>(stream)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        if(!writeFile(path,bytes)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=0u)return false;
    }
    std::ifstream completeInput(directory/"group10-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const unsigned previousPoints=sink.pointCallbacks;
    return writeFile(path,complete)&&reader.read(&sink,false)
        &&sink.pointCallbacks==previousPoints+1u
        &&sink.lineCallbacks==1u;
}
static bool writeBinaryGroup310CliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n0\nENDSEC\n0\nEOF\n";
    std::string base;
    if(!encodeBinary(text,base))return false;

    const double value=400.0;
    std::uint64_t bits=0u;
    static_assert(sizeof(value)==sizeof(bits),"Binary DXF real size must be 64-bit");
    std::memcpy(&bits,&value,sizeof(bits));
    const char groupCode[]{10,'\0'};
    std::string marker(groupCode,sizeof(groupCode));
    for(unsigned int index=0u;index<8u;++index)
        marker.push_back(static_cast<char>((bits>>(index*8u))&0xffu));
    const auto at=base.find(marker);
    if(at==std::string::npos||base.find(marker,at+1u)!=std::string::npos)
        return false;

    const char group310Bytes[]{0x36,0x01,0x03,
        static_cast<char>(0xa1),0x00,0x7f};
    const std::string group310(group310Bytes,sizeof(group310Bytes));
    std::string complete=base;
    complete.insert(at,group310);
    if(!writeFile(directory/"group310-complete.dxf",complete))return false;

    const std::string prefix=base.substr(0u,at);
    if(!writeFile(directory/"group310-length-truncated.dxf",
            prefix+group310.substr(0u,2u)))return false;
    for(std::size_t payloadBytes=0u;payloadBytes<3u;++payloadBytes){
        if(!writeFile(directory/("group310-payload-truncated-"
                +std::to_string(payloadBytes)+".dxf"),
                prefix+group310.substr(0u,3u+payloadBytes)))return false;
    }
    return true;
}
static bool binaryGroup310FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryGroup310CliCorpus(directory))return false;
    const auto path=directory/"binary-group310-file-callback-boundary.dxf";
    const std::vector<std::string> cases{
        "group310-length-truncated",
        "group310-payload-truncated-0",
        "group310-payload-truncated-1",
        "group310-payload-truncated-2"};
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    for(const auto& caseName:cases){
        std::ifstream input(directory/(caseName+".dxf"),std::ios::binary);
        if(!input)return false;
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        if(!writeFile(path,bytes)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=0u)return false;
    }
    std::ifstream completeInput(directory/"group310-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const unsigned previousPoints=sink.pointCallbacks;
    return writeFile(path,complete)&&reader.read(&sink,false)
        &&sink.pointCallbacks==previousPoints+1u
        &&sink.lineCallbacks==1u;
}
static bool writeBinaryGroup310LimitCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n0\nENDSEC\n0\nEOF\n";
    std::string base;
    if(!encodeBinary(text,base))return false;

    const double value=400.0;
    std::uint64_t bits=0u;
    static_assert(sizeof(value)==sizeof(bits),"Binary DXF real size must be 64-bit");
    std::memcpy(&bits,&value,sizeof(bits));
    const char groupCode[]{10,'\0'};
    std::string marker(groupCode,sizeof(groupCode));
    for(unsigned int index=0u;index<8u;++index)
        marker.push_back(static_cast<char>((bits>>(index*8u))&0xffu));
    const auto at=base.find(marker);
    if(at==std::string::npos||base.find(marker,at+1u)!=std::string::npos)
        return false;

    const unsigned char groupCode310[]{0x36u,0x01u};
    const auto writeChunk=[&](const char* filename,std::size_t chunkLength){
        std::string bytes=base.substr(0u,at);
        bytes.append(reinterpret_cast<const char*>(groupCode310),
            sizeof(groupCode310));
        const auto declaredLength=static_cast<unsigned char>(chunkLength);
        bytes.append(reinterpret_cast<const char*>(&declaredLength),1u);
        std::vector<unsigned char> payload(chunkLength,0u);
        for(std::size_t index=0u;index<payload.size();++index)
            payload[index]=static_cast<unsigned char>(0x41u+(index%53u));
        bytes.append(reinterpret_cast<const char*>(payload.data()),payload.size());
        bytes.append(base.substr(at));
        return writeFile(directory/filename,bytes);
    };
    return writeChunk("group310-limit-valid-127.dxf",127u)
        &&writeChunk("group310-limit-malformed-128.dxf",128u);
}
static bool binaryGroup310LengthLimitBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryGroup310LimitCorpus(directory))return false;
    const auto path=directory/"binary-group310-length-limit.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream malformedInput(directory/"group310-limit-malformed-128.dxf",
        std::ios::binary);
    if(!malformedInput)return false;
    const std::string malformed((std::istreambuf_iterator<char>(malformedInput)),{});
    if(!writeFile(path,malformed)||reader.read(&sink,false)
        ||sink.pointCallbacks!=1u||sink.lineCallbacks!=0u)return false;
    std::ifstream validInput(directory/"group310-limit-valid-127.dxf",
        std::ios::binary);
    if(!validInput)return false;
    const std::string valid((std::istreambuf_iterator<char>(validInput)),{});
    return writeFile(path,valid)&&reader.read(&sink,false)
        &&sink.pointCallbacks==2u&&sink.lineCallbacks==1u;
}
static bool writeBinaryGroup319CliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n0\nENDSEC\n0\nEOF\n";
    std::string base;
    if(!encodeBinary(text,base))return false;

    const double value=400.0;
    std::uint64_t bits=0u;
    static_assert(sizeof(value)==sizeof(bits),"Binary DXF real size must be 64-bit");
    std::memcpy(&bits,&value,sizeof(bits));
    const char groupCode[]{10,'\0'};
    std::string marker(groupCode,sizeof(groupCode));
    for(unsigned int index=0u;index<8u;++index)
        marker.push_back(static_cast<char>((bits>>(index*8u))&0xffu));
    const auto at=base.find(marker);
    if(at==std::string::npos||base.find(marker,at+1u)!=std::string::npos)
        return false;

    const unsigned char groupCode319[]{0x3fu,0x01u};
    const char length=3;
    const unsigned char payload[]{0xa1u,0x00u,0x7fu};
    std::string record;
    record.append(reinterpret_cast<const char*>(groupCode319),
        sizeof(groupCode319));
    record.push_back(length);
    record.append(reinterpret_cast<const char*>(payload),sizeof(payload));
    const std::string prefix=base.substr(0u,at);
    std::string complete=base;
    complete.insert(at,record);
    if(!writeFile(directory/"group319-complete.dxf",complete)
        ||!writeFile(directory/"group319-length-truncated.dxf",
            prefix+record.substr(0u,2u)))return false;
    for(std::size_t payloadBytes=0u;payloadBytes<3u;++payloadBytes){
        if(!writeFile(directory/("group319-payload-truncated-"
                +std::to_string(payloadBytes)+".dxf"),
                prefix+record.substr(0u,3u+payloadBytes)))return false;
    }
    return true;
}
static bool binaryGroup319FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryGroup319CliCorpus(directory))return false;
    const auto path=directory/"binary-group319-file-callback-boundary.dxf";
    const std::vector<std::string> cases{
        "group319-length-truncated",
        "group319-payload-truncated-0",
        "group319-payload-truncated-1",
        "group319-payload-truncated-2"};
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    for(const auto& caseName:cases){
        std::ifstream input(directory/(caseName+".dxf"),std::ios::binary);
        if(!input)return false;
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        if(!writeFile(path,bytes)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=0u)return false;
    }
    std::ifstream completeInput(directory/"group319-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const unsigned previousPoints=sink.pointCallbacks;
    return writeFile(path,complete)&&reader.read(&sink,false)
        &&sink.pointCallbacks==previousPoints+1u
        &&sink.lineCallbacks==1u;
}
static bool writeBinaryDxfChunkCodeFamilyCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n0\nENDSEC\n0\nEOF\n";
    std::string base;
    if(!encodeBinary(text,base))return false;

    const double value=400.0;
    std::uint64_t bits=0u;
    static_assert(sizeof(value)==sizeof(bits),"Binary DXF real size must be 64-bit");
    std::memcpy(&bits,&value,sizeof(bits));
    const char groupCode[]{10,'\0'};
    std::string marker(groupCode,sizeof(groupCode));
    for(unsigned int index=0u;index<8u;++index)
        marker.push_back(static_cast<char>((bits>>(index*8u))&0xffu));
    const auto at=base.find(marker);
    if(at==std::string::npos||base.find(marker,at+1u)!=std::string::npos)
        return false;

    const std::string prefix=base.substr(0u,at);
    const unsigned char payload[]{0xa1u,0x00u,0x7fu};
    for(int code=311;code<=318;++code){
        const unsigned char groupBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        std::string record;
        record.append(reinterpret_cast<const char*>(groupBytes),sizeof(groupBytes));
        record.push_back(3);
        record.append(reinterpret_cast<const char*>(payload),sizeof(payload));
        std::string complete=base;
        complete.insert(at,record);
        const std::string group="group"+std::to_string(code);
        if(!writeFile(directory/(group+"-complete.dxf"),complete)
            ||!writeFile(directory/(group+"-length-truncated.dxf"),
                prefix+record.substr(0u,2u)))return false;
        for(std::size_t payloadBytes=0u;payloadBytes<3u;++payloadBytes){
            if(!writeFile(directory/(group+"-payload-truncated-"
                    +std::to_string(payloadBytes)+".dxf"),
                    prefix+record.substr(0u,3u+payloadBytes)))return false;
        }
    }
    return true;
}
static bool binaryDxfChunkCodeFamilyFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfChunkCodeFamilyCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-chunk-code-family-file-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    for(int code=311;code<=318;++code){
        const std::string group="group"+std::to_string(code);
        const std::vector<std::string> cases{
            group+"-length-truncated",
            group+"-payload-truncated-0",
            group+"-payload-truncated-1",
            group+"-payload-truncated-2"};
        for(const auto& caseName:cases){
            std::ifstream input(directory/(caseName+".dxf"),std::ios::binary);
            if(!input)return false;
            const std::string bytes((std::istreambuf_iterator<char>(input)),{});
            const unsigned previousPoints=sink.pointCallbacks;
            const unsigned previousLines=sink.lineCallbacks;
            if(!writeFile(path,bytes)||reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+1u
                ||sink.lineCallbacks!=previousLines)return false;
        }
        std::ifstream completeInput(directory/(group+"-complete.dxf"),
            std::ios::binary);
        if(!completeInput)return false;
        const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        const unsigned previousLines=sink.lineCallbacks;
        if(!writeFile(path,complete)||!reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=previousLines+1u)return false;
    }
    return true;
}
static bool writeBinaryDxfGroup1004CliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string base;
    if(!encodeBinary(text,base))return false;

    const char endSection[]{0,'\0','E','N','D','S','E','C','\0'};
    const std::string marker(endSection,sizeof(endSection));
    const auto at=base.rfind(marker);
    if(at==std::string::npos)return false;

    const unsigned char groupCode[]{0xecu,0x03u};
    const unsigned char payload[]{0xa1u,0x00u,0x7fu};
    std::string record(reinterpret_cast<const char*>(groupCode),sizeof(groupCode));
    record.push_back(3);
    record.append(reinterpret_cast<const char*>(payload),sizeof(payload));
    std::string complete=base;
    complete.insert(at,record);
    const std::string prefix=base.substr(0u,at);
    const bool written=writeFile(directory/"group1004-complete.dxf",complete)
        &&writeFile(directory/"group1004-length-truncated.dxf",
            prefix+record.substr(0u,2u))
        &&writeFile(directory/"group1004-payload-truncated-0.dxf",
            prefix+record.substr(0u,3u))
        &&writeFile(directory/"group1004-payload-truncated-1.dxf",
            prefix+record.substr(0u,4u))
        &&writeFile(directory/"group1004-payload-truncated-2.dxf",
            prefix+record.substr(0u,5u));
    return written;
}
static bool binaryDxfGroup1004FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfGroup1004CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-group1004-file-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    const std::vector<std::string> cases{
        "group1004-length-truncated",
        "group1004-payload-truncated-0",
        "group1004-payload-truncated-1",
        "group1004-payload-truncated-2"};
    for(const auto& caseName:cases){
        std::ifstream input(directory/(caseName+".dxf"),std::ios::binary);
        if(!input)return false;
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        const unsigned previousLines=sink.lineCallbacks;
        if(!writeFile(path,bytes)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=previousLines)return false;
    }
    std::ifstream completeInput(directory/"group1004-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const unsigned previousPoints=sink.pointCallbacks;
    const unsigned previousLines=sink.lineCallbacks;
    return writeFile(path,complete)&&reader.read(&sink,false)
        &&sink.pointCallbacks==previousPoints+1u
        &&sink.lineCallbacks==previousLines+1u;
}
static bool writeBinaryDxfGroup1004LimitCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string base;
    if(!encodeBinary(text,base))return false;

    const char endSection[]{0,'\0','E','N','D','S','E','C','\0'};
    const std::string marker(endSection,sizeof(endSection));
    const auto at=base.rfind(marker);
    if(at==std::string::npos)return false;

    const auto makeRecord=[](std::size_t length){
        const unsigned char groupCode[]{0xecu,0x03u};
        std::string record(reinterpret_cast<const char*>(groupCode),sizeof(groupCode));
        record.push_back(static_cast<char>(length));
        for(std::size_t index=0u;index<length;++index)
            record.push_back(static_cast<char>((index*37u+0xa1u)&0xffu));
        return record;
    };
    std::string valid=base;
    valid.insert(at,makeRecord(127u));
    std::string oversized=base;
    oversized.insert(at,makeRecord(128u));
    return writeFile(directory/"group1004-length-127-complete.dxf",valid)
        &&writeFile(directory/"group1004-length-128-complete.dxf",oversized);
}
static bool binaryDxfGroup1004LengthLimitBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfGroup1004LimitCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-group1004-length-limit-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream oversizedInput(directory/"group1004-length-128-complete.dxf",
        std::ios::binary);
    if(!oversizedInput)return false;
    const std::string oversized((std::istreambuf_iterator<char>(oversizedInput)),{});
    if(!writeFile(path,oversized)||reader.read(&sink,false)
        ||sink.pointCallbacks!=1u||sink.lineCallbacks!=0u)return false;

    std::ifstream validInput(directory/"group1004-length-127-complete.dxf",
        std::ios::binary);
    if(!validInput)return false;
    const std::string valid((std::istreambuf_iterator<char>(validInput)),{});
    return writeFile(path,valid)&&reader.read(&sink,false)
        &&sink.pointCallbacks==2u&&sink.lineCallbacks==1u;
}
static bool writeBinaryDxfGroup1001TerminatorCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete))return false;

    const unsigned char codeBytes[]{0xe9u,0x03u};
    std::string marker(reinterpret_cast<const char*>(codeBytes),sizeof(codeBytes));
    marker.append("SECURITY_APP");
    marker.push_back('\0');
    const auto at=complete.find(marker);
    if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
        return false;
    const std::size_t valueEnd=at+sizeof(codeBytes)+std::string("SECURITY_APP").size();
    return writeFile(directory/"group1001-complete.dxf",complete)
        &&writeFile(directory/"group1001-missing-terminator.dxf",
            complete.substr(0u,valueEnd));
}
static bool binaryDxfGroup1001TerminatorFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfGroup1001TerminatorCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-group1001-terminator-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream malformedInput(directory/"group1001-missing-terminator.dxf",
        std::ios::binary);
    if(!malformedInput)return false;
    const std::string malformed((std::istreambuf_iterator<char>(malformedInput)),{});
    if(!writeFile(path,malformed)||reader.read(&sink,false)
        ||sink.pointCallbacks!=1u||sink.lineCallbacks!=0u)return false;

    std::ifstream completeInput(directory/"group1001-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    return writeFile(path,complete)&&reader.read(&sink,false)
        &&sink.pointCallbacks==2u&&sink.lineCallbacks==1u;
}
static bool writeBinaryDxfXdataStringFamilyCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1000\nsecurity xdata text\n1003\n0\n1005\n1\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-string-family-complete.dxf",complete))
        return false;

    for(const auto& item:std::vector<std::pair<int,std::string>>{
            {1000,"security xdata text"},{1003,"0"},{1005,"1"}}){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(item.first&0xff),
            static_cast<unsigned char>((item.first>>8)&0xff)};
        std::string marker(reinterpret_cast<const char*>(codeBytes),sizeof(codeBytes));
        marker.append(item.second);
        marker.push_back('\0');
        const auto at=complete.find(marker);
        if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
            return false;
        const std::size_t valueEnd=at+sizeof(codeBytes)+item.second.size();
        if(!writeFile(directory/("group"+std::to_string(item.first)
                +"-missing-terminator.dxf"),complete.substr(0u,valueEnd)))
            return false;
    }
    return true;
}
static bool binaryDxfXdataStringFamilyFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataStringFamilyCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-string-family-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    for(int code:{1000,1003,1005}){
        const auto malformedPath=directory/("group"+std::to_string(code)
            +"-missing-terminator.dxf");
        std::ifstream malformedInput(malformedPath,std::ios::binary);
        if(!malformedInput)return false;
        const std::string malformed((std::istreambuf_iterator<char>(malformedInput)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        const unsigned previousLines=sink.lineCallbacks;
        if(!writeFile(path,malformed)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=previousLines)return false;

        std::ifstream completeInput(directory/"xdata-string-family-complete.dxf",
            std::ios::binary);
        if(!completeInput)return false;
        const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
        if(!writeFile(path,complete)||!reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+2u
            ||sink.lineCallbacks!=previousLines+1u)return false;
    }
    return true;
}
static bool writeBinaryDxfXdataBraceCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1002\n{\n1000\nnested xdata value\n1002\n}\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string balanced;
    if(!encodeBinary(text,balanced))return false;

    const unsigned char codeBytes[]{0xeau,0x03u};
    std::string closing(reinterpret_cast<const char*>(codeBytes),sizeof(codeBytes));
    closing.append("}");
    closing.push_back('\0');
    const auto at=balanced.find(closing);
    if(at==std::string::npos||balanced.find(closing,at+1u)!=std::string::npos)
        return false;
    std::string unclosed=balanced;
    unclosed.erase(at,closing.size());
    return writeFile(directory/"xdata-brace-balanced.dxf",balanced)
        &&writeFile(directory/"xdata-brace-unclosed.dxf",unclosed);
}
static bool binaryDxfXdataBraceFileReaderBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataBraceCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-brace-file-reader-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream unclosedInput(directory/"xdata-brace-unclosed.dxf",
        std::ios::binary);
    if(!unclosedInput)return false;
    const std::string unclosed((std::istreambuf_iterator<char>(unclosedInput)),{});
    if(!writeFile(path,unclosed)||!reader.read(&sink,false)
        ||sink.pointCallbacks!=1u||sink.lineCallbacks!=1u)return false;

    std::ifstream balancedInput(directory/"xdata-brace-balanced.dxf",
        std::ios::binary);
    if(!balancedInput)return false;
    const std::string balanced((std::istreambuf_iterator<char>(balancedInput)),{});
    return writeFile(path,balanced)&&reader.read(&sink,false)
        &&sink.pointCallbacks==2u&&sink.lineCallbacks==2u;
}
static bool writeBinaryDxfXdataVectorFamilyCliCorpus(
    const std::filesystem::path& directory){
    static_assert(sizeof(double)==8u,
        "Binary DXF double records must carry eight payload bytes");
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1010\n1.125\n1020\n-2.25\n1030\n3.5\n"
        "1011\n4.75\n1021\n-5.125\n1031\n6.25\n"
        "1012\n7.5\n1022\n-8.625\n1032\n9.25\n"
        "1013\n10.5\n1023\n-11.75\n1033\n12.875\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-vector-family-complete.dxf",complete))
        return false;

    for(int code:{1010,1020,1030,1011,1021,1031,
                  1012,1022,1032,1013,1023,1033}){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker);
        if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
            return false;
        for(std::size_t prefix=0u;prefix<8u;++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
static bool binaryDxfXdataVectorFamilyFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataVectorFamilyCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-vector-family-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    const std::string complete=[&](){
        std::ifstream input(directory/"xdata-vector-family-complete.dxf",
            std::ios::binary);
        return input?std::string((std::istreambuf_iterator<char>(input)),{})
                    :std::string{};
    }();
    if(complete.empty())return false;
    for(int code:{1010,1020,1030,1011,1021,1031,
                  1012,1022,1032,1013,1023,1033}){
        for(unsigned prefix=0u;prefix<8u;++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previousPoints=sink.pointCallbacks;
            const unsigned previousLines=sink.lineCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+1u
                ||sink.lineCallbacks!=previousLines)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+2u
                ||sink.lineCallbacks!=previousLines+1u)return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXdataScalarDoubleCliCorpus(
    const std::filesystem::path& directory){
    static_assert(sizeof(double)==8u,
        "Binary DXF double records must carry eight payload bytes");
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1040\n1.125\n1041\n-2.25\n1042\n3.5\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-scalar-double-complete.dxf",complete))
        return false;

    for(int code:{1040,1041,1042}){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker);
        if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
            return false;
        for(std::size_t prefix=0u;prefix<8u;++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
static bool binaryDxfXdataScalarDoubleFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataScalarDoubleCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-scalar-double-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-scalar-double-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code:{1040,1041,1042}){
        for(unsigned prefix=0u;prefix<8u;++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previousPoints=sink.pointCallbacks;
            const unsigned previousLines=sink.lineCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+1u
                ||sink.lineCallbacks!=previousLines)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+2u
                ||sink.lineCallbacks!=previousLines+1u)return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXdataDouble1043CliCorpus(
    const std::filesystem::path& directory){
    static_assert(sizeof(double)==8u,
        "Binary DXF double records must carry eight payload bytes");
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1043\n12345.6789\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-double-1043-complete.dxf",complete))
        return false;
    const unsigned char codeBytes[]{1043u&0xffu,(1043u>>8u)&0xffu};
    const std::string marker(reinterpret_cast<const char*>(codeBytes),
                             sizeof(codeBytes));
    const auto at=complete.find(marker);
    if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
        return false;
    for(std::size_t prefix=0u;prefix<8u;++prefix){
        const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
        const auto name="group1043-payload-prefix-"+std::to_string(prefix)+".dxf";
        if(!writeFile(directory/name,malformed))return false;
    }
    return true;
}
static bool binaryDxfXdataDouble1043FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataDouble1043CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-double-1043-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-double-1043-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(unsigned prefix=0u;prefix<8u;++prefix){
        const auto malformedPath=directory/(
            "group1043-payload-prefix-"+std::to_string(prefix)+".dxf");
        std::ifstream malformedInput(malformedPath,std::ios::binary);
        if(!malformedInput)return false;
        const std::string malformed(
            (std::istreambuf_iterator<char>(malformedInput)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        const unsigned previousLines=sink.lineCallbacks;
        if(!writeFile(path,malformed)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=previousLines)return false;
        if(!writeFile(path,complete)||!reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+2u
            ||sink.lineCallbacks!=previousLines+1u)return false;
    }
    return true;
}
static bool writeBinaryDxfXdataDoubles1044To1059CliCorpus(
    const std::filesystem::path& directory){
    static_assert(sizeof(double)==8u,
        "Binary DXF double records must carry eight payload bytes");
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n";
    for(int code=1044;code<=1059;++code)
        text+=std::to_string(code)+"\n"+std::to_string(code+0.125)+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-doubles-1044-1059-complete.dxf",complete))
        return false;
    for(int code=1044;code<=1059;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker);
        if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
            return false;
        for(std::size_t prefix=0u;prefix<8u;++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
static bool binaryDxfXdataDoubles1044To1059FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataDoubles1044To1059CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-doubles-1044-1059-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-doubles-1044-1059-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=1044;code<=1059;++code){
        for(unsigned prefix=0u;prefix<8u;++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previousPoints=sink.pointCallbacks;
            const unsigned previousLines=sink.lineCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+1u
                ||sink.lineCallbacks!=previousLines)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+2u
                ||sink.lineCallbacks!=previousLines+1u)return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXdataIntegers1060To1069CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n";
    for(int code=1060;code<=1069;++code)
        text+=std::to_string(code)+"\n"+std::to_string(code-1050)+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-integers-1060-1069-complete.dxf",complete))
        return false;
    for(int code=1060;code<=1069;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker);
        if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
            return false;
        for(std::size_t prefix=0u;prefix<2u;++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
static bool binaryDxfXdataIntegers1060To1069FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataIntegers1060To1069CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-integers-1060-1069-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-integers-1060-1069-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=1060;code<=1069;++code){
        for(unsigned prefix=0u;prefix<2u;++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previousPoints=sink.pointCallbacks;
            const unsigned previousLines=sink.lineCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+1u
                ||sink.lineCallbacks!=previousLines)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+2u
                ||sink.lineCallbacks!=previousLines+1u)return false;
        }
    }
    return true;
}
static std::int64_t binaryDxfXrecordI64Value(int code){
    return INT64_C(1000000000001)+code;
}
static bool writeBinaryDxfXrecordI64Groups160To169CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n20\n330\n0\n100\nAcDbXrecord\n";
    for(int code=160;code<=169;++code)
        text+=std::to_string(code)+"\n"
            +std::to_string(binaryDxfXrecordI64Value(code))+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-i64-groups-160-169-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=160;code<=169;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos)return false;
        searchFrom=at+sizeof(codeBytes)+sizeof(std::int64_t);
        for(std::size_t prefix=0u;prefix<sizeof(std::int64_t);++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordI64Sink:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=160+static_cast<int>(i);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::INTEGER64
                ||values[i].i64_val()!=binaryDxfXrecordI64Value(code))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordI64Groups160To169FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordI64Groups160To169CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-i64-160-169-callback-boundary.dxf";
    BinaryDxfXrecordI64Sink sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-i64-groups-160-169-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=160;code<=169;++code){
        for(unsigned prefix=0u;prefix<sizeof(std::int64_t);++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::int32_t binaryDxfXrecordI16Value(int code){
    return code-200;
}
static bool writeBinaryDxfXrecordI16Groups170To179CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n21\n330\n0\n100\nAcDbXrecord\n";
    for(int code=170;code<=179;++code)
        text+=std::to_string(code)+"\n"
            +std::to_string(binaryDxfXrecordI16Value(code))+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-i16-groups-170-179-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=170;code<=179;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos)return false;
        searchFrom=at+sizeof(codeBytes)+sizeof(std::int16_t);
        for(std::size_t prefix=0u;prefix<sizeof(std::int16_t);++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordI16Sink:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=170+static_cast<int>(i);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::INTEGER
                ||values[i].i_val()!=binaryDxfXrecordI16Value(code))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordI16Groups170To179FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordI16Groups170To179CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-i16-170-179-callback-boundary.dxf";
    BinaryDxfXrecordI16Sink sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-i16-groups-170-179-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=170;code<=179;++code){
        for(unsigned prefix=0u;prefix<sizeof(std::int16_t);++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::int32_t binaryDxfXrecordI16Value60To79(int code){
    return -code;
}
static bool writeBinaryDxfXrecordI16Groups60To79CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n22\n330\n0\n100\nAcDbXrecord\n";
    for(int code=60;code<=79;++code)
        text+=std::to_string(code)+"\n"
            +std::to_string(binaryDxfXrecordI16Value60To79(code))+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-i16-groups-60-79-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=60;code<=79;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos)return false;
        searchFrom=at+sizeof(codeBytes)+sizeof(std::int16_t);
        for(std::size_t prefix=0u;prefix<sizeof(std::int16_t);++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordI16Sink60To79:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=20u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=60+static_cast<int>(i);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::INTEGER
                ||values[i].i_val()!=binaryDxfXrecordI16Value60To79(code))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordI16Groups60To79FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordI16Groups60To79CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-i16-60-79-callback-boundary.dxf";
    BinaryDxfXrecordI16Sink60To79 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-i16-groups-60-79-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=60;code<=79;++code){
        for(unsigned prefix=0u;prefix<sizeof(std::int16_t);++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::int32_t binaryDxfXrecordI16Value270To279(int code){
    return code-300;
}
static bool writeBinaryDxfXrecordI16Groups270To279CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n23\n330\n0\n100\nAcDbXrecord\n";
    for(int code=270;code<=279;++code)
        text+=std::to_string(code)+"\n"
            +std::to_string(binaryDxfXrecordI16Value270To279(code))+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-i16-groups-270-279-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=270;code<=279;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos)return false;
        searchFrom=at+sizeof(codeBytes)+sizeof(std::int16_t);
        for(std::size_t prefix=0u;prefix<sizeof(std::int16_t);++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordI16Sink270To279:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=270+static_cast<int>(i);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::INTEGER
                ||values[i].i_val()!=binaryDxfXrecordI16Value270To279(code))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordI16Groups270To279FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordI16Groups270To279CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-i16-270-279-callback-boundary.dxf";
    BinaryDxfXrecordI16Sink270To279 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-i16-groups-270-279-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=270;code<=279;++code){
        for(unsigned prefix=0u;prefix<sizeof(std::int16_t);++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::int32_t binaryDxfXrecordI32Value90To99(int code){
    return code-1000;
}
static bool writeBinaryDxfXrecordI32Groups90To99CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n24\n330\n0\n100\nAcDbXrecord\n";
    for(int code=90;code<=99;++code)
        text+=std::to_string(code)+"\n"
            +std::to_string(binaryDxfXrecordI32Value90To99(code))+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-i32-groups-90-99-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=90;code<=99;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos)return false;
        searchFrom=at+sizeof(codeBytes)+sizeof(std::int32_t);
        for(std::size_t prefix=0u;prefix<sizeof(std::int32_t);++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordI32Sink90To99:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=90+static_cast<int>(i);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::INTEGER
                ||values[i].i_val()!=binaryDxfXrecordI32Value90To99(code))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordI32Groups90To99FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordI32Groups90To99CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-i32-90-99-callback-boundary.dxf";
    BinaryDxfXrecordI32Sink90To99 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-i32-groups-90-99-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=90;code<=99;++code){
        for(unsigned prefix=0u;prefix<sizeof(std::int32_t);++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static double binaryDxfXrecordDoubleValue140To149(int code){
    return static_cast<double>(code)+0.25;
}
static bool writeBinaryDxfXrecordDoubles140To149CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n25\n330\n0\n100\nAcDbXrecord\n";
    for(int code=140;code<=149;++code)
        text+=std::to_string(code)+"\n"
            +std::to_string(binaryDxfXrecordDoubleValue140To149(code))+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-doubles-groups-140-149-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=140;code<=149;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos)return false;
        searchFrom=at+sizeof(codeBytes)+sizeof(double);
        for(std::size_t prefix=0u;prefix<sizeof(double);++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordDoubleSink140To149:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=140+static_cast<int>(i);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::DOUBLE
                ||values[i].d_val()!=binaryDxfXrecordDoubleValue140To149(code))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordDoubles140To149FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordDoubles140To149CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-doubles-140-149-callback-boundary.dxf";
    BinaryDxfXrecordDoubleSink140To149 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-doubles-groups-140-149-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=140;code<=149;++code){
        for(unsigned prefix=0u;prefix<sizeof(double);++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::string binaryDxfDoubleBytes(double value);
static double binaryDxfXrecordDoubleValue38To59(int code){
    return static_cast<double>(code)+0.25;
}
static bool writeBinaryDxfXrecordDoubles38To59CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n2B\n330\n0\n100\nAcDbXrecord\n";
    for(int code=38;code<=59;++code)
        text+=std::to_string(code)+"\n"
            +std::to_string(binaryDxfXrecordDoubleValue38To59(code))+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-doubles-groups-38-59-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=38;code<=59;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos)return false;
        const std::size_t payloadAt=at+marker.size();
        const auto payload=binaryDxfDoubleBytes(
            binaryDxfXrecordDoubleValue38To59(code));
        if(complete.compare(payloadAt,payload.size(),payload)!=0)return false;
        searchFrom=payloadAt+payload.size();
        for(std::size_t prefix=0u;prefix<sizeof(double);++prefix){
            const auto malformed=complete.substr(0u,payloadAt+prefix);
            const auto name="group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordDoubleSink38To59:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=22u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=38+static_cast<int>(i);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::DOUBLE
                ||values[i].d_val()!=binaryDxfXrecordDoubleValue38To59(code))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordDoubles38To59FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordDoubles38To59CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-doubles-38-59-callback-boundary.dxf";
    BinaryDxfXrecordDoubleSink38To59 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-doubles-groups-38-59-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=38;code<=59;++code){
        for(unsigned prefix=0u;prefix<sizeof(double);++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static const std::string& binaryDxfXrecordTextValue1To4(){
    static const std::string value="xrecord-test-val";
    return value;
}
static bool writeBinaryDxfXrecordTextGroups1To4CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n26\n330\n0\n100\nAcDbXrecord\n";
    for(int code=1;code<=4;++code)
        text+=std::to_string(code)+"\n"+binaryDxfXrecordTextValue1To4()+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-text-groups-1-4-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    const auto& value=binaryDxfXrecordTextValue1To4();
    for(int code=1;code<=4;++code){
        const auto at=complete.find(value,searchFrom);
        if(at==std::string::npos||at+value.size()>=complete.size()
            ||complete[at+value.size()]!='\0')return false;
        searchFrom=at+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+prefix);
            const auto name="group"+std::to_string(code)+"-text-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordTextSink1To4:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=4u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            if(values[i].code()!=static_cast<int>(i+1u)
                ||values[i].type()!=DRW_Variant::STRING
                ||!values[i].content.s
                ||*values[i].content.s!=binaryDxfXrecordTextValue1To4())
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordTextGroups1To4FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordTextGroups1To4CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-text-1-4-callback-boundary.dxf";
    BinaryDxfXrecordTextSink1To4 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-text-groups-1-4-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const auto& value=binaryDxfXrecordTextValue1To4();
    for(int code=1;code<=4;++code){
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-text-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXrecordTextGroups6To9CliCorpus(
    const std::filesystem::path& directory){
    const std::string value="xrecord-test-val";
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n27\n330\n0\n100\nAcDbXrecord\n";
    for(int code=6;code<=9;++code)
        text+=std::to_string(code)+"\n"+value+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-text-groups-6-9-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=6;code<=9;++code){
        const auto at=complete.find(value,searchFrom);
        if(at==std::string::npos||at+value.size()>=complete.size()
            ||complete[at+value.size()]!='\0')return false;
        searchFrom=at+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+prefix);
            const auto name="group"+std::to_string(code)+"-text-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordTextSink6To9:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=4u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            if(values[i].code()!=static_cast<int>(i+6u)
                ||values[i].type()!=DRW_Variant::STRING
                ||!values[i].content.s
                ||*values[i].content.s!="xrecord-test-val")
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordTextGroups6To9FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordTextGroups6To9CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-text-6-9-callback-boundary.dxf";
    BinaryDxfXrecordTextSink6To9 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-text-groups-6-9-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const std::string value="xrecord-test-val";
    for(int code=6;code<=9;++code){
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-text-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXrecordTextGroups300To309CliCorpus(
    const std::filesystem::path& directory){
    const std::string value="xrecord-test-val";
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n28\n330\n0\n100\nAcDbXrecord\n";
    for(int code=300;code<=309;++code)
        text+=std::to_string(code)+"\n"+value+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-text-groups-300-309-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=300;code<=309;++code){
        const auto at=complete.find(value,searchFrom);
        if(at==std::string::npos||at+value.size()>=complete.size()
            ||complete[at+value.size()]!='\0')return false;
        searchFrom=at+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+prefix);
            const auto name="group"+std::to_string(code)+"-text-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordTextSink300To309:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            if(values[i].code()!=static_cast<int>(i+300u)
                ||values[i].type()!=DRW_Variant::STRING
                ||!values[i].content.s
                ||*values[i].content.s!="xrecord-test-val")
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordTextGroups300To309FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordTextGroups300To309CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-text-300-309-callback-boundary.dxf";
    BinaryDxfXrecordTextSink300To309 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-text-groups-300-309-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const std::string value="xrecord-test-val";
    for(int code=300;code<=309;++code){
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-text-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXrecordGroup102ControlStringCliCorpus(
    const std::filesystem::path& directory){
    const std::array<std::string,2> values{{"{","}"}};
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n2C\n330\n0\n100\nAcDbXrecord\n";
    for(const auto& value:values)text+="102\n"+value+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-group102-control-strings-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(std::size_t i=0u;i<values.size();++i){
        const auto at=complete.find(values[i],searchFrom);
        if(at==std::string::npos||at+values[i].size()>=complete.size()
            ||complete[at+values[i].size()]!='\0')return false;
        const std::size_t payloadAt=at;
        searchFrom=at+values[i].size()+1u;
        const char* role=i==0u?"open":"close";
        for(std::size_t prefix=0u;prefix<=values[i].size();++prefix){
            const auto malformed=complete.substr(0u,payloadAt+prefix);
            const auto name=std::string("group102-")+role+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordGroup102ControlStringSink:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=2u){xrecordValuesValid=false;return;}
        const std::array<std::string,2> expected{{"{","}"}};
        for(std::size_t i=0u;i<expected.size();++i){
            if(values[i].code()!=102||values[i].type()!=DRW_Variant::STRING
                ||!values[i].content.s||*values[i].content.s!=expected[i])
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordGroup102ControlStringFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordGroup102ControlStringCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-group102-callback-boundary.dxf";
    BinaryDxfXrecordGroup102ControlStringSink sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-group102-control-strings-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(const char* role:{"open","close"}){
        for(unsigned prefix=0u;prefix<2u;++prefix){
            const auto malformedPath=directory/(
                std::string("group102-")+role+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::array<std::uint8_t,3> binaryDxfXrecordChunkValue310To319(int code){
    return {{0xA1u,static_cast<std::uint8_t>(code-310),0x7Fu}};
}
static bool writeBinaryDxfXrecordChunks310To319CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2D")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    static const char hex[]="0123456789ABCDEF";
    for(int code=310;code<=319&&ok;++code){
        const auto value=binaryDxfXrecordChunkValue310To319(code);
        std::string encoded;
        for(const auto byte:value){
            encoded.push_back(hex[(byte>>4)&0x0Fu]);
            encoded.push_back(hex[byte&0x0Fu]);
        }
        ok=writer.writeString(code,encoded);
    }
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-binary-groups-310-319-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=310;code<=319;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos||at+2u>=complete.size()
            ||static_cast<unsigned char>(complete[at+2u])!=3u)return false;
        const auto value=binaryDxfXrecordChunkValue310To319(code);
        if(complete.compare(at+3u,value.size(),
                reinterpret_cast<const char*>(value.data()),value.size())!=0)
            return false;
        const std::string record=complete.substr(at,6u);
        searchFrom=at+record.size();
        const std::string group="group"+std::to_string(code);
        if(!writeFile(directory/(group+"-length-truncated.dxf"),
                      complete.substr(0u,at+2u)))return false;
        for(std::size_t payloadBytes=0u;payloadBytes<value.size();++payloadBytes){
            if(!writeFile(directory/(group+"-payload-truncated-"
                    +std::to_string(payloadBytes)+".dxf"),
                    complete.substr(0u,at+3u+payloadBytes)))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordChunkSink310To319:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=310+static_cast<int>(i);
            const auto* binary=values[i].binary();
            const auto expected=binaryDxfXrecordChunkValue310To319(code);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::BINARY
                ||binary==nullptr||binary->size()!=expected.size()){
                xrecordValuesValid=false;
                continue;
            }
            for(std::size_t byte=0u;byte<expected.size();++byte)
                if((*binary)[byte]!=expected[byte])xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordChunks310To319FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordChunks310To319CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-chunks-310-319-callback-boundary.dxf";
    BinaryDxfXrecordChunkSink310To319 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-binary-groups-310-319-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=310;code<=319;++code){
        const std::string group="group"+std::to_string(code);
        const std::vector<std::string> cases{
            group+"-length-truncated",
            group+"-payload-truncated-0",
            group+"-payload-truncated-1",
            group+"-payload-truncated-2"};
        for(const auto& caseName:cases){
            std::ifstream malformedInput(directory/(caseName+".dxf"),
                                         std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordHandleValue320To329(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-320);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordHandles320To329CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2D")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=320;code<=329&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-320));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-handle-groups-320-329-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=320;code<=329;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-320);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-handle-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordHandleSink320To329:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=320+static_cast<int>(i);
            const auto expected=binaryDxfXrecordHandleValue320To329(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordHandles320To329FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordHandles320To329CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-handles-320-329-callback-boundary.dxf";
    BinaryDxfXrecordHandleSink320To329 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-handle-groups-320-329-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=320;code<=329;++code){
        const std::string value=std::to_string(32+code-320);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-handle-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordSoftPointerValue330To339(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-330);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordSoftPointers330To339CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2E")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=330;code<=339&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-330));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-soft-pointer-groups-330-339-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=330;code<=339;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-330);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-soft-pointer-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordSoftPointerSink330To339:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=330+static_cast<int>(i);
            const auto expected=binaryDxfXrecordSoftPointerValue330To339(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordSoftPointers330To339FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordSoftPointers330To339CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-soft-pointers-330-339-callback-boundary.dxf";
    BinaryDxfXrecordSoftPointerSink330To339 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-soft-pointer-groups-330-339-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=330;code<=339;++code){
        const std::string value=std::to_string(32+code-330);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-soft-pointer-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordHardPointerValue340To349(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-340);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordHardPointers340To349CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2F")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=340;code<=349&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-340));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-hard-pointer-groups-340-349-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=340;code<=349;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-340);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-hard-pointer-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordHardPointerSink340To349:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=340+static_cast<int>(i);
            const auto expected=binaryDxfXrecordHardPointerValue340To349(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordHardPointers340To349FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordHardPointers340To349CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-hard-pointers-340-349-callback-boundary.dxf";
    BinaryDxfXrecordHardPointerSink340To349 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-hard-pointer-groups-340-349-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=340;code<=349;++code){
        const std::string value=std::to_string(32+code-340);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-hard-pointer-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordSoftOwnerValue350To359(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-350);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordSoftOwners350To359CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"30")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=350;code<=359&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-350));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-soft-owner-groups-350-359-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=350;code<=359;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-350);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-soft-owner-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordSoftOwnerSink350To359:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=350+static_cast<int>(i);
            const auto expected=binaryDxfXrecordSoftOwnerValue350To359(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordSoftOwners350To359FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordSoftOwners350To359CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-soft-owners-350-359-callback-boundary.dxf";
    BinaryDxfXrecordSoftOwnerSink350To359 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-soft-owner-groups-350-359-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=350;code<=359;++code){
        const std::string value=std::to_string(32+code-350);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-soft-owner-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordHardOwnerValue360To369(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-360);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordHardOwners360To369CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"31")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=360;code<=369&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-360));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-hard-owner-groups-360-369-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=360;code<=369;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-360);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-hard-owner-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordHardOwnerSink360To369:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=360+static_cast<int>(i);
            const auto expected=binaryDxfXrecordHardOwnerValue360To369(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordHardOwners360To369FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordHardOwners360To369CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-hard-owners-360-369-callback-boundary.dxf";
    BinaryDxfXrecordHardOwnerSink360To369 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-hard-owner-groups-360-369-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=360;code<=369;++code){
        const std::string value=std::to_string(32+code-360);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-hard-owner-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previous=sink.xrecordCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.xrecordCallbacks!=previous+1u
                ||!sink.xrecordValuesValid)return false;
        }
    }
    return true;
}
static int binaryDxfXrecordByteValue280To289(int code){
    static constexpr int values[]{0,255,128,127,1,2,3,64,200,42};
    return code>=280&&code<=289?values[code-280]:-1;
}
static bool writeBinaryDxfXrecordByteGroups280To289CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"31")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord")
        &&writer.writeInt16(280,4);
    for(int code=280;code<=289&&ok;++code)
        ok=writer.writeInt16(code,binaryDxfXrecordByteValue280To289(code));
    ok=ok&&writer.writeString(300,"tail-after-byte-values")
        &&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-byte-groups-280-289-complete.dxf",complete))
        return false;
    const std::string subclass="AcDbXrecord";
    const auto bodyAt=complete.find(subclass);
    if(bodyAt==std::string::npos||bodyAt+subclass.size()+1u>=complete.size()
        ||complete[bodyAt+subclass.size()]!='\0')return false;
    std::size_t cursor=bodyAt+subclass.size()+1u;
    const auto codeAt=[&](std::size_t at,int code){
        return at+2u<=complete.size()
            &&static_cast<unsigned char>(complete[at])
                ==static_cast<unsigned char>(code&0xff)
            &&static_cast<unsigned char>(complete[at+1u])
                ==static_cast<unsigned char>((code>>8)&0xff);
    };
    if(!codeAt(cursor,280)||cursor+3u>complete.size()
        ||static_cast<unsigned char>(complete[cursor+2u])!=4u)return false;
    cursor+=3u;
    for(int code=280;code<=289;++code){
        if(!codeAt(cursor,code)||cursor+3u>complete.size()
            ||static_cast<unsigned char>(complete[cursor+2u])
                !=binaryDxfXrecordByteValue280To289(code))return false;
        const auto malformed=complete.substr(0u,cursor+2u);
        if(!writeFile(directory/("group"+std::to_string(code)
                +"-byte-missing-payload.dxf"),malformed))return false;
        cursor+=3u;
    }
    if(!codeAt(cursor,300))return false;

    const std::string asciiPrefix=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n0\nXRECORD\n5\n31\n330\n0\n"
        "100\nAcDbXrecord\n280\n4\n300\ntail\n280\n";
    const std::string asciiSuffix="\n0\nENDSEC\n0\nEOF\n";
    return writeFile(directory/"xrecord-byte-ascii-overflow-256.dxf",
                     asciiPrefix+"256"+asciiSuffix)
        &&writeFile(directory/"xrecord-byte-ascii-negative.dxf",
                    asciiPrefix+"-1"+asciiSuffix);
}
class BinaryDxfXrecordByteSink280To289:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(record.m_cloning!=4||record.m_values.size()!=11u
            ||record.m_dataEntries.size()!=11u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<10u;++i){
            const int code=280+static_cast<int>(i);
            const int expected=binaryDxfXrecordByteValue280To289(code);
            const auto& value=record.m_values[i];
            const auto& entry=record.m_dataEntries[i];
            if(value.code()!=code||value.type()!=DRW_Variant::INTEGER
                ||value.i_val()!=expected||entry.code()!=code
                ||entry.type()!=DRW_Variant::INTEGER||entry.i_val()!=expected)
                xrecordValuesValid=false;
        }
        const auto& tail=record.m_dataEntries.back();
        if(tail.code()!=300||tail.type()!=DRW_Variant::STRING
            ||tail.content.s==nullptr||*tail.content.s!="tail-after-byte-values")
            xrecordValuesValid=false;
    }
};
static bool binaryDxfXrecordByteGroups280To289FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordByteGroups280To289CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-byte-groups-280-289-callback-boundary.dxf";
    BinaryDxfXrecordByteSink280To289 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    const auto retry=[&](const std::filesystem::path& malformedPath){
        std::ifstream malformedInput(malformedPath,std::ios::binary);
        if(!malformedInput)return false;
        const std::string malformed(
            (std::istreambuf_iterator<char>(malformedInput)),{});
        const unsigned previous=sink.xrecordCallbacks;
        if(!writeFile(path,malformed)||reader.read(&sink,false)
            ||sink.xrecordCallbacks!=previous)return false;
        std::ifstream completeInput(
            directory/"xrecord-byte-groups-280-289-complete.dxf",std::ios::binary);
        if(!completeInput)return false;
        const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
        return writeFile(path,complete)&&reader.read(&sink,false)
            &&sink.xrecordCallbacks==previous+1u&&sink.xrecordValuesValid;
    };
    for(int code=280;code<=289;++code)
        if(!retry(directory/("group"+std::to_string(code)
                +"-byte-missing-payload.dxf")))return false;
    return retry(directory/"xrecord-byte-ascii-overflow-256.dxf")
        &&retry(directory/"xrecord-byte-ascii-negative.dxf");
}
static bool writeBinaryDxfDictionaryByteGroups280To281CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    const bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"DICTIONARY")
        &&writer.writeString(5,"1")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbDictionary")
        &&writer.writeInt16(280,1)
        &&writer.writeInt16(281,5)
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"dictionary-byte-groups-280-281-complete.dxf",complete))
        return false;
    const std::string subclass="AcDbDictionary";
    const auto bodyAt=complete.find(subclass);
    if(bodyAt==std::string::npos||bodyAt+subclass.size()+1u>=complete.size()
        ||complete[bodyAt+subclass.size()]!='\0')return false;
    std::size_t cursor=bodyAt+subclass.size()+1u;
    const auto codeAt=[&](std::size_t at,int code){
        return at+2u<=complete.size()
            &&static_cast<unsigned char>(complete[at])
                ==static_cast<unsigned char>(code&0xff)
            &&static_cast<unsigned char>(complete[at+1u])
                ==static_cast<unsigned char>((code>>8)&0xff);
    };
    for(const auto& pair:{std::pair<int,int>{280,1},{281,5}}){
        if(!codeAt(cursor,pair.first)||cursor+3u>complete.size()
            ||static_cast<unsigned char>(complete[cursor+2u])
                !=static_cast<unsigned char>(pair.second))return false;
        if(!writeFile(directory/("group"+std::to_string(pair.first)
                +"-dictionary-byte-missing-payload.dxf"),
                complete.substr(0u,cursor+2u)))return false;
        cursor+=3u;
    }
    if(!codeAt(cursor,0)||cursor+2u>=complete.size()
        ||complete.compare(cursor+2u,7u,"ENDSEC\0",7u)!=0)return false;

    const std::string asciiPrefix=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n0\nDICTIONARY\n5\n1\n330\n0\n"
        "100\nAcDbDictionary\n280\n1\n281\n";
    const std::string asciiSuffix="\n0\nENDSEC\n0\nEOF\n";
    return writeFile(directory/"dictionary-byte-ascii-overflow-256.dxf",
                     asciiPrefix+"256"+asciiSuffix)
        &&writeFile(directory/"dictionary-byte-ascii-negative.dxf",
                    asciiPrefix+"-1"+asciiSuffix)
        &&writeFile(directory/"dictionary-byte-ascii-invalid-cloning-6.dxf",
                    asciiPrefix+"6"+asciiSuffix);
}
class BinaryDxfDictionaryByteSink280To281:public Bare{
public:
    unsigned dictionaryCallbacks=0u;
    bool dictionaryValuesValid=true;
    void addNamedObjectDictionary(const DRW_Dictionary& dictionary) override{
        observe(dictionary);
    }
    void addDictionary(const DRW_Dictionary& dictionary) override{
        observe(dictionary);
    }
private:
    void observe(const DRW_Dictionary& dictionary){
        ++dictionaryCallbacks;
        if(dictionary.hardOwner!=1||dictionary.cloning!=5
            ||!dictionary.m_entries.empty())
            dictionaryValuesValid=false;
    }
};
static bool binaryDxfDictionaryByteGroups280To281FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfDictionaryByteGroups280To281CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-dictionary-byte-groups-280-281-callback-boundary.dxf";
    BinaryDxfDictionaryByteSink280To281 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    const auto retry=[&](const std::filesystem::path& sourcePath){
        std::ifstream input(sourcePath,std::ios::binary);
        if(!input)return false;
        const std::string source((std::istreambuf_iterator<char>(input)),{});
        const unsigned previous=sink.dictionaryCallbacks;
        if(!writeFile(path,source)||reader.read(&sink,false)
            ||sink.dictionaryCallbacks!=previous)return false;
        std::ifstream completeInput(
            directory/"dictionary-byte-groups-280-281-complete.dxf",std::ios::binary);
        if(!completeInput)return false;
        const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
        return writeFile(path,complete)&&reader.read(&sink,false)
            &&sink.dictionaryCallbacks==previous+1u&&sink.dictionaryValuesValid;
    };
    for(const int code:{280,281})
        if(!retry(directory/("group"+std::to_string(code)
                +"-dictionary-byte-missing-payload.dxf")))return false;
    return retry(directory/"dictionary-byte-ascii-overflow-256.dxf")
        &&retry(directory/"dictionary-byte-ascii-negative.dxf")
        &&retry(directory/"dictionary-byte-ascii-invalid-cloning-6.dxf");
}
static double binaryDxfXrecordPointValue10To17(int pointCode,int component){
    return static_cast<double>(pointCode*10+component)+0.125;
}
static std::string binaryDxfDoubleBytes(double value){
    std::uint64_t bits=0u;
    std::memcpy(&bits,&value,sizeof(bits));
    char bytes[sizeof(bits)];
    for(std::size_t i=0u;i<sizeof(bits);++i)
        bytes[i]=static_cast<char>((bits>>(i*8u))&0xffu);
    return std::string(bytes,sizeof(bytes));
}
static bool writeBinaryDxfXrecordPoints10To17CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n29\n330\n0\n100\nAcDbXrecord\n";
    for(int pointCode=10;pointCode<=17;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            text+=std::to_string(code)+"\n"
                +std::to_string(binaryDxfXrecordPointValue10To17(
                    pointCode,component))+"\n";
        }
    }
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-points-groups-10-17-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int pointCode=10;pointCode<=17;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            const unsigned char codeBytes[]{
                static_cast<unsigned char>(code&0xff),
                static_cast<unsigned char>((code>>8)&0xff)};
            const std::string codeMarker(
                reinterpret_cast<const char*>(codeBytes),sizeof(codeBytes));
            const auto at=complete.find(codeMarker,searchFrom);
            if(at==std::string::npos)return false;
            const std::size_t payloadAt=at+sizeof(codeBytes);
            const auto payload=binaryDxfDoubleBytes(
                binaryDxfXrecordPointValue10To17(pointCode,component));
            if(complete.compare(payloadAt,payload.size(),payload)!=0)return false;
            searchFrom=payloadAt+payload.size();
            for(std::size_t prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformed=complete.substr(0u,payloadAt+prefix);
                const auto name="point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf";
                if(!writeFile(directory/name,malformed))return false;
            }
        }
    }
    return true;
}
class BinaryDxfXrecordPointSink10To17:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=8u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int pointCode=10+static_cast<int>(i);
            const auto* point=values[i].coord();
            if(values[i].code()!=pointCode
                ||values[i].type()!=DRW_Variant::COORD||point==nullptr
                ||point->x!=binaryDxfXrecordPointValue10To17(pointCode,0)
                ||point->y!=binaryDxfXrecordPointValue10To17(pointCode,1)
                ||point->z!=binaryDxfXrecordPointValue10To17(pointCode,2))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordPoints10To17FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordPoints10To17CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-points-10-17-callback-boundary.dxf";
    BinaryDxfXrecordPointSink10To17 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-points-groups-10-17-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int pointCode=10;pointCode<=17;++pointCode){
        for(int component=0;component<3;++component){
            for(unsigned prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformedPath=directory/(
                    "point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf");
                std::ifstream malformedInput(malformedPath,std::ios::binary);
                if(!malformedInput)return false;
                const std::string malformed(
                    (std::istreambuf_iterator<char>(malformedInput)),{});
                const unsigned previous=sink.xrecordCallbacks;
                if(!writeFile(path,malformed)||reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous)return false;
                if(!writeFile(path,complete)||!reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous+1u
                    ||!sink.xrecordValuesValid)return false;
            }
        }
    }
    return true;
}
static double binaryDxfXrecordPointValue210To219(int pointCode,int component){
    return static_cast<double>(pointCode*10+component)+0.125;
}
static bool writeBinaryDxfXrecordPoints210To219CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n2A\n330\n0\n100\nAcDbXrecord\n";
    for(int pointCode=210;pointCode<=219;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            text+=std::to_string(code)+"\n"
                +std::to_string(binaryDxfXrecordPointValue210To219(
                    pointCode,component))+"\n";
        }
    }
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-points-groups-210-219-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int pointCode=210;pointCode<=219;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            const unsigned char codeBytes[]{
                static_cast<unsigned char>(code&0xff),
                static_cast<unsigned char>((code>>8)&0xff)};
            const std::string codeMarker(
                reinterpret_cast<const char*>(codeBytes),sizeof(codeBytes));
            const auto at=complete.find(codeMarker,searchFrom);
            if(at==std::string::npos)return false;
            const std::size_t payloadAt=at+sizeof(codeBytes);
            const auto payload=binaryDxfDoubleBytes(
                binaryDxfXrecordPointValue210To219(pointCode,component));
            if(complete.compare(payloadAt,payload.size(),payload)!=0)return false;
            searchFrom=payloadAt+payload.size();
            for(std::size_t prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformed=complete.substr(0u,payloadAt+prefix);
                const auto name="point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf";
                if(!writeFile(directory/name,malformed))return false;
            }
        }
    }
    return true;
}
class BinaryDxfXrecordPointSink210To219:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int pointCode=210+static_cast<int>(i);
            const auto* point=values[i].coord();
            if(values[i].code()!=pointCode
                ||values[i].type()!=DRW_Variant::COORD||point==nullptr
                ||point->x!=binaryDxfXrecordPointValue210To219(pointCode,0)
                ||point->y!=binaryDxfXrecordPointValue210To219(pointCode,1)
                ||point->z!=binaryDxfXrecordPointValue210To219(pointCode,2))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordPoints210To219FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordPoints210To219CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-points-210-219-callback-boundary.dxf";
    BinaryDxfXrecordPointSink210To219 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-points-groups-210-219-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int pointCode=210;pointCode<=219;++pointCode){
        for(int component=0;component<3;++component){
            for(unsigned prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformedPath=directory/(
                    "point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf");
                std::ifstream malformedInput(malformedPath,std::ios::binary);
                if(!malformedInput)return false;
                const std::string malformed(
                    (std::istreambuf_iterator<char>(malformedInput)),{});
                const unsigned previous=sink.xrecordCallbacks;
                if(!writeFile(path,malformed)||reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous)return false;
                if(!writeFile(path,complete)||!reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous+1u
                    ||!sink.xrecordValuesValid)return false;
            }
        }
    }
    return true;
}
static bool writeBinaryDxfXdataIntegerCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1070\n2345\n1071\n-1234567\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-integer-complete.dxf",complete))
        return false;

    for(const auto& field:std::vector<std::pair<int,unsigned>>{
            {1070,2u},{1071,4u}}){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(field.first&0xff),
            static_cast<unsigned char>((field.first>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker);
        if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
            return false;
        for(unsigned prefix=0u;prefix<field.second;++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(field.first)
                +"-payload-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
static bool binaryDxfXdataIntegerFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataIntegerCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-integer-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-integer-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(const auto& field:std::vector<std::pair<int,unsigned>>{
            {1070,2u},{1071,4u}}){
        for(unsigned prefix=0u;prefix<field.second;++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(field.first)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            const unsigned previousPoints=sink.pointCallbacks;
            const unsigned previousLines=sink.lineCallbacks;
            if(!writeFile(path,malformed)||reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+1u
                ||sink.lineCallbacks!=previousLines)return false;
            if(!writeFile(path,complete)||!reader.read(&sink,false)
                ||sink.pointCallbacks!=previousPoints+2u
                ||sink.lineCallbacks!=previousLines+1u)return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXdataUnknownTypeCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1000\naccepted XDATA control\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-unknown-type-complete.dxf",complete))
        return false;
    const char endSection[]{0,'\0','E','N','D','S','E','C','\0'};
    const std::string marker(endSection,sizeof(endSection));
    const auto at=complete.rfind(marker);
    if(at==std::string::npos)return false;
    for(int code:{1006,1007,1008,1009}){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        std::string malformed=complete;
        malformed.insert(at,reinterpret_cast<const char*>(codeBytes),
                         sizeof(codeBytes));
        const auto name="group"+std::to_string(code)+"-unknown-type.dxf";
        if(!writeFile(directory/name,malformed))return false;
    }
    return true;
}
static bool binaryDxfXdataUnknownTypeFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataUnknownTypeCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-unknown-type-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-unknown-type-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code:{1006,1007,1008,1009}){
        const auto malformedPath=directory/(
            "group"+std::to_string(code)+"-unknown-type.dxf");
        std::ifstream malformedInput(malformedPath,std::ios::binary);
        if(!malformedInput)return false;
        const std::string malformed(
            (std::istreambuf_iterator<char>(malformedInput)),{});
        const unsigned previousPoints=sink.pointCallbacks;
        const unsigned previousLines=sink.lineCallbacks;
        if(!writeFile(path,malformed)||reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+1u
            ||sink.lineCallbacks!=previousLines)return false;
        if(!writeFile(path,complete)||!reader.read(&sink,false)
            ||sink.pointCallbacks!=previousPoints+2u
            ||sink.lineCallbacks!=previousLines+1u)return false;
    }
    return true;
}
static bool generateInputs(const std::filesystem::path& directory) {
    const std::string ascii=sourceText();auto hidden=ascii;
    const std::string marker="5\n1E1\n";const auto at=hidden.find(marker);
    if(at==std::string::npos||hidden.find(marker,at+marker.size())!=std::string::npos)return false;
    hidden.insert(at+marker.size(),"102\n{TEST_HIDDEN\n340\nD\n102\n}\n");
    auto comments=ascii;comments.insert(at+marker.size(),"999\nignored inside LAYER\n");
    std::string cleanBinary,hiddenBinary,commentBinary;
    if(!encodeBinary(ascii,cleanBinary)||!encodeBinary(hidden,hiddenBinary)||!encodeBinary(comments,commentBinary))return false;
    for(const auto& entry:std::vector<std::pair<std::string,std::string>>{{"ascii",ascii},{"binary",cleanBinary}}) {
        const auto& kind=entry.first;const auto& data=entry.second;
        if(data.size()<7u||!writeFile(directory/("clean-"+kind+".dxf"),data)
            ||!writeFile(directory/("hidden-"+kind+".dxf"),kind=="ascii"?hidden:hiddenBinary)
            ||!writeFile(directory/("comments-"+kind+".dxf"),kind=="ascii"?comments:commentBinary)
            ||!writeFile(directory/("trailing-"+kind+".dxf"),data+"TRAILING")
            ||!writeFile(directory/("truncated-"+kind+".dxf"),data.substr(0,data.size()-7u)))return false;
    }
    return true;
}
int main(int argc,char* argv[]) {
    if(argc==3&&std::string(argv[1])=="--write-binary-group90-cli-corpus"){
        return writeBinaryGroup90CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-ascii-group10-cli-corpus"){
        return writeAsciiGroup10CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group10-cli-corpus"){
        return writeBinaryGroup10CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group310-cli-corpus"){
        return writeBinaryGroup310CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group310-limit-corpus"){
        return writeBinaryGroup310LimitCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group319-cli-corpus"){
        return writeBinaryGroup319CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-chunk-code-family-cli-corpus"){
        return writeBinaryDxfChunkCodeFamilyCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-group1004-cli-corpus"){
        return writeBinaryDxfGroup1004CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-group1004-limit-cli-corpus"){
        return writeBinaryDxfGroup1004LimitCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-group1001-terminator-cli-corpus"){
        return writeBinaryDxfGroup1001TerminatorCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-string-family-cli-corpus"){
        return writeBinaryDxfXdataStringFamilyCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-brace-cli-corpus"){
        return writeBinaryDxfXdataBraceCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-vector-family-cli-corpus"){
        return writeBinaryDxfXdataVectorFamilyCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-scalar-double-cli-corpus"){
        return writeBinaryDxfXdataScalarDoubleCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-double-1043-cli-corpus"){
        return writeBinaryDxfXdataDouble1043CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-doubles-1044-1059-cli-corpus"){
        return writeBinaryDxfXdataDoubles1044To1059CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-integers-1060-1069-cli-corpus"){
        return writeBinaryDxfXdataIntegers1060To1069CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i64-160-169-cli-corpus"){
        return writeBinaryDxfXrecordI64Groups160To169CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i16-170-179-cli-corpus"){
        return writeBinaryDxfXrecordI16Groups170To179CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i16-60-79-cli-corpus"){
        return writeBinaryDxfXrecordI16Groups60To79CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i16-270-279-cli-corpus"){
        return writeBinaryDxfXrecordI16Groups270To279CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i32-90-99-cli-corpus"){
        return writeBinaryDxfXrecordI32Groups90To99CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-doubles-140-149-cli-corpus"){
        return writeBinaryDxfXrecordDoubles140To149CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-doubles-38-59-cli-corpus"){
        return writeBinaryDxfXrecordDoubles38To59CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-text-1-4-cli-corpus"){
        return writeBinaryDxfXrecordTextGroups1To4CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-text-6-9-cli-corpus"){
        return writeBinaryDxfXrecordTextGroups6To9CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-text-300-309-cli-corpus"){
        return writeBinaryDxfXrecordTextGroups300To309CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-group102-control-cli-corpus"){
        return writeBinaryDxfXrecordGroup102ControlStringCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-binary-310-319-cli-corpus"){
        return writeBinaryDxfXrecordChunks310To319CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-handles-320-329-cli-corpus"){
        return writeBinaryDxfXrecordHandles320To329CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-soft-pointers-330-339-cli-corpus"){
        return writeBinaryDxfXrecordSoftPointers330To339CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-hard-pointers-340-349-cli-corpus"){
        return writeBinaryDxfXrecordHardPointers340To349CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-soft-owners-350-359-cli-corpus"){
        return writeBinaryDxfXrecordSoftOwners350To359CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-hard-owners-360-369-cli-corpus"){
        return writeBinaryDxfXrecordHardOwners360To369CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-byte-280-289-cli-corpus"){
        return writeBinaryDxfXrecordByteGroups280To289CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-dictionary-byte-280-281-cli-corpus"){
        return writeBinaryDxfDictionaryByteGroups280To281CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-points-10-17-cli-corpus"){
        return writeBinaryDxfXrecordPoints10To17CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-points-210-219-cli-corpus"){
        return writeBinaryDxfXrecordPoints210To219CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-integer-cli-corpus"){
        return writeBinaryDxfXdataIntegerCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-unknown-type-cli-corpus"){
        return writeBinaryDxfXdataUnknownTypeCliCorpus(argv[2])?0:1;
    }
    const auto directory=std::filesystem::temp_directory_path()/
        ("dxf-whole-source-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);struct Clean {std::filesystem::path p;~Clean(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{directory};
    const std::string root=directory.string()+"/";
    if(!generateInputs(directory))return 27;
    if(!binaryGroup90FileCallbackBoundary(directory))return 54;
    if(!asciiGroup10FileCallbackBoundary(directory))return 55;
    if(!binaryGroup10FileCallbackBoundary(directory))return 56;
    if(!binaryGroup310FileCallbackBoundary(directory))return 57;
    if(!binaryGroup310LengthLimitBoundary(directory))return 58;
    if(!binaryGroup319FileCallbackBoundary(directory))return 59;
    if(!binaryDxfChunkCodeFamilyFileCallbackBoundary(directory))return 60;
    if(!binaryDxfGroup1004FileCallbackBoundary(directory))return 61;
    if(!binaryDxfGroup1004LengthLimitBoundary(directory))return 62;
    if(!binaryDxfGroup1001TerminatorFileCallbackBoundary(directory))return 63;
    if(!binaryDxfXdataStringFamilyFileCallbackBoundary(directory))return 64;
    if(!binaryDxfXdataBraceFileReaderBoundary(directory))return 65;
    if(!binaryDxfXdataVectorFamilyFileCallbackBoundary(directory))return 66;
    if(!binaryDxfXdataScalarDoubleFileCallbackBoundary(directory))return 67;
    if(!binaryDxfXdataDouble1043FileCallbackBoundary(directory))return 70;
    if(!binaryDxfXdataDoubles1044To1059FileCallbackBoundary(directory))return 71;
    if(!binaryDxfXdataIntegers1060To1069FileCallbackBoundary(directory))return 72;
    if(!binaryDxfXrecordI64Groups160To169FileCallbackBoundary(directory))return 73;
    if(!binaryDxfXrecordI16Groups170To179FileCallbackBoundary(directory))return 74;
    if(!binaryDxfXrecordI16Groups60To79FileCallbackBoundary(directory))return 75;
    if(!binaryDxfXrecordI16Groups270To279FileCallbackBoundary(directory))return 76;
    if(!binaryDxfXrecordI32Groups90To99FileCallbackBoundary(directory))return 77;
    if(!binaryDxfXrecordDoubles140To149FileCallbackBoundary(directory))return 78;
    if(!binaryDxfXrecordDoubles38To59FileCallbackBoundary(directory))return 84;
    if(!binaryDxfXrecordTextGroups1To4FileCallbackBoundary(directory))return 79;
    if(!binaryDxfXrecordTextGroups6To9FileCallbackBoundary(directory))return 80;
    if(!binaryDxfXrecordTextGroups300To309FileCallbackBoundary(directory))return 81;
    if(!binaryDxfXrecordGroup102ControlStringFileCallbackBoundary(directory))return 85;
    if(!binaryDxfXrecordChunks310To319FileCallbackBoundary(directory))return 86;
    if(!binaryDxfXrecordHandles320To329FileCallbackBoundary(directory))return 87;
    if(!binaryDxfXrecordSoftPointers330To339FileCallbackBoundary(directory))return 88;
    if(!binaryDxfXrecordHardPointers340To349FileCallbackBoundary(directory))return 89;
    if(!binaryDxfXrecordSoftOwners350To359FileCallbackBoundary(directory))return 90;
    if(!binaryDxfXrecordHardOwners360To369FileCallbackBoundary(directory))return 91;
    if(!binaryDxfXrecordByteGroups280To289FileCallbackBoundary(directory))return 92;
    if(!binaryDxfDictionaryByteGroups280To281FileCallbackBoundary(directory))return 93;
    if(!binaryDxfXrecordPoints10To17FileCallbackBoundary(directory))return 82;
    if(!binaryDxfXrecordPoints210To219FileCallbackBoundary(directory))return 83;
    if(!binaryDxfXdataIntegerFileCallbackBoundary(directory))return 68;
    if(!binaryDxfXdataUnknownTypeFileCallbackBoundary(directory))return 69;
    std::size_t arithmetic=0;if(sum((std::numeric_limits<std::size_t>::max)(),1u,arithmetic)
       ||product((std::numeric_limits<std::size_t>::max)(),2u,arithmetic))return 1;
    unsigned versions=0u;
    for(const char* version:{"AC1009","AC1012","AC1014","AC1015","AC1018","AC1021","AC1024","AC1027","AC1032"}) {
        const std::string text=std::string("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n")+version+"\n0\nENDSEC\n0\nEOF\n";
        std::string binary;if(!encodeBinary(text,binary))return 28;
        for(bool isBinary:{false,true}) {
            const auto path=directory/(std::string("version-")+version+(isBinary?"-binary.dxf":"-ascii.dxf"));
            if(!writeFile(path,isBinary?binary:text))return 29;
            auto adapter=std::make_unique<Consumer>();adapter->enableWholeDxfSourceObservation();
            auto data=std::make_unique<dx_data>();if(!adapter->import(path.string(),*data)
                ||!ConsumerAccess::get(*adapter,*data)||ConsumerAccess::get(*adapter,*data)->binary()!=isBinary)return 30;
            ++versions;
        }
    }
    std::cout<<"version-header-captures="<<versions<<"\n";
    for(const char* kind:{"ascii","binary"}) {
        const auto clean=root+"clean-"+kind+".dxf",unsafe=root+"hidden-"+kind+".dxf";
        auto c=std::make_unique<Adversary>();auto data=std::make_unique<dx_data>();
        c->enableWholeDxfSourceObservation(false);if(!c->import(clean,*data)||ConsumerAccess::get(*c,*data))return 2;
        c->enableWholeDxfSourceObservation(true);data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 3;
        const auto first=ConsumerAccess::get(*c,*data);if(first->fieldCount()!=315u||hidden(*first))return 4;
        auto other=std::make_unique<dx_data>();if(ConsumerAccess::get(*c,*other))return 22;
        const auto originalGeneration=data->importGeneration;const auto originalVersion=data->sourceVersion;
        ++data->importGeneration;if(ConsumerAccess::get(*c,*data))return 23;data->importGeneration=originalGeneration;
        data->sourceVersion=DRW::UNKNOWNV;if(ConsumerAccess::get(*c,*data))return 24;data->sourceVersion=originalVersion;
        auto peak=first->peakBytes();auto work=first->workUsed();auto fields=first->fieldCount();
        const auto baseline=first->field(0).code;
        data=std::make_unique<dx_data>();if(!c->import(unsafe,*data)||!ConsumerAccess::get(*c,*data)||!hidden(*ConsumerAccess::get(*c,*data))||first==ConsumerAccess::get(*c,*data))return 5;
        data=std::make_unique<dx_data>();if(!c->import(root+"comments-"+kind+".dxf",*data)||!ConsumerAccess::get(*c,*data))return 38;
        bool ignored=false;const auto commentSource=ConsumerAccess::get(*c,*data);
        for(std::size_t i=0;i<commentSource->fieldCount();++i){const auto f=commentSource->field(i);
            if(f.code==999&&f.ignored&&commentSource->bounds(f)&&commentSource->value(f)=="ignored inside LAYER")ignored=true;}
        if(!ignored)return 39;
        for(auto mode:{Adversary::Mode::Before,Adversary::Mode::Skip,Adversary::Mode::Duplicate,Adversary::Mode::Cross,
                Adversary::Mode::WrongData,Adversary::Mode::Generation,Adversary::Mode::SkipFinish,Adversary::Mode::DuplicateFinish,Adversary::Mode::QuotaPoison}) {
            c->mode=mode;if(mode==Adversary::Mode::QuotaPoison)DxWholeSourceTestAccess::limits(*c,Limits{1000000u,64u*1024u*1024u,work});
            data=std::make_unique<dx_data>();if(!c->import(clean,*data)||ConsumerAccess::get(*c,*data))return 6;
            DxWholeSourceTestAccess::limits(*c,{});
        }
        c->mode=Adversary::Mode::CrossTicket;c->reentryPath=unsafe;c->foreignHit=false;c->foreignRead=false;
        data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!c->foreignHit||!c->foreignRead
            ||ConsumerAccess::get(*c,*data))return 40;
        c->mode=Adversary::Mode::CrossFinish;c->reentryPath=unsafe;c->foreignHit=false;c->foreignRead=false;
        data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!c->foreignHit||!c->foreignRead
            ||ConsumerAccess::get(*c,*data))return 42;
        c->mode=Adversary::Mode::CopyField;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 14;
        c->mode=Adversary::Mode::After;data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data)
            ||ConsumerAccess::get(*c,*data)->field(0).code!=baseline||first->field(0).code!=baseline
            ||ConsumerAccess::get(*c,*data)->value(ConsumerAccess::get(*c,*data)->field(0))!="SECTION")return 7;
        c->mode=Adversary::Mode::ThrowRecord;data=std::make_unique<dx_data>();bool caught=false;
        try{(void)c->import(clean,*data);}catch(const std::runtime_error&){caught=true;}
        if(!caught||ConsumerAccess::get(*c,*data))return 25;
        c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 26;
        data=std::make_unique<dx_data>();if(!c->import(root+"trailing-"+kind+".dxf",*data)||ConsumerAccess::get(*c,*data))return 8;
        data=std::make_unique<dx_data>();if(c->import(root+"truncated-"+kind+".dxf",*data)||ConsumerAccess::get(*c,*data))return 9;
        DxWholeSourceTestAccess::limits(*c,Limits{fields,peak,work});data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 10;
        for(int i=0;i<3;++i) {
            auto limited=Limits{fields,peak,work};if(i==0)--limited.fields;if(i==1)--limited.bytes;if(i==2)--limited.work;
            DxWholeSourceTestAccess::limits(*c,limited);
            data=std::make_unique<dx_data>();if(!c->import(clean,*data)||ConsumerAccess::get(*c,*data))return 11;
            DxWholeSourceTestAccess::limits(*c,Limits{fields,peak,work});data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 12;
        }
        DxWholeSourceTestAccess::limits(*c,{});c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 31;
        if(c->import(root+"missing-file.dxf",*data)||ConsumerAccess::get(*c,*data))return 32;
        data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 33;
        c->mode=Adversary::Mode::ThrowRecord;caught=false;
        try{(void)c->import(clean,*data);}catch(const std::runtime_error&){caught=true;}
        if(!caught||ConsumerAccess::get(*c,*data))return 34;
        c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 35;
        c->mode=Adversary::Mode::Reentry;c->reentryPath=clean;c->reentryHit=false;data=std::make_unique<dx_data>();
        (void)c->import(clean,*data);if(!c->reentryHit||c->reentryAccepted||ConsumerAccess::get(*c,*data))return 36;
        c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 37;
        for(std::size_t i=0;i<first->fieldCount();++i) {const auto& f=first->field(i);if(!first->bounds(f))return 13;
            if(first->binary()&&f.kind!=DxfReadRecordView::Text&&f.kind!=DxfReadRecordView::Binary
            &&(!first->value(f).empty()||!first->raw(f).empty()))return 13;}
        auto bad=first->field(0);bad.rawOffset=(std::numeric_limits<std::size_t>::max)();
        if(first->bounds(bad)||!first->raw(bad).empty()||!first->value(bad).empty())return 15;
        { Bare bare;dxfRW direct(clean.c_str());direct.setDxfReadRetainedByteBudget(50000u);bare.enabled=false;
          if(!direct.read(&bare,false)||bare.hasAuthority())return 16;
          bare.enabled=true;if(direct.read(&bare,false)||bare.hasAuthority())return 17;
          direct.setDxfReadRetainedByteBudget(4u*1024u*1024u);
          if(!direct.read(&bare,false)||!bare.hasAuthority())return 18;
          if(!direct.read(&bare,true)||!bare.hasAuthority())return 41;
        }
        {
            std::ifstream file(clean,std::ios::binary);std::string content((std::istreambuf_iterator<char>(file)),{});
            Bare bare;dxfRW direct("");
            if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 43;
            auto truncated=content;if(truncated.size()<4u)return 44;truncated.resize(truncated.size()-4u);
            if(direct.readBuffer(&bare,false,truncated)||bare.hasAuthority())return 45;
            if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 46;
            auto trailing=content;trailing+="TRAILING";
            if(!direct.readBuffer(&bare,false,trailing)||bare.hasAuthority())return 47;
            if(std::string(kind)=="binary") {
                const std::string sentinelPrefix="AutoCAD Binary DXF\r\n\x1a";
                if(sentinelPrefix.size()!=21u||content.size()<sentinelPrefix.size()
                    ||content.compare(0,sentinelPrefix.size(),sentinelPrefix)!=0)return 48;
                const std::string truncatedHeader=content.substr(0,sentinelPrefix.size());
                if(direct.readBuffer(&bare,false,truncatedHeader)||bare.hasAuthority())return 49;
                if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 50;
                auto bodyPresentTruncation=content;
                bodyPresentTruncation.erase(21u,1u);
                const std::string binarySentinel("AutoCAD Binary DXF\r\n\x1a\0",22u);
                if(content.size()<=22u||bodyPresentTruncation.size()+1u!=content.size()
                    ||static_cast<unsigned char>(bodyPresentTruncation[21])!=0u
                    ||bodyPresentTruncation.compare(0u,22u,binarySentinel)!=0
                    ||bodyPresentTruncation.substr(21u)!=content.substr(22u))return 51;
                if(direct.readBuffer(&bare,false,bodyPresentTruncation)||bare.hasAuthority())return 52;
                if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 53;
            }
        }
        if(std::string(kind)=="ascii") {
            std::ifstream file(clean,std::ios::binary);std::string content((std::istreambuf_iterator<char>(file)),{});
            Bare bare;dxfRW direct("");if(!direct.readAscii(&bare,false,content)||!bare.hasAuthority())return 19;
            auto noNewline=content;if(!noNewline.empty()&&noNewline.back()=='\n')noNewline.pop_back();
            if(!direct.readAscii(&bare,false,noNewline)||!bare.hasAuthority())return 20;
            content+="TRAILING";if(!direct.readAscii(&bare,false,content)||bare.hasAuthority())return 21;
        }
        std::cout<<kind<<" off=pass hidden=observed ignored-comment=observed cross-reader-tickets=refused minting-api=private hostile-callbacks=9 refused context/throw-retry=pass metadata-copy-isolation=pass after-base-byte-isolation=pass trailing=refused truncated=refused exact=pass 3-under/retry=pass shared-cap-fail/retry=pass stale/reentry-retry=pass fields="<<fields<<" peak="<<peak<<" work="<<work<<"\n";
    }
}

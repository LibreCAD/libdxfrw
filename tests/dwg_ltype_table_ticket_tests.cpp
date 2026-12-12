#include "dx_iface.h"
#include "intern/dwgreader15.h"
#include "intern/dwgbufferw.h"
#include <cstdint>
#include <cstdlib>
#include <new>
namespace fault { long remaining=-1; }
void* operator new(std::size_t n){if(fault::remaining==0){fault::remaining=-1;throw std::bad_alloc();}if(fault::remaining>0)--fault::remaining;if(auto p=std::malloc(n?n:1u))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}void operator delete(void* p) noexcept{std::free(p);}void operator delete[](void* p) noexcept{std::free(p);}void operator delete(void* p,std::size_t) noexcept{std::free(p);}void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
#include <vector>
class LTypeTicketSink final : public dx_iface {
public:
    bool selected{true},multiple{false},batchMismatch{false}; unsigned tickets{0};
    std::shared_ptr<const DwgVerifiedTableCandidateBatch> batch;
    bool wantsVerifiedTableCandidate(std::uint32_t h) const noexcept override {return selected && (h==5u || (multiple && h==6u));}
    void verifiedTableCandidate(const DwgVerifiedTableCandidateTicket& t) noexcept override {
        if(t.kind()==DwgVerifiedTableCandidateKind::LTypeControl && t.version()==DRW::AC1018
            && t.classNumber()==DRW::DwgLTypeControlObjectType && (t.handle()==5u || (multiple && t.handle()==6u))
            && t.offset()==17u && t.ordinal()==3u
            && t.space()==DRW_DwgFrameOffsetSpace::DecodedBuffer
            && t.frame().body().size()==4u && t.batch()) {
            if(batch && batch!=t.batch())batchMismatch=true;else batch=t.batch();++tickets;
        }
    }
};
class DwgCodePageTestAccess {
public:
 static bool batchControls() {
    dwgReader15 reader(nullptr,nullptr);LTypeTicketSink sink;sink.multiple=true;
    dwgBufferW body;body.putRawChar8(1u);body.putRawChar8(2u);body.putRawChar8(3u);body.putRawChar8(4u);
    dwgBufferW framed;framed.putModularShort(4);framed.putBytes(body.data().data(),body.data().size());
    framed.putRawShort16(framed.crc16(0xc0c1u,0u,framed.size()));
    dwgBuffer input(framed.data().data(),framed.data().size(),nullptr);DwgObjectFrame frame;
    if(!frame.readAt(input,DRW::AC1018,0u))return false;
    const auto stage=[&](std::uint32_t handle) {
        dwgReader::VerifiedTableCandidatePending p;p.kind=DwgVerifiedTableCandidateKind::LTypeControl;
        p.version=DRW::AC1018;p.classNumber=DRW::DwgLTypeControlObjectType;p.handle=handle;p.offset=17u;
        p.ordinal=3u;p.space=DRW_DwgFrameOffsetSpace::DecodedBuffer;p.frame=frame;
        reader.m_verifiedTableCandidates.push_back(std::move(p));
    };
    reader.m_dwgFrameCoverageStatus=DRW_DwgFrameCoverageStatus::FinalizedComplete;
    stage(5u);stage(6u);reader.deliverVerifiedTableCandidates(sink);
    if(sink.tickets!=2u || !sink.batch || sink.batchMismatch)return false;
    const auto previous=sink.batch;sink.batch.reset();sink.tickets=0;
    stage(5u);reader.deliverVerifiedTableCandidates(sink);
    if(sink.tickets!=1u || !sink.batch || sink.batch==previous)return false;
    for(long position:{0L,1L}) {
        sink.batch.reset();sink.tickets=0;stage(5u);fault::remaining=position;
        reader.deliverVerifiedTableCandidates(sink);fault::remaining=-1;
        if(sink.tickets || !reader.m_verifiedTableCandidateFailed || !reader.m_verifiedTableCandidates.empty())return false;
        reader.m_verifiedTableCandidateFailed=false;stage(5u);reader.deliverVerifiedTableCandidates(sink);
        if(sink.tickets!=1u || !sink.batch)return false;
    }
    return true;
 }
 static bool run(DRW_DwgFrameCoverageStatus coverage,bool failed,bool selected) {
    dwgReader15 reader(nullptr,nullptr);LTypeTicketSink sink; sink.selected=selected;
    dwgBufferW body;body.putRawChar8(1u);body.putRawChar8(2u);body.putRawChar8(3u);body.putRawChar8(4u);
    dwgBufferW framed;framed.putModularShort(4);framed.putBytes(body.data().data(),body.data().size());
    framed.putRawShort16(framed.crc16(0xc0c1u,0u,framed.size()));
    dwgBuffer input(framed.data().data(),framed.data().size(),nullptr);DwgObjectFrame frame;
    if(!frame.readAt(input,DRW::AC1018,0u))return false;
    dwgReader::VerifiedTableCandidatePending p;p.kind=DwgVerifiedTableCandidateKind::LTypeControl;
    p.version=DRW::AC1018;p.classNumber=DRW::DwgLTypeControlObjectType;p.handle=5u;p.offset=17u;
    p.ordinal=3u;p.space=DRW_DwgFrameOffsetSpace::DecodedBuffer;p.frame=std::move(frame);
    reader.m_verifiedTableCandidates.push_back(std::move(p));reader.m_verifiedTableCandidateFailed=failed;
    reader.m_dwgFrameCoverageStatus=coverage;reader.deliverVerifiedTableCandidates(sink);
    const bool should=coverage==DRW_DwgFrameCoverageStatus::FinalizedComplete&&!failed&&selected;
    return sink.tickets==(should?1u:0u);
 }
};
int main(){return DwgCodePageTestAccess::batchControls() && DwgCodePageTestAccess::run(DRW_DwgFrameCoverageStatus::FinalizedComplete,false,true)
    &&DwgCodePageTestAccess::run(DRW_DwgFrameCoverageStatus::FinalizedPartial,false,true)
    &&DwgCodePageTestAccess::run(DRW_DwgFrameCoverageStatus::FinalizedComplete,true,true)
    &&DwgCodePageTestAccess::run(DRW_DwgFrameCoverageStatus::FinalizedComplete,false,false)?0:1;}

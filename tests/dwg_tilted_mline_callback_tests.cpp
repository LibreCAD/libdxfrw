// SPDX-License-Identifier: GPL-2.0-or-later
// Optional ODA-produced tilted-plane MLINE callback control.
#include "libdwgr.h"
#include "intern/dwgreader21.h"
#include "intern/dwgreader27.h"
#include "intern/dwgreader32.h"
#include "intern/dwgobjectframe.h"
#include "intern/dwgbufferw.h"
#include "lc3_compat_check.cpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

// Fault injection modifies only the reader's decompressed test buffer. The
// original ODA source remains untouched and is reopened for corrected retry.
class DwgReadObservationTestAccess {
public:
    struct FrameCopy { std::size_t offset=0; std::vector<std::uint8_t> bytes; };
    class LTypeProbe final : public DRW_LType {
    public:
        bool parse(dwgBuffer* bytes, std::uint32_t bits) {
            return parseDwg(DRW::AC1032,bytes,bits);
        }
    };
    static std::shared_ptr<const DRW_MLineStyle> preview(dwgRW& facade, std::uint8_t count=2u) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData) return {};
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return {};
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        return r->probeMLineStylePreview(&bytes,0x42u,0x41u,count);
    }
    static bool setLtypeChecks(dwgRW& facade, std::size_t value) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r) return false; r->m_mlinePreviewLtypeChecks=value; return true;
    }
    static std::size_t ltypeChecks(dwgRW& facade) {
        const auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        return r ? r->m_mlinePreviewLtypeChecks : 0u;
    }
    static bool alterLtype(dwgRW& facade, bool reseal, FrameCopy& saved,
                           std::uint32_t target=0x20u, std::uint32_t owner=0x46u) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData) return false;
        const auto found=r->m_dwgSourceFrameIndexes.find(target);
        if (found==r->m_dwgSourceFrameIndexes.end() || found->second>=r->m_dwgSourceFrameLedger.size()) return false;
        const auto& row=r->m_dwgSourceFrameLedger[found->second];
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        DwgObjectFrame frame;
        if (!frame.readAt(bytes,DRW::AC1032,row.m_sourceOffset) || bytes.getPosition()<2u) return false;
        const auto end=static_cast<std::size_t>(bytes.getPosition());
        const auto start=static_cast<std::size_t>(row.m_sourceOffset);
        if (end<=start+2u || end>section->second.size || frame.body().size()>end-start-2u) return false;
        saved.offset=start; saved.bytes.assign(r->objData.get()+start,r->objData.get()+end);
        if (!reseal) { r->objData[end-2u]^=1u; return true; }
        // Flip the original owner's final bit, leaving the typed LTYPE
        // name intact, then independently reseal its frame CRC.
        const auto bit=static_cast<std::size_t>(frame.objectDataBitSize())+15u;
        if (bit>=frame.body().size()*8u) return false;
        const auto bodyStart=end-2u-frame.body().size();
        r->objData[bodyStart+bit/8u]^=static_cast<std::uint8_t>(1u << (7u-bit%8u));
        std::uint16_t crc=0xC0C1u;
        for (std::size_t i=start;i<end-2u;++i) {
            crc^=r->objData[i];
            for (unsigned j=0;j<8u;++j)
                crc=static_cast<std::uint16_t>((crc>>1u)^((crc&1u)?0xA001u:0u));
        }
        r->objData[end-2u]=static_cast<std::uint8_t>(crc&0xffu);
        r->objData[end-1u]=static_cast<std::uint8_t>(crc>>8u);
        dwgBuffer check(r->objData.get(),section->second.size,&r->decoder);
        DwgObjectFrame changed;
        if (!changed.readAt(check,DRW::AC1032,start)) return false;
        dwgBuffer body(changed.body().data(),changed.body().size(),&r->decoder);
        LTypeProbe parsed;
        return parsed.parse(&body,changed.bodyBitSize()) && body.isGood()
            && parsed.handle==target && parsed.name==(target==0x20u ? "CONTINUOUS" : "DASHED")
            && parsed.parentHandle==(owner^1u);
    }
    class StyleProbe final : public DRW_MLineStyle {
    public:
        bool parse(dwgBuffer* bytes, std::uint32_t bits) {
            return parseDwg(DRW::AC1032,bytes,bits);
        }
    };
    static bool alterStyle(dwgRW& facade, unsigned variant, FrameCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData || variant>3u) return false;
        const auto first=r->ObjectMap.find(0x41u), deferred=r->objObjectMap.find(0x41u);
        if ((first==r->ObjectMap.end())==(deferred==r->objObjectMap.end())) return false;
        const auto& object=first!=r->ObjectMap.end() ? first->second : deferred->second;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);
        DwgObjectFrame frame;
        if (!frame.readAt(bytes,DRW::AC1032,object.loc) || bytes.getPosition()<2u) return false;
        const auto end=static_cast<std::size_t>(bytes.getPosition());
        const auto start=static_cast<std::size_t>(object.loc);
        if (end<=start+2u || end>section->second.size || frame.body().size()>end-start-2u) return false;
        saved.offset=start; saved.bytes.assign(r->objData.get()+start,r->objData.get()+end);
        const auto bodyStart=end-2u-frame.body().size();
        std::vector<unsigned> bits;bits.reserve(frame.body().size()*8u);
        for (std::size_t i=0;i<frame.body().size()*8u;++i)
            bits.push_back((frame.body()[i/8u]>>(7u-i%8u))&1u);
        const auto firstType=static_cast<std::size_t>(frame.objectDataBitSize())+16u;
        if (firstType+32u>bits.size()) return false;
        const auto getByte=[&](std::size_t pos) {
            unsigned x=0; for (unsigned j=0;j<8u;++j)x=(x<<1u)|bits[pos+j]; return x;
        };
        if (getByte(firstType)!=0x51u || getByte(firstType+8u)!=0x20u
            || getByte(firstType+16u)!=0x51u || getByte(firstType+24u)!=0x20u) return false;
        if (variant==0u) bits[firstType+3u]^=1u; // wrong H role
        else if (variant==1u) {
            bits[firstType+15u]^=1u; bits[firstType+31u]^=1u; // both -> LAYER 0x21
        } else if (variant==2u) {
            for (unsigned j=0;j<8u;++j) {
                bits[firstType+8u+j]=(0xeeu>>(7u-j))&1u;
                bits[firstType+24u+j]=(0xeeu>>(7u-j))&1u;
            }
        } else {
            // Two canonical H(0,0) values replace two 16-bit H values;
            // retain zero padding at the end of this fixed-size frame.
            bits.erase(bits.begin()+static_cast<std::ptrdiff_t>(firstType),
                       bits.begin()+static_cast<std::ptrdiff_t>(firstType+32u));
            bits.insert(bits.begin()+static_cast<std::ptrdiff_t>(firstType),16u,0u);
            bits.insert(bits.end(),16u,0u);
        }
        for (std::size_t i=0;i<frame.body().size();++i) {
            unsigned x=0;for(unsigned j=0;j<8u;++j)x=(x<<1u)|bits[i*8u+j];
            r->objData[bodyStart+i]=static_cast<std::uint8_t>(x);
        }
        std::uint16_t crc=0xC0C1u;
        for (std::size_t i=start;i<end-2u;++i) {
            crc^=r->objData[i];
            for (unsigned j=0;j<8u;++j)
                crc=static_cast<std::uint16_t>((crc>>1u)^((crc&1u)?0xA001u:0u));
        }
        r->objData[end-2u]=static_cast<std::uint8_t>(crc&0xffu);
        r->objData[end-1u]=static_cast<std::uint8_t>(crc>>8u);
        dwgBuffer check(r->objData.get(),section->second.size,&r->decoder);
        DwgObjectFrame changed;
        if (!changed.readAt(check,DRW::AC1032,start)) return false;
        dwgBuffer body(changed.body().data(),changed.body().size(),&r->decoder);
        StyleProbe parsed;
        if (variant==0u) return !parsed.parse(&body,changed.bodyBitSize());
        const auto expected=variant==1u ? 0x21u : variant==2u ? 0xeeu : 0u;
        return parsed.parse(&body,changed.bodyBitSize()) && body.isGood()
            && parsed.name=="Standard" && parsed.elements.size()==2u
            && parsed.elements[0].linetypeHandle==expected
            && parsed.elements[1].linetypeHandle==expected;
    }
    // Inject only the selected decoded MLINESTYLE frame. Each role/target
    // mutation is CRC-resealed; the producer file remains untouched.
    static bool alterFiveStyle(dwgRW& facade,unsigned slot,unsigned variant,FrameCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData || slot>=5u || variant>=6u) return false;
        const auto first=r->ObjectMap.find(0x41u),deferred=r->objObjectMap.find(0x41u);
        if ((first==r->ObjectMap.end())==(deferred==r->objObjectMap.end())) return false;
        const auto& object=first!=r->ObjectMap.end()?first->second:deferred->second;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame frame;
        if (!frame.readAt(bytes,DRW::AC1032,object.loc) || bytes.getPosition()<2u) return false;
        const auto end=static_cast<std::size_t>(bytes.getPosition()),start=static_cast<std::size_t>(object.loc);
        if (end<=start+2u || end>section->second.size || frame.body().size()>end-start-2u) return false;
        saved.offset=start;saved.bytes.assign(r->objData.get()+start,r->objData.get()+end);
        const auto bodyStart=end-2u-frame.body().size();std::vector<unsigned> bits;
        for(std::size_t i=0;i<frame.body().size()*8u;++i)bits.push_back((frame.body()[i/8u]>>(7u-i%8u))&1u);
        const auto firstType=static_cast<std::size_t>(frame.objectDataBitSize())+16u;
        const auto getByte=[&](std::size_t at){unsigned x=0;for(unsigned j=0;j<8u;++j)x=(x<<1u)|bits[at+j];return x;};
        if (firstType+80u>bits.size()) return false;
        for(unsigned i=0;i<5u;++i)if(getByte(firstType+i*16u)!=0x51u || getByte(firstType+i*16u+8u)!=0x20u)return false;
        const auto at=firstType+slot*16u;
        if (variant==5u) { // full-width hard pointer 0x100000020, truncated alias 0x20
            bits[at+5u]=1u;std::vector<unsigned> high(32u,0u);high[7]=1u;
            bits.insert(bits.begin()+static_cast<std::ptrdiff_t>(at+8u),high.begin(),high.end());
            std::vector<std::uint8_t> body(bits.size()/8u);
            for(std::size_t i=0;i<body.size();++i){unsigned x=0;for(unsigned j=0;j<8u;++j)x=(x<<1u)|bits[i*8u+j];body[i]=static_cast<std::uint8_t>(x);}
            dwgBufferW out;out.putModularShort(static_cast<std::int32_t>(body.size()));
            if(!out.putUModularChar(frame.bodyBitSize()+32u))return false;out.putBytes(body.data(),body.size());
            std::uint16_t crc=0xc0c1u;for(const auto b:out.data()){crc^=b;for(unsigned j=0;j<8u;++j)crc=static_cast<std::uint16_t>((crc>>1u)^((crc&1u)?0xa001u:0u));}out.putRawShort16(crc);
            if(!out.isGood() || out.size()>section->second.size-start)return false;
            saved.bytes.assign(r->objData.get()+start,r->objData.get()+start+out.size());
            std::copy(out.data().begin(),out.data().end(),r->objData.get()+start);
            dwgBuffer check(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame expanded;
            if(!expanded.readAt(check,DRW::AC1032,start))return false;
            dwgBuffer handles(expanded.body().data(),expanded.body().size(),&r->decoder);
            if(!handles.setPosition(at/8u))return false;handles.setBitPos(static_cast<std::uint8_t>(at%8u));
            const auto token=handles.getHandle();
            if(!handles.isGood() || token.rawCode!=5u || token.ref!=0x20u || token.ref64!=0x100000020ULL)return false;
            dwgBuffer parsedBody(expanded.body().data(),expanded.body().size(),&r->decoder);StyleProbe parsed;
            if(!parsed.parse(&parsedBody,expanded.bodyBitSize()) || !parsedBody.isGood() || parsed.elements.size()!=5u
               || parsed.elements[slot].linetypeHandle!=0x20u || parsed.getLinetypeHandleSpans().size()!=5u
               || parsed.getLinetypeHandleSpans()[slot].m_bitSize!=48u)return false;
            const auto targetIndex=r->m_dwgSourceFrameIndexes.find(0x20u);
            const auto targetBytes=r->m_mlinePreviewLtypeSources.find(0x20u);
            if(targetIndex==r->m_dwgSourceFrameIndexes.end() || targetIndex->second>=r->m_dwgSourceFrameLedger.size()
               || targetBytes==r->m_mlinePreviewLtypeSources.end())return false;
            const auto offset=r->m_dwgSourceFrameLedger[targetIndex->second].m_sourceOffset;
            const auto& control=r->m_mlinePreviewLtypeControl;
            return offset<=section->second.size && targetBytes->second.size()<=section->second.size-offset
                && control.offset<=section->second.size && control.frame.size()<=section->second.size-control.offset
                && std::equal(targetBytes->second.begin(),targetBytes->second.end(),r->objData.get()+offset)
                && std::equal(control.frame.begin(),control.frame.end(),r->objData.get()+control.offset);
        }
        if (variant==0u) bits[at+3u]^=1u; // wrong role
        else if (variant==3u) { // canonical H(0,0); shift following handles
            bits.erase(bits.begin()+static_cast<std::ptrdiff_t>(at),bits.begin()+static_cast<std::ptrdiff_t>(at+16u));
            bits.insert(bits.begin()+static_cast<std::ptrdiff_t>(at),8u,0u);bits.insert(bits.end(),8u,0u);
        } else {
            const unsigned target=variant==1u?0x21u:variant==2u?0xeeu:0x49u; // wrong kind, missing or nonshared
            for(unsigned j=0;j<8u;++j)bits[at+8u+j]=(target>>(7u-j))&1u;
        }
        for(std::size_t i=0;i<frame.body().size();++i){unsigned x=0;for(unsigned j=0;j<8u;++j)x=(x<<1u)|bits[i*8u+j];r->objData[bodyStart+i]=static_cast<std::uint8_t>(x);}
        std::uint16_t crc=0xc0c1u;for(std::size_t i=start;i<end-2u;++i){crc^=r->objData[i];for(unsigned j=0;j<8u;++j)crc=static_cast<std::uint16_t>((crc>>1u)^((crc&1u)?0xa001u:0u));}
        r->objData[end-2u]=static_cast<std::uint8_t>(crc);r->objData[end-1u]=static_cast<std::uint8_t>(crc>>8u);
        dwgBuffer check(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame changed;
        if (!changed.readAt(check,DRW::AC1032,start))return false;
        dwgBuffer body(changed.body().data(),changed.body().size(),&r->decoder);StyleProbe parsed;
        const bool ok=parsed.parse(&body,changed.bodyBitSize()) && body.isGood();
        if (variant==0u)return !ok;
        if (!ok || parsed.elements.size()!=5u)return false;
        const auto expected=variant==1u?0x21u:variant==2u?0xeeu:variant==3u?0u:0x49u;
        for(unsigned i=0;i<5u;++i)if(parsed.elements[i].linetypeHandle!=(i==slot?expected:0x20u))return false;
        return true;
    }
    static bool alterDistinctStyle(dwgRW& facade,unsigned variant,FrameCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData || variant>7u) return false;
        const auto first=r->ObjectMap.find(0x41u), deferred=r->objObjectMap.find(0x41u);
        if ((first==r->ObjectMap.end())==(deferred==r->objObjectMap.end())) return false;
        const auto& object=first!=r->ObjectMap.end() ? first->second : deferred->second;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize) return false;
        dwgBuffer bytes(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame frame;
        if (!frame.readAt(bytes,DRW::AC1032,object.loc) || bytes.getPosition()<2u) return false;
        const auto end=static_cast<std::size_t>(bytes.getPosition());
        const auto start=static_cast<std::size_t>(object.loc);
        if (end<=start+2u || end>section->second.size || frame.body().size()>end-start-2u) return false;
        saved.offset=start;saved.bytes.assign(r->objData.get()+start,r->objData.get()+end);
        const auto bodyStart=end-2u-frame.body().size();
        std::vector<unsigned> bits;bits.reserve(frame.body().size()*8u);
        for (std::size_t i=0;i<frame.body().size()*8u;++i)
            bits.push_back((frame.body()[i/8u]>>(7u-i%8u))&1u);
        const auto firstType=static_cast<std::size_t>(frame.objectDataBitSize())+16u;
        if (firstType+32u>bits.size()) return false;
        const auto getByte=[&](std::size_t pos) {
            unsigned x=0;for(unsigned j=0;j<8u;++j)x=(x<<1u)|bits[pos+j];return x;
        };
        if (getByte(firstType)!=0x51u || getByte(firstType+8u)!=0x20u
            || getByte(firstType+16u)!=0x51u || getByte(firstType+24u)!=0x47u) return false;
        const auto token=firstType+(variant%2u)*16u;
        if (variant<2u) bits[token+3u]^=1u; // change just the selected role
        else if (variant<6u) {
            const auto target=variant<4u ? 0x21u : 0xeeu; // LAYER or missing
            for(unsigned j=0;j<8u;++j)bits[token+8u+j]=(target>>(7u-j))&1u;
        } else {
            // One zero-width hard-pointer token; no null semantics inferred.
            bits[token+7u]=0u;
            bits.erase(bits.begin()+static_cast<std::ptrdiff_t>(token+8u),
                       bits.begin()+static_cast<std::ptrdiff_t>(token+16u));
            bits.insert(bits.end(),8u,0u);
        }
        for(std::size_t i=0;i<frame.body().size();++i) {
            unsigned x=0;for(unsigned j=0;j<8u;++j)x=(x<<1u)|bits[i*8u+j];
            r->objData[bodyStart+i]=static_cast<std::uint8_t>(x);
        }
        std::uint16_t crc=0xC0C1u;
        for(std::size_t i=start;i<end-2u;++i) {
            crc^=r->objData[i];for(unsigned j=0;j<8u;++j)
                crc=static_cast<std::uint16_t>((crc>>1u)^((crc&1u)?0xA001u:0u));
        }
        r->objData[end-2u]=static_cast<std::uint8_t>(crc&0xffu);
        r->objData[end-1u]=static_cast<std::uint8_t>(crc>>8u);
        dwgBuffer check(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame changed;
        if(!changed.readAt(check,DRW::AC1032,start))return false;
        dwgBuffer body(changed.body().data(),changed.body().size(),&r->decoder);StyleProbe parsed;
        if(variant<2u)return !parsed.parse(&body,changed.bodyBitSize());
        const auto expected=variant<4u ? 0x21u : variant<6u ? 0xeeu : 0u;
        return parsed.parse(&body,changed.bodyBitSize()) && body.isGood()
            && parsed.name=="Standard" && parsed.elements.size()==2u
            && parsed.elements[0].linetypeHandle==((variant%2u)==0u ? expected : 0x20u)
            && parsed.elements[1].linetypeHandle==((variant%2u)==1u ? expected : 0x47u);
    }
    // Test-only simulated admission: mutate decoded bytes, reseal the CRC and
    // update the corresponding captured admission evidence to the same bytes.
    // This is not a mutation of the ODA file before TABLES is read.
    struct AdmissionCopy {
        FrameCopy bytes;
        std::vector<std::uint8_t> frame;
        std::vector<std::uint32_t> slots;
        std::vector<std::uint8_t> roles;
        std::uint32_t target=0, previousOwner=0;
        bool control=false;
    };
    static bool alterAdmittedOwner(dwgRW& facade, std::uint32_t target, AdmissionCopy& saved,
                                   std::uint32_t owner=0x51u) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r) return false;
        const auto capture=r->m_mlinePreviewLtypeSources.find(target);
        const auto typed=r->ltypemap.find(target);
        if (capture==r->m_mlinePreviewLtypeSources.end() || typed==r->ltypemap.end() || !typed->second) return false;
        saved.target=target; saved.previousOwner=typed->second->parentHandle;
        saved.frame=capture->second;
        if (!alterLtype(facade,true,saved.bytes,target,owner)) return false;
        capture->second.assign(r->objData.get()+saved.bytes.offset,
                               r->objData.get()+saved.bytes.offset+saved.bytes.bytes.size());
        typed->second->parentHandle=owner^1u;
        return true;
    }
    static bool alterAdmittedControl(dwgRW& facade, unsigned variant, AdmissionCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData || variant>2u) return false;
        auto& control=r->m_mlinePreviewLtypeControl;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize
            || control.frame.empty() || control.offset>section->second.size) return false;
        const auto start=static_cast<std::size_t>(control.offset);
        dwgBuffer source(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame frame;
        if (!frame.readAt(source,DRW::AC1032,start)) return false;
        std::vector<unsigned> bits; bits.reserve(frame.body().size()*8u+32u);
        for(std::size_t i=0;i<frame.body().size()*8u;++i)
            bits.push_back((frame.body()[i/8u]>>(7u-i%8u))&1u);
        dwgBuffer handles(frame.body().data(),frame.body().size(),&r->decoder);
        const auto handleStart=frame.objectDataBitSize();
        if (!handles.setPosition(handleStart/8u)) return false;
        handles.setBitPos(static_cast<std::uint8_t>(handleStart%8u));
        (void)handles.getHandle();
        std::size_t selected=0u, second=0u;
        for (std::size_t i=0;i<control.slots.size();++i) {
            const auto bit=static_cast<std::size_t>(handles.getPosition()*8u+handles.getBitPos());
            const auto member=handles.getHandle();
            if (!handles.isGood()) return false;
            if (member.ref64==0x20u) selected=bit;
            if (member.ref64==0x47u) second=bit;
        }
        if (!selected || !second || selected+16u>bits.size() || second+16u>bits.size()) return false;
        const auto byte=[&](std::size_t at){unsigned value=0;for(unsigned j=0;j<8u;++j)value=(value<<1u)|bits[at+j];return value;};
        if (byte(selected)!=0x21u || byte(selected+8u)!=0x20u
            || byte(second)!=0x21u || byte(second+8u)!=0x47u) return false;
        if (variant==0u) { // role-2, five-byte value 0x100000020
            bits[selected+5u]=1u;
            std::vector<unsigned> high(32u,0u);high[7]=1u;
            bits.insert(bits.begin()+static_cast<std::ptrdiff_t>(selected+8u),high.begin(),high.end());
        } else if (variant==1u) { // wrong ownership role on first member
            bits[selected+3u]^=1u;
        } else { // second member aliases first; ordinary parser must reject
            for(unsigned j=0;j<8u;++j)bits[second+8u+j]=(0x20u>>(7u-j))&1u;
        }
        std::vector<std::uint8_t> body(bits.size()/8u);
        for(std::size_t i=0;i<body.size();++i) {
            unsigned value=0;for(unsigned j=0;j<8u;++j)value=(value<<1u)|bits[i*8u+j];body[i]=static_cast<std::uint8_t>(value);
        }
        dwgBufferW output;output.putModularShort(static_cast<std::int32_t>(body.size()));
        if (!output.putUModularChar(frame.bodyBitSize()+(variant==0u?32u:0u))) return false;
        output.putBytes(body.data(),body.size());
        std::uint16_t crc=0xC0C1u;
        for(const auto byteValue:output.data()) {crc^=byteValue;for(unsigned j=0;j<8u;++j)crc=static_cast<std::uint16_t>((crc>>1u)^((crc&1u)?0xA001u:0u));}
        output.putRawShort16(crc);
        if (!output.isGood() || output.size()>section->second.size-start) return false;
        saved.control=true;saved.frame=control.frame;saved.slots=control.slots;saved.roles=control.roles;
        saved.bytes.offset=start;saved.bytes.bytes.assign(r->objData.get()+start,r->objData.get()+start+output.size());
        std::copy(output.data().begin(),output.data().end(),r->objData.get()+start);
        control.frame=output.data();
        dwgBuffer verify(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame checked;
        if (!checked.readAt(verify,DRW::AC1032,start)) return false;
        if (variant<2u) {
            dwgBuffer physical(checked.body().data(),checked.body().size(),&r->decoder);
            if (!physical.setPosition(selected/8u)) return false;
            physical.setBitPos(static_cast<std::uint8_t>(selected%8u));
            const auto member=physical.getHandle();
            if (!physical.isGood() || member.ref!=0x20u
                || (variant==0u && (member.rawCode!=DRW::DwgSoftOwnership
                                   || member.ref64!=0x100000020ULL))
                || (variant==1u && (member.rawCode==DRW::DwgSoftOwnership
                                   || member.ref64!=0x20u))) return false;
        }
        dwgBuffer parsedBytes(checked.body().data(),checked.body().size(),&r->decoder);DRW_ObjControl parsed;
        const bool parsedOk=parsed.parseDwg(DRW::AC1032,&parsedBytes,checked.bodyBitSize()) && parsedBytes.isGood();
        if (variant==2u) return !parsedOk;
        if (!parsedOk || parsed.orderedHandleSlots!=saved.slots) return false;
        control.slots=parsed.orderedHandleSlots;control.roles=parsed.orderedHandleRoles;
        // The temporary four-byte expansion may overwrite adjacent decoded
        // data. Verify neither selected LTYPE frame is affected, so the
        // unavailable result cannot be caused by a damaged target frame.
        for (const auto target : {0x20u,0x47u}) {
            const auto sourceIndex=r->m_dwgSourceFrameIndexes.find(target);
            const auto admitted=r->m_mlinePreviewLtypeSources.find(target);
            if (sourceIndex==r->m_dwgSourceFrameIndexes.end()
                || sourceIndex->second>=r->m_dwgSourceFrameLedger.size()
                || admitted==r->m_mlinePreviewLtypeSources.end()) return false;
            const auto offset=r->m_dwgSourceFrameLedger[sourceIndex->second].m_sourceOffset;
            if (offset>section->second.size || admitted->second.size()>section->second.size-offset
                || !std::equal(admitted->second.begin(),admitted->second.end(),r->objData.get()+offset)) return false;
        }
        return variant==0u ? control.roles==saved.roles : control.roles!=saved.roles;
    }
    // Simulated same-read admission: change and CRC-reseal the decoded control,
    // then synchronize its capture to prove semantic membership validation.
    static bool alterFiveControl(dwgRW& facade,unsigned variant,AdmissionCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData || variant>2u) return false;
        auto& control=r->m_mlinePreviewLtypeControl;
        const auto section=r->sections.find(secEnum::OBJECTS);
        if (section==r->sections.end() || section->second.size>r->uncompSize || control.frame.empty()) return false;
        const auto start=static_cast<std::size_t>(control.offset);
        dwgBuffer source(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame frame;
        if (!frame.readAt(source,DRW::AC1032,start))return false;
        std::vector<unsigned> bits;for(std::size_t i=0;i<frame.body().size()*8u;++i)bits.push_back((frame.body()[i/8u]>>(7u-i%8u))&1u);
        dwgBuffer handles(frame.body().data(),frame.body().size(),&r->decoder);const auto begin=frame.objectDataBitSize();
        if (!handles.setPosition(begin/8u))return false;handles.setBitPos(static_cast<std::uint8_t>(begin%8u));
        (void)handles.getHandle();const auto at=static_cast<std::size_t>(handles.getPosition()*8u+handles.getBitPos());
        const auto member=handles.getHandle();if (!handles.isGood() || member.rawCode!=2u || member.ref64!=0x20u || member.size!=1u)return false;
        if (variant==0u) { // wider alias 0x100000020
            bits[at+5u]=1u;std::vector<unsigned> high(32u,0u);high[7]=1u;
            bits.insert(bits.begin()+static_cast<std::ptrdiff_t>(at+8u),high.begin(),high.end());
        } else if (variant==1u) bits[at+3u]^=1u; // wrong owner role
        else bits[at+15u]^=1u; // wrong ordinary target
        std::vector<std::uint8_t> body(bits.size()/8u);for(std::size_t i=0;i<body.size();++i){unsigned x=0;for(unsigned j=0;j<8u;++j)x=(x<<1u)|bits[i*8u+j];body[i]=static_cast<std::uint8_t>(x);}
        dwgBufferW output;output.putModularShort(static_cast<std::int32_t>(body.size()));
        if(!output.putUModularChar(frame.bodyBitSize()+(variant==0u?32u:0u)))return false;output.putBytes(body.data(),body.size());
        std::uint16_t crc=0xc0c1u;for(const auto b:output.data()){crc^=b;for(unsigned j=0;j<8u;++j)crc=static_cast<std::uint16_t>((crc>>1u)^((crc&1u)?0xa001u:0u));}
        output.putRawShort16(crc);if(!output.isGood() || start>section->second.size || output.size()>section->second.size-start)return false;
        saved.control=true;saved.frame=control.frame;saved.slots=control.slots;saved.roles=control.roles;saved.bytes.offset=start;
        saved.bytes.bytes.assign(r->objData.get()+start,r->objData.get()+start+output.size());
        std::copy(output.data().begin(),output.data().end(),r->objData.get()+start);control.frame=output.data();
        dwgBuffer verify(r->objData.get(),section->second.size,&r->decoder);DwgObjectFrame checked;
        if(!checked.readAt(verify,DRW::AC1032,start))return false;
        dwgBuffer physical(checked.body().data(),checked.body().size(),&r->decoder);
        if(!physical.setPosition(at/8u))return false;physical.setBitPos(static_cast<std::uint8_t>(at%8u));const auto changed=physical.getHandle();
        if(!physical.isGood() || (variant==0u && changed.ref64!=0x100000020ULL)
           || (variant==1u && changed.rawCode!=3u) || (variant==2u && changed.ref64!=0x21u))return false;
        dwgBuffer parsedBytes(checked.body().data(),checked.body().size(),&r->decoder);DRW_ObjControl parsed;
        if(!parsed.parseDwg(DRW::AC1032,&parsedBytes,checked.bodyBitSize()) || !parsedBytes.isGood())return false;
        control.slots=parsed.orderedHandleSlots;control.roles=parsed.orderedHandleRoles;
        const auto index=r->m_dwgSourceFrameIndexes.find(0x20u);
        const auto captured=r->m_mlinePreviewLtypeSources.find(0x20u);
        if(index==r->m_dwgSourceFrameIndexes.end() || index->second>=r->m_dwgSourceFrameLedger.size() || captured==r->m_mlinePreviewLtypeSources.end())return false;
        const auto offset=r->m_dwgSourceFrameLedger[index->second].m_sourceOffset;
        return offset<=section->second.size && captured->second.size()<=section->second.size-offset
            && std::equal(captured->second.begin(),captured->second.end(),r->objData.get()+offset);
    }
    static bool corruptFiveControl(dwgRW& facade,FrameCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if(!r || !r->objData || r->m_mlinePreviewLtypeControl.frame.size()<2u)return false;
        const auto& control=r->m_mlinePreviewLtypeControl;const auto section=r->sections.find(secEnum::OBJECTS);
        if(section==r->sections.end() || section->second.size>r->uncompSize
           || control.offset>section->second.size || control.frame.size()>section->second.size-control.offset)return false;
        saved.offset=static_cast<std::size_t>(control.offset);
        saved.bytes.assign(r->objData.get()+saved.offset,r->objData.get()+saved.offset+control.frame.size());
        r->objData[saved.offset+control.frame.size()-2u]^=1u;return true;
    }
    static bool restoreAdmission(dwgRW& facade,const AdmissionCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !restoreLtype(facade,saved.bytes)) return false;
        if (saved.control) {
            auto& control=r->m_mlinePreviewLtypeControl;
            control.frame=saved.frame;control.slots=saved.slots;control.roles=saved.roles;
        } else {
            const auto capture=r->m_mlinePreviewLtypeSources.find(saved.target);
            const auto typed=r->ltypemap.find(saved.target);
            if (capture==r->m_mlinePreviewLtypeSources.end() || typed==r->ltypemap.end() || !typed->second) return false;
            capture->second=saved.frame;typed->second->parentHandle=saved.previousOwner;
        }
        return true;
    }
    static bool restoreLtype(dwgRW& facade,const FrameCopy& saved) {
        auto* r=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!r || !r->objData || saved.offset>r->uncompSize
            || saved.bytes.size()>r->uncompSize-saved.offset) return false;
        std::copy(saved.bytes.begin(),saved.bytes.end(),r->objData.get()+saved.offset);
        return true;
    }
    static bool flipStyleCrc(dwgRW& facade, DRW::Version version) {
        auto* reader=dynamic_cast<dwgReader18*>(facade.reader.get());
        if (!reader || !reader->objData) return false;
        const auto first=reader->ObjectMap.find(0x41u);
        const auto deferred=reader->objObjectMap.find(0x41u);
        if ((first==reader->ObjectMap.end())==(deferred==reader->objObjectMap.end())) return false;
        const auto& object=first!=reader->ObjectMap.end() ? first->second : deferred->second;
        const auto section=reader->sections.find(secEnum::OBJECTS);
        if (section==reader->sections.end() || section->second.size>reader->uncompSize) return false;
        dwgBuffer bytes(reader->objData.get(),section->second.size,&reader->decoder);
        DwgObjectFrame frame;
        if (!frame.readAt(bytes,version,object.loc) || bytes.getPosition()<2u) return false;
        reader->objData[bytes.getPosition()-2u]^=1u;
        return true;
    }
};

namespace {
class R2013Objects final : public dwgReader27 {
public:
    R2013Objects(std::vector<std::uint8_t>& bytes, dwgRW* owner)
        : dwgReader27(std::make_unique<dwgBuffer>(bytes.data(),bytes.size()),owner) {
        version=DRW::AC1027; decoder.setVersion(version,false);
    }
    bool decode(std::vector<std::uint8_t>& out) {
        if (!readMetaData() || !readFileHeader()) return false;
        const auto section=sections.find(secEnum::OBJECTS);
        if (section==sections.end() || section->second.size==0u
            || section->second.size>64u*1024u*1024u) return false;
        std::unique_ptr<std::uint8_t[]> data; std::uint64_t size=0;
        if (!parseDataPage(section->second,data,size) || !data || size<section->second.size) return false;
        out.assign(data.get(),data.get()+section->second.size);
        return true;
    }
};
class R2018Objects final : public dwgReader32 {
public:
    R2018Objects(std::vector<std::uint8_t>& bytes, dwgRW* owner)
        : dwgReader32(std::make_unique<dwgBuffer>(bytes.data(),bytes.size()),owner) {
        version=DRW::AC1032; decoder.setVersion(version,false);
    }
    bool decode(std::vector<std::uint8_t>& out) {
        if (!readMetaData() || !readFileHeader()) return false;
        const auto section=sections.find(secEnum::OBJECTS);
        if (section==sections.end() || section->second.size==0u
            || section->second.size>64u*1024u*1024u) return false;
        std::unique_ptr<std::uint8_t[]> data; std::uint64_t size=0;
        if (!parseDataPage(section->second,data,size) || !data || size<section->second.size) return false;
        out.assign(data.get(),data.get()+section->second.size);
        return true;
    }
};
bool near(double a, double b) { return std::fabs(a - b) <= 1e-10; }
bool same(const DRW_Coord& actual, double x, double y, double z) {
    return near(actual.x, x) && near(actual.y, y) && near(actual.z, z);
}
// Decode R2007 page data through the library, then independently verify the
// selected object's MS length and CRC with a small bitwise implementation.
class R2007Objects final : public dwgReader21 {
public:
    explicit R2007Objects(std::vector<std::uint8_t>& bytes)
        : dwgReader21(std::make_unique<dwgBuffer>(bytes.data(),bytes.size()),nullptr) {
        version=DRW::AC1021; decoder.setVersion(version,false);
    }
    bool decode(std::vector<std::uint8_t>& out) {
        if (!readFileHeader()) return false;
        const auto section=sections.find(secEnum::OBJECTS);
        if (section==sections.end() || section->second.size==0u
            || section->second.size>64u*1024u*1024u) return false;
        out.resize(static_cast<std::size_t>(section->second.size));
        return parseDataPage(section->second,out.data());
    }
};
bool independentStyleCrc(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
    if (offset>bytes.size() || bytes.size()-offset<4u) return false;
    const auto size=static_cast<std::uint16_t>(bytes[offset] | (bytes[offset+1u]<<8u));
    // The selected fixture uses one MS word; do not guess multi-word sizes.
    if ((size & 0x8000u)!=0u || size==0u || size>bytes.size()-offset-4u) return false;
    const std::size_t end=offset+2u+size;
    std::uint16_t crc=0xC0C1u;
    for (std::size_t pos=offset; pos<end; ++pos) {
        crc^=bytes[pos];
        for (unsigned bit=0; bit<8u; ++bit)
            crc=static_cast<std::uint16_t>((crc>>1u) ^ ((crc & 1u) ? 0xA001u : 0u));
    }
    return crc==static_cast<std::uint16_t>(bytes[end] | (bytes[end+1u]<<8u));
}

class ClassicSink final : public LC3CompatCheck {
public:
    unsigned mlines{0}, styles{0}, rawStyles{0}, styleFrames{0};
    void addMLine(const DRW_MLine* value) override { if (value && value->handle==0x42u) ++mlines; }
    void addMLineStyle(const DRW_MLineStyle& value) override { if (value.handle==0x41u) ++styles; }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override { if (value.m_handle==0x41u) ++rawStyles; }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override { if (value.m_handle==0x41u) ++styleFrames; }
    bool complete() const { return mlines==1u && styles==1u && rawStyles==1u && styleFrames==1u; }
};
class Sink : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    explicit Sink(std::size_t lineCount=2u, bool namedColors=false, bool version2018=false, bool distinct=false)
        : lineCount(lineCount), namedColors(namedColors), version2018(version2018), distinct(distinct) {}
    std::size_t lineCount;
    bool namedColors,version2018,distinct;
    bool checkOffsets(const DRW_MLineStyle& style) const {
        if (style.elements.size()!=lineCount) return false;
        if (version2018) {
            if (style.getLinetypeHandleSpans().size()!=lineCount) return false;
            for (std::size_t i=0;i<style.elements.size();++i) {
                const auto& element=style.elements[i];
                const auto expected=distinct && i==1u ? 0x47u : 0x20u;
                if (element.linetypeHandle!=expected || element.linetypeIndex!=-1) return false;
            }
            for (const auto& span:style.getLinetypeHandleSpans())
                if (!span.m_parseComplete || span.m_version!=DRW::AC1032
                    || span.m_rawHandleCode!=DRW::DwgHardPointer || span.m_bitSize!=16u) return false;
        }
        if (lineCount==255u) {
            if (style.fillColor!=256 || style.flags!=0) return false;
            if (namedColors && (style.fillColor24!=0x123456 || style.fillColorFlags!=3u
                || style.fillColorName!="DeepBlue" || style.fillColorBookName!="MyColorBook")) return false;
            for (const auto& element:style.elements) {
                if (element.color!=256 || element.linetypeIndex!=0) return false;
                if (namedColors && (element.color24!=0x123456 || element.colorFlags!=3u
                    || element.colorName!="DeepBlue" || element.colorBookName!="MyColorBook")) return false;
            }
        }
        if (lineCount==2u) return near(style.elements[0].offset,0.5) && near(style.elements[1].offset,-0.5);
        if (lineCount!=5u && lineCount!=255u) return false;
        const std::size_t extra=lineCount-5u;
        for (std::size_t i=0; i<extra; ++i)
            if (!near(style.elements[i].offset,3.0+0.5*(extra-i-1u))) return false;
        const double offsets[]={2.5,2.0,1.5,0.5,-0.5};
        for (std::size_t i=0; i<5u; ++i) if (!near(style.elements[extra+i].offset,offsets[i])) return false;
        return true;
    }
    unsigned mlines{0}, styles{0}, lines{0}, previews{0}, rawStyles{0}, styleFrames{0};
    std::uint32_t styleOffset{0};
    bool throwPreview{false}, previewEnabled{true}, awaitingMline{false};
    mutable unsigned wantsQueries{0u};
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        return previewEnabled;
    }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t styleHandle,
                              const DRW_MLineStyle* style) override {
        ++previews;
        if (throwPreview) throw std::runtime_error("injected preview failure");
        valid = valid && !awaitingMline;
        awaitingMline=true;
        valid = valid && entity==0x42u && styleHandle==0x41u && style
            && style->handle==0x41u && style->parentHandle==0x44u
            && style->name=="Standard" && checkOffsets(*style);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        valid=valid && !awaitingMline;
        if (value.m_handle==0x41u) ++rawStyles;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        valid=valid && !awaitingMline;
        if (value.m_handle==0x41u) { ++styleFrames; styleOffset=value.m_sourceOffset; }
    }
    void addBlock(const DRW_Block&) override { valid=valid && !awaitingMline; }
    void setBlock(int) override { valid=valid && !awaitingMline; }
    void endBlock() override { valid=valid && !awaitingMline; }
    bool valid{true};
    void addMLine(const DRW_MLine* mline) override {
        valid=valid && (previewEnabled ? awaitingMline : !awaitingMline);
        awaitingMline=false;
        ++mlines;
        if (!mline) { valid = false; return; }
        valid = valid && mline->handle == 0x42u && mline->styleHandle == 0x41u
            && (mline->styleName.empty() || mline->styleName == "Standard")
            && mline->numVerts == 3u && mline->numLines == lineCount && mline->vertlist.size() == 3u
            && same(mline->basePoint, 0, 0, 0) && same(mline->extPoint, 0, 1, 0);
        if (mline->vertlist.size() != 3u) return;
        const double t = 1.0 / std::sqrt(29.0), dx = 5*t, dz = 2*t;
        const auto& a = mline->vertlist[0];
        const auto& b = mline->vertlist[1];
        const auto& c = mline->vertlist[2];
        valid = valid && same(a.position,0,0,0) && same(b.position,10,0,4) && same(c.position,15,0,2)
            && same(a.vertexDir,dx,0,dz) && same(b.vertexDir,dx,0,-dz) && same(c.vertexDir,dx,0,-dz)
            && same(a.miterDir,dz,0,-dx) && same(b.miterDir,0,0,-1) && same(c.miterDir,-dz,0,-dx);
        const double offsets[] = {-1.0, -std::sqrt(29.0)/5.0, -1.0};
        for (std::size_t i=0; i<3u; ++i) {
            const auto& vertex = mline->vertlist[i];
            if (vertex.segParms.size() != lineCount || vertex.areaFillParms.size() != lineCount
                || vertex.segParms[0].size() != 2u || vertex.segParms[1].size() != 2u) {
                valid = false;
                continue;
            }
            valid = valid && near(vertex.segParms[0][0],0) && near(vertex.segParms[0][1],0)
                && near(vertex.segParms[1][0],offsets[i]) && near(vertex.segParms[1][1],0)
                && vertex.areaFillParms[0].empty() && vertex.areaFillParms[1].empty();
            for (std::size_t j=2u; j<lineCount; ++j)
                valid = valid && vertex.segParms[j].size()==2u
                    && near(vertex.segParms[j][0],0) && near(vertex.segParms[j][1],0)
                    && vertex.areaFillParms[j].empty();
        }
    }
    void addMLineStyle(const DRW_MLineStyle& style) override {
        valid=valid && !awaitingMline;
        ++styles;
        valid = valid && style.handle == 0x41u && style.parentHandle == 0x44u
            && style.name == "Standard" && checkOffsets(style);
    }
    void addLine(const DRW_Line& line) override {
        valid=valid && !awaitingMline;
        ++lines;
        valid = valid && line.handle == 0x43u && same(line.basePoint,30,0,0)
            && same(line.secPoint,40,0,0);
    }
    bool complete() const { return valid && !awaitingMline && mlines == 1u && styles == 1u && lines == 1u
            && wantsQueries == 1u && previews == (previewEnabled ? 1u : 0u)
            && rawStyles == 1u && styleFrames == 1u; }
    bool empty() const { return mlines == 0u && styles == 0u && lines == 0u; }
};
class LiveTargetSink final : public Sink {
public:
    explicit LiveTargetSink(dwgRW& reader) : Sink(2u,false,true), reader(reader) {}
    void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,
                              const DRW_MLineStyle* value) override {
        Sink::previewDwgMLineStyle(entity,handle,value);
        const auto original=DwgReadObservationTestAccess::preview(reader);
        valid=valid && value && original && value==original.get();
        for (bool reseal:{false,true}) {
            DwgReadObservationTestAccess::FrameCopy saved;
            const bool changed=DwgReadObservationTestAccess::alterLtype(reader,reseal,saved);
            const auto rejected=changed ? DwgReadObservationTestAccess::preview(reader) : nullptr;
            const bool restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
            const auto hit=restored ? DwgReadObservationTestAccess::preview(reader) : nullptr;
            if (!changed || rejected || !restored || hit!=original)
                std::cerr << "target mutation reseal=" << reseal << " changed=" << changed
                          << " rejected=" << !rejected << " restored=" << restored
                          << " hit=" << (hit==original) << '\n';
            valid=valid && changed && !rejected && restored && hit==original;
        }
        for (unsigned variant=0;variant<4u;++variant) {
            DwgReadObservationTestAccess::FrameCopy saved;
            const bool changed=DwgReadObservationTestAccess::alterStyle(reader,variant,saved);
            const auto rejected=changed ? DwgReadObservationTestAccess::preview(reader) : nullptr;
            const bool restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
            const auto hit=restored ? DwgReadObservationTestAccess::preview(reader) : nullptr;
            if (!changed || rejected || !restored || hit!=original)
                std::cerr << "style mutation variant=" << variant << " changed=" << changed
                          << " rejected=" << !rejected << " restored=" << restored
                          << " hit=" << (hit==original) << '\n';
            valid=valid && changed && !rejected && restored && hit==original;
        }
        const auto prior=DwgReadObservationTestAccess::ltypeChecks(reader);
        const bool seeded=DwgReadObservationTestAccess::setLtypeChecks(reader,1024u);
        const auto quota=seeded ? DwgReadObservationTestAccess::preview(reader) : nullptr;
        const bool restored=DwgReadObservationTestAccess::setLtypeChecks(reader,prior);
        const auto hit=restored ? DwgReadObservationTestAccess::preview(reader) : nullptr;
        valid=valid && seeded && !quota && restored && hit==original;
    }
    dwgRW& reader;
};
// The optional preview query is a real adapter call before the selected
// MLINE preview is probed. Mutate only the decoded target frame at that point;
// the external producer file is never modified. Restore before continuing.
class PrePreviewTargetSink final : public Sink {
public:
    explicit PrePreviewTargetSink(dwgRW& reader) : Sink(2u,false,true), reader(reader) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        if (!attempted) {
            attempted=true;
            try { injected=DwgReadObservationTestAccess::alterLtype(reader,true,saved); }
            catch (...) { injected=false; }
        }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t style,
                              const DRW_MLineStyle* value) override {
        ++previews;
        valid=valid && !awaitingMline;
        awaitingMline=true;
        unavailable=entity==0x42u && style==0x41u && value==nullptr;
        restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
    }
    void addMLine(const DRW_MLine* value) override {
        ordered=previews==1u && unavailable && restored;
        Sink::addMLine(value);
    }
    dwgRW& reader;
    mutable bool attempted{false},injected{false};
    mutable DwgReadObservationTestAccess::FrameCopy saved;
    bool unavailable{false},restored{false},ordered{false};
};
// Seed only the test counter at the first real opt-in query. Each probe and
// each preview/MLINE below is delivered by the normal production read path.
class LtypeBoundarySink final : public Sink {
public:
    LtypeBoundarySink(dwgRW& reader,std::size_t seed,bool expectAvailable,std::size_t count=2u)
        : Sink(count,false,true), reader(reader), seed(seed), expectAvailable(expectAvailable) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        if (!seeded) {
            seeded=true;
            try { seedOk=DwgReadObservationTestAccess::setLtypeChecks(reader,seed); }
            catch (...) { seedOk=false; }
        }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,
                              const DRW_MLineStyle* value) override {
        if (expectAvailable) Sink::previewDwgMLineStyle(entity,handle,value);
        else {
            ++previews;
            valid=valid && !awaitingMline && entity==0x42u && handle==0x41u && !value;
            awaitingMline=true;
        }
        valid=valid && seedOk && (value!=nullptr)==expectAvailable
            && DwgReadObservationTestAccess::ltypeChecks(reader)==1024u;
        if (expectAvailable) {
            // Same-read follow-up at 1024 must return unavailable. The next
            // public null event is checked with a separate seeded read below.
            const auto blocked=DwgReadObservationTestAccess::preview(reader,static_cast<std::uint8_t>(lineCount));
            valid=valid && !blocked && DwgReadObservationTestAccess::ltypeChecks(reader)==1024u;
        }
    }
    dwgRW& reader;
    std::size_t seed;
    bool expectAvailable;
    mutable bool seeded{false},seedOk{false};
};
// Distinct-target controls mutate decoded buffers only; the ODA file is
// reopened unchanged for every corrected same-reader retry.
class DistinctLiveSink final : public Sink {
public:
    explicit DistinctLiveSink(dwgRW& reader) : Sink(2u,false,true,true), reader(reader) {}
    void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,
                              const DRW_MLineStyle* value) override {
        Sink::previewDwgMLineStyle(entity,handle,value);
        const auto original=DwgReadObservationTestAccess::preview(reader);
        valid=valid && value && original && value==original.get();
        for (const auto target : {0x20u,0x47u}) for (bool reseal : {false,true}) {
            DwgReadObservationTestAccess::FrameCopy saved;
            const bool changed=DwgReadObservationTestAccess::alterLtype(reader,reseal,saved,target,0x51u);
            const auto rejected=changed ? DwgReadObservationTestAccess::preview(reader) : nullptr;
            const bool restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
            const auto hit=restored ? DwgReadObservationTestAccess::preview(reader) : nullptr;
            valid=valid && changed && !rejected && restored && hit==original;
        }
    }
    dwgRW& reader;
};
class DistinctPrePreviewSink final : public Sink {
public:
    DistinctPrePreviewSink(dwgRW& reader,std::uint32_t target,bool reseal)
        : Sink(2u,false,true,true),reader(reader),target(target),reseal(reseal) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        if (!attempted) {
            attempted=true;
            try { injected=DwgReadObservationTestAccess::alterLtype(reader,reseal,saved,target,0x51u); }
            catch (...) { injected=false; }
        }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,
                              const DRW_MLineStyle* value) override {
        ++previews; valid=valid && !awaitingMline;
        awaitingMline=true;
        unavailable=entity==0x42u && handle==0x41u && value==nullptr;
        restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
    }
    void addMLine(const DRW_MLine* value) override {
        ordered=previews==1u && unavailable && restored;
        Sink::addMLine(value);
    }
    dwgRW& reader;std::uint32_t target;bool reseal;
    mutable bool attempted{false},injected{false};
    mutable DwgReadObservationTestAccess::FrameCopy saved;
    bool unavailable{false},restored{false},ordered{false};
};
class DistinctStyleFailureSink final : public Sink {
public:
    DistinctStyleFailureSink(dwgRW& reader,unsigned variant)
        : Sink(2u,false,true,true),reader(reader),variant(variant) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        if (!attempted) {
            attempted=true;
            try { injected=DwgReadObservationTestAccess::alterDistinctStyle(reader,variant,saved); }
            catch (...) { injected=false; }
        }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,
                              const DRW_MLineStyle* value) override {
        ++previews;valid=valid && !awaitingMline;awaitingMline=true;
        unavailable=entity==0x42u && handle==0x41u && value==nullptr;
        restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
    }
    void addMLine(const DRW_MLine* value) override {
        ordered=previews==1u && unavailable && restored;Sink::addMLine(value);
    }
    dwgRW& reader;unsigned variant;
    mutable bool attempted{false},injected{false};
    mutable DwgReadObservationTestAccess::FrameCopy saved;
    bool unavailable{false},restored{false},ordered{false};
};
class SimulatedAdmissionSink final : public Sink {
public:
    SimulatedAdmissionSink(dwgRW& reader,unsigned variant)
        : Sink(2u,false,true,true),reader(reader),variant(variant) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        if (!attempted) {
            attempted=true;
            try {
                injected=variant<3u
                    ? DwgReadObservationTestAccess::alterAdmittedControl(reader,variant,saved)
                    : DwgReadObservationTestAccess::alterAdmittedOwner(reader,variant==3u?0x20u:0x47u,saved);
            } catch (...) { injected=false; }
        }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,
                              const DRW_MLineStyle* value) override {
        ++previews;valid=valid && !awaitingMline;awaitingMline=true;
        unavailable=entity==0x42u && handle==0x41u && value==nullptr;
        restored=DwgReadObservationTestAccess::restoreAdmission(reader,saved);
    }
    void addMLine(const DRW_MLine* value) override {
        ordered=previews==1u && unavailable && restored;Sink::addMLine(value);
    }
    dwgRW& reader;unsigned variant;
    mutable bool attempted{false},injected{false};
    mutable DwgReadObservationTestAccess::AdmissionCopy saved;
    bool unavailable{false},restored{false},ordered{false};
};
class DistinctBudgetSink final : public Sink {
public:
    DistinctBudgetSink(dwgRW& reader,std::size_t seed,bool available)
        : Sink(2u,false,true,true),reader(reader),seed(seed),available(available) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        if (!seeded) {
            seeded=true;
            try { seedOk=DwgReadObservationTestAccess::setLtypeChecks(reader,seed); }
            catch (...) { seedOk=false; }
        }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,
                              const DRW_MLineStyle* value) override {
        if (available) Sink::previewDwgMLineStyle(entity,handle,value);
        else {
            ++previews;valid=valid && !awaitingMline && entity==0x42u && handle==0x41u && !value;
            awaitingMline=true;
        }
        valid=valid && seedOk && (value!=nullptr)==available
            && DwgReadObservationTestAccess::ltypeChecks(reader)==1024u;
        if (available) valid=valid && !DwgReadObservationTestAccess::preview(reader);
    }
    dwgRW& reader;std::size_t seed;bool available;
    mutable bool seeded{false},seedOk{false};
};
// Five-element mutations operate on decoded bytes, not the producer file.
class FiveStyleFailureSink final : public Sink {
public:
 FiveStyleFailureSink(dwgRW& r,unsigned s,unsigned v):Sink(5u,false,true),reader(r),slot(s),variant(v) {}
 bool wantsDwgMLineStylePreview() const noexcept override {
  ++wantsQueries;if(!attempted){attempted=true;try{injected=DwgReadObservationTestAccess::alterFiveStyle(reader,slot,variant,saved);}catch(...){injected=false;}}
  return true;
 }
 void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,const DRW_MLineStyle* value) override {
  ++previews;valid=valid && !awaitingMline;awaitingMline=true;unavailable=entity==0x42u && handle==0x41u && !value;
  restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
 }
 void addMLine(const DRW_MLine* value) override {ordered=previews==1u && unavailable && restored;Sink::addMLine(value);}
 dwgRW& reader;unsigned slot,variant;mutable bool attempted=false,injected=false;
 mutable DwgReadObservationTestAccess::FrameCopy saved;bool unavailable=false,restored=false,ordered=false;
};
class FiveAdmissionSink final : public Sink {
public:
 FiveAdmissionSink(dwgRW& r,unsigned v):Sink(5u,false,true),reader(r),variant(v) {}
 bool wantsDwgMLineStylePreview() const noexcept override {
  ++wantsQueries;if(!attempted){attempted=true;try{injected=variant<3u?DwgReadObservationTestAccess::alterFiveControl(reader,variant,saved):DwgReadObservationTestAccess::alterAdmittedOwner(reader,0x20u,saved,0x46u);}catch(...){injected=false;}}
  return true;
 }
 void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,const DRW_MLineStyle* value) override {
  ++previews;valid=valid && !awaitingMline;awaitingMline=true;unavailable=entity==0x42u && handle==0x41u && !value;
  restored=DwgReadObservationTestAccess::restoreAdmission(reader,saved);
 }
 void addMLine(const DRW_MLine* value) override {ordered=previews==1u && unavailable && restored;Sink::addMLine(value);}
 dwgRW& reader;unsigned variant;mutable bool attempted=false,injected=false;
 mutable DwgReadObservationTestAccess::AdmissionCopy saved;bool unavailable=false,restored=false,ordered=false;
};
class FiveTargetSink final : public Sink {
public:
 FiveTargetSink(dwgRW& r,bool mutateBefore,bool reseal):Sink(5u,false,true),reader(r),before(mutateBefore),reseal(reseal) {}
 bool wantsDwgMLineStylePreview() const noexcept override {
  ++wantsQueries;if(before && !attempted){attempted=true;try{injected=DwgReadObservationTestAccess::alterLtype(reader,reseal,saved);}catch(...){injected=false;}}
  return true;
 }
 void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,const DRW_MLineStyle* value) override {
  if(before){++previews;valid=valid && !awaitingMline;awaitingMline=true;unavailable=entity==0x42u && handle==0x41u && !value;restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);return;}
  Sink::previewDwgMLineStyle(entity,handle,value);
  const auto original=DwgReadObservationTestAccess::preview(reader,5u);
  const bool changed=DwgReadObservationTestAccess::alterLtype(reader,reseal,saved);
  const auto rejected=changed?DwgReadObservationTestAccess::preview(reader,5u):nullptr;
  restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);
  const auto hit=restored?DwgReadObservationTestAccess::preview(reader,5u):nullptr;
  valid=valid && value && original && original.get()==value && changed && !rejected && restored && hit==original;
 }
 void addMLine(const DRW_MLine* value) override {if(before)ordered=previews==1u && unavailable && restored;Sink::addMLine(value);}
 dwgRW& reader;bool before,reseal;mutable bool attempted=false,injected=false;
 mutable DwgReadObservationTestAccess::FrameCopy saved;bool unavailable=false,restored=false,ordered=false;
};
class FiveControlCrcSink final : public Sink {
public:
 FiveControlCrcSink(dwgRW& r,bool before):Sink(5u,false,true),reader(r),before(before) {}
 bool wantsDwgMLineStylePreview() const noexcept override {
  ++wantsQueries;if(before && !attempted){attempted=true;try{injected=DwgReadObservationTestAccess::corruptFiveControl(reader,saved);}catch(...){injected=false;}}return true;
 }
 void previewDwgMLineStyle(std::uint32_t entity,std::uint32_t handle,const DRW_MLineStyle* value) override {
  if(before){++previews;valid=valid && !awaitingMline;awaitingMline=true;unavailable=entity==0x42u && handle==0x41u && !value;restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);return;}
  Sink::previewDwgMLineStyle(entity,handle,value);const auto original=DwgReadObservationTestAccess::preview(reader,5u);
  const bool changed=DwgReadObservationTestAccess::corruptFiveControl(reader,saved);
  const auto rejected=changed?DwgReadObservationTestAccess::preview(reader,5u):nullptr;
  restored=DwgReadObservationTestAccess::restoreLtype(reader,saved);const auto hit=restored?DwgReadObservationTestAccess::preview(reader,5u):nullptr;
  valid=valid && value && original && original.get()==value && changed && !rejected && restored && hit==original;
 }
 void addMLine(const DRW_MLine* value) override {if(before)ordered=previews==1u && unavailable && restored;Sink::addMLine(value);}
 dwgRW& reader;bool before;mutable bool attempted=false,injected=false;
 mutable DwgReadObservationTestAccess::FrameCopy saved;bool unavailable=false,restored=false,ordered=false;
};
class CorruptedSink final : public Sink {
public:
    CorruptedSink(dwgRW& reader, DRW::Version version,std::size_t count=2u)
        : Sink(count,false,version==DRW::AC1032), reader(reader), version(version) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++wantsQueries;
        if (!attempted) {
            attempted=true;
            try { injected=DwgReadObservationTestAccess::flipStyleCrc(reader,version); }
            catch (...) { injected=false; }
        }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t style,
                              const DRW_MLineStyle* value) override {
        ++previews;
        valid=valid && !awaitingMline;
        awaitingMline=true;
        unavailable=entity==0x42u && style==0x41u && value==nullptr;
    }
    dwgRW& reader;
    DRW::Version version;
    mutable bool attempted{false},injected{false};
    bool unavailable{false};
};
}
int main(int argc, char** argv) {
    if (argc != 3 && argc != 4 && argc != 5 && argc != 6) return 2;
    const bool five=(argc==4 || argc==6) && std::string(argv[3])=="five";
    const bool named=argc==4 && std::string(argv[3])=="named";
    const bool maximum=argc==4 && (std::string(argv[3])=="max" || named);
    const bool distinct=(argc==4 || argc==6) && std::string(argv[3])=="distinct";
    const bool dumpObjects=(argc==5 && std::string(argv[3])=="--objects")
        || (argc==6 && (distinct || five) && std::string(argv[4])=="--objects");
    if ((argc==4 && !five && !maximum && !distinct) || ((argc==5 || argc==6) && !dumpObjects)) return 2;
    const std::string expected = argv[2];
    if ((five && expected!="AC1024" && expected!="AC1032")
        || (maximum && expected!="AC1024") || (distinct && expected!="AC1032")) return 2;
    const std::size_t lineCount=maximum ? 255u : five ? 5u : 2u;
    const DRW::Version version = expected == "AC1018" ? DRW::AC1018
        : expected == "AC1021" ? DRW::AC1021
        : expected == "AC1024" ? DRW::AC1024
        : expected == "AC1027" ? DRW::AC1027
        : expected == "AC1032" ? DRW::AC1032 : DRW::UNKNOWNV;
    if (version == DRW::UNKNOWNV || (dumpObjects && version!=DRW::AC1027 && version!=DRW::AC1032)) return 2;
    std::ifstream input(argv[1],std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.size() < 6u || std::string(bytes.begin(), bytes.begin()+6) != expected) return 2;
    std::uint32_t styleOffset=0u;
    for (bool extrusion : {false, true}) {
        const bool version2018=version==DRW::AC1032;
        dwgR reader(argv[1]); Sink rejected(lineCount,named,version2018,distinct), thrown(lineCount,named,version2018,distinct),
            accepted(lineCount,named,version2018,distinct), disabled(lineCount,named,version2018,distinct); ClassicSink classic;
        if (reader.readBuffer(bytes.data(),6u,&rejected,extrusion) || !rejected.empty()) {
            std::cerr << "Truncated input was accepted or published selected callbacks\n";
            return 1;
        }
        thrown.throwPreview=true;
        if (reader.read(&thrown,extrusion) || thrown.wantsQueries!=1u || thrown.previews!=1u || thrown.mlines!=0u) {
            std::cerr << "Throwing preview was not refused before MLINE\n";
            return 1;
        }
        if (!reader.read(&classic,extrusion) || !classic.complete()) {
            std::cerr << "Classic adapter changed ordinary callbacks\n";
            return 1;
        }
        disabled.previewEnabled=false;
        if (!reader.read(&disabled,extrusion) || !disabled.complete()) {
            std::cerr << "Opt-out changed ordinary callbacks\n";
            return 1;
        }
        if (!reader.read(&accepted,extrusion) || reader.getError() != DRW::BAD_NONE
            || reader.getVersion() != version || !accepted.complete()) {
            std::cerr << "Tilted MLINE callback mismatch: version=" << expected
                      << " extrusion=" << extrusion << " error=" << reader.getError() << '\n';
            return 1;
        }
        if (styleOffset && styleOffset!=accepted.styleOffset) return 1;
        styleOffset=accepted.styleOffset;
        if (version==DRW::AC1032 && !distinct && !five) {
            dwgRW targetReader(argv[1]); LiveTargetSink target(targetReader);
            if (!targetReader.read(&target,extrusion) || !target.complete()) {
                std::cerr << "Producer LTYPE live revalidation mismatch\n"; return 1;
            }
            Sink retry(2u,false,true);
            if (!targetReader.read(&retry,extrusion) || !retry.complete()) {
                std::cerr << "Producer LTYPE same-reader retry mismatch\n"; return 1;
            }
            // Boundary values are deliberately seeded; this fixture has one
            // MLINE. Both outcomes use the real public callback path on the
            // same reader, then an unseeded third read proves budget reset.
            dwgRW boundaryReader(argv[1]); LtypeBoundarySink last(boundaryReader,1023u,true);
            if (!boundaryReader.read(&last,extrusion) || !last.complete()) {
                std::cerr << "Producer last LTYPE budget check mismatch\n"; return 1;
            }
            LtypeBoundarySink exhausted(boundaryReader,1024u,false);
            if (!boundaryReader.read(&exhausted,extrusion) || !exhausted.complete()) {
                std::cerr << "Producer exhausted LTYPE budget event mismatch\n"; return 1;
            }
            Sink reset(2u,false,true);
            if (!boundaryReader.read(&reset,extrusion) || !reset.complete()) {
                std::cerr << "Producer LTYPE budget same-reader reset mismatch\n"; return 1;
            }
            dwgRW changedReader(argv[1]); PrePreviewTargetSink changed(changedReader);
            const bool read=changedReader.read(&changed,extrusion);
            if (!read || !changed.injected || !changed.restored || !changed.unavailable || !changed.ordered
                || !changed.valid || changed.wantsQueries!=1u || changed.previews!=1u || changed.mlines!=1u
                || changed.styles!=1u || changed.rawStyles!=1u || changed.styleFrames!=1u) {
                std::cerr << "Producer pre-preview changed LTYPE refusal mismatch\n"; return 1;
            }
            Sink changedRetry(2u,false,true);
            if (!changedReader.read(&changedRetry,extrusion) || !changedRetry.complete()) {
                std::cerr << "Producer changed LTYPE corrected retry mismatch\n"; return 1;
            }
        }
        if (version==DRW::AC1032 && five) {
            for(bool reseal:{false,true})for(bool before:{false,true}) {
                dwgRW targetReader(argv[1]);FiveTargetSink target(targetReader,before,reseal);
                if (!targetReader.read(&target,extrusion) || !target.complete() || !target.restored
                    || (before && (!target.injected || !target.unavailable || !target.ordered))) {
                    std::cerr << "Five target failure before=" << before << " reseal=" << reseal << '\n';return 1;
                }
                Sink retry(5u,false,true);if(!targetReader.read(&retry,extrusion) || !retry.complete())return 1;
            }
            for(bool before:{false,true}) {
                dwgRW crcReader(argv[1]);FiveControlCrcSink crc(crcReader,before);
                if(!crcReader.read(&crc,extrusion) || !crc.complete() || !crc.restored
                   || (before && (!crc.injected || !crc.unavailable || !crc.ordered))) return 1;
                Sink retry(5u,false,true);if(!crcReader.read(&retry,extrusion) || !retry.complete())return 1;
            }
            for(unsigned slot=0u;slot<5u;++slot)for(unsigned variant=0u;variant<6u;++variant) {
                dwgRW styleReader(argv[1]);FiveStyleFailureSink damaged(styleReader,slot,variant);
                if(!styleReader.read(&damaged,extrusion) || !damaged.injected || !damaged.restored
                    || !damaged.unavailable || !damaged.ordered || !damaged.complete()) {
                    std::cerr << "Five style failure slot=" << slot << " variant=" << variant << '\n';return 1;
                }
                Sink retry(5u,false,true);if(!styleReader.read(&retry,extrusion) || !retry.complete())return 1;
            }
            for(unsigned variant=0u;variant<4u;++variant) {
                dwgRW admissionReader(argv[1]);FiveAdmissionSink changed(admissionReader,variant);
                if(!admissionReader.read(&changed,extrusion) || !changed.injected || !changed.restored
                    || !changed.unavailable || !changed.ordered || !changed.complete()) {
                    std::cerr << "Five admission failure variant=" << variant << '\n';return 1;
                }
                Sink retry(5u,false,true);if(!admissionReader.read(&retry,extrusion) || !retry.complete())return 1;
            }
            dwgRW boundaryReader(argv[1]);
            for(const auto seed:{1023u,1024u}) {
                LtypeBoundarySink boundary(boundaryReader,seed,seed==1023u,5u);
                if(!boundaryReader.read(&boundary,extrusion) || !boundary.complete())return 1;
                Sink reset(5u,false,true);if(!boundaryReader.read(&reset,extrusion) || !reset.complete())return 1;
            }
        }
        if (version==DRW::AC1032 && distinct) {
            dwgRW targetReader(argv[1]); DistinctLiveSink live(targetReader);
            if (!targetReader.read(&live,extrusion) || !live.complete()) return 1;
            for (const auto target : {0x20u,0x47u}) for (bool reseal : {false,true}) {
                dwgRW changedReader(argv[1]); DistinctPrePreviewSink changed(changedReader,target,reseal);
                if (!changedReader.read(&changed,extrusion) || !changed.injected || !changed.restored
                    || !changed.unavailable || !changed.ordered || !changed.complete()) return 1;
                Sink retry(2u,false,true,true);
                if (!changedReader.read(&retry,extrusion) || !retry.complete()) return 1;
            }
            for (unsigned variant=0u;variant<8u;++variant) {
                dwgRW styleReader(argv[1]); DistinctStyleFailureSink damaged(styleReader,variant);
                if (!styleReader.read(&damaged,extrusion) || !damaged.injected || !damaged.restored
                    || !damaged.unavailable || !damaged.ordered || !damaged.complete()) {
                    std::cerr << "Distinct style variant " << variant << " failed\n";return 1;
                }
                Sink retry(2u,false,true,true);
                if (!styleReader.read(&retry,extrusion) || !retry.complete()) return 1;
            }
            // Simulated pre-admission owner/control mutations are injected
            // after TABLES capture but before the public preview. The test
            // synchronizes the captured evidence to the mutant, then restores
            // the bytes/evidence and retries the actual reader with its ODA file.
            for (unsigned variant=0u;variant<5u;++variant) {
                dwgRW injectedReader(argv[1]);SimulatedAdmissionSink injected(injectedReader,variant);
                if (!injectedReader.read(&injected,extrusion) || !injected.injected || !injected.restored
                    || !injected.unavailable || !injected.ordered || !injected.complete()) {
                    std::cerr << "Simulated admission variant " << variant << " failed\n";return 1;
                }
                Sink retry(2u,false,true,true);
                if (!injectedReader.read(&retry,extrusion) || !retry.complete()) return 1;
            }
            dwgRW budgetReader(argv[1]);
            for (const auto seed : {1022u,1023u,1024u}) {
                DistinctBudgetSink limited(budgetReader,seed,seed==1022u);
                if (!budgetReader.read(&limited,extrusion) || !limited.complete()) return 1;
                Sink reset(2u,false,true,true);
                if (!budgetReader.read(&reset,extrusion) || !reset.complete()) return 1;
            }
        }
        if (version==DRW::AC1027 || version==DRW::AC1032) {
            dwgRW sameReader(argv[1]); CorruptedSink damaged(sameReader,version,lineCount);
            const bool read=sameReader.read(&damaged,extrusion);
            if (read || !damaged.injected || damaged.wantsQueries!=1u || damaged.previews!=1u || !damaged.unavailable
                || damaged.mlines!=1u) {
                std::cerr << "Producer decoded-style CRC refusal mismatch\n"; return 1;
            }
            Sink corrected(lineCount,false,version2018,distinct);
            if (!sameReader.read(&corrected,extrusion) || !corrected.complete()) {
                std::cerr << "Producer same-reader CRC retry mismatch\n"; return 1;
            }
        }
    }
    if (dumpObjects) {
        std::vector<std::uint8_t> copy=bytes, objects;
        dwgRW owner(argv[1]); (void)owner.getPreview();
        if (version==DRW::AC1027) {
            R2013Objects decoder(copy,&owner);
            if (!decoder.decode(objects)) return 1;
        } else {
            R2018Objects decoder(copy,&owner);
            if (!decoder.decode(objects)) return 1;
        }
        std::ofstream out(argv[(distinct || five) ? 5 : 4],std::ios::binary | std::ios::out);
        out.write(reinterpret_cast<const char*>(objects.data()),static_cast<std::streamsize>(objects.size()));
        if (!out) return 1;
    }
    if (version==DRW::AC1021) {
        std::vector<std::uint8_t> fileBytes=bytes, objects;
        R2007Objects decoder(fileBytes);
        if (!styleOffset || !decoder.decode(objects) || !independentStyleCrc(objects,styleOffset)) {
            std::cerr << "AC1021 producer style frame CRC mismatch\n";
            return 1;
        }
    }
    std::cout << expected << ": tilted MLINE, style, following LINE and same-reader retry passed\n";
}

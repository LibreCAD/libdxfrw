// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <memory>
#include "drw_entities.h"
#include "intern/dwgbuffer.h"
#include "intern/dwgbufferw.h"

namespace {
template<class Probe> bool checkHatchBoundary(DRW::Version version) {
    Probe h;
    auto loop=std::make_shared<DRW_HatchLoop>(1);
    auto line=std::make_shared<DRW_Line>(); line->basePoint={0.,1.,0.}; line->secPoint={2.,3.,0.};
    auto arc=std::make_shared<DRW_Arc>(); arc->basePoint={4.,5.,0.}; arc->radious=2.; arc->staangle=.25; arc->endangle=1.5; arc->isccw=1;
    auto ellipse=std::make_shared<DRW_Ellipse>(); ellipse->basePoint={6.,7.,0.}; ellipse->secPoint={4.,0.,0.}; ellipse->ratio=.5; ellipse->staparam=.25; ellipse->endparam=1.5; ellipse->isccw=1;
    auto spline=std::make_shared<DRW_Spline>(); spline->degree=2; spline->knotslist={0.,0.,0.,1.,1.,1.};
    spline->controllist={std::make_shared<DRW_Coord>(0.,0.,0.),std::make_shared<DRW_Coord>(1.,2.,0.),std::make_shared<DRW_Coord>(3.,0.,0.)};
    loop->objlist={line,arc,ellipse,spline}; loop->m_boundaryHandles={0x51u,0x52u}; loop->update(); h.appendLoop(loop);
    dwgBufferW out;
    if (!h.encodeDwgBoundaryData(version,&out,true)) return false;
    out.putRawLong32(0xA1B2C3D4u);
    dwgBuffer in(out.data().data(),out.data().size());
    if (in.getBitLong()!=1 || in.getBitLong()!=1 || in.getBitLong()!=4) return false;
    if (in.getRawChar8()!=1u || in.getRawDouble()!=0. || in.getRawDouble()!=1.
        || in.getRawDouble()!=2. || in.getRawDouble()!=3.) return false;
    if (in.getRawChar8()!=2u || in.getRawDouble()!=4. || in.getRawDouble()!=5.
        || in.getBitDouble()!=2. || in.getBitDouble()!=.25 || in.getBitDouble()!=1.5 || in.getBit()!=1u) return false;
    if (in.getRawChar8()!=3u || in.getRawDouble()!=6. || in.getRawDouble()!=7.
        || in.getRawDouble()!=4. || in.getRawDouble()!=0. || in.getBitDouble()!=.5
        || in.getBitDouble()!=.25 || in.getBitDouble()!=1.5 || in.getBit()!=1u) return false;
    if (in.getRawChar8()!=4u || in.getBitLong()!=2 || in.getBit()!=0u || in.getBit()!=0u
        || in.getBitLong()!=6 || in.getBitLong()!=3) return false;
    for (double expected : {0.,0.,0.,1.,1.,1.}) if (in.getBitDouble()!=expected) return false;
    for (double expected : {0.,0.,1.,2.,3.,0.}) if (in.getRawDouble()!=expected) return false;
    if (version > DRW::AC1021) {
        if (in.getBitLong()!=0) return false;
        for (int i=0; i<4; ++i) if (in.getRawDouble()!=0.) return false;
    }
    return in.getBitLong()==2 && in.getRawLong32()==0xA1B2C3D4u && in.isGood();
}
} // namespace

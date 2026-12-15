/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "dynamic_block_decode.h"
#include "libdxfrw_detail.h"
#include "intern/dxfreader.h"
#include "intern/drw_dbg.h"

using namespace drw_detail::dynamic_block;

bool dxfRW::processDynamicBlockObject() {
    DRW_DBG("dxfRW::processDynamicBlockObject");
    int code;
    DRW_DynamicBlockObject data;
    try {
        DxfReadRetainedLeaseCheckpoint nameCheckpoint(
            data.m_dxfRetainedStringLease);
        if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                                reader->retainedByteBudget(),
                                nextentity.size()))
            return setError(DRW::BAD_CODE_PARSED);
        data.m_recordName = nextentity;
        data.m_kind = DRW_DynamicBlockObject::classify(data.m_recordName);
        nameCheckpoint.commit();
    } catch (...) {
        return setError(DRW::BAD_CODE_PARSED);
    }
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    int applicationDepth = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || boundary == DxfEntityBoundary::EndBlock) {
                return setError(DRW::BAD_READ_OBJECTS);
            }
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            data.handle = raw.handle;
            data.parentHandle = raw.parentHandle;
            if (data.m_kind == DRW_DynamicBlockObject::Kind::PurgePreventer
                && data.m_recordName
                    == "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION") {
                if (!decodePurge(data, raw, reader.get()))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::EvalExprOnly
                       && data.m_recordName
                           == "ACDB_DYNAMICBLOCKPROXYNODE"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeEval(data, raw, reader.get()))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                       && data.m_recordName
                           == "BLOCKPARAMDEPENDENCYBODY"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeDependency(data, raw, reader.get()))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::BasePointParameter
                       && data.m_recordName == "BLOCKBASEPOINTPARAMETER"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeBasePoint(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (reader->getSourceVersion() == DRW::AC1024
                       && (data.m_kind
                               == DRW_DynamicBlockObject::Kind::FlipParameter
                           || data.m_kind
                               == DRW_DynamicBlockObject::Kind::LinearParameter
                           || data.m_kind
                               == DRW_DynamicBlockObject::Kind::HorizontalConstraintParameter
                           || data.m_kind
                               == DRW_DynamicBlockObject::Kind::VerticalConstraintParameter)) {
                if (!decodeTwoPoint(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::AlignmentParameter
                       && data.m_recordName == "BLOCKALIGNMENTPARAMETER"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeAlignment(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if ((data.m_kind
                            == DRW_DynamicBlockObject::Kind::MoveAction
                        || data.m_kind
                            == DRW_DynamicBlockObject::Kind::ScaleAction
                        || data.m_kind
                            == DRW_DynamicBlockObject::Kind::StretchAction)
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeLinearAction(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::FlipAction
                       && data.m_recordName == "BLOCKFLIPACTION"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeFlipAction(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::LookupAction
                       && data.m_recordName == "BLOCKLOOKUPACTION"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeLookupAction(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::GripLocationComponent
                       && data.m_recordName
                           == "BLOCKGRIPLOCATIONCOMPONENT"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeGripLocation(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::Grip
                       && data.m_recordName == "BLOCKVISIBILITYGRIP"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeVisibilityGrip(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::Grip
                       && reader->getSourceVersion() == DRW::AC1024
                       && (data.m_recordName == "BLOCKALIGNMENTGRIP"
                           || data.m_recordName == "BLOCKFLIPGRIP"
                           || data.m_recordName == "BLOCKLINEARGRIP")) {
                if (!decodeGrip(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            } else if (data.m_kind
                           == DRW_DynamicBlockObject::Kind::VisibilityParameter
                       && data.m_recordName == "BLOCKVISIBILITYPARAMETER"
                       && reader->getSourceVersion() == DRW::AC1024) {
                if (!decodeVisibilityParameter(data, raw, reader.get(), data.m_dxfRetainedStringLease))
                    return setError(DRW::BAD_CODE_PARSED);
            }
            iface->addDynamicBlockObject(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (!captureRawGroup(raw, code,
                             /*validateHandles=*/applicationDepth == 0 || code != 5,
                             /*selfHandle=*/applicationDepth == 0)
            || raw.groups.empty()
            || !updateRawDxfApplicationDepth(raw.groups.back(), applicationDepth))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}

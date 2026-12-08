/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef OPERATION_ERROR_MAPPING_H
#define OPERATION_ERROR_MAPPING_H

#include "../drw_base.h"

namespace drw_detail {

struct OperationErrorMapping {
    DRW::OperationPhase phase;
    DRW::OperationCause cause;
    const char* code;
    const char* message;
};

static inline OperationErrorMapping mapOperationError(DRW::error value) {
    switch (value) {
    case DRW::BAD_UNKNOWN:
        return {DRW::OperationPhase::Argument,
                DRW::OperationCause::InvalidArgument,
                "invalid-argument", "an operation argument is invalid"};
    case DRW::BAD_OPEN:
        return {DRW::OperationPhase::Open, DRW::OperationCause::OpenFailure,
                "open-failure", "the input or output path could not be opened"};
    case DRW::BAD_VERSION:
        return {DRW::OperationPhase::Validation,
                DRW::OperationCause::UnsupportedVersion,
                "unsupported-version", "the requested or detected version is unsupported"};
    case DRW::BAD_READ_METADATA:
        return {DRW::OperationPhase::Metadata, DRW::OperationCause::ReadFailure,
                "read-metadata", "DWG metadata could not be read"};
    case DRW::BAD_READ_FILE_HEADER:
        return {DRW::OperationPhase::FileHeader, DRW::OperationCause::ReadFailure,
                "read-file-header", "the DWG file header could not be read"};
    case DRW::BAD_READ_HEADER:
        return {DRW::OperationPhase::Header, DRW::OperationCause::ReadFailure,
                "read-header", "the drawing header could not be read"};
    case DRW::BAD_READ_HANDLES:
        return {DRW::OperationPhase::Handles, DRW::OperationCause::ReadFailure,
                "read-handles", "the DWG handle map could not be read"};
    case DRW::BAD_READ_CLASSES:
        return {DRW::OperationPhase::Classes, DRW::OperationCause::ReadFailure,
                "read-classes", "the DWG classes section could not be read"};
    case DRW::BAD_READ_TABLES:
        return {DRW::OperationPhase::Tables, DRW::OperationCause::ReadFailure,
                "read-tables", "the drawing tables could not be read"};
    case DRW::BAD_READ_BLOCKS:
        return {DRW::OperationPhase::Blocks, DRW::OperationCause::ReadFailure,
                "read-blocks", "the drawing blocks could not be read"};
    case DRW::BAD_READ_ENTITIES:
        return {DRW::OperationPhase::Entities, DRW::OperationCause::ReadFailure,
                "read-entities", "the drawing entities could not be read"};
    case DRW::BAD_READ_OBJECTS:
        return {DRW::OperationPhase::Objects, DRW::OperationCause::ReadFailure,
                "read-objects", "the drawing objects could not be read"};
    case DRW::BAD_READ_SECTION:
        return {DRW::OperationPhase::RawSection, DRW::OperationCause::ReadFailure,
                "read-section", "a drawing section could not be read"};
    case DRW::BAD_CODE_PARSED:
        return {DRW::OperationPhase::Internal, DRW::OperationCause::ReadFailure,
                "code-parsed", "a group-code parser rejected the input"};
    case DRW::BAD_NONE:
        break;
    }
    return {DRW::OperationPhase::Internal,
            DRW::OperationCause::InternalFailure,
            "internal-failure", "an internal operation failure occurred"};
}

} // namespace drw_detail

#endif // OPERATION_ERROR_MAPPING_H

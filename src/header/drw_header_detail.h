/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2022 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**  Copyright (C) 2026 LibreCAD (librecad.org)                                **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef DRW_HEADER_DETAIL_H
#define DRW_HEADER_DETAIL_H

#include <string_view>

namespace drw_detail {

inline constexpr const char* kDxfCustomPropertyTag = "$CUSTOMPROPERTYTAG";
inline constexpr const char* kDxfCustomPropertyValue = "$CUSTOMPROPERTY";
inline constexpr const char* kDxfRequiredVersions = "$REQUIREDVERSIONS";
inline constexpr const char* kDxfPlotStyleId = "$CEPSNID";

bool isCanonicalDxfHeaderVariable(std::string_view name);

} // namespace drw_detail

#endif

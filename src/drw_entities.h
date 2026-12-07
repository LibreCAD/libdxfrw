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

#ifndef DRW_ENTITIES_H
#define DRW_ENTITIES_H


#include <array>
#include <cstdint>
#include <list>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "drw_base.h"
#include "drw_objects.h"
#include "drw_acis.h"

// DRW_Hatch::angle and DRW_Hatch::PatternLine::angle are expressed in radians,
// matching the DWG representation and LibreCAD's adapter contract. DXF group
// codes 52/53 are converted between degrees on disk and radians in this API.
#ifndef DRW_HATCH_ANGLE_RADIANS
#define DRW_HATCH_ANGLE_RADIANS 1
#endif

class dxfReader;
class DxfReadRetainedLease;
class DxfReadRetainedReservation;
class dwgBuffer;
class dwgRW;
class DRW_Polyline;
class DRW_MText;
struct DRW_DwgAc1024PlanarSource;
namespace dxfAttdef { class Decoder; }
namespace dxfCompound { class Decoder; }
namespace dxfBlock { class Decoder; }
namespace dxfTable { class Decoder; }


#define LIBDXFRW_DRW_ENTITIES_ASSEMBLING 1
#include "drw_entities_part_1.h"
#include "drw_entities_part_2.h"
#include "drw_entities_part_3.h"

#undef LIBDXFRW_DRW_ENTITIES_ASSEMBLING
#endif

// EOF

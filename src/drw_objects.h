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

#ifndef DRW_OBJECTS_H
#define DRW_OBJECTS_H

#define LIBDXFRW_HAS_AC1015_PLOTSETTINGS_RAW_VERIFY 1
#define LIBDXFRW_HAS_AC1024_DICTIONARY_SOURCE_VERIFY 1
#define LIBDXFRW_HAS_AC1024_EMPTY_DICTIONARY_EXACT_VERIFY 1
#define LIBDXFRW_HAS_AC1024_LAYER_CONTROL_SOURCE 1
#define LIBDXFRW_HAS_AC1024_EMPTY_SORTENTS_SOURCE_VERIFY 1
#define LIBDXFRW_HAS_AC1024_EMPTY_XRECORD_SOURCE_VERIFY 1

// X11's object-like None macro must not alter public enum definitions.
// Save it locally; callers retain their exact macro after this header.
// Coverage reason enums provide NoReason as their macro-safe zero spelling.
#if defined(None)
# if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#  pragma push_macro("None")
#  undef None
#  define LIBDXFRW_DRW_OBJECTS_RESTORE_NONE
# else
#  error "libdxfrw requires push_macro/pop_macro support with a caller None macro"
# endif
#endif

#include "drw_base.h"
#include <array>
#include <cstddef>
#include <limits>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

class dxfReader;
class dxfWriter;
class DxfReadRetainedLease;
namespace DRW { namespace internal { class DxfBlockRecordDecoder; } }
namespace dxfField { class Decoder; }
namespace dxfLayout { class Decoder; }
namespace dxfViewUcs { class Decoder; }
namespace dxfRenderSettings { class Decoder; }
namespace dxfRendering { class Observation; }
class dwgBuffer;
class dwgRW;


#define LIBDXFRW_DRW_OBJECTS_ASSEMBLING 1
#include "drw_objects_part_1.h"
#include "drw_objects_part_2.h"
#include "drw_objects_part_2b.h"
#include "drw_objects_part_3.h"
#include "drw_objects_part_3b.h"
#include "drw_objects_part_4.h"

#undef LIBDXFRW_DRW_OBJECTS_ASSEMBLING
#ifdef LIBDXFRW_DRW_OBJECTS_RESTORE_NONE
# pragma pop_macro("None")
# undef LIBDXFRW_DRW_OBJECTS_RESTORE_NONE
#endif

#endif

// EOF

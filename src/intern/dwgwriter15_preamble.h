// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DWGWRITER15_PREAMBLE_H
#define LIBDXFRW_DWGWRITER15_PREAMBLE_H

#include "dwgwriter15.h"
#include "dwgtemplate.h"
#include "dxf_hex.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <map>
#include <new>
#include <type_traits>
#include <typeinfo>
#include <set>

#include "../drw_base.h"
#include "../drw_datastorage.h"
#include "../drw_entities.h"
#include "../drw_objects.h"
#include "drw_dbg.h"
#include "drw_reserve.h"
#include "dwgbuffer.h"
#include "dwgbufferw.h"
#include "dwg_header_time.h"
#include "dwg_appdata.h"
#include "dwg_default_material.h"
#include "dwg_fixed_handles.h"
#include "dwgobjectframe.h"
#include "dwgreader.h"
#include "dwgsafety.h"
#include "dwgutil.h"
#include "sabheader.h"

bool drwHasEncodableDwgVportAngles(const DRW_Vport& entity) noexcept;
bool drwHasEncodableDwgViewTwist(const DRW_View& entity) noexcept;

#include "dwgwriter15_detail.h"

#endif

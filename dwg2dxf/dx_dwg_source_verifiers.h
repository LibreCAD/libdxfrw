// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef LIBDXFRW_DX_DWG_SOURCE_VERIFIERS_H
#define LIBDXFRW_DX_DWG_SOURCE_VERIFIERS_H

#include "drw_entities.h"
#include "drw_objects.h"

namespace dxDwgSourceVerifiers {

bool matchesAc1024PlanarDwgSourceExact(
    const DRW_Line &line, const DRW_DwgAc1024PlanarSource &source,
    const DRW_DwgFramePublication &publication) noexcept;
bool matchesAc1024LayerControlFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept;
bool matchesAc1024LayerControlWithoutDictionaryFrame(
    const DRW_DwgAc1024LayerControlSource &source,
    const DRW_DwgFramePublication &publication) noexcept;

} // namespace dxDwgSourceVerifiers

#endif

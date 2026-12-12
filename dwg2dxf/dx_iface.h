/******************************************************************************
**  dwg2dxf - Program to convert dwg/dxf to dxf(ascii & binary)              **
**                                                                           **
**  Copyright (C) 2015 José F. Soriano, rallazz@gmail.com                    **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/

#ifndef DX_IFACE_H
#define DX_IFACE_H

#include "drw_interface.h"
#include "dx_dwg_source_verifiers.h"
#include "libdxfrw.h"
#include "dx_data.h"
#include "dx_ac1024_aerial_advmaterial_wire.h"
#include "dx_ac1024_aerial_material_wide_wire.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "dx_mline_source_dependency.h"
#include "intern/dxfcode.h"
#include "intern/dxfparserlimits.h"
#include "intern/drw_dbg.h"
#include "intern/dxfwholesource.h"
#include "intern/dwg_xrecord_verified_source.h"
#include "dwg_datatable_ac1018_candidate.h"
#include "intern/dwg_tablecontent.h"
#include "dwg_tablegeometry_ac1018_candidate.h"
#include "dwg_table_roundtrip_xrecord_ac1018_candidate.h"
#include "dwg_table_child_xrecord_ac1018_candidate.h"
#include "dwg_table_extension_dictionary_ac1018_candidate.h"
#include "dwg_table_entity_xdictionary_ac1018_candidate.h"
#include "dwg_tablestyle_ac1018_candidate.h"
#include "dwg_cellstylemap_ac1018_candidate.h"
#include "dwg_table_cache_membership_ac1018_candidate.h"
#include "dwg_tablestyle_extension_dictionary_ac1018_candidate.h"
#include "dwg_tablestyle_roundtrip_xrecord_ac1018_candidate.h"
namespace blockref_source_relation { struct Result; }

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <iostream>
#include <iosfwd>
#include <limits>
#include <optional>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

class DxIfaceExtensionGraphTestAccess;
class DxIfaceTableSourceTestAccess;
class DxIfaceDwgLtypeControlOutputTestAccess;

class dx_iface : public DRW_Interface, public DRW_DwgMLineStylePreviewHandler, public DRW_DxfClassSourceHandler, public DRW_DxfClassShapeHandler, public DRW_DwgHeaderMaterialSourceHandler, public DRW_DwgAc1024HeaderMaterialSourceHandler, public DRW_DwgAc1024LayerSourceHandler, public DRW_DwgAc1024LayerControlSourceHandler, public DRW_DwgAc1024AppIdSourceHandler, public DRW_DwgProxyGraphicsResourceOrderHandler, public DRW_UnmodeledDxfObjectHandler,
                 public DRW_DwgDbColorEedSourceHandler,
                 public DRW_DwgClassSourceHandler, public DRW_DxfTableSourceHandler,
                 public DRW_DxfSymbolSourceHandler, public DRW_DxfRootDictionarySourceHandler,
                 public DRW_DxfBlockRecordSourceHandler, public DRW_DxfAttdefSourceHandler,
                 public DRW_DxfBlockSourceHandler, public DRW_DxfBlockChildrenSourceHandler,
                 public DRW_DxfBlockDeliveryHandler, public DRW_DxfEntitiesSourceHandler,
                 public DRW_DxfEntitiesDeliveryHandler, public DRW_DxfLayoutSourceHandler,
                 public DRW_DxfIdentitySourceHandler, public DRW_DxfDictionarySourceHandler,
                 public DRW_DxfResourceSourceHandler, public DRW_DxfNamespaceSourceHandler,
                 public DRW_DxfLayerTableControlHandler,
                 public DRW_DxfViewUcsSourceHandler,
                 public DRW_DxfObjectPhysicalSourcePolicy,
                 public DRW_DxfSparseMaterialRawPolicy,
                 public DRW_DxfPointCloudDefinitionSourceHandler,
                 public WholeSourceV2::Handler, public DwgVerifiedXRecordSink,
                 public DwgVerifiedTableCandidateSink,
                 public DwgVerifiedTableCacheSourceSink,
                 public DwgLegacyBlockRecordSourceSink,
                 public DRW_DwgAc1024PlanarSourceHandler,
                 public DwgVerifiedLineLayerSink {
#include "dx_iface/declarations_part_00.inc"
#include "dx_iface/declarations_part_01.inc"
};

#endif // DX_IFACE_H

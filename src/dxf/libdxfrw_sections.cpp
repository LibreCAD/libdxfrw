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
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"



namespace {
bool isValidDxfPlotCustomDpi(DRW::Version version, int resolution, int dpi);
}
namespace {
bool isDxfXRecordPointComponentCode(int code);
}
namespace {
bool isDxfXRecordPointBaseCode(int code);
}

namespace {
bool isValidDxfPlotCustomDpi(DRW::Version version, int resolution, int dpi){
    // DXF group 78 applies only to Custom resolution (group 77 == 5).
    // Pre-R2004 output omits both fields; inactive stored values must not
    // acquire the Custom minimum. Assigned I16 width policy is separate.
    return version <= DRW::AC1015 || resolution != 5
        || (dpi >= 100 && dpi <= 32767);
}
}

namespace {
bool isDxfXRecordPointComponentCode(int code){
    return (code >= 10 && code <= 37)
        || (code >= 110 && code <= 139)
        || (code >= 210 && code <= 269)
        || (code >= 1010 && code <= 1039);
}
}

namespace {
bool isDxfXRecordPointBaseCode(int code){
    // Point18's Z component is38, which is also a standalone scalar. The
    // DXF reader completes it only after an uninterrupted18/28 prefix.
    if (code == 18) return true;
    // Mirror DRW_XRecord::parseCode's point-family map. A COORD variant
    // represents the first (X) component; the following two component codes
    // must also belong to the same point family.
    return isDxfXRecordPointComponentCode(code)
        && (code % 100) / 10 == 1
        && isDxfXRecordPointComponentCode(code + 10)
        && isDxfXRecordPointComponentCode(code + 20);
}
}

bool dxfRW::collectAcdsAsmDataOwnerHandleOverrides(
    const DRW_RawDxfSection& section,
    std::vector<std::pair<std::size_t, std::string>>& overrides) {
    overrides.clear();
    if (!dxfKeywordEquals(section.m_name, "ACDSDATA"))
        return true;

    const std::vector<DRW_Variant>& groups = section.m_groups;
    for (std::size_t recordStart = 0; recordStart < groups.size();) {
        if (groups[recordStart].code() != 0
            || groups[recordStart].type() != DRW_Variant::STRING
            || groups[recordStart].c_str() == nullptr) {
            ++recordStart;
            continue;
        }

        std::size_t recordEnd = recordStart + 1;
        while (recordEnd < groups.size()
               && groups[recordEnd].code() != 0)
            ++recordEnd;

        if (!dxfKeywordEquals(groups[recordStart].c_str(), "ACDSRECORD")) {
            recordStart = recordEnd;
            continue;
        }

        std::size_t idSectionCount = 0;
        std::size_t asmDataCount = 0;
        std::size_t ownerHandleCount = 0;
        std::size_t ownerHandleIndex = groups.size();
        std::uint64_t sourceHandle = 0;
        bool ownerHandleIsString = false;
        bool inIdSection = false;

        for (std::size_t groupIndex = recordStart + 1;
             groupIndex < recordEnd; ++groupIndex) {
            const DRW_Variant& group = groups[groupIndex];
            if (group.code() == 2) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr) {
                    inIdSection = false;
                    continue;
                }
                inIdSection = dxfKeywordEquals(group.c_str(), "AcDbDs::ID");
                if (inIdSection)
                    ++idSectionCount;
                if (dxfKeywordEquals(group.c_str(), "ASM_Data"))
                    ++asmDataCount;
            } else if (inIdSection && group.code() == 320) {
                ++ownerHandleCount;
                ownerHandleIndex = groupIndex;
                if (group.type() == DRW_Variant::STRING
                    && group.c_str() != nullptr) {
                    ownerHandleIsString = parseRawDxfHandleLexeme(
                        group.c_str(), sourceHandle);
                } else {
                    ownerHandleIsString = false;
                }
            }
        }

        if (asmDataCount != 0) {
            if (asmDataCount != 1 || idSectionCount != 1
                || ownerHandleCount != 1 || !ownerHandleIsString
                || sourceHandle == 0
                || sourceHandle > std::numeric_limits<std::uint32_t>::max()) {
                return failDxfWrite();
            }
            const std::uint32_t source =
                static_cast<std::uint32_t>(sourceHandle);
            if (m_writingContext.ambiguousSourceHandles.count(source) != 0)
                return failDxfWrite();
            const auto emitted =
                m_writingContext.modelerSourceHandleToMintedMap.find(source);
            if (emitted
                == m_writingContext.modelerSourceHandleToMintedMap.end())
                return failDxfWrite();
            if (section.m_hasRawValues
                && ownerHandleIndex >= section.m_rawValues.size())
                return failDxfWrite();
            overrides.emplace_back(ownerHandleIndex,
                                   toHexStr(emitted->second));
        }
        recordStart = recordEnd;
    }
    return true;
}

bool dxfRW::writeRawDxfSection(const DRW_RawDxfSection &section) {
    if (!preflightDxfWrite() || section.m_name.empty()
        || dxfKeywordEquals(section.m_name, "HEADER")
        || dxfKeywordEquals(section.m_name, "CLASSES")
        || dxfKeywordEquals(section.m_name, "TABLES")
        || dxfKeywordEquals(section.m_name, "BLOCKS")
        || dxfKeywordEquals(section.m_name, "ENTITIES")
        || dxfKeywordEquals(section.m_name, "OBJECTS")
        || (section.m_version != DRW::UNKNOWNV
            && section.m_version != version)) {
        m_writeError = true;
        return false;
    }
    std::size_t retainedBytes = 0u;
    if (!estimateRawDxfSectionRetainedBytes(
            section, DRW::kMaxDxfRawSectionsRetainedBytes,
            retainedBytes)) {
        m_writeError = true;
        return false;
    }
    const DxfClassifierProfile profile = writer->classifierProfile();
    // ACDSDATA owner remapping is represented as a tiny output overlay. Keep
    // the caller's potentially large typed/raw vectors const and avoid cloning
    // the complete section merely to replace one or more group-320 spellings.
    std::vector<std::pair<std::size_t, std::string>> stringOverrides;
    if (!validateRawDxfGroups(section.m_groups, section.m_rawValues,
                              section.m_hasRawValues, binFile,
                              /*allowRecordBoundaries=*/true, profile)) {
        m_writeError = true;
        return false;
    }
    if (!collectAcdsAsmDataOwnerHandleOverrides(section, stringOverrides))
        return false;
    DxfWriterRecordScope record(*writer);
    if (!writer->preflightOpaqueText(section.m_name,
            section.m_version >= DRW::AC1021 && version >= DRW::AC1021)
        || !writer->writeString(0, "SECTION")
        || !writer->writeString(2, section.m_name)
        || !writeRawDxfGroups(section.m_groups, section.m_rawValues,
                              section.m_hasRawValues,
                              section.m_version,
                              /*remapSourceHandles=*/false,
                              profile == DxfClassifierProfile::LibreCadMasterLegacy,
                              /*sortEntsTableRecord=*/false,
                              &stringOverrides)
        || !writer->writeString(0, "ENDSEC")) {
        m_writeError = true;
        return false;
    }
    if (!preflightDxfWrite() || !record.commit()) {
        m_writeError = true;
        return false;
    }
    return true;
}

const char* dxfRW::dxfMeshRecordNameForVersion(
        DRW::Version targetVersion) noexcept {
    switch (targetVersion) {
    case DRW::AC1014:
    case DRW::AC1015:
    case DRW::AC1018:
    case DRW::AC1021:
    case DRW::AC1027:
    case DRW::AC1032:
        return "MESH";
    case DRW::AC1024:
        return "SUBDIVISION";
    default:
        return nullptr;
    }
}

bool dxfRW::dxfClassForRecordName(const std::string &recName, DRW_Class &out) {
    struct Entry { const char *rec; const char *cls; const char *app; int flag; int isEntity; };
    static const Entry table[] = {
        // Routed data-only OBJECTS (also captured into the raw net on read).
        {"SUN",              "AcDbSun",                 "SCENEOE",           1153, 0},
        {"ACDBSUN",          "AcDbSun",                 "SCENEOE",           1153, 0},
        {"SCALE",            "AcDbScale",               "ObjectDBX Classes", 1153, 0},
        {"DICTIONARYVAR",    "AcDbDictionaryVar",       "ObjectDBX Classes", 0, 0},
        {"LAYOUT",           "AcDbLayout",              "ObjectDBX Classes", 0, 0},
        {"RASTERVARIABLES",  "AcDbRasterVariables",     "ISM",               0, 0},
        {"ACDBRASTERVARIABLES", "AcDbRasterVariables",  "ISM",               0, 0},
        {"WIPEOUTVARIABLES", "AcDbWipeoutVariables",    "WipeOut",           0, 0},
        {"ACDBWIPEOUTVARIABLES", "AcDbWipeoutVariables", "WipeOut",          0, 0},
        {"PDFDEFINITION",    "AcDbPdfDefinition",       "ObjectDBX Classes", 1153, 0},
        {"ACDBPDFDEFINITION", "AcDbPdfDefinition",      "ObjectDBX Classes", 1153, 0},
        {"DGNDEFINITION",    "AcDbDgnDefinition",       "ObjectDBX Classes", 1153, 0},
        {"ACDBDGNDEFINITION", "AcDbDgnDefinition",     "ObjectDBX Classes", 1153, 0},
        {"DWFDEFINITION",    "AcDbDwfDefinition",       "ObjectDBX Classes", 1153, 0},
        {"ACDBDWFDEFINITION", "AcDbDwfDefinition",     "ObjectDBX Classes", 1153, 0},
        // Common unmodeled custom OBJECTS that reach the raw net verbatim.
        {"MATERIAL",         "AcDbMaterial",            "ObjectDBX Classes", 1153, 0},
        {"SOLIDBACKGROUND",  "AcDbSolidBackground",     "SCENEOE",           1153, 0},
        {"SOLID_BACKGROUND", "AcDbSolidBackground",     "SCENEOE",           1153, 0},
        {"GRADIENTBACKGROUND", "AcDbGradientBackground", "SCENEOE",         1153, 0},
        {"GRADIENT_BACKGROUND", "AcDbGradientBackground", "SCENEOE",       1153, 0},
        {"GROUNDPLANEBACKGROUND", "AcDbGroundPlaneBackground", "SCENEOE", 1153, 0},
        {"GROUND_PLANE_BACKGROUND", "AcDbGroundPlaneBackground", "SCENEOE", 1153, 0},
        {"IMAGEBACKGROUND",   "AcDbImageBackground",     "SCENEOE",           1153, 0},
        {"IMAGE_BACKGROUND",  "AcDbImageBackground",     "SCENEOE",           1153, 0},
        {"IBLBACKGROUND",     "AcDbIBLBackground",      "SCENEOE",           1153, 0},
        {"IBL_BACKGROUND",    "AcDbIBLBackground",      "SCENEOE",           1153, 0},
        {"SKYLIGHTBACKGROUND", "AcDbSkyBackground",      "SCENEOE",           1153, 0},
        {"SKYLIGHT_BACKGROUND", "AcDbSkyBackground",    "SCENEOE",           1153, 0},
        {"SUNSTUDY",          "AcDbSunStudy",            "SCENEOE",           1153, 0},
        {"ACDBSUNSTUDY",      "AcDbSunStudy",            "SCENEOE",           1153, 0},
        {"MOTIONPATH",        "AcDbMotionPath",          "ACTION",            1153, 0},
        {"ACDBMOTIONPATH",    "AcDbMotionPath",          "ACTION",            1153, 0},
        {"CURVEPATH",         "AcDbCurvePath",           "ACTION",            1153, 0},
        {"ACDBCURVEPATH",     "AcDbCurvePath",           "ACTION",            1153, 0},
        {"POINTPATH",         "AcDbPointPath",           "ACTION",            1153, 0},
        {"ACDBPOINTPATH",     "AcDbPointPath",           "ACTION",            1153, 0},
        {"OBJECT_PTR",        "AcDbObjectPtr",           "ObjectDBX Classes", 1153, 0},
        {"OBJECTPTR",         "AcDbObjectPtr",           "ObjectDBX Classes", 1153, 0},
        {"ACDBOBJECTPTR",     "AcDbObjectPtr",           "ObjectDBX Classes", 1153, 0},
        {"PARTIAL_VIEWING_INDEX", "AcDbPartialViewingIndex", "ObjectDBX Classes", 1153, 0},
        {"PARTIALVIEWINGINDEX", "AcDbPartialViewingIndex", "ObjectDBX Classes", 1153, 0},
        {"ACDBPARTIALVIEWINGINDEX", "AcDbPartialViewingIndex", "ObjectDBX Classes", 1153, 0},
        {"RENDERSETTINGS",    "AcDbRenderSettings",      "SCENEOE",           1153, 0},
        {"ACDBRENDERSETTINGS", "AcDbRenderSettings",     "SCENEOE",           1153, 0},
        {"RENDERGLOBAL",      "AcDbRenderGlobal",        "SCENEOE",           1153, 0},
        {"ACDBRENDERGLOBAL",  "AcDbRenderGlobal",        "SCENEOE",           1153, 0},
        {"RENDERENVIRONMENT", "AcDbRenderEnvironment",   "SCENEOE",           1153, 0},
        {"ACDBRENDERENVIRONMENT", "AcDbRenderEnvironment", "SCENEOE",       1153, 0},
        {"RENDERENTRY",       "AcDbRenderEntry",         "SCENEOE",           1153, 0},
        {"ACDBRENDERENTRY",   "AcDbRenderEntry",         "SCENEOE",           1153, 0},
        {"RAPIDRTRENDERSETTINGS", "AcDbRapidRTRenderSettings", "ObjectDBX Classes", 1153, 0},
        {"ACDBRAPIDRTRENDERSETTINGS", "AcDbRapidRTRenderSettings", "ObjectDBX Classes", 1153, 0},
        {"MENTALRAYRENDERSETTINGS", "AcDbMentalRayRenderSettings", "SCENEOE", 1153, 0},
        {"ACDBMENTALRAYRENDERSETTINGS", "AcDbMentalRayRenderSettings", "SCENEOE", 1153, 0},
        {"SECTIONMANAGER",    "AcDbSectionManager",      "ObjectDBX Classes", 1153, 0},
        {"ACDBSECTIONMANAGER", "AcDbSectionManager",     "ObjectDBX Classes", 1153, 0},
        {"SECTION_MANAGER",   "AcDbSectionManager",      "ObjectDBX Classes", 1153, 0},
        {"SECTIONSETTINGS",   "AcDbSectionSettings",     "ObjectDBX Classes", 1153, 0},
        {"ACDBSECTIONSETTINGS", "AcDbSectionSettings",    "ObjectDBX Classes", 1153, 0},
        {"SECTION_SETTINGS",  "AcDbSectionSettings",     "ObjectDBX Classes", 1153, 0},
        {"DBCOLOR",           "AcDbColor",               "ObjectDBX Classes", 1153, 0},
        {"ACDBCOLOR",         "AcDbColor",               "ObjectDBX Classes", 1153, 0},
        {"EVALUATION_GRAPH",  "AcDbEvalGraph",           "ObjectDBX Classes", 1153, 0},
        {"EVALUATIONGRAPH",   "AcDbEvalGraph",           "ObjectDBX Classes", 1153, 0},
        {"ACDBEVALGRAPH",     "AcDbEvalGraph",           "ObjectDBX Classes", 1153, 0},
        {"ACAD_EVALUATION_GRAPH", "AcDbEvalGraph",       "ObjectDBX Classes", 1153, 0},
        {"VISUALSTYLE",      "AcDbVisualStyle",         "ObjectDBX Classes", 4095, 0},
        {"ACDBVISUALSTYLE",  "AcDbVisualStyle",         "ObjectDBX Classes", 4095, 0},
        {"ACDB_VISUALSTYLE_CLASS", "AcDbVisualStyle",   "ObjectDBX Classes", 4095, 0},
        {"TABLESTYLE",       "AcDbTableStyle",          "ObjectDBX Classes", 4095, 0},
        {"MLEADERSTYLE",     "AcDbMLeaderStyle", "ACDB_MLEADERSTYLE_CLASS", 4095, 0},
        {"ACDBDETAILVIEWSTYLE",  "AcDbDetailViewStyle",  "ObjectDBX Classes", 1025, 0},
        {"DETAILVIEWSTYLE",      "AcDbDetailViewStyle",  "ObjectDBX Classes", 1025, 0},
        {"ACDBSECTIONVIEWSTYLE", "AcDbSectionViewStyle", "ObjectDBX Classes", 1025, 0},
        {"SECTIONVIEWSTYLE",     "AcDbSectionViewStyle", "ObjectDBX Classes", 1025, 0},
        {"ACDBPLACEHOLDER",  "AcDbPlaceHolder",         "ObjectDBX Classes", 0, 0},
        // Action-history and dynamic-block classes confirmed by
        // libreDWG's dxfclasses.in.  These are emitted by the raw shell path
        // and therefore need a matching CLASSES entry for strict readers.
        {"ACSH_BOOLEAN_CLASS", "AcDbShBoolean", "ObjectDBX Classes", 1153, 0},
        {"ACSH_BOX_CLASS", "AcDbShBox", "ObjectDBX Classes", 1153, 0},
        {"ACSH_BREP_CLASS", "AcDbShBrep", "ObjectDBX Classes", 1153, 0},
        {"ACSH_CHAMFER_CLASS", "AcDbShChamfer", "ObjectDBX Classes", 1153, 0},
        {"ACSH_CONE_CLASS", "AcDbShCone", "ObjectDBX Classes", 1153, 0},
        {"ACSH_CYLINDER_CLASS", "AcDbShCylinder", "ObjectDBX Classes", 1153, 0},
        {"ACSH_EXTRUSION_CLASS", "AcDbShExtrusion", "ObjectDBX Classes", 1153, 0},
        {"ACSH_FILLET_CLASS", "AcDbShFillet", "ObjectDBX Classes", 1153, 0},
        {"ACSH_HISTORY_CLASS", "AcDbShHistory", "ObjectDBX Classes", 1153, 0},
        {"ACSH_LOFT_CLASS", "AcDbShLoft", "ObjectDBX Classes", 1153, 0},
        {"ACSH_PYRAMID_CLASS", "AcDbShPyramid", "ObjectDBX Classes", 1153, 0},
        {"ACSH_REVOLVE_CLASS", "AcDbShRevolve", "ObjectDBX Classes", 1153, 0},
        {"ACSH_SPHERE_CLASS", "AcDbShSphere", "ObjectDBX Classes", 1153, 0},
        {"ACSH_SWEEP_CLASS", "AcDbShSweep", "ObjectDBX Classes", 1153, 0},
        {"ACSH_TORUS_CLASS", "AcDbShTorus", "ObjectDBX Classes", 1153, 0},
        {"ACSH_WEDGE_CLASS", "AcDbShWedge", "ObjectDBX Classes", 1153, 0},
        {"ACDBBLOCKPARAMDEPENDENCYBODY", "AcDbBlockParameterDependencyBody", "ObjectDBX Classes", 1153, 0},
        {"BLOCKPARAMDEPENDENCYBODY", "AcDbBlockParameterDependencyBody", "ObjectDBX Classes", 1153, 0},
        {"ACDB_BLOCKREPRESENTATION_DATA", "AcDbBlockRepresentationData", "ObjectDBX Classes", 1153, 0},
        {"BLOCKARRAYACTION", "AcDbBlockArrayAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKANGULARCONSTRAINTPARAMETER", "AcDbBlockAngularConstraintParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKDIAMETRICCONSTRAINTPARAMETER", "AcDbBlockDiametricConstraintParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKRADIALCONSTRAINTPARAMETER", "AcDbBlockRadialConstraintParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKALIGNEDCONSTRAINTPARAMETER", "AcDbBlockAlignedConstraintParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKLINEARCONSTRAINTPARAMETER", "AcDbBlockLinearConstraintParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKHORIZONTALCONSTRAINTPARAMETER", "AcDbBlockHorizontalConstraintParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKVERTICALCONSTRAINTPARAMETER", "AcDbBlockVerticalConstraintParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKMOVEACTION", "AcDbBlockMoveAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKFLIPACTION", "AcDbBlockFlipAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKLOOKUPACTION", "AcDbBlockLookupAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKROTATEACTION", "AcDbBlockRotateAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKSCALEACTION", "AcDbBlockScaleAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKPOLARSTRETCHACTION", "AcDbBlockPolarStretchAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKSTRETCHACTION", "AcDbBlockStretchAction", "ObjectDBX Classes", 1153, 0},
        {"BLOCKLOOKUPPARAMETER", "AcDbBlockLookupParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKPOINTPARAMETER", "AcDbBlockPointParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKROTATIONPARAMETER", "AcDbBlockRotationParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKPOLARPARAMETER", "AcDbBlockPolarParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKPOLARGRIP", "AcDbBlockPolarGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKROTATIONGRIP", "AcDbBlockRotationGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKVISIBILITYGRIP", "AcDbBlockVisibilityGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKXYGRIP", "AcDbBlockXYGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKGRIPLOCATIONCOMPONENT", "AcDbBlockGripExpr", "ObjectDBX Classes", 1153, 0},
        {"BLOCKALIGNMENTGRIP", "AcDbBlockAlignmentGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKALIGNMENTPARAMETER", "AcDbBlockAlignmentParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKLINEARPARAMETER", "AcDbBlockLinearParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKBASEPOINTPARAMETER", "AcDbBlockBasepointParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKFLIPPARAMETER", "AcDbBlockFlipParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKFLIPGRIP", "AcDbBlockFlipGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKLINEARGRIP", "AcDbBlockLinearGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKLOOKUPGRIP", "AcDbBlockLookupGrip", "ObjectDBX Classes", 1153, 0},
        {"BLOCKUSERPARAMETER", "AcDbBlockUserParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKXYPARAMETER", "AcDbBlockXYParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKVISIBILITYPARAMETER", "AcDbBlockVisibilityParameter", "ObjectDBX Classes", 1153, 0},
        {"BLOCKPROPERTIESTABLE", "AcDbBlockPropertiesTable", "ObjectDBX Classes", 1153, 0},
        {"BLOCKPROPERTIESTABLEGRIP", "AcDbBlockPropertiesTableGrip", "ObjectDBX Classes", 1153, 0},
        {"ACDB_DYNAMICBLOCKPROXYNODE", "AcDbDynamicBlockProxyNode", "ObjectDBX Classes", 1153, 0},
        {"ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION", "AcDbDynamicBlockPurgePreventer", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCPERSSUBENTMANAGER", "AcDbAssocPersSubentManager", "ObjectDBX Classes", 1153, 0},
        {"ACDBPERSSUBENTMANAGER", "AcDbPersSubentManager", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCNETWORK", "AcDbAssocNetwork", "ObjectDBX Classes", 1025, 0},
        {"ACDBASSOC2DCONSTRAINTGROUP", "AcDbAssoc2dConstraintGroup", "ObjectDBX Classes", 1025, 0},
        {"ACDBASSOCACTION", "AcDbAssocAction", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCALIGNEDDIMACTIONBODY", "AcDbAssocAlignedDimActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCOSNAPPOINTREFACTIONPARAM", "AcDbAssocOsnapPointRefActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCVERTEXACTIONPARAM", "AcDbAssocVertexActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCGEOMDEPENDENCY", "AcDbAssocGeomDependency", "ObjectDBX Classes", 1025, 0},
        {"ACDBASSOCVARIABLE", "AcDbAssocVariable", "ObjectDBX Classes", 1025, 0},
        {"ACDBASSOCDEPENDENCY", "AcDbAssocDependency", "ObjectDBX Classes", 1025, 0},
        {"ACDBASSOCVALUEDEPENDENCY", "AcDbAssocValueDependency", "ObjectDBX Classes", 1025, 0},
        {"ACDBASSOCDIMDEPENDENCYBODY", "AcDbAssocDimDependencyBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOC3POINTANGULARDIMACTIONBODY", "AcDbAssoc3PointAngularDimActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCALIGNEDIMACTIONBODY", "AcDbAssocAlignedDimActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCORDINATEDIMACTIONBODY", "AcDbAssocOrdinatedDimActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCROTATEDDIMACTIONBODY", "AcDbAssocRotatedDimActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCARRAYMODIFYACTIONBODY", "AcDbAssocArrayModifyActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCARRAYACTIONBODY", "AcDbAssocArrayActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCEDGECHAMFERACTIONBODY", "AcDbAssocEdgeChamferActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCEDGEFILLETACTIONBODY", "AcDbAssocEdgeFilletActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCMLEADERACTIONBODY", "AcDbAssocMLeaderActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCBLENDSURFACEACTIONBODY", "AcDbAssocBlendSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCEXTENDSURFACEACTIONBODY", "AcDbAssocExtendSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCEXTRUDEDSURFACEACTIONBODY", "AcDbAssocExtrudedSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCFILLETSURFACEACTIONBODY", "AcDbAssocFilletSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCLOFTEDSURFACEACTIONBODY", "AcDbAssocLoftedSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCNETWORKSURFACEACTIONBODY", "AcDbAssocNetworkSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCOFFSETSURFACEACTIONBODY", "AcDbAssocOffsetSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCPLANESURFACEACTIONBODY", "AcDbAssocPlaneSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCPATCHSURFACEACTIONBODY", "AcDbAssocPatchSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCRESTOREENTITYSTATEACTIONBODY", "AcDbAssocRestoreEntityStateActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCREVOLVEDSURFACEACTIONBODY", "AcDbAssocRevolvedSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCSWEPTSURFACEACTIONBODY", "AcDbAssocSweptSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCTRIMSURFACEACTIONBODY", "AcDbAssocTrimSurfaceActionBody", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCACTIONPARAM", "AcDbAssocActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCASMBODYACTIONPARAM", "AcDbAssocAsmbodyActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCCOMPOUNDACTIONPARAM", "AcDbAssocCompoundActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCEDGEACTIONPARAM", "AcDbAssocEdgeActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCFACEACTIONPARAM", "AcDbAssocFaceActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCPATHACTIONPARAM", "AcDbAssocPathActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCOBJECTACTIONPARAM", "AcDbAssocObjectActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCPOINTREFACTIONPARAM", "AcDbAssocPointRefActionParam", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCARRAYMODIFYPARAMETERS", "AcDbAssocArrayModifyParameters", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCARRAYPATHPARAMETERS", "AcDbAssocArrayPathParameters", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCARRAYPOLARPARAMETERS", "AcDbAssocArrayPolarParameters", "ObjectDBX Classes", 1153, 0},
        {"ACDBASSOCARRAYRECTANGULARPARAMETERS", "AcDbAssocArrayRectangularParameters", "ObjectDBX Classes", 1153, 0},
        // Canonical ODBX custom-object classes used by annotation contexts
        // and proxy/VBA preservation. These records are raw-preserved when
        // no typed DXF body parser is available, but strict consumers still
        // require their exact CLASSES metadata.
        {"CONTEXTDATAMANAGER", "AcDbContextDataManager", "ObjectDBX Classes", 0, 0},
        {"VBA_PROJECT", "AcDbVbaProject", "ObjectDBX Classes", 0, 0},
        {"ACAD_PROXY_ENTITY_WRAPPER", "AcDbProxyEntityWrapper", "ObjectDBX Classes", 0, 0},
        {"ACAD_PROXY_OBJECT_WRAPPER", "AcDbProxyObjectWrapper", "ObjectDBX Classes", 0, 0},
        {"ACDB_ALDIMOBJECTCONTEXTDATA_CLASS", "AcDbAlignedDimensionObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_ANGDIMOBJECTCONTEXTDATA_CLASS", "AcDbAngularDimensionObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_ANNOTSCALEOBJECTCONTEXTDATA_CLASS", "AcDbAnnotScaleObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_BLKREFOBJECTCONTEXTDATA_CLASS", "AcDbBlkrefObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_DMDIMOBJECTCONTEXTDATA_CLASS", "AcDbDiametricDimensionObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_FCFOBJECTCONTEXTDATA_CLASS", "AcDbFcfObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_LEADEROBJECTCONTEXTDATA_CLASS", "AcDbLeaderObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_MLEADEROBJECTCONTEXTDATA_CLASS", "AcDbMLeaderObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_ORDDIMOBJECTCONTEXTDATA_CLASS", "AcDbOrdinateDimensionObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_RADIMLGOBJECTCONTEXTDATA_CLASS", "AcDbRadialDimensionLargeObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_RADIMOBJECTCONTEXTDATA_CLASS", "AcDbRadialDimensionObjectContextData", "ObjectDBX Classes", 0, 0},
        {"ACDB_TEXTOBJECTCONTEXTDATA_CLASS", "AcDbTextObjectContextData", "ObjectDBX Classes", 0, 0},
        {"CELLSTYLEMAP",     "AcDbCellStyleMap",        "ObjectDBX Classes", 1152, 0},
        {"FIELD",            "AcDbField",               "ObjectDBX Classes", 1152, 0},
        {"FIELDLIST",        "AcDbFieldList",           "ObjectDBX Classes", 1152, 0},
        {"GEODATA",          "AcDbGeoData",             "ObjectDBX Classes", 4095, 0},
        {"ACDBGEODATA",      "AcDbGeoData",             "ObjectDBX Classes", 4095, 0},
        {"SPATIAL_FILTER",   "AcDbSpatialFilter",       "ObjectDBX Classes", 0, 0},
        {"SPATIALFILTER",    "AcDbSpatialFilter",       "ObjectDBX Classes", 0, 0},
        {"SORTENTSTABLE",    "AcDbSortentsTable",       "ObjectDBX Classes", 0, 0},
        {"IDBUFFER",         "AcDbIdBuffer",            "ObjectDBX Classes", 0, 0},
        {"ACDBIDBUFFER",     "AcDbIdBuffer",            "ObjectDBX Classes", 0, 0},
        {"LAYER_INDEX",      "AcDbLayerIndex",          "ObjectDBX Classes", 0, 0},
        {"LAYERINDEX",       "AcDbLayerIndex",          "ObjectDBX Classes", 0, 0},
        {"ACDBLAYERINDEX",   "AcDbLayerIndex",          "ObjectDBX Classes", 0, 0},
        {"SPATIAL_INDEX",    "AcDbSpatialIndex",        "ObjectDBX Classes", 0, 0},
        {"SPATIALINDEX",     "AcDbSpatialIndex",        "ObjectDBX Classes", 0, 0},
        {"ACDBSPATIALINDEX", "AcDbSpatialIndex",        "ObjectDBX Classes", 0, 0},
        {"LAYER_FILTER",     "AcDbLayerFilter",         "ObjectDBX Classes", 0, 0},
        {"LAYERFILTER",      "AcDbLayerFilter",         "ObjectDBX Classes", 0, 0},
        {"DICTIONARYWDFLT",  "AcDbDictionaryWithDefault", "ObjectDBX Classes", 0, 0},
        {"ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault", "ObjectDBX Classes", 0, 0},
        {"DIMASSOC",         "AcDbDimAssoc",            "AcDbDimAssoc",      0, 0},
        // Custom ENTITIES (isEntity=1). Typed direct writers and raw-net replay
        // both need these CLASS records; without them AutoCAD/ODA prune the
        // entities on load.
        {"ACAD_TABLE",       "AcDbTable",               "ObjectDBX Classes", 1025, 1},
        {"HELIX",            "AcDbHelix",               "ObjectDBX Classes", 4095, 1},
        {"MESH",             "AcDbSubDMesh",            "SCENEOE",           1025, 1},
        {"SUBDIVISION",      "AcDbSubDMesh",            "SCENEOE",           1025, 1},
        {"RTEXT",            "AcDbRText",               "EXPRESS",           1025, 1},
        {"ARCALIGNEDTEXT",   "AcDbArcAlignedText",      "EXPRESS",           1025, 1},
        {"MPOLYGON",         "AcDbMPolygon",            "AcMPolygonObj15",   1025, 1},
        {"LARGE_RADIAL_DIMENSION", "AcDbRadialDimensionLarge", "ACAD",       1025, 1},
        {"PDFUNDERLAY",      "AcDbPdfReference",        "ObjectDBX Classes", 4095, 1},
        {"DGNUNDERLAY",      "AcDbDgnReference",        "ObjectDBX Classes", 4095, 1},
        {"DWFUNDERLAY",      "AcDbDwfReference",        "ObjectDBX Classes", 4095, 1},
        {"SURFACE",          "AcDbSurface",             "ObjectDBX Classes", 4095, 1},
        {"EXTRUDEDSURFACE",  "AcDbExtrudedSurface",     "ObjectDBX Classes", 4095, 1},
        {"LOFTEDSURFACE",    "AcDbLoftedSurface",       "ObjectDBX Classes", 0, 1},
        {"REVOLVEDSURFACE",  "AcDbRevolvedSurface",     "ObjectDBX Classes", 0, 1},
        {"SWEPTSURFACE",     "AcDbSweptSurface",        "ObjectDBX Classes", 0, 1},
        {"PLANESURFACE",     "AcDbPlaneSurface",        "ObjectDBX Classes", 4095, 1},
        {"NURBSSURFACE",     "AcDbNurbSurface",         "ObjectDBX Classes", 4095, 1},
        {"POINTCLOUD",       "AcDbPointCloud",          "ObjectDBX Classes", 4095, 1},
        {"POINTCLOUDEX",     "AcDbPointCloudEx",        "ObjectDBX Classes", 4095, 1},
        {"NAVISWORKSMODEL",  "AcDbNavisworksModel",     "ACTION",           4095, 1},
        {"POINTCLOUDDEFINITION", "AcDbPointCloudDef", "ObjectDBX Classes", 4095, 0},
        {"ACDBPOINTCLOUDDEF", "AcDbPointCloudDef", "ObjectDBX Classes", 4095, 0},
        {"POINTCLOUDDEFINITIONEX", "AcDbPointCloudDefEx", "ObjectDBX Classes", 4095, 0},
        {"ACDBPOINTCLOUDDEFEX", "AcDbPointCloudDefEx", "ObjectDBX Classes", 4095, 0},
        {"POINTCLOUDDEFREACTOR", "AcDbPointCloudDefReactor", "ObjectDBX Classes", 4095, 0},
        {"ACDBPOINTCLOUDDEFREACTOR", "AcDbPointCloudDefReactor", "ObjectDBX Classes", 4095, 0},
        {"POINTCLOUDDEFREACTOREX", "AcDbPointCloudDefReactorEx", "ObjectDBX Classes", 4095, 0},
        {"ACDBPOINTCLOUDDEFREACTOREX", "AcDbPointCloudDefReactorEx", "ObjectDBX Classes", 4095, 0},
        {"NAVISWORKSMODELDEF", "AcDbNavisworksModelDef", "ObjectDBX Classes", 4095, 0},
        {"POINTCLOUDCOLORMAP", "AcDbPointCloudColorMap", "ObjectDBX Classes", 4095, 0},
        {"ACDBPOINTCLOUDCOLORMAP", "AcDbPointCloudColorMap", "ObjectDBX Classes", 4095, 0},
    };
    for (const Entry &e : table) {
        if (recName == e.rec) {
            out.recName = e.rec;
            out.className = e.cls;
            out.appName = e.app;
            out.proxyFlag = e.flag;
            out.wasaProxyFlag = 0;
            out.entityFlag = e.isEntity;
            out.instanceCount = 0;
            return true;
        }
    }
    return false;
}

bool dxfRW::writePlotSettings(DRW_PlotSettings *ent) {
    if (!preflightTableEntry(ent))
        return false;
    if (!isValidDxfPlotCustomDpi(version, ent->shadePlotResLevel,
                               ent->shadePlotCustomDPI))
        return failDxfWrite();
    const std::uint32_t sourceHandle =
        static_cast<std::uint32_t>(ent->handle);
    std::uint32_t handle = remapObjectHandle(sourceHandle);
    if (sourceHandle != 0
        && (handle == 0 || handle == DRW::NoHandle))
        return failDxfWrite();
    const std::uint32_t shadePlotHandle = ent->shadePlotHandle.ref == 0u
        ? 0u
        : (m_referenceResolver
               ? resolveReference(ent->shadePlotHandle.ref)
               : remapObjectHandle(ent->shadePlotHandle.ref));
    if (ent->shadePlotHandle.ref != 0u
        && (ent->shadePlotHandle.ref == DRW::NoHandle
            || shadePlotHandle == 0u
            || shadePlotHandle == DRW::NoHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (handle != 0) {
        if (!reserveHandle(handle))
            return false;
    } else if (!allocateDxfHandle(handle)) {
        return false;
    }

    bool result = true;
    const auto write = [&result](bool ok) { result = ok && result; };
    write(writer->writeString(0, "PLOTSETTINGS"));
    write(writer->writeString(5, toHexStr(handle)));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    write(writer->writeString(100, "AcDbPlotSettings"));
    writePlotSettingsFields(ent);
    if (ent->shadePlotHandle.ref != 0)
        write(writer->writeString(333, toHexStr(shadePlotHandle)));
    if (!ent->extData.empty())
        result = writeExtData(ent->extData) && result;
    if (!result || writer->hasWriteError())
        m_writeError = true;
    if (!result || writer->hasWriteError())
        return false;
    if (sourceHandle != 0u
        && !bindDxfWriteSourceObjectHandle(sourceHandle, handle))
        return false;
    if (!record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

void dxfRW::writePlotSettingsFields(const DRW_PlotSettings *ent) {
    // Full AcDbPlotSettings field set in ezdxf layout.py order. Previously only
    // 6/40/41/42/43 were emitted, so page size, margins, plot window, scale,
    // rotation, units and shade-plot settings were all lost on export.
    writer->writeUtf8String(1, ent->pageSetupName);
    writer->writeUtf8String(2, ent->printerConfig);
    writer->writeUtf8String(4, ent->paperSize);
    writer->writeUtf8String(6, ent->plotViewName);
    writer->writeDouble(40, ent->marginLeft);
    writer->writeDouble(41, ent->marginBottom);
    writer->writeDouble(42, ent->marginRight);
    writer->writeDouble(43, ent->marginTop);
    writer->writeDouble(44, ent->paperWidth);
    writer->writeDouble(45, ent->paperHeight);
    writer->writeDouble(46, ent->plotOriginX);
    writer->writeDouble(47, ent->plotOriginY);
    writer->writeDouble(48, ent->windowMinX);
    writer->writeDouble(49, ent->windowMinY);
    writer->writeDouble(140, ent->windowMaxX);
    writer->writeDouble(141, ent->windowMaxY);
    writer->writeDouble(142, ent->realWorldUnits);
    writer->writeDouble(143, ent->drawingUnits);
    writer->writeInt16(70, ent->plotLayoutFlags);
    writer->writeInt16(72, ent->paperUnits);
    writer->writeInt16(73, ent->plotRotation);
    writer->writeInt16(74, ent->plotType);
    writer->writeUtf8String(7, ent->currentStyleSheet);
    writer->writeInt16(75, ent->scaleType);
    if (version > DRW::AC1015) {   // shade-plot settings are R2004+
        writer->writeInt16(76, ent->shadePlotMode);
        writer->writeInt16(77, ent->shadePlotResLevel);
        writer->writeInt16(78, ent->shadePlotCustomDPI);
    }
    writer->writeDouble(147, ent->scaleFactor);
    writer->writeDouble(148, ent->paperImageOriginX);
    writer->writeDouble(149, ent->paperImageOriginY);
}

bool dxfRW::writeLayout(DRW_Layout *ent) {
    if (version < DRW::AC1015 || !preflightTableEntry(ent)) {
        m_writeError = true;
        return false;
    }
    if (ent->orthoViewType < 0 || ent->orthoViewType > 6
        || (ent->orthoViewType == 0 && ent->baseUcsHandle.ref != 0))
        return failDxfWrite();
    if (!isValidDxfPlotCustomDpi(version, ent->shadePlotResLevel,
                               ent->shadePlotCustomDPI))
        return failDxfWrite();
    if (ent->tabOrder < std::numeric_limits<std::int16_t>::min()
        || ent->tabOrder > std::numeric_limits<std::uint16_t>::max()) {
        m_writeError = true;
        return false;
    }
    const auto emittedReference = [this](std::uint32_t source) {
        if (source == 0u)
            return 0u;
        return m_referenceResolver ? resolveReference(source)
                                   : remapObjectHandle(source);
    };
    const std::uint32_t emittedShadePlotHandle =
        emittedReference(ent->shadePlotHandle.ref);
    const std::uint32_t emittedBlockRecordHandle =
        emittedReference(ent->paperSpaceBlockRecordHandle.ref);
    const std::uint32_t emittedViewportHandle =
        emittedReference(ent->lastActiveViewportHandle.ref);
    const std::uint32_t emittedNamedUcsHandle =
        emittedReference(ent->namedUcsHandle.ref);
    const std::uint32_t emittedBaseUcsHandle =
        emittedReference(ent->baseUcsHandle.ref);
    const auto isResolvedOptional = [](std::uint32_t source,
                                       std::uint32_t emitted) {
        return source == 0u
            || (source != DRW::NoHandle && emitted != 0u
                && emitted != DRW::NoHandle);
    };
    if (!isResolvedOptional(ent->shadePlotHandle.ref,
                            emittedShadePlotHandle)
        || !isResolvedOptional(ent->paperSpaceBlockRecordHandle.ref,
                               emittedBlockRecordHandle)
        || !isResolvedOptional(ent->lastActiveViewportHandle.ref,
                               emittedViewportHandle)
        || !isResolvedOptional(ent->namedUcsHandle.ref,
                               emittedNamedUcsHandle)
        || !isResolvedOptional(ent->baseUcsHandle.ref,
                               emittedBaseUcsHandle))
        return failDxfWrite();
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    std::uint32_t handle = remapObjectHandle(
        static_cast<std::uint32_t>(ent->handle));
    if (handle != 0) {
        if (!reserveHandle(handle))
            return false;
    } else if (!allocateDxfHandle(handle)) {
        return false;
    }
    writer->writeString(0, "LAYOUT");
    writer->writeString(5, toHexStr(handle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (m_writeError)
        return false;
    writer->writeString(100, "AcDbPlotSettings");
    DRW_PlotSettings plotSettings;
    plotSettings.pageSetupName = ent->pageSetupName;
    plotSettings.printerConfig = ent->printerConfig;
    plotSettings.plotLayoutFlags = ent->plotLayoutFlags;
    plotSettings.marginLeft = ent->marginLeft;
    plotSettings.marginBottom = ent->marginBottom;
    plotSettings.marginRight = ent->marginRight;
    plotSettings.marginTop = ent->marginTop;
    plotSettings.paperWidth = ent->paperWidth;
    plotSettings.paperHeight = ent->paperHeight;
    plotSettings.paperSize = ent->paperSize;
    plotSettings.plotOriginX = ent->plotOriginX;
    plotSettings.plotOriginY = ent->plotOriginY;
    plotSettings.paperUnits = ent->paperUnits;
    plotSettings.plotRotation = ent->plotRotation;
    plotSettings.plotType = ent->plotType;
    plotSettings.windowMinX = ent->windowMinX;
    plotSettings.windowMinY = ent->windowMinY;
    plotSettings.windowMaxX = ent->windowMaxX;
    plotSettings.windowMaxY = ent->windowMaxY;
    plotSettings.plotViewName = ent->plotViewName;
    plotSettings.realWorldUnits = ent->realWorldUnits;
    plotSettings.drawingUnits = ent->drawingUnits;
    plotSettings.currentStyleSheet = ent->currentStyleSheet;
    plotSettings.scaleType = ent->scaleType;
    plotSettings.scaleFactor = ent->scaleFactor;
    plotSettings.paperImageOriginX = ent->paperImageOriginX;
    plotSettings.paperImageOriginY = ent->paperImageOriginY;
    plotSettings.shadePlotMode = ent->shadePlotMode;
    plotSettings.shadePlotResLevel = ent->shadePlotResLevel;
    plotSettings.shadePlotCustomDPI = ent->shadePlotCustomDPI;
    writePlotSettingsFields(&plotSettings);

    writer->writeString(100, "AcDbLayout");
    writer->writeUtf8String(1, ent->name);
    writer->writeInt16(70, ent->layoutFlags);
    writer->writeInt16(71, ent->tabOrder);
    writer->writeDouble(10, ent->limMinX);
    writer->writeDouble(20, ent->limMinY);
    writer->writeDouble(11, ent->limMaxX);
    writer->writeDouble(21, ent->limMaxY);
    writer->writeDouble(12, ent->insPoint.x);
    writer->writeDouble(22, ent->insPoint.y);
    writer->writeDouble(32, ent->insPoint.z);
    writer->writeDouble(14, ent->extMin.x);
    writer->writeDouble(24, ent->extMin.y);
    writer->writeDouble(34, ent->extMin.z);
    writer->writeDouble(15, ent->extMax.x);
    writer->writeDouble(25, ent->extMax.y);
    writer->writeDouble(35, ent->extMax.z);
    writer->writeDouble(146, ent->elevation);
    writer->writeDouble(13, ent->ucsOrigin.x);
    writer->writeDouble(23, ent->ucsOrigin.y);
    writer->writeDouble(33, ent->ucsOrigin.z);
    writer->writeDouble(16, ent->ucsXAxis.x);
    writer->writeDouble(26, ent->ucsXAxis.y);
    writer->writeDouble(36, ent->ucsXAxis.z);
    writer->writeDouble(17, ent->ucsYAxis.x);
    writer->writeDouble(27, ent->ucsYAxis.y);
    writer->writeDouble(37, ent->ucsYAxis.z);
    writer->writeInt16(76, ent->orthoViewType);
    if (ent->shadePlotHandle.ref != 0)
        writer->writeString(333, toHexStr(emittedShadePlotHandle));
    if (ent->paperSpaceBlockRecordHandle.ref != 0)
        writer->writeString(330, toHexStr(emittedBlockRecordHandle));
    if (ent->lastActiveViewportHandle.ref != 0)
        writer->writeString(331, toHexStr(emittedViewportHandle));
    if (ent->namedUcsHandle.ref != 0)
        writer->writeString(345, toHexStr(emittedNamedUcsHandle));
    if (ent->baseUcsHandle.ref != 0)
        writer->writeString(346, toHexStr(emittedBaseUcsHandle));
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    if (ent->handle != 0u
        && !bindDxfWriteSourceObjectHandle(
            static_cast<std::uint32_t>(ent->handle), handle))
        return false;
    if (!record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

void dxfRW::writeObjectOwner(std::uint32_t parentHandle) {
    if (writer == nullptr) {
        m_writeError = true;
        return;
    }
    if (version < DRW::AC1014)
        return;  // R14+ object records carry owner handles.
    if (parentHandle != 0) {
        const std::uint32_t emittedOwner = m_referenceResolver
            ? resolveReference(parentHandle) : remapObjectHandle(parentHandle);
        if (emittedOwner == 0u || emittedOwner == DRW::NoHandle) {
            m_writeError = true;
            return;
        }
        writer->writeString(330, toHexStr(emittedOwner));
    } else {
        writer->writeString(330, "C");
    }
}

bool dxfRW::writeDictionaryRecord(
        const DRW_Dictionary& dictionary, std::uint32_t emittedHandle,
        std::uint32_t emittedOwner, bool emitCloning,
        const std::vector<DxfDictionaryOutputEntry>* projectedEntries,
        DxfDictionaryRecordPhase phase) {
    const std::size_t count = projectedEntries ? projectedEntries->size()
                                             : dictionary.m_entries.size();
    if (version < DRW::AC1014 || !preflightTableEntry(&dictionary)
        || dictionary.hardOwner < 0 || dictionary.hardOwner > 1
        || dictionary.cloning < 0
        || dictionary.cloning > 5
        || count > DRW_Dictionary::kMaxEntries
        || (!projectedEntries && !dictionary.hasCompleteDxfEntries()))
        return failDxfWrite();
    const auto visit = [&](const auto& operation) {
        if (projectedEntries) {
            for (const auto& entry : *projectedEntries) {
                if (!operation(entry))
                    return false;
            }
        } else {
            for (const auto& entry : dictionary.m_entries) {
                if (!operation(DxfDictionaryOutputEntry{entry.m_name,
                        remapObjectHandle(entry.m_handle), dictionaryEntryCode(
                            entry, dictionary.hardOwner == 1 ? 360 : 350)}))
                    return false;
            }
        }
        return true;
    };
    if (phase != DxfDictionaryRecordPhase::Emit) {
        try {
            DxfDictionaryEntryAdmission entries;
            if (!visit([&entries](const DxfDictionaryOutputEntry& entry) {
                    return !entry.name.empty() && entry.target != 0 && isSafeDxfRecordText(entry.name)
                        && (entry.code == 350 || entry.code == 360)
                        && entries.accept(entry.name, entry.target);
                }))
                return failDxfWrite();
        } catch (...) {
            return failDxfWrite();
        }
    }
    if (phase == DxfDictionaryRecordPhase::Validate)
        return true;
    if (!writer->writeString(0, "DICTIONARY")
        || !writer->writeString(5, toHexStr(emittedHandle))
        || !writeTableEntryAppData(dictionary)
        || !writer->writeString(330, toHexStr(emittedOwner))
        || !writer->writeString(100, "AcDbDictionary")
        || !writer->writeInt16(280, dictionary.hardOwner)
        || (emitCloning && !writer->writeInt16(281, dictionary.cloning))
        || !visit([this](const DxfDictionaryOutputEntry& entry) {
            return writer->writeUtf8String(3, entry.name)
                && writer->writeString(entry.code, toHexStr(entry.target));
        })
        || (!dictionary.extData.empty() && !writeExtData(dictionary.extData)))
        return failDxfWrite();
    return preflightDxfWrite();
}

bool dxfRW::writeDictionary(DRW_Dictionary *ent) {
    // Reject malformed source fields before recording a caller-owned handle
    // reservation, as in the original direct writer.
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0 || ent->hardOwner < 0 || ent->hardOwner > 1
        || ent->cloning < 0 || ent->cloning > std::numeric_limits<std::int16_t>::max()
        || ent->m_entries.size() > DRW_Dictionary::kMaxEntries
        || !ent->hasCompleteDxfEntries())
        return failDxfWrite();
    const std::uint32_t handle = remapObjectHandle(ent->handle);
    const std::uint32_t owner = ent->parentHandle ? remapObjectHandle(ent->parentHandle) : 0xCu;
    if (!writeDictionaryRecord(*ent, handle, owner, version > DRW::AC1014,
            nullptr, DxfDictionaryRecordPhase::Validate))
        return false;
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writeDictionaryRecord(*ent, handle, owner, version > DRW::AC1014,
            nullptr, DxfDictionaryRecordPhase::Emit))
        return false;
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeDictionaryWithDefault(DRW_DictionaryWithDefault *ent) {
    // Autodesk's DICTIONARYWDFLT DXF grammar carries group 281 and a distinct
    // group-340 default pointer, but no group-280 hard-owner flag.  Refuse a
    // non-default inherited value rather than silently changing dictionary
    // ownership semantics on serialization.
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0 || ent->hardOwner != 0 || ent->cloning < 0
        || ent->cloning > 5
        || (version == DRW::AC1014 && ent->cloning != 0)
        || ent->m_entries.size() > DRW_Dictionary::kMaxEntries
        || !(ent->hasCompleteDxfPayload()
             // DWG-origin callback models do not carry the DXF parse token;
             // accept them only when their counted entries and full payload
             // pass the version-aware DWG validator.
             || (ent->hasCompleteDwgEntries()
                 && ent->isDwgPayloadValid(version)))
        || (ent->parentHandle != 0
            && remapObjectHandle(static_cast<std::uint32_t>(ent->parentHandle)) == 0)) {
        m_writeError = true;
        return false;
    }

    const bool completeDwgPayload = ent->hasCompleteDwgEntries()
        && ent->isDwgPayloadValid(version);
    try {
        DxfDictionaryEntryAdmission entries;
        for (const auto& entry : ent->m_entries) {
            if (entry.m_name.empty() || !isSafeDxfRecordText(entry.m_name)) {
                m_writeError = true;
                return false;
            }
            const std::uint32_t child = remapObjectHandle(entry.m_handle);
            // DXF group 350 is an object handle, not a nullable DWG handle
            // reference; reject remaps that erase a complete parsed edge.
            if (child == 0 || !entries.accept(entry.m_name, child)) {
                m_writeError = true;
                return false;
            }
        }
    } catch (...) {
        m_writeError = true;
        return false;
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    const std::uint32_t defaultHandle =
        remapObjectHandle(ent->m_defaultEntryHandle);
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || defaultHandle == 0 || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }

    const bool selectedCallerPlot = m_dxfCallerPlotDictionaryTarget != 0u
        && handle == m_dxfCallerPlotDictionaryTarget;
    std::vector<std::uint32_t> callerPlotReactors;
    if (selectedCallerPlot) {
        if (ent->handle != m_dxfCallerPlotDictionarySource
            || m_dxfCallerPlotDictionaryWritten
            || defaultHandle != m_dxfCallerPlotPlaceholderTarget)
            return failDxfWrite();
        bool foundNormal = false;
        for (const auto& entry : ent->m_entries) {
            if (!dxfAsciiNameEquals(entry.m_name, "Normal")) continue;
            const bool implicitDwgSoftOwner = completeDwgPayload
                && entry.m_dxfHandleCode
                    == DRW_Dictionary::Entry::DxfHandleCode::Unspecified;
            if (foundNormal
                || (entry.m_dxfHandleCode
                        != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                    && !implicitDwgSoftOwner)
                || remapObjectHandle(entry.m_handle) != m_dxfCallerPlotPlaceholderTarget)
                return failDxfWrite();
            foundNormal = true;
        }
        if (!foundNormal) return failDxfWrite();
        try {
            callerPlotReactors.reserve(ent->reactorHandles.size());
            for (const std::uint32_t source : ent->reactorHandles) {
                const std::uint32_t target = remapObjectHandle(source);
                if (target == 0u || target == DRW::NoHandle)
                    return failDxfWrite();
                callerPlotReactors.push_back(target);
            }
        } catch (...) {
            return failDxfWrite();
        }
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    const bool canonicalAc1027 = dynamic_cast<const DRW_Ac1027BoundDictionary*>(ent) != nullptr;
    const auto* canonicalSource = dynamic_cast<const DRW_SourceBoundDictionary*>(ent);
    if (canonicalAc1027 && (version != DRW::AC1027 || !m_requireResolvedBlockOwners))
        return failDxfWrite();
    if (canonicalSource && version != canonicalSource->targetVersion)
        return failDxfWrite();
    if (!writer->writeString(0, canonicalAc1027 || canonicalSource || selectedCallerPlot
            ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (!writer->writeString(100, "AcDbDictionary"))
        return false;
    if (version > DRW::AC1014 && !writer->writeInt16(281, ent->cloning))
        return false;
    for (const DRW_Dictionary::Entry& entry : ent->m_entries) {
        if (!writer->writeUtf8String(3, entry.m_name)
            || !writer->writeString(350,
                    toHexStr(remapObjectHandle(entry.m_handle))))
            return false;
    }
    if (!writer->writeString(100, "AcDbDictionaryWithDefault")
        || !writer->writeString(340, toHexStr(defaultHandle)))
        return false;
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    if (selectedCallerPlot) {
        try {
            m_dxfCallerPlotReactorTargets.insert(
                m_dxfCallerPlotReactorTargets.end(),
                callerPlotReactors.begin(), callerPlotReactors.end());
        } catch (...) {
            return failDxfWrite();
        }
        m_dxfCallerPlotDictionaryWritten = true;
    }
    return true;
}

bool dxfRW::writeAcDbPlaceholder(DRW_AcDbPlaceholder *ent) {
    // The published ACDBPLACEHOLDER grammar is only object/handle, optional
    // persistent reactors, and a required owner. It has no subclass, XDATA,
    // or extension-dictionary carrier.
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0 || ent->parentHandle == 0
        || remapObjectHandle(static_cast<std::uint32_t>(ent->parentHandle)) == 0
        || ent->xDictHandle != 0 || !ent->extData.empty()) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }

    const bool selectedCallerPlot = m_dxfCallerPlotPlaceholderTarget != 0u
        && handle == m_dxfCallerPlotPlaceholderTarget;
    std::vector<std::uint32_t> callerPlotReactors;
    if (selectedCallerPlot
        && (ent->handle != m_dxfCallerPlotPlaceholderSource
            || m_dxfCallerPlotPlaceholderWritten))
        return failDxfWrite();
    if (selectedCallerPlot) {
        try {
            callerPlotReactors.reserve(ent->reactorHandles.size());
            for (const std::uint32_t source : ent->reactorHandles) {
                const std::uint32_t target = remapObjectHandle(source);
                if (target == 0u || target == DRW::NoHandle)
                    return failDxfWrite();
                callerPlotReactors.push_back(target);
            }
        } catch (...) {
            return failDxfWrite();
        }
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "ACDBPLACEHOLDER")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    if (selectedCallerPlot) {
        try {
            m_dxfCallerPlotReactorTargets.insert(
                m_dxfCallerPlotReactorTargets.end(),
                callerPlotReactors.begin(), callerPlotReactors.end());
        } catch (...) {
            return failDxfWrite();
        }
        m_dxfCallerPlotPlaceholderWritten = true;
    }
    return true;
}

bool dxfRW::writeXRecord(DRW_XRecord *ent) {
    return writeXRecordInternal(ent, false, false, false, false);
}

bool dxfRW::writeXRecordDwgCompatibility(DRW_XRecord *ent) {
    return writeXRecordInternal(ent, true, false, false, false);
}

bool dxfRW::writeXRecordLayerStateCompatibility(DRW_XRecord *ent) {
    return writeXRecordInternal(ent, false, true, false, false);
}

bool dxfRW::writeXRecordAdskMaterialCompatibility(DRW_XRecord *ent) {
    return writeXRecordInternal(ent, false, false, true, false);
}

bool dxfRW::writeXRecordAdskMaterialWideCompatibility(DRW_XRecord *ent) {
    return writeXRecordInternal(ent, false, false, false, true);
}

bool dxfRW::writeXRecordInternal(
        DRW_XRecord *ent, bool allowDwgCompatibilityCodes,
        bool allowLayerStateGroup370,
        bool allowAdskMaterialCompatibility,
        bool allowAdskMaterialWideCompatibility) {
    if (!preflightDxfWrite())
        return false;
    if (ent != nullptr && !ent->hasExactDxfCoordinateTuples()) {
        recordOperationDiagnostic(DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure, "xrecord-coordinate-order",
            "inexact DXF coordinate tuples require raw replay or explicit reconstruction");
        m_writeError = true;
        return false;
    }
    if (ent != nullptr && version == DRW::AC1014 && ent->m_cloning != 0) {
        recordOperationDiagnostic(DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure, "xrecord-cloning-target-version",
            "R14 XRECORD has no cloning header; a nonzero cloning value requires a later DXF target");
        m_writeError = true;
        return false;
    }
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0 || ent->m_rawDataValid
        || ent->hasDwgRawDataSourceRecord()
        || ent->m_dataEntries.size() > dwgSafety::MaxOwnedObjectCount
        || ent->m_values.size() > dwgSafety::MaxOwnedObjectCount
        || ent->m_handleValues.size() > dwgSafety::MaxOwnedObjectCount
        || ent->m_cloning < 0
        || ent->m_cloning > 5
        || std::any_of(ent->m_handleValues.cbegin(),
                       ent->m_handleValues.cend(), [](const auto& value) {
                           return value.first == 0;
                       })) {
        m_writeError = true;
        return false;
    }

    const std::vector<DRW_Variant>& values = ent->m_dataEntries.empty()
        ? ent->m_values : ent->m_dataEntries;
    const auto invalidApplicationCode = [this, ent,
            allowDwgCompatibilityCodes,
            allowLayerStateGroup370,
            allowAdskMaterialCompatibility,
            allowAdskMaterialWideCompatibility](int code) {
        if (isDxfXRecordApplicationCode(code)
            || (allowDwgCompatibilityCodes
                && version >= DRW::AC1021
                && isDxfXRecordDwgCompatibilityCode(code))
            || (allowLayerStateGroup370
                && version >= DRW::AC1021
                && isDxfXRecordLayerStateCompatibilityCode(code))
            || (allowAdskMaterialCompatibility
                && version == DRW::AC1024
                && isDxfXRecordAdskMaterialCompatibilityCode(code))
            || (allowAdskMaterialWideCompatibility
                && version == DRW::AC1024
                && isDxfXRecordAdskMaterialWideCompatibilityCode(code)))
            return false;
        DRW_DBG("XRECORD rejected application group code=");
        DRW_DBG(code);
        DRW_DBG("\n");
        recordOperationDiagnostic(DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure, "xrecord-application-code-domain",
            "XRECORD values require groups 1..369 except 5/105; groups 1070/1071 need explicit AC1021+ DWG compatibility, group 370 needs a source-bound LayerStates route, groups 460-464 need a source-bound AC1024 ADVMATERIAL route, and groups 420/469 need a source-bound AC1024 DIFFUSE/BUMP route",
            0, false, ent != nullptr ? ent->handle : 0u,
            ent != nullptr);
        m_writeError = true;
        return true;
    };
    for (const DRW_Variant& value : values) {
        if (invalidApplicationCode(value.code()))
            return false;
        if (isDxfXRecordDwgCompatibilityCode(value.code())
            && value.type() != DRW_Variant::INTEGER) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xrecord-dwg-compatibility-value-kind",
                "the AC1021+ DWG XRECORD compatibility profile requires Int16 group 1070 and Int32 group 1071");
            m_writeError = true;
            return false;
        }
        if (value.code() >= 280 && value.code() <= 289
            && (value.type() != DRW_Variant::INTEGER
                || value.i_val() < 0 || value.i_val() > 255)) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xrecord-byte-value",
                "XRECORD byte values for groups 280-289 must be in 0..255");
            m_writeError = true;
            return false;
        }
        // Binary DXF does not encode whether a 16-bit payload is signed.
        // Our typed reader returns it as int16_t, so accepting a larger
        // positive typed value would change its numeric value on readback.
        if (binFile && value.type() == DRW_Variant::INTEGER
            && value.i_val() > std::numeric_limits<std::int16_t>::max()
            && classifyDxfCode(value.code(), writer->classifierProfile()) == RawValType::Int16) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                value.code() == 1070 ? "xrecord-1070-binary-numeric-loss"
                                     : "xrecord-int16-binary-numeric-loss",
                "a positive Int16 value above 32767 cannot survive typed Binary DXF readback");
            m_writeError = true;
            return false;
        }
        if (isDxfXRecordLayerStateCompatibilityCode(value.code())
            && allowLayerStateGroup370
            && (value.type() != DRW_Variant::INTEGER
                || value.i_val() < std::numeric_limits<std::int16_t>::min()
                || value.i_val() > std::numeric_limits<std::int16_t>::max())) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xrecord-layerstate-compatibility-value-kind",
            "the source-bound LayerStates XRECORD compatibility profile requires an Int16 group 370 value");
            m_writeError = true;
            return false;
        }
        if (isDxfXRecordAdskMaterialCompatibilityCode(value.code())
            && allowAdskMaterialCompatibility
            && (version != DRW::AC1024
                || value.type() != DRW_Variant::DOUBLE
                || !std::isfinite(value.d_val()))) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xrecord-adsk-material-compatibility-value-kind",
                "the source-bound AC1024 ADVMATERIAL profile requires finite Double groups 460-464");
            m_writeError = true;
            return false;
        }
        if (isDxfXRecordAdskMaterialWideCompatibilityCode(value.code())
            && allowAdskMaterialWideCompatibility
            && (version != DRW::AC1024
                || (value.code() == 420
                    && value.type() != DRW_Variant::INTEGER)
                || (value.code() == 469
                    && (value.type() != DRW_Variant::DOUBLE
                        || !std::isfinite(value.d_val()))))) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xrecord-adsk-material-wide-compatibility-value-kind",
                "the source-bound AC1024 DIFFUSE/BUMP profile requires Int32 group 420 and finite Double group 469");
            m_writeError = true;
            return false;
        }
        // A typed Boolean must survive export and reimport unchanged.  The
        // low-level writeBool API accepts any truthy integer, so reject
        // noncanonical source values before writing the record.
        if (classifyDxfCode(value.code(), writer->classifierProfile()) == RawValType::Bool
            && (value.type() != DRW_Variant::INTEGER
                || (value.i_val() != 0 && value.i_val() != 1))) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure, "xrecord-boolean-value",
                "XRECORD Boolean values must be 0 or 1 to preserve their typed value");
            m_writeError = true;
            return false;
        }
        if (value.type() == DRW_Variant::COORD
            && !isDxfXRecordPointBaseCode(value.code())) {
            recordOperationDiagnostic(DRW::OperationPhase::Validation,
                DRW::OperationCause::ValidationFailure,
                "xrecord-dxf-value-domain",
                "typed XRECORD COORD values must start at a complete point X group");
            m_writeError = true;
            return false;
        }
    }
    if (ent->m_dataEntries.empty()) {
        for (const auto& value : ent->m_handleValues)
            if (invalidApplicationCode(value.first))
                return false;
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "XRECORD")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbXrecord");
    // Keep the versioned header explicit even for zero, so a leading
    // application 280 cannot be mistaken for cloning metadata on re-read.
    if (version > DRW::AC1014)
        writer->writeInt16(280, ent->m_cloning);

    const auto isHandleCode = [](int code) {
        return isDxfHandleCode(code);
    };
    const auto isBinaryCode = [](int code) {
        return (code >= 310 && code <= 319) || code == 1004;
    };
    const auto emitHandle = [this](int code, std::uint64_t value) {
        if (dxfHandleRoleForCode(code) == DxfHandleRole::Arbitrary) {
            return writer->writeString(code, DxfNumeric::formatHex(value));
        }
        if (!isDxfTranslatedHandleCode(code))
            return false;
        if (value > std::numeric_limits<std::uint32_t>::max())
            return false;
        return writer->writeString(
            code, toHexStr(remapObjectHandle(static_cast<std::uint32_t>(value))));
    };
    const auto emitValue = [&](const DRW_Variant& value) {
        const int code = value.code();
        if (code <= 0 || code > 1071)
            return false;
        if (isHandleCode(code)) {
            switch (value.type()) {
            case DRW_Variant::INTEGER:
                if (value.i_val() < 0)
                    return false;
                return emitHandle(code,
                                  static_cast<std::uint32_t>(value.i_val()));
            case DRW_Variant::INTEGER64:
                if (value.i64_val() < 0
                    && dxfHandleRoleForCode(code) != DxfHandleRole::Arbitrary)
                    return false;
                return emitHandle(code,
                                  static_cast<std::uint64_t>(value.i64_val()));
            case DRW_Variant::STRING: {
                const char* text = value.c_str();
                if (text == nullptr || *text == '\0')
                    return false;
                std::uint64_t parsed = 0;
                const char* end = text + std::char_traits<char>::length(text);
                return DxfHex::parse(text, end, parsed) && emitHandle(code, parsed);
            }
            default:
                return false;
            }
        }
        if (isBinaryCode(code)) {
            if (value.type() != DRW_Variant::BINARY)
                return false;
            const std::vector<std::uint8_t>* bytes = value.binary();
            if (bytes == nullptr)
                return false;
            static constexpr char hex[] = "0123456789ABCDEF";
            if (bytes->empty())
                return writer->writeString(code, std::string_view{});
            char encoded[254];
            for (std::size_t offset = 0; offset < bytes->size();) {
                const std::size_t count = std::min<std::size_t>(
                    127u, bytes->size() - offset);
                for (std::size_t i = 0; i < count; ++i) {
                    const std::uint8_t byte = (*bytes)[offset + i];
                    encoded[2u * i] = hex[byte >> 4u];
                    encoded[2u * i + 1u] = hex[byte & 0x0Fu];
                }
                if (!writer->writeString(
                        code, std::string_view(encoded, count * 2u)))
                    return false;
                offset += count;
            }
            return true;
        }
        if (value.type() == DRW_Variant::COORD) {
            DRW_Coord* point = value.coord();
            if (point == nullptr || !std::isfinite(point->x)
                || !std::isfinite(point->y) || !std::isfinite(point->z))
                return false;
            return writer->writeDouble(code, point->x)
                && writer->writeDouble(code + 10, point->y)
                && writer->writeDouble(code + 20, point->z);
        }
        const DxfClassifierProfile profile = writer->classifierProfile();
        switch (value.type()) {
        case DRW_Variant::STRING:
            return classifyDxfCode(code, profile) == RawValType::Str
                && value.content.s != nullptr
                && writer->writeUtf8String(code, *value.content.s);
        case DRW_Variant::INTEGER:
            switch (classifyDxfCode(code, profile)) {
            case RawValType::Int16:
                return writer->writeInt16(code, value.i_val());
            case RawValType::Int32:
                return writer->writeInt32(code, value.i_val());
            case RawValType::Bool:
                return writer->writeBool(code, value.i_val() != 0);
            default:
                return false;
            }
        case DRW_Variant::INTEGER64:
            return classifyDxfCode(code, profile) == RawValType::Int64
                && writer->writeInt64(code, value.i64_val());
        case DRW_Variant::DOUBLE:
            return classifyDxfCode(code, profile) == RawValType::Dbl
                && std::isfinite(value.d_val())
                && writer->writeDouble(code, value.d_val());
        default:
            return false;
        }
    };

    for (const DRW_Variant& value : values) {
        if (!emitValue(value)) {
            m_writeError = true;
            return false;
        }
    }
    if (ent->m_dataEntries.empty()) {
        for (const auto& handleValue : ent->m_handleValues) {
            if (!emitHandle(handleValue.first, handleValue.second)) {
                m_writeError = true;
                return false;
            }
        }
    }
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeSun(DRW_Sun *ent) {
    const auto sunColorIsDxfFaithful = [](const DRW_Sun& sun) {
        if (sun.m_color > 256u || sun.m_color24 != -1
            || !sun.m_colorName.empty())
            return false;
        const DRW_DwgCmcColorMetadata& cmc = sun.m_colorCmc;
        if (!cmc.present)
            return true;
        if (cmc.rawIndex != 0u || cmc.flags != 0u
            || !cmc.colorName.empty() || !cmc.bookName.empty())
            return false;
        switch (cmc.method) {
        case dwgColor::BYLAYER:
            return sun.m_color == 256u;
        case dwgColor::BYBLOCK:
            return sun.m_color == 0u;
        case dwgColor::ACI:
            return sun.m_color >= 1u && sun.m_color <= 255u;
        case dwgColor::FOREGROUND:
            // Autodesk documents Foreground as the ACI foreground color 7.
            return sun.m_color == 7u;
        default:
            return false;
        }
    };
    if (ent == nullptr || !preflightTableEntry(ent)
        || !sunColorIsDxfFaithful(*ent))
        return rejectUnsupportedDxfWrite("SUN CMC color projection");

    const std::uint32_t sourceHandle = ent->handle;
    std::uint32_t handle = sourceHandle == 0u
        ? 0u : remapObjectHandle(sourceHandle);
    if (sourceHandle != 0u
        && (handle == 0u || handle == DRW::NoHandle
            || isDxfFixedOutputHandle(handle))) {
        m_writeError = true;
        return false;
    }

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (sourceHandle == 0u) {
        if (!allocateDxfHandle(handle))
            return false;
    } else if (!reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }

    if (!writer->writeString(0, "SUN")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (writer->hasWriteError()
        || !writer->writeString(100, "AcDbSun")
        || !writer->writeInt32(90, static_cast<int>(ent->m_classVersion))
        || !writer->writeBool(290, ent->m_isOn)
        || !writer->writeInt16(63, static_cast<int>(ent->m_color))
        || !writer->writeDouble(40, ent->m_intensity)
        || !writer->writeBool(291, ent->m_hasShadow)
        || !writer->writeInt32(91, ent->m_julianDay)
        || !writer->writeInt32(92, ent->m_milliseconds)
        || !writer->writeBool(292, ent->m_isDaylightSavings)
        || !writer->writeInt16(70, static_cast<int>(ent->m_shadowType))
        || !writer->writeInt16(71, static_cast<int>(ent->m_shadowMapSize))
        || !writer->writeInt16(280, static_cast<int>(ent->m_shadowSoftness)))
        return false;
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError() || !preflightDxfWrite()
        || (sourceHandle != 0u
            && !bindDxfWriteSourceObjectHandle(sourceHandle, handle))
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeScale(DRW_Scale *ent) {
    if (ent == nullptr || version < DRW::AC1014
        || ent->flag != 0
        || !std::isfinite(ent->paperUnits) || ent->paperUnits <= 0.0
        || !std::isfinite(ent->drawingUnits) || ent->drawingUnits <= 0.0
        || !preflightTableEntry(ent) || ent->handle == 0) {
        m_writeError = true;
        return false;
    }
    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0 || isDxfFixedOutputHandle(handle)
        || !reserveHandle(handle)) {
        m_writeError = true;
        return false;
    }
    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    writer->writeString(0, "SCALE");
    writer->writeString(5, toHexStr(handle));
    if (!writeTableEntryAppData(*ent))
        return false;
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    writer->writeString(100, "AcDbScale");
    writer->writeInt16(70, static_cast<int>(ent->flag));
    writer->writeUtf8String(300, ent->name);
    writer->writeDouble(140, ent->paperUnits);
    writer->writeDouble(141, ent->drawingUnits);
    writer->writeBool(290, ent->isUnitScale);
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return false;
    if (writer->hasWriteError()) {
        m_writeError = true;
        return false;
    }
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit()) {
        m_writeError = true;
        return false;
    }
    state.commit();
    return true;
}

bool dxfRW::writeDataLink(DRW_DataLink *ent) {
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0 || ent->handle == DRW::NoHandle
        || ent->m_dataAdapter.empty()
        || ent->m_customDataCount < 0
        || ent->m_customDataCount > DRW_DataLink::kMaxCustomDataCount
        || static_cast<std::size_t>(ent->m_customDataCount)
            != ent->m_customData.size()
        || ent->m_customData.size()
            > static_cast<std::size_t>(DRW_DataLink::kMaxCustomDataCount))
        return failDxfWrite();

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    const std::uint32_t hardOwner = ent->m_hardOwnerHandle == 0
        ? 0 : remapObjectHandle(ent->m_hardOwnerHandle);
    if (handle == 0 || handle == DRW::NoHandle
        || isDxfFixedOutputHandle(handle)
        || (ent->m_hardOwnerHandle != 0
            && (hardOwner == 0 || hardOwner == DRW::NoHandle))
        || !reserveHandle(handle))
        return failDxfWrite();

    std::vector<std::uint32_t> targets;
    try {
        targets.reserve(ent->m_customData.size());
        for (const DRW_DataLinkCustomData& item : ent->m_customData) {
            if (item.m_targetHandle == 0
                || item.m_targetHandle == DRW::NoHandle)
                return failDxfWrite();
            const std::uint32_t target = remapObjectHandle(item.m_targetHandle);
            if (target == 0 || target == DRW::NoHandle)
                return failDxfWrite();
            targets.push_back(target);
        }
    } catch (...) {
        return failDxfWrite();
    }

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "DATALINK")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return failDxfWrite();
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (writer->hasWriteError()
        || !writer->writeString(100, "AcDbObject")
        || !writer->writeString(100, "AcDbDataLink")
        || !writer->writeUtf8String(1, ent->m_dataAdapter)
        || !writer->writeUtf8String(300, ent->m_description)
        || !writer->writeUtf8String(301, ent->m_tooltip)
        || !writer->writeUtf8String(302, ent->m_connectionString)
        || !writer->writeInt32(90, ent->m_option)
        || !writer->writeInt32(91, ent->m_updateOption)
        || !writer->writeInt32(92, ent->m_value92)
        || !writer->writeInt16(170, ent->m_year)
        || !writer->writeInt16(171, ent->m_month)
        || !writer->writeInt16(172, ent->m_day)
        || !writer->writeInt16(173, ent->m_hour)
        || !writer->writeInt16(174, ent->m_minute)
        || !writer->writeInt16(175, ent->m_seconds)
        || !writer->writeInt16(176, ent->m_milliseconds)
        || !writer->writeInt16(177, ent->m_pathOption)
        || !writer->writeInt32(93, ent->m_value93)
        || !writer->writeUtf8String(304, ent->m_updateStatus)
        || !writer->writeInt32(94, ent->m_customDataCount))
        return failDxfWrite();

    if (!ent->m_customData.empty()) {
        if (!writer->writeString(305, "CUSTOMDATA"))
            return failDxfWrite();
        for (std::size_t index = 0; index < ent->m_customData.size(); ++index) {
            const DRW_DataLinkCustomData& item = ent->m_customData[index];
            if (!writer->writeString(330, toHexStr(targets[index]))
                || !writer->writeUtf8String(304, item.m_text))
                return failDxfWrite();
        }
        if (!writer->writeString(309, "DATAMAP_END"))
            return failDxfWrite();
    }
    if (hardOwner != 0 && !writer->writeString(360, toHexStr(hardOwner)))
        return failDxfWrite();
    if (!ent->extData.empty() && !writeExtData(ent->extData))
        return failDxfWrite();
    if (!preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

bool dxfRW::writeDataTable(DRW_DataTable *ent) {
    static constexpr std::size_t maxTextBytes = 16u * 1024u * 1024u;
    static constexpr std::size_t maxTotalTextBytes = 64u * 1024u * 1024u;
    if (version < DRW::AC1014 || !preflightTableEntry(ent)
        || ent->handle == 0u || ent->handle == DRW::NoHandle
        || ent->flags < std::numeric_limits<std::int16_t>::min()
        || ent->flags > std::numeric_limits<std::int16_t>::max()
        || ent->columns.size() > dwgSafety::MaxOwnedObjectCount
        || !ent->isDxfPayloadWritable())
        return failDxfWrite();

    std::size_t totalTextBytes = 0u;
    const auto safeText = [&totalTextBytes](const UTF8STRING& value) {
        if (value.size() > maxTextBytes
            || value.size() > maxTotalTextBytes - totalTextBytes
            || !isSafeDxfRecordText(value))
            return false;
        totalTextBytes += value.size();
        return true;
    };
    if (!safeText(ent->tableName))
        return failDxfWrite();

    std::vector<std::uint32_t> outputRowHandles;
    try {
        std::size_t cellCount = 0u;
        for (const auto& column : ent->columns) {
            if (!safeText(column.text)
                || column.rows.size() > dwgSafety::MaxOwnedObjectCount
                || column.rows.size()
                    > dwgSafety::MaxOwnedObjectCount - cellCount)
                return failDxfWrite();
            cellCount += column.rows.size();
            if (column.type == 6) {
                for (const auto& row : column.rows)
                    if (!safeText(row.dataString))
                        return failDxfWrite();
            }
        }
        outputRowHandles.reserve(ent->rowHandles.size());
        std::set<std::uint32_t> uniqueTargets;
        const std::uint32_t handle = remapObjectHandle(ent->handle);
        for (const std::uint32_t sourceTarget : ent->rowHandles) {
            const std::uint32_t target = remapObjectHandle(sourceTarget);
            if (target == 0u || target == DRW::NoHandle || target == handle
                || target == remapObjectHandle(
                    static_cast<std::uint32_t>(ent->parentHandle))
                || !uniqueTargets.insert(target).second)
                return failDxfWrite();
            outputRowHandles.push_back(target);
        }
    } catch (...) {
        return failDxfWrite();
    }

    const std::uint32_t handle = remapObjectHandle(ent->handle);
    if (handle == 0u || handle == DRW::NoHandle
        || isDxfFixedOutputHandle(handle) || !reserveHandle(handle))
        return failDxfWrite();

    RecordStateScope state(*this, ent);
    DxfWriterRecordScope record(*writer);
    if (!writer->writeString(0, "DATATABLE")
        || !writer->writeString(5, toHexStr(handle))
        || !writeTableEntryAppData(*ent))
        return failDxfWrite();
    writeObjectOwner(static_cast<std::uint32_t>(ent->parentHandle));
    if (writer->hasWriteError()
        || !writer->writeString(100, "AcDbDataTable")
        || !writer->writeInt16(70, ent->flags)
        || !writer->writeInt32(90, ent->columnCount)
        || !writer->writeInt32(91, ent->rowCount)
        || !writer->writeUtf8String(1, ent->tableName))
        return failDxfWrite();

    for (const auto& column : ent->columns) {
        if (!writer->writeInt32(92, column.type)
            || !writer->writeUtf8String(2, column.text))
            return failDxfWrite();
        for (const auto& row : column.rows) {
            const bool written = column.type == 1
                ? writer->writeInt32(93, row.dataLong)
                : column.type == 2
                    ? writer->writeDouble(40, row.dataDouble)
                    : writer->writeUtf8String(3, row.dataString);
            if (!written)
                return failDxfWrite();
        }
    }
    for (const std::uint32_t target : outputRowHandles)
        if (!writer->writeString(360, toHexStr(target)))
            return failDxfWrite();
    if ((!ent->extData.empty() && !writeExtData(ent->extData))
        || !preflightDxfWrite()
        || !bindDxfWriteSourceObjectHandle(ent->handle, handle)
        || !record.commit())
        return failDxfWrite();
    state.commit();
    return true;
}

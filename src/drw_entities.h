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

struct DRW_MeshPropertyOverride {
    std::int32_t subEntityMarker = 0;
    std::vector<std::int32_t> propertyTypes;
};

namespace DRW {

   //! Entity's type.
    enum ETYPE {
        E3DFACE,
        E3DSOLID,
//        ACAD_PROXY_ENTITY,
        ARC,
        ATTDEF,
        ATTRIB,
        BLOCK,// and ENDBLK
        BODY,
        CIRCLE,
        DIMENSION,
        DIMALIGNED,
        DIMLINEAR,
        DIMRADIAL,
        DIMDIAMETRIC,
        DIMANGULAR,
        DIMANGULAR3P,
        DIMORDINATE,
        DIMARC,
        ELLIPSE,
        HATCH,
        HELIX,
        IMAGE,
        INSERT,
        LEADER,
        LIGHT,
        LINE,
        LWPOLYLINE,
        MESH,
        MLINE,
//        MLEADERSTYLE,
        MLEADER,
        MTEXT,
        OLE2FRAME,
        POINT,
        POLYLINE,
        RAY,
        REGION,
        SECTION,
        SEQEND,
        SHAPE,
        SOLID,
        SPLINE,
//        SURFACE, //encrypted proprietary data can be four types
        TABLE,
        TEXT,
        TOLERANCE,
        DXF_TRACE,
        UNDERLAY,
        VERTEX,
        VIEWPORT,
        WIPEOUT,
        XLINE,
        MPOLYGON,
        POINTCLOUD,
        POINTCLOUDEX,
        PLANESURFACE,
        EXTRUDEDSURFACE,
        REVOLVEDSURFACE,
        SWEPTSURFACE,
        LOFTEDSURFACE,
        NURBSURFACE,
        OLEFRAME,
        NAVISWORKSMODEL,
        UNKNOWN,
        CAMERA,
        GEOPOSITIONMARKER,
        PROXYENTITY,
        //! Modern custom-class 3DLINE (DWG type 1162).
        THREEDLINE
    };

}
//only in DWG: MINSERT, 5 types of vertex, 4 types of polylines: 2d, 3d, pface & mesh
//shape, dictionary, MLEADER, MLEADERSTYLE

//! Source provenance for the common entity proxy-graphics byte cache.
//! This is deliberately separate from DRW_ProxyEntity's raw-record carrier.
enum class DRW_ProxyGraphicsOrigin : std::uint8_t {
    Unspecified,
#ifndef None
    //! Source-compatible spelling when the X11 None macro is not active.
    None = Unspecified,
#endif
    CallerSupplied,
    ParsedDxf,
    ParsedDwg
};

enum class DRW_ProxyGraphicsEncoding : std::uint8_t {
    Unknown,
    DxfAscii,
    DxfBinary,
    DwgBitStream
};

struct DRW_ProxyGraphicsProvenance {
    DRW_ProxyGraphicsOrigin origin{DRW_ProxyGraphicsOrigin::Unspecified};
    DRW_ProxyGraphicsEncoding encoding{DRW_ProxyGraphicsEncoding::Unknown};
    DRW::Version sourceVersion{DRW::UNKNOWNV};
    std::string sourceCodePage;
    int countCode{0}; // 92/160 in DXF; zero denotes DWG's binary count.
    std::uint64_t declaredByteCount{0};
    bool replayAuthorized{false};
    bool resourceIndicesRemappedForDxf{false};
};

class dwgBufferW;
class DrwEntityEncodeTestAccess;  // test-only friend; defined in
                                  // dwg_entity_encode_round_trip_tests.cpp
class DrwDataStorageTestAccess;   // test-only friend; defined in
                                  // datastorage_tests.cpp
class DrwVisibilityTestAccess;    // test-only friend; defined in
                                  // dwg_visibility_read_tests.cpp
class DwgPolylineTraceTestAccess; // test-only friend; defined in
                                  // dwg_safety_tests.cpp
class DxfAcisCarrierTestAccess;   // test-only retained-owner inspection
class DwgModelerHistoryFieldTestAccess; // test-only bounded History H parser
class DxfDimensionDstyleTestAccess; // test-only DIMENSION projection checks
class DrwMLeaderProxyTestAccess; // test-only parsed-provenance proxy controls
class DrwBlockStateTestAccess;       // test-only BLOCK reset-state checks

#define SETENTFRIENDS  friend class dxfRW; \
                       friend class dwgReader; \
                       friend class dwgRW; \
                       friend class dwgWriter15; \
                       friend class dwgWriter24; \
                       friend class DrwEntityEncodeTestAccess; \
                       friend class DrwDataStorageTestAccess; \
                       friend class DrwVisibilityTestAccess; \
                       friend class DwgPolylineTraceTestAccess; \
                       friend class DxfAcisCarrierTestAccess; \
                       friend class DwgModelerHistoryFieldTestAccess; \
                       friend class DrwMLeaderProxyTestAccess;

//! Base class for entities
/*!
*  Base class for entities
*  @author Rallaz
*/
class DRW_Entity {
    SETENTFRIENDS
    friend class dxfAttdef::Decoder;
    friend class dxfCompound::Decoder;
public:
    //initializes default values
	DRW_Entity() = default;
	DRW_Entity(const DRW_Entity& rhs);
	DRW_Entity& operator=(const DRW_Entity& rhs);
	DRW_Entity(DRW_Entity&&) noexcept = default;
	DRW_Entity& operator=(DRW_Entity&&) noexcept = default;
	virtual ~DRW_Entity() = default;

	void reset() {
		extData.clear();
		appData.clear();
		m_dxfRetainedStringLease.reset();
		m_dxfRetainedCommonStringBytes.fill(0u);
		handle = DRW::NoHandle;
		parentHandle = DRW::NoHandle;
		space = DRW::ModelSpace;
		layer = "0";
		lineType = "BYLAYER";
		material = DRW::MaterialByLayer;
		color = DRW::ColorByLayer;
		lWeight = DRW_LW_Conv::widthByLayer;
		ltypeScale = 1.0;
		visible = true;
		numProxyGraph = 0;
		proxyGraphics.clear();
		m_proxyGraphicsProvenance = DRW_ProxyGraphicsProvenance{};
		color24 = -1;
		colorName.clear();
		transparency = DRW::Opaque;
		plotStyle = DRW::DefaultPlotStyle;
		shadow = DRW::CastAndReceieveShadows;
		shadowHandle = 0;
		fullVisualStyleHandle = 0;
		faceVisualStyleHandle = 0;
		edgeVisualStyleHandle = 0;
		reactorHandles.clear();
		xDictHandle = 0;
		pendingAppIdResolutions.clear();
		pendingLayerRefResolutions.clear();
		dwgEedAppIdWriteRefs.clear();
		dwgEedLayerWriteRefs.clear();
		dwgEedCodePage = 30;
		haveExtrusion = false;
		hasDataStorageRecord = false;
		dataStorageHandle = 0;
		dataStorageHandleKey.clear();
		dataStorageData.clear();
		dataStorageSegmentIndex = 0;
		dataStorageSchemaIndex = 0;
		hasDataStoragePayloadMarker = false;
		dataStoragePayloadMarkerOffset = 0;
		dataStoragePayloadMarkerLength = 0;
		dataStoragePayloadMarkerSection.clear();
		hasDsData = 0;
		haveNextLinks = 0;
		plotFlags = 0;
		ltFlags = 0;
		materialFlag = 0;
		shadowFlag = 0;
		hasFullVisualStyle = 0;
		hasFaceVisualStyle = 0;
		hasEdgeVisualStyle = 0;
		hasAcDbColorH = false;
		acDbColorHandle = 0;
		lTypeH = dwgHandle{};
		layerH = dwgHandle{};
		nextEntLink = 0;
		prevEntLink = 0;
		ownerHandle = false;
		xDictFlag = 0;
		numReactors = 0;
		commonLinkTailValidated = false;
		objSize = 0;
		dwgDataEndBit = 0;
		oType = 0;
		curr.reset();
		currCoordMask = 0;
	}

	// Copies published by compound entities retain decoded entity metadata;
	// only the parser's transient cursor must be discarded.
	void clearParserCursor() { curr.reset(); currCoordMask = 0; }

    virtual void applyExtrusion() = 0;

protected:
    //parses dxf pair to read entity
    virtual bool parseCode(int code, const std::unique_ptr<dxfReader>& reader);
    // Retain a parsed derived string field with the entity's shared DXF
    // owner lease. Each field supplies its own live-byte counter so replacing
    // a value charges the transient peak, not every historical spelling.
    bool replaceDxfRetainedStringField(
        const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
        std::string& destination, std::string value);
    bool replaceDxfRetainedStringField(
        const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
        std::string& destination, std::string value,
        DxfReadRetainedReservation& reservation);
    // Append a parsed string to one aggregate vector field while charging the
    // same shared lease used by scalar string destinations.
    bool appendDxfRetainedStringField(
        const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
        std::vector<std::string>& destination, std::string value);
    // Replace a parsed string owner's byte charge when its storage is mirrored
    // or otherwise cannot be represented by a single string destination.
    bool replaceDxfRetainedStringBytes(
        const std::unique_ptr<dxfReader>& reader, std::size_t& ownerBytes,
        std::size_t newOwnerBytes);
    // Release one aggregate field's logical charge before clearing/replacing
    // its backing values.
    bool releaseDxfRetainedStringBytes(std::size_t& ownerBytes);
    //calculates extrusion axis (normal vector)
    void calculateAxis(DRW_Coord extPoint);
    //apply extrusion to @extPoint and return data in @point
    void extrudePoint(DRW_Coord extPoint, DRW_Coord *point);
    LIBDXFRW_NODISCARD virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0)=0;
    //parses dwg common start part to read entity
    LIBDXFRW_NODISCARD virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, dwgBuffer* strBuf, std::uint32_t bs=0);
    // Parse the common header with an independent R2007+ string cursor so
    // derived readers receive the exact detached-string boundary.
    LIBDXFRW_NODISCARD bool parseDwgCommon(DRW::Version version, dwgBuffer *buf,
                                      std::uint32_t bs=0);
    //parses dwg common handles part to read entity
    LIBDXFRW_NODISCARD bool parseDwgEntHandle(
        DRW::Version version, dwgBuffer *buf,
        bool resetHandleStream = true,
        std::uint64_t handleEndBit = (std::numeric_limits<std::uint64_t>::max)());

    // Writer-side inverses of parseDwg / parseDwgEntHandle.  Support
    // AC1015, AC1018, and AC1024 (R2010).  For AC1024, strBuf receives
    // string data (TV/TU) and handleBuf receives the handle stream; both
    // are null for AC1015/AC1018 (single-buffer encoding).
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                            dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr)
        { (void)version; (void)buf; (void)bs; (void)strBuf; (void)handleBuf; return false; }
    // Emits dwg common start part for an entity.  strBuf only used for
    // AC1024+ string-separation mode; pass nullptr for AC1015/AC1018.
    bool encodeDwgCommon(DRW::Version version, dwgBufferW *buf,
                         dwgBufferW *strBuf=nullptr);
    // Emits dwg common handles part.  handleBuf receives handles for
    // AC1024+; pass nullptr for AC1015/AC1018 (handles go to buf).
    bool encodeDwgEntHandle(DRW::Version version, dwgBufferW *buf,
                            dwgBufferW *handleBuf=nullptr);

    //parses dxf 102 groups to read entity
    bool parseDxfGroups(int code, const std::unique_ptr<dxfReader>& reader);

public:
	enum DRW::ETYPE eType = DRW::UNKNOWN;     /*!< enum: entity type, code 0 */
	std::uint32_t handle = DRW::NoHandle;            /*!< entity identifier, code 5 */
    std::list<std::list<DRW_Variant> > appData; /*!< list of application data, code 102 */
	std::uint32_t parentHandle = DRW::NoHandle;      /*!< Soft-pointer ID/handle to owner BLOCK_RECORD object, code 330 */
	DRW::Space space = DRW::ModelSpace;          /*!< space indicator, code 67*/
	UTF8STRING layer = "0";          /*!< layer name, code 8 */
	UTF8STRING lineType = "BYLAYER";       /*!< line type, code 6 */
	std::uint32_t material = DRW::MaterialByLayer;          /*!< hard pointer id to material object, code 347 */
	int color = DRW::ColorByLayer;                 /*!< entity color, code 62 */
	enum DRW_LW_Conv::lineWidth lWeight = DRW_LW_Conv::widthByLayer; /*!< entity lineweight, code 370 */
	double ltypeScale = 1.0;         /*!< linetype scale, code 48 */
	bool visible = true;              /*!< entity visibility, code 60 */
	int numProxyGraph = 0;         /*!< Number of bytes in proxy graphics, code 92 */
    std::string proxyGraphics; /*!< proxy graphics bytes, code 310 */
    //! Inspect whether the cache is parsed or caller-authored and its source
    //! wire profile. This does not imply the bytes are safe to replay.
    const DRW_ProxyGraphicsProvenance& proxyGraphicsProvenance() const noexcept {
        return m_proxyGraphicsProvenance;
    }
    //! Explicitly acknowledge that the current public cache bytes are fresh,
    //! complete, and appropriate for replay. Revoke before editing; after an
    //! edit, re-authorize only after checking the cache again. Writers never
    //! replay this cache without explicit authorization. The bounded LIGHT
    //! DXF preview route requires parsed AC1027 provenance and same-revision
    //! output; authorization does not detect later geometry or cache changes.
    bool authorizeProxyGraphicsReplay() {
        return authorizeProxyGraphicsReplay(
            m_proxyGraphicsProvenance.sourceVersion,
            m_proxyGraphicsProvenance.sourceCodePage);
    }
    //! Caller-authored bytes must explicitly identify the DXF source profile
    //! whose proxy-graphics grammar/codepage they use. Parsed bytes can only
    //! be acknowledged against their captured profile.
    bool authorizeProxyGraphicsReplay(
            DRW::Version sourceVersion,
            const std::string& sourceCodePage) {
        if (numProxyGraph <= 0 || proxyGraphics.empty()
            || proxyGraphics.size() != static_cast<std::size_t>(numProxyGraph)
            || sourceVersion < DRW::AC1012 || sourceVersion > DRW::AC1032
            || sourceCodePage.empty())
            return false;
        const int expectedCountCode = sourceVersion >= DRW::AC1024 ? 160 : 92;

        if (m_proxyGraphicsProvenance.origin
                == DRW_ProxyGraphicsOrigin::Unspecified) {
            m_proxyGraphicsProvenance.origin =
                DRW_ProxyGraphicsOrigin::CallerSupplied;
            m_proxyGraphicsProvenance.encoding =
                DRW_ProxyGraphicsEncoding::Unknown;
            m_proxyGraphicsProvenance.sourceVersion = sourceVersion;
            m_proxyGraphicsProvenance.sourceCodePage = sourceCodePage;
            m_proxyGraphicsProvenance.countCode = expectedCountCode;
            m_proxyGraphicsProvenance.declaredByteCount = proxyGraphics.size();
        } else if (m_proxyGraphicsProvenance.origin
                   == DRW_ProxyGraphicsOrigin::CallerSupplied) {
            m_proxyGraphicsProvenance.sourceVersion = sourceVersion;
            m_proxyGraphicsProvenance.sourceCodePage = sourceCodePage;
            m_proxyGraphicsProvenance.countCode = expectedCountCode;
            m_proxyGraphicsProvenance.declaredByteCount = proxyGraphics.size();
        } else if (m_proxyGraphicsProvenance.sourceVersion != sourceVersion
                   || m_proxyGraphicsProvenance.sourceCodePage
                       != sourceCodePage
                   || m_proxyGraphicsProvenance.countCode
                       != expectedCountCode
                   || m_proxyGraphicsProvenance.declaredByteCount
                       != proxyGraphics.size()) {
            return false;
        }
        m_proxyGraphicsProvenance.replayAuthorized = true;
        m_proxyGraphicsProvenance.resourceIndicesRemappedForDxf = false;
        return true;
    }
    //! Authorize an unchanged DWG ACAD_PROXY_ENTITY cache, or the bounded
    //! AC1024/AC1027/AC1032 WIPEOUT preview profile, for same-revision DXF transport.
    //! The caller must revoke and re-authorize after any cache or associated
    //! geometry edit; the writer does not automatically detect such edits.
    //! DWG proxy bytes have no source DXF code page or DXF count group here.
    bool authorizeParsedDwgProxyGraphicsReplay() noexcept {
        const DRW_ProxyGraphicsProvenance& provenance =
            m_proxyGraphicsProvenance;
        if (provenance.origin != DRW_ProxyGraphicsOrigin::ParsedDwg
            || provenance.encoding != DRW_ProxyGraphicsEncoding::DwgBitStream
            || provenance.sourceVersion < DRW::AC1018
            || provenance.sourceVersion > DRW::AC1032
            || !provenance.sourceCodePage.empty()
            || provenance.countCode != 0
            || numProxyGraph <= 0 || proxyGraphics.empty()
            || proxyGraphics.size() != static_cast<std::size_t>(numProxyGraph)
            || provenance.declaredByteCount != proxyGraphics.size())
            return false;
        m_proxyGraphicsProvenance.replayAuthorized = true;
        m_proxyGraphicsProvenance.resourceIndicesRemappedForDxf = false;
        return true;
    }
    //! A bounded AC1021 MLEADER projection may remap its DWG cache's resource
    //! indices to the exact destination DXF table order before authorization.
    //! The caller must validate the complete proxy stream and every mapping.
    bool authorizeRemappedDwgMLeaderProxyGraphicsReplay() noexcept {
        DRW_ProxyGraphicsProvenance& provenance =
            m_proxyGraphicsProvenance;
        if (eType != DRW::MLEADER
            || provenance.origin != DRW_ProxyGraphicsOrigin::ParsedDwg
            || provenance.encoding != DRW_ProxyGraphicsEncoding::DwgBitStream
            || provenance.sourceVersion != DRW::AC1021
            || !provenance.sourceCodePage.empty()
            || provenance.countCode != 0
            || numProxyGraph <= 0 || proxyGraphics.empty()
            || proxyGraphics.size() != static_cast<std::size_t>(numProxyGraph))
            return false;
        provenance.countCode = 92;
        provenance.declaredByteCount = proxyGraphics.size();
        provenance.resourceIndicesRemappedForDxf = true;
        provenance.replayAuthorized = true;
        return true;
    }
    void revokeProxyGraphicsReplayAuthorization() noexcept {
        m_proxyGraphicsProvenance.replayAuthorized = false;
    }
	int color24 = -1;               /*!< 24-bit color, code 420 */
    std::string colorName;     /*!< color name, code 430 */
	int transparency = DRW::Opaque;          /*!< normalized ENC alpha_raw; DXF group-440 is converted at I/O boundaries */
	int plotStyle = DRW::DefaultPlotStyle;             /*!< hard pointer id to plot style object, code 390 */
	DRW::ShadowMode shadow = DRW::CastAndReceieveShadows;    /*!< shadow mode, code 284 */
    std::uint32_t shadowHandle{0}; /*!< R2007+ shadow object handle when shadow mode is IgnoreShadows */
    std::uint32_t fullVisualStyleHandle{0}; /*!< R2010+ full visual-style ref, ODA §20.4.2 (DWG-only) */
    std::uint32_t faceVisualStyleHandle{0}; /*!< R2010+ face visual-style ref */
    std::uint32_t edgeVisualStyleHandle{0}; /*!< R2010+ edge visual-style ref */
    std::vector<std::uint32_t> reactorHandles; /*!< persisted reactor handles (ODA §20.4.2); DWG round-trip (Phase 2a) */
    std::uint32_t xDictHandle = 0;          /*!< extension-dictionary handle (ODA §20.4.2); DWG round-trip (Phase 2a) */

    //! AC1027+ AcDb:AcDsPrototype_1b payload linkage. The raw entity body
    //! remains available in its existing fields; these fields identify and
    //! expose the matching DataStorage record without interpreting SAT/SAB.
    bool hasDataStorageRecord = false;
    std::uint64_t dataStorageHandle = 0;
    UTF8STRING dataStorageHandleKey;
    std::vector<std::uint8_t> dataStorageData;
    std::uint32_t dataStorageSegmentIndex = 0;
    std::uint32_t dataStorageSchemaIndex = 0;
    bool hasDataStoragePayloadMarker = false;
    std::uint32_t dataStoragePayloadMarkerOffset = 0;
    std::uint32_t dataStoragePayloadMarkerLength = 0;
    UTF8STRING dataStoragePayloadMarkerSection;

    //! AC1027+ common entity header bit advertising a DataStorage payload.
    LIBDXFRW_NODISCARD bool hasDataStorageBinaryData() const noexcept {
        return hasDsData != 0;
    }

    //! Set the AC1027+ common entity DataStorage payload bit.
    void setHasDataStorageBinaryData(bool value) noexcept {
        hasDsData = value ? 1 : 0;
    }

    //! Values decoded from the common DWG entity handle tail.
    LIBDXFRW_NODISCARD std::int32_t dwgReactorCount() const noexcept {
        return numReactors;
    }
    LIBDXFRW_NODISCARD std::uint8_t dwgXDictionaryFlag() const noexcept {
        return xDictFlag;
    }
    LIBDXFRW_NODISCARD bool hasDwgCommonLinkTail() const noexcept {
        return commonLinkTailValidated;
    }

    //! Access the DWG-only common-header layer/linetype handles. These are
    //! public only to let embedded entities retain their independent handle
    //! stream; ordinary DXF callers should use layer and lineType instead.
    LIBDXFRW_NODISCARD std::uint32_t dwgLayerHandle() const noexcept {
        return layerH.ref;
    }
    LIBDXFRW_NODISCARD std::uint64_t dwgLayerHandle64() const noexcept {
        return layerH.ref64;
    }
    LIBDXFRW_NODISCARD std::uint8_t dwgLayerHandleRole() const noexcept {
        return layerH.rawCode;
    }
    void setDwgLayerHandle(std::uint32_t ref) noexcept {
        layerH.ref = ref;
        layerH.ref64 = ref;
        layerH.code = ref == 0 ? 0 : 5;
        layerH.rawCode = ref == 0 ? 0 : DRW::DwgHardPointer;
    }
    void setDwgLayerHandleWireState(std::uint32_t resolvedRef,
                                    std::uint64_t rawRef,
                                    std::uint8_t role) noexcept {
        layerH.ref = resolvedRef;
        layerH.ref64 = rawRef;
        layerH.code = resolvedRef == 0 ? 0 : 5;
        layerH.rawCode = role;
    }
    LIBDXFRW_NODISCARD std::uint32_t dwgLinetypeHandle() const noexcept {
        return lTypeH.ref;
    }
    void setDwgLinetypeHandle(std::uint32_t ref) noexcept {
        lTypeH.ref = ref;
        lTypeH.ref64 = ref;
        lTypeH.code = ref == 0 ? 0 : DRW::DwgHardPointer;
        lTypeH.rawCode = ref == 0 ? 0 : DRW::DwgHardPointer;
        lTypeH.size = 0;
        // Clearing an explicit reference returns selection to the linetype
        // name/default; keep an already explicit BYBLOCK/CONTINUOUS flag.
        if (ref == 0 && ltFlags == 3u)
            ltFlags = 0u;
    }
    LIBDXFRW_NODISCARD bool hasDwgAcDbColorHandle() const noexcept {
        return hasAcDbColorH;
    }
    LIBDXFRW_NODISCARD std::uint32_t dwgAcDbColorHandle() const noexcept {
        return acDbColorHandle;
    }
    void setDwgAcDbColorHandle(bool present, std::uint32_t ref) noexcept {
        hasAcDbColorH = present;
        acDbColorHandle = ref;
    }

	bool haveExtrusion = false;        /*!< extrusion present; DRW_Dimension also uses false after applyExtrusion() to mark its OCS points as WCS */
    // Ordered typed XDATA: strings1000/1001/1003 are semantic UTF-8;
    // controls1002, binary1004 and handle1005 retain their distinct roles.
	std::vector<std::shared_ptr<DRW_Variant>> extData; /*!< FIFO list of extended data, codes 1000 to 1071*/

    /*!< Pending DWG-EED handle resolutions, populated by parseDwg() and
     *   drained by dwgReader::parseAttribs(). Each entry records the
     *   index of a placeholder variant in @ref extData that needs to be
     *   replaced with a name resolved from the appid / layer maps. */
    struct PendingHandleRef {
        size_t indexInExtData{0};
        std::uint32_t handleRef{0};
        std::uint64_t rawHandleRef{0};
        bool useRawHandleRef{false};
    };
    std::vector<PendingHandleRef> pendingAppIdResolutions;
    std::vector<PendingHandleRef> pendingLayerRefResolutions;

    // Encode the common DWG EED stream used by entities and table records.
    LIBDXFRW_NODISCARD static bool encodeDwgEed(
        DRW::Version version, const std::vector<DRW_Variant*>& extData,
        const std::vector<PendingHandleRef>& appIdRefs,
        const std::vector<PendingHandleRef>& layerRefs,
        std::uint16_t codePage, dwgBufferW& output);

protected: //only for read dwg
    std::uint8_t haveNextLinks = 0; //R13..R2002 nolinks (no prev/next chain when 1) //B
    std::uint8_t hasDsData = 0; //R2013+ has_ds_data: 1 advertises inline ACIS SAB datastore //B
    std::uint8_t plotFlags = 0; //presence of plot style //BB
    std::uint8_t ltFlags = 0; //presence of linetype handle //BB
    std::uint8_t materialFlag = 0; //presence of material handle //BB
    std::uint8_t shadowFlag = 0; //R2007+ shadow mode 0..3 (cast/receive/both/ignore) //RC
    std::uint8_t hasFullVisualStyle{0}; //R2010+ full visual-style handle present //B
    std::uint8_t hasFaceVisualStyle{0}; //R2010+ face visual-style handle present //B
    std::uint8_t hasEdgeVisualStyle{0}; //R2010+ edge visual-style handle present //B
    bool   hasAcDbColorH{false};  //ENC flag 0x40 set: AcDbColor handle in hdl_dat
    std::uint32_t acDbColorHandle{0};   //resolved offset handle if hasAcDbColorH
    dwgHandle lTypeH;
    dwgHandle layerH;
	std::uint32_t nextEntLink = 0;
	std::uint32_t prevEntLink = 0;
	bool ownerHandle = false;

	std::uint8_t xDictFlag = 0;
	std::int32_t numReactors = 0; //
	bool commonLinkTailValidated = false;
	std::uint32_t objSize {0};  //RL 32bits object data size in bits
	// End of the common/entity data portion. R2007+ stores the string stream
	// after this boundary but still includes it in objSize.
    std::uint64_t dwgDataEndBit = 0;
    std::int16_t oType {0};
	// Writer-only EED name resolutions. They are rebuilt by dwgWriter15 for
	// every output entity after APPID/LAYER table handles are known.
	std::vector<PendingHandleRef> dwgEedAppIdWriteRefs;
	std::vector<PendingHandleRef> dwgEedLayerWriteRefs;
	std::uint16_t dwgEedCodePage {30};

    // Copy entity-owned XDATA variants instead of retaining the source's
    // shared_ptr instances. Parser-side EED resolution can mutate a variant
    // after a model has been copied, so copied entities must not share it.
    void copyExtDataFrom(const DRW_Entity& source);

private:
	friend class DRW_Surface;
	friend class DRW_ModelerGeometry;
    friend class DRW_Table; // aggregate Value retention uses the shared lease
	void init(DRW_Entity const& rhs);
	DRW_Coord extAxisX;
	DRW_Coord extAxisY;
	std::shared_ptr<DRW_Variant> curr;
    std::uint8_t currCoordMask{0}; // transient X/Y/Z presence for one XDATA tuple
    enum class DxfRetainedCommonString : std::size_t {
        Layer,
        LineType,
        ColorName
    };
    // Shared accounting for 102 appData strings and parsed common text fields.
    std::shared_ptr<DxfReadRetainedLease> m_dxfRetainedStringLease;
    std::array<std::size_t, 3> m_dxfRetainedCommonStringBytes{};
    DRW_ProxyGraphicsProvenance m_proxyGraphicsProvenance;
};

//! Typed metadata carrier for an ACAD_PROXY_ENTITY (DWG type 498).
//! The opaque entity body remains available for same-version raw replay.
class DRW_ProxyEntity : public DRW_Entity {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgType = 498;

    DRW_ProxyEntity() {
        eType = DRW::PROXYENTITY;
    }

    void applyExtrusion() override {}

protected:
    bool parseDwg(DRW::Version version, dwgBuffer *buf,
                  std::uint32_t bs = 0) override;

public:
    // DXF proxy metadata (codes 90/91/92/93/94/95/96/160/161/162/70).
    // The raw DXF entity remains the authoritative replay representation.
    bool m_hasProxyClassId = false;
    std::int32_t m_proxyClassId = 0;
    bool m_hasProxyCarrierId = false;
    std::int32_t m_proxyCarrierId = 0;
    UTF8STRING m_proxySubclass;
    bool m_hasProxyDrawingFormat = false;
    std::uint32_t m_proxyDrawingFormat = 0;
    std::uint16_t m_proxyDwgVersion = 0;
    std::uint16_t m_proxyMaintenanceVersion = 0;
    bool m_hasFromDxf = false;
    bool m_fromDxf = false;
    bool m_hasProxyGraphicsByteSize = false;
    std::uint64_t m_proxyGraphicsByteSize = 0;
    bool m_hasEntityDataBitSize = false;
    std::vector<std::uint8_t> m_entityData;
    std::uint32_t m_entityDataBitSize = 0;
    bool m_hasUnknownDataByteSize = false;
    std::uint64_t m_unknownDataByteSize = 0;
    std::vector<std::uint8_t> m_unknownData;
    std::vector<DRW_ProxyObjectIdRef> m_objectIdRefs;
};


//! Class to handle point entity
/*!
*  Class to handle point entity
*  @author Rallaz
*/
class DRW_Point : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_Point() {
        eType = DRW::POINT;
        basePoint.z = extPoint.x = extPoint.y = 0;
        extPoint.z = 1;
        thickness = 0;
    }

    virtual void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    DRW_Coord basePoint;      /*!<  base point, code 10, 20 & 30 */
    double thickness;         /*!< thickness, code 39 */
    DRW_Coord extPoint;       /*!<  Dir extrusion normal vector, code 210, 220 & 230 */
    double xAxisAngle = 0.0;  /*!< angle of X axis for UCS in effect, code 50, radians */
};

//! Class to handle line entity
/*!
*  Class to handle line entity
*  @author Rallaz
*/
class DRW_Line : public DRW_Point {
    SETENTFRIENDS
public:
    DRW_Line() {
        eType = DRW::LINE;
        secPoint.z = 0;
    }

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    //! Exact AC1024 selected planar frame evidence, not graph or export proof.
    //! The source and publication must belong to the same completed import.
    LIBDXFRW_NODISCARD bool matchesAc1024PlanarDwgSourceExact(
        const DRW_DwgAc1024PlanarSource &source,
        const DRW_DwgFramePublication &publication) const noexcept;
    DRW_Coord secPoint;        /*!< second point, code 11, 21 & 31 */
};

//! Class to handle the modern custom-class 3DLINE entity.
//!
//! Its DWG body is distinct from LINE: all three coordinates of the start,
//! end, and extrusion vectors, followed by thickness, are raw doubles.
class DRW_3DLine : public DRW_Line {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 562;

    DRW_3DLine() {
        eType = DRW::THREEDLINE;
    }

protected:
    LIBDXFRW_NODISCARD bool parseDwg(DRW::Version version, dwgBuffer *buf,
                                std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                                 std::uint32_t bs=0,
                                 dwgBufferW *strBuf=nullptr,
                                 dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle ray entity
/*!
*  Class to handle ray entity
*  @author Rallaz
*/
class DRW_Ray : public DRW_Line {
    SETENTFRIENDS
public:
    DRW_Ray() {
        eType = DRW::RAY;
    }
protected:
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle xline entity
/*!
*  Class to handle xline entity
*  @author Rallaz
*/
class DRW_Xline : public DRW_Ray {
public:
    DRW_Xline() {
        eType = DRW::XLINE;
    }
};

//! Class to handle circle entity
/*!
*  Class to handle circle entity
*  @author Rallaz
*/
class DRW_Circle : public DRW_Point {
    SETENTFRIENDS
public:
    DRW_Circle() {
        eType = DRW::CIRCLE;
    }

    virtual void applyExtrusion() override;

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    double radious = 0.0;           /*!< radius, code 40 */
};

//! Class to handle arc entity
/*!
*  Class to handle arc entity
*  @author Rallaz
*/
class DRW_Arc : public DRW_Circle {
    SETENTFRIENDS
public:
    DRW_Arc() {
        eType = DRW::ARC;
        isccw = 1;
    }

    virtual void applyExtrusion() override;

    //! center point in OCS
    const DRW_Coord & center() { return basePoint; }
    //! the radius of the circle
    double radius() { return radious; }
    //! start angle in radians
    double startAngle() { return staangle; }
    //! end angle in radians
    double endAngle() { return endangle; }
    //! thickness
    double thick() { return thickness; }
    //! extrusion
    const DRW_Coord & extrusion() { return extPoint; }

protected:
    //! interpret code in dxf reading process or dispatch to inherited class
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    //! interpret dwg data (was already determined to be part of this object)
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    double staangle = 0.0;      /*!< start angle, code 50 in radians*/
    double endangle = 0.0;      /*!< end angle, code 51 in radians */
    int isccw;                  /*!< is counter clockwise arc?, only used in hatch, code 73 */
};

//! Class to handle ellipse entity
/*!
*  Class to handle ellipse and elliptic arc entity
*  Note: start/end parameter are in radians for ellipse entity but
*  for hatch boundary are in degrees
*  @author Rallaz
*/
class DRW_Ellipse : public DRW_Line {
    SETENTFRIENDS
public:
    DRW_Ellipse() {
        eType = DRW::ELLIPSE;
        isccw = 1;
    }

    void toPolyline(DRW_Polyline *pol, int parts = 128);
    virtual void applyExtrusion() override;

protected:
    //! interpret code in dxf reading process or dispatch to inherited class
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    //! interpret dwg data (was already determined to be part of this object)
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

private:
    void correctAxis();

public:
    double ratio = 1.0;  /*!< ratio, code 40 */
    double staparam = 0.0;     /*!< start parameter, code 41, 0.0 for full ellipse*/
    double endparam = 0.0;     /*!< end parameter, code 42, 2*PI for full ellipse */
    int isccw;           /*!< is counter clockwise arc?, only used in hatch, code 73 */
};

//! Class to handle trace entity
/*!
*  Class to handle trace entity
*  @author Rallaz
*/
class DRW_Trace : public DRW_Line {
    SETENTFRIENDS
public:
    DRW_Trace() {
        eType = DRW::DXF_TRACE;
        thirdPoint.z = 0;
        fourPoint.z = 0;
    }

    virtual void applyExtrusion() override;

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    // DWG SOLID/TRACE uses basePoint.z as a shared native OCS elevation.
    // Other corner Z values must be zero (legacy unspecified) or that
    // elevation; a distinct nonplanar zero cannot be represented. This
    // contract does not apply to the WCS corners of DRW_3Dface.
    DRW_Coord thirdPoint;        /*!< third point, code 12, 22 & 32 */
    DRW_Coord fourPoint;        /*!< four point, code 13, 23 & 33 */
};

//! Class to handle solid entity
/*!
*  Class to handle solid entity
*  @author Rallaz
*/
class DRW_Solid : public DRW_Trace {
    SETENTFRIENDS
public:
    DRW_Solid() {
        eType = DRW::SOLID;
    }

protected:
    //! interpret dwg data (was already determined to be part of this object)
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    //! first corner (2D)
    const DRW_Coord & firstCorner() { return basePoint; }
    //! second corner (2D)
    const DRW_Coord & secondCorner() { return secPoint; }
    //! third corner (2D)
    const DRW_Coord & thirdCorner() { return thirdPoint; }
    //! fourth corner (2D)
    const DRW_Coord & fourthCorner() { return fourPoint; }
    //! thickness
    double thick() { return thickness; }
    //! elevation
    double elevation() { return basePoint.z; }
    //! extrusion
    const DRW_Coord & extrusion() { return extPoint; }

};

//! Class to handle 3dface entity
/*!
*  Class to handle 3dface entity
*  @author Rallaz
*/
class DRW_3Dface : public DRW_Trace {
    SETENTFRIENDS
public:
    enum InvisibleEdgeFlags {
        NoEdge = 0x00,
        FirstEdge = 0x01,
        SecodEdge = 0x02,
        ThirdEdge = 0x04,
        FourthEdge = 0x08,
        AllEdges = 0x0F
    };

    DRW_3Dface() {
        eType = DRW::E3DFACE;
        invisibleflag = 0;
    }

    //! first corner in WCS
    const DRW_Coord & firstCorner() { return basePoint; }
    const DRW_Coord & firstCorner() const { return basePoint; }
    //! second corner in WCS
    const DRW_Coord & secondCorner() { return secPoint; }
    const DRW_Coord & secondCorner() const { return secPoint; }
    //! third corner in WCS
    const DRW_Coord & thirdCorner() { return thirdPoint; }
    const DRW_Coord & thirdCorner() const { return thirdPoint; }
    //! fourth corner in WCS
    const DRW_Coord & fourthCorner() { return fourPoint; }
    const DRW_Coord & fourthCorner() const { return fourPoint; }
    //! edge visibility flags
    InvisibleEdgeFlags edgeFlags() { return (InvisibleEdgeFlags)invisibleflag; }
    InvisibleEdgeFlags edgeFlags() const {
        return (InvisibleEdgeFlags)invisibleflag;
    }

protected:
    //! interpret code in dxf reading process or dispatch to inherited class
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    //! interpret dwg data (was already determined to be part of this object)
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    int invisibleflag;       /*!< invisible edge flag, code 70 */

};

//! Byte range hint for opaque ACIS/SAB modeler payload sections.
struct DRW_ModelerPayloadRange {
    enum class Kind {
        Sat,
        Sab,
        History,
        Wire,
        Silhouette,
        UnknownTail,
        HandleStream
    };

    enum class Section {
        Body,
        HandleStream,
        Unknown
    };

    enum class Consistency {
        Unknown,
        Exact,
        Truncated,
        Overrun
    };

    enum class Confidence {
        Unknown,
        Marker,
        DeclaredSize,
        Inferred
    };

    Kind m_kind = Kind::UnknownTail;
    Section m_section = Section::Unknown;
    size_t m_offset = 0;
    size_t m_length = 0;
    size_t m_declaredByteSize = 0;
    Consistency m_consistency = Consistency::Unknown;
    Confidence m_confidence = Confidence::Unknown;
    std::string m_markerText;
    //! Source bit offset within m_offset's byte (0..7), for DWG bit streams.
    //! Appended to preserve the LibreCAD aggregate initialization prefix.
    std::uint8_t m_bitOffset = 0;
};

//! Opaque ACIS/SAB modeler geometry entity shell (REGION, 3DSOLID, BODY).
//! A DXF modeler payload chunk is a view into the owning entity's bounded ACIS
//! byte buffer. Group-code/order metadata keeps text groups distinct from
//! binary chunks without duplicating payload storage.
struct DRW_ModelerPayloadChunk {
    DRW_ModelerPayloadChunk(int code, std::size_t offset, std::size_t length)
        : m_groupCode(code), m_offset(offset), m_length(length) {}

    int m_groupCode;
    std::size_t m_offset;
    std::size_t m_length;
};

class DRW_ModelerGeometry : public DRW_Entity {
    SETENTFRIENDS
public:
    //! Evidence about carrier bytes only; this does not validate ACIS syntax,
    //! entity ownership, or geometric semantics.
    enum class PayloadStatus : std::uint8_t {
        Unknown,
        ExplicitlyEmpty,
        CarrierBytesPresent,
        ExpectedButUnavailable,
        Contradictory
    };

    explicit DRW_ModelerGeometry(DRW::ETYPE type = DRW::REGION) {
        eType = type;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;

public:
    //! Effective ACIS carrier version. For an exact handle-linked R2013+ SAB
    //! record, this is normalized to 2 from its "ACIS BinaryFile" signature;
    //! the complete DWG entity-frame bytes remain separately available below.
    std::uint16_t m_modelerVersion = 0;
    //! Presence/value of the R2013+ AcDbModelerGeometry group-290 field.
    //! Retained as a DXF shell field only; its producer-specific meaning is
    //! intentionally not inferred here. The DWG reader does not populate
    //! this field or the UID below; output of a DWG-associated SAB requires
    //! the caller to supply both explicitly until their source mapping is
    //! qualified.
    bool m_hasDxfModelerFlag = false;
    bool m_dxfModelerFlag = false;
    //! Presence/value of the R2013+ AcDbModelerGeometry group-2 identifier.
    //! The identifier is preserved verbatim and is not treated as a handle.
    bool m_hasDxfModelerUid = false;
    std::string m_dxfModelerUid;
    std::size_t m_dxfRetainedModelerUidBytes{0};
    //! Source DWG revision for a payload extracted with an exact versioned
    //! layout. UNKNOWN means no DWG payload has been qualified for re-emission.
    DRW::Version m_dwgSourceVersion = DRW::UNKNOWNV;
    std::uint32_t m_bodyBitSize = 0;
    std::uint32_t m_objectSize = 0;
    bool m_isEmpty = false;
    bool m_hasModelerData = false;
    bool m_modelerDataUnknownBit = false;
    bool m_hasWireframe = false;
    std::uint32_t m_historyHandle = 0;
    std::vector<std::uint8_t> m_rawBytes;
    //! Exact SAT/SAB bytes extracted from a qualified DWG modeler frame.
    //! SAT v1 has its block obfuscation removed; SAB v2 is retained bytewise.
    //! Kept separate from m_rawBytes, which may hold DXF text or the retained
    //! complete DWG object frame (m_objectSize bytes) for replay.
    std::vector<std::uint8_t> m_dwgAcisPayload;
    //! DXF group order/type for m_rawBytes; does not classify DWG frame bytes.
    std::vector<DRW_ModelerPayloadChunk> m_dxfPayloadChunks;
    std::vector<DRW_ModelerPayloadRange> m_payloadRanges;

    //! Summarize the currently exposed carrier evidence without interpreting
    //! the bytes. A retained DWG object frame is not counted as ACIS payload;
    //! DXF bytes count only when bounded by a recognized group-1/3/310 chunk.
    //! This is a computed, non-virtual accessor and adds no object-layout state.
    LIBDXFRW_NODISCARD PayloadStatus modelerPayloadStatus() const noexcept {
        bool hasCarrierBytes = !m_dwgAcisPayload.empty()
            || !dataStorageData.empty();
        if (m_objectSize == 0 && m_bodyBitSize == 0
            && !m_rawBytes.empty()) {
            for (const DRW_ModelerPayloadChunk& chunk : m_dxfPayloadChunks) {
                if ((chunk.m_groupCode == 1 || chunk.m_groupCode == 3
                     || chunk.m_groupCode == 310)
                    && chunk.m_length != 0
                    && chunk.m_offset <= m_rawBytes.size()
                    && chunk.m_length <= m_rawBytes.size() - chunk.m_offset) {
                    hasCarrierBytes = true;
                    break;
                }
            }
        }

        const bool dataExpected = m_hasModelerData
            || hasDataStorageBinaryData() || hasDataStorageRecord;
        if (m_isEmpty)
            return hasCarrierBytes || dataExpected
                ? PayloadStatus::Contradictory
                : PayloadStatus::ExplicitlyEmpty;
        if (hasCarrierBytes)
            return PayloadStatus::CarrierBytesPresent;
        if (dataExpected)
            return PayloadStatus::ExpectedButUnavailable;
        return PayloadStatus::Unknown;
    }

    LIBDXFRW_NODISCARD const char* modelerPayloadStatusName() const noexcept {
        switch (modelerPayloadStatus()) {
        case PayloadStatus::Unknown:
            return "unknown";
        case PayloadStatus::ExplicitlyEmpty:
            return "explicitly-empty";
        case PayloadStatus::CarrierBytesPresent:
            return "carrier-bytes-present";
        case PayloadStatus::ExpectedButUnavailable:
            return "expected-but-unavailable";
        case PayloadStatus::Contradictory:
            return "contradictory";
        }
        return "unknown";
    }

    //! Lazily-decoded ACIS wireframe from an identified payload carrier.
    DRW_AcisBrep m_wireframe;
    bool m_wireframeDecoded = false;
    // Appended source evidence for the R2007+ 3DSOLID History ID H field.
    // This preserves its encoded role/value and parser handle-stream span;
    // it does not establish a DXF ownership mapping or ACIS semantics.
    // For REGION/BODY, an incomplete nonempty span with no field records an
    // unclassified handle tail; the original bytes remain in the raw frame.
    bool m_hasDwgHistoryHandleField = false;
    dwgHandle m_dwgHistoryHandleField{};
    DRW_DwgSubrecordRange m_dwgHistoryHandleFieldSpan;
private:
    static bool parseDwgHistoryHandleField(
        DRW::Version version, dwgBuffer& buffer, std::uint64_t endBit,
        bool& present, dwgHandle& field,
        DRW_DwgSubrecordRange& fieldSpan);
public:
    //! Decode an identified ACIS wireframe on demand. Idempotent; never throws.
    bool decodeWireframe() {
        if (!m_wireframeDecoded) {
            m_wireframeDecoded = true;
            const std::vector<std::uint8_t>* payload = nullptr;
            if (hasDataStorageRecord) {
                payload = &dataStorageData;
            } else if (!m_dwgAcisPayload.empty()) {
                payload = &m_dwgAcisPayload;
            } else if (m_objectSize == 0 && m_bodyBitSize == 0) {
                // DXF owns an inline modeler payload in m_rawBytes. DWG
                // payloads use m_dwgAcisPayload instead.
                payload = &m_rawBytes;
            }
            static constexpr char sabSignature[] = "ACIS BinaryFile";
            const std::size_t signatureSize = sizeof(sabSignature) - 1u;
            bool isSab = payload != nullptr
                && payload->size() >= signatureSize;
            for (std::size_t i = 0; isSab && i < signatureSize; ++i) {
                isSab = (*payload)[i]
                    == static_cast<std::uint8_t>(sabSignature[i]);
            }
            // SAT text (including de-obfuscated DWG v1 blocks) is opaque to
            // the SAB wireframe decoder. Only its explicit binary signature
            // may enter that decoder.
            if (isSab)
                drw_decodeAcisWireframe(*payload, m_wireframe);
        }
        return !m_wireframe.empty();
    }
};

//! MESH entity (AcDbSubDMesh) — subdivision-surface mesh.
/*!
*  Unlike ACIS solids, a MESH carries full vertex/face/edge topology, so it is
*  decodable to real geometry. Renderable: LibreCAD decomposes the base-cage
*  faces into polylines. DWG custom class "MESH"/"AcDbSubDMesh" appears in
*  real AC1018 save-downs, so writing is not gated to AC1024+.
*  @author LibreCAD
*/
class DRW_Mesh : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_Mesh() { eType = DRW::MESH; }
    DRW_Mesh(const DRW_Mesh& o): DRW_Entity(o),
        version(o.version), blendCrease(o.blendCrease),
        subdivisionLevel(o.subdivisionLevel), subdivVertices(o.subdivVertices),
        vertices(o.vertices), faces(o.faces), edges(o.edges),
        creases(o.creases), unknown(o.unknown),
        propertyOverrides(o.propertyOverrides) {
        eType = DRW::MESH;
        resetDxfParserState();
    }
    DRW_Mesh& operator=(const DRW_Mesh& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            version = o.version;
            blendCrease = o.blendCrease;
            subdivisionLevel = o.subdivisionLevel;
            subdivVertices = o.subdivVertices;
            vertices = o.vertices;
            faces = o.faces;
            edges = o.edges;
            creases = o.creases;
            unknown = o.unknown;
            propertyOverrides = o.propertyOverrides;
            eType = DRW::MESH;
            resetDxfParserState();
        }
        return *this;
    }
    static constexpr std::uint16_t kDwgClassNum = 520; /*!< AcDbSubDMesh DWG custom class id */
    static constexpr std::int32_t kMaxMeshItems = 100000;
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint16_t version = 2;          /*!< subdivision-mesh version, code 71 */
    bool blendCrease = false;           /*!< blend-crease flag, code 72 */
    std::int32_t subdivisionLevel = 0;  /*!< subdivision level, code 91 */
    // Kept for source compatibility with older callers. The supported MESH
    // wire profile has subdivisionLevel at 91 and no separate refined-vertex
    // vector; output refuses a non-empty value rather than dropping it.
    std::vector<DRW_Coord> subdivVertices;
    std::vector<DRW_Coord> vertices;        /*!< base-cage vertices (code 10, count 92) */
    /*!< each face = list of vertex indices into `vertices` (flat stream, count 93) */
    std::vector<std::vector<std::int32_t>> faces;
    std::vector<std::pair<std::int32_t,std::int32_t>> edges;  /*!< edge index pairs, count 94 */
    std::vector<double> creases;        /*!< per-edge crease values, code 140, count 95 */
    // Compatibility slot for the undocumented DWG MESH tail. The reader only
    // admits the observed 10 profile (currently projected as mask 1); a zero
    // default is encoded using that same canonical tail. Other masks remain
    // unqualified, and DXF has no corresponding fields.
    std::int32_t unknown = 0;
    std::vector<DRW_MeshPropertyOverride> propertyOverrides; /*!< DXF override metadata */

private:
    // DXF parseCode accumulation state (codes are interleaved/sequenced).
    bool m_dxfMeshSubclassSeen = false;
    int m_dxfState = 0;  // 0=none, 92=vertices, 93=faces, 94=edges, 95=creases, 96=overrides
    std::int32_t m_dxfVertexCount = -1;
    // Reuse the original three int32 parser slots across phases: vertex X/Y/Z
    // component ordinals in state 92, then face/edge/crease items remaining.
    std::array<std::int32_t, 3> m_dxfPhaseCounts{{-1, -1, -1}};
    static_assert(sizeof(m_dxfPhaseCounts) == 3u * sizeof(std::int32_t)
                      && alignof(decltype(m_dxfPhaseCounts))
                          == alignof(std::int32_t),
                  "MESH phase counters must preserve the three private slots");
    std::int32_t m_dxfPending = 0;  // remaining items in current 90-stream
    std::int32_t m_dxfEdgeFrom = -1;  // half-read edge pair
    std::int32_t m_dxfOverrideEntityCount = -1;
    std::int32_t m_dxfOverridePropertyCount = -1;

    void resetDxfParserState() noexcept {
        m_dxfMeshSubclassSeen = false;
        m_dxfState = 0;
        m_dxfVertexCount = -1;
        m_dxfPhaseCounts = {{-1, -1, -1}};
        m_dxfPending = 0;
        m_dxfEdgeFrom = -1;
        m_dxfOverrideEntityCount = -1;
        m_dxfOverridePropertyCount = -1;
    }

    LIBDXFRW_NODISCARD bool validateGeometry() const;
    LIBDXFRW_NODISCARD bool validateDxf() const;
    LIBDXFRW_NODISCARD bool validateDxfOutput() const;
};

//! SHAPE entity shell. The SHX glyph itself is not interpreted here.
class DRW_Shape : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_Shape() {
        eType = DRW::SHAPE;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    DRW_Coord m_insertionPoint;
    double m_scale = 1.0;
    double m_rotation = 0.0;
    double m_widthFactor = 1.0;
    double m_oblique = 0.0;
    double m_thickness = 0.0;
    std::uint16_t m_shapeIndex = 0;
    DRW_Coord m_extrusion {0.0, 0.0, 1.0};
    std::uint32_t m_shapeFileHandle = 0;
    std::string m_styleName;  /*!< DXF group-2 SHX shape name. The DWG stores only
                                   m_shapeIndex plus m_shapeFileHandle; the current
                                   DWG reader resolves the STYLE row name here, which
                                   is not a reversible SHX glyph-name mapping. */
    std::uint32_t m_objectSize = 0;
    std::uint32_t m_bodyBitSize = 0;
    std::vector<std::uint8_t> m_rawBytes;

private:
    std::size_t m_dxfRetainedStyleNameBytes{0};
};

//! OLE2FRAME entity shell. The OLE compound payload remains opaque.
class DRW_Ole2Frame : public DRW_Entity {
    SETENTFRIENDS
public:
    static constexpr std::uint32_t kMaxOlePayloadBytes = 128u * 1024u * 1024u;

    DRW_Ole2Frame() {
        eType = DRW::OLE2FRAME;
    }
    DRW_Ole2Frame(const DRW_Ole2Frame& o): DRW_Entity(o),
        m_flags(o.m_flags), m_mode(o.m_mode),
        m_declaredPayloadLength(o.m_declaredPayloadLength),
        m_payloadByteCount(o.m_payloadByteCount),
        m_payloadStartBit(o.m_payloadStartBit),
        m_payloadPresent(o.m_payloadPresent),
        m_payloadTruncated(o.m_payloadTruncated),
        m_payloadTooLarge(o.m_payloadTooLarge),
        m_hasR2000TrailingByte(o.m_hasR2000TrailingByte),
        m_r2000TrailingByte(o.m_r2000TrailingByte),
        m_lockAspect(o.m_lockAspect), m_dxfPayloadLengthSpecified(false),
        m_objectSize(o.m_objectSize), m_bodyBitSize(o.m_bodyBitSize),
        m_rawBytes(o.m_rawBytes), m_payloadBytes(o.m_payloadBytes),
        m_oleVersion(o.m_oleVersion), m_oleClient(o.m_oleClient),
        m_pt1(o.m_pt1), m_pt2(o.m_pt2),
        m_dxfRetainedOleClientBytes(o.m_dxfRetainedOleClientBytes) {
        eType = DRW::OLE2FRAME;
    }
    DRW_Ole2Frame& operator=(const DRW_Ole2Frame& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            m_flags = o.m_flags;
            m_mode = o.m_mode;
            m_declaredPayloadLength = o.m_declaredPayloadLength;
            m_payloadByteCount = o.m_payloadByteCount;
            m_payloadStartBit = o.m_payloadStartBit;
            m_payloadPresent = o.m_payloadPresent;
            m_payloadTruncated = o.m_payloadTruncated;
            m_payloadTooLarge = o.m_payloadTooLarge;
            m_hasR2000TrailingByte = o.m_hasR2000TrailingByte;
            m_r2000TrailingByte = o.m_r2000TrailingByte;
            m_lockAspect = o.m_lockAspect;
            m_dxfPayloadLengthSpecified = false;
            m_dxfOleSubclassSeen = false;
            m_objectSize = o.m_objectSize;
            m_bodyBitSize = o.m_bodyBitSize;
            m_rawBytes = o.m_rawBytes;
            m_payloadBytes = o.m_payloadBytes;
            m_oleVersion = o.m_oleVersion;
            m_oleClient = o.m_oleClient;
            m_pt1 = o.m_pt1;
            m_pt2 = o.m_pt2;
            m_dxfRetainedOleClientBytes = o.m_dxfRetainedOleClientBytes;
            eType = DRW::OLE2FRAME;
        }
        return *this;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;

public:
    std::uint16_t m_flags = 0;
    std::uint16_t m_mode = 0;
    std::uint32_t m_declaredPayloadLength = 0;
    std::uint32_t m_payloadByteCount = 0;
    std::uint64_t m_payloadStartBit = 0;
    bool m_payloadPresent = false;
    bool m_payloadTruncated = false;
    bool m_payloadTooLarge = false;
    bool m_hasR2000TrailingByte = false;
    std::uint8_t m_r2000TrailingByte = 0;
    std::uint8_t m_lockAspect = 3; /*!< DXF code 73; DWG stores an opaque RC in this position. */
    bool m_dxfPayloadLengthSpecified = false;
    std::uint32_t m_objectSize = 0;
    std::uint32_t m_bodyBitSize = 0;
    std::vector<std::uint8_t> m_rawBytes;
    std::vector<std::uint8_t> m_payloadBytes; /*!< opaque OLE payload, captured on read (Phase 6.2) */
    // DXF fields. m_flags is the OLE object type (DXF 71); m_mode is tile mode
    // (DXF 72); m_lockAspect is the lock-aspect value (DXF 73). oleVersion (70)
    // and oleClient (3) are stored only by DXF. pt1/pt2 (DXF 10/11) are the
    // frame rectangle, NOT stored as DWG fields — decoded from the OLE payload
    // header when the payload contains the known header layout.
    std::uint16_t m_oleVersion = 2;     /*!< DXF 70 */
    std::string   m_oleClient = "OLE";  /*!< DXF 3  */
    DRW_Coord     m_pt1;                /*!< DXF 10/20/30 upper-left  */
    DRW_Coord     m_pt2;                /*!< DXF 11/21/31 lower-right */

private:
    std::size_t m_dxfRetainedOleClientBytes{0};
    bool m_dxfOleSubclassSeen = false;

protected:
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Legacy OLEFRAME entity shell. The embedded OLE 1 payload remains opaque.
class DRW_OleFrame : public DRW_Entity {
    SETENTFRIENDS
public:
    static constexpr std::uint32_t kMaxOlePayloadBytes = 128u * 1024u * 1024u;

    DRW_OleFrame() {
        eType = DRW::OLEFRAME;
    }
    DRW_OleFrame(const DRW_OleFrame& o): DRW_Entity(o),
        m_flags(o.m_flags), m_mode(o.m_mode),
        m_declaredPayloadLength(o.m_declaredPayloadLength),
        m_payloadByteCount(o.m_payloadByteCount),
        m_payloadPresent(o.m_payloadPresent),
        m_payloadTruncated(o.m_payloadTruncated),
        m_payloadTooLarge(o.m_payloadTooLarge),
        m_dxfPayloadLengthSpecified(false),
        m_objectSize(o.m_objectSize), m_bodyBitSize(o.m_bodyBitSize),
        m_rawBytes(o.m_rawBytes), m_payloadBytes(o.m_payloadBytes) {
        eType = DRW::OLEFRAME;
    }
    DRW_OleFrame& operator=(const DRW_OleFrame& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            m_flags = o.m_flags;
            m_mode = o.m_mode;
            m_declaredPayloadLength = o.m_declaredPayloadLength;
            m_payloadByteCount = o.m_payloadByteCount;
            m_payloadPresent = o.m_payloadPresent;
            m_payloadTruncated = o.m_payloadTruncated;
            m_payloadTooLarge = o.m_payloadTooLarge;
            m_dxfPayloadLengthSpecified = false;
            m_dxfOleSubclassSeen = false;
            m_objectSize = o.m_objectSize;
            m_bodyBitSize = o.m_bodyBitSize;
            m_rawBytes = o.m_rawBytes;
            m_payloadBytes = o.m_payloadBytes;
            eType = DRW::OLEFRAME;
        }
        return *this;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                   std::uint32_t bs=0, dwgBufferW *strBuf=nullptr,
                   dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint16_t m_flags = 0;  /*!< DXF/DWG code 70 OLE status/version. */
    std::uint16_t m_mode = 0;   /*!< DWG R2000+ mode; not emitted as DXF code 72. */
    std::uint32_t m_declaredPayloadLength = 0;
    std::uint32_t m_payloadByteCount = 0;
    bool m_payloadPresent = false;
    bool m_payloadTruncated = false;
    bool m_payloadTooLarge = false;
    bool m_dxfPayloadLengthSpecified = false;
    std::uint32_t m_objectSize = 0;
    std::uint32_t m_bodyBitSize = 0;
    std::vector<std::uint8_t> m_rawBytes;
    std::vector<std::uint8_t> m_payloadBytes;

private:
    bool m_dxfOleSubclassSeen = false;
};

//! LIGHT entity shell. LibreCAD does not render lights, but preserves metadata.
class DRW_Light : public DRW_Entity {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 502;
    DRW_Light() {
        eType = DRW::LIGHT;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version v, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr,
                   dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint32_t m_classVersion = 0;
    UTF8STRING m_name;
    std::uint32_t m_type = 0;
    bool m_status = false;
    std::uint32_t m_color = 0;
    bool m_plotGlyph = false;
    double m_intensity = 0.0;
    DRW_Coord m_position;
    DRW_Coord m_target;
    std::uint32_t m_attenuationType = 0;
    bool m_useAttenuationLimits = false;
    double m_attenuationStartLimit = 0.0;
    double m_attenuationEndLimit = 0.0;
    double m_hotspotAngle = 0.0;
    double m_falloffAngle = 0.0;
    bool m_castShadows = false;
    std::uint32_t m_shadowType = 0;
    std::uint16_t m_shadowMapSize = 0;
    std::uint8_t m_shadowMapSoftness = 0;
    bool m_hasPhotometricData = false;
    bool m_hasWebFile = false;
    UTF8STRING m_webFile;
    std::uint16_t m_physicalIntensityMethod = 0;
    double m_physicalIntensity = 0.0;
    double m_illuminanceDistance = 0.0;
    std::uint16_t m_lampColorType = 0;
    double m_lampColorTemperature = 0.0;
    std::uint16_t m_lampColorPreset = 0;
    DRW_Coord m_webRotation{1.0, 0.0, 0.0};
    std::uint16_t m_extendedLightShape = 0;
    double m_extendedLightLength = 0.0;
    double m_extendedLightWidth = 0.0;
    double m_extendedLightRadius = 0.0;
    // CMC metadata is appended to keep offsets of the existing public LIGHT
    // members stable. Methods are the raw C0-C8 DWG byte; unsupported methods
    // remain observable and are refused by the writer unless implemented.
    std::int32_t m_colorRgb = -1; /*!< 24-bit AcCmColor RGB, absent when negative. */
    std::uint8_t m_colorMethod = 0;
    UTF8STRING m_colorName;
    UTF8STRING m_colorBookName;
    std::uint8_t m_colorDwgFlags = 0;
    std::uint16_t m_colorDwgIndex = 0;
    bool m_colorDwgMetadataPresent = false;
private:
    std::size_t m_dxfRetainedNameBytes = 0u;
public:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    LIBDXFRW_NODISCARD bool validateDxf() const;
};

//! CAMERA entity shell. LibreCAD does not render cameras, but preserves the
//! soft reference to the VIEW table record for round-trip conversion.
class DRW_Camera : public DRW_Entity {
    SETENTFRIENDS
public:
    // Custom class ordinals are file-local. This value is reserved by the
    // native writer and is remapped by readers through the CLASSES table.
    static constexpr std::uint16_t kDwgClassNum = 542;
    static constexpr std::int16_t kDwgType = 1160;

    DRW_Camera() {
        eType = DRW::CAMERA;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version v, dwgBufferW *buf,
                   std::uint32_t bs=0, dwgBufferW *strBuf=nullptr,
                   dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint32_t m_viewHandle = 0; /*!< VIEW table record, DXF code 340. */
};

//! GEOPOSITIONMARKER entity, including its optional embedded MText payload.
class DRW_GeoPositionMarker : public DRW_Entity {
    SETENTFRIENDS
public:
    static constexpr std::int16_t kDwgType = 1164;

    DRW_GeoPositionMarker() {
        eType = DRW::GEOPOSITIONMARKER;
    }
    ~DRW_GeoPositionMarker() override;
    DRW_GeoPositionMarker(const DRW_GeoPositionMarker&);
    DRW_GeoPositionMarker& operator=(const DRW_GeoPositionMarker&);
    DRW_GeoPositionMarker(DRW_GeoPositionMarker&&) noexcept;
    DRW_GeoPositionMarker& operator=(DRW_GeoPositionMarker&&) noexcept;
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDxfVariant(const DRW_Variant& value);
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version v, dwgBufferW *buf,
                                 std::uint32_t bs=0,
                                 dwgBufferW *strBuf=nullptr,
                                 dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint32_t m_classVersion = 0; /*!< DXF code 90. */
    DRW_Coord m_position;             /*!< DXF codes 10/20/30. */
    double m_radius = 0.0;            /*!< First DXF code 40. */
    UTF8STRING m_notes;               /*!< DXF code 1. */
    double m_landingGap = 0.0;        /*!< Second DXF code 40. */
    bool m_mtextVisible = false;      /*!< First DXF code 290. */
    std::uint8_t m_textAlignment = 0; /*!< DXF code 280. */
    bool m_enableFrameText = false;   /*!< Second DXF code 290. */
    //! Nested AcDbMTextObjectEmbedded payload when frame text is enabled.
    std::unique_ptr<DRW_MText> mtext;

private:
    std::uint32_t m_dxfDouble40Count = 0;
    std::uint32_t m_dxfBool290Count = 0;
    std::size_t m_dxfRetainedNotesBytes = 0u;
};

//! SECTIONOBJECT (AcDbSection) live-section plane entity.
/*!
*  LibreCAD does not render the section plane, but the typed decode restores
*  the section geometry (plane vertices + back-line vertices), the display
*  metadata and the section_settings hard reference for parity with dwgTs.
*  The raw shelf still preserves the object byte-for-byte for round-trip.
*/
class DRW_SectionObject : public DRW_Entity {
    SETENTFRIENDS
public:
    // File-local class ordinal chosen by the native writer.  The semantic
    // entity type remains the fixed SECTIONOBJECT type 1161.
    static constexpr std::uint16_t kDwgClassNum = 564;
    static constexpr std::size_t kMaxVertices = 512;

    DRW_SectionObject() {
        eType = DRW::SECTION;
    }
    DRW_SectionObject(const DRW_SectionObject& o): DRW_Entity(o),
        m_state(o.m_state), m_flags(o.m_flags), m_name(o.m_name),
        m_vertDir(o.m_vertDir), m_topHeight(o.m_topHeight),
        m_bottomHeight(o.m_bottomHeight),
        m_indicatorAlpha(o.m_indicatorAlpha),
        m_indicatorColor(o.m_indicatorColor), m_verts(o.m_verts),
        m_blVerts(o.m_blVerts),
        m_sectionSettingsHandle(o.m_sectionSettingsHandle),
        m_dxfRetainedSectionNameBytes(o.m_dxfRetainedSectionNameBytes),
        m_indicatorColorRgb(o.m_indicatorColorRgb),
        m_indicatorColorName(o.m_indicatorColorName),
        m_indicatorColorBookName(o.m_indicatorColorBookName),
        m_indicatorColorDwgMethod(o.m_indicatorColorDwgMethod),
        m_indicatorColorDwgFlags(o.m_indicatorColorDwgFlags),
        m_indicatorColorDwgIndex(o.m_indicatorColorDwgIndex),
        m_indicatorColorDwgMetadataPresent(
            o.m_indicatorColorDwgMetadataPresent) {
        eType = DRW::SECTION;
        m_dxfInBody = false;
    }
    DRW_SectionObject& operator=(const DRW_SectionObject& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            m_state = o.m_state;
            m_flags = o.m_flags;
            m_name = o.m_name;
            m_dxfRetainedSectionNameBytes =
                o.m_dxfRetainedSectionNameBytes;
            m_vertDir = o.m_vertDir;
            m_topHeight = o.m_topHeight;
            m_bottomHeight = o.m_bottomHeight;
            m_indicatorAlpha = o.m_indicatorAlpha;
            m_indicatorColor = o.m_indicatorColor;
            m_verts = o.m_verts;
            m_blVerts = o.m_blVerts;
            m_sectionSettingsHandle = o.m_sectionSettingsHandle;
            m_indicatorColorRgb = o.m_indicatorColorRgb;
            m_indicatorColorName = o.m_indicatorColorName;
            m_indicatorColorBookName = o.m_indicatorColorBookName;
            m_indicatorColorDwgMethod = o.m_indicatorColorDwgMethod;
            m_indicatorColorDwgFlags = o.m_indicatorColorDwgFlags;
            m_indicatorColorDwgIndex = o.m_indicatorColorDwgIndex;
            m_indicatorColorDwgMetadataPresent =
                o.m_indicatorColorDwgMetadataPresent;
            eType = DRW::SECTION;
            m_dxfInBody = false;
        }
        return *this;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version v, dwgBufferW *buf,
                                 std::uint32_t bs=0,
                                 dwgBufferW *strBuf=nullptr,
                                 dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint32_t m_state = 0;            /*!< state flags, code 90 */
    std::uint32_t m_flags = 0;            /*!< section flags, code 91 */
    UTF8STRING m_name;                    /*!< section name, code 1 */
    DRW_Coord m_vertDir;                  /*!< vertical direction, code 10 (3BD) */
    double m_topHeight = 0.0;             /*!< top height, code 40 */
    double m_bottomHeight = 0.0;          /*!< bottom height, code 41 */
    std::uint16_t m_indicatorAlpha = 0;   /*!< indicator transparency, code 70 */
    std::uint32_t m_indicatorColor = 0;   /*!< indicator ACI color, code 63 (CMTC) */
    std::vector<DRW_Coord> m_verts;       /*!< section-line vertices, code 11 */
    std::vector<DRW_Coord> m_blVerts;     /*!< back-line vertices, code 12 */
    std::uint32_t m_sectionSettingsHandle = 0; /*!< AcDbSectionSettings, code 360 */

private:
    bool m_dxfInBody = false;
    std::size_t m_dxfRetainedSectionNameBytes{0};

public:
    // Optional C2 payload for the existing DWG CMTC indicator-color field.
    // The generic CMC RGB encoding is specified by ODA §2.11; the
    // SectionObject-specific color mapping remains producer-unqualified.
    std::int32_t m_indicatorColorRgb = -1;
    UTF8STRING m_indicatorColorName;
    UTF8STRING m_indicatorColorBookName;
    // Raw DWG CMC method. Zero means infer for authored/DXF-origin data.
    std::uint8_t m_indicatorColorDwgMethod = 0;
    // Appended provenance preserves the R2004+ optional-string flags and
    // reserved BS index while keeping prior member offsets stable.
    std::uint8_t m_indicatorColorDwgFlags = 0;
    std::uint16_t m_indicatorColorDwgIndex = 0;
    bool m_indicatorColorDwgMetadataPresent = false;
};

//! Class to handle TOLERANCE entries
/*!
*  Class to handle tolerance entities (geometric dimensioning tolerance).
*/
class DRW_Tolerance : public DRW_Entity {
    SETENTFRIENDS
private:
    std::size_t m_dxfRetainedTextBytes{0};
    std::size_t m_dxfRetainedDimStyleBytes{0};

public:
    DRW_Tolerance() {
        eType = DRW::TOLERANCE;
        extPoint.x = 0;
        extPoint.y = 0;
        extPoint.z = 1;
        dimStyleName = "STANDARD";
    }
    virtual void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    UTF8STRING text;                  /*!< Visual representation of the tolerance, code 1 */
    UTF8STRING dimStyleName;          /*!< Dim-style name, code 3 */
    dwgHandle dimStyleH;              /*!< Dimension-style handle, DWG hard pointer */
    DRW_Coord insertionPoint;         /*!< Insertion point, codes 10/20/30 */
    DRW_Coord xAxisDirectionVector;   /*!< X-axis direction in WCS, codes 11/21/31 */
    DRW_Coord extPoint;               /*!< Extrusion direction, codes 210/220/230 */
};

//! Class to handle block entries
/*!
*  Class to handle block entries
*  @author Rallaz
*/
class DRW_Block : public DRW_Point {
    SETENTFRIENDS
    friend class dxfBlock::Decoder;
    friend class DrwBlockStateTestAccess;
private:
    std::size_t m_dxfRetainedXrefPathBytes{0};
    std::size_t m_dxfRetainedNameBytes{0};
    std::size_t m_dxfRetainedDescriptionBytes{0};

public:
    DRW_Block() {
        eType = DRW::BLOCK;
        layer = "0";
        flags = 0;
        name = "*U0";
        isEnd = false;
    }

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    UTF8STRING name;             /*!< block name, code 2 */
    int flags;                   /*!< block type, code 70 */
    bool xrefUnloaded {false};   /*!< XREF unload state, BLOCK code 71 */
    int insUnits = 0;            /*!< block insertion units, BLOCK_RECORD code 70 */
    UTF8STRING xrefPath;         /*!< Xref path name, code 1 (DXF) / copied from BLOCK_RECORD (DWG) */
    UTF8STRING description;      /*!< Block description, code 4 (DXF) */
    bool hasDescription = false; /*!< Whether optional BLOCK group 4 was present */
    std::vector<std::uint8_t> previewData; /*!< BLOCK_RECORD preview bytes, code 310 */

    /// Set externally before encodeDwg to emit an ENDBLK rather than a
    /// BLOCK entity (suppresses the name field and uses oType=5).
    void setIsEnd(bool e) { isEnd = e; }
    bool getIsEnd() const { return isEnd; }
private:
    bool isEnd; //for dwg parsing
};


//! Class to handle insert entries
/*!
*  Class to handle insert entries
*  @author Rallaz
*/
class DRW_Attrib;
class DRW_SeqEnd;

class DRW_Insert : public DRW_Point {
    SETENTFRIENDS
public:
    DRW_Insert() {
        eType = DRW::INSERT;
        xscale = 1;
        yscale = 1;
        zscale = 1;
        angle = 0;
        colcount = 1;
        rowcount = 1;
        colspace = 0;
        rowspace = 0;
    }
    DRW_Insert(const DRW_Insert&);
    DRW_Insert& operator=(const DRW_Insert&);
    DRW_Insert(DRW_Insert&&) noexcept;
    DRW_Insert& operator=(DRW_Insert&&) noexcept;
    void applyExtrusion() override;

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    UTF8STRING name;         /*!< block name, code 2 */
    double xscale;           /*!< x scale factor, code 41 */
    double yscale;           /*!< y scale factor, code 42 */
    double zscale;           /*!< z scale factor, code 43 */
    double angle;            /*!< rotation angle in radians, code 50 */
    int colcount;            /*!< column count, code 70 */
    int rowcount;            /*!< row count, code 71 */
    double colspace;         /*!< column space, code 44 */
    double rowspace;         /*!< row space, code 45 */
    LIBDXFRW_NODISCARD bool isMInsert() const noexcept {
        return colcount > 1 || rowcount > 1;
    }
    /*!< Attached attribute entities, populated by DWG dispatcher when
         ATTRIB entities owned by this INSERT are read. */
    std::vector<std::shared_ptr<DRW_Attrib>> attlist;
    /*!< Optional DXF SEQEND metadata terminating this INSERT/TABLE's
         attribute chain. A null pointer means the source had no retained
         footer; writers synthesize the legacy minimal footer when required. */
    std::shared_ptr<DRW_SeqEnd> seqEndEntity;
public: //only for read dwg
    dwgHandle blockRecH;
    dwgHandle seqendH; //RLZ: on implement attrib remove this handle from obj list (see pline/vertex code)
    /*!< Handles of attached ATTRIBs, captured from DRW_Insert::parseDwg. */
    std::vector<dwgHandle> attribHandles;

private:
    std::size_t m_dxfRetainedNameBytes{0u};
};

//! Minimal semantic payload for ACAD_TABLE / TABLECONTENT.
struct DRW_TableCellContent {
    DRW_TableCellContent() = default;
    // Keep the bundled LibreCAD aggregate's source initialization forms.
    DRW_TableCellContent(int type, UTF8STRING text = UTF8STRING(),
                         DRW_CadValue value = DRW_CadValue(),
                         std::uint32_t handle = 0)
        : m_type(type), m_text(std::move(text)), m_value(std::move(value)),
          m_handle(handle) {}

    int m_type = 0;          /*!< 1=value, 2=FIELD, 4=block */
    UTF8STRING m_text;
    DRW_CadValue m_value;
    std::uint32_t m_handle = 0;

private:
    friend class DRW_Table;
    // Aggregate owned DXF display/payload/format/cache strings and raw bytes.
    std::size_t m_dxfRetainedTextBytes{0u};
};

struct DRW_TableCellAttribute {
    DRW_TableCellAttribute() = default;
    // Preserve the bundled LibreCAD aggregate's brace-initialization forms
    // while keeping reader bookkeeping private.
    DRW_TableCellAttribute(std::uint32_t attdefHandle, int index = 0,
                           UTF8STRING text = UTF8STRING(),
                           std::uint32_t contentIndex = 0)
        : m_attdefHandle(attdefHandle), m_index(index), m_text(std::move(text)),
          m_contentIndex(contentIndex) {}

    std::uint32_t m_attdefHandle = 0;
    int m_index = 0;
    UTF8STRING m_text;
    std::uint32_t m_contentIndex = 0; /*!< Zero-based owning content ordinal; UINT32_MAX means unassociated. */

private:
    friend class DRW_Table;
    std::size_t m_dxfRetainedTextBytes{0u};
};

struct DRW_TableBorder {
    int m_lineWeight = 0;
    bool m_visible = true;
    int m_colorRgb = -1;
    std::uint8_t m_colorMethod = 0;
    // Preserve whether the cell visibility was explicit in the source (DXF
    // group 289 or a DWG cell override). In particular, an omitted AC1018
    // group 289 is not rewritten as an explicit default.
    bool m_hasDxfVisibility = false;
};

struct DRW_TableCell {
  DRW_TableCell() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_TableCell(
      int initialFlags,
      int initialType = 0,
      int initialEdgeFlags = 0,
      bool initialIsMerged = false,
      bool initialAutoFit = false,
      int initialMergedWidth = 0,
      int initialMergedHeight = 0,
      double initialRotation = 0.0,
      UTF8STRING initialToolTip = {},
      int initialStyleId = 0,
      int initialVirtualEdgeFlags = 0,
      std::uint32_t initialOverrideFlags = 0,
      std::uint32_t initialValueHandle = 0,
      std::uint32_t initialTextStyleHandle = 0,
      std::uint32_t initialTextStyleOverrideHandle = 0,
      std::uint32_t initialBlockHandle = 0,
      double initialBlockScale = 1.0,
      double initialWidth = 0.0,
      double initialHeight = 0.0,
      std::uint32_t initialGeometryFlags = 0,
      std::uint32_t initialGeometryHandle = 0,
      std::uint32_t initialGeometryRecordFlags = 0,
      DRW_Coord initialGeometryTopLeft = {},
      DRW_Coord initialGeometryCenter = {},
      double initialContentWidth = 0.0,
      double initialContentHeight = 0.0,
      double initialGeometryWidth = 0.0,
      double initialGeometryHeight = 0.0,
      std::vector<DRW_TableCellAttribute> initialAttributes = {},
      std::vector<DRW_TableCellContent> initialContents = {},
      int initialTextColorRgb = -1,
      std::uint8_t initialTextColorMethod = 0,
      int initialFillColorRgb = -1,
      std::uint8_t initialFillColorMethod = 0,
      bool initialBackgroundEnabled = false,
      int initialTextAlignment = 0,
      double initialTextHeight = 0.0,
      std::array<DRW_TableBorder, 6> initialBorders = {})
      : m_flags(initialFlags),
        m_type(initialType),
        m_edgeFlags(initialEdgeFlags),
        m_isMerged(initialIsMerged),
        m_autoFit(initialAutoFit),
        m_mergedWidth(initialMergedWidth),
        m_mergedHeight(initialMergedHeight),
        m_rotation(initialRotation),
        m_toolTip(std::move(initialToolTip)),
        m_styleId(initialStyleId),
        m_virtualEdgeFlags(initialVirtualEdgeFlags),
        m_overrideFlags(initialOverrideFlags),
        m_valueHandle(initialValueHandle),
        m_textStyleHandle(initialTextStyleHandle),
        m_textStyleOverrideHandle(initialTextStyleOverrideHandle),
        m_blockHandle(initialBlockHandle),
        m_blockScale(initialBlockScale),
        m_width(initialWidth),
        m_height(initialHeight),
        m_geometryFlags(initialGeometryFlags),
        m_geometryHandle(initialGeometryHandle),
        m_geometryRecordFlags(initialGeometryRecordFlags),
        m_geometryTopLeft(std::move(initialGeometryTopLeft)),
        m_geometryCenter(std::move(initialGeometryCenter)),
        m_contentWidth(initialContentWidth),
        m_contentHeight(initialContentHeight),
        m_geometryWidth(initialGeometryWidth),
        m_geometryHeight(initialGeometryHeight),
        m_attributes(std::move(initialAttributes)),
        m_contents(std::move(initialContents)),
        m_textColorRgb(initialTextColorRgb),
        m_textColorMethod(initialTextColorMethod),
        m_fillColorRgb(initialFillColorRgb),
        m_fillColorMethod(initialFillColorMethod),
        m_backgroundEnabled(initialBackgroundEnabled),
        m_textAlignment(initialTextAlignment),
        m_textHeight(initialTextHeight),
        m_borders(std::move(initialBorders)) {}

    int m_flags = 0;
    int m_type = 0;
    int m_edgeFlags = 0;
    bool m_isMerged = false;
    bool m_autoFit = false;
    int m_mergedWidth = 0;
    int m_mergedHeight = 0;
    double m_rotation = 0.0;
    UTF8STRING m_toolTip;
    UTF8STRING m_textStyleName;
    int m_styleId = 0;
    std::int32_t m_overrideStyleType = 1; /*!< DWG override kind (Cell), distinct from base style ID. */
    int m_virtualEdgeFlags = 0;
    std::uint32_t m_overrideFlags = 0;
    std::uint32_t m_valueHandle = 0;
    std::uint32_t m_textStyleHandle = 0;
    std::uint32_t m_textStyleOverrideHandle = 0;
    std::uint32_t m_blockHandle = 0;
    bool m_hasLinkedData = false; /*!< TABLECONTENT cell carries a DATALINK. */
    std::uint32_t m_dataLinkHandle = 0; /*!< DATALINK hard-pointer target. */
    std::int32_t m_linkedDataRowCount = 0; /*!< ODA BL93; retained verbatim. */
    std::int32_t m_linkedDataColumnCount = 0; /*!< ODA BL94; retained verbatim. */
    std::int32_t m_linkedDataUnknown = 0; /*!< ODA BL96; opaque, not interpreted. */
    double m_blockScale = 1.0;
    double m_width = 0.0;
    double m_height = 0.0;
    std::uint32_t m_geometryFlags = 0;
    std::uint32_t m_geometryHandle = 0;
    std::uint32_t m_geometryRecordFlags = 0;
    DRW_Coord m_geometryTopLeft;
    DRW_Coord m_geometryCenter;
    double m_contentWidth = 0.0;
    double m_contentHeight = 0.0;
    double m_geometryWidth = 0.0;
    double m_geometryHeight = 0.0;
    std::vector<DRW_TableCellAttribute> m_attributes;
    std::vector<DRW_TableCellContent> m_contents;

    int m_textColorRgb = -1;
    std::uint8_t m_textColorMethod = 0;
    int m_fillColorRgb = -1;
    std::uint8_t m_fillColorMethod = 0;
    // Background enabled state (DXF group 283 polarity). ACAD_TABLE DWG
    // cell overrides store the inverse "background fill none" flag.
    bool m_backgroundEnabled = false;
    int m_textAlignment = 0;
    double m_textHeight = 0.0;

    std::array<DRW_TableBorder, 6> m_borders;

private:
    friend class DRW_Table;
    std::size_t m_dxfRetainedTextStyleBytes{0u};
};

struct DRW_TableColumn {
    UTF8STRING m_name;
    double m_width = 0.0;
    std::int32_t m_styleId = 0;
    std::int32_t m_overrideStyleType = 3; /*!< DWG override kind: Column. */
};

struct DRW_TableRow {
    double m_height = 0.0;
    std::vector<DRW_TableCell> m_cells;
    std::int32_t m_styleId = 0;
    std::int32_t m_overrideStyleType = 2; /*!< DWG override kind: Row. */
};

struct DRW_TableMergedRange {
    int m_topRow = 0;
    int m_leftColumn = 0;
    int m_bottomRow = 0;
    int m_rightColumn = 0;
};

struct DRW_TableContent {
    UTF8STRING m_name;
    UTF8STRING m_description;
    std::vector<DRW_TableColumn> m_columns;
    std::vector<DRW_TableRow> m_rows;
    std::vector<std::uint32_t> m_fieldHandles;
    std::vector<DRW_TableMergedRange> m_mergedRanges;
    std::uint32_t m_tableStyleHandle = 0;
    std::vector<DRW_DwgSubrecordRange> m_subrecordRanges;
    std::int32_t m_overrideStyleType = 4; /*!< DWG override kind: FormattedTableData. */
};

//! Class to handle ACAD_TABLE (AcDbTable).
class DRW_Table : public DRW_Insert {
    SETENTFRIENDS
    friend class dxfTable::Decoder;
    friend class DRW_DwgTableExtensionWriterAccess;
public:
    DRW_Table() {
        eType = DRW::TABLE;
    }
    void setDwgClassNum(std::uint16_t value) {
        if (value >= 500u && value <= 0x7FFFu)
            oType = static_cast<std::int16_t>(value);
    }
    std::uint16_t getDwgClassNum() const {
        return oType >= 500 ? static_cast<std::uint16_t>(oType) : 0u;
    }
    DRW_Table(const DRW_Table& o): DRW_Insert(o),
        m_valueFlag(o.m_valueFlag),
        m_horizontalDirection(o.m_horizontalDirection),
        m_hasSemanticContent(o.m_hasSemanticContent),
        m_semanticContentComplete(o.m_semanticContentComplete),
        m_dataVersion(o.m_dataVersion),
        m_ownerBlockRecordHandle(o.m_ownerBlockRecordHandle),
        m_tableOverrideFlags(o.m_tableOverrideFlags),
        m_borderColorOverrideFlags(o.m_borderColorOverrideFlags),
        m_borderLineweightOverrideFlags(o.m_borderLineweightOverrideFlags),
        m_borderVisibilityOverrideFlags(o.m_borderVisibilityOverrideFlags),
        m_flowDirection(o.m_flowDirection),
        m_horizontalCellMargin(o.m_horizontalCellMargin),
        m_verticalCellMargin(o.m_verticalCellMargin),
        m_tableRowHeightOverrides(o.m_tableRowHeightOverrides),
        m_tableRowAlignmentOverrides(o.m_tableRowAlignmentOverrides),
        m_tableRowTextStyleHandles(o.m_tableRowTextStyleHandles),
        m_tableRowTextStyleNames(o.m_tableRowTextStyleNames),
        m_tableRowTextColors(o.m_tableRowTextColors),
        m_tableRowFillNone(o.m_tableRowFillNone),
        m_tableRowFillColors(o.m_tableRowFillColors),
        m_tableBorderColors(o.m_tableBorderColors),
        m_tableBorderLineweights(o.m_tableBorderLineweights),
        m_tableBorderVisibilities(o.m_tableBorderVisibilities),
        m_hasTableBorderLineweightOverrides(o.m_hasTableBorderLineweightOverrides),
        m_hasTableBorderVisibilityOverrides(o.m_hasTableBorderVisibilityOverrides),
        m_titleSuppressed(o.m_titleSuppressed),
        m_headerSuppressed(o.m_headerSuppressed),
        m_tableStyleHandle(o.m_tableStyleHandle), m_content(o.m_content) {
        eType = DRW::TABLE;
        resetDxfParserState();
    }
    DRW_Table& operator=(const DRW_Table& o) {
        if (this != &o) {
            DRW_Insert::operator=(o);
            m_valueFlag = o.m_valueFlag;
            m_horizontalDirection = o.m_horizontalDirection;
            m_hasSemanticContent = o.m_hasSemanticContent;
            m_semanticContentComplete = o.m_semanticContentComplete;
            m_dataVersion = o.m_dataVersion;
            m_ownerBlockRecordHandle = o.m_ownerBlockRecordHandle;
            m_tableOverrideFlags = o.m_tableOverrideFlags;
            m_borderColorOverrideFlags = o.m_borderColorOverrideFlags;
            m_borderLineweightOverrideFlags = o.m_borderLineweightOverrideFlags;
            m_borderVisibilityOverrideFlags = o.m_borderVisibilityOverrideFlags;
            m_flowDirection = o.m_flowDirection;
            m_horizontalCellMargin = o.m_horizontalCellMargin;
            m_verticalCellMargin = o.m_verticalCellMargin;
            m_tableRowHeightOverrides = o.m_tableRowHeightOverrides;
            m_tableRowAlignmentOverrides = o.m_tableRowAlignmentOverrides;
            m_tableRowTextStyleHandles = o.m_tableRowTextStyleHandles;
            m_tableRowTextStyleNames = o.m_tableRowTextStyleNames;
            m_tableRowTextColors = o.m_tableRowTextColors;
            m_tableRowFillNone = o.m_tableRowFillNone;
            m_tableRowFillColors = o.m_tableRowFillColors;
            m_tableBorderColors = o.m_tableBorderColors;
            m_tableBorderLineweights = o.m_tableBorderLineweights;
            m_tableBorderVisibilities = o.m_tableBorderVisibilities;
            m_hasTableBorderLineweightOverrides =
                o.m_hasTableBorderLineweightOverrides;
            m_hasTableBorderVisibilityOverrides =
                o.m_hasTableBorderVisibilityOverrides;
            m_titleSuppressed = o.m_titleSuppressed;
            m_headerSuppressed = o.m_headerSuppressed;
            m_tableStyleHandle = o.m_tableStyleHandle;
            m_content = o.m_content;
            eType = DRW::TABLE;
            resetDxfParserState();
        }
        return *this;
    }
    // Source/typed BLOCKS pairs transfer one original parsed value, including
    // its parser state and linked owners. Ordinary copies still reset state.
    DRW_Table(DRW_Table&&) noexcept = default;
    DRW_Table& operator=(DRW_Table&&) noexcept = default;

    // TABLE has a distinct, versioned DWG frame and linked-object graph.
    // Direct DWG encoding and the transactional whole-file route admit only
    // the bounded generated AC1018 plain-text profile; unknown retained body
    // subrecords and unqualified source-model fields remain refused.
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                                 std::uint32_t bs=0,
                                 dwgBufferW *strBuf=nullptr,
                                 dwgBufferW *handleBuf=nullptr) override;

private:
    LIBDXFRW_NODISCARD bool encodeDwgWithExtension(DRW::Version version,
                                 dwgBufferW *buf, std::uint32_t bs,
                                 dwgBufferW *strBuf, dwgBufferW *handleBuf,
                                 bool allowExtensionDictionary);
    LIBDXFRW_NODISCARD bool parseDwgWithR21Profile(
        DRW::Version version, dwgBuffer *buf, std::uint32_t bs,
        bool autoCad2007Profile, bool legacyGridRequested);
protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;

public:
    int m_valueFlag = 0;
    DRW_Coord m_horizontalDirection;
    bool m_hasSemanticContent = false;
    bool m_semanticContentComplete = false;
    int m_dataVersion = 0;
    std::uint32_t m_ownerBlockRecordHandle = 0;
    std::uint32_t m_tableOverrideFlags = 0;
    std::uint32_t m_borderColorOverrideFlags = 0;
    std::uint32_t m_borderLineweightOverrideFlags = 0;
    std::uint32_t m_borderVisibilityOverrideFlags = 0;
    int m_flowDirection = 0;
    double m_horizontalCellMargin = 0.0;
    double m_verticalCellMargin = 0.0;
    // ODA §20.4.96.1 table-level title/header/data row height overrides.
    // Output remains refused until their relationship to row-level DXF heights
    // has a lossless typed serializer profile.
    std::array<double, 3> m_tableRowHeightOverrides{{0.0, 0.0, 0.0}};
    // ODA §20.4.96.1 row alignment overrides (title, header, data).
    std::array<int, 3> m_tableRowAlignmentOverrides{{0, 0, 0}};
    // ODA §20.4.96.1 row text-style overrides (title, header, data).
    std::array<std::uint32_t, 3> m_tableRowTextStyleHandles{{0, 0, 0}};
    // DXF TABLE group-7 names for selected title/header/data overrides. DWG
    // input retains the corresponding hard-pointer handles above.
    std::array<UTF8STRING, 3> m_tableRowTextStyleNames;
    // ODA §20.4.96.1 title/header/data row color and fill overrides.
    std::array<DRW_DwgCmColor, 3> m_tableRowTextColors;
    std::array<bool, 3> m_tableRowFillNone{{false, false, false}};
    std::array<DRW_DwgCmColor, 3> m_tableRowFillColors;
    std::array<DRW_DwgCmColor, 18> m_tableBorderColors;
    std::array<int, 18> m_tableBorderLineweights{{}};
    std::array<int, 18> m_tableBorderVisibilities{{}};
    std::array<bool, 18> m_hasTableBorderLineweightOverrides{{}};
    std::array<bool, 18> m_hasTableBorderVisibilityOverrides{{}};
    bool m_titleSuppressed = false;
    bool m_headerSuppressed = false;
    std::uint32_t m_tableStyleHandle = 0;
    DRW_TableContent m_content;

private:
    enum class DxfSubclass {
        Entity,
        BlockReference,
        Table
    };

    DxfSubclass m_dxfSubclass = DxfSubclass::Entity;
    int m_dxfRowsExpected = -1;
    int m_dxfColumnsExpected = -1;
    std::size_t m_dxfRowHeightsRead = 0;
    std::size_t m_dxfColumnWidthsRead = 0;
    std::size_t m_dxfNextCell = 0;
    int m_dxfCurrentCell = -1;
    bool m_dxfInCellValue = false;
    bool m_dxfStructuredCellValue = false;
    unsigned m_dxfValueFields = 0u;
    bool m_dxfDataVersionRead = false;
    bool m_dxfTablePropertiesStarted = false;
    bool m_dxfCurrentCellAlignmentRead = false;
    bool m_dxfCurrentCellTextStyleRead = false;
    bool m_dxfCurrentCellTextHeightRead = false;
    unsigned m_dxfCurrentCellOverridesRead = 0u;
    std::size_t m_dxfTableAlignmentOverridesRead = 0u;
    std::size_t m_dxfTableRowTextStylesRead = 0u;
    std::size_t m_dxfTableRowTextHeightsRead = 0u;
    std::array<std::size_t, 6> m_dxfTableBorderLineweightReads{{}};
    std::array<std::size_t, 6> m_dxfTableBorderVisibilityReads{{}};
    std::size_t m_dxfTableRowTextColorsRead = 0u;
    std::size_t m_dxfTableRowFillNoneRead = 0u;
    std::size_t m_dxfTableRowFillColorsRead = 0u;
    bool m_dxfUnsupportedData = false;
    int m_dxfAttributesExpected = -1;
    int m_dxfAttributesRead = 0;
    int m_dxfAttributesContentIndex = -1;
    // TABLE merge-field observation is fixed-size: each completed cell must
    // have exactly one 173/175/176 in the selected AC1018 source profile.
    DRW::Version m_dxfMergeSourceVersion = DRW::UNKNOWNV;
    std::size_t m_dxfMergeCheckedCells = 0u;
    unsigned m_dxfMergeCurrentFields = 0u;
    bool m_dxfMergeSourceKnown = false;
    bool m_dxfMergeFieldsInvalid = false;
    bool m_dxfMergeFinalized = false;

    void finalizeDxfParse() noexcept;
    DRW_TableCellContent* dxfValueContent() noexcept;
    bool parseDxfCellValue(int code, const std::unique_ptr<dxfReader>& reader);
    bool finishDxfCellValue(const std::unique_ptr<dxfReader>& reader);
    enum DxfValueField : unsigned {
        ValueFlags=1u, ValueType=2u, ValuePayload=4u, ValueSize=8u,
        ValueX=16u, ValueY=32u, ValueZ=64u, ValueUnits=128u,
        ValueFormat=256u, ValueCache=512u
    };

    void resetDxfParserState() noexcept {
        m_dxfSubclass = DxfSubclass::Entity;
        m_dxfRowsExpected = -1;
        m_dxfColumnsExpected = -1;
        m_dxfRowHeightsRead = 0;
        m_dxfColumnWidthsRead = 0;
        m_dxfNextCell = 0;
        m_dxfCurrentCell = -1;
        m_dxfInCellValue = false;
        m_dxfStructuredCellValue = false;
        m_dxfValueFields = 0u;
        m_dxfDataVersionRead = false;
        m_dxfTablePropertiesStarted = false;
        m_dxfCurrentCellAlignmentRead = false;
        m_dxfCurrentCellTextStyleRead = false;
        m_dxfCurrentCellTextHeightRead = false;
        m_dxfCurrentCellOverridesRead = 0u;
        m_dxfTableAlignmentOverridesRead = 0u;
        m_dxfTableRowTextStylesRead = 0u;
        m_dxfTableRowTextHeightsRead = 0u;
        m_dxfTableBorderLineweightReads.fill(0u);
        m_dxfTableBorderVisibilityReads.fill(0u);
        m_dxfTableRowTextColorsRead = 0u;
        m_dxfTableRowFillNoneRead = 0u;
        m_dxfTableRowFillColorsRead = 0u;
        m_dxfUnsupportedData = false;
        m_dxfAttributesExpected = -1;
        m_dxfAttributesRead = 0;
        m_dxfAttributesContentIndex = -1;
        m_dxfMergeSourceVersion = DRW::UNKNOWNV;
        m_dxfMergeCheckedCells = 0u;
        m_dxfMergeCurrentFields = 0u;
        m_dxfMergeSourceKnown = false;
        m_dxfMergeFieldsInvalid = false;
        m_dxfMergeFinalized = false;
    }
};

namespace dxfTableContent { class Decoder; }

//! Owned DXF-only companions not representable by the minimal table view.
//! A decoded source is not a native-DWG encoder or table-rendering certificate.
struct DRW_TableContentDxfMetadata {
    struct CustomItem { UTF8STRING m_name; DRW_CadValue m_value; };
    struct Scope {
        std::int32_t m_customData = 0;
        std::vector<CustomItem> m_customItems;
        DRW_TableStyleCellStyle m_style;
    };
    struct Cell {
        Scope m_scope;
        // Same ordinals as the core cell's contents; null means no override.
        std::vector<std::shared_ptr<const DRW_TableStyleContentFormat>> m_contentFormats;
        std::vector<DRW_TableGeometryContent> m_geometry;
    };
    struct Row { Scope m_scope; std::vector<Cell> m_cells; };
    std::vector<Scope> m_columns;
    std::vector<Row> m_rows;
    DRW_TableStyleCellStyle m_tableStyle;
    // The observed DXF trailer is not established as a field-reference count.
    std::int32_t m_linkedDataUnknown92 = 0;
private:
    friend class dxfTableContent::Decoder;
    std::shared_ptr<DxfReadRetainedLease> m_retainedTextLease;
};

//! Class to handle standalone TABLECONTENT (AcDbTableContent) objects.
class DRW_TableContentObject : public DRW_TableEntry {
    SETOBJFRIENDS
public:
    DRW_TableContentObject() { reset(); }
    void reset(){
        tType = DRW::TABLECONTENT;
        m_content = DRW_TableContent();
        m_parseComplete = false;
        m_semanticContentComplete = false;
        m_dxfMetadata.reset();
        DRW_TableEntry::reset();
    }
protected:
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    // ODA §20.4.97: standalone in AC1021; AC1024+ embeds this payload in TABLE.
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                                 dwgBufferW *strBuf,
                                 dwgBufferW *handleBuf) const;
public:
    DRW_TableContent m_content;
    bool m_parseComplete = false;
    bool m_semanticContentComplete = false;
    // Complete matched DXF schema companions. Copies share immutable metadata;
    // the legacy m_content view is not independently lossless when this exists.
    std::shared_ptr<const DRW_TableContentDxfMetadata> m_dxfMetadata;
    LIBDXFRW_NODISCARD bool validateDwgPayload(DRW::Version version) const;
};

//! Class to handle lwpolyline entity
/*!
*  Class to handle lwpolyline entity
*  @author Rallaz
*/
class DRW_LWPolyline : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_LWPolyline() {
        eType = DRW::LWPOLYLINE;
        elevation = thickness = width = 0.0;
        flags = 0;
        extPoint.x = extPoint.y = 0;
		extPoint.z = 1;
    }
    
    DRW_LWPolyline(const DRW_LWPolyline& p):DRW_Entity(p){
        this->eType = DRW::LWPOLYLINE;
        this->elevation = p.elevation;
        this->thickness = p.thickness;
        this->width = p.width;
        this->flags = p.flags;
		this->extPoint = p.extPoint;
        this->vertexnum = p.vertexnum;
        for (const auto& vertex : p.vertlist)
            this->vertlist.push_back(
                vertex ? std::make_shared<DRW_Vertex2D>(*vertex) : nullptr);
        // The base copy preserves scalar parser state; clone the mutable
        // XDATA values so parseAttribs cannot affect the source entity.
        m_dxfVertexCountSeen = false;
        m_dxfVertexFieldCounts.fill(0);
        copyExtDataFrom(p);
    }
    // Deep-copy assignment to match the deep-copy constructor; the implicit
    // operator= would shallow-copy the shared_ptr vertlist, so two assigned
    // polylines would alias (and mutate) each other's vertices (Rule of 3).
    DRW_LWPolyline& operator=(const DRW_LWPolyline& p) {
        if (this != &p) {
            DRW_Entity::operator=(p);
            eType = DRW::LWPOLYLINE;
            elevation = p.elevation;
            thickness = p.thickness;
            width = p.width;
            flags = p.flags;
            extPoint = p.extPoint;
            vertexnum = p.vertexnum;
            vertlist.clear();
            for (const auto& vertex : p.vertlist)
                vertlist.push_back(
                    vertex ? std::make_shared<DRW_Vertex2D>(*vertex) : nullptr);
            vertex.reset();  // transient build pointer — do not alias p's vertlist
            m_dxfVertexCountSeen = false;
            m_dxfVertexFieldCounts.fill(0);
            // DRW_Entity::operator= aliases shared XDATA; restore ownership
            // isolation after copying the public entity fields.
            copyExtDataFrom(p);
        }
        return *this;
    }

    virtual void applyExtrusion() override;
    void addVertex (DRW_Vertex2D v) {
		std::shared_ptr<DRW_Vertex2D> vert = std::make_shared<DRW_Vertex2D>(v);
        vertlist.push_back(vert);
    }
	std::shared_ptr<DRW_Vertex2D> addVertex () {
		std::shared_ptr<DRW_Vertex2D> vert = std::make_shared<DRW_Vertex2D>();
        vert->stawidth = 0;
        vert->endwidth = 0;
        vert->bulge = 0;
        vertlist.push_back(vert);
        return vert;
    }

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    LIBDXFRW_NODISCARD bool validatePayloadFields() const;
    bool validateDxf() const;
    virtual bool parseDwg(DRW::Version v, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    int vertexnum = 0;        /*!< number of vertex, code 90 */
    int flags;                /*!< polyline flag, code 70, default 0 */
    double width;             /*!< constant width, code 43 */
    double elevation;         /*!< elevation, code 38 */
    double thickness;         /*!< thickness, code 39 */
    DRW_Coord extPoint;       /*!<  Dir extrusion normal vector, code 210, 220 & 230 */
	std::shared_ptr<DRW_Vertex2D> vertex;       /*!< current vertex to add data */
	std::vector<std::shared_ptr<DRW_Vertex2D>> vertlist;  /*!< vertex list */

private:
    bool m_dxfVertexCountSeen = false;
    // DXF parser-only state for 10, 20, 40, 41, 42 and 91. X's unused high
    // bits mark grouped/optional mode; optional slots hold occurrence ordinals
    // in grouped mode and one-based last vertex indices in interleaved mode.
    // Reset on copy, assignment and DWG parse; no data member is added.
    std::array<std::uint32_t, 6> m_dxfVertexFieldCounts{};
};

//! One MLINE vertex carries a baseline point plus per-line segment params.
struct DRW_MLineVertex {
    DRW_Coord position;       /*!< 3BD — centerline (baseline) vertex */
    DRW_Coord vertexDir;      /*!< 3BD — direction along baseline at this vertex */
    DRW_Coord miterDir;       /*!< 3BD — perpendicular for offset (per-vertex) */
    /*!< Per parallel line in style: list of segment parameters (DXF code 41) */
    std::vector<std::vector<double>> segParms;
    /*!< Per parallel line: list of area-fill parameters (DXF code 42) */
    std::vector<std::vector<double>> areaFillParms;
};

//! Class to handle MLINE entity (ODA spec §19.4.78, fixed type 0x2F = 47).
/*!
 *  Multiline: N parallel lines defined by an MLINESTYLE, with shared
 *  baseline vertex array. LibreCAD has no native multiline; the DXF
 *  filter decomposes each MLINE into N RS_Polyline children carrying
 *  XDATA round-trip metadata. See plan §"Round-trip schema".
 */
class DRW_MLine : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_MLine() {
        eType = DRW::MLINE;
        scale = 1.0;
        justification = 0;
        openClosed = 1;
        numLines = 0;
        numVerts = 0;
        styleHandle = 0;
        m_currentParameterVertexIdx = -1;
        m_currentElementIdx = 0;
        m_currentSegFillCount = 0;
    }
    DRW_MLine(const DRW_MLine& o): DRW_Entity(o),
        scale(o.scale), justification(o.justification),
        basePoint(o.basePoint), extPoint(o.extPoint),
        openClosed(o.openClosed), numLines(o.numLines), numVerts(o.numVerts),
        styleName(o.styleName), styleHandle(o.styleHandle),
        vertlist(o.vertlist),
        m_dxfRetainedStyleNameBytes(o.m_dxfRetainedStyleNameBytes) {
        eType = DRW::MLINE;
        resetDxfParserState();
    }
    DRW_MLine& operator=(const DRW_MLine& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            scale = o.scale;
            justification = o.justification;
            basePoint = o.basePoint;
            extPoint = o.extPoint;
            openClosed = o.openClosed;
            numLines = o.numLines;
            numVerts = o.numVerts;
            styleName = o.styleName;
            styleHandle = o.styleHandle;
            m_dxfRetainedStyleNameBytes = o.m_dxfRetainedStyleNameBytes;
            vertlist = o.vertlist;
            eType = DRW::MLINE;
            resetDxfParserState();
        }
        return *this;
    }
    void applyExtrusion() override {}
protected:
    void resetDwgState();
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    bool parseDwgForReader(DRW::Version version, dwgBuffer *buf,
                           std::uint32_t bs, bool &rawOnly);
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
public:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    //! Validate this model and retained DXF parser state before copying it.
    LIBDXFRW_NODISCARD bool validateDxfRecord() const { return validateDxf(); }
    double scale;                  /*!< BD / DXF 40 */
    std::uint8_t justification;          /*!< RC / DXF 70 — 0=top, 1=zero, 2=bottom */
    DRW_Coord basePoint;           /*!< 3BD / DXF 10 20 30 */
    DRW_Coord extPoint{0,0,1};     /*!< BE / DXF 210 220 230 */
    int openClosed;                /*!< BS / DXF 71 — bit 0 closed */
    std::uint8_t numLines;               /*!< RC / DXF 73 — element count */
    std::uint16_t numVerts;              /*!< BS / DXF 72 */
    UTF8STRING styleName;          /*!< DXF code 2 — resolved from styleHandle */
    std::uint32_t styleHandle;           /*!< H / DXF 340 */
    std::vector<DRW_MLineVertex> vertlist;
private:
    struct DxfParameterBlock {
        std::vector<double> segment;
        std::vector<double> areaFill;
    };
    std::size_t m_dxfRetainedStyleNameBytes{0};
    static constexpr std::int32_t kMaxDxfVertices = 5000;
    static constexpr std::int32_t kMaxDxfLines = 255;
    static constexpr std::int32_t kMaxDxfParameters = 5000;

    LIBDXFRW_NODISCARD bool validatePayloadFields() const;
    bool validateDxf() const;

    // Transient state for DXF parseCode multi-vertex/multi-element walk.
    int m_currentParameterVertexIdx;
    int m_currentElementIdx;
    int m_currentSegFillCount;
    // Per-code occurrence ordinals for MLINE's repeated position,
    // segment-direction, and miter-direction vector arrays.
    std::array<std::uint32_t, 9> m_dxfVectorComponentCounts{};
    std::int32_t m_currentSegExpected = -1;
    std::int32_t m_currentAreaExpected = -1;
    int m_currentPendingParameterIdx = -1;
    std::vector<DxfParameterBlock> m_dxfPendingParameters;
    bool m_dxfVertexCountSeen = false;
    bool m_dxfLineCountSeen = false;

    bool attachPendingParameterBlocks();

    void resetDxfParserState() noexcept {
        m_currentParameterVertexIdx = -1;
        m_currentElementIdx = 0;
        m_currentSegFillCount = 0;
        m_dxfVectorComponentCounts.fill(0u);
        m_currentSegExpected = -1;
        m_currentAreaExpected = -1;
        m_currentPendingParameterIdx = -1;
        m_dxfPendingParameters.clear();
        m_dxfVertexCountSeen = false;
        m_dxfLineCountSeen = false;
    }
};

//! Class to handle UNDERLAY entity (PDFUNDERLAY/DGNUNDERLAY/DWFUNDERLAY).
/*!
 *  Three flavors share one class: PDF, DGN, DWF. References an external
 *  file via definitionHandle. LibreCAD has no PDF/DGN/DWF rendering;
 *  the filter decomposes each underlay into a single RS_Polyline showing
 *  the clip boundary as a placeholder.
 */
class DRW_Underlay : public DRW_Entity {
    SETENTFRIENDS
public:
    enum Kind { PDF, DGN, DWF };
    static constexpr std::uint32_t kMaxClipVertices = 5000;
    static constexpr std::uint16_t kDwgClassNumPdf = 523;
    static constexpr std::uint16_t kDwgClassNumDgn = 524;
    static constexpr std::uint16_t kDwgClassNumDwf = 525;
    DRW_Underlay() {
        eType = DRW::UNDERLAY;
        scale = DRW_Coord(1.0, 1.0, 1.0);
        m_currentClipVertexIdx = -1;
        m_currentInverseClipVertexIdx = -1;
    }
    DRW_Underlay(const DRW_Underlay& o): DRW_Entity(o),
        kind(o.kind), position(o.position), scale(o.scale),
        rotation(o.rotation), extPoint(o.extPoint), flags(o.flags),
        contrast(o.contrast), fade(o.fade), definitionHandle(o.definitionHandle),
        clipBoundary(o.clipBoundary), inverseClipBoundary(o.inverseClipBoundary) {
        eType = DRW::UNDERLAY;
        resetDxfParserState();
    }
    DRW_Underlay& operator=(const DRW_Underlay& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            kind = o.kind;
            position = o.position;
            scale = o.scale;
            rotation = o.rotation;
            extPoint = o.extPoint;
            flags = o.flags;
            contrast = o.contrast;
            fade = o.fade;
            definitionHandle = o.definitionHandle;
            clipBoundary = o.clipBoundary;
            inverseClipBoundary = o.inverseClipBoundary;
            eType = DRW::UNDERLAY;
            resetDxfParserState();
        }
        return *this;
    }
    void applyExtrusion() override;
protected:
    void resetDwgState();
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr,
                   dwgBufferW *handleBuf=nullptr) override;
public:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
public:
    Kind kind = PDF;
    DRW_Coord position;
    DRW_Coord scale{1,1,1};
    double rotation = 0.0;          /*!< BD radians (DWG) / DXF 50 degrees */
    DRW_Coord extPoint{0,0,1};
    std::uint8_t flags = 2;               /*!< RC / DXF 280 — default 2 = visible */
    std::uint8_t contrast = 100;          /*!< RC / DXF 281 (0..100) */
    std::uint8_t fade = 0;                /*!< RC / DXF 282 (0..100) */
    std::uint32_t definitionHandle = 0;   /*!< H / DXF 340 */
    std::vector<DRW_Coord> clipBoundary;  /*!< 2D clip in OCS */
    std::vector<DRW_Coord> inverseClipBoundary; /*!< R2010+ inverted clip */
private:
    LIBDXFRW_NODISCARD bool validatePayloadFields() const;
    int m_currentClipVertexIdx;
    int m_currentInverseClipVertexIdx;
    std::uint32_t m_inverseClipVertexCount = 0;
    bool m_inverseClipCountSeen = false;

    void resetDxfParserState() noexcept {
        m_currentClipVertexIdx = -1;
        m_currentInverseClipVertexIdx = -1;
        m_inverseClipVertexCount = 0;
        m_inverseClipCountSeen = false;
    }
};

//! Class to handle insert entries
/*!
*  Class to handle insert entries
*  @author Rallaz
*/
class DRW_Text : public DRW_Line {
    SETENTFRIENDS
protected:
    // Shared by TEXT-family parsers that either delegate to DRW_Text or
    // consume its style field directly (for example ARCALIGNEDTEXT).
    std::size_t m_dxfRetainedTextBytes{0};
    std::size_t m_dxfRetainedStyleBytes{0};

public:
    //! Vertical alignments.
        enum VAlign {
            VBaseLine = 0,  /*!< Top = 0 */
            VBottom,        /*!< Bottom = 1 */
            VMiddle,        /*!< Middle = 2 */
            VTop            /*!< Top = 3 */
        };

    //! Horizontal alignments.
        enum HAlign {
            HLeft = 0,     /*!< Left = 0 */
            HCenter,       /*!< Centered = 1 */
            HRight,        /*!< Right = 2 */
            HAligned,      /*!< Aligned = 3 (if VAlign==0) */
            HMiddle,       /*!< middle = 4 (if VAlign==0) */
            HFit           /*!< fit into point = 5 (if VAlign==0) */
        };

    DRW_Text() {
        eType = DRW::TEXT;
        angle = 0;
        widthscale = 1;
        oblique = 0;
        style = "STANDARD";
        textgen = 0;
        alignH = HLeft;
        alignV = VBaseLine;
    }

    virtual void applyExtrusion() override;

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool validateDxf() const;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    double height = 0.0;       /*!< height text, code 40 */
    UTF8STRING text;           /*!< text string, code 1 */
    double angle;              /*!< rotation angle in degrees from the OCS X axis, code 50 */
    double widthscale;         /*!< width factor, code 41 */
    double oblique;            /*!< oblique angle in degrees, code 51 (DWG radians converted at the boundary) */
    UTF8STRING style;          /*!< style name, code 7 */
    int textgen;               /*!< text generation, code 71 */
    enum HAlign alignH;        /*!< horizontal align, code 72 */
    enum VAlign alignV;        /*!< vertical align, code 73 */
    dwgHandle styleH;          /*!< handle for text style */
};

//! Class to handle ATTRIB entities (block attribute instance).
/*!
*  ATTRIB derives from TEXT in both DXF and DWG formats. It carries the
*  attribute tag plus a flags byte (group 70: 1=invisible, 2=constant,
*  4=verify, 8=preset). In DWG, ATTRIBs follow their owning INSERT and
*  are routed to DRW_Insert::attlist by the dispatcher.
*/
class DRW_Attrib : public DRW_Text {
    SETENTFRIENDS
    friend class dxfAttdef::Decoder;
private:
    std::size_t m_dxfRetainedTagBytes{0};
    // Earlier files may contain the tolerated embedded multiline header.
    // Keep the host values until the later embedded marker resolves its role.
    struct DxfLegacyAttributeHeader {
        int textgen{0};
        int alignH{0};
        int candidateType{0};
        bool active{false};
        bool typeSeen{false};
        bool horizontalSeen{false};
    } m_dxfLegacyAttributeHeader;

public:
    DRW_Attrib() {
        eType = DRW::ATTRIB;
        attribFlags = 0;
        lockPosition = false;
        attVersion = 0;
        m_attributeType = 1;
    }
    // Out-of-line so unique_ptr<DRW_MText> works with the forward declaration
    // (the DRW_MText destructor must be visible at the call site).
    ~DRW_Attrib() override;
    DRW_Attrib(const DRW_Attrib&);
    DRW_Attrib& operator=(const DRW_Attrib&);
    DRW_Attrib(DRW_Attrib&&) noexcept;
    DRW_Attrib& operator=(DRW_Attrib&&) noexcept;

protected:
    void resetAttribDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    UTF8STRING tag;            /*!< attribute tag, code 2 */
    std::uint8_t attribFlags;        /*!< attribute flags, code 70 (1=invisible, 2=constant, 4=verify, 8=preset) */
    int m_fieldLength = 0;   /*!< field length (obsolete), DXF code 73 in AcDbAttribute; DWG fieldLen BS */
    bool lockPosition;         /*!< lock position flag (R2010+) */
    std::uint8_t attVersion;         /*!< version byte (R2010+); 0=plain TEXT-style, >0=MText-style */
    std::uint8_t m_attributeType;    /*!< R2018+ attribute type: 1=single-line, 2=multi-line ATTRIB, 4=multi-line ATTDEF */
    std::uint8_t keepDuplicateRecords = 0; /*!< DXF xrecord duplicate-record policy */
    bool hasDxfXrecord = false; /*!< DXF AcDbXrecord subclass presence; independent of its default-valued fields */
    /* R2018+ multiline ATTRIB/ATTDEF outer annotative state. This is
       separate from the nested MTEXT object's own annotative fields. */
    std::vector<std::uint8_t> m_r2018OuterAnnotativeData;
    std::uint16_t m_r2018OuterAnnotativeUnknown = 0;
    std::uint32_t m_r2018OuterAnnotativeAppHandle = 0;
    // Resolved APPID identity for the outer hard-pointer reference. The
    // numeric handle is source-drawing-local; DWG writers use this name to
    // register and remap the target into the output drawing.
    std::string m_r2018OuterAnnotativeAppIdName;
    /* MText-style payload (R2010+).  Non-null iff attVersion > 0 (DWG) or the
       AcDbMText nested subclass was seen (DXF).  Carries the multi-line text
       and formatting (paragraph breaks, font runs, etc.) that the single-line
       `text` field can't represent. */
    std::unique_ptr<DRW_MText> mtext;

protected:
    // DXF R2018 places the attribute type in the AcDbAttribute subclass,
    // where code 71 otherwise means TEXT generation flags.
    bool dxfInAttributeSubclass = false;
    bool dxfInAttributeXrecord = false;
    bool dxfAfterAttributeXrecord = false;
};

//! Class to handle ATTDEF entities (block attribute definition).
/*!
*  ATTDEF extends ATTRIB with a prompt string. Lives in BLOCK definitions
*  as a template; the corresponding ATTRIB instance carries the runtime
*  value.
*/
class DRW_Attdef : public DRW_Attrib {
    SETENTFRIENDS
    friend class dxfAttdef::Decoder;
private:
    std::size_t m_dxfRetainedPromptBytes{0};

public:
    DRW_Attdef() {
        eType = DRW::ATTDEF;
    }

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    void resetDwgState();
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    UTF8STRING prompt;         /*!< prompt string, code 3 */
};

//! Typed view of the legacy linked-MTEXT column XDATA stored under APPID ACAD.
/*! The view is computed from DRW_MText::extData and does not consume, reorder,
 * rewrite, or join the raw XDATA or the separately represented MTEXT entities.
 * The three declared counts are kept distinct because the producer format can
 * carry different metadata, height-list, and linked-entity counts. */
struct DRW_MTextLegacyColumnXData {
    bool columnInfoPresent = false;
    std::uint16_t columnType = 0;
    std::int32_t declaredColumnCount = 0;
    bool autoHeight = false;
    bool flowReversed = false;
    double columnWidth = 0.0;
    double columnGutter = 0.0;
    bool heightListPresent = false;
    std::int32_t declaredHeightCount = 0;
    std::vector<double> columnHeights;
    bool linkedColumnsPresent = false;
    std::int32_t declaredLinkedColumnCount = 0;
    std::vector<std::uint32_t> linkedColumnHandles;
    bool definedHeightPresent = false;
    double definedHeight = 0.0;
};

//! Result of reading the typed legacy-column view from an MTEXT's ACAD XDATA.
/*! Valid means the recognized bracket profile was structurally parsed. It
 * does not establish producer conformance, native rendering semantics, or
 * support for linked-column aggregation. */
enum class DRW_MTextLegacyColumnXDataStatus : std::uint8_t {
    NotPresent,
    Valid,
    Malformed
};

//! Class to handle insert entries
/*!
*  Class to handle insert entries
*  @author Rallaz
*/
class DRW_MText : public DRW_Text {
    SETENTFRIENDS
    friend class dxfAttdef::Decoder;
    // ATTRIB / ATTDEF embed a DRW_MText for the AcDbMText nested subclass; let
    // them route DXF group codes via the protected parseCode().
    friend class DRW_Attrib;
    friend class DRW_Attdef;
public:
    //! Attachments.
    enum Attach {
        TopLeft = 1,
        TopCenter,
        TopRight,
        MiddleLeft,
        MiddleCenter,
        MiddleRight,
        BottomLeft,
        BottomCenter,
        BottomRight
    };

    DRW_MText() {
        eType = DRW::MTEXT;
        interlin = 1;
        alignV = (VAlign)TopLeft;
        textgen = 1;
        hasXAxisVec = false; // if true need to calculate angle from secPoint vector
    }

    //! Read recognized ACAD legacy-column brackets without changing extData.
    //! Valid reports structural parsing of this profile only, not native
    //! semantics or producer-wide compatibility.
    //! Linked MTEXT records remain independent entities; this does not merge
    //! them or establish rendering semantics.
    LIBDXFRW_NODISCARD DRW_MTextLegacyColumnXDataStatus getLegacyColumnXData(
        DRW_MTextLegacyColumnXData& data) const;

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    void updateAngle();    // recalculate angle if 'hasXAxisVec' is true
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

private:
    // MTEXT chunks may span many physical group-3/group-1 records. Keep the
    // aggregate logical text charge with the parsed value through callback
    // publication/destruction, not just with the most recent reader token.
    std::shared_ptr<DxfReadRetainedLease> m_dxfRetainedTextLease;
    std::size_t m_dxfRetainedBackgroundColorNameBytes{0};

public:
    double interlin;              /*!< linespacing factor, code 44 */
    std::uint16_t linespacingStyle = 1; /*!< linespacing style, code 73 (1=at least, 2=exact) */
    /** Defined height, code 46 (R2007+).
     *
     * Both DXF and the R2007+ DWG main MTEXT fields fill this slot.
     * m_r2018RectHeight belongs to the separate R2018 redundant context
     * (embedded DXF group 41) and must not substitute for this value. */
    double m_definedHeight = 0.0;
    bool m_definedHeightPresent = false; /*!< Preserve an explicitly supplied zero. */
    std::int32_t m_backgroundFlags = 0;
    double m_backgroundScale = 0.0; /*!< background-fill box scale, code 45 (DWG BitDouble) */
    int m_backgroundColor = 0;      /*!< background fill colour as ACI, code 63 */
    /** Background fill colour as a 24-bit true colour, code 421; -1 when absent.
     *
     * Separate from the ACI above because the two are separate groups that a
     * file can carry together -- the reference calls 63 required even when a
     * true colour is used. They shared one member, so whichever arrived last
     * overwrote the other and was then read back as the wrong kind of colour.
     *
     * -1 rather than 0 for "absent", matching DRW_Entity::color24: 0 is a
     * legal true colour (black), and a zero sentinel silently drops it. */
    std::int32_t m_backgroundColorTrue = -1;
    /** Legacy LibreCAD field name retained for source compatibility.
     *
     * New code should use m_backgroundColorTrue. Both members are kept
     * separate because existing consumers assign these public fields
     * directly; backgroundTrueColorForOutput() reconciles the legacy field
     * when an older consumer constructs an MTEXT for writing. Readers keep
     * both fields synchronized.
     */
    std::int32_t m_backgroundTrueColor = -1;
    std::string m_backgroundColorName;  /*!< background fill colour by name, code 431 */
    std::int32_t m_backgroundTransparency = 0;
    bool m_r2018IsNotAnnotative = false;
    bool m_r2018ReallyLocked = false;
    std::uint16_t m_r2018Version = 0;
    bool m_r2018DefaultFlag = false;
    std::uint32_t m_r2018AppIdHandle = 0;
    std::int32_t m_r2018Attachment = 0;
    DRW_Coord m_r2018XAxisDir;
    DRW_Coord m_r2018InsertionPoint;
    double m_r2018RectWidth = 0.0;
    double m_r2018RectHeight = 0.0;
    double m_r2018ExtentsHeight = 0.0;
    double m_r2018ExtentsWidth = 0.0;
    std::uint16_t m_r2018ColumnType = 0;
    std::int32_t m_r2018ColumnCount = 0;
    double m_r2018ColumnWidth = 0.0;
    double m_r2018ColumnGutter = 0.0;
    bool m_r2018ColumnAutoHeight = false;
    bool m_r2018ColumnFlowReversed = false;
    std::vector<double> m_r2018ColumnHeights;
    //! True when an R2018 standalone MTEXT embedded-column object was parsed.
    //! Its duplicated points and dimensions are independent of the main
    //! MTEXT fields and must not be regenerated from them on DXF export.
    bool m_r2018DxfColumnContextPresent = false;
    std::vector<std::uint8_t> m_r2018AnnotativeData;
    std::uint16_t m_r2018AnnotativeUnknown = 0;
    std::uint32_t m_r2018AnnotativeAppHandle = 0;
    /** Raw method from a parsed R2004+ background CMC; 0xFF means that no
     * DWG source method is retained and the writer should choose canonically
     * from the public scalar/RGB fields. Unsupported methods remain visible
     * but are not silently rewritten by the DWG encoder. */
    std::uint8_t m_backgroundColorDwgMethod = 0xFFu;
    std::uint8_t m_backgroundColorDwgFlags = 0u;
    std::uint16_t m_backgroundColorDwgIndex = 0u;
    bool m_backgroundColorDwgMetadataPresent = false;
    std::int32_t backgroundTrueColorForOutput() const noexcept {
        return m_backgroundColorTrue != -1 ? m_backgroundColorTrue
                                           : m_backgroundTrueColor;
    }
private:
    bool hasXAxisVec; /* renamed by djm for better description */
    enum class DxfOrientationMode { LegacyApi, Rotation, Direction };
    LIBDXFRW_NODISCARD DxfOrientationMode dxfOrientationForOutput() const;
    bool m_dxfOrientationSeen = false;
    bool m_dxfOrientationSnapshotValid = false;
    double m_dxfAngleSnapshot = 0.0;
    DRW_Coord m_dxfDirectionSnapshot;
    // Parser scope is transient; copied/moved models retain orientation and
    // column values but must not resume parsing inside either nested grammar.
    struct DxfOrientationScope {
        enum class Mode : std::uint8_t {
            Main,
            StandaloneColumnObject,
            EmbeddedAttributeMText
        } mode = Mode::Main;
        std::uint8_t directionComponents = 0;
        std::uint8_t insertionComponents = 0;
        bool attachmentSeen = false;
        bool rectangleWidthSeen = false;
        bool rectangleHeightSeen = false;
        bool totalWidthSeen = false;
        bool totalHeightSeen = false;
        bool columnTypeSeen = false;
        bool columnCountSeen = false;
        bool columnWidthSeen = false;
        bool columnGutterSeen = false;
        bool autoHeightSeen = false;
        bool flowReversedSeen = false;
        void reset() noexcept {
            mode = Mode::Main;
            directionComponents = 0;
            insertionComponents = 0;
            attachmentSeen = false;
            rectangleWidthSeen = false;
            rectangleHeightSeen = false;
            totalWidthSeen = false;
            totalHeightSeen = false;
            columnTypeSeen = false;
            columnCountSeen = false;
            columnWidthSeen = false;
            columnGutterSeen = false;
            autoHeightSeen = false;
            flowReversedSeen = false;
        }
        DxfOrientationScope() = default;
        DxfOrientationScope(const DxfOrientationScope&) noexcept {}
        DxfOrientationScope(DxfOrientationScope&&) noexcept {}
        DxfOrientationScope& operator=(const DxfOrientationScope&) noexcept {
            reset(); return *this;
        }
        DxfOrientationScope& operator=(DxfOrientationScope&&) noexcept {
            reset(); return *this;
        }
    } m_dxfOrientationScope;
    LIBDXFRW_NODISCARD bool finalizeDxfColumnObject() const noexcept;
};

//! A bounded legacy MTEXT main-subclass column carrier from DXF input.
/*! This distinct runtime type keeps original column groups separate from
 * both common linetype/rotation and the R2018 embedded-column grammar. Its
 * group values are observations, not an output or native-rendering claim.
 * Copying it to a plain DRW_MText deliberately discards the carrier. */
class DRW_MTextLegacyColumns final : public DRW_MText {
public:
    struct Group {
        int code = 0;
        double value = 0.0;
    };
    struct Source {
        DRW::Version version = DRW::UNKNOWNV;
        bool binary = false;
        std::vector<Group> groups;
    private:
        friend class dxfRW;
        std::shared_ptr<DxfReadRetainedLease> retainedLease;
    };
    // Copies share the immutable source and its retained-byte charge.
    std::shared_ptr<const Source> columnSource;

protected:
    bool encodeDwg(DRW::Version, dwgBufferW*, std::uint32_t = 0,
                   dwgBufferW* = nullptr, dwgBufferW* = nullptr) override {
        return false;
    }
};

//! Class to handle RTEXT (RText, AutoCAD Express Tools "reactive text").
/*!
*  RTEXT renders text generated at view time from a DIESEL expression (or an
*  xref path).  libdxfrw has no RText-specific model; the entity is mapped onto
*  DRW_Text (single-line) so it renders — the literal text if present, else the
*  raw DIESEL/xref string rides on DRW_Text::text.  Delivered via addText.
*  DWG type 1159 / AcDbRText; field order per the read-only dwg-ts reference
*  decoder (insertion 3BD, extrusion 3BD, rotation BD, height BD, flags BS,
*  text TV, then the style handle).
*/
class DRW_RText : public DRW_Text {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 521;
    DRW_RText() {
        eType = DRW::TEXT;
        m_rTextFlags = 0;
    }
protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
public:
    int m_rTextFlags;   /*!< RTEXT flags, code 70 (bit 0: DIESEL vs xref path) */
};

//! Class to handle ARCALIGNEDTEXT (AcDbArcAlignedText, Express Tools arc text).
/*!
*  Arc-aligned text is a legacy Express Tools entity whose glyphs follow an arc.
*  libdxfrw has no arc-text model; it is mapped onto DRW_Text (delivered via
*  addText) as a 2D approximation — applyArcApproximation() places the text at
*  the arc mid-point with the baseline tangent to the arc.  The full arc/text
*  parameters are retained on the object.  DWG type 1163; field order per the
*  read-only dwg-ts reference decoder (ten TV strings, then center 3BD, radius
*  BD, start/end angle BD, extrusion 3BD, colour BL, eleven BS flags, arc H).
*/
class DRW_ArcAlignedText : public DRW_Text {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 522;
    DRW_ArcAlignedText() {
        eType = DRW::TEXT;
        m_radius = 0.0;
        m_startAngle = 0.0;
        m_endAngle = 0.0;
        m_rawColor = 0;
        m_characterSet = 0;
        m_pitchAndFamily = 0;
        m_isShx = 0;
        m_isBold = 0;
        m_isItalic = 0;
        m_isUnderlined = 0;
        m_alignment = 0;
        m_isReverse = 0;
        m_wizardFlag = 0;
        m_textPosition = 0;
        m_textDirection = 0;
        m_arcHandle = 0;
    }
    //! Place the text at the arc mid-point with a tangent baseline (2D approx),
    //! deriving DRW_Text::basePoint / angle / height from the arc parameters.
    void applyArcApproximation();
protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
public:
    DRW_Coord m_center;          /*!< arc center, code 10/20/30 */
    double m_radius;             /*!< arc radius, code 40 */
    double m_startAngle;         /*!< start angle in radians, code 50 (DXF degrees) */
    double m_endAngle;           /*!< end angle in radians, code 51 (DXF degrees) */
    UTF8STRING m_textSize;       /*!< text size (D2T string), code 42 */
    UTF8STRING m_xScale;         /*!< width factor (D2T), code 41 */
    UTF8STRING m_charSpacing;    /*!< character spacing (D2T), code 43 */
    UTF8STRING m_offsetFromArc;  /*!< offset from arc (D2T), code 44 */
    UTF8STRING m_rightOffset;    /*!< right offset (D2T), code 45 */
    UTF8STRING m_leftOffset;     /*!< left offset (D2T), code 46 */
    UTF8STRING m_fontName;       /*!< font name, code 2 */
    UTF8STRING m_bigFontName;    /*!< big-font name, code 3 */
    int m_rawColor;              /*!< raw color, code 90 */
    int m_characterSet;          /*!< code 77 */
    int m_pitchAndFamily;        /*!< code 78 */
    int m_isShx;                 /*!< code 79 */
    int m_isBold;                /*!< code 74 */
    int m_isItalic;              /*!< code 75 */
    int m_isUnderlined;          /*!< code 76 */
    int m_alignment;             /*!< code 72 */
    int m_isReverse;             /*!< code 70 */
    int m_wizardFlag;            /*!< code 280 */
    int m_textPosition;          /*!< code 73 */
    int m_textDirection;         /*!< code 71 */
    std::uint32_t m_arcHandle;   /*!< handle of the followed arc, code 330 */

private:
    std::size_t m_dxfRetainedFontNameBytes{0};
    std::size_t m_dxfRetainedBigFontNameBytes{0};
    std::array<std::size_t, 6> m_dxfRetainedD2TFieldBytes{};
};

//! Class to handle vertex
/*!
*  Class to handle vertex  for polyline entity
*  @author Rallaz
*/
class DRW_Vertex : public DRW_Point {
    SETENTFRIENDS
    friend class dxfCompound::Decoder;
public:
    enum class DwgSubtype {
        Auto,
        Vertex2D,
        Vertex3D,
        Mesh,
        Polyface,
        PolyfaceFace
    };

    DRW_Vertex() {
        eType = DRW::VERTEX;
        stawidth = endwidth = bulge = 0;
        vindex1 = vindex2 = vindex3 = vindex4 = 0;
        flags = identifier = 0;
        m_dwgSubtype = DwgSubtype::Auto;
    }
    DRW_Vertex(double sx, double sy, double sz, double b) {
        eType = DRW::VERTEX;
        stawidth = endwidth = 0;
        vindex1 = vindex2 = vindex3 = vindex4 = 0;
        flags = identifier = 0;
        m_dwgSubtype = DwgSubtype::Auto;
        basePoint.x = sx;
        basePoint.y =sy;
        basePoint.z =sz;
        bulge = b;
    }
    DRW_Vertex(const DRW_Vertex& o): DRW_Point(o),
        stawidth(o.stawidth), endwidth(o.endwidth), bulge(o.bulge),
        flags(o.flags), tgdir(o.tgdir), vindex1(o.vindex1),
        vindex2(o.vindex2), vindex3(o.vindex3), vindex4(o.vindex4),
        identifier(o.identifier), m_dwgSubtype(o.m_dwgSubtype) {
        clearParserCursor();
    }
    DRW_Vertex& operator=(const DRW_Vertex& o) {
        if (this != &o) {
            DRW_Point::operator=(o);
            stawidth = o.stawidth;
            endwidth = o.endwidth;
            bulge = o.bulge;
            flags = o.flags;
            tgdir = o.tgdir;
            vindex1 = o.vindex1;
            vindex2 = o.vindex2;
            vindex3 = o.vindex3;
            vindex4 = o.vindex4;
            identifier = o.identifier;
            m_dwgSubtype = o.m_dwgSubtype;
            clearParserCursor();
        }
        return *this;
    }
    DRW_Vertex(DRW_Vertex&&) noexcept = default;
    DRW_Vertex& operator=(DRW_Vertex&&) noexcept = default;
    void setDwgSubtype(DwgSubtype subtype) { m_dwgSubtype = subtype; }
    DwgSubtype dwgSubtype() const { return m_dwgSubtype; }

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    using DRW_Point::parseDwg;
    LIBDXFRW_NODISCARD bool validatePayloadFields() const;
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0, double el=0);
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    double stawidth;          /*!< Start width, code 40 */
    double endwidth;          /*!< End width, code 41 */
    double bulge;             /*!< bulge, code 42 */

    int flags;                 /*!< vertex flag, code 70, default 0 */
    double tgdir = 0.0;     /*!< curve fit tangent direction in degrees, DXF code 50 */
    int vindex1;             /*!< polyface mesh vertex index, code 71, default 0 */
    int vindex2;             /*!< polyface mesh vertex index, code 72, default 0 */
    int vindex3;             /*!< polyface mesh vertex index, code 73, default 0 */
    int vindex4;             /*!< polyface mesh vertex index, code 74, default 0 */
    int identifier;           /*!< vertex identifier, code 91, default 0 */
private:
    DwgSubtype m_dwgSubtype {DwgSubtype::Auto};
};

//! DWG-only SEQEND terminator used by POLYLINE/INSERT owned chains.
class DRW_SeqEnd : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_SeqEnd() {
        eType = DRW::SEQEND;
    }
    void applyExtrusion() override {}

protected:
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                   dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle polyline entity
/*!
*  Class to handle polyline entity
*  @author Rallaz
*/
class DRW_Polyline : public DRW_Point {
    SETENTFRIENDS
    friend class dxfCompound::Decoder;
public:
    DRW_Polyline() {
        eType = DRW::POLYLINE;
        defstawidth = defendwidth = 0.0;
        basePoint.x = basePoint.y = 0.0;
        flags = vertexcount = facecount = 0;
        smoothM = smoothN = curvetype = 0;
    }
    DRW_Polyline(const DRW_Polyline& p): DRW_Point(p) {
        eType = DRW::POLYLINE;
        flags = p.flags;
        defstawidth = p.defstawidth;
        defendwidth = p.defendwidth;
        vertexcount = p.vertexcount;
        facecount = p.facecount;
        smoothM = p.smoothM;
        smoothN = p.smoothN;
        curvetype = p.curvetype;
        for (const auto& vertex : p.vertlist)
            vertlist.push_back(
                vertex ? std::make_shared<DRW_Vertex>(*vertex) : nullptr);
        hadlesList = p.hadlesList;
        firstEH = p.firstEH;
        lastEH = p.lastEH;
        seqEndH = p.seqEndH;
        seqEndEntity = p.seqEndEntity
            ? std::make_shared<DRW_SeqEnd>(*p.seqEndEntity) : nullptr;
        clearParserCursor();
    }
    DRW_Polyline& operator=(const DRW_Polyline& p) {
        if (this != &p) {
            DRW_Point::operator=(p);
            eType = DRW::POLYLINE;
            flags = p.flags;
            defstawidth = p.defstawidth;
            defendwidth = p.defendwidth;
            vertexcount = p.vertexcount;
            facecount = p.facecount;
            smoothM = p.smoothM;
            smoothN = p.smoothN;
            curvetype = p.curvetype;
            vertlist.clear();
            for (const auto& vertex : p.vertlist)
                vertlist.push_back(
                    vertex ? std::make_shared<DRW_Vertex>(*vertex) : nullptr);
            hadlesList = p.hadlesList;
            firstEH = p.firstEH;
            lastEH = p.lastEH;
            seqEndH = p.seqEndH;
            seqEndEntity = p.seqEndEntity
                ? std::make_shared<DRW_SeqEnd>(*p.seqEndEntity) : nullptr;
            clearParserCursor();
        }
        return *this;
    }
    DRW_Polyline(DRW_Polyline&&) noexcept = default;
    DRW_Polyline& operator=(DRW_Polyline&&) noexcept = default;
    void applyExtrusion() override;
    void addVertex (DRW_Vertex v) {
        auto vert = std::make_shared<DRW_Vertex>(v);
        // Replace the copied shared metadata with independent XDATA values.
        vert->extData.clear();
        vert->extData.reserve(v.extData.size());
        vert->clearParserCursor();
        for (const auto& value : v.extData)
            vert->extData.push_back(
                value ? std::make_shared<DRW_Variant>(*value) : nullptr);
        vert->pendingAppIdResolutions = v.pendingAppIdResolutions;
        vert->pendingLayerRefResolutions = v.pendingLayerRefResolutions;
        vertlist.push_back(vert);
    }
    void appendVertex (std::shared_ptr<DRW_Vertex> const& v) {
        vertlist.push_back(v);
    }
    void setDwgSeqEndHandle(std::uint32_t ref) {
        seqEndH.code = ref == 0 ? 0 : 5;
        seqEndH.ref = ref;
        seqEndH.size = 0;
        for (std::uint32_t t = ref; t != 0; t >>= 8)
            ++seqEndH.size;
    }
    std::uint32_t dwgSeqEndHandle() const { return seqEndH.ref; }
    LIBDXFRW_NODISCARD std::size_t dwgHandleListSize() const noexcept {
        return hadlesList.size();
    }
    LIBDXFRW_NODISCARD bool isDwgVertexCompatible(
        const DRW_Vertex& vertex) const noexcept;

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    LIBDXFRW_NODISCARD bool validatePayloadFields() const;
    enum class PolyfaceVertexRole { Invalid, Coordinate, Face };
    static PolyfaceVertexRole polyfaceVertexRole(const DRW_Vertex& vertex) noexcept;
    LIBDXFRW_NODISCARD bool validateVertexTypesDxf() const noexcept;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    int flags;               /*!< polyline flag, code 70, default 0 */
    double defstawidth;      /*!< Start width, code 40, default 0 */
    double defendwidth;      /*!< End width, code 41, default 0 */
    int vertexcount;         /*!< polygon mesh M vertex or  polyface vertex num, code 71, default 0 */
    int facecount;           /*!< polygon mesh N vertex or  polyface face num, code 72, default 0 */
    int smoothM;             /*!< smooth surface M density, code 73, default 0 */
    int smoothN;             /*!< smooth surface M density, code 74, default 0 */
    int curvetype;           /*!< curves & smooth surface type, code 75, default 0 */

    std::vector<std::shared_ptr<DRW_Vertex>> vertlist;  /*!< vertex list */
    /*!< Optional DXF SEQEND metadata for this classic POLYLINE's owned chain. */
    std::shared_ptr<DRW_SeqEnd> seqEndEntity;

private:
    LIBDXFRW_NODISCARD bool encodeDwgWithVertexRoles(DRW::Version version,
        dwgBufferW* buf, dwgBufferW* handleBuf, bool useSoftVertexPointers);
    std::list<std::uint32_t>hadlesList; //list of handles, only in 2004+
    std::uint32_t firstEH = 0;  //handle of first entity, only in pre-2004
    std::uint32_t lastEH = 0;   //handle of last entity, only in pre-2004
    dwgHandle seqEndH;    //handle of SEQEND entity
};


//! Class to handle spline entity
/*!
*  Class to handle spline entity
*  @author Rallaz
*/
class DRW_Spline : public DRW_Entity {
    SETENTFRIENDS
    // HATCH/MPOLYGON boundary splines reuse the completed DXF payload checks.
    friend class DRW_Hatch;
public:
    DRW_Spline() {
        eType = DRW::SPLINE;
        flags = nknots = ncontrol = nfit = 0;
        m_scenario = 0;
        m_splineFlags1 = 0;
        m_knotParam = 15;
        tolknot = tolcontrol = tolfit = 0.0000001;

    }
    DRW_Spline(const DRW_Spline& o): DRW_Entity(o),
        normalVec(o.normalVec), tgStart(o.tgStart), tgEnd(o.tgEnd),
        flags(o.flags), degree(o.degree), m_scenario(o.m_scenario),
        m_splineFlags1(o.m_splineFlags1), m_knotParam(o.m_knotParam),
        nknots(o.nknots), ncontrol(o.ncontrol), nfit(o.nfit),
        tolknot(o.tolknot), tolcontrol(o.tolcontrol), tolfit(o.tolfit),
        knotslist(o.knotslist), weightlist(o.weightlist),
        m_dxfDegreeSeen(false), m_dxfKnotCountSeen(false),
        m_dxfControlCountSeen(false), m_dxfFitCountSeen(false) {
        for (const auto& point : o.controllist)
            controllist.push_back(
                point ? std::make_shared<DRW_Coord>(*point) : nullptr);
        for (const auto& point : o.fitlist)
            fitlist.push_back(
                point ? std::make_shared<DRW_Coord>(*point) : nullptr);
        m_dxfControlPointCursor.reset();
        m_dxfFitPointCursor.reset();
        clearParserCursor();
    }
    DRW_Spline& operator=(const DRW_Spline& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            normalVec = o.normalVec;
            tgStart = o.tgStart;
            tgEnd = o.tgEnd;
            flags = o.flags;
            degree = o.degree;
            m_scenario = o.m_scenario;
            m_splineFlags1 = o.m_splineFlags1;
            m_knotParam = o.m_knotParam;
            nknots = o.nknots;
            ncontrol = o.ncontrol;
            nfit = o.nfit;
            tolknot = o.tolknot;
            tolcontrol = o.tolcontrol;
            tolfit = o.tolfit;
            knotslist = o.knotslist;
            weightlist = o.weightlist;
            controllist.clear();
            for (const auto& point : o.controllist)
                controllist.push_back(
                    point ? std::make_shared<DRW_Coord>(*point) : nullptr);
            fitlist.clear();
            for (const auto& point : o.fitlist)
                fitlist.push_back(
                    point ? std::make_shared<DRW_Coord>(*point) : nullptr);
            m_dxfControlPointCursor.reset();
            m_dxfFitPointCursor.reset();
            m_dxfDegreeSeen = false;
            m_dxfKnotCountSeen = false;
            m_dxfControlCountSeen = false;
            m_dxfFitCountSeen = false;
            clearParserCursor();
        }
        return *this;
    }
    DRW_Spline(DRW_Spline&&) noexcept = default;
    DRW_Spline& operator=(DRW_Spline&&) noexcept = default;
    virtual void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    LIBDXFRW_NODISCARD bool validatePayloadFields(bool allowMixedLists = false) const;
    LIBDXFRW_NODISCARD bool validateHatchBoundaryDxf() const;
    virtual bool validateDxf() const;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
    // Spline payload (scenario/degree/knots/ctrl/fit) WITHOUT the leading
    // common-entity parse or the trailing entity-handle data.  Shared with
    // DRW_Helix, whose AcDbHelix trailer follows the spline body (Phase 8a-1).
    bool parseDwgSplineBody(DRW::Version version, dwgBuffer *buf);
    void encodeDwgSplineBody(DRW::Version version, dwgBufferW *buf) const;

public:
//    double ex;                /*!< normal vector x coordinate, code 210 */
//    double ey;                /*!< normal vector y coordinate, code 220 */
//    double ez;                /*!< normal vector z coordinate, code 230 */
    // DXF's optional extrusion direction defaults to (0,0,1). DWG parsing
    // initializes this independently in resetDwgState().
    DRW_Coord normalVec{0.0, 0.0, 1.0}; /*!< normal vector, code 210, 220, 230 */
    DRW_Coord tgStart;        /*!< start tangent, code 12, 22, 32 */
//    double tgsx;              /*!< start tangent x coordinate, code 12 */
//    double tgsy;              /*!< start tangent y coordinate, code 22 */
//    double tgsz;              /*!< start tangent z coordinate, code 32 */
    DRW_Coord tgEnd;          /*!< end tangent, code 13, 23, 33 */
//    double tgex;              /*!< end tangent x coordinate, code 13 */
//    double tgey;              /*!< end tangent y coordinate, code 23 */
//    double tgez;              /*!< end tangent z coordinate, code 33 */
    int flags;                /*!< spline flag, code 70 */
    int degree = 0;           /*!< degree of the spline, code 71 */
    std::int32_t m_scenario;         /*!< DWG spline scenario: 1=control points, 2=fit points */
    std::int32_t m_splineFlags1;     /*!< R2013+ method/closed/knot-parameter flags */
    std::int32_t m_knotParam;        /*!< R2013+ knot parameterization selector */
    std::int32_t nknots;            /*!< number of knots, code 72, default 0 */
    std::int32_t ncontrol;          /*!< number of control points, code 73, default 0 */
    std::int32_t nfit;              /*!< number of fit points, code 74, default 0 */
    double tolknot;           /*!< knot tolerance, code 42, default 0.0000001 */
    double tolcontrol;        /*!< control point tolerance, code 43, default 0.0000001 */
    double tolfit;            /*!< fit point tolerance, code 44, default 0.0000001 */

    std::vector<double> knotslist;           /*!< knots list, code 40 */
    std::vector<double> weightlist;          /*!< weight list, code 41 */
    std::vector<std::shared_ptr<DRW_Coord>> controllist;  /*!< control points list, code 10, 20 & 30 */
    std::vector<std::shared_ptr<DRW_Coord>> fitlist;      /*!< fit points list, code 11, 21 & 31 */

private:
    static constexpr std::int32_t kMaxDxfItems = 1000000;
    static constexpr std::int32_t kMaxDxfDegree = 1024;

    struct DxfPointComponentCursor {
        std::size_t x = 0;
        std::size_t y = 0;
        std::size_t z = 0;
    };
    static_assert(sizeof(std::shared_ptr<DxfPointComponentCursor>)
                      == sizeof(std::shared_ptr<DRW_Coord>)
                  && alignof(std::shared_ptr<DxfPointComponentCursor>)
                      == alignof(std::shared_ptr<DRW_Coord>),
                  "DXF point cursors must reuse the existing private slots");
    std::shared_ptr<DxfPointComponentCursor> m_dxfControlPointCursor;
    std::shared_ptr<DxfPointComponentCursor> m_dxfFitPointCursor;
    bool m_dxfDegreeSeen = false;
    bool m_dxfKnotCountSeen = false;
    bool m_dxfControlCountSeen = false;
    bool m_dxfFitCountSeen = false;
};

//! Class to handle helix entity (AcDbHelix, custom class 503)
/*!
*  A HELIX is encoded as a SPLINE body plus an AcDbHelix trailer carrying the
*  generating axis/turns metadata.  LibreCAD has no native helix entity, so on
*  import it is delegated to addSpline (the spline approximation); the trailer
*  fields are preserved on the DWG round-trip but dropped on the RS mapping.
*/
class DRW_Helix : public DRW_Spline {
    SETENTFRIENDS
public:
    DRW_Helix() {
        eType = DRW::HELIX;
    }
    static constexpr std::uint16_t kDwgClassNum = 503; /*!< AcDbHelix DWG custom class id */

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool validateDxf() const override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    std::int32_t m_majorVersion = 0;   /*!< AcDbHelix major version, code 90 */
    std::int32_t m_maintVersion = 0;   /*!< AcDbHelix maintenance version, code 91 */
    DRW_Coord axisBasePt;        /*!< axis base point, code 10/20/30 */
    DRW_Coord startPt;           /*!< start point, code 11/21/31 */
    DRW_Coord axisVector;        /*!< axis vector, code 12/22/32 */
    double radius = 0.0;         /*!< radius, code 40 */
    double turns = 0.0;          /*!< number of turns, code 41 */
    double turnHeight = 0.0;     /*!< turn height, code 42 */
    bool handedness = false;     /*!< 0 = left-handed, 1 = right-handed, code 290 */
    std::uint8_t constraintType = 0;   /*!< constrain type, code 280 */

private:
    bool m_parsingHelixSubclass = false;
};

//! Class to handle hatch loop
/*!
*  Class to handle hatch loop
*  @author Rallaz
*/
class DRW_HatchLoop {
public:
    DRW_HatchLoop(int t) {
        type = t;
        numedges = 0;
    }
    DRW_HatchLoop(const DRW_HatchLoop& rhs);
    DRW_HatchLoop& operator=(const DRW_HatchLoop& rhs);
    DRW_HatchLoop(DRW_HatchLoop&&) noexcept = default;
    DRW_HatchLoop& operator=(DRW_HatchLoop&&) noexcept = default;

    void update() {
        numedges = objlist.size();
    }

public:
    int type;               /*!< boundary path type, code 92, polyline=2, default=0 */
    int numedges;           /*!< number of edges (if not a polyline), code 93 */
//TODO: store lwpolylines as entities
//    std::vector<DRW_LWPolyline *> pollist;  /*!< polyline list */
    std::vector<std::shared_ptr<DRW_Entity>> objlist;      /*!< entities list */
    /* Source boundary object handles: count in DXF code 97 (per-loop),
       then one code-330 handle per entry.  Empty when not associative. */
    std::vector<std::uint32_t> m_boundaryHandles;
};

//! Class to handle hatch entity
/*!
*  Class to handle hatch entity
*  @author Rallaz
*/
// TODO: broaden semantic and interoperability qualification for every HATCH
// boundary edge form; typed path storage and coordinate-pair checks are partial.
class DRW_Hatch : public DRW_Point {
    SETENTFRIENDS
public:
    static constexpr std::int32_t kMaxDxfItems = 10000;

    DRW_Hatch() {
        eType = DRW::HATCH;
        angle = scale = 0.0;
        basePoint.x = basePoint.y = basePoint.z = 0.0;
        loopsnum = hstyle = associative = 0;
        solid = hpattern = 1;
        deflines = doubleflag = 0;
        clearEntities();
    }
    DRW_Hatch(const DRW_Hatch& rhs);
    DRW_Hatch& operator=(const DRW_Hatch& rhs);
    DRW_Hatch(DRW_Hatch&&) noexcept = default;
    DRW_Hatch& operator=(DRW_Hatch&&) noexcept = default;

    /*!
     * One pattern definition line (group 53/43/44/45/46/79/49).
     * Present only for non-solid hatches with explicit pattern data.
     */
    struct PatternLine {
        double angle   {0.0};   /*!< line angle in radians (DXF group 53 is degrees) */
        double baseX   {0.0};   /*!< base point x, code 43 */
        double baseY   {0.0};   /*!< base point y, code 44 */
        double offsetX {0.0};   /*!< offset x, code 45 */
        double offsetY {0.0};   /*!< offset y, code 46 */
        std::vector<double> dashList; /*!< dash/space lengths, codes 49 (count = code 79) */
    };

    /*!
     * Per-stop gradient color entry. Populated when isGradient != 0.
     * 'value' is the position (group 463), 'rgb' is 24-bit color
     * (group 421); 'aciColor' (group 63) is preserved when present.
     */
    struct GradientStop {
        double  value {0.0};
        int     rgb {-1};
        int     aciColor {0};
        // CMC color-method metadata (DWG) or the corresponding mapped DXF
        // color group (63/421). DXF group 431 is a string by the group-code
        // type table and has no verified HATCH gradient mapping; nonzero
        // values are therefore not emitted as group 431 by the DXF writer.
        std::uint8_t colorMethod {0};
        UTF8STRING colorName;
        UTF8STRING colorBookName;

        // Keep the original positional brace-initialization API while the
        // retained-byte counters remain private implementation details.
        GradientStop(double value_ = 0.0, int rgb_ = -1, int aciColor_ = 0,
                     std::uint8_t colorMethod_ = 0,
                     UTF8STRING colorName_ = UTF8STRING(),
                     UTF8STRING colorBookName_ = UTF8STRING())
            : value(value_), rgb(rgb_), aciColor(aciColor_),
              colorMethod(colorMethod_), colorName(std::move(colorName_)),
              colorBookName(std::move(colorBookName_)) {}

        // Opaque R2004+ CMC carrier for methods whose HATCH gradient
        // semantics are not mapped here. Retaining these bytes permits a
        // same-version DWG replay without claiming a decoded color meaning;
        // typed DXF projection remains independently gated.
        void setOpaqueDwgCmcRaw(DRW::Version sourceVersion,
                                std::uint16_t colorIndex,
                                std::int32_t packedColor,
                                std::uint8_t flags) noexcept {
            m_hasOpaqueDwgCmcRaw = true;
            m_opaqueDwgCmcSourceVersion = sourceVersion;
            m_opaqueDwgCmcIndex = colorIndex;
            m_opaqueDwgCmcPackedColor = packedColor;
            m_opaqueDwgCmcFlags = flags;
        }
        void clearOpaqueDwgCmcRaw() noexcept {
            m_hasOpaqueDwgCmcRaw = false;
            m_opaqueDwgCmcSourceVersion = DRW::UNKNOWNV;
            m_opaqueDwgCmcIndex = 0u;
            m_opaqueDwgCmcPackedColor = 0;
            m_opaqueDwgCmcFlags = 0u;
        }
        bool hasOpaqueDwgCmcRaw() const noexcept {
            return m_hasOpaqueDwgCmcRaw;
        }
        DRW::Version opaqueDwgCmcSourceVersion() const noexcept {
            return m_opaqueDwgCmcSourceVersion;
        }
        std::uint16_t opaqueDwgCmcIndex() const noexcept {
            return m_opaqueDwgCmcIndex;
        }
        std::int32_t opaqueDwgCmcPackedColor() const noexcept {
            return m_opaqueDwgCmcPackedColor;
        }
        std::uint8_t opaqueDwgCmcFlags() const noexcept {
            return m_opaqueDwgCmcFlags;
        }

    private:
        friend class DRW_Hatch;
        std::size_t m_dxfRetainedColorNameBytes {0u};
        std::size_t m_dxfRetainedColorBookNameBytes {0u};
        bool m_hasOpaqueDwgCmcRaw {false};
        DRW::Version m_opaqueDwgCmcSourceVersion {DRW::UNKNOWNV};
        std::uint16_t m_opaqueDwgCmcIndex {0u};
        std::int32_t m_opaqueDwgCmcPackedColor {0};
        std::uint8_t m_opaqueDwgCmcFlags {0u};
    };

    void appendLoop (std::shared_ptr<DRW_HatchLoop> const& v) {
        looplist.push_back(v);
    }

    //! Map an OCS HATCH/MPOLYGON boundary point to WCS. The hatch elevation
    //! (group 10) is added to the point's OCS Z before applying the normal.
    //! The source point and stored 2D boundary model are not modified.
    DRW_Coord boundaryPointToWcs(const DRW_Coord& ocsPoint) const;

    //! Map an OCS HATCH/MPOLYGON boundary vector to WCS without translation.
    DRW_Coord boundaryVectorToWcs(const DRW_Coord& ocsVector) const;

protected:
    // DWG parsing may reuse an entity instance after a failed or older-version
    // parse. Clear every HATCH-owned carrier before reading the next body.
    void resetDwgState() {
        DRW_Point::resetDwgState();
        angle = scale = 0.0;
        basePoint = DRW_Coord{0.0, 0.0, 0.0};
        extPoint = DRW_Coord{0.0, 0.0, 1.0};
        name.clear();
        m_dxfRetainedNameBytes = 0;
        solid = 1;
        associative = 0;
        hstyle = 0;
        hpattern = 1;
        doubleflag = 0;
        loopsnum = 0;
        deflines = 0;
        pixelSize = 0.0;
        patternLines.clear();
        looplist.clear();
        isGradient = 0;
        gradReserved = 0;
        gradAngle = 0.0;
        gradShift = 0.0;
        singleColor = 0;
        gradTint = 0.0;
        gradName.clear();
        m_dxfRetainedGradientNameBytes = 0;
        gradColors.clear();
        seedPoints.clear();

        loop.reset();
        clearEntities();
        ispol = false;
        m_boundaryHandleCount = 0;
        m_dxfBoundaryHandleCountSeen = false;
        m_dxfLoopCountExpected = -1;
        m_dxfLoopCountSeen = false;
        m_dxfLoopEdgeCountExpected = -1;
        m_dxfLoopEdgeCountSeen = false;
        m_dxfPolylineVertexCountExpected = -1;
        m_dxfPolylineVertexCountSeen = false;
        m_dxfPatternLineCountExpected = -1;
        m_dxfPatternLineCountSeen = false;
        m_dxfPatternTypeSeen = false;
        m_dxfPatternDashCountExpected = -1;
        m_dxfPatternDashCountSeen = false;
        m_dxfGradientColorCountExpected = -1;
        m_dxfGradientFieldsSeen = 0;
        m_dxfSplineKnotCountExpected = -1;
        m_dxfSplineControlCountExpected = -1;
        m_dxfSplineFitCountExpected = -1;
        m_dxfSeedPointsExpected = -1;
        m_dxfSeedPointCountSeen = false;
        m_dxfPendingCoordinateGroup = 0;
    }

    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool validateDxf() const;
    bool dxfPatternTypeSeen() const { return m_dxfPatternTypeSeen; }
    bool isValidDxfCoordinateTransition(int code) const {
        if (m_dxfPendingCoordinateGroup != 0)
            return code == m_dxfPendingCoordinateGroup + 10;
        if (spline && (code == 10 || code == 20
                       || code == 11 || code == 21))
            return true;
        return code < 20 || code > 23;
    }
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
    // Shared DWG boundary-loop reader (loop count + per-loop path/edge/polyline
    // data). Extracted so DRW_MPolygon::parseDwg reuses the identical loop body
    // while supplying its own differing leading/trailing field order.
    bool parseDwgBoundaryData(DRW::Version version, dwgBuffer *buf,
                              std::uint32_t &totalBoundItems,
                              std::vector<std::uint32_t> &boundaryHandleCounts,
                              bool &havePixelSize);
    void encodeDwgGradientData(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf) const;
    bool encodeDwgBoundaryData(DRW::Version version, dwgBufferW *buf,
                               bool includePixelSize = false) const;

public:
    UTF8STRING name;           /*!< hatch pattern name, code 2 */
    int solid;                 /*!< solid fill flag, code 70, solid=1, pattern=0 */
    int associative;           /*!< associativity, code 71, associatve=1, non-assoc.=0 */
    int hstyle;                /*!< hatch style, code 75 */
    int hpattern;              /*!< hatch pattern type, code 76 */
    int doubleflag;            /*!< hatch pattern double flag, code 77, double=1, single=0 */
    int loopsnum;              /*!< namber of boundary paths (loops), code 91 */
    double angle;              /*!< hatch pattern angle in radians (DXF group 52 is degrees) */
    double scale;              /*!< hatch pattern scale, code 41 */
    int deflines;              /*!< number of pattern definition lines, code 78 */
    double pixelSize {0.0};   /*!< pixel size, code 47 */
    std::vector<PatternLine> patternLines; /*!< pattern definition lines, count = deflines */

    std::vector<std::shared_ptr<DRW_HatchLoop>> looplist;  /*!< polyline list */

    /* Gradient (R2004+; DXF group codes 450..470, 421/63 per stop). */
    int    isGradient {0};     /*!< 0 = solid/pattern hatch, 1 = gradient fill, code 450 */
    int    gradReserved {0};   /*!< reserved gradient field, code 451 */
    double gradAngle {0.0};    /*!< gradient angle in radians, code 460 */
    double gradShift {0.0};    /*!< gradient shift (centered=0), code 461 */
    int    singleColor {0};    /*!< 1 = single-color gradient + tint, code 452 */
    double gradTint {0.0};     /*!< single-color tint, code 462 */
    UTF8STRING gradName;       /*!< gradient pattern name, code 470 (e.g. "LINEAR") */
    std::vector<GradientStop> gradColors; /*!< per-stop colors, count = code 453 */

    /* Seed points (DXF code 98 = count, then 10/20 pairs). */
    std::vector<DRW_Coord> seedPoints;

private:
    std::size_t m_dxfRetainedNameBytes{0};
    std::size_t m_dxfRetainedGradientNameBytes{0};
    bool validateCurrentBoundaryPathDxf() const;
    bool validateCurrentPatternLineDxf() const;
    bool validateCurrentSplineDxf() const;

    void clearEntities(){
        pt.reset();
        line.reset();
        pline.reset();
        arc.reset();
        ellipse.reset();
        spline.reset();
        plvert.reset();
        m_splineNfitSet = false;
        m_dxfSplineKnotCountExpected = -1;
        m_dxfSplineControlCountExpected = -1;
        m_dxfSplineFitCountExpected = -1;
        m_dxfSplineControlXCount = 0;
        m_dxfSplineControlYCount = 0;
        m_dxfSplineFitXCount = 0;
        m_dxfSplineFitYCount = 0;
    }

    void clearParserState() {
        clearEntities();
        loop.reset();
        ispol = false;
        m_boundaryHandleCount = 0;
        m_dxfBoundaryHandleCountSeen = false;
        m_dxfLoopCountExpected = -1;
        m_dxfLoopCountSeen = false;
        m_dxfLoopEdgeCountExpected = -1;
        m_dxfLoopEdgeCountSeen = false;
        m_dxfPolylineVertexCountExpected = -1;
        m_dxfPolylineVertexCountSeen = false;
        m_dxfPatternLineCountExpected = -1;
        m_dxfPatternLineCountSeen = false;
        m_dxfPatternTypeSeen = false;
        m_dxfPatternDashCountExpected = -1;
        m_dxfPatternDashCountSeen = false;
        m_dxfGradientColorCountExpected = -1;
        m_dxfGradientFieldsSeen = 0;
        m_dxfSeedPointsExpected = -1;
        m_dxfSeedPointCountSeen = false;
        m_dxfPendingCoordinateGroup = 0;
    }

    void addLine() {
        clearEntities();
        if (loop) {
            pt = line = std::make_shared<DRW_Line>();
            loop->objlist.push_back(line);
        }
    }

    void addArc() {
        clearEntities();
        if (loop) {
            pt = arc = std::make_shared<DRW_Arc>();
            loop->objlist.push_back(arc);
        }
    }

    void addEllipse() {
        clearEntities();
        if (loop) {
            pt = ellipse = std::make_shared<DRW_Ellipse>();
            loop->objlist.push_back(ellipse);
        }
    }

    void addSpline() {
        clearEntities();
        if (loop) {
            pt.reset();
            spline = std::make_shared<DRW_Spline>();
            loop->objlist.push_back(spline);
        }
    }

    std::shared_ptr<DRW_HatchLoop> loop;       /*!< current loop to add data */
    std::shared_ptr<DRW_Line> line;
    std::shared_ptr<DRW_Arc> arc;
    std::shared_ptr<DRW_Ellipse> ellipse;
    std::shared_ptr<DRW_Spline> spline;
    std::shared_ptr<DRW_LWPolyline> pline;
    std::shared_ptr<DRW_Point> pt;
    std::shared_ptr<DRW_Vertex2D> plvert;
    bool ispol = false;
    /* True after the first code-97 in the current spline edge (= nfit set),
       including zero: optional tangents can still follow that count;
       the second code-97 while spline is active is the per-loop boundary
       handle count, not another nfit.  Reset by clearEntities(). */
    bool m_splineNfitSet = false;
    /* Remaining code-330 values to consume as boundary source handles.
       Set when code-97 is interpreted as the per-loop boundary count. */
    int m_boundaryHandleCount = 0;
    bool m_dxfBoundaryHandleCountSeen = false;
    int m_dxfLoopCountExpected = -1;
    bool m_dxfLoopCountSeen = false;
    int m_dxfLoopEdgeCountExpected = -1;
    bool m_dxfLoopEdgeCountSeen = false;
    int m_dxfPolylineVertexCountExpected = -1;
    bool m_dxfPolylineVertexCountSeen = false;
    int m_dxfPatternLineCountExpected = -1;
    bool m_dxfPatternLineCountSeen = false;
    bool m_dxfPatternTypeSeen = false;
    int m_dxfPatternDashCountExpected = -1;
    bool m_dxfPatternDashCountSeen = false;
    int m_dxfGradientColorCountExpected = -1;
    enum DxfGradientField : std::uint16_t {
        DxfGradient450 = 1u << 0,
        DxfGradient451 = 1u << 1,
        DxfGradient452 = 1u << 2,
        DxfGradient453 = 1u << 3,
        DxfGradient460 = 1u << 4,
        DxfGradient461 = 1u << 5,
        DxfGradient462 = 1u << 6,
        DxfGradient463 = 1u << 7,
        DxfGradient470 = 1u << 8
    };
    bool noteDxfGradientField(DxfGradientField field) noexcept {
        const std::uint16_t bit = static_cast<std::uint16_t>(field);
        if ((m_dxfGradientFieldsSeen & bit) != 0u)
            return false;
        m_dxfGradientFieldsSeen = static_cast<std::uint16_t>(
            m_dxfGradientFieldsSeen | bit);
        return true;
    }
    std::uint16_t m_dxfGradientFieldsSeen {0};
    int m_dxfSplineKnotCountExpected = -1;
    int m_dxfSplineControlCountExpected = -1;
    int m_dxfSplineFitCountExpected = -1;
    std::uint32_t m_dxfSplineControlXCount = 0;
    std::uint32_t m_dxfSplineControlYCount = 0;
    std::uint32_t m_dxfSplineFitXCount = 0;
    std::uint32_t m_dxfSplineFitYCount = 0;
    int m_dxfSeedPointsExpected = -1;
    bool m_dxfSeedPointCountSeen = false;
    // HATCH point/vector pairs outside spline arrays are adjacent X/Y groups;
    // spline control/fit arrays are independent repeated-code ordinal arrays.
    int m_dxfPendingCoordinateGroup = 0;
};

//! Class to handle MPOLYGON (AcDbMPolygon) entity.
/*!
*  AcDbMPolygon is a hatch-derived filled polygon used mainly by AutoCAD Map 3D /
*  Civil. Its boundary loops, solid flag and pattern share HATCH's representation,
*  so it stores into a DRW_Hatch and renders through the existing addHatch path.
*  It also adds an annotated-boundary flag, fill color, x-direction vector and a
*  degenerate-path count that plain HATCH does not carry. The DWG binary layout
*  also differs from HATCH: a leading BS style field precedes the gradient
*  block, and the trailing fields are a fill CMC + x-direction + degenerate-path
*  count (not HATCH's pixel size + seed points). Both the DXF
*  (dxfRW::processMPolygon) and DWG
*  (DRW_MPolygon::parseDwg, routed by classesmap recName "MPOLYGON" / className
*  "AcDbMPolygon") read paths are wired; both deliver via addMPolygon.
*/
class DRW_MPolygon : public DRW_Hatch {
    SETENTFRIENDS
public:
    DRW_MPolygon() {
        eType = DRW::MPOLYGON;
    }
    DRW_MPolygon(const DRW_MPolygon& rhs): DRW_Hatch(rhs),
        dxfVersion(rhs.dxfVersion), fillColorAci(rhs.fillColorAci),
        fillColorRgb(rhs.fillColorRgb), fillColorName(rhs.fillColorName),
        fillColorBookName(rhs.fillColorBookName),
        annotatedBoundary(rhs.annotatedBoundary), xDirX(rhs.xDirX),
        xDirY(rhs.xDirY), degenerateLoops(rhs.degenerateLoops),
        m_dxfRetainedFillColorNameBytes(
            rhs.m_dxfRetainedFillColorNameBytes),
        fillColorDwgMethod(rhs.fillColorDwgMethod),
        fillColorDwgFlags(rhs.fillColorDwgFlags),
        fillColorDwgIndex(rhs.fillColorDwgIndex),
        fillColorDwgMetadataPresent(rhs.fillColorDwgMetadataPresent) {}
    DRW_MPolygon& operator=(const DRW_MPolygon& rhs) {
        if (this != &rhs) {
            DRW_Hatch::operator=(rhs);
            dxfVersion = rhs.dxfVersion;
            fillColorAci = rhs.fillColorAci;
            fillColorRgb = rhs.fillColorRgb;
            fillColorName = rhs.fillColorName;
            fillColorBookName = rhs.fillColorBookName;
            fillColorDwgMethod = rhs.fillColorDwgMethod;
            fillColorDwgFlags = rhs.fillColorDwgFlags;
            fillColorDwgIndex = rhs.fillColorDwgIndex;
            fillColorDwgMetadataPresent = rhs.fillColorDwgMetadataPresent;
            m_dxfRetainedFillColorNameBytes =
                rhs.m_dxfRetainedFillColorNameBytes;
            annotatedBoundary = rhs.annotatedBoundary;
            xDirX = rhs.xDirX; xDirY = rhs.xDirY;
            degenerateLoops = rhs.degenerateLoops;
            m_dxfOffsetVectorPending = false;
        }
        return *this;
    }
    DRW_MPolygon(DRW_MPolygon&&) noexcept = default;
    DRW_MPolygon& operator=(DRW_MPolygon&&) noexcept = default;

    static constexpr std::uint16_t kDwgClassNum = 518; /*!< AcDbMPolygon DWG custom class id */

    // Unlike HATCH, DXF 70 is a version and 71 is the inherited solid flag.
    // Version 1 is the structured writer's supported profile. Unknown bounded
    // source versions remain observable on read, but are not rewritten.
    int dxfVersion {1};        /*!< MPOLYGON DXF version, code 70 (not a DWG field) */

    /* MPOLYGON-only fill color (DXF 63 ACI / 421 RGB / 430 name). Distinct from
       the entity color: the fill may differ from the boundary outline color. */
    int fillColorAci {0};      /*!< fill color ACI index, code 63 */
    int fillColorRgb {-1};     /*!< fill color 24-bit RGB, code 421 (-1 = unset) */
    UTF8STRING fillColorName;  /*!< fill color book/name, code 430 */
    UTF8STRING fillColorBookName; /*!< DWG CMC color-book name; no MPOLYGON DXF mapping established */
    int annotatedBoundary {0}; /*!< MPOLYGON boundary annotation flag, DXF code 73 */
    double xDirX {0.0};        /*!< MPOLYGON offset-vector X, DXF code 11 */
    double xDirY {0.0};        /*!< MPOLYGON offset-vector Y, DXF code 21 */
    int degenerateLoops {0};   /*!< count of degenerate boundary paths, code 99 */

protected:
    void resetDwgState() {
        DRW_Hatch::resetDwgState();
        dxfVersion = 1;
        fillColorAci = 0; fillColorRgb = -1; fillColorName.clear();
        fillColorBookName.clear();
        fillColorDwgMethod = 0xFFu;
        fillColorDwgFlags = 0u;
        fillColorDwgIndex = 0u;
        fillColorDwgMetadataPresent = false;
        m_dxfRetainedFillColorNameBytes = 0u;
        annotatedBoundary = 0; xDirX = xDirY = 0.0; degenerateLoops = 0;
        m_dxfOffsetVectorPending = false;
    }
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool validateDxf() const;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

private:
    std::size_t m_dxfRetainedFillColorNameBytes{0u};
    bool m_dxfOffsetVectorPending {false};

public:
    // Appended R2004+ DWG-only provenance keeps prior member offsets stable.
    // Preserve the source CMC method and optional string flags instead of
    // regenerating them from normalized scalar/name projections. A set flag
    // may intentionally accompany an empty string.
    std::uint8_t fillColorDwgMethod {0xFFu};
    std::uint8_t fillColorDwgFlags {0u};
    std::uint16_t fillColorDwgIndex {0u};
    bool fillColorDwgMetadataPresent {false};
};

//! Class to handle image entity
/*!
*  Class to handle image entity
*  @author Rallaz
*/
class DRW_Image : public DRW_Line {
    SETENTFRIENDS
public:
    static constexpr std::int32_t kMaxClassVersion = 10;
    static constexpr std::size_t kMaxClipVertices = 100000;

    DRW_Image() {
        eType = DRW::IMAGE;
        fade = clip = 0;
        brightness = contrast = 50;
    }
    DRW_Image(const DRW_Image& o): DRW_Line(o),
        m_classVersion(o.m_classVersion), ref(o.ref),
        m_imageDefReactorHandle(o.m_imageDefReactorHandle),
        m_displayProps(o.m_displayProps), vVector(o.vVector),
        sizeu(o.sizeu), sizev(o.sizev), dz(o.dz), clip(o.clip),
        brightness(o.brightness), contrast(o.contrast), fade(o.fade),
        m_clipBoundaryType(o.m_clipBoundaryType), clipPath(o.clipPath),
        clipMode(o.clipMode) {
        eType = o.eType;
        resetDxfParserState();
        if (o.m_declaredClipVertexCount == kIncompleteDxfClipBoundary)
            m_declaredClipVertexCount = kIncompleteDxfClipBoundary;
    }
    DRW_Image& operator=(const DRW_Image& o) {
        if (this != &o) {
            DRW_Line::operator=(o);
            m_classVersion = o.m_classVersion;
            ref = o.ref;
            m_imageDefReactorHandle = o.m_imageDefReactorHandle;
            m_displayProps = o.m_displayProps;
            vVector = o.vVector;
            sizeu = o.sizeu;
            sizev = o.sizev;
            dz = o.dz;
            clip = o.clip;
            brightness = o.brightness;
            contrast = o.contrast;
            fade = o.fade;
            m_clipBoundaryType = o.m_clipBoundaryType;
            clipPath = o.clipPath;
            clipMode = o.clipMode;
            eType = o.eType;
            resetDxfParserState();
            if (o.m_declaredClipVertexCount == kIncompleteDxfClipBoundary)
                m_declaredClipVertexCount = kIncompleteDxfClipBoundary;
        }
        return *this;
    }

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;

public:
    // SHADOWS DRW_Line::encodeDwg — without this override an IMAGE would
    // encode as a LINE (oType 19).  Emits oType 101 + the IMAGE body.
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
    std::int32_t m_classVersion = 0; /*!< class version, code 90 (0..10) */
    std::uint32_t ref = 0;           /*!< Hard reference to imagedef object, code 340 */
    std::uint32_t m_imageDefReactorHandle = 0; /*!< Hard owner to imagedefreactor, code 360 (DWG) */
    int m_displayProps = 0;    /*!< Image display properties bitmask, code 70 (DWG) */
    DRW_Coord vVector;         /*!< V-vector of single pixel, x coordinate, code 12, 22 & 32 */
//    double vx;                 /*!< V-vector of single pixel, x coordinate, code 12 */
//    double vy;                 /*!< V-vector of single pixel, y coordinate, code 22 */
//    double vz;                 /*!< V-vector of single pixel, z coordinate, code 32 */
    double sizeu = 0.0;        /*!< image size in pixels, U value, code 13 */
    double sizev = 0.0;        /*!< image size in pixels, V value, code 23 */
    double dz = 0.0;           /*!< z coordinate, code 33 */
    int clip;                  /*!< Clipping state, code 280, 0=off 1=on */
    int brightness;            /*!< Brightness value, code 281, (0-100) default 50 */
    int contrast;              /*!< Brightness value, code 282, (0-100) default 50 */
    int fade;                  /*!< Brightness value, code 283, (0-100) default 0 */
    /* Clip boundary type: 0=unset/auto, 1=rectangular (2 corner pts), 2=polygon.
       DXF group code 71 in AcDbRasterImage / AcDbWipeout; DWG clipType BS. */
    int m_clipBoundaryType = 0;
    /* Polygonal clip boundary in image-pixel coordinates (DXF codes 91 + 14/24,
       or DWG image-clip block).  Populated for both raster IMAGEs (when a clip
       is set) and WIPEOUTs (where this is the only meaningful payload). */
    std::vector<DRW_Coord> clipPath;
    /* R2010+ Clip mode (ODA spec §20.4.80, DXF group 290): 0 = outside the
       polygon is masked (typical WIPEOUT), 1 = inside is masked. NOT a frame
       display flag — the WIPEOUTFRAME concept is a global drawing variable in
       the WIPEOUTVARIABLES OBJECTS-section object, not per-entity. */
    bool clipMode = false;

    LIBDXFRW_NODISCARD bool validatePayloadFields() const;

    /// True only when the stored IMAGE/WIPEOUT clipping payload matches its
    /// declared type. Type 1 is two opposite rectangle corners; type 2 is a
    /// polygon with at least three vertices; type 0 carries no payload.
    bool hasValidClipBoundary() const;
    /// Validate an inferred boundary type without mutating the source entity.
    bool hasValidClipBoundary(int boundaryType) const;

    /// Accept an unset type with an uncounted two-point or polygon boundary.
    /// Explicit types and parsed vertex counts must match the payload.
    bool hasValidDxfOutputClipBoundary() const;

    /// Clear an incomplete imported clipping marker after explicitly repairing
    /// the boundary. Output still validates the corrected type and vertices.
    void acceptCorrectedDxfClipBoundary() noexcept {
        if (m_declaredClipVertexCount == kIncompleteDxfClipBoundary)
            resetDxfParserState();
    }

protected:
    static constexpr std::int32_t kIncompleteDxfClipBoundary = -2;
    std::int32_t m_declaredClipVertexCount {-1};
    bool m_clipPathHasOpenVertex {false};

private:
    // Preserve an unambiguously incomplete parsed boundary across callbacks
    // and copies while leaving input tolerant. Missing type alone is not
    // classified because real producers may rely on defaults.
    void markIncompleteDxfClipBoundary() noexcept {
        const bool wrongCount = m_declaredClipVertexCount >= 0
            && static_cast<std::size_t>(m_declaredClipVertexCount) != clipPath.size();
        const bool wrongRectangle = m_clipBoundaryType == 1
            && (clipPath.empty() ? m_declaredClipVertexCount >= 0
                                 : clipPath.size() != 2);
        const bool wrongPolygon = m_clipBoundaryType == 2 && clipPath.size() < 3;
        if (m_clipPathHasOpenVertex || wrongCount || wrongRectangle || wrongPolygon) {
            m_declaredClipVertexCount = kIncompleteDxfClipBoundary;
            m_clipPathHasOpenVertex = false;
        }
    }
    void resetDxfParserState() noexcept {
        m_declaredClipVertexCount = -1;
        m_clipPathHasOpenVertex = false;
    }

};

//! Class to handle WIPEOUT entity (AcDbWipeout)
/*!
*  Class to handle WIPEOUT entity. WIPEOUT shares the AcDbRasterImage
*  binary layout with IMAGE but carries no actual raster data — only
*  the clip boundary polygon. Its DWG type is the fixed 1109 entity type;
*  it is not represented by a file-local CLASSES entry. Inherits from
*  DRW_Image for code reuse.
*  @author LibreCAD
*/
class DRW_Wipeout : public DRW_Image {
    SETENTFRIENDS
public:
    DRW_Wipeout() {
        eType = DRW::WIPEOUT;
        fade = clip = 0;
        brightness = contrast = 50;
        m_clipBoundaryType = 2;
    }

    /// WIPEOUT is meaningful only with a rectangle or polygon boundary.
    bool hasValidBoundary() const;

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! NAVISWORKSMODEL / COORDINATION_MODEL entity (AcDbNavisworksModel).
/*!
 * The entity is a custom DWG class whose class-table record resolves to the
 * fixed semantic type 1150.  Its body is metadata-only in LibreCAD: flags,
 * the 4x4 transform, unit factor, and the definition reference are retained
 * without attempting to load the external NWD asset.
 */
class DRW_NavisworksModel : public DRW_Entity {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 541;
    static constexpr std::size_t kTransformSize = 16;

    DRW_NavisworksModel() {
        eType = DRW::NAVISWORKSMODEL;
        transform = {1.0, 0.0, 0.0, 0.0,
                     0.0, 1.0, 0.0, 0.0,
                     0.0, 0.0, 1.0, 0.0,
                     0.0, 0.0, 0.0, 1.0};
    }
    DRW_NavisworksModel(const DRW_NavisworksModel& o): DRW_Entity(o),
        flags(o.flags), definitionHandle(o.definitionHandle),
        transform(o.transform), unitFactor(o.unitFactor) {
        eType = DRW::NAVISWORKSMODEL;
        resetDxfParserState();
    }
    DRW_NavisworksModel& operator=(const DRW_NavisworksModel& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            flags = o.flags;
            definitionHandle = o.definitionHandle;
            transform = o.transform;
            unitFactor = o.unitFactor;
            eType = DRW::NAVISWORKSMODEL;
            resetDxfParserState();
        }
        return *this;
    }

    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                   std::uint32_t bs=0, dwgBufferW *strBuf=nullptr,
                   dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint16_t flags = 0;
    std::uint32_t definitionHandle = 0;
    std::array<double, kTransformSize> transform{};
    double unitFactor = 1.0;

    bool finalizeDxf();

private:
    void resetDxfParserState() noexcept {
        m_dxfTransformCount = 0;
        m_dxfInBody = false;
        m_dxfSawFlags = false;
        m_dxfSawDefinition = false;
        m_dxfSawUnitFactor = false;
    }

    std::size_t m_dxfTransformCount = 0;
    bool m_dxfInBody = false;
    bool m_dxfSawFlags = false;
    bool m_dxfSawDefinition = false;
    bool m_dxfSawUnitFactor = false;
};

struct DRW_PointCloudIntensityStyle {
    double minIntensity = 0.0;
    double maxIntensity = 0.0;
    double lowThreshold = 0.0;
    double highThreshold = 0.0;
};

struct DRW_PointCloudClipping {
    bool isInverted = false;
    int type = 0;
    int vertexCount = 0;
    std::vector<DRW_Coord> vertices;
    double zMin = 0.0;
    double zMax = 0.0;
};

class DRW_PointCloud : public DRW_Entity {
    SETENTFRIENDS
public:
    // These are file-local CLASSES ordinals chosen by the writer.  The DWG
    // entity type is resolved through CLASSES, so the ordinal is not a fixed
    // ODA object type.
    static constexpr std::uint16_t kDwgClassNum = 533;
    static constexpr std::size_t kMaxItems = 512;

    DRW_PointCloud() { eType = DRW::POINTCLOUD; }
    DRW_PointCloud(const DRW_PointCloud& o): DRW_Entity(o),
        classVersion(o.classVersion), origin(o.origin),
        savedFilename(o.savedFilename), sourceFileCount(o.sourceFileCount),
        sourceFiles(o.sourceFiles), extentsMin(o.extentsMin),
        extentsMax(o.extentsMax), pointCount(o.pointCount),
        ucsName(o.ucsName), ucsOrigin(o.ucsOrigin),
        ucsXDirection(o.ucsXDirection), ucsYDirection(o.ucsYDirection),
        ucsZDirection(o.ucsZDirection),
        definitionHandle(o.definitionHandle), reactorHandle(o.reactorHandle),
        showIntensity(o.showIntensity), intensityScheme(o.intensityScheme),
        intensityStyle(o.intensityStyle), showClipping(o.showClipping),
        clippingCount(o.clippingCount), clippings(o.clippings),
        m_dxfRetainedSavedFilenameBytes(o.m_dxfRetainedSavedFilenameBytes),
        m_dxfRetainedSourceFilesBytes(o.m_dxfRetainedSourceFilesBytes),
        m_dxfRetainedUcsNameBytes(o.m_dxfRetainedUcsNameBytes) {
        eType = DRW::POINTCLOUD;
        resetDxfParserState();
    }
    DRW_PointCloud& operator=(const DRW_PointCloud& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            classVersion = o.classVersion;
            origin = o.origin;
            savedFilename = o.savedFilename;
            sourceFileCount = o.sourceFileCount;
            sourceFiles = o.sourceFiles;
            extentsMin = o.extentsMin;
            extentsMax = o.extentsMax;
            pointCount = o.pointCount;
            ucsName = o.ucsName;
            ucsOrigin = o.ucsOrigin;
            ucsXDirection = o.ucsXDirection;
            ucsYDirection = o.ucsYDirection;
            ucsZDirection = o.ucsZDirection;
            definitionHandle = o.definitionHandle;
            reactorHandle = o.reactorHandle;
            showIntensity = o.showIntensity;
            intensityScheme = o.intensityScheme;
            intensityStyle = o.intensityStyle;
            showClipping = o.showClipping;
            clippingCount = o.clippingCount;
            clippings = o.clippings;
            m_dxfRetainedSavedFilenameBytes =
                o.m_dxfRetainedSavedFilenameBytes;
            m_dxfRetainedSourceFilesBytes =
                o.m_dxfRetainedSourceFilesBytes;
            m_dxfRetainedUcsNameBytes = o.m_dxfRetainedUcsNameBytes;
            eType = DRW::POINTCLOUD;
            resetDxfParserState();
        }
        return *this;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool finalizeDxf();
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint32_t classVersion = 0;
    DRW_Coord origin;
    UTF8STRING savedFilename;
    int sourceFileCount = 0;
    std::vector<UTF8STRING> sourceFiles;
    DRW_Coord extentsMin;
    DRW_Coord extentsMax;
    std::uint64_t pointCount = 0;
    UTF8STRING ucsName;
    DRW_Coord ucsOrigin;
    DRW_Coord ucsXDirection{1.0, 0.0, 0.0};
    DRW_Coord ucsYDirection{0.0, 1.0, 0.0};
    DRW_Coord ucsZDirection{0.0, 0.0, 1.0};
    std::uint32_t definitionHandle = 0;
    std::uint32_t reactorHandle = 0;
    bool showIntensity = false;
    int intensityScheme = 0;
    DRW_PointCloudIntensityStyle intensityStyle;
    bool showClipping = false;
    int clippingCount = 0;
    std::vector<DRW_PointCloudClipping> clippings;

private:
    std::size_t m_dxfRetainedSavedFilenameBytes{0};
    std::size_t m_dxfRetainedSourceFilesBytes{0};
    std::size_t m_dxfRetainedUcsNameBytes{0};

    void resetDxfParserState() noexcept {
        m_dxfInBody = false;
        m_dxfSawClassVersion = false;
        m_dxfSawSourceCount = false;
        m_dxfSawPointCount = false;
    }

    bool m_dxfInBody = false;
    bool m_dxfSawClassVersion = false;
    bool m_dxfSawSourceCount = false;
    bool m_dxfSawPointCount = false;
};

struct DRW_PointCloudExCropping {
    int type = 0;
    bool isInside = false;
    bool isInverted = false;
    DRW_Coord cropPlane;
    DRW_Coord cropXDirection;
    DRW_Coord cropYDirection;
    int pointCount = 0;
    std::vector<DRW_Coord> points;
};

class DRW_PointCloudEx : public DRW_Entity {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 534;
    static constexpr std::size_t kMaxItems = 512;

    DRW_PointCloudEx() { eType = DRW::POINTCLOUDEX; }
    DRW_PointCloudEx(const DRW_PointCloudEx& o): DRW_Entity(o),
        classVersion(o.classVersion), extentsMin(o.extentsMin),
        extentsMax(o.extentsMax), ucsOrigin(o.ucsOrigin),
        ucsXDirection(o.ucsXDirection), ucsYDirection(o.ucsYDirection),
        ucsZDirection(o.ucsZDirection), isLocked(o.isLocked),
        definitionHandle(o.definitionHandle), reactorHandle(o.reactorHandle),
        name(o.name), showIntensity(o.showIntensity),
        showCropping(o.showCropping), croppingCount(o.croppingCount),
        unknownInt0(o.unknownInt0), unknownInt1(o.unknownInt1),
        stylizationType(o.stylizationType),
        intensityColorScheme(o.intensityColorScheme),
        currentColorScheme(o.currentColorScheme),
        classificationColorScheme(o.classificationColorScheme),
        elevationMin(o.elevationMin), elevationMax(o.elevationMax),
        intensityMin(o.intensityMin), intensityMax(o.intensityMax),
        intensityOutOfRangeBehavior(o.intensityOutOfRangeBehavior),
        elevationOutOfRangeBehavior(o.elevationOutOfRangeBehavior),
        elevationApplyToFixedRange(o.elevationApplyToFixedRange),
        intensityAsGradient(o.intensityAsGradient),
        elevationAsGradient(o.elevationAsGradient), croppings(o.croppings),
        m_dxfRetainedNameBytes(o.m_dxfRetainedNameBytes),
        m_dxfRetainedIntensityColorSchemeBytes(
            o.m_dxfRetainedIntensityColorSchemeBytes),
        m_dxfRetainedCurrentColorSchemeBytes(
            o.m_dxfRetainedCurrentColorSchemeBytes),
        m_dxfRetainedClassificationColorSchemeBytes(
            o.m_dxfRetainedClassificationColorSchemeBytes) {
        eType = DRW::POINTCLOUDEX;
        resetDxfParserState();
    }
    DRW_PointCloudEx& operator=(const DRW_PointCloudEx& o) {
        if (this != &o) {
            DRW_Entity::operator=(o);
            classVersion = o.classVersion;
            extentsMin = o.extentsMin;
            extentsMax = o.extentsMax;
            ucsOrigin = o.ucsOrigin;
            ucsXDirection = o.ucsXDirection;
            ucsYDirection = o.ucsYDirection;
            ucsZDirection = o.ucsZDirection;
            isLocked = o.isLocked;
            definitionHandle = o.definitionHandle;
            reactorHandle = o.reactorHandle;
            name = o.name;
            showIntensity = o.showIntensity;
            showCropping = o.showCropping;
            croppingCount = o.croppingCount;
            unknownInt0 = o.unknownInt0;
            unknownInt1 = o.unknownInt1;
            stylizationType = o.stylizationType;
            intensityColorScheme = o.intensityColorScheme;
            currentColorScheme = o.currentColorScheme;
            classificationColorScheme = o.classificationColorScheme;
            elevationMin = o.elevationMin;
            elevationMax = o.elevationMax;
            intensityMin = o.intensityMin;
            intensityMax = o.intensityMax;
            intensityOutOfRangeBehavior = o.intensityOutOfRangeBehavior;
            elevationOutOfRangeBehavior = o.elevationOutOfRangeBehavior;
            elevationApplyToFixedRange = o.elevationApplyToFixedRange;
            intensityAsGradient = o.intensityAsGradient;
            elevationAsGradient = o.elevationAsGradient;
            croppings = o.croppings;
            m_dxfRetainedNameBytes = o.m_dxfRetainedNameBytes;
            m_dxfRetainedIntensityColorSchemeBytes =
                o.m_dxfRetainedIntensityColorSchemeBytes;
            m_dxfRetainedCurrentColorSchemeBytes =
                o.m_dxfRetainedCurrentColorSchemeBytes;
            m_dxfRetainedClassificationColorSchemeBytes =
                o.m_dxfRetainedClassificationColorSchemeBytes;
            eType = DRW::POINTCLOUDEX;
            resetDxfParserState();
        }
        return *this;
    }
    void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool finalizeDxf();
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    std::uint32_t classVersion = 0;
    DRW_Coord extentsMin;
    DRW_Coord extentsMax;
    DRW_Coord ucsOrigin;
    DRW_Coord ucsXDirection{1.0, 0.0, 0.0};
    DRW_Coord ucsYDirection{0.0, 1.0, 0.0};
    DRW_Coord ucsZDirection{0.0, 0.0, 1.0};
    bool isLocked = false;
    std::uint32_t definitionHandle = 0;
    std::uint32_t reactorHandle = 0;
    UTF8STRING name;
    bool showIntensity = false;
    bool showCropping = false;
    int croppingCount = 0;
    int unknownInt0 = 0;
    int unknownInt1 = 0;
    int stylizationType = 0;
    UTF8STRING intensityColorScheme;
    UTF8STRING currentColorScheme;
    UTF8STRING classificationColorScheme;
    double elevationMin = 0.0;
    double elevationMax = 0.0;
    double intensityMin = 0.0;
    double intensityMax = 0.0;
    int intensityOutOfRangeBehavior = 0;
    int elevationOutOfRangeBehavior = 0;
    bool elevationApplyToFixedRange = false;
    bool intensityAsGradient = false;
    bool elevationAsGradient = false;
    std::vector<DRW_PointCloudExCropping> croppings;

private:
    std::size_t m_dxfRetainedNameBytes{0};
    std::size_t m_dxfRetainedIntensityColorSchemeBytes{0};
    std::size_t m_dxfRetainedCurrentColorSchemeBytes{0};
    std::size_t m_dxfRetainedClassificationColorSchemeBytes{0};

    void resetDxfParserState() noexcept {
        m_dxfCurrentCropping = DRW_PointCloudExCropping{};
        m_dxfTextCount = 0;
        m_dxfSeen70 = 0;
        m_dxfSeen71 = 0;
        m_dxfSeen90 = 0;
        m_dxfSeen91 = 0;
        m_dxfSeen93 = 0;
        m_dxfSeen290 = 0;
        m_dxfSeen40 = 0;
        m_dxfDirectionComponent = 0;
        m_dxfCropPlaneComponent = 0;
        m_dxfSawCroppingCount = false;
        m_dxfInBody = false;
        m_dxfHasCropping = false;
        m_dxfCropPointOpen = false;
        m_dxfCropPoint = DRW_Coord{};
    }

    bool finishDxfCropping();
    DRW_PointCloudExCropping m_dxfCurrentCropping;
    std::size_t m_dxfTextCount = 0;
    std::size_t m_dxfSeen70 = 0;
    std::size_t m_dxfSeen71 = 0;
    std::size_t m_dxfSeen90 = 0;
    std::size_t m_dxfSeen91 = 0;
    std::size_t m_dxfSeen93 = 0;
    std::size_t m_dxfSeen290 = 0;
    std::size_t m_dxfSeen40 = 0;
    std::size_t m_dxfDirectionComponent = 0;
    std::size_t m_dxfCropPlaneComponent = 0;
    bool m_dxfSawCroppingCount = false;
    bool m_dxfInBody = false;
    bool m_dxfHasCropping = false;
    bool m_dxfCropPointOpen = false;
    DRW_Coord m_dxfCropPoint;
};

class DRW_Surface : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_Surface() {}
    void setDwgClassNum(std::uint16_t value) {
        dwgClassNum = value;
        oType = static_cast<std::int16_t>(value);
    }
    std::uint16_t getDwgClassNum() const { return dwgClassNum; }
    void applyExtrusion() override {}
    virtual bool finalizeDxf() const { return true; }

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    int uIsolines = 0;
    int vIsolines = 0;
    int modelerFormatVersion = 0;
    bool acisEmpty = false;
    int acisVersion = 0;
    std::vector<std::uint8_t> rawAcisData;
    //! DXF group order/type for rawAcisData; does not classify DWG body bytes.
    std::vector<DRW_ModelerPayloadChunk> dxfPayloadChunks;
    //! Full bounded DWG body captured by parseDwg(), distinct from DXF ACIS data.
    bool hasRawDwgBody = false;
    std::uint32_t rawDwgBodyBitSize = 0;
    DRW::Version rawDwgBodyVersion = DRW::UNKNOWNV;
    std::vector<std::uint32_t> crossSectionHandles;
    std::vector<std::uint32_t> guideCurveHandles;
    std::uint16_t dwgClassNum = 0;
    bool dwgPayloadDecoded = false;

    //! Lazily-decoded ACIS wireframe (from rawAcisData SAB payload).
    DRW_AcisBrep m_wireframe;
    bool m_wireframeDecoded = false;
    //! Decode the SAB wireframe from rawAcisData on demand. Idempotent; never throws.
    bool decodeWireframe() {
        if (!m_wireframeDecoded) {
            m_wireframeDecoded = true;
            const std::vector<std::uint8_t>& payload =
                hasDataStorageRecord ? dataStorageData : rawAcisData;
            drw_decodeAcisWireframe(payload, m_wireframe);
        }
        return !m_wireframe.empty();
    }
};

class DRW_PlaneSurface : public DRW_Surface {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 535;
    DRW_PlaneSurface() { eType = DRW::PLANESURFACE; }
};

class DRW_ExtrudedSurface : public DRW_Surface {
    SETENTFRIENDS
public:
    static constexpr std::size_t kTransformSize = 16;
    static constexpr std::uint16_t kDwgClassNum = 521;

    DRW_ExtrudedSurface() {
        eType = DRW::EXTRUDEDSURFACE;
        extrudedTransform = {1.0, 0.0, 0.0, 0.0,
                             0.0, 1.0, 0.0, 0.0,
                             0.0, 0.0, 1.0, 0.0,
                             0.0, 0.0, 0.0, 1.0};
        sweepEntityTransform = extrudedTransform;
        pathEntityTransform = extrudedTransform;
    }
    DRW_ExtrudedSurface(const DRW_ExtrudedSurface& o): DRW_Surface(o),
        classId(o.classId), dxfBinaryData(o.dxfBinaryData),
        sweepVector(o.sweepVector),
        extrudedTransform(o.extrudedTransform),
        sweepEntityTransform(o.sweepEntityTransform),
        pathEntityTransform(o.pathEntityTransform), draftAngle(o.draftAngle),
        draftStartDistance(o.draftStartDistance),
        draftEndDistance(o.draftEndDistance), twistAngle(o.twistAngle),
        scaleFactor(o.scaleFactor), alignAngle(o.alignAngle), solid(o.solid),
        sweepAlignmentFlags(o.sweepAlignmentFlags), pathFlags(o.pathFlags),
        alignStart(o.alignStart), bank(o.bank),
        basePointSet(o.basePointSet),
        sweepEntityTransformComputed(o.sweepEntityTransformComputed),
        pathEntityTransformComputed(o.pathEntityTransformComputed),
        referenceVector(o.referenceVector) {
        eType = DRW::EXTRUDEDSURFACE;
        resetDxfParserState();
    }
    DRW_ExtrudedSurface& operator=(const DRW_ExtrudedSurface& o) {
        if (this != &o) {
            DRW_Surface::operator=(o);
            classId = o.classId;
            dxfBinaryData = o.dxfBinaryData;
            sweepVector = o.sweepVector;
            extrudedTransform = o.extrudedTransform;
            sweepEntityTransform = o.sweepEntityTransform;
            pathEntityTransform = o.pathEntityTransform;
            draftAngle = o.draftAngle;
            draftStartDistance = o.draftStartDistance;
            draftEndDistance = o.draftEndDistance;
            twistAngle = o.twistAngle;
            scaleFactor = o.scaleFactor;
            alignAngle = o.alignAngle;
            solid = o.solid;
            sweepAlignmentFlags = o.sweepAlignmentFlags;
            pathFlags = o.pathFlags;
            alignStart = o.alignStart;
            bank = o.bank;
            basePointSet = o.basePointSet;
            sweepEntityTransformComputed = o.sweepEntityTransformComputed;
            pathEntityTransformComputed = o.pathEntityTransformComputed;
            referenceVector = o.referenceVector;
            eType = DRW::EXTRUDEDSURFACE;
            resetDxfParserState();
        }
        return *this;
    }

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool finalizeDxf() const override;

public:
    std::uint32_t classId = 0;
    std::vector<std::uint8_t> dxfBinaryData;
    DRW_Coord sweepVector;
    std::array<double, kTransformSize> extrudedTransform{};
    std::array<double, kTransformSize> sweepEntityTransform{};
    std::array<double, kTransformSize> pathEntityTransform{};
    double draftAngle = 0.0;
    double draftStartDistance = 0.0;
    double draftEndDistance = 0.0;
    double twistAngle = 0.0;
    double scaleFactor = 0.0;
    double alignAngle = 0.0;
    bool solid = false;
    std::int32_t sweepAlignmentFlags = 0;
    std::int32_t pathFlags = 0;
    bool alignStart = false;
    bool bank = false;
    bool basePointSet = false;
    bool sweepEntityTransformComputed = false;
    bool pathEntityTransformComputed = false;
    DRW_Coord referenceVector;

private:
    void resetDxfParserState() noexcept {
        m_dxfExtrudedTransformCount = 0;
        m_dxfSweepTransformCount = 0;
        m_dxfPathTransformCount = 0;
        m_dxfClassIdSeen = false;
        m_dxfDataSizeSeen = false;
        m_dxfDeclaredDataSize = 0;
        m_dxfInSubtype = false;
    }

    std::size_t m_dxfExtrudedTransformCount = 0;
    std::size_t m_dxfSweepTransformCount = 0;
    std::size_t m_dxfPathTransformCount = 0;
    bool m_dxfClassIdSeen = false;
    bool m_dxfDataSizeSeen = false;
    std::uint32_t m_dxfDeclaredDataSize = 0;
    bool m_dxfInSubtype = false;
};

class DRW_RevolvedSurface : public DRW_Surface {
    SETENTFRIENDS
public:
    static constexpr std::size_t kTransformSize = 16;
    static constexpr std::uint16_t kDwgClassNum = 531;

    DRW_RevolvedSurface() {
        eType = DRW::REVOLVEDSURFACE;
        transform = {1.0, 0.0, 0.0, 0.0,
                     0.0, 1.0, 0.0, 0.0,
                     0.0, 0.0, 1.0, 0.0,
                     0.0, 0.0, 0.0, 1.0};
    }
    DRW_RevolvedSurface(const DRW_RevolvedSurface& o): DRW_Surface(o),
        classId(o.classId), id(o.id), dxfBinaryData(o.dxfBinaryData),
        axisPoint(o.axisPoint),
        axisVector(o.axisVector), revolveAngle(o.revolveAngle),
        startAngle(o.startAngle), transform(o.transform),
        draftAngle(o.draftAngle), draftStartDistance(o.draftStartDistance),
        draftEndDistance(o.draftEndDistance), twistAngle(o.twistAngle),
        solid(o.solid), closeToAxis(o.closeToAxis) {
        eType = DRW::REVOLVEDSURFACE;
        resetDxfParserState();
    }
    DRW_RevolvedSurface& operator=(const DRW_RevolvedSurface& o) {
        if (this != &o) {
            DRW_Surface::operator=(o);
            classId = o.classId;
            id = o.id;
            dxfBinaryData = o.dxfBinaryData;
            axisPoint = o.axisPoint;
            axisVector = o.axisVector;
            revolveAngle = o.revolveAngle;
            startAngle = o.startAngle;
            transform = o.transform;
            draftAngle = o.draftAngle;
            draftStartDistance = o.draftStartDistance;
            draftEndDistance = o.draftEndDistance;
            twistAngle = o.twistAngle;
            solid = o.solid;
            closeToAxis = o.closeToAxis;
            eType = DRW::REVOLVEDSURFACE;
            resetDxfParserState();
        }
        return *this;
    }

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool finalizeDxf() const override;

public:
    std::uint32_t classId = 0;
    std::uint32_t id = 0;
    std::vector<std::uint8_t> dxfBinaryData;
    DRW_Coord axisPoint;
    DRW_Coord axisVector;
    double revolveAngle = 0.0;
    double startAngle = 0.0;
    std::array<double, kTransformSize> transform{};
    double draftAngle = 0.0;
    double draftStartDistance = 0.0;
    double draftEndDistance = 0.0;
    double twistAngle = 0.0;
    bool solid = false;
    bool closeToAxis = false;

private:
    void resetDxfParserState() noexcept {
        m_dxfTransformCount = 0;
        m_dxfIdSeen = false;
        m_dxfDataSizeSeen = false;
        m_dxfDeclaredDataSize = 0;
        m_dxfInSubtype = false;
    }

    std::size_t m_dxfTransformCount = 0;
    bool m_dxfIdSeen = false;
    bool m_dxfDataSizeSeen = false;
    std::uint32_t m_dxfDeclaredDataSize = 0;
    bool m_dxfInSubtype = false;
};

class DRW_SweptSurface : public DRW_Surface {
    SETENTFRIENDS
public:
    static constexpr std::size_t kTransformSize = 16;
    static constexpr std::uint16_t kDwgClassNum = 533;
    static constexpr std::size_t kMaxSweepDataSize = 5000;

    DRW_SweptSurface() {
        eType = DRW::SWEPTSURFACE;
        sweepEntityTransform = {1.0, 0.0, 0.0, 0.0,
                                0.0, 1.0, 0.0, 0.0,
                                0.0, 0.0, 1.0, 0.0,
                                0.0, 0.0, 0.0, 1.0};
        pathEntityTransform = sweepEntityTransform;
        sweepEntityTransformed = sweepEntityTransform;
        pathEntityTransformed = sweepEntityTransform;
    }
    DRW_SweptSurface(const DRW_SweptSurface& o): DRW_Surface(o),
        classVersion(o.classVersion), sweepEntityId(o.sweepEntityId),
        sweepData(o.sweepData), pathEntityId(o.pathEntityId),
        pathData(o.pathData), sweepEntityTransform(o.sweepEntityTransform),
        pathEntityTransform(o.pathEntityTransform),
        draftAngle(o.draftAngle), draftStartDistance(o.draftStartDistance),
        draftEndDistance(o.draftEndDistance), twistAngle(o.twistAngle),
        scaleFactor(o.scaleFactor), alignAngle(o.alignAngle),
        sweepEntityTransformed(o.sweepEntityTransformed),
        pathEntityTransformed(o.pathEntityTransformed), solid(o.solid),
        sweepAlignmentFlags(o.sweepAlignmentFlags), pathFlags(o.pathFlags),
        alignStart(o.alignStart), bank(o.bank),
        basePointSet(o.basePointSet),
        sweepEntityTransformComputed(o.sweepEntityTransformComputed),
        pathEntityTransformComputed(o.pathEntityTransformComputed),
        referenceVector(o.referenceVector) {
        eType = DRW::SWEPTSURFACE;
        resetDxfParserState();
    }
    DRW_SweptSurface& operator=(const DRW_SweptSurface& o) {
        if (this != &o) {
            DRW_Surface::operator=(o);
            classVersion = o.classVersion;
            sweepEntityId = o.sweepEntityId;
            sweepData = o.sweepData;
            pathEntityId = o.pathEntityId;
            pathData = o.pathData;
            sweepEntityTransform = o.sweepEntityTransform;
            pathEntityTransform = o.pathEntityTransform;
            draftAngle = o.draftAngle;
            draftStartDistance = o.draftStartDistance;
            draftEndDistance = o.draftEndDistance;
            twistAngle = o.twistAngle;
            scaleFactor = o.scaleFactor;
            alignAngle = o.alignAngle;
            sweepEntityTransformed = o.sweepEntityTransformed;
            pathEntityTransformed = o.pathEntityTransformed;
            solid = o.solid;
            sweepAlignmentFlags = o.sweepAlignmentFlags;
            pathFlags = o.pathFlags;
            alignStart = o.alignStart;
            bank = o.bank;
            basePointSet = o.basePointSet;
            sweepEntityTransformComputed = o.sweepEntityTransformComputed;
            pathEntityTransformComputed = o.pathEntityTransformComputed;
            referenceVector = o.referenceVector;
            eType = DRW::SWEPTSURFACE;
            resetDxfParserState();
        }
        return *this;
    }

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool finalizeDxf() const override;

public:
    std::uint32_t classVersion = 0;
    std::uint32_t sweepEntityId = 0;
    std::vector<std::uint8_t> sweepData;
    std::uint32_t pathEntityId = 0;
    std::vector<std::uint8_t> pathData;
    std::array<double, kTransformSize> sweepEntityTransform{};
    std::array<double, kTransformSize> pathEntityTransform{};
    double draftAngle = 0.0;
    double draftStartDistance = 0.0;
    double draftEndDistance = 0.0;
    double twistAngle = 0.0;
    double scaleFactor = 1.0;
    double alignAngle = 0.0;
    std::array<double, kTransformSize> sweepEntityTransformed{};
    std::array<double, kTransformSize> pathEntityTransformed{};
    bool solid = false;
    std::int32_t sweepAlignmentFlags = 0;
    std::int32_t pathFlags = 0;
    bool alignStart = false;
    bool bank = false;
    bool basePointSet = false;
    bool sweepEntityTransformComputed = false;
    bool pathEntityTransformComputed = false;
    DRW_Coord referenceVector;

private:
    void resetDxfParserState() noexcept {
        m_dxfSweepTransformCount = 0;
        m_dxfPathTransformCount = 0;
        m_dxfSweepEntityTransformedCount = 0;
        m_dxfPathEntityTransformedCount = 0;
        m_dxfSweepEntityIdSeen = false;
        m_dxfPathEntityIdSeen = false;
        m_dxfSweepDataSizeSeen = false;
        m_dxfPathDataSizeSeen = false;
        m_dxfSweepDataSize = 0;
        m_dxfPathDataSize = 0;
        m_dxfTypedFieldSeen = false;
        m_dxfInSubtype = false;
    }

    std::size_t m_dxfSweepTransformCount = 0;
    std::size_t m_dxfPathTransformCount = 0;
    std::size_t m_dxfSweepEntityTransformedCount = 0;
    std::size_t m_dxfPathEntityTransformedCount = 0;
    bool m_dxfSweepEntityIdSeen = false;
    bool m_dxfPathEntityIdSeen = false;
    bool m_dxfSweepDataSizeSeen = false;
    bool m_dxfPathDataSizeSeen = false;
    std::uint32_t m_dxfSweepDataSize = 0;
    std::uint32_t m_dxfPathDataSize = 0;
    bool m_dxfTypedFieldSeen = false;
    bool m_dxfInSubtype = false;
};

class DRW_LoftedSurface : public DRW_Surface {
    SETENTFRIENDS
public:
    static constexpr std::size_t kTransformSize = 16;
    static constexpr std::uint16_t kDwgClassNum = 529;
    static constexpr std::size_t kMaxReferenceTokenCount = 10000;
    static constexpr std::size_t kMaxReferenceDataSize = 5000 * sizeof(std::uint64_t);

    DRW_LoftedSurface() {
        eType = DRW::LOFTEDSURFACE;
        loftEntityTransform = {1.0, 0.0, 0.0, 0.0,
                               0.0, 1.0, 0.0, 0.0,
                               0.0, 0.0, 1.0, 0.0,
                               0.0, 0.0, 0.0, 1.0};
    }
    DRW_LoftedSurface(const DRW_LoftedSurface& o): DRW_Surface(o),
        loftEntityTransform(o.loftEntityTransform),
        planeNormalLoftingType(o.planeNormalLoftingType),
        startDraftAngle(o.startDraftAngle), endDraftAngle(o.endDraftAngle),
        startDraftMagnitude(o.startDraftMagnitude),
        endDraftMagnitude(o.endDraftMagnitude),
        arcLengthParameterization(o.arcLengthParameterization),
        noTwist(o.noTwist), alignDirection(o.alignDirection),
        simpleSurfaces(o.simpleSurfaces), closedSurfaces(o.closedSurfaces),
        solid(o.solid), ruledSurface(o.ruledSurface),
        virtualGuide(o.virtualGuide), numCrossSections(o.numCrossSections),
        numGuideCurves(o.numGuideCurves), dxfReferenceData(o.dxfReferenceData),
        pathCurveHandle(o.pathCurveHandle) {
        eType = DRW::LOFTEDSURFACE;
        resetDxfParserState();
    }
    DRW_LoftedSurface& operator=(const DRW_LoftedSurface& o) {
        if (this != &o) {
            DRW_Surface::operator=(o);
            loftEntityTransform = o.loftEntityTransform;
            planeNormalLoftingType = o.planeNormalLoftingType;
            startDraftAngle = o.startDraftAngle;
            endDraftAngle = o.endDraftAngle;
            startDraftMagnitude = o.startDraftMagnitude;
            endDraftMagnitude = o.endDraftMagnitude;
            arcLengthParameterization = o.arcLengthParameterization;
            noTwist = o.noTwist;
            alignDirection = o.alignDirection;
            simpleSurfaces = o.simpleSurfaces;
            closedSurfaces = o.closedSurfaces;
            solid = o.solid;
            ruledSurface = o.ruledSurface;
            virtualGuide = o.virtualGuide;
            numCrossSections = o.numCrossSections;
            numGuideCurves = o.numGuideCurves;
            dxfReferenceData = o.dxfReferenceData;
            pathCurveHandle = o.pathCurveHandle;
            eType = DRW::LOFTEDSURFACE;
            resetDxfParserState();
        }
        return *this;
    }

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool finalizeDxf() const override;

public:
    std::array<double, kTransformSize> loftEntityTransform{};
    std::int32_t planeNormalLoftingType = 0;
    double startDraftAngle = 0.0;
    double endDraftAngle = 0.0;
    double startDraftMagnitude = 0.0;
    double endDraftMagnitude = 0.0;
    bool arcLengthParameterization = false;
    bool noTwist = true;
    bool alignDirection = true;
    bool simpleSurfaces = true;
    bool closedSurfaces = false;
    bool solid = false;
    bool ruledSurface = false;
    bool virtualGuide = false;
    std::int32_t numCrossSections = 0;
    std::int32_t numGuideCurves = 0;
    std::vector<DRW_Variant> dxfReferenceData;
    std::uint32_t pathCurveHandle = 0;

private:
    void resetDxfParserState() noexcept {
        m_dxfTransformCount = 0;
        m_dxfReferenceTokenCount = 0;
        m_dxfReferenceDataSize = 0;
        m_dxfTypedFieldSeen = false;
        m_dxfInSubtype = false;
    }

    std::size_t m_dxfTransformCount = 0;
    std::size_t m_dxfReferenceTokenCount = 0;
    std::size_t m_dxfReferenceDataSize = 0;
    bool m_dxfTypedFieldSeen = false;
    bool m_dxfInSubtype = false;
};

class DRW_NurbsSurface : public DRW_Surface {
    SETENTFRIENDS
public:
    DRW_NurbsSurface() { eType = DRW::NURBSURFACE; }
    DRW_NurbsSurface(const DRW_NurbsSurface& o): DRW_Surface(o),
        short170(o.short170), cvHullDisplay(o.cvHullDisplay),
        uvec1(o.uvec1), vvec1(o.vvec1), uvec2(o.uvec2), vvec2(o.vvec2) {
        eType = DRW::NURBSURFACE;
        resetDxfParserState();
    }
    DRW_NurbsSurface& operator=(const DRW_NurbsSurface& o) {
        if (this != &o) {
            DRW_Surface::operator=(o);
            short170 = o.short170;
            cvHullDisplay = o.cvHullDisplay;
            uvec1 = o.uvec1;
            vvec1 = o.vvec1;
            uvec2 = o.uvec2;
            vvec2 = o.vvec2;
            eType = DRW::NURBSURFACE;
            resetDxfParserState();
        }
        return *this;
    }

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    bool finalizeDxf() const override;

public:
    static constexpr std::uint16_t kDwgClassNum = 537;
    std::uint16_t short170 = 0;
    bool cvHullDisplay = false;
    DRW_Coord uvec1;
    DRW_Coord vvec1;
    DRW_Coord uvec2;
    DRW_Coord vvec2;

private:
    void resetDxfParserState() noexcept {
        m_dxfCoordinateMask.fill(0);
        m_dxfTypedFieldSeen = false;
        m_dxfInSubtype = false;
    }

    std::array<std::uint8_t, 4> m_dxfCoordinateMask{};
    bool m_dxfTypedFieldSeen = false;
    bool m_dxfInSubtype = false;
};


//! Base class for dimension entity
/*!
*  Base class for dimension entity
*  @author Rallaz
*/
class DRW_Dimension : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_Dimension() {
        eType = DRW::DIMENSION;
        type = 0;
        linesty = 1;
        linefactor = extPoint.z = 1.0;
        angle = oblique = rot = 0.0;
        align = 5;
        style = "STANDARD";
        defPoint.z = extPoint.x = extPoint.y = 0;
        textPoint.z = rot = 0;
        clonePoint.x = clonePoint.y = clonePoint.z = 0;
    }

    DRW_Dimension(const DRW_Dimension& d): DRW_Entity(d) {
        eType = DRW::DIMENSION;
        type = d.type;
        name = d.name;
        m_dxfRetainedNameBytes = d.m_dxfRetainedNameBytes;
        defPoint = d.defPoint;
        textPoint = d.textPoint;
        text = d.text;
        style = d.style;
        m_dxfRetainedTextBytes = d.m_dxfRetainedTextBytes;
        m_dxfRetainedStyleBytes = d.m_dxfRetainedStyleBytes;
        align = d.align;
        linesty = d.linesty;
        linefactor = d.linefactor;
        rot = d.rot;
        extPoint = d.extPoint;
        anonymousBlockScale = d.anonymousBlockScale;
        anonymousBlockRotation = d.anonymousBlockRotation;
        clonePoint = d.clonePoint;
        def1 = d.def1;
        def2 = d.def2;
        angle = d.angle;
        oblique = d.oblique;
        arcPoint = d.arcPoint;
        circlePoint = d.circlePoint;
        length = d.length;
        measureValue = d.measureValue;
        hdir = d.hdir;
        flipArrow1 = d.flipArrow1;
        flipArrow2 = d.flipArrow2;
        genTol = d.genTol;
        limGen = d.limGen;
        tolPlus = d.tolPlus;
        tolMinus = d.tolMinus;
        tolScale = d.tolScale;
        tolDecimals = d.tolDecimals;
        tolAlign = d.tolAlign;
        tolZero = d.tolZero;
        altTolDecimals = d.altTolDecimals;
        altZero = d.altZero;
        altTolZero = d.altTolZero;
        textMove = d.textMove;
        copyExtDataFrom(d);
    }
    DRW_Dimension& operator=(const DRW_Dimension&) = default;
    virtual ~DRW_Dimension() = default;

    // Definition points are WCS, while text/clone/angular-arc points are OCS.
    // The default DXF read mode retains those native frames; applyExtrusion
    // converts only the OCS point fields.
    void applyExtrusion() override;
    // Return the OCS values required by DXF/DWG writers. When a caller
    // requested applyExtrusion() on read, haveExtrusion is cleared to record
    // that the public OCS point fields now hold WCS coordinates; project them
    // back before serializing the extrusion vector.

protected:
    void resetDwgState();
    DRW_Coord getDxfTextPoint() const;
    DRW_Coord getDxfClonePoint() const;
    DRW_Coord getDxfArcPoint() const;
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, dwgBuffer *sBuf, std::uint32_t bs = 0) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer* buf, std::uint32_t bs=0) override;
    bool encodeDwgDimBase(DRW::Version version, dwgBufferW *buf,
                          dwgBufferW *strBuf = nullptr) const;

public:
    DRW_Coord getDefPoint() const {return defPoint;}      /*!< Definition point, code 10, 20 & 30 */
    void setDefPoint(const DRW_Coord p) {defPoint =p;}
    DRW_Coord getTextPoint() const {return textPoint;}    /*!< Middle point of text, code 11, 21 & 31 */
    void setTextPoint(const DRW_Coord p) {textPoint =p;}
    std::string getStyle() const {return style;}          /*!< Dimension style, code 3 */
    void setStyle(const std::string s) {style = s;}
    int getAlign() const { return align;}                 /*!< attachment point, code 71 */
    void setAlign(const int a) { align = a;}
    int getTextLineStyle() const { return linesty;}       /*!< Dimension text line spacing style, code 72, default 1 */
    void setTextLineStyle(const int l) { linesty = l;}
    std::string getText() const {return text;}            /*!< Dimension text explicitly entered by the user, code 1 */
    void setText(const std::string t) {text = t;}
    double getTextLineFactor() const { return linefactor;} /*!< Dimension text line spacing factor, code 41, default 1? */
    void setTextLineFactor(const double l) { linefactor = l;}
    double getDir() const { return rot;}                  /*!< rotation angle of the dimension text, code 53 (optional) default 0 */
    void setDir(const double d) { rot = d;}
    double getHDir() const { return hdir; }              /*!< horizontal direction, code 51 */
    void setHDir(const double d) { hdir = d; }
    bool getFlipArrow1() const { return flipArrow1; }    /*!< flip arrow 1 flag, code 74 */
    bool getFlipArrow2() const { return flipArrow2; }    /*!< flip arrow 2 flag, code 75 */
    void setFlipArrow1(bool v) { flipArrow1 = v; }
    void setFlipArrow2(bool v) { flipArrow2 = v; }

    DRW_Coord getExtrusion() const {return extPoint;}            /*!< extrusion, code 210, 220 & 230 */
    void setExtrusion(const DRW_Coord p) {extPoint =p; haveExtrusion = true;} /*!< Set extrusion and mark DIMENSION point fields as native OCS. */
    // DWG anonymous-dimension-picture-block placement. These are not the
    // dimension clone offset or DXF's dimension-specific point/rotation data.
    DRW_Coord getAnonymousBlockScale() const { return anonymousBlockScale; }
    void setAnonymousBlockScale(const DRW_Coord scale) { anonymousBlockScale = scale; }
    double getAnonymousBlockRotation() const { return anonymousBlockRotation; }
    void setAnonymousBlockRotation(const double rotation) { anonymousBlockRotation = rotation; }
    std::string getName(){return name;}                   /*!< Name of the block that contains the entities, code 2 */
    void setName(const std::string s) {name = s;}
    //! Logical payload estimate for the three owned DIMENSION strings.
    LIBDXFRW_NODISCARD std::size_t retainedStringPayloadBytes() const noexcept {
        return name.size() + text.size() + style.size() + 3u;
    }
//    int getType(){ return type;}                      /*!< Dimension type, code 70 */
    double getMeasureValue() const { return measureValue; }  /*!< Real measure value (optional; read only), code 42 */

protected:
    DRW_Coord getPt2() const {return clonePoint;}
    void setPt2(const DRW_Coord p) {clonePoint= p;}
    DRW_Coord getPt3() const {return def1;}
    void setPt3(const DRW_Coord p) {def1= p;}
    DRW_Coord getPt4() const {return def2;}
    void setPt4(const DRW_Coord p) {def2= p;}
    DRW_Coord getPt5() const {return circlePoint;}
    void setPt5(const DRW_Coord p) {circlePoint= p;}
    DRW_Coord getPt6() const {return arcPoint;}
    void setPt6(const DRW_Coord p) {arcPoint= p;}
    double getAn50() const {return angle;}      /*!< Angle of rotated, horizontal, or vertical dimensions, code 50 */
    void setAn50(const double d) {angle = d;}
    double getOb52() const {return oblique;}    /*!< oblique angle, code 52 */
    void setOb52(const double d) {oblique = d;}
    double getRa40() const {return length;}    /*!< Leader length, code 40 */
    void setRa40(const double d) {length = d;}
    bool parseDwgDimensionHandles(
        DRW::Version version, dwgBuffer *buf,
        std::uint64_t handleEndBit = (std::numeric_limits<std::uint64_t>::max)());
public:
    int type;                  /*!< Dimension type, code 70 */
private:
    friend class dxfRW;
    friend class DxfDimensionDstyleTestAccess;
    std::string name;          /*!< Name of the block that contains the entities, code 2 */
    DRW_Coord defPoint;        /*!<  definition point, code 10, 20 & 30 (WCS) */
    DRW_Coord textPoint;       /*!< Middle point of text, code 11, 21 & 31 (OCS) */
    UTF8STRING text;           /*!< Dimension text explicitly entered by the user, code 1 */
    UTF8STRING style;          /*!< Dimension style, code 3 */
    std::size_t m_dxfRetainedNameBytes{0};
    std::size_t m_dxfRetainedTextBytes{0};
    std::size_t m_dxfRetainedStyleBytes{0};
    int align;                 /*!< attachment point, code 71 */
    int linesty;               /*!< Dimension text line spacing style, code 72, default 1 */
    double linefactor;         /*!< Dimension text line spacing factor, code 41, default 1? (value range 0.25 to 4.00*/
    double rot;                /*!< rotation angle of the dimension text, code 53 */
    DRW_Coord extPoint;        /*!<  extrusion normal vector, code 210, 220 & 230 */
    // Preserved from the common DWG DIMENSION record; not projected to DXF.
    DRW_Coord anonymousBlockScale{1.0, 1.0, 1.0};
    double anonymousBlockRotation{0.0};

    double hdir = 0.0;         /*!< horizontal direction for the dimension, code 51 */
    DRW_Coord clonePoint;      /*!< Insertion point for clones (Baseline & Continue), code 12, 22 & 32 (OCS) */
    DRW_Coord def1;            /*!< Definition point 1for linear & angular, code 13, 23 & 33 (WCS) */
    DRW_Coord def2;            /*!< Definition point 2, code 14, 24 & 34 (WCS) */
    double angle;              /*!< Angle of rotated, horizontal, or vertical dimensions, code 50 */
    double oblique;            /*!< oblique angle, code 52 */

    DRW_Coord circlePoint;     /*!< Definition point for diameter, radius & angular dims code 15, 25 & 35 (WCS) */
    DRW_Coord arcPoint;        /*!< Point defining dimension arc, x coordinate, code 16, 26 & 36 (OCS) */
    double length = 0.0;       /*!< Leader length, code 40 */
    double measureValue = 0;   /*!< Real measure value (optional; read only), code 42 */
    bool flipArrow1 {false};   /*!< force flip arrow 1, code 74 */
    bool flipArrow2 {false};   /*!< force flip arrow 2, code 75 */

    bool genTol {false};       /*!< generate tolerances flag, code 76 */
    bool limGen {false};       /*!< limits generation flag, code 77 */
    double tolPlus {0.0};      /*!< plus tolerance, code 43 */
    double tolMinus {0.0};     /*!< minus tolerance, code 44 */
    double tolScale {0.0};     /*!< tolerance scale factor, code 45 */
    int tolDecimals {0};       /*!< tolerance decimal places, code 78 */
    int tolAlign {0};          /*!< tolerance alignment, code 79 */
    int tolZero {0};           /*!< tolerance zero handling, DSTYLE variable 284 */
    int altTolDecimals {0};    /*!< alternate tolerance decimals, DSTYLE variable 274 */
    int altZero {0};           /*!< alternate unit zero handling, DSTYLE variable 285 */
    int altTolZero {0};        /*!< alternate tolerance zero handling, DSTYLE variable 286 */
    int textMove {0};          /*!< text movement rule, DSTYLE variable 279 */

protected:
    dwgHandle dimStyleH;
    dwgHandle blockH;
};


//! Class to handle  aligned dimension entity
/*!
*  Class to handle aligned dimension entity
*  @author Rallaz
*/
class DRW_DimAligned : public DRW_Dimension {
    SETENTFRIENDS
public:
    DRW_DimAligned(){
        eType = DRW::DIMALIGNED;
    }
    DRW_DimAligned(const DRW_Dimension& d): DRW_Dimension(d) {
        eType = DRW::DIMALIGNED;
    }

    DRW_Coord getClonepoint() const {return getPt2();}      /*!< Insertion for clones (Baseline & Continue), 12, 22 & 32 */
    void setClonePoint(DRW_Coord c){setPt2(c);}

    DRW_Coord getDimPoint() const {return getDefPoint();}   /*!< dim line location point, code 10, 20 & 30 */
    void setDimPoint(const DRW_Coord p){setDefPoint(p);}
    DRW_Coord getDef1Point() const {return getPt3();}       /*!< Definition point 1, code 13, 23 & 33 */
    void setDef1Point(const DRW_Coord p) {setPt3(p);}
    DRW_Coord getDef2Point() const {return getPt4();}       /*!< Definition point 2, code 14, 24 & 34 */
    void setDef2Point(const DRW_Coord p) {setPt4(p);}

protected:
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle  linear or rotated dimension entity
/*!
*  Class to handle linear or rotated dimension entity
*  @author Rallaz
*/
class DRW_DimLinear : public DRW_DimAligned {
public:
    DRW_DimLinear() {
        eType = DRW::DIMLINEAR;
    }
    DRW_DimLinear(const DRW_Dimension& d): DRW_DimAligned(d) {
        eType = DRW::DIMLINEAR;
    }

    double getAngle() const {return getAn50();}          /*!< Angle of rotated, horizontal, or vertical dimensions, code 50 */
    void setAngle(const double d) {setAn50(d);}
    double getOblique() const {return getOb52();}      /*!< oblique angle, code 52 */
    void setOblique(const double d) {setOb52(d);}

protected:
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle radial dimension entity
/*!
*  Class to handle aligned, linear or rotated dimension entity
*  @author Rallaz
*/
class DRW_DimRadial : public DRW_Dimension {
    SETENTFRIENDS
public:
    DRW_DimRadial() {
        eType = DRW::DIMRADIAL;
    }
    DRW_DimRadial(const DRW_Dimension& d): DRW_Dimension(d) {
        eType = DRW::DIMRADIAL;
    }

    DRW_Coord getCenterPoint() const {return getDefPoint();}   /*!< center point, code 10, 20 & 30 */
    void setCenterPoint(const DRW_Coord p){setDefPoint(p);}
    DRW_Coord getDiameterPoint() const {return getPt5();}      /*!< Definition point for radius, code 15, 25 & 35 */
    void setDiameterPoint(const DRW_Coord p){setPt5(p);}
    double getLeaderLength() const {return getRa40();}         /*!< Leader length, code 40 */
    void setLeaderLength(const double d) {setRa40(d);}

protected:
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle large (jogged) radial dimension entity
/*!
*  AcDbRadialDimensionLarge (LARGE_RADIAL_DIMENSION, ODA §20.4.20): a radial
*  dimension whose leader is jogged for large radii.  It carries the radial
*  center (code 10) and chord point (mapped onto the radial diameter point so it
*  renders through the existing addDimRadial path) plus a jog vertex (15/25/35),
*  an overridden center (14/24/34) and a jog transverse angle (40). It is
*  delivered via addDimRadial (this is-a DRW_DimRadial), so no new callback or
*  consumer override is needed. The writer emits it as its own top-level DXF
*  token / DWG custom class so the jog fields survive write-reopen.
*/
class DRW_DimLargeRadial : public DRW_DimRadial {
    SETENTFRIENDS
public:
    DRW_DimLargeRadial() { eType = DRW::DIMRADIAL; }
    DRW_DimLargeRadial(const DRW_Dimension& d) : DRW_DimRadial(d) { eType = DRW::DIMRADIAL; }
    DRW_DimLargeRadial(const DRW_DimLargeRadial&);
    DRW_DimLargeRadial& operator=(const DRW_DimLargeRadial&);
    DRW_DimLargeRadial(DRW_DimLargeRadial&&) noexcept;
    DRW_DimLargeRadial& operator=(DRW_DimLargeRadial&&) noexcept;

    static constexpr std::uint16_t kDwgClassNum = 519; /*!< AcDbRadialDimensionLarge DWG custom class id */

    DRW_Coord getChordPoint() const { return getPt5(); }   /*!< chord point on the arc, code 13/23/33 (== radial diameter point) */
    void setChordPoint(const DRW_Coord p) { setPt5(p); }

    DRW_Coord overrideCenterPoint;   /*!< overridden center, code 14/24/34 */
    DRW_Coord jogPoint;              /*!< jog vertex, code 15/25/35 */
    double    jogAngle = 0.;         /*!< jog transverse angle, code 40 */

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
private:
    bool m_largeRadialSubclassSeen = false;
};

//! Class to handle radial dimension entity
/*!
*  Class to handle aligned, linear or rotated dimension entity
*  @author Rallaz
*/
class DRW_DimDiametric : public DRW_Dimension {
    SETENTFRIENDS
public:
    DRW_DimDiametric() {
        eType = DRW::DIMDIAMETRIC;
    }
    DRW_DimDiametric(const DRW_Dimension& d): DRW_Dimension(d) {
        eType = DRW::DIMDIAMETRIC;
    }

    DRW_Coord getDiameter1Point() const {return getPt5();}      /*!< First definition point for diameter, code 15, 25 & 35 */
    void setDiameter1Point(const DRW_Coord p){setPt5(p);}
    DRW_Coord getDiameter2Point() const {return getDefPoint();} /*!< Opposite point for diameter, code 10, 20 & 30 */
    void setDiameter2Point(const DRW_Coord p){setDefPoint(p);}
    double getLeaderLength() const {return getRa40();}          /*!< Leader length, code 40 */
    void setLeaderLength(const double d) {setRa40(d);}

protected:
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle angular dimension entity
/*!
*  Class to handle angular dimension entity
*  @author Rallaz
*/
class DRW_DimAngular : public DRW_Dimension {
    SETENTFRIENDS
public:
    DRW_DimAngular() {
        eType = DRW::DIMANGULAR;
    }
    DRW_DimAngular(const DRW_Dimension& d): DRW_Dimension(d) {
        eType = DRW::DIMANGULAR;
    }

    DRW_Coord getFirstLine1() const {return getPt3();}       /*!< Definition point line 1-1, code 13, 23 & 33 */
    void setFirstLine1(const DRW_Coord p) {setPt3(p);}
    DRW_Coord getFirstLine2() const {return getPt4();}       /*!< Definition point line 1-2, code 14, 24 & 34 */
    void setFirstLine2(const DRW_Coord p) {setPt4(p);}
    DRW_Coord getSecondLine1() const {return getPt5();}      /*!< Definition point line 2-1, code 15, 25 & 35 */
    void setSecondLine1(const DRW_Coord p) {setPt5(p);}
    DRW_Coord getSecondLine2() const {return getDefPoint();} /*!< Definition point line 2-2, code 10, 20 & 30 */
    void setSecondLine2(const DRW_Coord p){setDefPoint(p);}
    DRW_Coord getDimPoint() const {return getPt6();}         /*!< Dimension definition point, code 16, 26 & 36 */
    void setDimPoint(const DRW_Coord p) {setPt6(p);}

protected:
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};


//! Class to handle angular 3p dimension entity
/*!
*  Class to handle angular 3p dimension entity
*  @author Rallaz
*/
class DRW_DimAngular3p : public DRW_Dimension {
    SETENTFRIENDS
public:
    DRW_DimAngular3p() {
        eType = DRW::DIMANGULAR3P;
    }
    DRW_DimAngular3p(const DRW_Dimension& d): DRW_Dimension(d) {
        eType = DRW::DIMANGULAR3P;
    }

    DRW_Coord getFirstLine() const {return getPt3();}       /*!< Definition point line 1, code 13, 23 & 33 */
    void setFirstLine(const DRW_Coord p) {setPt3(p);}
    DRW_Coord getSecondLine() const {return getPt4();}       /*!< Definition point line 2, code 14, 24 & 34 */
    void setSecondLine(const DRW_Coord p) {setPt4(p);}
    DRW_Coord getVertexPoint() const {return getPt5();}      /*!< Vertex point, code 15, 25 & 35 */
    void SetVertexPoint(const DRW_Coord p) {setPt5(p);}
    DRW_Coord getDimPoint() const {return getDefPoint();}    /*!< Dimension definition point, code 10, 20 & 30 */
    void setDimPoint(const DRW_Coord p) {setDefPoint(p);}

protected:
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};

//! Class to handle arc length dimension entity (ARC_DIMENSION / AcDbArcDimension)
class DRW_DimArc : public DRW_Dimension {
    SETENTFRIENDS
public:
    static constexpr std::uint16_t kDwgClassNum = 500; /*!< DWG class number — must match writeDwgClasses */
    DRW_DimArc() { eType = DRW::DIMARC; }
    DRW_DimArc(const DRW_Dimension& d) : DRW_Dimension(d) { eType = DRW::DIMARC; }
    DRW_DimArc(const DRW_DimArc&);
    DRW_DimArc& operator=(const DRW_DimArc&);
    DRW_DimArc(DRW_DimArc&&) noexcept;
    DRW_DimArc& operator=(DRW_DimArc&&) noexcept;

    DRW_Coord getArcDefPoint() const { return getDefPoint(); }   /*!< Arc dim-line arc point, code 10 */
    void setArcDefPoint(DRW_Coord p) { setDefPoint(p); }
    DRW_Coord getExtLine1() const { return getPt3(); }           /*!< Extension line 1 start, code 13 */
    void setExtLine1(DRW_Coord p) { setPt3(p); }
    DRW_Coord getExtLine2() const { return getPt4(); }           /*!< Extension line 2 start, code 14 */
    void setExtLine2(DRW_Coord p) { setPt4(p); }
    DRW_Coord getArcCenter() const { return getPt5(); }          /*!< Arc center point, code 15 */
    void setArcCenter(DRW_Coord p) { setPt5(p); }
    DRW_Coord getLeaderPt1() const { return getPt6(); }          /*!< Leader point 1, code 16 */
    void setLeaderPt1(DRW_Coord p) { setPt6(p); }

    DRW_Coord leaderPt2;           /*!< Leader point 2, code 17/27/37 */
    double arcStartAngle = 0.;     /*!< Arc start angle, code 40 in AcDbArcDimension */
    double arcEndAngle   = 0.;     /*!< Arc end angle, code 41 in AcDbArcDimension */
    int    arcSymbol     = 0;      /*!< Retained caller display state; not an AcDbArcDimension flag */
    bool   isPartial     = false;  /*!< Partial arc flag, code 70 in AcDbArcDimension */
    bool   hasLeader     = false;  /*!< Has leader flag, code 71 in AcDbArcDimension */

protected:
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
private:
    bool m_arcSubclassSeen = false;
};

//! Class to handle ordinate dimension entity
/*!
*  Class to handle ordinate dimension entity
*  @author Rallaz
*/
class DRW_DimOrdinate : public DRW_Dimension {
    SETENTFRIENDS
public:
    DRW_DimOrdinate() {
        eType = DRW::DIMORDINATE;
    }
    DRW_DimOrdinate(const DRW_Dimension& d): DRW_Dimension(d) {
        eType = DRW::DIMORDINATE;
    }

    DRW_Coord getOriginPoint() const {return getDefPoint();}   /*!< Origin definition point, code 10, 20 & 30 */
    void setOriginPoint(const DRW_Coord p) {setDefPoint(p);}
    DRW_Coord getFirstLine() const {return getPt3();}          /*!< Feature location point, code 13, 23 & 33 */
    void setFirstLine(const DRW_Coord p) {setPt3(p);}
    DRW_Coord getSecondLine() const {return getPt4();}         /*!< Leader end point, code 14, 24 & 34 */
    void setSecondLine(const DRW_Coord p) {setPt4(p);}

protected:
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
};


//! Class to handle leader entity
/*!
*  Class to handle leader entity
*  @author Rallaz
*/
class DRW_Leader : public DRW_Entity {
    SETENTFRIENDS
private:
    std::size_t m_dxfRetainedStyleBytes{0};
    std::array<std::uint32_t, 3> m_dxfVertexFieldCounts{};

public:
    DRW_Leader() {
        eType = DRW::LEADER;
    }
    DRW_Leader(const DRW_Leader&);
    DRW_Leader& operator=(const DRW_Leader&);
    DRW_Leader(DRW_Leader&&) noexcept;
    DRW_Leader& operator=(DRW_Leader&&) noexcept;

    virtual void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    UTF8STRING style;                            /*!< Dimension style name, code 3 */
    int arrow {1};                               /*!< Arrowhead flag, code 71, 0=Disabled; 1=Enabled */
    int leadertype {0};                          /*!< Leader path type, code 72, 0=Straight line segments; 1=Spline */
    int flag {3};                                /*!< Leader creation flag, code 73, default 3 */
    int hookline {1};                            /*!< Hook line direction flag, code 74, default 1 */
    int hookflag {1};                            /*!< Hook line flag, code 75 */
    double textheight {1.0};                     /*!< Text annotation height, code 40 */
    double textwidth {1.0};                      /*!< Text annotation width, code 41 */
    int vertnum {0};                             /*!< Number of vertices, code 76 */
    int coloruse {7};                            /*!< Color to use if leader's DIMCLRD = BYBLOCK, code 77 */
    std::uint32_t annotHandle {0};                     /*!< Hard reference to associated annotation, code 340 */
    DRW_Coord origin;                            /*!< Leader plane origin (DWG only) */
    DRW_Coord extrusionPoint {0.0, 0.0, 1.0};    /*!< Normal vector, code 210, 220 & 230 */
    DRW_Coord horizdir       {1.0, 0.0, 0.0};    /*!< "Horizontal" direction for leader, code 211, 221 & 231 */
    DRW_Coord offsetblock;                       /*!< Offset of last leader vertex from block, code 212, 222 & 232 */
    DRW_Coord offsettext;                        /*!< Offset of last leader vertex from annotation, code 213, 223 & 233 */

    std::vector<std::shared_ptr<DRW_Coord>> vertexlist;  /*!< vertex points list, code 10, 20 & 30 */

    LIBDXFRW_NODISCARD bool validatePayloadFields() const;
    LIBDXFRW_NODISCARD bool validateDxf() const;

private:
    friend class DxfLeaderDstyleTestAccess;
    std::shared_ptr<DRW_Coord> vertexpoint;   /*!< current control point to add data */
    bool hasVertexCount {false};
    dwgHandle dimStyleH;
    dwgHandle AnnotH;
};

//! Helper: a single leader-line within an MLEADER root.
/*!
 *  ODA spec §20.4.86 — describes one polyline emanating from a leader-root
 *  connection point.  Owned by DRW_MLeaderRoot.
 */
struct DRW_MLeaderLeaderLine {
    std::vector<DRW_Coord> points;                                  /*!< code 10 each */
    std::vector<std::pair<DRW_Coord, DRW_Coord>> breaks;            /*!< 11/12 pairs */
    std::int32_t segmentIndex = 0;                                        /*!< code 90 */
    std::int32_t leaderLineIndex = 0;                                     /*!< code 91 */
    /* R2010+ override block: present when the line overrides the style. */
    std::int32_t overrideFlags = 0;                                       /*!< code 93 */
    std::uint16_t leaderType = 1;                                         /*!< 0=invisible, 1=line, 2=spline */
    int color = 0;                                                  /*!< code 92 */
    std::int32_t lineWeight = 0;                                          /*!< code 171 */
    double arrowSize = 0.0;                                         /*!< code 40 */
    dwgHandle lineTypeHandle{};                                     /*!< code 340 */
    dwgHandle arrowHandle{};                                        /*!< code 341 */
    std::int32_t colorRgb = -1; /*!< 24-bit CMC RGB, absent when negative. */
    UTF8STRING colorName; /*!< Optional CMC color name (DWG string stream). */
    UTF8STRING colorBookName; /*!< Optional CMC book name (DWG string stream). */
    std::uint8_t colorDwgMethod = 0xFFu; /*!< Retained DWG CMC method; 0xFF selects canonically. */
    // Appended to preserve the existing public member offsets. The reserved
    // BS index and optional-string flags are DWG CMC provenance, not DXF data.
    std::uint8_t colorDwgFlags = 0u;
    std::uint16_t colorDwgIndex = 0u;
    bool colorDwgMetadataPresent = false;
};

//! Helper: one root attachment of an MLEADER, with its leader lines.
struct DRW_MLeaderRoot {
    bool isContentValid = true;                                     /*!< code 290 */
    bool unknown291 = true;                                         /*!< code 291, ODA writes true */
    DRW_Coord connectionPoint;                                      /*!< code 10 */
    DRW_Coord direction;                                            /*!< code 11 */
    std::vector<std::pair<DRW_Coord, DRW_Coord>> breaks;            /*!< 12/13 pairs */
    std::int32_t leaderIndex = 0;                                         /*!< code 90 */
    double landingDistance = 0.0;                                   /*!< code 40 */
    std::vector<DRW_MLeaderLeaderLine> leaderLines;
    std::uint16_t attachmentDirection = 0;                                /*!< R2010, code 271 */
};

//! Helper: full annotation-context payload (AcDbMLeaderObjectContextData).
/*!
 *  ODA spec §20.4.86.  Embedded inside a DRW_MLeader; carries the leader
 *  geometry (roots & lines) and either text or block content.
 */
struct DRW_MLeaderAnnotContext {
    std::vector<DRW_MLeaderRoot> roots;
    /* common content fields */
    double overallScale = 1.0;                                      /*!< code 40 */
    DRW_Coord contentBasePoint;                                     /*!< code 10 */
    double textHeight = 0.0;                                        /*!< code 41 */
    double arrowHeadSize = 0.0;                                     /*!< code 140 */
    double landingGap = 0.0;                                        /*!< code 145 */
    std::uint16_t styleLeftAttach = 0;                                    /*!< code 174 */
    std::uint16_t styleRightAttach = 0;                                   /*!< code 175 */
    std::uint16_t textAlignType = 0;                                      /*!< code 176 */
    std::uint16_t attachmentType = 0;                                     /*!< code 177 */
    bool hasTextContents = false;                                   /*!< code 290 */
    /* text-content branch */
    UTF8STRING textLabel;                                           /*!< code 304 */
    DRW_Coord textNormal;                                           /*!< code 11 */
    dwgHandle textStyleHandle{};                                    /*!< code 340 */
    DRW_Coord textLocation;                                         /*!< code 12 */
    DRW_Coord textDirection;                                        /*!< code 13 */
    double textRotation = 0.0;                                      /*!< code 42 */
    double boundaryWidth = 0.0;                                     /*!< code 43 */
    double boundaryHeight = 0.0;                                    /*!< code 44 */
    double lineSpacingFactor = 1.0;                                 /*!< code 45 */
    std::uint16_t lineSpacingStyle = 0;                                   /*!< code 170 */
    int textColor = 0;                                              /*!< code 90 */
    std::uint16_t alignment = 0;                                          /*!< code 171 */
    std::uint16_t flowDirection = 0;                                      /*!< code 172 */
    int bgFillColor = 0;                                            /*!< code 91 */
    double bgScaleFactor = 1.5;                                     /*!< code 141 */
    int bgTransparency = 0;                                         /*!< code 92 */
    bool bgFillEnabled = false;                                     /*!< code 291 */
    bool bgMaskFillOn = false;                                      /*!< code 292 */
    std::uint16_t columnType = 0;                                         /*!< code 173 */
    bool textHeightAuto = false;                                    /*!< code 293 */
    double columnWidth = 0.0;                                       /*!< code 142 */
    double columnGutter = 0.0;                                      /*!< code 143 */
    bool columnFlowReversed = false;                                /*!< code 294 */
    std::vector<double> columnSizes;                                /*!< code 144 repeated */
    bool wordBreak = false;                                         /*!< code 295 */
    /* block-content branch */
    bool hasContentsBlock = false;                                  /*!< code 296 */
    dwgHandle blockTableRecordHandle{};                             /*!< code 341 */
    DRW_Coord blockNormal;                                          /*!< code 14 */
    DRW_Coord blockLocation;                                        /*!< code 15 */
    DRW_Coord blockScale;                                           /*!< code 16 */
    double blockRotation = 0.0;                                     /*!< code 46 */
    int blockColor = 0;                                             /*!< code 93 */
    /* 16 doubles forming the complete transformation matrix; rotation -> OCS->WCS
       (using normal) -> scaling (using scale vector) -> translation (using location) */
    std::array<double, 16> blockTransform{};                        /*!< code 47 */
    /* common tail */
    DRW_Coord basePoint;                                            /*!< code 110 */
    DRW_Coord baseDirection;                                        /*!< code 111 */
    DRW_Coord baseVertical;                                         /*!< code 112 */
    bool isNormalReversed = false;                                  /*!< code 297 */
    std::uint16_t styleTopAttach = 0;                                     /*!< R2010, code 273 */
    std::uint16_t styleBottomAttach = 0;                                  /*!< R2010, code 272 */
    // The embedded AnnotContext uses full CMC records for these colors.
    // -1 means the source color was not encoded as an RGB CMC method.
    std::int32_t textColorRgb = -1;
    std::int32_t bgFillColorRgb = -1;
    std::int32_t blockColorRgb = -1;
    UTF8STRING textColorName;
    UTF8STRING textColorBookName;
    UTF8STRING bgFillColorName;
    UTF8STRING bgFillColorBookName;
    UTF8STRING blockColorName;
    UTF8STRING blockColorBookName;
    std::uint8_t textColorDwgMethod = 0xFFu;
    std::uint8_t bgFillColorDwgMethod = 0xFFu;
    std::uint8_t blockColorDwgMethod = 0xFFu;
    std::uint8_t textColorDwgFlags = 0u;
    std::uint16_t textColorDwgIndex = 0u;
    bool textColorDwgMetadataPresent = false;
    std::uint8_t bgFillColorDwgFlags = 0u;
    std::uint16_t bgFillColorDwgIndex = 0u;
    bool bgFillColorDwgMetadataPresent = false;
    std::uint8_t blockColorDwgFlags = 0u;
    std::uint16_t blockColorDwgIndex = 0u;
    bool blockColorDwgMetadataPresent = false;
};

//! Class to handle MULTILEADER (MLEADER) entity.
/*!
 *  Modern callout entity (AutoCAD 2008+).  AcDbMLeader subclass.  Combines
 *  a multi-leader path geometry (roots → lines → points + breaks) with text
 *  or block content.  ODA spec §20.4.48.
 *
 *  In DWG this is a custom-class object (oType >= 500) looked up by
 *  classesmap recName == "MULTILEADER"; routed via dwgreader.cpp dispatch.
 *
 *  Style overrides: each entity carries an `overrideFlags` bitfield (code 90)
 *  + the style handle (code 340); fields whose bits are set in overrideFlags
 *  shadow the corresponding values from the referenced MLEADERSTYLE.
 */
class DRW_MLeader : public DRW_Entity {
    SETENTFRIENDS
public:
    DRW_MLeader() {
        eType = DRW::MLEADER;
    }
    DRW_MLeader(const DRW_MLeader&);
    DRW_MLeader& operator=(const DRW_MLeader&);
    DRW_MLeader(DRW_MLeader&&) noexcept;
    DRW_MLeader& operator=(DRW_MLeader&&) noexcept;

    virtual void applyExtrusion() override {}

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    /* DXF CONTEXT_DATA{} state machine (§20.4.86).  Routes the nested-block
       group codes (whose meaning depends on the open block) into `context`.
       Returns true when the code belongs to the context block (consumed);
       false when at entity level so parseCode falls through to its own switch. */
    bool parseDxfContextCode(int code, const std::unique_ptr<dxfReader>& reader);
    LIBDXFRW_NODISCARD bool validateDxf() const;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0,
                           dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;
private:
    LIBDXFRW_NODISCARD bool encodeDwgBody(DRW::Version version, dwgBufferW *buf,
                                     std::uint32_t bs, dwgBufferW *strBuf,
                                     dwgBufferW *handleBuf);

public:
    /** Return false when a DXF CONTEXT_DATA block is still open. */
    bool isDxfContextClosed() const { return m_dxfCtxState == 0; }

    // These limits are shared by the DWG encoder and filter preflight.  The
    // parser already applies the same format-defined bounds.
    static constexpr std::size_t kMaxRoots = 5000;
    static constexpr std::size_t kMaxLeaderLines = 5000;
    static constexpr std::size_t kMaxLeaderPoints = 5000;
    static constexpr std::uint16_t kDwgClassNum = 501;                   /*!< DWG custom class number */
    DRW_MLeaderAnnotContext context;

    /* R2010b+ class version (BS, code 270; default 2). Per libreDWG
       dwg2.spec:1303-1306; the field is absent in pre-R2010b streams. */
    std::uint16_t classVersion = 2;                                       /*!< code 270, R2010b+ */

    /* Entity-level fields per §20.4.48.  Overrides the corresponding
       MLEADERSTYLE field iff the matching bit is set in `overrideFlags`. */
    dwgHandle styleHandle{};                                        /*!< code 340 */
    std::int32_t overrideFlags = 0;                                       /*!< code 90 — bit-field, 1<<0 .. 1<<29 */
    std::uint16_t leaderType = 1;                                         /*!< code 170: 0=invisible, 1=line, 2=spline */
    int leaderColor = 0;                                            /*!< code 91 */
    dwgHandle leaderLineTypeHandle{};                               /*!< code 341 */
    std::int32_t leaderLineWeight = 0;                                    /*!< code 171 */
    bool landingEnabled = true;                                     /*!< code 290 */
    bool doglegEnabled = true;                                      /*!< code 291 */
    double landingDistance = 0.0;                                   /*!< code 41 */
    dwgHandle arrowHeadHandle{};                                    /*!< code 342 */
    double defaultArrowHeadSize = 0.0;                              /*!< code 42 */
    std::uint16_t styleContentType = 2;                                   /*!< code 172: 0=None, 1=Block, 2=MTEXT, 3=TOLERANCE */
    dwgHandle styleTextStyleHandle{};                               /*!< code 343 */
    std::uint16_t styleLeftAttach = 0;                                    /*!< code 173 */
    std::uint16_t styleRightAttach = 0;                                   /*!< code 95 */
    std::uint16_t styleTextAngleType = 0;                                 /*!< code 174 */
    std::uint16_t unknown175 = 0;                                         /*!< code 175 */
    int styleTextColor = 0;                                         /*!< code 92 */
    bool styleTextFrameEnabled = false;                             /*!< code 292 */
    dwgHandle styleBlockHandle{};                                   /*!< code 344 (optional) */
    int styleBlockColor = 0;                                        /*!< code 93 */
    DRW_Coord styleBlockScale{1, 1, 1};                             /*!< code 10 */
    double styleBlockRotation = 0.0;                                /*!< code 43 */
    std::uint16_t styleAttachmentType = 0;                                /*!< code 176 */
    bool isAnnotative = false;                                      /*!< code 293 */

    /* R2007 array fields (pre-R2010 only). */
    struct ArrowHeadEntry {
        bool isDefault = true;                                      /*!< DWG legacy default flag */
        dwgHandle handle{};                                         /*!< code 345 */
        std::int32_t dxfIndex = 0;                                  /*!< DXF code 94 */
        bool hasDxfIndex = false;                                   /*!< DXF code 94 presence */
    };
    struct BlockLabelEntry {
        dwgHandle attDefHandle{};                                   /*!< code 330 */
        UTF8STRING labelText;                                       /*!< code 302 */
        std::uint16_t uiIndex = 0;                                        /*!< code 177 */
        double width = 0.0;                                         /*!< code 44 */
    };
    std::vector<ArrowHeadEntry> arrowHeads;                         /*!< pre-R2010 */
    std::vector<BlockLabelEntry> blockLabels;                       /*!< pre-R2010 */

    bool isTextDirectionNegative = false;                           /*!< code 294 */
    std::uint16_t ipeAlign = 0;                                           /*!< code 178 */
    std::uint16_t justification = 0;                                      /*!< code 179: 1=left, 2=center, 3=right */
    double scaleFactor = 1.0;                                       /*!< code 45 */

    /* R2010+ */
    std::uint16_t attachmentDirection = 0;                                /*!< code 271 */
    std::uint16_t styleTopAttach = 0;                                     /*!< code 273 */
    std::uint16_t styleBottomAttach = 0;                                  /*!< code 272 */

    /* R2013+ */
    bool leaderExtendedToText = false;                              /*!< code 295 */

private:
    /* Transient DXF parse state for the CONTEXT_DATA{} nested-block machine:
       0 = entity level, 1 = inside CONTEXT_DATA{}, 2 = inside LEADER{},
       3 = inside LEADER_LINE{}.  Not serialized; reset per fresh entity. */
    int m_dxfCtxState = 0;
    // CONTEXT_DATA code 47 is a repeated 16-value block transformation
    // matrix. Keep the insertion cursor transient so a reused entity cannot
    // append a second matrix onto the first document's state.
    std::size_t m_dxfBlockTransformIndex = 0;
    // LEADER_LINE vertex X/Y/Z groups are separate repeated component arrays.
    // Reset these ordinals at each nested line boundary.
    std::array<std::size_t, 3> m_dxfLineVertexComponentCounts{};
    bool m_dxfMLeaderSubclassSeen = false;
    std::size_t m_dxfRetainedContextTextBytes{0};
    std::vector<std::size_t> m_dxfRetainedBlockLabelTextBytes;

public:
    // R2004+ DWG truecolor companions for the entity-level CMC fields.
    // Appended after all prior state to preserve existing member offsets.
    std::int32_t leaderColorRgb = -1;
    std::int32_t styleTextColorRgb = -1;
    std::int32_t styleBlockColorRgb = -1;
    UTF8STRING leaderColorName;
    UTF8STRING leaderColorBookName;
    UTF8STRING styleTextColorName;
    UTF8STRING styleTextColorBookName;
    UTF8STRING styleBlockColorName;
    UTF8STRING styleBlockColorBookName;
    std::uint8_t leaderColorDwgMethod = 0xFFu;
    std::uint8_t styleTextColorDwgMethod = 0xFFu;
    std::uint8_t styleBlockColorDwgMethod = 0xFFu;
    std::uint8_t leaderColorDwgFlags = 0u;
    std::uint16_t leaderColorDwgIndex = 0u;
    bool leaderColorDwgMetadataPresent = false;
    std::uint8_t styleTextColorDwgFlags = 0u;
    std::uint16_t styleTextColorDwgIndex = 0u;
    bool styleTextColorDwgMetadataPresent = false;
    std::uint8_t styleBlockColorDwgFlags = 0u;
    std::uint16_t styleBlockColorDwgIndex = 0u;
    bool styleBlockColorDwgMetadataPresent = false;
};

//! Class to handle viewport entity
/*!
*  Class to handle viewport entity
*  @author Rallaz
*/
class DRW_Viewport : public DRW_Point {
    SETENTFRIENDS
    friend class dxfCompound::Decoder;
public:
    DRW_Viewport() {
        eType = DRW::VIEWPORT;
        vpstatus = 0;
        pswidth = 205;
        psheight = 156;
        centerPX = 128.5;
        centerPY = 97.5;
        viewDir = DRW_Coord{0.0, 0.0, 1.0};
        viewHeight = 1.0;
        viewLength = 50.0;
        snapSpPX = snapSpPY = 10.0;
        gridSpX = gridSpY = 10.0;
        circleZoom = 100.0;
        useDefaultLighting = true;
        defaultLightingType = 1;
        ambientColor = 250;
        ucsXAxis = DRW_Coord{1.0, 0.0, 0.0};
        ucsYAxis = DRW_Coord{0.0, 1.0, 0.0};
        m_sunHandle = 0;
    }

protected:
    void resetDwgState();
    bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
    LIBDXFRW_NODISCARD bool validatePayloadFields() const;
    LIBDXFRW_NODISCARD bool validateDxf() const;
    virtual bool parseDwg(DRW::Version version, dwgBuffer *buf, std::uint32_t bs=0) override;
    LIBDXFRW_NODISCARD virtual bool encodeDwg(DRW::Version version, dwgBufferW *buf, std::uint32_t bs=0, dwgBufferW *strBuf=nullptr, dwgBufferW *handleBuf=nullptr) override;

public:
    double pswidth;           /*!< Width in paper space units, code 40 */
    double psheight;          /*!< Height in paper space units, code 41 */
    int vpstatus;             /*!< Viewport status, code 68 */
    int vpID = 0;             /*!< Viewport ID, code 69 */
    double centerPX;          /*!< view center point X, code 12 */
    double centerPY;          /*!< view center point Y, code 22 */
    double snapPX = 0.0;    /*!< Snap base point X, code 13 */
    double snapPY = 0.0;    /*!< Snap base point Y, code 23 */
    double snapSpPX = 0.0;    /*!< Snap spacing X, code 14 */
    double snapSpPY = 0.0;    /*!< Snap spacing Y, code 24 */
    // Modeled VIEWPORT DXF groups are handled by parseCode/writeViewport;
    // group 91 remains fail-closed pending wire-format evidence.
    DRW_Coord viewDir;        /*!< View direction vector, code 16, 26 & 36 */
    DRW_Coord viewTarget;     /*!< View target point, code 17, 27, 37 */
    double viewLength = 0.0;  /*!< Perspective lens length, code 42 */
    double frontClip = 0.0;   /*!< Front clip plane Z value, code 43 */
    double backClip = 0.0;    /*!< Back clip plane Z value, code 44 */
    double viewHeight = 0.0;  /*!< View height in model space units, code 45 */
    double snapAngle = 0.0;   /*!< Snap angle in degrees, DXF code 50 */
    double twistAngle = 0.0;  /*!< view twist angle in degrees, DXF code 51 */
    std::uint32_t m_sunHandle = 0;    /*!< R2007+ SUN reference, DXF code 361 */

    double gridSpX = 0.0;        /*!< Grid spacing X, code 15 */
    double gridSpY = 0.0;        /*!< Grid spacing Y, code 25 */
    double circleZoom = 0.0;     /*!< Circle zoom percent, code 72 */
    int majorGridLines = 0;      /*!< Major grid lines per minor, code 61 */
    int statusFlags = 0;         /*!< Status flags, code 90 */
    UTF8STRING styleSheet;       /*!< Style sheet, code 1 */
    int renderMode = 0;          /*!< Render mode, code 281 */
    bool ucsAtOrigin = false;    /*!< UCS at origin flag, code 74 */
    bool ucsPerViewport = false; /*!< UCS per viewport flag, code 71 */
    DRW_Coord ucsOrigin;         /*!< UCS origin, code 110, 120, 130 */
    DRW_Coord ucsXAxis;          /*!< UCS X axis, code 111, 121, 131 */
    DRW_Coord ucsYAxis;          /*!< UCS Y axis, code 112, 122, 132 */
    double ucsElevation = 0.0;   /*!< UCS elevation, code 146 */
    int ucsOrthographicType = 0; /*!< UCS orthographic type, code 79 */
    int shadePlotMode = 0;       /*!< Shade plot mode, code 170 */
    bool useDefaultLighting = false;  /*!< Use default lighting, code 292 */
    int defaultLightingType = 0; /*!< Default lighting type, code 282 */
    double brightness = 0.0;     /*!< Brightness, code 141 */
    double contrast = 0.0;       /*!< Contrast, code 142 */
    std::uint32_t ambientColor = 250; /*!< Ambient CMC color, DWG/DXF code 63 */
    int ambientColorRgb = -1;    /*!< Ambient color RGB, code 421 */
    std::uint8_t ambientColorMethod = 0; /*!< Legacy compatibility field; not DXF code 431 */
    UTF8STRING ambientColorName; /*!< Ambient color-book name, DXF code 431 */

    std::uint32_t vpHeaderHandle = 0;   /*!< Legacy DWG viewport-header handle; not DXF 331 */
    std::uint32_t clipBoundaryHandle = 0; /*!< Clip boundary handle, code 340 */
    std::uint32_t namedUcsHandle = 0;   /*!< Named UCS handle, code 345 */
    std::uint32_t baseUcsHandle = 0;    /*!< Base UCS handle, code 346 */
    std::uint32_t backgroundHandle = 0; /*!< Background handle, DXF code 332 */
    std::uint32_t visualStyleHandle = 0; /*!< Visual style handle, code 348 */
    std::uint32_t shadePlotHandle = 0;  /*!< Shade plot handle, code 333 */

    std::vector<std::uint32_t> frozenLayerHandles; /*!< Frozen layer handles, repeated code 331 */

private:
    std::uint32_t frozenLyCount = 0;
    std::size_t m_dxfRetainedStyleSheetBytes{0u};
    std::size_t m_dxfRetainedAmbientColorNameBytes{0u};

public:
    // Appended R2007+ DWG ambient CMC provenance; the preceding member
    // offsets, including the private frozen-layer count, remain unchanged.
    std::uint8_t ambientColorDwgFlags = 0u;
    std::uint16_t ambientColorDwgIndex = 0u;
    bool ambientColorDwgMetadataPresent = false;

    // Autodesk's VIEWPORT DXF table defines groups 335, 343 and 344 as
    // soft-pointer references to VIEWPORT objects for layer overrides. Keep
    // the group code with the 64-bit source handle so output can remap each
    // occurrence without confusing these with Layer-owned XRECORD payloads.
    // Group 91 remains unmodeled because Autodesk's generic DXF type table
    // defines 90-99 as int32 while the VIEWPORT table calls 91 a soft pointer.
    struct LayerOverrideReference {
        int groupCode{0};
        std::uint64_t handle{0u};
        LayerOverrideReference() = default;
        LayerOverrideReference(int code, std::uint64_t value)
            : groupCode(code), handle(value) {}
    };
    std::vector<LayerOverrideReference> layerOverrideReferences;
};

//used  //DRW_Coord basePoint;      /*!<  base point, code 10, 20 & 30 */

//double thickness;         /*!< thickness, code 39 */
//DRW_Coord extPoint;       /*!<  Dir extrusion normal vector, code 210, 220 & 230 */
//enum DRW::ETYPE eType;     /*!< enum: entity type, code 0 */
//std::uint32_t handle;            /*!< entity identifier, code 5 */
//std::list<std::list<DRW_Variant> > appData; /*!< list of application data, code 102 */
//std::uint32_t parentHandle;      /*!< Soft-pointer ID/handle to owner BLOCK_RECORD object, code 330 */
//DRW::Space space;          /*!< space indicator, code 67*/
//UTF8STRING layer;          /*!< layer name, code 8 */
//UTF8STRING lineType;       /*!< line type, code 6 */
//std::uint32_t material;          /*!< hard pointer id to material object, code 347 */
//int color;                 /*!< entity color, code 62 */
//enum DRW_LW_Conv::lineWidth lWeight; /*!< entity lineweight, code 370 */
//double ltypeScale;         /*!< linetype scale, code 48 */
//bool visible;              /*!< entity visibility, code 60 */
//int numProxyGraph;         /*!< Number of bytes in proxy graphics, code 92 */
//std::string proxyGraphics; /*!< proxy graphics bytes, code 310 */
//int color24;               /*!< 24-bit color, code 420 */
//std::string colorName;     /*!< color name, code 430 */
//int transparency;          /*!< transparency, code 440 */
//int plotStyle;             /*!< hard pointer id to plot style object, code 390 */
//DRW::ShadowMode shadow;    /*!< shadow mode, code 284 */
//bool haveExtrusion;        /*!< set to true if the entity have extrusion*/

#endif

// EOF

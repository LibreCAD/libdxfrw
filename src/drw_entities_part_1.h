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
// Public declaration fragment for drw_entities.h; include that umbrella.
// Direct inclusion routes through the complete public header.
#if !defined(LIBDXFRW_DRW_ENTITIES_ASSEMBLING)
#include "drw_entities.h"
#else
#ifndef LIBDXFRW_DRW_ENTITIES_PART_1_H
#define LIBDXFRW_DRW_ENTITIES_PART_1_H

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


#endif // LIBDXFRW_DRW_ENTITIES_PART_1_H
#endif

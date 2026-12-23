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
#ifndef LIBDXFRW_DRW_ENTITIES_PART_3_H
#define LIBDXFRW_DRW_ENTITIES_PART_3_H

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
        m_dwgDimensionLinksDecoded = d.m_dwgDimensionLinksDecoded;
        dimStyleH = d.dimStyleH;
        blockH = d.blockH;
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
    template <typename WriteFields>
    bool encodeDwgDimension(DRW::Version version, dwgBufferW* buf, dwgBufferW* strBuf,
                            dwgBufferW* handleBuf, std::int16_t objectType,
                            WriteFields&& writeFields);

public:
    DRW_Coord getDefPoint() const {return defPoint;}      /*!< Definition point, code 10, 20 & 30 */
    void setDefPoint(const DRW_Coord p) {defPoint =p;}
    DRW_Coord getTextPoint() const {return textPoint;}    /*!< Middle point of text, code 11, 21 & 31 */
    void setTextPoint(const DRW_Coord p) {textPoint =p;}
    // Original DWG links remain available independently of resolved names.
    LIBDXFRW_NODISCARD const dwgHandle& dwgDimensionStyleHandle() const noexcept {
        return dimStyleH;
    }
    LIBDXFRW_NODISCARD const dwgHandle& dwgDimensionBlockHandle() const noexcept {
        return blockH;
    }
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
    bool m_dwgDimensionLinksDecoded{false};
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


#endif // LIBDXFRW_DRW_ENTITIES_PART_3_H
#endif

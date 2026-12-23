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
#ifndef LIBDXFRW_DRW_ENTITIES_PART_2_H
#define LIBDXFRW_DRW_ENTITIES_PART_2_H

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

    bool releaseDxfCellTextOwners(std::vector<DRW_TableCell>& cells, std::size_t firstCell);
    bool clearDxfPartialCells();
    bool ensureDxfGrid();
    bool allDxfCellsStarted() const noexcept;
    DRW_TableCell* currentDxfCell();
    void markDxfIncomplete();
    void syncDxfMergedRange();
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
        // MTEXT uses group 72 for drawing direction, whose DXF default is 1.
        alignH = HCenter;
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

#endif // LIBDXFRW_DRW_ENTITIES_PART_2_H
#endif

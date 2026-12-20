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
// Public declaration fragment for drw_objects.h; include that umbrella.
// Direct inclusion routes through the complete public header.
#if !defined(LIBDXFRW_DRW_OBJECTS_ASSEMBLING)
#include "drw_objects.h"
#else
#ifndef LIBDXFRW_DRW_OBJECTS_PART_2_H
#define LIBDXFRW_DRW_OBJECTS_PART_2_H

class DRW_LType : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_LType() { reset(); }

  void reset() {
    tType = DRW::LTYPE;
    desc = "";
    size = 0;
    length = 0.0;
    alignment = 'A';
    pathIdx = 0;
    declaredSize = -1;
    synchronizedLengths.clear();
    hasSynchronizedLengths = false;
    m_dxfRetainedDescBytes = 0u;
    m_dxfRetainedSegmentTextBytes.clear();
    path.clear();
    segments.clear();
    shapeHandles.clear();
    xrefBlockHandle = dwgHandle{};
    DRW_TableEntry::reset();
  }

public:
  void updateValues(const UTF8STRING &lTypeName,
                    const UTF8STRING &ltDescription, int ltSize,
                    double ltLength, const std::vector<double> &ltPath) {
    reset();
    name = lTypeName;
    desc = ltDescription;
    size = ltSize;
    length = ltLength;
    path.clear();
    for (auto it : ltPath) {
      path.push_back(it);
    }
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validateDxf() const;
  LIBDXFRW_NODISCARD bool update();
  bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                          dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                          bool typedLegacyNulls) const;
  bool encodeDwgResolved(DRW::Version version, dwgBufferW *buf,
                         dwgBufferW *strBuf, dwgBufferW *hdlBuf) const;
  bool encodeDwgResolved(DRW::Version version, dwgBufferW *buf,
                         dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                         bool typedLegacyNulls) const;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
  UTF8STRING desc; /*!< descriptive string, code 3 */
  //    int align;               /*!< align code, always 65 ('A') code 72 */
  int size;      /*!< element number, code 73 */
  double length; /*!< total length of pattern, code 40 */
  int alignment; /*!< alignment code, code 72 (normally 'A') */
  std::vector<double>
      path; /*!< trace, point or space length sequence, code 49 */
  std::vector<DRW_LTypeSegment> segments; /*!< complex segment payload */
  std::vector<std::uint32_t>
      shapeHandles;          /*!< DWG shapefile handles, one per dash */
  // Read-only counts let adapters account for parser-owned vectors that are
  // intentionally kept private, without exposing or mutating their contents.
  // Narrow source/live admission for parsed DXF LTYPE records whose admitted
  // grammar specifies no dash elements. This does not qualify other patterns.
  LIBDXFRW_NODISCARD bool sameSelectedDxfEmptyPatternState(const DRW_LType& other) const noexcept {
    const auto selected=[](const DRW_LType& v) noexcept {
      return v.size==0 && v.pathIdx==0 && v.declaredSize==0 && v.hasSynchronizedLengths
          && v.synchronizedLengths.empty() && v.m_dxfRetainedSegmentTextBytes.empty()
          && v.path.empty() && v.segments.empty() && v.shapeHandles.empty();
    };
    return selected(*this) && selected(other)
        && m_dxfRetainedDescBytes==other.m_dxfRetainedDescBytes;
  }
  LIBDXFRW_NODISCARD std::size_t synchronizedLengthCount() const noexcept {
    return synchronizedLengths.size();
  }
  LIBDXFRW_NODISCARD std::size_t retainedSegmentTextCount() const noexcept {
    return m_dxfRetainedSegmentTextBytes.size();
  }
  dwgHandle xrefBlockHandle; /*!< external-reference block handle in the common
                                stream */
private:
  int pathIdx;
  int declaredSize;
  std::vector<double> synchronizedLengths;
  bool hasSynchronizedLengths {false};
  // Per-field charges pair with the base table-entry lease. They track only
  // strings admitted by DXF parsing, not caller mutations or DWG reads.
  std::size_t m_dxfRetainedDescBytes {0u};
  std::vector<std::size_t> m_dxfRetainedSegmentTextBytes;
};

//! Class to handle layer entries
/*!
 *  Class to handle layer symbol table entries
 *  @author Rallaz
 */
class DRW_Layer : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_Layer() { reset(); }

  void reset() {
    tType = DRW::LAYER;
    lineType = "CONTINUOUS";
    color = 7;                           // default BYLAYER (256)
    plotF = true;                        // default TRUE (plot yes)
    lWeight = DRW_LW_Conv::widthDefault; // default BYDEFAULT (dxf -3, dwg 31)
    color24 = -1;                        // default -1 not set
    colorName.clear();
    m_colorDwgMethod = 0;
    m_hasDwgColorCmcMetadata = false;
    m_colorDwgFlags = 0u;
    m_colorDwgRawIndex = 0u;
    m_colorDwgName.clear();
    m_colorDwgBookName.clear();
    m_dxfRetainedColorNameBytes = 0u;
    m_dxfRetainedLineTypeBytes = 0u;
    m_dxfRetainedPlotStyleHandleBytes = 0u;
    m_dxfRetainedMaterialHandleBytes = 0u;
    m_dwgHandleFieldSpans.clear();
    handlePlotS.clear();
    handleMaterialS.clear();
    xrefBlockHandle = dwgHandle{};
    plotStyleHandle = dwgHandle{};
    materialHandle = dwgHandle{};
    unknownHandle = dwgHandle{};
    lTypeH = dwgHandle{};
    hasInvalidDxfLineweight = false;
    rawInvalidDxfLineweight = 0;
    m_dwgNameSource.reset();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validateDxf() const;

public:
  LIBDXFRW_NODISCARD bool hasDwgNameSource() const noexcept { return m_dwgNameSource != nullptr; }
  // Ownership identity, unlike content equality below. Read-only access does
  // not install evidence or certify the entire record or its containing file.
  LIBDXFRW_NODISCARD std::shared_ptr<const DRW_DwgTableNameSource> dwgNameSource() const noexcept {
    return m_dwgNameSource;
  }
  LIBDXFRW_NODISCARD bool hasUnchangedDwgSourceName() const noexcept {
    return m_dwgNameSource && m_dwgNameSource->matches(handle, name);
  }
  LIBDXFRW_NODISCARD bool hasBoundDwgNameProfile(DRW::Version version, const std::string& page) const noexcept {
    return m_dwgNameSource && m_dwgNameSource->bound(version, page);
  }
  LIBDXFRW_NODISCARD std::uint32_t dwgNameDecodeIssues() const noexcept {
    return m_dwgNameSource ? m_dwgNameSource->decodeIssues() : 0u;
  }
  LIBDXFRW_NODISCARD std::size_t dwgNameSourceRetainedBytes() const noexcept {
    return m_dwgNameSource ? m_dwgNameSource->retainedBytes() : 0u;
  }
  LIBDXFRW_NODISCARD bool sameDwgNameSource(const DRW_Layer& other) const noexcept {
    return m_dwgNameSource && other.m_dwgNameSource
        ? m_dwgNameSource->equal(*other.m_dwgNameSource)
        : m_dwgNameSource == other.m_dwgNameSource;
  }
  //! Exact DWG handle-stream spans for this table entry's body references.
  //! This records source framing only; target resolution remains consumer work.
  LIBDXFRW_NODISCARD const std::vector<DRW_DwgSubrecordRange>&
  dwgHandleFieldSpans() const noexcept { return m_dwgHandleFieldSpans; }
  //! True when a DXF LAYER group 370 held a value outside its defined range.
  LIBDXFRW_NODISCARD bool hasInvalidDxfLineweightValue() const noexcept {
    return hasInvalidDxfLineweight;
  }
  //! Original group 370 value when hasInvalidDxfLineweightValue() is true.
  LIBDXFRW_NODISCARD int invalidDxfLineweightValue() const noexcept {
    return rawInvalidDxfLineweight;
  }
  //! Raw source DWG CMC method byte; zero means authored/DXF-origin state.
  LIBDXFRW_NODISCARD std::uint8_t colorDwgMethod() const noexcept {
    return m_colorDwgMethod;
  }
  //! True when this LAYER was parsed from an R2004+ DWG CMC value.
  LIBDXFRW_NODISCARD bool hasDwgColorCmcMetadata() const noexcept {
    return m_hasDwgColorCmcMetadata;
  }
  //! Raw R2004+ CMC color-name flags byte (ODA §2.11: bits 0 and 1).
  LIBDXFRW_NODISCARD std::uint8_t colorDwgFlags() const noexcept {
    return m_colorDwgFlags;
  }
  //! Raw leading CMC BS value; reserved and required to be zero in R2004+.
  LIBDXFRW_NODISCARD std::uint16_t colorDwgRawIndex() const noexcept {
    return m_colorDwgRawIndex;
  }
  //! Separate DWG CMC color name, before the public BOOK$ENTRY projection.
  LIBDXFRW_NODISCARD const UTF8STRING& colorDwgName() const noexcept {
    return m_colorDwgName;
  }
  //! Separate DWG CMC color-book name, before the public BOOK$ENTRY projection.
  LIBDXFRW_NODISCARD const UTF8STRING& colorDwgBookName() const noexcept {
    return m_colorDwgBookName;
  }
  //! Explicitly replace a malformed source lineweight with a legal LAYER value.
  bool repairDxfLineweight(DRW_LW_Conv::lineWidth value) noexcept {
    const int lineWeight = static_cast<int>(value);
    const bool valid = (lineWeight >= static_cast<int>(DRW_LW_Conv::width00)
                        && lineWeight <= static_cast<int>(DRW_LW_Conv::width23))
        || value == DRW_LW_Conv::widthDefault;
    if (!valid)
      return false;
    lWeight = value;
    hasInvalidDxfLineweight = false;
    rawInvalidDxfLineweight = 0;
    return true;
  }
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
  /// Resolve the optional DXF group-347 material pointer without consuming it.
  /// Empty text/native zero is absent; text "0" is explicitly null. Nonzero
  /// native aliases must agree, and all supplied handles must fit 32 bits.
  /// This validates representation only; the exporter owns graph closure.
  bool getDxfMaterialHandle(std::uint32_t &handle, bool &present) const noexcept;
  /// Resolve the optional DXF group-390 PlotStyleName pointer without
  /// consuming it. Empty text/native zero is absent; text "0" is explicitly
  /// null. Nonzero native aliases must agree and fit 32 bits. The exporter
  /// owns target resolution and graph closure.
  bool getDxfPlotStyleHandle(std::uint32_t &handle,
                             bool &present) const noexcept;
  UTF8STRING lineType;  /*!< line type, code 6 */
  int color;            /*!< layer color, code 62 */
  int color24;          /*!< 24-bit color, code 420 */
  UTF8STRING colorName; /*!< color book name, code 430 ("BOOK$ENTRY") */
  bool plotF;           /*!< Plot flag, code 290 */
  enum DRW_LW_Conv::lineWidth lWeight; /*!< layer lineweight, code 370 */
  std::string handlePlotS; /*!< Hard-pointer ID/handle of plotstyle, code 390 */
  std::string handleMaterialS; /*!< Optional material hard pointer, DXF code 347 */
  dwgHandle lTypeH;
  dwgHandle xrefBlockHandle; /*!< external-reference block handle in DWG */
  dwgHandle plotStyleHandle; /*!< plot-style hard pointer in DWG */
  dwgHandle materialHandle;  /*!< material hard pointer in DWG */
  dwgHandle unknownHandle;   /*!< AC1027 trailing hard pointer in DWG */

private:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                        bool typedWriterNulls) const;
  std::shared_ptr<const DRW_DwgTableNameSource> m_dwgNameSource;
  bool hasInvalidDxfLineweight {false};
  int rawInvalidDxfLineweight {0};
  std::uint8_t m_colorDwgMethod {0};
  bool m_hasDwgColorCmcMetadata {false};
  std::uint8_t m_colorDwgFlags {0u};
  std::uint16_t m_colorDwgRawIndex {0u};
  UTF8STRING m_colorDwgName;
  UTF8STRING m_colorDwgBookName;
  std::size_t m_dxfRetainedColorNameBytes {0u};
  std::size_t m_dxfRetainedLineTypeBytes {0u};
  std::size_t m_dxfRetainedPlotStyleHandleBytes {0u};
  std::size_t m_dxfRetainedMaterialHandleBytes {0u};
  // Appended to preserve prior member offsets. Consumers must rebuild after
  // this public structure grows; these spans retain the parsed body handle tail.
  std::vector<DRW_DwgSubrecordRange> m_dwgHandleFieldSpans;
};

//! Class to handle block record entries
/*!
 *  Class to handle block record table entries
 *  @author Rallaz
 */
class DRW_Block_Record : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class DRW::internal::DxfBlockRecordDecoder;
  friend class DRW_DwgBlockRecordWireAccess;
  friend class DRW_DwgBlockRecordTestAccess;
public:
  DRW_Block_Record() { reset(); }
  void reset() {
    tType = DRW::BLOCK_RECORD;
    flags = 0;
    xrefUnloaded = false;
    insUnits = 0;
    basePoint = DRW_Coord(0.0, 0.0, 0.0);
    xrefIndex = -1;
    xrefPath.clear();
    description.clear();
    previewData.clear();
    canExplode = true;
    blockScaling = 0;
    layoutHandle = 0;
    xrefBlockHandle = dwgHandle{};
    insertCount = 0;
    insertHandles.clear();
    m_dwgHandleFieldSpans.clear();
    firstEH = lastEH = DRW::NoHandle;
    block = endBlock = 0;
    entMap.clear();
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  // Note:    int DRW_TableEntry::flags; contains code 70 of block
  bool xrefUnloaded {false}; /*!< DWG loaded bit / DXF BLOCK group 71; separate
                                from BLOCK group-70 resolved/dependency bits */
  int insUnits;        /*!< block insertion units, code 70 of block_record*/
  DRW_Coord basePoint; /*!<  block insertion base point dwg only */
  std::int32_t xrefIndex = -1; /*!< DWG XREF table index; -1 when absent */
  UTF8STRING xrefPath; /*!< Xref path name for XREF block_records (DWG: parsed
                          from BLOCK_HEADER, DXF: code 1) */
  UTF8STRING description; /*!< block description (DXF 4); DWG read */
  std::vector<std::uint8_t>
      previewData; /*!< bitmap preview bytes (DXF 310; DWG preview data) */
  bool canExplode =
      true; /*!< whether the block can be exploded (DXF 280); R2007+ DWG */
  std::uint8_t blockScaling =
      0; /*!< block scaling flag (DXF 281); R2007+ DWG */
  std::uint32_t layoutHandle =
      0; /*!< hard pointer to associated LAYOUT (DXF 340); DWG read */
  dwgHandle xrefBlockHandle; /*!< external-reference block handle (DWG common
                                table stream) */
  std::uint32_t insertCount = 0; /*!< number of DWG INSERT reference slots */
  std::vector<std::uint32_t>
      insertHandles; /*!< non-null DWG INSERT references */
  //! Exact ordered DWG handle-stream spans for BLOCK_HEADER body references.
  //! Common table-record owner/reactor/xdictionary references are parsed by
  //! DRW_TableEntry and are not included here.
  LIBDXFRW_NODISCARD const std::vector<DRW_DwgSubrecordRange>&
  dwgHandleFieldSpans() const noexcept { return m_dwgHandleFieldSpans; }
  // Adapter retention accounting needs only the private entity-map size; keep
  // the mapping itself encapsulated because it is parser/writer bookkeeping.
  LIBDXFRW_NODISCARD std::size_t entityMapCount() const noexcept {
    return entMap.size();
  }
  // Compare a caller-assembled membership sequence without exposing the
  // parser/writer-owned handle map itself.
  LIBDXFRW_NODISCARD bool matchesEntityMap(
      const std::vector<std::uint32_t> &handles) const noexcept {
    return entMap == handles;
  }
  //! Compare the retained R2004+ block delimiters and ordered membership with
  //! a complete reachability receipt. This does not validate frame locations,
  //! wire roles, graph closure, or the provenance of the supplied receipt.
  LIBDXFRW_NODISCARD bool matchesDwgBlockReachability(
      const DRW_DwgBlockReachability &reach) const noexcept {
    if (!reach.m_complete || reach.m_version < DRW::AC1018 ||
        reach.m_version > DRW::AC1032 || handle == DRW::NoHandle ||
        block == DRW::NoHandle || endBlock == DRW::NoHandle ||
        reach.m_blockRecord.m_handle != handle ||
        reach.m_block.m_handle != block || reach.m_endBlock.m_handle != endBlock ||
        reach.m_entities.size() != entMap.size()) return false;
    for (std::size_t i = 0; i < entMap.size(); ++i)
      if (entMap[i] == DRW::NoHandle || reach.m_entities[i].m_handle != entMap[i]) return false;
    return true;
  }
protected:
  // dwg parser
private:
  std::uint32_t block;    // handle for block entity
  std::uint32_t endBlock; // handle for end block entity
  std::uint32_t firstEH;  // handle of first entity, only in pre-2004
  std::uint32_t lastEH;   // handle of last entity, only in pre-2004
  std::vector<std::uint32_t> entMap;
  std::vector<DRW_DwgSubrecordRange> m_dwgHandleFieldSpans;
};

//! Class to handle text style entries
/*!
 *  Class to handle text style symbol table entries
 *  @author Rallaz
 */
class DRW_Textstyle : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_Textstyle() { reset(); }

  void reset() {
    tType = DRW::STYLE;
    height = oblique = 0.0;
    width = lastHeight = 1.0;
    font = "txt";
    genFlag = 0; // 2= X mirror, 4= Y mirror
    fontFamily = 0;
    bigFont.clear();
    m_dxfRetainedTextBytes.fill(0u);
    xrefBlockHandle = dwgHandle{};
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validateDxf() const;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
  double height;      /*!< Fixed text height (0 not set), code 40 */
  double width;       /*!< Width factor, code 41 */
  double oblique;     /*!< Oblique angle in degrees, code 50 (DWG radians converted at the boundary) */
  int genFlag;        /*!< Text generation flags, code 71 */
  double lastHeight;  /*!< Last height used, code 42 */
  UTF8STRING font;    /*!< primary font file name, code 3 */
  UTF8STRING bigFont; /*!< bigfont file name or blank if none, code 4 */
  int fontFamily;     /*!< ttf font family, italic and bold flags, code 1071 */
  dwgHandle xrefBlockHandle; /*!< external-reference block handle in the common
                                stream */

private:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                        bool typedLegacyNulls) const;
  // Parsed DXF font names retained on the shared table-entry text lease.
  // Caller mutations and DWG string storage are outside this accounting.
  std::array<std::size_t, 2> m_dxfRetainedTextBytes{};
};

//! Class to handle vport entries
/*!
 *  Class to handle vport symbol table entries
 *  @author Rallaz
 */
class DRW_Vport : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint32_t kDwgControlHandle = 0x08;
  static constexpr std::uint32_t kDwgActiveHandle = 0x16;

  DRW_Vport() { reset(); }

  void reset() {
    m_dxfAmbientColorNameBytes = 0u;
    tType = DRW::VPORT;
    UpperRight.x = UpperRight.y = 1.0;
    snapSpacing.x = snapSpacing.y = 10.0;
    gridSpacing = snapSpacing;
    center.x = 0.651828;
    center.y = -0.16;
    viewDir.z = 1;
    height = 5.13732;
    ratio = 2.4426877;
    lensHeight = 50;
    frontClip = backClip = snapAngle = twistAngle = 0.0;
    viewMode = snap = grid = snapStyle = snapIsopair = 0;
    fastZoom = 1;
    circleZoom = 100;
    renderMode = 0;
    useDefaultLighting = true;
    defaultLightingType = 1;
    brightness = 0.0;
    contrast = 0.0;
    ambientColor = 250;
    ambientColorRgb = -1;
    ambientColorName.clear();
    m_ambientColorCmc = {};
    ucsIcon = 3;
    gridBehavior = 7;
    gridMajorLines = 5;
    shadePlotMode = 0;
    hasDxfShadePlotMode = false;
    shadePlotHandle = 0;
    hasDxfShadePlotHandle = false;
    visualStyleHandle = 0;
    m_sunHandle = 0;
    backgroundHandle = 0;
    namedUcsHandle = 0;
    baseUcsHandle = 0;
    ucsOrigin = DRW_Coord(0.0, 0.0, 0.0);
    ucsXAxis = DRW_Coord(1.0, 0.0, 0.0);
    ucsYAxis = DRW_Coord(0.0, 1.0, 0.0);
    ucsElevation = 0.0;
    ucsOrthoType = 0;
    ucsPerVP = false;
    m_dwgHandleFieldSpans.clear();
    xrefBlockHandle = dwgHandle{};
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validateDxf() const;
  LIBDXFRW_NODISCARD bool validateDxf(DRW::Version version) const;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
  LIBDXFRW_NODISCARD const DRW_DwgCmcColorMetadata&
  ambientColorDwgCmc() const noexcept { return m_ambientColorCmc; }
  //! Exact DWG handle-stream spans for the common and versioned VPORT refs.
  LIBDXFRW_NODISCARD const std::vector<DRW_DwgSubrecordRange>&
  dwgHandleFieldSpans() const noexcept { return m_dwgHandleFieldSpans; }
  DRW_Coord lowerLeft;   /*!< Lower left corner, code 10 & 20 */
  DRW_Coord UpperRight;  /*!< Upper right corner, code 11 & 21 */
  DRW_Coord center;      /*!< center point in WCS, code 12 & 22 */
  DRW_Coord snapBase;    /*!< snap base point in DCS, code 13 & 23 */
  DRW_Coord snapSpacing; /*!< snap Spacing, code 14 & 24 */
  DRW_Coord gridSpacing; /*!< grid Spacing, code 15 & 25 */
  DRW_Coord viewDir; /*!< view direction from target point, code 16, 26 & 36 */
  DRW_Coord viewTarget;    /*!< view target point, code 17, 27 & 37 */
  double height;           /*!< view height, code 40 */
  double ratio;            /*!< viewport aspect ratio, code 41 */
  double lensHeight;       /*!< lens height, code 42 */
  double frontClip;        /*!< front clipping plane, code 43 */
  double backClip;         /*!< back clipping plane, code 44 */
  double snapAngle;        /*!< snap rotation angle in degrees, DXF code 50 */
  double twistAngle;       /*!< view twist angle in degrees, DXF code 51 */
  int viewMode;            /*!< view mode, code 71 */
  int circleZoom;          /*!< circle zoom percent, code 72 */
  int fastZoom;            /*!< fast zoom setting, code 73 */
  int ucsIcon;             /*!< UCSICON setting, code 74 */
  int snap;                /*!< snap on/off, code 75 */
  int grid;                /*!< grid on/off, code 76 */
  int snapStyle;           /*!< snap style, code 77 */
  int snapIsopair;         /*!< snap isopair, code 78 */
  int gridBehavior;        /*!< grid behavior, code 60, undocummented */
  unsigned int renderMode; /*!< render mode, code 281 (R2000+) */
  bool useDefaultLighting; /*!< default lighting flag, code 292 (R2007+) */
  std::uint8_t
      defaultLightingType; /*!< default lighting type, code 282 (R2007+) */
  double brightness;       /*!< viewport brightness, code 141 (R2007+) */
  double contrast;         /*!< viewport contrast, code 142 (R2007+) */
  std::uint32_t
      ambientColor;         /*!< ambient CMC indexed color, code 63 (R2007+) */
  int ambientColorRgb = -1; /*!< ambient CMC truecolor, code 421 (R2007+) */
  UTF8STRING
      ambientColorName; /*!< ambient color-book name, code 431 (R2007+) */
  int gridMajorLines;   /*!< major grid line interval, code 61 (R2007+) */
  /** code 60, bit coded possible value are
   * bit 1 (1) show out of limits
   * bit 2 (2) adaptive grid
   * bit 3 (4) allow subdivision
   * bit 4 (8) follow dynamic SCP
   **/
  /** VPORT shade-plot fields retained from DXF. Modes 0-3 with a null target
   * are writable; modern modes and non-null targets remain fail-closed until
   * their VPORT-specific target graph is qualified. */
  int shadePlotMode = 0;       /*!< DXF group 170 */
  bool hasDxfShadePlotMode = false;
  std::uint32_t shadePlotHandle = 0; /*!< DXF group 333 soft pointer */
  bool hasDxfShadePlotHandle = false;
  std::uint32_t visualStyleHandle =
      0;                         /*!< DXF group 348 / R2007+ DWG visual style */
  std::uint32_t m_sunHandle = 0; /*!< R2007+ SUN hard-owner ref (DWG-only) */
  std::uint32_t backgroundHandle = 0; /*!< R2007+ background ref, DXF code 332 */
  std::uint32_t namedUcsHandle = 0;   /*!< R2000+ named UCS ref (DWG-only) */
  std::uint32_t baseUcsHandle = 0;    /*!< R2000+ base UCS ref (DWG-only) */
  dwgHandle xrefBlockHandle; /*!< external-reference block ref (DWG-only) */
  DRW_Coord ucsOrigin;       /*!< R2000+ per-viewport UCS origin (DWG-only) */
  DRW_Coord ucsXAxis;        /*!< R2000+ per-viewport UCS X axis (DWG-only) */
  DRW_Coord ucsYAxis;        /*!< R2000+ per-viewport UCS Y axis (DWG-only) */
  double ucsElevation =
      0.0;               /*!< R2000+ per-viewport UCS elevation (DWG-only) */
  int ucsOrthoType = 0;  /*!< R2000+ UCS orthographic view type (DWG-only) */
  bool ucsPerVP = false; /*!< R2000+ UCS-per-viewport flag (DWG-only) */

private:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                        bool typedNullReferences) const;
  DRW_DwgCmcColorMetadata m_ambientColorCmc;
  std::size_t m_dxfAmbientColorNameBytes {0u};
  std::vector<DRW_DwgSubrecordRange> m_dwgHandleFieldSpans;
};

//! Class to handle fixed type 71 VPORT_ENTITY_HEADER records.
class DRW_ViewportEntityHeader : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgType = 71;
  static constexpr std::uint16_t kDwgControlType = 70;
  static constexpr std::uint32_t kDwgControlHandle = 0x0B;

  DRW_ViewportEntityHeader() { reset(); }

  void reset() {
    tType = DRW::VPORT_ENTITY_HEADER;
    isOn = false;
    xrefBlockHandle = 0;
    viewportEntityHandle = 0;
    previousViewportEntityHeaderHandle = 0;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
  bool isOn = false; /*!< viewport entity header enabled flag, DXF bit 1 */
  std::uint32_t xrefBlockHandle = 0; /*!< external-reference block handle */
  std::uint32_t viewportEntityHandle = 0; /*!< associated viewport entity */
  std::uint32_t previousViewportEntityHeaderHandle = 0;
};

//! Class to handle the modern AcDbVxControl object (DWG type 1327).
class DRW_VxControl : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 1327;

  DRW_VxControl() { reset(); }

  void reset() {
    tType = DRW::VXCONTROL;
    classVersion = 0;
    flags = 0;
    recordHandles.clear();
    m_rawData.clear();
    m_rawDataBitSize = 0;
    m_rawDataValid = false;
    m_rawDataVersion = DRW::UNKNOWNV;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
  //! Preserve an opaque AC1021+ body tail for same-version replay.
  LIBDXFRW_NODISCARD bool setDwgRawData(std::vector<std::uint8_t> bytes,
                                   std::uint32_t bitSize,
                                   DRW::Version version) {
    if (version <= DRW::AC1018 || version == DRW::UNKNOWNV ||
        bytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u ||
        bitSize > bytes.size() * 8u)
      return false;
    m_rawData = std::move(bytes);
    m_rawDataBitSize = bitSize;
    m_rawDataValid = true;
    m_rawDataVersion = version;
    return true;
  }
  LIBDXFRW_NODISCARD const std::vector<std::uint8_t> &dwgRawData() const noexcept {
    return m_rawData;
  }
  LIBDXFRW_NODISCARD std::uint32_t dwgRawDataBitSize() const noexcept {
    return m_rawDataBitSize;
  }
  LIBDXFRW_NODISCARD bool hasDwgRawData() const noexcept { return m_rawDataValid; }
  LIBDXFRW_NODISCARD DRW::Version dwgRawDataVersion() const noexcept {
    return m_rawDataVersion;
  }
  std::uint32_t classVersion = 0;
  std::uint32_t flags = 0;
  std::vector<std::uint32_t> recordHandles;

private:
  std::vector<std::uint8_t> m_rawData;
  std::uint32_t m_rawDataBitSize = 0;
  bool m_rawDataValid = false;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
};

//! Class to handle the modern AcDbVxTableRecord object (DWG type 1328).
class DRW_VxTableRecord : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 1328;

  DRW_VxTableRecord() { reset(); }

  void reset() {
    tType = DRW::VXTABLERECORD;
    classVersion = 0;
    flags = 0;
    m_rawData.clear();
    m_rawDataBitSize = 0;
    m_rawDataValid = false;
    m_rawDataVersion = DRW::UNKNOWNV;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
  //! Preserve an opaque AC1021+ body tail for same-version replay.
  LIBDXFRW_NODISCARD bool setDwgRawData(std::vector<std::uint8_t> bytes,
                                   std::uint32_t bitSize,
                                   DRW::Version version) {
    if (version <= DRW::AC1018 || version == DRW::UNKNOWNV ||
        bytes.size() > (std::numeric_limits<std::uint32_t>::max)() / 8u ||
        bitSize > bytes.size() * 8u)
      return false;
    m_rawData = std::move(bytes);
    m_rawDataBitSize = bitSize;
    m_rawDataValid = true;
    m_rawDataVersion = version;
    return true;
  }
  LIBDXFRW_NODISCARD const std::vector<std::uint8_t> &dwgRawData() const noexcept {
    return m_rawData;
  }
  LIBDXFRW_NODISCARD std::uint32_t dwgRawDataBitSize() const noexcept {
    return m_rawDataBitSize;
  }
  LIBDXFRW_NODISCARD bool hasDwgRawData() const noexcept { return m_rawDataValid; }
  LIBDXFRW_NODISCARD DRW::Version dwgRawDataVersion() const noexcept {
    return m_rawDataVersion;
  }
  std::uint32_t classVersion = 0;
  std::uint32_t flags = 0;

private:
  std::vector<std::uint8_t> m_rawData;
  std::uint32_t m_rawDataBitSize = 0;
  bool m_rawDataValid = false;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
};

//! Class to handle AcDbTvDeviceProperties (DWG type 1326).
class DRW_TvDeviceProperties : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 1326;

  DRW_TvDeviceProperties() { reset(); }

  void reset() {
    tType = DRW::TVDEVICEPROPERTIES;
    flags = 0;
    maxRegenThreads = 0;
    useLutPalette = 0;
    alternateHighlight = 0;
    alternateHighlightColor = 0;
    geometryShaderUsage = 0;
    blendingMode = 0;
    antialiasingLevel = 0.0;
    valueBd2 = 0.0;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
  std::int32_t flags = 0;
  std::int32_t maxRegenThreads = 0;
  std::int32_t useLutPalette = 0;
  std::uint64_t alternateHighlight = 0;
  std::uint64_t alternateHighlightColor = 0;
  std::uint64_t geometryShaderUsage = 0;
  std::int32_t blendingMode = 0;
  double antialiasingLevel = 0.0;
  double valueBd2 = 0.0;
};

//! Class to handle CSAC document options (DWG type 1293).
class DRW_CsacDocumentOptions : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 1293;

  DRW_CsacDocumentOptions() { reset(); }

  void reset() {
    tType = DRW::CSACDOCUMENTOPTIONS;
    classVersion = 0;
    flags = 0;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  std::uint32_t classVersion = 0;
  std::uint32_t flags = 0;
};

//! Class to handle CONTEXTDATAMANAGER objects (DWG type 1145).
/*!
 * The manager owns the per-annotation-context sub-manager names and their
 * object handles. LibreCAD does not currently consume the annotation data,
 * so the DWG reader exposes the bounded metadata and the normal raw-object
 * callback remains the lossless replay path.
 */
struct DRW_ContextDataManagerEntry {
  UTF8STRING text;
  std::uint32_t itemHandle = 0;
};

struct DRW_ContextDataSubManager {
  std::uint32_t handle = 0;
  std::uint32_t entryCount = 0;
  std::vector<DRW_ContextDataManagerEntry> entries;
};

class DRW_ContextDataManager : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 1145;

  DRW_ContextDataManager() { reset(); }

  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::CONTEXTDATAMANAGER;
    objectContextHandle = 0;
    subManagerCount = 0;
    subManagers.clear();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  std::uint32_t objectContextHandle = 0;
  std::uint32_t subManagerCount = 0;
  std::vector<DRW_ContextDataSubManager> subManagers;
};

//! Class to handle imagedef entries
/*!
 *  Class to handle image definitions object entries
 *  @author Rallaz
 */
class DRW_ImageDef : public DRW_TableEntry { //
  SETOBJFRIENDS
public:
  static constexpr std::int32_t kMaxClassVersion = 10;

  DRW_ImageDef() { reset(); }

  void reset() {
    tType = DRW::IMAGEDEF;
    imgVersion = 0;
    name.clear();
    u = v = up = vp = 0.0;
    loaded = 0;
    resolution = 0;
    reactors.clear();
    m_dxfRetainedImageNameBytes = 0u;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  /// Inverse of parseDwg. Fixed DWG object type 102 (no CLASSES entry).
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  //    std::string handle;       /*!< entity identifier, code 5 */
  UTF8STRING name; /*!< File name of image, code 1 */
  int imgVersion;  /*!< class version, code 90, 0=R14 version */
  double u;        /*!< image size in pixels U value, code 10 */
  double v;        /*!< image size in pixels V value, code 20 */
  double up;       /*!< default size of one pixel U value, code 11 */
  double vp;      /*!< default pixel V size, documented DXF code 12; reader also accepts 21 */
  int loaded;     /*!< image is loaded flag, code 280, 0=unloaded, 1=loaded */
  int resolution; /*!< resolution units, code 281, 0=no, 2=centimeters, 5=inch
                   */

  std::map<std::string, std::string> reactors;

private:
  std::size_t m_dxfRetainedImageNameBytes{0u};
};

//! Class to handle plotsettings entries
/*!
 *  Class to handle plot settings object entries
 *  @author baranovskiykonstantin@gmail.com
 */
class DRW_PlotSettings : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_PlotSettings() { reset(); }

  void reset() {
    tType = DRW::PLOTSETTINGS;
    // Full plot field set (P4-01) — member names mirror DRW_Layout's plot
    // prefix so the read/encode code can be shared verbatim.
    pageSetupName.clear();
    printerConfig.clear();
    m_dxfRetainedTextBytes.fill(0u);
    plotLayoutFlags = 0;
    marginLeft = marginBottom = marginRight = marginTop = 0.0;
    paperWidth = paperHeight = 0.0;
    paperSize.clear();
    plotOriginX = plotOriginY = 0.0;
    paperUnits = 0;
    plotRotation = 0;
    plotType = 0;
    windowMinX = windowMinY = windowMaxX = windowMaxY = 0.0;
    plotViewName.clear();
    realWorldUnits = 1.0;
    drawingUnits = 1.0;
    currentStyleSheet.clear();
    scaleType = 0;
    scaleFactor = 1.0;
    paperImageOriginX = paperImageOriginY = 0.0;
    shadePlotMode = 0;
    shadePlotResLevel = 0;
    shadePlotCustomDPI = 0;
    plotViewHandle = dwgHandle{};
    shadePlotHandle = dwgHandle{};
    dwgEedAppIdReferences.clear();
    dwgEedLayerReferences.clear();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  // Full PlotSettings field set per ODA §20.4.84 (mirrors DRW_Layout's
  // embedded plot prefix; member names kept identical so P4-02's lifted
  // parse/encode is a verbatim copy of the Layout path).
  UTF8STRING pageSetupName; /*!< code 1, TV */
  UTF8STRING printerConfig; /*!< code 2, TV */
  int plotLayoutFlags;      /*!< code 70, BS */
  double marginLeft;        /*!< code 40, BD, millimeters */
  double marginBottom;      /*!< code 41, BD */
  double marginRight;       /*!< code 42, BD */
  double marginTop;         /*!< code 43, BD */
  double paperWidth;        /*!< code 44, BD */
  double paperHeight;       /*!< code 45, BD */
  UTF8STRING paperSize;     /*!< code 4, TV */
  double plotOriginX;       /*!< code 46, 2BD */
  double plotOriginY;       /*!< code 47, 2BD */
  int paperUnits;           /*!< code 72, BS */
  int plotRotation;         /*!< code 73, BS */
  int plotType;             /*!< code 74, BS */
  double windowMinX;        /*!< code 48, 2BD */
  double windowMinY;        /*!< code 49, 2BD */
  double windowMaxX;        /*!< code 140, 2BD */
  double windowMaxY;        /*!< code 141, 2BD */
  UTF8STRING plotViewName;  /*!< code 6, T (R13-R2000 only) */
  double realWorldUnits;    /*!< code 142, BD — numerator of print scale */
  double drawingUnits;      /*!< code 143, BD — denominator of print scale */
  UTF8STRING currentStyleSheet; /*!< code 7, TV */
  int scaleType;                /*!< code 75, BS — standard scale type */
  double scaleFactor;           /*!< code 147, BD */
  double paperImageOriginX;     /*!< code 148, 2BD */
  double paperImageOriginY;     /*!< code 149, 2BD */
  int shadePlotMode;            /*!< code 76, BS (R2004+) */
  int shadePlotResLevel;        /*!< code 77, BS (R2004+) */
  int shadePlotCustomDPI;       /*!< code 78, BS (R2004+) */
  dwgHandle plotViewHandle;     /*!< code 6, R2004+ handle stream */
  dwgHandle shadePlotHandle;    /*!< code 333, R2007+ handle stream */

  // Parser-only source roles for EED references. parseAttribs resolves the
  // public XDATA values to names before callbacks; retain the original
  // handles/indexes so a downstream output proof can bind those names to the
  // source APPID/LAYER rows instead of trusting the resolved strings alone.
  std::vector<PendingHandleRef> dwgEedAppIdReferences;
  std::vector<PendingHandleRef> dwgEedLayerReferences;

private:
  // Retained logical bytes for the five DXF text fields above; caller
  // mutations and DWG strings are outside this per-read accounting scope.
  std::array<std::size_t, 5> m_dxfRetainedTextBytes{};
};

//! Class to handle UCS entries
/*!
 *  Class to handle UCS symbol-table entries (named user coordinate systems).
 */
struct DRW_UCSOrthoPoint {
  int type{0};
  DRW_Coord point;
};

class DRW_UCS : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class dxfViewUcs::Decoder;
public:
  DRW_UCS() { reset(); }

  static constexpr std::uint32_t kMaxOrthographicOptions = 10000;

  void reset() {
    tType = DRW::UCS;
    origin.x = origin.y = origin.z = 0.0;
    xAxisDirection.x = xAxisDirection.y = xAxisDirection.z = 0.0;
    yAxisDirection.x = yAxisDirection.y = yAxisDirection.z = 0.0;
    orthoOrigin.x = orthoOrigin.y = orthoOrigin.z = 0.0;
    elevation = 0.0;
    orthoType = 0;
    orthographicOptions.clear();
    xrefBlockHandle = dwgHandle{};
    baseUcsHandle = dwgHandle{};
    namedUcsHandle = dwgHandle{};
    m_dwgHandleFieldSpans.clear();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validatePayloadFields(unsigned int flagMask) const;
  LIBDXFRW_NODISCARD bool validateDxf() const;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

  LIBDXFRW_NODISCARD bool encodeDwgForWriter(
      DRW::Version version, dwgBufferW *buf, dwgBufferW *strBuf,
      dwgBufferW *handleBuf, bool typedNullReferences) const;

public:
  //! Exact DWG handle-stream spans for common and R2000+ UCS refs.
  LIBDXFRW_NODISCARD const std::vector<DRW_DwgSubrecordRange>&
  dwgHandleFieldSpans() const noexcept { return m_dwgHandleFieldSpans; }
  DRW_Coord origin;         /*!< UCS origin, codes 10/20/30 */
  DRW_Coord xAxisDirection; /*!< UCS X-axis direction, codes 11/21/31 */
  DRW_Coord yAxisDirection; /*!< UCS Y-axis direction, codes 12/22/32 */
  DRW_Coord orthoOrigin;    /*!< Origin for orthographic UCS, codes 13/23/33 */
  double elevation;         /*!< Elevation, code 146 */
  int orthoType; /*!< Shared DWG orthographic metadata / DXF scalar code 79;
                      not the repeated DXF code-71 option selector */
  std::vector<DRW_UCSOrthoPoint>
      orthographicOptions;   /*!< R2000+ orthographic UCS options */
  dwgHandle xrefBlockHandle; /*!< external-reference block handle in the common
                                stream */
  // Phase 4 (P4-04): resolved handle-stream refs (R2000+).
  dwgHandle baseUcsHandle;  /*!< base UCS handle (code 346) */
  dwgHandle namedUcsHandle; /*!< named UCS handle (code 345) */

private:
  std::vector<DRW_DwgSubrecordRange> m_dwgHandleFieldSpans;
};

//! Class to handle VIEW entries
/*!
 *  Class to handle VIEW symbol-table entries (named views).
 */
class DRW_View : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class dxfViewUcs::Decoder;
public:
  DRW_View() { reset(); }

  void reset() {
    m_dxfAmbientColorNameBytes = 0u;
    tType = DRW::VIEW;
    size.x = size.y = size.z = 0.0;
    center.x = center.y = center.z = 0.0;
    viewDirectionFromTarget.x = viewDirectionFromTarget.y =
        viewDirectionFromTarget.z = 0.0;
    targetPoint.x = targetPoint.y = targetPoint.z = 0.0;
    lensLen = 0.0;
    frontClippingPlaneOffset = 0.0;
    backClippingPlaneOffset = 0.0;
    twistAngle = 0.0;
    viewMode = 0;
    renderMode = 0;
    hasUCS = false;
    cameraPlottable = false;
    ucsOrigin.x = ucsOrigin.y = ucsOrigin.z = 0.0;
    ucsXAxis.x = ucsXAxis.y = ucsXAxis.z = 0.0;
    ucsYAxis.x = ucsYAxis.y = ucsYAxis.z = 0.0;
    ucsOrthoType = 1;
    ucsElevation = 0.0;
    namedUCS_ID = 0;
    baseUCS_ID = 0;
    m_useDefaultLights = true;
    m_defaultLightingType = 1;
    m_brightness = 0.0;
    m_contrast = 0.0;
    m_ambientColor = 250;
    m_ambientColorRgb = -1;
    m_ambientColorName.clear();
    m_ambientColorCmc = {};
    m_backgroundHandle = 0;
    m_visualStyleHandle = 0;
    m_sunHandle = 0;
    m_liveSectionHandle = 0;
    xrefBlockHandle = dwgHandle{};
    m_dwgHandleFieldSpans.clear();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validatePayloadFields(unsigned int flagMask) const;
  LIBDXFRW_NODISCARD bool validateDxf() const;
  LIBDXFRW_NODISCARD bool validateDxf(DRW::Version version) const;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;

  LIBDXFRW_NODISCARD bool encodeDwgForWriter(
      DRW::Version version, dwgBufferW *buf, dwgBufferW *strBuf,
      dwgBufferW *hdlBuf, bool typedNullReferences) const;

public:
  //! Exact DWG handle-stream spans for common, view-resource, and UCS refs.
  LIBDXFRW_NODISCARD const std::vector<DRW_DwgSubrecordRange>&
  dwgHandleFieldSpans() const noexcept { return m_dwgHandleFieldSpans; }
  LIBDXFRW_NODISCARD const DRW_DwgCmcColorMetadata&
  ambientColorDwgCmc() const noexcept { return m_ambientColorCmc; }
  DRW_Coord size;   /*!< View width/height in DCS, codes 40 & 41 */
  DRW_Coord center; /*!< View center point in DCS, codes 10 & 20 */
  DRW_Coord viewDirectionFromTarget; /*!< View direction from target in WCS,
                                        codes 11/21/31 */
  DRW_Coord targetPoint;             /*!< Target point in WCS, codes 12/22/32 */
  double lensLen;                    /*!< Lens length, code 42 */
  double frontClippingPlaneOffset; /*!< Front clipping plane offset from target,
                                      code 43 */
  double backClippingPlaneOffset;  /*!< Back clipping plane offset from target,
                                      code 44 */
  double twistAngle;               /*!< Twist angle in degrees, DXF code 50 */
  int viewMode;                    /*!< View mode, code 71 */
  unsigned int renderMode;         /*!< Render mode, code 281 */
  bool hasUCS;                     /*!< 1 if a UCS is associated, code 72 */
  bool cameraPlottable;            /*!< 1 if camera is plottable, code 73 */
  DRW_Coord ucsOrigin;             /*!< UCS origin, codes 110/120/130 */
  DRW_Coord ucsXAxis;              /*!< UCS X axis, codes 111/121/131 */
  DRW_Coord ucsYAxis;              /*!< UCS Y axis, codes 112/122/132 */
  int ucsOrthoType;                /*!< Orthographic type, code 79 */
  double ucsElevation;             /*!< UCS elevation, code 146 */
  std::uint32_t namedUCS_ID; /*!< Handle of named UCS table record, code 345 */
  std::uint32_t baseUCS_ID;  /*!< Handle of base UCS table record, code 346 */
  bool m_useDefaultLights =
      true; /*!< R2007+ default-lighting flag (DWG-only) */
  std::uint8_t m_defaultLightingType =
      1;                     /*!< R2007+ default-lighting type (DWG-only) */
  double m_brightness = 0.0; /*!< R2007+ view brightness (DWG-only) */
  double m_contrast = 0.0;   /*!< R2007+ view contrast (DWG-only) */
  std::uint32_t m_ambientColor =
      250; /*!< R2007+ ambient CMC indexed color (DWG-only) */
  int m_ambientColorRgb = -1;    /*!< R2007+ ambient CMC truecolor */
  UTF8STRING m_ambientColorName; /*!< R2007+ ambient color-book name */
  std::uint32_t m_backgroundHandle =
      0; /*!< R2007+ background soft-pointer ref (DWG-only) */
  std::uint32_t m_visualStyleHandle =
      0; /*!< R2007+ visual-style hard-pointer ref (DWG-only) */
  std::uint32_t m_sunHandle = 0; /*!< R2007+ SUN hard-owner ref (DWG-only) */
  std::uint32_t m_liveSectionHandle =
      0; /*!< R2007+ live-section soft-pointer ref (DWG-only) */
  dwgHandle xrefBlockHandle; /*!< external-reference block handle in the common
                                stream */

private:
  DRW_DwgCmcColorMetadata m_ambientColorCmc;
  std::size_t m_dxfAmbientColorNameBytes {0u};
  std::vector<DRW_DwgSubrecordRange> m_dwgHandleFieldSpans;
};

//! Class to handle AppId entries
/*!
 *  Class to handle AppId symbol table entries
 *  @author Rallaz
 */
class DRW_AppId : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_AppId() { reset(); }

  void reset() {
    tType = DRW::APPID;
    flags = 0;
    name = "";
    unknown71 = 0;
    m_dwgNameSource.reset();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool validatePayloadFields() const;
  LIBDXFRW_NODISCARD bool validateDxf() const;

public:
  std::uint8_t unknown71{0}; /*!< Undocumented group-71 byte. */
  // Read-only evidence from the DWG name field, not a public-name hash or a
  // semantic certificate. Copies share immutable source storage; reset clears
  // it. Editing name/handle never refreshes it, and authored/DXF rows have none.
  LIBDXFRW_NODISCARD bool hasDwgNameSource() const noexcept {
    return m_dwgNameSource != nullptr;
  }
  LIBDXFRW_NODISCARD std::shared_ptr<const DRW_DwgTableNameSource> dwgNameSource() const noexcept {
    return m_dwgNameSource;
  }
  LIBDXFRW_NODISCARD bool hasUnchangedDwgSourceName() const noexcept {
    return m_dwgNameSource && m_dwgNameSource->matches(handle, name);
  }
  LIBDXFRW_NODISCARD bool hasBoundDwgNameProfile(DRW::Version version,
                                           const std::string& page) const noexcept {
    return m_dwgNameSource && m_dwgNameSource->bound(version, page);
  }
  LIBDXFRW_NODISCARD std::uint32_t dwgNameDecodeIssues() const noexcept {
    return m_dwgNameSource ? m_dwgNameSource->decodeIssues() : 0u;
  }
  LIBDXFRW_NODISCARD std::size_t dwgNameSourceRetainedBytes() const noexcept {
    return m_dwgNameSource ? m_dwgNameSource->retainedBytes() : 0u;
  }
  LIBDXFRW_NODISCARD bool sameDwgNameSource(const DRW_AppId& other) const noexcept {
    return m_dwgNameSource && other.m_dwgNameSource
        ? m_dwgNameSource->equal(*other.m_dwgNameSource)
        : m_dwgNameSource == other.m_dwgNameSource;
  }
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *hdlBuf = nullptr) const;
private:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *strBuf, dwgBufferW *hdlBuf,
                                        bool typedNullReference) const;
  std::shared_ptr<const DRW_DwgTableNameSource> m_dwgNameSource;
};
#endif // LIBDXFRW_DRW_OBJECTS_PART_2_H
#endif

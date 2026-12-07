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

//! Class to handle Dictionary (ODA spec sec 20.4.44 fixed type 42)
/*!
 *  Carrier for named-object dictionaries, including entry names and handles.
 */
class DRW_Dictionary : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr int kDwgFixedType = 42;
  static constexpr std::size_t kMaxEntries = 100000;

  DRW_Dictionary() { reset(); }
  DRW_Dictionary(const DRW_Dictionary& o): DRW_TableEntry(o),
      cloning(o.cloning), hardOwner(o.hardOwner), m_entries(o.m_entries),
      countCap(o.countCap), m_dwgEntriesComplete(o.m_dwgEntriesComplete),
      m_legacyDwgCloningAbsent(o.m_legacyDwgCloningAbsent),
      m_dxfRetainedEntryNameBytes(o.m_dxfRetainedEntryNameBytes) {
    tType = o.tType;
    m_pendingEntryName.clear();
  }
  DRW_Dictionary& operator=(const DRW_Dictionary& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      cloning = o.cloning;
      hardOwner = o.hardOwner;
      m_entries = o.m_entries;
      countCap = o.countCap;
      m_dwgEntriesComplete = o.m_dwgEntriesComplete;
      m_legacyDwgCloningAbsent = o.m_legacyDwgCloningAbsent;
      m_dxfRetainedEntryNameBytes = o.m_dxfRetainedEntryNameBytes;
      m_dxfRetainedPendingEntryNameBytes = 0u;
      m_pendingEntryName.clear();
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::DICTIONARY;
    cloning = 0;
    hardOwner = 0;
    countCap.reset();
    // A constructed or DXF-populated dictionary owns its complete entry
    // vector. DWG decoding changes this to false until the complete,
    // counted name/handle stream has passed validation.
    m_dwgEntriesComplete = true;
    m_legacyDwgCloningAbsent = false;
    name.clear();
    m_entries.clear();
    m_pendingEntryName.clear();
    m_dxfRetainedEntryNameBytes = 0u;
    m_dxfRetainedPendingEntryNameBytes = 0u;
    DRW_TableEntry::reset();
  }

protected:
  void markDwgEntriesIncomplete() noexcept { m_dwgEntriesComplete = false; }
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                                  std::uint32_t bs, bool withDefaultHandle);
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
  LIBDXFRW_NODISCARD bool encodeDwgImpl(DRW::Version version, dwgBufferW *buf,
                                   dwgBufferW *strBuf, dwgBufferW *handleBuf,
                                   bool withDefaultHandle,
                                   bool typedLegacyNulls = false) const;
  LIBDXFRW_NODISCARD bool
  isDwgPayloadValidImpl(DRW::Version version,
                        bool withDefaultHandle) const noexcept;

public:
  struct Entry {
    enum class DxfHandleCode : std::uint16_t {
      Unspecified = 0,
      SoftOwner = 350,
      HardOwner = 360
    };
    UTF8STRING m_name;
    // Some valid DWGs encode a dictionary entry with a null child reference.
    std::uint32_t m_handle = 0;
    // Preserve the source edge code per key; zero keeps the legacy writer
    // policy for newly constructed or DWG-origin entries.
    DxfHandleCode m_dxfHandleCode = DxfHandleCode::Unspecified;
  };
  int cloning;                  /*!< duplicate-record handling (BS) */
  int hardOwner;                /*!< hard-owner flag (RC, R2007+) */
  std::vector<Entry> m_entries; /*!< dictionary entry names and item handles */
  std::optional<DRW_DictionaryCountCap> countCap;
  //! True only when a DWG parser validated every declared name/handle pair.
  LIBDXFRW_NODISCARD bool hasCompleteDwgEntries() const noexcept {
    return m_dwgEntriesComplete;
  }
  //! Observed source presence only; no duplicate-merge semantics are implied.
  LIBDXFRW_NODISCARD bool legacyDwgCloningAbsent() const noexcept {
    return m_legacyDwgCloningAbsent;
  }
  //! Preserve the observed absence for an R14 projection while the current
  //! value remains zero. Equality is not proof that the value was not edited.
  LIBDXFRW_NODISCARD bool omitLegacyDxfCloning(DRW::Version target) const noexcept {
    return target == DRW::AC1014 && m_legacyDwgCloningAbsent && cloning == 0;
  }
  //! True when the DXF name/handle stream is structurally complete.
  LIBDXFRW_NODISCARD bool hasCompleteDxfEntries() const noexcept;
  //! Selected proof helper for a parsed, complete DXF dictionary body.
  //! Compares parser-private pending-name and retained-name state without
  //! exposing or changing the dictionary layout.
  LIBDXFRW_NODISCARD bool sameSelectedDxfEntryState(const DRW_Dictionary& other) const noexcept {
    return m_dwgEntriesComplete && other.m_dwgEntriesComplete
        && m_pendingEntryName.empty() && other.m_pendingEntryName.empty()
        && m_dxfRetainedPendingEntryNameBytes == 0u
        && other.m_dxfRetainedPendingEntryNameBytes == 0u
        && m_dxfRetainedEntryNameBytes == other.m_dxfRetainedEntryNameBytes;
  }
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;
  //! DWG DICTIONARY itemhandles are always encoded as soft-owner references;
  //! hardOwner controls the DXF entry ownership policy, not the DWG wire code.
  LIBDXFRW_NODISCARD std::uint8_t dwgItemHandleCode() const noexcept;

private:
  // Keep a DXF entry name private until its following handle is decoded.
  UTF8STRING m_pendingEntryName;
  bool m_dwgEntriesComplete = false;
  bool m_legacyDwgCloningAbsent = false;
  std::size_t m_dxfRetainedEntryNameBytes{0u};
  std::size_t m_dxfRetainedPendingEntryNameBytes{0u};
};

//! Class to handle DICTIONARYWDFLT (AcDbDictionaryWithDefault).
class DRW_DictionaryWithDefault : public DRW_Dictionary {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 513;

  DRW_DictionaryWithDefault() { reset(); }
  DRW_DictionaryWithDefault(const DRW_DictionaryWithDefault& o):
      DRW_Dictionary(o), m_defaultEntryHandle(o.m_defaultEntryHandle),
      m_dxfDefaultEntrySeen(false),
      m_hasDxfDefaultEntry(o.m_hasDxfDefaultEntry) {
    tType = DRW::DICTIONARYWDFLT;
  }
  DRW_DictionaryWithDefault& operator=(const DRW_DictionaryWithDefault& o) {
    if (this != &o) {
      DRW_Dictionary::operator=(o);
      m_defaultEntryHandle = o.m_defaultEntryHandle;
      m_dxfDefaultEntrySeen = false;
      m_hasDxfDefaultEntry = o.m_hasDxfDefaultEntry;
      tType = DRW::DICTIONARYWDFLT;
    }
    return *this;
  }
  void reset() {
    DRW_Dictionary::reset();
    tType = DRW::DICTIONARYWDFLT;
    m_defaultEntryHandle = 0;
    m_dxfDefaultEntrySeen = false;
    m_hasDxfDefaultEntry = false;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::uint32_t m_defaultEntryHandle = 0;
  //! True when the inherited DXF entries and required default pointer exist.
  LIBDXFRW_NODISCARD bool hasCompleteDxfPayload() const noexcept;
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;

private:
  LIBDXFRW_NODISCARD bool encodeDwgForWriter(DRW::Version version, dwgBufferW *buf,
                                        dwgBufferW *strBuf, dwgBufferW *handleBuf,
                                        bool typedLegacyNulls) const;
  // Per-parse duplicate guard: never copy it into a new parser walk.
  bool m_dxfDefaultEntrySeen = false;
  // Persistent completeness evidence for the model, retained by value copies.
  bool m_hasDxfDefaultEntry = false;
};

//! Class to handle DICTIONARYVAR (AcDbDictionaryVar).
class DRW_DictionaryVar : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 512;

  DRW_DictionaryVar() { reset(); }
  void reset() {
    tType = DRW::DICTIONARYVAR;
    m_schema = 0;
    m_value.clear();
    m_dxfRetainedValueBytes = 0u;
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
  int m_schema = 0;   /*!< code 280 */
  UTF8STRING m_value; /*!< code 1 */

private:
  std::size_t m_dxfRetainedValueBytes{0u};
};

//! Class to handle XRECORD (fixed type 0x4f).
class DRW_XRecord : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_XRecord() { reset(); }
  DRW_XRecord(const DRW_XRecord& o): DRW_TableEntry(o),
      m_cloning(o.m_cloning), m_values(o.m_values),
      m_handleValues(o.m_handleValues), m_dataEntries(o.m_dataEntries),
      m_rawData(o.m_rawData), m_rawDataValid(o.m_rawDataValid),
      m_dxfBodySeen(false), m_dxfHeaderPending(false), m_dxfXdataSeen(false),
      m_dxfRetainedVariantStringBytes(
          o.m_dxfRetainedVariantStringBytes),
      m_dxfCoordinatesExact(o.hasExactDxfCoordinateTuples()),
      m_rawDataVersion(o.m_rawDataVersion),
      m_rawDataSourceRecord(o.m_rawDataSourceRecord) {
    tType = o.tType;
  }
  DRW_XRecord& operator=(const DRW_XRecord& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_cloning = o.m_cloning;
      m_values = o.m_values;
      m_handleValues = o.m_handleValues;
      m_dataEntries = o.m_dataEntries;
      m_dxfRetainedVariantStringBytes =
          o.m_dxfRetainedVariantStringBytes;
      m_rawData = o.m_rawData;
      m_rawDataValid = o.m_rawDataValid;
      m_dxfBodySeen = false;
      m_dxfHeaderPending = false;
      m_dxfXdataSeen = false;
      m_dxfCoordinateMask = 0;
      m_dxfCoordinatesExact = o.hasExactDxfCoordinateTuples();
      m_rawDataVersion = o.m_rawDataVersion;
      m_rawDataSourceRecord = o.m_rawDataSourceRecord;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::XRECORD;
    m_cloning = 0;
    m_values.clear();
    m_handleValues.clear();
    m_dataEntries.clear();
    m_dxfRetainedVariantStringBytes = 0u;
    m_rawData.clear();
    m_rawDataValid = false;
    m_dxfBodySeen = false;
    m_dxfHeaderPending = false;
    m_dxfXdataSeen = false;
    m_dxfCoordinateMask = 0;
    m_dxfCoordinatesExact = true;
    m_rawDataVersion = DRW::UNKNOWNV;
    m_rawDataSourceRecord.reset();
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
  int m_cloning = 0; /*!< duplicate-record handling, code 280 */
  std::vector<DRW_Variant> m_values;
  std::vector<std::pair<int, std::uint32_t>>
      m_handleValues; /*!< DXF code + object id */
  // Ordered DWG data-block pairs. m_values and m_handleValues remain the
  // compatibility views used by existing callers; this carrier preserves
  // interleaving and the full 64-bit payload of handle-valued pairs.
  std::vector<DRW_Variant> m_dataEntries;
  // Exact declared DWG data-block bytes for a bounded but unsupported pair.
  // They are replayed relative to the current bit cursor, not byte-aligned.
  std::vector<std::uint8_t> m_rawData;
  bool m_rawDataValid = false;

  LIBDXFRW_NODISCARD DRW::Version dwgRawDataVersion() const noexcept {
    return m_rawDataVersion;
  }
  // An opaque block can contain undiscovered references and versioned text.
  // Replay requires the parser's exact source state; reset() before replacing
  // it with a complete typed payload. Clearing the validity flag alone must
  // not silently discard the unsupported part of a parsed record.
  LIBDXFRW_NODISCARD bool canReplayDwgRawData(DRW::Version version) const noexcept;
  LIBDXFRW_NODISCARD bool hasDwgRawDataSourceRecord() const noexcept {
    return m_rawDataSourceRecord != nullptr;
  }

  // Canonical complete XYZ tuples fit COORD exactly. Partial, repeated or
  // reordered physical components remain tolerant-readable, with their exact
  // spelling in the raw companion, but cannot be emitted through this typed
  // carrier without an explicit reconstruction. reset() before replacing an
  // inexact parsed payload; editing the vectors does not clear its provenance.
  LIBDXFRW_NODISCARD bool hasExactDxfCoordinateTuples() const noexcept {
    return m_dxfCoordinatesExact && m_dxfCoordinateMask == 0;
  }

private:
  bool m_dxfBodySeen = false;
  bool m_dxfHeaderPending = false;
  bool m_dxfXdataSeen = false;
  std::size_t m_dxfRetainedVariantStringBytes{0u};
  std::uint8_t m_dxfCoordinateMask = 0;
  bool m_dxfCoordinatesExact = true;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
  // Copies share this immutable snapshot, while all editable public payloads
  // remain deep copies. The snapshot itself has no snapshot pointer/cycle.
  std::shared_ptr<const DRW_XRecord> m_rawDataSourceRecord;
};

//! Value payload used by FIELD and TABLE/TABLECONTENT objects.
struct DRW_CadValue {
  int m_formatFlags = 0;
  int m_dataType = 0;
  std::uint32_t m_dataSize = 0;
  int m_unitType = 0;
  DRW_Variant m_value;
  UTF8STRING m_formatString;
  UTF8STRING m_valueString;
  std::uint32_t m_handle = 0;
  std::vector<std::uint8_t> m_rawData;
  // ODA §20.4.99 uses one-based bit names: bit 1 (mask 0x01) marks kGeneral
  // and suppresses its type-specific payload. FIELD keeps its own observed
  // profile in hasDwgFieldPayload().
  LIBDXFRW_NODISCARD bool hasDwgPayload(DRW::Version version) const noexcept {
    return version <= DRW::AC1018 || (m_formatFlags & 0x01) == 0;
  }
  // ODA §20.4.99: format flag bit 1 (mask 0x01) suppresses the type-specific
  // FIELD payload while retaining the data-type BL. Flag bit 2 alone does not
  // suppress it; the AC1021 checksum-child source profile uses flags=2/type=2.
  LIBDXFRW_NODISCARD bool hasDwgFieldPayload(DRW::Version version) const noexcept {
    return version <= DRW::AC1018 || (m_formatFlags & 0x01) == 0;
  }
};

//! Class to handle FIELD (AcDbField).
class DRW_Field : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 516;
  static constexpr std::size_t kMaxItems = 100000;

  enum class DwgReferenceKind {
    ChildField,
    Object,
    CadValueObjectId,
    FieldListMember
  };
  struct DwgReferencePolicy {
    DRW::DwgHandleReferenceCode wireHandleCode = DRW::DwgNullReference;
    bool hasHandleStreamSlot = false;
    bool allowsNull = false;
  };

  struct ChildValue {
    UTF8STRING m_key;
    DRW_CadValue m_value;
  };

  DRW_Field() { reset(); }
  void reset() {
    tType = DRW::FIELD;
    m_evaluatorId.clear();
    m_fieldCode.clear();
    m_formatString.clear();
    m_evaluationOptionFlags = 0;
    m_filingOptionFlags = 0;
    m_fieldStateFlags = 0;
    m_evaluationStatusFlags = 0;
    m_evaluationErrorCode = 0;
    m_evaluationErrorMessage.clear();
    m_value = DRW_CadValue();
    m_valueString.clear();
    m_valueStringLength = 0;
    m_childHandles.clear();
    m_objectHandles.clear();
    m_childValues.clear();
    m_dwgPayloadComplete = true;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  //! False only when a DWG FIELD body was retained as raw data after an
  //! unsupported but bounded decode. Constructed and DXF FIELDs are complete.
  LIBDXFRW_NODISCARD bool hasCompleteDwgPayload() const noexcept {
    return m_dwgPayloadComplete;
  }
  //! True when a type-64 CadValue occupies a FIELD handle-stream slot.
  LIBDXFRW_NODISCARD static bool
  cadValueHasDwgObjectHandle(DRW::Version version,
                             const DRW_CadValue &value) noexcept;
  //! DWG FIELD/FIELDLIST handle-stream policy shared by parsers and writers.
  LIBDXFRW_NODISCARD static DwgReferencePolicy
  dwgReferencePolicy(DRW::Version version, DwgReferenceKind kind,
                     const DRW_CadValue *value = nullptr) noexcept;
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;

  UTF8STRING m_evaluatorId;
  UTF8STRING m_fieldCode;
  UTF8STRING m_formatString;
  int m_evaluationOptionFlags = 0;
  int m_filingOptionFlags = 0;
  int m_fieldStateFlags = 0;
  int m_evaluationStatusFlags = 0;
  int m_evaluationErrorCode = 0;
  UTF8STRING m_evaluationErrorMessage;
  DRW_CadValue m_value;
  UTF8STRING m_valueString;
  int m_valueStringLength = 0;
  std::vector<std::uint32_t> m_childHandles;
  std::vector<std::uint32_t> m_objectHandles;
  std::vector<ChildValue> m_childValues;

private:
  bool m_dwgPayloadComplete = true;
};

//! Immutable parser receipt for one complete AcDbField custom object.
//!
//! The payload is retained in its typed representation so a writer can prove
//! that a DWG source object has not been changed before replacing its raw
//! frame. Constructed and DXF-backed FIELD objects intentionally have no such
//! receipt.
struct DRW_DwgFieldPayloadReceipt {
  DRW::Version m_version = DRW::UNKNOWNV;
  std::uint32_t m_fieldHandle = DRW::NoHandle;
  std::uint32_t m_sourceOffset = 0;
  std::uint64_t m_sourceMapOrdinal = 0;
  DRW_DwgFrameOffsetSpace m_sourceOffsetSpace =
      DRW_DwgFrameOffsetSpace::Unknown;
  bool m_hasSourceLocation = false;
  bool m_complete = false;
  int m_encodedType = 0;
  int m_resolvedType = 0;
  UTF8STRING m_recordName;
  UTF8STRING m_className;
  std::optional<std::uint64_t> m_classStreamOrdinal;
  DRW_Field m_field;
};

//! Class to handle FIELDLIST (AcDbFieldList).
class DRW_FieldList : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 515;

  DRW_FieldList() { reset(); }
  void reset() {
    tType = DRW::FIELDLIST;
    m_unknown = 0;
    m_fieldHandles.clear();
    m_dwgEntriesComplete = false;
    DRW_TableEntry::reset();
  }

protected:
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  //! True only after DWG parsing retained every declared handle slot.
  bool hasCompleteDwgEntries() const noexcept { return m_dwgEntriesComplete; }
  LIBDXFRW_NODISCARD bool isDwgPayloadValid(DRW::Version version) const noexcept;

  int m_unknown = 0;
  std::vector<std::uint32_t> m_fieldHandles;

private:
  bool m_dwgEntriesComplete = false;
};

//! Class to handle DATATABLE (AcDbDataTable) — a hidden key/value table that
//! carries no geometry.  ODA / libreDWG dwg2.spec DATATABLE.  The body layout
//! (a columns×rows array of bit-packed cell values) is only partially
//! documented — libreDWG marks it "(varies) TODO" / DEBUG_CLASS. The reliable
//! prefix is decoded first, and the body walk is bounded by the object and
//! detached-string streams. An incomplete primitive fails closed; the raw
//! shelf still preserves the exact byte image for same-version replay.
class DRW_DataTable : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  // 520 is MESH (AcDbSubDMesh) in the writer's fixed entity class map.
  // DATATABLE is an object class — keep it off the MESH ordinal.
  static constexpr std::uint16_t kDwgClassNum = 531;

  //! One cell of a DATATABLE column.  A cell always carries all three
  //! variants on the wire (long/double/string); the column's type selects
  //! which one is meaningful.
  struct Row {
    std::int32_t dataLong = 0; /*!< DXF 93 */
    double dataDouble = 0.0;   /*!< DXF 40 */
    UTF8STRING dataString;     /*!< DXF 3 */
  };
  //! One DATATABLE column: a cell type, a column name and the rows.
  struct Column {
    std::int32_t type = 0; /*!< DXF 92 */
    UTF8STRING text;       /*!< DXF 2 (column name) */
    std::vector<Row> rows;
  };

  DRW_DataTable() { reset(); }
  void reset() {
    tType = DRW::DATATABLE;
    flags = 0;
    columnCount = 0;
    rowCount = 0;
    tableName.clear();
    columns.clear();
    dxfColumnNameSeen.clear();
    rowHandles.clear();
    dxfRowHandleSet.clear();
    dxfColumn = -1;
    dxfProjectionComplete = true;
    dxfSeenFields = 0u;
    dxfRetainedStringBytes = 0u;
    dxfStoredCellCount = 0u;
    dxfRetainedStringLease.reset();
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  int flags = 0;        /*!< DXF 70 */
  int columnCount = 0;  /*!< DXF 90 (num_cols) */
  int rowCount = 0;     /*!< DXF 91 (num_rows) */
  UTF8STRING tableName; /*!< DXF 1 */
  std::vector<Column> columns;
  //! DXF group-360 child references in file order. Their row-XRECORD role is
  //! observed in the supported source profile; consumers must still resolve
  //! and validate targets before writing a graph.
  std::vector<std::uint32_t> rowHandles;

  bool isDxfPayloadWritable() const noexcept;

  bool hasCompleteDxfProjection() const noexcept {
    if (!dxfProjectionComplete || (dxfSeenFields & 0x0fu) != 0x0fu
        || dxfColumnNameSeen.size() != columns.size()
        || dxfRowHandleSet.size() != rowHandles.size())
      return false;
    for (const bool seen : dxfColumnNameSeen)
      if (!seen)
        return false;
    for (const std::uint32_t target : rowHandles)
      if (target == 0u || target == DRW::NoHandle
          || target == handle
          || target == static_cast<std::uint32_t>(parentHandle))
        return false;
    return isDxfPayloadWritable();
  }

private:
  int dxfColumn = -1;
  bool dxfProjectionComplete = true;
  std::uint8_t dxfSeenFields = 0u;
  std::vector<bool> dxfColumnNameSeen;
  std::unordered_set<std::uint32_t> dxfRowHandleSet;
  std::size_t dxfRetainedStringBytes = 0u;
  std::size_t dxfStoredCellCount = 0u;
  std::shared_ptr<DxfReadRetainedLease> dxfRetainedStringLease;
};

//! Class to handle RASTERVARIABLES (AcDbRasterVariables).
class DRW_RasterVariables : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 505;

  DRW_RasterVariables() { reset(); }
  void reset() {
    tType = DRW::RASTERVARIABLES;
    m_classVersion = 0;
    m_imageFrame = 0;
    m_imageQuality = 0;
    m_units = 0;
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
  int m_classVersion = 0;
  int m_imageFrame = 0;
  int m_imageQuality = 0;
  int m_units = 0;
};

//! Class to handle WIPEOUTVARIABLES (AcDbWipeoutVariables) — the drawing-wide
//! wipeout/image display-frame flag. ODA / libreDWG dwg2.spec WIPEOUTVARIABLES.
class DRW_WipeoutVariables : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 529;

  DRW_WipeoutVariables() { reset(); }
  void reset() {
    tType = DRW::UNKNOWNT;
    m_classVersion = 0;
    m_displayFrame = 0;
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
  std::int32_t m_classVersion = 0; /*!< DXF group 90; documented value 0 */
  std::uint16_t m_displayFrame = 0; /*!< global display-frame flag, DXF 70 */
};

//! Class to handle SORTENTSTABLE (AcDbSortentsTable).
class DRW_SortEntsTable : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 514;
  static constexpr std::size_t kMaxEntries = 100000;

  DRW_SortEntsTable() { reset(); }
  DRW_SortEntsTable(const DRW_SortEntsTable& o): DRW_TableEntry(o),
      m_sortHandles(o.m_sortHandles),
      m_blockOwnerHandle(o.m_blockOwnerHandle),
      m_entityHandles(o.m_entityHandles), m_dxfInBody(false),
      m_dxfHasBlockOwner(false), m_dxfPendingEntity(std::nullopt),
      m_dwgEntriesComplete(o.m_dwgEntriesComplete) {
    tType = o.tType;
  }
  DRW_SortEntsTable& operator=(const DRW_SortEntsTable& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_sortHandles = o.m_sortHandles;
      m_blockOwnerHandle = o.m_blockOwnerHandle;
      m_entityHandles = o.m_entityHandles;
      m_dxfInBody = false;
      m_dxfHasBlockOwner = false;
      m_dxfPendingEntity.reset();
      m_dwgEntriesComplete = o.m_dwgEntriesComplete;
      tType = o.tType;
    }
    return *this;
  }
  void reset() {
    tType = DRW::SORTENTSTABLE;
    m_sortHandles.clear();
    m_blockOwnerHandle = DRW::NoHandle;
    m_entityHandles.clear();
    m_dwgEntriesComplete = false;
    m_dxfInBody = false;
    m_dxfHasBlockOwner = false;
    m_dxfPendingEntity.reset();
    DRW_TableEntry::reset();
  }
  bool hasCompleteDwgEntries() const noexcept {
    return m_dwgEntriesComplete && m_blockOwnerHandle != DRW::NoHandle &&
           m_sortHandles.size() == m_entityHandles.size();
  }
  bool finalizeDxf();
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::vector<std::uint32_t> m_sortHandles;
  std::uint32_t m_blockOwnerHandle = 0;
  std::vector<std::uint32_t> m_entityHandles;

private:
  /* DXF: true once past the "100 AcDbSortentsTable" marker, so body codes
     330/331/5 (block owner / entity handles / sort handles) are not confused
     with the object's own header handle (5) and owner (330). */
  bool m_dxfInBody = false;
  bool m_dxfHasBlockOwner = false;
  std::optional<std::uint32_t> m_dxfPendingEntity;
  bool m_dwgEntriesComplete = false;
};

//! Class to handle MATERIAL (AcDbMaterial) fields.
class DRW_Material : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  // MATERIAL is a file-local custom class. The writer remaps this ordinal
  // when another class already occupies it in the same output file.
  static constexpr std::uint16_t kDwgClassNum = 504;

  DRW_Material() { reset(); }
  void reset() {
    tType = DRW::MATERIAL;
    m_name.clear();
    m_description.clear();
    m_ambientColorMethod = 0u;
    m_ambientColorFactor = 1.0;
    m_ambientColorValue = 0u;
    m_hasAmbientColorMethod = false;
    m_hasAmbientColorFactor = false;
    m_hasAmbientColorValue = false;
    m_diffuseColorMethod = 0u;
    m_diffuseColorFactor = 1.0;
    m_diffuseColorValue = 0u;
    m_hasDiffuseColorMethod = false;
    m_hasDiffuseColorFactor = false;
    m_hasDiffuseColorValue = false;
    m_diffuseMapBlendFactor = 1.0;
    m_diffuseMapSource = 1u;
    m_diffuseMapFileName.clear();
    m_diffuseMapProjection = 1u;
    m_diffuseMapTiling = 1u;
    m_diffuseMapAutoTransform = 1u;
    m_hasDiffuseMapBlendFactor = false;
    m_hasDiffuseMapSource = false;
    m_hasDiffuseMapFileName = false;
    m_hasDiffuseMapProjection = false;
    m_hasDiffuseMapTiling = false;
    m_hasDiffuseMapAutoTransform = false;
    m_diffuseMapTransform = {{1.0, 0.0, 0.0, 0.0,
                              0.0, 1.0, 0.0, 0.0,
                              0.0, 0.0, 1.0, 0.0,
                              0.0, 0.0, 0.0, 1.0}};
    m_hasDiffuseMapTransform = false;
    m_dxfDiffuseMapTransformCount = 0u;
    m_specularGlossFactor = 0.5;
    m_specularColorMethod = 0u;
    m_specularColorFactor = 1.0;
    m_specularColorValue = 0u;
    m_hasSpecularGlossFactor = false;
    m_hasSpecularColorMethod = false;
    m_hasSpecularColorFactor = false;
    m_hasSpecularColorValue = false;
    m_specularMapBlendFactor = 1.0;
    m_specularMapSource = 1u;
    m_specularMapFileName.clear();
    m_specularMapProjection = 1u;
    m_specularMapTiling = 1u;
    m_specularMapAutoTransform = 1u;
    m_hasSpecularMapBlendFactor = false;
    m_hasSpecularMapSource = false;
    m_hasSpecularMapFileName = false;
    m_hasSpecularMapProjection = false;
    m_hasSpecularMapTiling = false;
    m_hasSpecularMapAutoTransform = false;
    m_specularMapTransform = {{1.0, 0.0, 0.0, 0.0,
                               0.0, 1.0, 0.0, 0.0,
                               0.0, 0.0, 1.0, 0.0,
                               0.0, 0.0, 0.0, 1.0}};
    m_hasSpecularMapTransform = false;
    m_dxfSpecularMapTransformCount = 0u;
    m_reflectionMapBlendFactor = 1.0;
    m_reflectionMapSource = 1u;
    m_reflectionMapFileName.clear();
    m_reflectionMapProjection = 1u;
    m_reflectionMapTiling = 1u;
    m_reflectionMapAutoTransform = 1u;
    m_hasReflectionMapBlendFactor = false;
    m_hasReflectionMapSource = false;
    m_hasReflectionMapFileName = false;
    m_hasReflectionMapProjection = false;
    m_hasReflectionMapTiling = false;
    m_hasReflectionMapAutoTransform = false;
    m_reflectionMapTransform = {{1.0, 0.0, 0.0, 0.0,
                                 0.0, 1.0, 0.0, 0.0,
                                 0.0, 0.0, 1.0, 0.0,
                                 0.0, 0.0, 0.0, 1.0}};
    m_hasReflectionMapTransform = false;
    m_dxfReflectionMapTransformCount = 0u;
    m_opacityPercent = 1.0;
    m_opacityMapBlendFactor = 1.0;
    m_opacityMapSource = 1u;
    m_opacityMapFileName.clear();
    m_opacityMapProjection = 1u;
    m_opacityMapTiling = 1u;
    m_opacityMapAutoTransform = 1u;
    m_hasOpacityPercent = false;
    m_hasOpacityMapBlendFactor = false;
    m_hasOpacityMapSource = false;
    m_hasOpacityMapFileName = false;
    m_hasOpacityMapProjection = false;
    m_hasOpacityMapTiling = false;
    m_hasOpacityMapAutoTransform = false;
    m_opacityMapTransform = {{1.0, 0.0, 0.0, 0.0,
                              0.0, 1.0, 0.0, 0.0,
                              0.0, 0.0, 1.0, 0.0,
                              0.0, 0.0, 0.0, 1.0}};
    m_hasOpacityMapTransform = false;
    m_dxfOpacityMapTransformCount = 0u;
    m_bumpMapBlendFactor = 1.0;
    m_bumpMapSource = 1u;
    m_bumpMapFileName.clear();
    m_bumpMapProjection = 1u;
    m_bumpMapTiling = 1u;
    m_bumpMapAutoTransform = 1u;
    m_hasBumpMapBlendFactor = false;
    m_hasBumpMapSource = false;
    m_hasBumpMapFileName = false;
    m_hasBumpMapProjection = false;
    m_hasBumpMapTiling = false;
    m_hasBumpMapAutoTransform = false;
    m_bumpMapTransform = {{1.0, 0.0, 0.0, 0.0,
                           0.0, 1.0, 0.0, 0.0,
                           0.0, 0.0, 1.0, 0.0,
                           0.0, 0.0, 0.0, 1.0}};
    m_hasBumpMapTransform = false;
    m_dxfBumpMapTransformCount = 0u;
    m_refractionIndex = 1.0;
    m_refractionMapBlendFactor = 1.0;
    m_refractionMapSource = 1u;
    m_refractionMapFileName.clear();
    m_refractionMapProjection = 1u;
    m_refractionMapTiling = 1u;
    m_refractionMapAutoTransform = 1u;
    m_hasRefractionIndex = false;
    m_hasRefractionMapBlendFactor = false;
    m_hasRefractionMapSource = false;
    m_hasRefractionMapFileName = false;
    m_hasRefractionMapProjection = false;
    m_hasRefractionMapTiling = false;
    m_hasRefractionMapAutoTransform = false;
    m_refractionMapTransform = {{1.0, 0.0, 0.0, 0.0,
                                 0.0, 1.0, 0.0, 0.0,
                                 0.0, 0.0, 1.0, 0.0,
                                 0.0, 0.0, 0.0, 1.0}};
    m_hasRefractionMapTransform = false;
    m_dxfRefractionMapTransformCount = 0u;
    m_colorBleedScale = 0.0;
    m_indirectDumpScale = 0.0;
    m_reflectanceScale = 0.0;
    m_transmittanceScale = 0.0;
    m_hasColorBleedScale = false;
    m_hasIndirectDumpScale = false;
    m_hasReflectanceScale = false;
    m_hasTransmittanceScale = false;
    m_twoSidedMaterial = false;
    m_hasTwoSidedMaterial = false;
    m_materialsAnonymous = false;
    m_hasMaterialsAnonymous = false;
    m_luminance = 0.0;
    m_luminanceMode = 0;
    m_normalMapMethod = 0;
    m_normalMapStrength = 0.0;
    m_hasLuminance = false;
    m_hasLuminanceMode = false;
    m_hasNormalMapMethod = false;
    m_hasNormalMapStrength = false;
    m_normalMapBlendFactor = 1.0;
    m_normalMapSource = 1u;
    m_normalMapFileName.clear();
    m_normalMapProjection = 1u;
    m_normalMapTiling = 1u;
    m_normalMapAutoTransform = 1u;
    m_hasNormalMapBlendFactor = false;
    m_hasNormalMapSource = false;
    m_hasNormalMapFileName = false;
    m_hasNormalMapProjection = false;
    m_hasNormalMapTiling = false;
    m_hasNormalMapAutoTransform = false;
    m_normalMapTransform = {{1.0, 0.0, 0.0, 0.0,
                             0.0, 1.0, 0.0, 0.0,
                             0.0, 0.0, 1.0, 0.0,
                             0.0, 0.0, 0.0, 1.0}};
    m_hasNormalMapTransform = false;
    m_dxfNormalMapTransformCount = 0u;
    m_dxfMaterialGenProcTableStarted = false;
    m_dxfMaterialGenProcTableEnded = false;
    m_dxfMaterialImplicitTail = false;
    m_globalIlluminationMode = 0;
    m_finalGatherMode = 0;
    m_hasGlobalIlluminationMode = false;
    m_hasFinalGatherMode = false;
    m_genProcTableEnd = false;
    m_hasGenProcTableEnd = false;
    m_mapUTile = 0;
    m_hasMapUTile = false;
    m_translucence = 0.0;
    m_hasTranslucence = false;
    m_reflectivity = 0.0;
    m_hasReflectivity = false;
    m_illuminationModel = 0;
    m_hasIlluminationModel = false;
    m_channelFlags = 0;
    m_hasChannelFlags = false;
    m_dxfRetainedNameBytes = 0u;
    m_dxfRetainedDescriptionBytes = 0u;
    m_dxfRetainedDiffuseMapFileNameBytes = 0u;
    m_dxfRetainedSpecularMapFileNameBytes = 0u;
    m_dxfRetainedReflectionMapFileNameBytes = 0u;
    m_dxfRetainedOpacityMapFileNameBytes = 0u;
    m_dxfRetainedBumpMapFileNameBytes = 0u;
    m_dxfRetainedRefractionMapFileNameBytes = 0u;
    m_dxfRetainedNormalMapFileNameBytes = 0u;
    m_dxfPastPreNormalMapFields = false;
    m_dxfCompleteDiffuseBeforeRefraction = false;
    m_dxfInferredNormalMapBoundary = false;
    m_dxfRepeatedDiffuseMapField = false;
    m_dxfPreStrengthNormalMapMethod = false;
    m_rawData.clear();
    m_rawDataBitSize = 0;
    m_rawDataValid = false;
    m_rawDataVersion = DRW::UNKNOWNV;
    m_dwgSemanticFieldsParsed = false;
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
  LIBDXFRW_NODISCARD bool validateDwgPayload(DRW::Version version) const;
  UTF8STRING m_name;
  UTF8STRING m_description;
  //! Ambient color controls: DXF groups 70 (method) and 40 (factor).
  std::uint8_t m_ambientColorMethod {0u};
  double m_ambientColorFactor {1.0};
  std::uint32_t m_ambientColorValue {0u};
  bool m_hasAmbientColorMethod {false};
  bool m_hasAmbientColorFactor {false};
  bool m_hasAmbientColorValue {false};
  //! Diffuse color controls: DXF groups 71 (method) and 41 (factor).
  std::uint8_t m_diffuseColorMethod {0u};
  double m_diffuseColorFactor {1.0};
  std::uint32_t m_diffuseColorValue {0u};
  bool m_hasDiffuseColorMethod {false};
  bool m_hasDiffuseColorFactor {false};
  bool m_hasDiffuseColorValue {false};
  //! Diffuse-map controls: DXF groups 42, 72, 3, 73, 74, and 75.
  double m_diffuseMapBlendFactor {1.0};
  std::uint8_t m_diffuseMapSource {1u};
  UTF8STRING m_diffuseMapFileName;
  std::uint8_t m_diffuseMapProjection {1u};
  std::uint8_t m_diffuseMapTiling {1u};
  std::uint8_t m_diffuseMapAutoTransform {1u};
  bool m_hasDiffuseMapBlendFactor {false};
  bool m_hasDiffuseMapSource {false};
  bool m_hasDiffuseMapFileName {false};
  bool m_hasDiffuseMapProjection {false};
  bool m_hasDiffuseMapTiling {false};
  bool m_hasDiffuseMapAutoTransform {false};
  //! Diffuse-map mapper transform: DXF group 43, 16 row-major reals.
  std::array<double, 16> m_diffuseMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasDiffuseMapTransform {false};
  //! Specular controls: DXF groups 44/76/45/92.
  double m_specularGlossFactor {0.5};
  std::uint8_t m_specularColorMethod {0u};
  double m_specularColorFactor {1.0};
  std::uint32_t m_specularColorValue {0u};
  bool m_hasSpecularGlossFactor {false};
  bool m_hasSpecularColorMethod {false};
  bool m_hasSpecularColorFactor {false};
  bool m_hasSpecularColorValue {false};
  //! Specular-map fields: groups 46/77/4/78/79/170 plus transform group 47.
  double m_specularMapBlendFactor {1.0};
  std::uint8_t m_specularMapSource {1u};
  UTF8STRING m_specularMapFileName;
  std::uint8_t m_specularMapProjection {1u};
  std::uint8_t m_specularMapTiling {1u};
  std::uint8_t m_specularMapAutoTransform {1u};
  bool m_hasSpecularMapBlendFactor {false};
  bool m_hasSpecularMapSource {false};
  bool m_hasSpecularMapFileName {false};
  bool m_hasSpecularMapProjection {false};
  bool m_hasSpecularMapTiling {false};
  bool m_hasSpecularMapAutoTransform {false};
  //! Specular-map mapper transform: DXF group 47, 16 row-major reals.
  std::array<double, 16> m_specularMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasSpecularMapTransform {false};
  //! Reflection-map fields: groups 48/171/6/172/173/174 plus transform 49.
  double m_reflectionMapBlendFactor {1.0};
  std::uint8_t m_reflectionMapSource {1u};
  UTF8STRING m_reflectionMapFileName;
  std::uint8_t m_reflectionMapProjection {1u};
  std::uint8_t m_reflectionMapTiling {1u};
  std::uint8_t m_reflectionMapAutoTransform {1u};
  bool m_hasReflectionMapBlendFactor {false};
  bool m_hasReflectionMapSource {false};
  bool m_hasReflectionMapFileName {false};
  bool m_hasReflectionMapProjection {false};
  bool m_hasReflectionMapTiling {false};
  bool m_hasReflectionMapAutoTransform {false};
  //! Reflection-map mapper transform: DXF group 49, 16 row-major reals.
  std::array<double, 16> m_reflectionMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasReflectionMapTransform {false};
  //! Opacity and opacity-map fields: groups 140/141/175/7/176/177/178/142.
  double m_opacityPercent {1.0};
  double m_opacityMapBlendFactor {1.0};
  std::uint8_t m_opacityMapSource {1u};
  UTF8STRING m_opacityMapFileName;
  std::uint8_t m_opacityMapProjection {1u};
  std::uint8_t m_opacityMapTiling {1u};
  std::uint8_t m_opacityMapAutoTransform {1u};
  bool m_hasOpacityPercent {false};
  bool m_hasOpacityMapBlendFactor {false};
  bool m_hasOpacityMapSource {false};
  bool m_hasOpacityMapFileName {false};
  bool m_hasOpacityMapProjection {false};
  bool m_hasOpacityMapTiling {false};
  bool m_hasOpacityMapAutoTransform {false};
  //! Opacity-map mapper transform: DXF group 142, 16 row-major reals.
  std::array<double, 16> m_opacityMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasOpacityMapTransform {false};
  //! Bump-map controls and mapper transform: groups 143/179/8/270/271/272/144.
  double m_bumpMapBlendFactor {1.0};
  std::uint8_t m_bumpMapSource {1u};
  UTF8STRING m_bumpMapFileName;
  std::uint8_t m_bumpMapProjection {1u};
  std::uint8_t m_bumpMapTiling {1u};
  std::uint8_t m_bumpMapAutoTransform {1u};
  bool m_hasBumpMapBlendFactor {false};
  bool m_hasBumpMapSource {false};
  bool m_hasBumpMapFileName {false};
  bool m_hasBumpMapProjection {false};
  bool m_hasBumpMapTiling {false};
  bool m_hasBumpMapAutoTransform {false};
  //! Bump-map mapper transform: DXF group 144, 16 row-major reals.
  std::array<double, 16> m_bumpMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasBumpMapTransform {false};
  //! Refraction fields and map: groups 145/146/273/9/274/275/276/147.
  double m_refractionIndex {1.0};
  double m_refractionMapBlendFactor {1.0};
  std::uint8_t m_refractionMapSource {1u};
  UTF8STRING m_refractionMapFileName;
  std::uint8_t m_refractionMapProjection {1u};
  std::uint8_t m_refractionMapTiling {1u};
  std::uint8_t m_refractionMapAutoTransform {1u};
  bool m_hasRefractionIndex {false};
  bool m_hasRefractionMapBlendFactor {false};
  bool m_hasRefractionMapSource {false};
  bool m_hasRefractionMapFileName {false};
  bool m_hasRefractionMapProjection {false};
  bool m_hasRefractionMapTiling {false};
  bool m_hasRefractionMapAutoTransform {false};
  //! Refraction-map mapper transform: DXF group 147, 16 row-major reals.
  std::array<double, 16> m_refractionMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasRefractionMapTransform {false};
  //! Pre-luminance physical controls: groups 460-463 and 290.
  double m_colorBleedScale {0.0};
  double m_indirectDumpScale {0.0};
  double m_reflectanceScale {0.0};
  double m_transmittanceScale {0.0};
  bool m_hasColorBleedScale {false};
  bool m_hasIndirectDumpScale {false};
  bool m_hasReflectanceScale {false};
  bool m_hasTransmittanceScale {false};
  bool m_twoSidedMaterial {false};
  bool m_hasTwoSidedMaterial {false};
  //! Materials Anonymous: DXF group 293.
  bool m_materialsAnonymous {false};
  bool m_hasMaterialsAnonymous {false};
  //! Luminance and normal-map controls: groups 464/270/271/465.
  double m_luminance {0.0};
  std::int16_t m_luminanceMode {0};
  std::int16_t m_normalMapMethod {0};
  double m_normalMapStrength {0.0};
  bool m_hasLuminance {false};
  bool m_hasLuminanceMode {false};
  bool m_hasNormalMapMethod {false};
  bool m_hasNormalMapStrength {false};
  //! Normal-map controls and mapper transform: groups 42/72/3/73/74/75/43.
  double m_normalMapBlendFactor {1.0};
  std::uint8_t m_normalMapSource {1u};
  UTF8STRING m_normalMapFileName;
  std::uint8_t m_normalMapProjection {1u};
  std::uint8_t m_normalMapTiling {1u};
  std::uint8_t m_normalMapAutoTransform {1u};
  bool m_hasNormalMapBlendFactor {false};
  bool m_hasNormalMapSource {false};
  bool m_hasNormalMapFileName {false};
  bool m_hasNormalMapProjection {false};
  bool m_hasNormalMapTiling {false};
  bool m_hasNormalMapAutoTransform {false};
  std::array<double, 16> m_normalMapTransform {{
      1.0, 0.0, 0.0, 0.0,
      0.0, 1.0, 0.0, 0.0,
      0.0, 0.0, 1.0, 0.0,
      0.0, 0.0, 0.0, 1.0}};
  bool m_hasNormalMapTransform {false};
  //! MATERIAL tail fields with distinct parser contexts and DXF codes.
  std::int16_t m_globalIlluminationMode {0};
  std::int16_t m_finalGatherMode {0};
  bool m_hasGlobalIlluminationMode {false};
  bool m_hasFinalGatherMode {false};
  bool m_genProcTableEnd {false};
  bool m_hasGenProcTableEnd {false};
  std::int16_t m_mapUTile {0};
  bool m_hasMapUTile {false};
  double m_translucence {0.0};
  bool m_hasTranslucence {false};
  double m_reflectivity {0.0};
  bool m_hasReflectivity {false};
  std::int32_t m_illuminationModel {0};
  bool m_hasIlluminationModel {false};
  std::int32_t m_channelFlags {0};
  bool m_hasChannelFlags {false};
  LIBDXFRW_NODISCARD bool hasCompleteDxfMapTransforms() const noexcept {
    // Without an explicit normal-map marker, the reader only admits the
    // complete distinguishing tuple. A repeated pre-strength method must be
    // followed immediately by its strength boundary before publication.
    return !m_dxfPreStrengthNormalMapMethod
        && (!m_dxfInferredNormalMapBoundary
            || (m_hasNormalMapBlendFactor && m_hasNormalMapSource
                && m_hasNormalMapFileName && m_hasNormalMapProjection
                && m_hasNormalMapTiling && m_hasNormalMapAutoTransform))
        && (!m_hasDiffuseMapTransform
            || m_dxfDiffuseMapTransformCount
                == m_diffuseMapTransform.size())
        && (!m_hasSpecularMapTransform
            || m_dxfSpecularMapTransformCount
                == m_specularMapTransform.size())
        && (!m_hasReflectionMapTransform
            || m_dxfReflectionMapTransformCount
                == m_reflectionMapTransform.size())
        && (!m_hasOpacityMapTransform
            || m_dxfOpacityMapTransformCount
                == m_opacityMapTransform.size())
        && (!m_hasBumpMapTransform
            || m_dxfBumpMapTransformCount
                == m_bumpMapTransform.size())
        && (!m_hasRefractionMapTransform
            || m_dxfRefractionMapTransformCount
                == m_refractionMapTransform.size())
        && (!m_hasNormalMapTransform
            || m_dxfNormalMapTransformCount == m_normalMapTransform.size());
  }

  //! Retain an opaque modern MATERIAL body tail for inspection. Detached
  //! strings are not included, so this alone cannot reproduce the object.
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
    m_dwgSemanticFieldsParsed = false;
    return true;
  }
  LIBDXFRW_NODISCARD const std::vector<std::uint8_t> &dwgRawData() const noexcept {
    return m_rawData;
  }
  LIBDXFRW_NODISCARD std::uint32_t dwgRawDataBitSize() const noexcept {
    return m_rawDataBitSize;
  }
  LIBDXFRW_NODISCARD bool hasDwgRawData() const noexcept { return m_rawDataValid; }
  //! True when the selected versioned nonprocedural MATERIAL profile was
  //! decoded completely into typed semantic fields. This does not imply that
  //! every retained raw body can be written back.
  LIBDXFRW_NODISCARD bool hasCompleteDwgSemanticFields() const noexcept {
    return m_dwgSemanticFieldsParsed;
  }
  //! True only for the source-bound AC1027 default-material body profile whose
  //! body and detached strings can be replayed without interpreting or losing
  //! unmodeled values.
  LIBDXFRW_NODISCARD bool canReplayAc1027DefaultDwgBody() const noexcept;
  //! True only for the AutoCAD 2016 AC1024 default-material body profile
  //! observed in the public NextGIS sample corpus.
  LIBDXFRW_NODISCARD bool canReplayAc1024AutoCad2016DefaultDwgBody() const noexcept;
  //! True when DXF tail fields were parsed after a complete nonprocedural map
  //! tuple, without the optional procedural-table group 292 marker.
  LIBDXFRW_NODISCARD bool hasDxfMaterialImplicitTail() const noexcept {
    return m_dxfMaterialImplicitTail && !m_dxfMaterialGenProcTableStarted;
  }
  //! The sparse source profile contains fields or omissions that are only
  //! qualified for raw DXF retention. Both typed encoders refuse this state.
  LIBDXFRW_NODISCARD bool requiresRawDxfMaterialReplay() const noexcept {
    return m_dxfMaterialImplicitTail && m_dxfMaterialGenProcTableStarted;
  }
  LIBDXFRW_NODISCARD DRW::Version dwgRawDataVersion() const noexcept {
    return m_rawDataVersion;
  }

private:
  std::size_t m_dxfRetainedNameBytes{0u};
  std::size_t m_dxfRetainedDescriptionBytes{0u};
  std::size_t m_dxfRetainedDiffuseMapFileNameBytes{0u};
  std::size_t m_dxfRetainedSpecularMapFileNameBytes{0u};
  std::size_t m_dxfRetainedReflectionMapFileNameBytes{0u};
  std::size_t m_dxfRetainedOpacityMapFileNameBytes{0u};
  std::size_t m_dxfRetainedBumpMapFileNameBytes{0u};
  std::size_t m_dxfRetainedRefractionMapFileNameBytes{0u};
  std::size_t m_dxfRetainedNormalMapFileNameBytes{0u};
  // The Normal Map block follows luminance/strength and reuses groups
  // 3/42/43/72-75. Keep those post-boundary fields out of the base-map slots.
  bool m_dxfPastPreNormalMapFields{false};
  bool m_dxfCompleteDiffuseBeforeRefraction{false};
  bool m_dxfInferredNormalMapBoundary{false};
  bool m_dxfRepeatedDiffuseMapField{false};
  // A repeated 271 with a bump tiling already bound must be followed by 465.
  bool m_dxfPreStrengthNormalMapMethod{false};
  bool m_dxfMaterialGenProcTableStarted{false};
  bool m_dxfMaterialGenProcTableEnded{false};
  bool m_dxfMaterialImplicitTail{false};
  std::size_t m_dxfDiffuseMapTransformCount{0u};
  std::size_t m_dxfSpecularMapTransformCount{0u};
  std::size_t m_dxfReflectionMapTransformCount{0u};
  std::size_t m_dxfOpacityMapTransformCount{0u};
  std::size_t m_dxfBumpMapTransformCount{0u};
  std::size_t m_dxfRefractionMapTransformCount{0u};
  std::size_t m_dxfNormalMapTransformCount{0u};
  std::vector<std::uint8_t> m_rawData;
  std::uint32_t m_rawDataBitSize = 0;
  bool m_rawDataValid = false;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
  bool m_dwgSemanticFieldsParsed = false;
};

//! Render background object family (AcDb*Background: solid / gradient / ground-
//! plane / image / IBL / skylight).  A single class with a `m_kind`
//! discriminator (set from the entity name) because the variants share the
//! OBJECTS-section slot and overload group codes (notably 90).  DWG/DXF fields
//! are decoded into the typed carrier while the raw object remains available
//! for opaque-tail replay. Not rendered by LibreCAD (viewport backdrops) —
//! read/write parity with dwgTs.

#endif // LIBDXFRW_DRW_OBJECTS_PART_2_H
#endif

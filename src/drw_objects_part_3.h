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
#ifndef LIBDXFRW_DRW_OBJECTS_PART_3_H
#define LIBDXFRW_DRW_OBJECTS_PART_3_H

class DRW_Background : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  enum Kind { Solid, Gradient, GroundPlane, Image, Ibl, Skylight };
  // These are file-local CLASSES ordinals used by the fixed DWG object
  // layouts.  They are not the DWG object type values (1323, 1302, ...).
  static constexpr std::uint16_t kDwgClassNumSkylight = 533;
  static constexpr std::uint16_t kDwgClassNumSolid = 542;
  static constexpr std::uint16_t kDwgClassNumGradient = 543;
  static constexpr std::uint16_t kDwgClassNumGroundPlane = 544;
  static constexpr std::uint16_t kDwgClassNumIbl = 545;
  static constexpr std::uint16_t kDwgClassNumImage = 546;
  DRW_Background() { tType = DRW::BACKGROUND; }
  DRW_Background(const DRW_Background& o):
      DRW_TableEntry(o), m_kind(o.m_kind), m_classVersion(o.m_classVersion),
      m_solidColor(o.m_solidColor), m_colorTop(o.m_colorTop),
      m_colorMiddle(o.m_colorMiddle), m_colorBottom(o.m_colorBottom),
      m_horizon(o.m_horizon), m_height(o.m_height), m_rotation(o.m_rotation),
      m_colorSkyZenith(o.m_colorSkyZenith),
      m_colorSkyHorizon(o.m_colorSkyHorizon),
      m_colorUndergroundHorizon(o.m_colorUndergroundHorizon),
      m_colorUndergroundAzimuth(o.m_colorUndergroundAzimuth),
      m_colorNear(o.m_colorNear), m_colorFar(o.m_colorFar),
      m_fileName(o.m_fileName), m_fitToScreen(o.m_fitToScreen),
      m_maintainAspect(o.m_maintainAspect), m_useTiling(o.m_useTiling),
      m_offset(o.m_offset), m_scale(o.m_scale), m_iblName(o.m_iblName),
      m_enabled(o.m_enabled), m_displayImage(o.m_displayImage),
      m_secondaryBackgroundHandle(o.m_secondaryBackgroundHandle),
      m_sunHandle(o.m_sunHandle), m_seen90(0), m_seen290(0),
      m_dxfRetainedFileNameBytes(o.m_dxfRetainedFileNameBytes),
      m_dxfRetainedIblNameBytes(o.m_dxfRetainedIblNameBytes) {
    tType = DRW::BACKGROUND;
  }
  DRW_Background& operator=(const DRW_Background& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_kind = o.m_kind;
      m_classVersion = o.m_classVersion;
      m_solidColor = o.m_solidColor;
      m_colorTop = o.m_colorTop;
      m_colorMiddle = o.m_colorMiddle;
      m_colorBottom = o.m_colorBottom;
      m_horizon = o.m_horizon;
      m_height = o.m_height;
      m_rotation = o.m_rotation;
      m_colorSkyZenith = o.m_colorSkyZenith;
      m_colorSkyHorizon = o.m_colorSkyHorizon;
      m_colorUndergroundHorizon = o.m_colorUndergroundHorizon;
      m_colorUndergroundAzimuth = o.m_colorUndergroundAzimuth;
      m_colorNear = o.m_colorNear;
      m_colorFar = o.m_colorFar;
      m_fileName = o.m_fileName;
      m_fitToScreen = o.m_fitToScreen;
      m_maintainAspect = o.m_maintainAspect;
      m_useTiling = o.m_useTiling;
      m_offset = o.m_offset;
      m_scale = o.m_scale;
      m_iblName = o.m_iblName;
      m_enabled = o.m_enabled;
      m_displayImage = o.m_displayImage;
      m_secondaryBackgroundHandle = o.m_secondaryBackgroundHandle;
      m_sunHandle = o.m_sunHandle;
      m_seen90 = 0;
      m_seen290 = 0;
      m_dxfRetainedFileNameBytes = o.m_dxfRetainedFileNameBytes;
      m_dxfRetainedIblNameBytes = o.m_dxfRetainedIblNameBytes;
      tType = DRW::BACKGROUND;
    }
    return *this;
  }

  Kind m_kind = Solid;
  std::int32_t m_classVersion = 0;
  /* solid / gradient / ground-plane colors (raw DXF color ints) */
  int m_solidColor = 0;
  int m_colorTop = 0;                /*!< gradient code 90(#2) */
  int m_colorMiddle = 0;             /*!< gradient code 91 */
  int m_colorBottom = 0;             /*!< gradient code 92 */
  double m_horizon = 0.0;            /*!< gradient code 140 */
  double m_height = 0.0;             /*!< gradient code 141 */
  double m_rotation = 0.0;           /*!< gradient code 142 / ibl code 40 */
  int m_colorSkyZenith = 0;          /*!< ground-plane code 90(#2) */
  int m_colorSkyHorizon = 0;         /*!< code 91 */
  int m_colorUndergroundHorizon = 0; /*!< code 92 */
  int m_colorUndergroundAzimuth = 0; /*!< code 93 */
  int m_colorNear = 0;               /*!< code 94 */
  int m_colorFar = 0;                /*!< code 95 */
  /* image */
  UTF8STRING m_fileName;            /*!< image code 300 */
  bool m_fitToScreen = false;       /*!< code 290 */
  bool m_maintainAspect = false;    /*!< code 291 */
  bool m_useTiling = false;         /*!< code 292 */
  DRW_Coord m_offset;               /*!< image codes 140/141 */
  DRW_Coord m_scale{1.0, 1.0, 0.0}; /*!< image codes 142/143 */
  /* ibl */
  UTF8STRING m_iblName;                          /*!< ibl code 1 */
  bool m_enabled = false;                        /*!< ibl code 290(#1) */
  bool m_displayImage = false;                   /*!< ibl code 290(#2) */
  std::uint32_t m_secondaryBackgroundHandle = 0; /*!< ibl code 340 */
  /* skylight */
  std::uint32_t m_sunHandle = 0; /*!< skylight code 340 */
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  int m_seen90 = 0;  /*!< gradient/ground-plane/solid: 90 appears twice */
  int m_seen290 = 0; /*!< ibl: 290 appears twice (enable, displayImage) */
  std::size_t m_dxfRetainedFileNameBytes{0u};
  std::size_t m_dxfRetainedIblNameBytes{0u};
};

//! Point-cloud definition objects (AcDbPointCloudDef / ...DefEx and their
//! reactors).  File reference + load state + WCS extents.  DXF-only structured
//! decode; DWG stays raw.  Not rendered by LibreCAD (point clouds) — read
//! parity with dwgTs.
class DRW_PointCloudDef : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  enum Kind { Definition, DefinitionEx, Reactor, ReactorEx };
  static constexpr std::uint16_t kDwgClassNumDefinition = 535;
  static constexpr std::uint16_t kDwgClassNumDefinitionEx = 536;
  static constexpr std::uint16_t kDwgClassNumReactor = 537;
  static constexpr std::uint16_t kDwgClassNumReactorEx = 538;
  static constexpr std::uint64_t kMaxPointCount = 0x7fffffffffffffffULL;
  static constexpr std::int32_t kMaxClassVersion = 1000000;
  DRW_PointCloudDef() { reset(); }
  void reset();

  Kind m_kind = Definition;
  std::int32_t m_classVersion = 0; /*!< code 90 */
  UTF8STRING m_sourceFilename;     /*!< code 1 (definition/ex) */
  bool m_isLoaded = false;         /*!< code 280 */
  std::uint64_t m_pointCount = 0;  /*!< code 160 / DWG RLL */
  DRW_Coord m_extentsMin;          /*!< code 10/20/30 */
  DRW_Coord m_extentsMax;          /*!< code 11/21/31 */
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  std::size_t m_dxfRetainedSourceFilenameBytes{0u};
};

//! NAVISWORKSMODELDEF object (AcDbNavisworksModelDef).
//! The external model is intentionally kept as metadata; the referenced file
//! is not loaded by libdxfrw.  The DWG body is a regular table-entry payload.
class DRW_NavisworksModelDef : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 539;
  static constexpr std::int32_t kMaxFlags = 0xffff;
  static constexpr std::size_t kMaxPathLength = 1u << 20;

  DRW_NavisworksModelDef() { reset(); }
  DRW_NavisworksModelDef(const DRW_NavisworksModelDef& o):
      DRW_TableEntry(o), m_flags(o.m_flags), m_path(o.m_path),
      m_status(o.m_status), m_minExtent(o.m_minExtent),
      m_maxExtent(o.m_maxExtent),
      m_hostDrawingVisibility(o.m_hostDrawingVisibility), m_seen290(0),
      m_dxfRetainedPathBytes(o.m_dxfRetainedPathBytes) {
    tType = DRW::NAVISWORKSMODELDEF;
  }
  DRW_NavisworksModelDef& operator=(const DRW_NavisworksModelDef& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_flags = o.m_flags;
      m_path = o.m_path;
      m_status = o.m_status;
      m_minExtent = o.m_minExtent;
      m_maxExtent = o.m_maxExtent;
      m_hostDrawingVisibility = o.m_hostDrawingVisibility;
      m_seen290 = 0;
      m_dxfRetainedPathBytes = o.m_dxfRetainedPathBytes;
      tType = DRW::NAVISWORKSMODELDEF;
    }
    return *this;
  }
  void reset();

  std::int32_t m_flags = 0;             /*!< code 70 / DWG BS */
  UTF8STRING m_path;                    /*!< code 1 */
  bool m_status = false;                /*!< code 290 / DWG B */
  DRW_Coord m_minExtent;                /*!< codes 10/20/30 */
  DRW_Coord m_maxExtent;                /*!< codes 11/21/31 */
  bool m_hostDrawingVisibility = false; /*!< code 291 / DWG B */
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  int m_seen290 = 0;
  std::size_t m_dxfRetainedPathBytes{0u};
};

//! One PointCloudColorMap ramp.  DXF stores the declared color count before
//! the ramp's class version; DWG stores the same values as BL/BS.  Some files
//! declare more colors than they provide, so the declared count is preserved
//! separately from the decoded color-scheme strings.
struct DRW_PointCloudColorMapRamp {
  std::int32_t m_classVersion = 0;
  std::uint32_t m_rampCount = 0;
  std::vector<UTF8STRING> m_colorSchemes;
};

//! POINTCLOUDCOLORMAP object (AcDbPointCloudColorMap).
class DRW_PointCloudColorMap : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 540;
  static constexpr std::int32_t kMaxClassVersion =
      (std::numeric_limits<std::uint16_t>::max)();
  static constexpr std::uint32_t kMaxRamps = 4096;
  static constexpr std::uint32_t kMaxColorsPerRamp = 65536;
  static constexpr std::size_t kMaxColorSchemeLength = 1u << 20;

  DRW_PointCloudColorMap() { reset(); }
  DRW_PointCloudColorMap(const DRW_PointCloudColorMap& o):
      DRW_TableEntry(o), m_classVersion(o.m_classVersion),
      m_defaultIntensityColorScheme(o.m_defaultIntensityColorScheme),
      m_defaultElevationColorScheme(o.m_defaultElevationColorScheme),
      m_defaultClassificationColorScheme(o.m_defaultClassificationColorScheme),
      m_colorRampCount(o.m_colorRampCount), m_colorRamps(o.m_colorRamps),
      m_classificationColorRampCount(o.m_classificationColorRampCount),
      m_classificationColorRamps(o.m_classificationColorRamps),
      m_dxfClassification(false), m_dxfActiveRamp(-1),
      m_dxfDefaultSchemeCount(0),
      m_dxfRetainedDefaultSchemeBytes(o.m_dxfRetainedDefaultSchemeBytes),
      m_dxfRetainedColorRampBytes(o.m_dxfRetainedColorRampBytes),
      m_dxfRetainedClassificationRampBytes(
          o.m_dxfRetainedClassificationRampBytes) {
    tType = DRW::POINTCLOUDCOLORMAP;
  }
  DRW_PointCloudColorMap& operator=(const DRW_PointCloudColorMap& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_classVersion = o.m_classVersion;
      m_defaultIntensityColorScheme = o.m_defaultIntensityColorScheme;
      m_defaultElevationColorScheme = o.m_defaultElevationColorScheme;
      m_defaultClassificationColorScheme =
          o.m_defaultClassificationColorScheme;
      m_colorRampCount = o.m_colorRampCount;
      m_colorRamps = o.m_colorRamps;
      m_classificationColorRampCount = o.m_classificationColorRampCount;
      m_classificationColorRamps = o.m_classificationColorRamps;
      m_dxfRetainedDefaultSchemeBytes = o.m_dxfRetainedDefaultSchemeBytes;
      m_dxfRetainedColorRampBytes = o.m_dxfRetainedColorRampBytes;
      m_dxfRetainedClassificationRampBytes =
          o.m_dxfRetainedClassificationRampBytes;
      m_dxfClassification = false;
      m_dxfActiveRamp = -1;
      m_dxfDefaultSchemeCount = 0;
      tType = DRW::POINTCLOUDCOLORMAP;
    }
    return *this;
  }
  void reset();

  std::int32_t m_classVersion = 0; /*!< code 90 / DWG BS */
  UTF8STRING m_defaultIntensityColorScheme;
  UTF8STRING m_defaultElevationColorScheme;
  UTF8STRING m_defaultClassificationColorScheme;
  std::uint32_t m_colorRampCount = 0;
  std::vector<DRW_PointCloudColorMapRamp> m_colorRamps;
  std::uint32_t m_classificationColorRampCount = 0;
  std::vector<DRW_PointCloudColorMapRamp> m_classificationColorRamps;

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  bool m_dxfClassification = false;
  std::int32_t m_dxfActiveRamp = -1;
  std::size_t m_dxfDefaultSchemeCount = 0;
  std::array<std::size_t, 3> m_dxfRetainedDefaultSchemeBytes{};
  std::vector<std::size_t> m_dxfRetainedColorRampBytes;
  std::vector<std::size_t> m_dxfRetainedClassificationRampBytes;
};

struct DRW_SunStudyDate {
  std::int32_t m_julianDay = 0;
  // DWG stores milliseconds since midnight; Autodesk's DXF group 90 stores
  // whole seconds, so subsecond values cannot be emitted without loss.
  std::int32_t m_milliseconds = 0;
};

//! SUNSTUDY (AcDbSunStudy) object.  The bounded date/hour vectors are modeled
//! as well as the scalar study configuration and four reference handles.
//! Not rendered by LibreCAD, but fully decoded for DWG/DXF parity.
class DRW_SunStudy : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 548;
  static constexpr std::uint16_t kDwgType = 1325;
  static constexpr std::int32_t kMaxDateCount = 10000;
  static constexpr std::int32_t kMaxHourCount = 10000;
  DRW_SunStudy() { reset(); }
  DRW_SunStudy(const DRW_SunStudy& o):
      DRW_TableEntry(o), m_classVersion(o.m_classVersion),
      m_setupName(o.m_setupName), m_description(o.m_description),
      m_sheetSetName(o.m_sheetSetName), m_sheetSubsetName(o.m_sheetSubsetName),
      m_outputType(o.m_outputType), m_useSubset(o.m_useSubset),
      m_selectDatesFromCalendar(o.m_selectDatesFromCalendar),
      m_selectRangeOfDates(o.m_selectRangeOfDates),
      m_lockViewports(o.m_lockViewports), m_labelViewports(o.m_labelViewports),
      m_startTime(o.m_startTime), m_endTime(o.m_endTime),
      m_interval(o.m_interval), m_shadePlotType(o.m_shadePlotType),
      m_viewportCount(o.m_viewportCount), m_rowCount(o.m_rowCount),
      m_columnCount(o.m_columnCount), m_spacing(o.m_spacing),
      m_dates(o.m_dates), m_hours(o.m_hours),
      m_pageSetupWizardHandle(o.m_pageSetupWizardHandle),
      m_viewHandle(o.m_viewHandle),
      m_visualStyleHandle(o.m_visualStyleHandle),
      m_textStyleHandle(o.m_textStyleHandle),
      m_dxfRetainedTextBytes(o.m_dxfRetainedTextBytes),
      m_seen90(0), m_seen290(0),
      m_dxfDateCountSeen(false), m_dxfHourCountSeen(false),
      m_dxfDateValuesRemaining(o.hasCompleteDxfArrays() ? 0 : -1),
      m_dxfHourValuesRemaining(0),
      m_dxfDateValue(0),
      m_dxfHasPendingDateValue(false) {
    tType = DRW::SUNSTUDY;
  }
  DRW_SunStudy& operator=(const DRW_SunStudy& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_classVersion = o.m_classVersion;
      m_setupName = o.m_setupName;
      m_description = o.m_description;
      m_sheetSetName = o.m_sheetSetName;
      m_sheetSubsetName = o.m_sheetSubsetName;
      m_outputType = o.m_outputType;
      m_useSubset = o.m_useSubset;
      m_selectDatesFromCalendar = o.m_selectDatesFromCalendar;
      m_selectRangeOfDates = o.m_selectRangeOfDates;
      m_lockViewports = o.m_lockViewports;
      m_labelViewports = o.m_labelViewports;
      m_startTime = o.m_startTime;
      m_endTime = o.m_endTime;
      m_interval = o.m_interval;
      m_shadePlotType = o.m_shadePlotType;
      m_viewportCount = o.m_viewportCount;
      m_rowCount = o.m_rowCount;
      m_columnCount = o.m_columnCount;
      m_spacing = o.m_spacing;
      m_dates = o.m_dates;
      m_hours = o.m_hours;
      m_pageSetupWizardHandle = o.m_pageSetupWizardHandle;
      m_viewHandle = o.m_viewHandle;
      m_visualStyleHandle = o.m_visualStyleHandle;
      m_textStyleHandle = o.m_textStyleHandle;
      m_seen90 = 0;
      m_seen290 = 0;
      m_dxfDateCountSeen = false;
      m_dxfHourCountSeen = false;
      m_dxfDateValuesRemaining = o.hasCompleteDxfArrays() ? 0 : -1;
      m_dxfHourValuesRemaining = 0;
      m_dxfDateValue = 0;
      m_dxfHasPendingDateValue = false;
      m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
      tType = DRW::SUNSTUDY;
    }
    return *this;
  }

  void reset();

  /// A declared DXF date/hour array must be complete before typed output.
  /// Missing counts remain accepted for compatibility with default objects.
  LIBDXFRW_NODISCARD bool hasCompleteDxfArrays() const noexcept {
    return m_dxfDateValuesRemaining == 0 && m_dxfHourValuesRemaining == 0
        && !m_dxfHasPendingDateValue;
  }

  /// Accept the represented vectors after repairing an incomplete import.
  void acceptCorrectedDxfArrays() noexcept {
    m_dxfDateValuesRemaining = 0;
    m_dxfHourValuesRemaining = 0;
    m_dxfHasPendingDateValue = false;
  }

  std::int32_t m_classVersion = 0;        /*!< code 90 (first) */
  UTF8STRING m_setupName;                 /*!< code 1 */
  UTF8STRING m_description;               /*!< code 2 */
  UTF8STRING m_sheetSetName;              /*!< code 3 */
  UTF8STRING m_sheetSubsetName;           /*!< code 4 */
  std::int32_t m_outputType = 0;          /*!< code 70, DWG BL */
  bool m_useSubset = false;               /*!< code 290 (first) */
  bool m_selectDatesFromCalendar = false; /*!< code 291 */
  bool m_selectRangeOfDates = false;      /*!< code 292 */
  bool m_lockViewports = false;           /*!< code 293 */
  bool m_labelViewports = false;          /*!< code 294 */
  std::int32_t m_startTime = 0;           /*!< code 93 */
  std::int32_t m_endTime = 0;             /*!< code 94 */
  std::int32_t m_interval = 0;            /*!< code 95 */
  std::int32_t m_shadePlotType = 0;       /*!< code 74, DWG BL */
  std::int32_t m_viewportCount = 0;       /*!< code 75, DWG BL */
  std::int32_t m_rowCount = 0;            /*!< code 76, DWG BL */
  std::int32_t m_columnCount = 0;         /*!< code 77, DWG BL */
  double m_spacing = 0.0;                 /*!< code 40 */
  std::vector<DRW_SunStudyDate> m_dates;
  std::vector<bool> m_hours;
  std::uint32_t m_pageSetupWizardHandle = 0; /*!< first code 340 */
  std::uint32_t m_viewHandle = 0;            /*!< code 341 */
  std::uint32_t m_visualStyleHandle = 0;     /*!< code 342 */
  std::uint32_t m_textStyleHandle = 0;       /*!< code 343 */
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  std::array<std::size_t, 4> m_dxfRetainedTextBytes{};
  int m_seen90 = 0;
  int m_seen290 = 0;
  bool m_dxfDateCountSeen = false;
  bool m_dxfHourCountSeen = false;
  std::int32_t m_dxfDateValuesRemaining = 0;
  std::int32_t m_dxfHourValuesRemaining = 0;
  std::int32_t m_dxfDateValue = 0;
  bool m_dxfHasPendingDateValue = false;
};

//! MOTIONPATH (AcDbMotionPath) object.  The three path references are hard
//! pointers in the DWG body; owner/reactor/extension handles use the common
//! object handle stream.
class DRW_MotionPath : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 552;
  static constexpr std::uint16_t kDwgType = 1310;

  DRW_MotionPath() { reset(); }
  DRW_MotionPath(const DRW_MotionPath& o):
      DRW_TableEntry(o), m_classVersion(o.m_classVersion),
      m_cameraPathHandle(o.m_cameraPathHandle),
      m_targetPathHandle(o.m_targetPathHandle),
      m_viewTableHandle(o.m_viewTableHandle), m_frames(o.m_frames),
      m_frameRate(o.m_frameRate), m_cornerDeceleration(o.m_cornerDeceleration),
      m_seen90(0), m_seen340(0) {
    tType = DRW::MOTIONPATH;
  }
  DRW_MotionPath& operator=(const DRW_MotionPath& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_classVersion = o.m_classVersion;
      m_cameraPathHandle = o.m_cameraPathHandle;
      m_targetPathHandle = o.m_targetPathHandle;
      m_viewTableHandle = o.m_viewTableHandle;
      m_frames = o.m_frames;
      m_frameRate = o.m_frameRate;
      m_cornerDeceleration = o.m_cornerDeceleration;
      m_seen90 = 0;
      m_seen340 = 0;
      tType = DRW::MOTIONPATH;
    }
    return *this;
  }
  void reset();

  std::int32_t m_classVersion = 0;      /*!< code 90 */
  std::uint32_t m_cameraPathHandle = 0; /*!< code 340 (first) */
  std::uint32_t m_targetPathHandle = 0; /*!< code 340 (second) */
  std::uint32_t m_viewTableHandle = 0;  /*!< code 340 (third) */
  std::int32_t m_frames = 0;            /*!< code 90 (second) */
  std::int32_t m_frameRate = 0;         /*!< code 90 (third) */
  bool m_cornerDeceleration = false;    /*!< code 290 */
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  int m_seen90 = 0;
  int m_seen340 = 0;
};

//! CURVEPATH (AcDbCurvePath) object.  The entity reference is a hard pointer
//! in the DWG body; common owner/reactor/extension handles follow it.
class DRW_CurvePath : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 553;
  static constexpr std::uint16_t kDwgType = 1294;

  DRW_CurvePath() { reset(); }
  DRW_CurvePath(const DRW_CurvePath& o):
      DRW_TableEntry(o), m_classVersion(o.m_classVersion),
      m_entityHandle(o.m_entityHandle), m_seen90(0), m_seen340(0) {
    tType = DRW::CURVEPATH;
  }
  DRW_CurvePath& operator=(const DRW_CurvePath& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_classVersion = o.m_classVersion;
      m_entityHandle = o.m_entityHandle;
      m_seen90 = 0;
      m_seen340 = 0;
      tType = DRW::CURVEPATH;
    }
    return *this;
  }
  void reset();

  std::int32_t m_classVersion = 0;  /*!< code 90 */
  std::uint32_t m_entityHandle = 0; /*!< code 340 */
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  int m_seen90 = 0;
  int m_seen340 = 0;
};

//! POINTPATH (AcDbPointPath) object.  The path point is encoded as a 3BD in
//! DWG and as the positional 10/20/30 coordinate triplet in DXF.
class DRW_PointPath : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 554;
  static constexpr std::uint16_t kDwgType = 1314;

  DRW_PointPath() { reset(); }
  DRW_PointPath(const DRW_PointPath& o):
      DRW_TableEntry(o), m_classVersion(o.m_classVersion),
      m_point(o.m_point), m_seen90(0), m_seen10(0) {
    tType = DRW::POINTPATH;
  }
  DRW_PointPath& operator=(const DRW_PointPath& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_classVersion = o.m_classVersion;
      m_point = o.m_point;
      m_seen90 = 0;
      m_seen10 = 0;
      tType = DRW::POINTPATH;
    }
    return *this;
  }
  void reset();

  std::int32_t m_classVersion = 0; /*!< code 90 */
  DRW_Coord m_point;               /*!< codes 10/20/30 */
protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  int m_seen90 = 0;
  int m_seen10 = 0;
};

//! OBJECT_PTR (AcDbObjectPtr) object.  It has no type-specific body; only the
//! common object handle stream is present after the standard DWG frame.
class DRW_ObjectPtr : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 555;
  static constexpr std::uint16_t kDwgType = 1311;

  DRW_ObjectPtr() { reset(); }
  void reset();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
};

//! PARTIAL_VIEWING_INDEX (AcDbPartialViewingIndex) object.  Each entry stores
//! a pair of extents followed by a hard-pointer reference to the indexed
//! object.  The common object handle stream follows the entry list.
struct DRW_PartialViewingIndexEntry {
  DRW_Coord extentsMin;
  DRW_Coord extentsMax;
  std::uint32_t objectHandle = 0;
};

class DRW_PartialViewingIndex : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 559;
  static constexpr std::uint16_t kDwgType = 1312;
  static constexpr std::uint32_t kMaxEntryCount = 1000000;

  DRW_PartialViewingIndex() { reset(); }
  DRW_PartialViewingIndex(const DRW_PartialViewingIndex& o):
      DRW_TableEntry(o), m_entryCount(o.m_entryCount),
      m_hasEntries(o.m_hasEntries), m_entries(o.m_entries),
      m_pendingEntry(), m_pendingFields(0) {
    tType = DRW::PARTIALVIEWINGINDEX;
  }
  DRW_PartialViewingIndex& operator=(const DRW_PartialViewingIndex& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_entryCount = o.m_entryCount;
      m_hasEntries = o.m_hasEntries;
      m_entries = o.m_entries;
      m_pendingEntry = DRW_PartialViewingIndexEntry{};
      m_pendingFields = 0;
      tType = DRW::PARTIALVIEWINGINDEX;
    }
    return *this;
  }
  void reset();

  std::uint32_t m_entryCount = 0;
  bool m_hasEntries = false;
  std::vector<DRW_PartialViewingIndexEntry> m_entries;

  //! Validate the final entry assembled by the positional DXF parser.
  bool finalizeDxf();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  DRW_PartialViewingIndexEntry m_pendingEntry;
  std::uint8_t m_pendingFields = 0;
};

//! Render-settings object family (AcDbRenderSettings / Global / Environment /
//! Entry / MentalRay / RapidRT).  These DXF records are POSITIONAL — codes
//! 90/1/ 290/70/280/40 repeat and are assigned by order, not by distinct codes
//! — so the raw values are captured into per-code vectors.  The DWG base and
//! derived bodies are decoded with their bounded object frame; unknown render
//! settings are still retained by the raw-object path for same-version replay.
class DRW_RenderSettings : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class dxfRenderSettings::Decoder;
public:
  enum Kind { Settings, Global, Environment, Entry, RapidRT, MentalRay };
  static constexpr std::uint16_t kDwgClassNumEntry = 549;
  static constexpr std::uint16_t kDwgClassNumEnvironment = 550;
  static constexpr std::uint16_t kDwgClassNumGlobal = 551;
  static constexpr std::uint16_t kDwgClassNumSettings = 556;
  static constexpr std::uint16_t kDwgClassNumMentalRay = 557;
  static constexpr std::uint16_t kDwgClassNumRapidRT = 558;
  static constexpr std::uint16_t kDwgTypeMentalRay = 1309;
  static constexpr std::uint16_t kDwgTypeRapidRT = 1315;
  static constexpr std::uint16_t kDwgTypeEntry = 1316;
  static constexpr std::uint16_t kDwgTypeEnvironment = 1317;
  static constexpr std::uint16_t kDwgTypeGlobal = 1318;
  static constexpr std::uint16_t kDwgTypeSettings = 1319;
  DRW_RenderSettings() { tType = DRW::RENDERSETTINGS; }

  void reset();

  Kind m_kind = Settings;
  std::int32_t m_classVersion = 0; /*!< first code 90 */
  UTF8STRING m_name; /*!< first code 1 (filename/preset/save name) */
  /* positional value capture */
  std::vector<std::int32_t> m_longs;  /*!< code 90 */
  std::vector<UTF8STRING> m_strings;  /*!< code 1 */
  std::vector<bool> m_bools;          /*!< code 290 */
  std::vector<std::int32_t> m_shorts; /*!< code 70 */
  std::vector<std::int32_t> m_bytes;  /*!< code 280 (RC) */
  std::vector<double> m_doubles;      /*!< code 40 */
  /* named fields finalized for the documented kinds */
  // Preset records retain the historical aliases: materials, texture sampling
  // and shadows use fogEnabled, fogBackgroundEnabled and environmentImageEnabled.
  // Environment records use the literal fog/image meanings. Preset image text
  // is the preview filename, not an environment map.
  bool m_fogEnabled = false;
  bool m_fogBackgroundEnabled = false;
  bool m_backfacesEnabled = false;
  bool m_environmentImageEnabled = false;
  UTF8STRING m_environmentImageFilename;
  UTF8STRING m_description;
  std::int32_t m_displayIndex = 0;
  bool m_hasPredefined = false;
  bool m_hasPredefinedPresent = false;
  int m_fogColorR = 0, m_fogColorG = 0, m_fogColorB = 0;
  double m_fogDensityNear = 0.0, m_fogDensityFar = 0.0;
  double m_fogDistanceNear = 0.0, m_fogDistanceFar = 0.0;
  std::int32_t m_procedure = 0;   /*!< Global: longs[1] */
  std::int32_t m_destination = 0; /*!< Global: longs[2] */

  //! Preserve an opaque modern render-settings body tail for same-version
  //! replay.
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

  //! Assign named fields from the captured vectors (after the parse loop).
  void finalize();

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  // Internal DXF decoder supplies string roles from the original subclass.
  // Roles:1 name,2 image/preview filename,4 description.8 selects the legacy,
  // markerless parseCode projection. No parser state is
  // added to installed models and native DWG finalization remains separate.
  bool parseDxfValue(int code, const std::unique_ptr<dxfReader>& reader,
                     unsigned stringRoles);
  std::size_t m_dxfRetainedStringVectorBytes{0u};
  std::size_t m_dxfRetainedNameBytes{0u};
  std::size_t m_dxfRetainedEnvironmentFilenameBytes{0u};
  std::size_t m_dxfRetainedDescriptionBytes{0u};
  std::vector<std::uint8_t> m_rawData;
  std::uint32_t m_rawDataBitSize = 0;
  bool m_rawDataValid = false;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
};

struct DRW_SectionGeometrySettings {
  DRW_SectionGeometrySettings() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_SectionGeometrySettings(
      std::int32_t initialNumGeometries,
      std::int32_t initialHexIndex = 0,
      std::int32_t initialFlags = 0,
      std::int32_t initialColor = 256,
      std::int32_t initialRgbColor = 0,
      bool initialHasRgbColor = false,
      UTF8STRING initialLayer = {},
      UTF8STRING initialLineType = {},
      double initialLineTypeScale = 1.0,
      UTF8STRING initialPlotStyle = {},
      std::int32_t initialLineWeight = -1,
      std::uint16_t initialFaceTransparency = 0,
      std::uint16_t initialEdgeTransparency = 0,
      std::uint16_t initialHatchType = 0,
      UTF8STRING initialHatchPattern = "SOLID",
      double initialHatchAngle = 0.0,
      double initialHatchSpacing = 1.0,
      double initialHatchScale = 1.0)
      : m_numGeometries(initialNumGeometries),
        m_hexIndex(initialHexIndex),
        m_flags(initialFlags),
        m_color(initialColor),
        m_rgbColor(initialRgbColor),
        m_hasRgbColor(initialHasRgbColor),
        m_layer(std::move(initialLayer)),
        m_lineType(std::move(initialLineType)),
        m_lineTypeScale(initialLineTypeScale),
        m_plotStyle(std::move(initialPlotStyle)),
        m_lineWeight(initialLineWeight),
        m_faceTransparency(initialFaceTransparency),
        m_edgeTransparency(initialEdgeTransparency),
        m_hatchType(initialHatchType),
        m_hatchPattern(std::move(initialHatchPattern)),
        m_hatchAngle(initialHatchAngle),
        m_hatchSpacing(initialHatchSpacing),
        m_hatchScale(initialHatchScale) {}

  std::int32_t m_numGeometries = 0;
  std::int32_t m_hexIndex = 0;
  std::int32_t m_flags = 0;
  std::int32_t m_color = 256;
  std::int32_t m_rgbColor = 0;
  bool m_hasRgbColor = false;
  UTF8STRING m_layer;
  UTF8STRING m_lineType;
  double m_lineTypeScale = 1.0;
  UTF8STRING m_plotStyle;
  std::int32_t m_lineWeight = -1;
  std::uint16_t m_faceTransparency = 0;
  std::uint16_t m_edgeTransparency = 0;
  std::uint16_t m_hatchType = 0;
  UTF8STRING m_hatchPattern = "SOLID";
  double m_hatchAngle = 0.0;
  double m_hatchSpacing = 1.0;
  double m_hatchScale = 1.0;
  // DWG CMC source details are appended so existing member offsets remain
  // stable.  The CMC is represented in DXF only by groups 62/420, so names
  // and source flags must be retained here for DWG replay and guarded when
  // projecting to that scalar DXF representation.
  std::uint8_t m_colorMethod = 0;
  std::uint8_t m_colorFlags = 0;
  std::uint16_t m_colorRawIndex = 0;
  UTF8STRING m_colorName;
  UTF8STRING m_colorBookName;

private:
  friend class DRW_Section;
  std::size_t m_dxfRetainedLayerBytes{0u};
  std::size_t m_dxfRetainedLineTypeBytes{0u};
  std::size_t m_dxfRetainedPlotStyleBytes{0u};
  std::size_t m_dxfRetainedHatchPatternBytes{0u};
};

struct DRW_SectionTypeSettings {
  DRW_SectionTypeSettings() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_SectionTypeSettings(
      std::int32_t initialType,
      std::int32_t initialGeneration = 0,
      std::int32_t initialNumSources = 0,
      std::vector<std::uint32_t> initialSourceHandles = {},
      std::uint32_t initialDestinationBlockHandle = 0,
      UTF8STRING initialDestinationFile = {},
      std::int32_t initialNumGeometrySettings = 0,
      std::vector<DRW_SectionGeometrySettings> initialGeometry = {})
      : m_type(initialType),
        m_generation(initialGeneration),
        m_numSources(initialNumSources),
        m_sourceHandles(std::move(initialSourceHandles)),
        m_destinationBlockHandle(initialDestinationBlockHandle),
        m_destinationFile(std::move(initialDestinationFile)),
        m_numGeometrySettings(initialNumGeometrySettings),
        m_geometry(std::move(initialGeometry)) {}

  std::int32_t m_type = 0;
  std::int32_t m_generation = 0;
  std::int32_t m_numSources = 0;
  std::vector<std::uint32_t> m_sourceHandles;
  std::uint32_t m_destinationBlockHandle = 0;
  UTF8STRING m_destinationFile;
  std::int32_t m_numGeometrySettings = 0;
  std::vector<DRW_SectionGeometrySettings> m_geometry;

private:
  friend class DRW_Section;
  std::size_t m_dxfRetainedDestinationFileBytes{0u};
};

//! Section objects: SECTION_MANAGER (live flag + section-object handle list)
//! and SECTION_SETTINGS (current type + bounded type/geometry settings). Body
//! handles are read after the common object handles and are retained in the
//! typed carriers; the raw object carrier still preserves same-version bytes.
class DRW_Section : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  enum Kind { Manager, Settings };
  static constexpr std::uint16_t kDwgClassNumManager = 1321;
  static constexpr std::uint16_t kDwgClassNumSettings = 1322;
  static constexpr std::int32_t kMaxSectionCount = 100000;
  static constexpr std::int32_t kMaxSectionTypeCount = 4;
  static constexpr std::int32_t kMaxSectionSourceCount = 100000;
  static constexpr std::int32_t kMaxSectionGeometryCount = 100000;
  static constexpr std::int32_t kMaxSectionGeometryEntryCount = 100000;

  DRW_Section() { reset(); }
  DRW_Section(const DRW_Section& o):
      DRW_TableEntry(o), m_kind(o.m_kind), m_isLive(o.m_isLive),
      m_sectionCount(o.m_sectionCount), m_sectionHandles(o.m_sectionHandles),
      m_classVersion(o.m_classVersion), m_sectionType(o.m_sectionType),
      m_generationOptions(o.m_generationOptions), m_currentType(o.m_currentType),
      m_typeCount(o.m_typeCount), m_types(o.m_types),
      m_sourceHandle(o.m_sourceHandle),
      m_destinationBlockHandle(o.m_destinationBlockHandle),
      m_destinationFileHandle(o.m_destinationFileHandle),
      m_destinationFile(o.m_destinationFile),
      m_dxfRetainedDestinationTextBytes(
          o.m_dxfRetainedDestinationTextBytes),
      m_dxfRetainedDestinationFileMirrorBytes(
          o.m_dxfRetainedDestinationFileMirrorBytes),
      m_dxfInBody(false),
      m_dxfTypeIndex(-1), m_dxfGeometryIndex(-1), m_settingsInts(),
      m_rawData(o.m_rawData), m_rawDataBitSize(o.m_rawDataBitSize),
      m_rawDataValid(o.m_rawDataValid), m_rawDataVersion(o.m_rawDataVersion) {
    tType = DRW::SECTIONOBJ;
  }
  DRW_Section& operator=(const DRW_Section& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_kind = o.m_kind;
      m_isLive = o.m_isLive;
      m_sectionCount = o.m_sectionCount;
      m_sectionHandles = o.m_sectionHandles;
      m_classVersion = o.m_classVersion;
      m_sectionType = o.m_sectionType;
      m_generationOptions = o.m_generationOptions;
      m_currentType = o.m_currentType;
      m_typeCount = o.m_typeCount;
      m_types = o.m_types;
      m_sourceHandle = o.m_sourceHandle;
      m_destinationBlockHandle = o.m_destinationBlockHandle;
      m_destinationFileHandle = o.m_destinationFileHandle;
      m_destinationFile = o.m_destinationFile;
      m_dxfRetainedDestinationTextBytes =
          o.m_dxfRetainedDestinationTextBytes;
      m_dxfRetainedDestinationFileMirrorBytes =
          o.m_dxfRetainedDestinationFileMirrorBytes;
      m_dxfInBody = false;
      m_dxfTypeIndex = -1;
      m_dxfGeometryIndex = -1;
      m_settingsInts.clear();
      m_rawData = o.m_rawData;
      m_rawDataBitSize = o.m_rawDataBitSize;
      m_rawDataValid = o.m_rawDataValid;
      m_rawDataVersion = o.m_rawDataVersion;
      tType = DRW::SECTIONOBJ;
    }
    return *this;
  }

  void reset() {
    const Kind kind = m_kind;
    tType = DRW::SECTIONOBJ;
    m_isLive = false;
    m_sectionCount = 0;
    m_sectionHandles.clear();
    m_classVersion = 0;
    m_sectionType = 0;
    m_generationOptions = 0;
    m_currentType = 0;
    m_typeCount = 0;
    m_types.clear();
    m_sourceHandle = 0;
    m_destinationBlockHandle = 0;
    m_destinationFileHandle = 0;
    m_destinationFile.clear();
    m_dxfRetainedDestinationTextBytes = 0u;
    m_dxfRetainedDestinationFileMirrorBytes = 0u;
    m_rawData.clear();
    m_rawDataBitSize = 0;
    m_rawDataValid = false;
    m_rawDataVersion = DRW::UNKNOWNV;
    m_dxfInBody = false;
    m_dxfTypeIndex = -1;
    m_dxfGeometryIndex = -1;
    m_settingsInts.clear();
    DRW_TableEntry::reset();
    m_kind = kind;
  }

  Kind m_kind = Manager;
  /* manager */
  bool m_isLive = false;                       /*!< code 70 */
  std::int32_t m_sectionCount = 0;             /*!< code 90 (manager) */
  std::vector<std::uint32_t> m_sectionHandles; /*!< body code 330 */
  /* settings */
  std::int32_t m_classVersion = 0;              /*!< ints[0] (90/91) */
  std::int32_t m_sectionType = 0;               /*!< ints[1] */
  std::int32_t m_generationOptions = 0;         /*!< ints[2] */
  std::int32_t m_currentType = 0;               /*!< DWG curr_type */
  std::int32_t m_typeCount = 0;                 /*!< DWG num_types (max 4) */
  std::vector<DRW_SectionTypeSettings> m_types; /*!< DWG type settings */
  std::uint32_t m_sourceHandle = 0;             /*!< DWG source handle */
  std::uint32_t m_destinationBlockHandle = 0;   /*!< code 331 */
  std::uint32_t m_destinationFileHandle = 0;    /*!< DWG destination file */
  UTF8STRING m_destinationFile;                 /*!< DWG destination file */

  //! Preserve an opaque modern SECTION body tail for same-version replay.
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

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

private:
  // Group 1 is retained in both the current type and this top-level mirror.
  std::size_t m_dxfRetainedDestinationTextBytes{0u};
  std::size_t m_dxfRetainedDestinationFileMirrorBytes{0u};
  bool m_dxfInBody = false;
  int m_dxfTypeIndex = -1;
  int m_dxfGeometryIndex = -1;
  std::vector<std::int32_t> m_settingsInts; /*!< settings: 90/91 accumulation */
  std::vector<std::uint8_t> m_rawData;
  std::uint32_t m_rawDataBitSize = 0;
  bool m_rawDataValid = false;
  DRW::Version m_rawDataVersion = DRW::UNKNOWNV;
};

//! DWG CMC companions for the scalar TABLESTYLE color fields.
//! A zero method denotes caller-authored/DXF-origin data that may be inferred.
struct DRW_TableStyleCmcColor {
  // m_rgb is meaningful as RGB only when m_method == 0xC2. For TABLESTYLE
  // CMC method 0xC8, nonnegative m_rgb stores the opaque low 24 bits of the
  // packed DWG color word so the original value can be replayed exactly.
  std::int32_t m_rgb = -1;
  UTF8STRING m_name;
  UTF8STRING m_bookName;
  std::uint8_t m_method = 0;
  std::uint8_t m_flags = 0;
  std::uint16_t m_reservedIndex = 0;

  //! Retain an otherwise unmodeled R2004+ CMC packed word for exact
  //! same-version replay. This is currently used only for TABLESTYLE's
  //! observed 0xC8 method; it carries no color semantics. This reuses m_rgb
  //! so the public struct layout remains unchanged.
  bool hasRawDwgPackedValue() const noexcept {
    return m_method == 0xC8u && m_rgb >= 0
        && m_rgb <= 0x00FFFFFF;
  }
  std::uint32_t rawDwgPackedValue() const noexcept {
    return (static_cast<std::uint32_t>(m_method) << 24u)
        | static_cast<std::uint32_t>(m_rgb);
  }
  void setRawDwgPackedValue(std::uint32_t value) noexcept {
    if ((value >> 24u) == 0xC8u)
        m_rgb = static_cast<std::int32_t>(value & 0x00FFFFFFu);
    else
        m_rgb = -1;
  }

private:
  friend class DRW_TableStyle;
  friend class DRW_CellStyleMap;
  std::size_t m_dxfRetainedNameBytes{0u};
  std::size_t m_dxfRetainedBookNameBytes{0u};
  bool m_dxfNamePresent{false};
  bool m_dxfBookNamePresent{false};
};

struct DRW_TableStyleBorder {
  int m_edgeFlags = 0;
  int m_propertyOverrideFlags = 0;
  int m_borderType = 0;
  int m_color = 0;
  int m_lineWeight = 0;
  std::uint32_t m_lineTypeHandle = 0;
  // Context-dependent wire integer: legacy row borders use visibility;
  // rich cell-style group 93 is invisibility (0 visible, 1 invisible).
  // Do not interpret this shared carrier as a universal semantic bool.
  int m_visible = 0;
  double m_doubleLineSpacing = 0.0;
  DRW_TableStyleCmcColor m_colorCmc;
};

struct DRW_TableStyleContentFormat {
  DRW_TableStyleContentFormat() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_TableStyleContentFormat(
      std::uint32_t initialPropertyOverrideFlags,
      std::uint32_t initialPropertyFlags = 0,
      int initialValueDataType = 0,
      int initialValueUnitType = 0,
      UTF8STRING initialValueFormatString = {},
      double initialRotation = 0.0,
      double initialBlockScale = 1.0,
      int initialCellAlignment = 0,
      int initialContentColor = 0,
      std::uint32_t initialTextStyleHandle = 0,
      double initialTextHeight = 0.0)
      : m_propertyOverrideFlags(initialPropertyOverrideFlags),
        m_propertyFlags(initialPropertyFlags),
        m_valueDataType(initialValueDataType),
        m_valueUnitType(initialValueUnitType),
        m_valueFormatString(std::move(initialValueFormatString)),
        m_rotation(initialRotation),
        m_blockScale(initialBlockScale),
        m_cellAlignment(initialCellAlignment),
        m_contentColor(initialContentColor),
        m_textStyleHandle(initialTextStyleHandle),
        m_textHeight(initialTextHeight) {}

  std::uint32_t m_propertyOverrideFlags = 0;
  std::uint32_t m_propertyFlags = 0;
  int m_valueDataType = 0;
  int m_valueUnitType = 0;
  UTF8STRING m_valueFormatString;
  double m_rotation = 0.0;
  double m_blockScale = 1.0;
  int m_cellAlignment = 0;
  int m_contentColor = 0;
  DRW_TableStyleCmcColor m_contentColorCmc;
  std::uint32_t m_textStyleHandle = 0;
  double m_textHeight = 0.0;

private:
  friend class DRW_TableStyle;
  friend class DRW_CellStyleMap;
  std::size_t m_dxfRetainedValueFormatBytes{0u};
};

struct DRW_TableStyleCellStyle {
  DRW_TableStyleCellStyle() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_TableStyleCellStyle(
      int initialType,
      bool initialHasData = false,
      std::uint32_t initialPropertyOverrideFlags = 0,
      std::uint32_t initialMergeFlags = 0,
      int initialBackgroundColor = 0,
      std::uint32_t initialContentLayout = 0,
      DRW_TableStyleContentFormat initialContentFormat = {},
      int initialMarginOverrideFlags = 0,
      double initialVerticalMargin = 0.0,
      double initialHorizontalMargin = 0.0,
      double initialBottomMargin = 0.0,
      double initialRightMargin = 0.0,
      double initialMarginHorizontalSpacing = 0.0,
      double initialMarginVerticalSpacing = 0.0,
      int initialId = 0,
      int initialStyleClass = 0,
      UTF8STRING initialName = {},
      std::vector<DRW_TableStyleBorder> initialBorders = {})
      : m_type(initialType),
        m_hasData(initialHasData),
        m_propertyOverrideFlags(initialPropertyOverrideFlags),
        m_mergeFlags(initialMergeFlags),
        m_backgroundColor(initialBackgroundColor),
        m_contentLayout(initialContentLayout),
        m_contentFormat(std::move(initialContentFormat)),
        m_marginOverrideFlags(initialMarginOverrideFlags),
        m_verticalMargin(initialVerticalMargin),
        m_horizontalMargin(initialHorizontalMargin),
        m_bottomMargin(initialBottomMargin),
        m_rightMargin(initialRightMargin),
        m_marginHorizontalSpacing(initialMarginHorizontalSpacing),
        m_marginVerticalSpacing(initialMarginVerticalSpacing),
        m_id(initialId),
        m_styleClass(initialStyleClass),
        m_name(std::move(initialName)),
        m_borders(std::move(initialBorders)) {}

  int m_type = 0;
  bool m_hasData = false;
  std::uint32_t m_propertyOverrideFlags = 0;
  std::uint32_t m_mergeFlags = 0;
  int m_backgroundColor = 0;
  DRW_TableStyleCmcColor m_backgroundColorCmc;
  std::uint32_t m_contentLayout = 0;
  DRW_TableStyleContentFormat m_contentFormat;
  int m_marginOverrideFlags = 0;
  double m_verticalMargin = 0.0;
  double m_horizontalMargin = 0.0;
  double m_bottomMargin = 0.0;
  double m_rightMargin = 0.0;
  double m_marginHorizontalSpacing = 0.0;
  double m_marginVerticalSpacing = 0.0;
  int m_id = 0;
  int m_styleClass = 0;
  UTF8STRING m_name;
  std::vector<DRW_TableStyleBorder> m_borders;

private:
  friend class DRW_TableStyle;
  friend class DRW_CellStyleMap;
  std::size_t m_dxfRetainedNameBytes{0u};
};

struct DRW_TableStyleRowStyle {
  DRW_TableStyleRowStyle() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_TableStyleRowStyle(
      std::uint32_t initialTextStyleHandle,
      double initialTextHeight = 0.0,
      int initialTextAlignment = 0,
      int initialTextColor = 0,
      int initialFillColor = 0,
      bool initialHasBackgroundColor = false,
      int initialValueDataType = 0,
      int initialValueUnitType = 0,
      UTF8STRING initialValueFormatString = {},
      std::vector<DRW_TableStyleBorder> initialBorders = {})
      : m_textStyleHandle(initialTextStyleHandle),
        m_textHeight(initialTextHeight),
        m_textAlignment(initialTextAlignment),
        m_textColor(initialTextColor),
        m_fillColor(initialFillColor),
        m_hasBackgroundColor(initialHasBackgroundColor),
        m_valueDataType(initialValueDataType),
        m_valueUnitType(initialValueUnitType),
        m_valueFormatString(std::move(initialValueFormatString)),
        m_borders(std::move(initialBorders)) {}

  UTF8STRING m_textStyleName;
  std::uint32_t m_textStyleHandle = 0;
  double m_textHeight = 0.0;
  int m_textAlignment = 0;
  int m_textColor = 0;
  int m_fillColor = 0;
  DRW_TableStyleCmcColor m_textColorCmc;
  DRW_TableStyleCmcColor m_fillColorCmc;
  bool m_hasBackgroundColor = false;
  int m_valueDataType = 0;
  int m_valueUnitType = 0;
  UTF8STRING m_valueFormatString;
  std::vector<DRW_TableStyleBorder> m_borders;

private:
  friend class DRW_TableStyle;
  std::uint16_t m_dxfFieldsPresent{0u};
  std::uint8_t m_dxfLineWeightMask{0u};
  std::uint8_t m_dxfVisibilityMask{0u};
  std::uint8_t m_dxfBorderColorMask{0u};
  std::size_t m_dxfRetainedTextStyleNameBytes{0u};
};

//! Class to handle TABLESTYLE (AcDbTableStyle) identity/core fields.
class DRW_TableStyle : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 509;

  DRW_TableStyle() { reset(); }
  void reset() {
    tType = DRW::TABLESTYLE;
    m_name.clear();
    m_dxfRetainedTableStyleNameBytes = 0u;
    m_dxfOriginalName.clear();
    m_dxfOriginalNameRaw.clear();
    m_dxfRetainedTableStyleOriginalNameBytes = 0u;
    m_dxfRetainedTableStyleRawNameBytes = 0u;
    m_dxfHasDescriptionBaseline = false;
    m_flowDirection = 0;
    m_flags = 0;
    m_horizontalCellMargin = 0.0;
    m_verticalCellMargin = 0.0;
    m_titleSuppressed = false;
    m_headerSuppressed = false;
    m_r24PrefixPresent = false;
    m_r24ClassVersion = 0;
    m_r24UnknownValue1 = 0;
    m_r24UnknownValue2 = 0;
    m_unknownHandle = 0;
    m_tableCellStyle = DRW_TableStyleCellStyle();
    m_rowStyles.clear();
    m_cellStyles.clear();
    m_subrecordRanges.clear();
    m_dxfCurrentRowStyle = -1;
    m_dxfCurrentBorder = -1;
    m_dxfColorTarget = DxfColorTarget::None;
    m_dxfNestedRowsValid = true;
    m_dxfSawTableStyleBody = false;
    m_dxfSawTableStyleHeader = false;
    m_dxfCoreFieldsPresent = 0u;
    m_dxfR24NestedStylesSeen = false;
    m_dxfR24NestedStylesValid = true;
    m_dxfR24NestedStylesComplete = false;
    m_dxfR24SourceVersion = DRW::UNKNOWNV;
    m_dxfR24Section = DxfR24Section::None;
    m_dxfR24FieldIndex = 0u;
    m_dxfR24StyleCount = 0u;
    m_dxfR24BorderCount = 0u;
    m_dxfR24BorderIndex = 0u;
    m_dxfR24ColorFieldsPresent = 0u;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDxfR24NestedStyle(int code,
                              const std::unique_ptr<dxfReader>& reader,
                              bool& handled);
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  LIBDXFRW_NODISCARD bool validateDwgPayload(DRW::Version version) const;
  LIBDXFRW_NODISCARD bool finalizeDxfNestedStyles() noexcept;
  LIBDXFRW_NODISCARD bool hasDxfDescriptionBaseline() const noexcept {
    return m_dxfHasDescriptionBaseline;
  }
  LIBDXFRW_NODISCARD const UTF8STRING& dxfOriginalDescription() const noexcept {
    return m_dxfOriginalName;
  }
  LIBDXFRW_NODISCARD const std::string& dxfOriginalDescriptionRaw() const noexcept {
    return m_dxfOriginalNameRaw;
  }
  UTF8STRING m_name;
  int m_flowDirection = 0;
  int m_flags = 0;
  double m_horizontalCellMargin = 0.0;
  double m_verticalCellMargin = 0.0;
  bool m_titleSuppressed = false;
  bool m_headerSuppressed = false;
  // R2013+ DWG prefix fields whose meanings are still undocumented. Retain
  // the source values so bounded output profiles can reject unqualified data.
  bool m_r24PrefixPresent = false;
  std::uint8_t m_r24ClassVersion = 0;
  std::int32_t m_r24UnknownValue1 = 0;
  std::int32_t m_r24UnknownValue2 = 0;
  std::uint32_t m_unknownHandle = 0;
  DRW_TableStyleCellStyle m_tableCellStyle;
  std::vector<DRW_TableStyleRowStyle> m_rowStyles;
  std::vector<DRW_TableStyleCellStyle> m_cellStyles;
  std::vector<DRW_DwgSubrecordRange> m_subrecordRanges;

private:
  enum class DxfR24Section : std::uint8_t {
    None,
    Table,
    Content,
    Margin,
    Border,
    Identity,
    Invalid
  };
  enum class DxfColorTarget : std::uint8_t {
    None,
    Text,
    Fill,
    Border,
    Background,
    Content
  };
  int m_dxfCurrentRowStyle{-1};
  int m_dxfCurrentBorder{-1};
  DxfColorTarget m_dxfColorTarget{DxfColorTarget::None};
  bool m_dxfNestedRowsValid{true};
  bool m_dxfSawTableStyleBody{false};
  bool m_dxfSawTableStyleHeader{false};
  std::uint16_t m_dxfCoreFieldsPresent{0u};
  bool m_dxfR24NestedStylesSeen{false};
  bool m_dxfR24NestedStylesValid{true};
  bool m_dxfR24NestedStylesComplete{false};
  DxfR24Section m_dxfR24Section{DxfR24Section::None};
  std::size_t m_dxfR24FieldIndex{0u};
  std::size_t m_dxfR24StyleCount{0u};
  std::size_t m_dxfR24BorderCount{0u};
  std::size_t m_dxfR24BorderIndex{0u};
  std::uint8_t m_dxfR24ColorFieldsPresent{0u};
  DRW::Version m_dxfR24SourceVersion{DRW::UNKNOWNV};
  std::size_t m_dxfRetainedTableStyleNameBytes{0u};
  UTF8STRING m_dxfOriginalName;
  std::string m_dxfOriginalNameRaw;
  std::size_t m_dxfRetainedTableStyleOriginalNameBytes{0u};
  std::size_t m_dxfRetainedTableStyleRawNameBytes{0u};
  bool m_dxfHasDescriptionBaseline{false};
};

//! Class to handle CELLSTYLEMAP (AcDbCellStyleMap).
class DRW_CellStyleMap : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class DwgCellStyleMapCandidateAccess;
public:
  DRW_CellStyleMap() { reset(); }
  void reset() {
    tType = DRW::CELLSTYLEMAP;
    m_cellStyles.clear();
    m_subrecordRanges.clear();
    m_dxfSection = DxfSection::None;
    m_dxfColorTarget = DxfColorTarget::None;
    m_dxfSawSubclass = false;
    m_dxfValid = true;
    m_dxfSawCount = false;
    m_dxfDeclaredCount = 0;
    m_dxfCompletedCount = 0;
    m_dxfCellStyleIds.clear();
    m_dxfCurrentStyle = -1;
    m_dxfCurrentBorder = -1;
    m_dxfTableFieldsPresent = 0;
    m_dxfContentFieldsPresent = 0;
    m_dxfGridFieldsPresent = 0;
    m_dxfIdentityFieldsPresent = 0;
    m_dxfColorFieldsPresent = 0;
    m_dxfMarginsRead = 0;
    m_dxfDeclaredBorderCount = 0;
    m_dxfBorderSlotsRead = 0;
    m_dxfSawContentMarker = false;
    m_dxfSawMarginMarker = false;
    m_dxfSawGridMarker = false;
    m_dxfSawTableEnd = false;
    m_dxfZeroGridEndExpected = false;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader>& reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  LIBDXFRW_NODISCARD bool validateDwgPayload(DRW::Version version) const;
  LIBDXFRW_NODISCARD bool finalizeDxf() const noexcept;
  std::vector<DRW_TableStyleCellStyle> m_cellStyles;
  std::vector<DRW_DwgSubrecordRange> m_subrecordRanges;

private:
  bool parseDwgImpl(DRW::Version version, dwgBuffer *buf,
                    std::uint32_t bs, bool legacyCandidate);
  enum class DxfSection : std::uint8_t {
    None,
    Table,
    Content,
    Margin,
    Grid,
    Identity
  };
  enum class DxfColorTarget : std::uint8_t {
    None,
    Background,
    Content,
    Border
  };
  DxfSection m_dxfSection{DxfSection::None};
  DxfColorTarget m_dxfColorTarget{DxfColorTarget::None};
  bool m_dxfSawSubclass{false};
  bool m_dxfValid{true};
  bool m_dxfSawCount{false};
  std::size_t m_dxfDeclaredCount{0};
  std::size_t m_dxfCompletedCount{0};
  std::set<int> m_dxfCellStyleIds;
  int m_dxfCurrentStyle{-1};
  int m_dxfCurrentBorder{-1};
  std::uint16_t m_dxfTableFieldsPresent{0};
  std::uint16_t m_dxfContentFieldsPresent{0};
  std::uint16_t m_dxfGridFieldsPresent{0};
  std::uint8_t m_dxfIdentityFieldsPresent{0};
  std::uint8_t m_dxfColorFieldsPresent{0};
  std::size_t m_dxfMarginsRead{0};
  std::size_t m_dxfDeclaredBorderCount{0};
  std::size_t m_dxfBorderSlotsRead{0};
  bool m_dxfSawContentMarker{false};
  bool m_dxfSawMarginMarker{false};
  bool m_dxfSawGridMarker{false};
  bool m_dxfSawTableEnd{false};
  bool m_dxfZeroGridEndExpected{false};
};

//! Class to handle Layout (ODA spec sec 19.4.85 fixed type 82)
/*!
 *  Minimal carrier for paperspace layouts; full field parsing pending.
 */
class DRW_Layout : public DRW_TableEntry {
  SETOBJFRIENDS
  friend class dxfLayout::Decoder;
public:
  static constexpr std::int32_t kMaxViewportCount = 10000;

  DRW_Layout() { reset(); }
  DRW_Layout(const DRW_Layout& o): DRW_TableEntry(o), m_dxfSubclass(0) {
    copyPersistentFields(o);
    tType = DRW::LAYOUT;
  }
  DRW_Layout& operator=(const DRW_Layout& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      copyPersistentFields(o);
      m_dxfSubclass = 0;
      tType = DRW::LAYOUT;
    }
    return *this;
  }
  void reset() {
    tType = DRW::LAYOUT;
    m_dxfRetainedTextBytes.fill(0u);
    // PlotSettings prefix
    pageSetupName.clear();
    printerConfig.clear();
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
    // Layout-specific
    name.clear();
    tabOrder = 0;
    layoutFlags = 0;
    ucsOrigin = DRW_Coord();
    limMinX = limMinY = limMaxX = limMaxY = 0.0;
    insPoint = DRW_Coord();
    ucsXAxis = DRW_Coord(1.0, 0.0, 0.0);
    ucsYAxis = DRW_Coord(0.0, 1.0, 0.0);
    elevation = 0.0;
    orthoViewType = 0;
    extMin = DRW_Coord();
    extMax = DRW_Coord();
    viewportCount = 0;
    // Handle refs
    plotViewHandle = dwgHandle{};
    shadePlotHandle = dwgHandle{};
    paperSpaceBlockRecordHandle = dwgHandle{};
    lastActiveViewportHandle = dwgHandle{};
    baseUcsHandle = dwgHandle{};
    namedUcsHandle = dwgHandle{};
    viewportHandles.clear();
    m_dxfSubclass = 0;
    DRW_TableEntry::reset();
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;
  //! Transient DXF-parse state: which 100-subclass we are in
  //! (0 = AcDbPlotSettings prefix, 1 = AcDbLayout). Disambiguates the
  //! codes 1/70/76/330 that appear in both subclasses.
  int m_dxfSubclass = 0;
  // Retained logical bytes for the five embedded PlotSettings strings and
  // the subclass-scoped Layout name; public mutation and DWG are outside this
  // DXF parse-accounting scope.
  std::array<std::size_t, 6> m_dxfRetainedTextBytes{};

private:
  void copyPersistentFields(const DRW_Layout& o) {
    m_dxfRetainedTextBytes = o.m_dxfRetainedTextBytes;
    pageSetupName = o.pageSetupName;
    printerConfig = o.printerConfig;
    plotLayoutFlags = o.plotLayoutFlags;
    marginLeft = o.marginLeft;
    marginBottom = o.marginBottom;
    marginRight = o.marginRight;
    marginTop = o.marginTop;
    paperWidth = o.paperWidth;
    paperHeight = o.paperHeight;
    paperSize = o.paperSize;
    plotOriginX = o.plotOriginX;
    plotOriginY = o.plotOriginY;
    paperUnits = o.paperUnits;
    plotRotation = o.plotRotation;
    plotType = o.plotType;
    windowMinX = o.windowMinX;
    windowMinY = o.windowMinY;
    windowMaxX = o.windowMaxX;
    windowMaxY = o.windowMaxY;
    plotViewName = o.plotViewName;
    realWorldUnits = o.realWorldUnits;
    drawingUnits = o.drawingUnits;
    currentStyleSheet = o.currentStyleSheet;
    scaleType = o.scaleType;
    scaleFactor = o.scaleFactor;
    paperImageOriginX = o.paperImageOriginX;
    paperImageOriginY = o.paperImageOriginY;
    shadePlotMode = o.shadePlotMode;
    shadePlotResLevel = o.shadePlotResLevel;
    shadePlotCustomDPI = o.shadePlotCustomDPI;
    layoutFlags = o.layoutFlags;
    tabOrder = o.tabOrder;
    ucsOrigin = o.ucsOrigin;
    limMinX = o.limMinX;
    limMinY = o.limMinY;
    limMaxX = o.limMaxX;
    limMaxY = o.limMaxY;
    insPoint = o.insPoint;
    ucsXAxis = o.ucsXAxis;
    ucsYAxis = o.ucsYAxis;
    elevation = o.elevation;
    orthoViewType = o.orthoViewType;
    extMin = o.extMin;
    extMax = o.extMax;
    viewportCount = o.viewportCount;
    plotViewHandle = o.plotViewHandle;
    shadePlotHandle = o.shadePlotHandle;
    paperSpaceBlockRecordHandle = o.paperSpaceBlockRecordHandle;
    lastActiveViewportHandle = o.lastActiveViewportHandle;
    baseUcsHandle = o.baseUcsHandle;
    namedUcsHandle = o.namedUcsHandle;
    viewportHandles = o.viewportHandles;
  }

public:
  // PlotSettings prefix per ODA §20.4.84 (the LAYOUT object embeds these
  // inline)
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
  // Layout-specific fields
  int layoutFlags;     /*!< code 70, BS */
  int tabOrder;        /*!< code 71, BL */
  DRW_Coord ucsOrigin; /*!< code 13, 3BD */
  double limMinX;      /*!< code 10, 2RD */
  double limMinY;
  double limMaxX; /*!< code 11, 2RD */
  double limMaxY;
  DRW_Coord insPoint; /*!< code 12, 3BD */
  DRW_Coord ucsXAxis; /*!< code 16, 3BD */
  DRW_Coord ucsYAxis; /*!< code 17, 3BD */
  double elevation;   /*!< code 146, BD */
  int orthoViewType;  /*!< code 76, BS — orthographic view type of UCS */
  DRW_Coord extMin;   /*!< code 14, 3BD — layout extent min */
  DRW_Coord extMax;   /*!< code 15, 3BD — layout extent max */
  std::int32_t viewportCount; /*!< BL — viewport count (R2004+) */
  // Handle refs (the common parentHandle is on DRW_TableEntry)
  dwgHandle plotViewHandle;                   /*!< code 6 (R2004+) */
  dwgHandle shadePlotHandle;                  /*!< code 333 (R2007+) */
  dwgHandle paperSpaceBlockRecordHandle;      /*!< code 330 */
  dwgHandle lastActiveViewportHandle;         /*!< code 331 */
  dwgHandle baseUcsHandle;                    /*!< code 346 */
  dwgHandle namedUcsHandle;                   /*!< code 345 */
  std::vector<std::uint32_t> viewportHandles; /*!< viewport handles (R2004+) */
};

//! One parallel line element within a MLineStyle (ODA §19.4.73).
struct DRW_MLineElement {
  DRW_MLineElement() = default;
  // Preserve the field order used by LibreCAD's aggregate initializer.
  DRW_MLineElement(double initialOffset, int initialColor = 256,
                   int initialColor24 = -1, int initialLinetypeIndex = -1,
                   std::uint32_t initialLinetypeHandle = 0,
                   UTF8STRING initialLinetype = UTF8STRING())
      : offset(initialOffset), color(initialColor), color24(initialColor24),
        linetypeIndex(initialLinetypeIndex), linetypeHandle(initialLinetypeHandle),
        linetype(std::move(initialLinetype)) {}

  double offset = 0.0; /*!< BD — perpendicular offset from centerline */
  int color = 256;     /*!< CMC index — 256 = ByLayer */
  int color24 = -1;    /*!< true-color RGB (-1 = none) */
  std::uint8_t colorMethod = 0; /*!< CMC method byte; 0 means infer for authored data */
  std::uint8_t colorFlags = 0; /*!< raw CMC name/book flag byte */
  UTF8STRING colorName; /*!< CMC color name (DWG only) */
  UTF8STRING colorBookName; /*!< CMC color-book name (DWG only) */
  int linetypeIndex =
      -1; /*!< BSd inline lt index PRE-R2018 (DXF 6); -1 = unset.
           *   R2018+ uses linetypeHandle instead (0B.4b). */
  std::uint32_t linetypeHandle = 0; /*!< H — linetype object reference */
  UTF8STRING linetype;              /*!< resolved linetype name (DXF 6) */
  //! Raw R2004+ CMC BS index. Nonzero source values are retained but not writable.
  std::uint16_t colorDwgIndex = 0u;

private:
  friend class DRW_MLineStyle;
  std::size_t m_dxfRetainedLinetypeBytes{0u};
};

//! Class to handle MLineStyle (ODA spec sec 19.4.73 fixed type 73)
/*!
 *  Carrier for multiline styles. Per-line `elements` define each parallel
 *  line's offset, color and linetype. The MLINE entity references this
 *  style by handle; entries are populated in addMLineStyle on import.
 */
class DRW_MLineStyle : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  DRW_MLineStyle() { reset(); }
  void reset() {
    tType = DRW::MLINESTYLE;
    flags = 0;
    startAngle = endAngle = 0.0;
    fillColor = 256;
    fillColor24 = -1;
    fillColorMethod = 0;
    fillColorFlags = 0;
    fillColorDwgIndex = 0u;
    fillColorName.clear();
    fillColorBookName.clear();
    name.clear();
    description.clear();
    m_dxfRetainedDescriptionBytes = 0u;
    elements.clear();
    dxfDeclaredElementCount = -1;
    dxfElementCountSeen = false;
    dxfStyleFieldsSeen = 0u;
    dxfElementFieldMasks.clear();
    m_linetypeHandleSpans.clear();
    DRW_TableEntry::reset();
  }
  LIBDXFRW_NODISCARD bool validateDxfRecord() const noexcept;

protected:
  // DXF cap-angle defaults differ from the historical API/DWG reset contract.
  // No fields or virtuals are added; each DXF record starts independently.
  void resetDxf() {
    reset();
    startAngle = endAngle = 90.0;
  }
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  int flags;              /*!< style flags (BS) */
  double startAngle;      /*!< start angle in degrees (DXF/API); DWG stores radians */
  double endAngle;        /*!< end angle in degrees (DXF/API); DWG stores radians */
  UTF8STRING description; /*!< description (TV / DXF 3) */
  int fillColor = 256;    /*!< CMC fill color / DXF 62 (256 = ByLayer) */
  int fillColor24 = -1;   /*!< DWG CMC RGB (-1 = absent; not mapped by DXF MLINESTYLE) */
  std::uint8_t fillColorMethod = 0; /*!< DWG CMC method byte; 0 means infer */
  std::uint8_t fillColorFlags = 0; /*!< raw DWG CMC name/book flag byte */
  UTF8STRING fillColorName; /*!< DWG CMC color name */
  UTF8STRING fillColorBookName; /*!< DWG CMC color-book name */
  std::vector<DRW_MLineElement> elements;
  //! Raw R2004+ CMC BS index. Nonzero source values are retained but not writable.
  std::uint16_t fillColorDwgIndex = 0u;

private:
  int dxfDeclaredElementCount = -1;
  bool dxfElementCountSeen = false;
  // Bit mask for singleton DXF fields: flags, description, fill color,
  // start angle and end angle. Element tuples have their own per-item masks.
  std::uint8_t dxfStyleFieldsSeen = 0u;
  std::vector<std::uint8_t> dxfElementFieldMasks;
  // Logical bytes retained by DXF-parsed description text only.
  std::size_t m_dxfRetainedDescriptionBytes {0u};
  // Ordered per-element R2018+ linetype handle spans from the DWG handle
  // stream. Empty for versions that store linetype indices inline.
  std::vector<DRW_DwgSubrecordRange> m_linetypeHandleSpans;

public:
  LIBDXFRW_NODISCARD const std::vector<DRW_DwgSubrecordRange>&
  getLinetypeHandleSpans() const noexcept { return m_linetypeHandleSpans; }
};

//! Class to handle MLEADERSTYLE (ODA spec §20.4.87, AcDbMLeaderStyle).
/*!
 *  MLEADER style dictionary entry.  Lives under the root ACAD_MLEADERSTYLE
 *  dictionary; each MLEADER entity carries a style handle that resolves to
 *  one of these.  Override flags on the MLEADER (BL 90) shadow individual
 *  fields here.
 */
class DRW_MLeaderStyle : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 504;
  //! Validate a represented MLEADERSTYLE DXF integer field.
  LIBDXFRW_NODISCARD static bool isValidDxfIntegerValue(
      int code, std::int32_t value) noexcept;

  DRW_MLeaderStyle() { reset(); }
  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::MLEADERSTYLE;
    styleVersion = 2;
    contentType = 2;
    drawMLeaderOrder = 0;
    drawLeaderOrder = 0;
    maxLeaderPoints = 0;
    firstSegmentAngle = 0.0;
    secondSegmentAngle = 0.0;
    leaderType = 1;
    leaderColor = 0;
    leaderColorRgb = -1;
    leaderColorName.clear();
    leaderColorBookName.clear();
    leaderColorDwgMethod = 0;
    leaderColorDwgFlags = 0;
    leaderColorDwgIndex = 0;
    leaderColorDwgMetadataPresent = false;
    leaderLineTypeHandle = {};
    leaderLineWeight = 0;
    landingEnabled = true;
    landingGap = 0.0;
    autoIncludeLanding = true;
    landingDistance = 0.0;
    description.clear();
    arrowHeadBlockHandle = {};
    arrowHeadSize = 0.0;
    textDefault.clear();
    textStyleHandle = {};
    leftAttachment = 0;
    rightAttachment = 0;
    textAngleType = 0;
    textAlignmentType = 0;
    textColor = 0;
    textColorRgb = -1;
    textColorName.clear();
    textColorBookName.clear();
    textColorDwgMethod = 0;
    textColorDwgFlags = 0;
    textColorDwgIndex = 0;
    textColorDwgMetadataPresent = false;
    textHeight = 0.0;
    textFrameEnabled = false;
    alwaysAlignTextLeft = false;
    alignSpace = 0.0;
    blockHandle = {};
    blockColor = 0;
    blockColorRgb = -1;
    blockColorName.clear();
    blockColorBookName.clear();
    blockColorDwgMethod = 0;
    blockColorDwgFlags = 0;
    blockColorDwgIndex = 0;
    blockColorDwgMetadataPresent = false;
    m_dwgHandleFieldSpans.clear();
    blockScale = DRW_Coord(1, 1, 1);
    blockScaleEnabled = false;
    blockRotation = 0.0;
    blockRotationEnabled = false;
    blockConnectionType = 0;
    scaleFactor = 1.0;
    propertyChanged = false;
    isAnnotative = false;
    breakSize = 0.0;
    attachmentDirection = 0;
    topAttachment = 0;
    bottomAttachment = 0;
    textExtended = false;
    m_dxfRetainedTextBytes.fill(0u);
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  LIBDXFRW_NODISCARD bool validateDwgPayload(DRW::Version version) const;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

  /* Per §20.4.87.  Names follow the spec column for traceability. */
  std::uint16_t styleVersion = 2; /*!< code 179, R2010+ */
  std::uint16_t contentType =
      2; /*!< code 170: 0=None,1=Block,2=MText,3=Tolerance */
  std::uint16_t drawMLeaderOrder =
      0; /*!< code 171: 0=content first,1=leader head first */
  std::uint16_t drawLeaderOrder = 0;     /*!< code 172 */
  std::int32_t maxLeaderPoints = 0;      /*!< code 90 */
  double firstSegmentAngle = 0.0;        /*!< code 40 (radians) */
  double secondSegmentAngle = 0.0;       /*!< code 41 (radians) */
  std::uint16_t leaderType = 1;          /*!< code 173 */
  int leaderColor = 0;                   /*!< code 91 (CMC) */
  dwgHandle leaderLineTypeHandle{};      /*!< code 340 (handle stream) */
  std::int32_t leaderLineWeight = 0;     /*!< code 92 */
  bool landingEnabled = true;            /*!< code 290 */
  double landingGap = 0.0;               /*!< code 42 */
  bool autoIncludeLanding = true;        /*!< code 291 */
  double landingDistance = 0.0;          /*!< code 43 */
  UTF8STRING description;                /*!< code 3 */
  dwgHandle arrowHeadBlockHandle{};      /*!< code 341 */
  double arrowHeadSize = 0.0;            /*!< code 44 */
  UTF8STRING textDefault;                /*!< code 300 */
  dwgHandle textStyleHandle{};           /*!< code 342 */
  std::uint16_t leftAttachment = 0;      /*!< code 174 */
  std::uint16_t rightAttachment = 0;     /*!< code 178 */
  std::uint16_t textAngleType = 0;       /*!< code 175 (R2010+) */
  std::uint16_t textAlignmentType = 0;   /*!< code 176 */
  int textColor = 0;                     /*!< code 93 */
  double textHeight = 0.0;               /*!< code 45 */
  bool textFrameEnabled = false;         /*!< code 292 */
  bool alwaysAlignTextLeft = false;      /*!< code 297 */
  double alignSpace = 0.0;               /*!< code 46 */
  dwgHandle blockHandle{};               /*!< code 343 */
  int blockColor = 0;                    /*!< code 94 */
  DRW_Coord blockScale{1, 1, 1};         /*!< code 47/49/140 */
  bool blockScaleEnabled = false;        /*!< code 293 */
  double blockRotation = 0.0;            /*!< code 141 (radians) */
  bool blockRotationEnabled = false;     /*!< code 294 */
  std::uint16_t blockConnectionType = 0; /*!< code 177 */
  double scaleFactor = 1.0;              /*!< code 142 */
  bool propertyChanged = false;          /*!< code 295 */
  bool isAnnotative = false;             /*!< code 296 */
  double breakSize = 0.0;                /*!< code 143 */
  /* R2010+ */
  std::uint16_t attachmentDirection = 0; /*!< code 271 */
  std::uint16_t topAttachment = 0;       /*!< code 273 */
  std::uint16_t bottomAttachment = 0;    /*!< code 272 */
  bool textExtended = false;             /*!< code 298, R2013+ */

private:
  // Logical bytes retained by DXF-parsed description/default text only.
  std::array<std::size_t, 2> m_dxfRetainedTextBytes{};

public:
  // R2004+ DWG truecolor companions for the three CMC-valued style fields.
  // Appended after existing state to preserve all earlier member offsets.
  std::int32_t leaderColorRgb = -1;
  std::int32_t textColorRgb = -1;
  std::int32_t blockColorRgb = -1;
  UTF8STRING leaderColorName;
  UTF8STRING leaderColorBookName;
  UTF8STRING textColorName;
  UTF8STRING textColorBookName;
  UTF8STRING blockColorName;
  UTF8STRING blockColorBookName;
  // Raw DWG CMC method bytes. Zero means infer for authored/DXF-origin data.
  std::uint8_t leaderColorDwgMethod = 0;
  std::uint8_t textColorDwgMethod = 0;
  std::uint8_t blockColorDwgMethod = 0;
  std::uint8_t leaderColorDwgFlags = 0;
  std::uint16_t leaderColorDwgIndex = 0;
  bool leaderColorDwgMetadataPresent = false;
  std::uint8_t textColorDwgFlags = 0;
  std::uint16_t textColorDwgIndex = 0;
  bool textColorDwgMetadataPresent = false;
  std::uint8_t blockColorDwgFlags = 0;
  std::uint16_t blockColorDwgIndex = 0;
  bool blockColorDwgMetadataPresent = false;
  // Bounded R2010+ body handle fields captured from §20.4.87.
  std::vector<DRW_DwgSubrecordRange> m_dwgHandleFieldSpans;
};

//! Class to handle DBCOLOR (AcDbColor), a custom OBJECT class (§20.4).
/*!
 *  Named/true-color reference target. R2004+ entities with the ENC flag bit
 *  0x40 set carry a hard-pointer handle to one of these instead of an inline
 *  RGB value. Holds the resolved RGB plus the optional book/color names.
 *
 *  Layout (libreDWG dwg2.spec:2404-2408):
 *    - Common entity preamble
 *    - FIELD_CMC color  : §2.7 CMC = BS index, BL rgb (high byte = method),
 *                          RC method-byte, optional TV color name (bit 1),
 *                          optional TV book name (bit 2)
 *    - START_OBJECT_HANDLE_STREAM  (parent dictionary, reactors, xdic)
 */
class DRW_DbColor : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  // 1004 is libdxfrw's semantic dispatch token.  On disk DBCOLOR is an
  // unstable/custom class and uses a file-local CLASSES ordinal instead.
  static constexpr std::uint16_t kDwgType = 1004;
  static constexpr std::uint16_t kDwgClassNum = 563;

  DRW_DbColor() { reset(); }
  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::DBCOLOR;
    rgb = -1;
    colorIndex = 0;
    colorMethod = 0;
    colorDwgFlags = 0u;
    colorDwgIndex = 0u;
    colorDwgMetadataPresent = false;
    name.clear();
    bookName.clear();
    m_dxfRetainedBookNameBytes = 0u;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  int rgb = -1; /*!< 24-bit RGB value, code 420 (or -1 if not RGB type) */
  std::uint16_t colorIndex = 0; /*!< ACI fallback when method=0xC3, code 62 */
  std::uint8_t colorMethod =
      0;               /*!< 0xC0 ByLayer / 0xC1 ByBlock / 0xC2 RGB / 0xC3 ACI */
  UTF8STRING bookName; /*!< color book name, code 430 prefix */
  // name (inherited from DRW_TableEntry) is the entry name within the book
  // Appended R2004+ source-wire provenance for the DBCOLOR CMC.
  std::uint8_t colorDwgFlags = 0u;
  std::uint16_t colorDwgIndex = 0u;
  bool colorDwgMetadataPresent = false;

  // Group 62 can accompany true color, and zero is a meaningful explicit
  // fallback. DWG CMC indices do not imply that a DXF group 62 was present.
  LIBDXFRW_NODISCARD bool hasDxfColorIndex() const noexcept {
    return (m_dxfRetainedBookNameBytes & kDxfColorIndexPresent) != 0u;
  }
  void setDxfColorIndex(std::uint16_t value) noexcept {
    colorIndex = value;
    m_dxfRetainedBookNameBytes |= kDxfColorIndexPresent;
  }
  void clearDxfColorIndexPresence() noexcept {
    m_dxfRetainedBookNameBytes &= ~kDxfColorIndexPresent;
  }

private:
  // This unused high bit stores group-62 presence without changing the public
  // class layout. It is masked before passing the low-bit byte count to the
  // shared retained-string budget; copy/move/reset preserve the two parts.
  static constexpr std::size_t kDxfColorIndexPresent = std::size_t{1}
      << (std::numeric_limits<std::size_t>::digits - 1u);
  std::size_t m_dxfRetainedBookNameBytes{0u};
};

//! Class to handle SCALE (AcDbScale) — annotation-scale entry, custom-class
//! object.
/*!
 *  Lives in the OBJECTS section under the named-object-dictionary
 *  ACAD_SCALELIST. Each entry maps a scale name like "1:48" to a
 *  paper-units / drawing-units ratio that consumers (MTEXT, MLEADER,
 *  DIMENSION, ATTRIB) reference via their AcDbAnnotScaleObjectContextData
 *  per-scale ctx data.  ODA spec §20.4.93; libreDWG dwg2.spec:1195-1203
 *  (DWG_OBJECT (SCALE)).
 *
 *  Body fields after the AcDbScale subclass marker:
 *    BS  flag           always 0
 *    TV  name           e.g., "1:48"
 *    BD  paperUnits     numerator (paper space)
 *    BD  drawingUnits   denominator (drawing/model space)
 *    B   isUnitScale    true when ratio is 1:1
 *
 *  Scale factor used at render time = drawingUnits / paperUnits
 *  (e.g., "1:48" → drawingUnits=48, paperUnits=1 → factor=48).
 */
class DRW_Scale : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 508;

  DRW_Scale() { tType = DRW::SCALE; }

  double scaleFactor() const {
    return paperUnits == 0.0 ? 1.0 : drawingUnits / paperUnits;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr) const;

public:
  std::uint16_t flag = 0;    /*!< unknown field; ODA writes 0, code 70 */
  double paperUnits = 1.0;   /*!< numerator,  code 140 */
  double drawingUnits = 1.0; /*!< denominator, code 141 */
  bool isUnitScale = false;  /*!< true for the 1:1 entry, code 290 */
  // name (inherited from DRW_TableEntry) carries the user-visible label, code
  // 300
};

//! Standalone AcDb*ObjectContextData shell (annotation-scale context metadata).
/*!
 *  These OBJECTS records carry per-annotation-scale overrides for visible
 *  entities (TEXT/MTEXT/DIMENSION/etc.). LibreCAD has no annotation-scale
 *  renderer yet, so this parser deliberately captures metadata only and leaves
 *  raw bytes replayable through DRW_UnsupportedObject. The stable common
 *  scaffold is AcDbObjectContextData:
 *    BS classVersion, then for R2010+ B hasFileToExtensionDictionary,
 *    B defaultFlag, handle stream ... scaleHandle.
 *
 *  Text, dimension, leader, block-reference, and FCF families are decoded far
 *  enough to expose their stable placement/scale links. MLeader contexts keep
 *  their class/default shell typed while their version-specific body remains
 *  raw-preserved.
 */
class DRW_ObjectContextData : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  enum class Kind {
    Unknown,
    AnnotScale,
    Text,
    MText,
    MTextAttribute,
    OrdinateDimension,
    AlignedDimension,
    AngularDimension,
    RadialDimension,
    LargeRadialDimension,
    DiameterDimension,
    Leader,
    BlockReference,
    Fcf,
    MLeader
  };

  explicit DRW_ObjectContextData(const UTF8STRING &recordName = UTF8STRING(),
                                 Kind kind = Kind::Unknown)
      : m_recordName(recordName), m_kind(kind) {
    reset();
  }

  bool isTextFamily() const {
    return m_kind == Kind::Text || m_kind == Kind::MText ||
           m_kind == Kind::MTextAttribute;
  }
  bool isDimensionFamily() const {
    return m_kind == Kind::OrdinateDimension ||
           m_kind == Kind::AlignedDimension ||
           m_kind == Kind::AngularDimension ||
           m_kind == Kind::RadialDimension ||
           m_kind == Kind::LargeRadialDimension ||
           m_kind == Kind::DiameterDimension;
  }

protected:
  void reset();
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;

public:
  UTF8STRING m_recordName;
  Kind m_kind = Kind::Unknown;
  std::uint16_t m_classVersion = 0;
  bool m_hasFileToExtensionDictionary = true;
  bool m_defaultFlag = false;
  std::uint32_t m_scaleHandle = 0;
  std::uint32_t m_blockHandle = 0; /*!< dimension contexts only */
  std::uint32_t m_annotatedHandle =
      0; /*!< common owner/annotated object handle */

  // Text/MTEXT placement subset.
  std::uint16_t m_horizontalMode = 0;
  std::int32_t m_attachment = 0;
  double m_rotation = 0.0;
  DRW_Coord m_insertionPoint;
  DRW_Coord m_alignmentPoint;
  DRW_Coord m_xAxisDir{1.0, 0.0, 0.0};
  double m_rectangleWidth = 0.0;
  double m_rectangleHeight = 0.0;
  double m_extentsWidth = 0.0;
  double m_extentsHeight = 0.0;

  // MText object-context column data.  The DWG body carries the declared
  // count even when the context uses automatic height; keep the bounded
  // decoded count and only materialize explicit column heights.
  std::int32_t m_columnType = 0;
  std::int32_t m_columnHeightCount = 0;
  std::int32_t m_fragmentCount = 0;
  double m_columnWidth = 0.0;
  double m_columnGutter = 0.0;
  bool m_columnAutoHeight = false;
  bool m_columnFlowReversed = false;
  std::vector<double> m_columnHeights;

  // Embedded annotation scale carried by MTEXTATTRIBUTE contexts.
  bool m_embeddedScaleEnabled = false;
  std::uint16_t m_embeddedScaleFlag = 0;
  UTF8STRING m_embeddedScaleName;
  double m_embeddedScalePaperUnits = 1.0;
  double m_embeddedScaleDrawingUnits = 1.0;
  bool m_embeddedScaleUnitScale = false;

  // Dimension-family common context subset.
  DRW_Coord m_definitionPoint;
  bool m_isDefaultTextLocation = false;
  double m_textRotation = 0.0;
  bool m_unknown293 = false;
  bool m_dimTofl = false;
  bool m_dimOsxd = false;
  bool m_dimAtFit = false;
  bool m_dimTix = false;
  bool m_dimTMove = false;
  std::uint8_t m_overrideCode = 0;
  bool m_hasArrow2 = false;
  bool m_flipArrow2 = false;
  bool m_flipArrow1 = false;
  DRW_Coord m_featureLocationPoint; /*!< ordinate dimensions only */
  DRW_Coord m_leaderEndpoint;       /*!< ordinate dimensions only */

  // Leader context subset (LEADEROBJECTCONTEXTDATA).
  std::vector<DRW_Coord> m_leaderPoints;
  bool m_leaderUnknown290 = false;
  DRW_Coord m_leaderXDir{1.0, 0.0, 0.0};
  DRW_Coord m_leaderInsertionOffset;
  DRW_Coord m_leaderEndpointProjection;

  // Block-reference context subset (BLKREFOBJECTCONTEXTDATA).
  double m_blkRefRotation = 0.0;
  DRW_Coord m_blkRefInsertionPoint;
  DRW_Coord m_blkRefScale{1.0, 1.0, 1.0};

  // FCF context subset (FCFOBJECTCONTEXTDATA).
  DRW_Coord m_fcfLocation;
  DRW_Coord m_fcfHorizontalDirection{1.0, 0.0, 0.0};
};

struct DRW_DimensionAssociationOsnapRef {
  UTF8STRING m_className;
  std::uint8_t m_objectOsnapType = 0;
  // Preserve the original three-field aggregate prefix used by downstream
  // consumers: class name, OSNAP type, then the primary object handle.
  std::uint32_t m_objectHandle = 0;
  bool m_hasObjectOsnapType = false;
  // DIMASSOC may identify a main geometric object through multiple handles.
  // Keep the first value mirrored in m_objectHandle for source compatibility
  // with existing clients that consume the historical scalar field.
  std::vector<std::uint32_t> m_objectHandles;
  bool m_hasSubentType = false;
  std::int32_t m_subentType = 0;
  bool m_hasGsMarker = false;
  std::int32_t m_gsMarker = 0;
  bool m_hasNearParameter = false;
  double m_nearParameter = 0.0;
  bool m_hasOsnapPoint = false;
  DRW_Coord m_osnapPoint;
  bool m_hasLastPointRef = false;
  std::int32_t m_lastPointRef = 0;
  bool m_hasIntersectionObjectHandle = false;
  std::uint32_t m_intersectionObjectHandle = 0;
  bool m_hasIntersectionSubentType = false;
  std::int32_t m_intersectionSubentType = 0;
  bool m_hasIntersectionGsMarker = false;
  std::int32_t m_intersectionGsMarker = 0;
  // DXF groups 301/302 carry serialized XREF-database handle text. Keep the
  // exact value opaque: these are not host-drawing handles and must not pass
  // through the local handle resolver/remapper.
  bool m_hasXrefObjectHandleString = false;
  std::string m_xrefObjectHandleString;
  std::size_t m_dxfRetainedXrefObjectHandleStringBytes{0u};
  bool m_hasIntersectionXrefObjectHandleString = false;
  std::string m_intersectionXrefObjectHandleString;
  std::size_t m_dxfRetainedIntersectionXrefObjectHandleStringBytes{0u};
  std::size_t m_dxfRetainedClassNameBytes{0u};
  // Parser-only component presence catches incomplete/duplicate WCS tuples.
  // A complete point is represented by m_hasOsnapPoint and m_osnapPoint.
  std::uint8_t m_dxfPointComponentMask = 0;
};

//! Shell parser for DIMASSOC (AcDbDimAssoc) associative dimension metadata.
class DRW_DimensionAssociation : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 526;

  DRW_DimensionAssociation() { reset(); }
  DRW_DimensionAssociation(const DRW_DimensionAssociation& o):
      DRW_TableEntry(o), m_dimensionHandle(o.m_dimensionHandle),
      m_associativityFlags(o.m_associativityFlags),
      m_isTransSpace(o.m_isTransSpace),
      m_rotatedDimensionType(o.m_rotatedDimensionType),
      m_osnapRefs(o.m_osnapRefs),
      m_hasUnrepresentableDetail(o.m_hasUnrepresentableDetail),
      m_dxfInBody(false), m_dxfSeenBodyFields(0) {
    tType = o.tType;
  }
  DRW_DimensionAssociation& operator=(const DRW_DimensionAssociation& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_dimensionHandle = o.m_dimensionHandle;
      m_associativityFlags = o.m_associativityFlags;
      m_isTransSpace = o.m_isTransSpace;
      m_rotatedDimensionType = o.m_rotatedDimensionType;
      m_osnapRefs = o.m_osnapRefs;
      m_hasUnrepresentableDetail = o.m_hasUnrepresentableDetail;
      m_dxfInBody = false;
      m_dxfSeenBodyFields = 0;
      tType = o.tType;
    }
    return *this;
  }

  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::DIMASSOC;
    m_dimensionHandle = 0;
    m_associativityFlags = 0;
    m_isTransSpace = false;
    m_rotatedDimensionType = 0;
    m_osnapRefs.clear();
    m_hasUnrepresentableDetail = false;
    m_dxfInBody = false;
    m_dxfSeenBodyFields = 0;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::uint32_t m_dimensionHandle = 0;
  std::uint32_t m_associativityFlags = 0;
  bool m_isTransSpace = false;
  std::uint8_t m_rotatedDimensionType = 0;
  std::vector<DRW_DimensionAssociationOsnapRef> m_osnapRefs;
  // Set when an input carries details that the typed model cannot emit
  // without loss; the validated raw frame remains the replay source for
  // those fields.
  bool m_hasUnrepresentableDetail = false;

private:
  /* DXF: true once past "100 AcDbDimAssoc" — body code 330 is the dimension
     handle, not the object owner. */
  bool m_dxfInBody = false;
  // Presence of singleton body fields; repeated values require raw replay.
  std::uint8_t m_dxfSeenBodyFields = 0;
};

struct DRW_EvaluationGraphNode {
  std::int32_t m_index = 0;
  std::int32_t m_flags = 0;
  std::int32_t m_nextNodeIndex = 0;
  std::uint32_t m_expressionHandle = 0;
  std::int32_t m_data1 = 0;
  std::int32_t m_data2 = 0;
  std::int32_t m_data3 = 0;
  std::int32_t m_data4 = 0;
};

struct DRW_EvaluationGraphEdge {
  std::int32_t m_value92 = 0;
  std::int32_t m_value93 = 0;
  std::int32_t m_value94 = 0;
  std::int32_t m_value91a = 0;
  std::int32_t m_value91b = 0;
  std::int32_t m_value92a = 0;
  std::int32_t m_value92b = 0;
  std::int32_t m_value92c = 0;
  std::int32_t m_value92d = 0;
  std::int32_t m_value92e = 0;
};

//! Shell parser for ACAD_EVALUATION_GRAPH dynamic/associative metadata.
class DRW_EvaluationGraph : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 516;
  static constexpr std::size_t kMaxEntries = 100000;

  DRW_EvaluationGraph() { tType = DRW::EVALUATIONGRAPH; }
  DRW_EvaluationGraph(const DRW_EvaluationGraph& o): DRW_TableEntry(o),
      m_value96(o.m_value96), m_value97(o.m_value97), m_nodes(o.m_nodes),
      m_edges(o.m_edges), m_dxfInBody(false), m_dxfEdges(false),
      m_dxfMalformed(false), m_dxfHasValue96(false), m_dxfHasValue97(false),
      m_dxfNodeHasFlags(false), m_dxfNodeHasNextNodeIndex(false),
      m_dxfNodeHasExpressionHandle(false), m_dxfEdgeHasValue93(false),
      m_dxfEdgeHasValue94(false), m_dxfNodeDataCount(0),
      m_dxfEdgeDataCount(0), m_dxfEdge91Count(0) {
    tType = o.tType;
  }
  DRW_EvaluationGraph& operator=(const DRW_EvaluationGraph& o) {
    if (this != &o) {
      DRW_TableEntry::operator=(o);
      m_value96 = o.m_value96;
      m_value97 = o.m_value97;
      m_nodes = o.m_nodes;
      m_edges = o.m_edges;
      m_dxfInBody = false;
      m_dxfEdges = false;
      m_dxfMalformed = false;
      m_dxfHasValue96 = false;
      m_dxfHasValue97 = false;
      m_dxfNodeHasFlags = false;
      m_dxfNodeHasNextNodeIndex = false;
      m_dxfNodeHasExpressionHandle = false;
      m_dxfEdgeHasValue93 = false;
      m_dxfEdgeHasValue94 = false;
      m_dxfNodeDataCount = 0;
      m_dxfEdgeDataCount = 0;
      m_dxfEdge91Count = 0;
      tType = o.tType;
    }
    return *this;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::int32_t m_value96 = 0;
  std::int32_t m_value97 = 0;
  std::vector<DRW_EvaluationGraphNode> m_nodes;
  std::vector<DRW_EvaluationGraphEdge> m_edges;

  // DXF uses repeated 91/92/93/94/95 codes rather than explicit node/edge
  // counts. These fields keep the small state machine transactional until
  // processObjects reaches the next record.
  bool finalizeDxf();

private:
  bool m_dxfInBody = false;
  bool m_dxfEdges = false;
  bool m_dxfMalformed = false;
  bool m_dxfHasValue96 = false;
  bool m_dxfHasValue97 = false;
  bool m_dxfNodeHasFlags = false;
  bool m_dxfNodeHasNextNodeIndex = false;
  bool m_dxfNodeHasExpressionHandle = false;
  bool m_dxfEdgeHasValue93 = false;
  bool m_dxfEdgeHasValue94 = false;
  int m_dxfNodeDataCount = 0;
  int m_dxfEdgeDataCount = 0;
  int m_dxfEdge91Count = 0;
};

//! Fixed BLOCKREPRESENTATIONDATA object (DWG type 1120).
class DRW_BlockRepresentationData : public DRW_TableEntry {
  SETOBJFRIENDS
public:
  static constexpr std::uint16_t kDwgClassNum = 1120;

  DRW_BlockRepresentationData() { reset(); }

  void reset() {
    DRW_TableEntry::reset();
    tType = DRW::BLOCKREPRESENTATIONDATA;
    m_flag = 0;
    m_blockHandle = 0;
    m_bodyFullyDecoded = false;
    m_dxfInBody = false;
    m_dxfSubclassSeen = false;
    m_dxfFlagSeen = false;
    m_dxfBlockSeen = false;
    m_dxfBodyComplete = true;
  }

protected:
  bool parseCode(int code, const std::unique_ptr<dxfReader> &reader) override;
  bool parseDwg(DRW::Version version, dwgBuffer *buf,
                std::uint32_t bs = 0) override;
  LIBDXFRW_NODISCARD bool encodeDwg(DRW::Version version, dwgBufferW *buf,
                               dwgBufferW *strBuf = nullptr,
                               dwgBufferW *handleBuf = nullptr) const;

public:
  std::uint16_t m_flag = 0;
  std::uint32_t m_blockHandle = 0;
  bool m_bodyFullyDecoded = false;
  LIBDXFRW_NODISCARD bool bodyFullyDecoded() const noexcept {
    return m_bodyFullyDecoded;
  }
  LIBDXFRW_NODISCARD bool finalizeDxf() noexcept;

private:
  bool m_dxfInBody{false};
  bool m_dxfSubclassSeen{false};
  bool m_dxfFlagSeen{false};
  bool m_dxfBlockSeen{false};
  bool m_dxfBodyComplete{true};
};

//! Minimal ACDBPLACEHOLDER carrier (ODA fixed type 80).

#endif // LIBDXFRW_DRW_OBJECTS_PART_3_H
#endif

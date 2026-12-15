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

//! OBJECT_PTR (CAseDLPNTableRecord) object.  It has no type-specific body; only the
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
#endif // LIBDXFRW_DRW_OBJECTS_PART_3_H
#endif

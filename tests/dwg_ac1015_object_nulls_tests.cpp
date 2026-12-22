// SPDX-License-Identifier: GPL-2.0-or-later
// ODA §§20.4.44–45, 20.4.54, 20.4.72, 20.4.73, 20.4.74, 20.4.76–78, 20.4.84, 20.4.87, 20.4.91, 20.4.93, 20.4.94, 20.4.95 and 20.4.104.
// R2000 keeps the XDic owner slot.
#include "lc3_compat_check.cpp"
#include "intern/dwgwriter15.h"
#include "intern/dwgbuffer.h"

#include <iostream>

namespace {
constexpr std::uint32_t dictionaryHandle = 0x100, recordHandle = 0x101;
using Link = std::pair<std::uint8_t, std::uint32_t>;

struct Writer final : dwgWriter15 {
    using dwgWriter15::dwgWriter15;
    using dwgWriter15::emitLayerRecord;

    bool links(std::uint32_t handle, std::initializer_list<Link> expected,
               std::size_t inlineCount = 0) const {
        DRW::DwgObjectFrameReceipt frame;
        if (!getLastDwgObjectFrame(frame) || !frame.valid || frame.version != DRW::AC1015
            || frame.objectHandle != handle || frame.occurrences.size() != expected.size() + 1)
            return false;
        std::size_t i = 1;
        for (const auto& link : expected) {
            const auto stream = i <= inlineCount ? DRW::DwgObjectHandleStream::Data
                                                : DRW::DwgObjectHandleStream::Handles;
            const auto& item = frame.occurrences[i++];
            if (item.stream != stream
                || item.token.code != link.first || item.token.reference != link.second)
                return false;
        }
        return true;
    }
};

struct Source : LC3CompatCheck {
    explicit Source(dwgRW& output) : writer(output) {
        layer.name = "Witness";
        layer.color = 5;
        dictionary.handle = dictionaryHandle;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.m_entries.push_back({"RECORD", recordHandle});
        record.handle = recordHandle;
        record.parentHandle = dictionaryHandle;
        record.m_values.emplace_back(1, UTF8STRING("Payload"));
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        ok = writer.registerDwgNamedObjectDictionaryEntry("EXTRA", dictionaryHandle);
    }
    void writeLayers() override { ok = writer.addLayer(&layer) && ok; }
    void writeObjects() override {
        ok = writer.writeDictionary(&dictionary) && writer.writeXRecord(&record) && ok;
    }
    dwgRW& writer;
    DRW_Layer layer;
    DRW_Dictionary dictionary;
    DRW_XRecord record;
    bool ok = false;
};

struct RecordSource final : Source {
    RecordSource(dwgRW& out, bool missing) : Source(out) {
        dictionary.setDwgCommonObjectState(0, missing, false);
        record.setDwgCommonObjectState(0, missing, false);
        dictionary.m_entries.push_back({"EMPTY", 0});
        record.m_values.emplace_back(310, std::vector<std::uint8_t>{1, 2, 3});
    }
    void writeLayers() override {}
    void writeEntities() override {
        DRW_Line line;
        line.handle = 0x300u;
        line.secPoint = {1, 2, 3};
        ok = ok && writer.writeLine(&line);
    }
};

struct RecordReader final : LC3CompatCheck {
    bool tagged = false, trailing = false;
    void addXRecord(const DRW_XRecord& record) override {
        if (record.handle != recordHandle) return;
        ++count;
        std::vector<std::pair<int, std::uint32_t>> expected;
        if (tagged) expected.emplace_back(330, 0x300u);
        if (trailing) expected.emplace_back(0, 0x300u);
        const auto& entries = record.m_dataEntries;
        ok = record.parentHandle == dictionaryHandle && record.m_cloning == 0
            && record.m_handleValues == expected && record.m_values.size() == 2u
            && entries.size() == (tagged ? 3u : 2u)
            && entries[0].code() == 1 && entries[0].type() == DRW_Variant::STRING
            && std::string(entries[0].c_str()) == "Payload"
            && entries[1].code() == 310 && entries[1].type() == DRW_Variant::BINARY
            && *entries[1].binary() == std::vector<std::uint8_t>({1, 2, 3})
            && (!tagged || (entries[2].code() == 330 && entries[2].type() == DRW_Variant::INTEGER64
                            && entries[2].i64_val() == 0x300));
    }
    unsigned count = 0;
    bool ok = false;
};

DRW_RenderSettings renderEntry() {
    DRW_RenderSettings entry;
    entry.handle = 0x217u;
    entry.parentHandle = dictionaryHandle;
    entry.m_kind = DRW_RenderSettings::Entry;
    entry.m_longs = {1, 1920, 1080, 17, 4, 2, 8192, 7};
    entry.m_strings = {"Bridge.png", "Elevation", "Plan"};
    entry.m_shorts = {2025, 4, 5, 13, 14, 15, 125, 2025, 4, 5, 13, 14, 16, 625};
    entry.m_doubles = {1.5};
    return entry;
}

struct EntrySource final : LC3CompatCheck {
    EntrySource(dwgRW& output, bool missing) : writer(output) {
        entry.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        entry.setDwgCommonObjectState(0, missing ? 1 : 0, false);
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        ok = writer.registerDwgNamedObjectDictionaryEntry("Image", entry.handle)
            && writer.registerRenderSettingsObjectClass(&entry);
    }
    void writeObjects() override { ok = ok && writer.writeRenderSettings(&entry); }
    dwgRW& writer;
    DRW_RenderSettings entry = renderEntry();
    bool ok = false;
};

struct MaterialSource final : LC3CompatCheck {
    MaterialSource(dwgRW& output, bool missing) : writer(output) {
        material.handle = 0x218u;
        material.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        material.m_name = "Aggregate";
        material.m_description = "Stone";
        material.setDwgCommonObjectState(0, missing ? 1 : 0, false);
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        ok = writer.registerDwgNamedObjectDictionaryEntry(material.m_name, material.handle)
            && writer.registerMaterialObjectClass(&material);
    }
    void writeObjects() override { ok = ok && writer.writeMaterial(&material); }
    dwgRW& writer;
    DRW_Material material;
    bool ok = false;
};

struct LightSource final : LC3CompatCheck {
    LightSource(dwgRW& output, bool missing, bool withLight) : writer(output) {
        list.handle = 0x310u;
        list.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        list.m_classVersion = 1;
        list.setDwgCommonObjectState(0, missing ? 1 : 0, false);
        if (!withLight) return;
        light.handle = 0x300u;
        light.m_name = "Desk";
        light.m_classVersion = light.m_type = 1;
        light.m_status = true;
        light.m_color = 3;
        light.m_intensity = 2.5;
        light.m_position = {1, 2, 3};
        light.m_target = {4, 5, 6};
        light.m_hotspotAngle = 0.25;
        light.m_falloffAngle = 0.75;
        light.m_shadowMapSize = 1024;
        list.m_lightCount = 1;
        list.m_lights.push_back({light.handle, light.m_name});
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        ok = writer.registerDwgNamedObjectDictionaryEntry("Lights", list.handle)
            && writer.registerLightListObjectClass(&list)
            && (!list.m_lightCount || writer.registerDwgEntityClassInstance(
                    DRW_Light::kDwgClassNum, light.handle));
    }
    void writeEntities() override { if (list.m_lightCount) ok = ok && writer.writeLight(&light); }
    void writeObjects() override { ok = ok && writer.writeLightList(&list); }
    dwgRW& writer;
    DRW_LightList list;
    DRW_Light light;
    bool ok = false;
};

struct LightReader final : LC3CompatCheck {
    void addLight(const DRW_Light& data) override {
        ++lights;
        ok = ok && data.handle == 0x300u && data.m_name == "Desk" && data.m_intensity == 2.5;
    }
    void addLightList(const DRW_LightList& data) override {
        ++lists;
        ok = ok && data.handle == 0x310u && data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && data.m_classVersion == 1 && data.m_lightCount == data.m_lights.size();
        for (const auto& item : data.m_lights) {
            ++links;
            ok = ok && item.m_handle == 0x300u && item.m_name == "Desk";
        }
    }
    unsigned lights = 0, lists = 0, links = 0;
    bool ok = true;
};

struct IndexSource final : LC3CompatCheck {
    IndexSource(dwgRW& output, bool missing) : writer(output) {
        line.handle = 0x300u;
        line.secPoint = {1, 2, 3};
        ids.handle = 0x310u;
        index.handle = 0x320u;
        spatial.handle = 0x340u;
        spatial.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        spatial.setDwgCommonObjectState(0, missing ? 1 : 0, false);
        spatial.timestamp1 = 300;
        spatial.timestamp2 = 400;
        filter.handle = 0x350u;
        filter.parentHandle = spatial.parentHandle;
        filter.setDwgCommonObjectState(0, missing ? 1 : 0, false);
        filter.m_boundaryPoints = {{0, 0, 0}, {4, 0, 0}, {2, 2, 0}};
        filter.m_origin = {10, 20, 30};
        filter.m_displayBoundary = filter.m_clipFrontPlane = filter.m_clipBackPlane = true;
        filter.m_frontDistance = 5;
        filter.m_backDistance = -7;
        filter.m_insertTransform = {1, 0, 0, 1.25, 0, 1, 0, 0, 0, 0, 1, 0};
        filter.m_inverseInsertTransform = filter.m_insertTransform;
        filter.m_inverseInsertTransform[3] = -1.25;
        geo.handle = 0x360u;
        geo.parentHandle = spatial.parentHandle;
        geo.setDwgCommonObjectState(0, missing ? 1 : 0, false);
        geo.m_version = geo.m_coordinatesType = 1;
        geo.m_hostBlockHandle = DRW::DwgModelSpaceBlockRecordHandle;
        geo.m_designPoint = {100, 200, 300};
        geo.m_referencePoint = {10, 20, 30};
        geo.m_horizontalUnits = 2;
        geo.m_horizontalUnitScale = 1.5;
        geo.m_coordinateSystemDefinition = "LOCAL_COORD_SYS";
        geo.m_observationCoverageTag = "AREA";
        const auto underlay = [&](DRW_UnderlayDefinition::Kind kind, const char* file) {
            auto& item = definitions[kind];
            item.kind = kind;
            item.handle = 0x370u + kind;
            item.parentHandle = spatial.parentHandle;
            item.setDwgCommonObjectState(0, missing ? 1 : 0, false);
            item.filename = file;
            item.sheetName = kind == DRW_UnderlayDefinition::PDF ? "1" : "Floor One";
        };
        underlay(DRW_UnderlayDefinition::PDF, "DOCUMENT.pdf");
        underlay(DRW_UnderlayDefinition::DGN, "SCENE.dgn");
        underlay(DRW_UnderlayDefinition::DWF, "MODEL.dwf");
        const auto model = [&](DRW_TableEntry& item, unsigned offset) {
            item.handle = 0x380u + offset;
            item.parentHandle = spatial.parentHandle;
            item.setDwgCommonObjectState(0, missing ? 1 : 0, false);
        };
        for (unsigned i = 0; i < clouds.size(); ++i) {
            auto& item = clouds[i];
            model(item, i);
            item.m_kind = static_cast<DRW_PointCloudDef::Kind>(i);
            item.m_classVersion = 2;
            if (i < 2) {
                item.m_sourceFilename = "MODEL.rcs";
                item.m_pointCount = 1234;
                item.m_extentsMax = {10, 20, 30};
            }
        }
        model(navis, 4);
        navis.m_path = "MODEL.nwd";
        navis.m_flags = 3;
        navis.m_maxExtent = {40, 50, 60};
        model(colors, 5);
        colors.m_classVersion = 1;
        colors.m_defaultIntensityColorScheme = "BLUE";
        ids.parentHandle = index.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        ids.setDwgCommonObjectState(0, missing ? 1 : 0, false);
        index.setDwgCommonObjectState(0, missing ? 1 : 0, false);
        ids.objIds = {line.handle};
        index.timestamp1 = 100;
        index.timestamp2 = 200;
        index.entries.push_back({1, "0", ids.handle});
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        ok = writer.registerDwgNamedObjectDictionaryEntry("Members", ids.handle)
            && writer.registerIDBufferObjectClass(&ids)
            && writer.registerDwgNamedObjectDictionaryEntry("Layers", index.handle)
            && writer.registerLayerIndexObjectClass(&index)
            && writer.registerDwgNamedObjectDictionaryEntry("Location", spatial.handle)
            && writer.registerSpatialIndexObjectClass(&spatial)
            && writer.registerDwgNamedObjectDictionaryEntry("Boundary", filter.handle)
            && writer.registerSpatialFilterObjectClass(&filter)
            && writer.registerDwgNamedObjectDictionaryEntry("Geo", geo.handle)
            && writer.registerGeoDataObjectClass(&geo);
        for (auto& item : definitions)
            ok = ok && writer.registerDwgNamedObjectDictionaryEntry(item.filename, item.handle)
                && writer.registerUnderlayDefinitionObjectClass(&item);
        for (auto& item : clouds)
            ok = ok && writer.registerDwgNamedObjectDictionaryEntry("Cloud" + std::to_string(item.m_kind), item.handle)
                && writer.registerPointCloudDefObjectClass(&item);
        ok = ok && writer.registerDwgNamedObjectDictionaryEntry("Navis", navis.handle)
            && writer.registerNavisworksModelDefObjectClass(&navis)
            && writer.registerDwgNamedObjectDictionaryEntry("Colors", colors.handle)
            && writer.registerPointCloudColorMapObjectClass(&colors);
    }
    void writeEntities() override { ok = ok && writer.writeLine(&line); }
    void writeObjects() override {
        ok = ok && writer.writeIDBuffer(&ids) && writer.writeLayerIndex(&index)
            && writer.writeSpatialIndex(&spatial) && writer.writeSpatialFilter(&filter)
            && writer.writeGeoData(&geo);
        for (auto& item : definitions)
            ok = ok && writer.writeUnderlayDefinition(&item);
        for (auto& item : clouds)
            ok = ok && writer.writePointCloudDef(&item);
        ok = ok && writer.writeNavisworksModelDef(&navis) && writer.writePointCloudColorMap(&colors);
    }
    dwgRW& writer;
    DRW_IDBuffer ids;
    DRW_LayerIndex index;
    DRW_SpatialIndex spatial;
    DRW_SpatialFilter filter;
    DRW_GeoData geo;
    std::array<DRW_UnderlayDefinition, 3> definitions;
    std::array<DRW_PointCloudDef, 4> clouds;
    DRW_NavisworksModelDef navis;
    DRW_PointCloudColorMap colors;
    DRW_Line line;
    bool ok = false;
};

struct IndexReader final : LC3CompatCheck {
    void addIDBuffer(const DRW_IDBuffer& data) override {
        ++buffers;
        ok = ok && data.handle == 0x310u && data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && data.classVersion == 0 && data.objIds == std::vector<std::uint32_t>{0x300u};
    }
    void addLayerIndex(const DRW_LayerIndex& data) override {
        ++indexes;
        ok = ok && data.handle == 0x320u && data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && data.timestamp1 == 100 && data.timestamp2 == 200 && data.entries.size() == 1
            && data.entries[0].name == "0" && data.entries[0].indexLong == 1
            && data.entries[0].entryHandle == 0x310u;
    }
    void addSpatialIndex(const DRW_SpatialIndex& data) override {
        ++spatial;
        struct Probe : DRW_SpatialIndex {
            explicit Probe(const DRW_SpatialIndex& source) : DRW_SpatialIndex(source) {}
            using DRW_SpatialIndex::encodeDwg;
        } copy(data);
        dwgBufferW body, handles;
        const auto other = version == DRW::AC1015 ? DRW::AC1018 : DRW::AC1015;
        // Two full-width BL timestamps, then six zero BDs, two zero BLs and one RC.
        ok = ok && data.handle == 0x340u && data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && data.timestamp1 == 300 && data.timestamp2 == 400
            && !copy.encodeDwg(other, &body, nullptr, &handles) && !body.size() && !handles.size()
            && copy.encodeDwg(version, &body, nullptr, &handles)
            && body.bitPos() == 4 && body.data() == std::vector<std::uint8_t>{
                0x0b, 0x00, 0x40, 0x00, 0x09, 0x00, 0x10, 0x00, 0x0a, 0xaa, 0xa0, 0x00};
    }
    DRW::Version version = DRW::UNKNOWNV;
    void addSpatialFilter(const DRW_SpatialFilter& data) override {
        ++filters;
        ok = ok && data.handle == 0x350u && data.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && data.m_boundaryPoints.size() == 3 && data.m_boundaryPoints.back().y == 2
            && data.m_displayBoundary && data.m_clipFrontPlane && data.m_clipBackPlane
            && data.m_frontDistance == 5 && data.m_backDistance == -7
            && data.m_insertTransform.size() == 12 && data.m_insertTransform[3] == 1.25
            && data.m_inverseInsertTransform.size() == 12 && data.m_inverseInsertTransform[3] == -1.25;
    }
    void addGeoData(const DRW_GeoData& g) override {
        ++locations;
        ok = ok && g.handle == 0x360u && g.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && g.m_hostBlockHandle == DRW::DwgModelSpaceBlockRecordHandle && g.m_coordinatesType == 1
            && g.m_designPoint.z == 300 && g.m_referencePoint.y == 20
            && g.m_horizontalUnits == 2 && g.m_verticalUnits == 2
            && g.m_horizontalUnitScale == 1.5 && g.m_verticalUnitScale == 1.5
            && g.m_coordinateSystemDefinition == "LOCAL_COORD_SYS" && g.m_observationCoverageTag == "AREA"
            && ((g.m_version == 1 && g.m_civilTail.m_present) || (g.m_version == 3 && !g.m_civilTail.m_present));
    }
    void addPointCloudDef(const DRW_PointCloudDef& item) override {
        ok = ok && item.m_kind >= 0 && item.m_kind <= DRW_PointCloudDef::ReactorEx
            && item.handle == 0x380u + item.m_kind && item.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && item.m_classVersion == 2 && (item.m_kind >= DRW_PointCloudDef::Reactor
                || (item.m_sourceFilename == "MODEL.rcs" && item.m_pointCount == 1234 && item.m_extentsMax.z == 30));
        if (ok)
            models |= 1u << item.m_kind;
    }
    void addNavisworksModelDef(const DRW_NavisworksModelDef& item) override {
        ok = ok && item.handle == 0x384u && item.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && item.m_path == "MODEL.nwd" && item.m_flags == 3 && item.m_maxExtent.z == 60;
        models |= 16;
    }
    void addPointCloudColorMap(const DRW_PointCloudColorMap& item) override {
        ok = ok && item.handle == 0x385u && item.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
            && item.m_classVersion == 1 && item.m_defaultIntensityColorScheme == "BLUE";
        models |= 32;
    }
    unsigned buffers = 0, indexes = 0, spatial = 0, filters = 0, locations = 0, models = 0;
    bool ok = true;
};

struct EntryReader final : LC3CompatCheck {
    std::uint32_t owner = dictionaryHandle;
    void addRenderSettings(const DRW_RenderSettings& data) override {
        if (data.m_kind != DRW_RenderSettings::Entry)
            return;
        const auto expected = renderEntry();
        ++count;
        matched = data.handle == expected.handle && data.parentHandle == owner
            && data.m_longs == expected.m_longs && data.m_strings == expected.m_strings
            && data.m_shorts == expected.m_shorts && data.m_doubles == expected.m_doubles
            && !data.hasDwgRawData();
    }
    unsigned count = 0;
    bool matched = false;
};

struct GraphSource final : Source {
    // Keep the R2000 compound drawing and reuse its records for isolated
    // dictionary, FIELD, display and draw-order checks in every version.
    bool settingsOnly = false;
    explicit GraphSource(dwgRW& output) : Source(output) {
        dictionary.m_entries = {{"EMPTY", 0}, {"RECORD", recordHandle}, {"LAST", 0}};
        layouts.handle = 0x200u;
        layouts.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        layouts.cloning = layouts.hardOwner = 1;
        layouts.m_entries = {{"Sheet", 0x201u}};
        layout.handle = 0x201u;
        layout.parentHandle = layouts.handle;
        layout.name = "Sheet";
        layout.pageSetupName = "Paper";
        layout.paperSize = "A4";
        layout.paperWidth = 210;
        layout.paperHeight = 297;
        layout.tabOrder = layout.layoutFlags = 1;
        layout.ucsXAxis = {1, 0, 0};
        layout.ucsYAxis = {0, 1, 0};
        layout.extMax = {100, 100, 0};
        layout.paperSpaceBlockRecordHandle.ref = DRW::DwgPaperSpaceBlockRecordHandle;
        group.handle = 0x202u;
        group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
        group.name = "Collection";
        group.m_description = "Member";
        group.m_entityHandles = {0x300u};
        styles.handle = 0x203u;
        styles.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        style.handle = 0x204u;
        style.parentHandle = styles.handle;
        style.name = "Rail";
        style.description = "Twin offsets";
        style.startAngle = 45;
        style.endAngle = 90;
        style.elements = {{0.5, 1, -1, 0}, {-0.5, 2, -1, 0}};
        styles.m_entries = {{style.name, style.handle}};
        leader.handle = 0x209u;
        leader.parentHandle = dictionaryHandle;
        leader.name = "Leader";
        leader.description = "Leader style";
        leader.textDefault = "Default";
        leader.landingGap = 0.25;
        leader.textHeight = 2.5;
        leader.leaderColor = 41;
        leader.textColor = 42;
        leader.blockColor = 43;
        dictionary.m_entries.push_back({leader.name, leader.handle});
        variable.handle = 0x20bu;
        variable.parentHandle = dictionaryHandle;
        variable.name = "Caption";
        variable.m_schema = 7;
        variable.m_value = "Bridge deck";
        dictionary.m_entries.push_back({variable.name, variable.handle});
        defaults.handle = 0x20eu;
        defaults.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        defaults.cloning = defaults.hardOwner = 1;
        unit.handle = 0x20fu;
        unit.parentHandle = defaults.handle;
        unit.name = "Units";
        unit.m_value = "Metric";
        defaults.m_entries = {{unit.name, unit.handle}, {"Empty", 0}};
        defaults.m_defaultEntryHandle = unit.handle;
        order.handle = 0x210u;
        order.parentHandle = dictionaryHandle;
        order.m_blockOwnerHandle = DRW::DwgModelSpaceBlockRecordHandle;
        order.m_sortHandles = {0x301u, 0x300u};
        order.m_entityHandles = {0x300u, 0x301u};
        dictionary.m_entries.push_back({"Order", order.handle});
        list.handle = 0x211u;
        list.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        field.handle = 0x212u;
        field.parentHandle = dictionaryHandle;
        field.m_evaluatorId = "ACAD";
        field.m_fieldCode = "DeckWidth";
        field.m_value.m_dataType = 1;
        field.m_value.m_value = DRW_Variant(0, 42);
        field.m_valueString = "42";
        field.m_valueStringLength = 2;
        list.m_fieldHandles = {field.handle};
        dictionary.m_entries.push_back({"Width", field.handle});
        raster.handle = 0x213u;
        raster.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        raster.m_classVersion = 1;
        raster.m_imageFrame = 1;
        raster.m_imageQuality = 1;
        raster.m_units = 4;
        wipeout.handle = 0x214u;
        wipeout.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        wipeout.m_displayFrame = 1;
        visual.handle = 0x215u;
        visual.parentHandle = dictionaryHandle;
        visual.desc = "Bridge profile";
        visual.type = 1;
        visual.m_body.faceLightingModel = 2;
        visual.m_body.faceOpacity = 0.75;
        visual.m_body.faceSpecular = 0.25;
        visual.m_body.edgeModel = 1;
        visual.m_body.edgeStyle = 2;
        visual.m_body.edgeOpacity = 0.5;
        visual.m_body.edgeIsolines = 3;
        visual.m_body.displaySettings = 4;
        visual.m_body.displayBrightness = 1;
        render.handle = 0x216u;
        render.parentHandle = dictionaryHandle;
        render.m_classVersion = 1;
        render.m_name = "Elevation";
        render.m_description = "Bridge deck";
        render.m_bools = {true, false, true, false};
        render.m_displayIndex = 2;
        dictionary.m_entries.push_back({"View", visual.handle});
        dictionary.m_entries.push_back({"Render", render.handle});
        dictionary.m_entries.push_back({"Image", entry.handle});
    }
    void selectSettings(bool missing) {
        settingsOnly = true;
        dictionary.m_entries = {{"RECORD", recordHandle}, {variable.name, variable.handle}, {"Order", order.handle},
                                {"Width", field.handle}, {"View", visual.handle}};
        DRW_TableEntry* items[] = {&variable, &defaults, &unit, &order, &list, &field, &raster, &wipeout, &visual};
        for (auto* item : items)
            item->setDwgCommonObjectState(0, missing, false);
    }
    void writeLayers() override { if (!settingsOnly) Source::writeLayers(); }
    void writeDwgClasses() override {
        Source::writeDwgClasses();
        if (!settingsOnly)
            ok = ok && writer.registerDwgNamedObjectDictionaryEntry("ACAD_LAYOUT", layouts.handle)
                && writer.registerDwgGroupDictionaryEntry(group.name, group.handle)
                && writer.registerDwgNamedObjectDictionaryEntry("ACAD_MLINESTYLE", styles.handle)
                && writer.registerMLeaderStyleObjectClass(&leader);
        ok = ok && writer.registerDictionaryVarObjectClass(&variable)
            && writer.registerDwgNamedObjectDictionaryEntry("Defaults", defaults.handle)
            && writer.registerDictionaryWithDefaultObjectClass(&defaults)
            && writer.registerDictionaryVarObjectClass(&unit)
            && writer.registerSortEntsTableObjectClass(&order)
            && writer.registerDwgNamedObjectDictionaryEntry("ACAD_FIELDLIST", list.handle)
            && writer.registerFieldListObjectClass(&list)
            && writer.registerFieldObjectClass(&field)
            && writer.registerDwgNamedObjectDictionaryEntry("ACAD_IMAGE_VARS", raster.handle)
            && writer.registerRasterVariablesObjectClass(&raster)
            && writer.registerDwgNamedObjectDictionaryEntry("ACAD_WIPEOUT_VARS", wipeout.handle)
            && writer.registerWipeoutVariablesObjectClass(&wipeout)
            && writer.registerVisualStyleObjectClass(&visual);
        if (!settingsOnly)
            ok = ok && writer.registerRenderSettingsObjectClass(&render)
                && writer.registerRenderSettingsObjectClass(&entry);
    }
    void writeEntities() override {
        DRW_Line line;
        line.handle = group.m_entityHandles.front();
        line.secPoint = {1, 2, 3};
        ok = ok && writer.writeLine(&line);
        line.handle = 0x301u;
        line.secPoint = {3, 2, 1};
        ok = ok && writer.writeLine(&line);
    }
    void writeObjects() override {
        Source::writeObjects();
        if (!settingsOnly)
            ok = ok && writer.writeDictionary(&layouts)
                && writer.writeLayout(&layout) && writer.writeGroup(&group)
                && writer.writeDictionary(&styles) && writer.writeMLineStyle(&style)
                && writer.writeMLeaderStyle(&leader);
        ok = ok && writer.writeDictionaryVar(&variable)
            && writer.writeDictionaryWithDefault(&defaults) && writer.writeDictionaryVar(&unit)
            && writer.writeSortEntsTable(&order)
            && writer.writeFieldList(&list) && writer.writeField(&field)
            && writer.writeRasterVariables(&raster) && writer.writeWipeoutVariables(&wipeout)
            && writer.writeVisualStyle(&visual);
        if (!settingsOnly)
            ok = ok && writer.writeRenderSettings(&render) && writer.writeRenderSettings(&entry);
    }
    DRW_Dictionary layouts;
    DRW_Layout layout;
    DRW_Group group;
    struct Order : DRW_SortEntsTable {
        using DRW_SortEntsTable::encodeDwg;
    } order;
    struct List : DRW_FieldList { using DRW_FieldList::encodeDwg; } list;
    struct Field : DRW_Field { using DRW_Field::encodeDwg; } field;
    DRW_RasterVariables raster;
    DRW_WipeoutVariables wipeout;
    DRW_VisualStyle visual;
    DRW_RenderSettings render, entry = renderEntry();
    DRW_Dictionary styles;
    DRW_MLineStyle style;
    DRW_MLeaderStyle leader;
    DRW_DictionaryVar variable, unit;
    struct Defaults : DRW_DictionaryWithDefault {
        using DRW_DictionaryWithDefault::encodeDwg;
    } defaults;
};

// Standalone encoders retain their original null handle spelling.
template<class Object>
bool standaloneNull(std::uint32_t owner) {
    struct Raw : Object { using Object::encodeDwg; } raw;
    raw.parentHandle = owner;
    dwgBufferW body, handles;
    const auto& refs = handles.handleOccurrences();
    return raw.encodeDwg(DRW::AC1015, &body, nullptr, &handles)
        && refs.size() == 2u && refs.front().code == 4u && refs.front().reference == owner
        && refs.back().code == 0u && refs.back().reference == 0u;
}

// §20.4.95.1 shows eight additional handles. Until the model can retain
// these, a typed write must refuse the record rather than lose its members.
bool checkSpatialReplay(const char* path = nullptr) {
    struct Probe : DRW_SpatialIndex {
        using DRW_SpatialIndex::parseDwg;
        using DRW_SpatialIndex::encodeDwg;
    } index;
    dwgBufferW body, handles;
    for (const bool member : {true, false}) {
        dwgBufferW frame;
        frame.putObjType(DRW::AC1015, DRW_SpatialIndex::kDwgClassNum);
        const auto size = frame.bitCount();
        frame.putRawLong32(0);
        frame.putRawShort16(0x7101); // H(0,1,0x71)
        frame.putBitShort(0);
        frame.putBitLong(0);
        frame.putBitLong(300);
        frame.putBitLong(400);
        for (int i = 0; i < 6; ++i) frame.putBitDouble(i);
        frame.putBitLong(1);
        frame.putRawChar8(0x7f);
        frame.putBitLong(member ? 1 : 0);
        frame.putRawChar8(0);
        frame.patchRawLong32AtBit(size, static_cast<std::uint32_t>(frame.bitCount()));
        frame.putRawShort16(0x0c41); // owner
        frame.putRawChar8(0x30);
        if (member) frame.putRawShort16(0x7241);
        dwgBuffer input(frame.data().data(), frame.size());
        if (!frame.isGood() || !index.parseDwg(DRW::AC1015, &input)
            || index.handle != 0x71 || index.parentHandle != 12
            || index.encodeDwg(DRW::AC1015, &body, nullptr, &handles) == member
            || (member && (body.size() || handles.size())))
            return false;
        if (member && path) {
            dwgRW writer(path);
            struct Replay : LC3CompatCheck {
                Replay(dwgRW& out, DRW_SpatialIndex& value) : out(out), value(value) {}
                void writeDwgClasses() override { registered = out.registerSpatialIndexObjectClass(&value); }
                void writeObjects() override { refused = !out.writeSpatialIndex(&value); }
                dwgRW& out;
                DRW_SpatialIndex& value;
                bool registered = false, refused = false;
            } src(writer, index);
            if (writer.write(&src, DRW::AC1015, true) || !src.registered || !src.refused)
                return false;
        }
    }
    return body.size() && handles.size();
}

bool checkEntryTimeFields() {
    struct Raw : DRW_RenderSettings { using DRW_RenderSettings::encodeDwg; } entry;
    entry.m_kind = DRW_RenderSettings::Entry;
    entry.m_shorts = renderEntry().m_shorts;
    dwgBufferW body;
    for (auto& value : entry.m_shorts) {
        const auto saved = value;
        value = 65536;
        if (entry.encodeDwg(DRW::AC1015, &body) || body.size() != 0u)
            return false;
        value = saved;
    }
    return entry.encodeDwg(DRW::AC1015, &body);
}

bool checkRecordLinks() {
    for (bool tagged : {false, true}) {
        for (bool trailing : {false, true}) {
            DRW_Header header;
            Writer writer(nullptr, &header);
            DRW_XRecord record;
            record.handle = recordHandle;
            record.parentHandle = dictionaryHandle;
            record.m_values.emplace_back(1, UTF8STRING("Payload"));
            if (tagged) record.m_handleValues.emplace_back(330, 0x300u);
            if (trailing) record.m_handleValues.emplace_back(0, 0x300u);
            // Group 330 is an RS/RLL data pair. Only the trailing reference
            // adds a soft pointer after the common R2000 handle slots.
            if (!writer.writeXRecord(record)
                || !(trailing
                    ? writer.links(recordHandle, {{4, dictionaryHandle}, {3, 0}, {4, 0x300u}})
                    : writer.links(recordHandle, {{4, dictionaryHandle}, {3, 0}})))
                return false;
        }
    }
    return true;
}

bool checkRoles() {
    dwgRW output("");
    Source source(output);
    DRW_Header header;
    Writer writer(nullptr, &header);
    if (!writer.emitLayerRecord(0x30u, source.layer)
        || !writer.links(0x30u, {{4, DRW::DwgLayerControlHandle}, {3, 0},
                                 {5, 0}, {5, 0}, {5, 0x11u}})) {
        std::cerr << "Unexpected R2000 layer handles\n";
        return false;
    }
    if (!writer.writeDictionary(source.dictionary)
        || !writer.links(dictionaryHandle, {{4, DRW::DwgNamedObjectsDictionaryHandle},
                                            {3, 0}, {2, recordHandle}})) {
        std::cerr << "Unexpected R2000 dictionary handles\n";
        return false;
    }
    if (!writer.writeXRecord(source.record)
        || !writer.links(recordHandle, {{4, dictionaryHandle}, {3, 0}})) {
        std::cerr << "Unexpected R2000 XRECORD handles\n";
        return false;
    }
    GraphSource graph(output);
    graph.dictionary.handle = 0x104u;
    if (!writer.writeDictionary(graph.dictionary)
        || !writer.links(0x104u, {{4, DRW::DwgNamedObjectsDictionaryHandle},
                                  {3, 0}, {2, 0}, {2, recordHandle}, {2, 0},
                                  {2, graph.leader.handle}, {2, graph.variable.handle},
                                  {2, graph.order.handle}, {2, graph.field.handle},
                                  {2, graph.visual.handle}, {2, graph.render.handle},
                                  {2, graph.entry.handle}})
        || !writer.writeLayout(graph.layout)
        || !writer.links(graph.layout.handle, {{4, graph.layouts.handle}, {3, 0},
                 {4, DRW::DwgPaperSpaceBlockRecordHandle}, {4, 0}, {5, 0}, {5, 0}}))
        return false;
    if (!writer.writeMLineStyle(graph.style)
        || !writer.links(graph.style.handle, {{4, graph.styles.handle}, {3, 0}})) {
        std::cerr << "Unexpected R2000 MLINESTYLE handles\n";
        return false;
    }
    graph.style.handle++;
    graph.style.name = "Retained";
    graph.style.reactorHandles.push_back(0x207u);
    graph.style.xDictHandle = 0x208u;
    if (!writer.writeMLineStyle(graph.style)
        || !writer.links(graph.style.handle, {{4, graph.styles.handle}, {4, 0x207u}, {3, 0x208u}}))
        return false;
    dwgBufferW leaderBody, leaderHandles;
    if (!graph.leader.encodeDwg(DRW::AC1015, &leaderBody, nullptr, &leaderHandles)
        || leaderHandles.handleOccurrences().size() != 6u)
        return false;
    for (std::size_t i = 1; i < 6u; ++i)
        if (leaderHandles.handleOccurrences()[i].code != 0u)
            return false;
    if (!writer.writeMLeaderStyle(graph.leader)
        || !writer.links(graph.leader.handle, {{4, dictionaryHandle}, {3, 0},
                         {5, 0}, {5, 0}, {5, 0}, {5, 0}}))
        return false;
    graph.leader.handle++;
    graph.leader.leaderLineTypeHandle.ref = 17u;
    graph.leader.textStyleHandle.ref = 18u;
    if (!writer.writeMLeaderStyle(graph.leader)
        || !writer.links(graph.leader.handle, {{4, dictionaryHandle}, {3, 0},
                         {5, 17}, {5, 0}, {5, 18}, {5, 0}}))
        return false;
    if (!writer.writeDictionaryVar(graph.variable)
        || !writer.links(graph.variable.handle, {{4, dictionaryHandle}, {3, 0}})) {
        std::cerr << "Unexpected R2000 DICTIONARYVAR handles\n";
        return false;
    }
    graph.variable.handle++;
    graph.variable.reactorHandles.push_back(dictionaryHandle);
    graph.variable.xDictHandle = 0x20du;
    if (!writer.writeDictionaryVar(graph.variable)
        || !writer.links(graph.variable.handle, {{4, dictionaryHandle}, {4, dictionaryHandle}, {3, 0x20du}}))
        return false;
    dwgBufferW defaultBody, defaultHandles;
    const auto& refs = defaultHandles.handleOccurrences();
    if (!graph.defaults.encodeDwg(DRW::AC1015, &defaultBody, nullptr, &defaultHandles)
        || refs.size() != 5u || refs[1].code != 0u || refs[3].code != 0u)
        return false;
    if (!writer.writeDictionaryWithDefault(graph.defaults)
        || !writer.links(graph.defaults.handle, {{4, DRW::DwgNamedObjectsDictionaryHandle},
                {3, 0}, {2, graph.unit.handle}, {2, 0}, {5, graph.unit.handle}})) {
        std::cerr << "Unexpected R2000 DICTIONARYWDFLT handles\n";
        return false;
    }
    dwgBufferW sortBody, sortHandles;
    const auto& orderRefs = sortHandles.handleOccurrences();
    if (!graph.order.encodeDwg(DRW::AC1015, &sortBody, nullptr, &sortHandles)
        || orderRefs.size() != 5u || orderRefs[1].code != 0u || orderRefs[1].reference != 0u
        || !writer.writeSortEntsTable(graph.order)
        || !writer.links(graph.order.handle, {{0, 0x301u}, {0, 0x300u}, {4, dictionaryHandle},
                {3, 0}, {4, DRW::DwgModelSpaceBlockRecordHandle}, {4, 0x300u}, {4, 0x301u}}, 2)) {
        std::cerr << "Unexpected R2000 SORTENTSTABLE handles\n";
        return false;
    }
    dwgBufferW listBody, listHandles, fieldBody, fieldHandles;
    const auto& listRefs = listHandles.handleOccurrences();
    const auto& fieldRefs = fieldHandles.handleOccurrences();
    if (!graph.list.encodeDwg(DRW::AC1015, &listBody, nullptr, &listHandles)
        || listRefs.size() != 3u || listRefs[1].code != 0u || listRefs[1].reference != 0u
        || !graph.field.encodeDwg(DRW::AC1015, &fieldBody, nullptr, &fieldHandles)
        || fieldRefs.size() != 2u || fieldRefs[1].code != 0u || fieldRefs[1].reference != 0u
        || !writer.writeFieldList(graph.list)
        || !writer.links(graph.list.handle, {{4, DRW::DwgNamedObjectsDictionaryHandle},
                                             {3, 0}, {4, graph.field.handle}})
        || !writer.writeField(graph.field)
        || !writer.links(graph.field.handle, {{4, dictionaryHandle}, {3, 0}})) {
        std::cerr << "Unexpected R2000 FIELDLIST or FIELD references\n";
        return false;
    }
    if (!writer.writeRasterVariables(graph.raster)
        || !writer.links(graph.raster.handle, {{4, DRW::DwgNamedObjectsDictionaryHandle}, {3, 0}})
        || !writer.writeWipeoutVariables(graph.wipeout)
        || !writer.links(graph.wipeout.handle, {{4, DRW::DwgNamedObjectsDictionaryHandle}, {3, 0}}))
        return false;
    if (!writer.writeVisualStyle(graph.visual)
        || !writer.links(graph.visual.handle, {{4, dictionaryHandle}, {3, 0}})
        || !writer.writeRenderSettings(graph.render)
        || !writer.links(graph.render.handle, {{4, dictionaryHandle}, {3, 0}}))
        return false;
    IndexSource indexes(source.writer, false);
    const auto owner = DRW::DwgNamedObjectsDictionaryHandle;
    if (!writer.writeIDBuffer(indexes.ids)
        || !writer.links(indexes.ids.handle, {{4, owner}, {3, 0}, {4, indexes.line.handle}})
        || !writer.writeLayerIndex(indexes.index)
        || !writer.links(indexes.index.handle, {{4, owner}, {3, 0}, {5, indexes.ids.handle}})
        || !writer.writeSpatialIndex(indexes.spatial)
        || !writer.links(indexes.spatial.handle, {{4, owner}, {3, 0}})
        || !writer.writeSpatialFilter(indexes.filter)
        || !writer.links(indexes.filter.handle, {{4, owner}, {3, 0}})
        || !writer.writeGeoData(indexes.geo)
        || !writer.links(indexes.geo.handle, {{4, owner}, {3, 0}, {4, DRW::DwgModelSpaceBlockRecordHandle}}))
        return false;
    for (const auto& item : indexes.definitions)
        if (!writer.writeUnderlayDefinition(item) || !writer.links(item.handle, {{4, owner}, {3, 0}}))
            return false;
    for (auto& item : indexes.clouds)
        if (!writer.writePointCloudDef(item) || !writer.links(item.handle, {{4, owner}, {3, 0}}))
            return false;
    if (!writer.writeNavisworksModelDef(indexes.navis) || !writer.links(indexes.navis.handle, {{4, owner}, {3, 0}})
        || !writer.writePointCloudColorMap(indexes.colors) || !writer.links(indexes.colors.handle, {{4, owner}, {3, 0}}))
        return false;
    LightSource lights(source.writer, false, false);
    lights.list.handle = 0x330u;
    if (!writer.writeLightList(lights.list)
        || !writer.links(lights.list.handle, {{4, DRW::DwgNamedObjectsDictionaryHandle}, {3, 0}}))
        return false;
    MaterialSource sample(source.writer, false);
    if (!writer.writeMaterial(sample.material)
        || !writer.links(sample.material.handle, {{4, DRW::DwgNamedObjectsDictionaryHandle}, {3, 0}}))
        return false;
    // A present XDic must keep its actual reference, even after reactors.
    source.record.handle++;
    source.record.reactorHandles.push_back(0x200u);
    source.record.xDictHandle = 0x201u;
    if (!writer.writeXRecord(source.record)
        || !writer.links(source.record.handle, {{4, dictionaryHandle}, {4, 0x200u}, {3, 0x201u}}))
        return false;
    return standaloneNull<DRW_XRecord>(dictionaryHandle)
        && standaloneNull<DRW_MLineStyle>(graph.styles.handle)
        && standaloneNull<DRW_DictionaryVar>(dictionaryHandle)
        && standaloneNull<DRW_RasterVariables>(graph.raster.parentHandle)
        && standaloneNull<DRW_WipeoutVariables>(graph.wipeout.parentHandle)
        && standaloneNull<DRW_VisualStyle>(dictionaryHandle)
        && standaloneNull<DRW_IDBuffer>(dictionaryHandle)
        && standaloneNull<DRW_LayerIndex>(dictionaryHandle)
        && standaloneNull<DRW_SpatialIndex>(dictionaryHandle)
        && standaloneNull<DRW_SpatialFilter>(dictionaryHandle)
        && standaloneNull<DRW_UnderlayDefinition>(dictionaryHandle)
        && standaloneNull<DRW_PointCloudDef>(dictionaryHandle)
        && standaloneNull<DRW_NavisworksModelDef>(dictionaryHandle)
        && standaloneNull<DRW_PointCloudColorMap>(dictionaryHandle)
        && standaloneNull<DRW_LightList>(dictionaryHandle)
        && standaloneNull<DRW_Material>(dictionaryHandle)
        && standaloneNull<DRW_RenderSettings>(dictionaryHandle);
}
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[2]) == "--check-spatial-refusal")
        return checkSpatialReplay(argv[1]) ? 0 : 1;
    if (argc == 1)
        return checkRoles() && checkRecordLinks() && checkEntryTimeFields() && checkSpatialReplay() ? 0 : 1;
    if (argc == 3 && (std::string(argv[2]) == "--read-empty-list"
                      || std::string(argv[2]) == "--read-light-list")) {
        dwgRW reader(argv[1]);
        LightReader data;
        const unsigned expected = std::string(argv[2]) == "--read-light-list" ? 1 : 0;
        return reader.read(&data, false) && data.ok && data.lists == 1
            && data.links == expected && data.lights == expected ? 0 : 1;
    }
    if (argc == 6 && std::string(argv[2]) == "--read-index") {
        dwgRW reader(argv[1]);
        IndexReader data;
        for (const auto& version : DRW::dwgVersionStrings)
            if (version.first == std::string(argv[3]))
                data.version = version.second;
        return reader.read(&data, false) && data.ok && data.buffers == 1 && data.indexes == 1 && data.filters == 1
            && data.locations == 1 && std::to_string(data.models) == argv[5]
            && data.version != DRW::UNKNOWNV && std::to_string(data.spatial) == argv[4] ? 0 : 1;
    }
    if (argc == 4 && std::string(argv[2]) == "--read-record") {
        const std::string expected(argv[3]);
        if (expected != "none" && expected != "tagged" && expected != "tail" && expected != "both")
            return 1;
        RecordReader data;
        data.tagged = expected == "tagged" || expected == "both";
        data.trailing = expected == "tail" || expected == "both";
        dwgRW reader(argv[1]);
        return reader.read(&data, false) && data.count == 1 && data.ok ? 0 : 1;
    }
    const bool writeRecord = argc == 6 && std::string(argv[2]) == "--write-record";
    if (writeRecord || (argc == 5 && (std::string(argv[2]) == "--write-entry"
                      || std::string(argv[2]) == "--write-settings"
                      || std::string(argv[2]) == "--write-index"
                      || std::string(argv[2]) == "--write-lights"
                      || std::string(argv[2]) == "--write-material"))) {
        for (const auto& version : DRW::dwgVersionStrings) {
            if (version.second < DRW::AC1015 || std::string(argv[3]) != version.first)
                continue;
            dwgRW writer(argv[1]);
            const bool missing = std::string(argv[4]) == "missing";
            const auto write = [&](auto& source, const auto& object) {
                return writer.reserveHandle(object.handle)
                    && writer.write(&source, version.second, true) && source.ok ? 0 : 1;
            };
            if (writeRecord) {
                RecordSource source(writer, missing);
                const std::string mode(argv[5]);
                if (mode == "tagged" || mode == "both")
                    source.record.m_handleValues.emplace_back(330, 0x300u);
                if (mode == "tail" || mode == "both")
                    source.record.m_handleValues.emplace_back(0, 0x300u);
                if (mode != "none" && source.record.m_handleValues.empty()) return 1;
                return write(source, source.record);
            }
            if (std::string(argv[2]) == "--write-settings") {
                GraphSource source(writer);
                source.selectSettings(missing);
                return write(source, source.visual);
            }
            if (std::string(argv[2]) == "--write-index") {
                IndexSource source(writer, missing);
                return write(source, source.colors);
            }
            if (std::string(argv[2]) == "--write-lights") {
                LightSource source(writer, missing, version.second >= DRW::AC1021);
                return write(source, source.list);
            }
            if (std::string(argv[2]) == "--write-material") {
                MaterialSource source(writer, missing);
                return write(source, source.material);
            }
            EntrySource source(writer, missing);
            return write(source, source.entry);
        }
        return 2;
    }
    if (argc == 3 && (std::string(argv[2]) == "--read-entry"
                      || std::string(argv[2]) == "--read-root-entry")) {
        dwgRW reader(argv[1]);
        EntryReader data;
        if (std::string(argv[2]) == "--read-root-entry")
            data.owner = DRW::DwgNamedObjectsDictionaryHandle;
        return reader.read(&data, false) && data.count == 1 && data.matched ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[2]) == "--graph") {
        dwgRW writer(argv[1]);
        GraphSource graph(writer);
        return writer.reserveHandle(graph.entry.handle)
            && writer.write(&graph, DRW::AC1015, true) && graph.ok ? 0 : 1;
    }
    if (argc != 2) return 2;
    dwgRW writer(argv[1]);
    Source source(writer);
    return writer.reserveHandle(recordHandle) && writer.write(&source, DRW::AC1015, true)
        && source.ok ? 0 : 1;
}

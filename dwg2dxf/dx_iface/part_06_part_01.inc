namespace {

namespace point_cloud_source {
bool textMatches(const DRW_Variant& field, std::string_view expected) {
    return field.type() == DRW_Variant::STRING && field.content.s
        && *field.content.s == expected;
}

bool intMatches(const DRW_Variant& field, int expected) {
    return field.type() == DRW_Variant::INTEGER && field.i_val() == expected;
}

bool realMatches(const DRW_Variant& field, double expected) {
    return field.type() == DRW_Variant::DOUBLE && std::isfinite(field.content.d)
        && std::memcmp(&field.content.d, &expected, sizeof(expected)) == 0;
}

bool componentMatches(const DRW_Variant& field, const DRW_Coord& point,
                      std::size_t component) {
    return realMatches(field, component == 0u ? point.x : component == 1u ? point.y : point.z);
}

template<typename Cloud>
bool directionMatches(const DRW_Variant& field, const Cloud& cloud) {
    const int code = field.code();
    const DRW_Coord& axis = code % 10 == 0 ? cloud.ucsXDirection
        : code % 10 == 1 ? cloud.ucsYDirection : cloud.ucsZDirection;
    return componentMatches(field, axis, static_cast<std::size_t>(code / 10 - 21));
}

bool handleMatches(const DRW_Variant& field, std::uint32_t expected,
                   bool requireNonzero = false) {
    if (field.type() != DRW_Variant::STRING || !field.content.s
        || field.content.s->empty()
        || (requireNonzero && (expected == 0u || expected == DRW::NoHandle)))
        return false;
    const auto& text = *field.content.s;
    std::uint32_t parsed = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), parsed, 16);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size()
        && parsed == expected;
}

bool commonFieldMatches(const DRW_Variant& field, const DRW_Entity& cloud,
                        bool classic) {
    switch (field.code()) {
    case 5: return handleMatches(field, cloud.handle, classic);
    case 6: return textMatches(field, cloud.lineType);
    case 8: return textMatches(field, cloud.layer);
    case 330: return handleMatches(field, cloud.parentHandle, classic);
    case 347: return handleMatches(field, cloud.material);
    case 348: return handleMatches(field, cloud.fullVisualStyleHandle);
    case 360: return handleMatches(field, cloud.xDictHandle);
    case 390: return handleMatches(field, static_cast<std::uint32_t>(cloud.plotStyle));
    case 430: return textMatches(field, cloud.colorName);
    case 48: return realMatches(field, cloud.ltypeScale);
    case 60: return intMatches(field, cloud.visible ? 0 : 1);
    case 62: return intMatches(field, cloud.color);
    case 67: return intMatches(field, static_cast<int>(cloud.space));
    case 284: return intMatches(field, static_cast<int>(cloud.shadow));
    case 370: return intMatches(field, DRW_LW_Conv::lineWidth2dxfInt(cloud.lWeight));
    case 420: return intMatches(field, cloud.color24);
    case 440: return intMatches(field, cloud.transparency);
    default:
        // Proxy graphics, application data and XDATA have no projection here.
        return false;
    }
}

bool matchHeader(const DRW_DxfPhysicalEntitySource& record, const DRW_Entity& cloud,
                 bool classic, std::size_t& body) {
    bool entity = false;
    std::array<bool, 441> seen{};
    for (std::size_t i = 0; i < record.groups.size(); ++i) {
        if (record.spans[i].ignoredComment)
            continue;
        const DRW_Variant& field = record.groups[i];
        const int code = field.code();
        if (code == 100) {
            if (entity) {
                body = i + 1u;
                return textMatches(field, "AcDbPointCloud") && seen[5] && seen[330];
            }
            if (!textMatches(field, "AcDbEntity"))
                return false;
            entity = true;
            continue;
        }
        // Classic fields are singletons. EX allows repeated matching common
        // values except for the entity handle and owner.
        if (code < 0 || static_cast<std::size_t>(code) >= seen.size()
            || (seen[code] && (classic || code == 5 || code == 330))
            || !commonFieldMatches(field, cloud, classic))
            return false;
        seen[code] = true;
    }
    return false;
}

bool classicBodyMatches(const DRW_DxfPhysicalEntitySource& record, std::size_t start,
                        const DRW_PointCloud& cloud, bool references) {
    std::array<bool, 361> seen{};
    std::size_t sourceFileIndex = 0u;
    for (std::size_t i = start; i < record.groups.size(); ++i) {
        if (record.spans[i].ignoredComment)
            continue;
        const auto& field = record.groups[i];
        const int code = field.code();
        if (code < 0 || static_cast<std::size_t>(code) >= seen.size()
            || (seen[code] && code != 2))
            return false;
        seen[code] = true;
        switch (code) {
        case 70:
            if (!intMatches(field, static_cast<int>(cloud.classVersion)))
                return false;
            break;
        case 10: case 20: case 30:
        case 11: case 21: case 31:
        case 12: case 22: case 32:
        case 13: case 23: case 33: {
            const auto& point = code % 10 == 0 ? cloud.origin
                : code % 10 == 1 ? cloud.extentsMin
                : code % 10 == 2 ? cloud.extentsMax : cloud.ucsOrigin;
            if (!componentMatches(field, point, static_cast<std::size_t>(code / 10 - 1)))
                return false;
            break;
        }
        case 210: case 220: case 230:
        case 211: case 221: case 231:
        case 212: case 222: case 232:
            if (!directionMatches(field, cloud))
                return false;
            break;
        case 1:
            if (!textMatches(field, cloud.savedFilename))
                return false;
            break;
        case 90:
            if (!intMatches(field, cloud.sourceFileCount))
                return false;
            break;
        case 2:
            if (sourceFileIndex >= cloud.sourceFiles.size()
                || !textMatches(field, cloud.sourceFiles[sourceFileIndex++]))
                return false;
            break;
        case 92:
            if (!intMatches(field, static_cast<std::int32_t>(cloud.pointCount)))
                return false;
            break;
        case 3:
            if (!textMatches(field, cloud.ucsName))
                return false;
            break;
        case 330:
            if (!handleMatches(field, cloud.definitionHandle, references))
                return false;
            break;
        case 360:
            if (!handleMatches(field, cloud.reactorHandle, references))
                return false;
            break;
        case 71:
            if (!intMatches(field, cloud.intensityScheme))
                return false;
            break;
        case 40: case 41: case 42: case 43: {
            const double expected = code == 40 ? cloud.intensityStyle.minIntensity
                : code == 41 ? cloud.intensityStyle.maxIntensity
                : code == 42 ? cloud.intensityStyle.lowThreshold
                             : cloud.intensityStyle.highThreshold;
            if (!realMatches(field, expected))
                return false;
            break;
        }
        default:
            return false;
        }
    }
    return seen[70] && seen[90] && seen[92]
        && (!references || (seen[330] && seen[360]))
        && sourceFileIndex == cloud.sourceFiles.size();
}

// In POINTCLOUDEX, codes 13, 93 and 290 change meaning at the first
// crop marker. Keep the current crop until all its point triples are read.
struct CropFields {
    const DRW_PointCloudExCropping* active = nullptr;
    std::size_t cropCount = 0;
    std::size_t booleans = 0;
    std::size_t plane = 0;
    std::size_t directions = 0;
    std::size_t pointIndex = 0;
    std::size_t pointComponent = 0;
    bool hasPointCount = false;
    bool locked = false;

    bool complete() const {
        return !active || (booleans == 2u && plane == 3u && directions == 6u
            && hasPointCount && pointComponent == 0u && pointIndex == active->points.size());
    }

    bool begin(const DRW_Variant& field, const DRW_PointCloudEx& cloud) {
        if (!complete() || cropCount >= cloud.croppings.size())
            return false;
        active = &cloud.croppings[cropCount++];
        booleans = plane = directions = pointIndex = pointComponent = 0u;
        hasPointCount = false;
        return active->type >= 0 && active->type <= std::numeric_limits<std::uint16_t>::max()
            && intMatches(field, active->type);
    }

    bool boolean(const DRW_Variant& field, const DRW_PointCloudEx& cloud) {
        if (!active) {
            if (locked)
                return false;
            locked = true;
            return intMatches(field, cloud.isLocked);
        }
        if (booleans >= 2u)
            return false;
        return intMatches(field, booleans++ == 0 ? active->isInside : active->isInverted);
    }

    bool count(const DRW_Variant& field, const DRW_PointCloudEx& cloud,
               std::size_t occurrence) {
        if (!active)
            return cloud.croppingCount == 0 && occurrence < 2u
                && intMatches(field, occurrence == 0 ? cloud.unknownInt0 : cloud.unknownInt1);
        if (plane != 3u || directions != 6u || hasPointCount || active->pointCount < 0
            || active->points.size() != static_cast<std::size_t>(active->pointCount))
            return false;
        hasPointCount = true;
        return intMatches(field, active->pointCount);
    }

    bool point(const DRW_Variant& field, const DRW_PointCloudEx& cloud) {
        const auto component = static_cast<std::size_t>(field.code() / 10 - 1);
        if (!active)
            return componentMatches(field, cloud.ucsOrigin, component);
        if (plane < 3u)
            return component == plane++ && componentMatches(field, active->cropPlane, component);
        if (!hasPointCount || pointComponent != component || pointIndex >= active->points.size()
            || !componentMatches(field, active->points[pointIndex], component))
            return false;
        if (++pointComponent == 3u) {
            pointComponent = 0u;
            ++pointIndex;
        }
        return true;
    }

    bool direction(const DRW_Variant& field) {
        const auto component = static_cast<std::size_t>(field.code() / 10 - 21);
        if (!active || directions >= 6u || directions % 3u != component)
            return false;
        const auto& axis = directions++ < 3u ? active->cropXDirection : active->cropYDirection;
        return componentMatches(field, axis, component);
    }
};

bool exFieldMatches(const DRW_Variant& field, const DRW_PointCloudEx& cloud,
                    std::size_t occurrence, CropFields& crops) {
    const int code = field.code();
    switch (code) {
    case 1: {
        const std::string* names[] = {&cloud.name, &cloud.intensityColorScheme,
            &cloud.currentColorScheme, &cloud.classificationColorScheme};
        return occurrence < 4u && textMatches(field, *names[occurrence]);
    }
    case 10: case 11: case 12:
    case 20: case 21: case 22:
    case 30: case 31: case 32: {
        const auto& point = code % 10 == 0 ? cloud.extentsMin
            : code % 10 == 1 ? cloud.extentsMax : cloud.ucsOrigin;
        return occurrence == 0 && componentMatches(field, point,
            static_cast<std::size_t>(code / 10 - 1));
    }
    case 13: case 23: case 33:
        return crops.point(field, cloud);
    case 40:
        return occurrence < 2u && realMatches(field,
            occurrence == 0 ? cloud.elevationMin : cloud.elevationMax);
    case 41:
        return occurrence == 0 && realMatches(field, cloud.elevationMax);
    case 70:
        return occurrence == 0 && cloud.classVersion <= std::numeric_limits<std::uint16_t>::max()
            && intMatches(field, static_cast<int>(cloud.classVersion));
    case 71:
        return occurrence < 2u && intMatches(field, occurrence == 0
            ? cloud.stylizationType : cloud.intensityOutOfRangeBehavior);
    case 72:
        return occurrence == 0 && intMatches(field, cloud.elevationOutOfRangeBehavior);
    case 90: case 91:
        return occurrence == 0 && field.type() == DRW_Variant::INTEGER
            && static_cast<double>(field.i_val()) == (code == 90 ? cloud.intensityMin : cloud.intensityMax);
    case 92:
        return occurrence == 0 && intMatches(field, cloud.croppingCount);
    case 93:
        return crops.count(field, cloud, occurrence);
    case 210: case 220: case 230:
    case 211: case 221: case 231:
    case 212: case 222: case 232:
        return occurrence == 0 && directionMatches(field, cloud);
    case 213: case 223: case 233:
        return crops.direction(field);
    case 280:
        return crops.begin(field, cloud);
    case 290:
        return crops.boolean(field, cloud);
    case 291: return occurrence == 0 && intMatches(field, cloud.showIntensity);
    case 292: return occurrence == 0 && intMatches(field, cloud.elevationApplyToFixedRange);
    case 293: return occurrence == 0 && intMatches(field, cloud.intensityAsGradient);
    case 294: return occurrence == 0 && intMatches(field, cloud.elevationAsGradient);
    case 295: return occurrence == 0 && intMatches(field, cloud.showCropping);
    case 330: return occurrence == 0 && handleMatches(field, cloud.definitionHandle);
    case 360: return occurrence == 0 && handleMatches(field, cloud.reactorHandle);
    default: return false;
    }
}
} // namespace point_cloud_source

bool pointCloudSourceFieldProfileComplete(
        const DRW_DxfPhysicalEntitySource& record,
        const DRW_PointCloud& cloud, DRW::Version version,
        bool binary, bool allowDefinitionReferences = false) noexcept {
    if (!pointCloudPhysicalRecordValid(record, "POINTCLOUD", version, binary)
        || version < DRW::AC1027
        || (allowDefinitionReferences
            ? (cloud.definitionHandle == 0u
                || cloud.definitionHandle == DRW::NoHandle
                || cloud.reactorHandle == 0u
                || cloud.reactorHandle == DRW::NoHandle)
            : (cloud.definitionHandle != 0u || cloud.reactorHandle != 0u))
        || cloud.showIntensity
        || cloud.showClipping || cloud.clippingCount != 0
        || !cloud.clippings.empty()
        || cloud.space != DRW::ModelSpace
        || cloud.parentHandle != DRW::DxfModelSpaceBlockRecordHandle
        || cloud.classVersion > std::numeric_limits<std::uint16_t>::max()
        || cloud.sourceFileCount < 0
        || cloud.sourceFileCount > static_cast<int>(DRW_PointCloud::kMaxItems)
        || cloud.sourceFiles.size()
            != static_cast<std::size_t>(cloud.sourceFileCount)
        || cloud.pointCount > static_cast<std::uint64_t>(
               std::numeric_limits<std::int32_t>::max())
        || cloud.intensityScheme < 0
        || cloud.intensityScheme
            > std::numeric_limits<std::uint16_t>::max())
        return false;
    const auto finite = [](const DRW_Coord& value) {
        return std::isfinite(value.x) && std::isfinite(value.y)
            && std::isfinite(value.z);
    };
    if (!finite(cloud.origin) || !finite(cloud.extentsMin)
        || !finite(cloud.extentsMax) || !finite(cloud.ucsOrigin)
        || !finite(cloud.ucsXDirection) || !finite(cloud.ucsYDirection)
        || !finite(cloud.ucsZDirection)
        || !std::isfinite(cloud.intensityStyle.minIntensity)
        || !std::isfinite(cloud.intensityStyle.maxIntensity)
        || !std::isfinite(cloud.intensityStyle.lowThreshold)
        || !std::isfinite(cloud.intensityStyle.highThreshold))
        return false;
    std::size_t body = 0;
    return point_cloud_source::matchHeader(record, cloud, true, body)
        && point_cloud_source::classicBodyMatches(record, body, cloud, allowDefinitionReferences);
}

bool pointCloudExSourceFieldProfileComplete(
        const DRW_DxfPhysicalEntitySource& record,
        const DRW_PointCloudEx& cloud, DRW::Version version,
        bool binary) noexcept {
    if (!pointCloudExPhysicalRecordValid(record, version, binary)
        || version < DRW::AC1027 || cloud.croppingCount < 0
        || cloud.croppings.size() != static_cast<std::size_t>(cloud.croppingCount))
        return false;
    std::size_t body = 0;
    if (!point_cloud_source::matchHeader(record, cloud, false, body))
        return false;
    point_cloud_source::CropFields crops;
    std::array<std::size_t, 361> counts{};
    for (std::size_t i = body; i < record.groups.size(); ++i) {
        if (record.spans[i].ignoredComment)
            continue;
        const auto& field = record.groups[i];
        const int code = field.code();
        if (code < 0 || static_cast<std::size_t>(code) >= counts.size()
            || !point_cloud_source::exFieldMatches(field, cloud, counts[code]++, crops))
            return false;
    }
    return counts[70] == 1u && counts[92] == 1u
        && counts[330] == 1u && counts[360] == 1u
        && counts[93] == (cloud.croppings.empty() ? 2u : cloud.croppings.size())
        && crops.cropCount == cloud.croppings.size() && crops.complete();
}

bool pointCloudExDispatchMatchesRecord(
        const DRW_DxfPhysicalEntitySource& record,
        const DRW_DxfPhysicalRecordSpan& begin,
        const DRW_DxfPhysicalRecordSpan& end) noexcept {
    return record.marker.ordinal == begin.ordinal
        && record.marker.beginOffset == begin.beginOffset
        && record.marker.endOffset == begin.endOffset
        && record.marker.ignoredComment == begin.ignoredComment
        && record.endOrdinal == end.ordinal
        && record.endOffset == end.beginOffset;
}

bool estimateNavisworksDefinitionBytes(
        const DRW_NavisworksModelDef& value, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_NavisworksModelDef);
    itemCount = value.reactorHandles.size();
    if (value.tType != DRW::NAVISWORKSMODELDEF
        || value.m_flags < 0
        || value.m_flags > DRW_NavisworksModelDef::kMaxFlags
        || value.m_path.size() > DRW_NavisworksModelDef::kMaxPathLength
        || itemCount > kMaxAdapterPointCloudObjectItems
        || !addTableEntryRetainedBytes(value, estimate))
        return false;
    const auto addItems = [&itemCount](std::size_t count) noexcept {
        if (itemCount > kMaxAdapterPointCloudObjectItems
            || count > kMaxAdapterPointCloudObjectItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    if (!addItems(value.extData.size()) || !addItems(value.appData.size()))
        return false;
    for (const auto& group : value.appData) {
        if (!addItems(group.size()))
            return false;
    }
    if (!addStringPayloadBytes(value.m_path, estimate))
        return false;
    return estimate <= kMaxAdapterPointCloudObjectRetainedBytes;
}

bool estimatePointCloudColorMapBytes(
        const DRW_PointCloudColorMap& value, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_PointCloudColorMap);
    itemCount = value.reactorHandles.size();
    const auto addItems = [&itemCount](std::size_t count) noexcept {
        if (itemCount > kMaxAdapterPointCloudObjectItems
            || count > kMaxAdapterPointCloudObjectItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    const auto addRamps = [&estimate, &addItems](
            const std::vector<DRW_PointCloudColorMapRamp>& ramps) noexcept {
        if (!addVectorPayloadBytes(ramps, estimate)
            || !addItems(ramps.size()))
            return false;
        for (const DRW_PointCloudColorMapRamp& ramp : ramps) {
            if (ramp.m_classVersion < 0
                || ramp.m_classVersion
                    > DRW_PointCloudColorMap::kMaxClassVersion
                || ramp.m_rampCount
                    > DRW_PointCloudColorMap::kMaxColorsPerRamp
                || ramp.m_colorSchemes.size() > ramp.m_rampCount
                || !addVectorPayloadBytes(ramp.m_colorSchemes, estimate)
                || !addItems(ramp.m_colorSchemes.size()))
                return false;
            for (const UTF8STRING& scheme : ramp.m_colorSchemes) {
                if (scheme.size()
                        > DRW_PointCloudColorMap::kMaxColorSchemeLength
                    || !addStringPayloadBytes(scheme, estimate))
                    return false;
            }
        }
        return true;
    };
    if (value.tType != DRW::POINTCLOUDCOLORMAP
        || value.m_classVersion < 0
        || value.m_classVersion > DRW_PointCloudColorMap::kMaxClassVersion
        || value.m_colorRampCount > DRW_PointCloudColorMap::kMaxRamps
        || value.m_classificationColorRampCount
               > DRW_PointCloudColorMap::kMaxRamps
        || value.m_colorRampCount != value.m_colorRamps.size()
        || value.m_classificationColorRampCount
               != value.m_classificationColorRamps.size()
        || itemCount > kMaxAdapterPointCloudObjectItems
        || !addTableEntryRetainedBytes(value, estimate)
        || !addStringPayloadBytes(value.m_defaultIntensityColorScheme,
                                  estimate)
        || !addStringPayloadBytes(value.m_defaultElevationColorScheme,
                                  estimate)
        || !addStringPayloadBytes(
            value.m_defaultClassificationColorScheme, estimate)
        || value.m_defaultIntensityColorScheme.size()
               > DRW_PointCloudColorMap::kMaxColorSchemeLength
        || value.m_defaultElevationColorScheme.size()
               > DRW_PointCloudColorMap::kMaxColorSchemeLength
        || value.m_defaultClassificationColorScheme.size()
               > DRW_PointCloudColorMap::kMaxColorSchemeLength
        || !addRamps(value.m_colorRamps)
        || !addRamps(value.m_classificationColorRamps))
        return false;
    if (!addItems(value.extData.size()) || !addItems(value.appData.size()))
        return false;
    for (const auto& group : value.appData) {
        if (!addItems(group.size()))
            return false;
    }
    return estimate <= kMaxAdapterPointCloudObjectRetainedBytes;
}

template <typename T, typename Estimate>
void retainPointCloudObjectTyped(
        dx_data* data, std::list<T>& records, const T& value,
        Estimate estimate) noexcept {
    if (data == nullptr || data->pointCloudObjectCaptureFailed)
        return;
    if (data->pointCloudObjectRetainedRecords
        >= kMaxAdapterPointCloudObjectRecords) {
        data->pointCloudObjectCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimate(value, estimatedBytes, itemCount)
        || data->pointCloudObjectRetainedItems
            > kMaxAdapterPointCloudObjectItems
        || itemCount > kMaxAdapterPointCloudObjectItems
                            - data->pointCloudObjectRetainedItems
        || data->pointCloudObjectRetainedBytes
            > kMaxAdapterPointCloudObjectRetainedBytes
        || estimatedBytes > kMaxAdapterPointCloudObjectRetainedBytes
                                - data->pointCloudObjectRetainedBytes) {
        data->pointCloudObjectCaptureFailed = true;
        return;
    }

    try {
        records.push_back(value);
        ++data->pointCloudObjectRetainedRecords;
        data->pointCloudObjectRetainedItems += itemCount;
        data->pointCloudObjectRetainedBytes += estimatedBytes;
    } catch (...) {
        data->pointCloudObjectCaptureFailed = true;
    }
}

bool estimateDictionaryWithDefaultTypedBytes(
        const DRW_DictionaryWithDefault& dictionary,
        std::size_t& estimate, std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_DictionaryWithDefault);
    itemCount = dictionary.m_entries.size();
    if (itemCount > DRW_Dictionary::kMaxEntries
        || !addTableEntryRetainedBytes(dictionary, estimate)
        || !addAssociativeSlotBytes(itemCount,
                sizeof(DRW_Dictionary::Entry), estimate))
        return false;
    for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
        if (!addStringPayloadBytes(entry.m_name, estimate))
            return false;
    }
    return estimate <= kMaxAdapterDictionaryDefaultTypedRetainedBytes;
}

bool estimateDictionaryTypedBytes(
        const DRW_Dictionary& dictionary, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_Dictionary);
    itemCount = dictionary.m_entries.size();
    if (itemCount > DRW_Dictionary::kMaxEntries
        || !addTableEntryRetainedBytes(dictionary, estimate)
        || !addAssociativeSlotBytes(itemCount,
                sizeof(DRW_Dictionary::Entry), estimate))
        return false;
    for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
        if (!addStringPayloadBytes(entry.m_name, estimate))
            return false;
    }
    return estimate <= kMaxAdapterDictionaryTypedRetainedBytes;
}

bool estimateDxfClassTypedBytes(
        const DRW_Class& dxfClass, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_Class);
    return addStringPayloadBytes(dxfClass.recName, estimate)
        && addStringPayloadBytes(dxfClass.className, estimate)
        && addStringPayloadBytes(dxfClass.appName, estimate)
        && estimate <= kMaxAdapterDxfClassRetainedBytes;
}

void retainDxfClassTyped(dx_data* data, const DRW_Class& dxfClass) {
    if (data == nullptr || data->dxfClassCaptureFailed)
        return;
    if (data->dxfClassRetainedRecords >= kMaxAdapterDxfClassRecords) {
        data->dxfClassCaptureFailed = true;
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateDxfClassTypedBytes(dxfClass, estimatedBytes)
        || data->dxfClassRetainedBytes
            > kMaxAdapterDxfClassRetainedBytes
        || estimatedBytes > kMaxAdapterDxfClassRetainedBytes
                                - data->dxfClassRetainedBytes) {
        data->dxfClassCaptureFailed = true;
        return;
    }

    try {
        data->dxfClasses.push_back(dxfClass);
    } catch (...) {
        data->dxfClassCaptureFailed = true;
        return;
    }
    ++data->dxfClassRetainedRecords;
    data->dxfClassRetainedBytes += estimatedBytes;
}

bool estimateAcDbPlaceholderTypedBytes(
        const DRW_AcDbPlaceholder& placeholder,
        std::size_t& estimate, std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_AcDbPlaceholder);
    itemCount = 0u;
    return addTableEntryRetainedBytes(placeholder, estimate)
        && estimate <= kMaxAdapterDictionaryDefaultTypedRetainedBytes;
}

template <typename Store>
void retainDictionaryTyped(
        dx_data* data, const DRW_Dictionary& dictionary,
        std::size_t listNodeLinkBytes, Store store) {
    if (data == nullptr || data->dictionaryCaptureFailed)
        return;
    const auto reject = [data](bool resourceLimit) {
        data->dictionaryCaptureFailed = true;
        if (data->sourceFormat == dx_source_format::DXF
            && data->associativeDxfImport.generation
                == data->importGeneration) {
            data->associativeDxfImport.resourceLimitExceeded =
                data->associativeDxfImport.resourceLimitExceeded
                || resourceLimit;
            data->associativeDxfImport.captureFailed =
                data->associativeDxfImport.captureFailed || !resourceLimit;
        }
    };
    if (data->dictionaryRetainedRecords
        >= kMaxAdapterDictionaryTypedRecords) {
        reject(true);
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateDictionaryTypedBytes(dictionary, estimatedBytes, itemCount)
        || listNodeLinkBytes > kMaxAdapterDictionaryTypedRetainedBytes
        || estimatedBytes > kMaxAdapterDictionaryTypedRetainedBytes
                                - listNodeLinkBytes) {
        reject(true);
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (data->dictionaryRetainedEntries
            > kMaxAdapterDictionaryTypedEntries
        || itemCount > kMaxAdapterDictionaryTypedEntries
                            - data->dictionaryRetainedEntries
        || data->dictionaryRetainedBytes
            > kMaxAdapterDictionaryTypedRetainedBytes
        || estimatedBytes > kMaxAdapterDictionaryTypedRetainedBytes
                                - data->dictionaryRetainedBytes) {
        reject(true);
        return;
    }

    try {
        store();
    } catch (...) {
        reject(false);
        return;
    }
    ++data->dictionaryRetainedRecords;
    data->dictionaryRetainedEntries += itemCount;
    data->dictionaryRetainedBytes += estimatedBytes;
}

bool estimateXRecordTypedBytes(
        const DRW_XRecord& record, std::size_t& estimate,
        std::size_t& itemCount) noexcept {
    estimate = sizeof(DRW_XRecord);
    itemCount = 0u;
    const auto addItems = [&itemCount](std::size_t count) {
        if (itemCount > kMaxAdapterXRecordItems
            || count > kMaxAdapterXRecordItems - itemCount)
            return false;
        itemCount += count;
        return true;
    };
    const auto addPayload = [&]() {
        if (!addTableEntryRetainedBytes(record, estimate)
            || !addAssociativeSlotBytes(record.m_handleValues.size(),
                    sizeof(std::pair<int, std::uint32_t>), estimate)
            || !addVectorPayloadBytes(record.m_rawData, estimate)
            || !addItems(record.m_values.size())
            || !addItems(record.m_handleValues.size())
            || !addItems(record.m_dataEntries.size()))
            return false;
        for (const DRW_Variant& value : record.m_values) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
        for (const DRW_Variant& value : record.m_dataEntries) {
            if (!estimateTableEntryVariantBytes(&value, estimate))
                return false;
        }
        return true;
    };

    if (!addPayload())
        return false;
    // Parsing unsupported DWG data retains an immutable source snapshot so
    // later edits cannot authorize replay. The snapshot duplicates the public
    // payload; conservatively charge its complete dynamic footprint per
    // callback copy, even though the snapshot allocation is shared.
    if (record.hasDwgRawDataSourceRecord()
        && (!addAssociativeRetainedBytes(sizeof(DRW_XRecord), estimate)
            || !addPayload()))
        return false;
    return estimate <= kMaxAdapterXRecordRetainedBytes;
}

bool estimateMaterialTypedBytes(
        const DRW_Material& material, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_Material);
    return addTableEntryRetainedBytes(material, estimate)
        && addStringPayloadBytes(material.m_name, estimate)
        && addStringPayloadBytes(material.m_description, estimate)
        && addStringPayloadBytes(material.m_diffuseMapFileName, estimate)
        && addStringPayloadBytes(material.m_specularMapFileName, estimate)
        && addStringPayloadBytes(material.m_reflectionMapFileName, estimate)
        && addStringPayloadBytes(material.m_opacityMapFileName, estimate)
        && addStringPayloadBytes(material.m_bumpMapFileName, estimate)
        && addStringPayloadBytes(material.m_refractionMapFileName, estimate)
        && addStringPayloadBytes(material.m_normalMapFileName, estimate)
        && addVectorPayloadBytes(material.dwgRawData(), estimate)
        && estimate <= kMaxAdapterMaterialTypedRetainedBytes;
}

bool estimateBackgroundTypedBytes(
        const DRW_Background& background, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_Background);
    return addTableEntryRetainedBytes(background, estimate)
        && addStringPayloadBytes(background.m_fileName, estimate)
        && addStringPayloadBytes(background.m_iblName, estimate)
        && estimate <= kMaxAdapterBackgroundSunTypedRetainedBytes;
}

bool estimateSunTypedBytes(
        const DRW_Sun& sun, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_Sun);
    return addTableEntryRetainedBytes(sun, estimate)
        && estimate <= kMaxAdapterBackgroundSunTypedRetainedBytes;
}

bool estimateVisualStyleTypedBytes(
        const DRW_VisualStyle& style, std::size_t& estimate) noexcept {
    estimate = sizeof(DRW_VisualStyle);
    if (!addTableEntryRetainedBytes(style, estimate)
        || !addStringPayloadBytes(style.desc, estimate)
        || !addStringPayloadBytes(style.m_body.strokes, estimate))
        return false;
    for (const DRW_VisualStyleColor& color : style.m_body.m_encoding.colors) {
        if (!addStringPayloadBytes(color.name, estimate)
            || !addStringPayloadBytes(color.bookName, estimate))
            return false;
    }
    return estimate <= dx_data::kMaxVisualStyleTypedRetainedBytes;
}

void retainXRecordTyped(dx_data* data, const DRW_XRecord& record) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (data == nullptr || data->xRecordCaptureFailed)
        return;
    const auto reject = [data]() { data->xRecordCaptureFailed = true; };
    if (data->xRecordRetainedRecords >= kMaxAdapterXRecordRecords) {
        reject();
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimateXRecordTypedBytes(record, estimatedBytes, itemCount)
        || estimatedBytes > kMaxAdapterXRecordRetainedBytes
                                - listNodeLinkBytes) {
        reject();
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (data->xRecordRetainedItems > kMaxAdapterXRecordItems
        || itemCount > kMaxAdapterXRecordItems - data->xRecordRetainedItems
        || data->xRecordRetainedBytes > kMaxAdapterXRecordRetainedBytes
        || estimatedBytes > kMaxAdapterXRecordRetainedBytes
                                - data->xRecordRetainedBytes) {
        reject();
        return;
    }

    try {
        data->xRecords.push_back(record);
    } catch (...) {
        reject();
        return;
    }
    ++data->xRecordRetainedRecords;
    data->xRecordRetainedItems += itemCount;
    data->xRecordRetainedBytes += estimatedBytes;
}

void retainDxfXRecordCompatibilitySource(
        dx_data* data, const DRW_XRecord& record) noexcept {
    if (data == nullptr || data->sourceFormat != dx_source_format::DXF
        || data->dxfXRecordCompatibilitySourceCaptureFailed)
        return;
    const auto& values = record.m_dataEntries.empty()
        ? record.m_values : record.m_dataEntries;
    const bool hasDwgCompatibilityCode = std::any_of(
        values.cbegin(), values.cend(), [](const DRW_Variant& value) {
            return isDxfXRecordDwgCompatibilityCode(value.code());
        }) || std::any_of(record.m_handleValues.cbegin(),
                          record.m_handleValues.cend(),
            [](const std::pair<int, std::uint32_t>& value) {
                return isDxfXRecordDwgCompatibilityCode(value.first);
            });
    std::size_t group330 = 0u, group331 = 0u, group370 = 0u;
    bool layerStateValuesExact = values.size() == 27u;
    for (const DRW_Variant& value : values) {
        if (value.code() == 330)
            ++group330;
        else if (value.code() == 331)
            ++group331;
        else if (value.code() == 370) {
            ++group370;
            if (value.type() != DRW_Variant::INTEGER || value.i_val() != -3)
                layerStateValuesExact = false;
        }
    }
    layerStateValuesExact = layerStateValuesExact && group330 == 4u
        && group331 == 4u && group370 == 4u
        && std::none_of(record.m_handleValues.cbegin(),
            record.m_handleValues.cend(), [](const auto& value) {
                return isDxfXRecordLayerStateCompatibilityCode(value.first);
            });
    const bool hasCompatibilityCode = hasDwgCompatibilityCode
        || layerStateValuesExact;
    if (!hasCompatibilityCode)
        return;

    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    std::size_t modelBytes = 0u;
    std::size_t itemCount = 0u;
    const auto reject = [data]() {
        data->dxfXRecordCompatibilitySourceCaptureFailed = true;
    };
    if (data->importGeneration == 0u
        || data->dxfXRecordCompatibilitySources.size()
            >= kMaxAdapterXRecordRecords
        || !estimateXRecordTypedBytes(record, modelBytes, itemCount)
        || modelBytes < sizeof(DRW_XRecord)) {
        reject();
        return;
    }
    const std::size_t retainedBytes =
        modelBytes - sizeof(DRW_XRecord)
        + sizeof(dx_dxfXRecordCompatibilitySource) + listNodeLinkBytes;
    if (data->dxfXRecordCompatibilitySourceBytes
            > kMaxAdapterXRecordRetainedBytes
        || retainedBytes > kMaxAdapterXRecordRetainedBytes
                - data->dxfXRecordCompatibilitySourceBytes) {
        reject();
        return;
    }
    try {
        data->dxfXRecordCompatibilitySources.push_back(
            dx_dxfXRecordCompatibilitySource{
                data->importGeneration, record});
        data->dxfXRecordCompatibilitySourceBytes += retainedBytes;
    } catch (...) {
        reject();
    }
}

void retainMaterialTyped(dx_data* data, const DRW_Material& material) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (data == nullptr || data->materialCaptureFailed)
        return;
    const auto reject = [data](bool resourceLimit) {
        data->materialCaptureFailed = true;
        if (resourceLimit)
            data->materialImport.resourceLimitExceeded = true;
        else
            data->materialImport.captureFailed = true;
    };
    if (data->materialRetainedRecords >= kMaxAdapterMaterialTypedRecords) {
        reject(true);
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateMaterialTypedBytes(material, estimatedBytes)
        || estimatedBytes > kMaxAdapterMaterialTypedRetainedBytes
                                - listNodeLinkBytes) {
        reject(true);
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (data->materialRetainedBytes
            > kMaxAdapterMaterialTypedRetainedBytes
        || estimatedBytes > kMaxAdapterMaterialTypedRetainedBytes
                                - data->materialRetainedBytes) {
        reject(true);
        return;
    }

    try {
        data->materials.push_back(material);
    } catch (...) {
        reject(false);
        return;
    }
    ++data->materialRetainedRecords;
    data->materialRetainedBytes += estimatedBytes;
}

template <typename Record, typename Estimate>
void retainBackgroundSunTyped(
        dx_data* data, std::list<Record>& destination,
        const Record& record, Estimate estimate) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (data == nullptr || data->backgroundSunTypedCaptureFailed)
        return;
    const auto reject = [data]() {
        data->backgroundSunTypedCaptureFailed = true;
    };
    if (data->backgroundSunTypedRetainedRecords
        >= kMaxAdapterBackgroundSunTypedRecords) {
        reject();
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimate(record, estimatedBytes)
        || estimatedBytes
            > kMaxAdapterBackgroundSunTypedRetainedBytes
                - listNodeLinkBytes) {
        reject();
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (data->backgroundSunTypedRetainedBytes
            > kMaxAdapterBackgroundSunTypedRetainedBytes
        || estimatedBytes > kMaxAdapterBackgroundSunTypedRetainedBytes
                                - data->backgroundSunTypedRetainedBytes) {
        reject();
        return;
    }

    try {
        destination.push_back(record);
    } catch (...) {
        reject();
        return;
    }
    ++data->backgroundSunTypedRetainedRecords;
    data->backgroundSunTypedRetainedBytes += estimatedBytes;
}

void retainVisualStyleTyped(dx_data* data, const DRW_VisualStyle& style) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (data == nullptr || data->visualStyleTypedCaptureFailed)
        return;
    dx_visualStyleImportReceipt& receipt = data->visualStyleImport;
    const auto rejectResourceLimit = [&]() {
        data->visualStyleTypedCaptureFailed = true;
        receipt.typedResourceLimitExceeded = true;
        receipt.resourceLimitExceeded = true;
    };
    const auto rejectCapture = [&]() {
        data->visualStyleTypedCaptureFailed = true;
        receipt.typedCaptureFailed = true;
        receipt.captureFailed = true;
    };
    if (data->visualStyleTypedRetainedRecords
        >= dx_data::kMaxVisualStyleTypedRetainedRecords) {
        rejectResourceLimit();
        return;
    }

    std::size_t estimatedBytes = 0u;
    if (!estimateVisualStyleTypedBytes(style, estimatedBytes)
        || estimatedBytes > dx_data::kMaxVisualStyleTypedRetainedBytes
                                - listNodeLinkBytes) {
        rejectResourceLimit();
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (data->visualStyleTypedRetainedBytes
            > dx_data::kMaxVisualStyleTypedRetainedBytes
        || estimatedBytes > dx_data::kMaxVisualStyleTypedRetainedBytes
                                - data->visualStyleTypedRetainedBytes) {
        rejectResourceLimit();
        return;
    }

    try {
        data->visualStyles.push_back(style);
    } catch (...) {
        rejectCapture();
        return;
    }
    ++data->visualStyleTypedRetainedRecords;
    data->visualStyleTypedRetainedBytes += estimatedBytes;
    receipt.typedRetainedRecords = data->visualStyleTypedRetainedRecords;
    receipt.typedRetainedBytes = data->visualStyleTypedRetainedBytes;
}

template <typename Record, typename Estimate>
void retainDictionaryDefaultTyped(
        dx_data* data, std::list<Record>& destination,
        const Record& record, Estimate estimate) {
    constexpr std::size_t listNodeLinkBytes = 2u * sizeof(void*);
    if (data == nullptr || data->dictionaryDefaultTypedCaptureFailed)
        return;

    dx_dictionaryDefaultImportReceipt& receipt =
        data->dictionaryDefaultImport;
    const bool trackedImport = data->sourceFormat == dx_source_format::DXF
        && receipt.generation == data->importGeneration;
    const auto reject = [&](bool resourceLimit) {
        data->dictionaryDefaultTypedCaptureFailed = true;
        if (data->sourceFormat == dx_source_format::DXF) {
            receipt.resourceLimitExceeded =
                receipt.resourceLimitExceeded || resourceLimit;
            receipt.captureFailed = receipt.captureFailed || !resourceLimit;
        }
    };
    if (data->sourceFormat == dx_source_format::DXF && !trackedImport) {
        reject(false);
        return;
    }
    if (data->dictionaryDefaultTypedRetainedRecords
        >= kMaxAdapterDictionaryDefaultTypedRecords) {
        reject(true);
        return;
    }

    std::size_t estimatedBytes = 0u;
    std::size_t itemCount = 0u;
    if (!estimate(record, estimatedBytes, itemCount)
        || estimatedBytes > kMaxAdapterDictionaryDefaultTypedRetainedBytes
                                - listNodeLinkBytes) {
        reject(true);
        return;
    }
    estimatedBytes += listNodeLinkBytes;
    if (data->dictionaryDefaultTypedRetainedItems
            > kMaxAdapterDictionaryDefaultTypedItems
        || itemCount > kMaxAdapterDictionaryDefaultTypedItems
                            - data->dictionaryDefaultTypedRetainedItems
        || data->dictionaryDefaultTypedRetainedBytes
            > kMaxAdapterDictionaryDefaultTypedRetainedBytes
        || estimatedBytes > kMaxAdapterDictionaryDefaultTypedRetainedBytes
                                - data->dictionaryDefaultTypedRetainedBytes) {
        reject(true);
        return;
    }

    try {
        destination.push_back(record);
        ++data->dictionaryDefaultTypedRetainedRecords;
        data->dictionaryDefaultTypedRetainedItems += itemCount;
        data->dictionaryDefaultTypedRetainedBytes += estimatedBytes;
    } catch (...) {
        reject(false);
    }
}
}

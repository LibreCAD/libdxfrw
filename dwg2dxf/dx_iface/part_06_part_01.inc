namespace {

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

    enum class Scope : std::uint8_t { Header, Entity, PointCloud };
    Scope scope = Scope::Header;
    std::size_t subclassCount = 0u;
    std::size_t sourceFileIndex = 0u;
    bool entityHandleMatched = false;
    bool entityOwnerMatched = false;
    std::size_t classVersionCount = 0u;
    std::size_t sourceCountCount = 0u;
    std::size_t pointCountCount = 0u;
    std::size_t definitionReferenceCount = 0u;
    std::size_t reactorReferenceCount = 0u;
    std::array<std::size_t, 1072u> commonCounts{};
    std::array<std::size_t, 1072u> bodyCounts{};
    const auto isText = [](const DRW_Variant& field) {
        return field.type() == DRW_Variant::STRING
            && field.content.s != nullptr;
    };
    const auto isInt = [](const DRW_Variant& field) {
        return field.type() == DRW_Variant::INTEGER;
    };
    const auto isReal = [](const DRW_Variant& field) {
        return field.type() == DRW_Variant::DOUBLE
            && std::isfinite(field.content.d);
    };
    const auto sameReal = [](double left, double right) {
        return std::memcmp(&left, &right, sizeof(left)) == 0;
    };
    const auto handleMatches = [](const DRW_Variant& field,
                                  std::uint32_t expected,
                                  bool requireNonzero) {
        if (field.type() != DRW_Variant::STRING || field.content.s == nullptr
            || field.content.s->empty())
            return false;
        const std::string& text = *field.content.s;
        std::uint64_t parsedHandle = 0u;
        const auto parsed = std::from_chars(
            text.data(), text.data() + text.size(), parsedHandle, 16);
        return parsed.ec == std::errc{}
            && parsed.ptr == text.data() + text.size()
            && parsedHandle <= (std::numeric_limits<std::uint32_t>::max)()
            && parsedHandle == expected
            && (!requireNonzero || (expected != 0u
                                    && expected != DRW::NoHandle));
    };
    const auto increment = [](std::array<std::size_t, 1072u>& counts,
                              int code) {
        if (code < 0 || static_cast<std::size_t>(code) >= counts.size()
            || counts[static_cast<std::size_t>(code)]
                == (std::numeric_limits<std::size_t>::max)())
            return false;
        ++counts[static_cast<std::size_t>(code)];
        return true;
    };
    for (std::size_t i = 0u; i < record.groups.size(); ++i) {
        const DRW_Variant& field = record.groups[i];
        const int code = field.code();
        if (record.spans[i].ignoredComment)
            continue;
        if (code == 102 || (code >= 1000 && code <= 1071))
            return false;
        if (code == 100) {
            if (!isText(field))
                return false;
            const std::string& subclass = *field.content.s;
            if (subclassCount == 0u && subclass == "AcDbEntity")
                scope = Scope::Entity;
            else if (subclassCount == 1u && subclass == "AcDbPointCloud")
                scope = Scope::PointCloud;
            else
                return false;
            ++subclassCount;
            continue;
        }
        if (scope != Scope::PointCloud) {
            bool projected = false;
            switch (code) {
            case 5: case 6: case 8: case 330: case 347: case 348:
            case 360: case 390: case 430:
                projected = isText(field);
                break;
            case 48:
                projected = isReal(field);
                break;
            case 60: case 62: case 67: case 284: case 370: case 420:
            case 440:
                projected = isInt(field);
                break;
            case 160: case 310:
                return false;
            default:
                break;
            }
            if (!projected || !increment(commonCounts, code))
                return false;
            if (code == 5) {
                entityHandleMatched = handleMatches(field, cloud.handle, true);
                if (!entityHandleMatched)
                    return false;
            } else if (code == 6) {
                if (*field.content.s != cloud.lineType)
                    return false;
            } else if (code == 8) {
                if (*field.content.s != cloud.layer)
                    return false;
            } else if (code == 330) {
                entityOwnerMatched =
                    handleMatches(field, cloud.parentHandle, true);
                if (!entityOwnerMatched)
                    return false;
            } else if (code == 347) {
                if (!handleMatches(field, cloud.material, false))
                    return false;
            } else if (code == 348) {
                if (!handleMatches(field, cloud.fullVisualStyleHandle, false))
                    return false;
            } else if (code == 360) {
                if (!handleMatches(field, cloud.xDictHandle, false))
                    return false;
            } else if (code == 390) {
                if (!handleMatches(field,
                        static_cast<std::uint32_t>(cloud.plotStyle), false))
                    return false;
            } else if (code == 430) {
                if (*field.content.s != cloud.colorName)
                    return false;
            } else if (code == 48) {
                if (!sameReal(field.content.d, cloud.ltypeScale))
                    return false;
            } else if (code == 60) {
                if ((field.i_val() != 0 && field.i_val() != 1)
                    || cloud.visible != (field.i_val() == 0))
                    return false;
            } else if (code == 62) {
                if (field.i_val() != cloud.color)
                    return false;
            } else if (code == 67) {
                if (field.i_val() != static_cast<int>(cloud.space))
                    return false;
            } else if (code == 284) {
                if (field.i_val() != static_cast<int>(cloud.shadow))
                    return false;
            } else if (code == 370) {
                if (field.i_val()
                    != DRW_LW_Conv::lineWidth2dxfInt(cloud.lWeight))
                    return false;
            } else if (code == 420) {
                if (field.i_val() != cloud.color24)
                    return false;
            } else if (code == 440) {
                if (field.i_val() != cloud.transparency)
                    return false;
            }
            continue;
        }

        if (!increment(bodyCounts, code))
            return false;
        switch (code) {
        case 70:
            if (!isInt(field) || field.i_val()
                    != static_cast<int>(cloud.classVersion))
                return false;
            ++classVersionCount;
            break;
        case 10: case 20: case 30:
        case 11: case 21: case 31:
        case 12: case 22: case 32:
        case 13: case 23: case 33:
        case 210: case 220: case 230:
        case 211: case 221: case 231:
        case 212: case 222: case 232: {
            if (!isReal(field))
                return false;
            const DRW_Coord* point = nullptr;
            int componentCode = 0;
            if (code >= 210) {
                switch (code % 10) {
                case 0: point = &cloud.ucsXDirection; break;
                case 1: point = &cloud.ucsYDirection; break;
                case 2: point = &cloud.ucsZDirection; break;
                default: return false;
                }
                componentCode = code / 10 - 21;
            } else {
                point = code < 40
                    ? (code == 10 || code == 20 || code == 30
                        ? &cloud.origin
                        : code == 11 || code == 21 || code == 31
                            ? &cloud.extentsMin
                            : code == 12 || code == 22 || code == 32
                                ? &cloud.extentsMax : &cloud.ucsOrigin)
                    : nullptr;
                componentCode = code / 10 - 1;
            }
            if (point == nullptr)
                return false;
            const double expected = componentCode == 0 ? point->x
                : componentCode == 1 ? point->y : point->z;
            if (!sameReal(field.content.d, expected))
                return false;
            break;
        }
        case 1:
            if (!isText(field) || *field.content.s != cloud.savedFilename)
                return false;
            break;
        case 90:
            if (!isInt(field) || field.i_val() != cloud.sourceFileCount)
                return false;
            ++sourceCountCount;
            break;
        case 2:
            if (!isText(field)
                || sourceFileIndex >= cloud.sourceFiles.size()
                || *field.content.s != cloud.sourceFiles[sourceFileIndex])
                return false;
            ++sourceFileIndex;
            break;
        case 92:
            if (!isInt(field) || field.i_val()
                    != static_cast<std::int32_t>(cloud.pointCount))
                return false;
            ++pointCountCount;
            break;
        case 3:
            if (!isText(field) || *field.content.s != cloud.ucsName)
                return false;
            break;
        case 330:
            if (!handleMatches(field, cloud.definitionHandle,
                               allowDefinitionReferences))
                return false;
            ++definitionReferenceCount;
            break;
        case 360:
            if (!handleMatches(field, cloud.reactorHandle,
                               allowDefinitionReferences))
                return false;
            ++reactorReferenceCount;
            break;
        case 71:
            if (!isInt(field) || field.i_val() != cloud.intensityScheme)
                return false;
            break;
        case 40: case 41: case 42: case 43: {
            if (!isReal(field))
                return false;
            const double expected = code == 40
                ? cloud.intensityStyle.minIntensity
                : code == 41 ? cloud.intensityStyle.maxIntensity
                : code == 42 ? cloud.intensityStyle.lowThreshold
                             : cloud.intensityStyle.highThreshold;
            if (!sameReal(field.content.d, expected))
                return false;
            break;
        }
        default:
            return false;
        }
    }
    if (scope != Scope::PointCloud || subclassCount != 2u
        || !entityHandleMatched || !entityOwnerMatched
        || classVersionCount != 1u || sourceCountCount != 1u
        || pointCountCount != 1u
        || (allowDefinitionReferences
            && (definitionReferenceCount != 1u
                || reactorReferenceCount != 1u))
        || sourceFileIndex != cloud.sourceFiles.size())
        return false;
    for (std::size_t code = 0u; code < commonCounts.size(); ++code) {
        if (commonCounts[code] > 1u)
            return false;
    }
    for (std::size_t code = 0u; code < bodyCounts.size(); ++code) {
        if (code != 2u && bodyCounts[code] > 1u)
            return false;
    }
    return true;
}

template <typename IsText, typename IsReal, typename IsInt, typename IsHandle>
bool pointCloudExCommonSourceFieldMatches(
        const DRW_Variant& field, int code, const DRW_PointCloudEx& cloud,
        bool& entityHandleMatched, bool& entityOwnerMatched,
        const IsText& isText, const IsReal& isReal, const IsInt& isInt,
        const IsHandle& isHandle) {
    bool projected = false;
    switch (code) {
    case 5:
    case 6:
    case 8:
    case 330:
    case 347:
    case 348:
    case 360:
    case 390:
    case 430:
        projected = isText(field);
        break;
    case 48:
        projected = isReal(field);
        break;
    case 60:
    case 62:
    case 67:
    case 284:
    case 370:
    case 420:
    case 440:
        projected = isInt(field);
        break;
    case 160:
    case 310:
        // Proxy graphics are not admitted by the current point-cloud
        // graph writer; never let its physical payload be dropped.
        return false;
    default:
        break;
    }
    if (!projected)
        return false;
    if (code == 5) {
        entityHandleMatched = isHandle(field, cloud.handle);
        if (!entityHandleMatched)
            return false;
    } else if (code == 6) {
        if (*field.content.s != cloud.lineType)
            return false;
    } else if (code == 8) {
        if (*field.content.s != cloud.layer)
            return false;
    } else if (code == 330) {
        entityOwnerMatched = isHandle(field, cloud.parentHandle);
        if (!entityOwnerMatched)
            return false;
    } else if (code == 347) {
        if (!isHandle(field, cloud.material))
            return false;
    } else if (code == 348) {
        if (!isHandle(field, cloud.fullVisualStyleHandle))
            return false;
    } else if (code == 360) {
        if (!isHandle(field, cloud.xDictHandle))
            return false;
    } else if (code == 390) {
        if (!isHandle(field, static_cast<std::uint32_t>(
                                 cloud.plotStyle)))
            return false;
    } else if (code == 430) {
        if (*field.content.s != cloud.colorName)
            return false;
    } else if (code == 48) {
        if (!isReal(field)
            || std::memcmp(&field.content.d, &cloud.ltypeScale,
                           sizeof(cloud.ltypeScale)) != 0)
            return false;
    } else if (code == 60) {
        if (!isInt(field) || (field.i_val() != 0
                              && field.i_val() != 1)
            || cloud.visible != (field.i_val() == 0))
            return false;
    } else if (code == 62) {
        if (!isInt(field) || field.i_val() != cloud.color)
            return false;
    } else if (code == 67) {
        if (!isInt(field)
            || field.i_val() != static_cast<int>(cloud.space))
            return false;
    } else if (code == 284) {
        if (!isInt(field)
            || field.i_val() != static_cast<int>(cloud.shadow))
            return false;
    } else if (code == 370) {
        if (!isInt(field)
            || field.i_val()
                != DRW_LW_Conv::lineWidth2dxfInt(cloud.lWeight))
            return false;
    } else if (code == 420) {
        if (!isInt(field) || field.i_val() != cloud.color24)
            return false;
    } else if (code == 440) {
        if (!isInt(field) || field.i_val() != cloud.transparency)
            return false;
    }
    return true;
}

template <typename ValidCropEnd>
bool pointCloudExSourceProfileCountsComplete(
        const DRW_PointCloudEx& cloud,
        const std::array<std::size_t, 1072u>& commonCounts,
        const std::array<std::size_t, 1072u>& pointCloudCounts,
        std::size_t subclassCount, std::size_t cropCount,
        bool entityHandleMatched, bool entityOwnerMatched,
        bool definitionReferenceMatched, bool reactorReferenceMatched,
        bool lockedFieldSeen, std::size_t zeroCropUnknownField,
        const ValidCropEnd& validCropEnd) {
    static constexpr std::array<int, 18u> singletonBodyCodes{{
        10, 11, 12, 20, 21, 22, 30, 31, 32,
        210, 220, 230, 211, 221, 231, 212, 222, 232
    }};
    for (const int code : singletonBodyCodes) {
        if (pointCloudCounts[static_cast<std::size_t>(code)] > 1u)
            return false;
    }
    if (!validCropEnd() || subclassCount != 2u || cloud.croppingCount < 0
        || cloud.croppings.size()
            != static_cast<std::size_t>(cloud.croppingCount)
        || commonCounts[5u] != 1u || commonCounts[330u] != 1u
        || !entityHandleMatched || !entityOwnerMatched
        || pointCloudCounts[70u] != 1u || pointCloudCounts[92u] != 1u
        || pointCloudCounts[330u] != 1u || !definitionReferenceMatched
        || pointCloudCounts[360u] != 1u || !reactorReferenceMatched
        || pointCloudCounts[280u]
            != static_cast<std::size_t>(cloud.croppingCount)
        || cropCount != cloud.croppings.size()
        || pointCloudCounts[1u] > 4u || pointCloudCounts[71u] > 2u
        || pointCloudCounts[72u] > 1u || pointCloudCounts[90u] > 1u
        || pointCloudCounts[91u] > 1u || pointCloudCounts[40u] > 2u
        || pointCloudCounts[41u] > 1u || pointCloudCounts[291u] > 1u
        || pointCloudCounts[292u] > 1u || pointCloudCounts[293u] > 1u
        || pointCloudCounts[294u] > 1u || pointCloudCounts[295u] > 1u
        || pointCloudCounts[330u] > 1u || pointCloudCounts[360u] > 1u
        || pointCloudCounts[93u]
            != (cloud.croppingCount == 0
                    ? 2u
                    : static_cast<std::size_t>(cloud.croppingCount)))
    {
        return false;
    }
    const std::size_t expectedCroppingBooleans =
        static_cast<std::size_t>(cloud.croppingCount) * 2u;
    return pointCloudCounts[290u] >= expectedCroppingBooleans
        && pointCloudCounts[290u]
            == expectedCroppingBooleans
                + static_cast<std::size_t>(lockedFieldSeen)
        && zeroCropUnknownField
            == (cloud.croppingCount == 0 ? 2u : 0u);
}

bool pointCloudExSourceFieldProfileComplete(
        const DRW_DxfPhysicalEntitySource& record,
        const DRW_PointCloudEx& cloud, DRW::Version version,
        bool binary) noexcept {
    if (!pointCloudExPhysicalRecordValid(record, version, binary)
        || version < DRW::AC1027)
        return false;
    enum class Scope : std::uint8_t { Header, Entity, PointCloud };
    Scope scope = Scope::Header;
    std::size_t subclassCount = 0u;
    std::size_t textField = 0u;
    std::size_t stylizationField = 0u;
    std::size_t elevationMinField = 0u;
    std::size_t zeroCropUnknownField = 0u;
    std::size_t cropCount = 0u;
    std::size_t activeCrop = (std::numeric_limits<std::size_t>::max)();
    std::size_t cropBooleanCount = 0u;
    std::size_t cropPlaneComponent = 0u;
    std::size_t cropDirectionComponent = 0u;
    std::size_t cropPointCountFields = 0u;
    std::size_t cropPointCount = 0u;
    std::size_t cropPointComponent = 0u;
    std::size_t cropPointIndex = 0u;
    bool entityHandleMatched = false;
    bool entityOwnerMatched = false;
    bool definitionReferenceMatched = false;
    bool reactorReferenceMatched = false;
    bool lockedFieldSeen = false;
    bool showIntensitySeen = false;
    bool showCroppingSeen = false;
    bool elevationFixedRangeSeen = false;
    bool intensityGradientSeen = false;
    bool elevationGradientSeen = false;
    std::array<std::size_t, 1072u> commonCounts{};
    std::array<std::size_t, 1072u> pointCloudCounts{};
    const auto isType = [](const DRW_Variant& field,
                           DRW_Variant::TYPE type) {
        return field.type() == type;
    };
    const auto isText = [&isType](const DRW_Variant& field) {
        return isType(field, DRW_Variant::STRING)
            && field.content.s != nullptr;
    };
    const auto isInt = [&isType](const DRW_Variant& field) {
        return isType(field, DRW_Variant::INTEGER);
    };
    const auto isReal = [&isType](const DRW_Variant& field) {
        return isType(field, DRW_Variant::DOUBLE)
            && std::isfinite(field.content.d);
    };
    const auto sameReal = [](double left, double right) {
        return std::memcmp(&left, &right, sizeof(left)) == 0;
    };
    const auto isHandle = [](const DRW_Variant& field,
                             std::uint32_t expected) {
        if (field.type() != DRW_Variant::STRING || field.content.s == nullptr
            || field.content.s->empty())
            return false;
        std::uint64_t parsedHandle = 0u;
        const std::string& text = *field.content.s;
        const auto parsed = std::from_chars(
            text.data(), text.data() + text.size(), parsedHandle, 16);
        return parsed.ec == std::errc{}
            && parsed.ptr == text.data() + text.size()
            && parsedHandle <= (std::numeric_limits<std::uint32_t>::max)()
            && parsedHandle == expected;
    };
    const auto increment = [](std::array<std::size_t, 1072u>& counts,
                              int code) {
        if (code < 0 || static_cast<std::size_t>(code) >= counts.size()
            || counts[static_cast<std::size_t>(code)]
                == (std::numeric_limits<std::size_t>::max)())
            return false;
        ++counts[static_cast<std::size_t>(code)];
        return true;
    };
    const auto validCropEnd = [&cloud, &activeCrop, &cropBooleanCount,
                               &cropPlaneComponent, &cropDirectionComponent,
                               &cropPointCountFields, &cropPointCount,
                               &cropPointComponent, &cropPointIndex]() {
        if (activeCrop == (std::numeric_limits<std::size_t>::max)())
            return true;
        const DRW_PointCloudExCropping& crop = cloud.croppings[activeCrop];
        return cropBooleanCount == 2u && cropPlaneComponent == 3u
            && cropDirectionComponent == 6u && cropPointCountFields == 1u
            && cropPointComponent == 0u && cropPointIndex == cropPointCount
            && cropPointCount == crop.points.size();
    };
    for (std::size_t i = 0u; i < record.groups.size(); ++i) {
        const DRW_Variant& field = record.groups[i];
        const int code = field.code();
        if (record.spans[i].ignoredComment)
            continue;
        // The current imported graph route refuses application data and
        // XDATA. Fail here instead of treating recognizable scalar encodings
        // as a complete output field profile.
        if (code == 102 || (code >= 1000 && code <= 1071))
            return false;
        if (code == 100) {
            if (!isText(field))
                return false;
            const std::string& subclass = *field.content.s;
            if (subclassCount == 0u && subclass == "AcDbEntity")
                scope = Scope::Entity;
            else if (subclassCount == 1u
                     && subclass == "AcDbPointCloud")
                scope = Scope::PointCloud;
            else
                return false;
            ++subclassCount;
            continue;
        }
        if (scope != Scope::PointCloud) {
            if (!pointCloudExCommonSourceFieldMatches(
                    field, code, cloud, entityHandleMatched,
                    entityOwnerMatched, isText, isReal, isInt, isHandle))
                return false;
            if (!increment(commonCounts, code))
                return false;
            continue;
        }

        switch (code) {
        case 1: {
            if (!isText(field) || textField >= 4u)
                return false;
            const std::string* expected = textField == 0u ? &cloud.name
                : textField == 1u ? &cloud.intensityColorScheme
                : textField == 2u ? &cloud.currentColorScheme
                : &cloud.classificationColorScheme;
            if (*field.content.s != *expected)
                return false;
            ++textField;
            break;
        }
        case 330:
            definitionReferenceMatched =
                isHandle(field, cloud.definitionHandle);
            if (!definitionReferenceMatched)
                return false;
            break;
        case 360:
            reactorReferenceMatched = isHandle(field, cloud.reactorHandle);
            if (!reactorReferenceMatched)
                return false;
            break;
        case 10: case 11: case 12:
        case 20: case 21: case 22:
        case 30: case 31: case 32: {
            if (!isReal(field))
                return false;
            const double expected = code == 10 ? cloud.extentsMin.x
                : code == 11 ? cloud.extentsMax.x
                : code == 12 ? cloud.ucsOrigin.x
                : code == 20 ? cloud.extentsMin.y
                : code == 21 ? cloud.extentsMax.y
                : code == 22 ? cloud.ucsOrigin.y
                : code == 30 ? cloud.extentsMin.z
                : code == 31 ? cloud.extentsMax.z : cloud.ucsOrigin.z;
            if (!sameReal(field.content.d, expected))
                return false;
            break;
        }
        case 13: case 23: case 33: {
            if (!isReal(field))
                return false;
            const std::size_t component = code == 13 ? 0u
                : code == 23 ? 1u : 2u;
            double expected = 0.0;
            if (activeCrop == (std::numeric_limits<std::size_t>::max)()) {
                expected = component == 0u ? cloud.ucsOrigin.x
                    : component == 1u ? cloud.ucsOrigin.y
                    : cloud.ucsOrigin.z;
            } else if (cropPlaneComponent < 3u) {
                if (component != cropPlaneComponent)
                    return false;
                const DRW_Coord& plane =
                    cloud.croppings[activeCrop].cropPlane;
                expected = component == 0u ? plane.x
                    : component == 1u ? plane.y : plane.z;
                ++cropPlaneComponent;
            } else {
                if (cropPointCountFields != 1u
                    || cropPointComponent != component
                    || cropPointIndex
                        >= cloud.croppings[activeCrop].points.size())
                    return false;
                const DRW_Coord& point =
                    cloud.croppings[activeCrop].points[cropPointIndex];
                expected = component == 0u ? point.x
                    : component == 1u ? point.y : point.z;
                ++cropPointComponent;
                if (cropPointComponent == 3u) {
                    cropPointComponent = 0u;
                    ++cropPointIndex;
                }
            }
            if (!sameReal(field.content.d, expected))
                return false;
            break;
        }
        case 40:
            if (!isReal(field) || elevationMinField >= 2u
                || !sameReal(field.content.d,
                    elevationMinField++ == 0u
                        ? cloud.elevationMin : cloud.elevationMax))
                return false;
            break;
        case 41:
            if (!isReal(field) || !sameReal(field.content.d,
                                             cloud.elevationMax))
                return false;
            break;
        case 210: case 220: case 230:
        case 211: case 221: case 231:
        case 212: case 222: case 232: {
            if (!isReal(field))
                return false;
            const DRW_Coord& direction = code % 10 == 0
                ? cloud.ucsXDirection : code % 10 == 1
                ? cloud.ucsYDirection : cloud.ucsZDirection;
            const int component = (code / 10) % 10 - 1;
            const double expected = component == 0 ? direction.x
                : component == 1 ? direction.y : direction.z;
            if (!sameReal(field.content.d, expected))
                return false;
            break;
        }
        case 213: case 223: case 233: {
            if (!isReal(field)
                || activeCrop == (std::numeric_limits<std::size_t>::max)()
                || cropDirectionComponent >= 6u)
                return false;
            const std::size_t component = cropDirectionComponent % 3u;
            if (component != (code == 213 ? 0u : code == 223 ? 1u : 2u))
                return false;
            const DRW_PointCloudExCropping& cropping =
                cloud.croppings[activeCrop];
            const DRW_Coord& direction = cropDirectionComponent < 3u
                ? cropping.cropXDirection : cropping.cropYDirection;
            const double expected = component == 0u ? direction.x
                : component == 1u ? direction.y : direction.z;
            if (!sameReal(field.content.d, expected))
                return false;
            ++cropDirectionComponent;
            break;
        }
        case 70:
            if (!isInt(field) || field.i_val() < 0
                || field.i_val()
                    > std::numeric_limits<std::uint16_t>::max()
                || static_cast<std::uint32_t>(field.i_val())
                    != cloud.classVersion)
                return false;
            break;
        case 71:
            if (!isInt(field) || stylizationField >= 2u
                || field.i_val() != (stylizationField++ == 0u
                    ? cloud.stylizationType
                    : cloud.intensityOutOfRangeBehavior))
                return false;
            break;
        case 72:
            if (!isInt(field)
                || field.i_val() != cloud.elevationOutOfRangeBehavior)
                return false;
            break;
        case 90:
            if (!isInt(field)
                || cloud.intensityMin != static_cast<double>(field.i_val()))
                return false;
            break;
        case 91:
            if (!isInt(field)
                || cloud.intensityMax != static_cast<double>(field.i_val()))
                return false;
            break;
        case 92:
            if (!isInt(field) || field.i_val() != cloud.croppingCount)
                return false;
            break;
        case 93:
            if (!isInt(field))
                return false;
            if (activeCrop == (std::numeric_limits<std::size_t>::max)()) {
                if (cloud.croppingCount != 0 || zeroCropUnknownField >= 2u
                    || field.i_val() != (zeroCropUnknownField++ == 0u
                        ? cloud.unknownInt0 : cloud.unknownInt1))
                    return false;
            } else {
                const DRW_PointCloudExCropping& cropping =
                    cloud.croppings[activeCrop];
                if (cropPlaneComponent != 3u
                    || cropDirectionComponent != 6u
                    || cropPointCountFields != 0u || field.i_val() < 0
                    || field.i_val() != cropping.pointCount
                    || cropping.points.size()
                        != static_cast<std::size_t>(field.i_val()))
                    return false;
                cropPointCountFields = 1u;
                cropPointCount = static_cast<std::size_t>(field.i_val());
            }
            break;
        case 280:
            if (!isInt(field) || field.i_val() < 0
                || field.i_val()
                    > std::numeric_limits<std::uint16_t>::max()
                || !validCropEnd() || cropCount >= cloud.croppings.size()
                || field.i_val() != cloud.croppings[cropCount].type)
                return false;
            activeCrop = cropCount++;
            cropBooleanCount = 0u;
            cropPlaneComponent = 0u;
            cropDirectionComponent = 0u;
            cropPointCountFields = 0u;
            cropPointCount = 0u;
            cropPointComponent = 0u;
            cropPointIndex = 0u;
            break;
        case 290:
            if (!isInt(field) || (field.i_val() != 0 && field.i_val() != 1))
                return false;
            if (activeCrop == (std::numeric_limits<std::size_t>::max)()) {
                if (lockedFieldSeen
                    || cloud.isLocked != (field.i_val() != 0))
                    return false;
                lockedFieldSeen = true;
            } else {
                if (cropBooleanCount >= 2u
                    || (cropBooleanCount == 0u
                        ? cloud.croppings[activeCrop].isInside
                        : cloud.croppings[activeCrop].isInverted)
                            != (field.i_val() != 0))
                    return false;
                ++cropBooleanCount;
            }
            break;
        case 291:
            if (!isInt(field) || showIntensitySeen
                || (field.i_val() != 0 && field.i_val() != 1)
                || cloud.showIntensity != (field.i_val() != 0))
                return false;
            showIntensitySeen = true;
            break;
        case 292:
            if (!isInt(field) || elevationFixedRangeSeen
                || (field.i_val() != 0 && field.i_val() != 1)
                || cloud.elevationApplyToFixedRange != (field.i_val() != 0))
                return false;
            elevationFixedRangeSeen = true;
            break;
        case 293:
            if (!isInt(field) || intensityGradientSeen
                || (field.i_val() != 0 && field.i_val() != 1)
                || cloud.intensityAsGradient != (field.i_val() != 0))
                return false;
            intensityGradientSeen = true;
            break;
        case 294:
            if (!isInt(field) || elevationGradientSeen
                || (field.i_val() != 0 && field.i_val() != 1)
                || cloud.elevationAsGradient != (field.i_val() != 0))
                return false;
            elevationGradientSeen = true;
            break;
        case 295:
            if (!isInt(field) || showCroppingSeen
                || (field.i_val() != 0 && field.i_val() != 1)
                || cloud.showCropping != (field.i_val() != 0))
                return false;
            showCroppingSeen = true;
            break;
        default:
            return false;
        }
        if (!increment(pointCloudCounts, code))
            return false;
    }
    return pointCloudExSourceProfileCountsComplete(
        cloud, commonCounts, pointCloudCounts, subclassCount, cropCount,
        entityHandleMatched, entityOwnerMatched, definitionReferenceMatched,
        reactorReferenceMatched, lockedFieldSeen, zeroCropUnknownField,
        validCropEnd);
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

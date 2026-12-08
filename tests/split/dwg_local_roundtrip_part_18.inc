namespace {
int generateMalformedObjectSource(
    char** argv, DRW::Version version,
    const MalformedObjectSourceOptions& options) {
        if (options.malformedBodySource || options.malformedPrologueSource
            || options.malformedDbColorBodySource || options.malformedXRecordBodySource
            || options.malformedDictionaryVarBodySource
            || options.malformedVbaProjectBodySource
            || options.malformedBlockRepresentationBodySource
            || options.malformedGroupBodySource
            || options.malformedDictionaryBodySource
            || options.malformedVxControlBodySource
            || options.malformedVxTableRecordBodySource
            || options.malformedTvDevicePropertiesBodySource
            || options.malformedPointPathBodySource
            || options.malformedPartialViewingIndexBodySource
            || options.malformedCurvePathBodySource
            || options.malformedPlotSettingsBodySource
            || options.malformedUnderlayDefinitionBodySource
            || options.malformedMaterialBodySource
            || options.malformedVisualStyleBodySource
            || options.malformedWipeoutVariablesBodySource
            || options.malformedRasterVariablesBodySource
            || options.malformedBackgroundSolidBodySource
            || options.malformedBackgroundGroundPlaneBodySource
            || options.malformedBackgroundGradientBodySource
            || options.malformedBackgroundImageBodySource
            || options.malformedBackgroundIblBodySource
            || options.malformedBackgroundSkylightHandleSource
            || options.malformedMotionPathBodySource
            || options.malformedSunStudyBodySource
            || options.malformedNavisworksModelDefBodySource
            || options.malformedSectionManagerBodySource
            || options.malformedSectionSettingsBodySource
            || options.malformedPointCloudColorMapBodySource
            || options.malformedPointCloudDefinitionBodySource
            || options.malformedPointCloudDefinitionExBodySource
            || options.malformedPointCloudReactorBodySource
            || options.malformedPointCloudReactorExBodySource
            || options.malformedSunBodySource
            || options.malformedMLeaderStyleBodySource
            || options.malformedSpatialFilterBodySource
            || options.malformedIdBufferBodySource
            || options.malformedLayerIndexBodySource
            || options.malformedSpatialIndexBodySource
            || options.malformedLightListBodySource
            || options.malformedGeoDataBodySource
            || options.malformedTableStyleBodySource
            || options.malformedFieldBodySource
            || options.malformedFieldListBodySource
            || options.malformedEvaluationGraphBodySource
            || options.malformedDimensionAssociationBodySource
            || options.malformedLayoutBodySource
            || options.malformedCsacDocumentOptionsBodySource
            || options.malformedDictionaryWithDefaultBodySource
            || options.malformedLayerFilterBodySource
            || options.malformedGeoMapImageBodySource
            || options.malformedProxyObjectBodySource
            || options.malformedRenderSettingsBodySource) {
            const std::filesystem::path validPath =
                std::string(argv[2]) + ".valid-control.dwg";
            if (std::filesystem::exists(validPath)) {
                std::cerr << "Refusing to replace an existing valid control\n";
                return 1;
            }
            dwgRW validWriter(validPath.string().c_str());
            ReadOutcomeControl validSource(
                &validWriter, options.malformedDbColorBodySource ? 9
                    : options.malformedXRecordBodySource ? 11
                        : options.malformedDictionaryVarBodySource ? 12
                            : options.malformedVbaProjectBodySource ? 13
                                : options.malformedBlockRepresentationBodySource
                                ? 14 : options.malformedGroupBodySource ? 15
                                    : options.malformedDictionaryBodySource ? 16
                                        : options.malformedVxControlBodySource
                                            ? 17
                                            : options.malformedVxTableRecordBodySource
                                                ? 18
                                                : options.malformedTvDevicePropertiesBodySource
                                                    ? 19
                                                    : options.malformedPointPathBodySource
                                                        ? 20
                                                        : options.malformedPartialViewingIndexBodySource
                                                            ? 21
                                                            : options.malformedCurvePathBodySource
                                                                ? 22
                                                                : options.malformedPlotSettingsBodySource
                                                                    ? 23
                                                                    : options.malformedUnderlayDefinitionBodySource
                                                                        ? 24
                                                                        : options.malformedMaterialBodySource
                                                                            ? 25
                                                                            : options.malformedVisualStyleBodySource
                                                                                ? 26
                                                                                : options.malformedWipeoutVariablesBodySource
                                                                                    ? 33
                                                                                    : options.malformedRasterVariablesBodySource
                                                                                        ? 34
                                                                                        : options.malformedBackgroundSolidBodySource
                                                                                            ? 35
                                                                                            : options.malformedBackgroundGroundPlaneBodySource
                                                                                                ? 36
                                                                                                    : options.malformedBackgroundGradientBodySource
                                                                                                        ? 37
                                                                                                        : options.malformedBackgroundImageBodySource
                                                                                                            ? 38
                                                                                                        : options.malformedBackgroundIblBodySource
                                                                                                            ? 39
                                                                                                        : options.malformedBackgroundSkylightHandleSource
                                                                                                            ? 40
                                                                                                        : options.malformedMotionPathBodySource
                                                                                                            ? 41
                                                                                                        : options.malformedSunStudyBodySource
                                                                                                            ? 42
                                                                                                        : options.malformedNavisworksModelDefBodySource
                                                                                                            ? 43
                                                                                                        : options.malformedSectionManagerBodySource
                                                                                                            ? 44
                                                                                                        : options.malformedSectionSettingsBodySource
                                                                                                            ? 45
                                                                                                        : options.malformedPointCloudColorMapBodySource
                                                                                                            ? 46
                                                                                                        : options.malformedPointCloudDefinitionBodySource
                                                                                                            ? 47
                                                                                                        : options.malformedPointCloudDefinitionExBodySource
                                                                                                            ? 48
                                                                                                        : options.malformedPointCloudReactorBodySource
                                                                                                            ? 59
                                                                                                        : options.malformedPointCloudReactorExBodySource
                                                                                                            ? 60
                                                                                                        : options.malformedSunBodySource
                                                                                                            ? 61
                                                                                                        : options.malformedMLeaderStyleBodySource
                                                                                                            ? 50
                                                                                                        : options.malformedSpatialFilterBodySource
                                                                                                            ? 51
                                                                                                        : options.malformedIdBufferBodySource
                                                                                                            ? 52
                                                                                                        : options.malformedLayerIndexBodySource
                                                                                                            ? 53
                                                                                                        : options.malformedSpatialIndexBodySource
                                                                                                            ? 54
                                                                                                        : options.malformedLightListBodySource
                                                                                                            ? 55
                                                                                                        : options.malformedGeoDataBodySource
                                                                                                            ? 56
                                                                                                        : options.malformedTableStyleBodySource
                                                                                                            ? 58
                                                                                                        : options.malformedFieldBodySource
                                                                                                            ? 62
                                                                                                        : options.malformedFieldListBodySource
                                                                                                            ? 63
                                                                                                        : options.malformedEvaluationGraphBodySource
                                                                                                            ? 64
                                                                                                        : options.malformedDimensionAssociationBodySource
                                                                                                            ? 65
                                                                                                        : options.malformedLayoutBodySource
                                                                                                            ? 66
                                                                                                        : options.malformedCsacDocumentOptionsBodySource
                                                                                                            ? 69
                                                                                                        : options.malformedDictionaryWithDefaultBodySource
                                                                                                            ? 70
                                                                                                        : options.malformedLayerFilterBodySource
                                                                                                            ? 71
                                                                                                        : options.malformedGeoMapImageBodySource
                                                                                                            ? 72
                                                                                                        : options.malformedProxyObjectBodySource
                                                                                                            ? 73
                                                                                                        : options.malformedRenderSettingsBodySource
                                                                                        ? 27 + options.malformedRenderSettingsKind
                                                                                        : 8,
                nullptr, version);
            if (!validWriter.write(&validSource, version, true)
                || !validSource.wrote) {
                const DRW_OperationDiagnostic diagnostic =
                    validWriter.getLastDiagnostic();
                std::cerr << "Could not generate valid OBJECTS body control: "
                          << diagnostic.code << " — "
                          << diagnostic.message << '\n';
                return 1;
            }

            dwgRW validReader(validPath.string().c_str());
            ReadOutcomeControl capture(nullptr, 0, &validReader, version);
            const bool validRead = validReader.read(&capture, false);
            if (!validRead
                || ((options.malformedSpatialIndexBodySource
                     || options.malformedDimensionAssociationBodySource
                     || options.malformedGeoDataBodySource)
                    && validReader.getObjectParseFailures() != 0)
                || (!options.malformedProxyObjectBodySource
                    && !capture.hasCapturedObject())) {
                std::cerr << "Could not capture generated supported object frame\n";
                return 1;
            }
            DRW_UnsupportedObject malformed = options.malformedProxyObjectBodySource
                ? validSource.rawObject() : capture.capturedObject();
            dwgBuffer commonBuffer(malformed.m_rawBytes.data(),
                                   malformed.m_rawBytes.size());
            dwgBuffer commonStrings = commonBuffer.forkIndependent();
            CommonObjectBodyProbe common;
            const bool commonParsed = common.parseCommon(
                version, &commonBuffer,
                version > DRW::AC1018 ? &commonStrings : nullptr,
                malformed.m_bodyBitSize);
            const std::uint64_t commonEndBit =
                static_cast<std::uint64_t>(commonBuffer.getPosition()) * 8u
                + commonBuffer.getBitPos();
            const std::uint64_t rawEndBit =
                static_cast<std::uint64_t>(malformed.m_rawBytes.size()) * 8u;
            // parseDwg's size argument is the R2010+ handle-stream bit
            // count, not the length of the body after the common prologue.
            // The common parser derives objSize as the absolute object-data
            // boundary (or reads it from the older object header).
            const std::uint64_t bodyEndBit = common.objectDataBitSize() == 0
                ? rawEndBit : common.objectDataBitSize();
            std::uint64_t searchStartBit = commonEndBit;
            std::uint64_t searchEndBit = std::min(rawEndBit, bodyEndBit);
            if (options.malformedBackgroundSkylightHandleSource) {
                if (version <= DRW::AC1018) {
                    std::cerr << "SKYLIGHT type-handle recovery requires a "
                              << "detached R2007+ handle stream\n";
                    return 1;
                }
                dwgBuffer handleStartBuffer(malformed.m_rawBytes.data(),
                                            malformed.m_rawBytes.size());
                dwgBuffer handleStartStrings =
                    handleStartBuffer.forkIndependent();
                CommonObjectBodyProbe handleStartProbe;
                if (!handleStartProbe.parseCommon(
                        version, &handleStartBuffer, &handleStartStrings,
                        malformed.m_bodyBitSize)
                    || !handleStartProbe.parseCommonHandles(
                        version, &handleStartBuffer)
                    || !handleStartBuffer.isGood()) {
                    std::cerr << "Could not locate the SKYLIGHT type-handle "
                              << "span after common OBJECTS handles\n";
                    return 1;
                }
                searchStartBit =
                    static_cast<std::uint64_t>(handleStartBuffer.getPosition())
                        * 8u + handleStartBuffer.getBitPos();
                searchEndBit = rawEndBit;
            }
            bool foundBodyFailure = false;
            bool foundPrologueFailure = false;
            if ((options.malformedBodySource || options.malformedDbColorBodySource
                 || options.malformedXRecordBodySource
                 || options.malformedDictionaryVarBodySource
                 || options.malformedVbaProjectBodySource
                 || options.malformedBlockRepresentationBodySource
                 || options.malformedGroupBodySource
                 || options.malformedDictionaryBodySource
                 || options.malformedVxControlBodySource
                 || options.malformedVxTableRecordBodySource
                 || options.malformedTvDevicePropertiesBodySource
                 || options.malformedPointPathBodySource
                 || options.malformedPartialViewingIndexBodySource
                 || options.malformedCurvePathBodySource
                 || options.malformedPlotSettingsBodySource
                 || options.malformedUnderlayDefinitionBodySource
                 || options.malformedMaterialBodySource
                 || options.malformedVisualStyleBodySource
                 || options.malformedWipeoutVariablesBodySource
                 || options.malformedRasterVariablesBodySource
                 || options.malformedBackgroundSolidBodySource
                 || options.malformedBackgroundGroundPlaneBodySource
                 || options.malformedBackgroundGradientBodySource
                 || options.malformedBackgroundImageBodySource
                 || options.malformedBackgroundIblBodySource
                 || options.malformedBackgroundSkylightHandleSource
                 || options.malformedMotionPathBodySource
                 || options.malformedSunStudyBodySource
                 || options.malformedNavisworksModelDefBodySource
                 || options.malformedSectionManagerBodySource
                 || options.malformedSectionSettingsBodySource
                 || options.malformedPointCloudColorMapBodySource
                 || options.malformedPointCloudDefinitionBodySource
                 || options.malformedPointCloudDefinitionExBodySource
                 || options.malformedPointCloudReactorBodySource
                 || options.malformedPointCloudReactorExBodySource
                 || options.malformedSunBodySource
                 || options.malformedMLeaderStyleBodySource
                 || options.malformedSpatialFilterBodySource
                 || options.malformedIdBufferBodySource
                 || options.malformedLayerIndexBodySource
                 || options.malformedSpatialIndexBodySource
                 || options.malformedLightListBodySource
                 || options.malformedGeoDataBodySource
                 || options.malformedTableStyleBodySource
                 || options.malformedFieldBodySource
                 || options.malformedFieldListBodySource
                 || options.malformedEvaluationGraphBodySource
                 || options.malformedDimensionAssociationBodySource
                 || options.malformedLayoutBodySource
                 || options.malformedCsacDocumentOptionsBodySource
                 || options.malformedDictionaryWithDefaultBodySource
                 || options.malformedLayerFilterBodySource
                 || options.malformedGeoMapImageBodySource
                 || options.malformedProxyObjectBodySource
                 || options.malformedRenderSettingsBodySource)
                && commonParsed && commonBuffer.isGood()
                && common.handle == malformed.m_handle
                && searchStartBit < searchEndBit) {
                for (std::uint64_t bit = searchStartBit;
                     bit < searchEndBit; ++bit) {
                    std::vector<std::uint8_t> candidate = malformed.m_rawBytes;
                    // dwgBuffer numbers bits from the most significant bit.
                    candidate[static_cast<std::size_t>(bit / 8u)] ^=
                        static_cast<std::uint8_t>(1u << (7u - (bit % 8u)));
                    dwgBuffer candidateCommon(candidate.data(),
                                              candidate.size());
                    dwgBuffer candidateStrings =
                        candidateCommon.forkIndependent();
                    CommonObjectBodyProbe candidateHeader;
                    bool candidateCommonParsed =
                        candidateHeader.parseCommon(
                            version, &candidateCommon,
                            version > DRW::AC1018 ? &candidateStrings : nullptr,
                            malformed.m_bodyBitSize)
                        && candidateCommon.isGood()
                        && candidateHeader.handle == malformed.m_handle;
                    if (candidateCommonParsed && version > DRW::AC1018) {
                        candidateCommonParsed =
                            candidateHeader.parseCommonHandles(
                                version, &candidateCommon);
                    }
                    if (!candidateCommonParsed)
                        continue;
                    dwgBuffer typedBuffer(candidate.data(), candidate.size());
                    const bool typedParsed = [&]() {
                        if (options.malformedDbColorBodySource) {
                            DbColorBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedXRecordBodySource) {
                            XRecordBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedDictionaryVarBodySource) {
                            DictionaryVarBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedVbaProjectBodySource) {
                            VbaProjectBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedBlockRepresentationBodySource) {
                            BlockRepresentationBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedGroupBodySource) {
                            GroupBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedDictionaryBodySource) {
                            DictionaryBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedVxControlBodySource) {
                            VxControlBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedVxTableRecordBodySource) {
                            VxTableRecordBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedTvDevicePropertiesBodySource) {
                            TvDevicePropertiesBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedPointPathBodySource) {
                            PointPathBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedPartialViewingIndexBodySource) {
                            PartialViewingIndexBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedCurvePathBodySource) {
                            CurvePathBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedPlotSettingsBodySource) {
                            PlotSettingsBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedUnderlayDefinitionBodySource) {
                            UnderlayDefinitionBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedMaterialBodySource) {
                            MaterialBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedVisualStyleBodySource) {
                            VisualStyleBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedRenderSettingsBodySource) {
                            RenderSettingsBodyProbe typed;
                            typed.m_kind =
                                static_cast<DRW_RenderSettings::Kind>(
                                    options.malformedRenderSettingsKind);
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedWipeoutVariablesBodySource) {
                            WipeoutVariablesBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedRasterVariablesBodySource) {
                            RasterVariablesBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedBackgroundSolidBodySource) {
                            BackgroundBodyProbe typed;
                            typed.m_kind = DRW_Background::Solid;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedBackgroundGroundPlaneBodySource) {
                            BackgroundBodyProbe typed;
                            typed.m_kind = DRW_Background::GroundPlane;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedBackgroundGradientBodySource) {
                            BackgroundBodyProbe typed;
                            typed.m_kind = DRW_Background::Gradient;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedBackgroundImageBodySource) {
                            BackgroundBodyProbe typed;
                            typed.m_kind = DRW_Background::Image;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedBackgroundIblBodySource) {
                            BackgroundBodyProbe typed;
                            typed.m_kind = DRW_Background::Ibl;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedBackgroundSkylightHandleSource) {
                            BackgroundBodyProbe typed;
                            typed.m_kind = DRW_Background::Skylight;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedMotionPathBodySource) {
                            MotionPathBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedSunStudyBodySource) {
                            SunStudyBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedNavisworksModelDefBodySource) {
                            NavisworksModelDefBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedSectionManagerBodySource) {
                            SectionManagerBodyProbe typed;
                            typed.m_kind = DRW_Section::Manager;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedSectionSettingsBodySource) {
                            SectionSettingsBodyProbe typed;
                            typed.m_kind = DRW_Section::Settings;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedPointCloudColorMapBodySource) {
                            PointCloudColorMapBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedMLeaderStyleBodySource) {
                            MLeaderStyleBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedSpatialFilterBodySource) {
                            SpatialFilterBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedIdBufferBodySource) {
                            IdBufferBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedLayerIndexBodySource) {
                            LayerIndexBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedSpatialIndexBodySource) {
                            SpatialIndexBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedLightListBodySource) {
                            LightListBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedGeoDataBodySource) {
                            GeoDataBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedTableStyleBodySource) {
                            TableStyleBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedFieldBodySource) {
                            FieldBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedFieldListBodySource) {
                            FieldListBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedEvaluationGraphBodySource) {
                            EvaluationGraphBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedDimensionAssociationBodySource) {
                            DimensionAssociationBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedLayoutBodySource) {
                            LayoutBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedCsacDocumentOptionsBodySource) {
                            CsacDocumentOptionsBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedDictionaryWithDefaultBodySource) {
                            DictionaryWithDefaultBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedLayerFilterBodySource) {
                            LayerFilterBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedGeoMapImageBodySource) {
                            GeoMapImageBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedProxyObjectBodySource) {
                            ProxyObjectBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedPointCloudDefinitionBodySource
                            || options.malformedPointCloudDefinitionExBodySource
                            || options.malformedPointCloudReactorBodySource
                            || options.malformedPointCloudReactorExBodySource) {
                            PointCloudDefinitionBodyProbe typed;
                            if (options.malformedPointCloudReactorBodySource)
                                typed.m_kind = DRW_PointCloudDef::Reactor;
                            else if (options.malformedPointCloudReactorExBodySource)
                                typed.m_kind = DRW_PointCloudDef::ReactorEx;
                            else if (options.malformedPointCloudDefinitionExBodySource)
                                typed.m_kind = DRW_PointCloudDef::DefinitionEx;
                            else
                                typed.m_kind = DRW_PointCloudDef::Definition;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        if (options.malformedSunBodySource) {
                            SunBodyProbe typed;
                            return typed.parseDwg(version, &typedBuffer,
                                                  malformed.m_bodyBitSize);
                        }
                        MLineStyleBodyProbe typed;
                        return typed.parseDwg(version, &typedBuffer,
                                              malformed.m_bodyBitSize);
                    }();
                    if (!typedParsed) {
                        malformed.m_rawBytes.swap(candidate);
                        malformed.m_objectSize = static_cast<std::uint32_t>(
                            malformed.m_rawBytes.size());
                        foundBodyFailure = true;
                        break;
                    }
                }
            }
            if (options.malformedPrologueSource && commonParsed
                && commonBuffer.isGood()
                && common.handle == malformed.m_handle) {
                dwgBuffer prefix(malformed.m_rawBytes.data(),
                                 malformed.m_rawBytes.size());
                const std::uint32_t objectType = prefix.getObjType(version);
                if (version > DRW::AC1014 && version < DRW::AC1024)
                    (void)prefix.getRawLong32();
                const dwgHandle objectHandle = prefix.getHandle();
                const std::uint64_t prefixEndBit =
                    static_cast<std::uint64_t>(prefix.getPosition()) * 8u
                    + prefix.getBitPos();
                if (prefix.isGood() && objectType == 73u
                    && objectHandle.ref == malformed.m_handle
                    && prefixEndBit < commonEndBit) {
                    for (std::uint64_t bit = prefixEndBit;
                         bit < commonEndBit; ++bit) {
                        std::vector<std::uint8_t> candidate =
                            malformed.m_rawBytes;
                        candidate[static_cast<std::size_t>(bit / 8u)] ^=
                            static_cast<std::uint8_t>(1u << (bit % 8u));

                        dwgBuffer candidatePrefix(candidate.data(),
                                                  candidate.size());
                        const std::uint32_t candidateType =
                            candidatePrefix.getObjType(version);
                        if (version > DRW::AC1014
                            && version < DRW::AC1024)
                            (void)candidatePrefix.getRawLong32();
                        const dwgHandle candidateHandle =
                            candidatePrefix.getHandle();
                        if (!candidatePrefix.isGood()
                            || candidateType != objectType
                            || candidateHandle.ref != objectHandle.ref)
                            continue;

                        dwgBuffer candidateCommon(candidate.data(),
                                                  candidate.size());
                        dwgBuffer candidateStrings =
                            candidateCommon.forkIndependent();
                        CommonObjectBodyProbe candidateHeader;
                        const bool candidateCommonParsed =
                            candidateHeader.parseCommon(
                                version, &candidateCommon,
                                version > DRW::AC1018
                                    ? &candidateStrings : nullptr,
                                malformed.m_bodyBitSize)
                            && candidateCommon.isGood()
                            && candidateHeader.handle == malformed.m_handle;
                        if (candidateCommonParsed)
                            continue;

                        malformed.m_rawBytes.swap(candidate);
                        malformed.m_objectSize = static_cast<std::uint32_t>(
                            malformed.m_rawBytes.size());
                        foundPrologueFailure = true;
                        break;
                    }
                }
            }
            std::error_code ignored;
            std::filesystem::remove(validPath, ignored);
            if (((options.malformedBodySource || options.malformedDbColorBodySource
                  || options.malformedXRecordBodySource
                  || options.malformedDictionaryVarBodySource
                  || options.malformedVbaProjectBodySource
                  || options.malformedBlockRepresentationBodySource
                  || options.malformedGroupBodySource
                  || options.malformedDictionaryBodySource
                  || options.malformedVxControlBodySource
                  || options.malformedVxTableRecordBodySource
                  || options.malformedTvDevicePropertiesBodySource
                  || options.malformedPointPathBodySource
                  || options.malformedPartialViewingIndexBodySource
                  || options.malformedCurvePathBodySource
                  || options.malformedPlotSettingsBodySource
                  || options.malformedUnderlayDefinitionBodySource
                  || options.malformedMaterialBodySource
                  || options.malformedVisualStyleBodySource
                  || options.malformedWipeoutVariablesBodySource
                  || options.malformedRasterVariablesBodySource
                  || options.malformedBackgroundSolidBodySource
                  || options.malformedBackgroundGroundPlaneBodySource
                  || options.malformedBackgroundGradientBodySource
                  || options.malformedBackgroundImageBodySource
                  || options.malformedBackgroundIblBodySource
                  || options.malformedBackgroundSkylightHandleSource
                  || options.malformedMotionPathBodySource
                  || options.malformedSunStudyBodySource
                  || options.malformedNavisworksModelDefBodySource
                  || options.malformedSectionManagerBodySource
                  || options.malformedSectionSettingsBodySource
                  || options.malformedPointCloudColorMapBodySource
                  || options.malformedPointCloudDefinitionBodySource
                  || options.malformedPointCloudDefinitionExBodySource
                  || options.malformedPointCloudReactorBodySource
                  || options.malformedPointCloudReactorExBodySource
                  || options.malformedSunBodySource
                  || options.malformedMLeaderStyleBodySource
                  || options.malformedSpatialFilterBodySource
                  || options.malformedIdBufferBodySource
                  || options.malformedLayerIndexBodySource
                  || options.malformedSpatialIndexBodySource
                  || options.malformedLightListBodySource
                  || options.malformedGeoDataBodySource
                  || options.malformedTableStyleBodySource
                  || options.malformedFieldBodySource
                  || options.malformedFieldListBodySource
                  || options.malformedEvaluationGraphBodySource
                  || options.malformedDimensionAssociationBodySource
                  || options.malformedLayoutBodySource
                  || options.malformedCsacDocumentOptionsBodySource
                  || options.malformedDictionaryWithDefaultBodySource
                  || options.malformedLayerFilterBodySource
                  || options.malformedGeoMapImageBodySource
                  || options.malformedProxyObjectBodySource
                  || options.malformedRenderSettingsBodySource)
                 && !foundBodyFailure)
                || (options.malformedPrologueSource && !foundPrologueFailure)) {
                const char* objectKind = options.malformedDbColorBodySource
                    ? "DBCOLOR" : options.malformedXRecordBodySource
                        ? "XRECORD" : options.malformedDictionaryVarBodySource
                            ? "DICTIONARYVAR" : options.malformedVbaProjectBodySource
                                ? "VBA_PROJECT"
                                : options.malformedBlockRepresentationBodySource
                                    ? "BLOCKREPRESENTATION_DATA"
                                        : options.malformedGroupBodySource ? "GROUP"
                                            : options.malformedDictionaryBodySource
                                                ? "DICTIONARY"
                                                : options.malformedVxControlBodySource
                                                    ? "VX_CONTROL"
                                                    : options.malformedVxTableRecordBodySource
                                                        ? "VX_TABLE_RECORD"
                                                        : options.malformedTvDevicePropertiesBodySource
                                                            ? "TV_DEVICE_PROPERTIES"
                                                            : options.malformedPointPathBodySource
                                                                ? "POINTPATH"
                                                                : options.malformedPartialViewingIndexBodySource
                                                                    ? "PARTIAL_VIEWING_INDEX"
                                                                    : options.malformedCurvePathBodySource
                                                                        ? "CURVEPATH"
                                                                        : options.malformedPlotSettingsBodySource
                                                                            ? "PLOTSETTINGS"
                                                                            : options.malformedUnderlayDefinitionBodySource
                                                                                ? "UNDERLAYDEFINITION"
                                                                                : options.malformedMaterialBodySource
                                                                                    ? "MATERIAL"
                                                                                    : options.malformedVisualStyleBodySource
                                                                                        ? "VISUALSTYLE"
                                                                                        : options.malformedWipeoutVariablesBodySource
                                                                                            ? "WIPEOUTVARIABLES"
                                                                                            : options.malformedRasterVariablesBodySource
                                                                                                ? "RASTERVARIABLES"
                                                                                                : options.malformedBackgroundSolidBodySource
                                                                                                    ? "SOLIDBACKGROUND"
                                                                                                        : options.malformedBackgroundGroundPlaneBodySource
                                                                                                            ? "GROUNDPLANEBACKGROUND"
                                                                                                            : options.malformedBackgroundGradientBodySource
                                                                                                                ? "GRADIENTBACKGROUND"
                                                                                                                : options.malformedBackgroundImageBodySource
                                                                                                                    ? "IMAGEBACKGROUND"
                                                                                                                : options.malformedBackgroundIblBodySource
                                                                                                                    ? "IBLBACKGROUND"
                                                                                                                : options.malformedBackgroundSkylightHandleSource
                                                                                                                    ? "SKYLIGHTBACKGROUND"
                                                                                                                : options.malformedMotionPathBodySource
                                                                                                                    ? "MOTIONPATH"
                                                                                                                : options.malformedSunStudyBodySource
                                                                                                                    ? "SUNSTUDY"
                                                                                                                : options.malformedNavisworksModelDefBodySource
                                                                                                                    ? "NAVISWORKSMODELDEF"
                                                                                                                : options.malformedSectionManagerBodySource
                                                                                                                    ? "SECTION_MANAGER"
                                                                                                                : options.malformedSectionSettingsBodySource
                                                                                                                    ? "SECTION_SETTINGS"
                                                                                                                : options.malformedPointCloudColorMapBodySource
                                                                                                                    ? "POINTCLOUDCOLORMAP"
                                                                                                                : options.malformedPointCloudDefinitionBodySource
                                                                                                                    ? "POINTCLOUDDEFINITION"
                                                                                                                : options.malformedPointCloudDefinitionExBodySource
                                                                                                                    ? "POINTCLOUDDEFINITIONEX"
                                                                                                                : options.malformedPointCloudReactorBodySource
                                                                                                                    ? "POINTCLOUDDEFREACTOR"
                                                                                                                : options.malformedPointCloudReactorExBodySource
                                                                                                                    ? "POINTCLOUDDEFREACTOREX"
                                                                                                                : options.malformedSunBodySource
                                                                                                                    ? "SUN"
                                                                                                                : options.malformedMLeaderStyleBodySource
                                                                                                                    ? "MLEADERSTYLE"
                                                                                                                : options.malformedSpatialFilterBodySource
                                                                                                                    ? "SPATIAL_FILTER"
                                                                                                                : options.malformedIdBufferBodySource
                                                                                                                    ? "IDBUFFER"
                                                                                                                : options.malformedLayerIndexBodySource
                                                                                                                    ? "LAYER_INDEX"
                                                                                                                : options.malformedSpatialIndexBodySource
                                                                                                                    ? "SPATIAL_INDEX"
                                                                                                                : options.malformedLightListBodySource
                                                                                                                    ? "LIGHTLIST"
                                                                                                                : options.malformedGeoDataBodySource
                                                                                                                    ? "GEODATA"
                                                                                                                : options.malformedTableStyleBodySource
                                                                                                                    ? "TABLESTYLE"
                                                                                                                : options.malformedFieldBodySource
                                                                                                                    ? "FIELD"
                                                                                                                : options.malformedFieldListBodySource
                                                                                                                    ? "FIELDLIST"
                                                                                                                : options.malformedEvaluationGraphBodySource
                                                                                                                    ? "ACAD_EVALUATION_GRAPH"
                                                                                                                : options.malformedDimensionAssociationBodySource
                                                                                                                    ? "DIMASSOC"
                                                                                                                : options.malformedLayoutBodySource
                                                                                                                    ? "LAYOUT"
                                                                                                                : options.malformedCsacDocumentOptionsBodySource
                                                                                                                    ? "CSACDOCUMENTOPTIONS"
                                                                                                                : options.malformedDictionaryWithDefaultBodySource
                                                                                                                    ? "DICTIONARYWDFLT"
                                                                                                                : options.malformedLayerFilterBodySource
                                                                                                                    ? "LAYERFILTER"
                                                                                                                : options.malformedGeoMapImageBodySource
                                                                                                                    ? "GEOMAPIMAGE"
                                                                                                                : options.malformedProxyObjectBodySource
                                                                                                                    ? "ACAD_PROXY_OBJECT"
                                                                                                                : options.malformedRenderSettingsBodySource
                                                                                                ? options.malformedRenderSettingsObjectName
                                    : "MLINESTYLE";
                const char* mutationKind = options.malformedPrologueSource
                    ? "common-prologue"
                    : options.malformedBackgroundSkylightHandleSource
                        ? "type-handle-tail" : "body";
                std::cerr << "Could not find a one-bit " << objectKind << ' '
                          << mutationKind << " mutation that isolates the parser;"
                          << "; bytes="
                          << malformed.m_rawBytes.size()
                          << " bodyBits=" << malformed.m_bodyBitSize
                          << " commonEndBit=" << commonEndBit
                          << " searchStartBit=" << searchStartBit
                          << " searchEndBit=" << searchEndBit << '\n';
                return 1;
            }

            dwgRW writer(argv[2]);
            ReadOutcomeControl source(&writer,
                options.malformedVxControlBodySource ? 17
                    : options.malformedVxTableRecordBodySource ? 18
                        : options.malformedTvDevicePropertiesBodySource ? 19
                                : options.malformedPointPathBodySource ? 20
                                    : options.malformedPartialViewingIndexBodySource
                                        ? 21
                                        : options.malformedCurvePathBodySource ? 22
                                            : options.malformedPlotSettingsBodySource
                                                ? 23
                                                : options.malformedUnderlayDefinitionBodySource
                                                    ? 24
                                                    : options.malformedMaterialBodySource
                                                        ? 25
                                                        : options.malformedVisualStyleBodySource
                                                            ? 26
                                                            : options.malformedWipeoutVariablesBodySource
                                                                ? 33
                                                                    : options.malformedRasterVariablesBodySource
                                                                        ? 34
                                                                        : options.malformedBackgroundSolidBodySource
                                                                            ? 35
                                                                            : options.malformedBackgroundGroundPlaneBodySource
                                                                                ? 36
                                                                                : options.malformedBackgroundGradientBodySource
                                                                                    ? 37
                                                                                    : options.malformedBackgroundImageBodySource
                                                                                        ? 38
                                                                                    : options.malformedBackgroundIblBodySource
                                                                                        ? 39
                                                                                    : options.malformedBackgroundSkylightHandleSource
                                                                                        ? 40
                                                                                    : options.malformedMotionPathBodySource
                                                                                        ? 41
                                                                                    : options.malformedSunStudyBodySource
                                                                                        ? 42
                                                                                    : options.malformedNavisworksModelDefBodySource
                                                                                        ? 43
                                                                                    : options.malformedSectionManagerBodySource
                                                                                        ? 44
                                                                                    : options.malformedSectionSettingsBodySource
                                                                                        ? 45
                                                                                    : options.malformedPointCloudColorMapBodySource
                                                                                        ? 46
                                                                                    : options.malformedPointCloudDefinitionBodySource
                                                                                        ? 47
                                                                                    : options.malformedPointCloudDefinitionExBodySource
                                                                                        ? 48
                                                                                    : options.malformedPointCloudReactorBodySource
                                                                                        ? 59
                                                                                    : options.malformedPointCloudReactorExBodySource
                                                                                        ? 60
                                                                                    : options.malformedSunBodySource
                                                                                        ? 61
                                                                                    : options.malformedMLeaderStyleBodySource
                                                                                        ? 50
                                                                                    : options.malformedSpatialFilterBodySource
                                                                                        ? 51
                                                                                    : options.malformedIdBufferBodySource
                                                                                        ? 52
                                                                                    : options.malformedLayerIndexBodySource
                                                                                        ? 53
                                                                                    : options.malformedSpatialIndexBodySource
                                                                                        ? 54
                                                                                    : options.malformedLightListBodySource
                                                                                        ? 55
                                                                                    : options.malformedGeoDataBodySource
                                                                                        ? 56
                                                                                    : options.malformedTableStyleBodySource
                                                                                        ? 58
                                                                                    : options.malformedFieldBodySource
                                                                                        ? 62
                                                                                    : options.malformedFieldListBodySource
                                                                                        ? 63
                                                                                    : options.malformedEvaluationGraphBodySource
                                                                                        ? 64
                                                                                    : options.malformedDimensionAssociationBodySource
                                                                                        ? 65
                                                                                    : options.malformedLayoutBodySource
                                                                                        ? 66
                                                                                    : options.malformedCsacDocumentOptionsBodySource
                                                                                        ? 69
                                                                                    : options.malformedDictionaryWithDefaultBodySource
                                                                                        ? 70
                                                                                    : options.malformedLayerFilterBodySource
                                                                                        ? 71
                                                                                    : options.malformedGeoMapImageBodySource
                                                                                        ? 72
                                                                                    : options.malformedProxyObjectBodySource
                                                                                        ? 73
                                                                                    : options.malformedRenderSettingsBodySource
                                                                    ? 27 + options.malformedRenderSettingsKind
                                                                    : 7,
                nullptr, version);
            source.setMalformedObject(malformed);
            if (!writer.write(&source, version, true) || !source.wrote) {
                const DRW_OperationDiagnostic diagnostic =
                    writer.getLastDiagnostic();
                std::cerr << "Could not generate malformed OBJECTS control source: "
                          << diagnostic.code << " — "
                          << diagnostic.message << '\n';
                return 1;
            }
            return 0;
        }

        dwgRW writer(argv[2]);
        ReadOutcomeControl source(&writer, 6, nullptr, version);
        if (!writer.write(&source, version, true) || !source.wrote) {
            const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "Could not generate malformed-object source: "
                      << diagnostic.code << " — " << diagnostic.message << '\n';
            return 1;
        }
        return 0;
}

int dispatchLocalRoundTripCommandGroup2(int argc, char** argv) {
    if (argc == 4
        && (std::string(argv[1]) == "--generate-cli-malformed-object-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-object-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-object-prologue-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-dbcolor-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-xrecord-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-dictionaryvar-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-vbaproject-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-blockrepresentation-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-group-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-dictionary-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-vxcontrol-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-vxtablerecord-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-tvdeviceproperties-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-pointpath-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-partialviewingindex-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-curvepath-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-plotsettings-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-underlaydefinition-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-material-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-visualstyle-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-wipeoutvariables-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-rastervariables-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-background-solid-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-background-groundplane-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-background-gradient-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-background-image-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-background-ibl-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-background-skylight-handle-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-motionpath-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-sunstudy-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-navisworks-modeldef-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-section-manager-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-section-settings-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-pointcloud-colormap-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-pointcloud-definition-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-pointcloud-definition-ex-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-pointcloud-reactor-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-pointcloud-reactor-ex-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-sun-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-mleaderstyle-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-spatial-filter-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-idbuffer-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-layer-index-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-spatial-index-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-lightlist-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-geodata-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-tablestyle-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-field-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-fieldlist-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-evaluationgraph-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-dimassoc-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-layout-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-csac-document-options-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-dictionary-default-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-layerfilter-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-geomapimage-body-source"
            || std::string(argv[1])
                   == "--generate-cli-malformed-proxy-object-body-source"
            || std::string(argv[1]).rfind(
                   "--generate-cli-malformed-rendersettings-", 0) == 0)) {
        const bool malformedBodySource = std::string(argv[1])
            == "--generate-cli-malformed-object-body-source";
        const bool malformedPrologueSource = std::string(argv[1])
            == "--generate-cli-malformed-object-prologue-source";
        const bool malformedDbColorBodySource = std::string(argv[1])
            == "--generate-cli-malformed-dbcolor-body-source";
        const bool malformedXRecordBodySource = std::string(argv[1])
            == "--generate-cli-malformed-xrecord-body-source";
        const bool malformedDictionaryVarBodySource = std::string(argv[1])
            == "--generate-cli-malformed-dictionaryvar-body-source";
        const bool malformedVbaProjectBodySource = std::string(argv[1])
            == "--generate-cli-malformed-vbaproject-body-source";
        const bool malformedBlockRepresentationBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-blockrepresentation-body-source";
        const bool malformedGroupBodySource = std::string(argv[1])
            == "--generate-cli-malformed-group-body-source";
        const bool malformedDictionaryBodySource = std::string(argv[1])
            == "--generate-cli-malformed-dictionary-body-source";
        const bool malformedVxControlBodySource = std::string(argv[1])
            == "--generate-cli-malformed-vxcontrol-body-source";
        const bool malformedVxTableRecordBodySource = std::string(argv[1])
            == "--generate-cli-malformed-vxtablerecord-body-source";
        const bool malformedTvDevicePropertiesBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-tvdeviceproperties-body-source";
        const bool malformedPointPathBodySource = std::string(argv[1])
            == "--generate-cli-malformed-pointpath-body-source";
        const bool malformedPartialViewingIndexBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-partialviewingindex-body-source";
        const bool malformedCurvePathBodySource = std::string(argv[1])
            == "--generate-cli-malformed-curvepath-body-source";
        const bool malformedPlotSettingsBodySource = std::string(argv[1])
            == "--generate-cli-malformed-plotsettings-body-source";
        const bool malformedUnderlayDefinitionBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-underlaydefinition-body-source";
        const bool malformedMaterialBodySource = std::string(argv[1])
            == "--generate-cli-malformed-material-body-source";
        const bool malformedVisualStyleBodySource = std::string(argv[1])
            == "--generate-cli-malformed-visualstyle-body-source";
        const bool malformedWipeoutVariablesBodySource = std::string(argv[1])
            == "--generate-cli-malformed-wipeoutvariables-body-source";
        const bool malformedRasterVariablesBodySource = std::string(argv[1])
            == "--generate-cli-malformed-rastervariables-body-source";
        const bool malformedBackgroundSolidBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-background-solid-body-source";
        const bool malformedBackgroundGroundPlaneBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-background-groundplane-body-source";
        const bool malformedBackgroundGradientBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-background-gradient-body-source";
        const bool malformedBackgroundImageBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-background-image-body-source";
        const bool malformedBackgroundIblBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-background-ibl-body-source";
        const bool malformedBackgroundSkylightHandleSource =
            std::string(argv[1])
                == "--generate-cli-malformed-background-skylight-handle-source";
        const bool malformedMotionPathBodySource = std::string(argv[1])
            == "--generate-cli-malformed-motionpath-body-source";
        const bool malformedSunStudyBodySource = std::string(argv[1])
            == "--generate-cli-malformed-sunstudy-body-source";
        const bool malformedNavisworksModelDefBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-navisworks-modeldef-body-source";
        const bool malformedSectionManagerBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-section-manager-body-source";
        const bool malformedSectionSettingsBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-section-settings-body-source";
        const bool malformedPointCloudColorMapBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-pointcloud-colormap-body-source";
        const bool malformedPointCloudDefinitionBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-pointcloud-definition-body-source";
        const bool malformedPointCloudDefinitionExBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-pointcloud-definition-ex-body-source";
        const bool malformedPointCloudReactorBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-pointcloud-reactor-body-source";
        const bool malformedPointCloudReactorExBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-pointcloud-reactor-ex-body-source";
        const bool malformedSunBodySource = std::string(argv[1])
            == "--generate-cli-malformed-sun-body-source";
        const bool malformedMLeaderStyleBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-mleaderstyle-body-source";
        const bool malformedSpatialFilterBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-spatial-filter-body-source";
        const bool malformedIdBufferBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-idbuffer-body-source";
        const bool malformedLayerIndexBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-layer-index-body-source";
        const bool malformedSpatialIndexBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-spatial-index-body-source";
        const bool malformedLightListBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-lightlist-body-source";
        const bool malformedGeoDataBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-geodata-body-source";
        const bool malformedTableStyleBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-tablestyle-body-source";
        const bool malformedFieldBodySource = std::string(argv[1])
            == "--generate-cli-malformed-field-body-source";
        const bool malformedFieldListBodySource = std::string(argv[1])
            == "--generate-cli-malformed-fieldlist-body-source";
        const bool malformedEvaluationGraphBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-evaluationgraph-body-source";
        const bool malformedDimensionAssociationBodySource =
            std::string(argv[1])
                == "--generate-cli-malformed-dimassoc-body-source";
        const bool malformedLayoutBodySource = std::string(argv[1])
            == "--generate-cli-malformed-layout-body-source";
        const bool malformedCsacDocumentOptionsBodySource =
            std::string(argv[1])
            == "--generate-cli-malformed-csac-document-options-body-source";
        const bool malformedDictionaryWithDefaultBodySource =
            std::string(argv[1])
            == "--generate-cli-malformed-dictionary-default-body-source";
        const bool malformedLayerFilterBodySource = std::string(argv[1])
            == "--generate-cli-malformed-layerfilter-body-source";
        const bool malformedGeoMapImageBodySource = std::string(argv[1])
            == "--generate-cli-malformed-geomapimage-body-source";
        const bool malformedProxyObjectBodySource = std::string(argv[1])
            == "--generate-cli-malformed-proxy-object-body-source";
        const std::string renderSettingsOption(argv[1]);
        int malformedRenderSettingsKind = -1;
        if (renderSettingsOption
            == "--generate-cli-malformed-rendersettings-body-source")
            malformedRenderSettingsKind = DRW_RenderSettings::Settings;
        else if (renderSettingsOption
                 == "--generate-cli-malformed-rendersettings-global-body-source")
            malformedRenderSettingsKind = DRW_RenderSettings::Global;
        else if (renderSettingsOption
                 == "--generate-cli-malformed-rendersettings-environment-body-source")
            malformedRenderSettingsKind = DRW_RenderSettings::Environment;
        else if (renderSettingsOption
                 == "--generate-cli-malformed-rendersettings-entry-body-source")
            malformedRenderSettingsKind = DRW_RenderSettings::Entry;
        else if (renderSettingsOption
                 == "--generate-cli-malformed-rendersettings-rapidrt-body-source")
            malformedRenderSettingsKind = DRW_RenderSettings::RapidRT;
        else if (renderSettingsOption
                 == "--generate-cli-malformed-rendersettings-mentalray-body-source")
            malformedRenderSettingsKind = DRW_RenderSettings::MentalRay;
        const bool malformedRenderSettingsBodySource =
            malformedRenderSettingsKind >= 0;
        const char* const renderSettingsObjectNames[] = {
            "RENDERSETTINGS_SETTINGS", "RENDERSETTINGS_GLOBAL",
            "RENDERSETTINGS_ENVIRONMENT", "RENDERSETTINGS_ENTRY",
            "RENDERSETTINGS_RAPIDRT", "RENDERSETTINGS_MENTALRAY"};
        const char* const malformedRenderSettingsObjectName =
            malformedRenderSettingsBodySource
                ? renderSettingsObjectNames[malformedRenderSettingsKind]
                : "RENDERSETTINGS";
        MalformedObjectSourceOptions options;
        options.malformedBodySource = malformedBodySource;
        options.malformedPrologueSource = malformedPrologueSource;
        options.malformedDbColorBodySource = malformedDbColorBodySource;
        options.malformedXRecordBodySource = malformedXRecordBodySource;
        options.malformedDictionaryVarBodySource = malformedDictionaryVarBodySource;
        options.malformedVbaProjectBodySource = malformedVbaProjectBodySource;
        options.malformedBlockRepresentationBodySource = malformedBlockRepresentationBodySource;
        options.malformedGroupBodySource = malformedGroupBodySource;
        options.malformedDictionaryBodySource = malformedDictionaryBodySource;
        options.malformedVxControlBodySource = malformedVxControlBodySource;
        options.malformedVxTableRecordBodySource = malformedVxTableRecordBodySource;
        options.malformedTvDevicePropertiesBodySource = malformedTvDevicePropertiesBodySource;
        options.malformedPointPathBodySource = malformedPointPathBodySource;
        options.malformedPartialViewingIndexBodySource = malformedPartialViewingIndexBodySource;
        options.malformedCurvePathBodySource = malformedCurvePathBodySource;
        options.malformedPlotSettingsBodySource = malformedPlotSettingsBodySource;
        options.malformedUnderlayDefinitionBodySource = malformedUnderlayDefinitionBodySource;
        options.malformedMaterialBodySource = malformedMaterialBodySource;
        options.malformedVisualStyleBodySource = malformedVisualStyleBodySource;
        options.malformedWipeoutVariablesBodySource = malformedWipeoutVariablesBodySource;
        options.malformedRasterVariablesBodySource = malformedRasterVariablesBodySource;
        options.malformedBackgroundSolidBodySource = malformedBackgroundSolidBodySource;
        options.malformedBackgroundGroundPlaneBodySource = malformedBackgroundGroundPlaneBodySource;
        options.malformedBackgroundGradientBodySource = malformedBackgroundGradientBodySource;
        options.malformedBackgroundImageBodySource = malformedBackgroundImageBodySource;
        options.malformedBackgroundIblBodySource = malformedBackgroundIblBodySource;
        options.malformedBackgroundSkylightHandleSource = malformedBackgroundSkylightHandleSource;
        options.malformedMotionPathBodySource = malformedMotionPathBodySource;
        options.malformedSunStudyBodySource = malformedSunStudyBodySource;
        options.malformedNavisworksModelDefBodySource = malformedNavisworksModelDefBodySource;
        options.malformedSectionManagerBodySource = malformedSectionManagerBodySource;
        options.malformedSectionSettingsBodySource = malformedSectionSettingsBodySource;
        options.malformedPointCloudColorMapBodySource = malformedPointCloudColorMapBodySource;
        options.malformedPointCloudDefinitionBodySource = malformedPointCloudDefinitionBodySource;
        options.malformedPointCloudDefinitionExBodySource = malformedPointCloudDefinitionExBodySource;
        options.malformedPointCloudReactorBodySource = malformedPointCloudReactorBodySource;
        options.malformedPointCloudReactorExBodySource = malformedPointCloudReactorExBodySource;
        options.malformedSunBodySource = malformedSunBodySource;
        options.malformedMLeaderStyleBodySource = malformedMLeaderStyleBodySource;
        options.malformedSpatialFilterBodySource = malformedSpatialFilterBodySource;
        options.malformedIdBufferBodySource = malformedIdBufferBodySource;
        options.malformedLayerIndexBodySource = malformedLayerIndexBodySource;
        options.malformedSpatialIndexBodySource = malformedSpatialIndexBodySource;
        options.malformedLightListBodySource = malformedLightListBodySource;
        options.malformedGeoDataBodySource = malformedGeoDataBodySource;
        options.malformedTableStyleBodySource = malformedTableStyleBodySource;
        options.malformedFieldBodySource = malformedFieldBodySource;
        options.malformedFieldListBodySource = malformedFieldListBodySource;
        options.malformedEvaluationGraphBodySource = malformedEvaluationGraphBodySource;
        options.malformedDimensionAssociationBodySource = malformedDimensionAssociationBodySource;
        options.malformedLayoutBodySource = malformedLayoutBodySource;
        options.malformedCsacDocumentOptionsBodySource = malformedCsacDocumentOptionsBodySource;
        options.malformedDictionaryWithDefaultBodySource = malformedDictionaryWithDefaultBodySource;
        options.malformedLayerFilterBodySource = malformedLayerFilterBodySource;
        options.malformedGeoMapImageBodySource = malformedGeoMapImageBodySource;
        options.malformedProxyObjectBodySource = malformedProxyObjectBodySource;
        options.malformedRenderSettingsKind = malformedRenderSettingsKind;
        options.malformedRenderSettingsBodySource = malformedRenderSettingsBodySource;
        options.malformedRenderSettingsObjectName = malformedRenderSettingsObjectName;
        if (renderSettingsOption.rfind(
                "--generate-cli-malformed-rendersettings-", 0) == 0
            && !malformedRenderSettingsBodySource) {
            std::cerr << "Unsupported RENDERSETTINGS recovery subtype\n";
            return 1;
        }
        if (std::filesystem::exists(argv[2])) {
            std::cerr << "Refusing to replace an existing malformed-object source\n";
            return 1;
        }
        DRW::Version version = DRW::AC1032;
        const std::string token(argv[3]);
        if (token == "AC1015")
            version = DRW::AC1015;
        else if (token == "AC1018")
            version = DRW::AC1018;
        else if (token == "AC1021")
            version = DRW::AC1021;
        else if (token == "AC1024")
            version = DRW::AC1024;
        else if (token == "AC1027")
            version = DRW::AC1027;
        else if (token != "AC1032") {
            std::cerr << "Unsupported malformed-object source version: "
                      << token << '\n';
            return 1;
        }
        return generateMalformedObjectSource(argv, version, options);
    }
    return kNoLocalRoundTripCommand;
}

int dispatchLocalRoundTripCommandGroup3(int argc, char** argv) {
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--generate-cli-partial-read-source") {
        if (std::filesystem::exists(argv[2])) {
            std::cerr << "Refusing to replace an existing CLI partial-read source\n";
            return 1;
        }
        DRW::Version version = DRW::AC1027;
        if (argc == 4) {
            const std::string token = argv[3];
            if (token == "AC1015")
                version = DRW::AC1015;
            else if (token == "AC1018")
                version = DRW::AC1018;
            else if (token == "AC1021")
                version = DRW::AC1021;
            else if (token == "AC1024")
                version = DRW::AC1024;
            else if (token == "AC1027")
                version = DRW::AC1027;
            else if (token == "AC1032")
                version = DRW::AC1032;
            else {
                std::cerr << "Unsupported CLI partial-read source version: "
                          << token << '\n';
                return 1;
            }
        }
        dwgRW writer(argv[2]);
        ReadOutcomeControl source(&writer, 1);
        if (!writer.write(&source, version, true) || !source.wrote) {
            const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "Could not generate CLI partial-read DWG source: "
                      << diagnostic.code << " — " << diagnostic.message << '\n';
            return 1;
        }
        return 0;
    }
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--generate-cli-raw-only-source") {
        if (std::filesystem::exists(argv[2])) {
            std::cerr << "Refusing to replace an existing raw-only CLI source\n";
            return 1;
        }
        DRW::Version version = DRW::AC1032;
        if (argc == 4) {
            const std::string token(argv[3]);
            if (token == "AC1015")
                version = DRW::AC1015;
            else if (token == "AC1018")
                version = DRW::AC1018;
            else if (token == "AC1021")
                version = DRW::AC1021;
            else if (token == "AC1024")
                version = DRW::AC1024;
            else if (token == "AC1027")
                version = DRW::AC1027;
            else if (token != "AC1032") {
                std::cerr << "Unsupported CLI raw-only source version: "
                          << token << '\n';
                return 1;
            }
        }
        dwgRW writer(argv[2]);
        ReadOutcomeControl source(&writer, 5, nullptr, version);
        if (!writer.write(&source, version, true) || !source.wrote) {
            const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "Could not generate raw-only CLI source: "
                      << diagnostic.code << " — " << diagnostic.message << '\n';
            return 1;
        }
        return 0;
    }
    if ((argc == 3 || argc == 4)
        && (std::string(argv[1]) == "--generate-cli-skip-source"
            || std::string(argv[1]) == "--generate-cli-skip-source-multiple"
            || std::string(argv[1]) == "--generate-cli-skip-source-multi-class")) {
        if (std::filesystem::exists(argv[2])) {
            std::cerr << "Refusing to replace an existing CLI skip source\n";
            return 1;
        }
        dwgRW writer(argv[2]);
        const std::string option(argv[1]);
        const int kind = option == "--generate-cli-skip-source-multiple" ? 3
            : (option == "--generate-cli-skip-source-multi-class" ? 4 : 2);
        DRW::Version version = DRW::AC1027;
        if (argc == 4) {
            const std::string token(argv[3]);
            if (token == "AC1015") version = DRW::AC1015;
            else if (token == "AC1018") version = DRW::AC1018;
            else if (token == "AC1021") version = DRW::AC1021;
            else if (token == "AC1024") version = DRW::AC1024;
            else if (token == "AC1027") version = DRW::AC1027;
            else if (token == "AC1032") version = DRW::AC1032;
            else {
                std::cerr << "Unsupported CLI skip source version: "
                          << token << '\n';
                return 1;
            }
        }
        ReadOutcomeControl source(&writer, kind, nullptr, version);
        if (!writer.write(&source, version, true) || !source.wrote) {
            const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "Could not generate CLI skip DWG source: "
                      << diagnostic.code << " — " << diagnostic.message << '\n';
            return 1;
        }
        return 0;
    }
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--generate-cli-batch-source") {
        if (std::filesystem::exists(argv[2])) {
            std::cerr << "Refusing to replace an existing CLI batch source\n";
            return 1;
        }
        DRW::Version version = DRW::AC1021;
        if (argc == 4) {
            const std::string token = argv[3];
            if (token == "AC1015") version = DRW::AC1015;
            else if (token == "AC1018") version = DRW::AC1018;
            else if (token == "AC1021") version = DRW::AC1021;
            else if (token == "AC1024") version = DRW::AC1024;
            else if (token == "AC1027") version = DRW::AC1027;
            else if (token == "AC1032") version = DRW::AC1032;
            else {
                std::cerr << "Unsupported CLI batch source version\n";
                return 1;
            }
        }
        dwgRW writer(argv[2]);
        CliBatchDwgSource source(&writer);
        const bool written = writer.write(&source, version, true);
        if (!written || !source.wroteLine()) {
            const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "Could not generate CLI batch DWG source: "
                      << diagnostic.code << " — " << diagnostic.message << '\n';
            return 1;
        }
        return 0;
    }
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--generate-freecad-primitives-source") {
        DRW::Version version = DRW::AC1021;
        if (argc == 4) {
            const std::string token = argv[3];
            if (token == "AC1021") version = DRW::AC1021;
            else if (token == "AC1024") version = DRW::AC1024;
            else if (token == "AC1027") version = DRW::AC1027;
            else if (token == "AC1032") version = DRW::AC1032;
            else {
                std::cerr << "FreeCAD primitive source supports AC1021, AC1024, AC1027, or AC1032\n";
                return 1;
            }
        }
        if (std::filesystem::exists(argv[2])) {
            std::cerr << "Refusing to replace an existing FreeCAD geometry source\n";
            return 1;
        }
        dwgRW writer(argv[2]);
        CliPrimitiveDwgSource source(&writer);
        if (!writer.write(&source, version, true)) {
            const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "Could not generate FreeCAD geometry source: "
                      << diagnostic.code << " — " << diagnostic.message << '\n';
            return 1;
        }
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--dwg-group-source-identity")
        return runDwgGroupSourceIdentity(argv[2]);
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--generate-group-dictionary-control") {
        DRW::Version version = DRW::AC1021;
        if (argc == 4) {
            const std::string token = argv[3];
            if (token == "AC1021") version = DRW::AC1021;
            else if (token == "AC1024") version = DRW::AC1024;
            else if (token == "AC1027") version = DRW::AC1027;
            else if (token == "AC1032") version = DRW::AC1032;
            else {
                std::cerr << "Unsupported modern GROUP control version\n";
                return 1;
            }
        }
        if (std::filesystem::exists(argv[2])) {
            std::cerr << "Refusing to replace an existing GROUP control path\n";
            return 1;
        }
        dwgRW writer(argv[2]);
        DwgGroupDictionaryProbe source(&writer, DwgGroupDictionaryProbe::Scenario::Valid);
        return writer.write(&source, version, true) ? 0 : 1;
    }
    return kNoLocalRoundTripCommand;
}

int dispatchLocalRoundTripCommandGroupB1(int argc, char** argv, std::filesystem::path& directory) {
    if (argc == 2 && std::string(argv[1]) == "--acsh-cmc-loss-guard") {
        const bool unsupportedMethod = runDxfTypedAcdsPrimitiveRoundTrip(
            false, directory, false, 1);
        const bool unknownFlags = runDxfTypedAcdsPrimitiveRoundTrip(
            true, directory, false, 2);
        const bool nonzeroReservedIndex = runDxfTypedAcdsPrimitiveRoundTrip(
            false, directory, false, 3);
        const bool passed = unsupportedMethod && unknownFlags
            && nonzeroReservedIndex;
        std::cout << "ACSH CMC DXF no-loss refusal: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--standard-dwg-group-metadata") {
        return runStandardDwgGroupMetadataControls(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--rooted-standard-dwg-output-proof") {
        return runRootedStandardDwgOutputProofControls(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--rooted-standard-dwg-xrecord-eed") {
        return runRootedStandardDwgOutputProofControls(directory, true) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--rooted-standard-dwg-layer-reference") {
        return runRootedStandardDwgOutputProofControls(directory, true, true) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--standard-dwg-source-baseline") {
        return runStandardDwgSourceBaselineControls(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-group-dictionary-controls") {
        const bool passed = runDwgGroupDictionaryControls(directory);
        std::cout << "DWG GROUP dictionary ownership controls: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--issue-1410-cross-codec") {
        const bool passed = runIssue1410CrossCodecRoundTrip();
        std::cout << "LibreDWG #1410-shaped DXF/DWG cross-codec round trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--block-record-xref-roundtrip") {
        const bool passed = runBlockRecordXrefMetadataRoundTrip(directory);
        std::cout << "DWG BLOCK_RECORD XREF metadata round trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--block-record-layout-association") {
        const bool wireControls = runBlockRecordLayoutAssociationControls();
        const bool roundTrip = runLayoutPlotDpiReadControls(directory);
        const bool atomicRefusal =
            runLayoutAssociationAtomicRefusal(directory);
        const bool passed = wireControls && roundTrip && atomicRefusal;
        std::cout << "DWG BLOCK_RECORD LAYOUT association controls: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--table-content-dwg-object-roundtrip") {
        const bool passed = runTableContentObjectRoundTrip(directory);
        std::cout << "AC1021 TABLECONTENT object/class round trip and version refusals: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-table-writer-refusal") {
        const bool passed = runDwgTableWriterRefusal(directory);
        std::cout << "DWG TABLE fail-closed identity and following-entity controls: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--image-compound-transaction") {
        const bool passed = DwgBlockRecordXrefWireTestAccess::imageCompoundWriteVerifiesReactorReceipt();
        std::cout << "DWG IMAGE compound transaction rollback/retry controls: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--built-in-block-owner-modes") {
        DRW_Header h15, h18, h21, h24, h27, h32;
        dwgWriter15 w15(nullptr, &h15);
        dwgWriter18 w18(nullptr, &h18);
        dwgWriter21 w21(nullptr, &h21);
        dwgWriter24 w24(nullptr, &h24);
        dwgWriter27 w27(nullptr, &h27);
        dwgWriter32 w32(nullptr, &h32);
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkBuiltInBlockModes(w15)
            && DwgBlockRecordXrefWireTestAccess::checkBuiltInBlockModes(w18)
            && DwgBlockRecordXrefWireTestAccess::checkBuiltInBlockModes(w21)
            && DwgBlockRecordXrefWireTestAccess::checkBuiltInBlockModes(w24)
            && DwgBlockRecordXrefWireTestAccess::checkBuiltInBlockModes(w27)
            && DwgBlockRecordXrefWireTestAccess::checkBuiltInBlockModes(w32);
        std::cout << "DWG built-in block owner modes: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--r2007-primitive-footers") {
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkR2007PrimitiveFooters();
        std::cout << "DWG R2007 POINT/CIRCLE footers: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--r2007-polyline3d-footer") {
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkR2007Polyline3dFooter();
        std::cout << "DWG R2007 POLYLINE_3D footer: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--mline-style-handle-wire") {
        return mline_style_wire::run() ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--r2007-lwpolyline-footer") {
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkR2007LwPolylineFooter();
        std::cout << "DWG R2007 LWPOLYLINE footer: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--r2007-layer-string-boundaries") {
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkR2007LayerStringBoundaries();
        std::cout << "DWG R2007 layer string boundaries: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--table-entry-appdata-guards") {
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkTableEntryAppDataGuards();
        std::cout << "DWG table-entry appData guards: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--r2007-generic-control-boundaries") {
        DRW_Header header; dwgWriter21 writer(nullptr, &header);
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkR2007GenericControlBoundaries(writer);
        std::cout << "DWG R2007 generic control boundaries: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--block-control-handle-boundary") {
        DRW_Header h15, h18, h21, h21User, h24, h27, h32;
        dwgWriter15 w15(nullptr, &h15);
        dwgWriter18 w18(nullptr, &h18);
        dwgWriter21 w21(nullptr, &h21);
        dwgWriter21 w21User(nullptr, &h21User);
        dwgWriter24 w24(nullptr, &h24);
        dwgWriter27 w27(nullptr, &h27);
        dwgWriter32 w32(nullptr, &h32);
        const bool passed = DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(w15)
            && DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(w18)
            && DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(w21)
            && DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(w21User, true)
            && DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(w24)
            && DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(w27)
            && DwgBlockRecordXrefWireTestAccess::checkBlockControlBoundary(w32);
        std::cout << "DWG BLOCK_CONTROL handle boundary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--block-owner-membership-index") {
        const bool entityCheckpoint =
            DwgBlockRecordXrefWireTestAccess::entityFrameCheckpointIsCompact();
        const bool blockMapOrder =
            DwgBlockRecordXrefWireTestAccess::blockControlUsesEmittedHandleIndex();
        const bool blockDefinition =
            DwgBlockRecordXrefWireTestAccess::blockDefinitionCheckpointIsCompact();
        const bool facadeRollback =
            DwgBlockRecordXrefWireTestAccess::facadeEntityRollbackIsBounded();
        const bool fixedObjectFrame =
            DwgBlockRecordXrefWireTestAccess::fixedObjectFrameAvoidsFullCheckpoint();
        const bool freshObjectReceipt =
            DwgBlockRecordXrefWireTestAccess::objectTransactionRejectsStaleFrameReceipt();
        const bool imageReactorReceipt =
            DwgBlockRecordXrefWireTestAccess::imageCompoundWriteVerifiesReactorReceipt();
        const bool polylineFrameBatch =
            DwgBlockRecordXrefWireTestAccess::polylineFrameBatchRollbackIsBounded();
        const bool insertFrameBatch =
            DwgBlockRecordXrefWireTestAccess::insertFrameBatchRollbackIsBounded();
        const bool insertGridWholeFile =
            DwgBlockRecordXrefWireTestAccess::insertGridWholeFileRetry();
        const bool ownerIndex =
            DwgBlockRecordXrefWireTestAccess::ownerMembershipIndex();
        const bool insertIndex =
            DwgBlockRecordXrefWireTestAccess::insertReferenceMembershipIndex();
        const bool blockIndex =
            DwgBlockRecordXrefWireTestAccess::userBlockLookupIndex();
        const bool emittedIndex =
            DwgBlockRecordXrefWireTestAccess::emittedObjectHandleIndex();
        const bool passed = insertGridWholeFile && entityCheckpoint && blockMapOrder && blockDefinition
            && facadeRollback && fixedObjectFrame && freshObjectReceipt
            && polylineFrameBatch
            && imageReactorReceipt && insertFrameBatch && ownerIndex && insertIndex
            && blockIndex && emittedIndex;
        if (!entityCheckpoint || !blockMapOrder || !ownerIndex || !insertIndex
            || !blockDefinition || !facadeRollback || !fixedObjectFrame
            || !freshObjectReceipt
            || !imageReactorReceipt || !polylineFrameBatch || !insertFrameBatch || !blockIndex
            || !emittedIndex)
            std::cerr << "DWG index checks: entity=" << entityCheckpoint
                      << " block-map-order=" << blockMapOrder
                      << " block-definition=" << blockDefinition
                      << " facade-rollback=" << facadeRollback
                      << " fixed-object-frame=" << fixedObjectFrame
                      << " fresh-object-receipt=" << freshObjectReceipt
                      << " image-reactor-receipt=" << imageReactorReceipt
                      << " polyline-frame-batch=" << polylineFrameBatch
                      << " insert-frame-batch=" << insertFrameBatch
                      << " owner=" << ownerIndex << " insert=" << insertIndex
                      << " block=" << blockIndex << " emitted="
                      << emittedIndex << '\n';
        std::cout << "DWG BLOCK, INSERT, and emitted-object indexes: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--header-date-time-publication") {
        return runHeaderDateTimePublicationTest(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--header-cmc-metadata") {
        return runHeaderCmColorMetadataRoundTrip(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--section-settings-cmc") {
        return runSectionSettingsCmColorRoundTrip(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-3dface-flag-domain") {
        const bool passed = runDwg3DFaceFlagDomain(directory);
        std::cout << "DWG 3DFACE flag domain rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-circle-arc-radius-domain") {
        const bool passed = runDwgCircleArcRadiusDomain(directory);
        std::cout << "DWG CIRCLE/ARC positive-radius rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-ellipse-geometry-admission") {
        const bool passed = runDwgEllipseGeometryAdmission(directory);
        std::cout << "DWG ELLIPSE geometry admission rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-arc-angle-domain") {
        const bool passed = runDwgArcAngleDomain(directory);
        std::cout << "DWG ARC finite-angle rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-circle-arc-geometry-domain") {
        const bool passed = runDwgCircleArcGeometryDomain(directory);
        std::cout << "DWG CIRCLE/ARC geometry rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-point-line-finite-admission") {
        const bool passed = runDwgPointLineFiniteAdmission(directory);
        std::cout << "DWG POINT/LINE finite-field rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-ray-xline-finite-admission") {
        const bool passed = runDwgRayXlineFiniteAdmission(directory);
        std::cout << "DWG RAY/XLINE finite-field rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-3dline-finite-admission") {
        const bool passed = runDwg3DLineFiniteAdmission(directory);
        std::cout << "DWG 3DLINE finite-field rollback/retry and version matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-trace-solid-3dface-geometry") {
        const bool passed = runDwgTraceSolidFaceGeometryAdmission(directory);
        std::cout << "DWG TRACE/SOLID/3DFACE geometry rollback/retry matrix: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }    return kNoLocalRoundTripCommand;
}

int dispatchLocalRoundTripCommandGroupB2(int argc, char** argv, std::filesystem::path& directory) {
    if (argc == 2
        && std::string(argv[1]) == "--dwg-read-outcome") {
        const auto scratch = std::filesystem::temp_directory_path()
            / ("libdxfrw-read-outcome-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()));
        std::error_code error;
        if (!std::filesystem::create_directory(scratch, error))
            return 1;
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove_all(path, ignored);
            }
        } cleanup{scratch};
        const bool passed = runDwgReadOutcomeControls(scratch);
        std::cout << "DWG read-outcome strict/partial policy gate: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--layout-plot-dpi-read-controls") {
        const bool passed = runLayoutPlotDpiReadControls(directory);
        std::cout << "DWG LAYOUT plot-DPI owner controls: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-eed-size-boundaries") {
        const bool passed = runDwgEedBoundaryFollowingObject();
        std::cout << "DWG EED 65,536-byte following-object boundary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--datastorage-page-boundaries") {
        const bool passed = runDataStorageThresholdBlobControls();
        std::cout << "DWG DataStorage direct/blob and Blob01 page boundaries: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--raw-modeler-acds-replay") {
        const bool rawSection = runNonemptyRawAcdsSectionRoundTrip();
        const bool inlineReplay = runRawModelerDataStorageReplayContract();
        const bool blobReplay = runRawModelerDataStorageBlobReplayContract();
        const bool passed = rawSection && inlineReplay && blobReplay;
        if (!rawSection)
            std::cerr << "  empty-record raw AcDs round trip failed\n";
        if (!inlineReplay)
            std::cerr << "  inline modeler/AcDs replay failed\n";
        if (!blobReplay)
            std::cerr << "  blob modeler/AcDs replay failed\n";
        std::cout << "DWG raw-modeler/AcDs writer preflight and replay closure: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dxf-ocs-axis-boundary") {
        const bool passed = runDxfNonUnitExtrusionPolicy(false, directory, false)
            && runDxfNonUnitExtrusionPolicy(true, directory, false);
        std::cout << "DXF OCS arbitrary-axis cutoff, ASCII/binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dwg-ellipse-wcs-extrusion") {
        const bool passed = runDwgEllipseWcsExtrusion(directory);
        std::cout << "DWG ELLIPSE WCS coordinates in both read modes: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dxf-ellipse-extrusion") {
        const bool ellipseModes =
            runDxfEllipseRejectsInvalidGeometry(directory);
        const bool asciiOcs =
            runDxfNonUnitExtrusionPolicy(false, directory, false);
        const bool binaryOcs =
            runDxfNonUnitExtrusionPolicy(true, directory, false);
        const bool passed = ellipseModes && asciiOcs && binaryOcs
            && runEllipsePolylineWorkBound(directory);
        std::cout << "DXF ELLIPSE modes and non-unit OCS extrusion, "
                     "ASCII/binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--spline-fit-only-dxf") {
        bool passed = true;
        const std::array<int, 3> splineFlagCases {{0, 1, 3}};
        for (const int splineFlags : splineFlagCases) {
            if (!runDxfSplineFitOnlyInput(false, directory, false, splineFlags))
                passed = false;
            if (!runDxfSplineFitOnlyInput(true, directory, false, splineFlags))
                passed = false;
        }
        std::cout << "DXF fit-only SPLINE literal input, closed/periodic flag preservation, "
                     "and raw output, ASCII/binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--dxf-acds-multiple-data-storage") {
        const bool ascii = runDxfAcdsMultipleDataStorageProjection(
            false, directory, false);
        const bool binary = runDxfAcdsMultipleDataStorageProjection(
            true, directory, false);
        const bool passed = ascii && binary;
        std::cout << "DXF AC1027 multi-record ACDSDATA projection, ASCII/Binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--modeler-acds-block-projection") {
        const bool projection =
            runDxfAcdsBlockModelerProjection(false, directory, false)
            && runDxfAcdsBlockModelerProjection(true, directory, false);
        bool multiBodyRefusals = true;
        const std::array<LocalAcdsBlockMutation, 4> mutations {{
            LocalAcdsBlockMutation::SwappedPayloads,
            LocalAcdsBlockMutation::MissingBodyRecord,
            LocalAcdsBlockMutation::DuplicateOwnerRecord,
            LocalAcdsBlockMutation::ForeignOwnerRecord
        }};
        for (const LocalAcdsBlockMutation mutation : mutations) {
            const bool ascii = runDxfAcdsBlockMultiBodyRejectsMutation(
                false, directory, mutation);
            const bool binary = runDxfAcdsBlockMultiBodyRejectsMutation(
                true, directory, mutation);
            multiBodyRefusals = ascii && binary && multiBodyRefusals;
        }
        const bool orphanRefusal =
            runDxfAcdsBlockModelerRejectsOrphanAssociation(false, directory)
            && runDxfAcdsBlockModelerRejectsOrphanAssociation(true, directory);
        const bool ownerMismatchRefusal =
            runDxfAcdsBlockModelerRejectsMismatchedOwner(false, directory)
            && runDxfAcdsBlockModelerRejectsMismatchedOwner(true, directory);
        const bool passed = projection && multiBodyRefusals && orphanRefusal
            && ownerMismatchRefusal;
        std::cout << "AC1027 AcDs block/INSERT carrier projection, owner closure, "
                     "multi-body payload mapping, and refusal controls, "
                     "ASCII/Binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if ((argc == 2 || argc == 3) && std::string(argv[1]) == "--modeler-block-failures") {
        return runModelerBlockFailureTests(argc == 3 ? argv[2] : directory, argc == 3) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-modeler-blocks-missing-target"
                         || std::string(argv[1]) == "--generate-modeler-blocks-missing-target-binary")) {
        return writeModelerBlockMissingTargetFile(argv[2], std::string(argv[1]) == "--generate-modeler-blocks-missing-target-binary") ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--dxf-spline-helix-source-identities") {
        const bool ascii = runDxfSplineHelixRoundTrip(false, directory, false);
        const bool binary = runDxfSplineHelixRoundTrip(true, directory, false);
        std::cout << "DXF SPLINE/HELIX source identity and semantic readback: "
                  << (ascii && binary ? "PASS" : "FAIL") << '\n';
        return ascii && binary ? 0 : 1;
    } else if ((argc == 2 || argc == 3) && std::string(argv[1]) == "--modeler-block-codec") {
        return runModelerBlockCodecTests(argc == 3 ? argv[2] : directory, argc == 3) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-modeler-blocks"
                         || std::string(argv[1]) == "--generate-modeler-blocks-binary")) {
        return writeModelerBlockFile(argv[2], std::string(argv[1]) == "--generate-modeler-blocks-binary") ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-modeler-blocks") {
        return verifyModelerBlockFile(argv[2]) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--modeler-block-census") {
        return runModelerBlockCensusTests() ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--hatch-same-data") {
        return runHatchSameDataTests(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--hatch-gradient-cmc") {
        const bool passed = runDwgHatchGradientCmc(directory);
        std::cout << "DWG HATCH gradient CMC read/write: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--mpolygon-fill-cmc") {
        const bool passed = exerciseMPolygonFillCmc(directory);
        std::cout << "DWG MPOLYGON fill CMC read/write: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--hatch-dwg-spline-weights") {
        const bool passed = runHatchSplineDwgWeightHandoff(directory);
        std::cout << "DWG HATCH rational spline weight handoff: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--hatch-dwg-boundary-references") {
        const bool passed = runHatchDwgBoundaryReferences(directory);
        std::cout << "DWG HATCH/MPOLYGON boundary references: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--hatch-circle-boundary-reference") {
        return runHatchCircleBoundaryReference(directory) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--hatch-publication") {
        return runHatchPublicationTests(directory) ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--hatch-pixel-presence") {
        return runHatchPixelPresenceTests(directory) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--hatch-adapter") {
        return runHatchAdapterTests(directory) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--hatch-admission") {
        return runHatchAdmissionTests(directory) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--mpolygon-metadata") {
        const bool passed = runDxfMPolygonMetadata(false, directory, false)
            && runDxfMPolygonMetadata(true, directory, false);
        std::cout << "MPOLYGON metadata ASCII/Binary boundary round-trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--surface-viewport-roundtrip") {
        const bool surfaceAscii = runDxfSurfaceRoundTrip(false, directory, false);
        const bool surfaceBinary = runDxfSurfaceRoundTrip(true, directory, false);
        const bool viewportAscii = runDxfViewportLightingRoundTrip(false, directory);
        const bool viewportBinary = runDxfViewportLightingRoundTrip(true, directory);
        const bool passed = surfaceAscii && surfaceBinary && viewportAscii && viewportBinary;
        std::cout << "SURFACE/VIEWPORT refusal and corrected round trips: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--viewport-group46-isolation") {
        const bool passed = runDxfViewportGroup46Isolation();
        std::cout << "VIEWPORT undocumented group-46 isolation: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2
        && std::string(argv[1]) == "--polyface-completed-pool") {
        const bool ascii = runDxfPolyfaceCompletedPool(false, directory, false);
        const bool binary = runDxfPolyfaceCompletedPool(true, directory, false);
        const bool passed = ascii && binary;
        std::cout << "POLYFACE completed-pool, ordering, and following-record controls, "
                     "ASCII/Binary: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if ((argc == 2 || argc == 3) && std::string(argv[1]) == "--hatch-references") {
        return runHatchReferenceTests(argc == 3 ? argv[2] : directory, argc == 3) ? 0 : 1;
    } else if (argc == 3 && (std::string(argv[1]) == "--generate-hatch-references"
                         || std::string(argv[1]) == "--generate-hatch-references-binary")) {
        return writeHatchReferenceFile(argv[2], std::string(argv[1]) == "--generate-hatch-references-binary") ? 0 : 1;
    } else if (argc == 3 && std::string(argv[1]) == "--verify-hatch-references") {
        return verifyHatchReferenceFile(argv[2]) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--acds-schema-shell-guards") {
        const bool passed = runDxfAcdsSchemaFingerprintRejectsMismatch(directory);
        std::cout << "ACDS schema and modeler shell refusal/retry: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--acds-record-wire-controls") {
        return acdsRecordWireControls() ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--acds-raw-scalar-wire-controls") {
        return acdsRawScalarWireControls() ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--material-raw-scalar-wire-controls") {
        return acdsRawScalarWireControls(true) ? 0 : 1;
    } else if ((argc == 2 || argc == 3) && std::string(argv[1]) == "--acds-strict-material-closure") {
        return acdsHistoryDxfReplayFaults(argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{}, true) ? 0 : 1;
    } else if ((argc == 2 || argc == 3) && std::string(argv[1]) == "--acds-history-reexport-faults") {
        return acdsHistoryDxfReplayFaults(argc == 3 ? std::filesystem::path(argv[2]) : std::filesystem::path{}) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--acds-typed-historyless-companion") {
        return runDxfTypedAcdsPrimitiveRoundTrip(false, directory, false, 0, true)
            && runDxfTypedAcdsPrimitiveRoundTrip(true, directory, false, 0, true) ? 0 : 1;
    } else if (argc == 2 && std::string(argv[1]) == "--acds-typed-torus") {
        const bool ascii = runDxfTypedAcdsPrimitiveRoundTrip(
            false, directory, false, 0, false, DRW::AC1027, true);
        const bool binary = runDxfTypedAcdsPrimitiveRoundTrip(
            true, directory, false, 0, false, DRW::AC1027, true);
        const bool asciiRetry = runDxfTypedAcdsPrimitiveRoundTrip(
            false, directory, false, 0, false, DRW::AC1027, true, 1);
        const bool binaryRetry = runDxfTypedAcdsPrimitiveRoundTrip(
            true, directory, false, 0, false, DRW::AC1027, true, 1);
        const bool asciiCmc = runDxfTypedAcdsPrimitiveRoundTrip(
            false, directory, false, 0, false, DRW::AC1027, true, 2);
        const bool binaryCmc = runDxfTypedAcdsPrimitiveRoundTrip(
            true, directory, false, 0, false, DRW::AC1027, true, 2);
        std::cout << "Typed ACDS TORUS ASCII/Binary round-trip: "
                  << (ascii && binary && asciiRetry && binaryRetry
                          && asciiCmc && binaryCmc
                          ? "PASS" : "FAIL") << '\n';
        return ascii && binary && asciiRetry && binaryRetry
            && asciiCmc && binaryCmc ? 0 : 1;
    }    return kNoLocalRoundTripCommand;
}
}

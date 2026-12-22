
bool dx_iface::registerDxfMeshClass(DRW::Version v,
        std::vector<DRW_Class>& classes) {
        std::size_t instanceCount = 0;
        std::unordered_set<const dx_ifaceBlock*> scannedBlocks;
        const auto countBlock = [&instanceCount, &scannedBlocks](
                                   const dx_ifaceBlock* block) {
            if (block == nullptr || !scannedBlocks.insert(block).second)
                return true;
            for (const DRW_Entity* entity : block->ent) {
                if (dynamic_cast<const DRW_Mesh*>(entity) != nullptr) {
                    if (instanceCount == static_cast<std::size_t>(
                            std::numeric_limits<int>::max()))
                        return false;
                    ++instanceCount;
                }
            }
            return true;
        };
        if (!countBlock(cData->mBlock))
            return false;
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (!countBlock(block))
                return false;
        }
        if (instanceCount == 0)
            return true;
        const char* recordName = dxfRW::dxfMeshRecordNameForVersion(v);
        if (recordName == nullptr)
            return false;

        DRW_Class meshClass;
        if (!dxfRW::dxfClassForRecordName(recordName, meshClass))
            return false;
        meshClass.instanceCount = static_cast<int>(instanceCount);
        const auto isMeshClass = [](const DRW_Class& candidate) {
            const std::string className = layoutSymbolKey(candidate.className);
            const std::string record = layoutSymbolKey(candidate.recName);
            return className == "ACDBSUBDMESH"
                || record == "MESH" || record == "SUBDIVISION";
        };
        std::vector<DRW_Class> normalized;
        normalized.reserve(classes.size() + 1u);
        for (const DRW_Class& candidate : classes) {
            if (!isMeshClass(candidate)) {
                normalized.push_back(candidate);
                continue;
            }
            if (layoutSymbolKey(candidate.className) != "ACDBSUBDMESH")
                return false;
        }
        normalized.push_back(std::move(meshClass));
        classes.swap(normalized);
        return true;
    }

bool dx_iface::registerDxfMLeaderStyleClass(std::vector<DRW_Class>& classes) {
        if (m_extensionMLeaderStyleHandles.empty())
            return true;
        if (m_extensionMLeaderStyleHandles.size()
            > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            return false;

        DRW_Class canonical;
        if (!dxfRW::dxfClassForRecordName("MLEADERSTYLE", canonical))
            return false;
        std::vector<DRW_Class> normalized;
        normalized.reserve(classes.size() + 1u);
        bool found = false;
        for (const DRW_Class& candidate : classes) {
            const bool sameRecord =
                layoutSymbolKey(candidate.recName) == "MLEADERSTYLE";
            const bool sameClass =
                layoutSymbolKey(candidate.className) == "ACDBMLEADERSTYLE";
            if (!sameRecord && !sameClass) {
                normalized.push_back(candidate);
                continue;
            }
            if (!sameRecord || !sameClass || found
                || layoutSymbolKey(candidate.appName)
                    != layoutSymbolKey(canonical.appName)
                || candidate.proxyFlag != canonical.proxyFlag
                || candidate.wasaProxyFlag != 0
                || candidate.entityFlag != canonical.entityFlag)
                return false;
            found = true;
        }
        canonical.instanceCount = static_cast<int>(
            m_extensionMLeaderStyleHandles.size());
        normalized.push_back(std::move(canonical));
        classes.swap(normalized);
        return true;
    }

bool dx_iface::registerDxfNamedResourceClasses(std::vector<DRW_Class>& classes) {
        const auto registerClass = [&classes](const char* recordName,
                                               const char* className,
                                               std::size_t count,
                                               const DRW_Class* source = nullptr) {
            if (count > static_cast<std::size_t>(
                    std::numeric_limits<int>::max()))
                return false;
            DRW_Class canonical;
            if (source != nullptr)
                canonical = *source;
            else if (!dxfRW::dxfClassForRecordName(recordName, canonical))
                return false;
            if (layoutSymbolKey(canonical.recName)
                    != layoutSymbolKey(recordName)
                || layoutSymbolKey(canonical.className)
                    != layoutSymbolKey(className))
                return false;

            std::vector<DRW_Class> normalized;
            normalized.reserve(classes.size() + (count != 0u ? 1u : 0u));
            bool found = false;
            for (const DRW_Class& candidate : classes) {
                const bool sameRecord = layoutSymbolKey(candidate.recName)
                    == layoutSymbolKey(recordName);
                const bool sameClass = layoutSymbolKey(candidate.className)
                    == layoutSymbolKey(className);
                if (!sameRecord && !sameClass) {
                    normalized.push_back(candidate);
                    continue;
                }
                if (!sameRecord || !sameClass || found
                    || layoutSymbolKey(candidate.appName)
                        != layoutSymbolKey(canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0)
                    return false;
                found = true;
            }
            if (!found && count == 0u) {
                classes.swap(normalized);
                return true;
            }
            canonical.instanceCount = static_cast<int>(count);
            canonical.wasaProxyFlag = 0;
            normalized.push_back(std::move(canonical));
            classes.swap(normalized);
            return true;
        };

        std::unordered_set<std::uint32_t> materialHandles;
        const auto addMaterialHandles = [&materialHandles](
                const std::vector<std::uint32_t>& handles) {
            for (const std::uint32_t handle : handles)
                if (handle == 0u || handle == DRW::NoHandle
                    || !materialHandles.insert(handle).second)
                    return false;
            return true;
        };
        if (!addMaterialHandles(m_acdsMaterialHandles)
            || !addMaterialHandles(m_dxfMaterialHandles)
            || !addMaterialHandles(m_extensionMaterialHandles))
            return false;
        if (cData->sourceFormat == dx_source_format::DWG
            && !m_extensionRenderSettingsHandles.empty()) {
            DRW_Class globalClass, mentalRayClass;
            if (!hasQualifiedAc1024DwgRenderSelection(*cData, &globalClass, &mentalRayClass)
                || !registerClass("RENDERGLOBAL", "AcDbRenderGlobal", 1u, &globalClass))
                return false;
            if (m_extensionRenderSettingsHandles.size() == 3u
                && !registerClass("MENTALRAYRENDERSETTINGS", "AcDbMentalRayRenderSettings", 2u, &mentalRayClass))
                return false;
        }
        if (m_dwgTableStyleOutputSources.count(0x87u) != 0u
            && requiresAc1024AerialDwgTableStyleProof(*cData)) {
            DRW_Class tableStyleClass;
            if (!hasQualifiedAc1024AerialDwgTableStyle(*cData, &tableStyleClass)
                || !registerClass("TABLESTYLE", "AcDbTableStyle", 1u, &tableStyleClass))
                return false;
        }
        if (!m_dxfVisualStyles.empty() && requiresAc1024AerialDwgVisualStyleProof(*cData)) {
            DRW_Class visualStyleClass;
            if (!hasQualifiedAc1024AerialDwgVisualStyles(*cData, &visualStyleClass)
                || !registerClass("VISUALSTYLE", "AcDbVisualStyle", kAerialVisualStyleCount, &visualStyleClass))
                return false;
        }

        DRW_Class byBlockClass;
        const auto selectedAerialMaterial = m_extensionMaterialHandles.size() == 1u
            && m_extensionMaterialHandles.front() == 0x96u ? 0x96u : 0x97u;
        const bool aerialMaterial = !m_extensionMaterialHandles.empty()
            && requiresAc1024AerialDwgByBlockMaterialProof(*cData, selectedAerialMaterial);
        if (aerialMaterial && !hasQualifiedAc1024AerialDwgByBlockMaterial(*cData, &byBlockClass, selectedAerialMaterial))
            return false;
        // Preserve existing class ordinals: opaque proxy records can refer to
        // their positions. Append missing DWG view-style classes only after
        // rejecting conflicting aliases or metadata.
        const auto registerViewStyleClass = [&](const char* recordName,
                                                const char* className,
                                                std::size_t count) {
            if (count == 0u) return true;
            if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                return false;
            DRW_Class canonical;
            if (!dxfRW::dxfClassForRecordName(recordName, canonical)) return false;
            bool found = false;
            for (const auto& candidate : classes) {
                const bool sameRecord = sameAsciiName(candidate.recName, recordName);
                const bool sameClass = sameAsciiName(candidate.className, className);
                if (!sameRecord && !sameClass) continue;
                if (found || !sameRecord || !sameClass
                    || !sameAsciiName(candidate.appName, canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0
                    || candidate.instanceCount != static_cast<int>(count))
                    return false;
                found = true;
            }
            return found || registerClass(recordName, className, count);
        };
        if (cData->sourceFormat == dx_source_format::DWG
            && (!registerViewStyleClass("ACDBDETAILVIEWSTYLE", "AcDbDetailViewStyle",
                                        m_extensionDetailViewStyleHandles.size())
                || !registerViewStyleClass("ACDBSECTIONVIEWSTYLE", "AcDbSectionViewStyle",
                                           m_extensionSectionViewStyleHandles.size())))
            return false;
        return registerClass("MATERIAL", "AcDbMaterial",
                             materialHandles.size(), aerialMaterial ? &byBlockClass : nullptr)
            && registerClass("SUNSTUDY", "AcDbSunStudy",
                             m_extensionSunStudyHandles.size())
            && registerClass("SCALE", "AcDbScale",
                             m_extensionScaleHandles.size())
            && registerClass("DICTIONARYVAR", "AcDbDictionaryVar",
                             m_extensionDictionaryVarHandles.size())
            && registerClass("POINTCLOUDDEFINITION",
                             "AcDbPointCloudDef",
                             m_pointCloudClassicDefinitionHandles.size())
            && registerClass("POINTCLOUDDEFREACTOR",
                             "AcDbPointCloudDefReactor",
                             m_pointCloudClassicReactorHandles.size())
            && registerClass("POINTCLOUDDEFINITIONEX",
                             "AcDbPointCloudDefEx",
                             m_pointCloudExDefinitionHandles.size())
            && registerClass("POINTCLOUDDEFREACTOREX",
                             "AcDbPointCloudDefReactorEx",
                             m_pointCloudExReactorHandles.size())
            && (cData->sourceFormat != dx_source_format::DWG
                || (registerClass("GEODATA", "AcDbGeoData",
                                  m_extensionGeoDataHandles.size())
                    && registerClass("RASTERVARIABLES",
                                     "AcDbRasterVariables",
                                     m_extensionRasterVariablesHandles.size())
                    && registerClass("WIPEOUTVARIABLES",
                                     "AcDbWipeoutVariables",
                                     m_extensionWipeoutVariablesHandles.size())));
    }

bool dx_iface::registerDxfSunClass(std::vector<DRW_Class>& classes) {
        if (cData->sourceFormat != dx_source_format::DWG
            || cData->suns.empty())
            return true;
        if (cData->suns.size() > static_cast<std::size_t>(
                std::numeric_limits<int>::max()))
            return false;
        DRW_Class canonical;
        if (!dxfRW::dxfClassForRecordName("SUN", canonical))
            return false;
        std::vector<DRW_Class> normalized;
        normalized.reserve(classes.size() + 1u);
        bool found = false;
        for (const DRW_Class& candidate : classes) {
            const bool sameRecord = sameAsciiName(candidate.recName, "SUN")
                || sameAsciiName(candidate.recName, "ACDBSUN");
            const bool sameClass = sameAsciiName(candidate.className,
                                                  "AcDbSun");
            if (!sameRecord && !sameClass) {
                normalized.push_back(candidate);
                continue;
            }
            if (!sameRecord || !sameClass || found
                || !sameAsciiName(candidate.appName, canonical.appName)
                || candidate.proxyFlag != canonical.proxyFlag
                || candidate.entityFlag != canonical.entityFlag
                || candidate.wasaProxyFlag != 0)
                return false;
            found = true;
        }
        canonical.instanceCount = static_cast<int>(cData->suns.size());
        canonical.wasaProxyFlag = 0;
        normalized.push_back(std::move(canonical));
        classes.swap(normalized);
        return true;
    }

bool dx_iface::registerDxfAssociativeClasses(std::vector<DRW_Class>& classes,
        std::string& associativeClassFailureDetail) {
        associativeClassFailureDetail.clear();
        const auto& associativeRecords =
            cData->sourceFormat == dx_source_format::DXF
            ? cData->associativeObjects
            : cData->dwgAssociativeObjects;
        std::map<std::string, std::size_t> counts;
        for (const std::uint32_t handle : m_extensionAssociativeHandles) {
            const DRW_AssociativeObject* selected = nullptr;
            std::size_t matches = 0u;
            for (const DRW_AssociativeObject& object :
                 associativeRecords) {
                if (object.handle != handle)
                    continue;
                ++matches;
                selected = &object;
            }
            if (matches != 1u || selected == nullptr) {
                associativeClassFailureDetail =
                    "selected handle " + std::to_string(handle)
                    + " is missing or ambiguous in source associative records";
                return false;
            }
            if (selected->m_recordName != "ACDBASSOCNETWORK"
                    && selected->m_recordName != "ACDBASSOCVARIABLE"
                    && selected->m_recordName != "ACDBASSOCDEPENDENCY"
                    && selected->m_recordName
                        != "ACDBASSOC2DCONSTRAINTGROUP"
                    && selected->m_recordName
                        != "ACDBASSOCGEOMDEPENDENCY"
                    && selected->m_recordName
                        != "ASSOCDIMDEPENDENCYBODY"
                    && selected->m_recordName
                        != "ACDBASSOCDIMDEPENDENCYBODY"
                    && selected->m_recordName
                        != "ACDBASSOCVALUEDEPENDENCY") {
                associativeClassFailureDetail =
                    "selected source record " + selected->m_recordName
                    + " at handle " + std::to_string(handle)
                    + " has no admitted CLASS profile";
                return false;
            }
            auto& count = counts[selected->m_recordName];
            if (count == static_cast<std::size_t>(
                    std::numeric_limits<int>::max())) {
                associativeClassFailureDetail =
                    "selected source instance count exceeds DXF CLASS range for "
                    + selected->m_recordName;
                return false;
            }
            ++count;
        }

        for (const auto& count : counts) {
            DRW_Class canonical;
            if (count.first == "ASSOCDIMDEPENDENCYBODY"
                && cData->sourceFormat == dx_source_format::DWG) {
                const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
                std::size_t sourceClassMatches = 0u;
                for (const DRW_DwgClassCoverageEntry& entry :
                     cData->dwgClassCoverage.m_entries) {
                    if (entry.m_recordName != count.first)
                        continue;
                    sourceClass = &entry;
                    ++sourceClassMatches;
                }
                if (!cData->dwgClassCoverage.m_complete
                    || cData->dwgClassCoverage.m_status
                        != DRW_DwgClassCoverageStatus::FinalizedComplete
                    || sourceClassMatches != 1u || sourceClass == nullptr
                    || sourceClass->m_state
                        != DRW_DwgClassCoverageState::Published
                    || sourceClass->m_classNumber < 500u
                    || sourceClass->m_className
                        != "AcDbAssocDimDependencyBody"
                    || sourceClass->m_proxyFlag < 0
                    || sourceClass->m_proxyFlag
                        > std::numeric_limits<std::uint16_t>::max()
                    || sourceClass->m_wasAProxyFlag < 0
                    || sourceClass->m_wasAProxyFlag > 1
                    || sourceClass->m_entityFlag < 0
                    || sourceClass->m_entityFlag > 1) {
                    associativeClassFailureDetail =
                        "ASSOCDIMDEPENDENCYBODY lacks one complete published source CLASS row";
                    return false;
                }
                canonical.recName = sourceClass->m_recordName;
                canonical.className = sourceClass->m_className;
                canonical.appName = sourceClass->m_appName;
                canonical.proxyFlag = sourceClass->m_proxyFlag;
                canonical.wasaProxyFlag = sourceClass->m_wasAProxyFlag;
                canonical.entityFlag = sourceClass->m_entityFlag;
                canonical.entityFlagRaw = sourceClass->m_entityFlagRaw;
            } else if (count.first == "ASSOCDIMDEPENDENCYBODY"
                && cData->sourceFormat == dx_source_format::DXF) {
                const DRW_Class* sourceClass = nullptr;
                std::size_t sourceClassMatches = 0u;
                for (const DRW_Class& candidate : cData->dxfClasses) {
                    if (candidate.recName != count.first)
                        continue;
                    sourceClass = &candidate;
                    ++sourceClassMatches;
                }
                if (sourceClassMatches != 1u || sourceClass == nullptr
                    || sourceClass->className
                        != "AcDbAssocDimDependencyBody"
                    || sourceClass->proxyFlag < 0
                    || sourceClass->proxyFlag
                        > std::numeric_limits<std::uint16_t>::max()
                    || sourceClass->wasaProxyFlag < 0
                    || sourceClass->wasaProxyFlag > 1
                    || sourceClass->entityFlag < 0
                    || sourceClass->entityFlag > 1) {
                    associativeClassFailureDetail =
                        "ASSOCDIMDEPENDENCYBODY lacks one complete source DXF CLASS row";
                    return false;
                }
                canonical = *sourceClass;
            } else if (!dxfRW::dxfClassForRecordName(
                           count.first, canonical)) {
                associativeClassFailureDetail =
                    "selected source record " + count.first
                    + " has no canonical DXF CLASS definition";
                return false;
            }
            std::vector<DRW_Class> normalized;
            normalized.reserve(classes.size() + 1u);
            bool found = false;
            for (const DRW_Class& candidate : classes) {
                const bool sameRecord = layoutSymbolKey(candidate.recName)
                    == layoutSymbolKey(canonical.recName);
                const bool sameClass = layoutSymbolKey(candidate.className)
                    == layoutSymbolKey(canonical.className);
                if (!sameRecord && !sameClass) {
                    normalized.push_back(candidate);
                    continue;
                }
                if (!sameRecord || !sameClass || found
                    || layoutSymbolKey(candidate.appName)
                        != layoutSymbolKey(canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0) {
                    associativeClassFailureDetail =
                        "source CLASS row " + candidate.recName + "/"
                        + candidate.className
                        + " conflicts with canonical metadata or is duplicated for "
                        + canonical.recName;
                    return false;
                }
                found = true;
            }
            canonical.instanceCount = static_cast<int>(count.second);
            canonical.wasaProxyFlag = 0;
            normalized.push_back(std::move(canonical));
            classes.swap(normalized);
        }
        return true;
    }

bool dx_iface::registerDxfDictionaryDefaultClasses(std::vector<DRW_Class>& classes) {
        const auto registerClass = [&classes](const char* recordName,
                                               const char* className,
                                               const char* alias,
                                               std::size_t count) {
            if (count == 0u)
                return true;
            if (count > static_cast<std::size_t>(
                    std::numeric_limits<int>::max()))
                return false;
            DRW_Class canonical;
            if (!dxfRW::dxfClassForRecordName(recordName, canonical)
                || layoutSymbolKey(canonical.className)
                    != layoutSymbolKey(className))
                return false;
            std::vector<DRW_Class> normalized;
            normalized.reserve(classes.size() + 1u);
            bool found = false;
            for (const DRW_Class& candidate : classes) {
                const std::string candidateRecord =
                    layoutSymbolKey(candidate.recName);
                const std::string candidateClass =
                    layoutSymbolKey(candidate.className);
                const bool sameRecord = candidateRecord
                        == layoutSymbolKey(recordName)
                    || (alias != nullptr
                        && candidateRecord == layoutSymbolKey(alias));
                const bool sameClass = candidateClass
                    == layoutSymbolKey(className);
                if (!sameRecord && !sameClass) {
                    normalized.push_back(candidate);
                    continue;
                }
                if (!sameClass || !sameRecord || found
                    || layoutSymbolKey(candidate.appName)
                        != layoutSymbolKey(canonical.appName)
                    || candidate.proxyFlag != canonical.proxyFlag
                    || candidate.entityFlag != canonical.entityFlag
                    || candidate.wasaProxyFlag != 0)
                    return false;
                found = true;
            }
            canonical.instanceCount = static_cast<int>(count);
            canonical.wasaProxyFlag = 0;
            normalized.push_back(std::move(canonical));
            classes.swap(normalized);
            return true;
        };
        const bool callerDefaultPlotProfile =
            m_dxfLayerMaterialState.defaultPlotSourceActive;
        const bool canonicalSource = cData && cData->sourceFormat == dx_source_format::DWG
            && (cData->sourceVersion == DRW::AC1015 || cData->sourceVersion == DRW::AC1024)
            && m_dwgDictionaryDefaultOutputSources.size() == 1u;
        return registerClass((usesAc1027DefaultLayerProfile()
                                  || canonicalSource
                                  || m_dxfLayerMaterialState.plotActive
                                  || callerDefaultPlotProfile)
                                 ? "ACDBDICTIONARYWDFLT" : "DICTIONARYWDFLT",
                             "ACDBDICTIONARYWITHDEFAULT",
                             (usesAc1027DefaultLayerProfile()
                                  || canonicalSource
                                  || m_dxfLayerMaterialState.plotActive
                                  || callerDefaultPlotProfile)
                                 ? "DICTIONARYWDFLT" : "ACDBDICTIONARYWDFLT",
                             m_extensionDictionaryWithDefaultHandles.size())
            && registerClass("ACDBPLACEHOLDER", "ACDBPLACEHOLDER", nullptr,
                             m_extensionPlaceholderHandles.size());
    }

bool dx_iface::registerDxfProxyEntityClasses(DRW::Version v,
        std::vector<DRW_Class>& classes) {
        m_dwgProxyEntityClassIdToOutput.clear();
        if (!cData->dwgProxyEntityPresent)
            return true;
        if (cData->sourceFormat != dx_source_format::DWG
            || !cData->dataStorageSections.empty()
            || cData->sourceVersion != v || v < DRW::AC1018
            || cData->dwgClassCoverage.m_status
                != DRW_DwgClassCoverageStatus::FinalizedComplete
            || !cData->dwgClassCoverage.m_complete)
            return false;

        std::map<std::uint32_t, std::size_t> instanceCounts;
        std::unordered_set<const DRW_Entity*> seenEntities;
        std::size_t proxyCount = 0u;
        const auto collect = [&instanceCounts, &seenEntities, &proxyCount](
                const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity == nullptr || entity->eType != DRW::PROXYENTITY)
                    continue;
                if (!seenEntities.insert(entity).second
                    || typeid(*entity) != typeid(DRW_ProxyEntity))
                    return false;
                const auto* proxy =
                    static_cast<const DRW_ProxyEntity*>(entity);
                if (!proxy->m_hasProxyClassId || proxy->m_proxyClassId < 500)
                    return false;
                const std::uint32_t sourceClassId =
                    static_cast<std::uint32_t>(proxy->m_proxyClassId);
                auto& count = instanceCounts[sourceClassId];
                if (count == static_cast<std::size_t>(
                                 std::numeric_limits<int>::max()))
                    return false;
                ++count;
                ++proxyCount;
            }
            return true;
        };
        try {
            if ((cData->mBlock != nullptr
                 && !collect(cData->mBlock->ent)))
                return false;
            for (const dx_ifaceBlock* block : cData->blocks) {
                if (block != nullptr && !collect(block->ent))
                    return false;
            }
            if (proxyCount == 0u)
                return false;

            std::unordered_set<std::string> outputClassNames;
            outputClassNames.reserve(instanceCounts.size());
            for (const auto& selected : instanceCounts) {
                const DRW_DwgClassCoverageEntry* sourceClass = nullptr;
                std::size_t matches = 0u;
                for (const DRW_DwgClassCoverageEntry& entry :
                     cData->dwgClassCoverage.m_entries) {
                    if (entry.m_classNumber != selected.first)
                        continue;
                    sourceClass = &entry;
                    ++matches;
                }
                if (matches != 1u || sourceClass == nullptr
                    || sourceClass->m_state
                        != DRW_DwgClassCoverageState::Published
                    || sourceClass->m_reason
                        != DRW_DwgClassCoverageReason::None
                    || sourceClass->m_classNumber < 500u
                    || sourceClass->m_streamOrdinal
                        > std::numeric_limits<std::uint64_t>::max() - 500u
                    || 500u + sourceClass->m_streamOrdinal
                        != sourceClass->m_classNumber
                    || sourceClass->m_entityFlag != 1
                    || sourceClass->m_proxyFlag < 0
                    || sourceClass->m_proxyFlag
                        > std::numeric_limits<std::uint16_t>::max()
                    || sourceClass->m_wasAProxyFlag < 0
                    || sourceClass->m_wasAProxyFlag > 1
                    || sourceClass->m_instanceCount
                        != static_cast<std::int32_t>(selected.second)
                    || sourceClass->m_className.empty()
                    || sourceClass->m_appName.empty())
                    return false;

                const std::string className =
                    layoutSymbolKey(sourceClass->m_className);
                if (className.empty()
                    || !outputClassNames.insert(className).second)
                    return false;
                for (const DRW_Class& existing : classes) {
                    if (layoutSymbolKey(existing.className) == className
                        || (!sourceClass->m_recordName.empty()
                            && layoutSymbolKey(existing.recName)
                                == layoutSymbolKey(
                                    sourceClass->m_recordName)))
                        return false;
                }
                if (classes.size() >= DRW::kMaxDxfClasses
                    || classes.size()
                        > static_cast<std::size_t>(
                              std::numeric_limits<std::int32_t>::max()
                                  - 500))
                    return false;

                DRW_Class outputClass;
                outputClass.recName = sourceClass->m_recordName;
                outputClass.className = sourceClass->m_className;
                outputClass.appName = sourceClass->m_appName;
                outputClass.proxyFlag = sourceClass->m_proxyFlag;
                outputClass.instanceCount =
                    static_cast<int>(selected.second);
                outputClass.wasaProxyFlag = sourceClass->m_wasAProxyFlag;
                outputClass.entityFlag = sourceClass->m_entityFlag;
                outputClass.classNum = sourceClass->m_classNumber;
                outputClass.entityFlagRaw = sourceClass->m_entityFlagRaw;
                const std::uint32_t outputClassId =
                    500u + static_cast<std::uint32_t>(classes.size());
                classes.push_back(std::move(outputClass));
                if (!m_dwgProxyEntityClassIdToOutput.emplace(
                        selected.first, outputClassId).second)
                    return false;
            }
        } catch (...) {
            m_dwgProxyEntityClassIdToOutput.clear();
            return false;
        }
        return true;
    }

bool dx_iface::registerDxfLayoutClass(DRW::Version v,
        std::vector<DRW_Class>& classes) {
        if (v < DRW::AC1015 || cData->layouts.empty()
            || !cData->hasNamedObjectDictionary)
            return true;
        const bool emitsLayouts = std::any_of(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_handle != 0u
                    && asciiIdentifierEquals(entry.m_name, "ACAD_LAYOUT");
            });
        if (!emitsLayouts)
            return true;
        bool found = false;
        for (const DRW_Class& candidate : classes) {
            const bool record = sameAsciiName(candidate.recName, "LAYOUT");
            const bool type = sameAsciiName(candidate.className, "AcDbLayout");
            if (!record && !type)
                continue;
            if (!record || !type || found || candidate.entityFlag != 0)
                return false;
            found = true;
        }
        if (found)
            return true;
        if (classes.size() >= DRW::kMaxDxfClasses
            || cData->layouts.size() > static_cast<std::size_t>(
                std::numeric_limits<int>::max()))
            return false;
        DRW_Class layoutClass;
        if (!dxfRW::dxfClassForRecordName("LAYOUT", layoutClass))
            return false;
        layoutClass.instanceCount = static_cast<int>(cData->layouts.size());
        classes.push_back(std::move(layoutClass));
        return true;
    }

bool dx_iface::prepareDxfExportHandleRemap(
        const DRW_Dictionary* sourceImageDictionary,
        const std::vector<DRW_AssociativeObject>* associativeSourceObjects) {
    std::map<std::uint32_t, std::uint32_t> handleRemap;
    const auto registerRemap = [&handleRemap](std::uint32_t source,
                                               std::uint32_t emitted) {
        if (source == 0 || emitted == 0)
            return false;
        const auto inserted = handleRemap.emplace(source, emitted);
        return inserted.second || inserted.first->second == emitted;
    };
    if (cData->hasNamedObjectDictionary
        && cData->namedObjectDictionary.handle != 0
        && cData->namedObjectDictionary.handle != 0xCu
        && !registerRemap(cData->namedObjectDictionary.handle, 0xCu)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    // The canonical GROUP dictionary is regenerated as D, not serialized as
    // an ordinary source dictionary. Keep every reference and its explicit
    // emitted-identity declaration in that same namespace.
    std::uint32_t sourceGroupDictionary = 0u;
    if (!validateNamedObjectRootForExport(*cData, "ACAD_GROUP")) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    if (cData->hasNamedObjectDictionary) {
        for (const auto& entry : cData->namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) == "ACAD_GROUP")
                sourceGroupDictionary = entry.m_handle;
        }
    }
    if ((sourceGroupDictionary != 0u
            && !registerRemap(sourceGroupDictionary, 0xDu))
        || !dxfW->setGeneratedDictionarySourceHandles(
            cData->hasNamedObjectDictionary ? cData->namedObjectDictionary.handle : 0u,
            sourceGroupDictionary)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    if (cData->hasNamedObjectDictionary) {
        const DRW_Dictionary* groupDictionary = nullptr;
        if (sourceGroupDictionary != 0u) {
            const auto source = std::find_if(cData->dictionaries.begin(), cData->dictionaries.end(),
                [sourceGroupDictionary](const DRW_Dictionary& value) {
                    return value.handle == sourceGroupDictionary;
                });
            if (source == cData->dictionaries.end()) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            groupDictionary = &*source;
        }
        // Keep source ownership intact for callbacks/finalization. Only these
        // two generated records need bounded writer-owned metadata copies;
        // graph-entry selection remains the existing export projection below.
        std::size_t nodBytes = 0u, groupBytes = 0u, imageBytes = 0u;
        std::size_t nodItems = 0u, groupItems = 0u, imageItems = 0u;
        if (!estimateDictionaryTypedBytes(cData->namedObjectDictionary, nodBytes, nodItems)
            || (groupDictionary && !estimateDictionaryTypedBytes(*groupDictionary, groupBytes, groupItems))
            || (sourceImageDictionary && !estimateDictionaryTypedBytes(*sourceImageDictionary, imageBytes, imageItems))
            || nodBytes > kMaxAdapterDictionaryTypedRetainedBytes
            || groupBytes > kMaxAdapterDictionaryTypedRetainedBytes - nodBytes
            || imageBytes > kMaxAdapterDictionaryTypedRetainedBytes - nodBytes - groupBytes
            || nodItems > kMaxAdapterDictionaryTypedEntries
            || groupItems > kMaxAdapterDictionaryTypedEntries - nodItems
            || imageItems > kMaxAdapterDictionaryTypedEntries - nodItems - groupItems) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        try {
            if (!dxfW->setGeneratedDictionarySourceRecords(
                    std::make_unique<DRW_Dictionary>(cData->namedObjectDictionary),
                    groupDictionary ? std::make_unique<DRW_Dictionary>(*groupDictionary) : nullptr,
                    sourceImageDictionary ? std::make_unique<DRW_Dictionary>(*sourceImageDictionary) : nullptr,
                    cData->importGeneration)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        } catch (...) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    const auto remapFixedCollision = [&](std::uint32_t handle) {
        if (!isFixedDxfHandle(handle))
            return true;
        const auto existing = handleRemap.find(handle);
        if (existing != handleRemap.end())
            return true;
        const std::uint32_t replacement = dxfW->allocHandle();
        if (replacement == 0 || !dxfW->reserveHandle(replacement)
            || !registerRemap(handle, replacement))
            return false;
        return true;
    };
    for (const DRW_Dictionary& dictionary : cData->dictionaries) {
        if (!remapFixedCollision(dictionary.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const auto& definition : cData->underlayDefinitions) {
        if (definition.first.first != cData->importGeneration)
            continue;
        if (!remapFixedCollision(definition.first.second)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_DynamicBlockObject& object : cData->dynamicBlockObjects) {
        if (!remapFixedCollision(object.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_SpatialFilter& filter : cData->spatialFilters) {
        if (!remapFixedCollision(filter.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle :
         m_extensionDictionaryWithDefaultHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionPlaceholderHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_Layout& layout : cData->layouts) {
        if (!remapFixedCollision(layout.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_PlotSettings& settings : cData->plotSettings) {
        if (!remapFixedCollision(settings.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_Section& section : cData->sectionRecords) {
        if (!remapFixedCollision(section.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_UCS& ucs : cData->ucsList) {
        if (!remapFixedCollision(ucs.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionDictionaryHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExDefinitionHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudExReactorHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicDefinitionHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_pointCloudClassicReactorHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionXRecordHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionDictionaryVarHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionScaleHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_VisualStyle& style : cData->visualStyles) {
        if (!remapFixedCollision(style.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const DRW_SortEntsTable& table : cData->sortEntsTables) {
        if (!remapFixedCollision(table.handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMLineStyleHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMLeaderStyleHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionRenderSettingsHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_backgroundHandlesToWrite) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_sunHandlesToWrite) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_liveSectionHandlesToWrite) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_dxfMaterialHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    for (const std::uint32_t handle : m_extensionMaterialHandles) {
        if (!remapFixedCollision(handle)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    if (associativeSourceObjects != nullptr) {
        for (const DRW_AssociativeObject& object :
             *associativeSourceObjects) {
            const std::uint32_t sourceHandle = object.handle;
            // Store an explicit source->planned identity for every admitted
            // associative record. Fixed structural collisions receive a
            // replacement; noncolliding identities remain stable.
            if (handleRemap.count(sourceHandle) != 0u
                || !remapFixedCollision(sourceHandle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            const auto planned = handleRemap.find(sourceHandle);
            if (planned == handleRemap.end()
                && !registerRemap(sourceHandle, sourceHandle)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    std::unordered_set<std::uint32_t> rawEntityHandles;
    const auto reserveRawEntities = [this, &rawEntityHandles](
            const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        std::size_t previousIndex = 0;
        bool first = true;
        for (const dx_ifaceRawEntityEvent& event : block->rawEntities) {
            const DRW_RawDxfObject& entity = event.record;
            if (event.typedEntityIndex > block->ent.size()
                || (!first && event.typedEntityIndex < previousIndex)
                || entity.handle == 0 || entity.handle == DRW::NoHandle
                || isFixedDxfHandle(entity.handle)
                || !rawEntityHandles.insert(entity.handle).second
                || dxfW->isReservedHandle(entity.handle)
                || !dxfW->reserveHandle(entity.handle))
                return false;
            first = false;
            previousIndex = event.typedEntityIndex;
        }
        return true;
    };
    if (!reserveRawEntities(cData->mBlock)) {
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (!reserveRawEntities(block)) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }

    if (!rawEntityHandles.empty()) {
        const auto inspectTypedEntityCollisions = [&rawEntityHandles](
                const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity != nullptr && entity->handle != 0
                    && entity->handle != DRW::NoHandle
                    && rawEntityHandles.count(entity->handle) != 0u)
                    return false;
            }
            return true;
        };
        if ((cData->mBlock != nullptr
                && !inspectTypedEntityCollisions(cData->mBlock->ent))) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != nullptr
                && !inspectTypedEntityCollisions(block->ent)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        }
    }
    std::unordered_set<std::uint32_t>().swap(rawEntityHandles);
    dxfW->setHandleRemap(std::move(handleRemap));
    return true;
}

template<typename Report>
bool dx_iface::prepareDxfExportAcdsClassOutput(
        DRW::Version v, bool debug, std::vector<std::uint32_t>& referencedMaterials,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries,
        std::string& associativeClassFailureDetail, const Report& reportPreflightFailure) {
        const auto failAcdsExport = [&]() {
            delete dxfW;
            dxfW = nullptr;
            return false;
        };
        const bool hasTypedAcdsObjects =
            !cData->acshHistoryObjects.empty()
            || !cData->evaluationGraphs.empty();
        const bool ac1024AcdsOpaqueProxyProfile =
            cData->sourceFormat == dx_source_format::DWG
            && cData->sourceVersion == DRW::AC1024
            && v == DRW::AC1027
            && !cData->acdsHistoryDwgFrames.empty();
        if (ac1024AcdsOpaqueProxyProfile) {
            if (!collectAc1024AcdsOpaqueProxyObjects(
                    *cData, m_acdsHistoryObjects, referencedMaterials,
                    debug)) {
                reportPreflightFailure(
                    "AC1024 ACSH opaque-proxy source/graph closure");
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        } else if (hasTypedAcdsObjects) {
            if (!collectAcdsTypedPrimitiveHistoryObjects(
                    *cData, m_acdsTypedHistoryObjects,
                    m_acdsTypedEvaluationGraphs, referencedMaterials,
                    debug)) {
                reportPreflightFailure("ACDS typed primitive history closure");
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
        } else if (!collectAcdsHistoryProxyObjects(
                       *cData, m_acdsHistoryObjects, referencedMaterials,
                       debug)) {
            reportPreflightFailure("ACDS modeler/history proxy closure");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        if (!configureAcdsMaterialDictionary(
                *cData, referencedMaterials, materialDictionaries,
                materialRootEntries, m_acdsMaterialHandles)) {
            reportPreflightFailure("ACDS material dictionary closure");
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        // History collectors use this list only to close the material graph;
        // the configured dictionaries/handles now own the writer plan.
        std::vector<std::uint32_t>().swap(referencedMaterials);
        if (!m_acdsTypedHistoryObjects.empty()) {
            // Native custom objects use their record names directly. They do
            // not carry the proxy-only group-91 class ordinal.
            std::map<std::string, int> classInstanceCounts;
            for (const DRW_RawDxfObject& object :
                 m_acdsTypedHistoryObjects) {
                if (object.name.empty() || object.handle == 0) {
                    reportPreflightFailure("ACDS typed object class metadata");
                    return failAcdsExport();
                }
                ++classInstanceCounts[object.name];
            }
            if (m_acdsTypedEvaluationGraphs.size()
                > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                return failAcdsExport();
            }
            if (!m_acdsTypedEvaluationGraphs.empty()) {
                classInstanceCounts["ACAD_EVALUATION_GRAPH"] =
                    static_cast<int>(m_acdsTypedEvaluationGraphs.size());
            }
            if (m_acdsMaterialHandles.size()
                > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
                return failAcdsExport();
            }
            if (!m_acdsMaterialHandles.empty())
                classInstanceCounts["MATERIAL"] =
                    static_cast<int>(m_acdsMaterialHandles.size());

            std::vector<DRW_Class> classes;
            static const char* supportedTypedClasses[] = {
                "ACSH_HISTORY_CLASS", "ACAD_EVALUATION_GRAPH",
                "ACSH_BOX_CLASS", "ACSH_TORUS_CLASS", "MATERIAL"};
            for (const char* name : supportedTypedClasses) {
                const auto count = classInstanceCounts.find(name);
                if (count == classInstanceCounts.end())
                    continue;
                DRW_Class cls;
                if (!dxfRW::dxfClassForRecordName(name, cls))
                    return failAcdsExport();
                cls.instanceCount = count->second;
                cls.wasaProxyFlag = 0;
                classes.push_back(std::move(cls));
            }
            if (!registerDxfMeshClass(v, classes)
                || !registerDxfMLeaderStyleClass(classes)
                || !registerDxfNamedResourceClasses(classes)
                || !registerDxfDictionaryDefaultClasses(classes)
                || !registerDxfSunClass(classes)
                || !registerDxfAssociativeClasses(classes, associativeClassFailureDetail)
                || !registerDxfLayoutClass(v, classes))
                return failAcdsExport();
            dxfW->setDxfClasses(std::move(classes));
        } else {
        // DXF proxy group 91 indexes CLASSES from 500. Rebuild the class table
        // in source CLASSES order and bind every rewritten proxy ordinal to
        // the exact source class row that supplied its opaque body.
        std::map<std::uint32_t, std::size_t> classInstanceCounts;
        std::map<std::uint32_t, const DRW_DwgClassCoverageEntry*>
            sourceClassRows;
        for (DRW_RawDxfObject& object : m_acdsHistoryObjects) {
            std::size_t classIdCount = 0;
            std::uint32_t sourceClassId = 0;
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() != 91)
                    continue;
                ++classIdCount;
                if (group.type() != DRW_Variant::INTEGER
                || group.i_val() < 0) {
                    return failAcdsExport();
                }
                sourceClassId = static_cast<std::uint32_t>(group.i_val());
            }
            if (classIdCount != 1u)
                return failAcdsExport();
            const DRW_DwgClassCoverageEntry* classEntry = nullptr;
            for (const DRW_DwgClassCoverageEntry& entry :
                 cData->dwgClassCoverage.m_entries) {
                if (entry.m_classNumber != sourceClassId)
                    continue;
                if (classEntry != nullptr) {
                    classEntry = nullptr;
                    break;
                }
                classEntry = &entry;
            }
            if (classEntry == nullptr
                || classEntry->m_classNumber != sourceClassId) {
                return failAcdsExport();
            }
            const auto inserted = sourceClassRows.emplace(
                sourceClassId, classEntry);
            if (!inserted.second && inserted.first->second != classEntry) {
                return failAcdsExport();
            }
            ++classInstanceCounts[sourceClassId];
        }

        std::vector<DRW_Class> classes;
        std::unordered_map<std::uint32_t, std::int32_t> outputClassIds;
        std::set<std::string> outputClassNames;
        for (const DRW_DwgClassCoverageEntry& sourceClass :
             cData->dwgClassCoverage.m_entries) {
            const auto count = classInstanceCounts.find(
                sourceClass.m_classNumber);
            if (count == classInstanceCounts.end())
                continue;
            const auto sourceRow = sourceClassRows.find(
                sourceClass.m_classNumber);
            const bool persistentSubentManager =
                sourceClass.m_recordName == "ACDBASSOCPERSSUBENTMANAGER"
                || sourceClass.m_recordName == "ACDBPERSSUBENTMANAGER";
            const bool managerClassCountProfile =
                persistentSubentManager && sourceClass.m_instanceCount == 1
                && count->second == 1u;
            if (sourceRow == sourceClassRows.end()
                || sourceRow->second != &sourceClass
                || (!managerClassCountProfile
                    && count->second
                        != static_cast<std::size_t>(sourceClass.m_instanceCount))
                || outputClassNames.insert(sourceClass.m_recordName).second
                    == false
                || classes.size() >= DRW::kMaxDxfClasses
                || classes.size() > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max() - 500))
                return failAcdsExport();
            DRW_Class cls;
            if (count->second
                > static_cast<std::size_t>(
                    std::numeric_limits<int>::max()))
                return failAcdsExport();
            int outputInstanceCount = static_cast<int>(count->second);
            if (managerClassCountProfile) {
                // Match the measured ODA CLASS row for the two manager
                // profiles; the source-row count remains 1.
                outputInstanceCount = 2;
            }
            if (!makeAc1024OpaqueProxyDxfClass(
                    sourceClass, outputInstanceCount, cls))
                return failAcdsExport();
            outputClassIds.emplace(sourceClass.m_classNumber,
                static_cast<std::int32_t>(500u + classes.size()));
            classes.push_back(std::move(cls));
        }
        if (!m_acdsMaterialHandles.empty()) {
            DRW_Class cls;
            if (!dxfRW::dxfClassForRecordName("MATERIAL", cls)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            cls.instanceCount = static_cast<int>(m_acdsMaterialHandles.size());
            cls.wasaProxyFlag = 0;
            classes.push_back(std::move(cls));
        }
        for (DRW_RawDxfObject& object : m_acdsHistoryObjects) {
            std::size_t classIdGroupIndex = object.groups.size();
            std::uint32_t sourceClassId = 0;
            for (std::size_t index = 0; index < object.groups.size(); ++index) {
                const DRW_Variant& group = object.groups[index];
                if (group.code() == 91) {
                    classIdGroupIndex = index;
                    break;
                }
            }
            if (classIdGroupIndex == object.groups.size())
                return failAcdsExport();
            const DRW_Variant& sourceIdGroup =
                object.groups[classIdGroupIndex];
            if (sourceIdGroup.type() != DRW_Variant::INTEGER
                || sourceIdGroup.i_val() < 500)
                return failAcdsExport();
            sourceClassId = static_cast<std::uint32_t>(
                sourceIdGroup.i_val());
            const auto outputId = outputClassIds.find(sourceClassId);
            if (outputId == outputClassIds.end())
                return failAcdsExport();
            object.groups[classIdGroupIndex].addInt(91, outputId->second);
        }
        if (!registerDxfMeshClass(v, classes)
            || !registerDxfMLeaderStyleClass(classes)
            || !registerDxfNamedResourceClasses(classes)
            || !registerDxfDictionaryDefaultClasses(classes)
            || !registerDxfAssociativeClasses(classes, associativeClassFailureDetail)
            || !registerDxfLayoutClass(v, classes))
            return failAcdsExport();
        dxfW->setDxfClasses(std::move(classes));
        }
    return true;
}

bool dx_iface::prepareDxfExportClassAndMaterialOutput(
        DRW::Version v, bool debug, bool requireResolvedOwners,
        std::map<std::uint32_t, std::uint32_t>& selectedBlockRecordXdicts,
        bool& appendedAcdsDataSection,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries) {
    const auto reportPreflightFailure = [debug, requireResolvedOwners](
            const std::string& stage) {
        if (debug || requireResolvedOwners) {
            std::cerr << "DXF export preflight failed: " << stage << '\n';
        }
    };
    std::string associativeClassFailureDetail;



    // Append only: proxy group 91 refers to an existing CLASS ordinal.
    // Preserve a supplied LAYOUT row verbatim, including its application and
    // proxy metadata. Only synthesize the documented default when the rooted
    // layout graph will actually be written and no matching row exists.

    std::vector<DRW_Block_Record> sourceBlockRecords;
    sourceBlockRecords.reserve(cData->blockRecords.size());
    for (const DRW_Block_Record& record : cData->blockRecords) {
        const auto projection =
            m_sortDictionaryOutputs.find(record.xDictHandle);
        if (projection == m_sortDictionaryOutputs.end())
            continue;
        if (projection->second.m_entries.empty()) {
            const bool emptyNoOpDictionary = std::any_of(
                m_dwgOmittedSortEntsOutputSources.begin(),
                m_dwgOmittedSortEntsOutputSources.end(),
                [&record](const auto& item) {
                    return item.second.ownerBlock.handle == record.handle
                        && item.second.ownerDictionary.handle
                            == record.xDictHandle
                        && item.second.projectedOwnerDictionary
                               .m_entries.empty();
                });
            if (emptyNoOpDictionary)
                selectedBlockRecordXdicts[record.handle] =
                    record.xDictHandle;
            else
                selectedBlockRecordXdicts.erase(record.handle);
        } else {
            selectedBlockRecordXdicts[record.handle] = record.xDictHandle;
        }
    }
    for (const auto& selected : selectedBlockRecordXdicts) {
        const DRW_Block_Record* sourceRecord = nullptr;
        std::size_t matches = 0u;
        for (const DRW_Block_Record& candidate : cData->blockRecords) {
            if (candidate.handle != selected.first)
                continue;
            sourceRecord = &candidate;
            ++matches;
        }
        if (matches != 1u || sourceRecord == nullptr
            || (sourceRecord->xDictHandle != 0u
                && sourceRecord->xDictHandle != selected.second)) {
            reportPreflightFailure(
                "selected BLOCK_RECORD XDICTIONARY owner identity is missing or ambiguous");
            return false;
        }
    }
    for (const DRW_Block_Record& source : cData->blockRecords) {
        // The codec's source-identity planner reads only these four fields.
        // Avoid deep-copying parser-only BLOCK_RECORD payloads such as the
        // preview bitmap, DWG INSERT index, and table-entry auxiliary data.
        DRW_Block_Record identity;
        identity.handle = source.handle;
        identity.name = source.name;
        identity.layoutHandle = source.layoutHandle;
        identity.xDictHandle = source.xDictHandle;
        const auto selected = selectedBlockRecordXdicts.find(source.handle);
        if (selected != selectedBlockRecordXdicts.end())
            identity.xDictHandle = selected->second;
        sourceBlockRecords.push_back(std::move(identity));
    }
    std::string blockLayoutProjectionFailure;
    if (!projectLegacyOutputBlockLayouts(v, sourceBlockRecords,
                                         blockLayoutProjectionFailure)) {
        reportPreflightFailure(blockLayoutProjectionFailure);
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    for (const dx_ifaceBlock* block : cData->blocks) {
        if (block == nullptr || block->parentHandle == DRW::NoHandle)
            continue;
        // DWG currently delivers the record identity on BLOCK.parentHandle.
        // Keep that structural alias without inventing missing table metadata.
        DRW_Block_Record identity;
        identity.handle = block->parentHandle;
        identity.name = block->name;
        sourceBlockRecords.push_back(std::move(identity));
    }
    std::unordered_set<std::uint32_t> sortOwners(
        m_sortOwnerHandles.begin(), m_sortOwnerHandles.end());
    for (DRW_Block_Record& record : sourceBlockRecords) {
        const auto selected = selectedBlockRecordXdicts.find(record.handle);
        if (selected != selectedBlockRecordXdicts.end())
            record.xDictHandle = selected->second;
        else if (sortOwners.count(record.handle) == 0)
            record.xDictHandle = 0;
    }
    std::unordered_set<std::uint32_t>().swap(sortOwners);
    dxfW->setSourceBlockRecords(std::move(sourceBlockRecords),
                                requireResolvedOwners);
    std::vector<DRW_LType> lineTypes;
    lineTypes.reserve(3u);
    const auto isCanonicalLineTypeName = [](const std::string& name) {
        const auto matches = [&name](const char* expected) {
            std::size_t length = 0;
            while (expected[length] != '\0')
                ++length;
            if (name.size() != length)
                return false;
            for (std::size_t index = 0; index < length; ++index) {
                unsigned char actual = static_cast<unsigned char>(name[index]);
                if (actual >= 'a' && actual <= 'z')
                    actual = static_cast<unsigned char>(actual - 'a' + 'A');
                if (actual != static_cast<unsigned char>(expected[index]))
                    return false;
            }
            return true;
        };
        return matches("BYBLOCK") || matches("BYLAYER")
            || matches("CONTINUOUS");
    };
    for (const DRW_LType& source : cData->lineTypes) {
        if (!isCanonicalLineTypeName(source.name))
            continue;
        // Use the base copy contract: extData owns raw pointers and must be
        // cloned, not assigned as a plain vector. The codec only needs the
        // table-entry metadata and the description, not linetype pattern or
        // parser payloads. Descriptions can then be emitted with the
        // mandatory rows before the callback runs.
        DRW_LType metadata;
        static_cast<DRW_TableEntry&>(metadata) =
            static_cast<const DRW_TableEntry&>(source);
        metadata.desc = source.desc;
        lineTypes.push_back(std::move(metadata));
    }
    dxfW->setCanonicalLineTypeMetadata(std::move(lineTypes));
    std::vector<DRW_RawDxfSection> projectedRawDxfSections;
    if (!appendAcdsDataSection(*cData, v, cData->rawDxfSections,
                               projectedRawDxfSections,
                               appendedAcdsDataSection, debug)) {
        reportPreflightFailure("ACDS DataStorage projection");
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    std::vector<std::uint32_t> referencedMaterials;
    if (cData->sourceFormat == dx_source_format::DXF) {
        std::string materialGraphFailure;
        std::map<std::uint32_t,UTF8STRING> materialNames;
        for(const auto& source:m_dxfMaterialWriteSources)materialNames.emplace(source.raw.handle,source.outputName);
        if (!configureDxfMaterialDictionary(
                *cData, v, materialDictionaries, materialRootEntries,
                m_dxfMaterialHandles, materialGraphFailure, &materialNames)) {
            reportPreflightFailure(
                "ACAD_MATERIAL graph closure: " + materialGraphFailure);
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    bool hasAc1021InlineSabSource = false;
    if (cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1021) {
        const auto inspectInlineSab = [&hasAc1021InlineSabSource](
                const dx_ifaceBlock* block) {
            if (block == nullptr)
                return;
            for (const DRW_Entity* entity : block->ent) {
                if (entity != nullptr && entity->eType == DRW::E3DSOLID
                    && !static_cast<const DRW_ModelerGeometry*>(entity)
                            ->m_dwgAcisPayload.empty()) {
                    hasAc1021InlineSabSource = true;
                    return;
                }
            }
        };
        inspectInlineSab(cData->mBlock);
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block != cData->mBlock)
                inspectInlineSab(block);
        }
    }
    if (!cData->dataStorageSections.empty() || hasAc1021InlineSabSource) {
        if (!prepareDxfExportAcdsClassOutput(
                v, debug, referencedMaterials, materialDictionaries, materialRootEntries,
                associativeClassFailureDetail, reportPreflightFailure)) return false;
    } else {
        std::vector<DRW_Class> classes = cData->dxfClasses;
        if (!cData->evaluationGraphs.empty()) {
            const auto isEvaluationGraphClass = [](const DRW_Class& cls) {
                return cls.recName == "EVALUATION_GRAPH"
                    || cls.recName == "EVALUATIONGRAPH"
                    || cls.recName == "ACDBEVALGRAPH"
                    || cls.recName == "ACAD_EVALUATION_GRAPH";
            };
            classes.erase(
                std::remove_if(classes.begin(), classes.end(),
                               isEvaluationGraphClass),
                classes.end());
            DRW_Class evaluationGraphClass;
            if (!dxfRW::dxfClassForRecordName(
                    "ACAD_EVALUATION_GRAPH", evaluationGraphClass)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            if (cData->evaluationGraphs.size()
                > static_cast<std::size_t>(
                    std::numeric_limits<int>::max())) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            evaluationGraphClass.instanceCount = static_cast<int>(
                cData->evaluationGraphs.size());
            classes.push_back(std::move(evaluationGraphClass));
        }
        if (!cData->dynamicBlockObjects.empty()) {
            std::map<std::string,
                     std::pair<DRW_Class, std::size_t>> instanceCounts;
            for (const DRW_DynamicBlockObject& object :
                 cData->dynamicBlockObjects) {
                DRW_Class dynamicClass;
                if (!dxfRW::dxfClassForRecordName(
                        object.m_recordName, dynamicClass)
                    || !sameAsciiName(dynamicClass.recName,
                                      object.m_recordName)) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                const std::string key = layoutSymbolKey(
                    dynamicClass.recName);
                auto instance = instanceCounts.emplace(
                    key, std::make_pair(dynamicClass, 0u));
                if (!instance.second
                    && (!sameAsciiName(instance.first->second.first.recName,
                                       dynamicClass.recName)
                        || !sameAsciiName(instance.first->second.first.className,
                                          dynamicClass.className)
                        || !sameAsciiName(instance.first->second.first.appName,
                                          dynamicClass.appName))) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                if (instance.first->second.second
                    == (std::numeric_limits<std::size_t>::max)()) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                ++instance.first->second.second;
            }
            const auto isDynamicBlockClass = [&instanceCounts](
                    const DRW_Class& cls) {
                return std::any_of(instanceCounts.begin(),
                    instanceCounts.end(), [&cls](const auto& instance) {
                        return sameAsciiName(
                                   cls.recName,
                                   instance.second.first.recName)
                            || sameAsciiName(
                                   cls.className,
                                   instance.second.first.className);
                    });
            };
            classes.erase(
                std::remove_if(classes.begin(), classes.end(),
                               isDynamicBlockClass),
                classes.end());
            for (const auto& instance : instanceCounts) {
                if (instance.second.second > static_cast<std::size_t>(
                        std::numeric_limits<int>::max())) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                DRW_Class dynamicClass = instance.second.first;
                dynamicClass.instanceCount = static_cast<int>(
                    instance.second.second);
                dynamicClass.wasaProxyFlag = 0;
                classes.push_back(std::move(dynamicClass));
            }
        }
        if (!m_extensionBlockRepresentationDataHandles.empty()) {
            if (m_extensionBlockRepresentationDataHandles.size()
                > static_cast<std::size_t>(
                    std::numeric_limits<int>::max())) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            classes.erase(
                std::remove_if(classes.begin(), classes.end(),
                    [](const DRW_Class& cls) {
                        return sameAsciiName(
                                   cls.recName,
                                   "ACDB_BLOCKREPRESENTATION_DATA")
                            || sameAsciiName(
                                   cls.className,
                                   "AcDbBlockRepresentationData");
                    }),
                classes.end());
            DRW_Class blockRepresentationClass;
            if (!dxfRW::dxfClassForRecordName(
                    "ACDB_BLOCKREPRESENTATION_DATA",
                    blockRepresentationClass)) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }
            blockRepresentationClass.instanceCount = static_cast<int>(
                m_extensionBlockRepresentationDataHandles.size());
            blockRepresentationClass.wasaProxyFlag = 0;
            classes.push_back(std::move(blockRepresentationClass));
        }
        const auto rejectClassRegistration = [this, &reportPreflightFailure](
                const std::string& reason) {
            reportPreflightFailure(reason);
            delete dxfW;
            dxfW = nullptr;
            return false;
        };
        if (!registerDxfMeshClass(v, classes))
            return rejectClassRegistration("AcDbSubDMesh CLASS metadata");
        if (!registerDxfMLeaderStyleClass(classes))
            return rejectClassRegistration("AcDbMLeaderStyle CLASS metadata");
        if (!registerDxfNamedResourceClasses(classes))
            return rejectClassRegistration("named-resource CLASS metadata");
        if (!registerDxfDictionaryDefaultClasses(classes))
            return rejectClassRegistration(
                "dictionary-default CLASS metadata");
        if (!registerDxfSunClass(classes))
            return rejectClassRegistration("SUN CLASS metadata");
        if (!registerDxfAssociativeClasses(classes, associativeClassFailureDetail)) {
            std::string reason = "associative CLASS metadata";
            if (!associativeClassFailureDetail.empty()) {
                reason += ": ";
                reason += associativeClassFailureDetail;
            }
            return rejectClassRegistration(reason);
        }
        if (!registerDxfProxyEntityClasses(v, classes))
            return rejectClassRegistration(
                "ACAD_PROXY_ENTITY source class ordinals or instances");
        if (!registerDxfLayoutClass(v, classes))
            return rejectClassRegistration("LAYOUT CLASS metadata");
        if (!appendLegacyEmptyClasses(classes))
            return rejectClassRegistration("legacy empty CLASS source metadata");
        if (!m_dwgIdBufferState.outputs.empty()) classes.push_back(m_dwgIdBufferState.outputClass);
        dxfW->setDxfClasses(std::move(classes));
    }
    if (appendedAcdsDataSection)
        dxfW->setRawDxfSections(std::move(projectedRawDxfSections));
    if (debug) {
        dxfW->setDebug(DRW::DebugLevel::Debug);
    }
    return true;
}

bool dx_iface::prepareDxfExportRootDictionaryOutput(
        DRW::Version v, bool debug, bool requireResolvedOwners,
        dx_iface::DxfExportPreflightState& preflightState,
        const DRW_Dictionary* sourceImageDictionary,
        std::vector<std::pair<std::string, std::uint32_t>>& backgroundRootEntries,
        std::vector<DRW_Dictionary>& materialDictionaries,
        std::vector<std::pair<std::string, std::string>>& materialRootEntries) {
    std::vector<std::pair<std::string, std::string>> rootEntries =
        std::move(materialRootEntries);
    std::set<std::uint32_t> underlayDictionaryHandles;
    if (!UnderlayOutputPlan::prepareGraph(*cData, *dxfW,
            m_underlayDefinitionKeysToWrite, underlayDictionaryHandles)) {
        if (debug || requireResolvedOwners)
            std::cerr << "DXF export rejected incomplete UNDERLAY definition graph\n";
        delete dxfW;
        dxfW = nullptr;
        return false;
    }
    for (auto& entry : rootEntries) {
        if (layoutSymbolKey(entry.first) != "ACAD_MATERIAL")
            continue;
        if (entry.second.empty() || entry.second.size() > 8u) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint64_t sourceHandle = 0;
        const auto parsed = std::from_chars(
            entry.second.data(), entry.second.data() + entry.second.size(),
            sourceHandle, 16);
        if (parsed.ec != std::errc{}
            || parsed.ptr != entry.second.data() + entry.second.size()
            || sourceHandle == 0
            || sourceHandle > std::numeric_limits<std::uint32_t>::max()) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle = static_cast<std::uint32_t>(sourceHandle);
        emittedHandle = dxfW->remapHandle(emittedHandle);
        entry.second = dxfW->toHexStrHandle(emittedHandle);
    }
    std::unordered_set<std::string> rootEntryNames;
    for (const auto& entry : rootEntries) {
        if (!rootEntryNames.insert(layoutSymbolKey(entry.first)).second) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
    }
    const bool hasBackgroundRootEntries = !backgroundRootEntries.empty();
    for (const auto& entry : backgroundRootEntries) {
        const std::string key = layoutSymbolKey(entry.first);
        if (!rootEntryNames.insert(key).second) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle = entry.second;
        emittedHandle = dxfW->remapHandle(emittedHandle);
        rootEntries.emplace_back(
            entry.first, dxfW->toHexStrHandle(emittedHandle));
    }
    std::vector<std::pair<std::string, std::uint32_t>>().swap(
        backgroundRootEntries);
    const bool fieldListEmissionReady = !cData->fieldLists.empty()
        && hasTableContentFieldOutputProfile(*cData, v);
    if (preflightState.hasFieldCarriers && !fieldListEmissionReady
        && (debug || requireResolvedOwners))
        std::cerr << "DXF export FIELDLIST profile is not closed for output\n";
    if (cData->hasNamedObjectDictionary) {
        for (const DRW_Dictionary::Entry& sourceEntry :
             cData->namedObjectDictionary.m_entries) {
            const std::string key = layoutSymbolKey(sourceEntry.m_name);
            if (hasBackgroundRootEntries
                && key == "ACAD_BACKGROUND")
                continue;
            if (cData->sourceFormat == dx_source_format::DWG
                && ((key == "ACAD_RENDER_GLOBAL" && sourceEntry.m_handle == 0x237u)
                    || (key == "ACAD_RENDER_ACTIVE_SETTINGS" && sourceEntry.m_handle == 0x1CCu))
                && std::find(m_extensionRenderSettingsHandles.begin(), m_extensionRenderSettingsHandles.end(),
                             sourceEntry.m_handle) != m_extensionRenderSettingsHandles.end()) {
                const auto emitted = dxfW->remapHandle(sourceEntry.m_handle);
                if (emitted == 0u || emitted == DRW::NoHandle || !rootEntryNames.insert(key).second) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                rootEntries.emplace_back(sourceEntry.m_name, dxfW->toHexStrHandle(emitted));
                continue;
            }
            if (key == "ACAD_LAYOUT" || key == "ACAD_GROUP"
                || (key == "ACAD_IMAGE_DICT" && sourceImageDictionary))
                continue;

            if (key == "ACAD_MATERIAL"
                && rootEntryNames.count(key) != 0) {
                const auto material = std::find_if(
                    materialDictionaries.begin(), materialDictionaries.end(),
                    [&sourceEntry](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == sourceEntry.m_handle;
                    });
                if (material == materialDictionaries.end()) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                continue;
            }

            if (key.empty() || !rootEntryNames.insert(key).second
                || cData->namedObjectDictionary.handle == 0
                || cData->namedObjectDictionary.handle == DRW::NoHandle
                || sourceEntry.m_handle == 0
                || sourceEntry.m_handle == DRW::NoHandle) {
                delete dxfW;
                dxfW = nullptr;
                return false;
            }

            const DRW_Dictionary* targetDictionary = nullptr;
            const DRW_DictionaryWithDefault* targetDictionaryWithDefault = nullptr;
            const DRW_XRecord* targetXRecord = nullptr;
            const DRW_DictionaryVar* targetDictionaryVar = nullptr;
            const DRW_Scale* targetScale = nullptr;
            const DRW_MLeaderStyle* targetMLeaderStyle = nullptr;
            const DRW_FieldList* targetFieldList = nullptr;
            const DRW_RasterVariables* targetRasterVariables = nullptr;
            const DRW_WipeoutVariables* targetWipeoutVariables = nullptr;
            std::size_t targetMatches = 0;
            for (const DRW_Dictionary& dictionary : cData->dictionaries) {
                if (dictionary.handle == sourceEntry.m_handle) {
                    targetDictionary = &dictionary;
                    ++targetMatches;
                }
            }
            for (const DRW_DictionaryWithDefault& dictionary :
                 cData->dictionaryWithDefaults) {
                if (dictionary.handle == sourceEntry.m_handle) {
                    targetDictionaryWithDefault = &dictionary;
                    ++targetMatches;
                }
            }
            for (const DRW_XRecord& record : cData->xRecords) {
                if (record.handle == sourceEntry.m_handle) {
                    targetXRecord = &record;
                    ++targetMatches;
                }
            }
            for (const DRW_DictionaryVar& value : cData->dictionaryVars) {
                if (value.handle == sourceEntry.m_handle) {
                    targetDictionaryVar = &value;
                    ++targetMatches;
                }
            }
            for (const DRW_Scale& value : cData->scales) {
                if (value.handle == sourceEntry.m_handle) {
                    targetScale = &value;
                    ++targetMatches;
                }
            }
            for (const DRW_MLeaderStyle& value : cData->mLeaderStyles) {
                if (value.handle == sourceEntry.m_handle) {
                    targetMLeaderStyle = &value;
                    ++targetMatches;
                }
            }
            for (const DRW_FieldList& value : cData->fieldLists) {
                if (value.handle == sourceEntry.m_handle) {
                    targetFieldList = &value;
                    ++targetMatches;
                }
            }
            if (cData->sourceFormat == dx_source_format::DWG) {
                const auto firstRasterVariables =
                    cData->dwgRasterVariables.lower_bound(
                        {cData->importGeneration, 0u});
                for (auto current = firstRasterVariables;
                     current != cData->dwgRasterVariables.end()
                         && current->first.first == cData->importGeneration;
                     ++current) {
                    if (current->second.handle != sourceEntry.m_handle)
                        continue;
                    targetRasterVariables = &current->second;
                    ++targetMatches;
                }
                const auto firstWipeoutVariables =
                    cData->dwgWipeoutVariables.lower_bound({cData->importGeneration, 0u});
                for (auto current = firstWipeoutVariables;
                     current != cData->dwgWipeoutVariables.end()
                         && current->first.first == cData->importGeneration; ++current) {
                    if (current->second.handle != sourceEntry.m_handle) continue;
                    targetWipeoutVariables = &current->second;
                    ++targetMatches;
                }
            } else if (cData->sourceFormat == dx_source_format::DXF) {
                const auto firstRasterVariables =
                    cData->dxfRasterVariables.lower_bound(
                        {cData->importGeneration, 0u});
                for (auto current = firstRasterVariables;
                     current != cData->dxfRasterVariables.end()
                         && current->first.first == cData->importGeneration;
                     ++current) {
                    if (current->second.handle != sourceEntry.m_handle)
                        continue;
                    targetRasterVariables = &current->second;
                    ++targetMatches;
                }
            }
            const bool dictionaryQueued = std::find(
                m_extensionDictionaryHandles.begin(),
                m_extensionDictionaryHandles.end(), sourceEntry.m_handle)
                    != m_extensionDictionaryHandles.end();
            const bool pointCloudDictionaryQueued =
                m_pointCloudExDictionaryHandle != 0u
                && sourceEntry.m_handle
                    == m_pointCloudExDictionaryHandle
                && layoutSymbolKey(sourceEntry.m_name)
                    == "ACAD_POINTCLOUD_EX_DICT";
            const bool classicPointCloudDictionaryQueued =
                m_pointCloudClassicDictionaryHandle != 0u
                && sourceEntry.m_handle
                    == m_pointCloudClassicDictionaryHandle
                && layoutSymbolKey(sourceEntry.m_name)
                    == layoutSymbolKey(m_pointCloudClassicRootKey);
            const bool underlayDictionaryQueued =
                underlayDictionaryHandles.count(sourceEntry.m_handle) != 0u;
            const bool xRecordQueued = std::find(
                m_extensionXRecordHandles.begin(),
                m_extensionXRecordHandles.end(), sourceEntry.m_handle)
                    != m_extensionXRecordHandles.end();
            const bool dictionaryVarQueued = std::find(
                m_extensionDictionaryVarHandles.begin(),
                m_extensionDictionaryVarHandles.end(), sourceEntry.m_handle)
                    != m_extensionDictionaryVarHandles.end();
            const bool rasterVariablesQueued = std::find(
                m_extensionRasterVariablesHandles.begin(),
                m_extensionRasterVariablesHandles.end(),
                sourceEntry.m_handle)
                    != m_extensionRasterVariablesHandles.end();
            const bool wipeoutVariablesQueued = std::find(
                m_extensionWipeoutVariablesHandles.begin(),
                m_extensionWipeoutVariablesHandles.end(), sourceEntry.m_handle)
                    != m_extensionWipeoutVariablesHandles.end();
            const bool scaleQueued = std::find(
                m_extensionScaleHandles.begin(),
                m_extensionScaleHandles.end(), sourceEntry.m_handle)
                    != m_extensionScaleHandles.end();
            const bool mLeaderStyleQueued = std::find(
                m_extensionMLeaderStyleHandles.begin(),
                m_extensionMLeaderStyleHandles.end(), sourceEntry.m_handle)
                    != m_extensionMLeaderStyleHandles.end();
            const bool dictionaryWithDefaultQueued = std::find(
                m_extensionDictionaryWithDefaultHandles.begin(),
                m_extensionDictionaryWithDefaultHandles.end(),
                sourceEntry.m_handle)
                    != m_extensionDictionaryWithDefaultHandles.end();
            const bool closedDictionary = targetDictionary != nullptr
                && targetDictionary->parentHandle
                    == cData->namedObjectDictionary.handle
                && (dictionaryQueued || underlayDictionaryQueued
                    || pointCloudDictionaryQueued
                    || classicPointCloudDictionaryQueued
                    || (!requireResolvedOwners
                        && targetDictionary->m_entries.empty()));
            const bool closedDictionaryWithDefault =
                targetDictionaryWithDefault != nullptr
                && targetDictionaryWithDefault->parentHandle
                    == cData->namedObjectDictionary.handle
                && dictionaryWithDefaultQueued;
            const bool closedXRecord = targetXRecord != nullptr
                && targetXRecord->parentHandle
                    == cData->namedObjectDictionary.handle
                && xRecordQueued;
            const bool closedDictionaryVar = targetDictionaryVar != nullptr
                && targetDictionaryVar->parentHandle
                    == cData->namedObjectDictionary.handle
                && dictionaryVarQueued;
            const bool closedScale = targetScale != nullptr
                && targetScale->parentHandle
                    == cData->namedObjectDictionary.handle
                && scaleQueued;
            const bool closedMLeaderStyle = targetMLeaderStyle != nullptr
                && targetMLeaderStyle->parentHandle
                    == cData->namedObjectDictionary.handle
                && mLeaderStyleQueued;
            const bool closedFieldList = targetFieldList != nullptr
                && targetFieldList->parentHandle
                    == cData->namedObjectDictionary.handle
                && fieldListEmissionReady;
            const bool closedRasterVariables =
                targetRasterVariables != nullptr
                && key == "ACAD_IMAGE_VARS"
                && targetRasterVariables->parentHandle
                    == cData->namedObjectDictionary.handle
                && ((cData->sourceFormat == dx_source_format::DWG
                        && (cData->sourceVersion == DRW::AC1018
                            || cData->sourceVersion == DRW::AC1021
                            || cData->sourceVersion == DRW::AC1024
                            || cData->sourceVersion == DRW::AC1027
                            || cData->sourceVersion == DRW::AC1032)
                        && rasterVariablesQueued)
                    || (cData->sourceFormat == dx_source_format::DXF
                        && rasterVariablesQueued));
            const bool closedWipeoutVariables =
                targetWipeoutVariables != nullptr
                && cData->sourceFormat == dx_source_format::DWG
                && (cData->sourceVersion == DRW::AC1018
                    || cData->sourceVersion == DRW::AC1021
                    || cData->sourceVersion == DRW::AC1024
                    || cData->sourceVersion == DRW::AC1027
                    || cData->sourceVersion == DRW::AC1032)
                && key == "ACAD_WIPEOUT_VARS"
                && targetWipeoutVariables->parentHandle == cData->namedObjectDictionary.handle
                && wipeoutVariablesQueued;
            if (targetMatches != 1u
                || (!closedDictionary && !closedDictionaryWithDefault
                    && !closedXRecord
                    && !closedDictionaryVar && !closedScale
                    && !closedMLeaderStyle && !closedFieldList
                    && !closedRasterVariables && !closedWipeoutVariables)) {
                if (requireResolvedOwners) {
                    delete dxfW;
                    dxfW = nullptr;
                    return false;
                }
                continue;
            }

            if (closedDictionary && !dictionaryQueued) {
                const bool alreadyQueued = std::any_of(
                    materialDictionaries.begin(), materialDictionaries.end(),
                    [sourceEntry](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == sourceEntry.m_handle;
                    });
                if (!alreadyQueued)
                    materialDictionaries.push_back(*targetDictionary);
            }

            std::uint32_t emittedHandle = sourceEntry.m_handle;
            emittedHandle = dxfW->remapHandle(emittedHandle);
            rootEntries.emplace_back(
                sourceEntry.m_name, dxfW->toHexStrHandle(emittedHandle));
        }
    }
    if (cData->sourceFormat == dx_source_format::Unknown
        && !cData->fieldLists.empty()) {
        if (!hasTableContentFieldOutputProfile(*cData, v)) {
            if (debug || requireResolvedOwners)
                std::cerr << "DXF export rejected generated FIELDLIST profile\n";
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        if (!rootEntryNames.insert(layoutSymbolKey("ACAD_FIELDLIST")).second) {
            if (debug || requireResolvedOwners)
                std::cerr << "DXF export rejected duplicate ACAD_FIELDLIST root\n";
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle =
            dxfW->remapHandle(cData->fieldLists.front().handle);
        if (emittedHandle == 0u || emittedHandle == DRW::NoHandle) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        rootEntries.emplace_back("ACAD_FIELDLIST",
                                 dxfW->toHexStrHandle(emittedHandle));
    }
    std::unordered_set<std::string>().swap(rootEntryNames);
    if (cData->hasNamedObjectDictionary && !cData->layouts.empty()) {
        const auto layoutEntry = std::find_if(
            cData->namedObjectDictionary.m_entries.begin(),
            cData->namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return layoutSymbolKey(entry.m_name) == "ACAD_LAYOUT";
            });
        if (layoutEntry == cData->namedObjectDictionary.m_entries.end()) {
            delete dxfW;
            dxfW = nullptr;
            return false;
        }
        std::uint32_t emittedHandle = layoutEntry->m_handle;
        emittedHandle = dxfW->remapHandle(emittedHandle);
        rootEntries.emplace_back("ACAD_LAYOUT",
                                 dxfW->toHexStrHandle(emittedHandle));
    }
    dxfW->setNamedDictObjects(std::move(materialDictionaries));
    dxfW->setRootDictEntries(std::move(rootEntries));
    return true;
}


bool dx_iface::hasQualifiedAc1024AerialTileFrames(
        const dx_data& data) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || aerialMaterialAppIdClassAttempt() == 0u)
        return false;
    try {
        for (std::size_t profileIndex = 0u;
             profileIndex < dx_ac1024_aerial_tile_wire::materials.size();
             ++profileIndex) {
            const auto& profile =
                dx_ac1024_aerial_tile_wire::materials[profileIndex];
            if (!hasQualifiedAc1024AerialOtherMaterialEed(
                    data, profile.materialHandle))
                return false;
            const auto* material = uniqueDwgSourceRecord(
                data.materials, profile.materialHandle);
            const auto* extension = uniqueDwgSourceRecord(
                data.dictionaries, profile.extensionHandle);
            if (material == nullptr || extension == nullptr
                || material->parentHandle != 0x72u
                || material->xDictHandle != profile.extensionHandle
                || extension->parentHandle != profile.materialHandle
                || !data.hasCompleteDwgDictionaryEntry(
                    0x72u, material->m_name.c_str(),
                    profile.materialHandle))
                return false;
            const auto* extensionFrame = boundAc1024DwgStandardObject(
                data, *extension, dwgObjType::DICTIONARY);
            if (extensionFrame == nullptr
                || !dx_ac1024_aerial_tile_wire::observeExtensionDictionary(
                    *extensionFrame, *extension, profile))
                return false;
            for (std::size_t keyIndex = 0u;
                 keyIndex < profile.tileHandles.size(); ++keyIndex) {
                const auto handle = profile.tileHandles[keyIndex];
                const auto* record = uniqueDwgSourceRecord(data.xRecords,
                                                           handle);
                if (record == nullptr
                    || !data.hasCompleteDwgDictionaryEntry(
                        profile.extensionHandle,
                        dx_ac1024_aerial_tile_wire::keys[keyIndex], handle))
                    return false;
                const auto* frame = boundAc1024DwgStandardObject(
                    data, *record, dwgObjType::XRECORD);
                dx_ac1024_aerial_tile_wire::TileProfile tile{
                    profileIndex, keyIndex, profile.materialHandle,
                    profile.extensionHandle, handle};
                if (frame == nullptr
                    || !dx_ac1024_aerial_tile_wire::observeRecord(
                        *frame, *record, tile))
                    return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024AerialFbxAssetFrames(
        const dx_data& data) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || !hasQualifiedAc1024AerialTileFrames(data))
        return false;
    try {
        for (const auto& profile : dx_ac1024_aerial_fbxasset_wire::profiles) {
            const auto* material = uniqueDwgSourceRecord(
                data.materials, profile.materialHandle);
            const auto* extension = uniqueDwgSourceRecord(
                data.dictionaries, profile.extensionHandle);
            const auto* record = uniqueDwgSourceRecord(
                data.xRecords, profile.recordHandle);
            if (material == nullptr || extension == nullptr || record == nullptr
                || material->parentHandle != 0x72u
                || material->xDictHandle != profile.extensionHandle
                || extension->parentHandle != profile.materialHandle
                || record->parentHandle != profile.extensionHandle
                || !data.hasCompleteDwgDictionaryEntry(
                    profile.extensionHandle, "FBXASSET",
                    profile.recordHandle))
                return false;
            const auto named = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [](const DRW_Dictionary::Entry& row) {
                    return row.m_name == "FBXASSET";
                });
            const auto targeted = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [&profile](
                        const DRW_Dictionary::Entry& row) {
                    return row.m_handle == profile.recordHandle;
                });
            if (named != 1u || targeted != 1u)
                return false;
            const auto* frame = boundAc1024DwgStandardObject(
                data, *record, dwgObjType::XRECORD);
            if (frame == nullptr
                || !dx_ac1024_aerial_fbxasset_wire::observeRecord(
                    *frame, *record, profile))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024AerialAdvMaterial(
        const dx_data& data,
        const dx_ac1024_aerial_advmaterial_wire::Profile& profile) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || !hasQualifiedAc1024AerialTileFrames(data))
        return false;
    try {
        const auto* material = uniqueDwgSourceRecord(
            data.materials, profile.materialHandle);
        const auto* extension = uniqueDwgSourceRecord(
            data.dictionaries, profile.extensionHandle);
        const auto* record = uniqueDwgSourceRecord(
            data.xRecords, profile.recordHandle);
        if (material == nullptr || extension == nullptr || record == nullptr
            || material->parentHandle != 0x72u
            || material->xDictHandle != profile.extensionHandle
            || extension->parentHandle != profile.materialHandle
            || record->parentHandle != profile.extensionHandle
            || !data.hasCompleteDwgDictionaryEntry(
                profile.extensionHandle, "ADVMATERIAL",
                profile.recordHandle))
            return false;
        const auto named = std::count_if(extension->m_entries.begin(),
            extension->m_entries.end(), [](const DRW_Dictionary::Entry& row) {
                return row.m_name == "ADVMATERIAL";
            });
        const auto targeted = std::count_if(extension->m_entries.begin(),
            extension->m_entries.end(), [&profile](
                    const DRW_Dictionary::Entry& row) {
                return row.m_handle == profile.recordHandle;
            });
        if (named != 1u || targeted != 1u)
            return false;
        const auto* frame = boundAc1024DwgStandardObject(
            data, *record, dwgObjType::XRECORD);
        return frame != nullptr
            && dx_ac1024_aerial_advmaterial_wire::observe(
                *frame, *record, profile);
    } catch (...) {
        return false;
    }
}

bool dx_iface::hasQualifiedAc1024AerialDiffuseBump(
        const dx_data& data) const noexcept {
    if (&data != cData || typeid(*this) != typeid(dx_iface)
        || data.sourceFormat != dx_source_format::DWG
        || data.sourceVersion != DRW::AC1024 || data.importGeneration == 0u
        || !hasQualifiedAc1024AerialOtherMaterialEed(data, 0x2EAu)
        || !hasQualifiedAc1024AerialTileFrames(data))
        return false;
    try {
        const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
        const auto* material = uniqueDwgSourceRecord(data.materials, 0x2EAu);
        const auto* extension = uniqueDwgSourceRecord(data.dictionaries, 0x2EBu);
        if (root == nullptr || material == nullptr || extension == nullptr
            || root->parentHandle != 0xCu
            || material->parentHandle != root->handle
            || material->xDictHandle != extension->handle
            || extension->parentHandle != material->handle
            || extension->m_entries.size() != 10u
            || !data.hasCompleteDwgDictionaryEntry(
                root->handle, material->m_name.c_str(), material->handle))
            return false;
        for (const auto& profile :
             dx_ac1024_aerial_material_wide_wire::profiles) {
            const auto* record = uniqueDwgSourceRecord(
                data.xRecords, profile.recordHandle);
            if (record == nullptr || record->parentHandle != extension->handle
                || !data.hasCompleteDwgDictionaryEntry(
                    extension->handle, profile.dictionaryKey,
                    profile.recordHandle))
                return false;
            const auto named = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [&profile](const auto& entry) {
                    return entry.m_name == profile.dictionaryKey;
                });
            const auto targeted = std::count_if(extension->m_entries.begin(),
                extension->m_entries.end(), [&profile](const auto& entry) {
                    return entry.m_handle == profile.recordHandle;
                });
            const auto* raw = boundAc1024DwgStandardObject(
                data, *record, dwgObjType::XRECORD);
            if (named != 1u || targeted != 1u || raw == nullptr
                || !dx_ac1024_aerial_material_wide_wire::observe(
                    *raw, *record, profile))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_iface::requiresAc1024AerialGlobalMaterialEedOutput() const noexcept {
    return cData != nullptr && cData->sourceFormat == dx_source_format::DWG
        && cData->sourceVersion == DRW::AC1024
        && std::find(m_extensionMaterialHandles.begin(),
                     m_extensionMaterialHandles.end(), 0x98u)
            != m_extensionMaterialHandles.end();
}

bool dx_iface::inspectAc1024AerialGlobalMaterialEedTables(
        const dxfRW::DxfTablesWriteView& view) noexcept {
    if (!requiresAc1024AerialGlobalMaterialEedOutput())
        return true;
    if (m_dwgAerialGlobalMaterialEedTablesInspected || dxfW == nullptr
        || view.version != DRW::AC1024
        || std::count(m_extensionMaterialHandles.begin(),
                      m_extensionMaterialHandles.end(), 0x98u) != 1
        || !(hasQualifiedAc1024AerialGlobalMaterialEed(*cData)
             || hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true)))
        return false;
    const std::uint32_t expectedHandle = dxfW->remapHandle(0x12u);
    if (expectedHandle == 0u || expectedHandle == DRW::NoHandle)
        return false;
    try {
        std::size_t acadRows = 0u;
        bool rowMatches = false;
        const bool inspected = dx_symbol_output::inspect(view,
            [&](const dx_symbol_output::NameRecord& row) {
                if (row.type != dx_symbol_output::Kind::AppId)
                    return true;
                if (!asciiIdentifierEquals(row.name, "ACAD"))
                    return true;
                ++acadRows;
                rowMatches = row.qualified && row.handle == expectedHandle
                    && row.owner == row.tableHandle;
                return rowMatches;
            });
        m_dwgAerialGlobalMaterialEedTablesInspected = inspected
            && acadRows == 1u && rowMatches;
        return m_dwgAerialGlobalMaterialEedTablesInspected;
    } catch (...) {
        return false;
    }
}

bool dx_iface::finalizeAc1024AerialGlobalMaterialEedOutput() const noexcept {
    if (!requiresAc1024AerialGlobalMaterialEedOutput())
        return true;
    if (dxfW == nullptr || dxfW->getVersion() != DRW::AC1024
        || !m_dwgAerialGlobalMaterialEedTablesInspected
        || !m_dwgAerialGlobalMaterialEedObjectsInspected
        || !(hasQualifiedAc1024AerialGlobalMaterialEed(*cData)
             || hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true)))
        return false;
    try {
        const auto appId = dxfW->remapHandle(0x12u);
        const auto material = dxfW->remapHandle(0x98u);
        const auto root = dxfW->remapHandle(0x72u);
        const auto nod = dxfW->remapHandle(0xCu);
        if (hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true)) {
            const auto extension = dxfW->remapHandle(0x110u);
            if (!appId || appId == DRW::NoHandle
                || dxfW->dxfWriteEmittedSourceTableHandle(0x12u) != appId
                || !dxfW->dxfWriteSourceObjectHasIdentity(0x72u, root, "DICTIONARY", "OBJECTS", nod)
                || !dxfW->dxfWriteSourceObjectHasIdentity(0x110u, extension, "DICTIONARY", "OBJECTS", material))
                return false;
            for (const auto source : {0x96u, 0x97u, 0x98u}) {
                const auto emitted = dxfW->remapHandle(source);
                if (!dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, "MATERIAL", "OBJECTS", root)) return false;
            }
            for (const auto source : dx_ac1024_mechanical_tile_wire::handles) {
                const auto emitted = dxfW->remapHandle(source);
                if (!dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, "XRECORD", "OBJECTS", extension)) return false;
            }
            return true;
        }
        const auto extension = dxfW->remapHandle(0x290u);
        const auto xrecord = dxfW->remapHandle(0x291u);
        return appId != 0u && appId != DRW::NoHandle
            && dxfW->dxfWriteEmittedSourceTableHandle(0x12u) == appId
            && material != 0u && material != DRW::NoHandle
            && root != 0u && root != DRW::NoHandle
            && nod != 0u && nod != DRW::NoHandle
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x72u, root, "DICTIONARY", "OBJECTS", nod)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x98u, material, "MATERIAL", "OBJECTS", root)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x290u, extension, "DICTIONARY", "OBJECTS", material)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                0x291u, xrecord, "XRECORD", "OBJECTS", extension);
    } catch (...) {
        return false;
    }
}

void dx_iface::retainAerialDwgByBlockMaterialPublication(const DRW_DwgFramePublication& event) noexcept {
    if (event.m_version != DRW::AC1024 || (event.m_handle != 0x97u && event.m_handle != 0x96u)
        || (event.m_recordName != "MATERIAL" && event.m_className != "AcDbMaterial")
        || typeid(*this) != typeid(dx_iface) || cData == nullptr || m_classEvidenceReadData != cData
        || m_classEvidenceReadAttempt == 0u || cData->m_classEvidenceOwner != this
        || cData->m_classEvidenceAttempt != m_classEvidenceReadAttempt
        || cData->m_classEvidenceGeneration != cData->importGeneration)
        return;
    auto& receipt = (event.m_handle == 0x96u ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial).frame;
    const bool first = receipt.generation == 0u;
    receipt.generation = cData->importGeneration;
    receipt.attempt = 0u;
    if (!first || event.m_recordName != "MATERIAL" || event.m_className != "AcDbMaterial"
        || !event.m_controlHandles.empty())
        return;
    try {
        receipt.publication = event;
        receipt.attempt = m_classEvidenceReadAttempt;
    } catch (...) { receipt.attempt = 0u; }
}

bool dx_iface::requiresAc1024AerialDwgByBlockMaterialProof(const dx_data& data, std::uint32_t materialHandle) const noexcept {
    if (materialHandle != 0x97u && materialHandle != 0x96u) return false;
    const bool byLayer = materialHandle == 0x96u;
    const auto& proof = byLayer ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
    if (data.sourceFormat != dx_source_format::DWG || data.sourceVersion != DRW::AC1024)
        return false;
    if (proof.owner == &data)
        return true;
    if (!data.hasNamedObjectDictionary || data.namedObjectDictionary.handle != 0xCu
        || std::none_of(data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(), [](const auto& entry) {
                return entry.m_name == "ACAD_MATERIAL" && entry.m_handle == 0x72u;
            }))
        return false;
    const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
    const auto* material = uniqueDwgSourceRecord(data.materials, materialHandle);
    return root && root->m_entries.size() == 9u && material && material->m_name == (byLayer ? "ByLayer" : "ByBlock")
        && material->parentHandle == 0x72u && material->xDictHandle == (byLayer ? 0x297u : 0x295u);
}

std::array<const DRW_UnsupportedObject*, 4> dx_iface::boundAerialDwgByBlockMaterialFrames(
        const dx_data& data, const DRW_Material& material, DRW_Class* outputClass) const {
    const bool byLayer = material.handle == 0x96u;
    if (!byLayer && material.handle != 0x97u) return {};
    const auto extensionHandle = byLayer ? 0x297u : 0x295u;
    const auto recordHandle = byLayer ? 0x298u : 0x296u;
    const auto& proof = byLayer ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
    const auto* root = uniqueDwgSourceRecord(data.dictionaries, 0x72u);
    const auto* extension = uniqueDwgSourceRecord(data.dictionaries, extensionHandle);
    const auto* record = uniqueDwgSourceRecord(data.xRecords, recordHandle);
    if (!root || !extension || !record
        || !hasAc1024DwgRootMember(data, "ACAD_MATERIAL", 0x72u)
        || !data.hasCompleteDwgDictionaryEntry(0x72u, byLayer ? "ByLayer" : "ByBlock", material.handle)
        || !data.hasCompleteDwgDictionaryEntry(extensionHandle, "FBXASSET", record->handle))
        return {};
    DRW_Class row;
    std::array<const DRW_UnsupportedObject*, 4> frames{{
        boundAc1024DwgStandardObject(data, *root, dwgObjType::DICTIONARY),
        boundAc1024DwgClassObject(data, material.handle, proof.frame, &row),
        boundAc1024DwgStandardObject(data, *extension, dwgObjType::DICTIONARY),
        boundAc1024DwgStandardObject(data, *record, dwgObjType::XRECORD)
    }};
    if (std::any_of(frames.begin(), frames.end(), [](const auto* frame) { return frame == nullptr; }))
        return {};
    const auto& source = proof.frame.publication;
    for (const auto handle : {0x72u, extensionHandle, recordHandle}) {
        const auto& event = data.m_standardDwgObjectFrames.at({data.importGeneration, handle}).publication;
        if (event.m_sourceMapOrdinal == source.m_sourceMapOrdinal
            || (event.m_sourceOffsetSpace == source.m_sourceOffsetSpace
                && event.m_sourceOffset == source.m_sourceOffset))
            return {};
    }
    if (outputClass) {
        row.instanceCount = 1;
        *outputClass = std::move(row);
    }
    return frames;
}

void dx_iface::finishAerialDwgByBlockMaterialSource() noexcept {
    if (cData == nullptr || typeid(*this) != typeid(dx_iface)) return;
    for (const auto handle : {0x97u, 0x96u}) {
        if (!requiresAc1024AerialDwgByBlockMaterialProof(*cData, handle)) continue;
        const bool byLayer = handle == 0x96u;
        const auto extensionHandle = byLayer ? 0x297u : 0x295u;
        const auto recordHandle = byLayer ? 0x298u : 0x296u;
        auto& proof = byLayer ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
        proof.owner = cData;
        try {
            const auto* material = uniqueDwgSourceRecord(cData->materials, handle);
            if (!material) continue;
            const auto frames = boundAerialDwgByBlockMaterialFrames(*cData, *material, nullptr);
            if (!frames.front()
                || !dx_ac1024_byblock_material_wire::observeDictionary(*frames[0], *uniqueDwgSourceRecord(cData->dictionaries, 0x72u))
                || !dx_ac1024_byblock_material_wire::observeMaterial(*frames[1], *material)
                || !dx_ac1024_byblock_material_wire::observeDictionary(*frames[2], *uniqueDwgSourceRecord(cData->dictionaries, extensionHandle))
                || !dx_ac1024_byblock_material_wire::observeXRecord(*frames[3], *uniqueDwgSourceRecord(cData->xRecords, recordHandle))) continue;
            proof.material = *material;
            for (std::size_t index = 0u; index < frames.size(); ++index) proof.bodies[index] = frames[index]->m_rawBytes;
        } catch (...) { proof.material.reset(); }
    }
}

bool dx_iface::hasQualifiedAc1024AerialDwgByBlockMaterial(const dx_data& data,
                                                          DRW_Class* outputClass, std::uint32_t materialHandle) const noexcept {
    if (materialHandle != 0x97u && materialHandle != 0x96u) return false;
    const auto& proof = materialHandle == 0x96u ? m_dwgAerialByLayerMaterial : m_dwgAerialByBlockMaterial;
    if (proof.owner != &data || !proof.material)
        return false;
    try {
        const auto* material = uniqueDwgSourceRecord(data.materials, materialHandle);
        if (!material || !standardDwgCommonEqual(*proof.material, *material, DRW::AC1024)
            || !dxfMaterial::sameState(*proof.material, *material))
            return false;
        DRW_Class row;
        const auto frames = boundAerialDwgByBlockMaterialFrames(data, *material, outputClass ? &row : nullptr);
        if (!frames.front())
            return false;
        for (std::size_t index = 0u; index < frames.size(); ++index) {
            if (proof.bodies[index].empty() || proof.bodies[index] != frames[index]->m_rawBytes)
                return false;
        }
        if (outputClass)
            *outputClass = std::move(row);
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedExtensionMaterialSources() const noexcept {
    if (m_extensionMaterialSourceOwner == nullptr)
        return m_extensionMaterialHandles.empty()
            && m_extensionMaterialSources.empty()
            && m_extensionMaterialSourceBytes == 0u;
    if (cData != m_extensionMaterialSourceOwner || !cData
        || cData->sourceFormat != dx_source_format::DWG
        || cData->sourceVersion != m_extensionMaterialSourceVersion
        || (cData->sourceVersion != DRW::AC1021
            && cData->sourceVersion != DRW::AC1024
            && cData->sourceVersion != DRW::AC1027)
        || cData->importGeneration != m_extensionMaterialSourceGeneration
        || m_extensionMaterialHandles.size()
            != m_extensionMaterialSources.size()
        || m_extensionMaterialDictionaryHandles.size()
            != m_extensionMaterialDictionaries.size())
        return false;
    try {
        std::unordered_map<std::uint32_t, const DRW_Material*> current;
        current.reserve(m_extensionMaterialHandles.size());
        for (const DRW_Material& material : cData->materials) {
            if (material.handle == 0u || material.handle == DRW::NoHandle
                || !current.emplace(material.handle, &material).second)
                return false;
        }
        std::unordered_set<std::uint32_t> selected;
        selected.reserve(m_extensionMaterialHandles.size());
        for (std::size_t index = 0u;
             index < m_extensionMaterialHandles.size(); ++index) {
            const std::uint32_t handle = m_extensionMaterialHandles[index];
            const DRW_Material& frozen = m_extensionMaterialSources[index];
            const auto found = current.find(handle);
            if (!selected.insert(handle).second || found == current.end()
                || frozen.handle != handle
                || !frozen.hasDwgRawData()
                || frozen.dwgRawDataVersion() != cData->sourceVersion
                || !frozen.hasCompleteDwgSemanticFields()
                || !found->second->hasCompleteDwgSemanticFields()
                || !dxfMaterial::sameState(*found->second, frozen)
                || !standardDwgCommonEqual(*found->second, frozen,
                                           cData->sourceVersion)
                || (cData->sourceVersion == DRW::AC1027
                    && ([&]() {
                        const auto frame = cData->m_opaqueDwgSourceFrames.find(
                            {cData->importGeneration, handle});
                        return frame == cData->m_opaqueDwgSourceFrames.end()
                            || !exactAc1027ClassSourceMatches(*cData, frame->second, "MATERIAL", "AcDbMaterial", 3)
                            || !exactAc1027ClassFrameCensus(cData->m_opaqueDwgSourceFrames,
                                cData->importGeneration, frame->second, 3u)
                            || !exactAc1027MaterialSourceMatches(frame->second, *found->second);
                    })()))
                return false;
        }
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> currentDictionaries;
        currentDictionaries.reserve(
            m_extensionMaterialDictionaryHandles.size());
        for (const DRW_Dictionary& dictionary : cData->dictionaries) {
            if (!currentDictionaries.emplace(dictionary.handle,
                                              &dictionary).second)
                return false;
        }
        for (std::size_t index = 0u;
             index < m_extensionMaterialDictionaryHandles.size(); ++index) {
            const std::uint32_t handle =
                m_extensionMaterialDictionaryHandles[index];
            const auto found = currentDictionaries.find(handle);
            if (found == currentDictionaries.end()
                || !found->second->hasCompleteDwgEntries()
                || !standardDwgModelsEqual(
                    m_extensionMaterialDictionaries[index], *found->second,
                    cData->sourceVersion, dwgObjType::DICTIONARY))
                return false;
            if (cData->sourceVersion == DRW::AC1027) {
                const auto frame = cData->m_standardDwgObjectFrames.find(
                    {cData->importGeneration, handle});
                if (frame == cData->m_standardDwgObjectFrames.end()
                    || !frame->second.payloadMatched || !frame->second.sourceProfileBound
                    || !dx_ac1027_material_wire::dictionary(frame->second.raw,
                        *found->second, cData->namedObjectDictionary.handle))
                    return false;
            }
        }
        return true;
    } catch (...) { return false; }
}

namespace {
// Record names shared by material347 and the existing348 carrier checks.
// Autodesk documents347 but omits348 from the generic entity table; selected
//348 transport checks must not be advertised as universal native semantics.
const char* commonReferenceRecordName(const DRW_Entity& value) noexcept {
    switch(value.eType){
    case DRW::POINT:return "POINT";case DRW::LINE:return "LINE";case DRW::THREEDLINE:return "3DLINE";
    case DRW::RAY:return "RAY";case DRW::XLINE:return "XLINE";case DRW::CIRCLE:return "CIRCLE";case DRW::ARC:return "ARC";
    case DRW::SOLID:return "SOLID";case DRW::DXF_TRACE:return "TRACE";case DRW::E3DFACE:return "3DFACE";
    case DRW::ELLIPSE:return "ELLIPSE";case DRW::LWPOLYLINE:return "LWPOLYLINE";case DRW::POLYLINE:return "POLYLINE";
    case DRW::VERTEX:return "VERTEX";case DRW::SEQEND:return "SEQEND";case DRW::ATTRIB:return "ATTRIB";
    case DRW::MLINE:return "MLINE";case DRW::MESH:return "MESH";case DRW::HELIX:return "HELIX";case DRW::SPLINE:return "SPLINE";
    case DRW::INSERT:return "INSERT";case DRW::TABLE:return "ACAD_TABLE";case DRW::ATTDEF:return "ATTDEF";
    case DRW::MTEXT:return "MTEXT";case DRW::TOLERANCE:return "TOLERANCE";
    case DRW::TEXT:return dynamic_cast<const DRW_RText*>(&value)?"RTEXT":dynamic_cast<const DRW_ArcAlignedText*>(&value)?"ARCALIGNEDTEXT":"TEXT";
    case DRW::DIMLINEAR:case DRW::DIMALIGNED:case DRW::DIMANGULAR:case DRW::DIMANGULAR3P:case DRW::DIMRADIAL:case DRW::DIMDIAMETRIC:case DRW::DIMORDINATE:return "DIMENSION";
    case DRW::DIMARC:return "ARC_DIMENSION";case DRW::LEADER:return "LEADER";case DRW::HATCH:return "HATCH";case DRW::MPOLYGON:return "MPOLYGON";
    case DRW::VIEWPORT:return "VIEWPORT";case DRW::IMAGE:return "IMAGE";case DRW::WIPEOUT:return "WIPEOUT";
    case DRW::PLANESURFACE:return "PLANESURFACE";case DRW::EXTRUDEDSURFACE:return "EXTRUDEDSURFACE";case DRW::REVOLVEDSURFACE:return "REVOLVEDSURFACE";
    case DRW::SWEPTSURFACE:return "SWEPTSURFACE";case DRW::LOFTEDSURFACE:return "LOFTEDSURFACE";case DRW::NURBSURFACE:return "NURBSURFACE";
    case DRW::E3DSOLID:return "3DSOLID";case DRW::REGION:return "REGION";case DRW::BODY:return "BODY";
    default:return nullptr;
    }
}
bool rawCommonReference(const DRW_RawDxfObject& raw,std::uint32_t& target,int& space,int referenceCode) noexcept {
    unsigned depth=0u,fields=0u;bool common=false,xdata=false;target=0u;space=0;
    for(const auto& group:raw.groups){const int code=group.code();
        if(code==102){const auto* text=group.content.s;if(group.type()!=DRW_Variant::STRING||!text)return false;
            if(*text=="}"){if(!depth)return false;--depth;}
            else if(!text->empty()&&text->front()=='{'){if(++depth>DRW::kMaxDxfApplicationGroupNesting)return false;
            } else
              return false;
            continue;
        }
        if (depth)
          continue;
        if (code >= 1000) {
          xdata = true;
          continue;
        }
        if (xdata)
          return false;
        if(code==100){if(group.type()!=DRW_Variant::STRING||!group.content.s)return false;common=*group.content.s=="AcDbEntity";}
        else if(common&&code==referenceCode){std::uint64_t handle=0u;if(++fields!=1u||!dx_standard_output::handleValue(group,handle)||handle>UINT32_MAX)return false;target=static_cast<std::uint32_t>(handle);}
        else if(common&&code==67){if(group.type()!=DRW_Variant::INTEGER||group.i_val()<0||group.i_val()>1)return false;space=group.i_val();}
    }
    return !depth;
}
}

namespace {
// ODA v5.4.1 §§20.1 and 20.4.79. Admit an exact body, absolute soft
// owner and counted soft pointers. R2007+ places one absent-string bit
// before the handles, with alignment only at the end of the frame.
bool readSelectedDwgIdBuffer(const DRW_UnsupportedObject& raw,
        std::uint32_t owner, std::vector<std::uint32_t>& members) {
    using dx_raster_wire::detail::Bits;
    const bool split = raw.m_version >= DRW::AC1021;
    const bool detached = raw.m_version >= DRW::AC1024;
    if (raw.m_rawBytes.empty() || raw.m_rawBytes.size() > 32768u
        || (!detached && raw.m_bodyBitSize != 0u) || raw.m_isEntity || !raw.m_isCustomClass)
        return false;
    const auto total = static_cast<std::uint32_t>(raw.m_rawBytes.size() * 8u);
    if (detached && (raw.m_bodyBitSize == 0u || raw.m_bodyBitSize >= total)) return false;
    Bits body{raw.m_rawBytes.data(), 0u, total};
    const auto absolute = [](Bits& bits, unsigned role, std::uint32_t& value) {
        if (bits.take(4u) != role) return false;
        const auto size = bits.take(4u);
        if (size == 0u || size > 4u) return false;
        value = static_cast<std::uint32_t>(bits.take(size * 8u));
        return bits.good && value != 0u && value != DRW::NoHandle;
    };
    unsigned type = 0u;
    if (detached) {
        const auto tag = body.take(2u);
        if (tag > 2u) return false;
        type = tag == 2u ? body.little(2u) : body.take(8u) + (tag == 1u ? 0x1f0u : 0u);
    } else {
        type = body.shortValue();
    }
    if (type != static_cast<std::uint32_t>(raw.m_objectType)) return false;
    const auto end = detached ? total - raw.m_bodyBitSize
                              : static_cast<std::uint32_t>(body.little(4u));
    if (!body.good || end > total || end <= body.pos) return false;
    body.end = end;
    std::uint32_t self = 0u;
    if (!absolute(body, 0u, self) || self != raw.m_handle
        || body.shortValue() != 0u || body.longValue() != 0u
        || (raw.m_version >= DRW::AC1018 && body.take(1u) != (split ? 1u : 0u))
        || (raw.m_version >= DRW::AC1027 && body.take(1u) != 0u)
        || body.take(8u) != 0u)
        return false;
    const auto count = body.longValue();
    if ((split && body.take(1u) != 0u) || !body.good || body.pos != end || count > 4096u
        || count > (total - end) / 16u)
        return false;
    Bits handles{raw.m_rawBytes.data(), end, total};
    std::uint32_t sourceOwner = 0u;
    if (!absolute(handles, DRW::DwgSoftPointer, sourceOwner) || sourceOwner != owner)
        return false;
    if (!split) {
        // Legacy files use either an untyped null or H(3,0) for the XDic.
        const auto slot = handles.take(8u);
        if (!handles.good || (slot != 0u && slot != 0x30u))
            return false;
    }
    members.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint32_t member = 0u;
        if (!absolute(handles, DRW::DwgSoftPointer, member)) return false;
        members.push_back(member);
    }
    const auto remaining = handles.end - handles.pos;
    return handles.good && remaining < 8u && handles.take(remaining) == 0u && handles.good;
}
std::uint32_t selectedDwgIdBufferOwner(const dx_data& data) noexcept {
    std::uint32_t owner = 0u;
    for (const auto& block : data.blockRecords) {
        if (!asciiIdentifierEquals(block.name, "*MODEL_SPACE")) continue;
        if (owner || block.handle == 0u || block.handle == DRW::NoHandle) return 0u;
        owner = block.handle;
    }
    return owner;
}

std::unordered_map<std::uint32_t, const DRW_Line*> selectedDwgIdBufferLines(
    const dx_ifaceBlock& model) {
    std::unordered_map<std::uint32_t, const DRW_Line*> lines;
    for (const auto* entity : model.ent) {
        if (!entity || !entity->handle || entity->handle == DRW::NoHandle) continue;
        const auto* line = entity->eType == DRW::LINE && entity->space == DRW::ModelSpace
                && typeid(*entity) == typeid(DRW_Line)
            ? static_cast<const DRW_Line*>(entity) : nullptr;
        const auto inserted = lines.emplace(entity->handle, line);
        if (!inserted.second) inserted.first->second = nullptr;
    }
    return lines;
}

bool sameSelectedDwgIdBufferLine(const DRW_Line& a, const DRW_Line& b,
                                 DRW::Version version) noexcept {
    const auto real = [](const double& x, const double& y) {
        return std::memcmp(&x, &y, sizeof(x)) == 0;
    };
    const auto point = [&](const DRW_Coord& x, const DRW_Coord& y) {
        return real(x.x, y.x) && real(x.y, y.y) && real(x.z, y.z);
    };
    return dxfAttdef::Decoder::sameEntityModel(a, b,
            [&](const DRW_Variant& x, const DRW_Variant& y) {
                return standardDwgVariantEqual(x, y, version);
            })
        && point(a.basePoint, b.basePoint) && point(a.secPoint, b.secPoint)
        && point(a.extPoint, b.extPoint) && real(a.thickness, b.thickness)
        && real(a.xAxisAngle, b.xAxisAngle);
}
} // namespace

bool dx_iface::prepareDwgIdBufferOutput(DRW::Version target) noexcept {
    if (!m_requireCompleteDwgOutputQualification || !cData || !hasStrictDxfExportLease(cData)
        || cData->sourceFormat != dx_source_format::DWG || cData->sourceVersion != target
        || target < DRW::AC1015 || target == DRW::AC1027 || target > DRW::AC1032)
        return true;
    try {
        std::vector<const DRW_UnsupportedObject*> sources;
        for (const auto& captured : cData->m_opaqueDwgSourceFrames) {
            if (captured.first.first != cData->importGeneration
                || captured.second.m_className != "AcDbIdBuffer") continue;
            if (sources.size() == 64u) return false;
            sources.push_back(&captured.second);
        }
        if (sources.empty()) return true;
        const auto owner = selectedDwgIdBufferOwner(*cData);
        if (!owner || !cData->mBlock) return false;
        const auto model = selectedDwgIdBufferLines(*cData->mBlock);
        auto& state = m_dwgIdBufferState;
        state.source = cData;
        state.generation = cData->importGeneration;
        state.modelSpace = cData->mBlock;
        state.owner = owner;
        if (!dxfRW::dxfClassForRecordName("IDBUFFER", state.outputClass)) return false;
        state.outputClass.instanceCount = target == DRW::AC1015
            ? 0 : static_cast<int>(sources.size());
        std::size_t snapshotBytes = 0u;
        for (const auto* source : sources) {
            DwgIdBufferOutput output;
            if (!exactModernClassSourceMatches(*cData, *source, "IDBUFFER", "AcDbIdBuffer",
                                               state.outputClass.instanceCount, target)
                || !readSelectedDwgIdBuffer(*source, owner, output.members))
                return false;
            output.sourceFrame = *source;
            auto& object = output.object;
            object.name = "IDBUFFER";
            object.m_version = target;
            object.handle = source->m_handle;
            object.parentHandle = owner;
            object.groups.emplace_back(5, DRW::toHexStr(object.handle));
            object.groups.emplace_back(330, DRW::toHexStr(owner));
            object.groups.emplace_back(100, UTF8STRING("AcDbIdBuffer"));
            for (const auto member : output.members) {
                const auto found = model.find(member);
                if (found == model.end() || !found->second) return false;
                if (state.lines.count(member) == 0u) {
                    std::size_t bytes = 0u;
                    if (!estimateTypedEntityRetainedBytes(*found->second, sizeof(DRW_Line), bytes)
                        || bytes > TypedEntityCaptureMaxRetainedBytes - snapshotBytes)
                        return false;
                    snapshotBytes += bytes;
                    state.lines.emplace(member, *found->second);
                }
                object.groups.emplace_back(330, DRW::toHexStr(member));
            }
            state.outputs.push_back(std::move(output));
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::hasUnchangedDwgIdBufferOutputSources() const noexcept {
    const auto& state = m_dwgIdBufferState;
    if (state.outputs.empty()) return true;
    if (cData != state.source || cData->importGeneration != state.generation
        || cData->mBlock != state.modelSpace || selectedDwgIdBufferOwner(*cData) != state.owner
        || !cData->hasUnchangedDwgClassEvidence() || !cData->hasCompleteOpaqueDwgSourceCapture())
        return false;
    try {
        const auto lines = selectedDwgIdBufferLines(*state.modelSpace);
        for (const auto& selected : state.lines) {
            const auto found = lines.find(selected.first);
            if (found == lines.end() || !found->second
                || !sameSelectedDwgIdBufferLine(selected.second, *found->second, cData->sourceVersion))
                return false;
        }
        for (const auto& output : state.outputs) {
            const auto found = cData->m_opaqueDwgSourceFrames.find({state.generation, output.object.handle});
            if (found == cData->m_opaqueDwgSourceFrames.end()
                || !sameOpaqueDwgSourceFrame(output.sourceFrame, found->second))
                return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::inspectDwgIdBufferOutput(const dxfRW::DxfObjectsWriteView& view) noexcept {
    if (m_dwgIdBufferState.outputs.empty()) return true;
    if (!dxfW || m_dwgIdBufferState.inspected) return false;
    try {
        std::vector<const DRW_RawDxfObject*> expected;
        for (const auto& output : m_dwgIdBufferState.outputs) expected.push_back(&output.object);
        m_dwgIdBufferState.inspected = dxfW->inspectDxfRawObjectRecords(view, expected);
        return m_dwgIdBufferState.inspected;
    } catch (...) { return false; }
}

bool dx_iface::finalizeDwgIdBufferOutput() noexcept {
    if (m_dwgIdBufferState.outputs.empty()) return true;
    if (!dxfW || !m_dwgIdBufferState.inspected || !hasUnchangedDwgIdBufferOutputSources()
        || !dxfW->dxfWriteClassMatches(m_dwgIdBufferState.outputClass)) return false;
    try {
        for (const auto& output : m_dwgIdBufferState.outputs) {
            const auto& object = output.object;
            const auto owner = DRW::DxfModelSpaceBlockRecordHandle;
            const auto emitted = dxfW->remapHandle(object.handle);
            if (!dxfW->dxfWriteRecordHasIdentity(owner, "BLOCK_RECORD", "TABLES")
                || !dxfW->dxfWriteRecordHasIdentity(emitted, "IDBUFFER", "OBJECTS")
                || !dxfW->dxfWriteRecordHasOwner(emitted, owner)) return false;
            for (const auto member : output.members) {
                const auto target = dxfW->remapEntityHandle(member);
                if (!dxfW->dxfWriteSourceEntityHasIdentity(member, target, "LINE", "ENTITIES", owner))
                    return false;
            }
            if (!recordOpaqueDwgOutputQualification(object.handle)) return false;
        }
        return true;
    } catch (...) { return false; }
}

bool dx_iface::prepareDxfHeaderMaterial(DRW::Version targetVersion) noexcept {
    auto& state=m_dxfHeaderMaterialState;
    if(!cData||!cData->headerC.canWriteDxfMaterialReference(targetVersion)
        ||!cData->headerC.getDxfMaterialReferenceHandle(state.target,state.present))return false;
    state.owner=cData;state.generation=cData->importGeneration;
    state.format=cData->sourceFormat;state.version=cData->sourceVersion;
    // The independently qualified mechanical graph already publishes all
    // three default MATERIAL providers. Its nondefault current choice still
    // needs the same staged HEADER and provider-identity checks.
    const bool mechanicalCurrentMaterial = targetVersion == DRW::AC1024
        && state.format == dx_source_format::DWG && state.version == DRW::AC1024
        && cData->m_ac1024HeaderMaterialSource
        && cData->m_ac1024HeaderMaterialSource->ref != 0x96u
        && hasStrictDxfExportLease(cData)
        && hasQualifiedAc1024MechanicalGlobalTileSources(*cData);
    if (usesAc1027DefaultLayerProfile() || usesAc1024DefaultLayersProfile()
        || mechanicalCurrentMaterial) {
        if (state.present || !(usesAc1027DefaultLayerProfile()
                ? validateAc1027HeaderMaterial(state.target)
                : validateAc1024HeaderMaterial(state.target))) return false;
        state.present = true; state.active = true;
        for (const auto& material : m_extensionMaterialSources)
            if (material.handle == state.target) { state.targetOwner = material.parentHandle; return true; }
        return false;
    }
    state.active=state.present||!m_dxfMaterialWriteSources.empty();
    if(state.target) {
        if(state.format!=dx_source_format::DXF)return false;
        unsigned matches=0u;
        for(const auto& source:m_dxfMaterialWriteSources)if(source.raw.handle==state.target) {
            if (++matches != 1u)
              return false;
            state.targetOwner = source.raw.parentHandle;
        }
        if(matches!=1u)return false;
    }
    return true;
}

bool dx_iface::hasUnchangedDxfHeaderMaterial() const noexcept {
    const auto& state=m_dxfHeaderMaterialState;
    if(!state.owner)return true;
    std::uint32_t target=0u;bool present=false;
    if (state.format == dx_source_format::DWG && state.version == DRW::AC1027
        && usesAc1027DefaultLayerProfile())
        return cData==state.owner && cData->importGeneration==state.generation
            && validateAc1027HeaderMaterial(target) && target==state.target && state.present;
    if (state.format == dx_source_format::DWG && state.version == DRW::AC1024
        && state.active && state.present && state.target != 0u)
        return cData==state.owner && cData->importGeneration==state.generation
            && validateAc1024HeaderMaterial(target) && target==state.target && state.present;
    return cData==state.owner&&cData->importGeneration==state.generation
        &&cData->sourceFormat==state.format&&cData->sourceVersion==state.version
        &&cData->headerC.getDxfMaterialReferenceHandle(target,present)
        &&target==state.target&&present==state.present;
}

bool dx_iface::inspectDxfHeaderMaterial(const dxfRW::DxfHeaderWriteView& view) noexcept {
    auto& state=m_dxfHeaderMaterialState;
    if(!hasUnchangedDxfHeaderMaterial()||!dxfW)return false;
    if(!state.active)return true;
    if(state.inspected)return false;
    try {
        const auto target = state.target ? dxfW->remapHandle(state.target) : 0u;
        if(!dx_standard_output::inspectHeaderMaterial(view,state.present,target))return false;
        state.inspected=true;return true;
    }catch(...){return false;}
}

bool dx_iface::finalizeDxfHeaderMaterial() const noexcept {
    const auto& state=m_dxfHeaderMaterialState;
    if(!state.owner)return true;
    if(!hasUnchangedDxfHeaderMaterial())return false;
    if(!state.active)return true;
    if(!state.inspected||!dxfW)return false;
    if(!state.target)return true;
    try {
        const auto target=dxfW->remapHandle(state.target);
        return dxfW->dxfWriteRecordHasIdentity(target,"MATERIAL","OBJECTS")
            &&dxfW->dxfWriteRecordHasOwner(target,dxfW->remapHandle(state.targetOwner));
    }catch(...){return false;}
}

bool dx_iface::prepareDxfLayerMaterials(DRW::Version version) noexcept {
    auto& state=m_dxfLayerMaterialState;
    if(!cData)return false;
    const bool mechanical = version == DRW::AC1024 && hasStrictDxfExportLease(cData)
        && hasQualifiedAc1024MechanicalGlobalTileSources(*cData, true);
    if (cData->sourceFormat != dx_source_format::DXF && !mechanical) return true;
    state.owner=cData;state.generation=cData->importGeneration;state.version=cData->sourceVersion;
    state.format = cData->sourceFormat;
    try {
        state.active=!m_dxfMaterialWriteSources.empty();
        for(const auto& layer:cData->layers) {
            std::uint32_t handle=0u;bool present=false;
            if(!layer.getDxfMaterialHandle(handle,present)||(present&&version<DRW::AC1021))return false;
            state.active=state.active||present;
        }
        if(!state.active)return true; // no row/name/index retention on ordinary 2D input
        if(cData->layers.size()>state.recordLimit||cData->materials.size()>200000u)return false;
        constexpr auto slot=sizeof(std::pair<const std::uint32_t,DxfLayerMaterialState::Provider>)+8u*sizeof(void*);
        if(!addAssociativeSlotBytes(cData->materials.size(),slot,state.bytes)||state.bytes>state.byteLimit)return false;
        state.providers.reserve(cData->materials.size());
        for(const auto& material:cData->materials)
            if(!material.handle||material.handle==DRW::NoHandle
                ||!state.providers.emplace(material.handle,DxfLayerMaterialState::Provider{material.parentHandle,false}).second)return false;
        for(const auto& layer:cData->layers) {
            std::uint32_t target=0u;bool present=false;
            if(!layer.getDxfMaterialHandle(target,present)||(target&&!state.providers.count(target)))return false;
            std::size_t charge=sizeof(DxfLayerMaterialState::Row)+24u*sizeof(void*);
            // Include the persistent name, pointer index and both inspection indexes
            // before making any name copy. Logical bytes are not allocator/RSS.
            if(!addStringPayloadBytes(layer.name,charge)||!addStringPayloadBytes(layer.name,charge)
                ||state.bytes>state.byteLimit||charge>state.byteLimit-state.bytes)return false;
            const auto index=state.rows.size();
            if(!state.layers.emplace(&layer,index).second)return false;
            state.rows.push_back({&layer,layer.handle,layer.parentHandle,target,0u,layer.name,present,false,false});state.bytes+=charge;
        }
        return hasUnchangedDxfLayerMaterials();
    }catch(...){return false;}
}

bool dx_iface::checkDxfLayerMaterial(const DRW_Layer& layer) const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.owner)return true;
    std::uint32_t target=0u;bool present=false;
    if(!layer.getDxfMaterialHandle(target,present))return false;
    if(!state.active)return !present;
    const auto found=state.layers.find(&layer);
    if(found==state.layers.end())return false;
    const auto& row=state.rows[found->second];
    return layer.handle==row.handle&&layer.parentHandle==row.owner&&layer.name==row.name
        &&present==row.present&&target==row.target;
}

bool dx_iface::hasUnchangedDxfLayerMaterials() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.owner)return true;
    if(cData!=state.owner||cData->sourceFormat!=state.format
        ||cData->sourceVersion!=state.version||cData->importGeneration!=state.generation
        ||(state.active&&cData->layers.size()!=state.rows.size()))return false;
    if (state.format == dx_source_format::DWG
        && !hasCompleteAc1024MechanicalLayerMaterialSource(*cData)) return false;
    std::size_t index=0u;
    for(const auto& layer:cData->layers) {
        if(!checkDxfLayerMaterial(layer)||(state.active&&state.rows[index++].layer!=&layer))return false;
    }
    if(state.active) {
        if(cData->materials.size()!=state.providers.size())return false;
        for(const auto& material:cData->materials) {
            const auto found=state.providers.find(material.handle);
            if(found==state.providers.end()||found->second.owner!=material.parentHandle)return false;
        }
    }
    return true;
}

bool dx_iface::inspectDxfLayerMaterials(const dxfRW::DxfTablesWriteView& view) noexcept {
    auto& state=m_dxfLayerMaterialState;
    if(!hasUnchangedDxfLayerMaterials()||!hasUnchangedDxfLayerPlot()||!dxfW)return false;
    if(!state.active)return true;
    if(state.inspected||view.version<DRW::AC1021)return false;
    state.inspected=true;
    try {
        std::map<std::string, std::size_t> names;
        for (std::size_t i = 0u; i < state.rows.size(); ++i) {
            std::string key;
            if (!dx_symbol_output::nameKey(state.rows[i].name, key)
                || !names.emplace(std::move(key), i).second) return false;
        }
        std::unordered_map<std::uint32_t, std::uint32_t> targets;
        for (const auto& provider : state.providers) {
            const auto target = dxfW->remapHandle(provider.first);
            if (!target || target == DRW::NoHandle || !targets.emplace(target, provider.first).second)
                return false;
        }
        const auto fields = state.plotActive ? dx_symbol_output::LayerReferenceFields::MaterialAndPlotStyle
            : dx_symbol_output::LayerReferenceFields::Material;
        const auto plotTarget = state.plotActive ? dxfW->remapHandle(state.plotTarget) : 0u;
        std::unordered_set<std::uint32_t> emitted;
        std::string key;
        if (!dx_symbol_output::inspect(view, [&](const auto& named) {
                if (named.type != dx_symbol_output::Kind::Layer) return true;
                if (!named.handle || !emitted.insert(named.handle).second
                    || !dx_symbol_output::nameKey(named.name, key)) return false;
                const auto found = names.find(key);
                const auto& actual = named.layerReferences;
                if (found != names.end()) {
                    auto& row = state.rows[found->second];
                    const auto handle = row.handle && row.handle != DRW::NoHandle
                        ? dxfW->dxfWriteEmittedSourceTableHandle(row.handle) : named.handle;
                    if (row.named || !named.qualified || row.name != named.name
                        || named.owner != 0x2u || named.tableHandle != 0x2u
                        || !handle || handle != named.handle || actual.hasMaterial != row.present
                        || actual.material != (row.target ? dxfW->remapHandle(row.target) : 0u)
                        || (state.plotActive && (!actual.hasPlotStyle || actual.plotStyle != plotTarget)))
                        return false;
                    row.named = row.inspected = true;
                    row.emitted = named.handle;
                }
                if (actual.material) {
                    if (state.format == dx_source_format::DWG && found == names.end()) return false;
                    const auto provider = targets.find(actual.material);
                    if (provider == targets.end()) return false;
                    state.providers.at(provider->second).observed = true;
                }
                return true;
            }, {}, fields)) return false;
        return std::all_of(state.rows.begin(), state.rows.end(), [](const auto& row) {
            return row.inspected;
        });
    }catch(...){return false;}
}

bool dx_iface::finalizeDxfLayerMaterials() const noexcept {
    const auto& state=m_dxfLayerMaterialState;
    if(!state.owner)return !cData || !cData->m_dxfWideProjectionRequired;
    if(!hasUnchangedDxfLayerMaterials()||!hasUnchangedDxfLayerPlot()||!dxfW)return false;
    if(!state.active)return !cData->m_dxfWideProjectionRequired;
    if(!state.inspected)return false;
    if(state.plotActive && (!state.plotObjectsInspected
        || !dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(cData->namedObjectDictionary.handle),"DICTIONARY","OBJECTS")
        || !dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(state.plotOwner),"ACDBDICTIONARYWDFLT","OBJECTS")
        || !dxfW->dxfWriteRecordHasOwner(dxfW->remapHandle(state.plotOwner),dxfW->remapHandle(cData->namedObjectDictionary.handle))
        || !dxfW->dxfWriteRecordHasIdentity(dxfW->remapHandle(state.plotTarget),"ACDBPLACEHOLDER","OBJECTS")
        || !dxfW->dxfWriteRecordHasOwner(dxfW->remapHandle(state.plotTarget),dxfW->remapHandle(state.plotOwner))))return false;
    if(!hasUnchangedDxfWideProjection(true))return false;
    try {
        for(const auto& row:state.rows) {
            if(!row.named||!row.inspected||!dxfW->dxfWriteRecordHasIdentity(row.emitted,"LAYER","TABLES")
                ||!dxfW->dxfWriteRecordHasOwner(row.emitted,0x2u))return false;
            if(row.handle&&row.handle!=DRW::NoHandle
                &&!dxfW->dxfWriteSourceTableHasIdentity(row.handle,row.emitted,"LAYER",0x2u))return false;
        }
        for(const auto& provider:state.providers)if(provider.second.observed) {
            const auto target=dxfW->remapHandle(provider.first);
            if(!dxfW->dxfWriteRecordHasIdentity(target,"MATERIAL","OBJECTS")
                ||!dxfW->dxfWriteRecordHasOwner(target,dxfW->remapHandle(provider.second.owner)))return false;
        }
        return true;
    }catch(...){return false;}
}

bool dx_iface::visitDxfCommonReferences(const dx_data& data,int code,const DxfCommonReferenceState& state,
        const std::function<bool(DxfCommonReferenceSource&&)>& visit) const noexcept {
    if(code==347&&data.sourceFormat!=dx_source_format::DXF)return true;
    try {
        std::unordered_map<std::uint32_t,std::uint32_t> providers;bool indexed=false;
        std::size_t rows=0u,bytes=0u;
        const auto providerCount=code==347?data.materials.size():data.visualStyles.size();
        const auto providersEach=[&](const auto& visitor){
            if(code==347){for(const auto& value:data.materials)if(!visitor(value))return false;}
            else{for(const auto& value:data.visualStyles)if(!visitor(value))return false;}return true;
        };
        // Preflight and frozen-state visits must obey the same logical bounds
        // before copying borrowed names or allocating the provider index.
        const auto admit=[&](std::string_view name,std::string_view owner,std::string_view parent){
            if(rows>=state.recordLimit)return false;
            std::size_t charge=sizeof(DxfCommonReferenceSource)+24u*sizeof(void*);
            for(const auto text:{name,owner,parent})if(text.size()==std::numeric_limits<std::size_t>::max()
                ||!addAssociativeRetainedBytes(text.size()+1u,charge))return false;
            if(bytes>state.byteLimit||charge>state.byteLimit-bytes)return false;
            bytes+=charge;++rows;return true;
        };
        const auto deliver=[&](DxfCommonReferenceSource source){
            if(!indexed){
                constexpr auto slot=sizeof(std::pair<const std::uint32_t,DxfCommonReferenceState::Provider>)+8u*sizeof(void*);
                if(providerCount>200000u||!addAssociativeSlotBytes(providerCount,slot,bytes)
                    ||bytes>state.byteLimit)return false;
                providers.reserve(providerCount);
                if (!providersEach([&](const auto &value) {
                      return providers.emplace(value.handle, value.parentHandle)
                          .second;
                    }))
                  return false;
                indexed = true;
            }
            const auto found=providers.find(source.target);if(found==providers.end()||!source.target||source.target==DRW::NoHandle)return false;
            source.targetOwner=found->second;return visit(std::move(source));
        };
        const auto container=[&](const dx_ifaceBlock* block){if(!block)return true;
            const bool blocks=block!=data.mBlock&&!isFixedSpaceBlock(block);
            const auto typed=[&](const DRW_Entity* value,const DRW_Entity* parent,DxfCommonReferenceSource::Kind kind,const char* name){
                if(!value||!(code==347?value->material:value->fullVisualStyleHandle))return true;
                if(!name)return false;
                const auto* parentName=parent?commonReferenceRecordName(*parent):"";if(!parentName)return false;
                const auto space=parent?parent->space:value->space;
                const std::string_view ownerName=block==data.mBlock?(space==DRW::PaperSpace?std::string_view("*PAPER_SPACE"):std::string_view("*MODEL_SPACE")):std::string_view(block->name);
                if(!admit(name,ownerName,parentName))return false;
                DxfCommonReferenceSource source;source.kind=kind;source.entity=value;source.parent=parent;source.block=block;
                source.handle=value->handle;source.owner=value->parentHandle;source.target=(code==347?value->material:value->fullVisualStyleHandle);source.space=value->space;source.name=name;
                source.parentHandle=parent?parent->handle:0u;source.parentName=parentName;
                source.blocks=kind==DxfCommonReferenceSource::BlockBegin||kind==DxfCommonReferenceSource::BlockEnd||blocks;
                source.ownerName=ownerName;
                return deliver(std::move(source));
            };
            if(block!=data.mBlock&&!typed(block,nullptr,DxfCommonReferenceSource::BlockBegin,"BLOCK"))return false;
            for(const auto* value:block->ent){if(!value)return false;
                if(!typed(value,nullptr,DxfCommonReferenceSource::Entity,commonReferenceRecordName(*value)))return false;
                if(const auto* polyline=dynamic_cast<const DRW_Polyline*>(value)){
                    for(const auto& child:polyline->vertlist)if(!child||!typed(child.get(),value,DxfCommonReferenceSource::Child,"VERTEX"))return false;
                    if(!typed(polyline->seqEndEntity.get(),value,DxfCommonReferenceSource::Child,"SEQEND"))return false;
                }
                if(const auto* insert=dynamic_cast<const DRW_Insert*>(value)){
                    for(const auto& child:insert->attlist)if(!child||!typed(child.get(),value,DxfCommonReferenceSource::Child,"ATTRIB"))return false;
                    if(!typed(insert->seqEndEntity.get(),value,DxfCommonReferenceSource::Child,"SEQEND"))return false;
                }
            }
            for(const auto& event:block->rawEntities){std::uint32_t target=0u;int space=0;if(!rawCommonReference(event.record,target,space,code))return false;if(!target)continue;
                const std::string_view ownerName=block==data.mBlock?(space==DRW::PaperSpace?std::string_view("*PAPER_SPACE"):std::string_view("*MODEL_SPACE")):std::string_view(block->name);
                if(!admit(event.record.name,ownerName,{}))return false;
                DxfCommonReferenceSource source;source.kind=DxfCommonReferenceSource::Raw;source.raw=&event.record;source.block=block;source.handle=event.record.handle;
                source.owner=event.record.parentHandle;source.target=target;source.space=space;source.name=event.record.name;source.blocks=blocks;
                source.ownerName=ownerName;if(!deliver(std::move(source)))return false;
            }
            return block==data.mBlock||!block->hasEndBlockData||typed(&block->endBlockData,nullptr,DxfCommonReferenceSource::BlockEnd,"ENDBLK");
        };
        if (!container(data.mBlock))
          return false;
        for (const auto *block : data.blocks)
          if (!container(block))
            return false;
        return true;
    }catch(...){return false;}
}

bool dx_iface::prepareDxfCommonReferences(DRW::Version version,int code,DxfCommonReferenceState& state) noexcept {
    if(code==347&&cData&&cData->sourceFormat!=dx_source_format::DXF)return true;
    if(!cData)return false;
    try{
        if(!visitDxfCommonReferences(*cData,code,state,[&](DxfCommonReferenceSource&& source){
            if(version<=DRW::AC1018||state.sources.size()>=state.recordLimit)return false;
            std::size_t charge=sizeof(source)+24u*sizeof(void*);
            if(!addStringPayloadBytes(source.name,charge)||!addStringPayloadBytes(source.ownerName,charge)||!addStringPayloadBytes(source.parentName,charge)
                ||state.bytes>state.byteLimit||charge>state.byteLimit-state.bytes)return false;
            const auto index=state.sources.size();
            if(source.entity&&!state.entities.emplace(source.entity,index).second)return false;
            state.sources.push_back(std::move(source));state.bytes+=charge;return true;
        }))return false;
        if(!state.sources.empty()){
            constexpr auto slot=sizeof(std::pair<const std::uint32_t,DxfCommonReferenceState::Provider>)+8u*sizeof(void*);
            const auto count=code==347?cData->materials.size():cData->visualStyles.size();
            if(count>200000u||!addAssociativeSlotBytes(count,slot,state.bytes)||state.bytes>state.byteLimit)return false;
            const auto add=[&](const auto& value){return state.providers.emplace(value.handle,DxfCommonReferenceState::Provider{value.parentHandle,false}).second;};
            if(code==347){for(const auto& value:cData->materials)if(!add(value))return false;}
            else{for(const auto& value:cData->visualStyles)if(!add(value))return false;}
        }
        state.owner=cData;state.generation=cData->importGeneration;state.sourceFormat=cData->sourceFormat;state.sourceVersion=cData->sourceVersion;return hasUnchangedDxfCommonReferences(code,state);
    }catch(...){return false;}
}

bool dx_iface::hasUnchangedDxfCommonReferences(int code,const DxfCommonReferenceState& state) const noexcept {
    if(!state.owner)return true;
    if(cData!=state.owner||cData->importGeneration!=state.generation||cData->sourceFormat!=state.sourceFormat||cData->sourceVersion!=state.sourceVersion)return false;
    std::size_t index=0u;
    const bool same = visitDxfCommonReferences(
        *cData, code, state, [&](DxfCommonReferenceSource &&value) {
          if (index == state.sources.size())
            return false;
          const auto &row = state.sources[index++];
          return std::tie(value.kind, value.entity, value.raw, value.parent,
                          value.block, value.handle, value.owner, value.target,
                          value.targetOwner, value.parentHandle, value.space,
                          value.name, value.ownerName, value.parentName,
                          value.blocks) ==
                 std::tie(row.kind, row.entity, row.raw, row.parent, row.block,
                          row.handle, row.owner, row.target, row.targetOwner,
                          row.parentHandle, row.space, row.name, row.ownerName,
                          row.parentName, row.blocks);
        });
    if(!same||index!=state.sources.size())return false;
    if(!state.sources.empty()){
        if(state.providers.size()!=(code==347?cData->materials.size():cData->visualStyles.size()))return false;
        const auto sameProvider=[&](const auto& value){const auto found=state.providers.find(value.handle);return found!=state.providers.end()&&found->second.owner==value.parentHandle;};
        if(code==347){for(const auto& value:cData->materials)if(!sameProvider(value))return false;}
        else{for(const auto& value:cData->visualStyles)if(!sameProvider(value))return false;}
    }
    return true;
}

bool dx_iface::checkDxfCommonEntity(const DRW_Entity* entity,int code,const DxfCommonReferenceState& state) const noexcept {
  if (!state.owner)
    return true;
  if (!entity)
    return false;
  const auto check =
      [&](const DRW_Entity *value) {
        if (!value)
          return true;
        const auto found = state.entities.find(value);
        if (found == state.entities.end())
          return (code == 347 ? value->material
                              : value->fullVisualStyleHandle) == 0u;
        const auto &row = state.sources[found->second];
        return (code==347?value->material:value->fullVisualStyleHandle)==row.target&&value->handle==row.handle&&value->parentHandle==row.owner&&value->space==row.space;
      };
  if (!check(entity))
    return false;
  if (const auto *polyline = dynamic_cast<const DRW_Polyline *>(entity)) {
    for (const auto &child : polyline->vertlist)
      if (!child || !check(child.get()))
        return false;
    if (!check(polyline->seqEndEntity.get()))
      return false;
  }
    if(const auto* insert=dynamic_cast<const DRW_Insert*>(entity)){
      for (const auto &child : insert->attlist)
        if (!child || !check(child.get()))
          return false;
      if (!check(insert->seqEndEntity.get()))
        return false;
    }
    return true;
}

bool dx_iface::inspectDxfCommonReferences(const dxfRW::DxfObjectsWriteView& view,std::string_view section,int code,DxfCommonReferenceState& state) noexcept {
  if (!hasUnchangedDxfCommonReferences(code, state) || !dxfW)
    return false;
  if (state.sources.empty())
    return true;
  const unsigned bit = section == "BLOCKS"     ? 1u
                       : section == "ENTITIES" ? 2u
                                               : 0u;
  if (!bit || (state.sections & bit))
    return false;
  state.sections |= bit;
  try {
    std::map<std::uint32_t, std::size_t> identified;
    using Key = std::pair<std::string, std::uint32_t>;
    std::map<Key, std::vector<std::size_t>> anonymous;
    std::map<Key, std::size_t> next;
    const auto blockOwner = [&](const DxfCommonReferenceSource &row) {
      const auto name = layoutSymbolKey(row.ownerName);
      return name == "*MODEL_SPACE" ? DRW::DxfModelSpaceBlockRecordHandle
             : name == "*PAPER_SPACE"
                 ? DRW::DxfPaperSpaceBlockRecordHandle
                 : dxfW->getBlockRecordHandleToWrite(row.ownerName);
    };
    for (std::size_t i = 0u; i < state.sources.size(); ++i) {
      const auto &row = state.sources[i];
      if (row.blocks != (bit == 1u))
        continue;
      const auto end = dxfW->getBlockEndHandleToWrite(row.ownerName);
      auto emitted =
          row.kind == DxfCommonReferenceSource::BlockBegin
              ? (end && end != DRW::NoHandle
                     ? end - 1u
                     : static_cast<std::uint32_t>(DRW::NoHandle))
          : row.kind == DxfCommonReferenceSource::BlockEnd
              ? dxfW->getBlockEndHandleToWrite(row.ownerName)
          : (row.handle && row.handle != DRW::NoHandle)
              ? dxfW->remapEntityHandle(row.handle)
              : 0u;
      if (emitted) {
        if (emitted == DRW::NoHandle || !identified.emplace(emitted, i).second)
          return false;
      } else {
        const auto owner = blockOwner(row);
        if (!owner || owner == DRW::NoHandle)
          return false;
        anonymous[{row.name, owner}].push_back(i);
      }
    }
    struct Parent {
      std::uint32_t owner;
      std::string name;
    };
    std::unordered_map<std::uint32_t, Parent> parents;
    std::unordered_map<std::uint32_t, std::uint32_t> targets;
    for (const auto &source : state.providers) {
      const auto target = dxfW->remapHandle(source.first);
      if (!target || target == DRW::NoHandle ||
          !targets.emplace(target, source.first).second)
        return false;
    }
    std::string selectedName;
    const bool good =
        view.bytes.empty()
            ? identified.empty() && anonymous.empty()
            : dx_standard_output::inspectSelected(
                  view,
                  [&](std::string_view name, std::uint32_t) {
                    selectedName = std::string(name);
                    return true;
                  },
                  [&](const auto &shape, std::string_view body) {
                    dx_standard_output::RecordCursor cursor(body, view);
                    cursor.setRecordContext(shape.name);
                    dx_standard_output::RecordCursor::Token token;
                    dx_standard_output::CommonEntityScope scope(view.binary);
                    unsigned owners = 0u, styles = 0u;
                    std::uint32_t owner = 0u, target = 0u;
                    const auto handle = [](std::string_view text,
                                           std::uint32_t &value) {
                      while (!text.empty() &&
                             (text.front() == ' ' || text.front() == '\t'))
                        text.remove_prefix(1);
                      while (!text.empty() &&
                             (text.back() == ' ' || text.back() == '\t'))
                        text.remove_suffix(1);
                      if (text.empty())
                        return false;
                      const auto parsed = std::from_chars(
                          text.data(), text.data() + text.size(), value, 16);
                      return parsed.ec == std::errc{} &&
                             parsed.ptr == text.data() + text.size();
                    };
                    while (!cursor.done()) {
                      if (!cursor.next(token) || !scope.observe(token.code, token.text))
                        return false;
                      if (scope.inHeader() && token.code == 330) {
                        if (++owners != 1u || !handle(token.text, owner))
                          return false;
                      } else if (scope.inCommon() && token.code == code) {
                        if (++styles != 1u || !handle(token.text, target))
                          return false;
                      }
                    }
                    if (!scope.complete())
                      return false;
                    if (selectedName == "INSERT" ||
                        selectedName == "POLYLINE" ||
                        selectedName == "ACAD_TABLE") {
                      if (parents.size() >= 200000u ||
                          !parents
                               .emplace(shape.handle,
                                        Parent{owner, selectedName})
                               .second)
                        return false;
                    }
                    auto found = identified.find(shape.handle);
                    std::size_t index = state.sources.size();
                    if (found != identified.end())
                      index = found->second;
                    if (!target && index == state.sources.size())
                      return true;
                    if (styles != 1u || owners != 1u || !target ||
                        !shape.handle || shape.handle == DRW::NoHandle ||
                        !targets.count(target))
                      return false;
                    if (state.observedFields >= state.recordLimit)
                      return false;
                    ++state.observedFields;
                    state.providers.at(targets.at(target)).observed = true;
                    const auto parent = parents.find(owner);
                    const auto rootOwner =
                        parent == parents.end() ? owner : parent->second.owner;
                    if (index == state.sources.size()) {
                      Key key{selectedName, rootOwner};
                      const auto bucket = anonymous.find(key);
                      if (bucket == anonymous.end())
                        return true; // Generated/direct extra: actual provider
                                     // binding only, no original-source
                                     // certificate.
                      auto &ordinal = next[key];
                      if (ordinal == bucket->second.size())
                        return true;
                      index = bucket->second[ordinal++];
                    }
                    auto &row = state.sources[index];
                    if (row.inspected || row.name != selectedName ||
                        target != dxfW->remapHandle(row.target))
                      return false;
                    const auto expectedOwner = blockOwner(row);
                    if (row.parent) {
                      if (parent == parents.end() ||
                          parent->second.owner != expectedOwner ||
                          parent->second.name != row.parentName ||
                          (row.parentHandle &&
                           row.parentHandle != DRW::NoHandle &&
                           owner != dxfW->remapEntityHandle(row.parentHandle)))
                        return false;
                    } else if (owner != (row.raw ? rawEntityOwnerToWrite(
                                                       *row.raw, row.block)
                                                 : expectedOwner))
                      return false;
                    row.inspected = true;
                    row.emitted = shape.handle;
                    row.emittedOwner = owner;
                    return true;
                  });
    if (!good)
      return false;
    for (const auto &row : state.sources)
      if (row.blocks == (bit == 1u) && !row.inspected)
        return false;
    return true;
  } catch (...) {
    return false;
  }
}

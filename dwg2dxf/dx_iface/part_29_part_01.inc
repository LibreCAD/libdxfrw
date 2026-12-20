void dx_iface::clearSortEntsOutput() noexcept {
    m_sortDictionaryHandles.clear();
    m_sortOwnerHandles.clear();
    m_sortDictionaryOutputs.clear();
    m_sortEmissionTables.clear();
    m_dwgSortEntsOutputSources.clear();
    m_dwgOmittedSortEntsOutputSources.clear();
    m_dwgSortEntsOutputSourceOwner = nullptr;
    m_dwgSortEntsOutputGeneration = 0u;
    m_dwgSortEntsOutputInspected = false;
}

// One validation pass owns the source indexes. Only the projected dictionaries,
// ordered pairs and bound DWG evidence survive a successful pass.
struct dx_iface::SortEntsGraph {
    using Handle = std::uint32_t;
    using Table = DRW_SortEntsTable;
    using Receipt = DRW_DwgSortEntsMembership;
    using Dictionary = DRW_Dictionary;
    using Owner = DRW_Block_Record;
    template<typename T>
    using Index = std::unordered_map<Handle, const T*>;

    static constexpr std::size_t kMaxSortPairs = 1000000u;
    dx_iface& output;
    const dx_data& data;
    bool debug;
    bool dwgSource;
    const char*& validationStage;

    Index<Receipt> receipts;
    Index<DRW_RawDxfObject> rawByHandle;
    Index<Owner> owners;
    std::unordered_map<std::string, Handle> ownerNames;
    Index<Dictionary> dictionaries;
    struct EntityOwner {
        Handle owner;
        bool eligible;
    };
    std::unordered_map<Handle, EntityOwner> entities;
    std::unordered_map<Handle, std::vector<Handle>> orderedTargets;
    std::unordered_set<Handle> unresolvedClaims;
    std::unordered_set<std::string> unresolvedNames;
    bool unresolvedMainPaper = false;
    bool unresolvedMainModel = false;
    std::unordered_set<Handle> sortHandles, sortOwners, sortDictionaries;
    std::size_t emittedPairs = 0;

    SortEntsGraph(dx_iface& output, const dx_data& data, bool debug, const char*& stage)
        : output(output), data(data), debug(debug),
          dwgSource(data.sourceFormat == dx_source_format::DWG), validationStage(stage) {}

    static bool valid(Handle handle) {
        return handle != 0u && handle != DRW::NoHandle;
    }

    static bool modelOrPaper(const std::string& name) {
        return name == "*MODEL_SPACE" || name == "*PAPER_SPACE";
    }

    template<typename T>
    static const T* lookup(const Index<T>& index, Handle handle) {
        const auto found = index.find(handle);
        return found == index.end() ? nullptr : found->second;
    }

    bool validAppData(const DRW_TableEntry& object) const {
        return dwgSource ? object.appData.empty() : hasConsistentDxfCommonAppData(object);
    }

    bool indexSources() {
        validationStage = "DWG receipt identity index";
        receipts.reserve(data.dwgSortEntsMemberships.size());
        for (const auto& receipt : data.dwgSortEntsMemberships) {
            if (!valid(receipt.m_tableHandle) || !valid(receipt.m_blockOwnerHandle)
                || receipt.m_version != data.sourceVersion || receipt.m_version == DRW::UNKNOWNV
                || !receipt.m_hasSourceLocation
                || receipt.m_sourceOffsetSpace == DRW_DwgFrameOffsetSpace::Unknown
                || !receipt.m_complete || receipt.m_recordName != "SORTENTSTABLE"
                || receipt.m_className != "AcDbSortentsTable"
                || !receipt.m_classStreamOrdinal.has_value()
                || receipt.m_entries.size() > Table::kMaxEntries
                || !receipts.emplace(receipt.m_tableHandle, &receipt).second)
                return false;
            for (std::size_t i = 0; i < receipt.m_entries.size(); ++i) {
                const auto& entry = receipt.m_entries[i];
                if (entry.m_entityHandle == DRW::NoHandle || entry.m_ordinal != i
                    || entry.m_sortFallsBackToEntity != (entry.m_sortHandle == DRW::NoHandle))
                    return false;
            }
        }
        validationStage = "DXF raw-carrier identity index";
        rawByHandle.reserve(data.rawSortEntsTables.size());
        for (const auto& raw : data.rawSortEntsTables) {
            if (!valid(raw.handle) || !rawByHandle.emplace(raw.handle, &raw).second)
                return false;
        }
        validationStage = "BLOCK_RECORD owner identity index";
        owners.reserve(data.blockRecords.size());
        ownerNames.reserve(data.blockRecords.size());
        for (const auto& record : data.blockRecords) {
            const auto key = layoutSymbolKey(record.name);
            if (!valid(record.handle) || key.empty() || !owners.emplace(record.handle, &record).second
                || !ownerNames.emplace(key, record.handle).second)
                return false;
        }
        validationStage = "extension DICTIONARY identity index";
        dictionaries.reserve(data.dictionaries.size());
        for (const auto& dictionary : data.dictionaries) {
            if (!valid(dictionary.handle) || !dictionaries.emplace(dictionary.handle, &dictionary).second)
                return false;
        }
        return true;
    }

    bool inspectEntities(const dx_ifaceBlock& block, bool main) {
        for (const auto* entity : block.ent) {
            if (!entity || !valid(entity->handle))
                return false;
            const auto name = layoutSymbolKey(main
                ? (entity->space == DRW::PaperSpace ? "*PAPER_SPACE" : "*MODEL_SPACE")
                : block.name);
            // Each physical owner name maps to one BLOCK_RECORD. Any explicit
            // owner on the entity or its containing block must agree with it.
            const auto found = ownerNames.find(name);
            Handle owner = found == ownerNames.end() ? 0u : found->second;
            if ((valid(entity->parentHandle) && entity->parentHandle != owner)
                || (!main && valid(block.parentHandle) && block.parentHandle != owner))
                owner = 0;
            const bool eligible = entity->eType != DRW::UNKNOWN;
            if (!entities.emplace(entity->handle, EntityOwner{owner, eligible}).second)
                return false;
            if (owner) {
                if (eligible)
                    orderedTargets[owner].push_back(entity->handle);
                continue;
            }
            if (valid(entity->parentHandle))
                unresolvedClaims.insert(entity->parentHandle);
            if (main) {
                unresolvedMainPaper |= entity->space == DRW::PaperSpace;
                unresolvedMainModel |= entity->space == DRW::ModelSpace;
            } else {
                unresolvedNames.insert(name);
            }
        }
        return true;
    }

    bool indexEntities(std::size_t count) {
        validationStage = "retained entity owner census";
        entities.reserve(count);
        orderedTargets.reserve(data.blockRecords.size());
        unresolvedClaims.reserve(count);
        unresolvedNames.reserve(data.blocks.size() + 1u);
        for (const auto* block : data.blocks) {
            if (!block || !inspectEntities(*block, false))
                return false;
        }
        return data.mBlock && inspectEntities(*data.mBlock, true);
    }

    bool checkHeader(const Table& table) {
        validationStage = "SORTENTSTABLE header identity/owner fields";
        std::string reactorHandles;
        for (const std::uint32_t reactor : table.reactorHandles) {
            reactorHandles += (reactorHandles.empty() ? "" : ",")
                + std::to_string(reactor);
        }
        DRW_DBG("SORTENTSTABLE header: table="
                + std::to_string(table.handle) + " parent="
                + std::to_string(table.parentHandle) + " owner="
                + std::to_string(table.m_blockOwnerHandle) + " targets="
                + std::to_string(table.m_entityHandles.size())
                + " keys=" + std::to_string(table.m_sortHandles.size())
                + " reactors="
                + std::to_string(table.reactorHandles.size())
                + " reactor-handles=" + reactorHandles
                + " appdata=" + std::to_string(table.appData.size())
                + " xdict=" + std::to_string(table.xDictHandle));
        if (valid(table.handle) && valid(table.parentHandle) && valid(table.m_blockOwnerHandle)
            && table.m_entityHandles.size() == table.m_sortHandles.size()
            && table.m_entityHandles.size() <= Table::kMaxEntries
            && sortHandles.insert(table.handle).second
            && sortOwners.insert(table.m_blockOwnerHandle).second
            && !entities.count(table.handle) && validAppData(table)
            && table.extData.empty() && table.reactorHandles.size() <= 1u && !table.xDictHandle)
            return true;
        if (debug) {
            std::cerr << "  SORTENTSTABLE header details: handle="
                      << table.handle << " parent="
                      << table.parentHandle << " owner="
                      << table.m_blockOwnerHandle << " pairs="
                      << table.m_entityHandles.size() << '/'
                      << table.m_sortHandles.size() << " appdata="
                      << table.appData.size() << " extdata="
                      << table.extData.size() << " reactors="
                      << table.reactorHandles.size() << " xdict="
                      << table.xDictHandle << '\n';
            for (const auto& group : table.appData) {
                std::cerr << "    appdata-group:";
                for (const DRW_Variant& value : group) {
                    std::cerr << ' ' << value.code() << '=';
                    if (value.type() == DRW_Variant::STRING
                        && value.content.s)
                        std::cerr << *value.content.s;
                    else
                        std::cerr << "<non-string>";
                }
                std::cerr << '\n';
            }
        }
        return false;
    }

    bool checkCompanions(const Table& table, const Receipt*& receipt) {
        if (dwgSource) {
            validationStage = "DWG table/receipt pair agreement";
            receipt = lookup(receipts, table.handle);
            if (!receipt || receipt->m_blockOwnerHandle != table.m_blockOwnerHandle
                || receipt->m_entries.size() != table.m_entityHandles.size())
                return false;
            for (std::size_t i = 0; i < receipt->m_entries.size(); ++i) {
                const auto& entry = receipt->m_entries[i];
                if (entry.m_entityHandle != table.m_entityHandles[i]
                    || entry.m_sortHandle != table.m_sortHandles[i])
                    return false;
            }
        }
        validationStage = "DXF raw table companion agreement";
        const auto raw = rawByHandle.find(table.handle);
        if (raw == rawByHandle.end())
            return data.sourceFormat != dx_source_format::DXF;
        if (!rawSortEntsMatchesTyped(*raw->second, table)) {
            if (debug) {
                std::cerr << "  SORTENTSTABLE raw mismatch handle="
                          << table.handle << " name="
                          << raw->second->name << " groups=";
                for (const DRW_Variant& group :
                     raw->second->groups) {
                    std::cerr << ' ' << group.code() << '=';
                    if (group.type() == DRW_Variant::STRING
                        && group.content.s)
                        std::cerr << *group.content.s;
                    else if (group.type() == DRW_Variant::INTEGER)
                        std::cerr << group.i_val();
                    else
                        std::cerr << "<value>";
                }
                std::cerr << '\n';
            }
            return false;
        }
        rawByHandle.erase(raw);
        return true;
    }

    const DRW_AssociativeObject* findNetwork(Handle handle) const {
        const auto& objects = dwgSource ? data.dwgAssociativeObjects : data.associativeObjects;
        const DRW_AssociativeObject* found = nullptr;
        for (const auto& object : objects) {
            if (object.handle != handle || layoutSymbolKey(object.m_recordName) != "ACDBASSOCNETWORK")
                continue;
            if (found)
                return nullptr;
            found = &object;
        }
        return found;
    }

    bool bindNetwork(Handle dictionary, Handle network) {
        validationStage = "SORTENTSTABLE ACAD_ASSOCNETWORK typed nested-network route";
        const auto* child = findNetwork(network);
        const auto* root = child ? findNetwork(child->m_owningNetworkHandle) : nullptr;
        if (!child || !root || child->parentHandle != dictionary
            || root->m_owningNetworkHandle != 0u || !data.hasNamedObjectDictionary
            || !child->m_networkFieldsParsed || !root->m_networkFieldsParsed)
            return false;
        const Dictionary* rootDictionary = nullptr;
        for (const auto& entry : data.namedObjectDictionary.m_entries) {
            if (layoutSymbolKey(entry.m_name) != "ACAD_ASSOCNETWORK")
                continue;
            if (rootDictionary)
                return false;
            rootDictionary = lookup(dictionaries, entry.m_handle);
            if (!rootDictionary)
                return false;
        }
        if (!rootDictionary || rootDictionary->parentHandle != data.namedObjectDictionary.handle
            || root->parentHandle != rootDictionary->handle)
            return false;
        const auto rootEdges = std::count_if(rootDictionary->m_entries.begin(),
            rootDictionary->m_entries.end(), [root](const auto& entry) {
                return layoutSymbolKey(entry.m_name) == "ACAD_ASSOCNETWORK"
                    && entry.m_handle == root->handle;
            });
        const auto actions = std::count_if(root->m_actions.begin(), root->m_actions.end(),
            [child](const auto& action) {
                return !action.m_isOwned && action.m_handle == child->handle;
            });
        if (rootEdges != 1 || actions != 1 || !sortDictionaries.insert(dictionary).second)
            return false;
        // The later associative preflight still has to serialize this target.
        output.m_sortDictionaryHandles.push_back(dictionary);
        return true;
    }

    bool checkSubdictionary(const Table& table, const Owner& record, const Dictionary& extension,
                            Handle subdictionaryHandle) {
        validationStage = "SORTENTSTABLE ACAD_ASSOCNETWORK subdictionary closure";
        const Dictionary* nested = lookup(dictionaries, subdictionaryHandle);
        if (!nested)
            return false;
        DRW_DBG("SORTENTSTABLE associative candidate: handle="
                + std::to_string(nested->handle) + " parent="
                + std::to_string(nested->parentHandle)
                + " xdict=" + std::to_string(nested->xDictHandle)
                + " reactors="
                + std::to_string(nested->reactorHandles.size())
                + " entries="
                + std::to_string(nested->m_entries.size())
                + " dwg-complete="
                + std::to_string(nested->hasCompleteDwgEntries()));
        if (nested->m_entries.size() == 1u) {
            const DRW_Dictionary::Entry& entry =
                nested->m_entries.front();
            DRW_DBG("SORTENTSTABLE associative candidate entry: name="
                    + entry.m_name + " handle="
                    + std::to_string(entry.m_handle));
        }
        DRW_DBG("SORTENTSTABLE associative closure fields: "
                "parent-match="
                + std::to_string(
                    nested->parentHandle == extension.handle)
                + " xdict=" + std::to_string(nested->xDictHandle)
                + " reactors="
                + std::to_string(nested->reactorHandles.size())
                + " reactor0="
                + std::to_string(nested->reactorHandles.empty()
                    ? 0u : nested->reactorHandles.front())
                + " appdata="
                + std::to_string(nested->appData.size())
                + " extdata="
                + std::to_string(nested->extData.size())
                + " entries="
                + std::to_string(nested->m_entries.size())
                + " complete="
                + std::to_string(dwgSource
                    ? nested->hasCompleteDwgEntries()
                    : nested->hasCompleteDxfEntries()));
        const auto distinct = [&](Handle handle) {
            return valid(handle) && handle != extension.handle
                && handle != table.handle && handle != record.handle;
        };
        if (!distinct(subdictionaryHandle) || entities.count(subdictionaryHandle)
            || nested->parentHandle != extension.handle || nested->xDictHandle != 0
            || nested->reactorHandles.size() != 1u || nested->reactorHandles.front() != extension.handle
            || !validAppData(*nested) || !nested->extData.empty() || nested->m_entries.size() != 1u
            || !(dwgSource ? nested->hasCompleteDwgEntries() : nested->hasCompleteDxfEntries()))
            return false;
        const auto& networkEntry = nested->m_entries.front();
        if (layoutSymbolKey(networkEntry.m_name) != "ACAD_ASSOCNETWORK"
            || !distinct(networkEntry.m_handle) || networkEntry.m_handle == subdictionaryHandle)
            return false;
        DRW_DBG("SORTENTSTABLE associative subdictionary: handle="
                + std::to_string(subdictionaryHandle) + " parent="
                + std::to_string(nested->parentHandle)
                + " network="
                + std::to_string(networkEntry.m_handle)
                + " reactor="
                + std::to_string(nested->reactorHandles.front()));
        return bindNetwork(subdictionaryHandle, networkEntry.m_handle);
    }

    bool bindExtension(const Table& table, const Owner& record, const Dictionary& extension) {
        validationStage = "SORTENTSTABLE extension DICTIONARY reciprocity";
        const bool ac1024DynamicBlockOwner =
            hasAc1024DynamicBlockOwnerDictionary(data, extension.handle);
        DRW_DBG("SORTENTSTABLE owner graph: record="
                + std::to_string(record.handle) + "/" + record.name
                + " record-xdict=" + std::to_string(record.xDictHandle)
                + " dictionary=" + std::to_string(extension.handle)
                + " dictionary-owner="
                + std::to_string(extension.parentHandle)
                + " dictionary-xdict="
                + std::to_string(extension.xDictHandle)
                + " dictionary-reactors="
                + std::to_string(extension.reactorHandles.size())
                + " dictionary-appdata="
                + std::to_string(extension.appData.size())
                + " dictionary-extdata="
                + std::to_string(extension.extData.size())
                + " entries="
                + std::to_string(extension.m_entries.size())
                + " complete="
                + std::to_string(extension.hasCompleteDxfEntries()));
        if (extension.m_entries.size() > DRW_Dictionary::kMaxEntries)
            return false;
        for (const DRW_Dictionary::Entry& entry : extension.m_entries)
            DRW_DBG("SORTENTSTABLE owner dictionary entry: name="
                    + entry.m_name + " handle="
                    + std::to_string(entry.m_handle));
        const Dictionary::Entry* network = nullptr;
        std::unordered_set<std::string> keys;
        keys.reserve(extension.m_entries.size());
        for (const auto& entry : extension.m_entries) {
            const auto key = layoutSymbolKey(entry.m_name);
            if (!keys.insert(key).second)
                return false;
            if (key == "ACAD_SORTENTS") {
                if (entry.m_handle != table.handle)
                    return false;
            } else if (key == "ACAD_ASSOCNETWORK") {
                network = &entry;
            } else if (!ac1024DynamicBlockOwner
                       || (key != "ACAD_ENHANCEDBLOCK"
                           && key != "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER")) {
                return false;
            }
        }
        if ((!table.reactorHandles.empty() && table.reactorHandles.front() != extension.handle)
            || record.xDictHandle != extension.handle || extension.parentHandle != record.handle
            || extension.xDictHandle != 0 || !extension.reactorHandles.empty()
            || !extension.appData.empty() || !extension.extData.empty()
            || !extension.hasCompleteDxfEntries() || !keys.count("ACAD_SORTENTS")
            || entities.count(extension.handle) || extension.handle == table.handle
            || extension.handle == record.handle || !sortDictionaries.insert(extension.handle).second)
            return false;
        if (network && !checkSubdictionary(table, record, extension, network->m_handle))
            return false;
        output.m_sortDictionaryHandles.push_back(extension.handle);
        output.m_sortOwnerHandles.push_back(record.handle);
        return true;
    }

    static bool sortEntry(const Dictionary::Entry& entry) {
        return layoutSymbolKey(entry.m_name) == "ACAD_SORTENTS";
    }

    static bool removeSortEntries(Dictionary& dictionary) {
        auto& entries = dictionary.m_entries;
        const auto first = std::remove_if(entries.begin(), entries.end(), sortEntry);
        if (first == entries.end())
            return false;
        entries.erase(first, entries.end());
        return true;
    }

    bool omitEmptyTable(const Table& table, const Owner& record, const Dictionary& dictionary) {
        // Named blocks and additional paper layouts are only eligible for a
        // no-op omission. Dropping any explicit pair would change draw order.
        if (!table.m_entityHandles.empty() || record.xDictHandle != table.parentHandle
            || dictionary.parentHandle != record.handle)
            return false;
        const auto inserted = output.m_sortDictionaryOutputs.try_emplace(table.parentHandle, dictionary);
        auto& projected = inserted.first->second;
        if (!removeSortEntries(projected))
            return false;
        if (!projected.m_entries.empty())
            output.m_sortDictionaryHandles.push_back(table.parentHandle);
        return true;
    }

    bool projectPairs(const Table& table, const Receipt* receipt, const std::string& ownerName) {
        validationStage = "SORTENTSTABLE named BLOCK owner container";
        const Handle owner = table.m_blockOwnerHandle;
        const auto found = orderedTargets.find(owner);
        const std::size_t ownerCount = found == orderedTargets.end() ? 0u : found->second.size();
        struct SortKey {
            Handle value;
            std::size_t count;
        };
        std::unordered_map<Handle, SortKey> keys;
        keys.reserve(std::min(table.m_entityHandles.size(), ownerCount));
        validationStage = "SORTENTSTABLE target entity membership";
        for (std::size_t i = 0; i < table.m_entityHandles.size(); ++i) {
            const Handle target = table.m_entityHandles[i];
            const Handle key = receipt && receipt->m_entries[i].m_sortFallsBackToEntity
                ? target : table.m_sortHandles[i];
            const auto entity = entities.find(target);
            if (entity == entities.end() || !entity->second.eligible
                || entity->second.owner != owner)
                return false;
            const auto inserted = keys.emplace(target, SortKey{key, 1u});
            if (!inserted.second) {
                auto& previous = inserted.first->second;
                if (previous.value != key || previous.count == kMaxSortPairs)
                    return false;
                ++previous.count;
            }
        }
        validationStage = "SORTENTSTABLE complete owner traversal";
        if (unresolvedClaims.count(owner) || unresolvedNames.count(ownerName)
            || (ownerName == "*PAPER_SPACE" && unresolvedMainPaper)
            || (ownerName == "*MODEL_SPACE" && unresolvedMainModel))
            return false;

        // Every distinct explicit target occurs once in the retained owner
        // traversal. Count all source pairs plus one key per omitted entity.
        validationStage = "SORTENTSTABLE projected pair budget";
        const auto limit = std::min(Table::kMaxEntries, kMaxSortPairs - emittedPairs);
        const auto pairs = table.m_entityHandles.size();
        if (keys.size() > ownerCount || pairs > limit || ownerCount - keys.size() > limit - pairs)
            return false;
        const auto count = pairs + (ownerCount - keys.size());
        emittedPairs += count;

        validationStage = "SORTENTSTABLE output pair projection";
        // Copy only common fields; the source vectors are replaced below.
        Table emission;
        static_cast<DRW_TableEntry&>(emission) = static_cast<const DRW_TableEntry&>(table);
        emission.m_blockOwnerHandle = owner;
        emission.m_entityHandles.reserve(count);
        emission.m_sortHandles.reserve(count);
        if (found != orderedTargets.end()) {
            // Source order breaks ties. Keep equal repeated keys together and
            // use the original handle for implicit keys before remapping.
            for (const Handle target : found->second) {
                const auto entry = keys.find(target);
                const SortKey key = entry == keys.end() ? SortKey{target, 1u} : entry->second;
                emission.m_entityHandles.insert(emission.m_entityHandles.end(), key.count, target);
                emission.m_sortHandles.insert(emission.m_sortHandles.end(), key.count, key.value);
            }
        }
        if (emission.m_entityHandles.size() != count || emission.m_sortHandles.size() != count)
            return false;
        output.m_sortEmissionTables.push_back(std::move(emission));
        return true;
    }

    bool validateTable(const Table& table) {
        const Receipt* receipt = nullptr;
        if (!checkHeader(table) || !checkCompanions(table, receipt))
            return false;
        validationStage = "SORTENTSTABLE BLOCK_RECORD/DICTIONARY resolution";
        const auto* record = lookup(owners, table.m_blockOwnerHandle);
        const auto* extension = lookup(dictionaries, table.parentHandle);
        if (!record || !extension)
            return false;
        const auto name = layoutSymbolKey(record->name);
        if (!modelOrPaper(name))
            return omitEmptyTable(table, *record, *extension);
        if (output.m_selectedDwgAssociativeSource == &data) {
            const auto& projections = output.m_selectedDwgAssociativeDictionaryOutputs;
            const auto projection = projections.find(table.parentHandle);
            if (projection != projections.end())
                extension = &projection->second;
        }
        return bindExtension(table, *record, *extension) && projectPairs(table, receipt, name);
    }

    const DRW_UnsupportedObject* boundFrame(const Table& table, const Receipt& receipt,
                                            const Owner& block, const Dictionary& dictionary) const {
        const auto owner = data.m_standardDwgObjectFrames.find({data.importGeneration, table.parentHandle});
        const auto frame = data.m_opaqueDwgSourceFrames.find({data.importGeneration, table.handle});
        if (frame == data.m_opaqueDwgSourceFrames.end() || owner == data.m_standardDwgObjectFrames.end())
            return nullptr;
        const auto& source = owner->second;
        const auto& raw = source.raw;
        const auto* baseline = dynamic_cast<const Dictionary*>(source.typedBaseline.get());
        if (source.generation != data.importGeneration || !source.payloadMatched || !baseline
            || raw.m_handle != table.parentHandle || raw.m_objectType != dwgObjType::DICTIONARY
            || raw.m_version != data.sourceVersion || raw.m_isEntity || raw.m_isCustomClass
            || !raw.m_recordName.empty() || !raw.m_className.empty()
            || !standardDwgModelsEqual(*baseline, dictionary, data.sourceVersion, dwgObjType::DICTIONARY))
            return nullptr;

        // Receipt identity and the ordered table pairs were checked before
        // projection. Bind that same receipt to the immutable source frame.
        const auto& object = frame->second;
        if (!table.hasCompleteDwgEntries() || receipt.m_resolvedType != object.m_objectType
            || object.m_handle != table.handle || object.m_version != data.sourceVersion
            || !asciiIdentifierEquals(object.m_recordName, "SORTENTSTABLE")
            || object.m_className != "AcDbSortentsTable"
            || dictionary.parentHandle != table.m_blockOwnerHandle
            || block.xDictHandle != dictionary.handle)
            return nullptr;
        return &object;
    }

    const Dictionary* boundOmission(const Table& table, const Dictionary& dictionary) const {
        // A named owner's empty table can be dropped without emitted proof.
        // Retain an omission receipt only for one exact source edge and its
        // unmodified sibling entries.
        if (!table.m_entityHandles.empty()
            || (!table.reactorHandles.empty() && table.reactorHandles.front() != table.parentHandle))
            return nullptr;
        bool matched = false;
        for (const auto& entry : dictionary.m_entries) {
            if (!sortEntry(entry))
                continue;
            if (matched || entry.m_handle != table.handle)
                return nullptr;
            matched = true;
        }
        const auto& projected = output.m_sortDictionaryOutputs;
        const auto found = projected.find(dictionary.handle);
        if (!matched || found == projected.end())
            return nullptr;
        Dictionary expected = dictionary;
        removeSortEntries(expected);
        return standardDwgModelsEqual(expected, found->second, data.sourceVersion, dwgObjType::DICTIONARY)
            ? &found->second : nullptr;
    }

    bool captureDwgSources() {
        Index<Table> emissions;
        emissions.reserve(output.m_sortEmissionTables.size());
        for (const auto& emission : output.m_sortEmissionTables) {
            if (!emissions.emplace(emission.handle, &emission).second)
                return false;
        }
        for (const Table& table : data.sortEntsTables) {
            const auto& receipt = *receipts.at(table.handle);
            const auto& dictionary = *dictionaries.at(table.parentHandle);
            const auto& block = *owners.at(table.m_blockOwnerHandle);
            const auto* emission = lookup(emissions, table.handle);
            const auto* frame = boundFrame(table, receipt, block, dictionary);
            if (!frame) {
                if (emission)
                    return false;
                continue;
            }
            const auto capture = [&](auto& source) {
                source.table = table;
                source.membership = receipt;
                source.ownerDictionary = dictionary;
                source.ownerBlock = block;
                source.objectType = frame->m_objectType;
                source.recordName = frame->m_recordName;
                source.className = frame->m_className;
            };
            if (emission) {
                DwgSortEntsOutputSource source;
                capture(source);
                source.emission = *emission;
                if (!output.m_dwgSortEntsOutputSources.emplace(table.handle, std::move(source)).second)
                    return false;
            } else if (const auto* projected = boundOmission(table, dictionary)) {
                DwgOmittedSortEntsOutputSource source;
                capture(source);
                source.projectedOwnerDictionary = *projected;
                if (!output.m_dwgOmittedSortEntsOutputSources.emplace(table.handle, std::move(source)).second)
                    return false;
            }
        }
        if (!output.m_dwgSortEntsOutputSources.empty() || !output.m_dwgOmittedSortEntsOutputSources.empty()) {
            output.m_dwgSortEntsOutputSourceOwner = &data;
            output.m_dwgSortEntsOutputGeneration = data.importGeneration;
        }
        return true;
    }

    bool validate() {
        // DWG carries an ordered membership receipt instead of a raw DXF companion.
        if (data.sortEntsCaptureFailed
            || (dwgSource && (!data.rawSortEntsTables.empty()
                              || data.dwgSortEntsMemberships.size() != data.sortEntsTables.size()))
            || (!dwgSource && !data.dwgSortEntsMemberships.empty())
            || (data.sourceFormat == dx_source_format::DXF
                && data.sortEntsTables.size() != data.rawSortEntsTables.size()))
            return false;

        validationStage = "aggregate graph-work bounds";
        constexpr std::size_t kMaxSourceRecords = 1000000u;
        constexpr std::size_t kMaxRawGroups = 4000000u;
        std::size_t count = 0;
        if (!sortEntsGraphWorkWithinBounds(data, kMaxSourceRecords, kMaxSortPairs, kMaxRawGroups, count)
            || !indexSources() || !indexEntities(count))
            return false;

        validationStage = "SORTENTSTABLE owner/target closure";
        for (const Table& table : data.sortEntsTables) {
            if (!validateTable(table))
                return false;
        }
        validationStage = "unmatched source carrier closure";
        // Table handles are unique and every DWG table matched one receipt.
        // Equal cardinality therefore also rules out unclaimed receipts.
        if (!rawByHandle.empty() || (dwgSource && receipts.size() != sortHandles.size()))
            return false;
        for (const Handle handle : sortHandles) {
            if (sortDictionaries.count(handle) || sortOwners.count(handle) || entities.count(handle))
                return false;
        }
        for (const Handle handle : sortDictionaries) {
            if (sortOwners.count(handle) || entities.count(handle))
                return false;
        }
        if (dwgSource && data.dwgReadOutcome.attempted
            && (data.sourceVersion == DRW::AC1021 || data.sourceVersion == DRW::AC1024))
            return captureDwgSources();
        return true;
    }
};

bool dx_iface::validateSortEntsGraph(const dx_data& data, bool debug) {
    clearSortEntsOutput();
    if (data.sortEntsTables.empty() && data.rawSortEntsTables.empty() && data.dwgSortEntsMemberships.empty())
        return true;
    const char* validationStage = "preconditions";
    try {
        if (SortEntsGraph(*this, data, debug, validationStage).validate())
            return true;
    } catch (...) {
        // Allocation failures reject at the active stage just like a bad source.
    }
    if (debug)
        std::cerr << "SORTENTSTABLE graph validation rejected at: " << validationStage << '\n';
    clearSortEntsOutput();
    return false;
}

bool dx_data::hasSingleSuccessfulNamedResourceImport() const {
    constexpr std::size_t kMaxIndexedNamedResources = 1000000u;
    const dx_namedResourceImportReceipt& receipt = namedResourceImport;
    if (!receipt.successful || receipt.captureFailed
        || receipt.resourceLimitExceeded || receipt.typedCaptureFailed
        || receipt.typedResourceLimitExceeded
        || namedResourceTypedCaptureFailed
        || namedResourceTypedResourceLimitExceeded
        || mLineStyleCaptureFailed
        || rawNamedResourceCaptureFailed
        || importGeneration != 1
        || receipt.generation != importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || receipt.rawRange.begin != 0
        || receipt.rawRange.end != rawNamedResourceObjects.size()
        || mLineStyleRetainedRecords > kMaxAdapterMLineStyleRecords
        || mLineStyleRetainedItems > kMaxAdapterMLineStyleItems
        || mLineStyleRetainedBytes
            > kMaxAdapterMLineStyleRetainedBytes
        || mLineStyleRetainedRecords != mLineStyles.size()
        || namedResourceTypedRetainedRecords
            > kMaxAdapterNamedResourceTypedRecords
        || namedResourceTypedRetainedBytes
            > kMaxAdapterNamedResourceTypedRetainedBytes
        || receipt.rawCallbacks > kMaxAdapterRawNamedResourceRecords
        || receipt.rawGroupCount > kMaxAdapterRawNamedResourceGroups
        || receipt.retainedBytes
            > kMaxAdapterRawNamedResourceRetainedBytes
        || rawNamedResourceRetainedRecords
            > kMaxAdapterRawNamedResourceRecords
        || rawNamedResourceRawGroups > kMaxAdapterRawNamedResourceGroups
        || rawNamedResourceRetainedBytes
            > kMaxAdapterRawNamedResourceRetainedBytes
        || rawNamedResourceRetainedRecords != rawNamedResourceObjects.size())
        return false;

    const std::array<std::size_t, 4> currentSizes{
        scales.size(), dictionaryVars.size(), mLineStyles.size(),
        mLeaderStyles.size()};
    const std::array<dx_importedRecordRange, 4> typedRanges{
        receipt.scaleRange, receipt.dictionaryVarRange,
        receipt.mLineStyleRange, receipt.mLeaderStyleRange};
    std::size_t typedCount = 0;
    for (std::size_t index = 0; index < currentSizes.size(); ++index) {
        const dx_importedRecordRange& range = typedRanges[index];
        if (range.begin != 0 || range.end != currentSizes[index])
            return false;
        if (currentSizes[index] > kMaxIndexedNamedResources - typedCount)
            return false;
        typedCount += currentSizes[index];
    }
    const std::size_t rawCount = receipt.rawRange.end - receipt.rawRange.begin;
    if (typedCount > kMaxIndexedNamedResources
        || rawCount > kMaxIndexedNamedResources)
        return false;
    if (namedResourceTypedRetainedRecords != typedCount
        || receipt.typedRetainedRecords != typedCount
        || receipt.typedRetainedBytes != namedResourceTypedRetainedBytes)
        return false;

    if (receipt.sourceFormat == dx_source_format::DXF) {
        if (!dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
            || !dxfReadOutcome.operationSucceeded
            || dxfReadOutcome.sourceVersion != receipt.sourceVersion
            || typedCount != rawCount
            || receipt.rawCallbacks != rawCount
            || rawNamedResourceRetainedRecords != rawCount)
            return false;
    } else if (receipt.sourceFormat == dx_source_format::DWG) {
        if (!dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
            || dwgReadOutcome.sourceVersion != receipt.sourceVersion
            || receipt.rawRange.end != receipt.rawRange.begin
            || receipt.rawCallbacks != 0u || receipt.rawGroupCount != 0u
            || receipt.retainedBytes != 0u
            || rawNamedResourceRetainedRecords != 0u
            || rawNamedResourceRawGroups != 0u
            || rawNamedResourceRetainedBytes != 0u)
            return false;
        return true;
    } else {
        return false;
    }

    // Family IDs are part of the key so equal numeric handles in distinct
    // DXF object classes cannot alias one another.
    std::unordered_map<std::uint64_t, std::uint32_t> expected;
    expected.reserve(typedCount);
    const auto addTyped = [&expected](const auto& record, std::uint32_t family) {
        if (record.handle == 0 || record.handle == DRW::NoHandle
            || record.parentHandle == 0 || record.parentHandle == DRW::NoHandle)
            return false;
        const std::uint64_t key = (static_cast<std::uint64_t>(family) << 32)
            | record.handle;
        return expected.emplace(key, record.parentHandle).second;
    };
    for (const DRW_Scale& record : scales)
        if (!addTyped(record, 1u)) return false;
    for (const DRW_DictionaryVar& record : dictionaryVars)
        if (!addTyped(record, 2u)) return false;
    for (const DRW_MLineStyle& record : mLineStyles)
        if (!addTyped(record, 3u)) return false;
    for (const DRW_MLeaderStyle& record : mLeaderStyles)
        if (!addTyped(record, 4u)) return false;
    if (expected.size() != rawCount)
        return false;

    const auto familyForName = [](const std::string& input) {
        std::string name = input;
        for (char& character : name) {
            if (character >= 'a' && character <= 'z')
                character = static_cast<char>(character - 'a' + 'A');
        }
        if (name == "SCALE") return 1u;
        if (name == "DICTIONARYVAR") return 2u;
        if (name == "MLINESTYLE") return 3u;
        if (name == "MLEADERSTYLE") return 4u;
        return 0u;
    };
    for (const DRW_RawDxfObject& raw : rawNamedResourceObjects) {
        const std::uint32_t family = familyForName(raw.name);
        if (family == 0 || raw.m_version != receipt.sourceVersion
            || raw.handle == 0 || raw.handle == DRW::NoHandle
            || raw.parentHandle == 0 || raw.parentHandle == DRW::NoHandle
            || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
            return false;
        const std::uint64_t key = (static_cast<std::uint64_t>(family) << 32)
            | raw.handle;
        const auto typed = expected.find(key);
        if (typed == expected.end() || typed->second != raw.parentHandle)
            return false;
        expected.erase(typed);
    }
    return expected.empty();
}

bool dx_data::hasSingleSuccessfulMaterialImport() const {
    const dx_materialImportReceipt& receipt = materialImport;
    if (!receipt.successful || importGeneration != 1
        || receipt.generation != importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || receipt.typedRange.begin != 0
        || receipt.typedRange.end != materials.size()
        || receipt.rawRange.begin != 0
        || receipt.rawRange.end != rawMaterialObjects.size()
        || receipt.resourceLimitExceeded || receipt.captureFailed
        || materialCaptureFailed
        || materialRetainedRecords > kMaxAdapterMaterialTypedRecords
        || materialRetainedBytes > kMaxAdapterMaterialTypedRetainedBytes
        || receipt.typedRange.end > kMaxAdapterMaterialRecords
        || receipt.rawRange.end > kMaxAdapterMaterialRecords
        || receipt.rawGroupCount > kMaxAdapterMaterialRawGroups
        || receipt.retainedBytes > kMaxAdapterMaterialRetainedBytes)
        return false;

    const std::size_t typedCount =
        receipt.typedRange.end - receipt.typedRange.begin;
    const std::size_t rawCount = receipt.rawRange.end - receipt.rawRange.begin;
    if (receipt.sourceFormat == dx_source_format::DWG) {
        return dwgReadOutcome.attempted && dwgReadOutcome.operationSucceeded
            && dwgReadOutcome.sourceVersion == receipt.sourceVersion
            && rawCount == 0u && receipt.rawCallbacks == 0u
            && receipt.rawGroupCount == 0u && receipt.retainedBytes == 0u;
    }
    if (receipt.sourceFormat != dx_source_format::DXF
        || !dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
        || !dxfReadOutcome.operationSucceeded
        || dxfReadOutcome.sourceVersion != receipt.sourceVersion
        || rawCount != typedCount || receipt.rawCallbacks != rawCount)
        return false;

    try {
        std::unordered_map<std::uint32_t, std::uint32_t> expectedOwners;
        expectedOwners.reserve(typedCount);
        for (const DRW_Material& material : materials) {
            if (material.handle == 0 || material.handle == DRW::NoHandle
                || material.parentHandle == 0
                || material.parentHandle == DRW::NoHandle
                || !expectedOwners.emplace(material.handle,
                                           material.parentHandle).second)
                return false;
        }
        if (expectedOwners.size() != rawCount)
            return false;

        for (const DRW_RawDxfObject& raw : rawMaterialObjects) {
            if (!sameAsciiName(raw.name, "MATERIAL")
                || raw.m_version != receipt.sourceVersion
                || raw.handle == 0 || raw.handle == DRW::NoHandle
                || raw.parentHandle == 0
                || raw.parentHandle == DRW::NoHandle
                || (raw.hasRawValues
                    && raw.rawValues.size() != raw.groups.size()))
                return false;
            const auto typed = expectedOwners.find(raw.handle);
            if (typed == expectedOwners.end()
                || typed->second != raw.parentHandle)
                return false;
            expectedOwners.erase(typed);
        }
        return expectedOwners.empty();
    } catch (...) {
        return false;
    }
}

bool dx_data::hasSingleSuccessfulModelDocViewStyleImport() const {
    const dx_modelDocViewStyleImportReceipt& receipt =
        modelDocViewStyleImport;
    const auto rangeMatches = [](const dx_importedRecordRange& range,
                                 std::size_t size) {
        return range.begin == 0u && range.end == size;
    };
    if (!receipt.successful || importGeneration != 1u
        || receipt.generation != importGeneration
        || receipt.sourceVersion == DRW::UNKNOWNV
        || sourceFormat != receipt.sourceFormat
        || sourceVersion != receipt.sourceVersion
        || !rangeMatches(receipt.detailRange, detailViewStyles.size())
        || !rangeMatches(receipt.sectionRange, sectionViewStyles.size())
        || !rangeMatches(receipt.rawDetailRange, rawDetailViewStyles.size())
        || !rangeMatches(receipt.rawSectionRange, rawSectionViewStyles.size())
        || receipt.resourceLimitExceeded || receipt.captureFailed
        || receipt.typedResourceLimitExceeded || receipt.typedCaptureFailed
        || modelDocViewStyleTypedResourceLimitExceeded
        || modelDocViewStyleTypedCaptureFailed
        || detailViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || sectionViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || modelDocViewStyleTypedRetainedRecords
            > kMaxAdapterModelDocViewStyleRecords
        || modelDocViewStyleTypedRetainedItems
            > kMaxAdapterModelDocViewStyleTypedItems
        || modelDocViewStyleTypedRetainedBytes
            > kMaxAdapterModelDocViewStyleRetainedBytes
        || rawDetailViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || rawSectionViewStyles.size() > kMaxAdapterModelDocViewStyleRecords
        || receipt.rawGroupCount > kMaxAdapterModelDocViewStyleRawGroups
        || receipt.retainedBytes > kMaxAdapterModelDocViewStyleRetainedBytes)
        return false;

    const std::size_t typedCount = detailViewStyles.size()
        + sectionViewStyles.size();
    const std::size_t rawCount = rawDetailViewStyles.size()
        + rawSectionViewStyles.size();
    if (modelDocViewStyleTypedRetainedRecords != typedCount
        || receipt.typedCallbacks != typedCount
        || receipt.typedItemCount != modelDocViewStyleTypedRetainedItems
        || receipt.typedRetainedBytes
            != modelDocViewStyleTypedRetainedBytes)
        return false;
    if (receipt.sourceFormat == dx_source_format::DWG) {
        return dwgReadOutcome.attempted && dwgReadOutcome.operationSucceeded
            && dwgReadOutcome.sourceVersion == receipt.sourceVersion
            && receipt.nameAssociationsResolved
            && receipt.dictionaryRange.begin
                <= receipt.dictionaryRange.end
            && receipt.dictionaryRange.end == dictionaries.size()
            && rawCount == 0u && receipt.rawCallbacks == 0u
            && receipt.rawGroupCount == 0u && receipt.retainedBytes == 0u;
    }
    if (receipt.sourceFormat != dx_source_format::DXF
        || !dxfReadOutcome.attempted || !dxfReadOutcome.readReturned
        || !dxfReadOutcome.operationSucceeded
        || dxfReadOutcome.sourceVersion != receipt.sourceVersion
        || rawCount != typedCount || receipt.rawCallbacks != rawCount)
        return false;

    try {
        std::unordered_map<std::uint32_t, std::uint32_t> detailOwners;
        std::unordered_map<std::uint32_t, std::uint32_t> sectionOwners;
        detailOwners.reserve(detailViewStyles.size());
        sectionOwners.reserve(sectionViewStyles.size());
        const auto addTyped = [](const auto& records, auto& owners) {
            for (const auto& record : records) {
                if (record.handle == 0 || record.handle == DRW::NoHandle
                    || record.parentHandle == 0
                    || record.parentHandle == DRW::NoHandle
                    || !owners.emplace(record.handle,
                                       record.parentHandle).second)
                    return false;
            }
            return true;
        };
        if (!addTyped(detailViewStyles, detailOwners)
            || !addTyped(sectionViewStyles, sectionOwners))
            return false;

        const auto matchesRaw = [&receipt](
                const auto& rawRecords, auto& owners,
                const char* canonicalName, const char* aliasName) {
            for (const DRW_RawDxfObject& raw : rawRecords) {
                if ((!sameAsciiName(raw.name, canonicalName)
                        && !sameAsciiName(raw.name, aliasName))
                    || raw.m_version != receipt.sourceVersion
                    || !visualStyleRawIdentityMatches(raw))
                    return false;
                const auto typed = owners.find(raw.handle);
                if (typed == owners.end()
                    || typed->second != raw.parentHandle)
                    return false;
                owners.erase(typed);
            }
            return owners.empty();
        };
        return matchesRaw(rawDetailViewStyles, detailOwners,
                          "DETAILVIEWSTYLE", "ACDBDETAILVIEWSTYLE")
            && matchesRaw(rawSectionViewStyles, sectionOwners,
                          "SECTIONVIEWSTYLE", "ACDBSECTIONVIEWSTYLE");
    } catch (...) {
        return false;
    }
}

bool dx_data::resolveDwgModelDocViewStyleNames() {
    dx_modelDocViewStyleImportReceipt& receipt = modelDocViewStyleImport;
    receipt.nameAssociationsResolved = false;
    if (sourceFormat != dx_source_format::DWG
        || importGeneration == 0u || receipt.generation != importGeneration
        || sourceVersion == DRW::UNKNOWNV
        || !dwgReadOutcome.attempted || !dwgReadOutcome.operationSucceeded
        || dwgReadOutcome.sourceVersion != sourceVersion
        || receipt.detailRange.begin > detailViewStyles.size()
        || receipt.sectionRange.begin > sectionViewStyles.size()
        || receipt.dictionaryRange.begin > dictionaries.size())
        return false;

    receipt.dictionaryRange.end = dictionaries.size();
    const std::size_t detailEnd = detailViewStyles.size();
    const std::size_t sectionEnd = sectionViewStyles.size();
    if (receipt.detailRange.begin == detailEnd
        && receipt.sectionRange.begin == sectionEnd) {
        receipt.nameAssociationsResolved = true;
        return true;
    }

    if (!associativeDxfImport.namedObjectDictionaryCallbackSeen
        || associativeDxfImport.namedObjectDictionaryCallbackAmbiguous
        || !hasNamedObjectDictionary
        || namedObjectDictionary.handle == 0
        || namedObjectDictionary.handle == DRW::NoHandle
        || !namedObjectDictionary.hasCompleteDwgEntries())
        return false;

    struct StyleNameAssignment {
        DRW_TableEntry* style{nullptr};
        const std::string* name{nullptr};
    };
    try {
        std::unordered_map<std::uint32_t, const DRW_Dictionary*>
            dictionariesByHandle;
        std::unordered_set<std::uint32_t> ambiguousDictionaryHandles;
        const std::size_t dictionaryCount = receipt.dictionaryRange.end
            - receipt.dictionaryRange.begin;
        dictionariesByHandle.reserve(dictionaryCount);
        std::size_t dictionaryIndex = 0u;
        for (const DRW_Dictionary& dictionary : dictionaries) {
            if (dictionaryIndex++ < receipt.dictionaryRange.begin)
                continue;
            if (dictionary.handle == 0
                || dictionary.handle == DRW::NoHandle)
                continue;
            const auto inserted = dictionariesByHandle.emplace(
                dictionary.handle, &dictionary);
            if (!inserted.second)
                ambiguousDictionaryHandles.insert(dictionary.handle);
        }

        std::vector<StyleNameAssignment> assignments;
        assignments.reserve((detailEnd - receipt.detailRange.begin)
                           + (sectionEnd - receipt.sectionRange.begin));
        std::unordered_set<std::uint32_t> styleHandles;
        styleHandles.reserve(assignments.capacity());
        std::unordered_set<std::uint32_t> childDictionaryHandles;
        childDictionaryHandles.reserve(2u);

        const auto resolveFamily = [&](const char* rootKey,
                                       auto& styles,
                                       std::size_t begin) {
            const std::size_t styleCount = styles.size() - begin;
            std::size_t styleIndex = 0u;
            if (styleCount == 0u)
                return true;

            const DRW_Dictionary::Entry* rootEntry = nullptr;
            std::size_t rootMatches = 0u;
            for (const DRW_Dictionary::Entry& entry :
                    namedObjectDictionary.m_entries) {
                if (!sameAsciiName(entry.m_name, rootKey))
                    continue;
                rootEntry = &entry;
                ++rootMatches;
            }
            if (rootMatches != 1u || rootEntry == nullptr
                || rootEntry->m_handle == 0
                || rootEntry->m_handle == DRW::NoHandle
                || std::count_if(namedObjectDictionary.m_entries.begin(),
                                 namedObjectDictionary.m_entries.end(),
                    [rootEntry](const DRW_Dictionary::Entry& entry) {
                        return entry.m_handle == rootEntry->m_handle;
                    }) != 1)
                return false;

            const std::uint32_t dictionaryHandle = rootEntry->m_handle;
            const auto dictionary = dictionariesByHandle.find(
                dictionaryHandle);
            if (dictionaryHandle == namedObjectDictionary.handle
                || styleHandles.count(dictionaryHandle) != 0u
                || dictionary == dictionariesByHandle.end()
                || ambiguousDictionaryHandles.count(dictionaryHandle) != 0u
                || dictionary->second == nullptr
                || dictionary->second->parentHandle
                    != namedObjectDictionary.handle
                || !dictionary->second->hasCompleteDwgEntries()
                || !childDictionaryHandles.insert(dictionaryHandle).second)
                return false;

            std::unordered_set<std::uint32_t> targetHandles;
            targetHandles.reserve(styleCount);
            styleIndex = 0u;
            for (const auto& style : styles) {
                if (styleIndex++ < begin)
                    continue;
                if (style.handle == 0 || style.handle == DRW::NoHandle
                    || style.handle == namedObjectDictionary.handle
                    || childDictionaryHandles.count(style.handle) != 0u
                    || style.parentHandle != dictionaryHandle
                    || !styleHandles.insert(style.handle).second
                    || !targetHandles.insert(style.handle).second)
                    return false;
            }

            struct EntryTarget {
                const std::string* name{nullptr};
                std::size_t matches{0u};
            };
            std::unordered_map<std::uint32_t, EntryTarget> namesByHandle;
            namesByHandle.reserve(styleCount);
            for (const DRW_Dictionary::Entry& entry :
                    dictionary->second->m_entries) {
                const auto target = targetHandles.find(entry.m_handle);
                if (target == targetHandles.end())
                    continue;
                EntryTarget& mapping = namesByHandle[entry.m_handle];
                if (mapping.matches++ == 0u)
                    mapping.name = &entry.m_name;
            }

            std::vector<const std::string*> resolvedNames;
            resolvedNames.reserve(styleCount);
            styleIndex = 0u;
            for (auto& style : styles) {
                if (styleIndex++ < begin)
                    continue;
                const auto mapping = namesByHandle.find(style.handle);
                if (mapping == namesByHandle.end()
                    || mapping->second.matches != 1u
                    || mapping->second.name == nullptr
                    || mapping->second.name->empty()
                    || (!style.name.empty()
                        && style.name != *mapping->second.name))
                    return false;
                resolvedNames.push_back(mapping->second.name);
                assignments.push_back({&style, mapping->second.name});
            }
            const auto lessAsciiName = [](const std::string* left,
                                          const std::string* right) {
                const std::size_t shared =
                    std::min(left->size(), right->size());
                for (std::size_t index = 0u; index < shared; ++index) {
                    unsigned char a = static_cast<unsigned char>((*left)[index]);
                    unsigned char b = static_cast<unsigned char>((*right)[index]);
                    if (a >= 'a' && a <= 'z')
                        a = static_cast<unsigned char>(a - 'a' + 'A');
                    if (b >= 'a' && b <= 'z')
                        b = static_cast<unsigned char>(b - 'a' + 'A');
                    if (a != b)
                        return a < b;
                }
                return left->size() < right->size();
            };
            std::sort(resolvedNames.begin(), resolvedNames.end(),
                      lessAsciiName);
            for (std::size_t index = 1u; index < resolvedNames.size(); ++index) {
                if (sameAsciiName(*resolvedNames[index - 1u],
                                  *resolvedNames[index]))
                    return false;
            }
            return true;
        };

        if (!resolveFamily("ACAD_DETAILVIEWSTYLE", detailViewStyles,
                           receipt.detailRange.begin)
            || !resolveFamily("ACAD_SECTIONVIEWSTYLE", sectionViewStyles,
                              receipt.sectionRange.begin))
            return false;

        std::size_t additionalNameBytes = 0u;
        std::size_t newNameCount = 0u;
        for (const StyleNameAssignment& assignment : assignments) {
            if (assignment.style == nullptr || assignment.name == nullptr)
                return false;
            if (assignment.style->name.empty()) {
                if (!addAssociativeRetainedBytes(assignment.name->size(),
                                                 additionalNameBytes))
                    return false;
                ++newNameCount;
            }
        }
        if (modelDocViewStyleTypedRetainedBytes
                > kMaxAdapterModelDocViewStyleRetainedBytes
            || additionalNameBytes
                > kMaxAdapterModelDocViewStyleRetainedBytes
                    - modelDocViewStyleTypedRetainedBytes)
            return false;

        std::vector<std::string> preparedNames;
        std::vector<std::size_t> preparedNameAssignments;
        preparedNames.reserve(newNameCount);
        preparedNameAssignments.reserve(newNameCount);
        for (std::size_t index = 0u; index < assignments.size(); ++index) {
            if (assignments[index].style->name.empty()) {
                preparedNames.push_back(*assignments[index].name);
                preparedNameAssignments.push_back(index);
            }
        }
        for (std::size_t index = 0u; index < preparedNames.size(); ++index) {
            const std::size_t assignmentIndex =
                preparedNameAssignments[index];
            assignments[assignmentIndex].style->name =
                std::move(preparedNames[index]);
        }
        modelDocViewStyleTypedRetainedBytes += additionalNameBytes;
        receipt.typedRetainedBytes = modelDocViewStyleTypedRetainedBytes;
        receipt.nameAssociationsResolved = true;
        return true;
    } catch (...) {
        return false;
    }
}

bool dx_data::hasClosedModelDocViewStyleResourceReferences() const {
    if (!hasSingleSuccessfulModelDocViewStyleImport())
        return false;

    constexpr int kLinetype = 0;
    constexpr int kBlockRecord = 1;
    constexpr int kTextStyle = 2;
    try {
        std::unordered_map<std::uint32_t, std::size_t> lineTypeTargets;
        std::unordered_map<std::uint32_t, std::size_t> blockRecordTargets;
        std::unordered_map<std::uint32_t, std::size_t> textStyleTargets;
        const auto addTarget = [](auto& targets, std::uint32_t handle) {
            if (handle != 0 && handle != DRW::NoHandle)
                ++targets[handle];
        };
        for (const DRW_LType& lineType : lineTypes)
            addTarget(lineTypeTargets, lineType.handle);
        for (const DRW_Block_Record& record : blockRecords)
            addTarget(blockRecordTargets, record.handle);
        for (const DRW_Textstyle& textStyle : textStyles)
            addTarget(textStyleTargets, textStyle.handle);

        const auto count = [](const auto& targets, std::uint32_t handle) {
            const auto found = targets.find(handle);
            return found == targets.end() ? 0u : found->second;
        };
        const auto hasUniqueTarget = [&](std::uint32_t handle,
                                         int expectedKind) {
            if (handle == 0)
                return true;
            if (handle == DRW::NoHandle)
                return false;
            const std::size_t lineTypeCount = count(lineTypeTargets, handle);
            const std::size_t blockRecordCount =
                count(blockRecordTargets, handle);
            const std::size_t textStyleCount = count(textStyleTargets, handle);
            const std::size_t total = lineTypeCount + blockRecordCount
                + textStyleCount;
            const std::size_t expected = expectedKind == kLinetype
                ? lineTypeCount : expectedKind == kBlockRecord
                    ? blockRecordCount : textStyleCount;
            return total == 1u && expected == 1u;
        };

        for (const DRW_DetailViewStyle& style : detailViewStyles) {
            if (!hasUniqueTarget(style.m_identifierStyleHandle, kTextStyle)
                || !hasUniqueTarget(style.m_arrowSymbolHandle, kBlockRecord)
                || !hasUniqueTarget(style.m_boundaryLineTypeHandle, kLinetype)
                || !hasUniqueTarget(style.m_viewLabelTextStyleHandle,
                                    kTextStyle)
                || !hasUniqueTarget(style.m_connectionLineTypeHandle,
                                    kLinetype)
                || !hasUniqueTarget(style.m_borderLineTypeHandle, kLinetype))
                return false;
        }
        for (const DRW_SectionViewStyle& style : sectionViewStyles) {
            if (!hasUniqueTarget(style.m_identifierStyleHandle, kTextStyle)
                || !hasUniqueTarget(style.m_arrowStartSymbolHandle,
                                    kBlockRecord)
                || !hasUniqueTarget(style.m_arrowEndSymbolHandle,
                                    kBlockRecord)
                || !hasUniqueTarget(style.m_planeLineTypeHandle, kLinetype)
                || !hasUniqueTarget(style.m_bendLineTypeHandle, kLinetype)
                || !hasUniqueTarget(style.m_viewLabelTextStyleHandle,
                                    kTextStyle))
                return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

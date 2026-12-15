namespace {

#line 1346 "dx_iface/part_00.inc"
bool hasCompleteAc1024DynamicBlockGraphSet(
        const dx_data& data, bool debug = false) noexcept {
    const auto fail = [debug](int line) noexcept {
        if (debug)
            std::cerr << "  AC1024 dynamic graph-set check failed at line "
                      << line << '\n';
        return false;
    };
    const bool dxfSource = data.sourceFormat == dx_source_format::DXF;
    const bool supportedSource =
        data.sourceFormat == dx_source_format::DWG
        || (dxfSource && hasCompleteDxfAssociativeCarrierPairs(data)
            && hasCompleteDxfDynamicBlockCarrierPairs(data));
    if (!supportedSource
        || data.sourceVersion != DRW::AC1024
        || data.dynamicBlockCaptureFailed
        || data.acdsHistoryDwgFrameCaptureFailed
        || data.dynamicBlockObjects.empty()
        || data.dynamicBlockObjects.size() > kMaxAdapterDynamicBlockRecords
        || data.dictionaries.size() > kMaxAdapterDynamicBlockRecords
        || data.blockRecords.size() > kMaxAdapterDynamicBlockRecords
        || data.evaluationGraphs.empty()
        || data.evaluationGraphs.size() > kMaxAdapterDynamicBlockRecords)
        return fail(__LINE__);
    try {
        const std::vector<DRW_AssociativeObject>* associativeSource =
            dxfSource ? &data.associativeObjects
                      : &data.dwgAssociativeObjects;
        std::unordered_map<std::uint32_t, const DRW_DynamicBlockObject*>
            objects;
        std::unordered_map<std::uint32_t, const DRW_AssociativeObject*>
            associative;
        std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*> graphs;
        std::unordered_map<std::uint32_t, std::uint32_t> ownerByGraph;
        std::unordered_map<std::uint32_t,
            std::unordered_set<std::uint32_t>> expressionsByGraph;
        objects.reserve(data.dynamicBlockObjects.size());
        associative.reserve(associativeSource->size());
        graphs.reserve(data.evaluationGraphs.size());
        ownerByGraph.reserve(data.evaluationGraphs.size());
        expressionsByGraph.reserve(data.evaluationGraphs.size());
        for (const DRW_DynamicBlockObject& object :
             data.dynamicBlockObjects) {
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !objects.emplace(object.handle, &object).second
                || !object.m_bodyFullyDecoded)
                return fail(__LINE__);
        }
        for (const DRW_AssociativeObject& object : *associativeSource)
            if (object.handle == 0u || object.handle == DRW::NoHandle
                || !associative.emplace(object.handle, &object).second)
                return fail(__LINE__);
        for (const DRW_EvaluationGraph& graph : data.evaluationGraphs)
            if (graph.handle == 0u || graph.handle == DRW::NoHandle
                || !graphs.emplace(graph.handle, &graph).second)
                return fail(__LINE__);

        std::size_t ownerCount = 0u;
        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            bool hasEnhancedBlock = false;
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries)
                hasEnhancedBlock = hasEnhancedBlock
                    || layoutSymbolKey(entry.m_name) == "ACAD_ENHANCEDBLOCK";
            if (!hasEnhancedBlock)
                continue;
            if (!hasAc1024DynamicBlockOwnerDictionary(
                    data, dictionary.handle, debug))
                return fail(__LINE__);
            const auto graphEntry = std::find_if(
                dictionary.m_entries.begin(), dictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return layoutSymbolKey(entry.m_name)
                        == "ACAD_ENHANCEDBLOCK";
                });
            if (graphEntry == dictionary.m_entries.end()
                || !ownerByGraph.emplace(
                    graphEntry->m_handle, dictionary.handle).second)
                return fail(__LINE__);
            ++ownerCount;
        }
        if (ownerCount == 0u || ownerCount != graphs.size()
            || ownerByGraph.size() != graphs.size())
            return fail(__LINE__);

        std::size_t graphExpressionCount = 0u;
        for (const auto& item : graphs) {
            const DRW_EvaluationGraph& graph = *item.second;
            const auto owner = ownerByGraph.find(graph.handle);
            if (owner == ownerByGraph.end()
                || graph.parentHandle != owner->second
                || graph.m_nodes.empty())
                return fail(__LINE__);
            auto& expressionHandles = expressionsByGraph[graph.handle];
            expressionHandles.reserve(graph.m_nodes.size());
            for (const DRW_EvaluationGraphNode& node : graph.m_nodes) {
                const auto object = objects.find(node.m_expressionHandle);
                if (node.m_expressionHandle == 0u
                    || node.m_expressionHandle == DRW::NoHandle
                    || node.m_nextNodeIndex < 0
                    || object == objects.end()
                    || object->second->parentHandle != graph.handle
                    || object->second->m_kind
                        == DRW_DynamicBlockObject::Kind::PurgePreventer
                    || object->second->m_kind
                        == DRW_DynamicBlockObject::Kind::ParameterDependencyBody
                    || object->second->m_nodeId
                        != static_cast<std::uint32_t>(node.m_nextNodeIndex)
                    || !expressionHandles.insert(node.m_expressionHandle).second)
                    return fail(__LINE__);
                ++graphExpressionCount;
            }
        }

        std::size_t dependencyBodyCount = 0u;
        std::size_t purgeCount = 0u;
        for (const DRW_DynamicBlockObject& object :
             data.dynamicBlockObjects) {
            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::PurgePreventer) {
                const bool rooted = std::any_of(
                    data.dictionaries.begin(), data.dictionaries.end(),
                    [&object](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == object.parentHandle
                            && std::any_of(dictionary.m_entries.begin(),
                                dictionary.m_entries.end(),
                                [&object](const DRW_Dictionary::Entry& entry) {
                                    return layoutSymbolKey(entry.m_name)
                                            == "ACDBDYNAMICBLOCKROUNDTRIPPURGEPREVENTER"
                                        && entry.m_handle == object.handle;
                                });
                    });
                if (!rooted
                    || (dxfSource
                        ? object.m_purgeBlockHandle != 0u
                        : (object.m_purgeBlockHandle == 0u
                            || object.m_purgeBlockHandle == DRW::NoHandle))
                    || object.parentHandle == 0u
                    || object.parentHandle == DRW::NoHandle)
                    return fail(__LINE__);
                ++purgeCount;
                continue;
            }
            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::ParameterDependencyBody) {
                const auto owner = associative.find(object.parentHandle);
                if (owner == associative.end()
                    || owner->second->m_recordName != "ACDBASSOCDEPENDENCY"
                    || owner->second->m_dependencyBodyHandle != object.handle)
                    return fail(__LINE__);
                ++dependencyBodyCount;
                continue;
            }
            const auto graph = graphs.find(object.parentHandle);
            const auto expressions = expressionsByGraph.find(
                object.parentHandle);
            if (graph == graphs.end() || expressions == expressionsByGraph.end()
                || expressions->second.count(object.handle) != 1u)
                return fail(__LINE__);
        }
        return graphExpressionCount + dependencyBodyCount + purgeCount
                == data.dynamicBlockObjects.size()
            && graphExpressionCount > 0u && purgeCount == ownerCount;
    } catch (...) {
        return fail(__LINE__);
    }
}

bool hasClosedDynamicBlockOutputProfile(const dx_data& data,
                                        bool debug = false) noexcept {
    if (data.dynamicBlockObjects.empty())
        return true;
    if ((data.sourceFormat == dx_source_format::DXF
            && !hasCompleteDxfDynamicBlockCarrierPairs(data))
        || (data.sourceFormat != dx_source_format::DXF
            && data.sourceFormat != dx_source_format::DWG)
        || data.dynamicBlockObjects.size() > kMaxAdapterDynamicBlockRecords
        || data.dictionaries.size() > kMaxAdapterDynamicBlockRecords
        || data.blockRecords.size() > kMaxAdapterDynamicBlockRecords)
        return false;
    if (hasCompleteAc1024TitleBlockVisibilityProfile(data))
        return true;
    if (hasCompleteAc1024DynamicBlockGraphSet(data, debug))
        return true;

    try {
        std::unordered_map<std::uint32_t, const DRW_Dictionary*> dictionaries;
        std::unordered_map<std::uint32_t, const DRW_Block_Record*> blocks;
        std::unordered_map<std::uint32_t, const DRW_EvaluationGraph*> graphs;
        std::unordered_map<std::uint32_t,
            const DRW_DynamicBlockObject*> objects;
        std::unordered_set<std::uint32_t> objectHandles;
        std::unordered_set<std::uint32_t> matchedDictionaries;
        std::unordered_map<std::uint32_t, std::size_t> gripCountsByGraph;
        std::unordered_map<std::uint32_t, std::uint32_t>
            graphByOwnerDictionary;
        dictionaries.reserve(data.dictionaries.size());
        blocks.reserve(data.blockRecords.size());
        graphs.reserve(data.evaluationGraphs.size());
        objects.reserve(data.dynamicBlockObjects.size());
        objectHandles.reserve(data.dynamicBlockObjects.size());
        matchedDictionaries.reserve(data.dynamicBlockObjects.size());
        gripCountsByGraph.reserve(data.evaluationGraphs.size());
        graphByOwnerDictionary.reserve(data.evaluationGraphs.size());

        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            if (dictionary.handle == 0
                || dictionary.handle == DRW::NoHandle
                || !dictionaries.emplace(dictionary.handle, &dictionary).second)
                return false;
        }
        for (const DRW_Block_Record& block : data.blockRecords) {
            if (block.handle == 0 || block.handle == DRW::NoHandle
                || !blocks.emplace(block.handle, &block).second)
                return false;
        }
        for (const DRW_EvaluationGraph& graph : data.evaluationGraphs) {
            if (graph.handle == 0 || graph.handle == DRW::NoHandle
                || !graphs.emplace(graph.handle, &graph).second)
                return false;
        }

        for (const DRW_DynamicBlockObject& object : data.dynamicBlockObjects) {
            if (object.handle == 0 || object.handle == DRW::NoHandle
                || !objectHandles.insert(object.handle).second
                || !objects.emplace(object.handle, &object).second)
                return false;

            if (object.m_kind
                    == DRW_DynamicBlockObject::Kind::PurgePreventer) {
                if (object.m_recordName
                        != "ACDB_DYNAMICBLOCKPURGEPREVENTER_VERSION"
                    || !object.m_bodyFullyDecoded
                    || object.m_purgeFlag
                        > static_cast<std::uint16_t>(
                            std::numeric_limits<std::int16_t>::max())
                    || object.parentHandle == 0
                    || object.parentHandle == DRW::NoHandle
                    || object.m_purgeBlockHandle == 0
                    || object.m_purgeBlockHandle == DRW::NoHandle
                    || object.xDictHandle != 0 || !object.appData.empty()
                    || !object.extData.empty()
                    || object.reactorHandles.size() != 1u
                    || object.reactorHandles.front() != object.parentHandle)
                    return false;

                const auto dictionary = dictionaries.find(object.parentHandle);
                const auto block = blocks.find(object.m_purgeBlockHandle);
                if (dictionary == dictionaries.end() || block == blocks.end())
                    return false;
                const DRW_Dictionary& owner = *dictionary->second;
                if (owner.parentHandle != object.m_purgeBlockHandle
                    || owner.xDictHandle != 0 || owner.hardOwner != 1
                    || owner.cloning < 0
                    || owner.cloning > std::numeric_limits<std::int16_t>::max()
                    || !owner.appData.empty() || !owner.extData.empty()
                    || !owner.reactorHandles.empty()
                    || !owner.hasCompleteDwgEntries()
                    || !owner.hasCompleteDxfEntries()
                    || owner.m_entries.size() != 1u
                    || owner.m_entries.front().m_name
                        != "AcDbDynamicBlockRoundTripPurgePreventer"
                    || owner.m_entries.front().m_handle != object.handle
                    || block->second->xDictHandle != owner.handle
                    || !matchedDictionaries.insert(owner.handle).second)
                    return false;
                continue;
            }

            const bool gripLocationNoValue = object.m_valueCode == -9999
                && !object.m_hasValueDouble && object.m_valueDouble == 0.0;
            const bool gripLocationDoubleValue = object.m_valueCode == 40
                && object.m_hasValueDouble
                && std::isfinite(object.m_valueDouble);
            if (object.m_kind
                    != DRW_DynamicBlockObject::Kind::GripLocationComponent
                || object.m_recordName != "BLOCKGRIPLOCATIONCOMPONENT"
                || data.sourceVersion != DRW::AC1024
                || !object.m_bodyFullyDecoded || !object.m_evalExprParsed
                || object.m_major != 29u || object.m_minor != 2u
                || (!gripLocationNoValue && !gripLocationDoubleValue)
                || object.m_valueHandle != 0
                || object.m_gripExpr.empty()
                || object.m_gripExpr.size()
                    > DRW::kMaxDxfBinaryPayloadBytes
                || (object.m_parentId != 0u
                    && object.m_parentId
                        != std::numeric_limits<std::uint32_t>::max())
                || object.parentHandle == 0
                || object.parentHandle == DRW::NoHandle
                || object.xDictHandle != 0 || !object.appData.empty()
                || !object.extData.empty() || !object.reactorHandles.empty())
                return false;

            const auto graph = graphs.find(object.parentHandle);
            if (graph == graphs.end())
                return false;
            const DRW_EvaluationGraph& expressionGraph = *graph->second;
            const auto ownerDictionary =
                dictionaries.find(expressionGraph.parentHandle);
            if (ownerDictionary == dictionaries.end())
                return false;
            const DRW_Dictionary& owner = *ownerDictionary->second;
            const auto block = blocks.find(owner.parentHandle);
            if (owner.parentHandle == 0 || owner.parentHandle == DRW::NoHandle
                || owner.xDictHandle != 0 || owner.hardOwner != 1
                || owner.cloning < 0
                || owner.cloning > std::numeric_limits<std::int16_t>::max()
                || !owner.appData.empty() || !owner.extData.empty()
                || !owner.reactorHandles.empty()
                || !owner.hasCompleteDwgEntries()
                || !owner.hasCompleteDxfEntries()
                || owner.m_entries.size() != 1u
                || owner.m_entries.front().m_name != "ACAD_ENHANCEDBLOCK"
                || owner.m_entries.front().m_handle != expressionGraph.handle
                || block == blocks.end()
                || block->second->xDictHandle != owner.handle)
                return false;
            const auto graphOwner = graphByOwnerDictionary.emplace(
                owner.handle, expressionGraph.handle);
            if (!graphOwner.second
                && graphOwner.first->second != expressionGraph.handle)
                return false;
            ++gripCountsByGraph[expressionGraph.handle];
        }

        if (graphs.size() != gripCountsByGraph.size())
            return false;
        for (const auto& item : gripCountsByGraph) {
            const auto graph = graphs.find(item.first);
            if (graph == graphs.end()
                || graph->second->m_nodes.size() != item.second)
                return false;
            std::unordered_set<std::uint32_t> expressionHandles;
            expressionHandles.reserve(item.second);
            for (const DRW_EvaluationGraphNode& node : graph->second->m_nodes) {
                const auto expression = objects.find(node.m_expressionHandle);
                if (node.m_expressionHandle == 0
                    || node.m_expressionHandle == DRW::NoHandle
                    || node.m_nextNodeIndex < 0
                    || expression == objects.end()
                    || expression->second->m_kind
                        != DRW_DynamicBlockObject::Kind::GripLocationComponent
                    || expression->second->parentHandle != item.first
                    || expression->second->m_nodeId
                        != static_cast<std::uint32_t>(node.m_nextNodeIndex)
                    || !expressionHandles.insert(node.m_expressionHandle).second)
                    return false;
            }
        }

        for (const DRW_Dictionary& dictionary : data.dictionaries) {
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                if (entry.m_name
                        == "AcDbDynamicBlockRoundTripPurgePreventer"
                    && matchedDictionaries.count(dictionary.handle) == 0u)
                    return false;
                if (entry.m_name == "ACAD_ENHANCEDBLOCK"
                    && graphByOwnerDictionary.count(dictionary.handle) == 0u)
                    return false;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool estimateCellStyleMapTypedBytes(const DRW_CellStyleMap& styleMap,
                                    std::size_t& estimate,
                                    std::size_t& itemCount) noexcept;
bool estimateDictionaryTypedBytes(const DRW_Dictionary& dictionary,
                                  std::size_t& estimate,
                                  std::size_t& itemCount) noexcept;
bool estimateMaterialTypedBytes(const DRW_Material& material,
                                std::size_t& estimate) noexcept;
bool addStringPayloadBytes(const UTF8STRING& value, std::size_t& total) noexcept;
bool addImageDefinitionRetainedBytes(const DRW_ImageDef& definition, std::size_t& estimate) noexcept;

bool retainedDoubleEqual(double lhs, double rhs) noexcept {
    return std::memcmp(&lhs, &rhs, sizeof(double)) == 0;
}

bool visualStyleModelEqual(const DRW_VisualStyle& lhs,
                           const DRW_VisualStyle& rhs,
                           DRW::Version version) noexcept;

bool retainedVariantEqual(const DRW_Variant& lhs,
                          const DRW_Variant& rhs) noexcept {
    const auto* leftColor = lhs.dwgCmColorValue();
    const auto* rightColor = rhs.dwgCmColorValue();
    if (lhs.code() != rhs.code() || lhs.type() != rhs.type()
        || lhs.isLayerRef() != rhs.isLayerRef()
        || (leftColor == nullptr) != (rightColor == nullptr))
        return false;
    if (leftColor != nullptr
        && (leftColor->method != rightColor->method
            || leftColor->flags != rightColor->flags
            || leftColor->index != rightColor->index
            || leftColor->rgb24 != rightColor->rgb24
            || leftColor->hasRgbColor != rightColor->hasRgbColor
            || leftColor->colorName != rightColor->colorName
            || leftColor->bookName != rightColor->bookName
            || leftColor->sourceVersion != rightColor->sourceVersion))
        return false;
    switch (lhs.type()) {
    case DRW_Variant::STRING:
        return lhs.content.s != nullptr && rhs.content.s != nullptr
            && *lhs.content.s == *rhs.content.s;
    case DRW_Variant::INTEGER:
        return lhs.i_val() == rhs.i_val();
    case DRW_Variant::INTEGER64:
        return lhs.i64_val() == rhs.i64_val();
    case DRW_Variant::DOUBLE:
        return retainedDoubleEqual(lhs.d_val(), rhs.d_val());
    case DRW_Variant::COORD: {
        const DRW_Coord* left = lhs.coord();
        const DRW_Coord* right = rhs.coord();
        return left != nullptr && right != nullptr
            && retainedDoubleEqual(left->x, right->x)
            && retainedDoubleEqual(left->y, right->y)
            && retainedDoubleEqual(left->z, right->z);
    }
    case DRW_Variant::BINARY: {
        const std::vector<std::uint8_t>* left = lhs.binary();
        const std::vector<std::uint8_t>* right = rhs.binary();
        return left != nullptr && right != nullptr && *left == *right;
    }
    case DRW_Variant::INVALID:
        return true;
    }
    return false;
}

bool retainedVariantListEqual(const std::list<DRW_Variant>& lhs,
                              const std::list<DRW_Variant>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    auto left = lhs.begin();
    auto right = rhs.begin();
    for (; left != lhs.end(); ++left, ++right) {
        if (!retainedVariantEqual(*left, *right))
            return false;
    }
    return true;
}

bool retainedVariantListsEqual(
    const std::list<std::list<DRW_Variant>>& lhs,
    const std::list<std::list<DRW_Variant>>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    auto left = lhs.begin();
    auto right = rhs.begin();
    for (; left != lhs.end(); ++left, ++right) {
        if (!retainedVariantListEqual(*left, *right))
            return false;
    }
    return true;
}

bool retainedTableStyleColorEqual(const DRW_TableStyleCmcColor& lhs,
                                  const DRW_TableStyleCmcColor& rhs) noexcept {
    return lhs.m_rgb == rhs.m_rgb && lhs.m_name == rhs.m_name
        && lhs.m_bookName == rhs.m_bookName
        && lhs.m_method == rhs.m_method && lhs.m_flags == rhs.m_flags
        && lhs.m_reservedIndex == rhs.m_reservedIndex;
}

bool retainedTableStyleContentEqual(
    const DRW_TableStyleContentFormat& lhs,
    const DRW_TableStyleContentFormat& rhs) noexcept {
    return lhs.m_propertyOverrideFlags == rhs.m_propertyOverrideFlags
        && lhs.m_propertyFlags == rhs.m_propertyFlags
        && lhs.m_valueDataType == rhs.m_valueDataType
        && lhs.m_valueUnitType == rhs.m_valueUnitType
        && lhs.m_valueFormatString == rhs.m_valueFormatString
        && retainedDoubleEqual(lhs.m_rotation, rhs.m_rotation)
        && retainedDoubleEqual(lhs.m_blockScale, rhs.m_blockScale)
        && lhs.m_cellAlignment == rhs.m_cellAlignment
        && lhs.m_contentColor == rhs.m_contentColor
        && retainedTableStyleColorEqual(lhs.m_contentColorCmc,
                                        rhs.m_contentColorCmc)
        && lhs.m_textStyleHandle == rhs.m_textStyleHandle
        && retainedDoubleEqual(lhs.m_textHeight, rhs.m_textHeight);
}

bool retainedTableStyleBorderEqual(const DRW_TableStyleBorder& lhs,
                                   const DRW_TableStyleBorder& rhs) noexcept {
    return lhs.m_edgeFlags == rhs.m_edgeFlags
        && lhs.m_propertyOverrideFlags == rhs.m_propertyOverrideFlags
        && lhs.m_borderType == rhs.m_borderType
        && lhs.m_color == rhs.m_color
        && lhs.m_lineWeight == rhs.m_lineWeight
        && lhs.m_lineTypeHandle == rhs.m_lineTypeHandle
        && lhs.m_visible == rhs.m_visible
        && retainedDoubleEqual(lhs.m_doubleLineSpacing,
                               rhs.m_doubleLineSpacing)
        && retainedTableStyleColorEqual(lhs.m_colorCmc, rhs.m_colorCmc);
}

bool retainedTableStyleBordersEqual(
    const std::vector<DRW_TableStyleBorder>& lhs,
    const std::vector<DRW_TableStyleBorder>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        if (!retainedTableStyleBorderEqual(lhs[index], rhs[index]))
            return false;
    }
    return true;
}

bool retainedCellStyleEqual(const DRW_TableStyleCellStyle& lhs,
                            const DRW_TableStyleCellStyle& rhs,
                            bool compareName = true,
                            bool compareStyleClass = true) noexcept {
    return lhs.m_type == rhs.m_type && lhs.m_hasData == rhs.m_hasData
        && lhs.m_propertyOverrideFlags == rhs.m_propertyOverrideFlags
        && lhs.m_mergeFlags == rhs.m_mergeFlags
        && lhs.m_backgroundColor == rhs.m_backgroundColor
        && retainedTableStyleColorEqual(lhs.m_backgroundColorCmc,
                                        rhs.m_backgroundColorCmc)
        && lhs.m_contentLayout == rhs.m_contentLayout
        && retainedTableStyleContentEqual(lhs.m_contentFormat,
                                          rhs.m_contentFormat)
        && lhs.m_marginOverrideFlags == rhs.m_marginOverrideFlags
        && retainedDoubleEqual(lhs.m_verticalMargin, rhs.m_verticalMargin)
        && retainedDoubleEqual(lhs.m_horizontalMargin,
                               rhs.m_horizontalMargin)
        && retainedDoubleEqual(lhs.m_bottomMargin, rhs.m_bottomMargin)
        && retainedDoubleEqual(lhs.m_rightMargin, rhs.m_rightMargin)
        && retainedDoubleEqual(lhs.m_marginHorizontalSpacing,
                               rhs.m_marginHorizontalSpacing)
        && retainedDoubleEqual(lhs.m_marginVerticalSpacing,
                               rhs.m_marginVerticalSpacing)
        && lhs.m_id == rhs.m_id
        && (!compareStyleClass || lhs.m_styleClass == rhs.m_styleClass)
        && (!compareName || lhs.m_name == rhs.m_name)
        && retainedTableStyleBordersEqual(lhs.m_borders, rhs.m_borders);
}

bool retainedPendingHandleRefsEqual(
        const std::vector<DRW_TableEntry::PendingHandleRef>& lhs,
        const std::vector<DRW_TableEntry::PendingHandleRef>& rhs) noexcept {
    if (lhs.size() != rhs.size())
        return false;
    for (std::size_t index = 0; index < lhs.size(); ++index) {
        const DRW_TableEntry::PendingHandleRef& left = lhs[index];
        const DRW_TableEntry::PendingHandleRef& right = rhs[index];
        if (left.indexInExtData != right.indexInExtData
            || left.handleRef != right.handleRef
            || left.rawHandleRef != right.rawHandleRef
            || left.useRawHandleRef != right.useRawHandleRef)
            return false;
    }
    return true;
}

bool retainedCellStyleMapsEqual(const DRW_CellStyleMap& lhs,
                                const DRW_CellStyleMap& rhs,
                                bool compareCellStyleNames = true,
                                bool compareCellStyleClasses = true,
                                bool ignoreDwgOnlyMetadata = false) noexcept {
    if (lhs.tType != rhs.tType || lhs.handle != rhs.handle
        || lhs.parentHandle != rhs.parentHandle || lhs.name != rhs.name
        || lhs.flags != rhs.flags || lhs.xDictHandle != rhs.xDictHandle
        || lhs.reactorHandles != rhs.reactorHandles
        || (!ignoreDwgOnlyMetadata
            && lhs.reactorCount() != rhs.reactorCount())
        || (!ignoreDwgOnlyMetadata
            && lhs.extensionDictionaryFlag()
                != rhs.extensionDictionaryFlag())
        || lhs.hasDataStorageBinaryData() != rhs.hasDataStorageBinaryData()
        || lhs.hasDwgCommonLinkTail() != rhs.hasDwgCommonLinkTail()
        || !retainedPendingHandleRefsEqual(lhs.pendingAppIdResolutions,
                                           rhs.pendingAppIdResolutions)
        || !retainedPendingHandleRefsEqual(lhs.pendingLayerRefResolutions,
                                           rhs.pendingLayerRefResolutions)
        || !retainedVariantListsEqual(lhs.appData, rhs.appData)
        || lhs.extData.size() != rhs.extData.size()
        || lhs.m_cellStyles.size() != rhs.m_cellStyles.size()
        || lhs.m_subrecordRanges.size() != rhs.m_subrecordRanges.size())
        return false;
    for (std::size_t index = 0; index < lhs.extData.size(); ++index) {
        const DRW_Variant* left = lhs.extData[index];
        const DRW_Variant* right = rhs.extData[index];
        if ((left == nullptr) != (right == nullptr)
            || (left != nullptr && !retainedVariantEqual(*left, *right)))
            return false;
    }
    for (std::size_t index = 0; index < lhs.m_cellStyles.size(); ++index) {
        if (!retainedCellStyleEqual(lhs.m_cellStyles[index],
                                    rhs.m_cellStyles[index],
                                    compareCellStyleNames,
                                    compareCellStyleClasses))
            return false;
    }
    for (std::size_t index = 0; index < lhs.m_subrecordRanges.size();
         ++index) {
        const DRW_DwgSubrecordRange& left = lhs.m_subrecordRanges[index];
        const DRW_DwgSubrecordRange& right = rhs.m_subrecordRanges[index];
        if (left.m_name != right.m_name
            || left.m_startBit != right.m_startBit
            || left.m_bitSize != right.m_bitSize
            || left.m_version != right.m_version
            || left.m_count != right.m_count
            || left.m_parseComplete != right.m_parseComplete)
            return false;
    }
    return true;
}

bool collectCellStyleOverrides(
        const DRW_RawDxfObject& raw,
        const DRW_CellStyleMap& original,
        const DRW_CellStyleMap& edited,
        std::vector<std::pair<std::size_t, std::string>>& nameOverrides,
        std::vector<std::pair<std::size_t, std::int32_t>>& classOverrides) {
    if (original.m_cellStyles.size() != edited.m_cellStyles.size())
        return false;
    const auto isString = [](const DRW_Variant& group, int code,
                             std::string_view expected) {
        return group.code() == code
            && group.type() == DRW_Variant::STRING
            && group.c_str() != nullptr
            && std::string_view(group.c_str()) == expected;
    };
    const auto isInteger = [](const DRW_Variant& group, int code,
                              std::int32_t expected) {
        if (group.code() != code)
            return false;
        if (group.type() == DRW_Variant::INTEGER)
            return group.i_val() == expected;
        if (group.type() == DRW_Variant::INTEGER64)
            return group.i64_val() == expected;
        return false;
    };

    std::size_t styleIndex = 0u;
    std::size_t overrideTextBytes = 0u;
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        if (!isString(raw.groups[index], 1, "CELLSTYLE_BEGIN"))
            continue;
        if (styleIndex >= original.m_cellStyles.size()
            || raw.groups.size() - index < 5u)
            return false;
        const DRW_TableStyleCellStyle& before =
            original.m_cellStyles[styleIndex];
        const DRW_TableStyleCellStyle& after =
            edited.m_cellStyles[styleIndex];
        if (!isInteger(raw.groups[index + 1u], 90, before.m_id)
            || !isInteger(raw.groups[index + 2u], 91, before.m_styleClass)
            || raw.groups[index + 3u].code() != 300
            || raw.groups[index + 3u].type() != DRW_Variant::STRING
            || raw.groups[index + 3u].c_str() == nullptr
            || std::string_view(raw.groups[index + 3u].c_str())
                != before.m_name
            || !isString(raw.groups[index + 4u], 309, "CELLSTYLE_END"))
            return false;
        if (after.m_styleClass < 0 || after.m_styleClass > 2)
            return false;
        if (after.m_styleClass != before.m_styleClass) {
            if (raw.groups[index + 2u].type() != DRW_Variant::INTEGER)
                return false;
            classOverrides.emplace_back(index + 2u, after.m_styleClass);
        }
        if (after.m_name != before.m_name) {
            if (after.m_name.size() > 1024u * 1024u
                || after.m_name.find('\0') != std::string::npos
                || after.m_name.find('\r') != std::string::npos
                || after.m_name.find('\n') != std::string::npos
                || !DRW_TextCodec::isUtf8ScalarText(after.m_name))
                return false;
            const std::size_t retainedTextBytes = after.m_name.size() + 1u;
            if (retainedTextBytes
                > kMaxAdapterCellStyleMapRetainedBytes - overrideTextBytes)
                return false;
            nameOverrides.emplace_back(index + 3u, after.m_name);
            overrideTextBytes += retainedTextBytes;
        }
        ++styleIndex;
        index += 4u;
    }
    return styleIndex == original.m_cellStyles.size();
}

bool retainedRawDxfObjectsEqual(const DRW_RawDxfObject& lhs,
                                const DRW_RawDxfObject& rhs) noexcept {
    if (lhs.name != rhs.name || lhs.handle != rhs.handle
        || lhs.parentHandle != rhs.parentHandle || lhs.hasRawValues != rhs.hasRawValues
        || lhs.m_version != rhs.m_version || lhs.groups.size() != rhs.groups.size()
        || lhs.rawValues != rhs.rawValues)
        return false;
    for (std::size_t index = 0; index < lhs.groups.size(); ++index) {
        if (!retainedVariantEqual(lhs.groups[index], rhs.groups[index]))
            return false;
    }
    return true;
}

// Shared source/live reciprocal association algorithm. Inputs are typed views,
// not reparsed payloads or an editable-container copy. Other graph/space/UCS/
// viewport/name/consumer gates remain with each caller.
template<class Layouts,class Records>
bool reciprocalLayoutAssociations(const Layouts& layouts,const Records& records,std::string& failure) {
    std::map<std::uint32_t, std::uint32_t> associations;
    return dx_layout_associations::resolve(layouts, records,
        dx_layout_associations::Mode::Reciprocal, associations, failure);
}
bool validateNamedObjectRootForExport(const dx_data& data,
                                      const char* rootName,
                                      bool requireRoot = false);

constexpr std::array<std::uint32_t, 22> kFixedDxfHandles{{
    0x1u, 0x2u, 0x3u, 0x5u, 0x6u, 0x7u, 0x8u, 0x9u, 0xAu,
    0xCu, 0xDu, 0x10u, 0x12u, 0x14u, 0x15u, 0x16u,
    0x1Cu, 0x1Du, 0x1Eu, 0x1Fu, 0x20u, 0x21u}};

constexpr bool fixedDxfHandlesAreStrictlySorted() {
    for (std::size_t index = 1; index < kFixedDxfHandles.size(); ++index) {
        if (kFixedDxfHandles[index - 1u] >= kFixedDxfHandles[index])
            return false;
    }
    return true;
}

static_assert(fixedDxfHandlesAreStrictlySorted(),
              "fixed DXF handles must stay unique and sorted");

bool isFixedDxfHandle(std::uint32_t handle) {
    return std::binary_search(kFixedDxfHandles.begin(),
                              kFixedDxfHandles.end(), handle);
}

bool assignRawDxfInteger(DRW_Variant& group, std::int64_t value) {
    if (group.type() != DRW_Variant::INTEGER
        || value < std::numeric_limits<std::int32_t>::min()
        || value > std::numeric_limits<std::int32_t>::max())
        return false;
    group = DRW_Variant(group.code(), static_cast<std::int32_t>(value));
    return true;
}

bool assignRawDxfUnsigned(DRW_Variant& group, std::uint32_t value) {
    const std::int64_t signedValue =
        value <= static_cast<std::uint32_t>(
                     std::numeric_limits<std::int32_t>::max())
            ? static_cast<std::int64_t>(value)
            : static_cast<std::int64_t>(value) - 0x100000000LL;
    return assignRawDxfInteger(group, signedValue);
}

bool assignRawDxfDouble(DRW_Variant& group, double value) {
    if (group.type() != DRW_Variant::DOUBLE || !std::isfinite(value))
        return false;
    group = DRW_Variant(group.code(), value);
    return true;
}

bool assignRawDxfString(DRW_Variant& group, const UTF8STRING& value) {
    if (group.type() != DRW_Variant::STRING)
        return false;
    group = DRW_Variant(group.code(), value);
    return true;
}

bool assignRawDxfHandle(DRW_Variant& group, std::uint32_t value) {
    if (group.type() != DRW_Variant::STRING)
        return false;
    std::array<char, 9> text{};
    const auto encoded = std::to_chars(text.data(), text.data() + text.size(),
                                       value, 16);
    if (encoded.ec != std::errc{})
        return false;
    group = DRW_Variant(group.code(),
        UTF8STRING(text.data(), static_cast<std::size_t>(encoded.ptr - text.data())));
    return true;
}

bool tableStyleCoreValuesValid(const DRW_TableStyle& style) noexcept {
    return (style.m_flowDirection == 0 || style.m_flowDirection == 1)
        && style.m_flags >= 0
        && style.m_flags <= std::numeric_limits<std::uint16_t>::max()
        && std::isfinite(style.m_horizontalCellMargin)
        && style.m_horizontalCellMargin >= 0.0
        && std::isfinite(style.m_verticalCellMargin)
        && style.m_verticalCellMargin >= 0.0;
}

bool tableContentStyleIdValid(DRW::Version version,
                              std::int32_t styleId) noexcept {
    if (styleId == 0)
        return true;
    if (version < DRW::AC1018)
        return false;
    return (styleId >= 1 && styleId <= 3)
        || (styleId == 4 && version >= DRW::AC1024)
        || styleId >= 101;
}

bool tableStyleDescriptionMatchesRaw(const DRW_Variant& group,
                                     const DRW_TableStyle& style,
                                     bool allowEditedDescription) noexcept {
    if (group.type() != DRW_Variant::STRING || group.c_str() == nullptr)
        return false;
    const std::string_view rawDescription(group.c_str());
    if (!style.hasDxfDescriptionBaseline())
        return rawDescription == style.m_name;
    if (rawDescription != style.dxfOriginalDescriptionRaw())
        return false;
    return allowEditedDescription
        || style.m_name == style.dxfOriginalDescription();
}

bool tableStyleValueDataTypeValid(int value, DRW::Version version) noexcept {
    if (version < DRW::AC1021)
        return false;
    switch (value) {
    case 0: case 1: case 2: case 4: case 8: case 16:
    case 32: case 64: case 128: case 256: case 512:
        return true;
    default:
        return false;
    }
}

bool tableStyleValueUnitTypeValid(int value, DRW::Version version) noexcept {
    return version >= DRW::AC1021
        && (value == 0 || value == 1 || value == 2 || value == 4 || value == 8
            || value == 0x10 || value == 0x20 || value == 0x10000);
}

bool tableStyleCoreFieldsCanOverlay(const DRW_RawDxfObject& raw,
                                    const DRW_TableStyle& style) noexcept {
    if (raw.name != "TABLESTYLE" || raw.handle != style.handle
        || raw.parentHandle != style.parentHandle
        || raw.groups.size() > DRW::kMaxDxfRawRecordGroups
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size())
        || !tableStyleCoreValuesValid(style))
        return false;

    const auto readInteger = [](const DRW_Variant& group, int& value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        value = group.i_val();
        return true;
    };
    std::size_t descriptionCount = 0u;
    bool sawBody = false;
    bool sawClassVersion = false;
    bool sawFlowDirection = false;
    bool sawFlags = false;
    bool sawHorizontalMargin = false;
    bool sawVerticalMargin = false;
    bool sawTitleSuppressed = false;
    bool sawHeaderSuppressed = false;

    for (const DRW_Variant& group : raw.groups) {
        int integerValue = 0;
        switch (group.code()) {
        case 3:
            if (!tableStyleDescriptionMatchesRaw(group, style,
                                                 /*allowEditedDescription=*/true)
                || ++descriptionCount != 1u)
                return false;
            sawBody = true;
            break;
        case 70:
            if (!readInteger(group, integerValue)
                || sawFlowDirection
                || (integerValue != 0 && integerValue != 1))
                return false;
            sawFlowDirection = true;
            sawBody = true;
            break;
        case 71:
            if (!readInteger(group, integerValue) || sawFlags
                || integerValue < 0
                || integerValue
                    > std::numeric_limits<std::uint16_t>::max())
                return false;
            sawFlags = true;
            sawBody = true;
            break;
        case 40:
        case 41:
            if (group.type() != DRW_Variant::DOUBLE
                || !std::isfinite(group.d_val()) || group.d_val() < 0.0)
                return false;
            if (group.code() == 40) {
                if (sawHorizontalMargin)
                    return false;
                sawHorizontalMargin = true;
            } else {
                if (sawVerticalMargin)
                    return false;
                sawVerticalMargin = true;
            }
            sawBody = true;
            break;
        case 280:
            if (!readInteger(group, integerValue))
                return false;
            if (!sawBody) {
                if (sawClassVersion || integerValue != 0)
                    return false;
                sawClassVersion = true;
            } else {
                if (sawTitleSuppressed
                    || (integerValue != 0 && integerValue != 1))
                    return false;
                sawTitleSuppressed = true;
            }
            break;
        case 281:
            if (!readInteger(group, integerValue) || sawHeaderSuppressed
                || (integerValue != 0 && integerValue != 1))
                return false;
            sawHeaderSuppressed = true;
            sawBody = true;
            break;
        default:
            break;
        }
    }

    return descriptionCount == 1u
        && (sawFlowDirection || style.m_flowDirection == 0)
        && (sawFlags || style.m_flags == 0)
        && (sawHorizontalMargin || style.m_horizontalCellMargin == 0.0)
        && (sawVerticalMargin || style.m_verticalCellMargin == 0.0)
        && (sawTitleSuppressed || !style.m_titleSuppressed)
        && (sawHeaderSuppressed || !style.m_headerSuppressed);
}

bool tableStyleCoreFieldsAreRawOnly(const DRW_RawDxfObject& raw,
                                    const DRW_TableStyle& style) noexcept {
    if (raw.name != "TABLESTYLE" || raw.handle != style.handle
        || raw.parentHandle != style.parentHandle
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size())
        || raw.groups.size() > DRW::kMaxDxfRawRecordGroups)
        return false;

    const auto readInteger = [](const DRW_Variant& group, int& value) {
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        value = group.i_val();
        return true;
    };
    std::size_t descriptionCount = 0u;
    bool sawBody = false;
    bool sawClassVersion = false;
    bool sawFlowDirection = false;
    bool sawFlags = false;
    bool sawHorizontalMargin = false;
    bool sawVerticalMargin = false;
    bool sawTitleSuppressed = false;
    bool sawHeaderSuppressed = false;
    bool malformedCore = false;
    int flowDirection = 0;
    int flags = 0;
    double horizontalMargin = 0.0;
    double verticalMargin = 0.0;
    bool titleSuppressed = false;
    bool headerSuppressed = false;

    for (const DRW_Variant& group : raw.groups) {
        int integerValue = 0;
        switch (group.code()) {
        case 3:
            if (!tableStyleDescriptionMatchesRaw(group, style,
                                                 /*allowEditedDescription=*/false)
                || ++descriptionCount != 1u)
                return false;
            sawBody = true;
            break;
        case 70:
            if (!readInteger(group, flowDirection))
                return false;
            malformedCore = malformedCore || sawFlowDirection
                || (flowDirection != 0 && flowDirection != 1);
            sawFlowDirection = true;
            sawBody = true;
            break;
        case 71:
            if (!readInteger(group, flags))
                return false;
            malformedCore = malformedCore || sawFlags || flags < 0
                || flags > std::numeric_limits<std::uint16_t>::max();
            sawFlags = true;
            sawBody = true;
            break;
        case 40:
        case 41:
            if (group.type() != DRW_Variant::DOUBLE
                || !std::isfinite(group.d_val()))
                return false;
            if (group.code() == 40) {
                // DRW_TableStyle::parseCode accepts the first core margin
                // value and marks repeated occurrences as an incomplete
                // typed profile without replacing that value. Match that
                // baseline here; the raw carrier still preserves every
                // repeated group for exact same-version replay.
                malformedCore = malformedCore || sawHorizontalMargin
                    || group.d_val() < 0.0;
                if (!sawHorizontalMargin)
                    horizontalMargin = group.d_val();
                sawHorizontalMargin = true;
            } else {
                malformedCore = malformedCore || sawVerticalMargin
                    || group.d_val() < 0.0;
                if (!sawVerticalMargin)
                    verticalMargin = group.d_val();
                sawVerticalMargin = true;
            }
            sawBody = true;
            break;
        case 280:
            if (!readInteger(group, integerValue))
                return false;
            if (!sawBody) {
                malformedCore = malformedCore || sawClassVersion
                    || integerValue != 0;
                sawClassVersion = true;
            } else {
                malformedCore = malformedCore || sawTitleSuppressed
                    || (integerValue != 0 && integerValue != 1);
                sawTitleSuppressed = true;
                titleSuppressed = integerValue != 0;
            }
            break;
        case 281:
            if (!readInteger(group, integerValue))
                return false;
            malformedCore = malformedCore || sawHeaderSuppressed
                || (integerValue != 0 && integerValue != 1);
            sawHeaderSuppressed = true;
            headerSuppressed = integerValue != 0;
            sawBody = true;
            break;
        default:
            break;
        }
    }
    return malformedCore && descriptionCount == 1u
        && style.m_flowDirection == flowDirection
        && style.m_flags == flags
        && style.m_horizontalCellMargin == horizontalMargin
        && style.m_verticalCellMargin == verticalMargin
        && style.m_titleSuppressed == titleSuppressed
        && style.m_headerSuppressed == headerSuppressed;
}

bool overlayTableStyleSupportedFields(DRW_RawDxfObject& raw,
                                      const DRW_TableStyle& style) {
    if (!tableStyleCoreFieldsCanOverlay(raw, style))
        return false;

    const auto setInteger = [&raw](std::size_t index, std::int64_t value) {
        DRW_Variant& group = raw.groups[index];
        const bool changed = group.i_val() != value;
        if (!assignRawDxfInteger(group, value))
            return false;
        if (changed && raw.hasRawValues) {
            std::array<char, 32> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value);
            if (encoded.ec != std::errc{})
                return false;
            raw.rawValues[index].assign(
                text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        }
        return true;
    };
    const auto setDouble = [&raw](std::size_t index, double value) {
        DRW_Variant& group = raw.groups[index];
        const bool changed = group.d_val() != value;
        if (!assignRawDxfDouble(group, value))
            return false;
        if (changed && raw.hasRawValues) {
            std::array<char, 64> text{};
            const auto encoded = std::to_chars(
                text.data(), text.data() + text.size(), value,
                std::chars_format::general,
                std::numeric_limits<double>::max_digits10);
            if (encoded.ec != std::errc{})
                return false;
            raw.rawValues[index].assign(
                text.data(), static_cast<std::size_t>(encoded.ptr - text.data()));
        }
        return true;
    };

    bool sawBody = false;
    bool sawRowsHeader = false;
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        const int code = raw.groups[index].code();
        if (code == 3) {
            sawBody = true;
        } else if (code == 70) {
            sawBody = true;
            if (!setInteger(index, style.m_flowDirection))
                return false;
        } else if (code == 71) {
            sawBody = true;
            if (!setInteger(index, style.m_flags))
                return false;
        } else if (code == 40) {
            sawBody = true;
            if (!setDouble(index, style.m_horizontalCellMargin))
                return false;
        } else if (code == 41) {
            sawBody = true;
            if (!setDouble(index, style.m_verticalCellMargin))
                return false;
        } else if (code == 280 && sawBody) {
            if (!setInteger(index, style.m_titleSuppressed ? 1 : 0))
                return false;
        } else if (code == 281) {
            sawBody = true;
            sawRowsHeader = true;
            if (!setInteger(index, style.m_headerSuppressed ? 1 : 0))
                return false;
        }
    }

    // TABLESTYLE repeats the supported numeric row fields in each cell-style
    // row. Keep identity and CMC metadata on the exact raw/typed equality
    // guard; documented data/unit enum slots may be edited only when present.
    if (!style.m_rowStyles.empty()) {
        if (style.m_rowStyles.size() != 3u || !sawRowsHeader)
            return false;
        if (std::any_of(style.m_rowStyles.begin(), style.m_rowStyles.end(),
                [](const DRW_TableStyleRowStyle& row) {
                    return row.m_borders.size() != 6u;
                }))
            return false;
        std::size_t currentRow = 0u;
        std::array<bool, 3> sawTextHeight{};
        std::array<bool, 3> sawTextAlignment{};
        std::array<bool, 3> sawTextColor{};
        std::array<bool, 3> sawFillColor{};
        std::array<bool, 3> sawBackground{};
        std::array<bool, 3> sawDataType{};
        std::array<bool, 3> sawUnitType{};
        std::array<std::array<bool, 6>, 3> sawLineWeight{};
        std::array<std::array<bool, 6>, 3> sawVisibility{};
        std::array<std::array<bool, 6>, 3> sawBorderColor{};
        for (std::size_t index = 0; index < raw.groups.size(); ++index) {
            const DRW_Variant& group = raw.groups[index];
            if (group.code() == 7 && sawRowsHeader) {
                if (group.type() != DRW_Variant::STRING
                    || group.c_str() == nullptr
                    || currentRow >= style.m_rowStyles.size())
                    return false;
                ++currentRow;
            } else if (group.code() == 140 && currentRow != 0u) {
                const std::size_t rowIndex = currentRow - 1u;
                if (rowIndex >= sawTextHeight.size()
                    || sawTextHeight[rowIndex]
                    || group.type() != DRW_Variant::DOUBLE)
                    return false;
                const double typedHeight =
                    style.m_rowStyles[rowIndex].m_textHeight;
                if (!std::isfinite(typedHeight)
                    || (typedHeight != group.d_val() && typedHeight < 0.0)
                    || !setDouble(index, typedHeight))
                    return false;
                sawTextHeight[rowIndex] = true;
            } else if (currentRow != 0u) {
                const std::size_t rowIndex = currentRow - 1u;
                if (rowIndex >= style.m_rowStyles.size())
                    return false;
                const DRW_TableStyleRowStyle& row =
                    style.m_rowStyles[rowIndex];
                if (group.code() == 170) {
                    if (sawTextAlignment[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (row.m_textAlignment != group.i_val()
                            && (row.m_textAlignment < 0
                                || row.m_textAlignment
                                    > std::numeric_limits<std::uint16_t>::max()))
                        || !setInteger(index, row.m_textAlignment))
                        return false;
                    sawTextAlignment[rowIndex] = true;
                } else if (group.code() == 62 || group.code() == 63) {
                    std::array<bool, 3>& sawColor = group.code() == 62
                        ? sawTextColor : sawFillColor;
                    int value = group.code() == 62
                        ? row.m_textColor : row.m_fillColor;
                    if (sawColor[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != group.i_val()
                            && (value < 0 || value > 255))
                        || !setInteger(index, value))
                        return false;
                    sawColor[rowIndex] = true;
                } else if (group.code() == 283) {
                    if (sawBackground[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (group.i_val() != 0 && group.i_val() != 1)
                        || !setInteger(index,
                            row.m_hasBackgroundColor ? 1 : 0))
                        return false;
                    sawBackground[rowIndex] = true;
                } else if (group.code() == 90 || group.code() == 91) {
                    const bool isDataType = group.code() == 90;
                    std::array<bool, 3>& seen = isDataType
                        ? sawDataType : sawUnitType;
                    const int value = isDataType
                        ? row.m_valueDataType : row.m_valueUnitType;
                    const DRW::Version sourceVersion = raw.m_version;
                    if (seen[rowIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (isDataType
                            ? !tableStyleValueDataTypeValid(
                                  value, sourceVersion)
                            : !tableStyleValueUnitTypeValid(
                                  value, sourceVersion))
                        || !setInteger(index, value))
                        return false;
                    seen[rowIndex] = true;
                } else if (group.code() >= 274 && group.code() <= 279) {
                    const std::size_t borderIndex =
                        static_cast<std::size_t>(group.code() - 274);
                    const int value = row.m_borders[borderIndex].m_lineWeight;
                    if (sawLineWeight[rowIndex][borderIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != group.i_val()
                            && (value < std::numeric_limits<std::int16_t>::min()
                                || value > std::numeric_limits<std::int16_t>::max()))
                        || !setInteger(index, value))
                        return false;
                    sawLineWeight[rowIndex][borderIndex] = true;
                } else if (group.code() >= 284 && group.code() <= 289) {
                    const std::size_t borderIndex =
                        static_cast<std::size_t>(group.code() - 284);
                    const int value = row.m_borders[borderIndex].m_visible;
                    if (sawVisibility[rowIndex][borderIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != 0 && value != 1)
                        || !setInteger(index, value))
                        return false;
                    sawVisibility[rowIndex][borderIndex] = true;
                } else if (group.code() >= 64 && group.code() <= 69) {
                    const std::size_t borderIndex =
                        static_cast<std::size_t>(group.code() - 64);
                    const int value = row.m_borders[borderIndex].m_color;
                    if (sawBorderColor[rowIndex][borderIndex]
                        || group.type() != DRW_Variant::INTEGER
                        || (value != group.i_val()
                            && (value < 0 || value > 255))
                        || !setInteger(index, value))
                        return false;
                    sawBorderColor[rowIndex][borderIndex] = true;
                }
            }
        }
        const auto allRowsHave = [](const std::array<bool, 3>& fields) {
            return std::all_of(fields.begin(), fields.end(),
                [](bool seen) { return seen; });
        };
        if (currentRow != style.m_rowStyles.size()
            || !allRowsHave(sawTextHeight)
            || !allRowsHave(sawTextAlignment)
            || !allRowsHave(sawTextColor)
            || !allRowsHave(sawFillColor)
            || !allRowsHave(sawBackground))
            return false;
        for (std::size_t rowIndex = 0;
             rowIndex < style.m_rowStyles.size(); ++rowIndex) {
            const DRW_TableStyleRowStyle& row = style.m_rowStyles[rowIndex];
            for (std::size_t borderIndex = 0;
                 borderIndex < row.m_borders.size(); ++borderIndex) {
                const DRW_TableStyleBorder& border =
                    row.m_borders[borderIndex];
                // Border fields are optional in the DXF row grammar. An
                // absent field projects to the model's zero default; permit
                // edits to present slots only, and refuse an edit that would
                // otherwise be silently dropped for an absent slot.
                if ((!sawLineWeight[rowIndex][borderIndex]
                        && border.m_lineWeight != 0)
                    || (!sawVisibility[rowIndex][borderIndex]
                        && border.m_visible != 0)
                    || (!sawBorderColor[rowIndex][borderIndex]
                        && border.m_color != 0))
                    return false;
            }
            if (sawDataType[rowIndex] != sawUnitType[rowIndex]
                || (!sawDataType[rowIndex]
                    && (row.m_valueDataType != 0
                        || row.m_valueUnitType != 0)))
                return false;
        }
    }
    return true;
}

// Detail/section view-style DXF groups carry scalar color values only. C0/C1/C3
// and NONE have direct group-62 projections; RGB, optional strings,
// reserved-index data, and other source methods must not be collapsed to ACI.
bool viewStyleCmcProjectsToDxfAci(
        const DRW_DwgCmcColorMetadata& source, int scalar) noexcept {
    if (!source.present) {
        return source.method == 0u && source.flags == 0u
            && source.rawIndex == 0u && source.rgb24 == -1 && !source.hasRgb
            && source.colorName.empty() && source.bookName.empty();
    }
    if (source.rawIndex != 0u || source.flags != 0u || source.hasRgb
        || source.rgb24 != -1 || !source.colorName.empty()
        || !source.bookName.empty())
        return false;
    switch (source.method) {
    case 0xC0u: // ByLayer
        return scalar == 256;
    case 0xC1u: // ByBlock
        return scalar == 0;
    case 0xC3u: // Indexed color
        return scalar >= 1 && scalar <= 255;
    case 0xC8u: // NONE uses DXF's 257 sentinel; DWG's scalar fallback is 256.
        return scalar == 256;
    default:
        return false;
    }
}

int viewStyleDxfAciValue(const DRW_DwgCmcColorMetadata& source,
                         int scalar) noexcept {
    return source.present && source.method == 0xC8u ? 257 : scalar;
}

bool insertRawDxfGroup(DRW_RawDxfObject& raw,
                       const std::string& subclassName,
                       int styleGroup, const DRW_Variant& value,
                       const UTF8STRING& rawLexeme) {
    if (value.code() < 1 || value.code() > 1071
        || value.code() == 71 || value.code() == 100
        || styleGroup < 1 || styleGroup > 4
        || raw.groups.size() > DRW::kMaxDxfApplicationGroupPairs - 2u
        || (raw.hasRawValues && raw.rawValues.size() != raw.groups.size()))
        return false;

    std::size_t classBegin = raw.groups.size();
    std::size_t classEnd = raw.groups.size();
    for (std::size_t index = 0; index < raw.groups.size(); ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() != 100 || group.type() != DRW_Variant::STRING
            || group.c_str() == nullptr)
            continue;
        if (classBegin != raw.groups.size()) {
            classEnd = index;
            break;
        }
        if (group.c_str() == subclassName)
            classBegin = index + 1u;
    }
    if (classBegin == raw.groups.size())
        return false;

    std::size_t lastTargetMarker = raw.groups.size();
    std::size_t nextHigherMarker = classEnd;
    for (std::size_t index = classBegin; index < classEnd; ++index) {
        const DRW_Variant& group = raw.groups[index];
        if (group.code() != 71)
            continue;
        if (group.type() != DRW_Variant::INTEGER)
            return false;
        const int current = group.i_val();
        if (current == styleGroup)
            lastTargetMarker = index;
        else if (current > styleGroup && nextHigherMarker == classEnd)
            nextHigherMarker = index;
    }

    std::size_t insertAt = nextHigherMarker;
    std::vector<DRW_Variant> inserted;
    std::vector<UTF8STRING> insertedRawValues;
    const bool hasAsciiLexemes = raw.hasRawValues
        && std::any_of(raw.rawValues.begin(), raw.rawValues.end(),
            [](const UTF8STRING& text) { return !text.empty(); });
    if (lastTargetMarker != raw.groups.size()) {
        insertAt = classEnd;
        for (std::size_t index = lastTargetMarker + 1u; index < classEnd;
             ++index) {
            if (raw.groups[index].code() == 71) {
                insertAt = index;
                break;
            }
        }
        inserted.push_back(value);
        if (raw.hasRawValues)
            insertedRawValues.emplace_back(
                hasAsciiLexemes ? rawLexeme : UTF8STRING());
    } else {
        inserted.emplace_back(71, static_cast<std::int32_t>(styleGroup));
        inserted.push_back(value);
        if (raw.hasRawValues) {
            insertedRawValues.emplace_back(hasAsciiLexemes
                ? std::to_string(styleGroup) : UTF8STRING());
            insertedRawValues.emplace_back(
                hasAsciiLexemes ? rawLexeme : UTF8STRING());
        }
    }
    const auto position = raw.groups.begin()
        + static_cast<std::ptrdiff_t>(insertAt);
    raw.groups.insert(position, inserted.begin(), inserted.end());
    if (raw.hasRawValues) {
        const auto rawPosition = raw.rawValues.begin()
            + static_cast<std::ptrdiff_t>(insertAt);
        raw.rawValues.insert(rawPosition, insertedRawValues.begin(),
                             insertedRawValues.end());
        if (raw.rawValues.size() != raw.groups.size())
            return false;
    }
    return raw.groups.size() <= DRW::kMaxDxfApplicationGroupPairs;
}
}

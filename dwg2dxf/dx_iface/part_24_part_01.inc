
bool dx_iface::tableContentDirectReferencesClosed(
        const DRW_TableContentObject& tableContent,
        const std::unordered_set<std::uint32_t>& fieldHandles) const noexcept {
    constexpr std::size_t maxTableCellAttributes = 10000u;
    if (cData == nullptr || dxfW == nullptr)
        return false;
    const DRW_WritingContext* context = dxfW->getWritingContext();
    if (context == nullptr)
        return false;
    struct BlockBinding {
        const DRW_Block_Record* record = nullptr;
        const dx_ifaceBlock* block = nullptr;
        std::size_t recordCount = 0u;
        std::size_t blockCount = 0u;
    };
    std::unordered_map<std::uint32_t, BlockBinding> blockBindings;
    std::size_t totalContents = 0u;
    std::size_t totalAttributes = 0u;
    try {
        for (const DRW_TableRow& row : tableContent.m_content.m_rows) {
            for (const DRW_TableCell& cell : row.m_cells) {
                if (cell.m_contents.size() > 10000u - totalContents
                    || cell.m_attributes.size() > 10000u - totalAttributes)
                    return false;
                totalContents += cell.m_contents.size();
                totalAttributes += cell.m_attributes.size();
                for (const DRW_TableCellContent& content : cell.m_contents) {
                    if (content.m_type != 4)
                        continue;
                    if (content.m_handle == 0u
                        || content.m_handle == DRW::NoHandle)
                        return false;
                    blockBindings.emplace(content.m_handle, BlockBinding{});
                    if (blockBindings.size() > 10000u)
                        return false;
                }
            }
        }
        for (const DRW_Block_Record& record : cData->blockRecords) {
            const auto binding = blockBindings.find(record.handle);
            if (binding == blockBindings.end())
                continue;
            binding->second.record = &record;
            ++binding->second.recordCount;
        }
        for (const dx_ifaceBlock* block : cData->blocks) {
            if (block == nullptr)
                continue;
            const auto binding = blockBindings.find(block->parentHandle);
            if (binding == blockBindings.end()
                || binding->second.record == nullptr
                || block->name != binding->second.record->name)
                continue;
            binding->second.block = block;
            ++binding->second.blockCount;
        }
    } catch (...) {
        return false;
    }
    for (const DRW_TableRow& row : tableContent.m_content.m_rows) {
        for (const DRW_TableCell& cell : row.m_cells) {
            const bool hasFieldReference = std::any_of(
                cell.m_contents.begin(), cell.m_contents.end(),
                [](const DRW_TableCellContent& content) {
                    return content.m_type == 2;
                });
            if (hasFieldReference
                && (cell.m_hasLinkedData || !cell.m_attributes.empty()
                    || cell.m_contents.empty()
                    || cell.m_contents.size() > 10000u
                    || std::any_of(cell.m_contents.begin(),
                        cell.m_contents.end(),
                        [](const DRW_TableCellContent& content) {
                            return content.m_type != 1 && content.m_type != 2;
                        })))
                return false;
            for (const DRW_TableCellContent& content : cell.m_contents) {
                if (content.m_type != 2)
                    continue;
                if (content.m_handle == 0u
                    || content.m_handle == DRW::NoHandle
                    || fieldHandles.count(content.m_handle) != 1u)
                    return false;
                const auto emitted = context->sourceHandleToWrittenObjectMap
                    .find(content.m_handle);
                if (context->ambiguousSourceHandles.count(
                           content.m_handle) != 0u
                    || context->sourceHandleToMintedMap.count(
                           content.m_handle) != 0u
                    || context->sourceHandleToWrittenTableMap.count(
                           content.m_handle) != 0u
                    || emitted
                        == context->sourceHandleToWrittenObjectMap.end()
                    || emitted->second == 0u
                    || emitted->second == DRW::NoHandle)
                    return false;
            }
            const bool hasBlockContent = std::any_of(
                cell.m_contents.begin(), cell.m_contents.end(),
                [](const DRW_TableCellContent& content) {
                    return content.m_type == 4;
                });
            if (cell.m_attributes.empty() && !hasBlockContent)
                continue;
            const bool witnessedRepeatedBlockCell =
                cell.m_attributes.empty() && !cell.m_hasLinkedData
                && cell.m_contents.size() == 3u
                && cell.m_contents[0].m_type == 4
                && cell.m_contents[1].m_type == 4
                && cell.m_contents[2].m_type == 1
                && cell.m_contents[0].m_handle
                    == cell.m_contents[1].m_handle;
            if (witnessedRepeatedBlockCell) {
                for (std::size_t index = 0u; index < 2u; ++index) {
                    const DRW_TableCellContent& content =
                        cell.m_contents[index];
                    const auto binding = blockBindings.find(
                        content.m_handle);
                    if (content.m_handle == 0u
                        || content.m_handle == DRW::NoHandle
                        || binding == blockBindings.end()
                        || binding->second.recordCount != 1u
                        || binding->second.record == nullptr
                        || binding->second.blockCount != 1u
                        || binding->second.block == nullptr)
                        return false;
                }
                continue;
            }
            if (!hasBlockContent || cell.m_hasLinkedData
                || cell.m_contents.empty() || cell.m_contents.size() > 2u
                || cell.m_attributes.size() > maxTableCellAttributes)
                return false;
            if (cell.m_attributes.empty() && cell.m_contents.size() != 1u)
                return false;
            const std::size_t contentIndex = cell.m_contents.size() - 1u;
            if (contentIndex != 0u
                && cell.m_contents.front().m_type != 1)
                return false;
            const DRW_TableCellContent& content =
                cell.m_contents[contentIndex];
            if (content.m_type != 4 || content.m_handle == 0u
                || content.m_handle == DRW::NoHandle)
                return false;
            struct AttdefDefinition {
                const DRW_Attdef* entity = nullptr;
                const dx_ifaceBlock* owner = nullptr;
                std::size_t matches = 0u;
            };
            std::unordered_map<std::uint32_t, AttdefDefinition>
                attdefDefinitions;
            try {
                attdefDefinitions.reserve(cell.m_attributes.size());
                for (std::size_t index = 0;
                     index < cell.m_attributes.size(); ++index) {
                    const DRW_TableCellAttribute& attribute =
                        cell.m_attributes[index];
                    if (attribute.m_contentIndex != contentIndex
                        || attribute.m_index != static_cast<int>(index + 1u)
                        || attribute.m_attdefHandle == 0u
                        || attribute.m_attdefHandle == DRW::NoHandle
                        || !attdefDefinitions.emplace(
                            attribute.m_attdefHandle,
                            AttdefDefinition{}).second)
                        return false;
                }
            } catch (...) {
                return false;
            }

            const auto binding = blockBindings.find(content.m_handle);
            if (binding == blockBindings.end()
                || binding->second.recordCount != 1u
                || binding->second.record == nullptr
                || binding->second.blockCount != 1u
                || binding->second.block == nullptr)
                return false;
            const DRW_Block_Record* blockRecord = binding->second.record;
            const dx_ifaceBlock* owningBlock = binding->second.block;
            if (cell.m_attributes.empty())
                continue;

            const auto inspectDefinitions = [&attdefDefinitions](
                    const dx_ifaceBlock* block) {
                if (block == nullptr)
                    return;
                for (const DRW_Entity* entity : block->ent) {
                    const auto* candidate =
                        dynamic_cast<const DRW_Attdef*>(entity);
                    if (candidate == nullptr)
                        continue;
                    const auto found = attdefDefinitions.find(
                        candidate->handle);
                    if (found == attdefDefinitions.end())
                        continue;
                    if (found->second.matches == 0u) {
                        found->second.entity = candidate;
                        found->second.owner = block;
                    }
                    if (found->second.matches < 2u)
                        ++found->second.matches;
                }
            };
            try {
                for (const dx_ifaceBlock* block : cData->blocks)
                    inspectDefinitions(block);
                inspectDefinitions(cData->mBlock);
            } catch (...) {
                return false;
            }
            for (const DRW_TableCellAttribute& attribute : cell.m_attributes) {
                const auto definition = attdefDefinitions.find(
                    attribute.m_attdefHandle);
                const auto emitted = context->sourceHandleToMintedMap.find(
                    attribute.m_attdefHandle);
                if (definition == attdefDefinitions.end()
                    || definition->second.matches != 1u
                    || definition->second.entity == nullptr
                    || definition->second.owner != owningBlock
                    || definition->second.entity->parentHandle
                        != blockRecord->handle
                    || context->ambiguousSourceHandles.count(
                           attribute.m_attdefHandle) != 0u
                    || context->writtenSourceEntityHandles.count(
                           attribute.m_attdefHandle) != 1u
                    || emitted == context->sourceHandleToMintedMap.end()
                    || emitted->second == 0u
                    || emitted->second == DRW::NoHandle)
                    return false;
            }
        }
    }
    return true;
}

namespace {
template<typename Source>
unsigned tableContentCoreResourceFamily(
        const Source& source,
        std::uint32_t handle, dx_tableResourceFamily& family) noexcept {
    unsigned count = 0u;
    if (source.tables.count(handle)) {
        family = dx_tableResourceFamily::Table;
        ++count;
    }
    if (source.contents.count(handle)) {
        family = dx_tableResourceFamily::TableContent;
        ++count;
    }
    if (source.geometries.count(handle)) {
        family = dx_tableResourceFamily::TableGeometry;
        ++count;
    }
    if (source.dictionaries.count(handle)) {
        family = dx_tableResourceFamily::Dictionary;
        ++count;
    }
    if (source.xrecords.count(handle)) {
        family = dx_tableResourceFamily::XRecord;
        ++count;
    }
    return count;
}
} // namespace

dx_iface::TableContentBindingReport dx_iface::tableContentBindingReport(const dx_data& data) noexcept {
    using F=dx_tableResourceFamily;
    using S=TableBindingState;
    using K=dxfTableContent::ReferenceKind;
    TableContentBindingReport report;
    const auto& source=data.m_tableDxfSource;
    report.resourceRecords=source.resourceRecords;
    report.resourceItems=source.resourceItems;
    report.retainedBytes=source.resourceBytes;
    report.resourceProofRecords=source.resourceProofRecords;
    report.resourceProofGroups=source.resourceProofGroups;
    report.resourceProofBytes=source.resourceProofBytes;
    report.resourceProofWork=source.resourceProofWork;
    if (tableSourceReport(data).state!=TableSourceState::StructurallyComplete) return report;
    if (source.resourceCaptureFailed || source.resourceProofCaptureFailed) {report.state=S::CaptureFailed;return report;}
    report.state=S::Bound;
    try {
    std::vector<std::uint32_t> pendingLineTypes;
    std::set<std::uint32_t> queuedLineTypes;
    std::vector<std::uint32_t> pendingBlocks;
    std::map<std::uint32_t,std::size_t> queuedBlocks;
    struct BlockEdge {std::size_t from,to;std::uint32_t block;std::size_t member;};
    std::vector<BlockEdge> blockEdges;
    const auto fail=[&](S state,std::uint32_t handle) {
        if (report.state==S::Bound) {report.state=state;report.firstHandle=handle;}
    };
    const auto work=[&](std::size_t slots) {
        if (report.examinedSlots>source.maxBindingWork || slots>source.maxBindingWork-report.examinedSlots) {
            report.state=S::WorkLimit; return false;
        }
        report.examinedSlots+=slots; return true;
    };
    const auto workspace=[&](std::size_t bytes) {
        if(report.blockSourceWorkspaceBytes>source.maxBlockBindingBytes
            ||bytes>source.maxBlockBindingBytes-report.blockSourceWorkspaceBytes){report.state=S::WorkLimit;return false;}
        report.blockSourceWorkspaceBytes+=bytes;return true;
    };
    const auto queueBlock=[&](std::uint32_t handle) {
        if(!work(1u))return false;
        if(queuedBlocks.count(handle))return true;
        // Set node and conservative vector reallocation allowance. This is
        // logical query workspace, not retained source bytes or allocator RSS.
        if(!workspace(16u*sizeof(void*)+sizeof(handle)+sizeof(std::size_t)))return false;
        queuedBlocks.emplace(handle,pendingBlocks.size());pendingBlocks.push_back(handle);return true;
    };
    const auto lookup=[&](std::uint32_t handle,F expected,bool any=false,bool shapeStyle=false,bool blockBody=false)
            ->const dx_data::TableDxfSourceCapture::Resource* {
        const auto found=source.resources.find(handle);
        F core=F::Entity;
        const unsigned count=tableContentCoreResourceFamily(source,handle,core);
        if (count>1u || (count==1u && found!=source.resources.end() && found->second.family!=core)) {
            fail(S::AmbiguousIdentity,handle);return nullptr;
        }
        if (found==source.resources.end()) {
            if (!(any && count==1u)) fail(S::MissingTarget,handle);
            return nullptr;
        }
        if (!any && found->second.family!=expected) {fail(S::WrongFamily,handle);return nullptr;}
        if (found->second.invalidName) {fail(S::InvalidNamespace,handle);return nullptr;}
        if (found->second.ambiguousName) {fail(S::AmbiguousIdentity,handle);return nullptr;}
        if(found->second.family==F::TextStyle || found->second.family==F::LineType || found->second.family==F::BlockRecord) {
            if(found->second.awaitingSymbol || !found->second.raw){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(found->second.rawTypedMismatch){fail(S::ResourceRawTypedMismatch,handle);return nullptr;}
            if(!found->second.rawTypedMatched){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(found->second.family==F::TextStyle && !any) {
                const auto* style=dynamic_cast<const DRW_Textstyle*>(found->second.model.get());
                if(!style || ((style->flags&1)!=0)!=shapeStyle){fail(S::WrongSymbolKind,handle);return nullptr;}
            }
            if(found->second.family==F::LineType) {
                if(!work(1u))return nullptr; // bound queue lookup/allocation before touching it
                if(queuedLineTypes.insert(handle).second)pendingLineTypes.push_back(handle);
            }
            if(found->second.family==F::BlockRecord) {
                if(!work(found->second.references.size()))return nullptr;
                for(const auto& ref:found->second.references)if(ref.kind==dx_tableResourceRole::Unknown&&ref.value!=0u) {
                    ++report.unknownResourceReferences;fail(S::UnknownRole,ref.value);return nullptr;
                }
                ++report.blockRecordProofUses;
                if(blockBody&&!queueBlock(handle))return nullptr;
            } else ++report.symbolProofUses;
        }
        if(found->second.family==F::Field || found->second.family==F::DataLink
            || found->second.family==F::Dictionary || found->second.family==F::XRecord) {
            if(!found->second.raw){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(found->second.rawTypedMismatch){fail(S::ResourceRawTypedMismatch,handle);return nullptr;}
            if(!found->second.rawTypedMatched){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(!work(found->second.references.size()))return nullptr;
            for(const auto& ref:found->second.references)if(ref.kind==dx_tableResourceRole::Unknown&&ref.value!=0u) {
                ++report.unknownResourceReferences;fail(S::UnknownRole,ref.value);return nullptr;
            }
            if(found->second.family==F::Field)++report.fieldProofUses;
            else if(found->second.family==F::DataLink)++report.dataLinkProofUses;
            else if(found->second.family==F::Dictionary)++report.dictionaryProofUses;
            else ++report.xRecordProofUses;
        }
        if(found->second.family==F::AttributeDefinition) {
            if(!work(32u))return nullptr;
            if(!hasMatchedAttdefOrigin(data,handle)){fail(S::ResourceProofMissing,handle);return nullptr;}
            if(!queueBlock(found->second.owner))return nullptr;
            // This advisory binding still does not set rawTypedMatched or
            // qualify full compound/dependency/live/output semantics.
        }
        return &found->second;
    };
    const auto resourceSource=[&](const dx_data::TableDxfSourceCapture::Resource& resource,std::uint32_t handle,bool style) {
        if(resource.rawTypedMismatch){fail(S::ResourceRawTypedMismatch,handle);return;}
        if(!resource.rawTypedMatched){fail(S::ResourceProofMissing,handle);return;}
        if(style)++report.sourceStyleMatches;else ++report.sourceMapMatches;
        if(!work(resource.references.size()))return;
        std::size_t name=0u;
        for(const auto& reference:resource.references) {
            using R=dx_tableResourceRole;
            if(reference.kind==R::TextStyleName) {
                if(resource.invalidTextStyleName || name>=resource.referenceNameKeys.size()) {
                    fail(S::InvalidNamespace,handle);continue;
                }
                const auto found=source.resourceNames.find({F::TextStyle,resource.referenceNameKeys[name++]});
                if(found==source.resourceNames.end()){fail(S::MissingTarget,0u);continue;}
                if(lookup(found->second,F::TextStyle))++report.boundResourceReferences;
            } else if(reference.kind==R::TextStyle || reference.kind==R::LineType) {
                if(reference.value==0u){++report.inheritedResourceReferences;continue;}
                if(lookup(reference.value,reference.kind==R::TextStyle?F::TextStyle:F::LineType))++report.boundResourceReferences;
            } else if(reference.kind==R::Unknown && reference.value!=0u) {
                ++report.unknownResourceReferences;fail(S::UnknownRole,reference.value);
            }
        }
    };
    for (const auto& table:source.tables) {
        if (!work(3u)) return report;
        (void)lookup(table.second.typed.parentHandle,F::BlockRecord);
        // The structural report established this exact dictionary/wrapper
        // chain; source payload agreement is an additional binding gate.
        const auto handle=table.second.typed.xDictHandle;
        (void)lookup(handle,F::Dictionary);
        const auto dictionary=source.dictionaries.find(handle);
        if(dictionary!=source.dictionaries.end()&&dictionary->second.m_entries.size()==1u)
            (void)lookup(dictionary->second.m_entries.front().m_handle,F::XRecord);
    }
    for (const auto& item:source.contentReferences) {
        if (!work(item.second.size()+1u)) return report;
        const auto content=source.contents.find(item.first);
        if (content==source.contents.end()) {fail(S::MissingTarget,item.first);continue;}
        const auto styleHandle=content->second.m_content.m_tableStyleHandle;
        const auto* styleResource=lookup(styleHandle,F::TableStyle);
        const auto* style=styleResource?dynamic_cast<const DRW_TableStyle*>(styleResource->model.get()):nullptr;
        if (styleResource && !style) {fail(S::WrongFamily,styleHandle);continue;}
        if(styleResource)resourceSource(*styleResource,styleHandle,true);
        if(report.state==S::WorkLimit)return report;
        const bool usesNamespace=std::any_of(item.second.begin(),item.second.end(),[](const auto& reference) {
            return reference.kind==K::LocalStyleId && reference.value!=0u;
        });
        const dx_data::TableDxfSourceCapture::Resource* namespaceMap=nullptr;
        if (style && usesNamespace) {
            if (!work(2u)) return report;
            const auto* dictionary=lookup(style->xDictHandle,F::Dictionary);
            if (dictionary && (!dictionary->namespaceComplete || dictionary->owner!=styleHandle
                || dictionary->cellMapEntries!=1u || !dictionary->cellMapOwnerEdge
                || dictionary->cellMapTarget==0u)) fail(S::InvalidNamespace,style->xDictHandle);
            else if (dictionary) {
                namespaceMap=lookup(dictionary->cellMapTarget,F::CellStyleMap);
                if (namespaceMap && (!namespaceMap->namespaceComplete || namespaceMap->owner!=style->xDictHandle
                    || namespaceMap->duplicateStyleId || namespaceMap->invalidStyleId
                    || (source.version<DRW::AC1024 && namespaceMap->styleIds.count(4)))) {
                    fail(S::InvalidNamespace,dictionary->cellMapTarget);namespaceMap=nullptr;
                }
                if (namespaceMap) {
                    resourceSource(*namespaceMap,dictionary->cellMapTarget,false);
                    if(report.state==S::WorkLimit)return report;
                }
            }
        }
        for (const auto& reference:item.second) {
            if (reference.kind==K::LocalStyleId) {
                if (reference.value==0u) {++report.absentStyleUses;continue;}
                ++report.localStyleUses;
                if (!namespaceMap || !namespaceMap->styleIds.count(static_cast<int>(reference.value)))
                    fail(S::InvalidNamespace,reference.value);
                continue;
            }
            if (reference.value==0u) {
                ++report.nullReferences;
                // Explicit payload targets and the namespace root cannot be
                // inherited like a null format text style/linetype can.
                if (reference.kind==K::Field || reference.kind==K::BlockRecord
                    || reference.kind==K::DataLink || reference.kind==K::TableStyle)
                    fail(S::MissingTarget,0u);
                continue;
            }
            F expected=F::Entity;
            switch (reference.kind) {
            case K::Self:case K::Owner:++report.boundReferences;continue; // source-chain proof above
            case K::TextStyle:expected=F::TextStyle;break;
            case K::LineType:expected=F::LineType;break;
            case K::TableStyle:expected=F::TableStyle;break;
            case K::Field:expected=F::Field;break;
            case K::BlockRecord:expected=F::BlockRecord;break;
            case K::AttributeDefinition:expected=F::AttributeDefinition;break;
            case K::DataLink:expected=F::DataLink;break;
            case K::ObjectId: {
                const auto* object=lookup(reference.value,F::Entity,true);
                F core=F::Entity;
                if (object || (source.resources.count(reference.value)==0u
                    && tableContentCoreResourceFamily(
                        source,reference.value,core)==1u)) ++report.boundReferences;
                continue;
            }
            case K::UnknownGeometry:fail(S::UnknownRole,reference.value);continue;
            default:fail(S::UnknownRole,reference.value);continue;
            }
            if (lookup(reference.value,expected,false,false,reference.kind==K::BlockRecord)) ++report.boundReferences;
        }
        // Only an explicit block-content association establishes this owner
        // role. Do not guess one for FIELD/value contents carrying attributes.
        for (const auto& row:content->second.m_content.m_rows) for (const auto& cell:row.m_cells) {
            if (!work(cell.m_attributes.size()+1u)) return report;
            for (const auto& attribute:cell.m_attributes) {
                if (attribute.m_attdefHandle==0u || attribute.m_contentIndex>=cell.m_contents.size()) continue;
                const auto& value=cell.m_contents[attribute.m_contentIndex];
                if (value.m_type!=4 || value.m_handle==0u) continue;
                const auto* definition=lookup(attribute.m_attdefHandle,F::AttributeDefinition);
                if (definition && definition->owner!=value.m_handle) fail(S::WrongOwner,attribute.m_attdefHandle);
            }
        }
    }
    // Only selected, source-proved LTYPE rows enter this worklist. Repeated
    // direct/map selections process each row once. STYLE target kind breaks
    // self/cross-family cycles without confusing common reactor back-links
    // (whose separate qualification gate remains open) with these dash roles.
    for(const auto handle:pendingLineTypes) {
        const auto& resource=source.resources.at(handle);
        if(!work(resource.references.size()+1u))return report;
        ++report.lineTypeDependencyRows;
        for(const auto& reference:resource.references) {
            using R=dx_tableResourceRole;
            if(reference.kind==R::LTypeTextStyle || reference.kind==R::LTypeShapeStyle) {
                if(reference.value==0u){fail(S::MissingTarget,0u);continue;}
                const bool shape=reference.kind==R::LTypeShapeStyle;
                if(lookup(reference.value,F::TextStyle,false,shape)) {
                    if(shape)++report.complexShapeStyleBindings;else ++report.complexTextStyleBindings;
                }
            } else if(reference.kind==R::Unknown && reference.value!=0u) {
                ++report.unknownResourceReferences;fail(S::UnknownRole,reference.value);
            }
        }
    }
    report.directRolesBound=report.state==S::Bound;
    if(report.state!=S::Bound)return report;
    if(!work(source.entitiesSources.size()+1u))return report;
    const auto transport=entitiesSourceReport(data).state;
    if(transport!=EntitiesSourceState::TransportComplete) {
        report.state=transport==EntitiesSourceState::NotCaptured?S::EntitiesSourceMissing:
            transport==EntitiesSourceState::ContextMismatch?S::EntitiesSourceMismatch:S::EntitiesSourceIncomplete;
        return report;
    }
    if(source.entitiesTableIdentityFailed) {report.state=S::EntitiesSourceMismatch;return report;}
    for(const auto& table:source.tables) {
        const auto origin=source.entitiesTables.find(table.first);
        if(!work(table.second.raw.groups.size()+1u))return report;
        if(origin==source.entitiesTables.end()||origin->second.section>=source.entitiesSources.size()
            ||!origin->second.physical||origin->second.physical!=source.entitiesSources[origin->second.section].physical
            ||origin->second.record>=origin->second.physical->records.size()
            ||!blockDeliveryRawMatches(origin->second.physical->records[origin->second.record],table.second.raw,origin->second.physical->binary)) {
            fail(S::EntitiesSourceMismatch,table.first);return report;
        }
        ++report.entitiesPhysicalTablesMatched;
    }
    if(!work(source.entitiesSources.size()+source.entitiesDeliveries.size()+1u))return report;
    const auto delivered=entitiesDeliveryReport(data).state;
    if(delivered!=EntitiesDeliveryState::ObservedTransportComplete) {
        report.state=delivered==EntitiesDeliveryState::NotCaptured||delivered==EntitiesDeliveryState::ReportMissing?S::EntitiesDeliveryMissing:
            delivered==EntitiesDeliveryState::ContextMismatch?S::EntitiesDeliveryMismatch:S::EntitiesDeliveryIncomplete;
        return report;
    }
    for(const auto& table:source.tables) {
        const auto& origin=source.entitiesTables.at(table.first);const auto& row=source.entitiesDeliveries[origin.section];
        const auto ordinal=origin.physical->records[origin.record].marker.ordinal;
        const auto& dispatches=row.delivery->dispatches;
        std::size_t levels=0u;for(auto n=dispatches.size();n;n>>=1u)++levels;
        if(!work(levels+3u))return report;
        const auto at=std::lower_bound(dispatches.begin(),dispatches.end(),ordinal,
            [](const DRW_DxfEntitiesDispatch& d,std::size_t n){return d.begin.ordinal<n;});
        if(at==dispatches.end()||at->begin.ordinal!=ordinal||at->events!=2u
            ||at->firstEvent>=row.observed->size()||row.observed->size()-at->firstEvent<2u) {
            fail(S::EntitiesDeliveryMismatch,table.first);return report;
        }
        for(std::size_t i=0;i<2u;++i) {
            const auto& observed=(*row.observed)[at->firstEvent+i];const auto& event=observed.event;
            const auto* model=dynamic_cast<const DRW_Table*>(observed.model.get());
            if(!work(1u))return report;
            if(!observed.valueObserved||!model||event.handle!=table.first||model->handle!=table.first
                ||event.owner!=table.second.raw.parentHandle||model->parentHandle!=table.second.raw.parentHandle
                ||event.callback!=(i?DRW_DxfEntitiesCallback::addTable:DRW_DxfEntitiesCallback::TableSource)
                ||event.origin!=(i?DRW_DxfEntitiesDeliveryEvent::Origin::Parser:DRW_DxfEntitiesDeliveryEvent::Origin::SourceObserver)
                ||(!i&&!observed.raw)) {fail(S::EntitiesDeliveryMismatch,table.first);return report;}
        }
        ++report.entitiesDeliveredTablesMatched;
    }
    if(pendingBlocks.empty())return report;
    // One bounded reverse index per report, not a full scan for each selected
    // ATTDEF/block-content use. Duplicate definitions cannot borrow a first hit.
    using BlockIndex=std::pair<std::uint32_t,std::uint32_t>;
    const auto n=source.blockSources.size();std::size_t bytes=0u,indexWork=0u,levels=0u;
    for(auto k=n;k;k>>=1u)++levels;
    if(!addAssociativeSlotBytes(n,sizeof(BlockIndex),bytes)||!workspace(bytes)
        ||!addAssociativeSlotBytes(n,levels+1u,indexWork)||!work(indexWork)) {report.state=S::WorkLimit;return report;}
    std::vector<BlockIndex> index;index.reserve(n);
    for(const auto& block:source.blockSources)if(block.second.original)index.emplace_back(block.second.original->parentHandle,block.first);
    std::sort(index.begin(),index.end());
    for(std::size_t node=0;node<pendingBlocks.size();++node) {
        const auto handle=pendingBlocks[node];
        if(!work(levels+2u))return report;
        const auto at=std::lower_bound(index.begin(),index.end(),BlockIndex{handle,0u});
        if(at==index.end()||at->first!=handle){fail(S::BlockSourceMissing,handle);return report;}
        if(at+1u!=index.end()&&(at+1u)->first==handle){fail(S::AmbiguousBlockDefinition,handle);return report;}
        const auto state=inspectTableBlockSource(data,handle,at->second,report);
        if(state!=S::Bound){fail(state,handle);return report;}
        const auto& row=source.blockSources.at(at->second);
        for(const auto& item:row.compoundBodies) {
            if(!item.second||!item.second->model||item.first>=row.membership->ranges.size()) {
                report.firstSourceBlock=at->second;fail(S::BlockSourceIncomplete,handle);return report;
            }
            const auto* insert=dynamic_cast<const DRW_Insert*>(item.second->model.get());
            if(!insert)continue;
            const auto member=row.membership->ranges[item.first].first;
            const auto diagnose=[&]() {report.firstSourceBlock=at->second;report.firstSourceMember=member;};
            ++report.blockNameReferences;
            // Charge normalization before allocating. The shared Unicode key
            // detects namespace ambiguity, not native collation equivalence.
            std::size_t nameBytes=64u,nameWork=32u;
            if(!addAssociativeSlotBytes(insert->name.size(),6u,nameBytes)
                ||!addAssociativeSlotBytes(insert->name.size(),4u,nameWork)
                ||!workspace(nameBytes)||!work(nameWork)) {report.state=S::WorkLimit;diagnose();return report;}
            std::string key;
            if(insert->name.empty()||insert->name.find('\0')!=std::string::npos
                ||!dx_symbol_output::nameKey(insert->name,key)) {fail(S::InvalidNamespace,0u);diagnose();return report;}
            const auto target=source.resourceNames.find({F::BlockRecord,std::move(key)});
            if(target==source.resourceNames.end()) {fail(S::MissingTarget,0u);diagnose();return report;}
            const auto* resource=lookup(target->second,F::BlockRecord,false,false,true);
            if(!resource) {diagnose();return report;}
            const auto* model=dynamic_cast<const DRW_Block_Record*>(resource->model.get());
            if(!model) {fail(S::ResourceProofMissing,target->second);diagnose();return report;}
            // Exact UTF-8 spelling and ASCII-case variants are admitted. A
            // wider fold-only alias remains explicitly unqualified instead of
            // binding a potentially different block by a low-information key.
            if(!dx_block_membership::equal(insert->name,model->name)) {
                fail(S::BlockNameCollationUnqualified,target->second);diagnose();return report;
            }
            if(!workspace(4u*sizeof(BlockEdge))||!work(1u)) {diagnose();return report;}
            blockEdges.push_back({node,queuedBlocks.at(target->second),at->second,member});
            ++report.blockNameBindings;
        }
    }
    // Edges were appended in source-node order above. A bounded iterative DFS
    // finds a real back edge (including self references), without recursion,
    // repeated target expansion, or an unrelated positive body hiding a cycle.
    struct Frame {std::size_t node,next;};
    const auto nodes=pendingBlocks.size();std::size_t graphBytes=sizeof(std::size_t),graphWork=0u;
    if(!addAssociativeSlotBytes(nodes,sizeof(std::size_t)+sizeof(std::uint8_t)+sizeof(Frame),graphBytes)
        ||!addAssociativeSlotBytes(nodes,8u,graphWork)||!addAssociativeSlotBytes(blockEdges.size(),8u,graphWork)
        ||!workspace(graphBytes)||!work(graphWork)) {report.state=S::WorkLimit;return report;}
    std::vector<std::size_t> offsets(nodes+1u,blockEdges.size());
    std::size_t edge=0u;
    for(std::size_t node=0;node<nodes;++node) {offsets[node]=edge;while(edge<blockEdges.size()&&blockEdges[edge].from==node)++edge;}
    std::vector<std::uint8_t> colors(nodes,0u);std::vector<Frame> stack;stack.reserve(nodes);
    for(std::size_t root=0;root<nodes;++root) {
      if (colors[root])
        continue;
      colors[root] = 1u;
      stack.push_back({root, offsets[root]});
      while (!stack.empty()) {
        auto &frame = stack.back();
        if (frame.next == offsets[frame.node + 1u]) {
          colors[frame.node] = 2u;
          stack.pop_back();
          continue;
        }
        const auto link = blockEdges[frame.next++];
        if (colors[link.to] == 1u) {
          report.firstSourceBlock = link.block;
          report.firstSourceMember = link.member;
          fail(S::BlockReferenceCycle, pendingBlocks[link.to]);
          return report;
        }
        if (!colors[link.to]) {
          colors[link.to] = 1u;
          stack.push_back({link.to, offsets[link.to]});
        }
        }
    }
    report.blockNameGraphAcyclic=true;
    return report;
    } catch (...) {report.state=S::CaptureFailed;return report;}
}

bool dx_iface::tableSourceCaptureOpen() const noexcept {
    if (!cData || m_tableSourceReadData != cData) return false;
    const auto& source = cData->m_tableDxfSource;
    return source.reader == this && !source.closed && !source.failed
        && !source.contextFailed && source.generation == cData->importGeneration
        && source.generation == 1u && cData->sourceFormat == dx_source_format::DXF;
}

namespace {
bool estimateTableResourceBytes(dx_tableResourceFamily family,const DRW_TableEntry& model,
                                std::size_t& bytes,std::size_t& items) noexcept {
    using F=dx_tableResourceFamily;
    items=0u;
    const auto plain=[&](const auto* value,auto estimate) {
        return value && estimate(*value,bytes,items);
    };
    switch (family) {
    case F::TextStyle:return model.tType==DRW::STYLE
        && plain(dynamic_cast<const DRW_Textstyle*>(&model),estimateTextStyleTypedBytes);
    case F::LineType:return model.tType==DRW::LTYPE
        && plain(dynamic_cast<const DRW_LType*>(&model),estimateLTypeTypedBytes);
    case F::AppId:return model.tType==DRW::APPID
        && plain(dynamic_cast<const DRW_AppId*>(&model),estimateAppIdTypedBytes);
    case F::Layer:return model.tType==DRW::LAYER
        && plain(dynamic_cast<const DRW_Layer*>(&model),estimateLayerTypedBytes);
    case F::BlockRecord:return model.tType==DRW::BLOCK_RECORD
        && plain(dynamic_cast<const DRW_Block_Record*>(&model),estimateBlockRecordTypedBytes);
    default:break;
    }
    switch (family) {
    case F::TableStyle: {
        const auto* value=dynamic_cast<const DRW_TableStyle*>(&model);
        return value && model.tType==DRW::TABLESTYLE && estimateTableStyleTypedBytes(*value,bytes,items);
    }
    case F::CellStyleMap: {
        const auto* value=dynamic_cast<const DRW_CellStyleMap*>(&model);
        return value && model.tType==DRW::CELLSTYLEMAP && estimateCellStyleMapTypedBytes(*value,bytes,items);
    }
    case F::Field: {
        const auto* value=dynamic_cast<const DRW_Field*>(&model);
        return value && model.tType==DRW::FIELD && estimateFieldTypedBytes(*value,bytes,items);
    }
    case F::DataLink: {
        const auto* value=dynamic_cast<const DRW_DataLink*>(&model);
        return value && model.tType==DRW::DATALINK && estimateDataLinkTypedBytes(*value,bytes,items);
    }
    case F::Dictionary: {
        const auto* value=dynamic_cast<const DRW_Dictionary*>(&model);
        return value && model.tType==DRW::DICTIONARY && estimateDictionaryTypedBytes(*value,bytes,items);
    }
    case F::XRecord: {
        const auto* value=dynamic_cast<const DRW_XRecord*>(&model);
        return value && model.tType==DRW::XRECORD && estimateXRecordTypedBytes(*value,bytes,items);
    }
    default:return false;
    }
}
} // namespace

bool dx_iface::chargeTableResource(std::size_t bytes,std::size_t items) noexcept {
    if (!tableSourceCaptureOpen()) return false;
    auto& source=cData->m_tableDxfSource;
    if (source.resourceCaptureFailed) return false;
    if (!addAssociativeRetainedBytes(sizeof(dx_data::TableDxfSourceCapture::Resource)
            +8u*sizeof(void*),bytes)
        || source.resourceRecords>=source.maxResourceRecords
        || source.resourceItems>source.maxResourceItems || items>source.maxResourceItems-source.resourceItems
        || source.resourceBytes>source.maxResourceBytes || bytes>source.maxResourceBytes-source.resourceBytes) {
        source.resourceCaptureFailed=true; return false;
    }
    ++source.resourceRecords; source.resourceItems+=items; source.resourceBytes+=bytes;
    return true;
}

template<class T> void dx_iface::retainTableResource(dx_tableResourceFamily family,const T& data) noexcept {
    if (!tableSourceCaptureOpen() || data.handle==0u) return;
    auto& source=cData->m_tableDxfSource;
    if (source.resourceCaptureFailed) return;
    const auto pending=source.resources.find(data.handle);
    const bool symbol=pending!=source.resources.end() && pending->second.awaitingSymbol
        && pending->second.family==family && !pending->second.model;
    if (pending!=source.resources.end() && !symbol) {source.resourceCaptureFailed=true;return;}
    std::size_t bytes=0u,items=0u;
    const auto* map=dynamic_cast<const DRW_CellStyleMap*>(&data);
    using F=dx_tableResourceFamily;
    const bool named=family==F::TextStyle || family==F::LineType || family==F::BlockRecord
        || family==F::AppId || family==F::Layer;
    if (!estimateTableResourceBytes(family,data,bytes,items)
        || !addTableSourceObjectNodeBytes(data,bytes)
        || (map && !addAssociativeSlotBytes(map->m_cellStyles.size(),sizeof(int)+4u*sizeof(void*),bytes))
        || (named && (!addAssociativeSlotBytes(data.name.size(),3u,bytes)
            || !addAssociativeRetainedBytes(sizeof(std::pair<F,UTF8STRING>)+8u*sizeof(void*)+1u,bytes)))) {
        source.resourceCaptureFailed=true; return;
    }
    if (!chargeTableResource(bytes,items)) return;
    try {
        dx_data::TableDxfSourceCapture::Resource resource;
        resource.family=family;resource.owner=data.parentHandle;
        auto model=std::make_shared<T>(data);
        if(auto* style=dynamic_cast<DRW_TableStyle*>(model.get()))
            resource.namespaceComplete=style->finalizeDxfNestedStyles();
        resource.model=std::move(model);
        if (named) {
            std::string key;
            const auto* textStyle=dynamic_cast<const DRW_Textstyle*>(&data);
            const bool unnamedShape=textStyle && (textStyle->flags&1)!=0 && data.name.empty();
            resource.invalidName=!unnamedShape && (data.name.empty() || data.name.find('\0')!=std::string::npos
                || !dx_symbol_output::nameKey(data.name,key));
            if (!resource.invalidName && !unnamedShape) {
                const auto name=source.resourceNames.emplace(std::make_pair(family,std::move(key)),data.handle);
                if (!name.second) {
                    resource.ambiguousName=true;
                    const auto previous=source.resources.find(name.first->second);
                    if (previous!=source.resources.end()) previous->second.ambiguousName=true;
                    else source.resourceCaptureFailed=true;
                }
            }
        }
        if (map) {
            resource.namespaceComplete=map->finalizeDxf();
            for (const auto& style:map->m_cellStyles) {
                if (!resource.styleIds.insert(style.m_id).second) resource.duplicateStyleId=true;
                if (style.m_id<=0 || (style.m_id>4 && style.m_id<101)) resource.invalidStyleId=true;
            }
        }
        if (const auto* dictionary=dynamic_cast<const DRW_Dictionary*>(&data)) {
            resource.namespaceComplete=dictionary->hasCompleteDxfEntries();
            for (const auto& entry:dictionary->m_entries) {
                if (entry.m_name!="ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP") continue;
                ++resource.cellMapEntries; resource.cellMapTarget=entry.m_handle;
                using Role=DRW_Dictionary::Entry::DxfHandleCode;
                resource.cellMapOwnerEdge=entry.m_dxfHandleCode==Role::SoftOwner
                    || entry.m_dxfHandleCode==Role::HardOwner;
            }
        }
        if(symbol) {
            resource.raw=std::move(pending->second.raw);
            resource.rawTypedMismatch=pending->second.rawTypedMismatch;
            pending->second=std::move(resource);
            proveTableResourceSource(data.handle);
        } else if (!source.resources.emplace(data.handle,std::move(resource)).second) source.resourceCaptureFailed=true;
    } catch (...) {source.resourceCaptureFailed=true;}
}

void dx_iface::retainTableEntityIdentity(const DRW_Entity& data) noexcept {
    if (!tableSourceCaptureOpen() || data.handle==0u || data.eType==DRW::TABLE) return;
    auto& source=cData->m_tableDxfSource;
    if (source.resourceCaptureFailed) return;
    const auto pending=source.resources.find(data.handle);
    if(pending!=source.resources.end()) {
        auto& row=pending->second;
        const auto* definition=dynamic_cast<const DRW_Attdef*>(&data);
        if(!definition||!row.awaitingAttdef||!row.attdefModel||!row.raw
            ||row.family!=dx_tableResourceFamily::AttributeDefinition) {
            source.resourceCaptureFailed=true;return;
        }
        row.awaitingAttdef=false;
        if(!source.attdefPending){source.resourceProofCaptureFailed=true;return;}
        --source.attdefPending;
        std::size_t work=0u;
        if(!dxfAttdef::Decoder::hasNoNativeWriteBindings(*definition)
            ||!estimateTypedEntityRetainedBytes(*definition,sizeof(DRW_Attdef),work)
            ||source.resourceProofWork>source.maxResourceProofWork
            ||work>source.maxResourceProofWork-source.resourceProofWork) {
            source.resourceProofCaptureFailed=true;return;
        }
        source.resourceProofWork+=work;
        const auto equal=[&](const DRW_Variant& a,const DRW_Variant& b) noexcept {
            return standardDwgVariantEqual(a,b,row.raw->m_version);
        };
        row.attdefPairMatched=dxfAttdef::Decoder::observe(*definition)==row.attdefState
            &&dxfAttdef::Decoder::sameModel(*definition,*row.attdefModel,equal);
        if(!row.attdefPairMatched)source.resourceProofCaptureFailed=true;
        else proveAttdefSourceFields(data.handle);
        pairAttdefOrigin(row,*definition);
        return;
    }
    if (!chargeTableResource(0u,0u)) return;
    try {
        dx_data::TableDxfSourceCapture::Resource resource;
        resource.family=dynamic_cast<const DRW_Attdef*>(&data)
            ?dx_tableResourceFamily::AttributeDefinition:dx_tableResourceFamily::Entity;
        resource.owner=data.parentHandle;
        if (!source.resources.emplace(data.handle,std::move(resource)).second) source.resourceCaptureFailed=true;
    } catch (...) {source.resourceCaptureFailed=true;}
}

bool dx_iface::wantsDxfSymbolSource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfResourceSource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfNamespaceSource() const {return tableSourceCaptureOpen();}

bool dx_iface::wantsDxfRootDictionarySource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfDictionarySource() const {return tableSourceCaptureOpen();}
bool dx_iface::wantsDxfPointCloudDefinitionSource() const {
    return tableSourceCaptureOpen();
}

bool dx_iface::wantsDxfBlockRecordSource() const {return tableSourceCaptureOpen();}

namespace {
bool blockSourceModelEqual(const DRW_Block& a,const DRW_Block& b,DRW::Version version,bool reconciled) noexcept {
    const auto real=[](double x,double y){return std::memcmp(&x,&y,sizeof(x))==0;};
    const auto point=[&](const DRW_Coord& x,const DRW_Coord& y){return real(x.x,y.x)&&real(x.y,y.y)&&real(x.z,y.z);};
    const auto variant=[&](const DRW_Variant& x,const DRW_Variant& y){return standardDwgVariantEqual(x,y,version);};
    return dxfAttdef::Decoder::sameEntityModel(a,b,variant)
        &&point(a.basePoint,b.basePoint)&&point(a.extPoint,b.extPoint)
        &&real(a.thickness,b.thickness)&&real(a.xAxisAngle,b.xAxisAngle)
        &&a.flags==b.flags&&a.xrefUnloaded==b.xrefUnloaded&&a.xrefPath==b.xrefPath
        &&a.description==b.description&&a.hasDescription==b.hasDescription&&a.getIsEnd()==b.getIsEnd()
        &&(reconciled||(a.name==b.name&&a.insUnits==b.insUnits&&a.previewData==b.previewData));
}
}

bool dx_iface::wantsDxfBlockSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto version=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV);
    return version>=DRW::AC1021&&version<=DRW::AC1032;
}

bool dx_iface::chargeDxfBlockSource(const DRW_Block& value,const DRW_RawDxfObject* raw) noexcept {
    auto& source=cData->m_tableDxfSource;
    std::size_t model=0u,bytes=0u,rawBytes=0u,work=0u;
    const auto groups=raw?raw->groups.size():0u;
    if(!dxfAttdef::Decoder::hasNoNativeEntityWriteBindings(value)
        ||!estimateTypedBlockRetainedBytes(value,false,model)
        ||!addAssociativeRetainedBytes(sizeof(DRW_Block)+8u*sizeof(void*),model)
        ||!addAssociativeSlotBytes(model,2u,bytes) // copy temporaries plus owned snapshot
        ||!addAssociativeRetainedBytes(sizeof(dx_data::TableDxfSourceCapture::BlockSource)+8u*sizeof(void*),bytes)
        ||(raw&&!estimateRawDxfObjectBytes(*raw,rawBytes))
        ||!addAssociativeRetainedBytes(rawBytes,bytes)
        ||!addAssociativeRetainedBytes(bytes,work)
        ||source.blockSourceBytes>source.maxBlockSourceBytes||bytes>source.maxBlockSourceBytes-source.blockSourceBytes
        ||source.blockSourceGroups>source.maxBlockSourceGroups||groups>source.maxBlockSourceGroups-source.blockSourceGroups
        ||source.blockSourceWork>source.maxBlockSourceWork||work>source.maxBlockSourceWork-source.blockSourceWork) {
        source.blockSourceCaptureFailed=true;return false;
    }
    source.blockSourceBytes+=bytes;source.blockSourceGroups+=groups;source.blockSourceWork+=work;
    return true;
}

void dx_iface::addDxfBlockBeginSource(const DRW_Block& value,const DRW_RawDxfObject& raw) {
    retainDxfBlockSource(value,raw,false);
}
void dx_iface::addDxfBlockEndSource(const DRW_Block& value,const DRW_RawDxfObject& raw) {
    retainDxfBlockSource(value,raw,true);
}

void dx_iface::captureDxfBlockReadContext(AttdefOriginBlock& row) noexcept {
    auto& s=cData->m_tableDxfSource;dxfRW::DxfReadContext live;
    if(!s.entitiesReadInput||!s.entitiesReadInput->getDxfReadContext(live)
        ||(live.sourceVersion==DRW::AC1018?live.codecVersion!=DRW::AC1015:
            (live.sourceVersion<DRW::AC1021||live.sourceVersion>DRW::AC1032||live.codecVersion!=DRW::AC1021))
        ||live.codecCodePage.size()>128u)return;
    using C=dx_data::TableDxfSourceCapture::EntitiesReadContext;
    std::size_t bytes=sizeof(C)+8u*sizeof(void*);
    if(!addAssociativeRetainedBytes(live.codecCodePage.size(),bytes)||!addAssociativeRetainedBytes(live.declaration.size(),bytes)
        ||s.blockSourceBytes>s.maxBlockSourceBytes||bytes>s.maxBlockSourceBytes-s.blockSourceBytes
        ||s.blockSourceWork>s.maxBlockSourceWork||bytes>s.maxBlockSourceWork-s.blockSourceWork){s.blockSourceCaptureFailed=true;return;}
    s.blockSourceBytes+=bytes;s.blockSourceWork+=bytes;
    try {
        C context;context.sourceVersion=live.sourceVersion;context.codecVersion=live.codecVersion;
        context.codecCodePage=live.codecCodePage;context.declaration=live.declaration;context.hasDeclaration=live.hasDeclaration;
        context.compatibilityProfile=live.compatibilityProfile;context.textEncoding=live.textEncoding;context.codePagePolicy=live.codePagePolicy;
        context.applyExtrusion=live.applyExtrusion;context.binary=live.binary;context.captured=true;
        row.context=std::make_shared<const C>(std::move(context));row.contextOwner=row.context;row.contextMatched=true;
    }catch(...){s.blockSourceCaptureFailed=true;}
}

void dx_iface::observeDxfBlockReadContext(AttdefOriginBlock& row) noexcept {
  if (!row.contextMatched)
    return;
  const auto &c = row.context;
  dxfRW::DxfReadContext live;
  const auto *input = cData->m_tableDxfSource.entitiesReadInput;
  if (!c || c.get() != row.contextOwner.get() ||
      c.owner_before(row.contextOwner) || row.contextOwner.owner_before(c) ||
      !input || !input->getDxfReadContext(live) ||
      std::tie(c->sourceVersion, c->codecVersion, c->codecCodePage,
               c->declaration, c->hasDeclaration, c->compatibilityProfile,
               c->textEncoding, c->codePagePolicy, c->applyExtrusion,
               c->binary) !=
          std::tie(live.sourceVersion, live.codecVersion, live.codecCodePage,
                   live.declaration, live.hasDeclaration,
                   live.compatibilityProfile, live.textEncoding,
                   live.codePagePolicy, live.applyExtrusion, live.binary))
    row.contextMatched = false;
}

void dx_iface::observeDxfBlockOrigin(AttdefOriginBlock& row,dxfRW::DxfBlockSourceView::Phase phase,const DRW_Entity* model,
    const DRW_RawDxfObject* raw,const DRW_DxfBlockChildrenSource* physical,const DRW_DxfBlockDeliverySource* delivery,
    const DRW_DxfBlockDeliveryEvent* event,std::uint64_t scope,std::size_t index) noexcept {
    using P=dxfRW::DxfBlockSourceView::Phase;auto& s=cData->m_tableDxfSource;
    if(row.originFailed||s.blockOriginCaptureFailed)return;
    if(s.blockOriginWork>s.maxBlockOriginWork||128u>s.maxBlockOriginWork-s.blockOriginWork){s.blockOriginCaptureFailed=true;return;}
    s.blockOriginWork+=128u;dxfRW::DxfBlockSourceView view;const auto* input=s.entitiesReadInput;
    const auto fail=[&](){row.originFailed=true;};
    if(!input||!input->getDxfBlockSourceView(view)||view.phase!=phase||!row.original
        ||view.blockHandle!=row.original->handle||view.blockRecord!=row.original->parentHandle){fail();return;}
    const auto current=static_cast<unsigned>(phase);
    if(current<=4u) {
        const auto expected=current==1u?0u:current==2u?1u:current==3u?3u:7u;
        if(row.originPhases!=expected||!view.block||view.block!=model||!view.source){fail();return;}
        const auto state=dxfAttdef::Decoder::entityCursor(*model);
        if(state.present!=view.originalPendingXdata||state.coordinateMask!=view.originalCoordinateMask){fail();return;}
        if(phase==P::BeginSource||phase==P::EndSource) {
            if(raw!=view.source){fail();return;}row.publishedEndpoint=view.block;row.publishedEndpointRaw=view.source;
        } else {
            if(row.publishedEndpoint!=view.block||row.publishedEndpointRaw!=view.source){fail();return;}
            row.publishedEndpoint=nullptr;row.publishedEndpointRaw=nullptr;
        }
        row.originPhases|=static_cast<std::uint16_t>(1u<<(current-1u));return;
    }
    if(phase==P::Children) {
        if(row.originPhases!=15u||!physical||physical!=view.physical){fail();return;}
        row.publishedChildren=physical;row.originPhases|=16u;return;
    }
    if(phase==P::Manifest) {
        if(row.originPhases!=31u||!delivery||delivery!=view.delivery||view.physical!=row.publishedChildren||view.scope!=delivery->scopeId){fail();return;}
        row.publishedDelivery=delivery;row.originPhases|=32u;return;
    }
    if(!row.delivery||view.delivery!=row.publishedDelivery||view.physical!=row.publishedChildren||view.scope!=row.delivery->scopeId){fail();return;}
    if(phase==P::Finish||phase==P::Close) {
        const auto expected=phase==P::Finish?63u:127u;
        if(row.originPhases!=expected||row.originPending||row.originEvents!=row.delivery->events.size()
            ||(phase==P::Finish&&scope!=view.scope)){fail();return;}
        row.originPhases|=phase==P::Finish?64u:128u;
        if(phase==P::Close){row.publishedChildren=nullptr;row.publishedDelivery=nullptr;}return;
    }
    if(row.originPhases!=63u||index!=view.index||index!=row.originEvents||scope!=view.scope
        ||!event||event!=view.event||index>=row.delivery->events.size()){fail();return;}
    if(phase==P::CallbackBegin) {
        if(row.originPending){fail();return;}row.originPending=true;row.originValue=false;
    } else if(phase==P::CallbackValue) {
        if(!row.originPending||row.originValue||model!=view.entity||raw!=view.raw){fail();return;}
        if(model){const auto state=dxfAttdef::Decoder::entityCursor(*model);
            if(state.present!=view.originalPendingXdata||state.coordinateMask!=view.originalCoordinateMask){fail();return;}}
        row.originValue=true;
    } else if(phase==P::CallbackEnd) {
        if(!row.originPending||!row.originValue){fail();return;}row.originPending=false;row.originValue=false;++row.originEvents;
    } else fail();
}

void dx_iface::retainDxfBlockSource(const DRW_Block& value,const DRW_RawDxfObject& raw,bool footer) noexcept {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto fail=[&](){source.blockSourceCaptureFailed=true;};
    if(!tableSourceCaptureOpen()){fail();return;}
    if(source.blockSourceCaptureFailed)return;
    if(value.eType!=DRW::BLOCK||value.getIsEnd()!=footer||!value.handle
        ||!asciiIdentifierEquals(raw.name,footer?"ENDBLK":"BLOCK")
        ||raw.handle!=value.handle||raw.parentHandle!=value.parentHandle
        ||raw.m_version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
        ||(raw.m_version!=DRW::AC1018&&raw.m_version<DRW::AC1021)||raw.m_version>DRW::AC1032
        ||raw.rawValues.size()!=raw.groups.size()) {fail();return;}
    if(!footer&&(source.blockSourceActive||source.blockSources.count(value.handle)
        ||source.blockSources.size()>=source.maxBlockSourceRecords)) {fail();return;}
    auto existing=source.blockSources.find(source.blockSourceActive);
    if(footer&&(existing==source.blockSources.end()||!existing->second.beginPaired||existing->second.footer
        ||!currentBlock||currentBlock==cData->mBlock||currentBlock->handle!=source.blockSourceActive)) {fail();return;}
    const auto groups=raw.groups.size();
    if(source.blockSourceGroups>source.maxBlockSourceGroups||groups>source.maxBlockSourceGroups-source.blockSourceGroups
        ||groups>source.maxBlockSourceWork/64u||source.blockSourceWork>source.maxBlockSourceWork-groups*64u) {fail();return;}
    source.blockSourceWork+=groups*64u; // charge scalar inspection BEFORE visiting it
    for(const auto& field:raw.groups)
        if((field.type()!=DRW_Variant::STRING&&field.type()!=DRW_Variant::INTEGER
                &&field.type()!=DRW_Variant::INTEGER64&&field.type()!=DRW_Variant::DOUBLE)
            ||(field.type()==DRW_Variant::STRING&&!field.content.s)
            ||field.isLayerRef()||field.rawDwgLayerReference()!=0u||field.dwgCmColorValue()) {fail();return;}
    if(!chargeDxfBlockSource(value,&raw))return;
    try {
        const auto cursor=dxfAttdef::Decoder::entityCursor(value); // original, before copying
        auto model=std::make_shared<const DRW_Block>(value);
        auto body=std::make_shared<const DRW_RawDxfObject>(raw);
        if(footer) {
            observeDxfBlockReadContext(existing->second);
            if(existing->second.context&&(raw.m_version!=existing->second.context->sourceVersion||raw.hasRawValues==existing->second.context->binary))existing->second.contextMatched=false;
            existing->second.footerCursor=cursor;existing->second.footer=std::move(model);
            existing->second.endRaw=std::move(body);
            observeDxfBlockOrigin(existing->second,dxfRW::DxfBlockSourceView::Phase::EndSource,&value,&raw);
        } else {
            dx_data::TableDxfSourceCapture::BlockSource row;
            captureDxfBlockReadContext(row);
            if(row.context&&(raw.m_version!=row.context->sourceVersion||raw.hasRawValues==row.context->binary))row.contextMatched=false;
            row.originalCursor=cursor;row.original=std::move(model);row.beginRaw=std::move(body);
            observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::BeginSource,&value,&raw);
            row.deliveryExpected=wantsDxfBlockDeliverySource();
            if(!source.blockSources.emplace(value.handle,std::move(row)).second){fail();return;}
            source.blockSourceActive=value.handle;++source.blockSourcePending;
        }
    } catch(...) {fail();}
}

void dx_iface::pairDxfBlockSource(const DRW_Block& value,bool footer) noexcept {
    if(!tableSourceCaptureOpen())return;
    auto& source=cData->m_tableDxfSource;
    if(source.blockSourceCaptureFailed||!source.blockSourceActive)return;
    const auto found=source.blockSources.find(source.blockSourceActive);
    if(found==source.blockSources.end()){source.blockSourceCaptureFailed=true;return;}
    auto& row=found->second;
    observeDxfBlockReadContext(row);
    observeDxfBlockOrigin(row,footer?dxfRW::DxfBlockSourceView::Phase::EndTyped:dxfRW::DxfBlockSourceView::Phase::BeginTyped,&value);
    const auto* original=footer?row.footer.get():row.original.get();
    const auto cursor=footer?row.footerCursor:row.originalCursor;
    const auto version=row.beginRaw->m_version;
    if(!original||(footer?row.footerPaired:row.beginPaired)
        ||!(cursor==dxfAttdef::Decoder::entityCursor(value))
        ||!blockSourceModelEqual(*original,value,version,!footer)
        ||!chargeDxfBlockSource(value,nullptr)) {source.blockSourceCaptureFailed=true;return;}
    if(footer) {row.footerPaired=true;return;}
    try {row.effective=std::make_shared<const DRW_Block>(value);row.beginPaired=true;}
    catch(...) {source.blockSourceCaptureFailed=true;}
}

void dx_iface::closeDxfBlockSource() noexcept {
    if(!tableSourceCaptureOpen())return;
    auto& source=cData->m_tableDxfSource;
    if(!source.blockSourceActive)return;
    const auto found=source.blockSources.find(source.blockSourceActive);
    if(found==source.blockSources.end()||!currentBlock||currentBlock==cData->mBlock
        ||currentBlock->handle!=source.blockSourceActive)source.blockSourceCaptureFailed=true;
    if(found!=source.blockSources.end()) {
        auto& row=found->second;
        observeDxfBlockOrigin(row,dxfRW::DxfBlockSourceView::Phase::Close);
        row.publishedEndpoint=nullptr;row.publishedEndpointRaw=nullptr;row.publishedChildren=nullptr;row.publishedDelivery=nullptr;
        if(row.closed||!row.beginPaired||!row.footerPaired)source.blockSourceCaptureFailed=true;
        if(row.deliveryExpected&&!row.deliveryFinished)source.blockDeliveryCaptureFailed=true;
        row.closed=true;
        if(source.blockSourcePending)--source.blockSourcePending;else source.blockSourceCaptureFailed=true;
        if(row.beginPaired&&row.footerPaired&&!source.blockSourceCaptureFailed)proveDxfBlockSource(found->first);
        closeAttdefOrigins(found->first);
    }
    source.blockSourceActive=0u;
}

void dx_iface::proveDxfBlockSource(std::uint32_t handle) noexcept {
    auto& source=cData->m_tableDxfSource;
    const auto found=source.blockSources.find(handle);
    if(found==source.blockSources.end()||source.blockSourceCaptureFailed)return;
    auto& row=found->second;
    if(!row.original||!row.effective||!row.footer||!row.beginRaw||!row.endRaw||!row.contextMatched||!row.context)return;
    try {
        for(bool footer:{false,true}) {
            const auto& raw=footer?*row.endRaw:*row.beginRaw;
            const auto& model=footer?*row.footer:*row.original;
            const auto cursor=footer?row.footerCursor:row.originalCursor;
            auto& matched=footer?row.footerFieldsMatched:row.beginFieldsMatched;
            auto& profile=footer?row.endProfile:row.beginProfile;
            std::size_t rawBytes=0u,modelBytes=0u,bytes=0u,work=8192u;
            if(!estimateRawDxfObjectBytes(raw,rawBytes)||!estimateTypedBlockRetainedBytes(model,false,modelBytes)
                ||!addAssociativeRetainedBytes(sizeof(DRW_Block),modelBytes)
                ||!addAssociativeSlotBytes(rawBytes,3u,bytes)
                ||!addAssociativeRetainedBytes(modelBytes,bytes)
                ||!addAssociativeSlotBytes(raw.groups.size(),sizeof(dx_attdef_source::Span),bytes)
                ||!addAssociativeRetainedBytes(bytes,work)||!addAssociativeSlotBytes(raw.groups.size(),64u,work)
                ||source.blockSourceBytes>source.maxBlockSourceBytes||bytes>source.maxBlockSourceBytes-source.blockSourceBytes
                ||source.blockSourceWork>source.maxBlockSourceWork||work>source.maxBlockSourceWork-source.blockSourceWork) {
                source.blockSourceCaptureFailed=true;return;
            }
            source.blockSourceBytes+=bytes;source.blockSourceWork+=work;
            std::string body;
            if(!tableResourceSourceBody(raw,source.maxBlockSourceBytes,body)){source.blockSourceCaptureFailed=true;return;}
            dxfRW::DxfObjectsWriteView view{};view.bytes=body;view.version=raw.m_version;
            const auto& context=*row.context;view.binary=!raw.hasRawValues;
            // Replay the observed active codec, not a legacy declaration that
            // modern DXF may ignore. Preserve that original declaration in the
            // shared context without copying it into every replay decoder.
            view.codePage=context.codecCodePage;view.compatibilityProfile=context.compatibilityProfile;
            dx_standard_output::InputBuffer buffer(body);std::istream input(&buffer);
            auto budget=std::make_shared<DxfReadRetainedBudget>(source.maxBlockSourceBytes);
            auto reader=dx_standard_output::readerFor(input,view,budget);
            if(!reader){source.blockSourceCaptureFailed=true;return;}
            reader->setDxfTextEncoding(context.textEncoding);reader->setDxfCodePagePolicy(context.codePagePolicy);
            reader->setRecordBudget(raw.groups.size());
            // One typed variant per physical group is already covered by the
            // precharged group work. Do not require unpaid work headroom for
            // those nodes again at an otherwise exact aggregate boundary.
            reader->setTypedVariantNodeBudget(raw.groups.size());
            reader->setDecodeWorkBudget(source.maxBlockSourceWork-source.blockSourceWork);
            DRW_Block parsed;dxfBlock::Decoder decoder(parsed,footer);
            bool decoded=true,redundant=true;int code=0;
            while(buffer.position()<body.size()) {
                if(!reader->readRec(&code)||code==0){decoded=false;break;}
                // Opaque application group 3 is consumed inside the shared
                // parser and cannot impersonate the outer redundant name.
                if(!footer&&code==3)redundant=redundant&&reader->getUtf8String()==model.name;
                if(!decoder.parseCode(code,reader)){decoded=false;break;}
            }
            source.blockSourceWork+=reader->decodeWorkCount();
            if(budget->exceeded()||reader->recordBudgetExceeded()||reader->tokenByteBudgetExceeded()
                ||reader->inputByteBudgetExceeded()||reader->decodeWorkBudgetExceeded()
                ||reader->typedVariantNodeBudgetExceeded()){source.blockSourceCaptureFailed=true;return;}
            // Typed parsers can soften allocation failure into false without
            // a budget flag. An undecodable captured carrier is therefore a
            // sticky capture failure, not an ignorable field mismatch.
            if(!decoded||reader->recordCount()!=raw.groups.size()
                ||!decoder.finish(raw.m_version,true,row.original->parentHandle)) {source.blockSourceCaptureFailed=true;return;}
            if(!(cursor==dxfAttdef::Decoder::entityCursor(parsed))
                ||!blockSourceModelEqual(model,parsed,raw.m_version,false))continue;
            matched=true;
            profile=dx_block_source::audit(raw,footer,redundant);
        }
        using R=dx_data::TableDxfSourceCapture::BlockSource::Reconciliation;
        if(!row.beginFieldsMatched||!row.footerFieldsMatched||!row.beginProfile.complete()||!row.endProfile.complete()
            ||row.originalCursor.present||row.originalCursor.coordinateMask||row.footerCursor.present||row.footerCursor.coordinateMask)return;
        if(!row.original->parentHandle||row.original->parentHandle!=row.footer->parentHandle) {row.reconciliation=R::WrongOwner;return;}
        const auto record=source.resources.find(row.original->parentHandle);
        if(record==source.resources.end()||record->second.family!=dx_tableResourceFamily::BlockRecord) {row.reconciliation=R::MissingBlockRecord;return;}
        const auto& resource=record->second;
        const auto* model=dynamic_cast<const DRW_Block_Record*>(resource.model.get());
        if(source.resourceCaptureFailed||source.resourceProofCaptureFailed||!model||!resource.raw
            ||!resource.rawTypedMatched||resource.rawTypedMismatch||resource.awaitingSymbol||resource.invalidName||resource.ambiguousName
            ||resource.raw->m_version!=row.beginRaw->m_version
            ||row.effective->name!=(model->name.empty()?row.original->name:model->name)
            ||row.effective->insUnits!=model->insUnits||row.effective->previewData!=model->previewData) {row.reconciliation=R::SourceMismatch;return;}
        row.recordModel=resource.model;row.recordRaw=resource.raw;
        row.reconciliation=R::Matched;
        // Not whole-block/ATTDEF eligibility: original child order, common
        // targets, live state and exact output proof still remain necessary.
    } catch(...) {source.blockSourceCaptureFailed=true;}
}

bool dx_iface::wantsDxfBlockChildrenSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto version=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV);
    return version>=DRW::AC1021&&version<=DRW::AC1032;
}

namespace {
struct PhysicalCopyBudget {
    std::size_t &records,&groups,&bytes,&work;
    std::size_t maxRecords,maxGroups,maxBytes,maxWork;
};
// Validate/charge original physical carriers before cloning, independently of
// their BLOCK or ENTITIES scope. Scope/owner/phase checks remain with callers.
template<class Source> bool chargePhysicalSourceCopy(const Source& value,PhysicalCopyBudget budget) {
    const auto count=value.records.size();
    if(count>=budget.maxRecords||budget.records>budget.maxRecords-count-1u
        ||budget.work>budget.maxWork
        ||count+1u>(budget.maxWork-budget.work)/64u) return false;
    budget.records+=count+1u;budget.work+=(count+1u)*64u;
    std::size_t bytes=sizeof(value)+8u*sizeof(void*),groups=0u,comments=0u;
    for(std::size_t i=0;i<count;++i) {
        const auto& record=value.records[i];const auto n=record.groups.size();
        const auto next=i+1u<count?value.records[i+1u].marker:value.endMarker;
        if(record.name.empty()||record.marker.ignoredComment||record.marker.ordinal==0u
            ||record.marker.beginOffset>=record.marker.endOffset||record.endOrdinal!=next.ordinal||record.endOffset!=next.beginOffset
            ||n!=record.rawValues.size()||n!=record.spans.size()
            ||record.marker.ordinal>=record.endOrdinal||record.marker.endOffset>record.endOffset
            ||budget.groups>budget.maxGroups||n>budget.maxGroups-budget.groups
            ||budget.work>budget.maxWork||n>(budget.maxWork-budget.work)/64u
            ||!addAssociativeRetainedBytes(sizeof(record),bytes)||!addAssociativeRetainedBytes(record.name.size(),bytes)
            ||!addAssociativeSlotBytes(n,sizeof(DRW_Variant)+sizeof(UTF8STRING)+sizeof(DRW_DxfPhysicalRecordSpan),bytes)) return false;
        budget.groups+=n;budget.work+=n*64u;groups+=n;
        auto ordinal=record.marker.ordinal;auto offset=record.marker.endOffset;
        for(std::size_t j=0;j<n;++j) {
            const auto& field=record.groups[j];const auto& span=record.spans[j];
            if(ordinal==(std::numeric_limits<std::size_t>::max)()||span.ordinal!=ordinal+1u
                ||span.beginOffset<offset||span.beginOffset>=span.endOffset
                ||(span.ignoredComment&&field.code()!=999)||field.code()==0
                ||(value.binary&&!record.rawValues[j].empty())
                ||field.isLayerRef()||field.rawDwgLayerReference()!=0u||field.dwgCmColorValue()) return false;
            ordinal=span.ordinal;offset=span.endOffset;if(span.ignoredComment)++comments;
            if(field.type()==DRW_Variant::STRING) {
                if(!field.content.s)return false;
            } else if(field.type()!=DRW_Variant::INTEGER&&field.type()!=DRW_Variant::INTEGER64&&field.type()!=DRW_Variant::DOUBLE) return false;
            // The variant copy also owns dormant string/binary buffers
            // and private source spelling, not just its active scalar.
            std::size_t payload=0u;
            if(!field.estimateRetainedPayloadBytes(budget.maxBytes,payload)
                ||!addAssociativeRetainedBytes(payload,bytes)
                ||!addAssociativeRetainedBytes(record.rawValues[j].size(),bytes)) return false;
        }
        if(ordinal==(std::numeric_limits<std::size_t>::max)()||ordinal+1u!=record.endOrdinal||offset>record.endOffset) return false;
    }
    std::size_t allowance=0u;
    if(groups!=value.groups||comments!=value.ignoredComments||!addAssociativeSlotBytes(bytes,2u,allowance)
        ||budget.bytes>budget.maxBytes||allowance>budget.maxBytes-budget.bytes
        ||budget.work>budget.maxWork||allowance>budget.maxWork-budget.work) return false;
    budget.bytes+=allowance;budget.work+=allowance;
    return true;
}
}

void dx_iface::addDxfBlockChildrenSource(const DRW_DxfBlockChildrenSource& value) {
    if(!cData)return;
    auto& source=cData->m_tableDxfSource;
    const auto fail=[&](){source.blockChildrenCaptureFailed=true;};
    if(!tableSourceCaptureOpen()){fail();return;}
    if(source.blockChildrenCaptureFailed)return;
    const auto found=source.blockSources.find(value.blockHandle);
    if(value.status!=DRW_DxfBlockChildrenSource::Status::Complete||found==source.blockSources.end()
        ||source.blockSourceActive!=value.blockHandle||!currentBlock||currentBlock==cData->mBlock
        ||currentBlock->handle!=value.blockHandle||!found->second.original||!found->second.footerPaired
        ||found->second.closed||found->second.children||!found->second.beginRaw
        ||value.binary==found->second.beginRaw->hasRawValues||value.blockRecord!=found->second.original->parentHandle
        ||value.version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
        ||!value.endMarker.ordinal||value.endMarker.ignoredComment||value.endMarker.beginOffset>=value.endMarker.endOffset) {fail();return;}
    try {
        PhysicalCopyBudget budget{source.blockChildrenRecords,source.blockChildrenGroups,source.blockChildrenBytes,source.blockChildrenWork,
            source.maxBlockChildrenRecords,source.maxBlockChildrenGroups,source.maxBlockChildrenBytes,source.maxBlockChildrenWork};
        if(!chargePhysicalSourceCopy(value,budget)) {fail();return;}
        found->second.children=std::make_shared<const DRW_DxfBlockChildrenSource>(value);
        observeDxfBlockOrigin(found->second,dxfRW::DxfBlockSourceView::Phase::Children,nullptr,nullptr,&value);
        // Transport only; callback/member/body/target/output proof is separate.
    }catch(...){fail();}
}

namespace {
bool blockDeliverySpanEqual(const DRW_DxfPhysicalRecordSpan& a,const DRW_DxfPhysicalRecordSpan& b) noexcept {
    return a.ordinal==b.ordinal&&a.beginOffset==b.beginOffset&&a.endOffset==b.endOffset&&a.ignoredComment==b.ignoredComment;
}
bool blockDeliveryEventEqual(const DRW_DxfBlockDeliveryEvent& a,const DRW_DxfBlockDeliveryEvent& b) noexcept {
    return a.dispatch==b.dispatch&&a.callback==b.callback&&a.entityType==b.entityType
        &&a.handle==b.handle&&a.owner==b.owner&&a.hasValue==b.hasValue;
}
bool blockDeliveryRawMatches(const DRW_DxfPhysicalEntitySource& physical,const DRW_RawDxfObject& raw,bool binary) noexcept {
    if(raw.name!=physical.name||raw.hasRawValues==binary||raw.groups.size()!=raw.rawValues.size())return false;
    std::size_t at=0;
    for(std::size_t i=0;i<physical.groups.size();++i) {
        if(physical.spans[i].ignoredComment)continue;
        if(at>=raw.groups.size())return false;
        const auto& a=physical.groups[i];const auto& b=raw.groups[at];
        if(a.code()!=b.code()||a.type()!=b.type()||raw.rawValues[at]!=physical.rawValues[i])return false;
        switch(a.type()) {
        case DRW_Variant::STRING:if(!a.content.s||!b.content.s||*a.content.s!=*b.content.s)return false;break;
        case DRW_Variant::INTEGER:if(a.i_val()!=b.i_val())return false;break;
        case DRW_Variant::INTEGER64:if(a.i64_val()!=b.i64_val())return false;break;
        case DRW_Variant::DOUBLE:if(a.d_val()!=b.d_val()||std::signbit(a.d_val())!=std::signbit(b.d_val()))return false;break;
        default:return false;
        }
        ++at;
    }
    return at==raw.groups.size();
}
}

bool dx_iface::wantsDxfEntitiesSource() const {
    if(!tableSourceCaptureOpen())return false;
    const auto version=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV);
    return version>=DRW::AC1021&&version<=DRW::AC1032;
}

void dx_iface::addDxfEntitiesSource(const DRW_DxfEntitiesSource& value) {
  if (!cData)
    return;
  auto &s = cData->m_tableDxfSource;
  const auto fail = [&]() { s.entitiesCaptureFailed = true; };
  if (!tableSourceCaptureOpen()) {
    fail();
    return;
  }
    if(s.entitiesCaptureFailed)return;
    if(value.status!=DRW_DxfEntitiesSource::Status::Complete||!value.scopeId||!cData->m_entitiesContainerIdentity.value
        ||s.entitiesSources.size()>=s.maxEntitiesSections||currentBlock!=cData->mBlock
        ||value.version!=sourceVersionFromDxfHeader(cData->headerC,DRW::UNKNOWNV)
        ||!value.beginMarker.ordinal||value.beginMarker.ignoredComment||value.endMarker.ignoredComment
        ||value.beginMarker.beginOffset>=value.beginMarker.endOffset||value.endMarker.beginOffset>=value.endMarker.endOffset) {fail();return;}
    dxfRW::DxfEntitiesDeliveryTicketPtr ticket;
    if(value.version==DRW::AC1018&&m_legacyIdentityObservationEnabled) {
        if(!s.entitiesReadInput||!(ticket=s.entitiesReadInput->dxfEntitiesSourceTicket(value))) {fail();return;}
    }
    const auto first=value.records.empty()?value.endMarker:value.records.front().marker;
    if(!blockDeliverySpanEqual(first,value.beginMarker)) {fail();return;}
    if(!s.entitiesSources.empty()) {
        const auto& last=*s.entitiesSources.back().physical;
        if(value.scopeId<=last.scopeId||value.binary!=last.binary||value.beginMarker.ordinal<=last.endMarker.ordinal
            ||value.beginMarker.beginOffset<last.endMarker.endOffset) {fail();return;}
    }
    try {
        PhysicalCopyBudget budget{s.entitiesRecords,s.entitiesGroups,s.entitiesBytes,s.entitiesWork,
            s.maxEntitiesRecords,s.maxEntitiesGroups,s.maxEntitiesBytes,s.maxEntitiesWork};
        if(!chargePhysicalSourceCopy(value,budget)) {fail();return;}
        std::size_t extra=sizeof(dx_data::TableDxfSourceCapture::EntitiesSource)+16u*sizeof(void*),names=0u;
        for(const auto& record:value.records)if(dx_block_membership::equal(record.name,"ACAD_TABLE"))++names;
        if(!addAssociativeSlotBytes(names,sizeof(dx_data::TableDxfSourceCapture::EntitiesTableOrigin)+8u*sizeof(void*),extra)
            ||s.entitiesBytes>s.maxEntitiesBytes||extra>s.maxEntitiesBytes-s.entitiesBytes
            ||s.entitiesWork>s.maxEntitiesWork||extra>s.maxEntitiesWork-s.entitiesWork) {fail();return;}
        s.entitiesBytes+=extra;s.entitiesWork+=extra;
        auto physical=std::make_shared<const DRW_DxfEntitiesSource>(value);const auto section=s.entitiesSources.size();
        s.entitiesSources.push_back({cData,s.generation,cData->m_entitiesContainerIdentity.value,physical,ticket});
        for(std::size_t i=0;i<physical->records.size();++i) {
            const auto& record=physical->records[i];if(!dx_block_membership::equal(record.name,"ACAD_TABLE"))continue;
            const auto id=dx_block_membership::identity(record);
            if(id.reason!=dx_block_membership::Reason::Matched
                ||!s.entitiesTables.emplace(id.self,dx_data::TableDxfSourceCapture::EntitiesTableOrigin{section,i,physical}).second)
                s.entitiesTableIdentityFailed=true;
        }
    }catch(...){fail();}
}

bool dx_iface::wantsDxfBlockDeliverySource() const {return wantsDxfBlockChildrenSource();}

namespace {
bool entitiesEventEqual(const DRW_DxfEntitiesDeliveryEvent& a,const DRW_DxfEntitiesDeliveryEvent& b) noexcept {
    return a.dispatch==b.dispatch&&a.callback==b.callback&&a.origin==b.origin&&a.entityType==b.entityType
        &&a.handle==b.handle&&a.owner==b.owner&&a.hasValue==b.hasValue;
}
bool entitiesEventValid(const DRW_DxfEntitiesDeliveryEvent& e) noexcept {
    using C=DRW_DxfEntitiesCallback;using O=DRW_DxfEntitiesDeliveryEvent::Origin;
    const bool source=e.callback==C::TableSource||e.callback==C::AttdefSource;
    return e.callback<C::Count&&e.origin<=O::ProxyRendering
        &&(e.hasValue||(!e.entityType&&!e.handle&&!e.owner))
        &&(source?(e.origin==O::SourceObserver):(e.origin!=O::SourceObserver))
        &&(e.callback!=C::addRawDxfEntity||(e.entityType==0&&e.origin==O::Parser));
}
}

bool dx_iface::wantsDxfEntitiesDeliverySource() const {return wantsDxfEntitiesSource();}

bool dx_iface::concreteEntitiesBodyChildren(const DRW_Entity& value) noexcept {
    if(const auto* pl=dynamic_cast<const DRW_Polyline*>(&value)) {
        const auto* footer=pl->seqEndEntity.get();if(footer&&typeid(*footer)!=typeid(DRW_SeqEnd))return false;
        for(const auto& vertex:pl->vertlist) {const auto* v=vertex.get();if(v&&typeid(*v)!=typeid(DRW_Vertex))return false;}
    }
    if(const auto* insert=dynamic_cast<const DRW_Insert*>(&value)) {
        const auto* footer=insert->seqEndEntity.get();if(footer&&typeid(*footer)!=typeid(DRW_SeqEnd))return false;
        for(const auto& attribute:insert->attlist)if(attribute) {
            const auto* a=attribute.get();if(typeid(*a)!=typeid(DRW_Attrib))return false;
            const auto* nested=a->mtext.get();if(nested&&typeid(*nested)!=typeid(DRW_MText))return false;
        }
    }
    if(const auto* definition=dynamic_cast<const DRW_Attdef*>(&value)) {const auto* nested=definition->mtext.get();if(nested&&typeid(*nested)!=typeid(DRW_MText))return false;}
    return true;
}

bool dx_iface::chargeEntitiesDelivery(std::size_t bytes,std::size_t work) noexcept {
    auto& s=cData->m_tableDxfSource;
    if(s.entitiesDeliveryBytes>s.maxEntitiesDeliveryBytes||bytes>s.maxEntitiesDeliveryBytes-s.entitiesDeliveryBytes
        ||s.entitiesDeliveryWork>s.maxEntitiesDeliveryWork||work>s.maxEntitiesDeliveryWork-s.entitiesDeliveryWork) {
        s.entitiesDeliveryCaptureFailed=true;return false;
    }
    s.entitiesDeliveryBytes+=bytes;s.entitiesDeliveryWork+=work;return true;
}

bool dx_iface::startEntitiesDeliveryScope(std::uint64_t scope) noexcept {
    auto& s=cData->m_tableDxfSource;auto& p=s.entitiesPending;
    if(p.scope)return p.scope==scope;
    if(!scope||!cData->m_entitiesContainerIdentity.value||s.entitiesDeliveryScopes>=s.maxEntitiesDeliveryScopes
        ||s.entitiesDeliveries.size()!=s.entitiesSources.size()
        ||(!s.entitiesDeliveries.empty()&&scope<=s.entitiesDeliveries.back().physical->scopeId)) {
        s.entitiesDeliveryCaptureFailed=true;return false;
    }
    constexpr auto bytes=sizeof(p)+sizeof(dx_data::TableDxfSourceCapture::EntitiesDelivery)
        +sizeof(dx_data::TableDxfSourceCapture::EntitiesDelivery::Certificate)+32u*sizeof(void*);
    if(!chargeEntitiesDelivery(bytes,bytes+64u))return false;
    ++s.entitiesDeliveryScopes;p.container=cData;p.generation=s.generation;p.scope=scope;p.containerId=cData->m_entitiesContainerIdentity.value;p.section=s.entitiesSources.size();return true;
}

namespace {
namespace mlineLtypeAppIdXdataControls {
bool runMlineBlockLineProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    const std::vector<std::uint32_t> blockTargetHandles{0xA900u};
    const std::array<std::pair<std::string_view,std::string_view>,2>
        blockProfiles{{{"AuthorityBlock","203"},
                       {"*Paper_Space","202"}}};
    for(const auto& blockProfile:blockProfiles) {
        const auto targetBlock=blockProfile.first;
        const auto targetOwner=static_cast<std::uint32_t>(
            std::stoul(std::string(blockProfile.second),nullptr,16));
        const auto matchesBlock=[&](const dx_ifaceBlock* block) {
            std::string actualName,expectedName;
            return block!=nullptr
                &&dx_symbol_output::nameKey(block->name,actualName)
                &&dx_symbol_output::nameKey(targetBlock,expectedName)
                &&actualName==expectedName;
        };
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            const bool sourceWritten=write(input,
                sourceWithBlockEntityHandleXdata(sourceBinary,targetBlock,
                                                  blockProfile.second),
                sourceBinary,"AC1027");
            const bool sourceProved=sourceWritten
                &&blockEntityHandleProviderProof(input,sourceBinary,false,
                                                  targetBlock);
            const bool imported=sourceProved
                &&adapter.fileImport(input.string(),&data,false);
            auto* importedTarget=imported
                ?blockTargetLine(data,targetBlock):nullptr;
            if(!sourceWritten||!sourceProved||!imported
                ||importedTarget==nullptr
                ||importedTarget->parentHandle!=targetOwner) {
                std::cerr<<"BLOCKS LINE XDATA source setup failed: "
                         <<targetBlock<<' '<<sourceBinary<<' '<<outputBinary
                         <<" written="<<sourceWritten<<" proved="<<sourceProved
                         <<" imported="<<imported<<" target="
                         <<(importedTarget!=nullptr)
                         <<" targetOwner="
                         <<(importedTarget?importedTarget->parentHandle:0u)
                         <<'\n';
                return false;
            }
            const bool sourceLineBound=
                DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                    adapter,data,0xA900u,targetOwner);
            const bool exported=adapter.fileExport(output.string(),DRW::AC1027,
                                                    outputBinary,&data,false,true);
            const bool outputProved=exported
                &&blockEntityHandleProviderProof(output,outputBinary,true,
                                                  targetBlock);
            const bool ltypeBound=outputProved
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u);
            const bool entityBound=ltypeBound
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                    adapter,0x103u,blockTargetHandles,true);
            if(!exported||!outputProved||!ltypeBound||!entityBound) {
                std::cerr<<"BLOCKS LINE XDATA output/readback failed: "
                         <<targetBlock<<' '<<sourceBinary<<' '<<outputBinary
                         <<" sourceLineBound="<<sourceLineBound
                         <<" exported="<<exported<<" proved="<<outputProved
                         <<" ltypeBound="<<ltypeBound
                         <<" entityBound="<<entityBound<<'\n';return false;
            }
            ++profiles;++readbacks;
            const auto blockPosition=std::find_if(data.blocks.begin(),data.blocks.end(),
                [&](const dx_ifaceBlock* value) {return matchesBlock(value);});
            auto* block=blockPosition==data.blocks.end()?nullptr:*blockPosition;
            if(block==nullptr)return false;
            const auto target=std::find_if(block->ent.begin(),block->ent.end(),
                [](const DRW_Entity* entity) {
                    const auto* line=dynamic_cast<const DRW_Line*>(entity);
                    return line!=nullptr&&line->handle==0xA900u;
                });
            if(target==block->ent.end())return false;
            DRW_Entity* retained=*target;
            const auto restoreIndex=std::distance(block->ent.begin(),target);
            if(restoreIndex<0)return false;
            const auto restoreOffset=static_cast<std::size_t>(restoreIndex);
            block->ent.erase(target);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                  &data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
                std::cerr<<"BLOCKS LINE missing-target refusal failed: "
                         <<targetBlock<<' '<<sourceBinary<<' '
                         <<outputBinary<<'\n';return false;
            }
            ++refusals;
            auto restorePosition=block->ent.begin();
            std::advance(restorePosition,
                         static_cast<std::ptrdiff_t>(restoreOffset));
            block->ent.insert(restorePosition,retained);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                   &data,false,true)
                ||!blockEntityHandleProviderProof(output,outputBinary,true,
                                                  targetBlock)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                    adapter,0x103u,blockTargetHandles,true)) {
                std::cerr<<"BLOCKS LINE missing-target retry failed: "
                         <<targetBlock<<' '<<sourceBinary<<' '
                         <<outputBinary<<'\n';return false;
            }
            ++retries;++readbacks;
        }
        {
            LateBlockXdataLineMutation adapter{std::string(targetBlock)};
            dx_data data;
            if(!write(input,sourceWithBlockEntityHandleXdata(false,targetBlock,
                                                              blockProfile.second),
                      false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||blockTargetLine(data,targetBlock)==nullptr) {
                std::cerr<<"BLOCKS LINE late-mutation source setup failed: "
                         <<targetBlock<<'\n';
                return false;
            }
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
                ||!adapter.mutated
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
                std::cerr<<"BLOCKS LINE late-mutation refusal failed: "
                         <<targetBlock<<'\n';return false;
            }
            ++refusals;adapter.armed=false;
            const auto blockPosition=std::find_if(data.blocks.begin(),data.blocks.end(),
                [&](const dx_ifaceBlock* value) {return matchesBlock(value);});
            if(blockPosition==data.blocks.end())return false;
            for(DRW_Entity* entity:(*blockPosition)->ent)
                if(entity!=nullptr&&entity->eType==DRW::LINE
                    &&entity->handle==0xA901u) {
                    entity->handle=0xA900u;break;
                }
            if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                                   &data,false,true)
                ||!blockEntityHandleProviderProof(output,false,true,targetBlock)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                    adapter,0x103u,blockTargetHandles,true)) {
                std::cerr<<"BLOCKS LINE late-mutation retry failed: "
                         <<targetBlock<<'\n';return false;
            }
            ++retries;++readbacks;
        }
    }
    return true;
}
}
}

namespace {
namespace mlineLtypeAppIdXdataControls {
bool runMlineFiveAndManyEntityHandleProfiles(
        const std::filesystem::path& input,
        const std::filesystem::path& output,
        std::size_t& profiles, std::size_t& readbacks,
        std::size_t& refusals, std::size_t& retries) {
    const std::vector<std::uint32_t> fiveSourceHandles{
        static_cast<std::uint32_t>(std::stoul(referencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(secondReferencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(thirdReferencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(fourthReferencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(fifthReferencedLineHandle,nullptr,16))};
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(
                       sourceBinary,true,true,true,true,true),sourceBinary,"AC1027")
            ||!entityHandleProviderProof(input,sourceBinary,false,true,true,true,true,true)) {
            std::cerr<<"five-handle source proof failed: "<<sourceBinary<<'\n';
            return false;
        }
        if(!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"five-handle source import failed: "<<sourceBinary<<'\n';
            return false;
        }
        const auto sourceLine=std::find_if(data.lineTypes.begin(),
            data.lineTypes.end(),[](const auto& value) {
                return value.handle==0x103u;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=7u
            ||!data.mBlock||std::count_if(data.mBlock->ent.begin(),
                data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                    return entity&&entity->eType==DRW::LINE;
                })!=5) {
            std::cerr<<"five-handle typed source check failed: "<<sourceBinary<<'\n';
            return false;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!entityHandleProviderProof(output,outputBinary,true,true,true,true,true,true)) {
            std::cerr<<"five-handle positive export/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,fiveSourceHandles)) {
            std::cerr<<"five-handle source binding failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        const auto target=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[&](const DRW_Entity* entity) {
                return entity&&entity->handle==fiveSourceHandles.back();
            });
        if(target==data.mBlock->ent.end()) {
            std::cerr<<"fifth source line not found for refusal probe\n";return false;
        }
        DRW_Entity* retained=*target;
        const auto restoreIndex=std::distance(data.mBlock->ent.begin(),target);
        if(restoreIndex<0)return false;
        const auto restoreOffset=static_cast<std::size_t>(restoreIndex);
        data.mBlock->ent.erase(target);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                              &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"five-handle missing-target refusal failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++refusals;
        auto restorePosition=data.mBlock->ent.begin();
        std::advance(restorePosition,static_cast<std::ptrdiff_t>(restoreOffset));
        data.mBlock->ent.insert(restorePosition,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!entityHandleProviderProof(output,outputBinary,true,true,true,true,true,true)) {
            std::cerr<<"five-handle same-adapter retry failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,fiveSourceHandles)) {
            std::cerr<<"five-handle binding lost after retry: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        adapter.sourceHandle=fiveSourceHandles.back();
        if(!write(input,sourceWithEntityHandleXdata(false,true,true,true,true,true),
                  false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"five-handle late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"five-handle late-mutation refusal failed\n";return false;
        }
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity&&entity->handle==0xA901u) {
                entity->handle=fiveSourceHandles.back();break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true,true,true,true,true,true)) {
            std::cerr<<"five-handle late-mutation retry failed\n";return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,fiveSourceHandles)) {
            std::cerr<<"five-handle binding lost after late retry\n";return false;
        }
        ++retries;++readbacks;
    }
    const std::vector<std::string> allReferenceHandles{
        "A900","A902","A903","A904","A905","A906","A907","A908",
        "A909","A90A","A90B","A90C","A90D","A90E","A90F","A910",
        "A911","A912","A913","A914","A915","A916","A917","A918",
        "A919","A91A","A91B","A91C","A91D","A91E","A91F","A920"};
    for(std::size_t referenceCount=6u;
        referenceCount<=allReferenceHandles.size();++referenceCount) {
        const auto end=allReferenceHandles.begin()
            +static_cast<std::ptrdiff_t>(referenceCount);
        const std::vector<std::string> sourceHandles(allReferenceHandles.begin(),end);
        std::vector<std::uint32_t> sourceHandleIds;
        sourceHandleIds.reserve(sourceHandles.size());
        for(const auto& handle:sourceHandles)
            sourceHandleIds.push_back(static_cast<std::uint32_t>(
                std::stoul(handle,nullptr,16)));
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,sourceWithManyEntityHandleXdata(
                           sourceBinary,sourceHandles),sourceBinary,"AC1027")
                ||!manyEntityHandleProviderProof(input,sourceBinary,false,
                                                   sourceHandles,"1F0")) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": source proof failed: "
                         <<sourceBinary<<'\n';return false;
            }
            if(!adapter.fileImport(input.string(),&data,false)||!data.mBlock) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": source import failed: "
                         <<sourceBinary<<'\n';return false;
            }
            const auto sourceLine=std::find_if(data.lineTypes.begin(),
                data.lineTypes.end(),[](const auto& value) {
                    return value.handle==0x103u;
                });
            if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=sourceHandles.size()+2u
                ||std::count_if(data.mBlock->ent.begin(),data.mBlock->ent.end(),
                    [](const DRW_Entity* entity) {
                        return entity&&entity->eType==DRW::LINE;
                    })!=static_cast<std::ptrdiff_t>(sourceHandles.size())) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": typed source check failed: "
                         <<sourceBinary<<'\n';return false;
            }
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                   &data,false,true)
                ||!manyEntityHandleProviderProof(output,outputBinary,true,
                                                  sourceHandles)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                    adapter,0x103u,sourceHandleIds)) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": output/source binding failed: "
                         <<sourceBinary<<' '<<outputBinary<<'\n';return false;
            }
            ++profiles;++readbacks;
            const auto target=std::find_if(data.mBlock->ent.begin(),
                data.mBlock->ent.end(),[&](const DRW_Entity* entity) {
                    return entity&&entity->handle==sourceHandleIds.back();
                });
            if(target==data.mBlock->ent.end())return false;
            DRW_Entity* retained=*target;
            const auto restoreIndex=std::distance(data.mBlock->ent.begin(),target);
            if(restoreIndex<0)return false;
            const auto restoreOffset=static_cast<std::size_t>(restoreIndex);
            data.mBlock->ent.erase(target);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                  &data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": missing-target refusal failed: "
                         <<sourceBinary<<' '<<outputBinary<<'\n';return false;
            }
            ++refusals;
            auto restorePosition=data.mBlock->ent.begin();
            std::advance(restorePosition,static_cast<std::ptrdiff_t>(restoreOffset));
            data.mBlock->ent.insert(restorePosition,retained);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                   &data,false,true)
                ||!manyEntityHandleProviderProof(output,outputBinary,true,
                                                  sourceHandles)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                    adapter,0x103u,sourceHandleIds)) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": same-adapter retry failed: "
                         <<sourceBinary<<' '<<outputBinary<<'\n';return false;
            }
            ++retries;++readbacks;
        }
        {
            LateXdataEntityMutation adapter;dx_data data;
            adapter.sourceHandle=sourceHandleIds.back();
            if(!write(input,sourceWithManyEntityHandleXdata(
                           false,sourceHandles),false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": late-mutation source setup failed\n";
                return false;
            }
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
                ||!adapter.mutated
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": late-mutation refusal failed\n";
                return false;
            }
            ++refusals;adapter.armed=false;
            for(DRW_Entity* entity:data.mBlock->ent)
                if(entity&&entity->handle==0xA901u) {
                    entity->handle=sourceHandleIds.back();break;
                }
            if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                                   &data,false,true)
                ||!manyEntityHandleProviderProof(output,false,true,
                                                  sourceHandles)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                    adapter,0x103u,sourceHandleIds)) {
                std::cerr<<"XDATA reference-count "<<referenceCount<<": late-mutation retry failed\n";
                return false;
            }
            ++retries;++readbacks;
        }
    }
    return true;
}

bool runMlineEntityHandleProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    const std::vector<std::uint32_t> threeSourceHandles{
        static_cast<std::uint32_t>(std::stoul(referencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(secondReferencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(thirdReferencedLineHandle,nullptr,16))};
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(
                       sourceBinary,true,true,true),sourceBinary,"AC1027")
            ||!entityHandleProviderProof(input,sourceBinary,false,true,true,true)) {
            std::cerr<<"three-handle source proof failed: "<<sourceBinary<<'\n';
            return false;
        }
        if(!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"three-handle source import failed: "<<sourceBinary<<'\n';
            return false;
        }
        const auto sourceLine=std::find_if(data.lineTypes.begin(),
            data.lineTypes.end(),[](const auto& value) {
                return value.handle==0x103u;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=5u
            ||!data.mBlock||std::count_if(data.mBlock->ent.begin(),
                data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                    return entity&&entity->eType==DRW::LINE;
                })!=3) {
            std::cerr<<"three-handle typed source check failed: "<<sourceBinary<<'\n';
            return false;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)) {
            std::cerr<<"three-handle file export failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!entityHandleProviderProof(output,outputBinary,true,true,true,true)) {
            std::cerr<<"three-handle positive export/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,threeSourceHandles)) {
            std::cerr<<"three-handle source binding failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        const auto target=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[&](const DRW_Entity* entity) {
                return entity&&entity->handle==threeSourceHandles.back();
            });
        if(target==data.mBlock->ent.end()) {
            std::cerr<<"third source line not found for refusal probe\n";return false;
        }
        DRW_Entity* retained=*target;
        const auto restoreIndex=std::distance(data.mBlock->ent.begin(),target);
        if(restoreIndex<0)return false;
        const auto restoreOffset=static_cast<std::size_t>(restoreIndex);
        data.mBlock->ent.erase(target);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                              &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            {std::cerr<<"three-handle missing-target refusal failed: "
                      <<sourceBinary<<' '<<outputBinary<<'\n';return false;}
        ++refusals;
        auto restorePosition=data.mBlock->ent.begin();
        std::advance(restorePosition,static_cast<std::ptrdiff_t>(restoreOffset));
        data.mBlock->ent.insert(restorePosition,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!entityHandleProviderProof(output,outputBinary,true,true,true,true)) {
            std::cerr<<"three-handle same-adapter retry failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,threeSourceHandles)) {
            std::cerr<<"three-handle binding lost after retry: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        adapter.sourceHandle=threeSourceHandles.back();
        if(!write(input,sourceWithEntityHandleXdata(false,true,true,true),
                  false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"three-handle late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            {std::cerr<<"three-handle late-mutation refusal failed\n";return false;}
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity&&entity->handle==0xA901u) {
                entity->handle=threeSourceHandles.back();break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true,true,true,true)) {
            std::cerr<<"three-handle late-mutation retry failed\n";return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,threeSourceHandles)) {
            std::cerr<<"three-handle binding lost after late retry\n";return false;
        }
        ++retries;++readbacks;
    }
    const std::vector<std::uint32_t> fourSourceHandles{
        static_cast<std::uint32_t>(std::stoul(referencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(secondReferencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(thirdReferencedLineHandle,nullptr,16)),
        static_cast<std::uint32_t>(std::stoul(fourthReferencedLineHandle,nullptr,16))};
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(
                       sourceBinary,true,true,true,true),sourceBinary,"AC1027")
            ||!entityHandleProviderProof(input,sourceBinary,false,true,true,true,true)) {
            std::cerr<<"four-handle source proof failed: "<<sourceBinary<<'\n';
            return false;
        }
        if(!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"four-handle source import failed: "<<sourceBinary<<'\n';
            return false;
        }
        const auto sourceLine=std::find_if(data.lineTypes.begin(),
            data.lineTypes.end(),[](const auto& value) {
                return value.handle==0x103u;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=6u
            ||!data.mBlock||std::count_if(data.mBlock->ent.begin(),
                data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                    return entity&&entity->eType==DRW::LINE;
                })!=4) {
            std::cerr<<"four-handle typed source check failed: "<<sourceBinary<<'\n';
            return false;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)) {
            std::cerr<<"four-handle file export failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!entityHandleProviderProof(output,outputBinary,true,true,true,true,true)) {
            std::cerr<<"four-handle positive export/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,fourSourceHandles)) {
            std::cerr<<"four-handle source binding failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        const auto target=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[&](const DRW_Entity* entity) {
                return entity&&entity->handle==fourSourceHandles.back();
            });
        if(target==data.mBlock->ent.end()) {
            std::cerr<<"fourth source line not found for refusal probe\n";return false;
        }
        DRW_Entity* retained=*target;
        const auto restoreIndex=std::distance(data.mBlock->ent.begin(),target);
        if(restoreIndex<0)return false;
        const auto restoreOffset=static_cast<std::size_t>(restoreIndex);
        data.mBlock->ent.erase(target);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                              &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"four-handle missing-target refusal failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++refusals;
        auto restorePosition=data.mBlock->ent.begin();
        std::advance(restorePosition,static_cast<std::ptrdiff_t>(restoreOffset));
        data.mBlock->ent.insert(restorePosition,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!entityHandleProviderProof(output,outputBinary,true,true,true,true,true)) {
            std::cerr<<"four-handle same-adapter retry failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,fourSourceHandles)) {
            std::cerr<<"four-handle binding lost after retry: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        adapter.sourceHandle=fourSourceHandles.back();
        if(!write(input,sourceWithEntityHandleXdata(false,true,true,true,true),
                  false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"four-handle late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"four-handle late-mutation refusal failed\n";return false;
        }
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity&&entity->handle==0xA901u) {
                entity->handle=fourSourceHandles.back();break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true,true,true,true,true)) {
            std::cerr<<"four-handle late-mutation retry failed\n";return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,fourSourceHandles)) {
            std::cerr<<"four-handle binding lost after late retry\n";return false;
        }
        ++retries;++readbacks;
    }
    if (!runMlineFiveAndManyEntityHandleProfiles(
            input, output, profiles, readbacks, refusals, retries))
        return false;
    return true;
}
}
}

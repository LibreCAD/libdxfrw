namespace {
namespace mlineLtypeAppIdXdataControls {
bool runMlineMixedSectionEntityHandleProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    const std::vector<std::uint32_t> mixedTargetHandles{0xA900u,0xA901u};
    const std::vector<bool> mixedSourceBlocks{false,true};
    const auto mixedInternalProof=[&](const dx_iface& adapter) {
        return DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                   adapter,0x103u)
            &&DxIfaceMaterialReferenceTestAccess::
                mlineLinetypeMixedEntityProofBound(
                    adapter,0x103u,mixedTargetHandles,mixedSourceBlocks);
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithMixedSectionEntityHandleXdata(sourceBinary),
                  sourceBinary,"AC1027")
            ||!mixedSectionEntityHandleProviderProof(
                input,sourceBinary,false)
            ||!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"mixed-section LINE XDATA source import/proof failed: "
                     <<sourceBinary<<'\n';return false;
        }
        const auto model=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==0xA900u;
            });
        auto* blockTarget=blockTargetLine(data,"AuthorityBlock");
        if(model==data.mBlock->ent.end()||(*model)->parentHandle!=0x201u
            ||blockTarget==nullptr||blockTarget->handle!=0xA901u
            ||blockTarget->parentHandle!=0x203u
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA900u,0x201u,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA901u,0x203u,true)) {
            std::cerr<<"mixed-section LINE XDATA source identity failed: "
                     <<sourceBinary<<'\n';return false;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!mixedSectionEntityHandleProviderProof(
                output,outputBinary,true)
            ||!mixedInternalProof(adapter)) {
            std::cerr<<"mixed-section LINE XDATA output/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        const auto missingTargetRefusalRetry=[&](
                auto& entities,std::uint32_t handle,
                const char* role) {
            const auto target=std::find_if(entities.begin(),entities.end(),
                [&](const DRW_Entity* entity) {
                    return entity!=nullptr&&entity->handle==handle;
                });
            if(target==entities.end())return false;
            DRW_Entity* retained=*target;
            const auto offset=static_cast<std::size_t>(
                std::distance(entities.begin(),target));
            entities.erase(target);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                  &data,false,true)
                ||!dictionaryVarTransactionControls::
                    keptWithoutTemporary(output)) {
                std::cerr<<"mixed-section "<<role
                         <<" missing-target refusal failed: "
                         <<sourceBinary<<' '<<outputBinary<<'\n';
                return false;
            }
            ++refusals;
            auto restore=entities.begin();
            std::advance(restore,static_cast<std::ptrdiff_t>(offset));
            entities.insert(restore,retained);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                   &data,false,true)
                ||!mixedSectionEntityHandleProviderProof(
                    output,outputBinary,true)
                ||!mixedInternalProof(adapter)) {
                std::cerr<<"mixed-section "<<role
                         <<" same-adapter retry failed: "
                         <<sourceBinary<<' '<<outputBinary<<'\n';
                return false;
            }
            ++retries;++readbacks;
            return true;
        };
        const auto namedBlock=std::find_if(data.blocks.begin(),
            data.blocks.end(),[](const dx_ifaceBlock* block) {
                std::string key;
                return block!=nullptr
                    &&dx_symbol_output::nameKey(block->name,key)
                    &&key=="authorityblock";
            });
        if(namedBlock==data.blocks.end()
            ||!missingTargetRefusalRetry(data.mBlock->ent,0xA900u,
                                         "model-space")
            ||!missingTargetRefusalRetry((*namedBlock)->ent,0xA901u,
                                         "named-block"))return false;
    }
    {
        LateBlockXdataLineMutation adapter{
            "AuthorityBlock",0xA901u,0xA902u};
        dx_data data;
        if(!write(input,sourceWithMixedSectionEntityHandleXdata(false),false,
                  "AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA900u,0x201u,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA901u,0x203u,true)) {
            std::cerr<<"mixed-section late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"mixed-section late-mutation refusal failed\n";
            return false;
        }
        ++refusals;adapter.armed=false;
        const auto namedBlock=std::find_if(data.blocks.begin(),
            data.blocks.end(),[](const dx_ifaceBlock* block) {
                std::string key;
                return block!=nullptr
                    &&dx_symbol_output::nameKey(block->name,key)
                    &&key=="authorityblock";
            });
        if(namedBlock==data.blocks.end())return false;
        for(DRW_Entity* entity:(*namedBlock)->ent)
            if(entity!=nullptr&&entity->handle==0xA902u) {
                entity->handle=0xA901u;break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!mixedSectionEntityHandleProviderProof(output,false,true)
            ||!mixedInternalProof(adapter)) {
            std::cerr<<"mixed-section late-mutation retry failed\n";
            return false;
        }
        ++retries;++readbacks;
    }
    return true;
}

bool runMlineMixedSectionTypedTargetProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    const std::vector<std::uint32_t> mixedTargetHandles{0xA900u,0xA901u};
    const std::vector<bool> mixedSourceBlocks{false,true};
    const auto runMixedTargetProfile=[&](
            bool traceModelTarget,bool faceBlockTarget,bool solidBlockTarget,
            const char* profileName,const std::vector<DRW::ETYPE>& targetTypes,
            bool threeDLineModelTarget,bool meshBlockTarget,
            bool meshModelTarget,bool threeDLineBlockTarget) {
        const auto modelType=meshModelTarget?DRW::MESH
            :threeDLineModelTarget?DRW::THREEDLINE
            :traceModelTarget?DRW::DXF_TRACE:DRW::LINE;
        const auto blockType=faceBlockTarget?DRW::E3DFACE
            :solidBlockTarget?DRW::SOLID
            :meshBlockTarget?DRW::MESH
            :threeDLineBlockTarget?DRW::THREEDLINE:DRW::LINE;
        const auto typedProof=[&](const dx_iface& adapter) {
            return DxIfaceMaterialReferenceTestAccess::
                mlineLinetypeProofBound(adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeTypedEntityProofBound(
                        adapter,0x103u,mixedTargetHandles,targetTypes,
                        {0x201u,0x203u},mixedSourceBlocks,{0u,0u});
        };
        for(bool sourceBinary:{false,true})
            for(bool outputBinary:{false,true}) {
                dx_iface adapter;dx_data data;
                if(!write(input,sourceWithMixedSectionEntityHandleXdata(
                               sourceBinary,traceModelTarget,faceBlockTarget,
                               solidBlockTarget,threeDLineModelTarget,
                               meshBlockTarget,meshModelTarget,
                               threeDLineBlockTarget),
                          sourceBinary,"AC1027")
                    ||!mixedSectionEntityHandleProviderProof(
                        input,sourceBinary,false,traceModelTarget,
                        faceBlockTarget,solidBlockTarget,
                        threeDLineModelTarget,meshBlockTarget,
                        meshModelTarget,threeDLineBlockTarget)
                    ||!adapter.fileImport(input.string(),&data,false)
                    ||data.mBlock==nullptr) {
                    std::cerr<<"mixed "<<profileName
                             <<" XDATA source proof failed: "
                             <<sourceBinary<<'\n';return false;
                }
                const auto model=std::find_if(data.mBlock->ent.begin(),
                    data.mBlock->ent.end(),[&](const DRW_Entity* entity) {
                        return entity!=nullptr&&entity->eType==modelType
                            &&entity->handle==0xA900u;
                    });
                if(model==data.mBlock->ent.end()
                    ||(*model)->parentHandle!=0x201u
                    ||!DxIfaceMaterialReferenceTestAccess::
                        mlineXdataEntitySourceBound(
                            adapter,data,0xA900u,0x201u,false,modelType)) {
                    std::cerr<<"mixed "<<profileName
                             <<" model target binding failed: "
                             <<sourceBinary<<'\n';return false;
                }
                if(meshModelTarget) {
                    const auto* mesh=dynamic_cast<const DRW_Mesh*>(*model);
                    if(mesh==nullptr||typeid(*mesh)!=typeid(DRW_Mesh)
                        ||mesh->version!=2u||!mesh->blendCrease
                        ||mesh->subdivisionLevel!=2||mesh->vertices.size()!=3u
                        ||mesh->faces
                            !=std::vector<std::vector<std::int32_t>>{{0,1,2}}
                        ||!mesh->edges.empty()||!mesh->creases.empty()
                        ||!mesh->propertyOverrides.empty())return false;
                    const std::array<DRW_Coord,3> expected{{
                        DRW_Coord(1.0,2.0,3.0),DRW_Coord(4.0,2.0,6.0),
                        DRW_Coord(4.0,5.0,9.0)}};
                    for(std::size_t i=0u;i<expected.size();++i) {
                        const auto& vertex=mesh->vertices[i];
                        if(vertex.x!=expected[i].x||vertex.y!=expected[i].y
                            ||vertex.z!=expected[i].z)return false;
                    }
                } else if(threeDLineModelTarget) {
                    const auto* line=dynamic_cast<const DRW_3DLine*>(*model);
                    if(line==nullptr||typeid(*line)!=typeid(DRW_3DLine)
                        ||line->basePoint.x!=1.5||line->basePoint.y!=-2.0
                        ||line->basePoint.z!=3.25||line->secPoint.x!=4.5
                        ||line->secPoint.y!=5.5||line->secPoint.z!=-6.5
                        ||line->thickness!=0.75||line->extPoint.x!=0.0
                        ||line->extPoint.y!=1.0||line->extPoint.z!=0.0)
                        return false;
                } else if(traceModelTarget) {
                    const auto* trace=dynamic_cast<const DRW_Trace*>(*model);
                    if(trace==nullptr||typeid(*trace)!=typeid(DRW_Trace)
                        ||trace->basePoint.x!=1.0||trace->basePoint.y!=2.0
                        ||trace->basePoint.z!=3.0||trace->secPoint.x!=4.0
                        ||trace->secPoint.y!=2.0||trace->secPoint.z!=3.0
                        ||trace->thirdPoint.x!=4.0||trace->thirdPoint.y!=5.0
                        ||trace->thirdPoint.z!=3.0||trace->fourPoint.x!=1.0
                        ||trace->fourPoint.y!=5.0||trace->fourPoint.z!=3.0)
                        return false;
                } else {
                    const auto* line=dynamic_cast<const DRW_Line*>(*model);
                    if(line==nullptr||line->basePoint.x!=1.25
                        ||line->basePoint.y!=0.0||line->secPoint.x!=1.25
                        ||line->secPoint.y!=1.0||line->secPoint.z!=1.0)
                        return false;
                }

                const auto namedBlock=std::find_if(data.blocks.begin(),
                    data.blocks.end(),[](const dx_ifaceBlock* block) {
                        std::string key;
                        return block!=nullptr
                            &&dx_symbol_output::nameKey(block->name,key)
                            &&key=="authorityblock";
                    });
                if(namedBlock==data.blocks.end())return false;
                const auto blockTarget=std::find_if((*namedBlock)->ent.begin(),
                    (*namedBlock)->ent.end(),[&](const DRW_Entity* entity) {
                        return entity!=nullptr&&entity->eType==blockType
                            &&entity->handle==0xA901u;
                    });
                if(blockTarget==(*namedBlock)->ent.end()
                    ||(*blockTarget)->parentHandle!=0x203u
                    ||!DxIfaceMaterialReferenceTestAccess::
                        mlineXdataEntitySourceBound(
                            adapter,data,0xA901u,0x203u,true,blockType))
                    return false;
                if(meshBlockTarget) {
                    const auto* mesh=dynamic_cast<const DRW_Mesh*>(*blockTarget);
                    if(mesh==nullptr||typeid(*mesh)!=typeid(DRW_Mesh)
                        ||mesh->version!=2u||!mesh->blendCrease
                        ||mesh->subdivisionLevel!=2||mesh->vertices.size()!=3u
                        ||mesh->faces
                            !=std::vector<std::vector<std::int32_t>>{{0,1,2}}
                        ||!mesh->edges.empty()||!mesh->creases.empty()
                        ||!mesh->propertyOverrides.empty())return false;
                    const std::array<DRW_Coord,3> expected{{
                        DRW_Coord(100.5,2.0,0.0),DRW_Coord(101.5,2.0,0.0),
                        DRW_Coord(101.5,3.0,0.0)}};
                    for(std::size_t i=0u;i<expected.size();++i) {
                        const auto& vertex=mesh->vertices[i];
                        if(vertex.x!=expected[i].x||vertex.y!=expected[i].y
                            ||vertex.z!=expected[i].z)return false;
                    }
                } else if(threeDLineBlockTarget) {
                    const auto* line=dynamic_cast<const DRW_3DLine*>(*blockTarget);
                    if(line==nullptr||typeid(*line)!=typeid(DRW_3DLine)
                        ||line->basePoint.x!=1.5||line->basePoint.y!=-2.0
                        ||line->basePoint.z!=3.25||line->secPoint.x!=4.5
                        ||line->secPoint.y!=5.5||line->secPoint.z!=-6.5
                        ||line->thickness!=0.75||line->extPoint.x!=0.0
                        ||line->extPoint.y!=1.0||line->extPoint.z!=0.0)
                        return false;
                } else if(faceBlockTarget) {
                    const auto* face=dynamic_cast<const DRW_3Dface*>(*blockTarget);
                    if(face==nullptr||typeid(*face)!=typeid(DRW_3Dface)
                        ||face->basePoint.x!=100.5||face->basePoint.y!=2.0
                        ||face->basePoint.z!=0.0||face->secPoint.x!=101.5
                        ||face->secPoint.y!=2.0||face->secPoint.z!=0.0
                        ||face->thirdPoint.x!=101.5||face->thirdPoint.y!=3.0
                        ||face->thirdPoint.z!=0.0||face->fourPoint.x!=100.5
                        ||face->fourPoint.y!=3.0||face->fourPoint.z!=0.0
                        ||face->invisibleflag!=15)return false;
                } else if(solidBlockTarget) {
                    const auto* solid=dynamic_cast<const DRW_Solid*>(*blockTarget);
                    if(solid==nullptr||typeid(*solid)!=typeid(DRW_Solid)
                        ||solid->basePoint.x!=100.5
                        ||solid->basePoint.y!=2.0||solid->basePoint.z!=0.0
                        ||solid->secPoint.x!=101.5||solid->secPoint.y!=2.0
                        ||solid->secPoint.z!=0.0||solid->thirdPoint.x!=101.5
                        ||solid->thirdPoint.y!=3.0||solid->thirdPoint.z!=0.0
                        ||solid->fourPoint.x!=100.5||solid->fourPoint.y!=3.0
                        ||solid->fourPoint.z!=0.0)return false;
                } else {
                    const auto* line=dynamic_cast<const DRW_Line*>(*blockTarget);
                    if(line==nullptr||line->basePoint.x!=100.5
                        ||line->basePoint.y!=2.0||line->secPoint.x!=101.5
                        ||line->secPoint.y!=3.0)return false;
                }

                if(!adapter.fileExport(output.string(),DRW::AC1027,
                                       outputBinary,&data,false,true)
                    ||!mixedSectionEntityHandleProviderProof(
                        output,outputBinary,true,traceModelTarget,
                        faceBlockTarget,solidBlockTarget,
                        threeDLineModelTarget,meshBlockTarget,
                        meshModelTarget,threeDLineBlockTarget)
                    ||!typedProof(adapter)) {
                    std::cerr<<"mixed "<<profileName
                             <<" XDATA output proof failed: "
                             <<sourceBinary<<' '<<outputBinary<<'\n';
                    return false;
                }
                ++profiles;++readbacks;
                const auto missingTargetRefusalRetry=[&](
                        auto& entities,std::uint32_t handle,
                        const char* role) {
                    const auto target=std::find_if(entities.begin(),
                        entities.end(),[&](const DRW_Entity* entity) {
                            return entity!=nullptr&&entity->handle==handle;
                        });
                    if(target==entities.end())return false;
                    DRW_Entity* retained=*target;
                    const auto offset=static_cast<std::size_t>(
                        std::distance(entities.begin(),target));
                    entities.erase(target);sentinel(output);
                    if(adapter.fileExport(output.string(),DRW::AC1027,
                                          outputBinary,&data,false,true)
                        ||!dictionaryVarTransactionControls::
                            keptWithoutTemporary(output)) {
                        std::cerr<<"mixed "<<profileName<<' '<<role
                                 <<" missing-target refusal failed: "
                                 <<sourceBinary<<' '<<outputBinary<<'\n';
                        return false;
                    }
                    ++refusals;
                    auto restore=entities.begin();
                    std::advance(restore,
                        static_cast<std::ptrdiff_t>(offset));
                    entities.insert(restore,retained);
                    if(!adapter.fileExport(output.string(),DRW::AC1027,
                                           outputBinary,&data,false,true)
                        ||!mixedSectionEntityHandleProviderProof(
                            output,outputBinary,true,traceModelTarget,
                            faceBlockTarget,solidBlockTarget,
                            threeDLineModelTarget,meshBlockTarget,
                            meshModelTarget,threeDLineBlockTarget)
                        ||!typedProof(adapter)) {
                        std::cerr<<"mixed "<<profileName<<' '<<role
                                 <<" same-adapter retry failed: "
                                 <<sourceBinary<<' '<<outputBinary<<'\n';
                        return false;
                    }
                    ++retries;++readbacks;
                    return true;
                };
                if(!missingTargetRefusalRetry(data.mBlock->ent,0xA900u,
                                              "ENTITIES target")
                    ||!missingTargetRefusalRetry((*namedBlock)->ent,
                                                 0xA901u,"BLOCKS target"))
                    return false;
            }
        {
            LateBlockXdataLineMutation adapter{
                "AuthorityBlock",0xA901u,0xA902u,blockType};
            dx_data data;
            if(!write(input,sourceWithMixedSectionEntityHandleXdata(
                           false,traceModelTarget,faceBlockTarget,
                           solidBlockTarget,threeDLineModelTarget,
                           meshBlockTarget,meshModelTarget,
                           threeDLineBlockTarget),
                      false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineXdataEntitySourceBound(
                        adapter,data,0xA900u,0x201u,false,modelType)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineXdataEntitySourceBound(
                        adapter,data,0xA901u,0x203u,true,blockType)) {
                std::cerr<<"mixed "<<profileName
                         <<" late-mutation source setup failed\n";
                return false;
            }
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,
                                  false,true)
                ||!adapter.mutated
                ||!dictionaryVarTransactionControls::
                    keptWithoutTemporary(output)) {
                std::cerr<<"mixed "<<profileName
                         <<" late-mutation refusal failed\n";
                return false;
            }
            ++refusals;adapter.armed=false;
            const auto namedBlock=std::find_if(data.blocks.begin(),
                data.blocks.end(),[](const dx_ifaceBlock* block) {
                    std::string key;
                    return block!=nullptr
                        &&dx_symbol_output::nameKey(block->name,key)
                        &&key=="authorityblock";
                });
            if(namedBlock==data.blocks.end())return false;
            for(DRW_Entity* entity:(*namedBlock)->ent)
                if(entity!=nullptr&&entity->eType==blockType
                    &&entity->handle==0xA902u) {
                    entity->handle=0xA901u;break;
                }
            if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                                   &data,false,true)
                ||!mixedSectionEntityHandleProviderProof(
                    output,false,true,traceModelTarget,faceBlockTarget,
                    solidBlockTarget,threeDLineModelTarget,meshBlockTarget,
                    meshModelTarget,threeDLineBlockTarget)
                ||!typedProof(adapter)) {
                std::cerr<<"mixed "<<profileName
                         <<" late-mutation retry failed\n";
                return false;
            }
            ++retries;++readbacks;
        }
        return true;
    };
    if(!runMixedTargetProfile(true,false,false,"TRACE/LINE",
            {DRW::DXF_TRACE,DRW::LINE},false,false,false,false)
        ||!runMixedTargetProfile(false,true,false,"LINE/3DFACE",
            {DRW::LINE,DRW::E3DFACE},false,false,false,false)
        ||!runMixedTargetProfile(true,false,true,"TRACE/SOLID",
            {DRW::DXF_TRACE,DRW::SOLID},false,false,false,false)
        ||!runMixedTargetProfile(false,false,false,"3DLINE/MESH",
            {DRW::THREEDLINE,DRW::MESH},true,true,false,false)
        ||!runMixedTargetProfile(false,false,false,"MESH/3DLINE",
            {DRW::MESH,DRW::THREEDLINE},false,false,true,true)
        ||!runMixedTargetProfile(false,false,false,"MESH/MESH",
            {DRW::MESH,DRW::MESH},false,true,true,false))return false;
    return true;
}

bool runMlineMixedSectionCircleProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    const std::vector<std::uint32_t> circleTargetHandles{0xA900u};
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithCircleEntityHandleXdata(sourceBinary),
                  sourceBinary,"AC1027")
            ||!singleGeometryEntityProviderProof(input,sourceBinary,false)
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mBlock==nullptr) {
            std::cerr<<"CIRCLE XDATA source setup failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        const auto sourceCircle=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->eType==DRW::CIRCLE
                    &&entity->handle==0xA900u;
            });
        const auto* typedSource=sourceCircle==data.mBlock->ent.end()?nullptr
            :dynamic_cast<const DRW_Circle*>(*sourceCircle);
        if(typedSource==nullptr||typedSource->parentHandle!=0x201u
            ||typedSource->basePoint.x!=50.0
            ||typedSource->basePoint.y!=60.0
            ||typedSource->basePoint.z!=7.0
            ||typedSource->radious!=5.0
            ||!DxIfaceMaterialReferenceTestAccess::
                mlineXdataEntitySourceBound(adapter,data,0xA900u,0x201u,
                                             false,DRW::CIRCLE)) {
            std::cerr<<"CIRCLE XDATA typed source identity failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!singleGeometryEntityProviderProof(output,outputBinary,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,circleTargetHandles,false,DRW::CIRCLE)) {
            std::cerr<<"CIRCLE XDATA output/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        DRW_Entity* retained=*sourceCircle;
        const auto restoreOffset=static_cast<std::size_t>(
            std::distance(data.mBlock->ent.begin(),sourceCircle));
        data.mBlock->ent.erase(sourceCircle);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                              &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"CIRCLE XDATA missing-target refusal failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++refusals;
        auto restore=data.mBlock->ent.begin();
        std::advance(restore,static_cast<std::ptrdiff_t>(restoreOffset));
        data.mBlock->ent.insert(restore,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!singleGeometryEntityProviderProof(output,outputBinary,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,circleTargetHandles,false,DRW::CIRCLE)) {
            std::cerr<<"CIRCLE XDATA same-adapter retry failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        adapter.sourceHandle=0xA900u;
        if(!write(input,sourceWithCircleEntityHandleXdata(false),false,
                  "AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||!singleGeometryEntityProviderProof(input,false,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA900u,0x201u,false,DRW::CIRCLE)) {
            std::cerr<<"CIRCLE XDATA late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"CIRCLE XDATA late-mutation refusal failed\n";
            return false;
        }
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity!=nullptr&&entity->handle==0xA901u) {
                entity->handle=0xA900u;break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!singleGeometryEntityProviderProof(output,false,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,circleTargetHandles,false,DRW::CIRCLE)) {
            std::cerr<<"CIRCLE XDATA late-mutation retry failed\n";return false;
        }
        ++retries;++readbacks;
    }
    return true;
}

bool runMlineMixedSectionArcProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    const std::vector<std::uint32_t> arcTargetHandles{0xA900u};
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithArcEntityHandleXdata(sourceBinary),
                  sourceBinary,"AC1027")
            ||!singleGeometryEntityProviderProof(input,sourceBinary,false,
                "*Model_Space",DRW::ARC)
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mBlock==nullptr) {
            std::cerr<<"ARC XDATA source setup failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        const auto sourceArc=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->eType==DRW::ARC
                    &&entity->handle==0xA900u;
            });
        const auto* typedSource=sourceArc==data.mBlock->ent.end()?nullptr
            :dynamic_cast<const DRW_Arc*>(*sourceArc);
        const double pi=std::acos(-1.0);
        const bool sourceBound=DxIfaceMaterialReferenceTestAccess::
            mlineXdataEntitySourceBound(adapter,data,0xA900u,0x201u,
                                         false,DRW::ARC);
        if(typedSource==nullptr||typeid(*typedSource)!=typeid(DRW_Arc)
            ||typedSource->parentHandle!=0x201u
            ||typedSource->basePoint.x!=50.0||typedSource->basePoint.y!=60.0
            ||typedSource->basePoint.z!=7.0||typedSource->radious!=5.0
            ||std::abs(typedSource->staangle-pi/12.0)>1.0e-12
            ||std::abs(typedSource->endangle-5.0*pi/12.0)>1.0e-12
            ||!sourceBound) {
            std::cerr<<"ARC XDATA typed source identity failed: "
                     <<sourceBinary<<' '<<outputBinary<<" arc="
                     <<(typedSource!=nullptr)<<" type="
                     <<(typedSource!=nullptr
                        ?static_cast<int>(typedSource->eType):-1)
                     <<" owner="<<(typedSource?typedSource->parentHandle:0u)
                     <<" center="<<(typedSource?typedSource->basePoint.x:0.0)
                     <<','<<(typedSource?typedSource->basePoint.y:0.0)
                     <<','<<(typedSource?typedSource->basePoint.z:0.0)
                     <<" radius="<<(typedSource?typedSource->radious:0.0)
                     <<" angles="<<(typedSource?typedSource->staangle:0.0)
                     <<','<<(typedSource?typedSource->endangle:0.0)
                     <<" bound="<<sourceBound<<'\n';return false;
        }
        const bool exported=adapter.fileExport(output.string(),DRW::AC1027,
            outputBinary,&data,false,true);
        const bool providerProof=exported
            &&singleGeometryEntityProviderProof(output,outputBinary,true,
                "*Model_Space",DRW::ARC);
        const bool ltypeProof=providerProof
            &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u);
        const bool targetProof=ltypeProof
            &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,arcTargetHandles,false,DRW::ARC);
        if(!exported||!providerProof||!ltypeProof||!targetProof) {
            std::cerr<<"ARC XDATA output/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<" exported="<<exported
                     <<" provider="<<providerProof<<" ltype="<<ltypeProof
                     <<" target="<<targetProof<<'\n';return false;
        }
        ++profiles;++readbacks;
        DRW_Entity* retained=*sourceArc;
        const auto restoreOffset=static_cast<std::size_t>(
            std::distance(data.mBlock->ent.begin(),sourceArc));
        data.mBlock->ent.erase(sourceArc);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                              &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"ARC XDATA missing-target refusal failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++refusals;
        auto restore=data.mBlock->ent.begin();
        std::advance(restore,static_cast<std::ptrdiff_t>(restoreOffset));
        data.mBlock->ent.insert(restore,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                               &data,false,true)
            ||!singleGeometryEntityProviderProof(output,outputBinary,true,
                "*Model_Space",DRW::ARC)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,arcTargetHandles,false,DRW::ARC)) {
            std::cerr<<"ARC XDATA same-adapter retry failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        adapter.sourceHandle=0xA900u;
        if(!write(input,sourceWithArcEntityHandleXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||!singleGeometryEntityProviderProof(input,false,false,
                "*Model_Space",DRW::ARC)
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA900u,0x201u,false,DRW::ARC)) {
            std::cerr<<"ARC XDATA late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"ARC XDATA late-mutation refusal failed\n";return false;
        }
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity!=nullptr&&entity->handle==0xA901u) {
                entity->handle=0xA900u;break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!singleGeometryEntityProviderProof(output,false,true,
                "*Model_Space",DRW::ARC)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeEntityProofBound(
                adapter,0x103u,arcTargetHandles,false,DRW::ARC)) {
            std::cerr<<"ARC XDATA late-mutation retry failed\n";return false;
        }
        ++retries;++readbacks;
    }
    return true;
}

bool runMlineMixedSectionBlockGeometryProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithBlockCircleEntityHandleXdata(sourceBinary),
                  sourceBinary,"AC1027")
            ||!singleGeometryEntityProviderProof(input,sourceBinary,false,
                                                 "AuthorityBlock")
            ||!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"BLOCKS CIRCLE XDATA source setup failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        const auto namedBlock=std::find_if(data.blocks.begin(),data.blocks.end(),
            [](const dx_ifaceBlock* block) {
                std::string key;
                return block!=nullptr
                    &&dx_symbol_output::nameKey(block->name,key)
                    &&key=="authorityblock";
            });
        auto* block=namedBlock==data.blocks.end()?nullptr:*namedBlock;
        if(block==nullptr)return false;
        const auto sourceCircle=std::find_if(block->ent.begin(),block->ent.end(),
            [](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->eType==DRW::CIRCLE
                    &&entity->handle==0xA900u;
            });
        const auto* typedSource=sourceCircle==block->ent.end()?nullptr
            :dynamic_cast<const DRW_Circle*>(*sourceCircle);
        if(typedSource==nullptr||typedSource->parentHandle!=0x203u
            ||typedSource->basePoint.x!=50.0
            ||typedSource->basePoint.y!=60.0
            ||typedSource->basePoint.z!=7.0
            ||typedSource->radious!=5.0
            ||!DxIfaceMaterialReferenceTestAccess::
                mlineXdataEntitySourceBound(adapter,data,0xA900u,0x203u,
                                             true,DRW::CIRCLE)) {
            std::cerr<<"BLOCKS CIRCLE XDATA typed source identity failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        const std::vector<std::uint32_t> targetHandles{0xA900u};
        const auto outputProof=[&]() {
            return adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                      &data,false,true)
                &&singleGeometryEntityProviderProof(output,outputBinary,true,
                                                   "AuthorityBlock")
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeEntityProofBound(
                        adapter,0x103u,targetHandles,true,DRW::CIRCLE);
        };
        if(!outputProof()) {
            std::cerr<<"BLOCKS CIRCLE XDATA output/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        DRW_Entity* retained=*sourceCircle;
        const auto restoreOffset=static_cast<std::size_t>(
            std::distance(block->ent.begin(),sourceCircle));
        block->ent.erase(sourceCircle);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                              &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"BLOCKS CIRCLE XDATA missing-target refusal failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++refusals;
        auto restore=block->ent.begin();
        std::advance(restore,static_cast<std::ptrdiff_t>(restoreOffset));
        block->ent.insert(restore,retained);
        if(!outputProof()) {
            std::cerr<<"BLOCKS CIRCLE XDATA same-adapter retry failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++retries;++readbacks;
    }
    {
        LateBlockXdataLineMutation adapter{
            "AuthorityBlock",0xA900u,0xA901u,DRW::CIRCLE};
        dx_data data;
        if(!write(input,sourceWithBlockCircleEntityHandleXdata(false),false,
                  "AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||!singleGeometryEntityProviderProof(input,false,false,
                                                 "AuthorityBlock")
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA900u,0x203u,true,DRW::CIRCLE)) {
            std::cerr<<"BLOCKS CIRCLE XDATA late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"BLOCKS CIRCLE XDATA late-mutation refusal failed\n";
            return false;
        }
        ++refusals;adapter.armed=false;
        const auto namedBlock=std::find_if(data.blocks.begin(),data.blocks.end(),
            [](const dx_ifaceBlock* block) {
                std::string key;
                return block!=nullptr
                    &&dx_symbol_output::nameKey(block->name,key)
                    &&key=="authorityblock";
            });
        if(namedBlock==data.blocks.end())return false;
        for(DRW_Entity* entity:(*namedBlock)->ent)
            if(entity!=nullptr&&entity->handle==0xA901u) {
                entity->handle=0xA900u;break;
            }
        const std::vector<std::uint32_t> targetHandles{0xA900u};
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                               &data,false,true)
            ||!singleGeometryEntityProviderProof(output,false,true,
                                                "AuthorityBlock")
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::
                mlineLinetypeEntityProofBound(
                    adapter,0x103u,targetHandles,true,DRW::CIRCLE)) {
            std::cerr<<"BLOCKS CIRCLE XDATA late-mutation retry failed\n";
            return false;
        }
        ++retries;++readbacks;
    }
    const double arcPi=std::acos(-1.0);
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithBlockArcEntityHandleXdata(sourceBinary),
                  sourceBinary,"AC1027")
            ||!singleGeometryEntityProviderProof(input,sourceBinary,false,
                "AuthorityBlock",DRW::ARC)
            ||!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"BLOCKS ARC XDATA source setup failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        const auto namedBlock=std::find_if(data.blocks.begin(),data.blocks.end(),
            [](const dx_ifaceBlock* value) {
                std::string key;
                return value!=nullptr
                    &&dx_symbol_output::nameKey(value->name,key)
                    &&key=="authorityblock";
            });
        auto* block=namedBlock==data.blocks.end()?nullptr:*namedBlock;
        if(block==nullptr)return false;
        const auto sourceArc=std::find_if(block->ent.begin(),block->ent.end(),
            [](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->eType==DRW::ARC
                    &&entity->handle==0xA900u;
            });
        const auto* typedSource=sourceArc==block->ent.end()?nullptr
            :dynamic_cast<const DRW_Arc*>(*sourceArc);
        if(typedSource==nullptr||typeid(*typedSource)!=typeid(DRW_Arc)
            ||typedSource->parentHandle!=0x203u
            ||typedSource->basePoint.x!=50.0||typedSource->basePoint.y!=60.0
            ||typedSource->basePoint.z!=7.0||typedSource->radious!=5.0
            ||std::abs(typedSource->staangle-arcPi/12.0)>1.0e-12
            ||std::abs(typedSource->endangle-5.0*arcPi/12.0)>1.0e-12
            ||!DxIfaceMaterialReferenceTestAccess::
                mlineXdataEntitySourceBound(adapter,data,0xA900u,0x203u,
                                             true,DRW::ARC)) {
            std::cerr<<"BLOCKS ARC XDATA typed source identity failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        const std::vector<std::uint32_t> targetHandles{0xA900u};
        const auto outputProof=[&]() {
            return adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                      &data,false,true)
                &&singleGeometryEntityProviderProof(output,outputBinary,true,
                    "AuthorityBlock",DRW::ARC)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeEntityProofBound(
                        adapter,0x103u,targetHandles,true,DRW::ARC);
        };
        if(!outputProof()) {
            std::cerr<<"BLOCKS ARC XDATA output/readback failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        DRW_Entity* retained=*sourceArc;
        const auto restoreOffset=static_cast<std::size_t>(
            std::distance(block->ent.begin(),sourceArc));
        block->ent.erase(sourceArc);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                              &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"BLOCKS ARC XDATA missing-target refusal failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++refusals;
        auto restore=block->ent.begin();
        std::advance(restore,static_cast<std::ptrdiff_t>(restoreOffset));
        block->ent.insert(restore,retained);
        if(!outputProof()) {
            std::cerr<<"BLOCKS ARC XDATA same-adapter retry failed: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++retries;++readbacks;
    }
    {
        LateBlockXdataLineMutation adapter{
            "AuthorityBlock",0xA900u,0xA901u,DRW::ARC};
        dx_data data;
        if(!write(input,sourceWithBlockArcEntityHandleXdata(false),false,
                  "AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||!singleGeometryEntityProviderProof(input,false,false,
                "AuthorityBlock",DRW::ARC)
            ||!DxIfaceMaterialReferenceTestAccess::mlineXdataEntitySourceBound(
                adapter,data,0xA900u,0x203u,true,DRW::ARC)) {
            std::cerr<<"BLOCKS ARC XDATA late-mutation source setup failed\n";
            return false;
        }
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)) {
            std::cerr<<"BLOCKS ARC XDATA late-mutation refusal failed\n";
            return false;
        }
        ++refusals;adapter.armed=false;
        const auto namedBlock=std::find_if(data.blocks.begin(),data.blocks.end(),
            [](const dx_ifaceBlock* value) {
                std::string key;
                return value!=nullptr
                    &&dx_symbol_output::nameKey(value->name,key)
                    &&key=="authorityblock";
            });
        if(namedBlock==data.blocks.end())return false;
        for(DRW_Entity* entity:(*namedBlock)->ent)
            if(entity!=nullptr&&entity->handle==0xA901u) {
                entity->handle=0xA900u;break;
            }
        const std::vector<std::uint32_t> targetHandles{0xA900u};
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                               &data,false,true)
            ||!singleGeometryEntityProviderProof(output,false,true,
                "AuthorityBlock",DRW::ARC)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::
                mlineLinetypeEntityProofBound(
                    adapter,0x103u,targetHandles,true,DRW::ARC)) {
            std::cerr<<"BLOCKS ARC XDATA late-mutation retry failed\n";
            return false;
        }
        ++retries;++readbacks;
    }
    return true;
}

bool runMlineMixedSectionProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    if (!runMlineMixedSectionEntityHandleProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineMixedSectionTypedTargetProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineMixedSectionCircleProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineMixedSectionArcProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    if (!runMlineMixedSectionBlockGeometryProfiles(input, output, profiles, readbacks, refusals, retries))
        return false;
    return true;
}
}
}

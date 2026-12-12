namespace {
namespace mlineLtypeAppIdXdataControls {
bool runMlineBinaryXdataProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    {
        LateAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithNestedXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;adapter.armed=false;
        for(auto& app:data.appIds)if(app.name=="MUTATED_LTYPE_APPID") {
            app.name=appName;break;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!nestedProviderProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        LateAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithSignedShortXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;adapter.armed=false;
        for(auto& app:data.appIds)if(app.name=="MUTATED_LTYPE_APPID") {
            app.name=appName;break;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!signedShortProviderProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        LateAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithSignedLongXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;adapter.armed=false;
        for(auto& app:data.appIds)if(app.name=="MUTATED_LTYPE_APPID") {
            app.name=appName;break;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!signedLongProviderProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        LateAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithDoubleXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;adapter.armed=false;
        for(auto& app:data.appIds)if(app.name=="MUTATED_LTYPE_APPID") {
            app.name=appName;break;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!doubleProviderProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        LateAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithBinaryXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;adapter.armed=false;
        for(auto& app:data.appIds)if(app.name=="MUTATED_LTYPE_APPID") {
            app.name=appName;break;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!binaryProviderProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithCoordinateXdata(sourceBinary),sourceBinary,"AC1027")
            ||!coordinateProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto sourceApp=std::find_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value){return value.handle==appRecordHandle&&value.name==appName;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=6u
            ||sourceApp==data.appIds.end())return false;
        const auto savedAppIds=data.appIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!coordinateProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==appRecordHandle;
        }),data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!coordinateProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        LateAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithCoordinateXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;adapter.armed=false;
        for(auto& app:data.appIds)if(app.name=="MUTATED_LTYPE_APPID") {
            app.name=appName;break;
        }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!coordinateProviderProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(sourceBinary),sourceBinary,
                  "AC1027")) {std::cerr<<"LTYPE 1005 fixture write failed\n";return false;}
        if(!entityHandleProviderProof(input,sourceBinary,false)) {
            std::cerr<<"LTYPE 1005 source proof failed binary="<<sourceBinary<<'\n';
            return false;
        }
        if(!adapter.fileImport(input.string(),&data,false)||data.mBlock==nullptr) {
            std::cerr<<"LTYPE 1005 source import failed binary="<<sourceBinary<<'\n';
            return false;
        }
        const auto sourceLine=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==std::stoul(
                    referencedLineHandle,nullptr,16);
            });
        if(sourceLine==data.mBlock->ent.end())return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)) {
            std::cerr<<"LTYPE 1005 export failed source-binary="<<sourceBinary
                <<" output-binary="<<outputBinary<<'\n';
            return false;
        }
        if(!entityHandleProviderProof(output,outputBinary,true)) {
            std::cerr<<"LTYPE 1005 output proof failed source-binary="<<sourceBinary
                <<" output-binary="<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)) {
            std::cerr<<"LTYPE 1005 LTYPE binding proof failed\n";return false;
        }
        ++profiles;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(sourceBinary,true),sourceBinary,
                  "AC1027")) {
            std::cerr<<"composed LTYPE 1005 fixture write failed\n";return false;
        }
        if(!entityHandleProviderProof(input,sourceBinary,false,true)
            ||!adapter.fileImport(input.string(),&data,false)||data.mBlock==nullptr) {
            std::cerr<<"composed LTYPE 1005 source proof/import failed\n";return false;
        }
        const auto sourceLine=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==std::stoul(
                    referencedLineHandle,nullptr,16);
            });
        if(sourceLine==data.mBlock->ent.end())return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!entityHandleProviderProof(output,outputBinary,true,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)) {
            std::cerr<<"composed LTYPE 1005 output/readback proof failed source-binary="
                <<sourceBinary<<" output-binary="<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(sourceBinary,true,true),
                  sourceBinary,"AC1027")
            ||!entityHandleProviderProof(input,sourceBinary,false,true,true)
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mBlock==nullptr) {
            std::cerr<<"multiple LTYPE 1005 source proof/import failed\n";return false;
        }
        const auto firstLine=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==std::stoul(
                    referencedLineHandle,nullptr,16);
            });
        const auto secondLine=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==std::stoul(
                    secondReferencedLineHandle,nullptr,16);
            });
        if(firstLine==data.mBlock->ent.end()
            ||secondLine==data.mBlock->ent.end())return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)) {
            std::cerr<<"multiple LTYPE 1005 export failed source-binary="
                <<sourceBinary<<" output-binary="<<outputBinary<<'\n';return false;
        }
        if(!entityHandleProviderProof(output,outputBinary,true,true,true)) {
            std::cerr<<"multiple LTYPE 1005 output/readback proof failed source-binary="
                <<sourceBinary<<" output-binary="<<outputBinary<<'\n';return false;
        }
        if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)) {
            std::cerr<<"multiple LTYPE 1005 source binding proof failed\n";
            return false;
        }
        ++profiles;++readbacks;
    }
    {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mBlock==nullptr)return false;
        const auto line=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==std::stoul(
                    referencedLineHandle,nullptr,16);
            });
        if(line==data.mBlock->ent.end())return false;
        DRW_Entity* retained=*line;const auto restoreBefore=std::next(line);
        data.mBlock->ent.erase(line);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        data.mBlock->ent.insert(restoreBefore,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u))return false;
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity!=nullptr&&entity->handle==0xA901u) {
                entity->handle=std::stoul(referencedLineHandle,nullptr,16);
                break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u))return false;
        ++retries;++readbacks;
    }
    {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(false,true),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mBlock==nullptr)return false;
        const auto line=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==std::stoul(
                    referencedLineHandle,nullptr,16);
            });
        if(line==data.mBlock->ent.end())return false;
        DRW_Entity* retained=*line;const auto restoreBefore=std::next(line);
        data.mBlock->ent.erase(line);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        data.mBlock->ent.insert(restoreBefore,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u))return false;
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(false,true),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity!=nullptr&&entity->handle==0xA901u) {
                entity->handle=std::stoul(referencedLineHandle,nullptr,16);
                break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u))return false;
        ++retries;++readbacks;
    }
    {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEntityHandleXdata(false,true,true),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mBlock==nullptr)return false;
        const auto line=std::find_if(data.mBlock->ent.begin(),
            data.mBlock->ent.end(),[](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->handle==std::stoul(
                    secondReferencedLineHandle,nullptr,16);
            });
        if(line==data.mBlock->ent.end())return false;
        DRW_Entity* retained=*line;const auto restoreBefore=std::next(line);
        data.mBlock->ent.erase(line);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        data.mBlock->ent.insert(restoreBefore,retained);
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true,true,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u))return false;
        ++retries;++readbacks;
    }
    {
        LateXdataEntityMutation adapter;dx_data data;
        adapter.sourceHandle=std::stoul(secondReferencedLineHandle,nullptr,16);
        if(!write(input,sourceWithEntityHandleXdata(false,true,true),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;adapter.armed=false;
        for(DRW_Entity* entity:data.mBlock->ent)
            if(entity!=nullptr&&entity->handle==0xA901u) {
                entity->handle=std::stoul(secondReferencedLineHandle,nullptr,16);
                break;
            }
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!entityHandleProviderProof(output,false,true,true,true)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u))return false;
        ++retries;++readbacks;
    }
    return true;
}
}
}

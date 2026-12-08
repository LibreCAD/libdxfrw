namespace {
namespace mlineLtypeAppIdXdataControls {
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-ltype-appid-xdata-"
        +std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u;
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,source(sourceBinary),sourceBinary,"AC1027")
            ||!providerXdataProof(input,sourceBinary,"1F0")||!adapter.fileImport(input.string(),&data,false)
            ||data.appIds.size()<1u)return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),[](const auto& value){return value.handle==0x103u;});
        const auto sourceApp=std::find_if(data.appIds.begin(),data.appIds.end(),[](const auto& value){return value.handle==appRecordHandle&&value.name==appName;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=2u||sourceApp==data.appIds.end())return false;
        const auto savedAppIds=data.appIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!providerXdataProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++profiles;++readbacks;
        data.appIds.clear();sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!providerXdataProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithTwoPairs(sourceBinary),sourceBinary,"AC1027")
            ||!twoPairProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=4u
            ||std::count_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.handle==appRecordHandle||value.handle==secondAppRecordHandle;
            })!=2)return false;
        const auto savedAppIds=data.appIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!twoPairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,secondAppRecordHandle))return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==secondAppRecordHandle;
        }),data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!twoPairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,secondAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithThreePairs(sourceBinary),sourceBinary,"AC1027")
            ||!threePairProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto providerCount=std::count_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value) {
                return value.handle==appRecordHandle
                    ||value.handle==secondAppRecordHandle
                    ||value.handle==thirdAppRecordHandle;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=6u
            ||providerCount!=3)return false;
        const auto savedAppIds=data.appIds;
        const auto bound=[&]() {
            return DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,appRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,secondAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,thirdAppRecordHandle);
        };
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!threePairProviderProof(output,outputBinary)||!bound())return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value){return value.handle==thirdAppRecordHandle;}),
            data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!threePairProviderProof(output,outputBinary)||!bound())return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithFourPairs(sourceBinary),sourceBinary,"AC1027")
            ||!fourPairProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto providerCount=std::count_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value) {
                return value.handle==appRecordHandle
                    ||value.handle==secondAppRecordHandle
                    ||value.handle==thirdAppRecordHandle
                    ||value.handle==fourthAppRecordHandle;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=8u
            ||providerCount!=4)return false;
        const auto savedAppIds=data.appIds;
        const auto bound=[&]() {
            return DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,appRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,secondAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,thirdAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fourthAppRecordHandle);
        };
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!fourPairProviderProof(output,outputBinary)||!bound())return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value){return value.handle==fourthAppRecordHandle;}),
            data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!fourPairProviderProof(output,outputBinary)||!bound())return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithFivePairs(sourceBinary),sourceBinary,"AC1027")
            ||!fivePairProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto providerCount=std::count_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value) {
                return value.handle==appRecordHandle
                    ||value.handle==secondAppRecordHandle
                    ||value.handle==thirdAppRecordHandle
                    ||value.handle==fourthAppRecordHandle
                    ||value.handle==fifthAppRecordHandle;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=10u
            ||providerCount!=5)return false;
        const auto savedAppIds=data.appIds;
        const auto bound=[&]() {
            return DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,appRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,secondAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,thirdAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fourthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fifthAppRecordHandle);
        };
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!fivePairProviderProof(output,outputBinary)||!bound())return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value){return value.handle==fifthAppRecordHandle;}),
            data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!fivePairProviderProof(output,outputBinary)||!bound())return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithSixPairs(sourceBinary),sourceBinary,"AC1027")
            ||!sixPairProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto providerCount=std::count_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value) {
                return value.handle==appRecordHandle
                    ||value.handle==secondAppRecordHandle
                    ||value.handle==thirdAppRecordHandle
                    ||value.handle==fourthAppRecordHandle
                    ||value.handle==fifthAppRecordHandle
                    ||value.handle==sixthAppRecordHandle;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=12u
            ||providerCount!=6)return false;
        const auto savedAppIds=data.appIds;
        const auto bound=[&]() {
            return DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,appRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,secondAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,thirdAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fourthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fifthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,sixthAppRecordHandle);
        };
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!sixPairProviderProof(output,outputBinary)||!bound())return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value){return value.handle==sixthAppRecordHandle;}),
            data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!sixPairProviderProof(output,outputBinary)||!bound())return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithSevenPairs(sourceBinary),sourceBinary,"AC1027")
            ||!sevenPairProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto providerCount=std::count_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value) {
                return value.handle==appRecordHandle
                    ||value.handle==secondAppRecordHandle
                    ||value.handle==thirdAppRecordHandle
                    ||value.handle==fourthAppRecordHandle
                    ||value.handle==fifthAppRecordHandle
                    ||value.handle==sixthAppRecordHandle
                    ||value.handle==seventhAppRecordHandle;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=14u
            ||providerCount!=7)return false;
        const auto savedAppIds=data.appIds;
        const auto bound=[&]() {
            return DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,appRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,secondAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,thirdAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fourthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fifthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,sixthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,seventhAppRecordHandle);
        };
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!sevenPairProviderProof(output,outputBinary)||!bound())return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value){return value.handle==seventhAppRecordHandle;}),
            data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!sevenPairProviderProof(output,outputBinary)||!bound())return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithEightPairs(sourceBinary),sourceBinary,"AC1027")
            ||!eightPairProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto providerCount=std::count_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value) {
                return value.handle==appRecordHandle
                    ||value.handle==secondAppRecordHandle
                    ||value.handle==thirdAppRecordHandle
                    ||value.handle==fourthAppRecordHandle
                    ||value.handle==fifthAppRecordHandle
                    ||value.handle==sixthAppRecordHandle
                    ||value.handle==seventhAppRecordHandle
                    ||value.handle==eighthAppRecordHandle;
            });
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=16u
            ||providerCount!=8)return false;
        const auto savedAppIds=data.appIds;
        const auto bound=[&]() {
            return DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,appRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,secondAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,thirdAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fourthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,fifthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,sixthAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,seventhAppRecordHandle)
                &&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,eighthAppRecordHandle);
        };
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!eightPairProviderProof(output,outputBinary)||!bound())return false;
        ++profiles;++readbacks;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),
            [](const auto& value){return value.handle==eighthAppRecordHandle;}),
            data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!eightPairProviderProof(output,outputBinary)||!bound())return false;
        ++retries;++readbacks;
    }
    constexpr std::size_t manyProviderCount=16u;
    const auto manyProviders=indexedAppIdPairs(manyProviderCount);
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithManyPairs(sourceBinary,manyProviderCount),
                  sourceBinary,"AC1027")) {
            std::cerr<<"16-provider source generation failed\n";return false;
        }
        if(!pairProviderProof(input,sourceBinary,manyProviders,"1F0")) {
            std::cerr<<"16-provider source proof failed: "<<sourceBinary<<'\n';return false;
        }
        if(!adapter.fileImport(input.string(),&data,false)) {
            std::cerr<<"16-provider source import failed: "<<sourceBinary<<'\n';return false;
        }
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto providerCount=std::count_if(data.appIds.begin(),data.appIds.end(),
            [&](const auto& value) {
                for(std::size_t i=1u;i<=manyProviderCount;++i) {
                    const auto provider=indexedAppIdPair(i);
                    if(value.name==provider.first
                        &&value.handle==indexedAppIdHandle(i))return true;
                }
                return false;
            });
        if(sourceLine==data.lineTypes.end()
            ||sourceLine->extData.size()!=manyProviderCount*2u
            ||providerCount!=manyProviderCount)return false;
        const auto bound=[&]() {
            if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                    adapter,0x103u))return false;
            for(std::size_t i=1u;i<=manyProviderCount;++i)
                if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                        adapter,indexedAppIdHandle(i)))return false;
            return true;
        };
        const auto savedAppIds=data.appIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)) {
            std::cerr<<"16-provider export failed: "<<sourceBinary<<' '
                     <<outputBinary<<'\n';return false;
        }
        if(!pairProviderProof(output,outputBinary,manyProviders)) {
            std::cerr<<"16-provider output proof failed: "<<sourceBinary<<' '
                     <<outputBinary<<'\n';return false;
        }
        if(!bound()) {
            std::cerr<<"16-provider source binding lost after export: "
                     <<sourceBinary<<' '<<outputBinary<<'\n';return false;
        }
        ++profiles;++readbacks;
        const auto lastHandle=indexedAppIdHandle(manyProviderCount);
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),
            [&](const auto& value){return value.handle==lastHandle;}),
            data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!pairProviderProof(output,outputBinary,manyProviders)||!bound())
            return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithNestedXdata(sourceBinary),sourceBinary,"AC1027")
            ||!nestedProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=4u
            ||sourceLine->extData[0]->code()!=1001||sourceLine->extData[1]->code()!=1002
            ||sourceLine->extData[2]->code()!=1000||sourceLine->extData[3]->code()!=1002
            ||std::count_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.handle==appRecordHandle;
            })!=1)return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!nestedProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++profiles;++readbacks;
        const auto savedAppIds=data.appIds;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==appRecordHandle;
        }),data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!nestedProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithSignedShortXdata(sourceBinary),sourceBinary,"AC1027")
            ||!signedShortProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=2u
            ||sourceLine->extData[0]->code()!=1001||sourceLine->extData[1]->code()!=1070
            ||sourceLine->extData[1]->i_val()!=-1234
            ||std::count_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.handle==appRecordHandle;
            })!=1)return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!signedShortProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++profiles;++readbacks;
        const auto savedAppIds=data.appIds;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==appRecordHandle;
        }),data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!signedShortProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithSignedLongXdata(sourceBinary),sourceBinary,"AC1027")
            ||!signedLongProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=2u
            ||sourceLine->extData[0]->code()!=1001||sourceLine->extData[1]->code()!=1071
            ||sourceLine->extData[1]->i_val()!=-123456789
            ||std::count_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.handle==appRecordHandle;
            })!=1)return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!signedLongProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++profiles;++readbacks;
        const auto savedAppIds=data.appIds;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==appRecordHandle;
        }),data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!signedLongProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithDoubleXdata(sourceBinary),sourceBinary,"AC1027")
            ||!doubleProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=4u
            ||sourceLine->extData[0]->code()!=1001||sourceLine->extData[1]->code()!=1040
            ||sourceLine->extData[2]->code()!=1041||sourceLine->extData[3]->code()!=1042
            ||std::count_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.handle==appRecordHandle;
            })!=1)return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!doubleProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++profiles;++readbacks;
        const auto savedAppIds=data.appIds;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==appRecordHandle;
        }),data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!doubleProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithBinaryXdata(sourceBinary),sourceBinary,"AC1027")
            ||!binaryProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=2u
            ||sourceLine->extData[0]->code()!=1001||sourceLine->extData[1]->code()!=1004
            ||sourceLine->extData[1]->type()!=DRW_Variant::STRING
            ||!sourceLine->extData[1]->content.s
            ||*sourceLine->extData[1]->content.s!="00A57FFF1234CDEF"
            ||std::count_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.handle==appRecordHandle;
            })!=1)return false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!binaryProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++profiles;++readbacks;
        const auto savedAppIds=data.appIds;
        data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==appRecordHandle;
        }),data.appIds.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.appIds=savedAppIds;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!binaryProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        const std::vector<std::vector<std::string>> chunkProfiles{
            {std::string(254u,'A'),"5A"},
            {"00A5","7FFF12","34CDEF"}
        };
        for(const auto& chunks:chunkProfiles)
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,sourceWithBinaryXdataChunks(sourceBinary,chunks),sourceBinary,"AC1027")
                ||!binaryProviderProof(input,sourceBinary,"1F0",chunks)
                ||!adapter.fileImport(input.string(),&data,false))return false;
            const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
                [](const auto& value){return value.handle==0x103u;});
            if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=chunks.size()+1u
                ||!sourceLine->extData[0]||sourceLine->extData[0]->code()!=1001
                ||!sourceLine->extData[0]->content.s||*sourceLine->extData[0]->content.s!=appName)
                return false;
            for(std::size_t i=0u;i<chunks.size();++i) {
                const auto* chunk=sourceLine->extData[i+1u];
                if(!chunk||chunk->code()!=1004||!chunk->content.s
                    ||*chunk->content.s!=chunks[i])return false;
            }
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!binaryProviderProof(output,outputBinary,"9",chunks)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
            ++profiles;++readbacks;
            const auto savedAppIds=data.appIds;
            data.appIds.erase(std::remove_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
                return value.handle==appRecordHandle;
            }),data.appIds.end());
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
            ++refusals;data.appIds=savedAppIds;
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!binaryProviderProof(output,outputBinary,"9",chunks)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
            ++retries;++readbacks;
        }
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithLayerNameXdata(sourceBinary),sourceBinary,"AC1027")
            ||!layerNameProviderProof(input,sourceBinary,"1F0")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto sourceLayer=std::find_if(data.layers.begin(),data.layers.end(),
            [](const auto& value){return value.name=="0";});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=3u
            ||!sourceLine->extData[0]||!sourceLine->extData[1]||!sourceLine->extData[2]
            ||sourceLine->extData[0]->code()!=1001||sourceLine->extData[1]->code()!=1003
            ||!sourceLine->extData[1]->content.s||*sourceLine->extData[1]->content.s!="0"
            ||sourceLine->extData[2]->code()!=1000||sourceLayer==data.layers.end())return false;
        const auto sourceLayerHandle=sourceLayer->handle;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!layerNameProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeLayerProofBound(adapter,sourceLayerHandle))return false;
        ++profiles;++readbacks;
        const auto savedLayers=data.layers;
        data.layers.erase(std::remove_if(data.layers.begin(),data.layers.end(),[](const auto& value) {
            return value.name=="0";
        }),data.layers.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.layers=savedLayers;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!layerNameProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeLayerProofBound(adapter,sourceLayerHandle))return false;
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithTwoLayerNamesXdata(sourceBinary),sourceBinary,"AC1027")
            ||!layerNameProviderProof(input,sourceBinary,"1F0","MLINE_XDATA_LAYER")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        const auto sourceLine=std::find_if(data.lineTypes.begin(),data.lineTypes.end(),
            [](const auto& value){return value.handle==0x103u;});
        const auto firstLayer=std::find_if(data.layers.begin(),data.layers.end(),
            [](const auto& value){return value.name=="0";});
        const auto secondLayer=std::find_if(data.layers.begin(),data.layers.end(),
            [](const auto& value){return value.name=="MLINE_XDATA_LAYER";});
        if(sourceLine==data.lineTypes.end()||sourceLine->extData.size()!=4u
            ||!sourceLine->extData[0]||!sourceLine->extData[1]
            ||!sourceLine->extData[2]||!sourceLine->extData[3]
            ||sourceLine->extData[0]->code()!=1001||sourceLine->extData[1]->code()!=1003
            ||sourceLine->extData[2]->code()!=1003||sourceLine->extData[3]->code()!=1000
            ||firstLayer==data.layers.end()||secondLayer==data.layers.end())return false;
        const auto firstLayerHandle=firstLayer->handle,secondLayerHandle=secondLayer->handle;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!layerNameProviderProof(output,outputBinary,"9","MLINE_XDATA_LAYER")
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeLayerProofBound(adapter,firstLayerHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeLayerProofBound(adapter,secondLayerHandle))return false;
        ++profiles;++readbacks;
        const auto savedLayers=data.layers;
        data.layers.erase(std::remove_if(data.layers.begin(),data.layers.end(),[](const auto& value) {
            return value.name=="MLINE_XDATA_LAYER";
        }),data.layers.end());
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;data.layers=savedLayers;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!layerNameProviderProof(output,outputBinary,"9","MLINE_XDATA_LAYER")
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeLayerProofBound(adapter,firstLayerHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeLayerProofBound(adapter,secondLayerHandle))return false;
        ++retries;++readbacks;
    }
    {
        LateAppIdMutation adapter;dx_data data;
        if(!write(input,source(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_LTYPE_APPID"){app.name=appName;break;}
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!providerXdataProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        LateSecondAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithTwoPairs(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_SECOND_LTYPE_APPID") {
            app.name=secondAppName;break;
        }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!twoPairProviderProof(output,false)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,secondAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        LateThirdAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithThreePairs(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_THIRD_LTYPE_APPID") {
            app.name=thirdAppName;break;
        }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!threePairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,secondAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,thirdAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        LateFourthAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithFourPairs(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_FOURTH_LTYPE_APPID") {
            app.name=fourthAppName;break;
        }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!fourPairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,secondAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,thirdAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fourthAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        LateFifthAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithFivePairs(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_FIFTH_LTYPE_APPID") {
            app.name=fifthAppName;break;
        }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!fivePairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,secondAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,thirdAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fourthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fifthAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        LateSixthAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithSixPairs(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_SIXTH_LTYPE_APPID") {
            app.name=sixthAppName;break;
        }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!sixPairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,secondAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,thirdAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fourthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fifthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,sixthAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        LateSeventhAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithSevenPairs(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_SEVENTH_LTYPE_APPID") {
            app.name=seventhAppName;break;
        }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!sevenPairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,secondAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,thirdAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fourthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fifthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,sixthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,seventhAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        LateEighthAppIdMutation adapter;dx_data data;
        if(!write(input,sourceWithEightPairs(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                              false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        for(auto& app:data.appIds)if(app.name=="MUTATED_EIGHTH_LTYPE_APPID") {
            app.name=eighthAppName;break;
        }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,
                               false,true)
            ||!eightPairProviderProof(output,outputBinary)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,appRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,secondAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,thirdAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fourthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,fifthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,sixthAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,seventhAppRecordHandle)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                adapter,eighthAppRecordHandle))return false;
        ++retries;++readbacks;
    }
    {
        const auto manyProviders=indexedAppIdPairs(manyProviderCount);
        LateNamedAppIdMutation adapter(manyProviders.back().first);
        dx_data data;
        if(!write(input,sourceWithManyPairs(false,manyProviderCount),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return false;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!adapter.mutated
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return false;
        ++refusals;
        for(auto& app:data.appIds)
            if(app.name=="MUTATED_HIGH_CARDINALITY_LTYPE_APPID") {
                app.name=manyProviders.back().first;break;
            }
        adapter.armed=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!pairProviderProof(output,false,manyProviders)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(
                adapter,0x103u))return false;
        for(std::size_t i=1u;i<=manyProviderCount;++i)
            if(!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(
                    adapter,indexedAppIdHandle(i)))return false;
        ++retries;++readbacks;
    }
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
    const auto authorityBlock=[](dx_data& data)->dx_ifaceBlock* {
        const auto found=std::find_if(data.blocks.begin(),data.blocks.end(),
            [](const dx_ifaceBlock* block) {
                std::string key;
                return block!=nullptr
                    &&dx_symbol_output::nameKey(block->name,key)
                    &&key=="authorityblock";
            });
        return found==data.blocks.end()?nullptr:*found;
    };
    const double ellipseTurn=2.0*std::acos(-1.0);
    const auto runGeometrySection=[&](DRW::ETYPE entityType,
                                     bool inNamedBlock,
                                     bool multiInsert=false) {
        const std::string_view entityName=multiInsert
            ?std::string_view("MINSERT")
            :entityType==DRW::POLYLINE
            ?std::string_view("POLYLINE")
            :entityType==DRW::ATTDEF
            ?std::string_view("ATTDEF")
            :entityType==DRW::MPOLYGON
            ?std::string_view("MPOLYGON")
            :entityType==DRW::HATCH
            ?std::string_view("HATCH")
            :entityType==DRW::TOLERANCE
            ?std::string_view("TOLERANCE")
            :entityType==DRW::LEADER
            ?std::string_view("LEADER")
            :entityType==DRW::TEXT
            ?std::string_view("TEXT")
            :entityType==DRW::MTEXT
            ?std::string_view("MTEXT")
            :entityType==DRW::THREEDLINE
            ?std::string_view("3DLINE")
            :entityType==DRW::MESH
            ?std::string_view("MESH")
            :entityType==DRW::INSERT
            ?std::string_view("INSERT")
            :entityType==DRW::VIEWPORT
            ?std::string_view("VIEWPORT")
            :entityType==DRW::WIPEOUT
            ?std::string_view("WIPEOUT")
            :entityType==DRW::RAY
            ?std::string_view("RAY")
            :entityType==DRW::XLINE
            ?std::string_view("XLINE")
            :entityType==DRW::DXF_TRACE
            ?std::string_view("TRACE")
            :entityType==DRW::SOLID
            ?std::string_view("SOLID")
            :entityType==DRW::ELLIPSE
            ?std::string_view("ELLIPSE")
            :entityType==DRW::HELIX?std::string_view("HELIX")
            :entityType==DRW::SPLINE?std::string_view("SPLINE")
            :entityType==DRW::POINT?std::string_view("POINT")
            :entityType==DRW::E3DFACE?std::string_view("3DFACE")
            :std::string_view("LWPOLYLINE");
        const std::string_view targetBlock=inNamedBlock
            ?std::string_view("AuthorityBlock")
            :std::string_view("*Model_Space");
        const std::string_view insertBlockName=inNamedBlock
            ?std::string_view("NestedTargetBlock")
            :std::string_view("AuthorityBlock");
        const std::uint32_t targetOwner=inNamedBlock?0x203u:0x201u;
        const std::uint32_t targetBlockRecord=entityType==DRW::INSERT
            ?(inNamedBlock?0x204u:0x203u):0u;
        const std::uint32_t targetEntityHandle=entityType==DRW::INSERT
            ?(inNamedBlock?0xA900u:0xA902u):0xA900u;
        const auto makeSource=[&](bool binary) {
            if(inNamedBlock)
                return sourceWithBlockEntityHandleXdata(binary,targetBlock,
                    "203",entityType,multiInsert);
            return entityType==DRW::ATTDEF
                ?sourceWithAttdefEntityHandleXdata(binary)
                :entityType==DRW::VIEWPORT
                ?sourceWithViewportEntityHandleXdata(binary)
                :entityType==DRW::WIPEOUT
                ?sourceWithWipeoutEntityHandleXdata(binary)
                :entityType==DRW::INSERT
                ?sourceWithInsertEntityHandleXdata(binary,multiInsert)
                :entityType==DRW::POLYLINE
                ?sourceWithPolylineEntityHandleXdata(binary)
                :entityType==DRW::MPOLYGON
                ?sourceWithMPolygonEntityHandleXdata(binary)
                :entityType==DRW::HATCH
                ?sourceWithHatchEntityHandleXdata(binary)
                :entityType==DRW::TOLERANCE
                ?sourceWithToleranceEntityHandleXdata(binary)
                :entityType==DRW::LEADER
                ?sourceWithLeaderEntityHandleXdata(binary)
                :entityType==DRW::MTEXT
                ?sourceWithMTextEntityHandleXdata(binary)
                :entityType==DRW::THREEDLINE
                ?sourceWith3DLineEntityHandleXdata(binary)
                :entityType==DRW::MESH
                ?sourceWithMeshEntityHandleXdata(binary)
                :entityType==DRW::RAY
                ?sourceWithInfiniteLineEntityHandleXdata(binary,false)
                :entityType==DRW::XLINE
                ?sourceWithInfiniteLineEntityHandleXdata(binary,true)
                :entityType==DRW::DXF_TRACE
                ?sourceWithQuadrilateralEntityHandleXdata(binary,entityType)
                :entityType==DRW::SOLID
                ?sourceWithQuadrilateralEntityHandleXdata(binary,entityType)
                :entityType==DRW::TEXT
                ?sourceWithTextEntityHandleXdata(binary)
                :entityType==DRW::ELLIPSE
                ?sourceWithEllipseEntityHandleXdata(binary)
                :entityType==DRW::HELIX
                ?sourceWithHelixEntityHandleXdata(binary)
                :entityType==DRW::SPLINE
                ?sourceWithSplineEntityHandleXdata(binary)
                :entityType==DRW::POINT
                    ?sourceWithPointEntityHandleXdata(binary)
                    :entityType==DRW::E3DFACE
                        ?sourceWith3dFaceEntityHandleXdata(binary)
                        :sourceWithLWPolylineEntityHandleXdata(binary);
        };
        const auto typedGeometryMatches=[&](const DRW_Entity* entity) {
            if(entityType==DRW::VIEWPORT) {
                const auto* typed=dynamic_cast<const DRW_Viewport*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Viewport)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==4.0&&typed->basePoint.y==5.0
                    &&typed->pswidth==205.0&&typed->psheight==156.0
                    &&typed->vpstatus==1&&typed->vpID==42
                    &&typed->centerPX==128.5&&typed->centerPY==97.5
                    &&typed->viewDir.x==0.0&&typed->viewDir.y==0.0
                    &&typed->viewDir.z==1.0
                    &&typed->viewTarget.x==0.0&&typed->viewTarget.y==0.0
                    &&typed->viewTarget.z==0.0&&typed->viewHeight==50.0;
            }
            if(entityType==DRW::WIPEOUT) {
                const auto* typed=dynamic_cast<const DRW_Wipeout*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Wipeout)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==1.0&&typed->basePoint.y==2.0
                    &&typed->basePoint.z==3.0&&typed->secPoint.x==4.0
                    &&typed->secPoint.y==5.0&&typed->secPoint.z==6.0
                    &&typed->vVector.x==0.0&&typed->vVector.y==0.0
                    &&typed->vVector.z==1.0&&typed->sizeu==10.0
                    &&typed->sizev==20.0&&typed->m_clipBoundaryType==2
                    &&typed->clipPath.size()==3u
                    &&typed->clipPath[0].x==0.0
                    &&typed->clipPath[0].y==0.0
                    &&typed->clipPath[1].x==2.0
                    &&typed->clipPath[1].y==0.0
                    &&typed->clipPath[2].x==1.0
                    &&typed->clipPath[2].y==1.0
                    &&typed->brightness==60&&typed->contrast==55
                    &&typed->fade==5&&typed->clip==1&&!typed->clipMode;
            }
            if(entityType==DRW::ATTDEF) {
                const auto* typed=dynamic_cast<const DRW_Attdef*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Attdef)
                    &&typed->parentHandle==targetOwner
                    &&typed->text=="TARGET_DEFAULT"
                    &&typed->tag=="TARGET_TAG"
                    &&typed->prompt=="TARGET_PROMPT"
                    &&typed->style=="STANDARD"
                    &&typed->basePoint.x==1.25
                    &&typed->basePoint.y==2.5
                    &&typed->basePoint.z==3.75
                    &&typed->height==2.5&&typed->attribFlags==0;
            }
            if(entityType==DRW::POLYLINE) {
                const auto* typed=dynamic_cast<const DRW_Polyline*>(entity);
                const std::array<DRW_Coord,3> expected{{
                    DRW_Coord(1.0,2.0,0.0),DRW_Coord(5.0,2.0,0.0),
                    DRW_Coord(3.0,7.0,0.0)}};
                const std::array<double,3> starts{{0.5,0.25,0.75}};
                const std::array<double,3> ends{{0.75,0.5,0.25}};
                const std::array<double,3> bulges{{0.25,-0.375,0.5}};
                const std::array<int,3> identifiers{{3,5,7}};
                const auto* footer=typed?typed->seqEndEntity.get():nullptr;
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_Polyline)
                    ||typed->parentHandle!=targetOwner||typed->flags!=1
                    ||typed->basePoint.x!=0.0||typed->basePoint.y!=0.0
                    ||typed->basePoint.z!=4.0||typed->thickness!=0.75
                    ||typed->defstawidth!=0.25||typed->defendwidth!=0.5
                    ||typed->vertlist.size()!=expected.size()
                    ||footer==nullptr||typeid(*footer)!=typeid(DRW_SeqEnd)
                    ||footer->parentHandle!=targetEntityHandle
                    ||footer->layer!="SEQ_FOOTER"
                    ||footer->color!=4)return false;
                for(std::size_t i=0u;i<expected.size();++i) {
                    const auto& vertex=typed->vertlist[i];
                    const auto* value=vertex.get();
                    if(value==nullptr||typeid(*value)!=typeid(DRW_Vertex)
                        ||value->parentHandle!=targetEntityHandle
                        ||value->basePoint.x!=expected[i].x
                        ||value->basePoint.y!=expected[i].y
                        ||value->basePoint.z!=expected[i].z
                        ||value->stawidth!=starts[i]
                        ||value->endwidth!=ends[i]
                        ||value->bulge!=bulges[i]
                        ||value->flags!=0
                        ||value->identifier!=identifiers[i])return false;
                }
                return true;
            }
            if(entityType==DRW::INSERT) {
                const auto* typed=dynamic_cast<const DRW_Insert*>(entity);
                const double pi=std::acos(-1.0);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Insert)
                    &&typed->parentHandle==targetOwner
                    &&typed->name==insertBlockName
                    &&typed->basePoint.x==3.5
                    &&typed->basePoint.y==-2.25
                    &&typed->basePoint.z==7.75
                    &&typed->xscale==2.0&&typed->yscale==0.5
                    &&typed->zscale==1.5
                    &&std::abs(typed->angle-pi/6.0)<=1.0e-12
                    &&typed->colcount==(multiInsert?2:1)
                    &&typed->rowcount==(multiInsert?3:1)
                    &&typed->colspace==(multiInsert?6.0:0.0)
                    &&typed->rowspace==(multiInsert?8.0:0.0)
                    &&typed->isMInsert()==multiInsert
                    &&typed->attlist.empty()&&!typed->seqEndEntity;
            }
            if(entityType==DRW::THREEDLINE) {
                const auto* typed=dynamic_cast<const DRW_3DLine*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_3DLine)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==1.5&&typed->basePoint.y==-2.0
                    &&typed->basePoint.z==3.25&&typed->secPoint.x==4.5
                    &&typed->secPoint.y==5.5&&typed->secPoint.z==-6.5
                    &&typed->thickness==0.75&&typed->extPoint.x==0.0
                    &&typed->extPoint.y==1.0&&typed->extPoint.z==0.0;
            }
            if(entityType==DRW::MESH) {
                const auto* typed=dynamic_cast<const DRW_Mesh*>(entity);
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_Mesh)
                    ||typed->parentHandle!=targetOwner||typed->version!=2u
                    ||!typed->blendCrease||typed->subdivisionLevel!=2
                    ||typed->vertices.size()!=3u
                    ||typed->faces
                        !=std::vector<std::vector<std::int32_t>>{{0,1,2}}
                    ||!typed->edges.empty()||!typed->creases.empty()
                    ||!typed->propertyOverrides.empty())return false;
                const std::array<DRW_Coord,3> expected{{
                    DRW_Coord(1.0,2.0,3.0),DRW_Coord(4.0,2.0,6.0),
                    DRW_Coord(4.0,5.0,9.0)}};
                for(std::size_t i=0u;i<expected.size();++i) {
                    const auto& point=typed->vertices[i];
                    if(point.x!=expected[i].x||point.y!=expected[i].y
                        ||point.z!=expected[i].z)return false;
                }
                return true;
            }
            if(entityType==DRW::RAY||entityType==DRW::XLINE) {
                const auto* typed=dynamic_cast<const DRW_Ray*>(entity);
                const bool exactType=entityType==DRW::RAY
                    ?typeid(*entity)==typeid(DRW_Ray)
                    :typeid(*entity)==typeid(DRW_Xline);
                return typed!=nullptr&&exactType
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==100.5
                    &&typed->basePoint.y==2.0
                    &&typed->basePoint.z==3.75
                    &&typed->secPoint.x==0.6
                    &&typed->secPoint.y==0.0
                    &&typed->secPoint.z==0.8;
            }
            if(entityType==DRW::SOLID) {
                const auto* typed=dynamic_cast<const DRW_Solid*>(entity);
                return typed!=nullptr&&typeid(*entity)==typeid(DRW_Solid)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==1.0&&typed->basePoint.y==2.0
                    &&typed->basePoint.z==3.0&&typed->secPoint.x==4.0
                    &&typed->secPoint.y==2.0&&typed->secPoint.z==3.0
                    &&typed->thirdPoint.x==4.0&&typed->thirdPoint.y==5.0
                    &&typed->thirdPoint.z==3.0&&typed->fourPoint.x==1.0
                    &&typed->fourPoint.y==5.0&&typed->fourPoint.z==3.0;
            }
            if(entityType==DRW::DXF_TRACE) {
                const auto* typed=dynamic_cast<const DRW_Trace*>(entity);
                return typed!=nullptr&&typeid(*entity)==typeid(DRW_Trace)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==1.0&&typed->basePoint.y==2.0
                    &&typed->basePoint.z==3.0&&typed->secPoint.x==4.0
                    &&typed->secPoint.y==2.0&&typed->secPoint.z==3.0
                    &&typed->thirdPoint.x==4.0&&typed->thirdPoint.y==5.0
                    &&typed->thirdPoint.z==3.0&&typed->fourPoint.x==1.0
                    &&typed->fourPoint.y==5.0&&typed->fourPoint.z==3.0;
            }
            if(entityType==DRW::TEXT) {
                const auto* typed=dynamic_cast<const DRW_Text*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Text)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==1.25&&typed->basePoint.y==2.5
                    &&typed->basePoint.z==3.75&&typed->secPoint.x==4.5
                    &&typed->secPoint.y==5.5&&typed->secPoint.z==6.5
                    &&typed->height==2.5&&typed->text=="TARGET-TEXT"
                    &&typed->angle==30.0&&typed->widthscale==1.25
                    &&typed->oblique==5.0
                    &&typed->style=="XDATA_TARGET_STYLE"
                    &&typed->textgen==2
                    &&typed->alignH==DRW_Text::HRight
                    &&typed->alignV==DRW_Text::VTop;
            }
            if(entityType==DRW::MPOLYGON) {
                const auto* typed=dynamic_cast<const DRW_MPolygon*>(entity);
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_MPolygon)
                    ||typed->parentHandle!=targetOwner
                    ||typed->dxfVersion!=1||typed->name!="SOLID"
                    ||typed->solid!=1||typed->associative!=0
                    ||typed->loopsnum!=1||typed->looplist.size()!=1u
                    ||typed->basePoint.z!=0.0
                    ||typed->extPoint.x!=0.0||typed->extPoint.y!=0.0
                    ||typed->extPoint.z!=1.0
                    ||typed->annotatedBoundary!=0
                    ||typed->fillColorAci!=0||typed->fillColorRgb!=-1
                    ||!typed->fillColorName.empty()
                    ||typed->xDirX!=0.0||typed->xDirY!=0.0
                    ||typed->degenerateLoops!=0)return false;
                const auto& loop=typed->looplist.front();
                if(loop==nullptr||loop->type!=0||loop->numedges!=4
                    ||loop->objlist.size()!=4u)return false;
                const std::array<DRW_Coord,4> starts{{
                    DRW_Coord(1.0,2.0,0.0),DRW_Coord(4.0,2.0,0.0),
                    DRW_Coord(4.0,5.0,0.0),DRW_Coord(1.0,5.0,0.0)}};
                const std::array<DRW_Coord,4> ends{{
                    DRW_Coord(4.0,2.0,0.0),DRW_Coord(4.0,5.0,0.0),
                    DRW_Coord(1.0,5.0,0.0),DRW_Coord(1.0,2.0,0.0)}};
                for(std::size_t i=0u;i<loop->objlist.size();++i) {
                    const auto* edge=dynamic_cast<const DRW_Line*>(
                        loop->objlist[i].get());
                    if(edge==nullptr||edge->basePoint.x!=starts[i].x
                        ||edge->basePoint.y!=starts[i].y
                        ||edge->secPoint.x!=ends[i].x
                        ||edge->secPoint.y!=ends[i].y)return false;
                }
                return true;
            }
            if(entityType==DRW::HATCH) {
                const auto* typed=dynamic_cast<const DRW_Hatch*>(entity);
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_Hatch)
                    ||typed->parentHandle!=targetOwner
                    ||typed->name!="SOLID"||typed->solid!=1
                    ||typed->associative!=0||typed->loopsnum!=1
                    ||typed->looplist.size()!=1u
                    ||typed->basePoint.z!=0.0
                    ||typed->extPoint.x!=0.0||typed->extPoint.y!=0.0
                    ||typed->extPoint.z!=1.0)return false;
                const auto& loop=typed->looplist.front();
                if(loop==nullptr||loop->type!=0||loop->numedges!=4
                    ||loop->objlist.size()!=4u)return false;
                const std::array<DRW_Coord,4> starts{{
                    DRW_Coord(1.0,2.0,0.0),DRW_Coord(4.0,2.0,0.0),
                    DRW_Coord(4.0,5.0,0.0),DRW_Coord(1.0,5.0,0.0)}};
                const std::array<DRW_Coord,4> ends{{
                    DRW_Coord(4.0,2.0,0.0),DRW_Coord(4.0,5.0,0.0),
                    DRW_Coord(1.0,5.0,0.0),DRW_Coord(1.0,2.0,0.0)}};
                for(std::size_t i=0u;i<loop->objlist.size();++i) {
                    const auto* edge=dynamic_cast<const DRW_Line*>(
                        loop->objlist[i].get());
                    if(edge==nullptr||edge->basePoint.x!=starts[i].x
                        ||edge->basePoint.y!=starts[i].y
                        ||edge->secPoint.x!=ends[i].x
                        ||edge->secPoint.y!=ends[i].y)return false;
                }
                return true;
            }
            if(entityType==DRW::TOLERANCE) {
                const auto* typed=dynamic_cast<const DRW_Tolerance*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Tolerance)
                    &&typed->parentHandle==targetOwner
                    &&typed->dimStyleName=="STANDARD"
                    &&typed->text=="POSITION_TOLERANCE"
                    &&typed->insertionPoint.x==12.25
                    &&typed->insertionPoint.y==-7.5
                    &&typed->insertionPoint.z==3.0
                    &&typed->extPoint.x==0.0&&typed->extPoint.y==0.0
                    &&typed->extPoint.z==1.0
                    &&typed->xAxisDirectionVector.x==1.0
                    &&typed->xAxisDirectionVector.y==0.0
                    &&typed->xAxisDirectionVector.z==0.0;
            }
            if(entityType==DRW::LEADER) {
                const auto* typed=dynamic_cast<const DRW_Leader*>(entity);
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_Leader)
                    ||typed->parentHandle!=targetOwner
                    ||typed->style!="STANDARD"||typed->arrow!=1
                    ||typed->leadertype!=0||typed->flag!=3
                    ||typed->hookline!=1||typed->hookflag!=0
                    ||typed->textheight!=2.0||typed->textwidth!=4.0
                    ||typed->vertnum!=2||typed->color!=2
                    ||typed->coloruse!=7||typed->annotHandle!=0u
                    ||typed->vertexlist.size()!=2u
                    ||typed->extrusionPoint.x!=0.0
                    ||typed->extrusionPoint.y!=0.6
                    ||typed->extrusionPoint.z!=0.8
                    ||typed->horizdir.x!=0.0||typed->horizdir.y!=1.0
                    ||typed->horizdir.z!=0.0)return false;
                const std::array<DRW_Coord,2> expected{{
                    DRW_Coord(1.0,2.0,3.0),DRW_Coord(4.0,6.0,0.0)}};
                for(std::size_t i=0u;i<expected.size();++i) {
                    if(typed->vertexlist[i]==nullptr
                        ||typed->vertexlist[i]->x!=expected[i].x
                        ||typed->vertexlist[i]->y!=expected[i].y
                        ||typed->vertexlist[i]->z!=expected[i].z)return false;
                }
                return true;
            }
            if(entityType==DRW::MTEXT) {
                const auto* typed=dynamic_cast<const DRW_MText*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_MText)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==12.5&&typed->basePoint.y==-3.0
                    &&typed->basePoint.z==4.25&&typed->height==2.5
                    &&typed->widthscale==18.0
                    &&typed->text=="TARGET-MTEXT"
                    &&typed->style=="STANDARD"&&typed->angle==30.0
                    &&typed->textgen==1
                    &&typed->alignH==DRW_Text::HCenter
                    &&typed->alignV
                        ==static_cast<DRW_Text::VAlign>(DRW_MText::TopLeft)
                    &&typed->interlin==1.0&&typed->linespacingStyle==1
                    &&typed->extPoint.x==0.0&&typed->extPoint.y==0.0
                    &&typed->extPoint.z==1.0;
            }
            if(entityType==DRW::ELLIPSE) {
                const auto* typed=dynamic_cast<const DRW_Ellipse*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Ellipse)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==50.0&&typed->basePoint.y==60.0
                    &&typed->basePoint.z==7.0&&typed->secPoint.x==8.0
                    &&typed->secPoint.y==0.0&&typed->secPoint.z==0.0
                    &&typed->ratio==0.5&&typed->staparam==0.0
                    &&std::abs(typed->endparam-ellipseTurn)<=1.0e-12;
            }
            if(entityType==DRW::SPLINE) {
                const auto* typed=dynamic_cast<const DRW_Spline*>(entity);
                const std::array<DRW_Coord,4> expected{{
                    DRW_Coord(0.0,0.0,0.0),DRW_Coord(1.0,2.0,3.0),
                    DRW_Coord(3.0,2.0,1.0),DRW_Coord(4.0,0.0,0.0)}};
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_Spline)
                    ||typed->parentHandle!=targetOwner||typed->flags!=0
                    ||typed->degree!=3||typed->nknots!=8
                    ||typed->ncontrol!=4||typed->nfit!=0
                    ||typed->tolknot!=1.0e-7
                    ||typed->tolcontrol!=1.0e-7
                    ||typed->tolfit!=1.0e-7
                    ||typed->knotslist
                        !=std::vector<double>{0.0,0.0,0.0,0.0,1.0,1.0,1.0,1.0}
                    ||typed->controllist.size()!=expected.size()
                    ||!typed->fitlist.empty())return false;
                for(std::size_t i=0u;i<expected.size();++i) {
                    const auto& point=typed->controllist[i];
                    if(point==nullptr||point->x!=expected[i].x
                        ||point->y!=expected[i].y
                        ||point->z!=expected[i].z)return false;
                }
                return true;
            }
            if(entityType==DRW::HELIX) {
                const auto* typed=dynamic_cast<const DRW_Helix*>(entity);
                const std::array<DRW_Coord,4> expected{{
                    DRW_Coord(0.0,0.0,0.0),DRW_Coord(1.0,2.0,3.0),
                    DRW_Coord(3.0,2.0,1.0),DRW_Coord(4.0,0.0,0.0)}};
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_Helix)
                    ||typed->parentHandle!=targetOwner||typed->flags!=0
                    ||typed->degree!=3||typed->nknots!=8
                    ||typed->ncontrol!=4||typed->nfit!=0
                    ||typed->tolknot!=1.0e-6
                    ||typed->tolcontrol!=1.0e-6
                    ||typed->tolfit!=1.0e-6
                    ||typed->knotslist
                        !=std::vector<double>{0.0,0.0,0.0,0.0,1.0,1.0,1.0,1.0}
                    ||typed->controllist.size()!=expected.size()
                    ||!typed->fitlist.empty()
                    ||typed->m_majorVersion!=1||typed->m_maintVersion!=0
                    ||typed->axisBasePt.x!=0.0||typed->axisBasePt.y!=0.0
                    ||typed->axisBasePt.z!=0.0||typed->startPt.x!=1.0
                    ||typed->startPt.y!=0.0||typed->startPt.z!=0.0
                    ||typed->axisVector.x!=0.0||typed->axisVector.y!=0.0
                    ||typed->axisVector.z!=1.0||typed->radius!=1.0
                    ||typed->turns!=2.0||typed->turnHeight!=1.5
                    ||!typed->handedness||typed->constraintType!=1u)
                    return false;
                for(std::size_t i=0u;i<expected.size();++i) {
                    const auto& point=typed->controllist[i];
                    if(point==nullptr||point->x!=expected[i].x
                        ||point->y!=expected[i].y
                        ||point->z!=expected[i].z)return false;
                }
                return true;
            }
            if(entityType==DRW::POINT) {
                const auto* typed=dynamic_cast<const DRW_Point*>(entity);
                return typed!=nullptr&&typeid(*typed)==typeid(DRW_Point)
                    &&typed->parentHandle==targetOwner
                    &&typed->basePoint.x==50.0&&typed->basePoint.y==60.0
                    &&typed->basePoint.z==7.0&&typed->thickness==0.0
                    &&typed->extPoint.x==0.0&&typed->extPoint.y==0.0
                    &&typed->extPoint.z==1.0&&typed->xAxisAngle==0.0;
            }
            if(entityType==DRW::LWPOLYLINE) {
                const auto* typed=dynamic_cast<const DRW_LWPolyline*>(entity);
                const std::array<DRW_Coord,3> expected{{
                    DRW_Coord(1.0,2.0,0.0),DRW_Coord(5.0,2.0,0.0),
                    DRW_Coord(3.0,7.0,0.0)}};
                const std::array<double,3> startWidths{{0.5,0.25,0.75}};
                const std::array<double,3> endWidths{{0.75,0.5,0.25}};
                const std::array<double,3> bulges{{0.25,-0.375,0.5}};
                const std::array<int,3> identifiers{{3,5,7}};
                if(typed==nullptr||typeid(*typed)!=typeid(DRW_LWPolyline)
                    ||typed->parentHandle!=targetOwner||typed->flags!=1
                    ||typed->vertexnum!=3||typed->vertlist.size()!=3u
                    ||typed->elevation!=4.0||typed->width!=0.0
                    ||typed->thickness!=0.0||typed->extPoint.x!=0.0
                    ||typed->extPoint.y!=0.0||typed->extPoint.z!=1.0)
                    return false;
                for(std::size_t i=0u;i<expected.size();++i) {
                    const auto& vertex=typed->vertlist[i];
                    if(vertex==nullptr||vertex->x!=expected[i].x
                        ||vertex->y!=expected[i].y
                        ||vertex->stawidth!=startWidths[i]
                        ||vertex->endwidth!=endWidths[i]
                        ||vertex->bulge!=bulges[i]
                        ||vertex->identifier!=identifiers[i])return false;
                }
                return true;
            }
            const auto* typed=dynamic_cast<const DRW_3Dface*>(entity);
            return typed!=nullptr&&typeid(*typed)==typeid(DRW_3Dface)
                &&typed->parentHandle==targetOwner
                &&typed->basePoint.x==1.0&&typed->basePoint.y==2.0
                &&typed->basePoint.z==3.0&&typed->secPoint.x==4.0
                &&typed->secPoint.y==2.0&&typed->secPoint.z==6.0
                &&typed->thirdPoint.x==4.0&&typed->thirdPoint.y==5.0
                &&typed->thirdPoint.z==9.0&&typed->fourPoint.x==1.0
                &&typed->fourPoint.y==5.0&&typed->fourPoint.z==6.0
                &&typed->invisibleflag==5&&typed->thickness==0.0;
        };
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            const bool sourceWritten=write(input,makeSource(sourceBinary),
                                           sourceBinary,"AC1027");
            const bool sourceProved=sourceWritten
                &&singleGeometryEntityProviderProof(input,sourceBinary,false,
                    targetBlock,entityType,insertBlockName,multiInsert);
            const bool sourceImported=sourceProved
                &&adapter.fileImport(input.string(),&data,false);
            if(!sourceWritten||!sourceProved||!sourceImported) {
                std::cerr<<entityName<<" XDATA source setup failed: "
                         <<inNamedBlock<<' '<<sourceBinary<<' '
                         <<outputBinary<<" written="<<sourceWritten
                         <<" proof="<<sourceProved
                         <<" imported="<<sourceImported<<'\n';return false;
            }
            dx_ifaceBlock* container=inNamedBlock?authorityBlock(data):data.mBlock;
            if(container==nullptr)return false;
            const auto sourceEntity=std::find_if(
                container->ent.begin(),container->ent.end(),
                [&](const DRW_Entity* entity) {
                    return entity!=nullptr&&entity->eType==entityType
                        &&entity->handle==targetEntityHandle;
                });
            const bool sourceGeometryMatches=sourceEntity!=container->ent.end()
                &&typedGeometryMatches(*sourceEntity);
            const bool sourceOriginBound=sourceEntity!=container->ent.end()
                &&DxIfaceMaterialReferenceTestAccess::
                    mlineXdataEntitySourceBound(adapter,data,targetEntityHandle,
                        targetOwner,inNamedBlock,entityType,targetBlockRecord);
            if(sourceEntity==container->ent.end()||!sourceGeometryMatches
                ||!sourceOriginBound) {
                std::cerr<<entityName<<" XDATA typed source identity failed: "
                         <<inNamedBlock<<' '<<sourceBinary<<' '
                         <<outputBinary<<" found="
                         <<(sourceEntity!=container->ent.end())
                         <<" geometry="<<sourceGeometryMatches
                         <<" sourceOrigin="<<sourceOriginBound;
                if(sourceEntity!=container->ent.end()) {
                    const DRW_Entity* entity=*sourceEntity;
                    std::cerr<<" handle="<<entity->handle<<" owner="
                        <<entity->parentHandle<<" type="<<entity->eType;
                    const auto* line=dynamic_cast<const DRW_Line*>(entity);
                    if(line!=nullptr)std::cerr<<" base=("<<line->basePoint.x
                        <<','<<line->basePoint.y<<','<<line->basePoint.z
                        <<") direction=("<<line->secPoint.x<<','
                        <<line->secPoint.y<<','<<line->secPoint.z<<')';
                }
                std::cerr<<'\n';return false;
            }
            const std::vector<std::uint32_t> targetHandles{targetEntityHandle};
            const auto outputProof=[&]() {
                if(!adapter.fileExport(output.string(),DRW::AC1027,
                                       outputBinary,&data,false,true)) {
                    std::cerr<<entityName<<" XDATA export stage failed\n";
                    return false;
                }
                if(!singleGeometryEntityProviderProof(output,outputBinary,
                        true,targetBlock,entityType,insertBlockName,multiInsert)) {
                    std::cerr<<entityName<<" XDATA physical/typed proof failed\n";
                    return false;
                }
                if(!DxIfaceMaterialReferenceTestAccess::
                        mlineLinetypeProofBound(adapter,0x103u)) {
                    std::cerr<<entityName<<" XDATA LTYPE proof failed\n";
                    return false;
                }
                if(!DxIfaceMaterialReferenceTestAccess::
                        mlineLinetypeEntityProofBound(adapter,0x103u,
                            targetHandles,inNamedBlock,entityType,
                            targetBlockRecord)) {
                    std::cerr<<entityName<<" XDATA target join proof failed\n";
                    return false;
                }
                return true;
            };
            if(!outputProof()) {
                std::cerr<<entityName<<" XDATA output/readback failed: "
                         <<inNamedBlock<<' '<<sourceBinary<<' '
                         <<outputBinary<<'\n';return false;
            }
            ++profiles;++readbacks;
            DRW_Entity* retained=*sourceEntity;
            const auto restoreOffset=static_cast<std::size_t>(
                std::distance(container->ent.begin(),sourceEntity));
            container->ent.erase(sourceEntity);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                                  &data,false,true)
                ||!dictionaryVarTransactionControls::
                    keptWithoutTemporary(output)) {
                std::cerr<<entityName<<" XDATA missing-target refusal failed: "
                         <<inNamedBlock<<' '<<sourceBinary<<' '
                         <<outputBinary<<'\n';return false;
            }
            ++refusals;
            auto restore=container->ent.begin();
            std::advance(restore,static_cast<std::ptrdiff_t>(restoreOffset));
            container->ent.insert(restore,retained);
            if(!outputProof()) {
                std::cerr<<entityName<<" XDATA same-adapter retry failed: "
                         <<inNamedBlock<<' '<<sourceBinary<<' '
                         <<outputBinary<<'\n';return false;
            }
            ++retries;++readbacks;
        }
        if(!inNamedBlock) {
            if(entityType==DRW::INSERT) {
                LateXdataInsertNameMutation adapter;dx_data data;
                if(!write(input,makeSource(false),false,"AC1027")
                    ||!adapter.fileImport(input.string(),&data,false)
                    ||!singleGeometryEntityProviderProof(input,false,false,
                        targetBlock,entityType,insertBlockName,multiInsert)
                    ||!DxIfaceMaterialReferenceTestAccess::
                        mlineXdataEntitySourceBound(adapter,data,targetEntityHandle,
                            targetOwner,false,entityType,targetBlockRecord)) {
                    std::cerr<<"ENTITIES INSERT late-name setup failed\n";
                    return false;
                }
                sentinel(output);
                if(adapter.fileExport(output.string(),DRW::AC1027,false,
                                      &data,false,true)
                    ||!adapter.mutated
                    ||!dictionaryVarTransactionControls::
                        keptWithoutTemporary(output)) {
                    std::cerr<<"ENTITIES INSERT late-name refusal failed\n";
                    return false;
                }
                ++refusals;adapter.armed=false;
                for(DRW_Entity* entity:data.mBlock->ent) {
                    if(entity==nullptr||entity->handle!=targetEntityHandle)continue;
                    auto* insert=dynamic_cast<DRW_Insert*>(entity);
                    if(insert==nullptr)return false;
                    insert->name="AuthorityBlock";break;
                }
                const std::vector<std::uint32_t> targetHandles{targetEntityHandle};
                if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                                       &data,false,true)
                    ||!singleGeometryEntityProviderProof(output,false,true,
                        targetBlock,entityType,insertBlockName,multiInsert)
                    ||!DxIfaceMaterialReferenceTestAccess::
                        mlineLinetypeProofBound(adapter,0x103u)
                    ||!DxIfaceMaterialReferenceTestAccess::
                        mlineLinetypeEntityProofBound(adapter,0x103u,
                            targetHandles,false,entityType,targetBlockRecord)) {
                    std::cerr<<"ENTITIES INSERT late-name retry failed\n";
                    return false;
                }
                ++retries;++readbacks;
            } else {
            LateXdataEntityMutation adapter;dx_data data;
            adapter.sourceHandle=targetEntityHandle;
            if(!write(input,makeSource(false),false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||!singleGeometryEntityProviderProof(input,false,false,
                    targetBlock,entityType,insertBlockName,multiInsert)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineXdataEntitySourceBound(adapter,data,targetEntityHandle,
                        targetOwner,false,entityType,targetBlockRecord)) {
                std::cerr<<"ENTITIES "<<entityName
                         <<" late-mutation setup failed\n";
                return false;
            }
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,false,
                                  &data,false,true)
                ||!adapter.mutated
                ||!dictionaryVarTransactionControls::
                    keptWithoutTemporary(output)) {
                std::cerr<<"ENTITIES "<<entityName
                         <<" late-mutation refusal failed\n";
                return false;
            }
            ++refusals;adapter.armed=false;
            for(DRW_Entity* entity:data.mBlock->ent)
                if(entity!=nullptr&&entity->handle==0xA901u) {
                    entity->handle=targetEntityHandle;break;
                }
            const std::vector<std::uint32_t> targetHandles{targetEntityHandle};
            if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                                   &data,false,true)
                ||!singleGeometryEntityProviderProof(output,false,true,
                    targetBlock,entityType,insertBlockName,multiInsert)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeProofBound(adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeEntityProofBound(adapter,0x103u,
                        targetHandles,false,entityType,targetBlockRecord)) {
                std::cerr<<"ENTITIES "<<entityName
                         <<" late-mutation retry failed\n";
                return false;
            }
            ++retries;++readbacks;
            }
        } else if(entityType==DRW::INSERT) {
            LateBlockXdataInsertNameMutation adapter;
            dx_data data;
            adapter.sourceHandle=targetEntityHandle;
            if(!write(input,makeSource(false),false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||!singleGeometryEntityProviderProof(input,false,false,
                    targetBlock,entityType,insertBlockName,multiInsert)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineXdataEntitySourceBound(adapter,data,targetEntityHandle,
                        targetOwner,true,entityType,targetBlockRecord)) {
                std::cerr<<"BLOCKS INSERT late-name source setup failed\n";
                return false;
            }
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,false,
                                  &data,false,true)
                ||!adapter.mutated
                ||!dictionaryVarTransactionControls::
                    keptWithoutTemporary(output)) {
                std::cerr<<"BLOCKS INSERT late-name refusal failed\n";
                return false;
            }
            ++refusals;adapter.armed=false;
            auto* block=authorityBlock(data);
            if(block==nullptr)return false;
            bool restored=false;
            for(DRW_Entity* entity:block->ent) {
                if(entity==nullptr||entity->handle!=targetEntityHandle)continue;
                auto* insert=dynamic_cast<DRW_Insert*>(entity);
                if(insert==nullptr)return false;
                insert->name=std::string(insertBlockName);
                restored=true;break;
            }
            const std::vector<std::uint32_t> targetHandles{targetEntityHandle};
            if(!restored
                ||!adapter.fileExport(output.string(),DRW::AC1027,false,
                                      &data,false,true)
                ||!singleGeometryEntityProviderProof(output,false,true,
                    targetBlock,entityType,insertBlockName,multiInsert)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeProofBound(adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeEntityProofBound(adapter,0x103u,
                        targetHandles,true,entityType,targetBlockRecord)) {
                std::cerr<<"BLOCKS INSERT late-name retry failed\n";
                return false;
            }
            ++retries;++readbacks;
        } else {
            LateBlockXdataLineMutation adapter{
                "AuthorityBlock",targetEntityHandle,0xA901u,entityType};
            dx_data data;
            if(!write(input,makeSource(false),false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||!singleGeometryEntityProviderProof(input,false,false,
                    targetBlock,entityType,insertBlockName,multiInsert)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineXdataEntitySourceBound(adapter,data,targetEntityHandle,
                        targetOwner,true,entityType,targetBlockRecord)) {
                std::cerr<<"BLOCKS "<<entityName
                         <<" late-mutation setup failed\n";
                return false;
            }
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,false,
                                  &data,false,true)
                ||!adapter.mutated
                ||!dictionaryVarTransactionControls::
                    keptWithoutTemporary(output)) {
                std::cerr<<"BLOCKS "<<entityName
                         <<" late-mutation refusal failed\n";
                return false;
            }
            ++refusals;adapter.armed=false;
            auto* block=authorityBlock(data);
            if(block==nullptr)return false;
            for(DRW_Entity* entity:block->ent)
                if(entity!=nullptr&&entity->handle==0xA901u) {
                    entity->handle=targetEntityHandle;break;
                }
            const std::vector<std::uint32_t> targetHandles{targetEntityHandle};
            if(!adapter.fileExport(output.string(),DRW::AC1027,false,
                                   &data,false,true)
                ||!singleGeometryEntityProviderProof(output,false,true,
                    targetBlock,entityType,insertBlockName,multiInsert)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeProofBound(adapter,0x103u)
                ||!DxIfaceMaterialReferenceTestAccess::
                    mlineLinetypeEntityProofBound(adapter,0x103u,
                        targetHandles,true,entityType,targetBlockRecord)) {
                std::cerr<<"BLOCKS "<<entityName
                         <<" late-mutation retry failed\n";
                return false;
            }
            ++retries;++readbacks;
        }
        return true;
    };
    for(const DRW::ETYPE entityType:{
            DRW::POLYLINE,
            DRW::TEXT,DRW::MTEXT,DRW::LEADER,DRW::TOLERANCE,
            DRW::THREEDLINE,DRW::MESH,DRW::HATCH,DRW::MPOLYGON,
            DRW::ELLIPSE,DRW::SPLINE,DRW::HELIX,
            DRW::POINT,DRW::E3DFACE,
            DRW::LWPOLYLINE,DRW::RAY,DRW::XLINE,DRW::DXF_TRACE,
            DRW::SOLID})
        if(!runGeometrySection(entityType,false)
            ||!runGeometrySection(entityType,true))return false;
    if(!runGeometrySection(DRW::VIEWPORT,false)
        ||!runGeometrySection(DRW::VIEWPORT,true)
        ||!runGeometrySection(DRW::WIPEOUT,false)
        ||!runGeometrySection(DRW::WIPEOUT,true)
        ||!runGeometrySection(DRW::ATTDEF,false)
        ||!runGeometrySection(DRW::ATTDEF,true))return false;
    if(!runGeometrySection(DRW::INSERT,false)
        ||!runGeometrySection(DRW::INSERT,true)
        ||!runGeometrySection(DRW::INSERT,false,true)
        ||!runGeometrySection(DRW::INSERT,true,true))return false;
    std::error_code error;std::filesystem::remove_all(dir,error);
    std::cout<<"MLINE LTYPE APPID/XDATA profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; retries="<<retries<<'\n';
    return profiles==452u&&readbacks==1038u&&refusals==586u&&retries==586u;
}
}
}

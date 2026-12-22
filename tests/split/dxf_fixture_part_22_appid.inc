namespace {
namespace mlineLtypeAppIdXdataControls {
bool runMlineAppIdProviderCountProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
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
    return true;
}

bool runMlineAppIdNestedBinaryProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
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
    return true;
}

bool runMlineAppIdChunkLayerProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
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
    return true;
}

bool runMlineAppIdLateMutationProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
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
        constexpr std::size_t manyProviderCount=16u;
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
    return true;
}

bool runMlineAppIdProfiles(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
    if (!runMlineAppIdProviderCountProfiles(input, output, profiles,
                                            readbacks, refusals, retries))
        return false;
    if (!runMlineAppIdNestedBinaryProfiles(input, output, profiles,
                                          readbacks, refusals, retries))
        return false;
    if (!runMlineAppIdChunkLayerProfiles(input, output, profiles,
                                        readbacks, refusals, retries))
        return false;
    return runMlineAppIdLateMutationProfiles(input, output, profiles,
                                             readbacks, refusals, retries);
}
}
}

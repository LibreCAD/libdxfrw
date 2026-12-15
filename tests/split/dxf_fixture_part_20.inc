namespace {
namespace mlineLtypeAppIdXdataControls {
Tags sourceWithManyPairs(bool binary,std::size_t count) {
    if(count<8u||count>2048u)
        throw std::runtime_error("many-pair LTYPE APPID count outside test generator range");
    auto fields=sourceWithEightPairs(binary);
    for(std::size_t index=9u;index<=count;++index) {
        std::size_t appTable=fields.size(),appEnd=fields.size();
        std::string tableHandle;bool tableCount=false;
        for(std::size_t i=0u;i+1u<fields.size();++i) {
            if(fields[i]!=std::make_pair(0,std::string("TABLE"))
                ||fields[i+1u]!=std::make_pair(2,std::string("APPID")))continue;
            appTable=i;bool header=true;
            for(std::size_t j=i+2u;j<fields.size();++j) {
                if(fields[j].first==0) {
                    if(fields[j]==std::make_pair(0,std::string("ENDTAB"))) {
                        appEnd=j;break;
                    }
                    header=false;continue;
                }
                if(header&&fields[j].first==5)tableHandle=fields[j].second;
                if(header&&fields[j].first==70) {
                    fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
                    tableCount=true;
                }
            }
            break;
        }
        if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty()
            ||!tableCount)
            throw std::runtime_error("many-pair LTYPE APPID table missing");
        const auto provider=indexedAppIdPair(index);
        std::ostringstream handle;
        handle<<std::uppercase<<std::hex<<indexedAppIdHandle(index);
        const Tags record{{0,"APPID"},{5,handle.str()},{330,tableHandle},
            {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
            {2,provider.first},{70,"0"}};
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
            record.begin(),record.end());
        const auto previous=indexedAppIdPair(index-1u);
        const Tags previousPair{{1001,previous.first},{1000,previous.second}};
        const auto pair=std::search(fields.begin(),fields.end(),
            previousPair.begin(),previousPair.end());
        if(pair==fields.end())
            throw std::runtime_error("previous LTYPE APPID XDATA pair missing");
        const auto after=pair+static_cast<std::ptrdiff_t>(previousPair.size());
        fields.insert(after,{{1001,provider.first},{1000,provider.second}});
    }
    return fields;
}

Tags sourceWithNestedXdata(bool binary) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("nested LTYPE XDATA source pair missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    const Tags nested{{1001,appName},{1002,"{"},{1000,payload},{1002,"}"}};
    fields.insert(at,nested.begin(),nested.end());
    return fields;
}

Tags sourceWithSignedShortXdata(bool binary) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("signed-short LTYPE XDATA source pair missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    const Tags typed{{1001,appName},{1070,"-1234"}};
    fields.insert(at,typed.begin(),typed.end());
    return fields;
}

Tags sourceWithSignedLongXdata(bool binary) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("signed-long LTYPE XDATA source pair missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    const Tags typed{{1001,appName},{1071,"-123456789"}};
    fields.insert(at,typed.begin(),typed.end());
    return fields;
}

Tags sourceWithDoubleXdata(bool binary) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("double LTYPE XDATA source pair missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    const Tags typed{{1001,appName},{1040,"-12.5"},{1041,"2.75"},{1042,"1.5"}};
    fields.insert(at,typed.begin(),typed.end());
    return fields;
}

Tags sourceWithBinaryXdataChunks(bool binary,const std::vector<std::string>& chunks) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("binary LTYPE XDATA source pair missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    Tags typed{{1001,appName}};
    for(const auto& chunk:chunks)typed.emplace_back(1004,chunk);
    fields.insert(at,typed.begin(),typed.end());
    return fields;
}

Tags sourceWithBinaryXdata(bool binary) {
    return sourceWithBinaryXdataChunks(binary,{"00A57FFF1234CDEF"});
}

Tags sourceWithLayerNameXdata(bool binary) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("layer-name LTYPE XDATA source pair missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    const Tags typed{{1001,appName},{1003,"0"},{1000,payload}};
    fields.insert(at,typed.begin(),typed.end());
    return fields;
}

Tags sourceWithTwoLayerNamesXdata(bool binary) {
    auto fields=sourceWithLayerNameXdata(binary);
    std::size_t layerBegin=fields.size(),layerEnd=fields.size();
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]!=std::make_pair(0,std::string("TABLE"))
            ||fields[i+1u]!=std::make_pair(2,std::string("LAYER")))continue;
        layerBegin=i;
        bool header=true;
        for(std::size_t j=i+2u;j<fields.size();++j) {
            if(fields[j].first==0) {
                if(fields[j]==std::make_pair(0,std::string("ENDTAB"))) {layerEnd=j;break;}
                header=false;continue;
            }
            if(header&&fields[j].first==70) {
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
            }
        }
        break;
    }
    if(layerBegin==fields.size()||layerEnd==fields.size())
        throw std::runtime_error("multiple-layer LTYPE XDATA table missing");
    const Tags secondLayer{{0,"LAYER"},{5,"1E2"},{330,"1E0"},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbLayerTableRecord"},
        {2,"MLINE_XDATA_LAYER"},{70,"0"},{62,"3"},{6,"Continuous"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(layerEnd),
        secondLayer.begin(),secondLayer.end());
    const Tags ordinary{{1001,appName},{1003,"0"},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("multiple-layer LTYPE XDATA source fields missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    const Tags typed{{1001,appName},{1003,"0"},{1003,"MLINE_XDATA_LAYER"},{1000,payload}};
    fields.insert(at,typed.begin(),typed.end());
    return fields;
}

Tags sourceWithCoordinateXdata(bool binary) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),ordinary.begin(),ordinary.end());
    if(first==fields.end())throw std::runtime_error("coordinate LTYPE XDATA source pair missing");
    const auto at=fields.erase(first,first+static_cast<std::ptrdiff_t>(ordinary.size()));
    const Tags typed{{1001,appName},
        {1010,"1.25"},{1020,"-2.5"},{1030,"3.75"},
        {1011,"4"},{1021,"5"},{1031,"6"},
        {1012,"-7"},{1022,"-8"},{1032,"-9"},
        {1013,"0.25"},{1023,"0.5"},{1033,"0.75"},
        {1000,payload}};
    fields.insert(at,typed.begin(),typed.end());
    return fields;
}

bool providerXdataProof(const std::filesystem::path& path,bool binary,
                        const std::string& appOwner="9",int expectedAppFlags=0) {
    if(!providerProof(path,binary)) {if(expectedAppFlags==64)std::cerr<<"APPID flag-64 provider proof failed\n";return false;}
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;const mlineStyleAuthorityControls::Row* appProvider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))){if(selected)return false;selected=&row;}
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))){if(appProvider)return false;appProvider=&row;}
    }
    if(!selected||!appProvider) {if(expectedAppFlags==64)std::cerr<<"APPID flag-64 table row missing\n";return false;}
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    if(xdata!=std::vector<std::pair<int,std::string>>{{1001,appName},{1000,payload}}) {if(expectedAppFlags==64)std::cerr<<"APPID flag-64 LTYPE payload mismatch\n";return false;}
    if(expectedAppFlags==64) {
        unsigned referencingEntities=0u;
        for(const auto& row:rows)if(row.type=="MLINE"&&row.section=="ENTITIES") {
            std::vector<std::pair<int,std::string>> fields;
            for(const auto& field:row.fields)if(field.first>=1000)fields.push_back(field);
            if(!fields.empty()) {
                if(fields!=std::vector<std::pair<int,std::string>>{{1001,appName},{1000,payload}}) {std::cerr<<"APPID flag-64 entity payload mismatch id="<<row.id<<" section="<<row.section<<'\n';return false;}
                ++referencingEntities;
            }
        }
        if(referencingEntities!=1u) {std::cerr<<"APPID flag-64 entity count="<<referencingEntities<<" rows="<<rows.size()<<'\n';for(const auto& row:rows)if(row.type=="MLINE")std::cerr<<"  MLINE id="<<row.id<<" section="<<row.section<<'\n';return false;}
    }
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observedCodes;
    for(const auto& field:appProvider->fields)observedCodes.push_back(field.first);
    if(observedCodes!=appCodes){std::cerr<<"LTYPE XDATA APPID codes=";for(const auto code:observedCodes)std::cerr<<code<<',';std::cerr<<'\n';return false;}
    const auto appValue=[&](int code) {
        const auto field=std::find_if(appProvider->fields.begin(),appProvider->fields.end(),[&](const auto& value){return value.first==code;});
        return field==appProvider->fields.end()?std::string{}:field->second;
    };
    std::int64_t appFlags=-1;
    if(!dx_raster_output::integer(appValue(70),appFlags)||appFlags!=expectedAppFlags||appValue(5).empty()
        ||appValue(330)!=appOwner||appValue(2)!=appName) {
        std::cerr<<"LTYPE XDATA APPID values="<<appValue(5)<<','<<appValue(330)<<','<<appValue(2)<<','<<appValue(70)<<'\n';return false;
    }
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)) {if(expectedAppFlags==64)std::cerr<<"APPID flag-64 readback import failed\n";return false;}
    unsigned ltypes=0u,appIds=0u;
    for(const auto& value:actual.lineTypes)if(value.name=="EditDash") {
        if(value.extData.size()!=2u||!value.extData[0]||!value.extData[1]
            ||value.extData[0]->code()!=1001||value.extData[0]->type()!=DRW_Variant::STRING
            ||!value.extData[0]->content.s||*value.extData[0]->content.s!=appName
            ||value.extData[1]->code()!=1000||value.extData[1]->type()!=DRW_Variant::STRING
            ||!value.extData[1]->content.s||*value.extData[1]->content.s!=payload)return false;
        ++ltypes;
    }
    for(const auto& value:actual.appIds)if(value.name==appName) {
        if(value.flags!=expectedAppFlags) {if(expectedAppFlags==64)std::cerr<<"APPID flag-64 readback flags="<<value.flags<<'\n';return false;}
        ++appIds;
    }
    if(expectedAppFlags==64) {
        unsigned entities=0u;
        if(!actual.mBlock) {std::cerr<<"APPID flag-64 readback model block missing\n";return false;}
        for(const auto* entity:actual.mBlock->ent)if(entity&&entity->eType==DRW::MLINE) {
            const auto* mline=dynamic_cast<const DRW_MLine*>(entity);
            if(!mline)return false;
            if(mline->extData.empty())continue;
            if(mline->extData.size()!=2u||!mline->extData[0]||!mline->extData[1]
                ||mline->extData[0]->code()!=1001||mline->extData[0]->type()!=DRW_Variant::STRING
                ||!mline->extData[0]->content.s||*mline->extData[0]->content.s!=appName
                ||mline->extData[1]->code()!=1000||mline->extData[1]->type()!=DRW_Variant::STRING
                ||!mline->extData[1]->content.s||*mline->extData[1]->content.s!=payload) {std::cerr<<"APPID flag-64 readback entity payload mismatch\n";return false;}
            ++entities;
        }
        if(entities!=1u) {std::cerr<<"APPID flag-64 readback entity count="<<entities<<'\n';return false;}
    }
    return ltypes==1u&&appIds==1u;
}

bool runReferencedAppIdFlag64Temporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-ltype-appid-flag64-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,refusals=0u,retries=0u,readbacks=0u;
    const auto fail=[&](int line) {std::cerr<<"MLINE APPID flag profile failure at line "<<line<<"; evidence="<<dir<<'\n';return false;};
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,source(sourceBinary,64),sourceBinary,"AC1027")
            ||!providerXdataProof(input,sourceBinary,"1F0",64)
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto app=std::find_if(data.appIds.begin(),data.appIds.end(),[](const auto& value) {
            return value.handle==appRecordHandle&&value.name==appName;
        });
        if(app==data.appIds.end()||app->flags!=64)return fail(__LINE__);
        sentinel(output);
        const bool exported=adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true);
        const bool outputProven=exported&&providerXdataProof(output,outputBinary,"9",64);
        const bool linetypeBound=outputProven&&DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u);
        const bool appIdBound=linetypeBound&&DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle);
        if(!appIdBound) {
            std::cerr<<"APPID flag-64 stages exported="<<exported<<" output="<<outputProven
                <<" ltype="<<linetypeBound<<" appid="<<appIdBound<<'\n';
            return fail(__LINE__);
        }
        ++profiles;++readbacks;
        app->flags=0;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++refusals;
        app->flags=64;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!providerXdataProof(output,outputBinary,"9",64)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeProofBound(adapter,0x103u)
            ||!DxIfaceMaterialReferenceTestAccess::mlineLinetypeAppIdProofBound(adapter,appRecordHandle))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::error_code ignored;std::filesystem::remove_all(dir,ignored);
    std::cout<<"MLINE-referenced APPID flag 64 profiles="<<profiles
        <<" refusals="<<refusals<<" retries="<<retries<<" readbacks="<<readbacks<<'\n';
    return profiles==4u&&refusals==4u&&retries==4u&&readbacks==8u;
}

bool entityHandleProviderProof(const std::filesystem::path& path,bool binary,
                               bool requireRemap,bool includeStringPayload=false,
                               bool includeSecondEntityHandle=false,
                               bool includeThirdEntityHandle=false,
                               bool includeFourthEntityHandle=false,
                               bool includeFifthEntityHandle=false) {
    if(includeThirdEntityHandle&&!includeSecondEntityHandle)return false;
    if(includeFourthEntityHandle&&!includeThirdEntityHandle)return false;
    if(includeFifthEntityHandle&&!includeFourthEntityHandle)return false;
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;
    const mlineStyleAuthorityControls::Row* appProvider=nullptr;
    std::vector<const mlineStyleAuthorityControls::Row*> lineProviders;
    for(const auto& row:rows) {
        if(row.type=="LTYPE"&&row.section=="TABLES")
            for(const auto& field:row.fields)
                if(field==std::make_pair(2,std::string("EditDash"))) {
                    if(selected)return false;selected=&row;
                }
        if(row.type=="APPID"&&row.section=="TABLES")
            for(const auto& field:row.fields)
                if(field==std::make_pair(2,std::string(appName))) {
                    if(appProvider)return false;appProvider=&row;
                }
        if(row.type=="LINE"&&row.section=="ENTITIES") {
            lineProviders.push_back(&row);
        }
    }
    std::vector<std::string> sourceHandles{referencedLineHandle};
    if(includeSecondEntityHandle)
        sourceHandles.emplace_back(secondReferencedLineHandle);
    if(includeThirdEntityHandle)
        sourceHandles.emplace_back(thirdReferencedLineHandle);
    if(includeFourthEntityHandle)
        sourceHandles.emplace_back(fourthReferencedLineHandle);
    if(includeFifthEntityHandle)
        sourceHandles.emplace_back(fifthReferencedLineHandle);
    if(!selected||!appProvider||selected->id.empty()||appProvider->id.empty()
        ||lineProviders.size()!=sourceHandles.size())return false;
    const auto fieldValue=[](const auto& row,int code) {
        const auto field=std::find_if(row.fields.begin(),row.fields.end(),
            [&](const auto& value){return value.first==code;});
        return field==row.fields.end()?std::string{}:field->second;
    };
    std::vector<std::string> emittedHandles;
    emittedHandles.reserve(sourceHandles.size());
    std::string owner;
    for(const auto& sourceHandle:sourceHandles) {
        const double startX=sourceHandle==referencedLineHandle?1.25
            :sourceHandle==secondReferencedLineHandle?7.5
            :sourceHandle==thirdReferencedLineHandle?13.5
            :sourceHandle==fourthReferencedLineHandle?19.5:25.5;
        const mlineStyleAuthorityControls::Row* matched=nullptr;
        for(const auto* lineProvider:lineProviders) {
            double observedStartX=0.0;
            if(!dx_raster_output::finiteReal(fieldValue(*lineProvider,10),
                                              observedStartX)
                ||observedStartX!=startX)continue;
            if(matched)return false;
            matched=lineProvider;
        }
        if(matched==nullptr||matched->id.empty()||matched->owner.empty()
            ||(!owner.empty()&&owner!=matched->owner)
            ||(requireRemap&&matched->id==sourceHandle)
            ||(!requireRemap&&matched->id!=sourceHandle))return false;
        owner=matched->owner;
        if(std::find(emittedHandles.begin(),emittedHandles.end(),matched->id)
            !=emittedHandles.end())return false;
        emittedHandles.push_back(matched->id);
    }
    const auto xdata=[&](const auto& row) {
        std::vector<std::pair<int,std::string>> result;
        for(const auto& field:row.fields)if(field.first>=1000)result.push_back(field);
        return result;
    };
    std::vector<std::pair<int,std::string>> expectedXdata{{1001,appName}};
    if(includeStringPayload)expectedXdata.emplace_back(1000,payload);
    for(const auto& handle:emittedHandles)expectedXdata.emplace_back(1005,handle);
    if(xdata(*selected)!=expectedXdata)return false;
    std::vector<int> appCodes;
    for(const auto& field:appProvider->fields)appCodes.push_back(field.first);
    if(appCodes!=std::vector<int>{5,330,100,100,2,70})return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    const auto ownerHandle=static_cast<std::uint32_t>(std::stoul(owner,nullptr,16));
    if(actual.mBlock==nullptr)return false;
    unsigned linetypes=0u,lines=0u,owners=0u;
    std::string ownerName;
    for(const auto& record:actual.blockRecords)
        if(record.handle==ownerHandle) {++owners;ownerName=record.name;}
    for(const auto& value:actual.lineTypes)if(value.name=="EditDash") {
        const std::size_t handleIndex=includeStringPayload?2u:1u;
        const std::size_t expectedCount=handleIndex+emittedHandles.size();
        if(value.extData.size()!=expectedCount||!value.extData[0]
            ||value.extData[0]->code()!=1001
            ||value.extData[0]->type()!=DRW_Variant::STRING
            ||!value.extData[0]->content.s
            ||*value.extData[0]->content.s!=appName)return false;
        if(includeStringPayload&&(!value.extData[1]
            ||value.extData[1]->code()!=1000
            ||value.extData[1]->type()!=DRW_Variant::STRING
            ||!value.extData[1]->content.s
            ||*value.extData[1]->content.s!=payload))return false;
        for(std::size_t i=0u;i<emittedHandles.size();++i) {
            const auto* reference=value.extData[handleIndex+i];
            if(reference==nullptr||reference->code()!=1005
                ||reference->type()!=DRW_Variant::STRING
                ||!reference->content.s
                ||std::stoul(*reference->content.s,nullptr,16)
                    !=std::stoul(emittedHandles[i],nullptr,16))return false;
        }
        ++linetypes;
    }
    for(const DRW_Entity* entity:actual.mBlock->ent)
        if(entity!=nullptr&&entity->eType==DRW::LINE)++lines;
    if(linetypes!=1u||lines!=sourceHandles.size()||owners!=1u
        ||ownerName!="*Model_Space")return false;
    for(const auto& handle:emittedHandles) {
        const auto parsedLine=std::find_if(actual.mBlock->ent.begin(),
            actual.mBlock->ent.end(),[&](const DRW_Entity* entity) {
                return entity!=nullptr&&entity->eType==DRW::LINE
                    &&entity->handle==std::stoul(handle,nullptr,16);
            });
        if(parsedLine==actual.mBlock->ent.end()
            ||(*parsedLine)->parentHandle!=ownerHandle)return false;
    }
    return true;
}

bool exactEllipseEndParameter(const std::filesystem::path& path,bool binary,
                              std::string_view expectedSection,
                              std::string_view expectedHandle,
                              std::string_view expectedOwner,
                              double expectedValue) {
    const auto fields=materialBodyControls::wire(path,binary);
    std::ifstream input(path,std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(input)),{});
    std::string section;
    unsigned matches=0u;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i].code==0&&fields[i].text=="SECTION"
            &&i+1u<fields.size()) {
            section=fields[i+1u].text;
            continue;
        }
        if(fields[i].code==0&&fields[i].text=="ENDSEC") {
            section.clear();
            continue;
        }
        if(fields[i].code!=0||fields[i].text!="ELLIPSE"
            ||section!=expectedSection)continue;
        std::string handle,owner;
        const materialBodyControls::Wire* endParameter=nullptr;
        for(std::size_t j=i+1u;j<fields.size()&&fields[j].code!=0;++j) {
            if(fields[j].code==5&&handle.empty())handle=fields[j].text;
            if(fields[j].code==330&&owner.empty())owner=fields[j].text;
            if(fields[j].code==42) {
                if(endParameter!=nullptr)return false;
                endParameter=&fields[j];
            }
        }
        if(handle!=expectedHandle||owner!=expectedOwner)continue;
        if(endParameter==nullptr)return false;
        double actual=0.0;
        if(binary) {
            if(endParameter->value>bytes.size()
                ||bytes.size()-endParameter->value<sizeof(std::uint64_t))
                return false;
            std::uint64_t bits=0u;
            for(unsigned byte=0u;byte<sizeof(bits);++byte)
                bits|=static_cast<std::uint64_t>(
                    static_cast<unsigned char>(bytes[endParameter->value+byte]))
                    <<(byte*8u);
            std::memcpy(&actual,&bits,sizeof(actual));
        } else if(!dx_raster_output::finiteReal(endParameter->text,actual)) {
            return false;
        }
        if(!std::isfinite(actual)||std::abs(actual-expectedValue)>1.0e-12)
            return false;
        ++matches;
    }
    return matches==1u;
}

template<class FieldValue, class RealValue, class IntegerValuesMatch, class TextValuesMatch>
bool validateGeometryEntityProviderSourceLinks(
    const std::vector<mlineStyleAuthorityControls::Row>& rows,
    const mlineStyleAuthorityControls::Row* referencedBlockRecord,
    const mlineStyleAuthorityControls::Row* textStyleTable,
    const mlineStyleAuthorityControls::Row* textStyleRecord,
    const mlineStyleAuthorityControls::Row* app,
    const mlineStyleAuthorityControls::Row* appTable,
    const mlineStyleAuthorityControls::Row* style,
    const mlineStyleAuthorityControls::Row* curve,
    std::string_view insertBlockName, std::string_view targetSection,
    std::string_view sourceCurveHandle, bool requireRemap,
    bool isInsert, bool isText, bool isPolyline,
    const std::string& appName, const std::string& payload,
    const FieldValue& fieldValue, const RealValue& realValue,
    const IntegerValuesMatch& integerValuesMatch,
    const TextValuesMatch& textValuesMatch) {
    if(isInsert) {
        unsigned begins=0u,ends=0u;
        const mlineStyleAuthorityControls::Row* begin=nullptr;
        const mlineStyleAuthorityControls::Row* end=nullptr;
        if(referencedBlockRecord==nullptr||referencedBlockRecord->id.empty())
            return false;
        for(const auto& row:rows) {
            if(row.section!="BLOCKS")continue;
            if(row.type=="BLOCK"&&fieldValue(row,2)==insertBlockName
                &&row.owner==referencedBlockRecord->id) {
                ++begins;begin=&row;
            }
            if(row.type=="ENDBLK"
                &&row.owner==referencedBlockRecord->id) {
                ++ends;end=&row;
            }
        }
        if(begins!=1u||ends!=1u||begin==nullptr||end==nullptr
            ||begin->id.empty()||end->id.empty())return false;
    }
    if(isText) {
        if(textStyleTable==nullptr||textStyleRecord==nullptr
            ||textStyleTable->id.empty()||textStyleRecord->id.empty()
            ||textStyleRecord->owner!=textStyleTable->id
            ||fieldValue(*curve,7)!="XDATA_TARGET_STYLE"
            ||fieldValue(*textStyleRecord,3)!="txt"
            ||fieldValue(*textStyleRecord,4)!=""
            ||!realValue(*textStyleRecord,40,0.0)
            ||!realValue(*textStyleRecord,41,0.8)
            ||!realValue(*textStyleRecord,50,3.0)
            ||!integerValuesMatch(*textStyleRecord,70,{0})
            ||!integerValuesMatch(*textStyleRecord,71,{0})
            ||!realValue(*textStyleRecord,42,2.5))
            return false;
    }
    std::int64_t appFlags=1;
    if(!dx_raster_output::integer(fieldValue(*app,70),appFlags)
        ||appFlags!=0||app->owner!=appTable->id)return false;
    std::vector<std::pair<int,std::string>> physicalXdata;
    for(const auto& field:style->fields)
        if(field.first>=1000)physicalXdata.push_back(field);
    if(physicalXdata!=std::vector<std::pair<int,std::string>>{
            {1001,appName},{1000,payload},{1005,curve->id}})
        return false;
    if(isPolyline) {
        const std::array<std::string_view,3> sourceVertexHandles{{
            "A901","A902","A903"}};
        const std::array<double,3> xs{{1.0,5.0,3.0}};
        const std::array<double,3> ys{{2.0,2.0,7.0}};
        const std::array<double,3> starts{{0.5,0.25,0.75}};
        const std::array<double,3> ends{{0.75,0.5,0.25}};
        const std::array<double,3> bulges{{0.25,-0.375,0.5}};
        const std::array<std::int64_t,3> identifiers{{3,5,7}};
        std::vector<const mlineStyleAuthorityControls::Row*> vertices;
        const mlineStyleAuthorityControls::Row* footer=nullptr;
        for(const auto& row:rows) {
            if(row.section!=targetSection||row.owner!=curve->id)continue;
            if(row.type=="VERTEX")vertices.push_back(&row);
            if(row.type=="SEQEND") {
                if(footer!=nullptr)return false;
                footer=&row;
            }
        }
        if(vertices.size()!=3u||footer==nullptr||footer->id.empty()
            ||fieldValue(*footer,8)!="SEQ_FOOTER"
            ||!integerValuesMatch(*footer,62,{4})
            ||(requireRemap?footer->id=="A904":footer->id!="A904"))
            return false;
        std::set<std::string> childIds;
        for(std::size_t i=0u;i<vertices.size();++i) {
            const auto& row=*vertices[i];
            std::int64_t identifier=0;
            const auto flagsCount=std::count_if(row.fields.begin(),row.fields.end(),
                [](const auto& field){return field.first==70;});
            // Group 70 value 0 is the VERTEX default; the canonical writer
            // omits it. Typed readback below verifies that omission preserves
            // the source meaning.
            const bool defaultFlags=flagsCount==0u
                ||(flagsCount==1u&&integerValuesMatch(row,70,{0}));
            if(row.id.empty()||!childIds.insert(row.id).second
                ||(requireRemap?row.id==sourceVertexHandles[i]
                               :row.id!=sourceVertexHandles[i])
                ||!textValuesMatch(row,100,
                    {"AcDbEntity","AcDbVertex","AcDb2dVertex"})
                ||!realValue(row,10,xs[i])||!realValue(row,20,ys[i])
                ||!realValue(row,30,0.0)
                ||!realValue(row,40,starts[i])
                ||!realValue(row,41,ends[i])
                ||!realValue(row,42,bulges[i])
                ||!dx_raster_output::integer(fieldValue(row,91),identifier)
                ||identifier!=identifiers[i]
                ||!defaultFlags)
                return false;
        }
        if(!childIds.insert(footer->id).second)return false;
    }

    return true;
}

bool singleGeometryEntityProviderProof(const std::filesystem::path& path,
                                    bool binary,bool requireRemap,
                                    std::string_view targetBlock="*Model_Space",
                                    DRW::ETYPE entityType=DRW::CIRCLE,
                                    std::string_view insertBlockName="AuthorityBlock",
                                    bool multiInsert=false) {
    if(!providerProof(path,binary))return false;
    if(entityType!=DRW::POLYLINE
        &&entityType!=DRW::ATTDEF
        &&entityType!=DRW::MPOLYGON&&entityType!=DRW::HATCH
        &&entityType!=DRW::TOLERANCE
        &&entityType!=DRW::LEADER
        &&entityType!=DRW::MTEXT
        &&entityType!=DRW::TEXT&&entityType!=DRW::POINT
        &&entityType!=DRW::LWPOLYLINE
        &&entityType!=DRW::E3DFACE
        &&entityType!=DRW::THREEDLINE
        &&entityType!=DRW::MESH
        &&entityType!=DRW::CIRCLE&&entityType!=DRW::ARC
        &&entityType!=DRW::ELLIPSE&&entityType!=DRW::SPLINE
        &&entityType!=DRW::HELIX&&entityType!=DRW::INSERT
        &&entityType!=DRW::VIEWPORT
        &&entityType!=DRW::RAY&&entityType!=DRW::XLINE
        &&entityType!=DRW::WIPEOUT
        &&entityType!=DRW::DXF_TRACE&&entityType!=DRW::SOLID)return false;
    const bool isPolyline=entityType==DRW::POLYLINE;
    const bool isAttdef=entityType==DRW::ATTDEF;
    const bool isMPolygon=entityType==DRW::MPOLYGON;
    const bool isHatch=entityType==DRW::HATCH;
    const bool isTolerance=entityType==DRW::TOLERANCE;
    const bool isLeader=entityType==DRW::LEADER;
    const bool isMText=entityType==DRW::MTEXT;
    const bool isText=entityType==DRW::TEXT;
    const bool isPoint=entityType==DRW::POINT;
    const bool isLWPolyline=entityType==DRW::LWPOLYLINE;
    const bool isFace=entityType==DRW::E3DFACE;
    const bool is3DLine=entityType==DRW::THREEDLINE;
    const bool isMesh=entityType==DRW::MESH;
    const bool isArc=entityType==DRW::ARC;
    const bool isEllipse=entityType==DRW::ELLIPSE;
    const bool isSpline=entityType==DRW::SPLINE;
    const bool isHelix=entityType==DRW::HELIX;
    const bool isInsert=entityType==DRW::INSERT;
    const bool isViewport=entityType==DRW::VIEWPORT;
    const bool isWipeout=entityType==DRW::WIPEOUT;
    const bool isRay=entityType==DRW::RAY;
    const bool isXline=entityType==DRW::XLINE;
    const bool isTrace=entityType==DRW::DXF_TRACE;
    const bool isSolid=entityType==DRW::SOLID;
    const std::string_view recordName=isPolyline?"POLYLINE":isAttdef?"ATTDEF":isMPolygon?"MPOLYGON":isHatch?"HATCH":isTolerance?"TOLERANCE":isLeader?"LEADER":isMText?"MTEXT":isText?"TEXT":isPoint?"POINT"
        :isLWPolyline?"LWPOLYLINE":isFace?"3DFACE"
        :is3DLine?"3DLINE":isMesh?"MESH":isArc?"ARC":isEllipse?"ELLIPSE":isSpline?"SPLINE"
        :isHelix?"HELIX":isInsert?"INSERT":isViewport?"VIEWPORT":isWipeout?"WIPEOUT":isRay?"RAY"
        :isXline?"XLINE":isTrace?"TRACE":isSolid?"SOLID":"CIRCLE";
    std::string targetBlockKey;
    if(!dx_symbol_output::nameKey(targetBlock,targetBlockKey))return false;
    std::string insertBlockKey;
    if(isInsert&&!dx_symbol_output::nameKey(insertBlockName,insertBlockKey))
        return false;
    const auto targetSection=targetBlockKey=="*model_space"
        ||targetBlockKey=="*paper_space"
        ?std::string_view("ENTITIES"):std::string_view("BLOCKS");
    const std::string_view sourceCurveHandle=isInsert
        ?(targetSection=="ENTITIES"?std::string_view("A902")
                                    :std::string_view("A900"))
        :std::string_view("A900");
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto fieldValue=[](const auto& row,int code) {
        const auto field=std::find_if(row.fields.begin(),row.fields.end(),
            [&](const auto& value){return value.first==code;});
        return field==row.fields.end()?std::string{}:field->second;
    };
    const auto realValue=[&](const auto& row,int code,double expected) {
        double parsed=0.0;
        return dx_raster_output::finiteReal(fieldValue(row,code),parsed)
            &&parsed==expected;
    };
    const auto nearRealValue=[&](const auto& row,int code,double expected) {
        double parsed=0.0;
        return dx_raster_output::finiteReal(fieldValue(row,code),parsed)
            &&std::abs(parsed-expected)<=(binary?1.0e-6:1.0e-12);
    };
    const auto realValuesMatch=[&](const auto& row,int code,
                                   const std::vector<double>& expected) {
        std::vector<double> actual;
        for(const auto& field:row.fields)if(field.first==code) {
            double parsed=0.0;
            if(!dx_raster_output::finiteReal(field.second,parsed))return false;
            actual.push_back(parsed);
        }
        return actual==expected;
    };
    const auto integerValuesMatch=[&](const auto& row,int code,
                                      const std::vector<std::int64_t>& expected) {
        std::vector<std::int64_t> actual;
        for(const auto& field:row.fields)if(field.first==code) {
            std::int64_t parsed=0;
            if(!dx_raster_output::integer(field.second,parsed))return false;
            actual.push_back(parsed);
        }
        return actual==expected;
    };
    const auto textValuesMatch=[&](const auto& row,int code,
                                   const std::vector<std::string>& expected) {
        std::vector<std::string> actual;
        for(const auto& field:row.fields)
            if(field.first==code)actual.push_back(field.second);
        return actual==expected;
    };
    const auto projectedMPolygonPath=[&](const auto& row) {
        // MPOLYGON emits the closed flag before the bulge-present flag.
        const std::array<int,13> codes{{92,73,72,93,10,20,10,20,10,20,10,20,76}};
        const auto path=std::find_if(row.fields.begin(),row.fields.end(),
            [](const auto& field){return field.first==92;});
        return std::distance(path,row.fields.end())>=static_cast<std::ptrdiff_t>(codes.size())
            &&std::equal(codes.begin(),codes.end(),path,
                         [](int code,const auto& field){return code==field.first;});
    };
    const mlineStyleAuthorityControls::Row* style=nullptr;
    const mlineStyleAuthorityControls::Row* app=nullptr;
    const mlineStyleAuthorityControls::Row* appTable=nullptr;
    const mlineStyleAuthorityControls::Row* ownerRecord=nullptr;
    const mlineStyleAuthorityControls::Row* referencedBlockRecord=nullptr;
    const mlineStyleAuthorityControls::Row* textStyleTable=nullptr;
    const mlineStyleAuthorityControls::Row* textStyleRecord=nullptr;
    const mlineStyleAuthorityControls::Row* curve=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE"&&row.section=="TABLES"
            &&fieldValue(row,2)=="EditDash") {
            if(style!=nullptr)return false;
            style=&row;
        }
        if(row.type=="APPID"&&row.section=="TABLES"
            &&fieldValue(row,2)==appName) {
            if(app!=nullptr)return false;
            app=&row;
        }
        if(row.type=="TABLE"&&row.section=="TABLES"
            &&fieldValue(row,2)=="APPID") {
            if(appTable!=nullptr)return false;
            appTable=&row;
        }
        if(row.type=="TABLE"&&row.section=="TABLES"
            &&fieldValue(row,2)=="STYLE") {
            if(textStyleTable!=nullptr)return false;
            textStyleTable=&row;
        }
        if(row.type=="STYLE"&&row.section=="TABLES"
            &&fieldValue(row,2)=="XDATA_TARGET_STYLE") {
            if(textStyleRecord!=nullptr)return false;
            textStyleRecord=&row;
        }
        if(row.type=="BLOCK_RECORD"&&row.section=="TABLES") {
            std::string nameKey;
            if(!dx_symbol_output::nameKey(fieldValue(row,2),nameKey))return false;
            if(nameKey==targetBlockKey) {
                if(ownerRecord!=nullptr)return false;
                ownerRecord=&row;
            }
            if(isInsert&&nameKey==insertBlockKey) {
                if(referencedBlockRecord!=nullptr)return false;
                referencedBlockRecord=&row;
            }
        }
        const double fullTurn=2.0*std::acos(-1.0);
        std::int64_t edgeFlags=0;
        const bool expectedGeometry=isAttdef
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbText",
                                     "AcDbAttributeDefinition"})
                &&fieldValue(row,1)=="TARGET_DEFAULT"
                &&fieldValue(row,2)=="TARGET_TAG"
                &&fieldValue(row,3)=="TARGET_PROMPT"
                &&fieldValue(row,7)=="STANDARD"
                &&realValue(row,10,1.25)&&realValue(row,20,2.5)
                &&realValue(row,30,3.75)&&realValue(row,40,2.5)
                &&integerValuesMatch(row,70,{0})
            :isPolyline
            ?textValuesMatch(row,100,{"AcDbEntity","AcDb2dPolyline"})
                &&integerValuesMatch(row,70,{1})
                &&realValue(row,10,0.0)&&realValue(row,20,0.0)
                &&realValue(row,30,4.0)&&realValue(row,39,0.75)
                &&realValue(row,40,0.25)&&realValue(row,41,0.5)
            :isMPolygon
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbMPolygon"})
                &&fieldValue(row,2)=="SOLID"
                &&integerValuesMatch(row,70,{1})
                &&integerValuesMatch(row,71,{1})
                &&integerValuesMatch(row,91,{1})
                &&integerValuesMatch(row,93,{4})
                &&realValuesMatch(row,10,{0.0,1.0,4.0,4.0,1.0})
                &&realValuesMatch(row,20,{0.0,2.0,2.0,5.0,5.0})
                &&(requireRemap
                    ?projectedMPolygonPath(row)
                        &&integerValuesMatch(row,92,{2})
                        &&integerValuesMatch(row,73,{1})
                        &&integerValuesMatch(row,72,{0})
                        &&realValuesMatch(row,11,{0.0})
                        &&realValuesMatch(row,21,{0.0})
                        &&realValuesMatch(row,42,{})
                        &&integerValuesMatch(row,97,{})
                        &&integerValuesMatch(row,75,{})
                    :integerValuesMatch(row,92,{0})
                        &&integerValuesMatch(row,72,{1,1,1,1})
                        &&realValuesMatch(row,11,{4.0,4.0,1.0,1.0,0.0})
                        &&realValuesMatch(row,21,{2.0,5.0,5.0,2.0,0.0})
                        &&integerValuesMatch(row,97,{0})
                        &&integerValuesMatch(row,75,{0}))
                &&integerValuesMatch(row,76,{1})
                &&integerValuesMatch(row,78,{0})
                &&integerValuesMatch(row,98,{0})
                &&integerValuesMatch(row,99,{0})
                &&realValue(row,210,0.0)&&realValue(row,220,0.0)
                &&realValue(row,230,1.0)
            :isHatch
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbHatch"})
                &&fieldValue(row,2)=="SOLID"
                &&integerValuesMatch(row,70,{1})
                &&integerValuesMatch(row,71,{0})
                &&integerValuesMatch(row,91,{1})
                &&integerValuesMatch(row,92,{0})
                &&integerValuesMatch(row,93,{4})
                &&integerValuesMatch(row,72,{1,1,1,1})
                &&realValuesMatch(row,10,{0.0,1.0,4.0,4.0,1.0})
                &&realValuesMatch(row,20,{0.0,2.0,2.0,5.0,5.0})
                &&realValuesMatch(row,11,{4.0,4.0,1.0,1.0})
                &&realValuesMatch(row,21,{2.0,5.0,5.0,2.0})
                &&integerValuesMatch(row,97,{0})
                &&integerValuesMatch(row,75,{0})
                &&integerValuesMatch(row,76,{1})
                &&integerValuesMatch(row,78,{0})
                &&integerValuesMatch(row,98,{0})
                &&realValue(row,210,0.0)&&realValue(row,220,0.0)
                &&realValue(row,230,1.0)
            :isTolerance
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbFcf"})
                &&fieldValue(row,3)=="STANDARD"
                &&fieldValue(row,1)=="POSITION_TOLERANCE"
                &&realValue(row,10,12.25)&&realValue(row,20,-7.5)
                &&realValue(row,30,3.0)&&realValue(row,210,0.0)
                &&realValue(row,220,0.0)&&realValue(row,230,1.0)
                &&realValue(row,11,1.0)&&realValue(row,21,0.0)
                &&realValue(row,31,0.0)
            :isLeader
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbLeader"})
                &&textValuesMatch(row,3,{"STANDARD"})
                &&integerValuesMatch(row,62,{2})
                &&integerValuesMatch(row,71,{1})
                &&integerValuesMatch(row,72,{0})
                &&integerValuesMatch(row,73,{3})
                &&integerValuesMatch(row,74,{1})
                &&integerValuesMatch(row,75,{0})
                &&integerValuesMatch(row,76,{2})
                &&integerValuesMatch(row,77,{7})
                &&realValue(row,40,2.0)&&realValue(row,41,4.0)
                &&realValuesMatch(row,10,{1.0,4.0})
                &&realValuesMatch(row,20,{2.0,6.0})
                &&realValuesMatch(row,30,{3.0,0.0})
                &&realValue(row,210,0.0)&&realValue(row,220,0.6)
                &&realValue(row,230,0.8)&&realValue(row,211,0.0)
                &&realValue(row,221,1.0)&&realValue(row,231,0.0)
                &&textValuesMatch(row,340,{})
            :isMText
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbMText"})
                &&realValue(row,10,12.5)&&realValue(row,20,-3.0)
                &&realValue(row,30,4.25)&&realValue(row,40,2.5)
                &&realValue(row,41,18.0)
                &&integerValuesMatch(row,71,{1})
                &&integerValuesMatch(row,72,{1})
                &&fieldValue(row,1)=="TARGET-MTEXT"
                &&fieldValue(row,7)=="STANDARD"
                &&realValue(row,50,30.0)
                &&integerValuesMatch(row,73,{1})
                &&realValue(row,44,1.0)
                &&realValue(row,210,0.0)&&realValue(row,220,0.0)
                &&realValue(row,230,1.0)
            :isText
            ?realValue(row,10,1.25)&&realValue(row,20,2.5)
                &&realValue(row,30,3.75)&&realValue(row,40,2.5)
                &&fieldValue(row,1)=="TARGET-TEXT"
                &&realValue(row,50,30.0)&&realValue(row,41,1.25)
                &&realValue(row,51,5.0)
                &&fieldValue(row,7)=="XDATA_TARGET_STYLE"
                &&integerValuesMatch(row,71,{2})
                &&integerValuesMatch(row,72,{2})
                &&realValue(row,11,4.5)&&realValue(row,21,5.5)
                &&realValue(row,31,6.5)&&integerValuesMatch(row,73,{3})
            :isLWPolyline
            ?integerValuesMatch(row,90,{3})
                &&integerValuesMatch(row,70,{1})
                &&realValuesMatch(row,38,{4.0})
                &&realValuesMatch(row,10,{1.0,5.0,3.0})
                &&realValuesMatch(row,20,{2.0,2.0,7.0})
                &&realValuesMatch(row,40,{0.5,0.25,0.75})
                &&realValuesMatch(row,41,{0.75,0.5,0.25})
                &&realValuesMatch(row,42,{0.25,-0.375,0.5})
                &&integerValuesMatch(row,91,{3,5,7})
            :isFace
            ?realValue(row,10,1.0)&&realValue(row,20,2.0)
                &&realValue(row,30,3.0)&&realValue(row,11,4.0)
                &&realValue(row,21,2.0)&&realValue(row,31,6.0)
                &&realValue(row,12,4.0)&&realValue(row,22,5.0)
                &&realValue(row,32,9.0)&&realValue(row,13,1.0)
                &&realValue(row,23,5.0)&&realValue(row,33,6.0)
                &&dx_raster_output::integer(fieldValue(row,70),edgeFlags)
                &&edgeFlags==5
            :is3DLine
            ?realValue(row,10,1.5)&&realValue(row,20,-2.0)
                &&realValue(row,30,3.25)&&realValue(row,11,4.5)
                &&realValue(row,21,5.5)&&realValue(row,31,-6.5)
                &&realValue(row,39,0.75)&&realValue(row,210,0.0)
                &&realValue(row,220,1.0)&&realValue(row,230,0.0)
            :isMesh
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbSubDMesh"})
                &&integerValuesMatch(row,71,{2})
                &&integerValuesMatch(row,72,{1})
                &&integerValuesMatch(row,91,{2})
                &&integerValuesMatch(row,92,{3})
                &&realValuesMatch(row,10,{1.0,4.0,4.0})
                &&realValuesMatch(row,20,{2.0,2.0,5.0})
                &&realValuesMatch(row,30,{3.0,6.0,9.0})
                &&integerValuesMatch(row,93,{4})
                &&integerValuesMatch(row,90,{3,0,1,2,0})
                &&integerValuesMatch(row,94,{0})
                &&integerValuesMatch(row,95,{0})
            :isPoint
            ?realValue(row,10,50.0)&&realValue(row,20,60.0)
                &&realValue(row,30,7.0)
            :isEllipse
            ?realValue(row,10,50.0)&&realValue(row,20,60.0)
                &&realValue(row,30,7.0)&&realValue(row,11,8.0)
                &&realValue(row,21,0.0)&&realValue(row,31,0.0)
                &&realValue(row,40,0.5)&&realValue(row,41,0.0)
                &&nearRealValue(row,42,fullTurn)
            :isSpline
            ?integerValuesMatch(row,70,{0})
                &&integerValuesMatch(row,71,{3})
                &&integerValuesMatch(row,72,{8})
                &&integerValuesMatch(row,73,{4})
                &&integerValuesMatch(row,74,{0})
                &&realValuesMatch(row,40,{0.0,0.0,0.0,0.0,1.0,1.0,1.0,1.0})
                &&realValuesMatch(row,10,{0.0,1.0,3.0,4.0})
                &&realValuesMatch(row,20,{0.0,2.0,2.0,0.0})
                &&realValuesMatch(row,30,{0.0,3.0,1.0,0.0})
                &&nearRealValue(row,42,1.0e-7)
                &&nearRealValue(row,43,1.0e-7)
                &&nearRealValue(row,44,1.0e-7)
            :isInsert
            ?fieldValue(row,2)==insertBlockName
                &&realValue(row,10,3.5)&&realValue(row,20,-2.25)
                &&realValue(row,30,7.75)&&realValue(row,41,2.0)
                &&realValue(row,42,0.5)&&realValue(row,43,1.5)
                &&nearRealValue(row,50,30.0)
                &&textValuesMatch(row,100,{"AcDbEntity",multiInsert
                    ?"AcDbMInsertBlock":"AcDbBlockReference"})
                &&integerValuesMatch(row,70,{multiInsert?2:1})
                &&integerValuesMatch(row,71,{multiInsert?3:1})
                &&realValue(row,44,multiInsert?6.0:0.0)
                &&realValue(row,45,multiInsert?8.0:0.0)
            :isHelix
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbSpline","AcDbHelix"})
                &&integerValuesMatch(row,70,{0})
                &&integerValuesMatch(row,71,{3})
                &&integerValuesMatch(row,72,{8})
                &&integerValuesMatch(row,73,{4})
                &&integerValuesMatch(row,74,{0})
                &&integerValuesMatch(row,90,{1})
                &&integerValuesMatch(row,91,{0})
                &&integerValuesMatch(row,290,{1})
                &&integerValuesMatch(row,280,{1})
                &&realValuesMatch(row,40,{0.0,0.0,0.0,0.0,1.0,1.0,1.0,1.0,1.0})
                &&realValuesMatch(row,41,{2.0})
                &&realValuesMatch(row,42,{1.0e-6,1.5})
                &&realValuesMatch(row,43,{1.0e-6})
                &&realValuesMatch(row,44,{1.0e-6})
                &&realValuesMatch(row,10,{0.0,1.0,3.0,4.0,0.0})
                &&realValuesMatch(row,20,{0.0,2.0,2.0,0.0,0.0})
                &&realValuesMatch(row,30,{0.0,3.0,1.0,0.0,0.0})
                &&realValuesMatch(row,11,{1.0})
                &&realValuesMatch(row,21,{0.0})
                &&realValuesMatch(row,31,{0.0})
                &&realValuesMatch(row,12,{0.0})
                &&realValuesMatch(row,22,{0.0})
                &&realValuesMatch(row,32,{1.0})
            :(isRay||isXline)
            ?textValuesMatch(row,100,{"AcDbEntity",
                isRay?"AcDbRay":"AcDbXline"})
                &&realValuesMatch(row,10,{100.5})
                &&realValuesMatch(row,20,{2.0})
                &&realValuesMatch(row,30,{3.75})
                &&nearRealValue(row,11,0.6)
                &&nearRealValue(row,21,0.0)
                &&nearRealValue(row,31,0.8)
            :(isTrace||isSolid)
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbTrace"})
                &&realValuesMatch(row,10,{1.0})
                &&realValuesMatch(row,20,{2.0})
                &&realValuesMatch(row,30,{3.0})
                &&realValuesMatch(row,11,{4.0})
                &&realValuesMatch(row,21,{2.0})
                &&realValuesMatch(row,31,{3.0})
                &&realValuesMatch(row,12,{4.0})
                &&realValuesMatch(row,22,{5.0})
                &&realValuesMatch(row,32,{3.0})
                &&realValuesMatch(row,13,{1.0})
                &&realValuesMatch(row,23,{5.0})
                &&realValuesMatch(row,33,{3.0})
            :isWipeout
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbWipeout"})
                &&integerValuesMatch(row,90,{0})
                &&realValue(row,10,1.0)&&realValue(row,20,2.0)
                &&realValue(row,30,3.0)&&realValue(row,11,4.0)
                &&realValue(row,21,5.0)&&realValue(row,31,6.0)
                &&realValue(row,12,0.0)&&realValue(row,22,0.0)
                &&realValue(row,32,1.0)&&realValue(row,13,10.0)
                &&realValue(row,23,20.0)
                &&integerValuesMatch(row,71,{2})
                &&integerValuesMatch(row,91,{3})
                &&realValuesMatch(row,14,{0.0,2.0,1.0})
                &&realValuesMatch(row,24,{0.0,0.0,1.0})
                &&integerValuesMatch(row,290,{0})
            :isViewport
            ?textValuesMatch(row,100,{"AcDbEntity","AcDbViewport"})
                &&realValue(row,10,4.0)&&realValue(row,20,5.0)
                &&realValue(row,40,205.0)&&realValue(row,41,156.0)
                &&integerValuesMatch(row,68,{1})
                &&integerValuesMatch(row,69,{42})
                &&realValue(row,12,128.5)&&realValue(row,22,97.5)
                &&realValue(row,16,0.0)&&realValue(row,26,0.0)
                &&realValue(row,36,1.0)&&realValue(row,17,0.0)
                &&realValue(row,27,0.0)&&realValue(row,37,0.0)
                &&realValue(row,45,50.0)
            :realValue(row,10,50.0)&&realValue(row,20,60.0)
                &&realValue(row,30,7.0)&&realValue(row,40,5.0);
        if(isHelix&&row.type=="HELIX"&&row.section==targetSection
            &&!expectedGeometry) {
            std::cerr<<"HELIX physical fields failed:";
            for(const auto& field:row.fields)
                std::cerr<<' '<<field.first<<'='<<field.second;
            std::cerr<<'\n';
        }
        if(row.type==recordName&&row.section==targetSection
            &&expectedGeometry) {
            if(isArc&&(!nearRealValue(row,50,15.0)
                ||!nearRealValue(row,51,75.0)))continue;
            if(curve!=nullptr)return false;
            curve=&row;
        }
    }
    if(style==nullptr||app==nullptr||appTable==nullptr||ownerRecord==nullptr
        ||curve==nullptr||style->id.empty()||app->id.empty()
        ||appTable->id.empty()||ownerRecord->id.empty()||curve->id.empty()
        ||curve->owner!=ownerRecord->id
        ||(requireRemap?curve->id==sourceCurveHandle
                       :curve->id!=sourceCurveHandle)) {
        return false;
    }
    if(!validateGeometryEntityProviderSourceLinks(
            rows, referencedBlockRecord, textStyleTable, textStyleRecord,
            app, appTable, style, curve, insertBlockName, targetSection,
            sourceCurveHandle, requireRemap, isInsert, isText, isPolyline,
            appName, payload, fieldValue, realValue,
            integerValuesMatch, textValuesMatch))
        return false;

    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)
        ||actual.mBlock==nullptr)
        return false;
    const auto ownerHandle=static_cast<std::uint32_t>(
        std::stoul(ownerRecord->id,nullptr,16));
    const auto referencedBlockHandle=isInsert
        ?static_cast<std::uint32_t>(
            std::stoul(referencedBlockRecord->id,nullptr,16)):0u;
    const auto matchesBlockName=[&](std::string_view name) {
        std::string nameKey;
        return dx_symbol_output::nameKey(name,nameKey)
            &&nameKey==targetBlockKey;
    };
    const dx_ifaceBlock* container=nullptr;
    if(targetSection=="ENTITIES") {
        container=actual.mBlock;
    } else {
        for(const auto* block:actual.blocks)
            if(block!=nullptr&&matchesBlockName(block->name)) {
                if(container!=nullptr)return false;
                container=block;
            }
    }
    if(container==nullptr)
        return false;
    unsigned owners=0u,targetEntities=0u,linetypes=0u;
    for(const auto& owner:actual.blockRecords)
        if(owner.handle==ownerHandle&&matchesBlockName(owner.name))++owners;
    const auto typedCurve=std::find_if(container->ent.begin(),
        container->ent.end(),[&](const DRW_Entity* entity) {
            return entity!=nullptr&&entity->eType==entityType
                &&entity->handle==std::stoul(curve->id,nullptr,16);
        });
    if(typedCurve==container->ent.end()) {
        return false;
    }
    if(isAttdef) {
        const auto* typedModel=dynamic_cast<const DRW_Attdef*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Attdef)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->text!="TARGET_DEFAULT"
            ||typedModel->tag!="TARGET_TAG"
            ||typedModel->prompt!="TARGET_PROMPT"
            ||typedModel->style!="STANDARD"
            ||typedModel->basePoint.x!=1.25
            ||typedModel->basePoint.y!=2.5
            ||typedModel->basePoint.z!=3.75
            ||typedModel->height!=2.5||typedModel->attribFlags!=0)
            return false;
    } else if(isWipeout) {
        const auto* typedModel=dynamic_cast<const DRW_Wipeout*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Wipeout)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=1.0||typedModel->basePoint.y!=2.0
            ||typedModel->basePoint.z!=3.0||typedModel->secPoint.x!=4.0
            ||typedModel->secPoint.y!=5.0||typedModel->secPoint.z!=6.0
            ||typedModel->vVector.x!=0.0||typedModel->vVector.y!=0.0
            ||typedModel->vVector.z!=1.0||typedModel->sizeu!=10.0
            ||typedModel->sizev!=20.0||typedModel->m_clipBoundaryType!=2
            ||typedModel->clipPath.size()!=3u
            ||typedModel->clipPath[0].x!=0.0
            ||typedModel->clipPath[0].y!=0.0
            ||typedModel->clipPath[1].x!=2.0
            ||typedModel->clipPath[1].y!=0.0
            ||typedModel->clipPath[2].x!=1.0
            ||typedModel->clipPath[2].y!=1.0
            ||typedModel->brightness!=60||typedModel->contrast!=55
            ||typedModel->fade!=5||typedModel->clip!=1
            ||typedModel->clipMode)return false;
    } else if(isViewport) {
        const auto* typedModel=dynamic_cast<const DRW_Viewport*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Viewport)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=4.0||typedModel->basePoint.y!=5.0
            ||typedModel->pswidth!=205.0||typedModel->psheight!=156.0
            ||typedModel->vpstatus!=1||typedModel->vpID!=42
            ||typedModel->centerPX!=128.5||typedModel->centerPY!=97.5
            ||typedModel->viewDir.x!=0.0||typedModel->viewDir.y!=0.0
            ||typedModel->viewDir.z!=1.0
            ||typedModel->viewTarget.x!=0.0||typedModel->viewTarget.y!=0.0
            ||typedModel->viewTarget.z!=0.0||typedModel->viewHeight!=50.0)
            return false;
    } else if(isPolyline) {
        const auto* typedModel=dynamic_cast<const DRW_Polyline*>(*typedCurve);
        const auto* footer=typedModel?typedModel->seqEndEntity.get():nullptr;
        const std::array<DRW_Coord,3> expected{{
            DRW_Coord(1.0,2.0,0.0),DRW_Coord(5.0,2.0,0.0),
            DRW_Coord(3.0,7.0,0.0)}};
        const std::array<double,3> starts{{0.5,0.25,0.75}};
        const std::array<double,3> ends{{0.75,0.5,0.25}};
        const std::array<double,3> bulges{{0.25,-0.375,0.5}};
        const std::array<int,3> identifiers{{3,5,7}};
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Polyline)
            ||typedModel->parentHandle!=ownerHandle||typedModel->flags!=1
            ||typedModel->basePoint.x!=0.0||typedModel->basePoint.y!=0.0
            ||typedModel->basePoint.z!=4.0||typedModel->thickness!=0.75
            ||typedModel->defstawidth!=0.25||typedModel->defendwidth!=0.5
            ||typedModel->vertlist.size()!=expected.size()
            ||footer==nullptr||typeid(*footer)!=typeid(DRW_SeqEnd)
            ||footer->parentHandle
                !=static_cast<std::uint32_t>(std::stoul(curve->id,nullptr,16))
            ||footer->layer!="SEQ_FOOTER"
            ||footer->color!=4) {
            return false;
        }
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& vertex=typedModel->vertlist[i];
            const auto* value=vertex.get();
            if(value==nullptr||typeid(*value)!=typeid(DRW_Vertex)
                ||value->parentHandle
                    !=static_cast<std::uint32_t>(std::stoul(curve->id,nullptr,16))
                ||value->basePoint.x!=expected[i].x
                ||value->basePoint.y!=expected[i].y
                ||value->basePoint.z!=expected[i].z
                ||value->stawidth!=starts[i]
                ||value->endwidth!=ends[i]
                ||value->bulge!=bulges[i]
                ||value->flags!=0||value->identifier!=identifiers[i]) {
                return false;
            }
        }
    } else if(isInsert) {
        const auto* typedModel=dynamic_cast<const DRW_Insert*>(*typedCurve);
        unsigned targetRecordCount=0u,targetBlockCount=0u;
        for(const auto& record:actual.blockRecords)
            if(record.handle==referencedBlockHandle
                &&record.name==insertBlockName)++targetRecordCount;
        for(const auto* block:actual.blocks)
            if(block!=nullptr
                &&block->parentHandle==referencedBlockHandle
                &&block->name==insertBlockName)++targetBlockCount;
        const double pi=std::acos(-1.0);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Insert)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->name!=insertBlockName
            ||typedModel->basePoint.x!=3.5
            ||typedModel->basePoint.y!=-2.25
            ||typedModel->basePoint.z!=7.75
            ||typedModel->xscale!=2.0||typedModel->yscale!=0.5
            ||typedModel->zscale!=1.5
            ||std::abs(typedModel->angle-pi/6.0)>1.0e-12
            ||typedModel->colcount!=(multiInsert?2:1)
            ||typedModel->rowcount!=(multiInsert?3:1)
            ||typedModel->colspace!=(multiInsert?6.0:0.0)
            ||typedModel->rowspace!=(multiInsert?8.0:0.0)
            ||typedModel->isMInsert()!=multiInsert
            ||!typedModel->attlist.empty()||typedModel->seqEndEntity
            ||targetRecordCount!=1u||targetBlockCount!=1u)
            return false;
    } else if(isMPolygon) {
        const auto* typedModel=dynamic_cast<const DRW_MPolygon*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_MPolygon)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->dxfVersion!=1||typedModel->name!="SOLID"
            ||typedModel->solid!=1||typedModel->associative!=0
            ||typedModel->loopsnum!=1||typedModel->looplist.size()!=1u
            ||typedModel->basePoint.z!=0.0
            ||typedModel->extPoint.x!=0.0||typedModel->extPoint.y!=0.0
            ||typedModel->extPoint.z!=1.0
            ||typedModel->annotatedBoundary!=0
            ||typedModel->fillColorAci!=0||typedModel->fillColorRgb!=-1
            ||!typedModel->fillColorName.empty()
            ||typedModel->xDirX!=0.0||typedModel->xDirY!=0.0
            ||typedModel->hstyle!=0||typedModel->degenerateLoops!=0)return false;
        const auto& loop=typedModel->looplist.front();
        if(!loop||!loop->m_boundaryHandles.empty())return false;
        const std::array<DRW_Coord,4> starts{{
            DRW_Coord(1.0,2.0,0.0),DRW_Coord(4.0,2.0,0.0),
            DRW_Coord(4.0,5.0,0.0),DRW_Coord(1.0,5.0,0.0)}};
        if(requireRemap) {
            if(loop->type!=2||loop->numedges!=0||loop->objlist.size()!=1u)
                return false;
            const auto* polyline=dynamic_cast<const DRW_LWPolyline*>(
                loop->objlist.front().get());
            if(!polyline||polyline->flags!=1||polyline->vertexnum!=4
                ||polyline->vertlist.size()!=starts.size())return false;
            for(std::size_t i=0u;i<starts.size();++i) {
                const auto& vertex=polyline->vertlist[i];
                if(!vertex||vertex->x!=starts[i].x||vertex->y!=starts[i].y
                    ||vertex->bulge!=0.0)return false;
            }
        } else {
            if(loop->type!=0||loop->numedges!=4||loop->objlist.size()!=starts.size())
                return false;
            for(std::size_t i=0u;i<starts.size();++i) {
                const auto& end=starts[(i+1u)%starts.size()];
                const auto* edge=dynamic_cast<const DRW_Line*>(loop->objlist[i].get());
                if(!edge||edge->basePoint.x!=starts[i].x||edge->basePoint.y!=starts[i].y
                    ||edge->secPoint.x!=end.x||edge->secPoint.y!=end.y)return false;
            }
        }
    } else if(isHatch) {
        const auto* typedModel=dynamic_cast<const DRW_Hatch*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Hatch)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->name!="SOLID"||typedModel->solid!=1
            ||typedModel->associative!=0||typedModel->loopsnum!=1
            ||typedModel->looplist.size()!=1u
            ||typedModel->basePoint.z!=0.0
            ||typedModel->extPoint.x!=0.0||typedModel->extPoint.y!=0.0
            ||typedModel->extPoint.z!=1.0)return false;
        const auto& loop=typedModel->looplist.front();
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
    } else if(isTolerance) {
        const auto* typedModel=dynamic_cast<const DRW_Tolerance*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Tolerance)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->dimStyleName!="STANDARD"
            ||typedModel->text!="POSITION_TOLERANCE"
            ||typedModel->insertionPoint.x!=12.25
            ||typedModel->insertionPoint.y!=-7.5
            ||typedModel->insertionPoint.z!=3.0
            ||typedModel->extPoint.x!=0.0||typedModel->extPoint.y!=0.0
            ||typedModel->extPoint.z!=1.0
            ||typedModel->xAxisDirectionVector.x!=1.0
            ||typedModel->xAxisDirectionVector.y!=0.0
            ||typedModel->xAxisDirectionVector.z!=0.0)return false;
    } else if(isLeader) {
        const auto* typedModel=dynamic_cast<const DRW_Leader*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Leader)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->style!="STANDARD"||typedModel->arrow!=1
            ||typedModel->leadertype!=0||typedModel->flag!=3
            ||typedModel->hookline!=1||typedModel->hookflag!=0
            ||typedModel->textheight!=2.0||typedModel->textwidth!=4.0
            ||typedModel->vertnum!=2||typedModel->color!=2
            ||typedModel->coloruse!=7||typedModel->annotHandle!=0u
            ||typedModel->vertexlist.size()!=2u
            ||typedModel->extrusionPoint.x!=0.0
            ||typedModel->extrusionPoint.y!=0.6
            ||typedModel->extrusionPoint.z!=0.8
            ||typedModel->horizdir.x!=0.0||typedModel->horizdir.y!=1.0
            ||typedModel->horizdir.z!=0.0)return false;
        const std::array<DRW_Coord,2> expected{{
            DRW_Coord(1.0,2.0,3.0),DRW_Coord(4.0,6.0,0.0)}};
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& point=typedModel->vertexlist[i];
            if(point==nullptr||point->x!=expected[i].x
                ||point->y!=expected[i].y||point->z!=expected[i].z)
                return false;
        }
    } else if(isMText) {
        const auto* typedModel=dynamic_cast<const DRW_MText*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_MText)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=12.5||typedModel->basePoint.y!=-3.0
            ||typedModel->basePoint.z!=4.25||typedModel->height!=2.5
            ||typedModel->widthscale!=18.0
            ||typedModel->text!="TARGET-MTEXT"
            ||typedModel->style!="STANDARD"||typedModel->angle!=30.0
            ||typedModel->textgen!=1
            ||typedModel->alignH!=DRW_Text::HCenter
            ||typedModel->alignV
                !=static_cast<DRW_Text::VAlign>(DRW_MText::TopLeft)
            ||typedModel->interlin!=1.0||typedModel->linespacingStyle!=1
            ||typedModel->extPoint.x!=0.0||typedModel->extPoint.y!=0.0
            ||typedModel->extPoint.z!=1.0)
            return false;
    } else if(isText) {
        const auto* typedModel=dynamic_cast<const DRW_Text*>(*typedCurve);
        const auto textStyle=std::find_if(actual.textStyles.begin(),
            actual.textStyles.end(),[](const DRW_Textstyle& value) {
                return value.name=="XDATA_TARGET_STYLE";
            });
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Text)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=1.25||typedModel->basePoint.y!=2.5
            ||typedModel->basePoint.z!=3.75||typedModel->secPoint.x!=4.5
            ||typedModel->secPoint.y!=5.5||typedModel->secPoint.z!=6.5
            ||typedModel->height!=2.5||typedModel->text!="TARGET-TEXT"
            ||typedModel->angle!=30.0||typedModel->widthscale!=1.25
            ||typedModel->oblique!=5.0
            ||typedModel->style!="XDATA_TARGET_STYLE"
            ||typedModel->textgen!=2
            ||typedModel->alignH!=DRW_Text::HRight
            ||typedModel->alignV!=DRW_Text::VTop
            ||textStyle==actual.textStyles.end()
            ||textStyle->font!="txt"||textStyle->height!=0.0
            ||textStyle->width!=0.8||textStyle->oblique!=3.0
            ||textStyle->lastHeight!=2.5||textStyle->genFlag!=0)
            return false;
    } else if(isHelix) {
        const auto* typedModel=dynamic_cast<const DRW_Helix*>(*typedCurve);
        const std::array<DRW_Coord,4> expectedControls{{
            DRW_Coord(0.0,0.0,0.0),DRW_Coord(1.0,2.0,3.0),
            DRW_Coord(3.0,2.0,1.0),DRW_Coord(4.0,0.0,0.0)}};
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Helix)
            ||typedModel->parentHandle!=ownerHandle||typedModel->flags!=0
            ||typedModel->degree!=3||typedModel->nknots!=8
            ||typedModel->ncontrol!=4||typedModel->nfit!=0
            ||typedModel->tolknot!=1.0e-6
            ||typedModel->tolcontrol!=1.0e-6
            ||typedModel->tolfit!=1.0e-6
            ||typedModel->knotslist
                !=std::vector<double>{0.0,0.0,0.0,0.0,1.0,1.0,1.0,1.0}
            ||typedModel->controllist.size()!=expectedControls.size()
            ||!typedModel->fitlist.empty()
            ||typedModel->m_majorVersion!=1||typedModel->m_maintVersion!=0
            ||typedModel->axisBasePt.x!=0.0||typedModel->axisBasePt.y!=0.0
            ||typedModel->axisBasePt.z!=0.0||typedModel->startPt.x!=1.0
            ||typedModel->startPt.y!=0.0||typedModel->startPt.z!=0.0
            ||typedModel->axisVector.x!=0.0||typedModel->axisVector.y!=0.0
            ||typedModel->axisVector.z!=1.0||typedModel->radius!=1.0
            ||typedModel->turns!=2.0||typedModel->turnHeight!=1.5
            ||!typedModel->handedness||typedModel->constraintType!=1u)
            return false;
        for(std::size_t i=0u;i<expectedControls.size();++i) {
            const auto& actual=typedModel->controllist[i];
            if(actual==nullptr||actual->x!=expectedControls[i].x
                ||actual->y!=expectedControls[i].y
                ||actual->z!=expectedControls[i].z)return false;
        }
    } else if(isSpline) {
        const auto* typedModel=dynamic_cast<const DRW_Spline*>(*typedCurve);
        const std::array<DRW_Coord,4> expectedControls{{
            DRW_Coord(0.0,0.0,0.0),DRW_Coord(1.0,2.0,3.0),
            DRW_Coord(3.0,2.0,1.0),DRW_Coord(4.0,0.0,0.0)}};
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Spline)
            ||typedModel->parentHandle!=ownerHandle||typedModel->flags!=0
            ||typedModel->degree!=3||typedModel->nknots!=8
            ||typedModel->ncontrol!=4||typedModel->nfit!=0
            ||typedModel->tolknot!=1.0e-7
            ||typedModel->tolcontrol!=1.0e-7
            ||typedModel->tolfit!=1.0e-7
            ||typedModel->knotslist
                !=std::vector<double>{0.0,0.0,0.0,0.0,1.0,1.0,1.0,1.0}
            ||typedModel->controllist.size()!=expectedControls.size()
            ||!typedModel->fitlist.empty())
            return false;
        for(std::size_t i=0u;i<expectedControls.size();++i) {
            const auto& actual=typedModel->controllist[i];
            if(actual==nullptr||actual->x!=expectedControls[i].x
                ||actual->y!=expectedControls[i].y
                ||actual->z!=expectedControls[i].z)return false;
        }
    } else if(isEllipse) {
        const auto* typedModel=dynamic_cast<const DRW_Ellipse*>(*typedCurve);
        const double fullTurn=2.0*std::acos(-1.0);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Ellipse)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=50.0||typedModel->basePoint.y!=60.0
            ||typedModel->basePoint.z!=7.0||typedModel->secPoint.x!=8.0
            ||typedModel->secPoint.y!=0.0||typedModel->secPoint.z!=0.0
            ||typedModel->ratio!=0.5||typedModel->staparam!=0.0
            ||std::abs(typedModel->endparam-fullTurn)>1.0e-12
            ||!exactEllipseEndParameter(path,binary,targetSection,curve->id,
                ownerRecord->id,fullTurn))
            return false;
    } else if(isLWPolyline) {
        const auto* typedModel=dynamic_cast<const DRW_LWPolyline*>(*typedCurve);
        const std::array<DRW_Coord,3> expected{{
            DRW_Coord(1.0,2.0,0.0),DRW_Coord(5.0,2.0,0.0),
            DRW_Coord(3.0,7.0,0.0)}};
        const std::array<double,3> startWidths{{0.5,0.25,0.75}};
        const std::array<double,3> endWidths{{0.75,0.5,0.25}};
        const std::array<double,3> bulges{{0.25,-0.375,0.5}};
        const std::array<int,3> identifiers{{3,5,7}};
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_LWPolyline)
            ||typedModel->parentHandle!=ownerHandle||typedModel->flags!=1
            ||typedModel->vertexnum!=3||typedModel->vertlist.size()!=3u
            ||typedModel->elevation!=4.0||typedModel->width!=0.0
            ||typedModel->thickness!=0.0||typedModel->extPoint.x!=0.0
            ||typedModel->extPoint.y!=0.0||typedModel->extPoint.z!=1.0)
            return false;
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& vertex=typedModel->vertlist[i];
            if(vertex==nullptr||vertex->x!=expected[i].x
                ||vertex->y!=expected[i].y
                ||vertex->stawidth!=startWidths[i]
                ||vertex->endwidth!=endWidths[i]
                ||vertex->bulge!=bulges[i]
                ||vertex->identifier!=identifiers[i])return false;
        }
    } else if(isFace) {
        const auto* typedModel=dynamic_cast<const DRW_3Dface*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_3Dface)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=1.0||typedModel->basePoint.y!=2.0
            ||typedModel->basePoint.z!=3.0||typedModel->secPoint.x!=4.0
            ||typedModel->secPoint.y!=2.0||typedModel->secPoint.z!=6.0
            ||typedModel->thirdPoint.x!=4.0||typedModel->thirdPoint.y!=5.0
            ||typedModel->thirdPoint.z!=9.0||typedModel->fourPoint.x!=1.0
            ||typedModel->fourPoint.y!=5.0||typedModel->fourPoint.z!=6.0
            ||typedModel->invisibleflag!=5||typedModel->thickness!=0.0)
            return false;
    } else if(is3DLine) {
        const auto* typedModel=dynamic_cast<const DRW_3DLine*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_3DLine)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=1.5||typedModel->basePoint.y!=-2.0
            ||typedModel->basePoint.z!=3.25||typedModel->secPoint.x!=4.5
            ||typedModel->secPoint.y!=5.5||typedModel->secPoint.z!=-6.5
            ||typedModel->thickness!=0.75||typedModel->extPoint.x!=0.0
            ||typedModel->extPoint.y!=1.0||typedModel->extPoint.z!=0.0)
            return false;
    } else if(isMesh) {
        const auto* typedModel=dynamic_cast<const DRW_Mesh*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Mesh)
            ||typedModel->parentHandle!=ownerHandle||typedModel->version!=2u
            ||!typedModel->blendCrease||typedModel->subdivisionLevel!=2
            ||typedModel->vertices.size()!=3u
            ||typedModel->faces!=std::vector<std::vector<std::int32_t>>{{0,1,2}}
            ||!typedModel->edges.empty()||!typedModel->creases.empty()
            ||!typedModel->propertyOverrides.empty())
            return false;
        const std::array<DRW_Coord,3> expected{{
            DRW_Coord(1.0,2.0,3.0),DRW_Coord(4.0,2.0,6.0),
            DRW_Coord(4.0,5.0,9.0)}};
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& point=typedModel->vertices[i];
            if(point.x!=expected[i].x||point.y!=expected[i].y
                ||point.z!=expected[i].z)return false;
        }
    } else if(isArc) {
        const auto* typedModel=dynamic_cast<const DRW_Arc*>(*typedCurve);
        const double pi=std::acos(-1.0);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Arc)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=50.0||typedModel->basePoint.y!=60.0
            ||typedModel->basePoint.z!=7.0||typedModel->radious!=5.0
            ||std::abs(typedModel->staangle-pi/12.0)>1.0e-12
            ||std::abs(typedModel->endangle-5.0*pi/12.0)>1.0e-12)
            return false;
    } else if(isPoint) {
        const auto* typedModel=dynamic_cast<const DRW_Point*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Point)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=50.0||typedModel->basePoint.y!=60.0
            ||typedModel->basePoint.z!=7.0||typedModel->thickness!=0.0
            ||typedModel->extPoint.x!=0.0||typedModel->extPoint.y!=0.0
            ||typedModel->extPoint.z!=1.0||typedModel->xAxisAngle!=0.0)
            return false;
    } else if(isRay||isXline) {
        const auto* typedModel=dynamic_cast<const DRW_Ray*>(*typedCurve);
        const DRW_Entity* typedEntity=*typedCurve;
        const bool exactType=isRay
            ?typeid(*typedEntity)==typeid(DRW_Ray)
            :typeid(*typedEntity)==typeid(DRW_Xline);
        if(typedModel==nullptr||!exactType
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=100.5
            ||typedModel->basePoint.y!=2.0
            ||typedModel->basePoint.z!=3.75
            ||std::abs(typedModel->secPoint.x-0.6)>1.0e-12
            ||std::abs(typedModel->secPoint.y)>1.0e-12
            ||std::abs(typedModel->secPoint.z-0.8)>1.0e-12)
            return false;
    } else if(isTrace) {
        const auto* typedModel=dynamic_cast<const DRW_Trace*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Trace)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=1.0||typedModel->basePoint.y!=2.0
            ||typedModel->basePoint.z!=3.0||typedModel->secPoint.x!=4.0
            ||typedModel->secPoint.y!=2.0||typedModel->secPoint.z!=3.0
            ||typedModel->thirdPoint.x!=4.0||typedModel->thirdPoint.y!=5.0
            ||typedModel->thirdPoint.z!=3.0||typedModel->fourPoint.x!=1.0
            ||typedModel->fourPoint.y!=5.0||typedModel->fourPoint.z!=3.0)
            return false;
    } else if(isSolid) {
        const auto* typedModel=dynamic_cast<const DRW_Solid*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Solid)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=1.0||typedModel->basePoint.y!=2.0
            ||typedModel->basePoint.z!=3.0||typedModel->secPoint.x!=4.0
            ||typedModel->secPoint.y!=2.0||typedModel->secPoint.z!=3.0
            ||typedModel->thirdPoint.x!=4.0||typedModel->thirdPoint.y!=5.0
            ||typedModel->thirdPoint.z!=3.0||typedModel->fourPoint.x!=1.0
            ||typedModel->fourPoint.y!=5.0||typedModel->fourPoint.z!=3.0)
            return false;
    } else {
        const auto* typedModel=dynamic_cast<const DRW_Circle*>(*typedCurve);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Circle)
            ||typedModel->parentHandle!=ownerHandle
            ||typedModel->basePoint.x!=50.0||typedModel->basePoint.y!=60.0
            ||typedModel->basePoint.z!=7.0||typedModel->radious!=5.0)
            return false;
    }
    for(const DRW_Entity* entity:container->ent)
        if(entity!=nullptr&&entity->eType==entityType)++targetEntities;
    for(const auto& record:actual.lineTypes)if(record.name=="EditDash") {
        if(record.extData.size()!=3u||record.extData[0]==nullptr
            ||record.extData[1]==nullptr||record.extData[2]==nullptr
            ||record.extData[0]->code()!=1001
            ||record.extData[0]->type()!=DRW_Variant::STRING
            ||record.extData[0]->content.s==nullptr
            ||*record.extData[0]->content.s!=appName
            ||record.extData[1]->code()!=1000
            ||record.extData[1]->type()!=DRW_Variant::STRING
            ||record.extData[1]->content.s==nullptr
            ||*record.extData[1]->content.s!=payload
            ||record.extData[2]->code()!=1005
            ||record.extData[2]->type()!=DRW_Variant::STRING
            ||record.extData[2]->content.s==nullptr
            ||std::stoul(*record.extData[2]->content.s,nullptr,16)
                !=std::stoul(curve->id,nullptr,16))return false;
        ++linetypes;
    }
    const bool exactCounts=owners==1u&&targetEntities==1u&&linetypes==1u;
    if(isEllipse&&!exactCounts)std::cerr<<"ELLIPSE exact counts owner="
        <<owners<<" target="<<targetEntities<<" ltype="<<linetypes<<'\n';
    return exactCounts;
}

bool manyEntityHandleProviderProof(const std::filesystem::path& path,bool binary,
                                  bool requireRemap,
                                  const std::vector<std::string>& sourceHandles,
                                  const std::string& appOwner="9") {
    if(sourceHandles.size()<2u||!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;
    const mlineStyleAuthorityControls::Row* appProvider=nullptr;
    std::vector<const mlineStyleAuthorityControls::Row*> lineProviders;
    for(const auto& row:rows) {
        if(row.type=="LTYPE"&&row.section=="TABLES")
            for(const auto& field:row.fields)
                if(field==std::make_pair(2,std::string("EditDash"))) {
                    if(selected)return false;selected=&row;
                }
        if(row.type=="APPID"&&row.section=="TABLES")
            for(const auto& field:row.fields)
                if(field==std::make_pair(2,std::string(appName))) {
                    if(appProvider)return false;appProvider=&row;
                }
        if(row.type=="LINE"&&row.section=="ENTITIES")
            lineProviders.push_back(&row);
    }
    if(!selected||!appProvider||selected->id.empty()||appProvider->id.empty()
        ||lineProviders.size()!=sourceHandles.size())return false;
    const auto fieldValue=[](const auto& row,int code) {
        const auto field=std::find_if(row.fields.begin(),row.fields.end(),
            [&](const auto& value){return value.first==code;});
        return field==row.fields.end()?std::string{}:field->second;
    };
    std::map<double,const mlineStyleAuthorityControls::Row*> linesByStartX;
    for(const auto* lineProvider:lineProviders) {
        double startX=0.0;
        if(!dx_raster_output::finiteReal(fieldValue(*lineProvider,10),startX)
            ||!linesByStartX.emplace(startX,lineProvider).second)return false;
    }
    std::vector<std::string> emittedHandles;
    emittedHandles.reserve(sourceHandles.size());
    std::string owner;
    for(std::size_t i=0u;i<sourceHandles.size();++i) {
        const double expectedStartX=i==0u?1.25:1.5+6.0*static_cast<double>(i);
        const auto lineByStart=linesByStartX.find(expectedStartX);
        const auto* matched=lineByStart==linesByStartX.end()
            ?nullptr:lineByStart->second;
        if(matched==nullptr||matched->id.empty()||matched->owner.empty()
            ||(!owner.empty()&&owner!=matched->owner)
            ||(requireRemap&&matched->id==sourceHandles[i])
            ||(!requireRemap&&matched->id!=sourceHandles[i]))return false;
        owner=matched->owner;
        if(std::find(emittedHandles.begin(),emittedHandles.end(),matched->id)
            !=emittedHandles.end())return false;
        emittedHandles.push_back(matched->id);
    }
    std::vector<std::pair<int,std::string>> expectedXdata{
        {1001,appName},{1000,payload}};
    for(const auto& handle:emittedHandles)expectedXdata.emplace_back(1005,handle);
    std::vector<std::pair<int,std::string>> physicalXdata;
    for(const auto& field:selected->fields)
        if(field.first>=1000)physicalXdata.push_back(field);
    std::vector<int> appCodes;
    for(const auto& field:appProvider->fields)appCodes.push_back(field.first);
    const auto appValue=[&](int code) {
        const auto field=std::find_if(appProvider->fields.begin(),
            appProvider->fields.end(),[&](const auto& value) {
                return value.first==code;
            });
        return field==appProvider->fields.end()?std::string{}:field->second;
    };
    std::int64_t flags=1;
    if(physicalXdata!=expectedXdata
        ||appCodes!=std::vector<int>{5,330,100,100,2,70}
        ||appProvider->owner!=appOwner||appValue(5).empty()
        ||appValue(2)!=appName
        ||!dx_raster_output::integer(appValue(70),flags)||flags!=0)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)||actual.mBlock==nullptr)return false;
    const auto ownerHandle=static_cast<std::uint32_t>(std::stoul(owner,nullptr,16));
    unsigned linetypes=0u,lines=0u,owners=0u;std::string ownerName;
    for(const auto& record:actual.blockRecords)
        if(record.handle==ownerHandle){++owners;ownerName=record.name;}
    unsigned appIds=0u;
    for(const auto& record:actual.appIds)
        if(record.name==appName&&record.handle==std::stoul(appValue(5),nullptr,16))
            ++appIds;
    for(const auto& value:actual.lineTypes)if(value.name=="EditDash") {
        if(value.extData.size()!=emittedHandles.size()+2u
            ||!value.extData[0]||!value.extData[1]
            ||value.extData[0]->code()!=1001
            ||value.extData[0]->type()!=DRW_Variant::STRING
            ||!value.extData[0]->content.s||*value.extData[0]->content.s!=appName
            ||value.extData[1]->code()!=1000
            ||value.extData[1]->type()!=DRW_Variant::STRING
            ||!value.extData[1]->content.s||*value.extData[1]->content.s!=payload)
            return false;
        for(std::size_t i=0u;i<emittedHandles.size();++i) {
            const auto* reference=value.extData[i+2u];
            if(!reference||reference->code()!=1005
                ||reference->type()!=DRW_Variant::STRING||!reference->content.s
                ||std::stoul(*reference->content.s,nullptr,16)
                    !=std::stoul(emittedHandles[i],nullptr,16))return false;
        }
        ++linetypes;
    }
    for(const DRW_Entity* entity:actual.mBlock->ent)
        if(entity&&entity->eType==DRW::LINE)++lines;
    if(linetypes!=1u||lines!=sourceHandles.size()||owners!=1u||appIds!=1u
        ||ownerName!="*Model_Space")return false;
    for(const auto& handle:emittedHandles) {
        const auto parsedLine=std::find_if(actual.mBlock->ent.begin(),
            actual.mBlock->ent.end(),[&](const DRW_Entity* entity) {
                return entity&&entity->eType==DRW::LINE
                    &&entity->handle==std::stoul(handle,nullptr,16);
            });
        if(parsedLine==actual.mBlock->ent.end()
            ||(*parsedLine)->parentHandle!=ownerHandle)return false;
    }
    return true;
}

bool layerNameProviderProof(const std::filesystem::path& path,bool binary,
                            const std::string& appOwner="9",
                            const std::string& secondLayerName={}) {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;
    const mlineStyleAuthorityControls::Row* appProvider=nullptr;
    const mlineStyleAuthorityControls::Row* layerProvider=nullptr;
    const mlineStyleAuthorityControls::Row* secondLayerProvider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))){if(selected)return false;selected=&row;}
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))){if(appProvider)return false;appProvider=&row;}
        if(row.type=="LAYER")for(const auto& field:row.fields) {
            if(field==std::make_pair(2,std::string("0"))){if(layerProvider)return false;layerProvider=&row;}
            if(!secondLayerName.empty()
                &&field==std::make_pair(2,secondLayerName)) {
                if(secondLayerProvider)return false;secondLayerProvider=&row;
            }
        }
    }
    if(!selected||!appProvider||!layerProvider||selected->id.empty()||appProvider->id.empty()
        ||layerProvider->id.empty()||layerProvider->owner.empty()
        ||(!secondLayerName.empty()&&(!secondLayerProvider||secondLayerProvider->id.empty()
            ||secondLayerProvider->owner.empty())))return false;
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    std::vector<std::pair<int,std::string>> expectedXdata{{1001,appName},{1003,"0"}};
    if(!secondLayerName.empty())expectedXdata.emplace_back(1003,secondLayerName);
    expectedXdata.emplace_back(1000,payload);
    if(xdata!=expectedXdata)return false;
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observedCodes;
    for(const auto& field:appProvider->fields)observedCodes.push_back(field.first);
    if(observedCodes!=appCodes||appProvider->owner!=appOwner)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    unsigned linetypes=0u,appIds=0u,layers=0u;
    for(const auto& value:actual.lineTypes)if(value.name=="EditDash") {
        const std::size_t expectedCount=secondLayerName.empty()?3u:4u;
        if(value.extData.size()!=expectedCount||!value.extData[0]
            ||value.extData[0]->code()!=1001||!value.extData[0]->content.s
            ||*value.extData[0]->content.s!=appName||!value.extData[1]
            ||value.extData[1]->code()!=1003
            ||!value.extData[1]->content.s||*value.extData[1]->content.s!="0"
            )return false;
        const std::size_t payloadIndex=secondLayerName.empty()?2u:3u;
        if(!secondLayerName.empty()&&(!value.extData[2]
            ||value.extData[2]->code()!=1003||!value.extData[2]->content.s
            ||*value.extData[2]->content.s!=secondLayerName))return false;
        if(!value.extData[payloadIndex]||value.extData[payloadIndex]->code()!=1000
            ||!value.extData[payloadIndex]->content.s
            ||*value.extData[payloadIndex]->content.s!=payload)return false;
        ++linetypes;
    }
    for(const auto& value:actual.appIds)if(value.name==appName)++appIds;
    for(const auto& value:actual.layers)if(value.name=="0")++layers;
    unsigned secondLayers=0u;
    for(const auto& value:actual.layers)if(value.name==secondLayerName&&!secondLayerName.empty())++secondLayers;
    return linetypes==1u&&appIds==1u&&layers==1u
        &&(secondLayerName.empty()||secondLayers==1u);
}

bool coordinateProviderProof(const std::filesystem::path& path,bool binary,
                             const std::string& appOwner="9") {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;
    const mlineStyleAuthorityControls::Row* provider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))){if(selected)return false;selected=&row;}
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))){if(provider)return false;provider=&row;}
    }
    if(!selected||!provider)return false;
    const std::array<std::pair<int,double>,12> expectedCoordinates{{
        {1010,1.25},{1020,-2.5},{1030,3.75},
        {1011,4.0},{1021,5.0},{1031,6.0},
        {1012,-7.0},{1022,-8.0},{1032,-9.0},
        {1013,0.25},{1023,0.5},{1033,0.75}}};
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    if(xdata.size()!=expectedCoordinates.size()+2u
        ||xdata.front()!=std::make_pair(1001,std::string(appName))
        ||xdata.back()!=std::make_pair(1000,std::string(payload)))return false;
    for(std::size_t i=0u;i<expectedCoordinates.size();++i) {
        double actual=0.0;
        if(xdata[i+1u].first!=expectedCoordinates[i].first
            ||!dx_raster_output::finiteReal(xdata[i+1u].second,actual)
            ||actual!=expectedCoordinates[i].second)return false;
    }
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observed;
    for(const auto& field:provider->fields)observed.push_back(field.first);
    if(observed!=appCodes||provider->owner!=appOwner)return false;
    const auto appValue=[&](int code) {
        const auto field=std::find_if(provider->fields.begin(),provider->fields.end(),
            [&](const auto& item){return item.first==code;});
        return field==provider->fields.end()?std::string{}:field->second;
    };
    std::int64_t flags=1;
    if(appValue(5).empty()||appValue(2)!=appName
        ||!dx_raster_output::integer(appValue(70),flags)||flags!=0)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    const std::array<std::pair<int,DRW_Coord>,4> expectedTuples{{
        {1010,DRW_Coord(1.25,-2.5,3.75)},
        {1011,DRW_Coord(4.0,5.0,6.0)},
        {1012,DRW_Coord(-7.0,-8.0,-9.0)},
        {1013,DRW_Coord(0.25,0.5,0.75)}}};
    unsigned linetypes=0u,appIds=0u;
    for(const auto& value:actual.lineTypes)if(value.name=="EditDash") {
        if(value.extData.size()!=6u||!value.extData[0]||!value.extData[5]
            ||value.extData[0]->code()!=1001||value.extData[0]->type()!=DRW_Variant::STRING
            ||!value.extData[0]->content.s||*value.extData[0]->content.s!=appName
            ||value.extData[5]->code()!=1000||value.extData[5]->type()!=DRW_Variant::STRING
            ||!value.extData[5]->content.s||*value.extData[5]->content.s!=payload)return false;
        for(std::size_t i=0u;i<expectedTuples.size();++i) {
            const auto* tuple=value.extData[i+1u];const auto& expected=expectedTuples[i];
            if(!tuple||tuple->code()!=expected.first||tuple->type()!=DRW_Variant::COORD
                ||!tuple->content.v||tuple->content.v->x!=expected.second.x
                ||tuple->content.v->y!=expected.second.y||tuple->content.v->z!=expected.second.z)return false;
        }
        ++linetypes;
    }
    for(const auto& value:actual.appIds)if(value.name==appName)++appIds;
    return linetypes==1u&&appIds==1u;
}

bool pairProviderProof(const std::filesystem::path& path,bool binary,
                       const std::vector<std::pair<std::string,std::string>>& expected,
                       const std::string& appOwner="9") {
    if(!providerProof(path,binary))return false;
    if(expected.size()<2u)return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;
    std::vector<const mlineStyleAuthorityControls::Row*> providers(
        expected.size(),nullptr);
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))) {
                if(selected)return false;selected=&row;
            }
        if(row.type!="APPID")continue;
        for(std::size_t i=0u;i<expected.size();++i)
            for(const auto& field:row.fields)if(field==std::make_pair(2,expected[i].first)) {
                if(providers[i])return false;providers[i]=&row;
            }
    }
    if(!selected||std::any_of(providers.begin(),providers.end(),
            [](const auto* provider){return provider==nullptr;}))return false;
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    std::vector<std::pair<int,std::string>> expectedXdata;
    for(const auto& item:expected) {
        expectedXdata.emplace_back(1001,item.first);
        expectedXdata.emplace_back(1000,item.second);
    }
    if(xdata!=expectedXdata)return false;
    const std::vector<int> appCodes{5,330,100,100,2,70};
    for(std::size_t i=0u;i<expected.size();++i) {
        std::vector<int> observed;
        for(const auto& field:providers[i]->fields)observed.push_back(field.first);
        if(observed!=appCodes||providers[i]->owner!=appOwner)return false;
        const auto value=[&](int code) {
            const auto field=std::find_if(providers[i]->fields.begin(),providers[i]->fields.end(),
                [&](const auto& item){return item.first==code;});
            return field==providers[i]->fields.end()?std::string{}:field->second;
        };
        std::int64_t flags=1;
        if(value(5).empty()||value(2)!=expected[i].first
            ||!dx_raster_output::integer(value(70),flags)||flags!=0)return false;
    }
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    unsigned linetypes=0u;
    for(const auto& value:actual.lineTypes)if(value.name=="EditDash") {
        if(value.extData.size()!=expected.size()*2u)return false;
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& app=value.extData[i*2u];const auto& text=value.extData[i*2u+1u];
            if(!app||!text||app->code()!=1001||app->type()!=DRW_Variant::STRING
                ||!app->content.s||*app->content.s!=expected[i].first
                ||text->code()!=1000||text->type()!=DRW_Variant::STRING
                ||!text->content.s||*text->content.s!=expected[i].second)return false;
        }
        ++linetypes;
    }
    if(linetypes!=1u)return false;
    for(const auto& item:expected) {
        unsigned matches=0u;
        for(const auto& value:actual.appIds)if(value.name==item.first)++matches;
        if(matches!=1u)return false;
    }
    return true;
}

bool twoPairProviderProof(const std::filesystem::path& path,bool binary,
                          const std::string& appOwner="9") {
    return pairProviderProof(path,binary,
        {{appName,payload},{secondAppName,secondPayload}},appOwner);
}

bool threePairProviderProof(const std::filesystem::path& path,bool binary,
                            const std::string& appOwner="9") {
    return pairProviderProof(path,binary,
        {{appName,payload},{secondAppName,secondPayload},
         {thirdAppName,thirdPayload}},appOwner);
}

bool fourPairProviderProof(const std::filesystem::path& path,bool binary,
                           const std::string& appOwner="9") {
    return pairProviderProof(path,binary,
        {{appName,payload},{secondAppName,secondPayload},
         {thirdAppName,thirdPayload},{fourthAppName,fourthPayload}},appOwner);
}

bool fivePairProviderProof(const std::filesystem::path& path,bool binary,
                           const std::string& appOwner="9") {
    return pairProviderProof(path,binary,
        {{appName,payload},{secondAppName,secondPayload},
         {thirdAppName,thirdPayload},{fourthAppName,fourthPayload},
         {fifthAppName,fifthPayload}},appOwner);
}

bool sixPairProviderProof(const std::filesystem::path& path,bool binary,
                          const std::string& appOwner="9") {
    return pairProviderProof(path,binary,
        {{appName,payload},{secondAppName,secondPayload},
         {thirdAppName,thirdPayload},{fourthAppName,fourthPayload},
         {fifthAppName,fifthPayload},{sixthAppName,sixthPayload}},appOwner);
}

bool sevenPairProviderProof(const std::filesystem::path& path,bool binary,
                            const std::string& appOwner="9") {
    return pairProviderProof(path,binary,
        {{appName,payload},{secondAppName,secondPayload},
         {thirdAppName,thirdPayload},{fourthAppName,fourthPayload},
         {fifthAppName,fifthPayload},{sixthAppName,sixthPayload},
         {seventhAppName,seventhPayload}},appOwner);
}

bool eightPairProviderProof(const std::filesystem::path& path,bool binary,
                            const std::string& appOwner="9") {
    return pairProviderProof(path,binary,
        {{appName,payload},{secondAppName,secondPayload},
         {thirdAppName,thirdPayload},{fourthAppName,fourthPayload},
         {fifthAppName,fifthPayload},{sixthAppName,sixthPayload},
         {seventhAppName,seventhPayload},{eighthAppName,eighthPayload}},appOwner);
}

bool nestedProviderProof(const std::filesystem::path& path,bool binary,
                        const std::string& appOwner="9") {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;const mlineStyleAuthorityControls::Row* provider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))) {
                if(selected)return false;selected=&row;
            }
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))) {
                if(provider)return false;provider=&row;
            }
    }
    if(!selected||!provider)return false;
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    const std::vector<std::pair<int,std::string>> expectedXdata{
        {1001,appName},{1002,"{"},{1000,payload},{1002,"}"}};
    if(xdata!=expectedXdata)return false;
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observed;
    for(const auto& field:provider->fields)observed.push_back(field.first);
    if(observed!=appCodes||provider->owner!=appOwner)return false;
    const auto value=[&](int code) {
        const auto field=std::find_if(provider->fields.begin(),provider->fields.end(),
            [&](const auto& item){return item.first==code;});
        return field==provider->fields.end()?std::string{}:field->second;
    };
    std::int64_t flags=1;
    if(value(5).empty()||value(2)!=appName
        ||!dx_raster_output::integer(value(70),flags)||flags!=0)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    unsigned linetypes=0u,appIds=0u;
    for(const auto& item:actual.lineTypes)if(item.name=="EditDash") {
        if(item.extData.size()!=4u)return false;
        const std::array<std::pair<int,std::string>,4> expected{{
            {1001,appName},{1002,"{"},{1000,payload},{1002,"}"}}};
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& field=item.extData[i];
            if(!field||field->code()!=expected[i].first
                ||field->type()!=DRW_Variant::STRING||!field->content.s
                ||*field->content.s!=expected[i].second)return false;
        }
        ++linetypes;
    }
    for(const auto& item:actual.appIds)if(item.name==appName)++appIds;
    return linetypes==1u&&appIds==1u;
}

bool signedShortProviderProof(const std::filesystem::path& path,bool binary,
                              const std::string& appOwner="9") {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;const mlineStyleAuthorityControls::Row* provider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))) {
                if(selected)return false;selected=&row;
            }
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))) {
                if(provider)return false;provider=&row;
            }
    }
    if(!selected||!provider)return false;
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    if(xdata!=std::vector<std::pair<int,std::string>>{{1001,appName},{1070,"-1234"}})return false;
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observed;
    for(const auto& field:provider->fields)observed.push_back(field.first);
    if(observed!=appCodes||provider->owner!=appOwner)return false;
    const auto value=[&](int code) {
        const auto field=std::find_if(provider->fields.begin(),provider->fields.end(),
            [&](const auto& item){return item.first==code;});
        return field==provider->fields.end()?std::string{}:field->second;
    };
    std::int64_t flags=1;
    if(value(5).empty()||value(2)!=appName
        ||!dx_raster_output::integer(value(70),flags)||flags!=0)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    unsigned linetypes=0u,appIds=0u;
    for(const auto& item:actual.lineTypes)if(item.name=="EditDash") {
        if(item.extData.size()!=2u||!item.extData[0]||!item.extData[1]
            ||item.extData[0]->code()!=1001||item.extData[0]->type()!=DRW_Variant::STRING
            ||!item.extData[0]->content.s||*item.extData[0]->content.s!=appName
            ||item.extData[1]->code()!=1070||item.extData[1]->type()!=DRW_Variant::INTEGER
            ||item.extData[1]->i_val()!=-1234)return false;
        ++linetypes;
    }
    for(const auto& item:actual.appIds)if(item.name==appName)++appIds;
    return linetypes==1u&&appIds==1u;
}

bool signedLongProviderProof(const std::filesystem::path& path,bool binary,
                             const std::string& appOwner="9") {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;const mlineStyleAuthorityControls::Row* provider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))) {
                if(selected)return false;selected=&row;
            }
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))) {
                if(provider)return false;provider=&row;
            }
    }
    if(!selected||!provider)return false;
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    if(xdata!=std::vector<std::pair<int,std::string>>{{1001,appName},{1071,"-123456789"}})return false;
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observed;
    for(const auto& field:provider->fields)observed.push_back(field.first);
    if(observed!=appCodes||provider->owner!=appOwner)return false;
    const auto value=[&](int code) {
        const auto field=std::find_if(provider->fields.begin(),provider->fields.end(),
            [&](const auto& item){return item.first==code;});
        return field==provider->fields.end()?std::string{}:field->second;
    };
    std::int64_t flags=1;
    if(value(5).empty()||value(2)!=appName
        ||!dx_raster_output::integer(value(70),flags)||flags!=0)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    unsigned linetypes=0u,appIds=0u;
    for(const auto& item:actual.lineTypes)if(item.name=="EditDash") {
        if(item.extData.size()!=2u||!item.extData[0]||!item.extData[1]
            ||item.extData[0]->code()!=1001||item.extData[0]->type()!=DRW_Variant::STRING
            ||!item.extData[0]->content.s||*item.extData[0]->content.s!=appName
            ||item.extData[1]->code()!=1071||item.extData[1]->type()!=DRW_Variant::INTEGER
            ||item.extData[1]->i_val()!=-123456789)return false;
        ++linetypes;
    }
    for(const auto& item:actual.appIds)if(item.name==appName)++appIds;
    return linetypes==1u&&appIds==1u;
}

bool doubleProviderProof(const std::filesystem::path& path,bool binary,
                         const std::string& appOwner="9") {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;const mlineStyleAuthorityControls::Row* provider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))) {
                if(selected)return false;selected=&row;
            }
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))) {
                if(provider)return false;provider=&row;
            }
    }
    if(!selected||!provider)return false;
    const std::array<std::pair<int,double>,3> expected{{
        {1040,-12.5},{1041,2.75},{1042,1.5}}};
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    if(xdata.size()!=expected.size()+1u||xdata[0]!=std::make_pair(1001,std::string(appName)))return false;
    for(std::size_t i=0u;i<expected.size();++i) {
        if(xdata[i+1u].first!=expected[i].first||std::stod(xdata[i+1u].second)!=expected[i].second)return false;
    }
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observed;
    for(const auto& field:provider->fields)observed.push_back(field.first);
    if(observed!=appCodes||provider->owner!=appOwner)return false;
    const auto value=[&](int code) {
        const auto field=std::find_if(provider->fields.begin(),provider->fields.end(),
            [&](const auto& item){return item.first==code;});
        return field==provider->fields.end()?std::string{}:field->second;
    };
    std::int64_t flags=1;
    if(value(5).empty()||value(2)!=appName
        ||!dx_raster_output::integer(value(70),flags)||flags!=0)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    unsigned linetypes=0u,appIds=0u;
    for(const auto& item:actual.lineTypes)if(item.name=="EditDash") {
        if(item.extData.size()!=4u||item.extData[0]->code()!=1001
            ||item.extData[0]->type()!=DRW_Variant::STRING||!item.extData[0]->content.s
            ||*item.extData[0]->content.s!=appName)return false;
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& field=item.extData[i+1u];
            if(!field||field->code()!=expected[i].first
                ||field->type()!=DRW_Variant::DOUBLE||field->content.d!=expected[i].second)return false;
        }
        ++linetypes;
    }
    for(const auto& item:actual.appIds)if(item.name==appName)++appIds;
    return linetypes==1u&&appIds==1u;
}

bool binaryProviderProof(const std::filesystem::path& path,bool binary,
                         const std::string& appOwner,
                         const std::vector<std::string>& expectedChunks) {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* selected=nullptr;const mlineStyleAuthorityControls::Row* provider=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string("EditDash"))) {
                if(selected)return false;selected=&row;
            }
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field==std::make_pair(2,std::string(appName))) {
                if(provider)return false;provider=&row;
            }
    }
    if(!selected||!provider)return false;
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:selected->fields)if(field.first>=1000)xdata.push_back(field);
    std::vector<std::pair<int,std::string>> expectedXdata{{1001,appName}};
    for(const auto& chunk:expectedChunks)expectedXdata.emplace_back(1004,chunk);
    if(xdata!=expectedXdata)return false;
    const std::vector<int> appCodes{5,330,100,100,2,70};std::vector<int> observed;
    for(const auto& field:provider->fields)observed.push_back(field.first);
    if(observed!=appCodes||provider->owner!=appOwner)return false;
    const auto value=[&](int code) {
        const auto field=std::find_if(provider->fields.begin(),provider->fields.end(),
            [&](const auto& item){return item.first==code;});
        return field==provider->fields.end()?std::string{}:field->second;
    };
    std::int64_t flags=1;
    if(value(5).empty()||value(2)!=appName
        ||!dx_raster_output::integer(value(70),flags)||flags!=0)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false))return false;
    unsigned linetypes=0u,appIds=0u;
    for(const auto& item:actual.lineTypes)if(item.name=="EditDash") {
        if(item.extData.size()!=expectedChunks.size()+1u||item.extData[0]->code()!=1001
            ||item.extData[0]->type()!=DRW_Variant::STRING||!item.extData[0]->content.s
            ||*item.extData[0]->content.s!=appName)return false;
        for(std::size_t i=0u;i<expectedChunks.size();++i) {
            const auto* value=item.extData[i+1u];
            if(!value||value->code()!=1004||value->type()!=DRW_Variant::STRING
                ||!value->content.s||*value->content.s!=expectedChunks[i])return false;
        }
        ++linetypes;
    }
    for(const auto& item:actual.appIds)if(item.name==appName)++appIds;
    return linetypes==1u&&appIds==1u;
}

bool binaryProviderProof(const std::filesystem::path& path,bool binary,
                         const std::string& appOwner="9") {
    return binaryProviderProof(path,binary,appOwner,{"00A57FFF1234CDEF"});
}

struct LateAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==appName){app.name="MUTATED_LTYPE_APPID";mutated=true;break;}
    }
};

struct LateSecondAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==secondAppName) {
            app.name="MUTATED_SECOND_LTYPE_APPID";mutated=true;break;
        }
    }
};

struct LateThirdAppIdMutation:dx_iface {
    bool armed{true},mutated{false};
    void writeAppId()override {
        dx_iface::writeAppId();
        if(!armed||!cData)return;
        for(auto& app:cData->appIds)if(app.name==thirdAppName) {
            app.name="MUTATED_THIRD_LTYPE_APPID";mutated=true;break;
        }
    }
};
}
}

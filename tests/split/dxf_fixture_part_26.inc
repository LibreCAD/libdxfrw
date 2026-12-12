namespace {
namespace mlineConsumedOffsetControls {
bool runConsumedTenSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-ten-source-append-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runConsumedTenSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed ten-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedElevenSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-eleven-source-append-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runConsumedElevenSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed eleven-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedTwelveSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-twelve-source-append-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runConsumedTwelveSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed twelve-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runSelectedConsumedAppendSourceCountsTemporary(unsigned first,unsigned last,unsigned appendCount=1u) {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-selected-source-counts-"+
         std::to_string(first)+"-through-"+std::to_string(last)+"-append-"+
         std::to_string(appendCount)+"-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runSelectedConsumedAppendSourceCounts(dir,first,last,appendCount);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed selected source-count artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-append-input.dxf",output=dir/"consumed-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto element=data.mLineStyles.front().elements.front();element.offset=-1.25;element.color=4;element.linetype="ByLayer";
        data.mLineStyles.front().elements.push_back(std::move(element));return true;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!appendOutputProof(output,outputBinary)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!appendOutputProof(output,outputBinary)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!appendOutputProof(output,outputBinary)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedAppendCapFlags(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-append-caps-input.dxf",output=dir/"consumed-append-caps-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed append cap flags line="<<line<<" profiles="<<profiles
            <<" readbacks="<<readbacks<<" refusals="<<refusals
            <<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto element=data.mLineStyles.front().elements.front();
        element.offset=-1.25;element.color=4;element.linetype="ByLayer";
        data.mLineStyles.front().elements.push_back(std::move(element));
        return true;
    };
    for(const int entityFlags:{5,9,13})
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,recipe(sourceBinary,false,entityFlags),sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
            const auto lines=mlineStyleAuthorityControls::consumers(data);
            if(lines.size()!=2u||lines[0]->openClosed!=entityFlags
                ||lines[1]->openClosed!=entityFlags)return fail(__LINE__);
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!appendOutputProof(output,outputBinary,entityFlags)
                ||!caller.same(data))return fail(__LINE__);
            ++profiles;++readbacks;
        }
    for(const int entityFlags:{3,17})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false,false,entityFlags),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!caller.same(data))return fail(__LINE__);
        ++refusals;
        dx_iface correctedReader;dx_data correctedData;
        if(!write(input,recipe(false,false,13),false,"AC1027")
            ||!correctedReader.fileImport(input.string(),&correctedData,false)
            ||!append(correctedData))return fail(__LINE__);
        const mlineRetargetControls::Snapshot corrected(correctedData);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&correctedData,false,true)
            ||!appendOutputProof(output,outputBinary,13)||!corrected.same(correctedData))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false,false,13),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!appendOutputProof(output,outputBinary,13)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed append cap profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==12u&&readbacks==18u&&refusals==4u&&late==2u&&retries==6u;
}
bool runConsumedAppendCapFlagsTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-append-caps-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runConsumedAppendCapFlags(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed append cap artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedMultiAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-multi-append-input.dxf",output=dir/"consumed-multi-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed multi-append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto first=data.mLineStyles.front().elements.front();first.offset=-1.25;first.color=4;
        auto second=data.mLineStyles.front().elements.back();second.offset=-2.0;second.color=5;
        data.mLineStyles.front().elements.push_back(std::move(first));
        data.mLineStyles.front().elements.push_back(std::move(second));return true;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed multi-append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedMultiAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-multi-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedMultiAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed multi-append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedTripleAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-triple-append-input.dxf",output=dir/"consumed-triple-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed triple-append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto first=data.mLineStyles.front().elements.front();first.offset=-1.25;first.color=4;first.linetype="ByLayer";
        auto second=data.mLineStyles.front().elements.back();second.offset=-2.0;second.color=5;
        auto third=data.mLineStyles.front().elements.front();third.offset=-3.0;third.color=6;third.linetype="ByLayer";
        data.mLineStyles.front().elements.push_back(std::move(first));
        data.mLineStyles.front().elements.push_back(std::move(second));
        data.mLineStyles.front().elements.push_back(std::move(third));
        return data.mLineStyles.front().elements.size()==5u;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,5u)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,5u)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,5u)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed triple-append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedTripleAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-triple-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedTripleAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed triple-append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedQuadAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-quad-append-input.dxf",output=dir/"consumed-quad-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed quad-append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto first=data.mLineStyles.front().elements.front();first.offset=-1.25;first.color=4;first.linetype="ByLayer";
        auto second=data.mLineStyles.front().elements.back();second.offset=-2.0;second.color=5;
        auto third=data.mLineStyles.front().elements.front();third.offset=-3.0;third.color=6;third.linetype="ByLayer";
        auto fourth=data.mLineStyles.front().elements.back();fourth.offset=-4.0;fourth.color=7;
        data.mLineStyles.front().elements.push_back(std::move(first));
        data.mLineStyles.front().elements.push_back(std::move(second));
        data.mLineStyles.front().elements.push_back(std::move(third));
        data.mLineStyles.front().elements.push_back(std::move(fourth));
        return data.mLineStyles.front().elements.size()==6u;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,6u)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,6u)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,6u)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed quad-append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedQuadAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-quad-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedQuadAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed quad-append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedQuintAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-quint-append-input.dxf",output=dir/"consumed-quint-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed quint-append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto first=data.mLineStyles.front().elements.front();first.offset=-1.25;first.color=4;first.linetype="ByLayer";
        auto second=data.mLineStyles.front().elements.back();second.offset=-2.0;second.color=5;
        auto third=data.mLineStyles.front().elements.front();third.offset=-3.0;third.color=6;third.linetype="ByLayer";
        auto fourth=data.mLineStyles.front().elements.back();fourth.offset=-4.0;fourth.color=7;
        auto fifth=data.mLineStyles.front().elements.front();fifth.offset=-5.0;fifth.color=8;fifth.linetype="ByLayer";
        data.mLineStyles.front().elements.push_back(std::move(first));
        data.mLineStyles.front().elements.push_back(std::move(second));
        data.mLineStyles.front().elements.push_back(std::move(third));
        data.mLineStyles.front().elements.push_back(std::move(fourth));
        data.mLineStyles.front().elements.push_back(std::move(fifth));
        return data.mLineStyles.front().elements.size()==7u;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,7u)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,7u)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,7u)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed quint-append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedQuintAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-quint-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedQuintAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed quint-append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedSextAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-sext-append-input.dxf",output=dir/"consumed-sext-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed sext-append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto first=data.mLineStyles.front().elements.front();first.offset=-1.25;first.color=4;first.linetype="ByLayer";
        auto second=data.mLineStyles.front().elements.back();second.offset=-2.0;second.color=5;
        auto third=data.mLineStyles.front().elements.front();third.offset=-3.0;third.color=6;third.linetype="ByLayer";
        auto fourth=data.mLineStyles.front().elements.back();fourth.offset=-4.0;fourth.color=7;
        auto fifth=data.mLineStyles.front().elements.front();fifth.offset=-5.0;fifth.color=8;fifth.linetype="ByLayer";
        auto sixth=data.mLineStyles.front().elements.back();sixth.offset=-6.0;sixth.color=9; // Continuous provider
        data.mLineStyles.front().elements.push_back(std::move(first));
        data.mLineStyles.front().elements.push_back(std::move(second));
        data.mLineStyles.front().elements.push_back(std::move(third));
        data.mLineStyles.front().elements.push_back(std::move(fourth));
        data.mLineStyles.front().elements.push_back(std::move(fifth));
        data.mLineStyles.front().elements.push_back(std::move(sixth));
        return data.mLineStyles.front().elements.size()==8u;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,8u)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,8u)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,8u)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed sext-append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedSextAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-sext-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedSextAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed sext-append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedSeptAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-sept-append-input.dxf",output=dir/"consumed-sept-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed sept-append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        auto first=data.mLineStyles.front().elements.front();first.offset=-1.25;first.color=4;first.linetype="ByLayer";
        auto second=data.mLineStyles.front().elements.back();second.offset=-2.0;second.color=5;
        auto third=data.mLineStyles.front().elements.front();third.offset=-3.0;third.color=6;third.linetype="ByLayer";
        auto fourth=data.mLineStyles.front().elements.back();fourth.offset=-4.0;fourth.color=7;
        auto fifth=data.mLineStyles.front().elements.front();fifth.offset=-5.0;fifth.color=8;fifth.linetype="ByLayer";
        auto sixth=data.mLineStyles.front().elements.back();sixth.offset=-6.0;sixth.color=9;
        auto seventh=data.mLineStyles.front().elements.front();seventh.offset=-7.0;seventh.color=10;
        data.mLineStyles.front().elements.push_back(std::move(first));
        data.mLineStyles.front().elements.push_back(std::move(second));
        data.mLineStyles.front().elements.push_back(std::move(third));
        data.mLineStyles.front().elements.push_back(std::move(fourth));
        data.mLineStyles.front().elements.push_back(std::move(fifth));
        data.mLineStyles.front().elements.push_back(std::move(sixth));
        data.mLineStyles.front().elements.push_back(std::move(seventh));
        return data.mLineStyles.front().elements.size()==9u;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,9u)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,9u)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,9u)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed sept-append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedSeptAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-sept-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedSeptAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed sept-append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedOctAppend(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-oct-append-input.dxf",output=dir/"consumed-oct-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed oct-append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        const std::array<double,8> offsets{{-1.25,-2.0,-3.0,-4.0,-5.0,-6.0,-7.0,-8.0}};
        const std::array<int,8> colors{{4,5,6,7,8,9,10,11}};
        const std::array<std::string,8> linetypes{{"ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous"}};
        for(std::size_t index=0u;index<offsets.size();++index) {
            auto element=index%2u?data.mLineStyles.front().elements.back():data.mLineStyles.front().elements.front();
            element.offset=offsets[index];element.color=colors[index];element.linetype=linetypes[index];
            data.mLineStyles.front().elements.push_back(std::move(element));
        }
        return data.mLineStyles.front().elements.size()==10u;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,10u)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,10u)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,10u)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed oct-append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedOctAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-oct-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedOctAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed oct-append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedAppendRange(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-range-append-input.dxf",output=dir/"consumed-range-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u,boundaries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed append range line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<" boundaries="<<boundaries<<'\n';return false;
    };
    const auto append=[](dx_data& data,unsigned targetCount) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u
            ||targetCount<3u||targetCount>UINT8_MAX)return false;
        const auto first=data.mLineStyles.front().elements.front();
        const auto last=data.mLineStyles.front().elements.back();
        const std::array<double,8> offsets{{-1.25,-2.0,-3.0,-4.0,-5.0,-6.0,-7.0,-8.0}};
        const std::array<int,8> colors{{4,5,6,7,8,9,10,11}};
        const std::array<std::string,8> linetypes{{"ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous"}};
        for(std::size_t index=0u;index<targetCount-2u;++index) {
            auto element=index%2u==0u?first:last;
            if(index<offsets.size()) {
                element.offset=offsets[index];element.color=colors[index];element.linetype=linetypes[index];
            } else {
                element.offset=-static_cast<double>(index+1u);
                element.color=12+static_cast<int>((index-offsets.size())%244u);
                element.linetype=index%2u==0u?"ByLayer":"Continuous";
            }
            data.mLineStyles.front().elements.push_back(std::move(element));
        }
        return data.mLineStyles.front().elements.size()==targetCount;
    };
    const std::array<unsigned,3> representativeCounts{{11u,64u,254u}};
    for(std::size_t i=0u;i<representativeCounts.size();++i) {
        const bool sourceBinary=i==1u,outputBinary=i==2u;
        const unsigned targetCount=representativeCounts[i];dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data,targetCount))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,targetCount)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data,UINT8_MAX))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,UINT8_MAX)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data,UINT8_MAX))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,UINT8_MAX)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data,UINT8_MAX))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiAppendOutputProof(output,outputBinary,UINT8_MAX)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!append(data,UINT8_MAX))return fail(__LINE__);
        auto extra=data.mLineStyles.front().elements.front();extra.offset=-255.0;extra.color=13;extra.linetype="ByLayer";
        data.mLineStyles.front().elements.push_back(std::move(extra));
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++boundaries;
    }
    std::cout<<"MLINE consumed append range profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<"; boundaries="<<boundaries<<'\n';
    return profiles==7u&&readbacks==11u&&refusals==2u&&late==2u&&retries==4u&&boundaries==2u;
}
bool runConsumedAppendRangeTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-append-range-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedAppendRange(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed append range artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedRemoval(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-removal-input.dxf",output=dir/"consumed-removal-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u,boundaries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed removal line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<" boundaries="<<boundaries<<'\n';return false;
    };
    const auto removeElement=[](dx_data& data,unsigned removedElement) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return false;
        if(removedElement>1u)return false;
        auto& elements=data.mLineStyles.front().elements;
        elements.erase(elements.begin()+static_cast<std::ptrdiff_t>(removedElement));return true;
    };
    for(unsigned removedElement:{0u,1u})for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!removeElement(data,removedElement))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!removalOutputProof(output,outputBinary,1u-removedElement)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!removeElement(data,1u))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!removalOutputProof(output,outputBinary)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return fail(__LINE__);
        data.mLineStyles.front().elements.clear();const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++boundaries;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!removeElement(data,1u))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!removalOutputProof(output,outputBinary)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed removal profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<"; boundaries="<<boundaries<<'\n';
    return profiles==8u&&readbacks==12u&&refusals==2u&&late==2u&&retries==4u&&boundaries==2u;
}
bool runConsumedRemovalTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-removal-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedRemoval(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed removal artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedRemovalCapFlags(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-removal-caps-input.dxf",output=dir/"consumed-removal-caps-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed removal cap flags line="<<line<<" profiles="<<profiles
            <<" readbacks="<<readbacks<<" refusals="<<refusals
            <<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto removeElement=[](dx_data& data,unsigned removedElement) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u
            ||removedElement>1u)return false;
        auto& elements=data.mLineStyles.front().elements;
        elements.erase(elements.begin()+static_cast<std::ptrdiff_t>(removedElement));
        return true;
    };
    for(unsigned removedElement:{0u,1u})for(const int entityFlags:{5,9,13})
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,recipe(sourceBinary,false,entityFlags),sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||!removeElement(data,removedElement))return fail(__LINE__);
            const auto lines=mlineStyleAuthorityControls::consumers(data);
            if(lines.size()!=2u||lines[0]->openClosed!=entityFlags
                ||lines[1]->openClosed!=entityFlags)return fail(__LINE__);
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!removalOutputProof(output,outputBinary,1u-removedElement,entityFlags)
                ||!caller.same(data))return fail(__LINE__);
            ++profiles;++readbacks;
        }
    for(const int entityFlags:{3,17})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false,false,entityFlags),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||!removeElement(data,1u))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!caller.same(data))return fail(__LINE__);
        ++refusals;
        dx_iface correctedReader;dx_data correctedData;
        if(!write(input,recipe(false,false,13),false,"AC1027")
            ||!correctedReader.fileImport(input.string(),&correctedData,false)
            ||!removeElement(correctedData,1u))return fail(__LINE__);
        const mlineRetargetControls::Snapshot corrected(correctedData);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&correctedData,false,true)
            ||!removalOutputProof(output,outputBinary,0u,13)
            ||!corrected.same(correctedData))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false,false,13),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||!removeElement(data,1u))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!removalOutputProof(output,outputBinary,0u,13)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed removal cap profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==24u&&readbacks==30u&&refusals==4u&&late==2u&&retries==6u;
}
bool runConsumedRemovalCapFlagsTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-removal-caps-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runConsumedRemovalCapFlags(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed removal cap artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedMultiRemoval(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-multi-removal-input.dxf",output=dir/"consumed-multi-removal-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u,boundaries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed multi-removal line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<" boundaries="<<boundaries<<'\n';return false;
    };
    const auto removeMiddleElements=[](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=4u)return false;
        auto& elements=data.mLineStyles.front().elements;
        elements.erase(elements.begin()+2);
        elements.erase(elements.begin()+1);
        return elements.size()==2u;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,fourElementRecipe(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!removeMiddleElements(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,{0u,3u})||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,fourElementRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!removeMiddleElements(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,{0u,3u})||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,fourElementRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
            ||data.mLineStyles.front().elements.size()!=4u)return fail(__LINE__);
        data.mLineStyles.front().elements.clear();
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++boundaries;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,fourElementRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!removeMiddleElements(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,{0u,3u})||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed multi-removal profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<"; boundaries="<<boundaries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u&&boundaries==2u;
}
bool runConsumedMultiRemovalTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-multi-removal-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedMultiRemoval(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed multi-removal artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedThreeRemoval(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-three-removal-input.dxf",output=dir/"consumed-three-removal-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed 4-to-3 removal line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto removeOne=[](dx_data& data,unsigned removed,std::vector<std::size_t>& survivors) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=4u||removed>=4u)return false;
        auto& elements=data.mLineStyles.front().elements;
        elements.erase(elements.begin()+static_cast<std::ptrdiff_t>(removed));
        survivors.clear();for(std::size_t i=0u;i<4u;++i)if(i!=removed)survivors.push_back(i);
        return elements.size()==survivors.size();
    };
    for(unsigned removed=0u;removed<4u;++removed)for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;std::vector<std::size_t> survivors;
        if(!write(input,fourElementRecipe(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!removeOne(data,removed,survivors))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;std::vector<std::size_t> survivors;
        if(!write(input,fourElementRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!removeOne(data,1u,survivors))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;std::vector<std::size_t> survivors;
        if(!write(input,fourElementRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!removeOne(data,2u,survivors))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed 4-to-3 removal positions="<<profiles/4u<<"; profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==16u&&readbacks==20u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedThreeRemovalTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-three-removal-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedThreeRemoval(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed 4-to-3 removal artifacts: "<<dir<<'\n';
    return passed;
}
template<class SourceRecipe>
bool runConsumedSurvivorSubsetRemoval(const std::filesystem::path& dir,unsigned sourceCount,
        unsigned targetCount,SourceRecipe sourceRecipe,const std::vector<double>& sourceOffsets,
        const std::vector<int>& sourceColors,const std::vector<std::string>& sourceLinetypes) {
    if(sourceCount<2u||sourceCount>14u
        ||(sourceCount==9u&&targetCount>8u)
        ||(sourceCount==10u&&targetCount>9u)
        ||targetCount==0u||targetCount>=sourceCount
        ||sourceOffsets.size()!=sourceCount||sourceColors.size()!=sourceCount
        ||sourceLinetypes.size()!=sourceCount)return false;
    const auto input=dir/("consumed-"+std::to_string(sourceCount)+"-to-"+std::to_string(targetCount)+"-input.dxf");
    const auto output=dir/("consumed-"+std::to_string(sourceCount)+"-to-"+std::to_string(targetCount)+"-output.dxf");
    std::vector<std::vector<std::size_t>> survivorSets;
    std::vector<std::size_t> selection(targetCount);
    for(std::size_t i=0u;i<selection.size();++i)selection[i]=i;
    for(;;) {
        survivorSets.push_back(selection);
        std::size_t at=targetCount;
        while(at>0u&&selection[at-1u]==sourceCount-targetCount+at-1u)--at;
        if(at==0u)break;
        ++selection[at-1u];
        for(std::size_t i=at;i<targetCount;++i)selection[i]=selection[i-1u]+1u;
    }
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed "<<sourceCount<<"-to-"<<targetCount<<" removal line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto retainSelection=[sourceCount,targetCount](dx_data& data,
            const std::vector<std::size_t>& survivors) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=sourceCount
            ||survivors.size()!=targetCount)return false;
        auto& elements=data.mLineStyles.front().elements;
        for(std::size_t i=elements.size();i>0u;--i)
            if(!std::binary_search(survivors.begin(),survivors.end(),i-1u))
                elements.erase(elements.begin()+static_cast<std::ptrdiff_t>(i-1u));
        return elements.size()==targetCount;
    };
    for(const auto& survivors:survivorSets) {
        for(bool sourceBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,sourceRecipe(sourceBinary),sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)||!retainSelection(data,survivors))return fail(__LINE__);
            const mlineRetargetControls::Snapshot caller(data);
            for(bool outputBinary:{false,true}) {
                dx_iface outputAdapter;
                if(!outputAdapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                    ||!multiRemovalOutputProof(output,outputBinary,survivors,sourceOffsets,sourceColors,sourceLinetypes)
                    ||!caller.same(data))return fail(__LINE__);
                ++profiles;++readbacks;
            }
        }
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;const auto& survivors=survivorSets.front();
        if(!write(input,sourceRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!retainSelection(data,survivors))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors,sourceOffsets,sourceColors,sourceLinetypes)
            ||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;const auto& survivors=survivorSets.back();
        if(!write(input,sourceRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!retainSelection(data,survivors))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors,sourceOffsets,sourceColors,sourceLinetypes)
            ||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed "<<sourceCount<<"-to-"<<targetCount<<" removal survivorSets="<<survivorSets.size()<<"; profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u*survivorSets.size()&&readbacks==profiles+4u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedSingleFromFour(const std::filesystem::path& dir) {
    return runConsumedSurvivorSubsetRemoval(dir,4u,1u,fourElementRecipe,
        {beforeOffsets[0],beforeOffsets[1],-1.25,-2.0},{1,3,4,5},
        {"ByLayer","Continuous","ByLayer","Continuous"});
}
bool runConsumedFiveReduction(const std::filesystem::path& dir,unsigned targetCount) {
    return runConsumedSurvivorSubsetRemoval(dir,5u,targetCount,fiveElementRecipe,
        {beforeOffsets[0],beforeOffsets[1],-1.25,-2.0,-2.5},{1,3,4,5,6},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer"});
}
bool runConsumedSourceCountRemovalMatrix(const std::filesystem::path& dir,unsigned sourceCount) {
    if(sourceCount<6u||sourceCount>8u)return false;
    std::vector<double> offsets;
    std::vector<int> colors;
    std::vector<std::string> linetypes;
    offsets.reserve(sourceCount);colors.reserve(sourceCount);linetypes.reserve(sourceCount);
    for(unsigned i=0u;i<sourceCount;++i) {
        offsets.push_back(consumedAppendOffset(i));
        colors.push_back(consumedAppendColor(i));
        linetypes.emplace_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const auto sourceRecipe=[sourceCount](bool binary) {
        if(sourceCount==6u)return sixElementRecipe(binary);
        if(sourceCount==7u)return sevenElementRecipe(binary);
        return eightElementRecipe(binary);
    };
    for(unsigned targetCount=1u;targetCount<sourceCount;++targetCount)
        if(!runConsumedSurvivorSubsetRemoval(dir,sourceCount,targetCount,sourceRecipe,
                offsets,colors,linetypes))return false;
    return true;
}
bool runConsumedSingleFromFourTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-single-from-four-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedSingleFromFour(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed 4-to-1 removal artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedFiveReductionTemporary(unsigned targetCount) {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-five-to-"+std::to_string(targetCount)+"-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedFiveReduction(dir,targetCount);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed 5-to-"<<targetCount<<" removal artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedSourceCountRemovalMatrixTemporary(unsigned sourceCount) {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-removal-source-"+std::to_string(sourceCount)+"-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedSourceCountRemovalMatrix(dir,sourceCount);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed source-count removal artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedNineReductionTemporary(unsigned targetCount) {
    if(targetCount==0u||targetCount>9u)return false;
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-nine-to-"+std::to_string(targetCount)+"-removal-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    std::vector<double> offsets;
    std::vector<int> colors;
    std::vector<std::string> linetypes;
    for(unsigned i=0u;i<9u;++i) {
        offsets.push_back(consumedAppendOffset(i));
        colors.push_back(consumedAppendColor(i));
        linetypes.emplace_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const bool passed=runConsumedSurvivorSubsetRemoval(dir,9u,targetCount,
        nineElementRecipe,offsets,colors,linetypes);
    if(passed) {
        std::error_code error;
        std::filesystem::remove_all(dir,error);
    } else {
        std::cerr<<"MLINE consumed 9-to-"<<targetCount<<" removal artifacts: "<<dir<<'\n';
    }
    return passed;
}
bool runConsumedTenReductionTemporary(unsigned targetCount) {
    if(targetCount==0u||targetCount>9u)return false;
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-ten-to-one-removal-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    std::vector<double> offsets;
    std::vector<int> colors;
    std::vector<std::string> linetypes;
    for(unsigned i=0u;i<10u;++i) {
        offsets.push_back(consumedAppendOffset(i));
        colors.push_back(consumedAppendColor(i));
        linetypes.emplace_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const bool passed=runConsumedSurvivorSubsetRemoval(dir,10u,targetCount,
        tenElementRecipe,offsets,colors,linetypes);
    if(passed) {
        std::error_code error;
        std::filesystem::remove_all(dir,error);
    } else {
        std::cerr<<"MLINE consumed 10-to-"<<targetCount<<" removal artifacts: "<<dir<<'\n';
    }
    return passed;
}
bool runConsumedElevenReductionTemporary(unsigned targetCount) {
    if(targetCount==0u||targetCount>10u)return false;
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-eleven-to-"+std::to_string(targetCount)+"-removal-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    std::vector<double> offsets;
    std::vector<int> colors;
    std::vector<std::string> linetypes;
    for(unsigned i=0u;i<11u;++i) {
        offsets.push_back(consumedAppendOffset(i));
        colors.push_back(consumedAppendColor(i));
        linetypes.emplace_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const bool passed=runConsumedSurvivorSubsetRemoval(dir,11u,targetCount,
        elevenElementRecipe,offsets,colors,linetypes);
    if(passed) {
        std::error_code error;
        std::filesystem::remove_all(dir,error);
    } else {
        std::cerr<<"MLINE consumed 11-to-"<<targetCount<<" removal artifacts: "<<dir<<'\n';
    }
    return passed;
}
bool runConsumedTwelveReductionTemporary(unsigned targetCount) {
    if(targetCount==0u||targetCount>11u)return false;
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-twelve-to-"+std::to_string(targetCount)+"-removal-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    std::vector<double> offsets;
    std::vector<int> colors;
    std::vector<std::string> linetypes;
    for(unsigned i=0u;i<12u;++i) {
        offsets.push_back(consumedAppendOffset(i));
        colors.push_back(consumedAppendColor(i));
        linetypes.emplace_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const bool passed=runConsumedSurvivorSubsetRemoval(dir,12u,targetCount,
        twelveElementRecipe,offsets,colors,linetypes);
    if(passed) {
        std::error_code error;
        std::filesystem::remove_all(dir,error);
    } else {
        std::cerr<<"MLINE consumed 12-to-"<<targetCount<<" removal artifacts: "<<dir<<'\n';
    }
    return passed;
}
bool runConsumedThirteenReductionTemporary(unsigned targetCount) {
    if(targetCount==0u||targetCount>12u)return false;
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-thirteen-to-"+std::to_string(targetCount)+"-removal-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    std::vector<double> offsets;
    std::vector<int> colors;
    std::vector<std::string> linetypes;
    for(unsigned i=0u;i<13u;++i) {
        offsets.push_back(consumedAppendOffset(i));
        colors.push_back(consumedAppendColor(i));
        linetypes.emplace_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const auto sourceRecipe=[](bool binary) {
        return consumedSourceCountRecipe(binary,13u);
    };
    const bool passed=runConsumedSurvivorSubsetRemoval(dir,13u,targetCount,
        sourceRecipe,offsets,colors,linetypes);
    if(passed) {
        std::error_code error;
        std::filesystem::remove_all(dir,error);
    } else {
        std::cerr<<"MLINE consumed 13-to-"<<targetCount<<" removal artifacts: "<<dir<<'\n';
    }
    return passed;
}
bool runConsumedFourteenReductionTemporary(unsigned targetCount) {
    if(targetCount==0u||targetCount>13u)return false;
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-fourteen-to-"+std::to_string(targetCount)+"-removal-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    std::vector<double> offsets;
    std::vector<int> colors;
    std::vector<std::string> linetypes;
    for(unsigned i=0u;i<14u;++i) {
        offsets.push_back(consumedAppendOffset(i));
        colors.push_back(consumedAppendColor(i));
        linetypes.emplace_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const auto sourceRecipe=[](bool binary) {
        return consumedSourceCountRecipe(binary,14u);
    };
    const bool passed=runConsumedSurvivorSubsetRemoval(dir,14u,targetCount,
        sourceRecipe,offsets,colors,linetypes);
    if(passed) {
        std::error_code error;
        std::filesystem::remove_all(dir,error);
    } else {
        std::cerr<<"MLINE consumed 14-to-"<<targetCount<<" removal artifacts: "<<dir<<'\n';
    }
    return passed;
}
bool runConsumedThreeElementReduction(const std::filesystem::path& dir,unsigned targetCount) {
    if(targetCount!=1u&&targetCount!=2u)return false;
    const auto input=dir/("consumed-three-to-"+std::to_string(targetCount)+"-removal-input.dxf");
    const auto output=dir/("consumed-three-to-"+std::to_string(targetCount)+"-removal-output.dxf");
    const std::vector<double> sourceOffsets{beforeOffsets[0],beforeOffsets[1],-1.25};
    const std::vector<int> sourceColors{1,3,4};
    const std::vector<std::string> sourceLinetypes{"ByLayer","Continuous","ByLayer"};
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed 3-to-"<<targetCount<<" removal line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto reduce=[](dx_data& data,unsigned selection,unsigned target,std::vector<std::size_t>& survivors) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=3u||selection>=3u
            ||(target!=1u&&target!=2u))return false;
        auto& elements=data.mLineStyles.front().elements;
        survivors.clear();
        for(std::size_t i=0u;i<3u;++i)
            if((target==1u&&i==selection)||(target==2u&&i!=selection))survivors.push_back(i);
        for(std::size_t i=elements.size();i>0u;--i)
            if(std::find(survivors.begin(),survivors.end(),i-1u)==survivors.end())
                elements.erase(elements.begin()+static_cast<std::ptrdiff_t>(i-1u));
        return elements.size()==survivors.size();
    };
    for(unsigned selection=0u;selection<3u;++selection)for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;std::vector<std::size_t> survivors;
        if(!write(input,threeElementRecipe(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!reduce(data,selection,targetCount,survivors))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors,sourceOffsets,sourceColors,sourceLinetypes)
            ||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;std::vector<std::size_t> survivors;
        if(!write(input,threeElementRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!reduce(data,1u,targetCount,survivors))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors,sourceOffsets,sourceColors,sourceLinetypes)
            ||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;std::vector<std::size_t> survivors;
        if(!write(input,threeElementRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!reduce(data,2u,targetCount,survivors))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!multiRemovalOutputProof(output,outputBinary,survivors,sourceOffsets,sourceColors,sourceLinetypes)
            ||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed 3-to-"<<targetCount<<" removal selections="<<profiles/4u<<"; profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==12u&&readbacks==16u&&refusals==2u&&late==2u&&retries==4u;
}
bool runConsumedThreeToTwoRemoval(const std::filesystem::path& dir) {
    return runConsumedThreeElementReduction(dir,2u);
}
bool runConsumedThreeToTwoRemovalTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-three-to-two-removal-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedThreeToTwoRemoval(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed 3-to-2 removal artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedThreeToOneRemovalTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-three-to-one-removal-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedThreeElementReduction(dir,1u);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed 3-to-1 removal artifacts: "<<dir<<'\n';
    return passed;
}
}

namespace headerMaterialControls {
using namespace materialConsumerControls;
Tags recipe(const std::filesystem::path& dir,const std::string& version,const std::string& material){
    auto source=materialConsumerControls::recipe(dir,version,false);
    if(!material.empty()){auto end=std::find(source.begin(),source.end(),std::make_pair(0,std::string("ENDSEC")));source.insert(end,{{9,"$CMATERIAL"},{347,material}});}
    return source;
}
bool noTemporaries(const std::filesystem::path& dir){
    for(const auto& entry:std::filesystem::directory_iterator(dir))if(entry.path().filename().string().find(".libdxfrw-")!=std::string::npos)return false;return true;
}
void erase(DRW_Header& header,const std::string& name){const auto found=header.vars.find(name);if(found!=header.vars.end()){delete found->second;header.vars.erase(found);}}
std::uint32_t number(const std::string& text){return static_cast<std::uint32_t>(std::stoull(text,nullptr,16));}
bool proof(const std::vector<Wire>& fields,unsigned mode,std::size_t& count,bool direct=false){
    bool header=false;std::string variable,material;unsigned materialVars=0u,materialFields=0u,seeds=0u;
    std::uint32_t seed=0u,maximum=0u;
    for(std::size_t i=0u;i<fields.size();++i){const auto& tag=fields[i];
        if(tag.code==0&&tag.text=="SECTION"&&i+1u<fields.size()){header=fields[i+1u].text=="HEADER";variable.clear();}
        if(tag.code==0&&tag.text=="ENDSEC"){header=false;variable.clear();}
        if(header){if(tag.code==9){variable=tag.text;if(variable=="$CMATERIAL")++materialVars;}
            else if(variable=="$CMATERIAL"){if(tag.code!=347)return false;material=tag.text;++materialFields;}
            else if(variable=="$HANDSEED"&&tag.code==5){seed=number(tag.text);++seeds;}}
        else if(tag.code==5||tag.code==105)maximum=std::max(maximum,number(tag.text));
    }
    if(seeds!=1u||seed<=maximum||materialVars!=(mode?1u:0u)||materialFields!=(mode?1u:0u))return false;count+=4u;
    if(mode==1u){if(number(material)!=0u)return false;++count;}
    if(mode>=2u){const auto rows=records(fields);const auto target=std::find_if(rows.begin(),rows.end(),[&](const auto& row){return row.name=="MATERIAL"&&row.id==material;});
        if(target==rows.end()||(!direct&&target->label!=(mode==3u?"OtherPaint":"Paint"))||material=="2"||material=="3")return false;
        const auto owner=std::find_if(rows.begin(),rows.end(),[&](const auto& row){return row.name=="DICTIONARY"&&row.id==target->owner;});if(owner==rows.end())return false;count+=4u;}
    return true;
}
bool readback(const std::filesystem::path& path,unsigned mode){
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false))return false;
    std::uint32_t handle=0u;bool present=false;if(!data.headerC.getDxfMaterialReferenceHandle(handle,present)||present!=(mode!=0u))return false;
    if(mode<2u)return handle==0u;
    for(const auto& material:data.materials)if(material.handle==handle)return material.m_name==(mode==3u?"OtherPaint":"Paint");return false;
}
struct Editing:dx_iface {
    unsigned phase=0u,copy=0u;bool active=true,copyOnly=false,inactive=false;std::function<void()> change;
    void writeHeader(DRW_Header& header)override{dx_iface::writeHeader(header);inactive=A::headerInactive(*this);
        if(active&&phase==0u){if(copyOnly){if(copy==0u)header.addStr("$CMATERIAL","3",347);if(copy==1u)erase(header,"$CMATERIAL");if(copy==2u)header.addStr("CMATERIAL","2",347);}else change();}}
    void writeLayers()override{if(active&&phase==1u)change();dx_iface::writeLayers();}
    void writeEntities()override{dx_iface::writeEntities();if(active&&phase==2u)change();}
    bool finalizeDxfWrite()override{if(active&&phase==3u)change();return dx_iface::finalizeDxfWrite();}
};
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t mutations=0u;
    bool finalizeDxfWrite()override{
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);const std::string bytes((std::istreambuf_iterator<char>(input)),{});
        std::size_t begin=0u,end=0u;for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].text=="SECTION"&&fields[i+1u].text=="HEADER"){
            begin=fields[i+1u].begin;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;}
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);dxfRW::DxfHeaderWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        if(!A::headerReplay(*this,view))return false;
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==9&&fields[i].text=="$CMATERIAL"){
            for(unsigned mode=0u;mode<8u;++mode){const auto& name=fields[i];const auto& value=fields[i+1u];auto changed=body;
                if(mode==0u)changed.at(name.value-begin+1u)='X';
                if(mode==1u)changed.at(value.value-begin)=changed.at(value.value-begin)=='F'?'E':'F';
                if(mode==2u)changed.erase(name.begin-begin,value.end-name.begin);
                if(mode==3u)changed.insert(name.begin-begin,body.substr(name.begin-begin,value.end-name.begin));
                if(mode==4u)changed.insert(value.begin-begin,body.substr(value.begin-begin,value.end-value.begin));
                if(mode==5u)changed.at(name.value-begin+1u)='c';
                if(mode==6u)changed.erase(name.value-begin,1u);
                if(mode==7u){if(binary)changed.at(value.begin-begin)=static_cast<char>(346&255);else changed.at(value.begin-begin)='2';}
                auto bad=view;bad.bytes=changed;if(A::headerReplay(*this,bad)||!A::headerReplay(*this,view))return false;++mutations;
            }
            break;
        }
        return dx_iface::finalizeDxfWrite();
    }
};
struct Direct:dx_iface {
    dx_data data;dxfRW& output;std::string material="2";std::uint32_t materialHandle=0xEA02u;bool bare=false;unsigned provider=0u;long allocation=-1;bool inspected=false;std::size_t inventory=0u;
    explicit Direct(dxfRW& writer):output(writer){cData=&data;currentBlock=data.mBlock;}
    void writeHeader(DRW_Header& header)override{if(!material.empty())header.addStr(bare?"CMATERIAL":"$CMATERIAL",material,347);if(allocation>=0)materialAllocationCountdown=allocation;}
    void writeBlocks()override{}void writeBlockRecords()override{}void writeLayers()override{}void writeLTypes()override{}void writeTextstyles()override{}
    void writeVports()override{}void writeDimstyles()override{}void writeAppId()override{}
    void emit(){DRW_Material value;value.handle=materialHandle;value.parentHandle=0xCu;value.m_name="Direct Paint";output.writeMaterial(&value);}
    void writeEntities()override{if(provider==2u){DRW_Line value;value.handle=2u;value.secPoint=DRW_Coord(1,2,3);output.writeLine(&value);}if(provider==3u)emit();}
    void writeObjects()override{if(provider==0u)emit();}
    bool finalizeDxfWrite()override{materialAllocationCountdown=-1;inventory=output.dxfWriteRecordHandleCount(materialHandle);return true;}
};
bool run(const std::filesystem::path& dir){
    const auto input=dir/"input.dxf",output=dir/"output.dxf";std::size_t profiles=0u,fields=0u,readbacks=0u,callbacks=0u,retries=0u,invalid=0u,mutations=0u,direct=0u,guards=0u,faults=0u,unreached=0u,fast=0u,diagnostics=0u;
    const auto fail=[&](int line){materialAllocationCountdown=-1;std::cerr<<"HEADER binding line="<<line<<" profiles="<<profiles<<" callbacks="<<callbacks<<" direct="<<direct<<" faults="<<faults<<'\n';return false;};
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool inputBinary:{false,true})for(bool binary:{false,true})for(unsigned mode=0u;mode<3u;++mode)for(bool bare:{false,true}){
        if(mode==0u&&bare)continue; // absence has no spelling variant
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        dx_iface writer;dx_data data;if(!write(input,recipe(dir,version,mode==2u?"2":mode==1u?"0":""),inputBinary,version)||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(bare&&mode){erase(data.headerC,"$CMATERIAL");data.headerC.addStr("CMATERIAL",mode==2u?"2":"0",347);}
        if(!writer.fileExport(output.string(),v,binary,&data,false)||!proof(wire(output,binary),mode,fields)||!readback(output,mode))return fail(__LINE__);++profiles;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned what=0u;what<7u;++what){
        Editing writer;writer.phase=phase;dx_data data;if(!write(input,recipe(dir,"AC1027","2"),binary,"AC1027")||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto saved=data.headerC;const auto generation=data.importGeneration;const auto owner=data.materials.front().parentHandle;
        writer.change=[&]{if(what==0u)data.headerC.addStr("$CMATERIAL","3",347);if(what==1u)erase(data.headerC,"$CMATERIAL");if(what==2u)data.headerC.addStr("CMATERIAL","2",347);
            if(what==3u)++data.importGeneration;if(what==4u)data.sourceFormat=dx_source_format::Unknown;if(what==5u)data.sourceVersion=DRW::AC1024;if(what==6u)data.materials.front().parentHandle=0xEBADu;};
        sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;
        writer.active=false;data.headerC=saved;data.importGeneration=generation;data.sourceFormat=dx_source_format::DXF;data.sourceVersion=DRW::AC1027;data.materials.front().parentHandle=owner;
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output,2u))return fail(__LINE__);++retries;
    }
    for(bool binary:{false,true}){
        Editing writer;writer.copyOnly=true;dx_data data;if(!write(input,recipe(dir,"AC1027","2"),binary,"AC1027")||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);
        for(unsigned copy=0u;copy<3u;++copy){writer.copy=copy;sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;
            writer.active=false;if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;writer.active=true;}
        writer.active=false;const auto saved=data.headerC;
        for(const auto& bad:std::vector<std::string>{"EBAD","C","+2"," 2","2 ","0x2","100000000","FFFFFFFF","00000000000000002",std::string("2\0F",3)}){
            data.headerC.addStr("$CMATERIAL",bad,347);sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++invalid;
            data.headerC=saved;if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
        }
        for(unsigned malformed=0u;malformed<3u;++malformed){if(malformed==0u)data.headerC.addInt("$CMATERIAL",2,347);if(malformed==1u)data.headerC.addStr("$CMATERIAL","2",340);if(malformed==2u)data.headerC.addStr("CMATERIAL","2",347);
            sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++invalid;data.headerC=saved;
            if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;}
        data.headerC.addStr("$CMATERIAL","0000000000000003",347);
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!proof(wire(output,binary),3u,fields)||!readback(output,3u))return fail(__LINE__);data.headerC=saved;
        const auto previous=dir/(binary?"captured-binary.dxf":"captured-ascii.dxf");if(!writer.fileExport(previous.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        Replay replay;replay.previous=previous;replay.binary=binary;if(!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);mutations+=replay.mutations;
        erase(data.headerC,"$CMATERIAL");writer.active=true;writer.copy=0u;sentinel(output);
        if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;writer.active=false;
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output,0u))return fail(__LINE__);++retries;
        Editing plain;plain.active=false;dx_data ordinary;const Tags empty{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,"AC1027"},{0,"ENDSEC"},{0,"EOF"}};
        if(!write(input,empty,binary,"AC1027")||!plain.fileImport(input.string(),&ordinary,false)||!plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false)||!plain.inactive)return fail(__LINE__);++fast;
        plain.active=true;plain.change=[&]{ordinary.headerC.addStr("$CMATERIAL","2",347);};sentinel(output);
        if(plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false)||!kept(output))return fail(__LINE__);++callbacks;plain.active=false;erase(ordinary.headerC,"$CMATERIAL");
        if(!plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false))return fail(__LINE__);++retries;
        ordinary.headerC.addStr("$CMATERIAL","0",347);if(!plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false)||!proof(wire(output,binary),1u,fields)||!readback(output,1u))return fail(__LINE__);++fast;
        dxfRW target(output.string().c_str());target.setHandleRemap({{2u,0xEA02u},{0xEA02u,0xEA12u}});Direct codec(target);codec.bare=true;codec.materialHandle=0xEA12u;
        sentinel(output);if(target.write(&codec,DRW::AC1027,binary)||!kept(output))return fail(__LINE__);++callbacks;
        codec.material="EA02";if(!target.write(&codec,DRW::AC1027,binary)||codec.inventory!=1u||!proof(wire(output,binary),2u,fields,true))return fail(__LINE__);++direct;++retries;
        // The default plot-style graph independently enables inventory even
        // when HEADER has no current-material reference.
        codec.material.clear();if(!target.write(&codec,DRW::AC1027,binary)||codec.inventory!=1u||!proof(wire(output,binary),0u,fields,true))return fail(__LINE__);++direct;
        codec.material="EA02";
        unsigned guard=0u;target.setDxfHeaderWriteInspector([&](const auto& view){codec.inspected=true;if(view.bytes.empty()||view.bytes.find("ENDSEC")!=std::string_view::npos)return false;
            if(guard==1u)return false;if(guard==2u)throw std::runtime_error("authored HEADER inspector failure");if(guard==3u)target.setDxfHeaderWriteInspector({});if(guard==4u&&target.write(&codec,DRW::AC1027,binary))return false;return true;});
        if(!target.write(&codec,DRW::AC1027,binary)||!codec.inspected||!proof(wire(output,binary),2u,fields,true))return fail(__LINE__);++direct;
        for(guard=1u;guard<=4u;++guard){sentinel(output);if(target.write(&codec,DRW::AC1027,binary)||!kept(output))return fail(__LINE__);++guards;const auto old=guard;guard=0u;
            if(!target.write(&codec,DRW::AC1027,binary)||!proof(wire(output,binary),2u,fields,true))return fail(__LINE__);++retries;guard=old;}guard=0u;
        for(unsigned provider=1u;provider<4u;++provider){codec.provider=provider;sentinel(output);if(target.write(&codec,DRW::AC1027,binary)||!kept(output))return fail(__LINE__);++invalid;
            codec.provider=0u;if(!target.write(&codec,DRW::AC1027,binary))return fail(__LINE__);++retries;}
        for(long offset=0;offset<64;++offset){codec.allocation=offset;const auto before=materialFailedAllocations;sentinel(output);materialAllocationPersistent=true;const bool good=target.write(&codec,DRW::AC1027,binary);materialAllocationPersistent=false;materialAllocationCountdown=-1;
            if(materialFailedAllocations!=before){if(good||!kept(output)||!noTemporaries(dir))return fail(__LINE__);const auto diagnostic=target.getLastDiagnostic();if(!diagnostic.failed())return fail(__LINE__);if(diagnostic.code.empty()&&diagnostic.message.empty())++diagnostics;++faults;}else{if(!good)return fail(__LINE__);++unreached;}
            codec.allocation=-1;if(!target.write(&codec,DRW::AC1027,binary)||!proof(wire(output,binary),2u,fields,true))return fail(__LINE__);++retries;
        }
        for(const auto legacy:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018}){codec.material="0";sentinel(output);if(target.write(&codec,legacy,binary)||!kept(output))return fail(__LINE__);++invalid;}
    }
    for(bool binary:{false,true})for(unsigned malformed=0u;malformed<6u;++malformed){
        auto source=recipe(dir,"AC1027","2");const auto where=std::find(source.begin(),source.end(),std::make_pair(9,std::string("$CMATERIAL")))-source.begin();
        if(malformed==0u)source.insert(source.begin()+where+2,{{347,"3"}});
        if(malformed==1u)source.insert(source.begin()+where+2,{{9,"$CMATERIAL"},{347,"3"}});
        if(malformed==2u)source[static_cast<std::size_t>(where)+1u]={70,"2"};
        if(malformed==3u)source.insert(source.begin()+where+2,{{1,"extra"}});
        if(malformed==4u)source.insert(source.begin()+where+2,{{9,"CMATERIAL"},{347,"2"}});
        if(malformed==5u)source.erase(source.begin()+where+1);
        dx_iface writer;dx_data data;if(!write(input,source,binary,"AC1027")||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);
        sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++invalid;
        dx_data corrected;if(!write(input,recipe(dir,"AC1027","2"),binary,"AC1027")||!writer.fileImport(input.string(),&corrected,false)
            ||!writer.fileExport(output.string(),DRW::AC1027,binary,&corrected,false)||!readback(output,2u))return fail(__LINE__);++retries;
    }
    std::cout<<"HEADER material profiles="<<profiles<<"; independent fields="<<fields<<"; readbacks="<<readbacks<<"; callback rollbacks="<<callbacks<<"; corrected retries="<<retries<<"; malformed/target refusals="<<invalid
        <<"; staged field refusals="<<mutations<<"; direct profiles="<<direct<<"; inspector guards="<<guards<<"; reached post-header writer faults="<<faults<<"; unreached offsets="<<unreached<<"; scalar-only diagnostics="<<diagnostics<<"; inactive/null2D profiles="<<fast<<'\n';
    return profiles==80u&&readbacks==80u&&callbacks==68u&&invalid==52u&&retries==248u&&mutations==16u&&direct==6u&&guards==8u&&faults+unreached==128u&&diagnostics==faults&&fast==4u;
}
}
void testHeaderMaterialBindings(TestContext& t){
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-header-material-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=headerMaterialControls::run(dir);if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"HEADER material evidence: "<<dir<<'\n';
    t.expect(passed,"HEADER material output, closure and failure recovery");
}
}

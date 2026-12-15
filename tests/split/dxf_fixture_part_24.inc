namespace {
namespace mlineUnusedOffsetControls {
bool multiAppendControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-multi-append-input.dxf",output=dir/"mline-multi-append-output.dxf";
    unsigned profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u,empty=0u,injected=0u,detached=0u,boundary=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE multi append line="<<line<<" profiles="<<profiles
        <<" readbacks="<<readbacks<<" refusals="<<refusals<<" late="<<late<<" evidence="<<dir<<'\n';return false;};
    const auto append=[](dx_data& data) {
        auto& value=mlineRetargetControls::style(data,0xD2u);
        auto first=value.elements.front();first.offset=.875;first.color=4;first.linetype="ByLayer";
        auto second=first;second.offset=1.5;second.color=2;second.linetype="Continuous";
        value.elements.push_back(first);value.elements.push_back(second);
    };
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot caller(data);
        const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true);
        const bool bound=exported&&A::mlineRetargetProofBound(adapter,0u);
        const bool matched=exported&&appendProof(output,binary,false,false,false,true);
        const bool unchanged=caller.same(data);
        if(!exported||!bound||!matched||!unchanged) {
            std::cerr<<"MLINE multi append sourceBinary="<<sourceBinary<<" binary="<<binary<<" exported="<<exported
                <<" bound="<<bound<<" matched="<<matched<<" unchanged="<<unchanged<<'\n';return fail(__LINE__);
        }
        ++profiles;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<12u;++kind) {
        dx_iface adapter;dx_data data;auto source=recipe(binary);
        if(kind==9u) {
            bool style=false;unsigned changed=0u;
            for(auto& field:source) {
                if(field.first==0)style=field.second=="MLINESTYLE";
                if(style&&field.first==6&&field.second=="Continuous"){field.second="ByLayer";++changed;}
            }
            if(changed!=2u)return fail(__LINE__);
        }
        if(!write(input,source,binary,"AC1027"))return fail(__LINE__);
        if(kind==9u) {
            unsigned styles=0u;
            for(const auto& row:mlineStyleAuthorityControls::records(input,binary))if(row.type=="MLINESTYLE") {
                std::vector<std::string> types;for(const auto& field:row.fields)if(field.first==6)types.push_back(field.second);
                if(types!=std::vector<std::string>{"ByLayer","ByLayer"})return fail(__LINE__);++styles;
            }
            if(styles!=2u)return fail(__LINE__);
        }
        if(!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot correct(data);auto& target=mlineRetargetControls::style(data,0xD2u);
        std::function<void()> restore;
        if(kind==0u)target.elements.back().offset=std::numeric_limits<double>::quiet_NaN();
        if(kind==1u)target.elements.back().color24=0x123456;
        if(kind==2u)target.elements.back().linetype="MISSING_LTYPE";
        if(kind==3u)target.elements.back().linetype=std::string("\xC3(",2u);
        if(kind==4u)mlineRetargetControls::rawValue(data,0xD2u,71,"4");
        if(kind==5u)mlineRetargetControls::request(data,1u);
        if(kind==6u)mlineRetargetControls::request(data,2u);
        if(kind==7u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==8u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==9u)restore=A::unqualifyMLineLinetypeOrigin(data,0x102u);
        if(kind==10u){target.elements.front().offset=.75;rawOffset(data,0xD2u,0u,.875);}
        if(kind==11u)target.elements[2].linetype="MISSING_FIRST_LTYPE";
        if(kind>=7u&&kind<=9u&&!restore)return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,false,false,true,kind==9u)||!correct.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(bool firstAdded:{false,true}) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;auto& elements=mlineRetargetControls::style(data,0xD2u).elements;
            elements[firstAdded?2u:3u].offset+=.125;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,false,false,true)||!caller.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface sourceReader;dx_data source;
        if(!write(input,recipe(binary),binary,"AC1027")||!sourceReader.fileImport(input.string(),&source,false))return fail(__LINE__);
        const auto consumers=mlineStyleAuthorityControls::consumers(source);if(consumers.size()!=2u)return fail(__LINE__);
        const DRW_MLine injectedModel=*consumers.front();
        if(!write(input,noConsumers(binary),binary,"AC1027"))return fail(__LINE__);
        for(bool block:{false,true}) {
            InjectedMLine adapter;adapter.block=block;adapter.injected=injectedModel;dx_data data;
            if(!adapter.fileImport(input.string(),&data,false)||!mlineStyleAuthorityControls::consumers(data).empty())return fail(__LINE__);
            append(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!adapter.reached||!adapter.written||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!caller.same(data))return fail(__LINE__);++injected;adapter.active=false;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!appendProof(output,binary,true,false,false,true)||!caller.same(data))return fail(__LINE__);
            ++empty;++readbacks;++retries;
        }
    }
    struct RestoreList {
        dx_ifaceBlock* block;std::list<DRW_Entity*> original;
        explicit RestoreList(dx_ifaceBlock* value):block(value),original(value->ent) {}
        void restore() noexcept {if(block){block->ent.swap(original);block=nullptr;}}
        ~RestoreList(){restore();}
    };
    for(bool binary:{false,true})for(unsigned mask=1u;mask<=3u;++mask) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot correct(data);dx_ifaceBlock* block=nullptr;
        for(auto* candidate:data.blocks)if(candidate)for(const auto* entity:candidate->ent)if(dynamic_cast<const DRW_MLine*>(entity)) {
            if(block&&block!=candidate)return fail(__LINE__);block=candidate;
        }
        if(!data.mBlock||!block)return fail(__LINE__);RestoreList model(data.mBlock),named(block);
        const auto detach=[](dx_ifaceBlock* value){const auto before=value->ent.size();
            value->ent.remove_if([](const DRW_Entity* entity){return dynamic_cast<const DRW_MLine*>(entity)!=nullptr;});
            return before==value->ent.size()+1u;};
        if(((mask&1u)&&!detach(data.mBlock))||((mask&2u)&&!detach(block)))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        model.restore();named.restore();if(!refused||!correct.same(data))return fail(__LINE__);++detached;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,false,false,true)||!correct.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned count:{253u,254u}) {
        auto fields=noConsumers(false);bool target=false;std::size_t declared=fields.size(),first=fields.size(),end=fields.size();
        for(std::size_t i=0u;i<fields.size();++i) {
            if(fields[i].first==0){if(target){end=i;break;}target=false;}
            if(fields[i]==std::make_pair(5,std::string("D2")))target=true;
            if(target&&fields[i].first==71)declared=i;
            if(target&&fields[i].first==49&&first==fields.size())first=i;
        }
        if(declared==fields.size()||first==fields.size()||end==fields.size())return fail(__LINE__);
        fields[declared].second=std::to_string(count);fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(first),fields.begin()+static_cast<std::ptrdiff_t>(end));
        Tags tuples;std::vector<double> expected;
        for(unsigned i=0u;i<count;++i){const double offset=static_cast<double>(i)/16;expected.push_back(offset);
            tuples.insert(tuples.end(),{{49,std::to_string(offset)},{62,std::to_string(i%7u+1u)},{6,i%2u?"Continuous":"ByLayer"}});}
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(first),tuples.begin(),tuples.end());
        dx_iface adapter;dx_data data;
        if(!write(input,fields,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!mlineStyleAuthorityControls::consumers(data).empty()
            ||mlineRetargetControls::style(data,0xD2u).elements.size()!=count)return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);append(data);const mlineRetargetControls::Snapshot caller(data);
        if(count==253u) {
            expected.push_back(.875);expected.push_back(1.5);
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!literal(output,binary,"RETARGET_BODY",expected)||!caller.same(data))return fail(__LINE__);
            dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false))return fail(__LINE__);
            unsigned found=0u;for(const auto& value:actual.mLineStyles)if(value.name=="RETARGET_BODY") {
                if(value.elements.size()!=255u)return fail(__LINE__);
                for(unsigned i=0u;i<count;++i)if(!equal(value.elements[i].offset,expected[i])
                    ||value.elements[i].color!=static_cast<int>(i%7u+1u)
                    ||value.elements[i].linetype!=(i%2u?"Continuous":"ByLayer"))return fail(__LINE__);
                if(!equal(value.elements[253].offset,.875)||value.elements[253].color!=4||value.elements[253].linetype!="ByLayer"
                    ||!equal(value.elements[254].offset,1.5)||value.elements[254].color!=2||value.elements[254].linetype!="Continuous")return fail(__LINE__);++found;
            }
            if(found!=1u||!mlineStyleAuthorityControls::consumers(actual).empty())return fail(__LINE__);++boundary;++readbacks;
        } else {
            sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
            original.restore(data);if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!literal(output,binary,"RETARGET_BODY",expected)||!original.same(data))return fail(__LINE__);
            ++boundary;++readbacks;++retries;
        }
    }
    std::cout<<"MLINE multi append profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; empty="<<empty<<"; injected="<<injected<<"; detached="<<detached
        <<"; boundary="<<boundary<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==58u&&refusals==24u&&late==16u&&empty==4u&&injected==4u&&detached==6u&&boundary==4u&&retries==52u;
}
bool subsequenceProof(const std::filesystem::path& path,bool binary,
        const std::vector<DRW_MLineElement>& expected,bool encodedNames=false);
bool removeControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-remove-input.dxf",output=dir/"mline-remove-output.dxf";
    unsigned profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u,empty=0u,injected=0u,zero=0u,composite=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE remove line="<<line<<" profiles="<<profiles
        <<" readbacks="<<readbacks<<" refusals="<<refusals<<" late="<<late
        <<" empty="<<empty<<" injected="<<injected<<" zero="<<zero<<" evidence="<<dir<<'\n';return false;};
    const auto remove=[](dx_data& data){mlineRetargetControls::style(data,0xD2u).elements.pop_back();};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        remove(data);const mlineRetargetControls::Snapshot caller(data);
        const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true);
        const bool bound=exported&&A::mlineRetargetProofBound(adapter,0u);
        const bool matched=exported&&appendProof(output,binary,false,true);
        const bool unchanged=caller.same(data);
        if(!exported||!bound||!matched||!unchanged) {
            std::cerr<<"MLINE remove sourceBinary="<<sourceBinary<<" binary="<<binary<<" exported="<<exported
                <<" bound="<<bound<<" matched="<<matched<<" unchanged="<<unchanged<<'\n';return fail(__LINE__);
        }
        ++profiles;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<10u;++kind) {
        dx_iface adapter;dx_data data;
        auto source=recipe(binary);
        if(kind==9u) {
            bool style=false,old=false;unsigned oldNames=0u,continuous=0u;
            for(auto& field:source) {
                if(field.first==0){style=field.second=="MLINESTYLE";old=false;}
                if(style&&field==std::make_pair(5,std::string("D")))old=true;
                if(style&&old&&field.first==6){++oldNames;if(field.second=="Continuous")field.second="ByLayer";}
            }
            if(oldNames!=2u)return fail(__LINE__);style=false;old=false;
            for(const auto& field:source) {
                if(field.first==0){style=field.second=="MLINESTYLE";old=false;}
                if(style&&field==std::make_pair(5,std::string("D2")))old=true;
                if(style&&field.first==6&&field.second=="Continuous") {if(!old)return fail(__LINE__);++continuous;}
            }
            if(continuous!=1u)return fail(__LINE__);
        }
        if(!write(input,source,binary,"AC1027"))return fail(__LINE__);
        if(kind==9u) {
            unsigned styles=0u;
            for(const auto& row:mlineStyleAuthorityControls::records(input,binary))if(row.type=="MLINESTYLE"&&(row.id=="D"||row.id=="D2")) {
                std::vector<std::string> types;for(const auto& field:row.fields)if(field.first==6)types.push_back(field.second);
                if(types!=(row.id=="D"?std::vector<std::string>{"ByLayer","ByLayer"}
                                      :std::vector<std::string>{"ByLayer","Continuous"}))return fail(__LINE__);
                ++styles;
            }
            if(styles!=2u)return fail(__LINE__);
        }
        if(!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot before(data);remove(data);const mlineRetargetControls::Snapshot correct(data);
        std::function<void()> restore;
        if(kind==0u)rawOffset(data,0xD2u,1u,-.625);
        if(kind==1u)mlineRetargetControls::rawValue(data,0xD2u,62,"8",2u);
        if(kind==2u)mlineRetargetControls::rawValue(data,0xD2u,6,"ByLayer",1u);
        if(kind==3u)mlineRetargetControls::request(data,1u);
        if(kind==4u)mlineRetargetControls::request(data,2u);
        if(kind==5u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==6u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==7u){before.restore(data);auto& elements=mlineRetargetControls::style(data,0xD2u).elements;elements.erase(elements.begin());elements.front().offset+=.125;elements.front().color=11;}
        if(kind==8u){before.restore(data);mlineRetargetControls::style(data,0xD2u).elements.clear();}
        if(kind==9u)restore=A::unqualifyMLineLinetypeOrigin(data,0x102u);
        if((kind==5u||kind==6u||kind==9u)&&!restore)return fail(__LINE__);
        if(kind==7u) {
            const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
            ++composite;++profiles;++readbacks;continue;
        }
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,true)||!correct.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        remove(data);const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements.front().offset+=.125;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,true)||!caller.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface sourceReader;dx_data source;
        if(!write(input,recipe(binary),binary,"AC1027")||!sourceReader.fileImport(input.string(),&source,false))return fail(__LINE__);
        const auto consumers=mlineStyleAuthorityControls::consumers(source);if(consumers.size()!=2u)return fail(__LINE__);
        const DRW_MLine injectedModel=*consumers.front();
        if(!write(input,noConsumers(binary),binary,"AC1027"))return fail(__LINE__);
        for(bool block:{false,true}) {
            InjectedMLine adapter;adapter.block=block;adapter.injected=injectedModel;dx_data data;
            if(!adapter.fileImport(input.string(),&data,false)||!mlineStyleAuthorityControls::consumers(data).empty())return fail(__LINE__);
            remove(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!adapter.reached||!adapter.written||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!caller.same(data))return fail(__LINE__);
            ++injected;adapter.active=false;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!appendProof(output,binary,true,true)||!caller.same(data))return fail(__LINE__);
            ++empty;++readbacks;++retries;
        }
        // Independently author an original one-element style; deleting its
        // last element remains unsupported, and retry preserves that source.
        auto one=recipe(false);bool selected=false;std::size_t count=one.size(),second=one.size(),end=one.size();unsigned seen=0u;
        for(std::size_t i=0u;i<one.size();++i) {
            if(one[i].first==0){if(selected){end=i;break;}selected=false;}
            if(one[i]==std::make_pair(5,std::string("D2")))selected=true;
            if(selected&&one[i].first==71)count=i;
            if(selected&&one[i].first==49&&++seen==2u)second=i;
        }
        if(count==one.size()||second==one.size()||end==one.size())return fail(__LINE__);
        one[count].second="1";one.erase(one.begin()+static_cast<std::ptrdiff_t>(second),one.begin()+static_cast<std::ptrdiff_t>(end));
        dx_iface adapter;dx_data data;
        if(!write(input,one,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||mlineRetargetControls::style(data,0xD2u).elements.size()!=1u)return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);remove(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++zero;original.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,true)||!original.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    std::cout<<"MLINE unused remove profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; empty="<<empty<<"; injected="<<injected<<"; zero="<<zero
        <<"; composite="<<composite<<"; retries="<<retries<<'\n';
    return profiles==6u&&readbacks==38u&&refusals==18u&&late==8u&&empty==4u&&injected==4u&&zero==2u
        &&composite==2u&&retries==32u;
}
bool removeFirstControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-remove-first-input.dxf",output=dir/"mline-remove-first-output.dxf";
    unsigned profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u,empty=0u,injected=0u,ambiguous=0u,composite=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE remove first line="<<line<<" profiles="<<profiles
        <<" readbacks="<<readbacks<<" refusals="<<refusals<<" late="<<late
        <<" empty="<<empty<<" ambiguous="<<ambiguous<<" composite="<<composite<<" evidence="<<dir<<'\n';return false;};
    const auto remove=[](dx_data& data) {
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;elements.erase(elements.begin());
    };
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        remove(data);const mlineRetargetControls::Snapshot caller(data);
        const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true);
        const bool bound=exported&&A::mlineRetargetProofBound(adapter,0u);
        const bool matched=exported&&appendProof(output,binary,false,true,true);
        const bool unchanged=caller.same(data);
        if(!exported||!bound||!matched||!unchanged) {
            std::cerr<<"MLINE remove first sourceBinary="<<sourceBinary<<" binary="<<binary<<" exported="<<exported
                <<" bound="<<bound<<" matched="<<matched<<" unchanged="<<unchanged<<'\n';return fail(__LINE__);
        }
        ++profiles;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<12u;++kind) {
        dx_iface adapter;dx_data data;auto source=recipe(binary);
        // Isolate ByLayer as an original dependency only of the removed first
        // tuple: the other MLINESTYLE and the surviving tuple use Continuous.
        if(kind==11u) {
            bool style=false,old=false;unsigned changed=0u;
            for(auto& field:source) {
                if(field.first==0){style=field.second=="MLINESTYLE";old=false;}
                if(style&&field==std::make_pair(5,std::string("D")))old=true;
                if(style&&old&&field.first==6&&field.second=="ByLayer"){field.second="Continuous";++changed;}
            }
            if(changed!=1u)return fail(__LINE__);
        }
        if(!write(input,source,binary,"AC1027"))return fail(__LINE__);
        if(kind==11u) {
            unsigned styles=0u;
            for(const auto& row:mlineStyleAuthorityControls::records(input,binary))if(row.type=="MLINESTYLE"&&(row.id=="D"||row.id=="D2")) {
                std::vector<std::string> types;for(const auto& field:row.fields)if(field.first==6)types.push_back(field.second);
                if(types!=(row.id=="D"?std::vector<std::string>{"Continuous","Continuous"}
                                      :std::vector<std::string>{"ByLayer","Continuous"}))return fail(__LINE__);++styles;
            }
            if(styles!=2u)return fail(__LINE__);
        }
        if(!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        remove(data);const mlineRetargetControls::Snapshot correct(data);
        std::function<void()> restore;
        if(kind==0u){auto& element=mlineRetargetControls::style(data,0xD2u).elements.front();element.offset+=.125;element.color=11;}
        if(kind==1u)rawOffset(data,0xD2u,0u,.75);
        if(kind==2u)mlineRetargetControls::rawValue(data,0xD2u,62,"8",1u);
        if(kind==3u)mlineRetargetControls::rawValue(data,0xD2u,6,"Continuous",0u);
        if(kind==4u)rawOffset(data,0xD2u,1u,-.625);
        if(kind==5u)mlineRetargetControls::rawValue(data,0xD2u,62,"8",2u);
        if(kind==6u)mlineRetargetControls::rawValue(data,0xD2u,6,"ByLayer",1u);
        if(kind==7u)mlineRetargetControls::request(data,1u);
        if(kind==8u)mlineRetargetControls::request(data,2u);
        if(kind==9u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==10u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==11u)restore=A::unqualifyMLineLinetypeOrigin(data,0x101u);
        if(kind>=9u&&!restore)return fail(__LINE__);
        if(kind==0u) {
            const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!A::mlineRetargetProofBound(adapter,0u)
                ||!appendProof(output,binary,false,true,false,false,false,false,&wanted)
                ||!caller.same(data))return fail(__LINE__);
            ++composite;++readbacks;continue;
        }
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,true,true)||!correct.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        remove(data);const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements.front().offset+=.125;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,true,true)||!caller.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface sourceReader;dx_data source;
        if(!write(input,recipe(binary),binary,"AC1027")||!sourceReader.fileImport(input.string(),&source,false))return fail(__LINE__);
        const auto consumers=mlineStyleAuthorityControls::consumers(source);if(consumers.size()!=2u)return fail(__LINE__);
        const DRW_MLine injectedModel=*consumers.front();
        if(!write(input,noConsumers(binary),binary,"AC1027"))return fail(__LINE__);
        for(bool block:{false,true}) {
            InjectedMLine adapter;adapter.block=block;adapter.injected=injectedModel;dx_data data;
            if(!adapter.fileImport(input.string(),&data,false)||!mlineStyleAuthorityControls::consumers(data).empty())return fail(__LINE__);
            remove(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!adapter.reached||!adapter.written||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!caller.same(data))return fail(__LINE__);++injected;adapter.active=false;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!appendProof(output,binary,true,true,true)||!caller.same(data))return fail(__LINE__);
            ++empty;++readbacks;++retries;
        }
        // Equal source tuples cannot distinguish which element was removed.
        auto identical=recipe(false);bool selected=false;unsigned element=0u,changed=0u;
        for(auto& field:identical) {
            if(field.first==0){selected=false;element=0u;}
            if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(!selected)continue;if(field.first==49){++element;if(element==2u){field.second="0.5";++changed;}}
            else if(element==2u&&field.first==62){field.second="5";++changed;}
            else if(element==2u&&field.first==6){field.second="ByLayer";++changed;}
        }
        if(changed!=3u)return fail(__LINE__);
        dx_iface adapter;dx_data data;
        if(!write(input,identical,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||mlineRetargetControls::style(data,0xD2u).elements.size()!=2u)return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);remove(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++ambiguous;original.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!literal(output,binary,"RETARGET_BODY",{.5,.5})||!original.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    std::cout<<"MLINE unused remove first profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; empty="<<empty<<"; injected="<<injected<<"; ambiguous="<<ambiguous
        <<"; composite="<<composite<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==42u&&refusals==22u&&late==8u&&empty==4u&&injected==4u&&ambiguous==2u
        &&composite==2u&&retries==36u;
}
Tags fourElementSource(bool binary,bool isolated=false,unsigned consumers=0u) {
    auto source=recipe(binary,false,consumers);bool selected=false;std::size_t count=source.size(),end=source.size();
    for(std::size_t i=0u;i<source.size();++i) {
        if(source[i].first==0){if(selected){end=i;break;}selected=false;}
        if(source[i]==std::make_pair(5,std::string("D2")))selected=true;
        if(selected&&source[i].first==71)count=i;
    }
    if(count==source.size()||end==source.size())throw std::runtime_error("four element source missing style");
    source[count].second="4";
    source.insert(source.begin()+static_cast<std::ptrdiff_t>(end),
        {{49,"0.875"},{62,"4"},{6,isolated?"Continuous":"ByLayer"},{49,"1.5"},{62,"2"},{6,isolated?"ByLayer":"Continuous"}});
    if(isolated) {
        bool style=false;unsigned seen=0u;
        for(auto& field:source) {
            if(field.first==0)style=field.second=="MLINESTYLE";
            if(style&&field.first==6&&field.second=="Continuous") {
                if(++seen<=2u)field.second="ByLayer";
            }
        }
        if(seen!=3u)throw std::runtime_error("isolated provider source mismatch");
    }
    return source;
}
bool removeTwoTailControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-remove-two-input.dxf",output=dir/"mline-remove-two-output.dxf";
    unsigned profiles=0u,refusals=0u,readbacks=0u,retries=0u,late=0u,ambiguous=0u,injected=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE remove two line="<<line<<" profiles="<<profiles
        <<" refusals="<<refusals<<" readbacks="<<readbacks<<" late="<<late<<" ambiguous="<<ambiguous
        <<" evidence="<<dir<<'\n';return false;};
    const auto remove=[](dx_data& data) {auto& e=mlineRetargetControls::style(data,0xD2u).elements;e.resize(2u);};
    const auto proof=[&](bool binary,bool isolated=false){return appendProof(output,binary,false,false,false,false,isolated,true);};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,fourElementSource(sourceBinary),sourceBinary,"AC1027")
            ||!literal(input,sourceBinary,"RETARGET_BODY",{.5,-.25,.875,1.5})
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        remove(data);const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!A::mlineRetargetProofBound(adapter,0u)||!proof(binary)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<12u;++kind) {
        const bool isolated=kind==10u;
        dx_iface adapter;dx_data data;
        if(!write(input,fourElementSource(binary,isolated),binary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot before(data);remove(data);const mlineRetargetControls::Snapshot correct(data);
        std::function<void()> restore;
        if(kind==0u){auto& element=mlineRetargetControls::style(data,0xD2u).elements.front();element.offset+=.125;element.color=11;}
        if(kind==1u)rawOffset(data,0xD2u,2u,.75);
        if(kind==2u)rawOffset(data,0xD2u,3u,.75);
        if(kind==3u)mlineRetargetControls::request(data,1u);
        if(kind==4u)mlineRetargetControls::request(data,2u);
        if(kind==5u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==6u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==7u){before.restore(data);auto& e=mlineRetargetControls::style(data,0xD2u).elements;e.erase(e.begin(),e.begin()+2);std::swap(e[0],e[1]);}
        if(kind==8u){before.restore(data);auto& e=mlineRetargetControls::style(data,0xD2u).elements;e.erase(e.begin());e.resize(1u);e.front().offset+=.125;e.front().color=11;}
        if(kind==9u){before.restore(data);auto& e=mlineRetargetControls::style(data,0xD2u).elements;e.erase(e.begin());std::swap(e[0],e[1]);}
        if(kind==10u)restore=A::unqualifyMLineLinetypeOrigin(data,0x102u);
        if(kind==11u){before.restore(data);mlineRetargetControls::style(data,0xD2u).elements.clear();}
        if((kind==5u||kind==6u||kind==10u)&&!restore)return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;
        correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(binary,isolated)||!correct.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,fourElementSource(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        remove(data);const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements[1].offset+=.125;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(binary)||!caller.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface sourceReader;dx_data sourceData;
        if(!write(input,fourElementSource(binary),binary,"AC1027")||!sourceReader.fileImport(input.string(),&sourceData,false))return fail(__LINE__);
        const auto consumers=mlineStyleAuthorityControls::consumers(sourceData);if(consumers.size()!=2u)return fail(__LINE__);
        const DRW_MLine injectedModel=*consumers.front();
        auto empty=fourElementSource(binary);
        for(std::size_t i=0u;i<empty.size();) {
            if(empty[i]!=std::make_pair(0,std::string("MLINE"))){++i;continue;}
            auto end=i+1u;while(end<empty.size()&&empty[end].first!=0)++end;
            empty.erase(empty.begin()+static_cast<std::ptrdiff_t>(i),empty.begin()+static_cast<std::ptrdiff_t>(end));
        }
        if(!write(input,empty,binary,"AC1027"))return fail(__LINE__);
        for(bool block:{false,true}) {
            InjectedMLine adapter;adapter.block=block;adapter.injected=injectedModel;dx_data data;
            if(!adapter.fileImport(input.string(),&data,false)||!mlineStyleAuthorityControls::consumers(data).empty())return fail(__LINE__);
            remove(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!adapter.reached||!adapter.written
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
            ++injected;adapter.active=false;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!appendProof(output,binary,true,false,false,false,false,true)||!caller.same(data))return fail(__LINE__);
            ++readbacks;++retries;
        }
        auto source=fourElementSource(binary);bool selected=false;unsigned element=0u,changed=0u;
        for(auto& field:source) {
            if(field.first==0){selected=false;element=0u;}
            if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(!selected)continue;
            if(field.first==49){++element;if(element==4u){field.second="-0.25";++changed;}}
            else if(element==4u&&field.first==62){field.second="7";++changed;}
            else if(element==4u&&field.first==6){field.second="Continuous";++changed;}
        }
        if(changed!=3u)return fail(__LINE__);
        dx_iface adapter;dx_data data;if(!write(input,source,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);remove(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++ambiguous;original.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!literal(output,binary,"RETARGET_BODY",{.5,-.25,.875,-.25})||!original.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    std::cout<<"MLINE remove two profiles="<<profiles<<" refusals="<<refusals<<" readbacks="<<readbacks
        <<" late="<<late<<" ambiguous="<<ambiguous<<" injected="<<injected<<" retries="<<retries<<'\n';
    return profiles==4u&&refusals==24u&&readbacks==42u&&late==8u&&ambiguous==2u&&injected==4u&&retries==38u;
}
bool subsequenceProof(const std::filesystem::path& path,bool binary,const std::vector<DRW_MLineElement>& expected,bool encodedNames) {
    using Row=mlineStyleAuthorityControls::Row;const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto fields=[](const Row& row,int code){std::vector<std::string> out;for(const auto& f:row.fields)if(f.first==code)out.push_back(f.second);return out;};
    std::map<std::string,const Row*> ids;const Row* root=nullptr;const Row* changed=nullptr;const Row* old=nullptr;
    for(const auto& row:rows){if(!row.id.empty()&&!ids.emplace(row.id,&row).second)return false;
        if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
        if(row.type=="MLINESTYLE"&&fields(row,2)==std::vector<std::string>{"RETARGET_BODY"}){if(changed)return false;changed=&row;}
        if(row.type=="MLINESTYLE"&&fields(row,2)==std::vector<std::string>{"OLD_BODY_NAME"}){if(old)return false;old=&row;}}
    const auto entry=[&](const Row& row,const std::string& key)->const Row* {
        const Row* out=nullptr;for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,key)) {
            const auto item=ids.find(row.fields[i+1u].second);if(out||row.fields[i+1u].first!=350||item==ids.end())return nullptr;out=item->second;}
        return out;};
    if(!root||!changed||!old)return false;const auto* owner=entry(*root,"ACAD_MLINESTYLE");
    if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id||changed->owner!=owner->id||old->owner!=owner->id
        ||entry(*owner,"RETARGET_STYLE")!=changed||entry(*owner,"EFFECTIVE_STYLE")!=old)return false;
    bool body=false,started=false;unsigned depth=0u,count=0u;std::vector<std::pair<int,std::string>> tuples;
    for(const auto& field:changed->fields){if(field.first==102){if(field.second=="}"){if(!depth)return false;--depth;}else ++depth;continue;}
        if(depth)continue;if(field.first==100){body=field.second=="AcDbMlineStyle";continue;}if(!body)continue;
        if(field.first==71){if(std::stoul(field.second)!=expected.size())return false;++count;}
        if(field.first==49)started=true;if(started&&(field.first==49||field.first==62||field.first==6))tuples.push_back(field);}
    if(depth||count!=1u||tuples.size()!=3u*expected.size())return false;
    for(std::size_t i=0u;i<expected.size();++i)if(tuples[3u*i].first!=49||!equal(std::stod(tuples[3u*i].second),expected[i].offset)
        ||tuples[3u*i+1u].first!=62||std::stoi(tuples[3u*i+1u].second)!=expected[i].color
        ||tuples[3u*i+2u]!=std::make_pair(6,encodedNames?materialBodyControls::encodedText(expected[i].linetype,"AC1027",binary):expected[i].linetype))return false;
    for(const auto& name:{std::string("ByLayer"),std::string("Continuous")}) {
        const Row* provider=nullptr;for(const auto& row:rows)if(row.type=="LTYPE"&&fields(row,2)==std::vector<std::string>{name}){if(provider)return false;provider=&row;}
        if(!provider||provider->section!="TABLES"||provider->id.empty())return false;const auto table=ids.find(provider->owner);
        if(table==ids.end()||table->second->type!="TABLE"||fields(*table->second,2)!=std::vector<std::string>{"LTYPE"})return false;}
    unsigned model=0u,block=0u;for(const auto& row:rows)if(row.type=="MLINE") {
        if(fields(row,340)!=std::vector<std::string>{old->id}||fields(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"})return false;
        const auto ownerRow=ids.find(row.owner);if(ownerRow==ids.end()||ownerRow->second->type!="BLOCK_RECORD")return false;
        const auto names=fields(*ownerRow->second,2);if(row.section=="ENTITIES"&&names==std::vector<std::string>{"*Model_Space"})++model;
        else if(row.section=="BLOCKS"&&names==std::vector<std::string>{"AuthorityBlock"})++block;else return false;}
    if(model!=1u||block!=1u)return false;
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false))return false;const DRW_MLineStyle* selected=nullptr;
    for(const auto& style:data.mLineStyles)if(style.name=="RETARGET_BODY"){if(selected)return false;selected=&style;}
    if(!selected||selected->elements.size()!=expected.size())return false;
    for(std::size_t i=0u;i<expected.size();++i)if(!equal(selected->elements[i].offset,expected[i].offset)
        ||selected->elements[i].color!=expected[i].color||selected->elements[i].linetype!=expected[i].linetype)return false;
    const auto consumers=mlineStyleAuthorityControls::consumers(data);
    return consumers.size()==2u&&mlineStyleAuthorityControls::geometry(*consumers[0],1)&&mlineStyleAuthorityControls::geometry(*consumers[1],4);
}
bool removalColorControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-removal-color-input.dxf",output=dir/"mline-removal-color-output.dxf";
    unsigned profiles=0u,refusals=0u,retries=0u,late=0u,ambiguous=0u,boundaries=0u;
    // Exercise the production precharge with byte-dominant long strings,
    // accumulated work, exact/one-below limits, and multiplication overflow.
    {
        std::vector<DRW_MLineElement> elements(2u);
        elements[0].linetype.assign(10000u,'A');elements[1].linetype.assign(10000u,'B');
        elements[0].colorName="red";elements[1].colorBookName="book";
        const std::size_t perPass=2u+20000u+3u+4u;
        std::size_t work=7u;
        if(!A::chargeMLineComparisons(elements,2u,work,7u+2u*perPass)||work!=7u+2u*perPass)return false;
        if(!A::chargeMLineComparisons(elements,3u,work,7u+5u*perPass)||work!=7u+5u*perPass)return false;
        work=7u;
        if(A::chargeMLineComparisons(elements,2u,work,6u+2u*perPass)||work!=7u)return false;
        if(A::chargeMLineComparisons(elements,(std::numeric_limits<std::size_t>::max)(),work,
                (std::numeric_limits<std::size_t>::max)())||work!=7u)return false;
        if(!A::chargeMLineComparisons(elements,0u,work,7u)||work!=7u)return false;
    }
    const auto fail=[&](int line){std::cerr<<"MLINE removal plus ACI line="<<line<<" profiles="<<profiles
        <<" refusals="<<refusals<<" retries="<<retries<<" late="<<late<<" ambiguous="<<ambiguous<<'\n';return false;};
    const auto edit=[](dx_data& data,unsigned mask){auto& e=mlineRetargetControls::style(data,0xD2u).elements;
        std::vector<DRW_MLineElement> keep;for(unsigned i=0u;i<4u;++i)if(mask&(1u<<i)){auto v=e[i];v.color=static_cast<int>(11u+i);keep.push_back(v);}e=keep;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned mask:{1u,5u,13u}) {
        dx_iface adapter;dx_data data;if(!write(input,fourElementSource(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,mask);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,0u)
            ||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++profiles;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<9u;++kind) {
        const bool isolated=kind==8u;dx_iface adapter;dx_data data;
        if(!write(input,fourElementSource(binary,isolated),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,isolated?9u:5u);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot correct(data);
        std::function<void()> restore;
        if(kind==0u)mlineRetargetControls::style(data,0xD2u).elements[0].color=-1;
        if(kind==1u)mlineRetargetControls::style(data,0xD2u).elements[1].color=257;
        if(kind==2u)rawOffset(data,0xD2u,1u,-.75);
        if(kind==3u)mlineRetargetControls::rawValue(data,0xD2u,62,"9",1u);
        if(kind==4u)mlineRetargetControls::request(data,1u);
        if(kind==5u)mlineRetargetControls::request(data,2u);
        if(kind==6u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==7u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==8u)restore=A::unqualifyMLineLinetypeOrigin(data,0x102u);
        if(kind>=6u&&!restore)return fail(__LINE__);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!correct.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,fourElementSource(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,5u);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements[0].color=9;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true}) {
        auto source=fourElementSource(binary);bool selected=false;unsigned element=0u,changed=0u;
        for(auto& field:source){if(field.first==0){selected=false;element=0u;}if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(!selected)continue;if(field.first==49){++element;if(element==3u){field.second="0.5";++changed;}}
            else if(element==3u&&field.first==6){field.second="ByLayer";++changed;}}
        if(changed!=2u)return fail(__LINE__);dx_iface adapter;dx_data data;
        if(!write(input,source,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);edit(data,1u);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++ambiguous;original.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!original.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool one:{false,true}) {
        auto source=fourElementSource(sourceBinary);bool selected=false;std::size_t count=source.size(),end=source.size();
        for(std::size_t i=0u;i<source.size();++i){if(source[i].first==0){if(selected){end=i;break;}selected=false;}
            if(source[i]==std::make_pair(5,std::string("D2")))selected=true;if(selected&&source[i].first==71)count=i;}
        if(count==source.size()||end==source.size())return fail(__LINE__);source[count].second="255";
        Tags added;for(unsigned i=0u;i<251u;++i)added.insert(added.end(),{{49,std::to_string(i+2u)},{62,"4"},{6,"ByLayer"}});
        source.insert(source.begin()+static_cast<std::ptrdiff_t>(end),added.begin(),added.end());
        dx_iface adapter;dx_data data;if(!write(input,source,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;if(elements.size()!=255u)return fail(__LINE__);
        if(one){const auto survivor=elements[127u];elements.assign(1u,survivor);}else elements.erase(elements.begin()+127);
        for(auto& e:elements)e.color=9;const auto wanted=elements;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++boundaries;
    }
    std::cout<<"MLINE removal plus ACI profiles="<<profiles<<" refusals="<<refusals<<" late="<<late<<" ambiguous="<<ambiguous<<" retries="<<retries<<" boundaries="<<boundaries<<'\n';
    return profiles==12u&&refusals==18u&&late==8u&&ambiguous==2u&&retries==28u&&boundaries==8u;
}
bool removalOffsetControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-removal-offset-input.dxf",output=dir/"mline-removal-offset-output.dxf";
    unsigned profiles=0u,compositions=0u,refusals=0u,retries=0u,late=0u,ambiguous=0u,boundaries=0u,crossProfile=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE removal plus offset line="<<line<<" profiles="<<profiles
        <<" compositions="<<compositions<<" refusals="<<refusals<<" retries="<<retries<<" late="<<late<<" ambiguous="<<ambiguous<<'\n';return false;};
    const auto edit=[](dx_data& data,unsigned mask,bool mixed){auto& e=mlineRetargetControls::style(data,0xD2u).elements;
        std::vector<DRW_MLineElement> keep;for(unsigned i=0u;i<4u;++i)if(mask&(1u<<i)){auto v=e[i];
            if(mixed&&i==0u)v.color=11;else v.offset+=8.0+double(i);keep.push_back(v);}e=keep;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned mask:{1u,5u,13u})for(bool mixed:{false,true}) {
        if(mixed&&mask==1u)continue;dx_iface adapter;dx_data data;
        if(!write(input,fourElementSource(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,mask,mixed);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,0u)
            ||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        if(mixed)++compositions;else ++profiles;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<12u;++kind) {
        const bool isolated=kind==11u;dx_iface adapter;dx_data data;
        if(!write(input,fourElementSource(binary,isolated),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,isolated?9u:5u,false);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot correct(data);
        std::function<void()> restore;
        if(kind==0u)mlineRetargetControls::style(data,0xD2u).elements[0].color=11;
        if(kind==1u)mlineRetargetControls::style(data,0xD2u).elements[0].offset=(std::numeric_limits<double>::quiet_NaN)();
        if(kind==2u)mlineRetargetControls::style(data,0xD2u).elements[1].offset=(std::numeric_limits<double>::infinity)();
        if(kind==3u)rawOffset(data,0xD2u,1u,-.75);
        if(kind==4u)mlineRetargetControls::rawValue(data,0xD2u,62,"9",1u);
        if(kind==5u)mlineRetargetControls::request(data,1u);
        if(kind==6u)mlineRetargetControls::request(data,2u);
        if(kind==7u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==8u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==9u)mlineRetargetControls::style(data,0xD2u).elements[0].linetype="Continuous";
        if(kind==10u)mlineRetargetControls::style(data,0xD2u).elements[0].color=257;
        if(kind==11u)restore=A::unqualifyMLineLinetypeOrigin(data,0x102u);
        if((kind==7u||kind==8u||kind==11u)&&!restore)return fail(__LINE__);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!correct.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,fourElementSource(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,5u,false);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements[0].offset+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true})for(bool overlap:{false,true}) {
        auto source=fourElementSource(binary);bool selected=false;unsigned element=0u,changed=0u;
        if(!overlap)for(auto& field:source){if(field.first==0){selected=false;element=0u;}if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(!selected)continue;if(field.first==49)++element;
            else if(element==3u&&field.first==62){field.second="5";++changed;}}
        if(!overlap&&changed!=1u)return fail(__LINE__);dx_iface adapter;dx_data data;
        if(!write(input,source,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);edit(data,1u,false);
        if(overlap)mlineRetargetControls::style(data,0xD2u).elements[0].offset=.875;
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++ambiguous;original.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!original.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        auto source=fourElementSource(sourceBinary);bool selected=false;std::size_t count=source.size(),end=source.size();
        for(std::size_t i=0u;i<source.size();++i){if(source[i].first==0){if(selected){end=i;break;}selected=false;}
            if(source[i]==std::make_pair(5,std::string("D2")))selected=true;if(selected&&source[i].first==71)count=i;}
        if(count==source.size()||end==source.size())return fail(__LINE__);source[count].second="255";
        Tags added;for(unsigned i=0u;i<251u;++i)added.insert(added.end(),{{49,std::to_string(i+2u)},{62,"4"},{6,"ByLayer"}});
        source.insert(source.begin()+static_cast<std::ptrdiff_t>(end),added.begin(),added.end());
        dx_iface adapter;dx_data data;if(!write(input,source,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& e=mlineRetargetControls::style(data,0xD2u).elements;if(e.size()!=255u)return fail(__LINE__);
        // One uniquely colored original element keeps offset anchoring unique.
        auto survivor=e[0];survivor.offset+=500.0;e.assign(1u,survivor);const auto wanted=e;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++boundaries;
    }
    // ACI-only editing can collide with the offset-only interpretation:
    // A=(1,1), B=(2,2), survivor=(1,2). Both candidates share every other
    // anchor field, so refuse before publication and retry with ACI 3.
    for(bool binary:{false,true}) {
        auto source=fourElementSource(binary);bool selected=false;unsigned element=0u,changed=0u;
        for(auto& field:source) {
            if(field.first==0){selected=false;element=0u;}
            if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(!selected)continue;
            if(field.first==49) {++element;if(element==1u||element==3u){field.second=element==1u?"1":"2";++changed;}}
            else if(field.first==62&&(element==1u||element==3u)){field.second=element==1u?"1":"2";++changed;}
            else if(field.first==6&&(element==1u||element==3u)){field.second="ByLayer";++changed;}
        }
        if(changed!=6u)return fail(__LINE__);dx_iface adapter;dx_data data;
        if(!write(input,source,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;
        if(elements.size()!=4u||elements[0].offset!=1.0||elements[0].color!=1
            ||elements[2].offset!=2.0||elements[2].color!=2||elements[0].linetype!=elements[2].linetype)return fail(__LINE__);
        elements.resize(1u);elements[0].color=2;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++crossProfile;elements[0].color=3;const auto wanted=elements;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!subsequenceProof(output,binary,wanted)||!corrected.same(data))return fail(__LINE__);
        ++retries;
    }
    std::cout<<"MLINE removal plus offset profiles="<<profiles<<" compositions="<<compositions<<" refusals="<<refusals<<" late="<<late<<" ambiguous="<<ambiguous<<" retries="<<retries<<" boundaries="<<boundaries<<" crossProfile="<<crossProfile<<'\n';
    return profiles==12u&&compositions==8u&&refusals==24u&&late==8u&&ambiguous==4u&&retries==38u&&boundaries==4u&&crossProfile==2u;
}
bool removalCompositeControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-removal-composite-input.dxf",output=dir/"mline-removal-composite-output.dxf";
    unsigned profiles=0u,providerRefusals=0u,ambiguous=0u,late=0u,retries=0u,readbacks=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE removal composite line="<<line<<" profiles="<<profiles
        <<" providerRefusals="<<providerRefusals<<" ambiguous="<<ambiguous<<" late="<<late
        <<" retries="<<retries<<" readbacks="<<readbacks<<'\n';return false;};
    const auto sourceWithUniqueLtype=[](bool binary,bool duplicate) {
        auto source=mlineLtypeProviderControls::withProvider(fourElementSource(binary),false);
        bool selected=false,body=false;unsigned element=0u,changed=0u;
        for(auto& field:source) {
            if(field.first==0){selected=false;body=false;element=0u;}
            if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(field.first==100){body=selected&&field.second=="AcDbMlineStyle";continue;}
            if(!selected||!body)continue;
            if(field.first==49)++element;
            else if(field.first==6&&(element==1u||(duplicate&&element==2u))) {
                field.second="EditDash";++changed;
            }
        }
        if(changed!=(duplicate?2u:1u))throw std::runtime_error("composite source LTYPE profile missing");
        return source;
    };
    const auto edit=[](dx_data& data) {
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;
        if(elements.size()!=4u||elements.front().linetype!="EditDash")throw std::runtime_error("composite source tuple missing");
        auto survivor=elements.front();survivor.offset+=17.0;survivor.color=11;elements.assign(1u,std::move(survivor));
    };
    const auto proof=[&](dx_iface& adapter,bool binary,const std::vector<DRW_MLineElement>& wanted) {
        return A::mlineLinetypeProofBound(adapter,0x103u)&&subsequenceProof(output,binary,wanted)
            &&mlineLtypeProviderControls::providerProof(output,binary,"source EditDash");
    };
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithUniqueLtype(sourceBinary,false),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const double expectedOffset=mlineRetargetControls::style(data,0xD2u).elements.front().offset+17.0;
        edit(data);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;
        if(wanted.size()!=1u||wanted.front().offset!=expectedOffset||wanted.front().color!=11
            ||wanted.front().linetype!="EditDash")return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(adapter,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithUniqueLtype(sourceBinary,false),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data);const mlineRetargetControls::Snapshot correct(data);
        auto restore=A::unqualifyMLineLinetypeOrigin(data,0x103u);if(!restore)return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        restore();if(!refused)return fail(__LINE__);++providerRefusals;correct.restore(data);
        const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(adapter,binary,wanted)||!correct.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,sourceWithUniqueLtype(sourceBinary,true),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;
        if(elements.size()!=4u||elements[0].linetype!="EditDash"||elements[1].linetype!="EditDash")return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);
        auto survivor=elements[0];survivor.offset+=17.0;survivor.color=11;elements.assign(1u,survivor);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++ambiguous;
        original.restore(data);const auto correctedWanted=mlineRetargetControls::style(data,0xD2u).elements;
        const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!subsequenceProof(output,binary,correctedWanted)
            ||!mlineLtypeProviderControls::providerProof(output,binary,"source EditDash")
            ||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,sourceWithUniqueLtype(sourceBinary,false),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data);const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements.front().color=12;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(adapter,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE composite retained tuple profiles="<<profiles<<" providerRefusals="<<providerRefusals
        <<" ambiguous="<<ambiguous<<" late="<<late<<" retries="<<retries<<" readbacks="<<readbacks<<'\n';
    return profiles==4u&&providerRefusals==4u&&ambiguous==4u&&late==16u&&retries==24u&&readbacks==28u;
}
bool removalLtypeControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-removal-ltype-input.dxf",output=dir/"mline-removal-ltype-output.dxf";
    unsigned profiles=0u,compositions=0u,refusals=0u,retries=0u,late=0u,ambiguities=0u,providerRefusals=0u,boundaries=0u,budgetRefusals=0u,providerLate=0u,escapedNames=0u,escapedRefusals=0u;
    // Production work helper: the original-name comparison and requested-
    // name validation passes are staged together before publishing the charge.
    {
        std::vector<DRW_MLineElement> original(2u),requested(2u);
        for(auto& value:original)value.linetype.assign(10000u,'A');
        for(auto& value:requested)value.linetype.assign(11000u,'B');
        const std::size_t exact=7u+(2u+20000u)+(2u+22000u);
        for(bool enough:{false,true}) {
            std::size_t work=7u,staged=work;const auto limit=exact-(enough?0u:1u);
            const bool charged=A::chargeMLineComparisons(original,1u,staged,limit)
                &&A::chargeMLineComparisons(requested,1u,staged,limit);
            if(charged)work=staged;
            if(charged!=enough || work!=(enough?exact:7u))return false;
        }
    }
    const auto fail=[&](int line){std::cerr<<"MLINE removal plus LTYPE line="<<line<<" profiles="<<profiles
        <<" compositions="<<compositions<<" refusals="<<refusals<<" retries="<<retries<<" late="<<late<<" ambiguities="<<ambiguities<<" provider="<<providerRefusals<<'\n';return false;};
    const auto recipeWithProvider=[](bool binary){return mlineLtypeProviderControls::withProvider(fourElementSource(binary),false);};
    const auto edit=[](dx_data& data,unsigned mask,bool mixed){auto& e=mlineRetargetControls::style(data,0xD2u).elements;
        std::vector<DRW_MLineElement> keep;for(unsigned i=0u;i<4u;++i)if(mask&(1u<<i)){auto v=e[i];
            if(i==0u)v.linetype="EditDash";else if(mixed&&i==1u)v.offset+=8.0;else if(mixed&&i==2u)v.color=11;keep.push_back(v);}e=keep;};
    const auto proof=[&](dx_iface& adapter,bool binary,const std::vector<DRW_MLineElement>& wanted){
        return A::mlineLinetypeProofBound(adapter,0x103u)&&subsequenceProof(output,binary,wanted)
            &&mlineLtypeProviderControls::providerProof(output,binary,"source EditDash");};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned mask:{1u,5u,7u})for(bool mixed:{false,true}) {
        if(mixed&&mask!=7u)continue;dx_iface adapter;dx_data data;
        if(!write(input,recipeWithProvider(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,mask,mixed);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(adapter,binary,wanted)||!caller.same(data))return fail(__LINE__);
        if(mixed)++compositions;else ++profiles;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<15u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipeWithProvider(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,5u,false);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot correct(data);
        std::function<void()> restore;
        if(kind<3u)restore=A::unqualifyMLineLinetypeOrigin(data,0x101u+kind);
        if(kind==3u)mlineRetargetControls::style(data,0xD2u).elements[0].linetype="MISSING_LTYPE";
        if(kind==4u)mlineRetargetControls::style(data,0xD2u).elements[0].linetype=std::string(1,static_cast<char>(0xFF));
        if(kind==5u)mlineRetargetControls::style(data,0xD2u).elements[0].linetype.clear();
        if(kind==6u)mlineRetargetControls::style(data,0xD2u).elements[0].linetypeIndex=7;
        if(kind==7u)mlineRetargetControls::rawValue(data,0xD2u,6,"Continuous",0u);
        if(kind==8u)mlineRetargetControls::request(data,1u);
        if(kind==9u)mlineRetargetControls::request(data,2u);
        if(kind==10u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==11u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==12u)mlineRetargetControls::style(data,0xD2u).elements[0].offset+=.125;
        if(kind==13u)mlineRetargetControls::style(data,0xD2u).elements[0].color=11;
        if(kind==14u){auto& e=mlineRetargetControls::style(data,0xD2u).elements;std::swap(e[0],e[1]);}
        if((kind<3u||kind==10u||kind==11u)&&!restore)return fail(__LINE__);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;if(kind<3u)++providerRefusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(adapter,binary,wanted)||!correct.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipeWithProvider(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,5u,false);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements[0].linetype="ByLayer";};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(adapter,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(std::uint32_t handle:{0x101u,0x102u,0x103u}) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipeWithProvider(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit(data,5u,false);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{for(auto& line:data.lineTypes)if(line.handle==handle){hit=true;line.flags^=1;return;}};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++providerLate;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(adapter,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true})for(unsigned shape=0u;shape<3u;++shape) {
        auto source=recipeWithProvider(binary);bool selected=false;unsigned element=0u,changed=0u;
        for(auto& field:source) {
            if(field.first==0){selected=false;element=0u;}if(field==std::make_pair(5,std::string("D2")))selected=true;if(!selected)continue;
            if(field.first==49){++element;if(element==1u||element==3u){field.second=(shape==0u||element==1u)?"1":"2";++changed;}}
            else if(field.first==62&&(element==1u||element==3u)){field.second=(shape==1u||element==1u)?"1":"2";++changed;}
            else if(field.first==6&&(element==1u||element==3u)){field.second=(shape==2u||element==1u)?"ByLayer":"EditDash";++changed;}
        }
        if(changed!=6u)return fail(__LINE__);dx_iface adapter;dx_data data;
        if(!write(input,source,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& e=mlineRetargetControls::style(data,0xD2u).elements;if(e.size()!=4u)return fail(__LINE__);
        const auto sourceA=e[0];auto survivor=sourceA;if(shape==0u)survivor.linetype="EditDash";else if(shape==1u)survivor.linetype="EditDash";else survivor.color=2;
        e.assign(1u,survivor);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++ambiguities;survivor=sourceA;survivor.offset+=10.0;
        // The corrected operation is intentionally a simpler previously
        // qualified route, preserving a unique pair in this source.
        e[0]=survivor;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!corrected.same(data))return fail(__LINE__);
        ++retries;
    }
    // A qualified provider name containing literal CIF-like sequences
    // expands substantially in its strict DXF spelling. Verify both retained
    // source and final provider/name associations across source/output modes.
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        std::string semantic;for(unsigned i=0u;i<1000u;++i)semantic+="\\U+";
        const auto sourceSpelling=materialBodyControls::encodedText(semantic,"AC1027",sourceBinary);
        const auto outputSpelling=materialBodyControls::encodedText(semantic,"AC1027",binary);
        if(semantic.size()!=3000u||sourceSpelling.size()!=9000u||outputSpelling.size()!=9000u)return fail(__LINE__);
        auto source=recipeWithProvider(sourceBinary);bool provider=false;unsigned changed=0u;
        for(auto& field:source) {
            if(field.first==0)provider=false;
            if(field==std::make_pair(5,std::string("103")))provider=true;
            if(provider&&field==std::make_pair(2,std::string("EditDash"))){field.second=sourceSpelling;++changed;}
        }
        if(changed!=1u)return fail(__LINE__);dx_iface adapter;dx_data data;
        if(!write(input,source,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        bool originalProvider=false;for(const auto& line:data.lineTypes)if(line.handle==0x103u)originalProvider=line.name==semantic;
        if(!originalProvider)return fail(__LINE__);
        auto& e=mlineRetargetControls::style(data,0xD2u).elements;e.resize(1u);e[0].linetype=semantic;
        const auto wanted=e;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        // Compatible target output cannot faithfully emit this provider name
        // on the selected route. Preserve both destination and caller state,
        // then retry the same adapter with strict target text output.
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++escapedRefusals;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true,
                dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::RequireLossless)
            ||!A::mlineLinetypeProofBound(adapter,0x103u)||!subsequenceProof(output,binary,wanted,true)||!caller.same(data))return fail(__LINE__);
        ++retries;
        const auto rows=mlineStyleAuthorityControls::records(output,binary);unsigned providers=0u;
        for(const auto& row:rows)if(row.type=="LTYPE")for(const auto& field:row.fields)
            if(field==std::make_pair(2,outputSpelling)){if(row.section!="TABLES"||row.id.empty()||row.owner.empty())return fail(__LINE__);++providers;}
        if(providers!=1u)return fail(__LINE__);
        ++escapedNames;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool one:{false,true}) {
        auto source=recipeWithProvider(sourceBinary);bool selected=false;std::size_t count=source.size(),end=source.size();
        for(std::size_t i=0u;i<source.size();++i){if(source[i].first==0){if(selected){end=i;break;}selected=false;}
            if(source[i]==std::make_pair(5,std::string("D2")))selected=true;if(selected&&source[i].first==71)count=i;}
        if(count==source.size()||end==source.size())return fail(__LINE__);source[count].second="255";
        Tags added;for(unsigned i=0u;i<251u;++i)added.insert(added.end(),{{49,std::to_string(i+2u)},{62,"4"},{6,"ByLayer"}});
        source.insert(source.begin()+static_cast<std::ptrdiff_t>(end),added.begin(),added.end());
        dx_iface adapter;dx_data data;if(!write(input,source,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;if(elements.size()!=255u)return fail(__LINE__);
        if(one){const auto survivor=elements[127u];elements.assign(1u,survivor);}else elements.erase(elements.begin()+127);
        for(auto& e:elements)e.linetype="EditDash";const auto wanted=elements;const mlineRetargetControls::Snapshot caller(data);
        if(one) {
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(adapter,binary,wanted)||!caller.same(data))return fail(__LINE__);
        } else {
            // This selected dense edit exceeds the conservative retained-byte
            // charge. Preserve publication and prove a smaller corrected retry.
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
            ++budgetRefusals;const auto survivor=elements.front();elements.assign(1u,survivor);
            const auto retryWanted=elements;const mlineRetargetControls::Snapshot corrected(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(adapter,binary,retryWanted)||!corrected.same(data))return fail(__LINE__);
            ++retries;
        }
        ++boundaries;
    }
    std::cout<<"MLINE removal plus LTYPE profiles="<<profiles<<" compositions="<<compositions<<" refusals="<<refusals
        <<" late="<<late<<" providerLate="<<providerLate<<" ambiguities="<<ambiguities<<" providers="<<providerRefusals<<" retries="<<retries<<" boundaries="<<boundaries<<" budgetRefusals="<<budgetRefusals<<" escapedNames="<<escapedNames<<" escapedRefusals="<<escapedRefusals<<'\n';
    return profiles==12u&&compositions==4u&&refusals==30u&&late==8u&&ambiguities==6u&&providerRefusals==6u&&retries==76u&&boundaries==8u&&budgetRefusals==4u&&providerLate==24u&&escapedNames==4u&&escapedRefusals==4u;
}
bool subsequenceControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-subsequence-input.dxf",output=dir/"mline-subsequence-output.dxf";
    unsigned profiles=0u,refusals=0u,retries=0u,late=0u,ambiguous=0u,boundaries=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE subsequence line="<<line<<" profiles="<<profiles<<" refusals="<<refusals
        <<" retries="<<retries<<" late="<<late<<" ambiguous="<<ambiguous<<" boundaries="<<boundaries<<" evidence="<<dir<<'\n';return false;};
    const auto select=[](dx_data& data,unsigned mask){auto& elements=mlineRetargetControls::style(data,0xD2u).elements;
        std::vector<DRW_MLineElement> keep;for(unsigned i=0u;i<4u;++i)if(mask&(1u<<i))keep.push_back(elements[i]);elements=keep;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned mask=1u;mask<15u;++mask) {
        dx_iface adapter;dx_data data;if(!write(input,fourElementSource(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        select(data,mask);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,0u)
            ||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++profiles;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<11u;++kind) {
        const bool isolated=kind==10u;dx_iface adapter;dx_data data;
        if(!write(input,fourElementSource(binary,isolated),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        select(data,isolated?9u:5u);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot correct(data);
        std::function<void()> restore;
        if(kind==0u){auto& element=mlineRetargetControls::style(data,0xD2u).elements[1];element.offset+=.125;element.color=11;}
        if(kind==1u){auto& e=mlineRetargetControls::style(data,0xD2u).elements;std::swap(e[0],e[1]);}
        if(kind==2u)mlineRetargetControls::style(data,0xD2u).elements.clear();
        if(kind==3u)rawOffset(data,0xD2u,1u,-.75);
        if(kind==4u)rawOffset(data,0xD2u,2u,.75);
        if(kind==5u)mlineRetargetControls::rawValue(data,0xD2u,71,"3");
        if(kind==6u)mlineRetargetControls::request(data,1u);
        if(kind==7u)mlineRetargetControls::request(data,2u);
        if(kind==8u)restore=A::removeMLineConsumerEvidence(data,false);
        if(kind==9u)restore=A::removeMLineConsumerEvidence(data,true);
        if(kind==10u)restore=A::unqualifyMLineLinetypeOrigin(data,0x102u);
        if(kind>=8u&&!restore)return fail(__LINE__);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        if(restore)restore();if(!refused)return fail(__LINE__);++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!correct.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,fourElementSource(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        select(data,5u);const auto wanted=mlineRetargetControls::style(data,0xD2u).elements;const mlineRetargetControls::Snapshot caller(data);bool hit=false;
        adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements[1].offset+=.125;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool binary:{false,true}) {
        auto source=fourElementSource(binary);bool selected=false;unsigned element=0u,changed=0u;
        for(auto& field:source){if(field.first==0){selected=false;element=0u;}if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(!selected)continue;if(field.first==49){++element;if(element==3u){field.second="0.5";++changed;}}
            else if(element==3u&&field.first==62){field.second="5";++changed;}else if(element==3u&&field.first==6){field.second="ByLayer";++changed;}}
        if(changed!=3u)return fail(__LINE__);dx_iface adapter;dx_data data;
        if(!write(input,source,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot original(data);select(data,9u);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++ambiguous;original.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!literal(output,binary,"RETARGET_BODY",{.5,-.25,.5,1.5})||!original.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool one:{false,true}) {
        auto source=fourElementSource(sourceBinary);bool selected=false;std::size_t count=source.size(),end=source.size();
        for(std::size_t i=0u;i<source.size();++i){if(source[i].first==0){if(selected){end=i;break;}selected=false;}
            if(source[i]==std::make_pair(5,std::string("D2")))selected=true;if(selected&&source[i].first==71)count=i;}
        if(count==source.size()||end==source.size())return fail(__LINE__);source[count].second="255";
        Tags added;for(unsigned i=0u;i<251u;++i)added.insert(added.end(),{{49,std::to_string(i+2u)},{62,"4"},{6,"ByLayer"}});
        source.insert(source.begin()+static_cast<std::ptrdiff_t>(end),added.begin(),added.end());
        dx_iface adapter;dx_data data;if(!write(input,source,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;if(elements.size()!=255u)return fail(__LINE__);
        if(one){const auto survivor=elements[127u];elements.assign(1u,survivor);}else elements.erase(elements.begin()+127);
        const auto wanted=elements;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!subsequenceProof(output,binary,wanted)||!caller.same(data))return fail(__LINE__);
        ++boundaries;
    }
    std::cout<<"MLINE subsequence profiles="<<profiles<<" refusals="<<refusals<<" late="<<late<<" ambiguous="<<ambiguous
        <<" boundaries="<<boundaries<<" retries="<<retries<<'\n';
    return profiles==56u&&refusals==22u&&late==8u&&ambiguous==2u&&boundaries==8u&&retries==32u;
}
bool generalTailControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-general-tail-input.dxf",output=dir/"mline-general-tail-output.dxf";
    unsigned profiles=0u,boundaries=0u,duplicates=0u,readbacks=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE general tail line="<<line<<" profiles="<<profiles
        <<" boundaries="<<boundaries<<" duplicates="<<duplicates<<" evidence="<<dir<<'\n';return false;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned keep:{1u,3u}) {
        dx_iface adapter;dx_data data;
        if(!write(input,fourElementSource(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        mlineRetargetControls::style(data,0xD2u).elements.resize(keep);const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!caller.same(data)
            ||!A::mlineRetargetProofBound(adapter,0u)
            ||!(keep==1u?appendProof(output,binary,false,true):appendProof(output,binary)))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    // Duplicate removed-only values can have a unique surviving prefix.
    for(bool binary:{false,true}) {
        auto source=fourElementSource(binary);bool selected=false;unsigned element=0u,changed=0u;
        for(auto& field:source) {
            if(field.first==0){selected=false;element=0u;}
            if(field==std::make_pair(5,std::string("D2")))selected=true;
            if(!selected)continue;
            if(field.first==49){++element;if(element==4u){field.second="0.875";++changed;}}
            else if(element==4u&&field.first==62){field.second="4";++changed;}
            else if(element==4u&&field.first==6){field.second="ByLayer";++changed;}
        }
        if(changed!=3u)return fail(__LINE__);
        dx_iface adapter;dx_data data;
        if(!write(input,source,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        mlineRetargetControls::style(data,0xD2u).elements.resize(2u);const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary,false,false,false,false,false,true)||!caller.same(data))return fail(__LINE__);
        ++duplicates;++readbacks;
    }
    // Bound the field and work budget at 255 original tuples, with both a
    // one-tuple survivor and a single removed tail; verify physical count and
    // order followed by ordinary model readback.
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned keep:{1u,254u}) {
        auto source=fourElementSource(sourceBinary);bool selected=false;std::size_t count=source.size(),end=source.size();
        for(std::size_t i=0u;i<source.size();++i){if(source[i].first==0){if(selected){end=i;break;}selected=false;}
            if(source[i]==std::make_pair(5,std::string("D2")))selected=true;if(selected&&source[i].first==71)count=i;}
        if(count==source.size()||end==source.size())return fail(__LINE__);source[count].second="255";
        Tags added;for(unsigned i=0u;i<251u;++i)added.insert(added.end(),{{49,std::to_string(i+2u)},{62,"4"},{6,"ByLayer"}});
        source.insert(source.begin()+static_cast<std::ptrdiff_t>(end),added.begin(),added.end());
        dx_iface adapter;dx_data data;if(!write(input,source,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& elements=mlineRetargetControls::style(data,0xD2u).elements;if(elements.size()!=255u)return fail(__LINE__);
        elements.resize(keep);const mlineRetargetControls::Snapshot caller(data);
        std::vector<double> expected{.5,-.25,.875,1.5};for(unsigned i=0u;i<251u;++i)expected.push_back(i+2u);expected.resize(keep);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!literal(output,binary,"RETARGET_BODY",expected)||!caller.same(data))return fail(__LINE__);
        const auto expectedColor=[](std::size_t i){return i==0u?5:i==1u?7:i==3u?2:4;};
        const auto expectedType=[](std::size_t i){return i==1u||i==3u?"Continuous":"ByLayer";};
        unsigned physicalStyles=0u;
        for(const auto& row:mlineStyleAuthorityControls::records(output,binary))if(row.type=="MLINESTYLE") {
            bool selectedStyle=false,body=false,started=false;unsigned depth=0u,countFields=0u;
            std::vector<std::pair<int,std::string>> tuples;
            for(const auto& field:row.fields) {
                if(field.first==102){if(field.second=="}"){if(!depth)return fail(__LINE__);--depth;}else ++depth;continue;}
                if(depth)continue;if(field.first==100){body=field.second=="AcDbMlineStyle";continue;}if(!body)continue;
                if(field.first==2)selectedStyle=field.second=="RETARGET_BODY";
                if(!selectedStyle)continue;
                if(field.first==71){++countFields;if(std::stoul(field.second)!=keep)return fail(__LINE__);}
                if(field.first==49)started=true;
                if(started&&(field.first==49||field.first==62||field.first==6))tuples.push_back(field);
            }
            if(!selectedStyle)continue;
            if(depth||countFields!=1u||tuples.size()!=3u*keep)return fail(__LINE__);
            for(std::size_t i=0u;i<keep;++i)if(tuples[3u*i].first!=49||!equal(std::stod(tuples[3u*i].second),expected[i])
                ||tuples[3u*i+1u].first!=62||std::stoi(tuples[3u*i+1u].second)!=expectedColor(i)
                ||tuples[3u*i+2u]!=std::make_pair(6,std::string(expectedType(i))))return fail(__LINE__);
            ++physicalStyles;
        }
        if(physicalStyles!=1u)return fail(__LINE__);
        dx_iface verifier;dx_data restored;if(!verifier.fileImport(output.string(),&restored,false))return fail(__LINE__);
        const DRW_MLineStyle* result=nullptr;
        for(const auto& style:restored.mLineStyles)if(style.name=="RETARGET_BODY"){if(result)return fail(__LINE__);result=&style;}
        if(!result||result->elements.size()!=keep)return fail(__LINE__);
        for(std::size_t i=0u;i<keep;++i)if(!equal(result->elements[i].offset,expected[i])
            ||result->elements[i].color!=expectedColor(i)||result->elements[i].linetype!=expectedType(i))return fail(__LINE__);
        const auto consumers=mlineStyleAuthorityControls::consumers(restored);
        if(consumers.size()!=2u||!mlineStyleAuthorityControls::geometry(*consumers[0],1)
            ||!mlineStyleAuthorityControls::geometry(*consumers[1],4))return fail(__LINE__);
        ++boundaries;++readbacks;
    }
    std::cout<<"MLINE general tail profiles="<<profiles<<" boundaries="<<boundaries<<" duplicates="<<duplicates<<" readbacks="<<readbacks<<'\n';
    return profiles==8u&&boundaries==8u&&duplicates==2u&&readbacks==18u;
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"mline-unused-offset-input.dxf",output=dir/"mline-unused-offset-output.dxf";
    std::size_t profiles=0u,readbacks=0u,conflicts=0u,invalid=0u,affected=0u,late=0u,retries=0u,scopes=0u,boundaries=0u,away=0u,zeros=0u,legacy=0u,corruptions=0u,faults=0u,unreached=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE unused offset line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks<<" conflicts="<<conflicts<<" invalid="<<invalid
        <<" affected="<<affected<<" late="<<late<<" scopes="<<scopes<<" boundaries="<<boundaries<<'\n';return false;};
    if(!appendControls(dir)||!multiAppendControls(dir)||!removeControls(dir)||!removeFirstControls(dir)||!removeTwoTailControls(dir)||!generalTailControls(dir)||!subsequenceControls(dir)||!removalColorControls(dir)||!removalOffsetControls(dir)||!removalCompositeControls(dir)||!removalLtypeControls(dir))return fail(__LINE__);
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot originalState(data);
        const auto check=[&](const Offsets& wanted){const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,0u)
                ||!A::mlineStyleGeometryChanged(adapter,0xD2u)||!proof(output,binary,wanted)||!caller.same(data))return false;++readbacks;return true;};
        for(unsigned mode=0u;mode<6u;++mode) {
            originalState.restore(data);auto& target=mlineRetargetControls::style(data,0xD2u);Offsets wanted=original;
            if(mode==0u||mode==2u||mode==3u){target.elements[0].offset=.75;wanted[0]=.75;}
            if(mode==1u||mode==2u){rawOffset(data,0xD2u,0u,.75);wanted[0]=.75;}
            if(mode==3u||mode==5u){rawOffset(data,0xD2u,1u,-.625);wanted[1]=-.625;}
            if(mode==4u){target.elements[1].offset=-.625;wanted[1]=-.625;}
            if(!check(wanted))return fail(__LINE__);
        }
        for(bool zero:{false,true}) {
            originalState.restore(data);auto& target=mlineRetargetControls::style(data,0xD2u);target.elements[0].offset=zero?0.0:.75;rawOffset(data,0xD2u,0u,zero?-0.0:1.0);
            const mlineRetargetControls::Snapshot caller(data);sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);++conflicts;
            if(zero){target.elements[0].offset=-0.0;if(!check({{-0.0,-.25}}))return fail(__LINE__);++zeros;}
            else{rawOffset(data,0xD2u,0u,.75);if(!check({{.75,-.25}}))return fail(__LINE__);}++retries;
        }
        ++profiles;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<10u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot originalState(data);auto& target=mlineRetargetControls::style(data,0xD2u);target.elements[0].offset=.75;
        if(kind<6u){const double value=kind%3u==0u?std::numeric_limits<double>::quiet_NaN():kind%3u==1u?std::numeric_limits<double>::infinity():-std::numeric_limits<double>::infinity();
            if(kind<3u)target.elements[0].offset=value;else{target.elements[0].offset=.5;rawOffset(data,0xD2u,0u,value);}}
        if(kind==6u){target.elements.push_back(target.elements.front());target.elements.push_back(target.elements.front());target.elements.back().offset=std::numeric_limits<double>::quiet_NaN();}if(kind==7u)target.elements[0].color24=0x123456;
        if(kind==8u)target.elements[0].linetypeIndex=0;if(kind==9u)target.elements[0].linetypeHandle=0xDEADu;
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);++invalid;
        originalState.restore(data);mlineRetargetControls::style(data,0xD2u).elements[0].offset=.75;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,{{.75,-.25}})||!corrected.same(data))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned consumers=1u;consumers<=3u;++consumers)for(unsigned mode=0u;mode<3u;++mode) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary,false,consumers),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const mlineRetargetControls::Snapshot originalState(data);if(mode!=1u)mlineRetargetControls::style(data,0xD2u).elements[0].offset=.75;
        if(mode!=0u)rawOffset(data,0xD2u,0u,.75);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);++affected;
        originalState.restore(data);if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,original,false,consumers)||!originalState.same(data))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<4u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        mlineRetargetControls::style(data,0xD2u).elements[0].offset=.75;const mlineRetargetControls::Snapshot caller(data);
        adapter.change=[&]{if(kind==0u)mlineRetargetControls::style(data,0xD2u).elements[0].offset=1.25;if(kind==1u)rawOffset(data,0xD2u,0u,1.25);
            if(kind==2u)mlineStyleAuthorityControls::consumers(data).front()->styleHandle=0xD2u;
            if(kind==3u)mlineStyleAuthorityControls::consumers(data).front()->vertlist[0].segParms[0][0]+=.125;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++late;
        adapter.active=false;caller.restore(data);if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,{{.75,-.25}})||!caller.same(data))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary,true),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& target=mlineRetargetControls::style(data,0xD2u);target.description="retarget description";target.fillColor=6;target.elements[0].offset=.75;rawOffset(data,0xD2u,1u,-.625);
        const mlineRetargetControls::Snapshot caller(data);if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,{{.75,-.625}},true)||!caller.same(data))return fail(__LINE__);++readbacks;++scopes;
    }
    for(bool binary:{false,true})for(bool raw:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const double changed=raw?.875:.75;if(raw)rawOffset(data,0xDu,0u,changed);else mlineRetargetControls::style(data,0xDu).elements[0].offset=changed;
        mlineRetargetControls::request(data,3u);const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,3u)
            ||!proof(output,binary,original,false,3u,{{changed,-.25}})||!caller.same(data))return fail(__LINE__);++readbacks;++away;
    }
    for(bool binary:{false,true}) {
        auto fields=recipe(binary);bool target=false,changed=false;for(auto& field:fields){if(field.first==0)target=false;if(field==std::make_pair(5,std::string("D2")))target=true;
            if(target&&field.first==49&&!changed){field.second="-0";changed=true;}}
        dx_iface adapter;dx_data data;if(!changed||!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!equal(mlineRetargetControls::style(data,0xD2u).elements[0].offset,-0.0))return fail(__LINE__);
        mlineRetargetControls::style(data,0xD2u).elements[0].offset=0.0;const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineStyleGeometryChanged(adapter,0xD2u)
            ||!proof(output,binary,{{0.0,-.25}})||!caller.same(data))return fail(__LINE__);++readbacks;++zeros;
    }
    for(bool binary:{false,true}) {
        auto fields=recipe(false);std::size_t count=fields.size(),first=fields.size(),end=fields.size();bool target=false;
        for(std::size_t i=0u;i<fields.size();++i){if(fields[i].first==0){if(target){end=i;break;}target=false;}if(fields[i]==std::make_pair(5,std::string("D2")))target=true;
            if(target&&fields[i].first==71)count=i;if(target&&fields[i].first==49&&first==fields.size())first=i;}
        if(count==fields.size()||first==fields.size()||end==fields.size())return fail(__LINE__);fields[count].second="255";
        fields.erase(fields.begin()+first,fields.begin()+end);Tags tuples;std::vector<double> originalOffsets;
        for(unsigned i=0u;i<255u;++i){const double offset=double(i)/16;originalOffsets.push_back(offset);tuples.insert(tuples.end(),{{49,std::to_string(offset)},{62,std::to_string(i%7u+1u)},{6,i%2u?"Continuous":"ByLayer"}});}
        fields.insert(fields.begin()+first,tuples.begin(),tuples.end());dx_iface adapter;dx_data data;
        if(!write(input,fields,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||mlineRetargetControls::style(data,0xD2u).elements.size()!=255u)return fail(__LINE__);
        const mlineRetargetControls::Snapshot baseline(data);
        for(bool all:{false,true}) {
            baseline.restore(data);auto wanted=originalOffsets;auto& value=mlineRetargetControls::style(data,0xD2u);
            if(all)for(std::size_t i=0u;i<255u;++i){wanted[i]+=.125;value.elements[i].offset=wanted[i];}else{wanted.back()=-4.25;value.elements.back().offset=-4.25;}
            const mlineRetargetControls::Snapshot caller(data);if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,0u)
                ||!literal(output,binary,"RETARGET_BODY",wanted)||!caller.same(data))return fail(__LINE__);
            dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false))return fail(__LINE__);unsigned matched=0u;
            for(const auto& model:actual.mLineStyles)if(model.name=="RETARGET_BODY") {
                if(model.elements.size()!=255u)return fail(__LINE__);for(std::size_t i=0u;i<255u;++i)if(!equal(model.elements[i].offset,wanted[i])||model.elements[i].color!=int(i%7u+1u)
                    ||model.elements[i].linetype!=(i%2u?"Continuous":"ByLayer"))return fail(__LINE__);++matched;
            }
            const auto consumers=mlineStyleAuthorityControls::consumers(actual);if(matched!=1u||consumers.size()!=2u||!mlineStyleAuthorityControls::geometry(*consumers[0],1)||!mlineStyleAuthorityControls::geometry(*consumers[1],4))return fail(__LINE__);
            ++readbacks;++boundaries;
        }
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& target=mlineRetargetControls::style(data,0xD2u);target.elements[0].offset=-0.0;target.elements[1].offset=-.625;const mlineRetargetControls::Snapshot caller(data);
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"mline-offset-proof-bin.dxf":"mline-offset-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,{{-0.0,-.625}})||!caller.same(data))return fail(__LINE__);corruptions+=replay.corruptions;++readbacks;
        for(long offset:{0L,32L,128L}) {
            sentinel(output);const auto before=materialFailedAllocations;const bool prepared=A::prepareMLineStyles(adapter,offset,binary),injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);if(injected)++faults;else ++unreached;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,{{-0.0,-.625}})||!caller.same(data))return fail(__LINE__);++readbacks;++retries;
        }
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,mlineStyleBodyTransactionControls::recipe("AC1015",binary),binary,"AC1015")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].offset=.75;const auto typed=data.mLineStyles;const auto raw=mlineStyleBodyTransactionControls::raw(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!mlineLtypeEditControls::sameStyle(data.mLineStyles.front(),typed.front())||!mlineStyleBodyTransactionControls::aciRawUnchanged(raw,mlineStyleBodyTransactionControls::raw(data)))return fail(__LINE__);++legacy;
        data.mLineStyles.front().elements[0].offset=.5;mlineStyleBodyTransactionControls::rawValue(data,49,"0.75",binary,"AC1015");
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
            ||!mlineStyleBodyTransactionControls::proof(output,binary,"AC1015",mlineStyleBodyTransactionControls::initialDescription,true,90,true,"opaque-mline-tail",.75)
            ||!mlineStyleBodyTransactionControls::values(output,mlineStyleBodyTransactionControls::initialDescription,90,90,.75))return fail(__LINE__);++readbacks;++retries;
    }
    std::cout<<"MLINE unused offset profiles="<<profiles<<"; readbacks="<<readbacks<<"; conflicts="<<conflicts<<"; invalid="<<invalid<<"; affected="<<affected<<"; late="<<late
        <<"; retries="<<retries<<"; scopes="<<scopes<<"; boundaries="<<boundaries<<"; away="<<away<<"; zeros="<<zeros<<"; legacy="<<legacy<<"; corruptions="<<corruptions<<"; faults="<<faults<<"; unreached="<<unreached<<'\n';
    return profiles==4u&&readbacks==124u&&conflicts==8u&&invalid==20u&&affected==18u&&late==32u&&retries==86u&&scopes==2u&&boundaries==4u&&away==4u&&zeros==6u&&legacy==2u&&corruptions==6u&&faults>0u&&faults+unreached==6u;
}
}


namespace mlineConsumedOffsetControls {
using namespace materialConsumerControls;
using namespace mlineStyleAuthorityControls;
struct Vec {double x,y,z;};
using Vertex=std::pair<Vec,Vec>;
const std::array<double,2> beforeOffsets{{1.25,-.75}};
const std::array<double,2> afterOffsets{{1.5,-.75}};
double norm(const Vec& v){return std::hypot(std::hypot(v.x,v.y),v.z);}
Vec cross(const Vec& a,const Vec& b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double dot(const Vec& a,const Vec& b){return a.x*b.x+a.y*b.y+a.z*b.z;}
std::string number(double value){std::ostringstream out;out.precision(std::numeric_limits<double>::max_digits10);out<<value;return out.str();}
std::vector<Vertex> geometry(unsigned index,unsigned vertexCount=3u) {
    if(vertexCount==2u)return {{{0,0,0},{1,0,0}},{{4,0,0},{1,0,0}}};
    if(vertexCount==4u) {
        if(!index)return {{{0,0,0},{1,0,0}},{{4,0,0},{0,1,0}},
            {{4,3,0},{1,0,0}},{{7,3,0},{1,0,0}}};
        return {{{0,0,0},{1,0,0}},{{4,0,0},{0,0,1}},
            {{4,0,3},{1,0,0}},{{7,0,3},{1,0,0}}};
    }
    if(vertexCount!=3u)throw std::runtime_error("unsupported authored MLINE vertex count");
    if(!index)return {{{0,0,0},{1,0,0}},{{4,0,0},{0,1,0}},{{4,3,0},{0,1,0}}};
    return {{{0,0,0},{1,0,0}},{{4,0,0},{0,0,1}},{{4,0,3},{0,0,1}}};
}
Vec extrusion(unsigned index){return index?Vec{0,-1,0}:Vec{0,0,1};}
unsigned justification(unsigned index){return index?2u:1u;}
double scale(unsigned index){return index?2.5:1.25;}
Vec miter(unsigned profile,const std::vector<Vertex>& vertices,unsigned index,double start=90.0,double end=90.0) {
    const auto ext=extrusion(profile);
    if(index==0u) {
        const auto perpendicular=cross(ext,vertices.front().second);const double angle=start*3.14159265358979323846/180.0;
        return {std::cos(angle)*vertices.front().second.x+std::sin(angle)*perpendicular.x,
            std::cos(angle)*vertices.front().second.y+std::sin(angle)*perpendicular.y,
            std::cos(angle)*vertices.front().second.z+std::sin(angle)*perpendicular.z};
    }
    if(index+1u==vertices.size()) {
        const auto perpendicular=cross(ext,vertices[index].second);const double angle=end*3.14159265358979323846/180.0;
        return {std::cos(angle)*vertices[index].second.x+std::sin(angle)*perpendicular.x,
            std::cos(angle)*vertices[index].second.y+std::sin(angle)*perpendicular.y,
            std::cos(angle)*vertices[index].second.z+std::sin(angle)*perpendicular.z};
    }
    const auto& previous=vertices[index-1u].second;const auto& current=vertices[index].second;
    const Vec sum{previous.x+current.x,previous.y+current.y,previous.z+current.z};const double length=norm(sum);
    return cross(ext,{sum.x/length,sum.y/length,sum.z/length});
}
double parameter(unsigned profile,unsigned vertex,unsigned element,const std::array<double,2>& offsets,
        unsigned vertexCount=3u) {
    const auto points=geometry(profile,vertexCount);const auto direction=points.at(vertex).second;const auto mit=miter(profile,points,vertex);
    const double denominator=dot(cross(extrusion(profile),direction),mit);
    const double shift=justification(profile)==2u?.75:0.0;
    return (offsets[element]+shift)*scale(profile)/denominator;
}
double parameterForOffset(unsigned profile,unsigned vertex,double offset,double shift,unsigned vertexCount=3u) {
    const auto points=geometry(profile,vertexCount);const auto direction=points.at(vertex).second;const auto mit=miter(profile,points,vertex);
    const double denominator=dot(cross(extrusion(profile),direction),mit);
    return (offset+shift)*scale(profile)/denominator;
}
double parameterForStyle(unsigned profile,unsigned vertex,double offset,double shift,double startAngle,double endAngle) {
    const auto points=geometry(profile);const auto direction=points.at(vertex).second;
    const auto mit=miter(profile,points,vertex,startAngle,endAngle);
    const double denominator=dot(cross(extrusion(profile),direction),mit);
    return (offset+shift)*scale(profile)/denominator;
}
void setRecordValue(Tags& fields,std::size_t begin,std::size_t end,int code,const std::string& value,unsigned occurrence=0u) {
    for(std::size_t i=begin;i<end;++i)if(fields[i].first==code) {
        if(occurrence){--occurrence;continue;}fields[i].second=value;return;
    }
    throw std::runtime_error("consumed MLINE field missing");
}
Tags recipe(bool binary,bool corrupt=false,int entityFlags=1,unsigned vertexCount=3u,
        bool withFillParams=false,unsigned fillParamCount=2u,bool corruptLastFill=false) {
    if(withFillParams&&fillParamCount!=2u&&fillParamCount!=4u)
        throw std::runtime_error("unsupported MLINE fill-parameter recipe count");
    auto fields=mlineStyleAuthorityControls::recipe(binary);
    for(std::size_t i=0u;i<fields.size();) {
        if(fields[i].first!=0){++i;continue;}
        std::size_t end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[i].second=="MLINESTYLE") {
            setRecordValue(fields,i,end,70,"2");
            setRecordValue(fields,i,end,49,number(beforeOffsets[0]),0u);
            setRecordValue(fields,i,end,49,number(beforeOffsets[1]),1u);
            for(std::size_t j=i+1u;j<end;)if(fields[j].first==301) {
                fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(j));--end;
            } else ++j;
        }
        if(fields[i].second=="MLINE") {
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(i+1u),fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))throw std::runtime_error("consumed MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected MLINE profile");
            const auto vertices=geometry(profile,vertexCount);const auto ext=extrusion(profile);
            setRecordValue(fields,i,end,40,number(scale(profile)));setRecordValue(fields,i,end,70,std::to_string(justification(profile)));
            setRecordValue(fields,i,end,71,std::to_string(entityFlags));
            setRecordValue(fields,i,end,72,std::to_string(vertexCount));setRecordValue(fields,i,end,73,"2");
            const auto point=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(i+1u),fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==10;});
            if(point==fields.begin()+static_cast<std::ptrdiff_t>(end))throw std::runtime_error("consumed MLINE base point missing");
            Tags generated{{10,number(vertices.front().first.x)},{20,number(vertices.front().first.y)},{30,number(vertices.front().first.z)},
                {210,number(ext.x)},{220,number(ext.y)},{230,number(ext.z)}};
            for(unsigned v=0u;v<vertices.size();++v) {
                const auto pos=vertices[v].first,dir=vertices[v].second,mit=miter(profile,vertices,v);
                generated.insert(generated.end(),{{11,number(pos.x)},{21,number(pos.y)},{31,number(pos.z)},
                    {12,number(dir.x)},{22,number(dir.y)},{32,number(dir.z)},
                    {13,number(mit.x)},{23,number(mit.y)},{33,number(mit.z)}});
                for(unsigned element=0u;element<2u;++element) {
                    const double firstParameter=parameter(profile,v,element,beforeOffsets,vertexCount);
                    generated.insert(generated.end(),{{74,"2"},{41,number(firstParameter)},
                        {41,number(0.0)},{75,withFillParams?std::to_string(fillParamCount):"0"}});
                    if(withFillParams) {
                        const bool corrupt=corruptLastFill&&profile==1u&&v+1u==vertices.size()&&element==1u;
                        generated.insert(generated.end(),{{42,number(firstParameter+(corrupt?.25:0.0))},{42,number(0.0)}});
                        if(fillParamCount==4u)generated.insert(generated.end(),{{42,number(firstParameter+1.0)},{42,number(1.0)}});
                    }
                }
            }
            if(corrupt&&profile==0u)for(auto& field:generated)if(field.first==41){field.second=number(std::stod(field.second)+.25);break;}
            const auto offset=static_cast<std::size_t>(point-fields.begin());fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(offset),fields.begin()+static_cast<std::ptrdiff_t>(end));
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(offset),generated.begin(),generated.end());end=offset+generated.size();
        }
        i=end;
    }
    return fields;
}
Tags consumedSourceCountRecipe(bool binary,unsigned sourceCount) {
    if(sourceCount<3u||sourceCount>UINT8_MAX)
        throw std::runtime_error("consumed source-count recipe is outside 3..255");
    std::vector<double> offsets{beforeOffsets[0],beforeOffsets[1]};
    for(unsigned element=2u;element<sourceCount;++element) {
        const double offset=element==2u?-1.25
            :-2.0-.5*static_cast<double>(element-3u);
        offsets.push_back(offset);
    }
    auto fields=recipe(binary);
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,std::to_string(sourceCount));
            std::size_t lastLinetype=end;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==6)lastLinetype=i;
            if(lastLinetype==end)
                throw std::runtime_error("consumed MLINESTYLE source linetype missing");
            Tags tuples;
            for(unsigned element=2u;element<sourceCount;++element) {
                const int color=static_cast<int>(element)+2;
                const char* linetype=(element%2u)==0u?"ByLayer":"Continuous";
                tuples.insert(tuples.end(),{{49,number(offsets[element])},
                    {62,std::to_string(color)},{6,linetype}});
            }
            const auto insert=lastLinetype+1u;
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(insert),
                tuples.begin(),tuples.end());
            end+=tuples.size();
        } else if(fields[begin].second=="MLINE") {
            setRecordValue(fields,begin,end,73,std::to_string(sourceCount));
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("consumed MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)
                throw std::runtime_error("unexpected consumed MLINE profile");
            const auto point=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==10;});
            if(point==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("consumed MLINE base point missing");
            const auto vertices=geometry(profile);
            const auto ext=extrusion(profile);
            Tags generated{{10,number(vertices.front().first.x)},
                {20,number(vertices.front().first.y)},
                {30,number(vertices.front().first.z)},
                {210,number(ext.x)},{220,number(ext.y)},{230,number(ext.z)}};
            const double shift=justification(profile)==2u?-offsets.back():0.0;
            for(unsigned vertex=0u;vertex<vertices.size();++vertex) {
                const auto pos=vertices[vertex].first;
                const auto dir=vertices[vertex].second;
                const auto mit=miter(profile,vertices,vertex);
                generated.insert(generated.end(),{{11,number(pos.x)},
                    {21,number(pos.y)},{31,number(pos.z)},
                    {12,number(dir.x)},{22,number(dir.y)},{32,number(dir.z)},
                    {13,number(mit.x)},{23,number(mit.y)},{33,number(mit.z)}});
                for(const double offset:offsets)
                    generated.insert(generated.end(),{{74,"2"},
                        {41,number(parameterForOffset(profile,vertex,offset,shift))},
                        {41,number(0.0)},{75,"0"}});
            }
            const auto pointIndex=static_cast<std::size_t>(point-fields.begin());
            fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(pointIndex),
                fields.begin()+static_cast<std::ptrdiff_t>(end));
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(pointIndex),
                generated.begin(),generated.end());
            begin=pointIndex+generated.size();
            continue;
        }
        begin=end;
    }
    return fields;
}
Tags simpleFillCountRecipe(bool binary,unsigned sourceCount,int entityFlags=13) {
    if(sourceCount<3u||sourceCount>UINT8_MAX)
        throw std::runtime_error("simple-fill MLINE source count is outside 3..255");
    auto fields=consumedSourceCountRecipe(binary,sourceCount);
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second!="MLINE") {begin=end;continue;}
        setRecordValue(fields,begin,end,71,std::to_string(entityFlags));
        const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
            fields.begin()+static_cast<std::ptrdiff_t>(end),
            [](const auto& field){return field.first==5;});
        if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
            throw std::runtime_error("simple-fill MLINE identity missing");
        std::size_t tuple=0u;
        for(std::size_t i=begin+1u;i<end;) {
            if(fields[i].first!=74){++i;continue;}
            if(i+3u>=end||fields[i+1u].first!=41||fields[i+2u].first!=41
                ||fields[i+3u].first!=75)
                throw std::runtime_error("simple-fill MLINE parameter tuple is malformed");
            const double first=std::stod(fields[i+1u].second);
            fields[i+3u].second="2";
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i+4u),
                {{42,number(first)},{42,number(0.0)}});
            end+=2u;i+=6u;++tuple;
        }
        if(tuple!=sourceCount*3u)
            throw std::runtime_error("simple-fill MLINE parameter count mismatch");
        begin=end;
    }
    return fields;
}
Tags fourElementRecipe(bool binary) {
    return consumedSourceCountRecipe(binary,4u);
}
Tags fiveElementRecipe(bool binary) {
    auto fields=fourElementRecipe(binary);
    const std::array<double,5> offsets{{beforeOffsets[0],beforeOffsets[1],-1.25,-2.0,-2.5}};
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,"5");
            std::size_t lastLinetype=end;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==6)lastLinetype=i;
            if(lastLinetype==end)
                throw std::runtime_error("five-element MLINESTYLE source linetype missing");
            const Tags tuple{{49,number(offsets.back())},{62,"6"},{6,"ByLayer"}};
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(lastLinetype+1u),
                tuple.begin(),tuple.end());
            end+=tuple.size();
        } else if(fields[begin].second=="MLINE") {
            setRecordValue(fields,begin,end,73,"5");
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("five-element MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected five-element MLINE profile");
            std::vector<std::size_t> tuples;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=12u)
                throw std::runtime_error("four-element MLINE source parameter count mismatch");
            const double shift=justification(profile)==2u?2.5:0.0;
            for(std::size_t i=0u;i<tuples.size();++i) {
                const auto index=tuples[i];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41
                    ||fields[index+3u].first!=75)
                    throw std::runtime_error("four-element MLINE source tuple mismatch");
                fields[index+1u].second=number(parameterForOffset(
                    profile,static_cast<unsigned>(i/4u),offsets[i%4u],shift));
            }
            for(std::size_t vertex=3u;vertex>0u;--vertex) {
                const auto index=tuples[vertex*4u-1u]+4u;
                const auto value=number(parameterForOffset(
                    profile,static_cast<unsigned>(vertex-1u),offsets.back(),shift));
                const Tags tuple{{74,"2"},{41,value},{41,number(0.0)},{75,"0"}};
                fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(index),
                    tuple.begin(),tuple.end());
                end+=tuple.size();
            }
        }
        begin=end;
    }
    return fields;
}
Tags sixElementRecipe(bool binary) {
    auto fields=fiveElementRecipe(binary);
    const std::array<double,6> offsets{{beforeOffsets[0],beforeOffsets[1],-1.25,-2.0,-2.5,-3.0}};
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,"6");
            std::size_t lastLinetype=end;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==6)lastLinetype=i;
            if(lastLinetype==end)
                throw std::runtime_error("six-element MLINESTYLE source linetype missing");
            const Tags tuple{{49,number(offsets.back())},{62,"7"},{6,"Continuous"}};
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(lastLinetype+1u),
                tuple.begin(),tuple.end());
            end+=tuple.size();
        } else if(fields[begin].second=="MLINE") {
            setRecordValue(fields,begin,end,73,"6");
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("six-element MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected six-element MLINE profile");
            std::vector<std::size_t> tuples;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=15u)
                throw std::runtime_error("five-element MLINE source parameter count mismatch");
            const double shift=justification(profile)==2u?3.0:0.0;
            for(std::size_t i=0u;i<tuples.size();++i) {
                const auto index=tuples[i];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41
                    ||fields[index+3u].first!=75)
                    throw std::runtime_error("five-element MLINE source tuple mismatch");
                fields[index+1u].second=number(parameterForOffset(
                    profile,static_cast<unsigned>(i/5u),offsets[i%5u],shift));
            }
            for(std::size_t vertex=3u;vertex>0u;--vertex) {
                const auto index=tuples[vertex*5u-1u]+4u;
                const auto value=number(parameterForOffset(
                    profile,static_cast<unsigned>(vertex-1u),offsets.back(),shift));
                const Tags tuple{{74,"2"},{41,value},{41,number(0.0)},{75,"0"}};
                fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(index),
                    tuple.begin(),tuple.end());
                end+=tuple.size();
            }
        }
        begin=end;
    }
    return fields;
}
Tags sevenElementRecipe(bool binary) {
    auto fields=sixElementRecipe(binary);
    const std::array<double,7> offsets{{beforeOffsets[0],beforeOffsets[1],-1.25,-2.0,-2.5,-3.0,-3.5}};
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,"7");
            std::size_t lastLinetype=end;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==6)lastLinetype=i;
            if(lastLinetype==end)
                throw std::runtime_error("seven-element MLINESTYLE source linetype missing");
            const Tags tuple{{49,number(offsets.back())},{62,"8"},{6,"ByLayer"}};
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(lastLinetype+1u),
                tuple.begin(),tuple.end());
            end+=tuple.size();
        } else if(fields[begin].second=="MLINE") {
            setRecordValue(fields,begin,end,73,"7");
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("seven-element MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected seven-element MLINE profile");
            std::vector<std::size_t> tuples;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=18u)
                throw std::runtime_error("six-element MLINE source parameter count mismatch");
            const double shift=justification(profile)==2u?3.5:0.0;
            for(std::size_t i=0u;i<tuples.size();++i) {
                const auto index=tuples[i];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41
                    ||fields[index+3u].first!=75)
                    throw std::runtime_error("six-element MLINE source tuple mismatch");
                fields[index+1u].second=number(parameterForOffset(
                    profile,static_cast<unsigned>(i/6u),offsets[i%6u],shift));
            }
            for(std::size_t vertex=3u;vertex>0u;--vertex) {
                const auto index=tuples[vertex*6u-1u]+4u;
                const auto value=number(parameterForOffset(
                    profile,static_cast<unsigned>(vertex-1u),offsets.back(),shift));
                const Tags tuple{{74,"2"},{41,value},{41,number(0.0)},{75,"0"}};
                fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(index),
                    tuple.begin(),tuple.end());
                end+=tuple.size();
            }
        }
        begin=end;
    }
    return fields;
}
Tags eightElementRecipe(bool binary) {
    auto fields=sevenElementRecipe(binary);
    const std::array<double,8> offsets{{beforeOffsets[0],beforeOffsets[1],-1.25,-2.0,-2.5,-3.0,-3.5,-4.0}};
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,"8");
            std::size_t lastLinetype=end;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==6)lastLinetype=i;
            if(lastLinetype==end)
                throw std::runtime_error("eight-element MLINESTYLE source linetype missing");
            const Tags tuple{{49,number(offsets.back())},{62,"9"},{6,"Continuous"}};
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(lastLinetype+1u),
                tuple.begin(),tuple.end());
            end+=tuple.size();
        } else if(fields[begin].second=="MLINE") {
            setRecordValue(fields,begin,end,73,"8");
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("eight-element MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected eight-element MLINE profile");
            std::vector<std::size_t> tuples;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=21u)
                throw std::runtime_error("seven-element MLINE source parameter count mismatch");
            const double shift=justification(profile)==2u?4.0:0.0;
            for(std::size_t i=0u;i<tuples.size();++i) {
                const auto index=tuples[i];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41
                    ||fields[index+3u].first!=75)
                    throw std::runtime_error("seven-element MLINE source tuple mismatch");
                fields[index+1u].second=number(parameterForOffset(
                    profile,static_cast<unsigned>(i/7u),offsets[i%7u],shift));
            }
            for(std::size_t vertex=3u;vertex>0u;--vertex) {
                const auto index=tuples[vertex*7u-1u]+4u;
                const auto value=number(parameterForOffset(
                    profile,static_cast<unsigned>(vertex-1u),offsets.back(),shift));
                const Tags tuple{{74,"2"},{41,value},{41,number(0.0)},{75,"0"}};
                fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(index),
                    tuple.begin(),tuple.end());
                end+=tuple.size();
            }
        }
        begin=end;
    }
    return fields;
}
Tags nineElementRecipe(bool binary) {
    auto fields=eightElementRecipe(binary);
    const std::array<double,9> offsets{{beforeOffsets[0],beforeOffsets[1],
        -1.25,-2.0,-2.5,-3.0,-3.5,-4.0,-4.5}};
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,"9");
            std::size_t lastLinetype=end;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==6)lastLinetype=i;
            if(lastLinetype==end)
                throw std::runtime_error("nine-element MLINESTYLE source linetype missing");
            const Tags tuple{{49,number(offsets.back())},{62,"10"},{6,"ByLayer"}};
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(lastLinetype+1u),
                tuple.begin(),tuple.end());
            end+=tuple.size();
        } else if(fields[begin].second=="MLINE") {
            setRecordValue(fields,begin,end,73,"9");
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("nine-element MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected nine-element MLINE profile");
            std::vector<std::size_t> tuples;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=24u)
                throw std::runtime_error("eight-element MLINE source parameter count mismatch");
            const double shift=justification(profile)==2u?4.5:0.0;
            for(std::size_t i=0u;i<tuples.size();++i) {
                const auto index=tuples[i];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41
                    ||fields[index+3u].first!=75)
                    throw std::runtime_error("eight-element MLINE source tuple mismatch");
                fields[index+1u].second=number(parameterForOffset(
                    profile,static_cast<unsigned>(i/8u),offsets[i%8u],shift));
            }
            for(std::size_t vertex=3u;vertex>0u;--vertex) {
                const auto index=tuples[vertex*8u-1u]+4u;
                const auto value=number(parameterForOffset(
                    profile,static_cast<unsigned>(vertex-1u),offsets.back(),shift));
                const Tags tuple{{74,"2"},{41,value},{41,number(0.0)},{75,"0"}};
                fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(index),
                    tuple.begin(),tuple.end());
                end+=tuple.size();
            }
        }
        begin=end;
    }
    return fields;
}
Tags tenElementRecipe(bool binary) {
    auto fields=nineElementRecipe(binary);
    const std::array<double,10> offsets{{beforeOffsets[0],beforeOffsets[1],
        -1.25,-2.0,-2.5,-3.0,-3.5,-4.0,-4.5,-5.0}};
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,"10");
            std::size_t lastLinetype=end;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==6)lastLinetype=i;
            if(lastLinetype==end)
                throw std::runtime_error("ten-element MLINESTYLE source linetype missing");
            const Tags tuple{{49,number(offsets.back())},{62,"11"},{6,"Continuous"}};
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(lastLinetype+1u),
                tuple.begin(),tuple.end());
            end+=tuple.size();
        } else if(fields[begin].second=="MLINE") {
            setRecordValue(fields,begin,end,73,"10");
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),
                [](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("ten-element MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected ten-element MLINE profile");
            std::vector<std::size_t> tuples;
            for(std::size_t i=begin+1u;i<end;++i)
                if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=27u)
                throw std::runtime_error("nine-element MLINE source parameter count mismatch");
            const double shift=justification(profile)==2u?5.0:0.0;
            for(std::size_t i=0u;i<tuples.size();++i) {
                const auto index=tuples[i];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41
                    ||fields[index+3u].first!=75)
                    throw std::runtime_error("nine-element MLINE source tuple mismatch");
                fields[index+1u].second=number(parameterForOffset(
                    profile,static_cast<unsigned>(i/9u),offsets[i%9u],shift));
            }
            for(std::size_t vertex=3u;vertex>0u;--vertex) {
                const auto index=tuples[vertex*9u-1u]+4u;
                const auto value=number(parameterForOffset(
                    profile,static_cast<unsigned>(vertex-1u),offsets.back(),shift));
                const Tags tuple{{74,"2"},{41,value},{41,number(0.0)},{75,"0"}};
                fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(index),
                    tuple.begin(),tuple.end());
                end+=tuple.size();
            }
        }
        begin=end;
    }
    return fields;
}
Tags elevenElementRecipe(bool binary) {
    return consumedSourceCountRecipe(binary,11u);
}
Tags twelveElementRecipe(bool binary) {
    return consumedSourceCountRecipe(binary,12u);
}
Tags threeElementRecipe(bool binary) {
    auto fields=fourElementRecipe(binary);
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        const auto type=fields[begin].second;
        if(type=="MLINESTYLE") {
            setRecordValue(fields,begin,end,71,"3");
            std::vector<std::size_t> offsets,colors,linetypes;
            for(std::size_t i=begin+1u;i<end;++i) {
                if(fields[i].first==49)offsets.push_back(i);
                if(fields[i].first==62)colors.push_back(i);
                if(fields[i].first==6)linetypes.push_back(i);
            }
            if(offsets.size()!=4u||colors.size()!=5u||linetypes.size()!=4u)
                throw std::runtime_error("four-element MLINESTYLE source shape mismatch");
            std::array<std::size_t,3> remove{{offsets.back(),colors.back(),linetypes.back()}};
            std::sort(remove.begin(),remove.end(),std::greater<std::size_t>());
            for(const auto index:remove)fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(index));
            end-=remove.size();
        } else if(type=="MLINE") {
            setRecordValue(fields,begin,end,73,"3");
            const auto id=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(begin+1u),
                fields.begin()+static_cast<std::ptrdiff_t>(end),[](const auto& field){return field.first==5;});
            if(id==fields.begin()+static_cast<std::ptrdiff_t>(end))
                throw std::runtime_error("three-element MLINE identity missing");
            const unsigned profile=id->second=="D100"?0u:id->second=="D101"?1u:2u;
            if(profile>1u)throw std::runtime_error("unexpected three-element MLINE profile");
            std::vector<std::size_t> tuples;
            for(std::size_t i=begin+1u;i<end;++i)if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=12u)throw std::runtime_error("four-element MLINE parameter tuple count mismatch");
            for(int vertex=2;vertex>=0;--vertex) {
                const auto index=tuples[static_cast<std::size_t>(vertex)*4u+3u];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41||fields[index+3u].first!=75)
                    throw std::runtime_error("four-element MLINE parameter tuple mismatch");
                fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(index),
                    fields.begin()+static_cast<std::ptrdiff_t>(index+4u));
                end-=4u;
            }
            tuples.clear();
            for(std::size_t i=begin+1u;i<end;++i)if(fields[i].first==74)tuples.push_back(i);
            if(tuples.size()!=9u)throw std::runtime_error("three-element MLINE parameter tuple count mismatch");
            const std::array<double,3> offsets{{beforeOffsets[0],beforeOffsets[1],-1.25}};
            const double shift=justification(profile)==2u?1.25:0.0;
            for(std::size_t i=0u;i<tuples.size();++i) {
                const auto index=tuples[i];
                if(fields[index+1u].first!=41||fields[index+2u].first!=41||fields[index+3u].first!=75)
                    throw std::runtime_error("three-element MLINE parameter tuple mismatch");
                fields[index+1u].second=number(parameterForOffset(profile,static_cast<unsigned>(i/3u),
                    offsets[i%3u],shift));
            }
        }
        begin=end;
    }
    return fields;
}
bool close(double a,double b){return std::isfinite(a)&&std::isfinite(b)&&std::fabs(a-b)<=2e-5*(1.0+(std::max)(std::fabs(a),std::fabs(b)));}
std::vector<std::string> values(const Row& row,int code){std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;}
bool oneNumber(const Row& row,int code,double expected){const auto found=values(row,code);return found.size()==1u&&close(std::stod(found.front()),expected);}
bool outputProof(const std::filesystem::path& path,bool binary,int entityFlags=1,unsigned vertexCount=3u) {
    const auto rows=mlineStyleAuthorityControls::records(path,binary);unsigned consumers=0u,styles=0u;
    for(const auto& row:rows) {
        if(row.type=="MLINESTYLE") {
            const auto offsets=values(row,49);
            if(offsets.size()!=2u||!close(std::stod(offsets[0]),afterOffsets[0])
                ||!close(std::stod(offsets[1]),afterOffsets[1])){std::cerr<<"output style offsets mismatch\n";return false;}
            ++styles;
        }
        if(row.type!="MLINE")continue;
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;if(profile>1u)return false;
        if(row.section!=(profile?"BLOCKS":"ENTITIES")||!oneNumber(row,70,justification(profile))
            ||!oneNumber(row,71,entityFlags)||!oneNumber(row,72,vertexCount)||!oneNumber(row,73,2)
            ||!oneNumber(row,40,scale(profile))||!values(row,42).empty())return false;
        const auto actual=values(row,41);if(actual.size()!=vertexCount*4u){std::cerr<<"output MLINE parameter count="<<actual.size()<<"\n";return false;}std::size_t at=0u;
        for(unsigned vertex=0u;vertex<vertexCount;++vertex)for(unsigned element=0u;element<2u;++element)
            if(!close(std::stod(actual[at++]),parameter(profile,vertex,element,afterOffsets,vertexCount))
                ||std::stod(actual[at++])!=0.0){std::cerr<<"output MLINE parameter mismatch profile="<<profile<<" vertex="<<vertex<<" element="<<element<<"\n";return false;}
        ++consumers;
    }
    if(styles!=1u||consumers!=2u){std::cerr<<"output record counts styles="<<styles<<" consumers="<<consumers<<"\n";return false;}
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)
        ||actual.mLineStyles.size()!=1u||actual.mLineStyles.front().elements.size()!=2u
        ||!close(actual.mLineStyles.front().elements[0].offset,afterOffsets[0])
        ||!close(actual.mLineStyles.front().elements[1].offset,afterOffsets[1])){std::cerr<<"output readback style mismatch\n";return false;}
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u){std::cerr<<"output readback consumer count="<<lines.size()<<"\n";return false;}
    for(unsigned profile=0u;profile<2u;++profile) {
        const auto& line=*lines[profile];const auto points=geometry(profile,vertexCount);const auto ext=extrusion(profile);
        const auto same=[](const DRW_Coord& value,const Vec& expected) {
            return close(value.x,expected.x)&&close(value.y,expected.y)&&close(value.z,expected.z);
        };
        if(line.numVerts!=vertexCount||line.numLines!=2u||line.vertlist.size()!=vertexCount
            ||line.justification!=justification(profile)||line.openClosed!=entityFlags||!close(line.scale,scale(profile))
            ||!close(line.extPoint.x,ext.x)||!close(line.extPoint.y,ext.y)||!close(line.extPoint.z,ext.z)
            ||!same(line.basePoint,points.front().first)||!same(line.vertlist.front().position,points.front().first)) {
            std::cerr<<"output readback geometry header profile="<<profile<<" numVerts="<<line.numVerts<<" verts="<<line.vertlist.size()<<" scale="<<line.scale<<" just="<<line.justification<<"\n";return false;}
        for(unsigned vertex=0u;vertex<vertexCount;++vertex) {
            const auto& model=line.vertlist[vertex];if(model.segParms.size()!=2u||model.areaFillParms.size()!=2u)return false;
            if(!same(model.position,points[vertex].first)||!same(model.vertexDir,points[vertex].second)
                ||!same(model.miterDir,miter(profile,points,vertex)))return false;
            for(unsigned element=0u;element<2u;++element)
                if(model.segParms[element].size()!=2u||!close(model.segParms[element][0],parameter(profile,vertex,element,afterOffsets,vertexCount))
                    ||model.segParms[element][1]!=0.0||!model.areaFillParms[element].empty()){std::cerr<<"output readback parameters profile="<<profile<<" v="<<vertex<<" e="<<element<<" size="<<model.segParms[element].size()<<" value="<<(model.segParms[element].empty()?999:model.segParms[element][0])<<"\n";return false;}
        }
    }
    return true;
}
bool outputProofElementCount(const std::filesystem::path& path,bool binary,int entityFlags,
        const DRW_MLineStyle& expectedStyle) {
    const auto& expected=expectedStyle.elements;
    if(expected.size()<2u||expected.size()>UINT8_MAX)return false;
    std::vector<double> offsets;offsets.reserve(expected.size());
    for(const auto& element:expected)offsets.push_back(element.offset);
    std::string outputStyleHandle;
    const auto sameName=[](const std::string& a,const std::string& b) {
        if(a.size()!=b.size())return false;
        for(std::size_t i=0u;i<a.size();++i) {
            const auto upper=[](unsigned char c){return c>='a'&&c<='z'?c-('a'-'A'):c;};
            if(upper(static_cast<unsigned char>(a[i]))!=upper(static_cast<unsigned char>(b[i])))return false;
        }
        return true;
    };
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    std::vector<std::string> styleReferences;
    unsigned styles=0u,consumers=0u;
    for(const auto& row:rows) {
        if(row.type=="MLINESTYLE") {
            const auto handles=values(row,5),actualOffsets=values(row,49);
            const auto actualColors=values(row,62),actualLinetypes=values(row,6);
            if(actualOffsets.size()!=expected.size()||actualColors.size()!=expected.size()+1u
                ||actualLinetypes.size()!=expected.size()||handles.size()!=1u
                ||!oneNumber(row,71,static_cast<double>(expected.size()))
                ||!close(std::stod(actualColors.front()),expectedStyle.fillColor))return false;
            outputStyleHandle=handles.front();
            for(std::size_t i=0u;i<expected.size();++i)
                if(!close(std::stod(actualOffsets[i]),expected[i].offset)
                    ||!close(std::stod(actualColors[i+1u]),expected[i].color)
                    ||!sameName(actualLinetypes[i],expected[i].linetype))return false;
            ++styles;
        }
        if(row.type!="MLINE")continue;
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        if(profile>1u||row.section!=(profile?"BLOCKS":"ENTITIES")
            ||!oneNumber(row,71,entityFlags)||!oneNumber(row,72,3u)
            ||!oneNumber(row,73,static_cast<double>(expected.size()))
            ||values(row,340).size()!=1u)return false;
        styleReferences.push_back(values(row,340).front());
        const auto parameters=values(row,41),counts=values(row,74),fillCounts=values(row,75);
        const auto vertices=geometry(profile);
        if(parameters.size()!=vertices.size()*expected.size()*2u
            ||counts.size()!=vertices.size()*expected.size()
            ||fillCounts.size()!=vertices.size()*expected.size()
            ||!values(row,42).empty())return false;
        double minimum=offsets.front();for(const double offset:offsets)minimum=(std::min)(minimum,offset);
        const double shift=justification(profile)==2u?-minimum:0.0;
        std::size_t at=0u,tuple=0u;
        for(unsigned vertex=0u;vertex<vertices.size();++vertex)
            for(std::size_t element=0u;element<expected.size();++element,++tuple) {
                const double parameter=parameterForOffset(profile,vertex,offsets[element],shift);
                if(!close(std::stod(parameters[at++]),parameter)
                    ||std::stod(parameters[at++])!=0.0
                    ||std::stod(counts[tuple])!=2.0||std::stod(fillCounts[tuple])!=0.0)return false;
            }
        ++consumers;
    }
    if(styles!=1u||consumers!=2u||styleReferences.size()!=2u||outputStyleHandle.empty()
        ||styleReferences[0]!=outputStyleHandle||styleReferences[1]!=outputStyleHandle)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().elements.size()!=expected.size())return false;
    const auto& actualStyle=actual.mLineStyles.front();
    if(actualStyle.flags!=expectedStyle.flags||actualStyle.fillColor!=expectedStyle.fillColor
        ||actualStyle.elements.size()!=expected.size())return false;
    for(std::size_t i=0u;i<expected.size();++i)
        if(!close(actualStyle.elements[i].offset,expected[i].offset)
            ||actualStyle.elements[i].color!=expected[i].color
            ||!sameName(actualStyle.elements[i].linetype,expected[i].linetype))return false;
    const auto lines=mlineStyleAuthorityControls::consumers(actual);
    if(lines.size()!=2u)return false;
    for(unsigned profile=0u;profile<2u;++profile) {
        const auto& line=*lines[profile];const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        const auto same=[](const DRW_Coord& value,const Vec& expectedValue) {
            return close(value.x,expectedValue.x)&&close(value.y,expectedValue.y)
                &&close(value.z,expectedValue.z);
        };
        if(line.styleHandle!=actualStyle.handle||line.openClosed!=entityFlags
            ||line.numVerts!=vertices.size()||line.numLines!=expected.size()
            ||line.vertlist.size()!=vertices.size()||line.justification!=justification(profile)
            ||!close(line.scale,scale(profile))||!same(line.extPoint,ext)
            ||!same(line.basePoint,vertices.front().first))return false;
        for(unsigned vertex=0u;vertex<vertices.size();++vertex) {
            const auto& point=line.vertlist[vertex];
            if(point.segParms.size()!=expected.size()||point.areaFillParms.size()!=expected.size()
                ||!same(point.position,vertices[vertex].first)
                ||!same(point.vertexDir,vertices[vertex].second)
                ||!same(point.miterDir,miter(profile,vertices,vertex)))return false;
            for(std::size_t element=0u;element<expected.size();++element) {
                const auto& segment=point.segParms[element];
                if(segment.size()!=2u||!close(segment[0],parameterForOffset(profile,vertex,
                        offsets[element],justification(profile)==2u?-*std::min_element(offsets.begin(),offsets.end()):0.0))
                    ||segment[1]!=0.0||!point.areaFillParms[element].empty())return false;
            }
        }
    }
    return true;
}
}
}

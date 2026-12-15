namespace {
namespace mlineLtypeAppIdXdataControls {

bool runBudgetTemporary() {
    constexpr std::size_t budgetProviderCount=2048u;
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-ltype-appid-budget-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    dx_iface adapter;dx_data overBudget;
    bool passed=write(input,sourceWithManyPairs(false,budgetProviderCount),false,
                      "AC1027")
        &&adapter.fileImport(input.string(),&overBudget,false);
    const auto selected=std::find_if(overBudget.lineTypes.begin(),
        overBudget.lineTypes.end(),[](const auto& value) {
            return value.handle==0x103u;
        });
    const auto appCount=std::count_if(overBudget.appIds.begin(),
        overBudget.appIds.end(),[](const auto& value) {
            return value.name.rfind("MLINE_LTYPE_XDATA",0u)==0u;
        });
    passed=passed&&selected!=overBudget.lineTypes.end()
        &&selected->extData.size()==budgetProviderCount*2u
        &&appCount==budgetProviderCount;
    if(passed) {
        sentinel(output);
        passed=!adapter.fileExport(output.string(),DRW::AC1027,false,
                                   &overBudget,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output);
    }
    if(passed) {
        dx_data boundedRetry;
        passed=write(input,sourceWithManyPairs(false,16u),false,"AC1027")
            &&adapter.fileImport(input.string(),&boundedRetry,false)
            &&adapter.fileExport(output.string(),DRW::AC1027,false,
                                 &boundedRetry,false,true)
            &&pairProviderProof(output,false,indexedAppIdPairs(16u));
    }
    if(passed) {
        std::error_code error;std::filesystem::remove_all(dir,error);
        std::cout<<"MLINE LTYPE APPID retained-byte budget refusal: 2048 providers; "
                 <<"destination preserved; same-adapter 16-provider retry passed\n";
    } else {
        std::cerr<<"MLINE LTYPE APPID budget artifacts: "<<dir<<'\n';
    }
    return passed;
}
}


namespace mlineLtypeEditControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
using Names=mlineStyleBodyTransactionControls::LtypeNames;
const Names originalNames{{"ByLayer","Continuous"}};
Tags recipe(bool binary) {return mlineLtypeProviderControls::withProvider(mlineStyleAuthorityControls::recipe(binary),false);}
std::vector<std::size_t> nameSlots(const DRW_RawDxfObject& record) {
    std::vector<std::size_t> result;unsigned depth=0u,elements=0u;bool body=false;
    for(std::size_t i=0u;i<record.groups.size();++i) {
        const auto& field=record.groups[i];const auto code=field.code();
        if(code==102){if(field.type()!=DRW_Variant::STRING||!field.content.s)throw std::runtime_error("LTYPE application marker");
            if(*field.content.s=="}"){if(!depth)throw std::runtime_error("LTYPE application depth");--depth;}else ++depth;continue;}
        if(depth)continue;if(code==100){body=field.type()==DRW_Variant::STRING&&field.content.s&&*field.content.s=="AcDbMlineStyle";continue;}
        if(!body)continue;if(code==49)++elements;
        if(code==6){if(!elements||result.size()!=elements-1u)throw std::runtime_error("LTYPE tuple name count");result.push_back(i);}
    }
    if(depth||result.size()!=elements)throw std::runtime_error("LTYPE tuple name scope");return result;
}
void rawName(DRW_RawDxfObject& record,std::size_t element,const std::string& text) {
    const auto slots=nameSlots(record);if(element>=slots.size())throw std::runtime_error("LTYPE element missing");
    record.groups[slots[element]]=DRW_Variant(6,UTF8STRING(text));if(record.hasRawValues)record.rawValues[slots[element]]=text;
}
void rawName(dx_data& data,std::size_t element,const std::string& text){rawName(mlineStyleBodyTransactionControls::raw(data),element,text);}
bool sameStyle(const DRW_MLineStyle& a,const DRW_MLineStyle& b) {
    if(a.handle!=b.handle||a.parentHandle!=b.parentHandle||a.name!=b.name||a.description!=b.description||a.flags!=b.flags
        ||a.startAngle!=b.startAngle||a.endAngle!=b.endAngle||a.fillColor!=b.fillColor||a.fillColor24!=b.fillColor24
        ||a.fillColorMethod!=b.fillColorMethod||a.fillColorFlags!=b.fillColorFlags||a.fillColorName!=b.fillColorName
        ||a.fillColorBookName!=b.fillColorBookName||a.fillColorDwgIndex!=b.fillColorDwgIndex||a.elements.size()!=b.elements.size())return false;
    for(std::size_t i=0u;i<a.elements.size();++i) {
        const auto& x=a.elements[i];const auto& y=b.elements[i];
        if(!mlineStyleBodyTransactionControls::sameDoubleRepresentation(x.offset,y.offset)||x.color!=y.color||x.color24!=y.color24||x.colorMethod!=y.colorMethod||x.colorFlags!=y.colorFlags
            ||x.colorName!=y.colorName||x.colorBookName!=y.colorBookName||x.colorDwgIndex!=y.colorDwgIndex
            ||x.linetype!=y.linetype||x.linetypeIndex!=y.linetypeIndex||x.linetypeHandle!=y.linetypeHandle)return false;
    }
    return true;
}
template<class Lines>bool caller(dx_data& data,const DRW_MLineStyle& style,const DRW_RawDxfObject& raw,const Lines& lines) {
    return data.mLineStyles.size()==1u&&sameStyle(data.mLineStyles.front(),style)
        &&mlineStyleBodyTransactionControls::aciRawUnchanged(raw,mlineStyleBodyTransactionControls::raw(data))
        &&data.lineTypes.size()==lines.size()&&std::equal(data.lineTypes.begin(),data.lineTypes.end(),lines.begin(),mlineLtypeProviderControls::sameProvider)
        &&mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE");
}
bool complete(const std::filesystem::path& path,bool binary,const Names& names,int fill=256,int flags=0) {
    if(!mlineLtypeProviderControls::providerProof(path,binary,"source EditDash",flags)
        ||!mlineStyleAuthorityControls::proof(path,binary,"EFFECTIVE_STYLE",false,false,"AC1027","OLD_ENTITY_NAME",names[0],names[1],fill))return false;
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u)return false;
    const auto& style=actual.mLineStyles.front();
    return style.elements.size()==2u&&style.elements[0].linetype==names[0]&&style.elements[1].linetype==names[1]
        &&style.elements[0].linetypeIndex==-1&&style.elements[1].linetypeIndex==-1
        &&style.elements[0].linetypeHandle==0u&&style.elements[1].linetypeHandle==0u;
}
bool canonicalFlagsPreserved(const std::filesystem::path& path,bool binary,
                             std::string_view flagged) {
    const std::array<std::pair<std::string,std::string>,3> mandatory{{
        {"ByBlock","14"},{"ByLayer","15"},{"Continuous","16"}}};
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    for(const auto& expected:mandatory) {
        unsigned matches=0u;
        for(const auto& row:rows)if(row.type=="LTYPE") {
            std::vector<std::string> names,flags;
            for(const auto& field:row.fields) {
                if(field.first==2)names.push_back(field.second);
                if(field.first==70)flags.push_back(field.second);
            }
            if(names==std::vector<std::string>{expected.first}) {
                std::int64_t flag=0;
                if(row.id!=expected.second||row.owner!="5"||flags.size()!=1u
                    ||!dx_raster_output::integer(flags.front(),flag)
                    ||flag!=(expected.first==flagged ? 64 : 0)) {
                    std::cerr<<"canonical LTYPE wire mismatch name="<<expected.first<<" id="<<row.id
                        <<" owner="<<row.owner<<" flags="<<(flags.empty()?"<missing>":flags.front())<<'\n';return false;
                }
                ++matches;
            }
        }
        if(matches!=1u){std::cerr<<"canonical LTYPE wire row count name="<<expected.first<<" matches="<<matches<<'\n';return false;}
    }
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)){std::cerr<<"canonical LTYPE output readback failed\n";return false;}
    const std::array<std::string,3> selected{{"ByBlock","ByLayer","Continuous"}};
    for(const auto& expected:selected) {
        unsigned matches=0u;
        for(const auto& value:actual.lineTypes)if(value.name==expected) {
            if(value.flags!=(expected==flagged ? 64 : 0)){std::cerr<<"canonical LTYPE readback flags name="<<expected<<" flags="<<value.flags<<'\n';return false;}++matches;
        }
        if(matches!=1u){std::cerr<<"canonical LTYPE readback row count name="<<expected<<" matches="<<matches<<" names=";
            for(const auto& value:actual.lineTypes)std::cerr<<value.name<<',';std::cerr<<'\n';return false;}
    }
    return true;
}
bool peer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary,std::string_view mode) {
    if(mode!="typed"&&mode!="raw"&&mode!="both")return false;
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;DRW_MLineStyle* selected=nullptr;
    for(const auto& dictionary:data.dictionaries)for(const auto& entry:dictionary.m_entries)if(entry.m_name=="PeerMline")
        for(auto& style:data.mLineStyles)if(style.handle==entry.m_handle&&style.parentHandle==dictionary.handle) {
            if(selected)return false;selected=&style;
        }
    if(!selected||selected->elements.size()!=2u)return false;
    if(mode=="typed"||mode=="both")selected->elements[0].linetype="PeerDash";
    if(mode=="raw"||mode=="both") {
        DRW_RawDxfObject* raw=nullptr;for(auto& row:data.rawNamedResourceObjects)if(row.handle==selected->handle){if(raw)return false;raw=&row;}
        if(!raw)return false;rawName(*raw,0u,"PeerDash");
    }
    return adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});std::size_t begin=0u,end=0u;std::vector<std::size_t> names;
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==0&&fields[i].text=="SECTION"&&fields[i+1u].text=="OBJECTS") {
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
        }
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);bool selected=false;
        for(std::size_t i=0u;i<fields.size();++i) {
            if(fields[i].code==0)selected=fields[i].text=="MLINESTYLE";
            if(selected&&fields[i].code==6&&fields[i].begin>=begin&&fields[i].begin<end)names.push_back(i);
        }
        if(names.size()!=2u||fields[names[0]].text!="EditDash"||fields[names[1]].text!="Continuous")return false;
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        if(!A::mlineStylesReplay(*this,view))return false;
        for(unsigned mode=0u;mode<3u;++mode) {
            auto changed=body;
            for(unsigned j=2u;j--;)if(mode==j||mode==2u) {
                const auto& field=fields[names[j]];std::string replacement=j?"EditDash":"Continuous";replacement.push_back(binary?'\0':'\n');
                changed.replace(field.value-begin,field.end-field.value,replacement);
            }
            auto bad=view;bad.bytes=changed;
            if(A::mlineStylesReplay(*this,bad)||!A::mlineStylesReplay(*this,view))return false;++corruptions;
        }
        return corruptions==3u&&dx_iface::finalizeDxfWrite();
    }
};
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"ltype-edit-input.dxf",output=dir/"ltype-edit-output.dxf";
    std::size_t profiles=0u,readbacks=0u,conflicts=0u,invalid=0u,unqualified=0u,legacy=0u,late=0u,copied=0u,retries=0u,corruptions=0u,scopes=0u,insertions=0u,faults=0u,unreached=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE LTYPE edit line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
        <<" conflicts="<<conflicts<<" invalid="<<invalid<<" unqualified="<<unqualified<<" late="<<late<<" copied="<<copied<<'\n';return false;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u
            ||data.mLineStyles.front().elements[0].linetype!="ByLayer")return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        const auto reset=[&]{data.mLineStyles=typed;data.rawNamedResourceObjects=raws;};
        const auto check=[&](const Names& names) {
            const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(output,binary,names)||!caller(data,style,raw,lines))return false;
            ++readbacks;return true;
        };
        if(!check(originalNames))return fail(__LINE__);
        for(unsigned element=0u;element<2u;++element)for(unsigned mode=0u;mode<3u;++mode) {
            reset();Names wanted=originalNames;wanted[element]="EditDash";
            if(mode!=1u)data.mLineStyles.front().elements[element].linetype="EditDash";
            if(mode!=0u)rawName(data,element,"EditDash");
            if(!check(wanted))return fail(__LINE__);
        }
        reset();data.mLineStyles.front().elements[0].linetype="EditDash";rawName(data,1u,"EditDash");
        if(!check({{"EditDash","EditDash"}}))return fail(__LINE__);
        for(unsigned element=0u;element<2u;++element) {
            reset();data.mLineStyles.front().elements[element].linetype="EditDash";rawName(data,element,element?"ByLayer":"Continuous");
            const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
            sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller(data,style,raw,lines))return fail(__LINE__);++conflicts;
            rawName(data,element,"EditDash");Names wanted=originalNames;wanted[element]="EditDash";
            if(!check(wanted))return fail(__LINE__);++retries;
        }
        ++profiles;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<9u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;auto& style=data.mLineStyles.front();style.elements[0].linetype="EditDash";
        if(kind==0u)style.elements[0].linetype="MissingDash";if(kind==1u){style.elements[0].linetype="ByLayer";rawName(data,0u,"MissingDash");}
        if(kind==2u)style.elements[0].linetype.clear();if(kind==3u)style.elements[0].linetype=std::string("\xC3(",2u);
        if(kind==4u)style.elements[0].linetypeIndex=0;if(kind==5u)style.elements[0].linetypeHandle=0x103u;
        if(kind==6u)style.elements[0].offset=.75;if(kind==7u)style.elements[0].color24=0x123456;
        if(kind==8u)style.elements.push_back(style.elements.front());
        const auto edited=style;const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller(data,edited,raw,lines))return fail(__LINE__);++invalid;
        data.mLineStyles=typed;data.rawNamedResourceObjects=raws;data.mLineStyles.front().elements[0].linetype="EditDash";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(output,binary,{{"EditDash","Continuous"}}))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned kind:{0u,1u,2u,3u,5u}) {
        auto fields=recipe(binary);std::size_t first=fields.size(),end=fields.size();
        for(std::size_t i=0u;i<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("LTYPE"))&&i+1u<fields.size()&&fields[i+1u]==std::make_pair(5,std::string("103"))) {
            first=i;end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;break;
        }
        if(first==fields.size())return fail(__LINE__);
        if(kind==0u)fields.erase(fields.begin()+first,fields.begin()+end);
        if(kind==1u){Tags duplicate(fields.begin()+first,fields.begin()+end);for(auto& field:duplicate)if(field.first==5)field.second="104";fields.insert(fields.begin()+end,duplicate.begin(),duplicate.end());}
        if(kind==2u||kind==3u)for(auto i=first;i<end;++i)if(fields[i].first==(kind==2u?70:40))fields[i].second=kind==2u?"16":"99";
        if(kind==5u)fields.insert(fields.begin()+first+2u,{{102,"{LTYPE_META"},{1,"opaque"},{102,"}"}});
        dx_iface adapter;dx_data data;if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!mlineStyleAuthorityControls::proof(output,binary,"EFFECTIVE_STYLE"))return fail(__LINE__);++readbacks;
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller(data,style,raw,lines))return fail(__LINE__);++unqualified;
        data.mLineStyles.front().elements[0].linetype="ByLayer";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!mlineStyleAuthorityControls::proof(output,binary,"EFFECTIVE_STYLE"))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;const auto fields=mlineLtypeProviderControls::withProvider(mlineStyleAuthorityControls::legacyConsumerRecipe(binary),false);
        if(!write(input,fields,binary,"AC1015")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
            ||!mlineStyleAuthorityControls::proof(output,binary,"OLD_BODY_NAME",false,false,"AC1015","OLD_BODY_NAME"))return fail(__LINE__);++readbacks;
        data.mLineStyles.front().elements[0].linetype="EditDash";sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++legacy;
        data.mLineStyles.front().elements[0].linetype="ByLayer";
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
            ||!mlineStyleAuthorityControls::proof(output,binary,"OLD_BODY_NAME",false,false,"AC1015","OLD_BODY_NAME"))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<3u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;const auto lines=data.lineTypes;
        adapter.change=[&]{if(kind==0u)data.mLineStyles.front().elements[0].linetype="ByLayer";if(kind==1u)rawName(data,0u,"Continuous");
            if(kind==2u)mlineLtypeProviderControls::provider(data).desc="late provider description";};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++late;
        adapter.active=false;data.mLineStyles=typed;data.rawNamedResourceObjects=raws;data.lineTypes=lines;
        const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(output,binary,{{"EditDash","Continuous"}})
            ||!caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned mode=0u;mode<4u;++mode) {
        mlineLtypeProviderControls::Corrupt adapter;adapter.mode=mode;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller(data,style,raw,lines))return fail(__LINE__);++copied;
        adapter.active=false;if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!complete(output,binary,{{"EditDash","Continuous"}})||!caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        auto fields=recipe(binary);bool style=false,element=false;
        for(auto it=fields.begin();it!=fields.end();) {
            if(it->first==0){style=it->second=="MLINESTYLE";element=false;}
            if(style&&it->first==49)element=true;
            if(style&&!element&&(it->first==3||it->first==62))it=fields.erase(it);else ++it;
        }
        const auto where=std::find(fields.begin(),fields.end(),std::make_pair(49,std::string("0.5")));
        if(where==fields.end())return fail(__LINE__);fields.insert(where+1,{{102,"{LTYPE_EDIT_META"},{6,"opaque-reference"},{102,"}"}});
        dx_iface adapter;dx_data data;if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].linetype="EditDash";rawName(data,1u,"EditDash");
        data.mLineStyles.front().description=mlineStyleBodyTransactionControls::initialDescription;data.mLineStyles.front().fillColor=6;
        const auto saved=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(output,binary,{{"EditDash","EditDash"}},6)
            ||!caller(data,saved,raw,lines))return fail(__LINE__);unsigned opaque=0u;
        const auto actual=materialBodyControls::physicalTags(output,binary);
        for(std::size_t i=0u;i+2u<actual.size();++i)if(actual[i]==std::make_pair(102,std::string("{LTYPE_EDIT_META"))) {
            if(actual[i+1u]!=std::make_pair(6,std::string("opaque-reference"))||actual[i+2u]!=std::make_pair(102,std::string("}")))return fail(__LINE__);++opaque;
        }
        if(opaque!=1u)return fail(__LINE__);++readbacks;++scopes;++insertions;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto saved=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"ltype-edit-proof-bin.dxf":"ltype-edit-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(output,binary,{{"EditDash","Continuous"}})
            ||!caller(data,saved,raw,lines))return fail(__LINE__);corruptions+=replay.corruptions;++readbacks;
        for(long offset:{0L,16L,64L}) {
            sentinel(output);const auto before=materialFailedAllocations;const bool prepared=A::prepareMLineStyles(adapter,offset,binary),injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller(data,saved,raw,lines))return fail(__LINE__);
            if(injected)++faults;else ++unreached;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(output,binary,{{"EditDash","Continuous"}})
                ||!caller(data,saved,raw,lines))return fail(__LINE__);++readbacks;++retries;
        }
    }
    std::cout<<"MLINE LTYPE edit profiles="<<profiles<<"; readbacks="<<readbacks<<"; conflicts="<<conflicts<<"; invalid="<<invalid
        <<"; unqualified="<<unqualified<<"; legacy="<<legacy<<"; late="<<late<<"; copied="<<copied<<"; retries="<<retries
        <<"; corruptions="<<corruptions<<"; scopes="<<scopes<<"; insertions="<<insertions<<"; faults="<<faults<<"; unreached="<<unreached<<'\n';
    return profiles==4u&&conflicts==8u&&invalid==18u&&unqualified==10u&&legacy==2u&&late==24u&&copied==8u
        &&corruptions==6u&&scopes==2u&&insertions==2u&&faults>0u&&faults+unreached==6u;
}
}

namespace mlineLtypeTextStyleControls {
using namespace materialConsumerControls;
using Row=mlineStyleAuthorityControls::Row;
using namespace mlineStyleAuthorityControls;
constexpr const char* ltypeName="EditDash";
constexpr const char* textStyleName="ComplexText";
constexpr const char* sourceStyleHandle="1F3";
constexpr const char* textValue="DXF";

Tags recipe(bool binary) {
    auto fields=mlineLtypeProviderControls::recipe(binary);
    bool tables=false;std::size_t tablesEnd=fields.size();
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&fields[i+1u]==std::make_pair(2,std::string("TABLES")))tables=true;
        else if(tables&&fields[i]==std::make_pair(0,std::string("ENDSEC"))) {tablesEnd=i;break;}
    }
    if(tablesEnd==fields.size())throw std::runtime_error("complex LTYPE TABLES boundary missing");
    const Tags styleTable{{0,"TABLE"},{2,"STYLE"},{5,"1F2"},{330,"0"},{100,"AcDbSymbolTable"},{70,"1"},
        {0,"STYLE"},{5,sourceStyleHandle},{330,"1F2"},{100,"AcDbSymbolTableRecord"},
        {100,"AcDbTextStyleTableRecord"},{2,textStyleName},{70,"0"},{40,"0"},{41,"1"},
        {50,"0"},{71,"0"},{42,"1"},{3,"txt.shx"},{4,""},{0,"ENDTAB"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd),styleTable.begin(),styleTable.end());

    std::size_t begin=fields.size(),end=fields.size();
    for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("LTYPE"))
        &&fields[i+1u]==std::make_pair(5,std::string("103"))) {
        begin=i;end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;break;
    }
    if(begin==fields.size())throw std::runtime_error("complex LTYPE provider missing");
    const Tags complex{{0,"LTYPE"},{5,"103"},{330,"100"},{100,"AcDbSymbolTableRecord"},
        {100,"AcDbLinetypeTableRecord"},{2,ltypeName},{70,"0"},{3,"text-bearing source profile"},
        {72,"65"},{73,"1"},{40,"1.5"},{49,"1.5"},{74,"2"},{75,"0"},
        {340,sourceStyleHandle},{46,"0.75"},{50,"0.25"},{44,"0.125"},{45,"-0.25"},{9,textValue}};
    fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(begin),fields.begin()+static_cast<std::ptrdiff_t>(end));
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(begin),complex.begin(),complex.end());
    return fields;
}

std::vector<std::string> values(const Row& row,int code) {
    std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);
    return result;
}
bool numeric(const Row& row,int code,double expected) {
    try {const auto actual=values(row,code);return actual.size()==1u&&std::stod(actual.front())==expected;}
    catch(...) {return false;}
}
bool sourceProof(const std::filesystem::path& path,bool binary,const std::string& styleHandle) {
    const auto rows=records(path,binary);const Row* style=nullptr;const Row* ltype=nullptr;
    for(const auto& row:rows) {
        if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{textStyleName}) {if(style)return false;style=&row;}
        if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{ltypeName}) {if(ltype)return false;ltype=&row;}
    }
    const auto fail=[&](const char* field){std::cerr<<"complex LTYPE source mismatch at "<<field<<" binary="<<binary<<'\n';return false;};
    if(!style||!ltype)return fail("record");
    if(style->id!=styleHandle)return fail("STYLE handle");
    if(style->section!="TABLES"||ltype->section!="TABLES")return fail("section");
    const auto check=[&](int code,const std::string& expected,const char* name){
        if(values(*ltype,code)!=std::vector<std::string>{expected})return fail(name);return true;};
    return values(*style,2)==std::vector<std::string>{textStyleName}
        &&numeric(*style,70,0)&&numeric(*style,40,0)&&numeric(*style,41,1)
        &&numeric(*style,50,0)&&numeric(*style,71,0)&&numeric(*style,42,1)
        &&values(*style,3)==std::vector<std::string>{"txt.shx"}
        &&values(*style,4)==std::vector<std::string>{""}
        &&check(2,ltypeName,"name")&&check(3,"text-bearing source profile","description")
        &&numeric(*ltype,70,0)&&numeric(*ltype,72,65)&&numeric(*ltype,73,1)
        &&numeric(*ltype,40,1.5)&&numeric(*ltype,49,1.5)&&numeric(*ltype,74,2)
        &&numeric(*ltype,75,0)&&check(340,styleHandle,"STYLE pointer")
        &&numeric(*ltype,46,.75)&&numeric(*ltype,50,.25)&&numeric(*ltype,44,.125)
        &&numeric(*ltype,45,-.25)&&check(9,textValue,"text");
}
bool model(dx_data& data,std::uint32_t styleHandle) {
    const DRW_LType* ltype=nullptr;for(const auto& value:data.lineTypes)if(value.name==ltypeName) {if(ltype)return false;ltype=&value;}
    const DRW_Textstyle* style=nullptr;for(const auto& value:data.textStyles)if(value.name==textStyleName) {if(style)return false;style=&value;}
    if(!ltype||!style||style->handle!=styleHandle||ltype->size!=1||ltype->length!=1.5
        ||ltype->path!=std::vector<double>{1.5}||ltype->segments.size()!=1u)return false;
    const auto& segment=ltype->segments.front();
    const auto lines=mlineStyleAuthorityControls::consumers(data);
    return segment.length==1.5&&segment.shapeFlags==2&&segment.complexShapeCode==0
        &&segment.styleHandle.ref==styleHandle&&segment.styleHandle.ref64==styleHandle
        &&segment.scale==.75&&std::abs(segment.rotation-.25/ARAD)<1e-12
        &&segment.xOffset==.125&&segment.yOffset==-.25&&segment.text==textValue
        &&data.mLineStyles.size()==1u&&data.mLineStyles.front().elements.size()==2u
        &&data.mLineStyles.front().elements.front().linetype==ltypeName&&lines.size()==2u;
}
bool outputProof(const std::filesystem::path& path,bool binary) {
    const auto rows=records(path,binary);const Row* style=nullptr;const Row* ltype=nullptr;
    for(const auto& row:rows) {
        if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{textStyleName}) {if(style)return false;style=&row;}
        if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{ltypeName}) {if(ltype)return false;ltype=&row;}
    }
    if(!style||!ltype||style->id.empty()
        ||values(*style,2)!=std::vector<std::string>{textStyleName}
        ||values(*style,3)!=std::vector<std::string>{"txt.shx"}
        ||values(*style,4)!=std::vector<std::string>{""}
        ||!numeric(*style,70,0)||!numeric(*style,40,0)||!numeric(*style,41,1)
        ||!numeric(*style,50,0)||!numeric(*style,71,0)||!numeric(*style,42,1)
        ||values(*ltype,2)!=std::vector<std::string>{ltypeName}
        ||values(*ltype,3)!=std::vector<std::string>{"text-bearing source profile"}
        ||!numeric(*ltype,70,0)||!numeric(*ltype,72,65)||!numeric(*ltype,73,1)
        ||!numeric(*ltype,40,1.5)||!numeric(*ltype,49,1.5)||values(*ltype,340)!=std::vector<std::string>{style->id}
        ||!numeric(*ltype,46,.75)||!numeric(*ltype,50,.25)||!numeric(*ltype,44,.125)
        ||!numeric(*ltype,45,-.25)||!numeric(*ltype,74,2)||!numeric(*ltype,75,0)
        ||values(*ltype,9)!=std::vector<std::string>{textValue})return false;
    std::uint32_t emittedStyleHandle=0;
    const auto parsed=std::from_chars(style->id.data(),style->id.data()+style->id.size(),emittedStyleHandle,16);
    if(parsed.ec!=std::errc{}||parsed.ptr!=style->id.data()+style->id.size()||emittedStyleHandle==0u)return false;
    dx_iface reader;dx_data actual;
    return reader.fileImport(path.string(),&actual,false)&&model(actual,emittedStyleHandle)
        &&mlineStyleAuthorityControls::proof(path,binary,"EFFECTIVE_STYLE",false,false,"AC1027",
            "OLD_ENTITY_NAME",ltypeName,"Continuous");
}
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-ltype-text-style-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u;
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        const auto fields=recipe(sourceBinary);dx_iface adapter;dx_data data;
        if(!write(input,fields,sourceBinary,"AC1027")||!sourceProof(input,sourceBinary,sourceStyleHandle)) {
            std::cerr<<"complex text LTYPE source profile failed\n";return false;
        }
        if(!adapter.fileImport(input.string(),&data,false)) {std::cerr<<"complex text LTYPE import failed\n";return false;}
        if(!model(data,0x1F3u)) {std::cerr<<"complex text LTYPE source model mismatch\n";return false;}
        if(!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")) {
            std::cerr<<"complex text LTYPE source MLINE authority mismatch\n";return false;
        }
        const auto original=mlineLtypeProviderControls::provider(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)) {
            std::cerr<<"complex text LTYPE export failed\n";return false;
        }
        if(!outputProof(output,outputBinary)) {std::cerr<<"complex text LTYPE output proof failed\n";return false;}
        if(!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")) {
            std::cerr<<"complex text LTYPE caller changed\n";return false;
        }
        ++profiles;++readbacks;
        const auto savedStyles=data.textStyles;
        const auto style=std::find_if(data.textStyles.begin(),data.textStyles.end(),[](const auto& value){return value.name==textStyleName;});
        if(style==data.textStyles.end())return false;data.textStyles.erase(style);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        ++refusals;data.textStyles=savedStyles;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary)||!model(data,0x1F3u)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        ++readbacks;++retries;
    }
    std::error_code error;std::filesystem::remove_all(dir,error);
    std::cout<<"MLINE complex text LTYPE/STYLE profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; provider refusals="<<refusals<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==4u&&retries==4u;
}
}

namespace mlineLtypeShapeStyleControls {
using namespace materialConsumerControls;
using Row=mlineStyleAuthorityControls::Row;
using mlineLtypeTextStyleControls::numeric;
constexpr const char* ltypeName="EditDash";
constexpr const char* styleName="ComplexShape";
constexpr const char* shapeFile="ltypeshp.shx";
constexpr const char* sourceHandle="1F3";
using namespace mlineStyleAuthorityControls;

Tags recipe(bool binary,int shapeFlags) {
    auto fields=mlineLtypeTextStyleControls::recipe(binary);
    bool style=false,ltype=false;std::size_t removedText=0u;
    for(auto it=fields.begin();it!=fields.end();) {
        if(it->first==0){style=it->second=="STYLE";ltype=it->second=="LTYPE";}
        else if(it->first==5) {
            if(style)style=it->second==sourceHandle;
            if(ltype)ltype=it->second=="103";
        }
        if(style&&it->first==2)it->second=styleName;
        if(style&&it->first==70)it->second="1";
        if(style&&it->first==3)it->second=shapeFile;
        if(ltype&&it->first==74)it->second=std::to_string(shapeFlags);
        if(ltype&&it->first==75)it->second="7";
        if(ltype&&it->first==9){it=fields.erase(it);++removedText;continue;}
        ++it;
    }
    if(removedText!=1u)throw std::runtime_error("complex shape LTYPE source text missing");
    return fields;
}
std::vector<std::string> values(const Row& row,int code) {
    std::vector<std::string> out;for(const auto& field:row.fields)if(field.first==code)out.push_back(field.second);return out;
}
bool proof(const std::filesystem::path& path,bool binary,bool output,int shapeFlags) {
    const auto rows=records(path,binary);const Row* style=nullptr;const Row* ltype=nullptr;
    for(const auto& row:rows) {
        if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{styleName}){if(style)return false;style=&row;}
        if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{ltypeName}){if(ltype)return false;ltype=&row;}
    }
    if(!style||!ltype||style->section!="TABLES"||ltype->section!="TABLES"
        ||(output?style->id.empty():style->id!=sourceHandle)
        ||!numeric(*style,70,1)||values(*style,3)!=std::vector<std::string>{shapeFile}
        ||values(*ltype,3)!=std::vector<std::string>{"text-bearing source profile"}
        ||!numeric(*ltype,72,65)||!numeric(*ltype,73,1)||!numeric(*ltype,40,1.5)
        ||!numeric(*ltype,49,1.5)||!numeric(*ltype,74,shapeFlags)||!numeric(*ltype,75,7)
        ||values(*ltype,340)!=std::vector<std::string>{output?style->id:sourceHandle}
        ||!numeric(*ltype,46,.75)||!numeric(*ltype,50,.25)||!numeric(*ltype,44,.125)
        ||!numeric(*ltype,45,-.25)||!values(*ltype,9).empty())return false;
    return true;
}
bool model(dx_data& data,std::uint32_t styleHandle,int shapeFlags) {
    const DRW_LType* ltype=nullptr;for(const auto& value:data.lineTypes)if(value.name==ltypeName){if(ltype)return false;ltype=&value;}
    const DRW_Textstyle* style=nullptr;for(const auto& value:data.textStyles)if(value.name==styleName){if(style)return false;style=&value;}
    if(!ltype||!style||style->handle!=styleHandle||style->flags!=1||style->font!=shapeFile
        ||ltype->size!=1||ltype->length!=1.5||ltype->path!=std::vector<double>{1.5}||ltype->segments.size()!=1u)return false;
    const auto& segment=ltype->segments.front();
    return segment.length==1.5&&segment.shapeFlags==shapeFlags&&segment.complexShapeCode==7
        &&segment.styleHandle.ref==styleHandle&&segment.styleHandle.ref64==styleHandle
        &&segment.scale==.75&&std::abs(segment.rotation-.25/ARAD)<1e-12
        &&segment.xOffset==.125&&segment.yOffset==-.25&&segment.text.empty()
        &&data.mLineStyles.size()==1u&&data.mLineStyles.front().elements.size()==2u
        &&data.mLineStyles.front().elements.front().linetype==ltypeName
        &&mlineStyleAuthorityControls::consumers(data).size()==2u;
}
bool outputProof(const std::filesystem::path& path,bool binary,int shapeFlags) {
    if(!proof(path,binary,true,shapeFlags))return false;
    const auto rows=records(path,binary);const Row* style=nullptr;
    for(const auto& row:rows)if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{styleName})style=&row;
    if(!style)return false;std::uint32_t handle=0;const auto parsed=std::from_chars(style->id.data(),style->id.data()+style->id.size(),handle,16);
    if(parsed.ec!=std::errc{}||parsed.ptr!=style->id.data()+style->id.size()||!handle)return false;
    dx_iface reader;dx_data actual;
    return reader.fileImport(path.string(),&actual,false)&&model(actual,handle,shapeFlags)
        &&mlineStyleAuthorityControls::proof(path,binary,"EFFECTIVE_STYLE",false,false,"AC1027","OLD_ENTITY_NAME",ltypeName,"Continuous");
}
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-ltype-shape-style-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0,readbacks=0,refusals=0,retries=0;
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true})for(int shapeFlags:{4,5}) {
        dx_iface adapter;dx_data data;const auto fields=recipe(sourceBinary,shapeFlags);
        if(!write(input,fields,sourceBinary,"AC1027")||!proof(input,sourceBinary,false,shapeFlags)
            ||!adapter.fileImport(input.string(),&data,false)||!model(data,0x1F3u,shapeFlags)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        const auto original=mlineLtypeProviderControls::provider(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary,shapeFlags)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        ++profiles;++readbacks;const auto saved=data.textStyles;
        const auto provider=std::find_if(data.textStyles.begin(),data.textStyles.end(),[](const auto& row){return row.name==styleName;});
        if(provider==data.textStyles.end())return false;data.textStyles.erase(provider);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        ++refusals;data.textStyles=saved;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary,shapeFlags)||!model(data,0x1F3u,shapeFlags)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        ++readbacks;++retries;
    }
    std::error_code error;std::filesystem::remove_all(dir,error);
    std::cout<<"MLINE complex shape LTYPE/STYLE profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; provider refusals="<<refusals<<"; retries="<<retries<<'\n';
    return profiles==8&&readbacks==16&&refusals==8&&retries==8;
}
}

namespace mlineLtypeMixedSegmentControls {
using namespace materialConsumerControls;
using Row=mlineStyleAuthorityControls::Row;
using namespace mlineStyleAuthorityControls;
constexpr const char* ltypeName="EditDash";
constexpr const char* styleName="ComplexText";
constexpr const char* sourceStyleHandle="1F3";
constexpr const char* textValue="DXF";
using mlineLtypeTextStyleControls::numeric;

Tags recipe(bool binary,unsigned profile=0u) {
    if(profile>2u)throw std::runtime_error("unsupported mixed LTYPE test profile");
    auto fields=mlineLtypeTextStyleControls::recipe(binary);
    std::size_t begin=fields.size(),dashBegin=fields.size(),end=fields.size();
    for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("LTYPE"))
        &&fields[i+1u]==std::make_pair(5,std::string("103"))) {
        begin=i;end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;break;
    }
    if(begin==fields.size())throw std::runtime_error("mixed LTYPE provider missing");
    for(std::size_t i=begin+1u;i<end;++i) {
        if(fields[i].first==73)fields[i].second=profile==2u?"3":"2";
        if(fields[i].first==40)fields[i].second=profile==2u?"2.25":"2";
        if(fields[i].first==49){dashBegin=i;break;}
    }
    if(dashBegin==fields.size())throw std::runtime_error("mixed LTYPE first segment missing");
    const Tags simple{{49,"1.5"},{74,"0"}};
    const Tags text{{49,"0.5"},{74,"2"},{75,"0"},{340,sourceStyleHandle},
        {46,"0.75"},{50,"0.25"},{44,"0.125"},{45,"-0.25"},{9,textValue}};
    const Tags simpleTail{{49,"0.25"},{74,"0"}};
    Tags segments;
    if(profile==1u) {
        segments=text;
        segments.insert(segments.end(),simple.begin(),simple.end());
    } else {
        segments=simple;
        segments.insert(segments.end(),text.begin(),text.end());
        if(profile==2u)segments.insert(segments.end(),simpleTail.begin(),simpleTail.end());
    }
    fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(dashBegin),fields.begin()+static_cast<std::ptrdiff_t>(end));
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(dashBegin),segments.begin(),segments.end());
    return fields;
}
std::vector<std::string> values(const Row& row,int code) {
    std::vector<std::string> out;for(const auto& field:row.fields)if(field.first==code)out.push_back(field.second);return out;
}
bool integerSequence(const Row& row,int code,const std::vector<int>& expected) {
    const auto actual=values(row,code);if(actual.size()!=expected.size())return false;
    try {for(std::size_t i=0u;i<actual.size();++i)if(std::stoi(actual[i])!=expected[i])return false;}
    catch(...) {return false;}
    return true;
}
bool numberSequence(const Row& row,int code,const std::vector<double>& expected) {
    const auto actual=values(row,code);if(actual.size()!=expected.size())return false;
    try {for(std::size_t i=0u;i<actual.size();++i)if(std::abs(std::stod(actual[i])-expected[i])>1e-12)return false;}
    catch(...) {return false;}
    return true;
}
bool proof(const std::filesystem::path& path,bool binary,bool output,unsigned profile=0u) {
    const auto rows=records(path,binary);const Row* style=nullptr;const Row* ltype=nullptr;
    for(const auto& row:rows) {
        if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{styleName}){if(style)return false;style=&row;}
        if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{ltypeName}){if(ltype)return false;ltype=&row;}
    }
    const auto fail=[&](const char* field){std::cerr<<"mixed segment physical mismatch at "<<field<<" binary="<<binary<<" output="<<output<<'\n';return false;};
    if(!style||!ltype)return fail("record");
    if(style->section!="TABLES"||ltype->section!="TABLES")return fail("section");
    if(output?style->id.empty():style->id!=sourceStyleHandle)return fail("STYLE handle");
    if(values(*style,3)!=std::vector<std::string>{"txt.shx"})return fail("STYLE file");
    if(!numeric(*ltype,72,65))return fail("LTYPE 72");
    const std::vector<double> expectedLengths=profile==1u?std::vector<double>{.5,1.5}
        :profile==2u?std::vector<double>{1.5,.5,.25}:std::vector<double>{1.5,.5};
    const std::vector<int> expectedFlags=profile==1u?std::vector<int>{2,0}
        :profile==2u?std::vector<int>{0,2,0}:std::vector<int>{0,2};
    if(!numeric(*ltype,73,static_cast<int>(expectedLengths.size())))return fail("LTYPE 73");
    if(!numeric(*ltype,40,profile==2u?2.25:2.0))return fail("LTYPE 40");
    if(!numberSequence(*ltype,49,expectedLengths))return fail("LTYPE 49 order");
    if(!integerSequence(*ltype,74,expectedFlags))return fail("LTYPE 74 order");
    if(!numeric(*ltype,75,0))return fail("LTYPE 75");
    if(values(*ltype,340)!=std::vector<std::string>{output?style->id:sourceStyleHandle})return fail("LTYPE 340");
    if(!numeric(*ltype,46,.75))return fail("LTYPE 46");
    if(!numeric(*ltype,50,.25))return fail("LTYPE 50");
    if(!numeric(*ltype,44,.125))return fail("LTYPE 44");
    if(!numeric(*ltype,45,-.25))return fail("LTYPE 45");
    if(values(*ltype,9)!=std::vector<std::string>{textValue})return fail("LTYPE 9");
    return true;
}
bool model(dx_data& data,std::uint32_t styleHandle,unsigned profile=0u) {
    const DRW_LType* ltype=nullptr;for(const auto& value:data.lineTypes)if(value.name==ltypeName){if(ltype)return false;ltype=&value;}
    const DRW_Textstyle* style=nullptr;for(const auto& value:data.textStyles)if(value.name==styleName){if(style)return false;style=&value;}
    const std::vector<double> expectedPath=profile==1u?std::vector<double>{.5,1.5}
        :profile==2u?std::vector<double>{1.5,.5,.25}:std::vector<double>{1.5,.5};
    if(!ltype||!style||style->handle!=styleHandle||ltype->size!=expectedPath.size()
        ||ltype->length!=(profile==2u?2.25:2.0)||ltype->path!=expectedPath
        ||ltype->segments.size()!=expectedPath.size())return false;
    const auto isSimple=[](const DRW_LTypeSegment& value) {
        return (value.length==1.5||value.length==.25)&&value.shapeFlags==0&&value.complexShapeCode==0
            &&value.styleHandle.ref==0&&value.styleHandle.ref64==0&&value.text.empty();
    };
    const auto isText=[styleHandle](const DRW_LTypeSegment& value) {
        return value.length==.5&&value.shapeFlags==2&&value.complexShapeCode==0
            &&value.styleHandle.ref==styleHandle&&value.styleHandle.ref64==styleHandle
            &&value.scale==.75&&std::abs(value.rotation-.25/ARAD)<1e-12
            &&value.xOffset==.125&&value.yOffset==-.25&&value.text==textValue;
    };
    const bool ordered=profile==1u
        ?isText(ltype->segments[0])&&isSimple(ltype->segments[1])
        :profile==2u?isSimple(ltype->segments[0])&&isText(ltype->segments[1])
            &&isSimple(ltype->segments[2])
        :isSimple(ltype->segments[0])&&isText(ltype->segments[1]);
    return ordered
        &&data.mLineStyles.size()==1u&&data.mLineStyles.front().elements.size()==2u
        &&data.mLineStyles.front().elements.front().linetype==ltypeName
        &&mlineStyleAuthorityControls::consumers(data).size()==2u;
}
bool outputProof(const std::filesystem::path& path,bool binary,unsigned profile=0u) {
    if(!proof(path,binary,true,profile))return false;
    const auto rows=records(path,binary);const Row* style=nullptr;
    for(const auto& row:rows)if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{styleName})style=&row;
    if(!style)return false;std::uint32_t handle=0;const auto parsed=std::from_chars(style->id.data(),style->id.data()+style->id.size(),handle,16);
    if(parsed.ec!=std::errc{}||parsed.ptr!=style->id.data()+style->id.size()||!handle)return false;
    dx_iface reader;dx_data actual;
    return reader.fileImport(path.string(),&actual,false)&&model(actual,handle,profile)
        &&mlineStyleAuthorityControls::proof(path,binary,"EFFECTIVE_STYLE",false,false,"AC1027","OLD_ENTITY_NAME",ltypeName,"Continuous");
}
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-ltype-mixed-segments-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0,readbacks=0,refusals=0,retries=0;
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true})for(unsigned profile:{0u,1u,2u}) {
        dx_iface adapter;dx_data data;const auto fields=recipe(sourceBinary,profile);
        if(!write(input,fields,sourceBinary,"AC1027")){std::cerr<<"mixed segment source write failed\n";return false;}
        if(!proof(input,sourceBinary,false,profile)){std::cerr<<"mixed segment source proof failed binary="<<sourceBinary<<" profile="<<profile<<'\n';return false;}
        if(!adapter.fileImport(input.string(),&data,false)){std::cerr<<"mixed segment import failed\n";return false;}
        if(!model(data,0x1F3u,profile)) {
            std::cerr<<"mixed segment model failed profile="<<profile<<'\n';return false;
        }
        if(!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")){std::cerr<<"mixed segment caller proof failed\n";return false;}
        const auto original=mlineLtypeProviderControls::provider(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)){std::cerr<<"mixed segment export failed\n";return false;}
        if(!outputProof(output,outputBinary,profile)){std::cerr<<"mixed segment output proof failed binary="<<outputBinary<<" profile="<<profile<<'\n';return false;}
        if(!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)){std::cerr<<"mixed segment provider mutation\n";return false;}
        if(!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")){std::cerr<<"mixed segment caller mutated\n";return false;}
        ++profiles;++readbacks;const auto saved=data.textStyles;
        const auto provider=std::find_if(data.textStyles.begin(),data.textStyles.end(),[](const auto& row){return row.name==styleName;});
        if(provider==data.textStyles.end())return false;data.textStyles.erase(provider);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")){std::cerr<<"mixed segment missing-provider refusal failed\n";return false;}
        ++refusals;data.textStyles=saved;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary,profile)||!model(data,0x1F3u,profile)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")){std::cerr<<"mixed segment retry failed\n";return false;}
        ++readbacks;++retries;
    }
    std::error_code error;std::filesystem::remove_all(dir,error);
    std::cout<<"MLINE mixed simple/text LTYPE profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; provider refusals="<<refusals<<"; retries="<<retries<<'\n';
    return profiles==12&&readbacks==24&&refusals==12&&retries==12;
}
}


namespace mlineLtypeMixedShapeTextControls {
using namespace materialConsumerControls;
using namespace mlineStyleAuthorityControls;
using Row=mlineStyleAuthorityControls::Row;
constexpr const char* ltypeName="EditDash";
constexpr const char* textStyleName="ComplexText";
constexpr const char* shapeStyleName="ComplexShape";
constexpr const char* textHandle="1F3";
constexpr const char* shapeHandle="1F4";
constexpr const char* textValue="DXF";
constexpr const char* textFile="txt.shx";
constexpr const char* shapeFile="ltypeshp.shx";

Tags recipe(bool binary,bool shapeFirst) {
    auto fields=mlineLtypeTextStyleControls::recipe(binary);
    std::size_t styleTable=fields.size(),textStyle=fields.size(),ltype=fields.size();
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("TABLE"))
            &&fields[i+1u]==std::make_pair(2,std::string("STYLE")))styleTable=i;
        if(fields[i]==std::make_pair(0,std::string("STYLE"))) {
            std::size_t end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;
            if(std::find(fields.begin()+static_cast<std::ptrdiff_t>(i),
                    fields.begin()+static_cast<std::ptrdiff_t>(end),
                    std::make_pair(2,std::string(textStyleName)))
                !=fields.begin()+static_cast<std::ptrdiff_t>(end))textStyle=i;
        }
        if(fields[i]==std::make_pair(0,std::string("LTYPE"))
            &&fields[i+1u]==std::make_pair(5,std::string("103")))ltype=i;
    }
    if(styleTable==fields.size()||textStyle==fields.size()||ltype==fields.size())
        throw std::runtime_error("mixed shape/text source provider missing");
    std::size_t countField=fields.size();
    for(std::size_t i=styleTable+2u;i<fields.size()&&fields[i].first!=0;++i)
        if(fields[i].first==70){countField=i;break;}
    if(countField==fields.size())throw std::runtime_error("STYLE table count missing");
    fields[countField].second=std::to_string(std::stoi(fields[countField].second)+1);
    std::size_t styleEnd=textStyle+1u;while(styleEnd<fields.size()&&fields[styleEnd].first!=0)++styleEnd;
    Tags shapeRow(fields.begin()+static_cast<std::ptrdiff_t>(textStyle),
        fields.begin()+static_cast<std::ptrdiff_t>(styleEnd));
    for(auto& field:shapeRow) {
        if(field.first==5)field.second=shapeHandle;
        else if(field.first==2)field.second=shapeStyleName;
        else if(field.first==70)field.second="1";
        else if(field.first==3)field.second=shapeFile;
    }
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(styleEnd),shapeRow.begin(),shapeRow.end());
    if(styleEnd<=ltype)ltype+=shapeRow.size();
    std::size_t end=ltype+1u;while(end<fields.size()&&fields[end].first!=0)++end;
    std::size_t first=fields.size();
    for(std::size_t i=ltype+1u;i<end;++i) {
        if(fields[i].first==73)fields[i].second="2";
        else if(fields[i].first==40)fields[i].second="2";
        else if(fields[i].first==49){first=i;break;}
    }
    if(first==fields.size())throw std::runtime_error("mixed LTYPE pattern missing");
    const Tags shape{{49,"1.5"},{74,"4"},{75,"7"},{340,shapeHandle},
        {46,"0.75"},{50,"0.25"},{44,"0.125"},{45,"-0.25"}};
    const Tags text{{49,"0.5"},{74,"2"},{75,"0"},{340,textHandle},
        {46,"0.75"},{50,"0.25"},{44,"0.125"},{45,"-0.25"},{9,textValue}};
    Tags pattern=shapeFirst?shape:text;
    const Tags& tail=shapeFirst?text:shape;
    pattern.insert(pattern.end(),tail.begin(),tail.end());
    fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(first),fields.begin()+static_cast<std::ptrdiff_t>(end));
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(first),pattern.begin(),pattern.end());
    return fields;
}
std::vector<std::string> values(const Row& row,int code) {
    std::vector<std::string> out;for(const auto& field:row.fields)if(field.first==code)out.push_back(field.second);return out;
}
bool proof(const std::filesystem::path& path,bool binary,bool output,bool shapeFirst) {
    const auto rows=records(path,binary);const Row* text=nullptr;const Row* shape=nullptr;const Row* ltype=nullptr;
    for(const auto& row:rows) {
        if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{textStyleName}){if(text)return false;text=&row;}
        if(row.type=="STYLE"&&values(row,2)==std::vector<std::string>{shapeStyleName}){if(shape)return false;shape=&row;}
        if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{ltypeName}){if(ltype)return false;ltype=&row;}
    }
    if(!text||!shape||!ltype||text->section!="TABLES"||shape->section!="TABLES"||ltype->section!="TABLES"
        ||text->id==shape->id||(output?text->id.empty()||shape->id.empty():text->id!=textHandle||shape->id!=shapeHandle)
        ||!mlineLtypeTextStyleControls::numeric(*text,70,0)||values(*text,3)!=std::vector<std::string>{textFile}
        ||!mlineLtypeTextStyleControls::numeric(*shape,70,1)||values(*shape,3)!=std::vector<std::string>{shapeFile}
        ||values(*ltype,3)!=std::vector<std::string>{"text-bearing source profile"}
        ||!mlineLtypeTextStyleControls::numeric(*ltype,72,65)||!mlineLtypeTextStyleControls::numeric(*ltype,73,2)
        ||!mlineLtypeTextStyleControls::numeric(*ltype,40,2)
        ||values(*ltype,340)!=(shapeFirst?std::vector<std::string>{shape->id,text->id}
            :std::vector<std::string>{text->id,shape->id})
        ||!mlineLtypeMixedSegmentControls::numberSequence(*ltype,49,shapeFirst?std::vector<double>{1.5,.5}
            :std::vector<double>{.5,1.5})
        ||!mlineLtypeMixedSegmentControls::integerSequence(*ltype,74,shapeFirst?std::vector<int>{4,2}
            :std::vector<int>{2,4})
        ||!mlineLtypeMixedSegmentControls::integerSequence(*ltype,75,shapeFirst?std::vector<int>{7,0}
            :std::vector<int>{0,7})
        ||!mlineLtypeMixedSegmentControls::numberSequence(*ltype,46,{.75,.75})
        ||!mlineLtypeMixedSegmentControls::numberSequence(*ltype,50,{.25,.25})
        ||!mlineLtypeMixedSegmentControls::numberSequence(*ltype,44,{.125,.125})
        ||!mlineLtypeMixedSegmentControls::numberSequence(*ltype,45,{-.25,-.25})
        ||values(*ltype,9)!=std::vector<std::string>{textValue})return false;
    return true;
}
bool model(dx_data& data,std::uint32_t textId,std::uint32_t shapeId,bool shapeFirst) {
    const DRW_LType* ltype=nullptr;for(const auto& item:data.lineTypes)if(item.name==ltypeName){if(ltype)return false;ltype=&item;}
    const DRW_Textstyle* text=nullptr;const DRW_Textstyle* shape=nullptr;
    for(const auto& item:data.textStyles) {
        if(item.name==textStyleName){if(text)return false;text=&item;}
        if(item.name==shapeStyleName){if(shape)return false;shape=&item;}
    }
    if(!ltype||!text||!shape||text->handle!=textId||shape->handle!=shapeId
        ||text->flags!=0||text->font!=textFile||shape->flags!=1||shape->font!=shapeFile
        ||ltype->size!=2||ltype->length!=2
        ||ltype->path!=(shapeFirst?std::vector<double>{1.5,.5}:std::vector<double>{.5,1.5})
        ||ltype->segments.size()!=2u)return false;
    const auto& glyph=ltype->segments[shapeFirst?0u:1u];
    const auto& word=ltype->segments[shapeFirst?1u:0u];
    const auto placement=[](const DRW_LTypeSegment& item) {
        return item.scale==.75&&std::abs(item.rotation-.25/ARAD)<1e-12
            &&item.xOffset==.125&&item.yOffset==-.25;
    };
    return glyph.length==1.5&&glyph.shapeFlags==4&&glyph.complexShapeCode==7
        &&glyph.styleHandle.ref==shapeId&&glyph.styleHandle.ref64==shapeId&&placement(glyph)&&glyph.text.empty()
        &&word.length==.5&&word.shapeFlags==2&&word.complexShapeCode==0
        &&word.styleHandle.ref==textId&&word.styleHandle.ref64==textId&&placement(word)&&word.text==textValue
        &&data.mLineStyles.size()==1u&&data.mLineStyles.front().elements.size()==2u
        &&data.mLineStyles.front().elements.front().linetype==ltypeName
        &&mlineStyleAuthorityControls::consumers(data).size()==2u;
}
bool outputProof(const std::filesystem::path& path,bool binary,bool shapeFirst) {
    if(!proof(path,binary,true,shapeFirst))return false;
    const auto rows=records(path,binary);std::uint32_t textId=0u,shapeId=0u;
    for(const auto& row:rows)if(row.type=="STYLE") {
        const auto names=values(row,2),ids=values(row,5);
        if(names.size()!=1u||ids.size()!=1u)continue;
        std::uint32_t parsed=0u;const auto result=std::from_chars(ids.front().data(),ids.front().data()+ids.front().size(),parsed,16);
        if(result.ec!=std::errc{}||result.ptr!=ids.front().data()+ids.front().size()||!parsed)return false;
        if(names.front()==textStyleName)textId=parsed;
        if(names.front()==shapeStyleName)shapeId=parsed;
    }
    if(!textId||!shapeId)return false;dx_iface reader;dx_data actual;
    return reader.fileImport(path.string(),&actual,false)&&model(actual,textId,shapeId,shapeFirst)
        &&mlineStyleAuthorityControls::proof(path,binary,"EFFECTIVE_STYLE",false,false,"AC1027","OLD_ENTITY_NAME",ltypeName,"Continuous");
}
bool runTemporary(bool shapeFirst) {
    const auto dir=std::filesystem::temp_directory_path()/(std::string("libdxfrw-mline-ltype-mixed-")
        +(shapeFirst?"shape-text-":"text-shape-")+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u;
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;const auto fields=recipe(sourceBinary,shapeFirst);
        if(!write(input,fields,sourceBinary,"AC1027")||!proof(input,sourceBinary,false,shapeFirst)
            ||!adapter.fileImport(input.string(),&data,false)||!model(data,0x1F3u,0x1F4u,shapeFirst)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        const auto original=mlineLtypeProviderControls::provider(data);const auto styles=data.textStyles;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary,shapeFirst)
            ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
            ||data.textStyles.size()!=styles.size()
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
        ++profiles;++readbacks;
        for(const std::string missing:{std::string(textStyleName),std::string(shapeStyleName)}) {
            data.textStyles=styles;
            const auto provider=std::find_if(data.textStyles.begin(),data.textStyles.end(),
                [&missing](const DRW_Textstyle& item){return item.name==missing;});
            if(provider==data.textStyles.end())return false;data.textStyles.erase(provider);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
                ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
            ++refusals;data.textStyles=styles;
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!outputProof(output,outputBinary,shapeFirst)
                ||!mlineLtypeProviderControls::sameProvider(mlineLtypeProviderControls::provider(data),original)
                ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return false;
            ++readbacks;++retries;
        }
    }
    std::error_code error;std::filesystem::remove_all(dir,error);
    std::cout<<"MLINE mixed shape/text LTYPE profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; provider refusals="<<refusals<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==12u&&refusals==8u&&retries==8u;
}
bool runTemporary() { return runTemporary(true); }
bool runReverseTemporary() { return runTemporary(false); }
}

namespace mlineLtypeDefaultFlagControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
Tags recipe(bool binary,unsigned omitted) {
    auto fields=mlineLtypeProviderControls::recipe(binary);bool selected=false;std::vector<std::size_t> flags;std::size_t firstDash=fields.size();
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i].first==0)selected=false;
        if(fields[i]==std::make_pair(5,std::string("103")))selected=true;
        if(selected&&fields[i].first==49&&firstDash==fields.size())firstDash=i;
        if(selected&&fields[i].first==74)flags.push_back(i);
    }
    if(flags.size()!=2u||firstDash==fields.size()||omitted<1u||omitted>3u)throw std::runtime_error("LTYPE default source profile missing");
    for(unsigned j=2u;j--;)if(omitted&(1u<<j))fields.erase(fields.begin()+flags[j]);
    // Binary DXF omits comment group999; retain its scope control in ASCII.
    if(!binary)fields.insert(fields.begin()+firstDash+1u,{999,"omitted dash flag has default zero"});return fields;
}
bool sourceModel(dx_data& data) {
    const auto& value=mlineLtypeProviderControls::provider(data);
    if(value.size!=2||value.length!=1.5||value.path!=std::vector<double>{1,-.5}||value.segments.size()!=2u)return false;
    for(std::size_t i=0u;i<2u;++i)if(value.segments[i].shapeFlags!=0||value.segments[i].complexShapeCode!=0
        ||value.segments[i].length!=value.path[i]||value.segments[i].styleHandle.ref!=0u
        ||value.segments[i].styleHandle.ref64!=0u||!value.segments[i].text.empty())return false;
    return true;
}
bool sourceLiteral(const Tags& fields,unsigned omitted,bool binary) {
    bool selected=false;unsigned flags=0u,flagMask=0u,dashes=0u,counts=0u,lengths=0u,comments=0u;
    for(const auto& field:fields) {
        if(field.first==0)selected=false;if(field==std::make_pair(5,std::string("103")))selected=true;if(!selected)continue;
        if(field.first==73){if(field.second!="2")return false;++counts;}
        if(field.first==40){if(field.second!="1.5")return false;++lengths;}
        if(field.first==49){if(field.second!=(dashes?"-0.5":"1"))return false;++dashes;}
        if(field.first==74){if(field.second!="0"||!dashes||dashes>2u||(flagMask&(1u<<(dashes-1u))))return false;
            flagMask|=1u<<(dashes-1u);++flags;}
        if(field==std::make_pair(999,std::string("omitted dash flag has default zero")))++comments;
    }
    return counts==1u&&lengths==1u&&dashes==2u&&flags==(omitted==3u?0u:1u)&&flagMask==(3u^omitted)&&comments==(binary?0u:1u);
}
Tags malformed(bool binary,unsigned kind) {
    auto fields=mlineLtypeProviderControls::recipe(binary);std::size_t first=fields.size(),end=fields.size(),dash=fields.size(),flag=fields.size();
    for(std::size_t i=0u;i<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("LTYPE"))&&i+1u<fields.size()&&fields[i+1u]==std::make_pair(5,std::string("103"))) {
        first=i;end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;break;
    }
    if(first==fields.size())throw std::runtime_error("LTYPE negative source row missing");
    for(auto i=first;i<end;++i){if(fields[i].first==49&&dash==fields.size())dash=i;if(fields[i].first==74&&flag==fields.size())flag=i;}
    if(dash==fields.size()||flag==fields.size())throw std::runtime_error("LTYPE negative source dash missing");
    if(kind==0u)fields.insert(fields.begin()+dash,{74,"0"});
    if(kind==1u)fields.insert(fields.begin()+flag+1u,{74,"0"});
    if(kind==2u)fields[flag].second="1";
    if(kind==3u)fields.insert(fields.begin()+dash+1u,{75,"65"});
    if(kind==4u)fields.insert(fields.begin()+dash+1u,{340,"1E1"});
    if(kind==5u)fields.insert(fields.begin()+dash+1u,{9,"unqualified glyph"});
    if(kind>=6u)for(auto i=first;i<end;++i) {
        if(kind==6u&&fields[i].first==330)fields[i].second="1E0";
        if(kind==7u&&fields[i].first==73)fields[i].second="3";
        if(kind==8u&&fields[i].first==40)fields[i].second="99";
    }
    return fields;
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"ltype-default-flags-input.dxf",output=dir/"ltype-default-flags-output.dxf";
    std::size_t profiles=0u,readbacks=0u,edits=0u,copied=0u,late=0u,retries=0u,importRefusals=0u,exportRefusals=0u;
    std::array<std::size_t,9> importKinds{},exportKinds{};
    const auto fail=[&](int line){std::cerr<<"MLINE LTYPE default-flags line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
        <<" edits="<<edits<<" copied="<<copied<<" late="<<late<<" importRefusals="<<importRefusals<<" exportRefusals="<<exportRefusals<<'\n';return false;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned omitted=1u;omitted<=3u;++omitted) {
        dx_iface adapter;dx_data data;const auto fields=recipe(sourceBinary,omitted);
        if(!sourceLiteral(fields,omitted,sourceBinary)||!write(input,fields,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!sourceModel(data)||data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u
            ||data.mLineStyles.front().elements[0].linetype!="EditDash"||data.mLineStyles.front().elements[1].linetype!="Continuous")return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        const auto check=[&](const mlineLtypeEditControls::Names& names) {
            const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
                ||!mlineLtypeEditControls::complete(output,binary,names)||!mlineLtypeEditControls::caller(data,style,raw,lines))return false;
            ++readbacks;return true;
        };
        if(!check({{"EditDash","Continuous"}}))return fail(__LINE__);
        for(bool rawEdit:{false,true}) {
            data.mLineStyles=typed;data.rawNamedResourceObjects=raws;
            if(rawEdit)mlineLtypeEditControls::rawName(data,1u,"EditDash");else data.mLineStyles.front().elements[1].linetype="EditDash";
            if(!check({{"EditDash","EditDash"}}))return fail(__LINE__);++edits;
        }
        ++profiles;
    }
    for(bool binary:{false,true})for(unsigned mode=0u;mode<4u;++mode) {
        mlineLtypeProviderControls::Corrupt adapter;adapter.mode=mode;dx_data data;
        if(!write(input,recipe(binary,3u),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!sourceModel(data))return fail(__LINE__);
        data.mLineStyles.front().elements[1].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++copied;
        adapter.active=false;if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!mlineLtypeEditControls::complete(output,binary,{{"EditDash","EditDash"}})||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<2u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary,3u),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!sourceModel(data))return fail(__LINE__);
        data.mLineStyles.front().elements[1].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        std::function<void()> restore;
        adapter.change=[&]{if(kind==0u)mlineLtypeProviderControls::provider(data).segments[0].shapeFlags=1;
            else restore=A::removeMLineLinetypeOrigin(data,0x103u);};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++late;
        adapter.active=false;if(restore)restore();data.lineTypes=lines;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!mlineLtypeEditControls::complete(output,binary,{{"EditDash","EditDash"}})||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<9u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,malformed(binary,kind),binary,"AC1027"))return fail(__LINE__);
        const bool imported=adapter.fileImport(input.string(),&data,false);
        if(!imported){++importRefusals;++importKinds[kind];}
        else {
            if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u)return fail(__LINE__);
            data.mLineStyles.front().elements[1].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
            sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++exportRefusals;++exportKinds[kind];
        }
        dx_data corrected;if(!write(input,recipe(binary,3u),binary,"AC1027")||!adapter.fileImport(input.string(),&corrected,false)||!sourceModel(corrected))return fail(__LINE__);
        corrected.mLineStyles.front().elements[1].linetype="EditDash";const auto style=corrected.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(corrected);const auto lines=corrected.lineTypes;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&corrected,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!mlineLtypeEditControls::complete(output,binary,{{"EditDash","EditDash"}})||!mlineLtypeEditControls::caller(corrected,style,raw,lines))return fail(__LINE__);++readbacks;++retries;
    }
    std::cout<<"MLINE LTYPE omitted flag profiles="<<profiles<<"; readbacks="<<readbacks<<"; edits="<<edits<<"; copied="<<copied
        <<"; late="<<late<<"; retries="<<retries<<"; importRefusals="<<importRefusals<<"; exportRefusals="<<exportRefusals<<"; importKinds=";
    for(auto count:importKinds)std::cout<<count<<',';std::cout<<"; exportKinds=";for(auto count:exportKinds)std::cout<<count<<',';std::cout<<'\n';
    return profiles==12u&&readbacks==78u&&edits==24u&&copied==8u&&late==16u&&retries==42u&&importRefusals+exportRefusals==18u;
}
}


namespace mlineLtypeReferencedFlagControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
Tags withFlags(Tags fields,const std::string& handle,int flags) {
    bool selected=false;unsigned changed=0u;
    for(auto& field:fields) {
        if(field.first==0)selected=false;if(field==std::make_pair(5,handle))selected=true;
        if(selected&&field.first==70){field.second=std::to_string(flags);++changed;}
    }
    if(changed!=1u)throw std::runtime_error("LTYPE referenced source flag missing");return fields;
}
Tags recipe(bool binary,int flags=64) {return withFlags(mlineLtypeEditControls::recipe(binary),"103",flags);}
Tags byBlockRecipe(bool binary) {
    auto fields=mlineStyleAuthorityControls::recipe(binary);
    std::size_t table=fields.size(),tableEnd=fields.size();
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]!=std::make_pair(0,std::string("TABLE"))
            ||fields[i+1u]!=std::make_pair(2,std::string("LTYPE")))continue;
        table=i;
        for(std::size_t j=i+2u;j<fields.size();++j) {
            if(fields[j].first==0&&fields[j].second=="LTYPE")break;
            if(fields[j].first==70)fields[j].second="3";
        }
        for(std::size_t j=i+2u;j<fields.size();++j)
            if(fields[j]==std::make_pair(0,std::string("ENDTAB"))) {
                tableEnd=j;break;
            }
        break;
    }
    if(table==fields.size()||tableEnd==fields.size())
        throw std::runtime_error("ByBlock LTYPE table boundaries missing");
    const Tags row{{0,"LTYPE"},{5,"103"},{330,"100"},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbLinetypeTableRecord"},
        {2,"ByBlock"},{70,"64"},{3,""},{72,"65"},
        {73,"0"},{40,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tableEnd),
        row.begin(),row.end());
    bool style=false,replaced=false;
    for(auto& field:fields) {
        if(field.first==0)style=field.second=="MLINESTYLE";
        if(style&&field.first==6&&field.second=="ByLayer") {
            field.second="ByBlock";replaced=true;break;
        }
    }
    if(!replaced)throw std::runtime_error("ByBlock MLINESTYLE reference missing");
    return fields;
}
bool sourceFlags(const Tags& fields,const std::string& handle,int expected) {
    bool selected=false;unsigned found=0u;
    for(const auto& field:fields) {
        if(field.first==0)selected=false;if(field==std::make_pair(5,handle))selected=true;
        if(selected&&field.first==70){if(field.second!=std::to_string(expected))return false;++found;}
    }
    return found==1u;
}
struct Copied:dx_iface {
    bool active=true;int flags=0;
    void writeLTypes()override {
        for(const auto& value:cData->lineTypes) {
            auto output=value;if(active&&value.name=="EditDash")output.flags=flags;dxfW->writeLineType(&output);
        }
    }
};
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});std::size_t begin=0u,end=0u,flag=fields.size();
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==0&&fields[i].text=="SECTION"&&fields[i+1u].text=="TABLES") {
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
        }
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);bool selected=false;
        for(std::size_t i=0u;i<fields.size();++i) {
            if(fields[i].code==0)selected=false;
            if(fields[i].code==2&&fields[i].text=="EditDash"&&fields[i].begin>=begin&&fields[i].begin<end)selected=true;
            if(selected&&fields[i].code==70){if(flag!=fields.size())return false;flag=i;}
        }
        if(flag==fields.size())return false;const auto& field=fields[flag];std::int64_t original=0;
        if(binary){if(field.end-field.value!=2u)return false;
            original=static_cast<unsigned char>(bytes[field.value])|(std::int64_t(static_cast<unsigned char>(bytes[field.value+1u]))<<8u);}
        else if(!dx_raster_output::integer(field.text,original))return false;
        if(original!=64)return false;
        dxfRW::DxfTablesWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        if(!A::mlineLinetypesReplay(*this,view))return false;
        for(int flags:{0,32,128}) {
            auto changed=body;
            if(binary){if(field.end-field.value!=2u)return false;changed.at(field.value-begin)=static_cast<char>(flags&255);
                changed.at(field.value-begin+1u)=static_cast<char>((flags>>8)&255);}
            else changed.replace(field.value-begin,field.end-field.value,std::to_string(flags)+"\n");
            auto bad=view;bad.bytes=changed;if(A::mlineLinetypesReplay(*this,bad)||!A::mlineLinetypesReplay(*this,view))return false;++corruptions;
        }
        return corruptions==3u&&dx_iface::finalizeDxfWrite();
    }
};
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"ltype-referenced-flag-input.dxf",output=dir/"ltype-referenced-flag-output.dxf";
    std::size_t profiles=0u,readbacks=0u,edits=0u,copied=0u,late=0u,unqualified=0u,canonical=0u,retries=0u,corruptions=0u,composition=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE LTYPE referenced-flag line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
        <<" edits="<<edits<<" copied="<<copied<<" late="<<late<<" unqualified="<<unqualified<<" canonical="<<canonical<<'\n';return false;};
    const auto complete=[&](bool binary,const mlineLtypeEditControls::Names& names) {
        return mlineLtypeEditControls::complete(output,binary,names,256,64);
    };
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;const auto fields=recipe(sourceBinary);
        if(!sourceFlags(fields,"103",64)||!write(input,fields,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||mlineLtypeProviderControls::provider(data).flags!=64||data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u
            ||data.mLineStyles.front().elements[0].linetype!="ByLayer")return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary,{{"ByLayer","Continuous"}}))return fail(__LINE__);++readbacks;
        for(unsigned mode=0u;mode<3u;++mode) {
            data.mLineStyles=typed;data.rawNamedResourceObjects=raws;
            if(mode!=1u)data.mLineStyles.front().elements[0].linetype="EditDash";
            if(mode!=0u)mlineLtypeEditControls::rawName(data,0u,"EditDash");
            const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
                ||!complete(binary,{{"EditDash","Continuous"}})||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++edits;
        }
        ++profiles;
    }
    for(bool binary:{false,true})for(int flags:{0,32,128}) {
        Copied adapter;adapter.flags=flags;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++copied;
        adapter.active=false;if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!complete(binary,{{"EditDash","Continuous"}})||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(int flags:{0,32,128}) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        adapter.change=[&]{mlineLtypeProviderControls::provider(data).flags=flags;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||mlineLtypeProviderControls::provider(data).flags!=flags)return fail(__LINE__);++late;
        adapter.active=false;data.lineTypes=lines;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!complete(binary,{{"EditDash","Continuous"}})||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++retries;
    }
    // Exercise the valid non-entity-reference flag profiles in the refusal
    // path. Flag 64 retargeting is covered by the edit profiles above.
    for(bool binary:{false,true})for(int flags:{16,48}) {
        dx_iface adapter;dx_data data;const auto fields=recipe(binary,flags);
        if(!sourceFlags(fields,"103",flags)||!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!mlineLtypeEditControls::complete(output,binary,{{"ByLayer","Continuous"}},256,flags))return fail(__LINE__);++readbacks;
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++unqualified;
        data.mLineStyles.front().elements[0].linetype="ByLayer";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!mlineLtypeEditControls::complete(output,binary,{{"ByLayer","Continuous"}},256,flags))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(bool byLayer:{false,true}) {
        dx_iface adapter;dx_data data;const auto fields=withFlags(mlineLtypeEditControls::recipe(binary),byLayer?"101":"102",64);
        if(!sourceFlags(fields,byLayer?"101":"102",64)||!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto sourceHandle=byLayer?0x101u:0x102u;
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        const auto check=[&] {
            const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
            const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true);
            const bool bound=exported&&A::mlineLinetypeProofBound(adapter,sourceHandle);
            const bool normalized=bound&&mlineLtypeEditControls::canonicalFlagsPreserved(output,binary,byLayer ? "ByLayer" : "Continuous");
            const bool decoded=normalized&&mlineLtypeEditControls::complete(output,binary,{{"ByLayer","Continuous"}});
            const bool caller=decoded&&mlineLtypeEditControls::caller(data,style,raw,lines);
            if(!caller)std::cerr<<"canonical LTYPE profile binary="<<binary<<" source="<<sourceHandle
                <<" export="<<exported<<" bound="<<bound<<" normalized="<<normalized
                <<" decoded="<<decoded<<" caller="<<caller<<'\n';
            if(!caller)return false;
            ++readbacks;return true;
        };
        if(!check())return fail(__LINE__);
        for(bool rawEdit:{false,true}) {
            const auto element=byLayer?0u:1u;const std::string name=byLayer?"Continuous":"ByLayer";
            if(rawEdit)mlineLtypeEditControls::rawName(data,element,name);else data.mLineStyles.front().elements[element].linetype=name;
            const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
            const auto wanted=byLayer?mlineLtypeEditControls::Names{{"Continuous","Continuous"}}
                :mlineLtypeEditControls::Names{{"ByLayer","ByLayer"}};
            const auto destination=byLayer?0x102u:0x101u;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!A::mlineLinetypeProofBound(adapter,destination)||!mlineLtypeEditControls::canonicalFlagsPreserved(output,binary,byLayer ? "ByLayer" : "Continuous")
                ||!mlineLtypeEditControls::complete(output,binary,wanted)
                ||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++canonical;
            data.mLineStyles=typed;data.rawNamedResourceObjects=raws;if(!check())return fail(__LINE__);++retries;
        }
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].linetype="EditDash";const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"ltype-referenced-flag-proof-bin.dxf":"ltype-referenced-flag-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(replay,0x103u)
            ||!complete(binary,{{"EditDash","Continuous"}})||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++readbacks;corruptions+=replay.corruptions;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;const auto fields=withFlags(mlineLtypeDefaultFlagControls::recipe(false,3u),"103",64);
        if(!mlineLtypeDefaultFlagControls::sourceLiteral(fields,3u,false)||!sourceFlags(fields,"103",64)
            ||!write(input,fields,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!mlineLtypeDefaultFlagControls::sourceModel(data))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!complete(binary,{{"EditDash","Continuous"}}))return fail(__LINE__);++readbacks;
        mlineLtypeEditControls::rawName(data,1u,"EditDash");const auto style=data.mLineStyles.front();const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto lines=data.lineTypes;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!complete(binary,{{"EditDash","EditDash"}})||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);++readbacks;++edits;++composition;
    }
    const mlineStyleBodyTransactionControls::LtypeNames byBlockNames{{"ByBlock","Continuous"}};
    const auto byBlockProof=[&](bool binary,
            const mlineStyleBodyTransactionControls::LtypeNames& names) {
        return mlineStyleAuthorityControls::proof(output,binary,"EFFECTIVE_STYLE",
                false,false,"AC1027","OLD_ENTITY_NAME",names[0],names[1])
            &&mlineLtypeEditControls::canonicalFlagsPreserved(output,binary,"ByBlock");
    };
    std::size_t byBlockProfiles=0u,byBlockReadbacks=0u;
    std::size_t byBlockRefusals=0u,byBlockRetries=0u;
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;const auto fields=byBlockRecipe(sourceBinary);
        if(!sourceFlags(fields,"103",64)||!write(input,fields,sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||mlineLtypeProviderControls::provider(data).name!="ByBlock"
            ||mlineLtypeProviderControls::provider(data).flags!=64
            ||!mlineStyleAuthorityControls::proof(input,sourceBinary,
                "EFFECTIVE_STYLE",false,false,"AC1027","OLD_ENTITY_NAME",
                byBlockNames[0],byBlockNames[1]))return fail(__LINE__);
        const auto style=data.mLineStyles.front();
        const auto raw=mlineStyleBodyTransactionControls::raw(data);
        const auto lines=data.lineTypes;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!byBlockProof(binary,byBlockNames)
            ||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);
        ++byBlockProfiles;++byBlockReadbacks;
        mlineLtypeProviderControls::provider(data).flags=0;
        const auto mutatedLines=data.lineTypes;
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!mlineLtypeEditControls::caller(data,style,raw,mutatedLines))
            return fail(__LINE__);
        ++byBlockRefusals;data.lineTypes=lines;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!byBlockProof(binary,byBlockNames)
            ||!A::mlineLinetypeProofBound(adapter,0x103u)
            ||!mlineLtypeEditControls::caller(data,style,raw,lines))return fail(__LINE__);
        ++byBlockReadbacks;++byBlockRetries;
    }
    std::cout<<"MLINE LTYPE referenced flag profiles="<<profiles<<"; readbacks="<<readbacks<<"; edits="<<edits<<"; copied="<<copied
        <<"; late="<<late<<"; unqualified="<<unqualified<<"; canonical="<<canonical<<"; retries="<<retries
        <<"; corruptions="<<corruptions<<"; composition="<<composition
        <<"; ByBlock profiles="<<byBlockProfiles<<"; readbacks="<<byBlockReadbacks
        <<"; refusals="<<byBlockRefusals<<"; retries="<<byBlockRetries<<'\n';
    return profiles==4u&&readbacks==72u&&edits==14u&&copied==6u&&late==24u&&unqualified==4u&&canonical==8u
        &&retries==42u&&corruptions==6u&&composition==2u
        &&byBlockProfiles==4u&&byBlockReadbacks==8u&&byBlockRefusals==4u
        &&byBlockRetries==4u;
}
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-ltype-referenced-flags-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=run(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE LTYPE referenced-flag evidence: "<<dir<<'\n';
    return passed;
}
}


namespace mlineRetargetControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
Tags recipe(bool binary) {
    auto fields=mlineStyleAuthorityControls::recipe(binary);Tags result,target;bool style=false;
    for(const auto& field:fields) {
        if(field.first==0)style=field.second=="MLINESTYLE";
        if(style&&field.first==301)continue;
        result.push_back(field);if(style)target.push_back(field);
    }
    if(target.empty())throw std::runtime_error("retarget original body missing");unsigned color=0u;
    for(auto& field:target) {
        if(field.first==5)field.second="D2";if(field.first==2)field.second="RETARGET_BODY";
        if(field.first==3)field.second="retarget description";
        if(field.first==62)field.second=color++==0u?"6":color==2u?"5":"7";
    }
    const auto key=std::find(result.begin(),result.end(),std::make_pair(3,std::string("EFFECTIVE_STYLE")));
    if(key==result.end()||key+1==result.end())throw std::runtime_error("retarget dictionary key missing");
    result.insert(key+2,{{3,"RETARGET_STYLE"},{350,"D2"}});
    const auto end=std::find(result.rbegin(),result.rend(),std::make_pair(0,std::string("ENDSEC")));
    if(end==result.rend())throw std::runtime_error("retarget OBJECTS boundary missing");result.insert(end.base()-1,target.begin(),target.end());
    Tags withReactors;bool selected=false,mline=false;
    for(const auto& field:result) {
        if(field.first==0){selected=field.second=="MLINESTYLE";mline=field.second=="MLINE";}
        withReactors.push_back(field);
        if(selected&&field.first==5)withReactors.insert(withReactors.end(),{{102,"{ACAD_REACTORS"},{330,"A"},{102,"}"}});
        if(mline&&field==std::make_pair(100,std::string("AcDbEntity")))withReactors.insert(withReactors.end(),{{62,"2"},{48,"1.25"}});
    }
    return withReactors;
}
DRW_MLineStyle& style(dx_data& data,std::uint32_t handle) {
    DRW_MLineStyle* found=nullptr;for(auto& value:data.mLineStyles)if(value.handle==handle){if(found)throw std::runtime_error("retarget style alias");found=&value;}
    if(!found)throw std::runtime_error("retarget style missing");return *found;
}
DRW_RawDxfObject& raw(dx_data& data,std::uint32_t handle) {
    DRW_RawDxfObject* found=nullptr;for(auto& value:data.rawNamedResourceObjects)if(value.handle==handle){if(found)throw std::runtime_error("retarget body alias");found=&value;}
    if(!found)throw std::runtime_error("retarget body missing");return *found;
}
void rawValue(dx_data& data,std::uint32_t handle,int code,const std::string& text,unsigned occurrence=0u) {
    auto& record=raw(data,handle);unsigned depth=0u;bool body=false;
    for(std::size_t i=0u;i<record.groups.size();++i) {
        const auto& field=record.groups[i];
        if(field.code()==102){if(*field.content.s=="}")--depth;else ++depth;continue;}if(depth)continue;
        if(field.code()==100){body=*field.content.s=="AcDbMlineStyle";continue;}
        if(!body||field.code()!=code)continue;if(occurrence){--occurrence;continue;}
        if(field.type()==DRW_Variant::STRING)record.groups[i]=DRW_Variant(code,UTF8STRING(text));
        else if(field.type()==DRW_Variant::INTEGER)record.groups[i]=DRW_Variant(code,std::int32_t(std::stoi(text)));
        else if(field.type()==DRW_Variant::DOUBLE)record.groups[i]=DRW_Variant(code,std::stod(text));else throw std::runtime_error("retarget body type");
        if(record.hasRawValues)record.rawValues[i]=text;return;
    }
    throw std::runtime_error("retarget body field missing");
}
void request(dx_data& data,unsigned mask,std::uint32_t target=0xD2u) {
    const auto values=mlineStyleAuthorityControls::consumers(data);if(values.size()!=2u)throw std::runtime_error("retarget consumer count");
    for(unsigned i=0u;i<2u;++i)values[i]->styleHandle=(mask&(1u<<i))?target:0xDu;
}
bool coord(const DRW_Coord& a,const DRW_Coord& b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
bool sameConsumer(const DRW_MLine& a,const DRW_MLine& b,bool identities=true) {
    if((identities&&(a.handle!=b.handle||a.parentHandle!=b.parentHandle||a.styleHandle!=b.styleHandle))
        ||a.styleName!=b.styleName||a.space!=b.space||a.layer!=b.layer||a.lineType!=b.lineType||a.material!=b.material
        ||a.color!=b.color||a.color24!=b.color24||a.colorName!=b.colorName||a.lWeight!=b.lWeight||a.ltypeScale!=b.ltypeScale
        ||a.visible!=b.visible||a.transparency!=b.transparency||a.plotStyle!=b.plotStyle||a.shadow!=b.shadow
        ||a.shadowHandle!=b.shadowHandle||a.fullVisualStyleHandle!=b.fullVisualStyleHandle||a.faceVisualStyleHandle!=b.faceVisualStyleHandle
        ||a.edgeVisualStyleHandle!=b.edgeVisualStyleHandle||a.reactorHandles!=b.reactorHandles||a.xDictHandle!=b.xDictHandle
        ||a.proxyGraphics!=b.proxyGraphics||a.numProxyGraph!=b.numProxyGraph||a.appData.size()!=b.appData.size()||a.extData.size()!=b.extData.size()
        ||a.scale!=b.scale||a.justification!=b.justification||a.openClosed!=b.openClosed||a.numLines!=b.numLines||a.numVerts!=b.numVerts
        ||!coord(a.basePoint,b.basePoint)||!coord(a.extPoint,b.extPoint)||a.vertlist.size()!=b.vertlist.size())return false;
    for(std::size_t i=0u;i<a.vertlist.size();++i) {
        const auto& x=a.vertlist[i];const auto& y=b.vertlist[i];
        if(!coord(x.position,y.position)||!coord(x.vertexDir,y.vertexDir)||!coord(x.miterDir,y.miterDir)
            ||x.segParms!=y.segParms||x.areaFillParms!=y.areaFillParms)return false;
    }
    return true;
}
bool sameDictionary(const DRW_Dictionary& a,const DRW_Dictionary& b) {
    if(a.handle!=b.handle||a.parentHandle!=b.parentHandle||a.cloning!=b.cloning||a.hardOwner!=b.hardOwner||a.m_entries.size()!=b.m_entries.size())return false;
    for(std::size_t i=0u;i<a.m_entries.size();++i)if(a.m_entries[i].m_name!=b.m_entries[i].m_name
        ||a.m_entries[i].m_handle!=b.m_entries[i].m_handle||a.m_entries[i].m_dxfHandleCode!=b.m_entries[i].m_dxfHandleCode)return false;
    return true;
}
struct Snapshot {
    decltype(dx_data::mLineStyles) styles;decltype(dx_data::rawNamedResourceObjects) raws;
    decltype(dx_data::lineTypes) lines;decltype(dx_data::dictionaries) dictionaries;std::vector<DRW_MLine> consumers;
    explicit Snapshot(dx_data& data):styles(data.mLineStyles),raws(data.rawNamedResourceObjects),lines(data.lineTypes),dictionaries(data.dictionaries) {
        for(const auto* value:mlineStyleAuthorityControls::consumers(data))consumers.emplace_back(*value);
    }
    bool same(dx_data& data)const {
        const auto values=mlineStyleAuthorityControls::consumers(data);
        if(values.size()!=consumers.size()||data.mLineStyles.size()!=styles.size()||data.rawNamedResourceObjects.size()!=raws.size()
            ||data.lineTypes.size()!=lines.size()||data.dictionaries.size()!=dictionaries.size())return false;
        for(std::size_t i=0u;i<values.size();++i)if(!sameConsumer(*values[i],consumers[i]))return false;
        auto old=styles.begin();for(const auto& value:data.mLineStyles) {
            if(!mlineLtypeEditControls::sameStyle(value,*old)||value.reactorHandles!=old->reactorHandles||value.xDictHandle!=old->xDictHandle
                ||value.appData.size()!=old->appData.size()||value.extData.size()!=old->extData.size())return false;++old;
        }
        return std::equal(data.rawNamedResourceObjects.begin(),data.rawNamedResourceObjects.end(),raws.begin(),mlineStyleBodyTransactionControls::aciRawUnchanged)
            &&std::equal(data.lineTypes.begin(),data.lineTypes.end(),lines.begin(),mlineLtypeProviderControls::sameProvider)
            &&std::equal(data.dictionaries.begin(),data.dictionaries.end(),dictionaries.begin(),sameDictionary);
    }
    void restore(dx_data& data)const {
        const auto values=mlineStyleAuthorityControls::consumers(data);if(values.size()!=consumers.size())throw std::runtime_error("retarget restore count");
        for(std::size_t i=0u;i<values.size();++i)*values[i]=consumers[i];data.mLineStyles=styles;data.rawNamedResourceObjects=raws;data.lineTypes=lines;data.dictionaries=dictionaries;
    }
};
bool proof(const std::filesystem::path& path,bool binary,unsigned mask,
        const std::array<double,2>& originalOffsets={{.5,-.25}},const std::array<double,2>& targetOffsets={{.5,-.25}},bool offsetApplication=false) {
    using Row=mlineStyleAuthorityControls::Row;const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto fields=[](const Row& row,int code){std::vector<std::string> out;for(const auto& field:row.fields)if(field.first==code)out.push_back(field.second);return out;};
    std::map<std::string,const Row*> ids;const Row* root=nullptr;std::array<const Row*,2> styles{{nullptr,nullptr}};
    for(const auto& row:rows) {
        if(!row.id.empty()&&!ids.emplace(row.id,&row).second)return false;
        if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
        if(row.type=="MLINESTYLE") {
            const auto names=fields(row,2);const unsigned index=names==std::vector<std::string>{"OLD_BODY_NAME"}?0u:names==std::vector<std::string>{"RETARGET_BODY"}?1u:2u;
            if(index==2u||styles[index])return false;styles[index]=&row;
        }
    }
    const auto entry=[&](const Row& row,const std::string& key)->const Row* {
        const Row* result=nullptr;for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,key)) {
            const auto found=ids.find(row.fields[i+1u].second);if(result||row.fields[i+1u].first!=350||found==ids.end())return nullptr;result=found->second;
        }return result;
    };
    if(!root||!styles[0]||!styles[1])return false;const auto* owner=entry(*root,"ACAD_MLINESTYLE");
    if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id||entry(*owner,"EFFECTIVE_STYLE")!=styles[0]
        ||entry(*owner,"RETARGET_STYLE")!=styles[1])return false;
    for(unsigned i=0u;i<2u;++i) {
        auto row=*styles[i];
        if(offsetApplication&&i==1u) {
            unsigned opaque=0u;
            for(std::size_t j=0u;j<row.fields.size();++j)if(row.fields[j]==std::make_pair(102,std::string("{OFFSET_META"))) {
                if(j+2u>=row.fields.size()||row.fields[j+1u].first!=49||std::stod(row.fields[j+1u].second)!=123.5
                    ||row.fields[j+2u]!=std::make_pair(102,std::string("}")))return false;
                row.fields.erase(row.fields.begin()+j,row.fields.begin()+j+3u);++opaque;--j;
            }
            if(opaque!=1u)return false;
        }
        if(row.owner!=owner->id||fields(row,330)!=std::vector<std::string>{owner->id,owner->id}
            ||fields(row,102)!=std::vector<std::string>{"{ACAD_REACTORS","}"}||fields(row,100)!=std::vector<std::string>{"AcDbMlineStyle"}
            ||fields(row,3)!=std::vector<std::string>{materialBodyControls::encodedText(i?"retarget description":mlineStyleBodyTransactionControls::initialDescription,"AC1027",binary)}
            ||fields(row,6)!=std::vector<std::string>{"ByLayer","Continuous"}||!fields(row,301).empty())return false;
        const auto nums=[&](int code,const std::vector<double>& expected){const auto actual=fields(row,code);if(actual.size()!=expected.size())return false;
            for(std::size_t j=0u;j<actual.size();++j)if(std::stod(actual[j])!=expected[j])return false;return true;};
        if(!nums(70,{0})||!nums(62,i?std::vector<double>{6,5,7}:std::vector<double>{256,1,3})||!nums(51,{90})||!nums(52,{90})
            ||!nums(71,{2})||!nums(49,i?std::vector<double>{targetOffsets[0],targetOffsets[1]}:std::vector<double>{originalOffsets[0],originalOffsets[1]}))return false;
    }
    for(const std::string name:{"ByLayer","Continuous"}) {
        const Row* provider=nullptr;for(const auto& row:rows)if(row.type=="LTYPE"&&fields(row,2)==std::vector<std::string>{name}){if(provider)return false;provider=&row;}
        if(!provider||provider->section!="TABLES"||fields(*provider,5).size()!=1u||fields(*provider,330).size()!=1u
            ||!fields(*provider,49).empty()||!fields(*provider,74).empty())return false;
        const auto number=[&](int code,double expected){const auto actual=fields(*provider,code);
            return actual.size()==1u&&std::stod(actual.front())==expected;};
        // The retarget fixture supplies an explicit empty description for both providers.
        if(!number(70,0)||!number(72,65)||!number(73,0)||!number(40,0)
            ||fields(*provider,3)!=std::vector<std::string>{""})return false;
        const auto table=ids.find(provider->owner);if(table==ids.end()||table->second->type!="TABLE"||fields(*table->second,2)!=std::vector<std::string>{"LTYPE"})return false;
    }
    unsigned model=0u,named=0u;for(const auto& row:rows)if(row.type=="MLINE") {
        const auto block=ids.find(row.owner);if(block==ids.end()||block->second->type!="BLOCK_RECORD")return false;
        const auto names=fields(*block->second,2);const bool inBlocks=row.section=="BLOCKS"&&names==std::vector<std::string>{"AuthorityBlock"};
        if(!inBlocks&&(row.section!="ENTITIES"||names!=std::vector<std::string>{"*Model_Space"}))return false;
        const unsigned index=inBlocks?1u:0u;if(inBlocks)++named;else ++model;
        if(fields(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}||fields(row,340)!=std::vector<std::string>{styles[(mask&(1u<<index))?1u:0u]->id}
            ||fields(row,8)!=std::vector<std::string>{"0"})return false;
        const auto color=fields(row,62),scale=fields(row,48);if(color.size()!=1u||std::stoi(color.front())!=2||scale.size()!=1u||std::stod(scale.front())!=1.25)return false;
    }
    if(model!=1u||named!=1u)return false;dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false)||data.mLineStyles.size()!=2u)return false;
    const auto values=mlineStyleAuthorityControls::consumers(data);if(values.size()!=2u)return false;
    for(unsigned i=0u;i<2u;++i) {
        if(!mlineStyleAuthorityControls::geometry(*values[i],i?4:1)||values[i]->styleName!="OLD_ENTITY_NAME"||values[i]->color!=2||values[i]->ltypeScale!=1.25
            ||values[i]->styleHandle!=std::stoul(styles[(mask&(1u<<i))?1u:0u]->id,nullptr,16))return false;
    }
    return true;
}
bool peer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary,std::string_view mode) {
    if(mode!="entities"&&mode!="blocks"&&mode!="both")return false;dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;
    std::uint32_t target=0u;for(const auto& dictionary:data.dictionaries)for(const auto& entry:dictionary.m_entries)if(entry.m_name=="PeerRetarget") {
        if(target)return false;for(const auto& value:data.mLineStyles)if(value.handle==entry.m_handle&&value.parentHandle==dictionary.handle)target=value.handle;
    }
    if(!target)return false;unsigned changed=0u;
    const auto select=[&](dx_ifaceBlock* block,bool entities) {
        if(!block||(mode=="entities"&&!entities)||(mode=="blocks"&&entities))return;
        for(auto* entity:block->ent)if(auto* value=dynamic_cast<DRW_MLine*>(entity)){value->styleHandle=target;++changed;}
    };
    select(data.mBlock,true);for(auto* block:data.blocks)select(block,false);
    return changed==(mode=="both"?2u:1u)&&adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
struct Copied:dx_iface {
    bool active=true;unsigned mode=0u;
    void writeEntities()override {
        if(!active){dx_iface::writeEntities();return;}
        for(const auto* entity:cData->mBlock->ent)if(const auto* value=dynamic_cast<const DRW_MLine*>(entity)) {
            auto output=*value;if(mode==0u)output.styleHandle=0xDu;if(mode==1u)output.color=5;if(mode==2u)output.ltypeScale=2;dxfW->writeMLine(&output);
        }
    }
};
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);const std::string bytes((std::istreambuf_iterator<char>(input)),{});
        std::string oldStyle,wrongKind;for(const auto& row:mlineStyleAuthorityControls::records(previous,binary)) {
            for(const auto& field:row.fields)if(field.first==2&&field.second=="OLD_BODY_NAME"&&row.type=="MLINESTYLE")oldStyle=row.id;
            for(const auto& field:row.fields)if(field.first==2&&field.second=="0"&&row.type=="LAYER")wrongKind=row.id;
        }
        if(oldStyle.empty()||wrongKind.empty())return false;
        for(const std::string section:{"ENTITIES","BLOCKS"}) {
            std::size_t begin=0u,end=0u,reference=fields.size(),color=fields.size(),scale=fields.size(),commonEnd=0u,recordEnd=0u;
            for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==0&&fields[i].text=="SECTION"&&fields[i+1u].text==section) {
                begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
            }
            if(end<=begin)return false;bool selected=false;
            for(std::size_t i=0u;i<fields.size();++i) {
                if(fields[i].code==0)selected=fields[i].text=="MLINE";
                if(selected&&fields[i].begin>=begin&&fields[i].begin<end){recordEnd=fields[i].end;
                    if(fields[i].code==100&&fields[i].text=="AcDbEntity")commonEnd=fields[i].end;}
                if(selected&&fields[i].code==340&&fields[i].begin>=begin&&fields[i].begin<end){if(reference!=fields.size())return false;reference=i;}
                if(selected&&fields[i].code==62&&fields[i].begin>=begin&&fields[i].begin<end){if(color!=fields.size())return false;color=i;}
                if(selected&&fields[i].code==48&&fields[i].begin>=begin&&fields[i].begin<end){if(scale!=fields.size())return false;scale=i;}
            }
            if(reference==fields.size()||color==fields.size()||scale==fields.size()||commonEnd<=begin||recordEnd<=commonEnd)return false;const auto body=bytes.substr(begin,end-begin);const auto& field=fields[reference];
            dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            if(!A::mlineConsumersReplay(*this,view,section))return false;
            for(unsigned mode=0u;mode<8u;++mode) {
                auto changed=body;
                if(mode<2u){std::string value=mode?wrongKind:oldStyle;value.push_back(binary?'\0':'\n');changed.replace(field.value-begin,field.end-field.value,value);}
                else if(mode==2u) {
                    if(binary){changed.at(field.begin-begin)=static_cast<char>(341&255);changed.at(field.begin-begin+1u)=static_cast<char>((341>>8)&255);}
                    else{auto at=field.begin-begin;while(changed.at(at)==' '||changed.at(at)=='\t')++at;changed.replace(at,3u,"341");}
                } else if(mode<5u) {
                    const auto& common=fields[mode==3u?color:scale];
                    if(!binary)changed.replace(common.value-begin,common.end-common.value,mode==3u?"5\n":"2\n");
                    else if(mode==3u){if(common.end-common.value!=2u)return false;changed.at(common.value-begin)=5;changed.at(common.value-begin+1u)=0;}
                    else{if(common.end-common.value!=8u)return false;const double value=2;std::uint64_t bits=0u;std::memcpy(&bits,&value,sizeof(value));
                        for(unsigned j=0u;j<8u;++j)changed.at(common.value-begin+j)=static_cast<char>((bits>>(j*8u))&255u);}
                } else {
                    std::ostringstream output(std::ios::out|std::ios::binary);
                    std::unique_ptr<dxfWriter> writer=binary?std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output)):std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
                    writer->setVersion("AC1027",true);
                    if(mode==5u){if(!writer->writeString(349,wrongKind))return false;}
                    else{if(mode==7u&&!writer->writeString(100,"VendorFutureMline"))return false;if(!writer->writeString(301,"unqualified future consumer payload"))return false;}
                    if(writer->hasWriteError())return false;changed.insert((mode==5u?commonEnd:recordEnd)-begin,output.str());
                }
                auto bad=view;bad.bytes=changed;if(A::mlineConsumersReplay(*this,bad,section)||!A::mlineConsumersReplay(*this,view,section))return false;++corruptions;
            }
        }
        return corruptions==16u&&dx_iface::finalizeDxfWrite();
    }
};
Tags profile(bool binary,unsigned kind) {
    auto fields=recipe(binary);std::size_t first=fields.size(),end=fields.size();
    for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("MLINESTYLE"))&&fields[i+1u]==std::make_pair(5,std::string(kind==9u||kind==13u?"D":"D2"))) {
        first=i;end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;break;
    }
    if(first==fields.size())throw std::runtime_error("retarget profile body missing");
    if(kind<4u)for(auto i=first;i<end;++i) {
        if(kind==0u&&fields[i].first==49){fields[i].second="0.75";break;}
        if(kind==1u&&fields[i].first==70)fields[i].second="16";
        if(kind==2u&&fields[i].first==51)fields[i].second="37.5";
        if(kind==3u&&fields[i].first==71)fields[i].second="3";
    }
    if(kind==3u)fields.insert(fields.begin()+end,{{49,"0.125"},{62,"2"},{6,"ByLayer"}});
    if(kind==4u||kind==9u||kind==12u||kind==13u)fields.insert(fields.begin()+end,{301,"unqualified body payload"});
    if(kind==5u)fields.insert(fields.begin()+end,{{100,"VendorRetargetSuffix"},{301,"unqualified extension payload"}});
    if(kind==6u)fields.insert(fields.begin()+first+2u,{{102,"{RETARGET_META"},{1,"unqualified application"},{102,"}"}});
    if(kind==7u) {
        fields.insert(fields.begin()+end,{{1001,"RETARGET_META"},{1000,"unqualified XDATA"}});bool tables=false;
        for(auto it=fields.begin();it!=fields.end();++it) {
            if(*it==std::make_pair(2,std::string("TABLES")))tables=true;
            if(tables&&*it==std::make_pair(0,std::string("ENDSEC"))) {
                fields.insert(it,{{0,"TABLE"},{2,"APPID"},{5,"500"},{330,"0"},{100,"AcDbSymbolTable"},{70,"1"},
                    {0,"APPID"},{5,"501"},{330,"500"},{100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},{2,"RETARGET_META"},{70,"0"},{0,"ENDTAB"}});break;
            }
        }
    }
    if(kind==8u) {
        fields.insert(fields.begin()+end,{{0,"DICTIONARY"},{5,"D3"},{330,"D2"},{100,"AcDbDictionary"},{280,"0"},{281,"1"}});
        fields.insert(fields.begin()+first+2u,{{102,"{ACAD_XDICTIONARY"},{360,"D3"},{102,"}"}});
    }
    if(kind==10u) {
        bool group=false;for(auto i=first;i<end;++i){if(fields[i]==std::make_pair(102,std::string("{ACAD_REACTORS")))group=true;
            if(group&&fields[i].first==330){fields[i].second="C";break;}}
    }
    if(kind==11u){bool body=false;for(auto& field:fields){if(field.first==0)body=field.second=="MLINESTYLE";if(body&&field.first==70)field.second="128";}}
    if(kind>=14u) {
        std::size_t consumer=fields.size(),next=fields.size(),common=fields.size();
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("MLINE"))&&fields[i+1u]==std::make_pair(5,std::string("D100"))) {
            consumer=i;next=i+1u;while(next<fields.size()&&fields[next].first!=0)++next;break;
        }
        if(consumer==fields.size())throw std::runtime_error("retarget original consumer profile missing");
        for(auto i=consumer;i<next;++i)if(fields[i]==std::make_pair(100,std::string("AcDbEntity")))common=i;
        if(common==fields.size())throw std::runtime_error("retarget original consumer common scope missing");
        if(kind==14u)fields.insert(fields.begin()+common+1u,{349,"A"});
        if(kind==15u)fields.insert(fields.begin()+next,{301,"unqualified future consumer payload"});
        if(kind==16u)fields.insert(fields.begin()+next,{{100,"VendorFutureMline"},{301,"unqualified future consumer payload"}});
    }
    return fields;
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"mline-retarget-input.dxf",output=dir/"mline-retarget-output.dxf";
    std::size_t profiles=0u,readbacks=0u,invalid=0u,profileRefusals=0u,importRefusals=0u,transportRefusals=0u,late=0u,copied=0u,retries=0u,corruptions=0u,ordinary=0u,faults=0u,unreached=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE retarget line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
        <<" invalid="<<invalid<<" profileRefusals="<<profileRefusals<<" importRefusals="<<importRefusals<<" transportRefusals="<<transportRefusals<<" late="<<late<<'\n';return false;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=2u)return fail(__LINE__);const Snapshot original(data);
        for(unsigned mask=0u;mask<4u;++mask) {
            original.restore(data);request(data,mask);const Snapshot caller(data);
            const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true);
            const bool bound=exported&&A::mlineRetargetProofBound(adapter,mask),matched=exported&&proof(output,binary,mask),same=caller.same(data);
            if(!exported||!bound||!matched||!same){std::cerr<<"MLINE retarget positive mask="<<mask<<" sourceBinary="<<sourceBinary<<" binary="<<binary
                <<" exported="<<exported<<" bound="<<bound<<" proof="<<matched<<" caller="<<same<<'\n';return fail(__LINE__);}++readbacks;
        }
        ++profiles;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<7u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const Snapshot original(data);request(data,1u);
        if(kind==0u)request(data,1u,0xDEADu);if(kind==1u)request(data,1u,0x1E1u);
        if(kind==2u)data.mLineStyles.push_back(style(data,0xD2u));
        if(kind==3u) {
            auto added=style(data,0xD2u);added.handle=0xD3u;data.mLineStyles.push_back(added);
            auto body=raw(data,0xD2u);body.handle=0xD3u;
            for(std::size_t i=0u;i<body.groups.size();++i)if(body.groups[i].code()==5){body.groups[i]=DRW_Variant(5,UTF8STRING("D3"));if(body.hasRawValues)body.rawValues[i]="D3";}
            data.rawNamedResourceObjects.push_back(body);
            for(auto& dictionary:data.dictionaries)if(dictionary.handle==0xAu){auto entry=dictionary.m_entries.back();entry.m_name="NEW_RETARGET_STYLE";entry.m_handle=0xD3u;dictionary.m_entries.push_back(entry);}
            request(data,1u,0xD3u);
        }
        if(kind==4u){rawValue(data,0xDu,49,"0.75");rawValue(data,0xD2u,49,"0.75");}
        if(kind==5u){style(data,0xD2u).parentHandle=0xCu;raw(data,0xD2u).parentHandle=0xCu;}
        if(kind==6u){for(auto& dictionary:data.dictionaries)if(dictionary.handle==0xAu){auto entry=dictionary.m_entries.back();entry.m_name="ALIASED_RETARGET";dictionary.m_entries.push_back(entry);}}
        const Snapshot caller(data);sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);++invalid;
        original.restore(data);request(data,1u);const Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,1u)
            ||!proof(output,binary,1u)||!corrected.same(data))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<17u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,profile(binary,kind),binary,"AC1027"))return fail(__LINE__);
        if(!adapter.fileImport(input.string(),&data,false))++importRefusals;
        else {
            if(kind==12u||kind==13u) {
                auto& body=raw(data,kind==13u?0xDu:0xD2u);
                for(auto i=body.groups.size();i--;)if(body.groups[i].code()==301) {
                    body.groups.erase(body.groups.begin()+i);if(body.hasRawValues)body.rawValues.erase(body.rawValues.begin()+i);
                }
            }
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))++transportRefusals;
            else {
                request(data,3u);const Snapshot caller(data);sentinel(output);
                if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);++profileRefusals;
            }
        }
        dx_data corrected;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&corrected,false))return fail(__LINE__);
        request(corrected,3u);const Snapshot caller(corrected);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&corrected,false,true)||!A::mlineRetargetProofBound(adapter,3u)
            ||!proof(output,binary,3u)||!caller.same(corrected))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<4u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const Snapshot original(data);auto* consumer=mlineStyleAuthorityControls::consumers(data).front();
        if(kind==0u)consumer->color=5;if(kind==1u)consumer->ltypeScale=2;
        if(kind==2u)consumer->vertlist[0].position.x+=.125;if(kind==3u)consumer->vertlist[0].segParms[0][0]+=.125;
        request(data,1u);const Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);++invalid;
        request(data,0u);const Snapshot ordinaryCaller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!ordinaryCaller.same(data))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false))return fail(__LINE__);
        const auto values=mlineStyleAuthorityControls::consumers(actual);
        if(values.size()!=2u||!sameConsumer(*values[0],ordinaryCaller.consumers[0],false)||!sameConsumer(*values[1],ordinaryCaller.consumers[1],false))return fail(__LINE__);++readbacks;++ordinary;
        original.restore(data);request(data,1u);const Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,1u)||!corrected.same(data))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<5u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        request(data,3u);const Snapshot original(data);std::function<void()> restore;
        adapter.change=[&]{if(kind==0u)mlineStyleAuthorityControls::consumers(data)[0]->styleHandle=0xDu;
            if(kind==1u)style(data,0xD2u).elements[0].color=9;if(kind==2u)rawValue(data,0xD2u,62,"9",1u);
            if(kind==3u)for(auto& line:data.lineTypes)if(line.handle==0x102u)line.desc="late provider description";
            if(kind==4u)restore=A::removeMLineDictionaryOrigin(data,0xAu);};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++late;
        adapter.active=false;if(restore)restore();original.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!A::mlineRetargetProofBound(adapter,3u)
            ||!proof(output,binary,3u)||!original.same(data))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned mode=0u;mode<3u;++mode) {
        Copied adapter;adapter.mode=mode;dx_data data;if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        request(data,3u);const Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);++copied;
        adapter.active=false;if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,3u)||!caller.same(data))return fail(__LINE__);++readbacks;++retries;
        if(mode!=0u)continue;
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"mline-retarget-proof-bin.dxf":"mline-retarget-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,3u)||!caller.same(data))return fail(__LINE__);corruptions+=replay.corruptions;++readbacks;
        for(long offset:{0L,16L,64L,128L}) {
            sentinel(output);const auto before=materialFailedAllocations;const bool prepared=A::prepareMLineConsumers(adapter,offset,binary),injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);if(injected)++faults;else ++unreached;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,3u)||!caller.same(data))return fail(__LINE__);++readbacks;++retries;
        }
    }
    std::cout<<"MLINE retarget profiles="<<profiles<<"; readbacks="<<readbacks<<"; invalid="<<invalid<<"; profileRefusals="<<profileRefusals
        <<"; importRefusals="<<importRefusals<<"; transportRefusals="<<transportRefusals<<"; late="<<late<<"; copied="<<copied
        <<"; retries="<<retries<<"; corruptions="<<corruptions<<"; ordinary="<<ordinary<<"; faults="<<faults<<"; unreached="<<unreached<<'\n';
    return profiles==4u&&readbacks==136u&&invalid==22u&&profileRefusals+importRefusals+transportRefusals==34u&&late==40u&&copied==6u&&retries==110u
        &&corruptions==32u&&ordinary==8u&&faults>0u&&faults+unreached==8u;
}
}


namespace mlineUnusedOffsetControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
using Offsets=std::array<double,2>;
const Offsets original{{.5,-.25}};
bool equal(double a,double b){return mlineStyleBodyTransactionControls::sameDoubleRepresentation(a,b);}
std::vector<std::size_t> slots(const DRW_RawDxfObject& raw) {
    std::vector<std::size_t> found;unsigned depth=0u;bool body=false;
    for(std::size_t i=0u;i<raw.groups.size();++i) {
        const auto& field=raw.groups[i];if(field.code()==102){if(!field.content.s)throw std::runtime_error("offset application marker");
            if(*field.content.s=="}"){if(!depth)throw std::runtime_error("offset application depth");--depth;}else ++depth;continue;}
        if(depth)continue;if(field.code()==100){body=field.content.s&&*field.content.s=="AcDbMlineStyle";continue;}
        if(body&&field.code()==49)found.push_back(i);
    }
    if(depth)throw std::runtime_error("offset application boundary");return found;
}
void rawOffset(DRW_RawDxfObject& raw,std::size_t element,double value) {
    const auto found=slots(raw);if(element>=found.size())throw std::runtime_error("offset tuple missing");
    raw.groups[found[element]]=DRW_Variant(49,value);if(raw.hasRawValues)raw.rawValues[found[element]]=std::to_string(value);
}
void rawOffset(dx_data& data,std::uint32_t handle,std::size_t element,double value){rawOffset(mlineRetargetControls::raw(data,handle),element,value);}
bool literal(const std::filesystem::path& path,bool binary,const std::string& name,const std::vector<double>& wanted) {
    unsigned records=0u;for(const auto& row:mlineStyleAuthorityControls::records(path,binary))if(row.type=="MLINESTYLE") {
        bool selected=false,body=false;unsigned depth=0u;std::vector<double> actual;unsigned counts=0u;std::size_t declared=0u;
        for(const auto& field:row.fields) {
            if(field.first==102){if(field.second=="}"){if(!depth)return false;--depth;}else ++depth;continue;}
            if(depth)continue;if(field.first==100){body=field.second=="AcDbMlineStyle";continue;}
            if(body&&field.first==2)selected=field.second==name;
            if(body&&field.first==71){declared=std::stoul(field.second);++counts;}
            if(body&&field.first==49)actual.push_back(std::stod(field.second));
        }
        if(selected){if(depth||counts!=1u||declared!=wanted.size()||actual.size()!=wanted.size())return false;
            for(std::size_t i=0u;i<wanted.size();++i)if(!equal(actual[i],wanted[i]))return false;++records;}
    }
    return records==1u;
}
bool proof(const std::filesystem::path& path,bool binary,const Offsets& wanted,bool application=false,unsigned consumerMask=0u,const Offsets& old=original) {
    if(!mlineRetargetControls::proof(path,binary,consumerMask,old,wanted,application)
        ||!literal(path,binary,"RETARGET_BODY",{wanted[0],wanted[1]})||!literal(path,binary,"OLD_BODY_NAME",{old[0],old[1]}))return false;
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false))return false;unsigned matched=0u;
    for(const auto& value:data.mLineStyles) {
        const auto* expected=value.name=="RETARGET_BODY"?&wanted:value.name=="OLD_BODY_NAME"?&old:nullptr;
        if(!expected||value.elements.size()!=2u)return false;
        for(unsigned i=0u;i<2u;++i)if(!equal(value.elements[i].offset,(*expected)[i]))return false;++matched;
    }
    return matched==2u;
}
Tags recipe(bool binary,bool application=false,unsigned consumers=0u) {
    auto fields=mlineRetargetControls::recipe(binary);
    if(consumers){bool mline=false;unsigned which=0u;
        for(auto& field:fields){if(field.first==0)mline=field.second=="MLINE";if(mline&&field.first==5)which=field.second=="D100"?1u:field.second=="D101"?2u:0u;
            if(mline&&field.first==340&&(consumers&which))field.second="D2";}}
    if(application) {
        bool selected=false,element=false;unsigned removed=0u;
        for(auto it=fields.begin();it!=fields.end();) {
            if(it->first==0){selected=false;element=false;}if(*it==std::make_pair(5,std::string("D2")))selected=true;
            if(selected&&it->first==49)element=true;
            if(selected&&!element&&(it->first==3||it->first==62)){it=fields.erase(it);++removed;}else ++it;
        }
        if(removed!=2u)throw std::runtime_error("offset insertion source headers");selected=false;
        for(auto it=fields.begin();it!=fields.end();++it){if(it->first==0)selected=false;if(*it==std::make_pair(5,std::string("D2")))selected=true;
            if(selected&&it->first==49){fields.insert(it+1,{{102,"{OFFSET_META"},{49,"123.5"},{102,"}"}});return fields;}}
        throw std::runtime_error("offset application source tuple");
    }
    return fields;
}
bool peer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary,std::string_view mode) {
    if(mode!="typed"&&mode!="raw"&&mode!="both")return false;dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;
    DRW_MLineStyle* selected=nullptr;for(const auto& dictionary:data.dictionaries)for(const auto& entry:dictionary.m_entries)if(entry.m_name=="PeerRetarget")
        for(auto& value:data.mLineStyles)if(value.handle==entry.m_handle&&value.parentHandle==dictionary.handle){if(selected)return false;selected=&value;}
    if(!selected||selected->elements.size()!=2u||selected->elements[0].offset!=1.25||selected->elements[1].offset!=-.75)return false;
    unsigned consumers=0u;const auto check=[&](const dx_ifaceBlock* block){if(block)for(const auto* entity:block->ent)if(const auto* value=dynamic_cast<const DRW_MLine*>(entity)){
        if(value->styleHandle==selected->handle)return false;++consumers;}return true;};
    if(!check(data.mBlock))return false;for(const auto* block:data.blocks)if(!check(block))return false;if(consumers!=2u)return false;
    if(mode=="typed"||mode=="both")selected->elements[0].offset=1.75;
    if(mode=="raw")rawOffset(data,selected->handle,0u,1.75);if(mode=="both")rawOffset(data,selected->handle,1u,-1.25);
    return adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);const std::string bytes((std::istreambuf_iterator<char>(input)),{});
        std::size_t begin=0u,end=0u;for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==0&&fields[i].text=="SECTION"&&fields[i+1u].text=="OBJECTS"){
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;}
        if(end<=begin)return false;bool selected=false;std::vector<std::size_t> offsets;
        for(std::size_t i=0u;i<fields.size();++i){if(fields[i].code==0)selected=false;
            if(fields[i].code==2&&fields[i].text=="RETARGET_BODY"&&fields[i].begin>=begin&&fields[i].begin<end)selected=true;
            if(selected&&fields[i].code==49)offsets.push_back(i);}
        if(offsets.size()!=2u)return false;const auto body=bytes.substr(begin,end-begin);
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};if(!A::mlineStylesReplay(*this,view))return false;
        for(unsigned mode=0u;mode<3u;++mode) {
            auto changed=body;
            if(mode<2u){const auto& field=fields[offsets[mode]];std::ostringstream output(std::ios::out|std::ios::binary);
                std::unique_ptr<dxfWriter> writer=binary?std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output)):std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
                writer->setVersion("AC1027",true);if(!writer->writeDouble(49,mode==0u?0.0:-.5)||writer->hasWriteError())return false;
                changed.replace(field.begin-begin,field.end-field.begin,output.str());
            } else {const auto& a=fields[offsets[0]];const auto& b=fields[offsets[1]];
                const auto first=body.substr(a.begin-begin,a.end-a.begin),last=body.substr(b.begin-begin,b.end-b.begin);
                changed.replace(b.begin-begin,b.end-b.begin,first);changed.replace(a.begin-begin,a.end-a.begin,last);}
            auto bad=view;bad.bytes=changed;if(A::mlineStylesReplay(*this,bad)||!A::mlineStylesReplay(*this,view))return false;++corruptions;
        }
        return corruptions==3u&&dx_iface::finalizeDxfWrite();
    }
};
// The selected count edit is a single complete typed tuple appended to an
// unused style. Compare physical tuple ordering and identities before any
// reader can synthesize a default record.
bool appendProof(const std::filesystem::path& path,bool binary,bool empty=false,bool removed=false,bool first=false,bool multi=false,bool originalByLayer=false,bool tailRemoved=false,const std::vector<DRW_MLineElement>* expected=nullptr) {
    using Row=mlineStyleAuthorityControls::Row;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto fields=[](const Row& row,int code) {
        std::vector<std::string> out;
        for(const auto& field:row.fields)if(field.first==code)out.push_back(field.second);
        return out;
    };
    std::map<std::string,const Row*> ids;const Row* root=nullptr;
    const Row* changed=nullptr;const Row* originalStyle=nullptr;
    for(const auto& row:rows) {
        if(!row.id.empty()&&!ids.emplace(row.id,&row).second)return false;
        if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
        if(row.type!="MLINESTYLE")continue;
        if(fields(row,2)==std::vector<std::string>{"RETARGET_BODY"}){if(changed)return false;changed=&row;}
        if(fields(row,2)==std::vector<std::string>{"OLD_BODY_NAME"}){if(originalStyle)return false;originalStyle=&row;}
    }
    const auto entry=[&](const Row& row,const std::string& key)->const Row* {
        const Row* out=nullptr;
        for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,key)) {
            const auto item=ids.find(row.fields[i+1u].second);
            if(out||row.fields[i+1u].first!=350||item==ids.end())return nullptr;out=item->second;
        }
        return out;
    };
    if(!root||!changed||!originalStyle)return false;
    const auto* owner=entry(*root,"ACAD_MLINESTYLE");
    if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id
        ||changed->owner!=owner->id||originalStyle->owner!=owner->id
        ||entry(*owner,"RETARGET_STYLE")!=changed||entry(*owner,"EFFECTIVE_STYLE")!=originalStyle)
        return false;
    std::vector<std::pair<int,std::string>> tuples;bool body=false,started=false;
    unsigned depth=0u,count=0u;
    for(const auto& field:changed->fields) {
        if(field.first==102){if(field.second=="}"){if(!depth)return false;--depth;}else ++depth;continue;}
        if(depth)continue;if(field.first==100){body=field.second=="AcDbMlineStyle";continue;}
        if(!body)continue;
        if(field.first==71){if(std::stoi(field.second)!=(expected?expected->size():removed?1u:tailRemoved?2u:multi?4u:3u))return false;++count;}
        if(field.first==49)started=true;
        if(started&&(field.first==49||field.first==62||field.first==6))tuples.push_back(field);
    }
    std::vector<double> offsets=removed?std::vector<double>{first?-.25:.5}:tailRemoved?std::vector<double>{.5,-.25}:multi?std::vector<double>{.5,-.25,.875,1.5}:std::vector<double>{.5,-.25,.875};
    std::vector<int> colors=removed?std::vector<int>{first?7:5}:tailRemoved?std::vector<int>{5,7}:multi?std::vector<int>{5,7,4,2}:std::vector<int>{5,7,4};
    std::vector<std::string> types=removed?std::vector<std::string>{first?"Continuous":"ByLayer"}:tailRemoved?std::vector<std::string>{"ByLayer",originalByLayer?"ByLayer":"Continuous"}:multi?std::vector<std::string>{"ByLayer",originalByLayer?"ByLayer":"Continuous","ByLayer","Continuous"}:std::vector<std::string>{"ByLayer","Continuous","ByLayer"};
    if(expected) {
        offsets.clear();colors.clear();types.clear();offsets.reserve(expected->size());colors.reserve(expected->size());types.reserve(expected->size());
        for(const auto& element:*expected){offsets.push_back(element.offset);colors.push_back(element.color);types.push_back(element.linetype);}
    }
    if(count!=1u||tuples.size()!=3u*offsets.size())return false;
    for(std::size_t i=0u;i<offsets.size();++i)
        if(tuples[3u*i].first!=49||!equal(std::stod(tuples[3u*i].second),offsets[i])
            ||tuples[3u*i+1u].first!=62||std::stoi(tuples[3u*i+1u].second)!=colors[i]
            ||tuples[3u*i+2u]!=std::make_pair(6,types[i]))return false;
    for(const auto& name:{std::string("ByLayer"),std::string("Continuous")}) {
        const Row* provider=nullptr;
        for(const auto& row:rows)if(row.type=="LTYPE"&&fields(row,2)==std::vector<std::string>{name}){
            if(provider)return false;provider=&row;
        }
        if(!provider||provider->section!="TABLES"||provider->id.empty())return false;
        const auto table=ids.find(provider->owner);
        if(table==ids.end()||table->second->type!="TABLE"
            ||fields(*table->second,2)!=std::vector<std::string>{"LTYPE"})return false;
    }
    unsigned model=0u,block=0u;
    for(const auto& row:rows)if(row.type=="MLINE") {
        if(fields(row,340)!=std::vector<std::string>{originalStyle->id}
            ||fields(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"})return false;
        const auto ownerRow=ids.find(row.owner);if(ownerRow==ids.end()||ownerRow->second->type!="BLOCK_RECORD")return false;
        const auto names=fields(*ownerRow->second,2);
        if(row.section=="ENTITIES"&&names==std::vector<std::string>{"*Model_Space"})++model;
        else if(row.section=="BLOCKS"&&names==std::vector<std::string>{"AuthorityBlock"})++block;
        else return false;
    }
    if(empty ? (model!=0u||block!=0u) : (model!=1u||block!=1u))return false;
    dx_iface reader;dx_data data;
    if(!reader.fileImport(path.string(),&data,false))return false;
    unsigned found=0u;
    for(const auto& value:data.mLineStyles)if(value.name=="RETARGET_BODY") {
        if(value.elements.size()!=offsets.size())return false;
        for(std::size_t i=0u;i<offsets.size();++i)
            if(!equal(value.elements[i].offset,offsets[i])||value.elements[i].color!=colors[i]
                ||value.elements[i].linetype!=types[i])return false;
        ++found;
    }
    const auto consumers=mlineStyleAuthorityControls::consumers(data);
    if(found!=1u)return false;
    if(empty)return consumers.empty();
    return consumers.size()==2u&&mlineStyleAuthorityControls::geometry(*consumers[0],1)
        &&mlineStyleAuthorityControls::geometry(*consumers[1],4);
}
Tags noConsumers(bool binary) {
    auto fields=recipe(binary);
    for(std::size_t i=0u;i<fields.size();) {
        if(fields[i]!=std::make_pair(0,std::string("MLINE"))){++i;continue;}
        auto end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),fields.begin()+static_cast<std::ptrdiff_t>(end));
    }
    return fields;
}
struct InjectedMLine:dx_iface {
    DRW_MLine injected;bool block=false,active=true,reached=false,written=false;
    void inject() { reached=true;injected.styleHandle=0xD2u;written=dxfW->writeMLine(&injected); }
    void writeBlocks()override {dx_iface::writeBlocks();if(active&&block)inject();}
    void writeEntities()override {dx_iface::writeEntities();if(active&&!block)inject();}
};
bool appendControls(const std::filesystem::path& dir) {
    const auto input=dir/"mline-append-input.dxf",output=dir/"mline-append-output.dxf";
    unsigned profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u,detached=0u,evidence=0u,empty=0u,injected=0u,boundary=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE append line="<<line<<" profiles="<<profiles
        <<" readbacks="<<readbacks<<" refusals="<<refusals<<" late="<<late<<'\n';return false;};
    const auto append=[](dx_data& data) {
        auto& value=mlineRetargetControls::style(data,0xD2u);
        auto element=value.elements.front();element.offset=.875;element.color=4;
        value.elements.push_back(element);
    };
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot caller(data);
        const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true);
        const bool bound=exported&&A::mlineRetargetProofBound(adapter,0u);
        const bool outputMatched=exported&&appendProof(output,binary);
        const bool callerUnchanged=caller.same(data);
        if(!exported||!bound||!outputMatched||!callerUnchanged) {
            std::cerr<<"MLINE append sourceBinary="<<sourceBinary<<" binary="<<binary
                <<" exported="<<exported<<" bound="<<bound<<" outputMatched="<<outputMatched
                <<" callerUnchanged="<<callerUnchanged<<" evidence="<<dir<<'\n';
            return fail(__LINE__);
        }
        ++profiles;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<5u;++kind) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot correct(data);
        auto& target=mlineRetargetControls::style(data,0xD2u);
        if(kind==0u)target.elements.back().offset=std::numeric_limits<double>::quiet_NaN();
        if(kind==1u)target.elements.back().linetype="MISSING_LTYPE";
        if(kind==2u)mlineRetargetControls::rawValue(data,0xD2u,71,"3");
        if(kind==3u)mlineRetargetControls::request(data,1u);
        if(kind==4u)mlineRetargetControls::request(data,2u);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary)||!correct.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot caller(data);
        bool hit=false;adapter.change=[&]{hit=true;mlineRetargetControls::style(data,0xD2u).elements.back().offset+=.125;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary)||!caller.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    // Preserve the detached pointer ownership and original list ordering even
    // if an assertion fails; removing a live callback must not erase the
    // original physical source from the consumer census.
    struct RestoreList {
        dx_ifaceBlock* block;
        std::list<DRW_Entity*> original;
        explicit RestoreList(dx_ifaceBlock* value):block(value),original(value->ent) {}
        void restore() noexcept {if(block){block->ent.swap(original);block=nullptr;}}
        ~RestoreList(){restore();}
    };
    for(bool binary:{false,true})for(unsigned mask=1u;mask<=3u;++mask) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot correct(data);
        dx_ifaceBlock* block=nullptr;
        for(auto* candidate:data.blocks)if(candidate)
            for(const auto* entity:candidate->ent)if(dynamic_cast<const DRW_MLine*>(entity)) {
                if(block&&block!=candidate)return fail(__LINE__);block=candidate;
            }
        if(!data.mBlock||!block)return fail(__LINE__);
        RestoreList model(data.mBlock),named(block);
        const auto detach=[](dx_ifaceBlock* value) {
            const auto before=value->ent.size();
            value->ent.remove_if([](const DRW_Entity* entity){return dynamic_cast<const DRW_MLine*>(entity)!=nullptr;});
            return before==value->ent.size()+1u;
        };
        if(((mask&1u)&&!detach(data.mBlock))||((mask&2u)&&!detach(block)))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        model.restore();named.restore();if(!refused||!correct.same(data))return fail(__LINE__);
        ++detached;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary)||!correct.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true})for(bool block:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        append(data);const mlineRetargetControls::Snapshot caller(data);
        auto restore=A::removeMLineConsumerEvidence(data,block);if(!restore)return fail(__LINE__);
        sentinel(output);const bool refused=!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            &&dictionaryVarTransactionControls::keptWithoutTemporary(output)&&caller.same(data);
        restore();if(!refused)return fail(__LINE__);++evidence;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!appendProof(output,binary)||!caller.same(data))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface sourceReader;dx_data source;
        if(!write(input,recipe(binary),binary,"AC1027")||!sourceReader.fileImport(input.string(),&source,false))return fail(__LINE__);
        const auto consumers=mlineStyleAuthorityControls::consumers(source);
        if(consumers.size()!=2u)return fail(__LINE__);
        DRW_MLine injectedModel=*consumers.front();
        const auto fields=noConsumers(binary);
        if(std::any_of(fields.begin(),fields.end(),[](const auto& field){return field==std::make_pair(0,std::string("MLINE"));})
            ||!write(input,fields,binary,"AC1027"))return fail(__LINE__);
        for(bool block:{false,true}) {
            InjectedMLine adapter;adapter.block=block;adapter.injected=injectedModel;dx_data data;
            if(!adapter.fileImport(input.string(),&data,false)||!mlineStyleAuthorityControls::consumers(data).empty())return fail(__LINE__);
            append(data);const mlineRetargetControls::Snapshot caller(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!adapter.reached||!adapter.written||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!caller.same(data))return fail(__LINE__);
            ++injected;adapter.active=false;
            const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true);
            const bool matched=exported&&appendProof(output,binary,true);
            const bool unchanged=caller.same(data);
            if(!exported||!matched||!unchanged){std::cerr<<"MLINE empty retry binary="<<binary
                <<" block="<<block<<" exported="<<exported<<" matched="<<matched
                <<" unchanged="<<unchanged<<" evidence="<<dir<<'\n';return fail(__LINE__);}
            ++empty;++readbacks;++retries;
        }
    }
    // A count of 255 is the maximum admitted DXF profile; append at 254,
    // then try 256 on a separate original and require an unchanged retry.
    for(bool binary:{false,true})for(unsigned count:{254u,255u}) {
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
        for(unsigned i=0u;i<count;++i) {
            const double offset=static_cast<double>(i)/16;expected.push_back(offset);
            tuples.insert(tuples.end(),{{49,std::to_string(offset)},{62,std::to_string(i%7u+1u)},{6,i%2u?"Continuous":"ByLayer"}});
        }
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(first),tuples.begin(),tuples.end());
        dx_iface adapter;dx_data data;
        if(!write(input,fields,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!mlineStyleAuthorityControls::consumers(data).empty()
            ||mlineRetargetControls::style(data,0xD2u).elements.size()!=count)return fail(__LINE__);
        const mlineRetargetControls::Snapshot before(data);append(data);const mlineRetargetControls::Snapshot caller(data);
        if(count==254u) {
            expected.push_back(.875);
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!literal(output,binary,"RETARGET_BODY",expected)||!caller.same(data))return fail(__LINE__);
            dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false))return fail(__LINE__);
            unsigned found=0u;for(const auto& value:actual.mLineStyles)if(value.name=="RETARGET_BODY") {
                if(value.elements.size()!=255u)return fail(__LINE__);
                for(unsigned i=0u;i<count;++i)if(!equal(value.elements[i].offset,expected[i])
                    ||value.elements[i].color!=static_cast<int>(i%7u+1u)
                    ||value.elements[i].linetype!=(i%2u?"Continuous":"ByLayer"))return fail(__LINE__);
                if(!equal(value.elements.back().offset,.875)||value.elements.back().color!=4
                    ||value.elements.back().linetype!="ByLayer")return fail(__LINE__);++found;
            }
            if(found!=1u||!mlineStyleAuthorityControls::consumers(actual).empty())return fail(__LINE__);
            ++boundary;++readbacks;
        } else {
            sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
            before.restore(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!literal(output,binary,"RETARGET_BODY",expected)||!before.same(data))return fail(__LINE__);
            ++boundary;++readbacks;++retries;
        }
    }
    std::cout<<"MLINE unused append profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; detached="<<detached
        <<"; evidence="<<evidence<<"; empty="<<empty<<"; injected="<<injected
        <<"; boundary="<<boundary<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==40u&&refusals==10u&&late==8u&&detached==6u&&evidence==4u
        &&empty==4u&&injected==4u&&boundary==4u&&retries==34u;
}
}
}

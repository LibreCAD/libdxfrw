namespace {
namespace mlineStyleBodyTransactionControls {
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});std::size_t begin=0u,end=0u;
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].text=="SECTION"&&fields[i+1u].text=="OBJECTS") {
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
        }
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);
        std::size_t dictionaryBegin=0u,dictionaryEnd=0u;
        for(std::size_t i=0u;i<fields.size();++i)if(fields[i].code==0&&fields[i].text=="DICTIONARY"&&fields[i].begin>=begin&&fields[i].begin<end) {
            auto stop=i+1u;while(stop<fields.size()&&fields[stop].code!=0)++stop;bool ownsStyle=false;
            for(auto j=i+1u;j<stop;++j)if(fields[j].code==3&&fields[j].text=="BODY_STYLE")ownsStyle=true;
            if(ownsStyle){if(dictionaryEnd)return false;dictionaryBegin=fields[i].begin;dictionaryEnd=stop<fields.size()?fields[stop].begin:end;}
        }
        if(!dictionaryEnd)return false;
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        const auto refused=[&](const std::string& changed){auto bad=view;bad.bytes=changed;return !A::mlineStylesReplay(*this,bad)&&A::mlineStylesReplay(*this,view);};
        if(!A::mlineStylesReplay(*this,view))return false;bool selected=false;
        for(const auto& field:fields) {
            if(field.code==0)selected=field.text=="MLINESTYLE";
            const bool ownerField=field.begin>=dictionaryBegin&&field.begin<dictionaryEnd
                &&(field.code==3||field.code==350||field.code==360||field.code==280||field.code==281||field.code==330);
            if((!selected&&!ownerField)||field.begin<begin||field.begin>=end)continue;
            auto changed=body;auto at=field.value-begin;
            if(binary)changed.at(at)^=1;
            else{while(changed.at(at)==' '||changed.at(at)=='\t')++at;
                changed.at(at)=ownerField&&(field.code==280||field.code==281)
                    ?(changed.at(at)=='0'?'1':'0'):(changed.at(at)=='F'?'E':'F');}
            if(!refused(changed))return false;++corruptions;
            if(ownerField&&(field.code==350||field.code==360)) {
                // A valid handle with the wrong hard/soft role must also fail.
                changed=body;const int other=field.code==350?360:350;at=field.begin-begin;
                if(binary){changed.at(at)=static_cast<char>(other&255);changed.at(at+1u)=static_cast<char>((other>>8)&255);}
                else{while(changed.at(at)==' '||changed.at(at)=='\t')++at;changed.replace(at,3u,std::to_string(other));}
                if(!refused(changed))return false;++corruptions;
            }
        }
        return dx_iface::finalizeDxfWrite();
    }
};
template <typename Fail>
bool verifyAciColorTransactions(
        const std::filesystem::path& dir, const std::filesystem::path& input,
        const std::filesystem::path& output, const Fail& fail,
        std::size_t& readbacks, std::size_t& refusals, std::size_t& retries,
        std::size_t& aciProfiles, std::size_t& aciReadbacks,
        std::size_t& aciConflicts, std::size_t& aciInvalid,
        std::size_t& aciCallbacks, std::size_t& aciInsertions,
        std::size_t& aciScopes, std::size_t& aciCorruptions) {
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe("AC1027",sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        const auto reset=[&]{data.mLineStyles=typed;data.rawNamedResourceObjects=raws;};
        const auto check=[&](const AciColors& wanted) {
            const AciColors caller{{data.mLineStyles.front().elements[0].color,data.mLineStyles.front().elements[1].color}};
            const auto before=raw(data);
            const bool good=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                &&aciProof(output,binary,wanted)&&modelValues(data,initialDescription,90,90,.5,0,256,caller)
                &&aciRawUnchanged(before,raw(data));
            if(good){++readbacks;++aciReadbacks;}return good;
        };
        for(unsigned element=0u;element<2u;++element) {
            reset();AciColors wanted{{1,3}};wanted[element]=5+static_cast<int>(element);
            data.mLineStyles.front().elements[element].color=wanted[element];if(!check(wanted))return fail(__LINE__);
            reset();wanted={{1,3}};wanted[element]=7+static_cast<int>(element);rawElementColor(data,element,wanted[element]);
            if(!check(wanted))return fail(__LINE__);
            reset();wanted={{1,3}};wanted[element]=9+static_cast<int>(element);rawElementColor(data,element,wanted[element]);
            data.mLineStyles.front().elements[element].color=wanted[element];if(!check(wanted))return fail(__LINE__);
        }
        reset();data.mLineStyles.front().elements[0].color=5;rawElementColor(data,1u,6);if(!check({{5,6}}))return fail(__LINE__);
        reset();data.mLineStyles.front().elements[0].color=0;data.mLineStyles.front().elements[1].color=256;
        if(!check({{0,256}}))return fail(__LINE__);
        reset();rawElementColor(data,0u,256);rawElementColor(data,1u,0);if(!check({{256,0}}))return fail(__LINE__);
        for(unsigned element=0u;element<2u;++element) {
            reset();data.mLineStyles.front().elements[element].color=5;rawElementColor(data,element,6);
            const auto before=raw(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!aciRawUnchanged(before,raw(data))
                ||data.mLineStyles.front().elements[element].color!=5)return fail(__LINE__);++aciConflicts;++refusals;
            data.mLineStyles.front().elements[element].color=6;AciColors wanted{{1,3}};wanted[element]=6;
            if(!check(wanted))return fail(__LINE__);++retries;
        }
        for(unsigned element=0u;element<2u;++element)for(int invalid:{-1,257})for(bool rawEdit:{false,true}) {
            reset();if(rawEdit)rawElementColor(data,element,invalid);else data.mLineStyles.front().elements[element].color=invalid;
            const AciColors caller{{data.mLineStyles.front().elements[0].color,data.mLineStyles.front().elements[1].color}};
            const auto before=raw(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!aciRawUnchanged(before,raw(data))
                ||!modelValues(data,initialDescription,90,90,.5,0,256,caller))return fail(__LINE__);++aciInvalid;++refusals;
            reset();if(!check({{1,3}}))return fail(__LINE__);++retries;
        }
        ++aciProfiles;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned element=0u;element<2u;++element)for(bool rawEdit:{false,true}) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].color=0;rawElementColor(data,1u,256);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        adapter.change=[&]{if(rawEdit)rawElementColor(data,element,11);else data.mLineStyles.front().elements[element].color=12;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++aciCallbacks;
        adapter.active=false;data.mLineStyles=typed;data.rawNamedResourceObjects=raws;const auto before=raw(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!aciProof(output,binary,{{0,256}})
            ||!modelValues(data,initialDescription,90,90,.5,0,256,{{0,3}})||!aciRawUnchanged(before,raw(data)))return fail(__LINE__);
        ++readbacks;++aciReadbacks;++retries;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe("AC1027",sourceBinary,true,true,13u),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().fillColor=6;data.mLineStyles.front().elements[0].color=0;rawElementColor(data,1u,256);
        data.mLineStyles.front().description=editedDescription;const auto before=raw(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!aciProof(output,binary,{{0,256}},editedDescription,6)
            ||!modelValues(data,editedDescription,90,90,.5,0,6,{{0,3}})||!aciRawUnchanged(before,raw(data)))return fail(__LINE__);
        ++readbacks;++aciReadbacks;++aciInsertions;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,aciScopedRecipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().elements[0].color=0;rawElementColor(data,1u,256);const auto before=raw(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!aciLiteral(output,binary,{{0,256}})
            ||!values(output,initialDescription,90,90,.5,0,256,{{0,256}})||!aciOpaque(output,binary)
            ||!modelValues(data,initialDescription,90,90,.5,0,256,{{0,3}})||!aciRawUnchanged(before,raw(data)))return fail(__LINE__);
        ++readbacks;++aciReadbacks;++aciScopes;
        AciReplay replay;replay.binary=binary;replay.previous=dir/(binary?"aci-proof-bin.dxf":"aci-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!aciLiteral(output,binary,{{0,256}})||!values(output,initialDescription,90,90,.5,0,256,{{0,256}})
            ||!aciOpaque(output,binary)||!aciRawUnchanged(before,raw(data)))return fail(__LINE__);
        aciCorruptions+=replay.corruptions;++readbacks;++aciReadbacks;
    }
    return true;
}

bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,callbacks=0u,presence=0u,prepFaults=0u,lengthRefusals=0u,lengthBoundaries=0u,unsupported=0u,scopeControls=0u,encodingRefusals=0u,corruptions=0u,geometryGuards=0u,scalarReadbacks=0u,scalarConflicts=0u,scalarPresence=0u,invalidScalars=0u,signedZeros=0u;
    std::size_t textProfiles=0u,textReadbacks=0u,textInsertions=0u,textCallbacks=0u,textShadows=0u,textSpellings=0u,textAppScopes=0u,textLateNames=0u;
    std::size_t aciProfiles=0u,aciReadbacks=0u,aciConflicts=0u,aciInvalid=0u,aciCallbacks=0u,aciInsertions=0u,aciScopes=0u,aciTransports=0u,aciCorruptions=0u,aciBoundary=0u;
    const auto fail=[&](int line){materialAllocationCountdown=-1;std::cerr<<"MLINESTYLE transaction line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks<<" refusals="<<refusals<<'\n';return false;};
    if(!mlineUnusedOffsetControls::run(dir))return fail(__LINE__);
    if(!mlineRetargetControls::run(dir))return fail(__LINE__);
    if(!mlineLtypeDefaultFlagControls::run(dir))return fail(__LINE__);
    if(!mlineLtypeEditControls::run(dir))return fail(__LINE__);
    if(!verifyAciColorTransactions(dir,input,output,fail,readbacks,refusals,retries,
            aciProfiles,aciReadbacks,aciConflicts,aciInvalid,aciCallbacks,
            aciInsertions,aciScopes,aciCorruptions))return false;
    for(bool binary:{false,true})for(int transported:{-1,257}) {
        auto fields=recipe("AC1027",binary);bool style=false,first=false;unsigned offsets=0u;
        for(auto& field:fields) {
            if(field.first==0)style=field.second=="MLINESTYLE";
            if(style&&field.first==49)++offsets;
            if(style&&offsets==1u&&field.first==62){field.second=std::to_string(transported);first=true;}
        }
        if(!first)return fail(__LINE__);dx_iface adapter;dx_data data;
        if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto before=raw(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!aciProof(output,binary,{{transported,3}})
            ||!modelValues(data,initialDescription,90,90,.5,0,256,{{transported,3}})||!aciRawUnchanged(before,raw(data)))return fail(__LINE__);
        ++readbacks;++aciReadbacks;data.mLineStyles.front().elements[0].color=5;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!aciProof(output,binary,{{5,3}})
            ||!modelValues(data,initialDescription,90,90,.5,0,256,{{5,3}})||!aciRawUnchanged(before,raw(data)))return fail(__LINE__);
        ++readbacks;++aciReadbacks;++aciTransports;
    }
    {
        auto fields=recipe("AC1027",false);const auto count=std::find(fields.begin(),fields.end(),std::make_pair(71,std::string("2")));
        const auto tail=std::find(fields.begin(),fields.end(),std::make_pair(301,std::string("opaque-mline-tail")));
        if(count==fields.end()||tail==fields.end()||tail<=count)return fail(__LINE__);
        const auto at=static_cast<std::size_t>(count-fields.begin());fields.erase(count+1,tail);fields[at].second="255";Tags tuples;
        for(unsigned i=0u;i<255u;++i)tuples.insert(tuples.end(),{{49,std::to_string(double(i)/16.0)},
            {62,i==254u?"3":"1"},{6,i==254u?"Continuous":"ByLayer"}});
        fields.insert(fields.begin()+at+1u,tuples.begin(),tuples.end());dx_iface adapter;dx_data data;
        if(!write(input,fields,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=255u)return fail(__LINE__);
        data.mLineStyles.front().elements.back().color=256;const auto before=raw(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)||!aciRawUnchanged(before,raw(data)))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||actual.mLineStyles.size()!=1u)return fail(__LINE__);
        const auto& value=actual.mLineStyles.front();
        if(value.fillColor!=256||value.elements.size()!=255u||data.mLineStyles.front().elements.back().color!=256)return fail(__LINE__);
        for(unsigned i=0u;i<255u;++i)if(value.elements[i].offset!=double(i)/16.0
            ||value.elements[i].color!=(i==254u?256:1)||value.elements[i].linetype!=(i==254u?"Continuous":"ByLayer"))return fail(__LINE__);
        unsigned colors=0u;bool selected=false;
        for(const auto& field:materialBodyControls::physicalTags(output,false)) {
            if(field.first==0)selected=field.second=="MLINESTYLE";
            if(selected&&field.first==62){std::int64_t color=0;
                if(!dx_raster_output::integer(field.second,color)||color!=((colors==0u||colors==255u)?256:1))return fail(__LINE__);++colors;}
        }
        if(colors!=256u)return fail(__LINE__);++readbacks;++aciReadbacks;++aciBoundary;
    }
    for(const std::string version:{"AC1015","AC1027"})for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        const auto v=version=="AC1015"?DRW::AC1015:DRW::AC1027;dx_iface adapter;dx_data data;
        if(!write(input,recipe(version,sourceBinary),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u)return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        const auto reset=[&]{data.mLineStyles=typed;data.rawNamedResourceObjects=raws;};
        const auto check=[&](const std::string& description,double start=90.0,const std::string& opaque="opaque-mline-tail") {
            const bool good=adapter.fileExport(output.string(),v,binary,&data,false,true,dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless)
                &&proof(output,binary,version,description,true,start,true,opaque)&&values(output,description,start);if(good)++readbacks;return good;};
        if(!check(initialDescription))return fail(__LINE__);
        data.mLineStyles.front().description=editedDescription;if(!check(editedDescription))return fail(__LINE__);
        reset();rawValue(data,3,"raw description café",sourceBinary,version);if(!check("raw description café"))return fail(__LINE__);
        reset();rawValue(data,51,"45",sourceBinary,version);data.mLineStyles.front().description=editedDescription;if(!check(editedDescription,45))return fail(__LINE__);
        reset();rawValue(data,3,editedDescription,sourceBinary,version);data.mLineStyles.front().description=editedDescription;if(!check(editedDescription))return fail(__LINE__);
        reset();rawValue(data,301,"edited-opaque-tail",sourceBinary,version);data.mLineStyles.front().description=editedDescription;if(!check(editedDescription,90,"edited-opaque-tail"))return fail(__LINE__);
        const auto scalarCheck=[&](const Scalars& wanted,const std::string& description=editedDescription) {
            const bool good=adapter.fileExport(output.string(),v,binary,&data,false,true,dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless)
                &&scalarProof(output,binary,version,description,wanted);if(good){++readbacks;++scalarReadbacks;}return good;};
        reset();Scalars wanted{273,6,22.5,157.5};setScalars(data,wanted);data.mLineStyles.front().description=editedDescription;
        if(!scalarCheck(wanted))return fail(__LINE__);
        reset();rawValue(data,70,"273",sourceBinary,version);rawValue(data,62,"6",sourceBinary,version);rawValue(data,51,"22.5",sourceBinary,version);rawValue(data,52,"157.5",sourceBinary,version);
        data.mLineStyles.front().description=editedDescription;if(!scalarCheck(wanted))return fail(__LINE__);
        reset();rawValue(data,51,"22.5",sourceBinary,version);data.mLineStyles.front().description=editedDescription;
        data.mLineStyles.front().fillColor=6;data.mLineStyles.front().endAngle=157.5;wanted.flags=0;
        if(!scalarCheck(wanted))return fail(__LINE__);
        reset();wanted={273,6,22.5,157.5};setScalars(data,wanted);data.mLineStyles.front().description=editedDescription;
        rawValue(data,70,"273",sourceBinary,version);rawValue(data,62,"6",sourceBinary,version);rawValue(data,51,"22.5",sourceBinary,version);rawValue(data,52,"157.5",sourceBinary,version);
        if(!scalarCheck(wanted))return fail(__LINE__);
        for(unsigned kind=0u;kind<4u;++kind) {
            reset();Scalars corrected;data.mLineStyles.front().description=editedDescription;
            if(kind==0u){rawValue(data,70,"273",sourceBinary,version);data.mLineStyles.front().flags=274;corrected.flags=273;}
            if(kind==1u){rawValue(data,62,"6",sourceBinary,version);data.mLineStyles.front().fillColor=7;corrected.fill=6;}
            if(kind==2u){rawValue(data,51,"22.5",sourceBinary,version);data.mLineStyles.front().startAngle=45;corrected.start=22.5;}
            if(kind==3u){rawValue(data,52,"157.5",sourceBinary,version);data.mLineStyles.front().endAngle=135;corrected.end=157.5;}
            sentinel(output);if(adapter.fileExport(output.string(),v,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;++scalarConflicts;
            setScalars(data,corrected);if(!scalarCheck(corrected))return fail(__LINE__);++retries;
        }
        reset();rawValue(data,3,"raw conflict",sourceBinary,version);data.mLineStyles.front().description="typed conflict";sentinel(output);
        if(adapter.fileExport(output.string(),v,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;
        data.mLineStyles.front().description="raw conflict";if(!check("raw conflict"))return fail(__LINE__);++retries;
        for(int code:{2,6}) {
            reset();rawValue(data,code,code==2?"OTHER_STYLE":"Continuous",sourceBinary,version);
            if(code==6&&version=="AC1027") {
                if(!adapter.fileExport(output.string(),v,binary,&data,false,true)||!ltypeBasicProof(output,binary,{{"Continuous","Continuous"}}))return fail(__LINE__);++readbacks;
            } else {
                sentinel(output);if(adapter.fileExport(output.string(),v,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;
            }
            reset();if(!check(initialDescription))return fail(__LINE__);++retries;
        }
        ++profiles;
    }
    for(bool binary:{false,true})for(bool angles:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary,false,angles),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027","",false,90,angles)||!values(output,"",90,90))return fail(__LINE__);++readbacks;
        data.mLineStyles.front().description=editedDescription;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",editedDescription,true,90,angles)||!values(output,editedDescription,90,90))return fail(__LINE__);++readbacks;++presence;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<15u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;auto& value=data.mLineStyles.front();
        if(kind==0u)value.name="OTHER_STYLE";if(kind==1u)value.fillColor24=0x123456;if(kind==2u)value.fillColorMethod=1;if(kind==3u)value.fillColorFlags=1;
        if(kind==4u)value.fillColorName="Azure";if(kind==5u)value.fillColorBookName="Book";if(kind==6u)value.fillColorDwgIndex=1;
        if(kind==7u)value.elements.front().offset=.75;if(kind==8u)value.elements.front().color=5;if(kind==9u)value.elements.front().linetype="Continuous";
        if(kind==10u)value.elements.front().color24=0x123456;if(kind==11u)value.elements.front().linetypeHandle=0xEA09u;
        if(kind==12u)value.elements.push_back(value.elements.front());if(kind==13u)value.elements.erase(value.elements.begin());
        if(kind==14u)value.parentHandle=0xEA08u;
        if(kind==8u) {
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!aciProof(output,binary,{{5,3}}))return fail(__LINE__);
            ++readbacks;++aciReadbacks;
        } else if(kind==9u) {
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!ltypeBasicProof(output,binary,{{"Continuous","Continuous"}}))return fail(__LINE__);++readbacks;
        } else if(kind==7u) {
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!proof(output,binary,"AC1027",initialDescription,true,90,true,"opaque-mline-tail",.75)
                ||!values(output,initialDescription,90,90,.75))return fail(__LINE__);++readbacks;
        } else {
            sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;++unsupported;
        }
        data.mLineStyles=typed;data.rawNamedResourceObjects=raws;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",initialDescription)||!values(output,initialDescription))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<11u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        Scalars planned;if(kind==9u)planned.start=-0.0;if(kind==10u)planned.flags=65535;setScalars(data,planned);
        data.mLineStyles.front().description=editedDescription;const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;const auto dictionaries=data.dictionaries;
        auto page=data.headerC.vars.find("$DWGCODEPAGE");if(page==data.headerC.vars.end()||!page->second||!page->second->content.s)return fail(__LINE__);
        adapter.change=[&]{if(kind==0u)data.mLineStyles.front().description="late description";if(kind==1u)rawValue(data,3,"late raw",binary);
            if(kind==2u)data.mLineStyles.front().elements.front().offset=.75;if(kind==3u)data.dictionaries.front().m_entries.front().m_name="OTHER_STYLE";
            if(kind==4u)*page->second->content.s="ANSI_1251";
            if(kind==5u)data.mLineStyles.front().flags=273;if(kind==6u)data.mLineStyles.front().fillColor=6;
            if(kind==7u)data.mLineStyles.front().startAngle=22.5;if(kind==8u)data.mLineStyles.front().endAngle=157.5;
            if(kind==9u)data.mLineStyles.front().startAngle=0.0;if(kind==10u)data.mLineStyles.front().flags=-1;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.mLineStyles=typed;data.rawNamedResourceObjects=raws;data.dictionaries=dictionaries;*page->second->content.s="ANSI_1252";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!scalarProof(output,binary,"AC1027",editedDescription,planned))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().description=editedDescription;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);
        for(long offset:{0L,1L,4L,16L,64L,128L}) {
            sentinel(output);const auto before=materialFailedAllocations;const bool prepared=A::prepareMLineStyles(adapter,offset,binary);const bool injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);if(injected)++prepFaults;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",editedDescription)||!values(output,editedDescription))return fail(__LINE__);++readbacks;++retries;
        }
        std::string limitText;for(unsigned i=0u;i<255u;++i)limitText+="Ω";data.mLineStyles.front().description=limitText;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",limitText)||!values(output,limitText))return fail(__LINE__);++readbacks;++lengthBoundaries;
        data.mLineStyles.front().description+="Ω";sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++lengthRefusals;
        data.mLineStyles.front().description=editedDescription;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",editedDescription)||!values(output,editedDescription))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        auto fields=recipe("AC1027",binary);const auto where=std::find(fields.begin(),fields.end(),std::make_pair(301,std::string("opaque-mline-tail")));
        if(where==fields.end())return fail(__LINE__);fields.insert(where+1,{{100,"VendorMlineSuffix"},{301,"vendor-mline-tail"}});
        dx_iface adapter;dx_data data;if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().description=editedDescription;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!values(output,editedDescription))return fail(__LINE__);
        const auto emitted=materialBodyControls::physicalTags(output,binary);const auto suffix=std::find(emitted.begin(),emitted.end(),std::make_pair(100,std::string("VendorMlineSuffix")));
        if(suffix==emitted.end()||suffix+1==emitted.end()||*(suffix+1)!=std::make_pair(301,std::string("vendor-mline-tail")))return fail(__LINE__);++readbacks;++scopeControls;
        auto& body=raw(data);body.groups.emplace_back(3,UTF8STRING("shadow-description"));if(body.hasRawValues)body.rawValues.emplace_back("shadow-description");sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;++scopeControls;
        body.groups.pop_back();if(body.hasRawValues)body.rawValues.pop_back();
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!values(output,editedDescription))return fail(__LINE__);++readbacks;++retries;
    }
    // Legacy codepage bytes/CIF and modern UTF-8 have different wire rules.
    // Keep semantic names and targets fixed while changing only their encoding.
    for(const std::string version:{"AC1015","AC1027"})for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(int role:{2,6}) {
        const auto v=version=="AC1015"?DRW::AC1015:DRW::AC1027;
        const std::string name=role==2?"STYLE_caféΩ^A":"BODY_STYLE";
        const std::string linetype=role==6?"LTYPE_caféΩ^A":"Continuous";
        dx_iface adapter;dx_data data;
        if(!write(input,textRecipe(version,sourceBinary,role,role==2?name:linetype,0u),sourceBinary,version)
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto check=[&](const std::string& page,const std::string& description,const Scalars& scalars,unsigned mask) {
            const bool good=adapter.fileExport(output.string(),v,binary,&data,false,true,
                    dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless)
                &&textProof(output,binary,version,page,name,linetype,description,scalars,mask);
            if(good){++readbacks;++textReadbacks;}return good;
        };
        if(!check("ANSI_1252",initialDescription,Scalars{},0u))return fail(__LINE__);
        auto page=data.headerC.vars.find("$DWGCODEPAGE");
        if(page==data.headerC.vars.end()||!page->second||!page->second->content.s)return fail(__LINE__);
        *page->second->content.s="ANSI_1251";Scalars planned{273,6,22.5,157.5};setScalars(data,planned);
        data.mLineStyles.front().description=editedDescription;
        // All four scalar slots are absent at source; their insertion moves
        // both element6 roles and must not retarget any indexed text override.
        if(!check("ANSI_1251",editedDescription,planned,15u))return fail(__LINE__);++textInsertions;
        *page->second->content.s="ANSI_1252";
        if(!check("ANSI_1252",editedDescription,planned,15u))return fail(__LINE__);++textProfiles;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe("AC1015",binary),binary,"AC1015")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        rawValue(data,301,"opaque-café",binary,"AC1015");
        auto page=data.headerC.vars.find("$DWGCODEPAGE");
        if(page==data.headerC.vars.end()||!page->second||!page->second->content.s)return fail(__LINE__);
        *page->second->content.s="ANSI_1251";sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++encodingRefusals;
        *page->second->content.s="ANSI_1252";
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!values(output,initialDescription))return fail(__LINE__);
        unsigned opaque=0u;for(const auto& field:materialBodyControls::physicalTags(output,binary))
            if(field==std::make_pair(301,materialBodyControls::encodedText("opaque-café","AC1015",binary,"ANSI_1252")))++opaque;
        if(opaque!=1u)return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(int role:{2,6}) {
        const std::string marker="{MLINE_TEXT_SCOPE";
        const auto opaque=materialBodyControls::encodedText("opaque-app-café","AC1015",binary,"ANSI_1252");
        auto fields=recipe("AC1015",binary);
        const auto where=std::find(fields.begin(),fields.end(),std::make_pair(100,std::string("AcDbMlineStyle")));
        if(where==fields.end())return fail(__LINE__);
        fields.insert(where+1,{{102,marker},{role,opaque},{102,"}"}});
        dx_iface adapter;dx_data data;
        if(!write(input,fields,binary,"AC1015")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto unchanged=[&] {
            if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!values(output,initialDescription))return false;
            const auto emitted=materialBodyControls::physicalTags(output,binary);bool style=false;unsigned matches=0u;
            for(std::size_t i=0u;i<emitted.size();++i) {
                if(emitted[i].first==0)style=emitted[i].second=="MLINESTYLE";
                if(style&&emitted[i]==std::make_pair(102,marker)) {
                    if(i+2u>=emitted.size()||emitted[i+1u]!=std::make_pair(role,opaque)
                        ||emitted[i+2u]!=std::make_pair(102,std::string("}")))return false;
                    ++matches;
                }
            }
            if(matches!=1u)return false;++readbacks;return true;
        };
        // Same-page opaque application data must remain literal, even though
        // its numeric code is also used by a separately owned semantic field.
        if(!unchanged())return fail(__LINE__);
        auto page=data.headerC.vars.find("$DWGCODEPAGE");
        if(page==data.headerC.vars.end()||!page->second||!page->second->content.s)return fail(__LINE__);
        *page->second->content.s="ANSI_1251";sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++encodingRefusals;
        *page->second->content.s="ANSI_1252";
        if(!unchanged())return fail(__LINE__);++textAppScopes;++retries;
    }
    for(bool binary:{false,true}) {
        const std::string name="LATE_ПриветΩ^A";
        auto fields=textRecipe("AC1015",binary,2,name,0u);bool style=false;std::size_t nameIndex=fields.size();
        for(std::size_t i=0u;i<fields.size();++i) {
            if(fields[i].first==0)style=fields[i].second=="MLINESTYLE";
            if(style&&fields[i].first==2){if(nameIndex!=fields.size())return fail(__LINE__);nameIndex=i;}
        }
        if(nameIndex==fields.size())return fail(__LINE__);const auto nameField=fields[nameIndex];fields.erase(fields.begin()+nameIndex);
        const auto where=std::find(fields.begin(),fields.end(),std::make_pair(301,std::string("opaque-mline-tail")));
        if(where==fields.end())return fail(__LINE__);fields.insert(where,nameField);
        dx_iface adapter;dx_data data;
        if(!write(input,fields,binary,"AC1015")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto page=data.headerC.vars.find("$DWGCODEPAGE");
        if(page==data.headerC.vars.end()||!page->second||!page->second->content.s)return fail(__LINE__);
        *page->second->content.s="ANSI_1251";Scalars planned{273,6,22.5,157.5};setScalars(data,planned);
        data.mLineStyles.front().description=editedDescription;
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true,
                dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless)
            ||!textProof(output,binary,"AC1015","ANSI_1251",name,"Continuous",editedDescription,planned))return fail(__LINE__);
        // The late owning name must stay after both elements. Its final index
        // moved when the four absent scalars were inserted before count71.
        bool selected=false;unsigned elements=0u,names=0u;
        for(const auto& field:materialBodyControls::physicalTags(output,binary)) {
            if(field.first==0)selected=field.second=="MLINESTYLE";
            if(!selected)continue;if(field.first==6)++elements;
            if(field.first==2){if(elements!=2u)return fail(__LINE__);++names;}
        }
        if(names!=1u)return fail(__LINE__);++readbacks;++textLateNames;
    }
    for(bool binary:{false,true})for(int role:{2,6}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& body=raw(data);const auto groups=body.groups;const auto spellings=body.rawValues;
        body.groups.emplace_back(100,UTF8STRING("VendorMlineSuffix"));body.groups.emplace_back(role,UTF8STRING("shadow-café"));
        if(body.hasRawValues){body.rawValues.emplace_back("VendorMlineSuffix");body.rawValues.emplace_back("shadow-café");}
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++textShadows;
        body.groups=groups;body.rawValues=spellings;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!values(output,initialDescription))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<4u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        adapter.change=[&]{if(kind==0u)data.mLineStyles.front().name="late-name";
            if(kind==1u)data.mLineStyles.front().elements.back().linetype="late-linetype";
            if(kind==2u)rawValue(data,2,"late-raw-name",binary);
            if(kind==3u)rawValue(data,6,"late-raw-linetype",binary);};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++textCallbacks;
        adapter.active=false;data.mLineStyles=typed;data.rawNamedResourceObjects=raws;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!values(output,initialDescription))return fail(__LINE__);++readbacks;++retries;
    }
    for(int role:{2,6}) {
        const std::string text=role==2?"STYLE_Ω":"LTYPE_Ω";
        auto fields=textRecipe("AC1015",false,role,text);bool style=false;unsigned replaced=0u;
        for(auto& field:fields) {
            if(field.first==0)style=field.second=="MLINESTYLE";
            if(style&&field.first==role&&field.second.find("\\U+03A9")!=std::string::npos) {
                field.second.replace(field.second.find("\\U+03A9"),7u,"\\U+03a9");++replaced;
            }
        }
        if(replaced!=1u)return fail(__LINE__);
        dx_iface adapter;dx_data data;if(!write(input,fields,false,"AC1015")||!adapter.fileImport(input.string(),&data,false)
            ||!adapter.fileExport(output.string(),DRW::AC1015,false,&data,false,true))return fail(__LINE__);
        unsigned unchanged=0u;style=false;
        for(const auto& field:materialBodyControls::physicalTags(output,false)) {
            if(field.first==0)style=field.second=="MLINESTYLE";
            if(style&&field.first==role&&field.second==(role==2?"STYLE_\\U+03a9":"LTYPE_\\U+03a9"))++unchanged;
        }
        if(unchanged!=1u)return fail(__LINE__);++textSpellings;++readbacks;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.mLineStyles.front().description=editedDescription;rawValue(data,49,"0.75",binary);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,"AC1027",editedDescription,true,90,true,"opaque-mline-tail",.75)||!values(output,editedDescription,90,90,.75))return fail(__LINE__);++readbacks;
        if(!A::prepareMLineStyleGeometry(adapter,binary))return fail(__LINE__);
        // This synthetic consumer isolates the geometry dependency guard. It
        // does not certify an independently valid/rendered MLINE document.
        auto consumer=std::make_unique<DRW_MLine>();consumer->styleHandle=data.mLineStyles.front().handle;consumer->styleName=data.mLineStyles.front().name;
        data.mBlock->ent.push_back(consumer.get());const bool refused=!A::prepareMLineStyleGeometry(adapter,binary);data.mBlock->ent.pop_back();
        if(!refused)return fail(__LINE__);++geometryGuards;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,"AC1027",editedDescription,true,90,true,"opaque-mline-tail",.75)||!values(output,editedDescription,90,90,.75))return fail(__LINE__);++readbacks;++retries;
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"mline-proof-bin.dxf":"mline-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);corruptions+=replay.corruptions;
    }
    for(bool binary:{false,true})for(unsigned mask:{0u,14u,13u,11u,7u}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary,true,true,mask),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!scalarProof(output,binary,"AC1027",initialDescription,Scalars{},mask))return fail(__LINE__);++readbacks;
        Scalars wanted{273,6,22.5,157.5};setScalars(data,wanted);data.mLineStyles.front().description=editedDescription;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!scalarProof(output,binary,"AC1027",editedDescription,wanted))return fail(__LINE__);++readbacks;++scalarPresence;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<10u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;auto& value=data.mLineStyles.front();
        if(kind==0u)value.flags=-32769;if(kind==1u)value.flags=65536;if(kind==2u)value.fillColor=-1;if(kind==3u)value.fillColor=257;
        if(kind==4u)value.startAngle=std::numeric_limits<double>::quiet_NaN();if(kind==5u)value.endAngle=std::numeric_limits<double>::infinity();
        if(kind==6u)rawValue(data,70,"65536",binary);if(kind==7u)rawValue(data,62,"257",binary);
        if(kind==8u)rawValue(data,51,"nan",binary);if(kind==9u)rawValue(data,52,"inf",binary);
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;++invalidScalars;
        data.mLineStyles=typed;data.rawNamedResourceObjects=raws;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!scalarProof(output,binary,"AC1027",initialDescription,Scalars{}))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.mLineStyles;const auto raws=data.rawNamedResourceObjects;
        const auto reset=[&]{data.mLineStyles=typed;data.rawNamedResourceObjects=raws;data.mLineStyles.front().description=editedDescription;};
        const auto check=[&](const Scalars& wanted) {
            const bool good=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)&&scalarProof(output,binary,"AC1027",editedDescription,wanted);
            if(good){++readbacks;++scalarReadbacks;}return good;};
        reset();Scalars wanted{-32768,0,-360.0,720.0};setScalars(data,wanted);if(!check(wanted))return fail(__LINE__);
        reset();wanted={65535,256,-0.0,-0.0};setScalars(data,wanted);if(!check(wanted))return fail(__LINE__);++signedZeros;
        // Wire flags compare 16-bit patterns, while late snapshots above keep
        // the caller's exact signed integer representation frozen.
        reset();wanted={65535,256,90.0,90.0};data.mLineStyles.front().flags=65535;rawValue(data,70,"-1",binary);if(!check(wanted))return fail(__LINE__);
        reset();rawValue(data,51,"-0",binary);data.mLineStyles.front().startAngle=0.0;sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;++scalarConflicts;
        data.mLineStyles.front().startAngle=-0.0;wanted={0,256,-0.0,90.0};if(!check(wanted))return fail(__LINE__);++signedZeros;++retries;
    }
    std::cout<<"MLINESTYLE transaction profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals<<"; retries="<<retries<<"; callbacks="<<callbacks<<"; presence="<<presence<<"; prepFaults="<<prepFaults<<"; lengthRefusals="<<lengthRefusals<<"; lengthBoundaries="<<lengthBoundaries<<"; unsupported="<<unsupported<<"; scopeControls="<<scopeControls<<"; encodingRefusals="<<encodingRefusals<<"; corruptions="<<corruptions<<"; geometryGuards="<<geometryGuards<<"; scalarReadbacks="<<scalarReadbacks<<"; scalarConflicts="<<scalarConflicts<<"; scalarPresence="<<scalarPresence<<"; invalidScalars="<<invalidScalars<<"; signedZeros="<<signedZeros<<"; textProfiles="<<textProfiles<<"; textReadbacks="<<textReadbacks<<"; textInsertions="<<textInsertions<<"; textCallbacks="<<textCallbacks<<"; textShadows="<<textShadows<<"; textSpellings="<<textSpellings<<"; textAppScopes="<<textAppScopes<<"; textLateNames="<<textLateNames
        <<"; aciProfiles="<<aciProfiles<<"; aciReadbacks="<<aciReadbacks<<"; aciConflicts="<<aciConflicts<<"; aciInvalid="<<aciInvalid
        <<"; aciCallbacks="<<aciCallbacks<<"; aciInsertions="<<aciInsertions<<"; aciScopes="<<aciScopes<<"; aciTransports="<<aciTransports
        <<"; aciCorruptions="<<aciCorruptions<<"; aciBoundary="<<aciBoundary<<'\n';
    return profiles==8u&&presence==4u&&callbacks==88u&&prepFaults>0u&&lengthRefusals==2u&&lengthBoundaries==2u&&unsupported==24u&&scopeControls==4u&&encodingRefusals==6u&&corruptions>0u&&geometryGuards==2u&&scalarReadbacks==72u&&scalarConflicts==34u&&scalarPresence==10u&&invalidScalars==20u&&signedZeros==4u
        &&textProfiles==16u&&textReadbacks==48u&&textInsertions==16u&&textCallbacks==32u&&textShadows==4u&&textSpellings==2u&&textAppScopes==4u&&textLateNames==2u
        &&aciProfiles==4u&&aciReadbacks==127u&&aciConflicts==8u&&aciInvalid==32u&&aciCallbacks==32u&&aciInsertions==4u
        &&aciScopes==2u&&aciTransports==4u&&aciCorruptions==4u&&aciBoundary==1u;
}
}
void testMLineStyleBodyTransactions(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-style-body-transactions-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=mlineStyleBodyTransactionControls::run(dir);t.expect(passed,"MLINESTYLE body transactions preserve represented edits");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"MLINESTYLE transaction evidence: "<<dir<<'\n';
}

namespace mlineStyleAuthorityControls {
using namespace materialConsumerControls;
void appendMline(Tags& fields,const std::string& handle,const std::string& owner,int first) {
    fields.insert(fields.end(),{{0,"MLINE"},{5,handle},{330,owner},{100,"AcDbEntity"},{8,"0"},{100,"AcDbMline"},
        {2,"OLD_ENTITY_NAME"},{340,"D"},{40,"1"},{70,"0"},{71,"1"},{72,"2"},{73,"2"},
        {10,std::to_string(first)},{20,"2"},{30,"3"},{210,"0"},{220,"0"},{230,"1"}});
    for(int x:{first,first+10})fields.insert(fields.end(),{{11,std::to_string(x)},{21,"2"},{31,"3"},
        {12,"1"},{22,"0"},{32,"0"},{13,"0"},{23,"1"},{33,"0"},
        {74,"1"},{41,"0.5"},{75,"0"},{74,"1"},{41,"-0.25"},{75,"0"}});
}
void appendBlock(Tags& fields,const std::string& name,const std::string& owner,const std::string& begin,
        const std::string& end,bool consumer) {
    fields.insert(fields.end(),{{0,"BLOCK"},{5,begin},{330,owner},{100,"AcDbEntity"},{8,"0"},
        {100,"AcDbBlockBegin"},{2,name},{70,"0"},{10,"0"},{20,"0"},{30,"0"},{3,name},{1,""}});
    if(consumer)appendMline(fields,"D101",owner,4);
    fields.insert(fields.end(),{{0,"ENDBLK"},{5,end},{330,owner},{100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockEnd"}});
}
Tags recipe(bool binary) {
    auto fields=mlineStyleBodyTransactionControls::recipe("AC1027",binary);bool style=false;
    for(auto& field:fields) {
        if(field.first==0)style=field.second=="MLINESTYLE";
        if(field.first==3&&field.second=="BODY_STYLE")field.second="EFFECTIVE_STYLE";
        if(style&&field.first==2)field.second="OLD_BODY_NAME";
    }
    auto tableEnd=fields.end();bool tables=false;
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(*it==std::make_pair(2,std::string("TABLES")))tables=true;
        if(tables&&*it==std::make_pair(0,std::string("ENDSEC"))){tableEnd=it;break;}
    }
    if(tableEnd==fields.end())throw std::runtime_error("authority TABLES boundary missing");
    Tags tablesFields{{0,"TABLE"},{2,"LAYER"},{5,"1E0"},{100,"AcDbSymbolTable"},{70,"1"},
        {0,"LAYER"},{5,"1E1"},{330,"1E0"},{100,"AcDbSymbolTableRecord"},{100,"AcDbLayerTableRecord"},
        {2,"0"},{70,"0"},{62,"7"},{6,"Continuous"},{0,"ENDTAB"},
        {0,"TABLE"},{2,"BLOCK_RECORD"},{5,"200"},{100,"AcDbSymbolTable"},{70,"3"}};
    for(const auto& block:std::vector<std::pair<std::string,std::string>>{{"201","*Model_Space"},{"202","*Paper_Space"},{"203","AuthorityBlock"}})
        tablesFields.insert(tablesFields.end(),{{0,"BLOCK_RECORD"},{5,block.first},{330,"200"},{100,"AcDbSymbolTableRecord"},
            {100,"AcDbBlockTableRecord"},{2,block.second},{70,"0"}});
    tablesFields.emplace_back(0,"ENDTAB");fields.insert(tableEnd,tablesFields.begin(),tablesFields.end());
    Tags blocks{{0,"SECTION"},{2,"BLOCKS"}};
    appendBlock(blocks,"*Model_Space","201","310","311",false);
    appendBlock(blocks,"*Paper_Space","202","312","313",false);
    appendBlock(blocks,"AuthorityBlock","203","300","301",true);blocks.emplace_back(0,"ENDSEC");
    Tags entities{{0,"SECTION"},{2,"ENTITIES"}};appendMline(entities,"D100","201",1);entities.emplace_back(0,"ENDSEC");
    auto objects=fields.end();
    for(auto it=fields.begin();it!=fields.end();++it)if(*it==std::make_pair(0,std::string("SECTION"))
        &&it+1!=fields.end()&&*(it+1)==std::make_pair(2,std::string("OBJECTS"))){objects=it;break;}
    if(objects==fields.end())throw std::runtime_error("authority OBJECTS boundary missing");
    blocks.insert(blocks.end(),entities.begin(),entities.end());fields.insert(objects,blocks.begin(),blocks.end());return fields;
}
Tags arityRecipe(bool binary,bool named) {
    const auto source=recipe(binary);Tags result;bool mline=false,selected=false;
    unsigned element=0u,counts=0u,removed=0u;
    for(std::size_t i=0u;i<source.size();++i) {
        auto field=source[i];
        if(field.first==0){mline=field.second=="MLINE";selected=false;}
        if(mline&&field.first==5)selected=field.second==(named?"D101":"D100");
        if(selected) {
            if(field.first==73){field.second="1";++counts;}
            if(field.first==11)element=0u;
            if(field.first==74&&++element==2u) {
                if(i+2u>=source.size()||field.second!="1"
                    ||source[i+1u]!=std::make_pair(41,std::string("-0.25"))
                    ||source[i+2u]!=std::make_pair(75,std::string("0")))throw std::runtime_error("arity tuple missing");
                i+=2u;++removed;continue;
            }
        }
        result.push_back(std::move(field));
    }
    if(counts!=1u||removed!=2u)throw std::runtime_error("arity consumer missing");return result;
}
Tags fixedSpaceRecipe(bool binary,bool paper) {
    auto fields=recipe(binary);std::size_t first=fields.size(),end=fields.size();bool entities=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(2,std::string("ENTITIES")))entities=true;
        if(entities&&fields[i]==std::make_pair(0,std::string("MLINE"))) {
            first=i;end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;break;
        }
    }
    if(first==fields.size())throw std::runtime_error("fixed-space source MLINE missing");
    Tags consumer(fields.begin()+first,fields.begin()+end);fields.erase(fields.begin()+first,fields.begin()+end);
    for(auto& field:consumer)if(field.first==330)field.second=paper?"202":"201";
    if(paper) {
        const auto common=std::find(consumer.begin(),consumer.end(),std::make_pair(100,std::string("AcDbEntity")));
        if(common==consumer.end())throw std::runtime_error("fixed-space common marker missing");consumer.insert(common+1,{67,"1"});
    }
    const std::string sourceName=paper?"*Paper_Space":"*Model_Space";
    const std::string canonical=paper?"*PAPER_SPACE":"*MODEL_SPACE";
    bool selected=false;
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(it->first==0&&it->second=="BLOCK")selected=false;
        if(it->first==2&&it->second==sourceName)selected=true;
        if(selected&&*it==std::make_pair(0,std::string("ENDBLK"))) {
            fields.insert(it,consumer.begin(),consumer.end());
            for(auto& field:fields)if(field.second==sourceName)field.second=canonical;
            return fields;
        }
    }
    throw std::runtime_error("fixed-space BLOCK footer missing");
}
Tags emptyFinalParameterRecipe(bool binary) {
    auto fields=recipe(binary);std::vector<std::size_t> counts;
    for(std::size_t i=0u;i<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("MLINE"))) {
        auto end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        std::size_t last=end;for(auto j=i+1u;j<end;++j)if(fields[j].first==74)last=j;
        if(last==end||last+2u>=end||fields[last+1u].first!=41||fields[last+2u]!=std::make_pair(75,std::string("0")))
            throw std::runtime_error("final parameter witness missing");
        counts.push_back(last);i=end-1u;
    }
    if(counts.size()!=2u)throw std::runtime_error("empty-parameter consumer count");
    for(auto it=counts.rbegin();it!=counts.rend();++it) {
        fields[*it].second="0";fields.erase(fields.begin()+*it+1u);
    }
    return fields;
}
Tags legacyConsumerRecipe(bool binary) {
    auto fields=recipe(binary);bool style=false;
    for(auto& field:fields) {
        if(field.first==0)style=field.second=="MLINESTYLE";
        if(field.first==1&&field.second=="AC1027")field.second="AC1015";
        if(field.first==3&&field.second=="EFFECTIVE_STYLE")field.second="OLD_BODY_NAME";
        if(field.first==2&&field.second=="OLD_ENTITY_NAME")field.second="OLD_BODY_NAME";
        if(style&&field.first==3)field.second=materialBodyControls::encodedText(
            mlineStyleBodyTransactionControls::initialDescription,"AC1015",binary,"ANSI_1252");
    }
    return fields;
}
bool peer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary,std::string_view key) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;
    if(!key.empty()) {
        const DRW_MLineStyle* selected=nullptr;
        for(const auto& style:data.mLineStyles)if(style.name!="Standard"&&style.name!="STANDARD") {
            if(selected)return false;selected=&style;
        }
        if(!selected)return false;unsigned matches=0u;
        for(auto& dictionary:data.dictionaries)if(dictionary.handle==selected->parentHandle)
            for(auto& entry:dictionary.m_entries)if(entry.m_handle==selected->handle){entry.m_name=std::string(key);++matches;}
        if(matches!=1u)return false;
    }
    return adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
std::vector<DRW_MLine*> consumers(dx_data& data) {
    std::vector<DRW_MLine*> result;
    const auto append=[&](dx_ifaceBlock* block) {
        if(block)for(auto* entity:block->ent)if(auto* mline=dynamic_cast<DRW_MLine*>(entity))result.push_back(mline);
    };
    append(data.mBlock);for(auto* block:data.blocks)if(block&&block->name=="AuthorityBlock")append(block);
    return result;
}
DRW_Dictionary& owner(dx_data& data) {
    if(data.mLineStyles.size()!=1u)throw std::runtime_error("authority style count");
    DRW_Dictionary* result=nullptr;
    for(auto& dictionary:data.dictionaries)if(dictionary.handle==data.mLineStyles.front().parentHandle) {
        if(result)throw std::runtime_error("authority owner alias");result=&dictionary;
    }
    if(!result)throw std::runtime_error("authority owner missing");return *result;
}
DRW_Dictionary::Entry& key(dx_data& data) {
    auto& dictionary=owner(data);DRW_Dictionary::Entry* result=nullptr;
    for(auto& entry:dictionary.m_entries)if(entry.m_handle==data.mLineStyles.front().handle) {
        if(result)throw std::runtime_error("authority key alias");result=&entry;
    }
    if(!result)throw std::runtime_error("authority key missing");return *result;
}
bool geometry(const DRW_MLine& value,int first,bool emptyFinal=false) {
    const auto same=[](const DRW_Coord& actual,const DRW_Coord& expected){return actual.x==expected.x&&actual.y==expected.y&&actual.z==expected.z;};
    if(value.scale!=1||value.justification!=0||value.openClosed!=1||value.numLines!=2u||value.numVerts!=2u
        ||value.vertlist.size()!=2u||!same(value.basePoint,{double(first),2,3})||!same(value.extPoint,{0,0,1}))return false;
    for(unsigned i=0u;i<2u;++i) {
        const auto& vertex=value.vertlist[i];
        if(!same(vertex.position,{double(first+10*static_cast<int>(i)),2,3})||!same(vertex.vertexDir,{1,0,0})
            ||!same(vertex.miterDir,{0,1,0})
            ||vertex.segParms!=(emptyFinal&&i==1u?std::vector<std::vector<double>>{{.5},{}}:std::vector<std::vector<double>>{{.5},{-.25}})
            ||vertex.areaFillParms!=std::vector<std::vector<double>>{{},{}})return false;
    }
    return true;
}
bool callerUnchanged(dx_data& data,const std::string& expected,bool emptyFinal=false,const std::string& entityName="OLD_ENTITY_NAME") {
    if(data.mLineStyles.size()!=1u||data.mLineStyles.front().name!="OLD_BODY_NAME"||key(data).m_name!=expected)return false;
    const auto values=consumers(data);if(values.size()!=2u)return false;
    for(unsigned i=0u;i<2u;++i)if(values[i]->styleName!=entityName||values[i]->styleHandle!=0xDu
        ||!geometry(*values[i],i?4:1,emptyFinal))return false;
    return true;
}
bool arityCallerUnchanged(dx_data& data,bool named) {
    if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=2u
        ||data.mLineStyles.front().name!="OLD_BODY_NAME"||key(data).m_name!="EFFECTIVE_STYLE")return false;
    const auto values=consumers(data);if(values.size()!=2u)return false;
    for(unsigned i=0u;i<2u;++i) {
        const auto& value=*values[i];
        if(value.styleName!="OLD_ENTITY_NAME"||value.styleHandle!=0xDu
            ||value.handle!=(i?0xD101u:0xD100u)||value.parentHandle!=(i?0x203u:0x201u)
            ||!value.validateDxfRecord())return false;
        auto restored=value;
        if(i==static_cast<unsigned>(named)) {
            if(value.numLines!=1u)return false;
            restored.numLines=2u;
            for(auto& vertex:restored.vertlist) {
                if(vertex.segParms.size()!=1u||vertex.areaFillParms.size()!=1u)return false;
                vertex.segParms.push_back({-.25});vertex.areaFillParms.emplace_back();
            }
        }
        if(!geometry(restored,i?4:1))return false;
    }
    return true;
}
struct Row {std::string type,section,id,owner;std::vector<std::pair<int,std::string>> fields;};
std::vector<Row> records(const std::filesystem::path& path,bool binary) {
    const auto fields=materialBodyControls::physicalTags(path,binary);std::vector<Row> result;std::string section;
    for(std::size_t i=0u;i<fields.size();++i) {
        const auto& field=fields[i];
        if(field.first==0&&field.second=="SECTION"&&i+1u<fields.size())section=fields[i+1u].second;
        if(field.first==0&&field.second=="ENDSEC")section.clear();
        if(field.first==0){result.push_back({field.second,section,{},{},{}});continue;}
        if(result.empty())continue;auto& row=result.back();row.fields.push_back(field);
        if(field.first==5&&row.id.empty())row.id=field.second;
        if(field.first==330&&row.owner.empty())row.owner=field.second;
    }
    return result;
}
bool proof(const std::filesystem::path& path,bool binary,const std::string& expected,bool paper=false,bool emptyFinal=false,
        const std::string& version="AC1027",const std::string& entityName="OLD_ENTITY_NAME",const std::string& firstLinetype="ByLayer",
        const std::string& secondLinetype="Continuous",int fill=256,const std::string& description=mlineStyleBodyTransactionControls::initialDescription) {
    const auto rows=records(path,binary);std::map<std::string,const Row*> ids;const Row* root=nullptr;const Row* style=nullptr;
    for(const auto& row:rows) {
        if(!row.id.empty()&&!ids.emplace(row.id,&row).second)return false;
        if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
        if(row.type=="MLINESTYLE"){if(style)return false;style=&row;}
    }
    const auto fields=[](const Row& row,int code){std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;};
    const auto entry=[&](const Row& row,const std::string& name)->const Row* {
        const Row* result=nullptr;
        for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,name)) {
            const auto target=ids.find(row.fields[i+1u].second);
            if(result||row.fields[i+1u].first!=350||target==ids.end())return nullptr;result=target->second;
        }
        return result;
    };
    if(!root||!style||fields(*style,2)!=std::vector<std::string>{"OLD_BODY_NAME"})return false;
    const auto* dictionary=entry(*root,"ACAD_MLINESTYLE");
    const auto encoded=materialBodyControls::encodedText(expected,version,binary);
    if(!dictionary||dictionary->type!="DICTIONARY"||dictionary->owner!=root->id
        ||entry(*dictionary,encoded)!=style||style->owner!=dictionary->id)return false;
    const auto styleNumbers=[&](int code,const std::vector<double>& values) {
        const auto actual=fields(*style,code);if(actual.size()!=values.size())return false;
        for(std::size_t i=0u;i<values.size();++i)if(std::stod(actual[i])!=values[i])return false;return true;
    };
    std::vector<std::string> styleLinetypes;unsigned styleDepth=0u;bool styleBody=false;
    for(const auto& field:style->fields) {
        if(field.first==102){if(field.second=="}"){if(!styleDepth)return false;--styleDepth;}else ++styleDepth;continue;}
        if(styleDepth)continue;if(field.first==100){styleBody=field.second=="AcDbMlineStyle";continue;}
        if(styleBody&&field.first==6)styleLinetypes.push_back(field.second);
    }
    if(styleDepth)return false;
    if(fields(*style,3)!=std::vector<std::string>{materialBodyControls::encodedText(description,version,binary)}
        ||styleLinetypes!=std::vector<std::string>{firstLinetype,secondLinetype}
        ||fields(*style,301)!=std::vector<std::string>{"opaque-mline-tail"}
        ||!styleNumbers(70,{0})||!styleNumbers(62,{double(fill),1,3})||!styleNumbers(51,{90})
        ||!styleNumbers(52,{90})||!styleNumbers(71,{2})||!styleNumbers(49,{.5,-.25}))return false;
    unsigned model=0u,named=0u;
    for(const auto& row:rows)if(row.type=="MLINE") {
        const auto block=ids.find(row.owner);
        if(block==ids.end()||block->second->type!="BLOCK_RECORD"
            ||fields(row,2)!=std::vector<std::string>{entityName}
            ||fields(row,340)!=std::vector<std::string>{style->id})return false;
        const auto names=fields(*block->second,2);int first=0;
        if(row.section=="ENTITIES"&&names==std::vector<std::string>{paper?"*Paper_Space":"*Model_Space"}) {
            if(paper) {
                const auto space=fields(row,67);std::int64_t value=0;
                if(space.size()!=1u||!dx_raster_output::integer(space.front(),value)||value!=1)return false;
            }
            ++model;first=1;
        }
        else if(row.section=="BLOCKS"&&names==std::vector<std::string>{"AuthorityBlock"}){++named;first=4;}
        else return false;
        const auto nums=[&](int code,const std::vector<double>& values) {
            const auto actual=fields(row,code);if(actual.size()!=values.size())return false;
            for(std::size_t i=0u;i<values.size();++i)if(std::stod(actual[i])!=values[i])return false;return true;
        };
        if(!nums(40,{1})||!nums(70,{0})||!nums(71,{1})||!nums(72,{2})||!nums(73,{2})
            ||!nums(10,{double(first)})||!nums(20,{2})||!nums(30,{3})||!nums(11,{double(first),double(first+10)})
            ||!nums(21,{2,2})||!nums(31,{3,3})||!nums(12,{1,1})||!nums(22,{0,0})||!nums(32,{0,0})
            ||!nums(13,{0,0})||!nums(23,{1,1})||!nums(33,{0,0})
            ||!nums(74,emptyFinal?std::vector<double>{1,1,1,0}:std::vector<double>{1,1,1,1})
            ||!nums(41,emptyFinal?std::vector<double>{.5,-.25,.5}:std::vector<double>{.5,-.25,.5,-.25})
            ||!nums(75,{0,0,0,0})||!fields(row,42).empty())return false;
    }
    if(model!=1u||named!=1u)return false;
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||(version=="AC1015"&&actual.sourceVersion!=DRW::AC1015)
        ||actual.mLineStyles.front().name!="OLD_BODY_NAME"||key(actual).m_name!=expected)return false;
    const auto values=consumers(actual);if(values.size()!=2u)return false;
    for(unsigned i=0u;i<2u;++i)if(values[i]->styleName!=entityName
        ||values[i]->styleHandle!=actual.mLineStyles.front().handle||!values[i]->validateDxfRecord()
        ||!geometry(*values[i],i?4:1,emptyFinal))return false;
    if(values[0]->space!=(paper?DRW::PaperSpace:DRW::ModelSpace))return false;
    return true;
}
struct CaptureLimited:dx_iface {
    bool applied=false;
    void addMLine(const DRW_MLine* value)override {
        if(value&&cData&&currentBlock&&currentBlock!=cData->mBlock) {
            A::limitMLineBlockSource(*this);applied=true;
        }
        dx_iface::addMLine(value);
    }
};
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false,pending=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});
        for(const std::string section:{"BLOCKS","ENTITIES","OBJECTS"}) {
            if(pending&&section=="OBJECTS")continue;
            std::size_t begin=0u,end=0u;
            for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==0&&fields[i].text=="SECTION"
                &&fields[i+1u].code==2&&fields[i+1u].text==section) {
                begin=fields[i+1u].end;
                for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}
                break;
            }
            if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);
            dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            const auto compare=[&](const dxfRW::DxfObjectsWriteView& candidate) {
                return section=="OBJECTS"?A::mlineAuthorityObjectsReplay(*this,candidate):A::mlineConsumersReplay(*this,candidate,section);
            };
            if(!compare(view))return false;std::string record;
            for(std::size_t index=0u;index<fields.size();++index) {
                const auto& field=fields[index];
                if(field.code==0)record=field.text;
                if(field.begin<begin||field.begin>=end)continue;
                bool selected=section=="OBJECTS"
                    ?((record=="DICTIONARY"&&(field.code==3||field.code==350||field.code==360))
                        ||(record=="MLINESTYLE"&&(field.code==2||field.code==330)))
                    :(record=="MLINE"&&(field.code==2||field.code==340||field.code==330||field.code==11));
                if(pending) {
                    selected=record=="MLINE"&&(field.code==74||field.code==75);
                    if(selected)for(auto next=index+1u;next<fields.size()&&fields[next].code!=0;++next)
                        if(fields[next].code==field.code)selected=false;
                    if(selected) {
                        std::int64_t count=-1;
                        const bool zero=binary
                            ?(field.end>=field.value&&field.end-field.value==2u&&field.end<=bytes.size()
                                &&bytes[field.value]=='\0'&&bytes[field.value+1u]=='\0')
                            :(dx_raster_output::integer(field.text,count)&&count==0);
                        if(!zero){std::cerr<<"MLINESTYLE pending zero witness section="<<section<<" code="<<field.code<<" binary="<<binary<<'\n';return false;}
                    }
                }
                if(!selected)continue;auto changed=body;auto at=field.value-begin;
                if(binary)changed.at(at)^=1;
                else {
                    while(changed.at(at)==' '||changed.at(at)=='\t')++at;
                    changed.at(at)=pending?'1':field.code==11?(changed.at(at)=='1'?'2':'1'):(changed.at(at)=='F'?'E':'F');
                }
                auto bad=view;bad.bytes=changed;
                const bool accepted=compare(bad),recovered=compare(view);
                if(accepted||!recovered) {
                    std::cerr<<"MLINESTYLE authority replay section="<<section<<" code="<<field.code<<" binary="<<binary
                        <<" pending="<<pending<<" acceptedBad="<<accepted<<" recovered="<<recovered<<'\n';return false;
                }
                ++corruptions;
            }
        }
        return dx_iface::finalizeDxfWrite();
    }
};
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,callbacks=0u,allocations=0u,corruptions=0u,fixedProfiles=0u,pendingRefusals=0u,legacyRefusals=0u,legacyConsumerProfiles=0u,legacyConsumerRefusals=0u;
    std::size_t consumerPlannerFaults=0u,consumerPlannerUnreached=0u,sourceQuotaRefusals=0u,modelOwnerRefusals=0u;
    std::size_t aritySourceRefusals=0u,arityTypedRefusals=0u,arityRetries=0u;
    const auto fail=[&](int line){materialAllocationCountdown=-1;std::cerr<<"MLINESTYLE authority line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks<<" refusals="<<refusals<<'\n';return false;};
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!callerUnchanged(data,"EFFECTIVE_STYLE"))return fail(__LINE__);
        for(const std::string requested:{"EFFECTIVE_STYLE","NEW_EFFECTIVE","KEY_caféΩ^A"}) {
            key(data).m_name=requested;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true,
                    dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless)
                ||!proof(output,binary,requested)||!callerUnchanged(data,requested))return fail(__LINE__);++readbacks;
        }
        ++profiles;
    }
    // Each record remains locally valid: only the joined style/consumer count
    // disagrees. Check both original-source and direct public-model edits.
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool named:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,arityRecipe(sourceBinary,named),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||!arityCallerUnchanged(data,named))return fail(__LINE__);
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!arityCallerUnchanged(data,named))return fail(__LINE__);
        ++aritySourceRefusals;
        dx_data corrected;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&corrected,false)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&corrected,false,true)
            ||!proof(output,binary,"EFFECTIVE_STYLE")||!callerUnchanged(corrected,"EFFECTIVE_STYLE"))return fail(__LINE__);
        ++arityRetries;++readbacks;
        const auto values=consumers(corrected);if(values.size()!=2u)return fail(__LINE__);
        auto* value=values[named?1u:0u];const auto saved=*value;
        value->numLines=1u;
        for(auto& vertex:value->vertlist){vertex.segParms.resize(1u);vertex.areaFillParms.resize(1u);}
        if(!arityCallerUnchanged(corrected,named))return fail(__LINE__);
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&corrected,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!arityCallerUnchanged(corrected,named))return fail(__LINE__);
        ++arityTypedRefusals;*value=saved;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&corrected,false,true)
            ||!proof(output,binary,"EFFECTIVE_STYLE")||!callerUnchanged(corrected,"EFFECTIVE_STYLE"))return fail(__LINE__);
        ++arityRetries;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<16u;++kind) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto dictionaries=data.dictionaries;const auto typed=data.mLineStyles;const auto raw=data.rawNamedResourceObjects;
        const auto root=data.namedObjectDictionary;
        const auto values=consumers(data);if(values.size()!=2u)return fail(__LINE__);
        if(kind==0u)key(data).m_name.clear();
        if(kind==1u)key(data).m_name="bad\nkey";
        if(kind==2u)key(data).m_name=std::string("bad\0key",7u);
        if(kind==3u){auto alias=key(data);alias.m_name="ALIAS";owner(data).m_entries.push_back(alias);}
        if(kind==4u){auto alias=key(data);alias.m_name="effective_style";owner(data).m_entries.push_back(alias);}
        if(kind==5u)key(data).m_dxfHandleCode=static_cast<DRW_Dictionary::Entry::DxfHandleCode>(330);
        if(kind==6u)key(data).m_handle=0x203u;
        if(kind==7u)data.mLineStyles.front().parentHandle=0xCu;
        if(kind==8u)data.mLineStyles.front().name="EDITED_BODY_NAME";
        if(kind==9u)mlineStyleBodyTransactionControls::rawValue(data,2,"EDITED_RAW_BODY",binary);
        if(kind==10u)values[0]->styleName="EDITED_ENTITY_NAME";
        if(kind==11u)values[1]->styleHandle=0x203u;
        if(kind>=12u) {
            auto& entries=data.namedObjectDictionary.m_entries;
            const auto entry=std::find_if(entries.begin(),entries.end(),[](const auto& row){return row.m_name=="ACAD_MLINESTYLE";});
            if(!data.hasNamedObjectDictionary||entry==entries.end())return fail(__LINE__);
            if(kind==12u)entries.erase(entry);
            if(kind==13u)entry->m_name="RENAMED_ROOT";
            if(kind==14u)entry->m_handle=0x203u;
            if(kind==15u)entry->m_dxfHandleCode=DRW_Dictionary::Entry::DxfHandleCode::HardOwner;
        }
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;
        data.dictionaries=dictionaries;data.mLineStyles=typed;data.rawNamedResourceObjects=raw;data.namedObjectDictionary=root;
        values[0]->styleName="OLD_ENTITY_NAME";values[1]->styleHandle=0xDu;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"EFFECTIVE_STYLE")
            ||!callerUnchanged(data,"EFFECTIVE_STYLE"))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<8u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        key(data).m_name="NEW_EFFECTIVE";const auto dictionaries=data.dictionaries;const auto typed=data.mLineStyles;const auto raw=data.rawNamedResourceObjects;
        const auto values=consumers(data);if(values.size()!=2u)return fail(__LINE__);
        adapter.change=[&] {
            if(kind==0u)key(data).m_name="LATE_KEY";
            if(kind==1u)data.mLineStyles.front().name="LATE_BODY";
            if(kind==2u)mlineStyleBodyTransactionControls::rawValue(data,2,"LATE_RAW_BODY",binary);
            if(kind==3u)values[0]->styleName="LATE_ENTITY_NAME";
            if(kind==4u)values[1]->styleName="LATE_BLOCK_ENTITY_NAME";
            if(kind==5u)values[0]->styleHandle=0x203u;
            if(kind==6u)key(data).m_dxfHandleCode=DRW_Dictionary::Entry::DxfHandleCode::HardOwner;
            if(kind==7u)values[1]->vertlist.front().position.x=99;
        };
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.dictionaries=dictionaries;data.mLineStyles=typed;data.rawNamedResourceObjects=raw;
        values[0]->styleName="OLD_ENTITY_NAME";values[1]->styleName="OLD_ENTITY_NAME";values[0]->styleHandle=0xDu;values[1]->vertlist.front().position.x=4;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"NEW_EFFECTIVE")
            ||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        key(data).m_name="NEW_EFFECTIVE";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);
        for(long offset:{0L,1L,4L,16L,64L,128L}) {
            sentinel(output);const auto before=materialFailedAllocations;const bool prepared=A::prepareMLineStyles(adapter,offset,binary);
            const bool injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);if(injected)++allocations;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"NEW_EFFECTIVE")
                ||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);++readbacks;++retries;
        }
        for(long offset:{0L,1L,4L,16L,64L,128L}) {
            sentinel(output);const auto before=materialFailedAllocations;
            const bool prepared=A::prepareMLineConsumers(adapter,offset,binary),injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);
            if(injected)++consumerPlannerFaults;else ++consumerPlannerUnreached;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"NEW_EFFECTIVE")
                ||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);++readbacks;++retries;
        }
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"authority-proof-bin.dxf":"authority-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,"NEW_EFFECTIVE")||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);
        corruptions+=replay.corruptions;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool paper:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,fixedSpaceRecipe(sourceBinary,paper),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const std::string name=paper?"*PAPER_SPACE":"*MODEL_SPACE";dx_ifaceBlock* sourceBlock=nullptr;
        for(auto* block:data.blocks)if(block&&block->name==name){if(sourceBlock)return fail(__LINE__);sourceBlock=block;}
        if(!sourceBlock||sourceBlock->ent.size()!=1u||!data.mBlock||!data.mBlock->ent.empty())return fail(__LINE__);
        const auto* source=dynamic_cast<const DRW_MLine*>(sourceBlock->ent.front());
        if(!source||!geometry(*source,1)||source->styleName!="OLD_ENTITY_NAME"||source->styleHandle!=0xDu
            ||source->space!=(paper?DRW::PaperSpace:DRW::ModelSpace))return fail(__LINE__);
        key(data).m_name="NEW_EFFECTIVE";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,"NEW_EFFECTIVE",paper)||!data.mBlock->ent.empty()
            ||sourceBlock->ent.front()!=source||!geometry(*source,1)||source->styleName!="OLD_ENTITY_NAME"
            ||source->styleHandle!=0xDu||key(data).m_name!="NEW_EFFECTIVE")return fail(__LINE__);++fixedProfiles;++readbacks;
    }
    // Empty final segment/fill arrays expose a parser-state failure that a
    // comparison of public vectors alone cannot distinguish from valid input.
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,emptyFinalParameterRecipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!callerUnchanged(data,"EFFECTIVE_STYLE",true))return fail(__LINE__);
        key(data).m_name="NEW_EFFECTIVE";Replay replay;replay.binary=binary;replay.pending=true;
        replay.previous=dir/(binary?"pending-proof-bin.dxf":"pending-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,"NEW_EFFECTIVE",false,true)||!callerUnchanged(data,"NEW_EFFECTIVE",true))return fail(__LINE__);
        pendingRefusals+=replay.corruptions;++readbacks;
    }
    for(bool binary:{false,true}) {
        auto fields=mlineStyleBodyTransactionControls::recipe("AC1015",binary);
        for(auto& field:fields)if(field==std::make_pair(3,std::string("BODY_STYLE")))field.second="UNQUALIFIED_KEY";
        dx_iface adapter;dx_data data;
        if(!write(input,fields,binary,"AC1015")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++legacyRefusals;
        dx_data corrected;
        if(!write(input,mlineStyleBodyTransactionControls::recipe("AC1015",binary),binary,"AC1015")
            ||!adapter.fileImport(input.string(),&corrected,false)
            ||!adapter.fileExport(output.string(),DRW::AC1015,binary,&corrected,false,true)
            ||!mlineStyleBodyTransactionControls::proof(output,binary,"AC1015",mlineStyleBodyTransactionControls::initialDescription))return fail(__LINE__);
        ++readbacks;++retries;key(corrected).m_name="UNQUALIFIED_RENAME";sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&corrected,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++legacyRefusals;
        key(corrected).m_name="BODY_STYLE";
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&corrected,false,true)
            ||!mlineStyleBodyTransactionControls::proof(output,binary,"AC1015",mlineStyleBodyTransactionControls::initialDescription))return fail(__LINE__);
        ++readbacks;++retries;
    }
    // Preserve the established consistent-name R2000 consumer route. This is
    // compatibility evidence; the modern original-source gate is not widened.
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,legacyConsumerRecipe(binary),binary,"AC1015")||!adapter.fileImport(input.string(),&data,false)
            ||!callerUnchanged(data,"OLD_BODY_NAME",false,"OLD_BODY_NAME"))return fail(__LINE__);
        const auto check=[&] {
            if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
                ||!proof(output,binary,"OLD_BODY_NAME",false,false,"AC1015","OLD_BODY_NAME")
                ||!callerUnchanged(data,"OLD_BODY_NAME",false,"OLD_BODY_NAME"))return false;
            ++readbacks;return true;
        };
        if(!check())return fail(__LINE__);const auto values=consumers(data);if(values.size()!=2u)return fail(__LINE__);
        for(auto* value:values) {
            value->styleName="EDITED_LEGACY_ENTITY";sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++legacyConsumerRefusals;
            value->styleName="OLD_BODY_NAME";if(!check())return fail(__LINE__);++retries;
        }
        ++legacyConsumerProfiles;
    }
    for(bool binary:{false,true}) {
        CaptureLimited adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!adapter.applied||!A::mlineBlockSourceCaptureFailed(data)||data.typedEntityCaptureFailed
            ||!callerUnchanged(data,"EFFECTIVE_STYLE"))return fail(__LINE__);
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!callerUnchanged(data,"EFFECTIVE_STYLE")
            ||!A::mlineBlockSourceCaptureFailed(data)||data.typedEntityCaptureFailed)return fail(__LINE__);++sourceQuotaRefusals;
        dx_iface corrected;dx_data fresh;
        if(!corrected.fileImport(input.string(),&fresh,false)||A::mlineBlockSourceCaptureFailed(fresh)
            ||!corrected.fileExport(output.string(),DRW::AC1027,binary,&fresh,false,true)
            ||!proof(output,binary,"EFFECTIVE_STYLE")||!callerUnchanged(fresh,"EFFECTIVE_STYLE"))return fail(__LINE__);
        ++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        key(data).m_name="NEW_EFFECTIVE";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);
        const auto saved=A::replaceMLineBlockModel(data);
        if(!A::mlineBlockOwnerUnchanged(data,saved)||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!A::mlineBlockOwnerUnchanged(data,saved)
            ||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);++modelOwnerRefusals;
        if(!A::restoreMLineBlockModel(data,saved)||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,"NEW_EFFECTIVE")||!callerUnchanged(data,"NEW_EFFECTIVE"))return fail(__LINE__);++readbacks;++retries;
    }
    std::cout<<"MLINESTYLE authority profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; retries="<<retries<<"; callbacks="<<callbacks<<"; allocations="<<allocations<<"; corruptions="<<corruptions
        <<"; fixedProfiles="<<fixedProfiles<<"; pendingRefusals="<<pendingRefusals<<"; legacyRefusals="<<legacyRefusals
        <<"; legacyConsumerProfiles="<<legacyConsumerProfiles<<"; legacyConsumerRefusals="<<legacyConsumerRefusals
        <<"; consumerPlannerFaults="<<consumerPlannerFaults<<"; consumerPlannerUnreached="<<consumerPlannerUnreached
        <<"; sourceQuotaRefusals="<<sourceQuotaRefusals<<"; modelOwnerRefusals="<<modelOwnerRefusals
        <<"; aritySourceRefusals="<<aritySourceRefusals<<"; arityTypedRefusals="<<arityTypedRefusals<<"; arityRetries="<<arityRetries<<'\n';
    return profiles==4u&&refusals==32u&&callbacks==64u&&allocations>0u&&corruptions>0u
        &&fixedProfiles==8u&&pendingRefusals==8u&&legacyRefusals==4u&&legacyConsumerProfiles==2u&&legacyConsumerRefusals==4u
        &&consumerPlannerFaults>0u&&consumerPlannerFaults+consumerPlannerUnreached==12u&&sourceQuotaRefusals==2u&&modelOwnerRefusals==2u
        &&aritySourceRefusals==8u&&arityTypedRefusals==8u&&arityRetries==16u;
}
}
void testMLineStyleAuthority(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-style-authority-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=mlineStyleAuthorityControls::run(dir);
    t.expect(passed,"MLINESTYLE dictionary keys stay authoritative while redundant names are preserved");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"MLINESTYLE authority evidence: "<<dir<<'\n';
}

namespace mlineStyleXdataControls {
using namespace materialConsumerControls;
using namespace mlineStyleAuthorityControls;
constexpr const char* appName="MLINE_XDATA_PROFILE";
constexpr const char* payload="profile-owned-xdata";

Tags source(bool binary) {
    auto fields=recipe(binary);
    std::size_t tablesEnd=fields.size();bool inTables=false;
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&fields[i+1u]==std::make_pair(2,std::string("TABLES")))inTables=true;
        else if(inTables&&fields[i]==std::make_pair(0,std::string("ENDSEC"))) {tablesEnd=i;break;}
    }
    if(tablesEnd==fields.size())throw std::runtime_error("MLINE XDATA TABLES section missing");
    std::size_t appBegin=fields.size(),appEnd=fields.size();
    for(std::size_t i=0u;i+1u<tablesEnd;++i)if(fields[i]==std::make_pair(0,std::string("TABLE"))
        &&fields[i+1u]==std::make_pair(2,std::string("APPID"))) {
        appBegin=i;for(std::size_t j=i+2u;j<tablesEnd;++j)if(fields[j]==std::make_pair(0,std::string("ENDTAB"))){appEnd=j;break;}break;
    }
    const Tags appRecord{{0,"APPID"},{5,"1F1"},{330,"1F0"},{100,"AcDbSymbolTableRecord"},
        {100,"AcDbRegAppTableRecord"},{2,appName},{70,"0"}};
    if(appBegin==fields.size()) {
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd),
            {{0,"TABLE"},{2,"APPID"},{5,"1F0"},{330,"0"},{100,"AcDbSymbolTable"},{70,"1"}});
        tablesEnd+=6u;
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd),appRecord.begin(),appRecord.end());
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd+appRecord.size()),{{0,"ENDTAB"}});
    } else {
        if(appEnd==fields.size())throw std::runtime_error("MLINE XDATA APPID table is unterminated");
        bool count=false;
        for(std::size_t i=appBegin+2u;i<appEnd;++i)if(fields[i].first==70) {
            fields[i].second=std::to_string(std::stoi(fields[i].second)+1);count=true;break;
        }
        if(!count)throw std::runtime_error("MLINE XDATA APPID capacity missing");
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),appRecord.begin(),appRecord.end());
    }
    bool styleFound=false;
    for(std::size_t i=0u;i<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("MLINESTYLE"))) {
        const auto end=std::find_if(fields.begin()+static_cast<std::ptrdiff_t>(i+1u),fields.end(),
            [](const auto& field){return field.first==0;});
        fields.insert(end,{{1001,appName},{1000,payload}});styleFound=true;break;
    }
    if(!styleFound)throw std::runtime_error("MLINESTYLE XDATA host missing");
    return fields;
}

bool styleXdata(const std::filesystem::path& path,bool binary,
                const std::string& description) {
    const auto rows=records(path,binary);const Row* style=nullptr;unsigned appRows=0u;
    for(const auto& row:rows) {
        if(row.type=="MLINESTYLE") { if(style)return false;style=&row; }
        if(row.type=="APPID")for(const auto& field:row.fields)
            if(field.first==2&&field.second==appName)++appRows;
    }
    if(!style)return false;
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:style->fields)if(field.first==1001||field.first==1000)xdata.push_back(field);
    if(xdata!=std::vector<std::pair<int,std::string>>{{1001,appName},{1000,payload}})
        return false;
    if(appRows!=1u)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().description!=description
        ||actual.mLineStyles.front().extData.size()!=2u
        ||actual.mLineStyles.front().extData[0]->code()!=1001
        ||actual.mLineStyles.front().extData[0]->type()!=DRW_Variant::STRING
        ||actual.mLineStyles.front().extData[0]->content.s==nullptr
        ||*actual.mLineStyles.front().extData[0]->content.s!=appName
        ||actual.mLineStyles.front().extData[1]->code()!=1000
        ||actual.mLineStyles.front().extData[1]->type()!=DRW_Variant::STRING
        ||actual.mLineStyles.front().extData[1]->content.s==nullptr
        ||*actual.mLineStyles.front().extData[1]->content.s!=payload)
        return false;
    unsigned providers=0u;for(const auto& app:actual.appIds)if(app.name==appName)++providers;
    return providers==1u;
}

bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-mline-style-xdata-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u;
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;const auto fields=source(sourceBinary);
        if(!write(input,fields,sourceBinary,"AC1027")
            ||!styleXdata(input,sourceBinary,mlineStyleBodyTransactionControls::initialDescription)
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=1u||data.mLineStyles.front().extData.size()!=2u
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))
            return false;
        auto& style=data.mLineStyles.front();const std::string originalName=style.name;
        const auto originalPayload=*style.extData[1]->content.s;
        style.description="edited MLINE XDATA profile";
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!styleXdata(output,outputBinary,style.description)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")
            ||style.name!=originalName||*style.extData[1]->content.s!=originalPayload)
            return false;
        ++profiles;++readbacks;
        const std::string savedAppId=*style.extData[0]->content.s;
        *style.extData[0]->content.s=std::string(32u,'X');sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")
            ||style.name!=originalName||*style.extData[0]->content.s!=std::string(32u,'X'))
            return false;
        ++refusals;*style.extData[0]->content.s=savedAppId;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!styleXdata(output,outputBinary,style.description)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")
            ||style.name!=originalName||*style.extData[0]->content.s!=savedAppId)
            return false;
        ++retries;++readbacks;
    }
    std::error_code error;std::filesystem::remove_all(dir,error);
    std::cout<<"MLINESTYLE APPID/XDATA profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==4u&&retries==4u;
}
}

namespace mlineLtypeProviderControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
Tags withProvider(Tags fields,bool select=true) {
    bool table=false,style=false,first=false;
    auto at=fields.end();
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(*it==std::make_pair(2,std::string("LTYPE"))&&!table)table=true;
        if(table&&it->first==70){it->second="3";break;}
    }
    table=false;
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(*it==std::make_pair(2,std::string("LTYPE")))table=true;
        if(table&&*it==std::make_pair(0,std::string("ENDTAB"))){at=it;break;}
    }
    if(at==fields.end())throw std::runtime_error("MLINE custom LTYPE table missing");
    fields.insert(at,{{0,"LTYPE"},{5,"103"},{330,"100"},{100,"AcDbSymbolTableRecord"},{100,"AcDbLinetypeTableRecord"},
        {2,"EditDash"},{70,"0"},{3,"source EditDash"},{72,"65"},{73,"2"},{40,"1.5"},{49,"1"},{74,"0"},{49,"-0.5"},{74,"0"}});
    for(auto& field:fields) {
        if(field.first==0)style=field.second=="MLINESTYLE";
        if(style&&field.first==6&&!first){if(select)field.second="EditDash";first=true;}
    }
    if(!first)throw std::runtime_error("MLINE custom LTYPE reference missing");return fields;
}
Tags recipe(bool binary){return withProvider(mlineStyleAuthorityControls::recipe(binary));}
Tags reorderedRecipe(bool binary) {
    auto fields=recipe(binary);
    for(std::size_t begin=0u;begin+1u<fields.size();++begin) {
        if(fields[begin]!=std::make_pair(0,std::string("LTYPE"))
            ||fields[begin+1u]!=std::make_pair(5,std::string("103")))continue;
        auto end=begin+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        std::map<int,std::string> header;std::vector<std::pair<int,std::string>> dashes;unsigned classes=0u;
        for(auto i=begin+1u;i<end;++i) {
            const auto& field=fields[i];if(field.first==100){++classes;continue;}
            if(classes!=2u)continue;
            if(field.first==49||field.first==74)dashes.push_back(field);
            else if(field.first==2||field.first==70||field.first==3||field.first==72||field.first==73||field.first==40) {
                if(!header.emplace(field).second)throw std::runtime_error("duplicate LTYPE header in recipe");
            }
        }
        constexpr int required[]={2,70,3,72,73,40};
        for(const auto code:required)if(!header.count(code))throw std::runtime_error("LTYPE header missing in recipe");
        if(dashes.size()!=4u)throw std::runtime_error("LTYPE dash sequence missing in recipe");
        Tags reordered(fields.begin()+begin,fields.begin()+begin+5u);
        for(const int code:{3,40,2,73,70,72})reordered.emplace_back(code,header.at(code));
        reordered.insert(reordered.end(),dashes.begin(),dashes.end());
        fields.erase(fields.begin()+begin,fields.begin()+end);
        fields.insert(fields.begin()+begin,reordered.begin(),reordered.end());return fields;
    }
    throw std::runtime_error("custom LTYPE record missing from recipe");
}
bool headerOrder(const Tags& fields,const std::vector<int>& expected) {
    for(std::size_t begin=0u;begin+1u<fields.size();++begin) {
        if(fields[begin]!=std::make_pair(0,std::string("LTYPE"))
            ||fields[begin+1u]!=std::make_pair(5,std::string("103")))continue;
        std::vector<int> actual{fields[begin].first};auto end=begin+1u;
        while(end<fields.size()&&fields[end].first!=0)actual.push_back(fields[end++].first);
        if(actual!=expected){std::cerr<<"reordered LTYPE input fields=";for(const auto code:actual)std::cerr<<code<<',';std::cerr<<'\n';}
        return actual==expected;
    }
    return false;
}
bool reorderedOutputHeaderOrder(const std::filesystem::path& path,bool binary) {
    for(const auto& row:mlineStyleAuthorityControls::records(path,binary))if(row.type=="LTYPE") {
        bool selected=false;for(const auto& field:row.fields)if(field==std::make_pair(2,std::string("EditDash")))selected=true;
        if(!selected)continue;std::vector<int> actual{0};for(const auto& field:row.fields)actual.push_back(field.first);
        return actual==std::vector<int>{0,5,330,100,100,2,70,3,72,73,40,49,74,49,74};
    }
    return false;
}
Tags plainRecipe(bool binary) {
    const auto source=recipe(binary);Tags fields;
    for(std::size_t i=0u;i<source.size();) {
        auto end=i+1u;while(end<source.size()&&source[end].first!=0)++end;
        if(source[i]==std::make_pair(0,std::string("SECTION"))&&i+1u<source.size()&&source[i+1u].second=="OBJECTS") {
            while(end<source.size()&&source[end]!=std::make_pair(0,std::string("ENDSEC")))++end;
            i=end<source.size()?end+1u:end;continue;
        }
        if(source[i]!=std::make_pair(0,std::string("MLINE")))fields.insert(fields.end(),source.begin()+i,source.begin()+end);
        i=end;
    }
    bool entities=false;
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(*it==std::make_pair(2,std::string("ENTITIES")))entities=true;
        if(entities&&*it==std::make_pair(0,std::string("ENDSEC"))) {
            fields.insert(it,{{0,"LINE"},{5,"D100"},{330,"201"},{100,"AcDbEntity"},{8,"0"},{6,"EditDash"},
                {100,"AcDbLine"},{10,"0"},{20,"0"},{30,"0"},{11,"10"},{21,"0"},{31,"0"}});return fields;
        }
    }
    throw std::runtime_error("plain LTYPE ENTITIES boundary missing");
}
DRW_LType& provider(dx_data& data) {
    DRW_LType* found=nullptr;for(auto& value:data.lineTypes)if(value.handle==0x103u) {
        if(found)throw std::runtime_error("MLINE custom LTYPE alias");found=&value;
    }
    if(!found)throw std::runtime_error("MLINE custom LTYPE missing");return *found;
}
bool sameProvider(const DRW_LType& a,const DRW_LType& b) {
    if(a.name!=b.name||a.handle!=b.handle||a.parentHandle!=b.parentHandle||a.flags!=b.flags||a.desc!=b.desc
        ||a.size!=b.size||a.length!=b.length||a.alignment!=b.alignment||a.path!=b.path
        ||a.segments.size()!=b.segments.size()||a.shapeHandles!=b.shapeHandles||a.appData.size()!=b.appData.size()
        ||a.extData.size()!=b.extData.size()||a.reactorHandles!=b.reactorHandles||a.xDictHandle!=b.xDictHandle
        ||a.xrefBlockHandle.ref!=b.xrefBlockHandle.ref||a.xrefBlockHandle.ref64!=b.xrefBlockHandle.ref64
        ||a.synchronizedLengthCount()!=b.synchronizedLengthCount()||a.retainedSegmentTextCount()!=b.retainedSegmentTextCount())return false;
    for(std::size_t i=0u;i<a.segments.size();++i) {
        const auto& x=a.segments[i];const auto& y=b.segments[i];
        if(x.length!=y.length||x.complexShapeCode!=y.complexShapeCode||x.shapeFlags!=y.shapeFlags||x.text!=y.text
            ||x.styleHandle.ref!=y.styleHandle.ref||x.styleHandle.ref64!=y.styleHandle.ref64
            ||x.xOffset!=y.xOffset||x.yOffset!=y.yOffset||x.scale!=y.scale||x.rotation!=y.rotation)return false;
    }
    return true;
}
bool providerProof(const std::filesystem::path& path,bool binary,const std::string& description="source EditDash",int flags=0) {
    const auto rows=mlineStyleAuthorityControls::records(path,binary);const mlineStyleAuthorityControls::Row* selected=nullptr;
    const auto fields=[](const auto& row,int code){std::vector<std::string> out;for(const auto& field:row.fields)if(field.first==code)out.push_back(field.second);return out;};
    for(const auto& row:rows)if(row.type=="LTYPE"&&fields(row,2)==std::vector<std::string>{"EditDash"}) {
        if(selected)return false;selected=&row;
    }
    if(!selected||selected->section!="TABLES"||selected->id.empty()||fields(*selected,5).size()!=1u
        ||fields(*selected,330).size()!=1u||fields(*selected,3)!=std::vector<std::string>{description})return false;
    unsigned owners=0u;for(const auto& row:rows)if(row.id==selected->owner) {
        if(row.type!="TABLE"||fields(row,2)!=std::vector<std::string>{"LTYPE"})return false;++owners;
    }
    const auto nums=[&](int code,const std::vector<double>& wanted){const auto actual=fields(*selected,code);
        if(actual.size()!=wanted.size())return false;for(std::size_t i=0u;i<wanted.size();++i)if(std::stod(actual[i])!=wanted[i])return false;return true;};
    if(owners!=1u||!nums(70,{double(flags)})||!nums(72,{65})||!nums(73,{2})||!nums(40,{1.5})||!nums(49,{1,-.5})||!nums(74,{0,0}))return false;
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)) {
        if(actual.dxfReadOutcome.diagnosticAvailable)
            std::cerr<<"provider proof readback failed: "
                     <<actual.dxfReadOutcome.diagnostic.code<<" / "
                     <<actual.dxfReadOutcome.diagnostic.message<<'\n';
        return false;
    }
    unsigned matches=0u;
    for(const auto& value:actual.lineTypes)if(value.name=="EditDash") {
        if(value.flags!=flags||value.desc!=description||value.alignment!=65||value.size!=2||value.length!=1.5
            ||value.path!=std::vector<double>{1,-.5}||value.segments.size()!=2u)return false;++matches;
    }
    return matches==1u;
}
struct Corrupt:dx_iface {
    bool active=true;unsigned mode=0u;
    void writeLTypes()override {
        for(const auto& value:cData->lineTypes) {
            auto output=value;
            if(active&&value.name=="EditDash") {
                if(mode==0u)output.desc="corrupt EditDash";
                if(mode==1u)output.name="ChangedDash";
                if(mode==2u){output.path.front()=2;output.segments.front().length=2;}
                if(mode==3u)continue;
            }
            dxfW->writeLineType(&output);
        }
    }
};
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});std::size_t begin=0u,end=0u,first=fields.size(),last=fields.size(),continuous=fields.size();
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==0&&fields[i].text=="SECTION"&&fields[i+1u].text=="TABLES") {
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
        }
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);
        for(std::size_t i=0u;i<fields.size();++i)if(fields[i].code==0&&fields[i].text=="LTYPE"&&fields[i].begin>=begin&&fields[i].begin<end) {
            auto stop=i+1u;while(stop<fields.size()&&fields[stop].code!=0)++stop;
            for(auto j=i+1u;j<stop;++j)if(fields[j].code==2) {
                if(fields[j].text=="EditDash") {
                    if(first!=fields.size())return false;first=i;last=stop;
                } else if(fields[j].text=="Continuous") {
                    for(auto k=i+1u;k<stop;++k)if(fields[k].code==3) {
                        if(continuous!=fields.size())return false;
                        continuous=k;
                    }
                }
            }
        }
        if(first==fields.size()||continuous==fields.size()||!fields[continuous].text.empty())return false;
        dxfRW::DxfTablesWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        const auto rejected=[&](const std::string& changed){auto bad=view;bad.bytes=changed;
            const bool accepted=A::mlineLinetypesReplay(*this,bad),recovered=A::mlineLinetypesReplay(*this,view);
            return !accepted&&recovered;};
        if(!A::mlineLinetypesReplay(*this,view))return false;std::vector<std::size_t> dashes,flags;
        for(std::size_t i=first;i<last;++i) {
            const auto& field=fields[i];const int code=field.code;
            if(code==49)dashes.push_back(i);
            if(code==74)flags.push_back(i);
            if(code!=0&&code!=5&&code!=330&&code!=100&&code!=2&&code!=3&&code!=70&&code!=72&&code!=73&&code!=40&&code!=49&&code!=74)continue;
            auto changed=body;const auto at=field.value-begin;
            if(code==40||code==49) {
                if(binary) {
                    if(field.end<field.value||field.end-field.value!=8u)return false;std::uint64_t bits=0u;
                    for(unsigned byte=0u;byte<8u;++byte)bits|=std::uint64_t(static_cast<unsigned char>(bytes[field.value+byte]))<<(8u*byte);
                    double value=0;std::memcpy(&value,&bits,sizeof(value));value+=.25;std::memcpy(&bits,&value,sizeof(value));
                    for(unsigned byte=0u;byte<8u;++byte)changed.at(at+byte)=static_cast<char>((bits>>(8u*byte))&255u);
                } else changed.replace(at,field.end-field.value,std::to_string(std::stod(field.text)+.25)+"\n");
            } else if(code==70||code==72||code==73||code==74) {
                if(binary){if(field.end<field.value||field.end-field.value!=2u)return false;changed.at(at)^=1;}
                else {std::int64_t number=0;if(!dx_raster_output::integer(field.text,number))return false;
                    changed.replace(at,field.end-field.value,std::to_string(number+1)+"\n");}
            } else {
                auto text=at;while(changed.at(text)==' '||changed.at(text)=='\t')++text;changed.at(text)=changed.at(text)=='F'?'E':'F';
            }
            if(!rejected(changed)){std::cerr<<"MLINE LTYPE replay accepted code="<<code<<" binary="<<binary<<'\n';return false;}++corruptions;
        }
        if(dashes.size()!=2u)return false;const auto& a=fields[dashes[0]];const auto& b=fields[dashes[1]];
        auto swapped=body;const auto x=body.substr(a.value-begin,a.end-a.value),y=body.substr(b.value-begin,b.end-b.value);
        swapped.replace(b.value-begin,b.end-b.value,x);swapped.replace(a.value-begin,a.end-a.value,y);
        if(!rejected(swapped))return false;++corruptions;
        if(flags.size()!=2u)return false;
        // The admitted source default does not relax the actual writer profile:
        // both emitted flags must still be explicit and inspected.
        for(unsigned omitted=1u;omitted<=3u;++omitted) {
            auto changed=body;
            for(unsigned j=2u;j--;)if(omitted&(1u<<j)) {
                const auto& flag=fields[flags[j]];changed.erase(flag.begin-begin,flag.end-flag.begin);
            }
            if(!rejected(changed))return false;++corruptions;
        }
        const auto& description=fields[continuous];
        auto changed=body;
        changed.insert(description.value-begin,"Solid line");
        if(!rejected(changed))return false;++corruptions;
        changed=body;
        changed.erase(description.begin-begin,description.end-description.begin);
        if(!rejected(changed))return false;++corruptions;
        return corruptions==21u&&dx_iface::finalizeDxfWrite();
    }
};
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"ltype-input.dxf",output=dir/"ltype-output.dxf";
    std::size_t profiles=0u,readbacks=0u,copyRefusals=0u,preflightRefusals=0u,lateRefusals=0u,retries=0u,corruptions=0u,compatibility=0u,sourceIndexRefusals=0u;
    std::size_t plannerFaults=0u,plannerUnreached=0u,normalizedAdvisory=0u,reorderedProfiles=0u,reorderedReadbacks=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE LTYPE provider line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
        <<" copyRefusals="<<copyRefusals<<" preflightRefusals="<<preflightRefusals<<" lateRefusals="<<lateRefusals
        <<" plannerFaults="<<plannerFaults<<" plannerUnreached="<<plannerUnreached<<" normalizedAdvisory="<<normalizedAdvisory<<'\n';return false;};
    const auto complete=[&](bool binary) {
        return providerProof(output,binary)&&mlineStyleAuthorityControls::proof(output,binary,"EFFECTIVE_STYLE",false,false,"AC1027","OLD_ENTITY_NAME","EditDash");
    };
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        Corrupt adapter;adapter.active=false;dx_data data;
        if(!write(input,recipe(sourceBinary),sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto original=provider(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary)
            ||!sameProvider(provider(data),original)||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return fail(__LINE__);
        ++readbacks;
        for(unsigned mode=0u;mode<4u;++mode) {
            adapter.active=true;adapter.mode=mode;sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!sameProvider(provider(data),original)
                ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return fail(__LINE__);++copyRefusals;
            adapter.active=false;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary)
                ||!sameProvider(provider(data),original))return fail(__LINE__);++readbacks;++retries;
        }
        ++profiles;
    }
    for(bool binary:{false,true}) {
        const auto fields=reorderedRecipe(binary);
        if(!headerOrder(fields,{0,5,330,100,100,3,40,2,73,70,72,49,74,49,74}))return fail(__LINE__);
        dx_iface adapter;dx_data data;
        if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto original=provider(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!A::mlineLinetypeProofBound(adapter,0x103u)||!providerProof(output,binary)
            ||!reorderedOutputHeaderOrder(output,binary)
            ||!mlineStyleAuthorityControls::proof(output,binary,"EFFECTIVE_STYLE",false,false,"AC1027","OLD_ENTITY_NAME","EditDash")
            ||!sameProvider(provider(data),original)||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return fail(__LINE__);
        ++reorderedProfiles;++reorderedReadbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<8u;++kind) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto saved=data.lineTypes;auto& value=provider(data);
        if(kind==0u)value.desc="changed before preflight";
        if(kind==1u)value.name="OtherDash";
        if(kind==2u)value.parentHandle=0x203u;
        if(kind==3u)value.flags=16;
        if(kind==4u){value.path.front()=2;value.segments.front().length=2;}
        if(kind==5u)value.length=2.5;
        if(kind==6u)data.lineTypes.remove_if([](const auto& row){return row.handle==0x103u;});
        if(kind==7u)data.lineTypes.push_back(value);
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++preflightRefusals;
        data.lineTypes=saved;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<5u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto saved=data.lineTypes;std::function<void()> restore;
        adapter.change=[&] {
            auto& value=provider(data);
            if(kind==0u)value.desc="late description";
            if(kind==1u)value.name="LateDash";
            if(kind==2u)value.parentHandle=0x203u;
            if(kind==3u){value.path.front()=2;value.segments.front().length=2;}
            if(kind==4u)restore=A::removeMLineLinetypeOrigin(data,0x103u);
        };
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++lateRefusals;
        adapter.active=false;if(restore)restore();data.lineTypes=saved;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool late:{false,true}) {
        materialBodyControls::Editing adapter;adapter.active=late;adapter.phase=3u;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto original=provider(data);std::function<void()> restore;
        if(late)adapter.change=[&]{restore=A::misbindMLineLinetypeName(data);};
        else restore=A::misbindMLineLinetypeName(data);
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!restore
            ||!sameProvider(provider(data),original))return fail(__LINE__);++sourceIndexRefusals;
        adapter.active=false;restore();
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)||!complete(false)
            ||!sameProvider(provider(data),original))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary))return fail(__LINE__);
        const auto saved=data.lineTypes;const auto raw=mlineStyleBodyTransactionControls::raw(data);const auto style=data.mLineStyles.front();
        const auto unchanged=[&] {
            if(data.lineTypes.size()!=saved.size()||!std::equal(data.lineTypes.begin(),data.lineTypes.end(),saved.begin(),sameProvider)
                ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE")
                ||!mlineStyleBodyTransactionControls::aciRawUnchanged(raw,mlineStyleBodyTransactionControls::raw(data)))return false;
            const auto& actual=data.mLineStyles.front();
            if(actual.description!=style.description||actual.flags!=style.flags||actual.fillColor!=style.fillColor
                ||actual.startAngle!=style.startAngle||actual.endAngle!=style.endAngle||actual.elements.size()!=style.elements.size())return false;
            for(std::size_t i=0u;i<style.elements.size();++i)if(actual.elements[i].offset!=style.elements[i].offset
                ||actual.elements[i].color!=style.elements[i].color||actual.elements[i].linetype!=style.elements[i].linetype)return false;
            return true;
        };
        for(long offset:{0L,4L,16L,64L}) {
            sentinel(output);const auto before=materialFailedAllocations;
            const bool prepared=A::prepareMLineLinetypes(adapter,offset),injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!unchanged())return fail(__LINE__);
            if(injected)++plannerFaults;else ++plannerUnreached;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary)||!unchanged())return fail(__LINE__);
            ++readbacks;++retries;
        }
    }
    {
        auto fields=recipe(false);bool custom=false;unsigned lengths=0u;
        for(auto& field:fields) {
            if(field.first==0)custom=false;
            if(field==std::make_pair(5,std::string("103")))custom=true;
            if(custom&&field.first==40){field.second="99";++lengths;}
        }
        dx_iface adapter;dx_data data;
        if(lengths!=1u||!write(input,fields,false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||provider(data).length!=1.5)return fail(__LINE__);
        const auto original=provider(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)||!complete(false)
            ||!A::mlineLinetypeProofAbsent(adapter)||!sameProvider(provider(data),original)
            ||!mlineStyleAuthorityControls::callerUnchanged(data,"EFFECTIVE_STYLE"))return fail(__LINE__);
        ++readbacks;++normalizedAdvisory;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(binary),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"ltype-proof-bin.dxf":"ltype-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!complete(binary))return fail(__LINE__);
        corruptions+=replay.corruptions;++readbacks;
    }
    for(bool binary:{false,true})for(bool legacy:{false,true}) {
        auto fields=legacy?withProvider(mlineStyleAuthorityControls::legacyConsumerRecipe(binary)):plainRecipe(binary);
        const auto version=legacy?"AC1015":"AC1027";const auto v=legacy?DRW::AC1015:DRW::AC1027;dx_iface adapter;dx_data data;
        if(!write(input,fields,binary,version)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto original=provider(data);
        if(!adapter.fileExport(output.string(),v,binary,&data,false,true)||!providerProof(output,binary)
            ||!sameProvider(provider(data),original))return fail(__LINE__);
        if(legacy) {
            if(!mlineStyleAuthorityControls::proof(output,binary,"OLD_BODY_NAME",false,false,"AC1015","OLD_BODY_NAME","EditDash"))return fail(__LINE__);
        } else if(!data.mLineStyles.empty()||!data.mBlock||data.mBlock->ent.size()!=1u||data.mBlock->ent.front()->eType!=DRW::LINE)return fail(__LINE__);
        ++readbacks;++compatibility;
    }
    std::cout<<"MLINE LTYPE provider profiles="<<profiles<<"; readbacks="<<readbacks<<"; copyRefusals="<<copyRefusals
        <<"; preflightRefusals="<<preflightRefusals<<"; lateRefusals="<<lateRefusals<<"; retries="<<retries
        <<"; corruptions="<<corruptions<<"; compatibility="<<compatibility<<"; sourceIndexRefusals="<<sourceIndexRefusals
        <<"; plannerFaults="<<plannerFaults<<"; plannerUnreached="<<plannerUnreached<<"; normalizedAdvisory="<<normalizedAdvisory
        <<"; reorderedProfiles="<<reorderedProfiles<<"; reorderedReadbacks="<<reorderedReadbacks<<'\n';
    return profiles==4u&&readbacks==93u&&copyRefusals==16u&&preflightRefusals==16u&&lateRefusals==40u
        &&retries==82u&&corruptions==42u&&compatibility==4u&&sourceIndexRefusals==2u
        &&plannerFaults>0u&&plannerFaults+plannerUnreached==8u&&normalizedAdvisory==1u
        &&reorderedProfiles==2u&&reorderedReadbacks==2u;
}
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-ltype-provider-profiles-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=run(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE LTYPE provider evidence: "<<dir<<'\n';
    return passed;
}
}

namespace mlineLtypeAppIdXdataControls {
using namespace materialConsumerControls;
using namespace mlineLtypeProviderControls;
constexpr const char* appName="MLINE_LTYPE_XDATA";
constexpr const char* payload="provider-owned-xdata";
constexpr std::uint32_t appRecordHandle=0x1F1u;
constexpr const char* secondAppName="MLINE_LTYPE_XDATA_2";
constexpr const char* secondPayload="second-provider-owned-xdata";
constexpr std::uint32_t secondAppRecordHandle=0x1F2u;
constexpr const char* thirdAppName="MLINE_LTYPE_XDATA_3";
constexpr const char* thirdPayload="third-provider-owned-xdata";
constexpr std::uint32_t thirdAppRecordHandle=0x1F3u;
constexpr const char* fourthAppName="MLINE_LTYPE_XDATA_4";
constexpr const char* fourthPayload="fourth-provider-owned-xdata";
constexpr std::uint32_t fourthAppRecordHandle=0x1F4u;
constexpr const char* fifthAppName="MLINE_LTYPE_XDATA_5";
constexpr const char* fifthPayload="fifth-provider-owned-xdata";
constexpr std::uint32_t fifthAppRecordHandle=0x1F5u;
constexpr const char* sixthAppName="MLINE_LTYPE_XDATA_6";
constexpr const char* sixthPayload="sixth-provider-owned-xdata";
constexpr std::uint32_t sixthAppRecordHandle=0x1F6u;
constexpr const char* seventhAppName="MLINE_LTYPE_XDATA_7";
constexpr const char* seventhPayload="seventh-provider-owned-xdata";
constexpr std::uint32_t seventhAppRecordHandle=0x1F7u;
constexpr const char* eighthAppName="MLINE_LTYPE_XDATA_8";
constexpr const char* eighthPayload="eighth-provider-owned-xdata";
constexpr std::uint32_t eighthAppRecordHandle=0x1F8u;
constexpr const char* referencedLineHandle="A900";
constexpr const char* secondReferencedLineHandle="A902";
constexpr const char* thirdReferencedLineHandle="A903";
constexpr const char* fourthReferencedLineHandle="A904";
constexpr const char* fifthReferencedLineHandle="A905";

Tags source(bool binary,int appFlags=0) {
    auto fields=recipe(binary);
    std::size_t tablesEnd=fields.size();bool inTables=false;
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&fields[i+1u]==std::make_pair(2,std::string("TABLES")))inTables=true;
        else if(inTables&&fields[i]==std::make_pair(0,std::string("ENDSEC"))){tablesEnd=i;break;}
    }
    if(tablesEnd==fields.size())throw std::runtime_error("LTYPE XDATA TABLES section missing");
    std::size_t appBegin=fields.size(),appEnd=fields.size();
    for(std::size_t i=0u;i+1u<tablesEnd;++i)if(fields[i]==std::make_pair(0,std::string("TABLE"))
        &&fields[i+1u]==std::make_pair(2,std::string("APPID"))) {
        appBegin=i;for(std::size_t j=i+2u;j<tablesEnd;++j)if(fields[j]==std::make_pair(0,std::string("ENDTAB"))){appEnd=j;break;}break;
    }
    const Tags record{{0,"APPID"},{5,"1F1"},{330,"1F0"},{100,"AcDbSymbolTableRecord"},
        {100,"AcDbRegAppTableRecord"},{2,appName},{70,std::to_string(appFlags)}};
    if(appBegin==fields.size()) {
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd),
            {{0,"TABLE"},{2,"APPID"},{5,"1F0"},{330,"0"},{100,"AcDbSymbolTable"},{70,"1"}});
        tablesEnd+=6u;
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd),record.begin(),record.end());
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd+record.size()),{{0,"ENDTAB"}});
    } else {
        if(appEnd==fields.size())throw std::runtime_error("LTYPE XDATA APPID table is unterminated");
        bool count=false;
        for(std::size_t i=appBegin+2u;i<appEnd;++i)if(fields[i].first==70) {
            fields[i].second=std::to_string(std::stoi(fields[i].second)+1);count=true;break;
        }
        if(!count)throw std::runtime_error("LTYPE XDATA APPID capacity missing");
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),record.begin(),record.end());
    }
    bool provider=false,selected=false,ltypeXdata=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i].first==0){provider=fields[i].second=="LTYPE";selected=false;}
        if(provider&&fields[i]==std::make_pair(2,std::string("EditDash")))selected=true;
        if(selected&&fields[i].first==0)throw std::runtime_error("LTYPE XDATA provider boundary moved");
        if(selected&&i+1u<fields.size()&&fields[i+1u].first==0) {
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i+1u),{{1001,appName},{1000,payload}});
            ltypeXdata=true;break;
        }
    }
    if(!ltypeXdata)throw std::runtime_error("LTYPE XDATA provider missing");
    if(appFlags==64) {
        bool entityXdata=false;
        for(std::size_t i=0u;i<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("MLINE"))) {
            std::size_t end=i+1u;bool selectedEntity=false;
            for(;end<fields.size()&&fields[end].first!=0;++end)
                if(fields[end]==std::make_pair(5,std::string("D100")))selectedEntity=true;
            if(selectedEntity) {
                fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(end),{{1001,appName},{1000,payload}});
                entityXdata=true;break;
            }
        }
        if(!entityXdata)throw std::runtime_error("APPID flag-64 entity reference missing");
    }
    return fields;
}

Tags sourceWithEntityHandleXdata(bool binary,bool includeStringPayload=false,
                                bool includeSecondEntityHandle=false,
                                bool includeThirdEntityHandle=false,
                                bool includeFourthEntityHandle=false,
                                bool includeFifthEntityHandle=false) {
    if(includeThirdEntityHandle&&!includeSecondEntityHandle)
        throw std::runtime_error("third LTYPE entity reference requires the second");
    if(includeFourthEntityHandle&&!includeThirdEntityHandle)
        throw std::runtime_error("fourth LTYPE entity reference requires the third");
    if(includeFifthEntityHandle&&!includeFourthEntityHandle)
        throw std::runtime_error("fifth LTYPE entity reference requires the fourth");
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),
        ordinary.begin(),ordinary.end());
    if(first==fields.end())
        throw std::runtime_error("LTYPE entity-reference XDATA pair missing");
    const auto at=fields.erase(first,
        first+static_cast<std::ptrdiff_t>(ordinary.size()));
    Tags typed{{1001,appName}};
    if(includeStringPayload)typed.emplace_back(1000,payload);
    typed.emplace_back(1005,referencedLineHandle);
    if(includeSecondEntityHandle)
        typed.emplace_back(1005,secondReferencedLineHandle);
    if(includeThirdEntityHandle)
        typed.emplace_back(1005,thirdReferencedLineHandle);
    if(includeFourthEntityHandle)
        typed.emplace_back(1005,fourthReferencedLineHandle);
    if(includeFifthEntityHandle)
        typed.emplace_back(1005,fifthReferencedLineHandle);
    fields.insert(at,typed.begin(),typed.end());
    auto end=fields.end();bool entities=false;
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(*it==std::make_pair(2,std::string("ENTITIES")))entities=true;
        else if(entities&&*it==std::make_pair(0,std::string("ENDSEC"))) {
            end=it;break;
        }
    }
    if(end==fields.end())
        throw std::runtime_error("LTYPE entity-reference ENTITIES section missing");
    std::size_t insertAt=static_cast<std::size_t>(end-fields.begin());
    const auto line=[&](const char* handle,const char* x1,const char* y1,
                        const char* z1,const char* x2,const char* y2,
                        const char* z2) {
        const Tags record{{0,"LINE"},{5,handle},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbLine"},
            {10,x1},{20,y1},{30,z1},{11,x2},{21,y2},{31,z2}};
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(insertAt),
                      record.begin(),record.end());
        insertAt+=record.size();
    };
    line(referencedLineHandle,"1.25","-2.5","3.75","4.5","5.5","6.5");
    if(includeSecondEntityHandle)
        line(secondReferencedLineHandle,"7.5","8.5","9.5","10.5","11.5","12.5");
    if(includeThirdEntityHandle)
        line(thirdReferencedLineHandle,"13.5","14.5","15.5","16.5","17.5","18.5");
    if(includeFourthEntityHandle)
        line(fourthReferencedLineHandle,"19.5","20.5","21.5","22.5","23.5","24.5");
    if(includeFifthEntityHandle)
        line(fifthReferencedLineHandle,"25.5","26.5","27.5","28.5","29.5","30.5");
    return fields;
}

Tags withXdataTargetTextStyle(Tags fields) {
    std::size_t tablesEnd=fields.size();
    bool inTables=false;
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&fields[i+1u]==std::make_pair(2,std::string("TABLES"))) {
            inTables=true;
            continue;
        }
        if(inTables&&fields[i]==std::make_pair(0,std::string("ENDSEC"))) {
            tablesEnd=i;
            break;
        }
    }
    if(tablesEnd==fields.size())
        throw std::runtime_error("TEXT XDATA target TABLES section missing");
    const Tags styleTable{{0,"TABLE"},{2,"STYLE"},{5,"1E2"},
        {100,"AcDbSymbolTable"},{70,"1"},
        {0,"STYLE"},{5,"1E3"},{330,"1E2"},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbTextStyleTableRecord"},
        {2,"XDATA_TARGET_STYLE"},{70,"0"},{40,"0"},{41,"0.8"},
        {50,"3"},{71,"0"},{42,"2.5"},{3,"txt"},{4,""},
        {0,"ENDTAB"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tablesEnd),
                  styleTable.begin(),styleTable.end());
    return fields;
}

Tags sourceWithManyEntityHandleXdata(bool binary,
                                    const std::vector<std::string>& handles) {
    if(handles.size()<2u)
        throw std::runtime_error("multi-reference LTYPE XDATA needs at least two handles");
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto first=std::search(fields.begin(),fields.end(),
        ordinary.begin(),ordinary.end());
    if(first==fields.end())
        throw std::runtime_error("multi-reference LTYPE XDATA pair missing");
    const auto at=fields.erase(first,
        first+static_cast<std::ptrdiff_t>(ordinary.size()));
    Tags typed{{1001,appName},{1000,payload}};
    for(const auto& handle:handles)typed.emplace_back(1005,handle);
    fields.insert(at,typed.begin(),typed.end());
    auto end=fields.end();bool entities=false;
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(*it==std::make_pair(2,std::string("ENTITIES")))entities=true;
        else if(entities&&*it==std::make_pair(0,std::string("ENDSEC"))) {
            end=it;break;
        }
    }
    if(end==fields.end())
        throw std::runtime_error("multi-reference LTYPE ENTITIES section missing");
    std::size_t insertAt=static_cast<std::size_t>(end-fields.begin());
    for(std::size_t i=0u;i<handles.size();++i) {
        const double startX=i==0u?1.25:1.5+6.0*static_cast<double>(i);
        const std::string x=std::to_string(startX);
        const Tags line{{0,"LINE"},{5,handles[i]},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbLine"},
            {10,x},{20,"0"},{30,"0"},{11,x},{21,"1"},{31,"1"}};
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(insertAt),
                      line.begin(),line.end());
        insertAt+=line.size();
    }
    return fields;
}

Tags sourceWithAttdefEntityHandleXdata(bool binary) {
    auto fields=source(binary);
    const Tags ordinary{{1001,appName},{1000,payload}};
    const auto provider=std::search(fields.begin(),fields.end(),
        ordinary.begin(),ordinary.end());
    if(provider==fields.end())
        throw std::runtime_error("ENTITIES ATTDEF LTYPE XDATA host missing");
    const auto at=fields.erase(provider,
        provider+static_cast<std::ptrdiff_t>(ordinary.size()));
    fields.insert(at,{{1001,appName},{1000,payload},{1005,"A900"}});
    auto end=fields.end();bool entities=false;
    for(auto it=fields.begin();it!=fields.end();++it) {
        if(*it==std::make_pair(2,std::string("ENTITIES")))entities=true;
        else if(entities&&*it==std::make_pair(0,std::string("ENDSEC"))) {
            end=it;break;
        }
    }
    if(end==fields.end())
        throw std::runtime_error("ENTITIES ATTDEF section missing");
    const Tags attdef{{0,"ATTDEF"},{5,"A900"},{330,"201"},
        {100,"AcDbEntity"},{8,"0"},{100,"AcDbText"},
        {10,"1.25"},{20,"2.5"},{30,"3.75"},{40,"2.5"},
        {1,"TARGET_DEFAULT"},{7,"STANDARD"},{11,"4.5"},
        {21,"5.5"},{31,"6.5"},{50,"30"},
        {210,"0"},{220,"0"},{230,"1"},
        {100,"AcDbAttributeDefinition"},{3,"TARGET_PROMPT"},
        {2,"TARGET_TAG"},{70,"0"},{73,"0"},{74,"0"},{280,"0"}};
    fields.insert(end,attdef.begin(),attdef.end());
    return fields;
}

Tags sourceWithWipeoutEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,wipeoutInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]
                ==std::make_pair(2,std::string("ENTITIES"));
            continue;
        }
        if(inEntities&&fields[i]==std::make_pair(0,std::string("ENDSEC")))
            break;
        if(!inEntities||fields[i]!=std::make_pair(0,std::string("LINE"))
            ||i+1u>=fields.size()
            ||fields[i+1u]!=std::make_pair(5,std::string("A900")))
            continue;
        std::size_t end=i+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(end==fields.size())break;
        const Tags wipeout{{0,"WIPEOUT"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbWipeout"},{90,"0"},
            {10,"1"},{20,"2"},{30,"3"},
            {11,"4"},{21,"5"},{31,"6"},
            {12,"0"},{22,"0"},{32,"1"},{13,"10"},{23,"20"},
            {340,"0"},{70,"0"},{280,"1"},{281,"60"},
            {282,"55"},{283,"5"},{360,"0"},
            {71,"2"},{91,"3"},{14,"0"},{24,"0"},
            {14,"2"},{24,"0"},{14,"1"},{24,"1"},{290,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      wipeout.begin(),wipeout.end());
        wipeoutInserted=true;
        break;
    }
    if(!wipeoutInserted)
        throw std::runtime_error("WIPEOUT XDATA target source missing");
    return fields;
}

Tags viewportXdataTarget(std::string_view owner) {
    return {{0,"VIEWPORT"},{5,"A900"},{330,std::string(owner)},
        {100,"AcDbEntity"},{8,"0"},{100,"AcDbViewport"},
        {10,"4"},{20,"5"},{30,"0"},{40,"205"},{41,"156"},
        {68,"1"},{69,"42"},{12,"128.5"},{22,"97.5"},
        {16,"0"},{26,"0"},{36,"1"},
        {17,"0"},{27,"0"},{37,"0"},{45,"50"}};
}

Tags sourceWithViewportEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,viewportInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]
                ==std::make_pair(2,std::string("ENTITIES"));
            continue;
        }
        if(inEntities&&fields[i]==std::make_pair(0,std::string("ENDSEC")))
            break;
        if(!inEntities||fields[i]!=std::make_pair(0,std::string("LINE"))
            ||i+1u>=fields.size()
            ||fields[i+1u]!=std::make_pair(5,std::string("A900")))
            continue;
        std::size_t end=i+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(end==fields.size())break;
        const Tags viewport=viewportXdataTarget("201");
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      viewport.begin(),viewport.end());
        viewportInserted=true;
        break;
    }
    if(!viewportInserted)
        throw std::runtime_error("VIEWPORT XDATA target source missing");
    return fields;
}
}
}

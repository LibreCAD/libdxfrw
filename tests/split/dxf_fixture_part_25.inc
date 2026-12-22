namespace {
namespace mlineConsumedOffsetControls {
template<typename OffsetRange>
bool fillParameterOutputProof(const std::filesystem::path& path,bool binary,
        const OffsetRange& expectedOffsets,unsigned fillParamCount=2u,
        bool corruptLastFill=false,unsigned vertexCount=3u,int entityFlags=13) {
    const std::size_t elementCount=expectedOffsets.size();
    if(elementCount<2u||elementCount>UINT8_MAX||vertexCount<2u||vertexCount>4u
        ||(fillParamCount!=2u&&fillParamCount!=4u))return false;
    const double minimumOffset=*std::min_element(expectedOffsets.begin(),expectedOffsets.end());
    const auto expectedParameter=[&](unsigned profile,unsigned vertex,std::size_t element) {
        const double shift=justification(profile)==2u?-minimumOffset:0.0;
        return parameterForOffset(profile,vertex,expectedOffsets[element],shift,vertexCount);
    };
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    unsigned styles=0u,consumers=0u;
    for(const auto& row:rows) {
        if(row.type=="MLINESTYLE") {
            const auto offsets=values(row,49);
            if(offsets.size()!=elementCount)return false;
            for(std::size_t i=0u;i<elementCount;++i)
                if(!close(std::stod(offsets[i]),expectedOffsets[i]))return false;
            ++styles;
        }
        if(row.type!="MLINE")continue;
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        if(profile>1u||row.section!=(profile?"BLOCKS":"ENTITIES")
            ||!oneNumber(row,71,entityFlags)||!oneNumber(row,72,vertexCount)
            ||!oneNumber(row,73,static_cast<int>(elementCount)))return false;
        const auto lineParams=values(row,41),fillCounts=values(row,75),fillParams=values(row,42);
        if(lineParams.size()!=vertexCount*elementCount*2u||fillCounts.size()!=vertexCount*elementCount
            ||fillParams.size()!=vertexCount*elementCount*fillParamCount)return false;
        std::size_t lineAt=0u,fillAt=0u;
        for(unsigned vertex=0u;vertex<vertexCount;++vertex)for(std::size_t element=0u;element<elementCount;++element) {
            const double expected=expectedParameter(profile,vertex,element);
            if(!close(std::stod(lineParams[lineAt++]),expected)
                ||std::stod(lineParams[lineAt++])!=0.0
                ||std::stod(fillCounts[vertex*elementCount+element])!=static_cast<double>(fillParamCount))return false;
            const bool corrupt=corruptLastFill&&profile==1u&&vertex+1u==vertexCount&&element+1u==elementCount;
            if(!close(std::stod(fillParams[fillAt++]),expected+(corrupt?.25:0.0))
                ||std::stod(fillParams[fillAt++])!=0.0)return false;
            if(fillParamCount==4u&&(!close(std::stod(fillParams[fillAt++]),expected+1.0)
                ||std::stod(fillParams[fillAt++])!=1.0))return false;
        }
        ++consumers;
    }
    if(styles!=1u||consumers!=2u)return false;
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().elements.size()!=elementCount)return false;
    for(std::size_t i=0u;i<elementCount;++i)
        if(!close(actual.mLineStyles.front().elements[i].offset,expectedOffsets[i]))return false;
    const auto lines=mlineStyleAuthorityControls::consumers(actual);
    if(lines.size()!=2u)return false;
    for(unsigned profile=0u;profile<2u;++profile) {
        const auto& line=*lines[profile];
        if(line.openClosed!=entityFlags||line.numVerts!=vertexCount||line.numLines!=elementCount
            ||line.vertlist.size()!=vertexCount)return false;
        for(unsigned vertex=0u;vertex<vertexCount;++vertex)for(std::size_t element=0u;element<elementCount;++element) {
            const double expected=expectedParameter(profile,vertex,element);
            const auto& point=line.vertlist[vertex];
            const bool corrupt=corruptLastFill&&profile==1u&&vertex+1u==vertexCount&&element+1u==elementCount;
            if(point.segParms.size()!=elementCount||point.areaFillParms.size()!=elementCount
                ||point.segParms[element].size()!=2u||point.areaFillParms[element].size()!=fillParamCount
                ||!close(point.segParms[element][0],expected)||point.segParms[element][1]!=0.0
                ||!close(point.areaFillParms[element][0],expected+(corrupt?.25:0.0))
                ||point.areaFillParms[element][1]!=0.0)return false;
            if(fillParamCount==4u&&(!close(point.areaFillParms[element][2],expected+1.0)
                ||!close(point.areaFillParms[element][3],1.0)))return false;
        }
    }
    return true;
}
bool recordSpan(const Tags& fields,const std::string& type,const std::string& handle,
        std::size_t& begin,std::size_t& end) {
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]!=std::make_pair(0,type))continue;
        std::size_t stop=i+1u;while(stop<fields.size()&&fields[stop].first!=0)++stop;
        for(std::size_t j=i+1u;j<stop;++j)if(fields[j]==std::make_pair(5,handle)) {
            begin=i;end=stop;return true;
        }
        i=stop-1u;
    }
    return false;
}
void setStyleValues(Tags& fields,const std::string& handle) {
    std::size_t begin=0u,end=0u;
    if(!recordSpan(fields,"MLINESTYLE",handle,begin,end))throw std::runtime_error("retarget geometry style missing");
    setRecordValue(fields,begin,end,70,"2");
    setRecordValue(fields,begin,end,49,number(beforeOffsets[0]),0u);
    setRecordValue(fields,begin,end,49,number(beforeOffsets[1]),1u);
}
Tags retargetRecipe(bool binary,bool corrupt=false,bool targetOffsetDiffers=false,
        int entityFlags=1) {
    auto fields=mlineRetargetControls::recipe(binary);
    const auto geometryFields=recipe(binary,corrupt);
    for(const auto& handle:std::array<std::string,2>{{"D100","D101"}}) {
        std::size_t destinationBegin=0u,destinationEnd=0u,sourceBegin=0u,sourceEnd=0u;
        if(!recordSpan(fields,"MLINE",handle,destinationBegin,destinationEnd)
            ||!recordSpan(geometryFields,"MLINE",handle,sourceBegin,sourceEnd))
            throw std::runtime_error("retarget geometry consumer missing");
        const auto destinationMarker=std::find(fields.begin()+static_cast<std::ptrdiff_t>(destinationBegin),
            fields.begin()+static_cast<std::ptrdiff_t>(destinationEnd),std::make_pair(100,std::string("AcDbMline")));
        const auto sourceMarker=std::find(geometryFields.begin()+static_cast<std::ptrdiff_t>(sourceBegin),
            geometryFields.begin()+static_cast<std::ptrdiff_t>(sourceEnd),std::make_pair(100,std::string("AcDbMline")));
        if(destinationMarker==fields.begin()+static_cast<std::ptrdiff_t>(destinationEnd)
            ||sourceMarker==geometryFields.begin()+static_cast<std::ptrdiff_t>(sourceEnd))
            throw std::runtime_error("retarget geometry subclass missing");
        const auto destinationSuffix=static_cast<std::size_t>(destinationMarker-fields.begin())+1u;
        const auto sourceSuffix=static_cast<std::size_t>(sourceMarker-geometryFields.begin())+1u;
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(destinationSuffix),
            fields.begin()+static_cast<std::ptrdiff_t>(destinationEnd));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(destinationSuffix),
            geometryFields.begin()+static_cast<std::ptrdiff_t>(sourceSuffix),
            geometryFields.begin()+static_cast<std::ptrdiff_t>(sourceEnd));
    }
    for(const auto& handle:std::array<std::string,2>{{"D100","D101"}}) {
        std::size_t begin=0u,end=0u;
        if(!recordSpan(fields,"MLINE",handle,begin,end))
            throw std::runtime_error("retarget entity-flag consumer missing");
        setRecordValue(fields,begin,end,71,std::to_string(entityFlags));
    }
    setStyleValues(fields,"D");setStyleValues(fields,"D2");
    if(targetOffsetDiffers) {
        std::size_t begin=0u,end=0u;if(!recordSpan(fields,"MLINESTYLE","D2",begin,end))
            throw std::runtime_error("retarget offset target style missing");
        setRecordValue(fields,begin,end,49,number(afterOffsets[0]),0u);
    }
    return fields;
}
constexpr unsigned retargetRemovalMaxSourceCount=32u;
double retargetAppendSourceOffset(unsigned element) {
    if(element==2u)return -1.25;
    if(element>=3u)return -2.0-.75*static_cast<double>(element-3u);
    throw std::runtime_error("retarget append source offset index");
}
Tags retargetAppendRecipe(bool binary,unsigned sourceCount) {
    auto fields=retargetRecipe(binary);
    if(sourceCount<2u||sourceCount>retargetRemovalMaxSourceCount)throw std::runtime_error("unsupported retarget append source count");
    std::vector<double> offsets{beforeOffsets[0],beforeOffsets[1]};
    for(unsigned element=2u;element<sourceCount;++element)offsets.push_back(retargetAppendSourceOffset(element));
    if(sourceCount==2u)return fields;
    std::vector<std::pair<int,std::string>> extraTuples;
    for(unsigned element=2u;element<sourceCount;++element)
        extraTuples.insert(extraTuples.end(),{{49,number(offsets[element])},
            {62,std::to_string(static_cast<int>(element)+2)},{6,(element%2u)==0u?"ByLayer":"Continuous"}});
    for(const auto& handle:std::array<std::string,2>{{"D","D2"}}) {
        std::size_t begin=0u,end=0u;
        if(!recordSpan(fields,"MLINESTYLE",handle,begin,end))throw std::runtime_error("multi-element retarget style missing");
        setRecordValue(fields,begin,end,71,std::to_string(sourceCount));
        const auto count=std::find(fields.begin()+static_cast<std::ptrdiff_t>(begin),
            fields.begin()+static_cast<std::ptrdiff_t>(end),std::make_pair(71,std::to_string(sourceCount)));
        if(count==fields.begin()+static_cast<std::ptrdiff_t>(end))throw std::runtime_error("multi-element retarget count missing");
        auto tuple=count+1;
        for(unsigned i=0u;i<2u;++i) {
            if(std::distance(tuple,fields.begin()+static_cast<std::ptrdiff_t>(end))<3
                ||tuple->first!=49||(tuple+1)->first!=62||(tuple+2)->first!=6)
                throw std::runtime_error("multi-element retarget source tuple missing");
            tuple+=3;
        }
        fields.insert(tuple,extraTuples.begin(),extraTuples.end());
    }
    for(const auto& handle:std::array<std::string,2>{{"D100","D101"}}) {
        std::size_t begin=0u,end=0u;
        if(!recordSpan(fields,"MLINE",handle,begin,end))throw std::runtime_error("multi-element retarget consumer missing");
        const unsigned profile=handle=="D100"?0u:1u;
        setRecordValue(fields,begin,end,73,std::to_string(sourceCount));
        const auto marker=std::find(fields.begin()+static_cast<std::ptrdiff_t>(begin),
            fields.begin()+static_cast<std::ptrdiff_t>(end),std::make_pair(100,std::string("AcDbMline")));
        if(marker==fields.begin()+static_cast<std::ptrdiff_t>(end))throw std::runtime_error("multi-element retarget MLINE subclass missing");
        const auto basePoint=std::find_if(marker+1,fields.begin()+static_cast<std::ptrdiff_t>(end),
            [](const auto& field){return field.first==10;});
        if(basePoint==fields.begin()+static_cast<std::ptrdiff_t>(end))throw std::runtime_error("multi-element retarget base point missing");
        Tags generated;const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        generated.insert(generated.end(),{{10,number(vertices.front().first.x)},{20,number(vertices.front().first.y)},
            {30,number(vertices.front().first.z)},{210,number(ext.x)},{220,number(ext.y)},{230,number(ext.z)}});
        const double minimum=*std::min_element(offsets.begin(),offsets.end());
        const double shift=justification(profile)==2u?-minimum:0.0;
        for(unsigned vertex=0u;vertex<vertices.size();++vertex) {
            const auto& point=vertices[vertex].first;const auto& direction=vertices[vertex].second;
            const auto miterVector=miter(profile,vertices,vertex);
            generated.insert(generated.end(),{{11,number(point.x)},{21,number(point.y)},{31,number(point.z)},
                {12,number(direction.x)},{22,number(direction.y)},{32,number(direction.z)},
                {13,number(miterVector.x)},{23,number(miterVector.y)},{33,number(miterVector.z)}});
            for(const double offset:offsets)generated.insert(generated.end(),{{74,"2"},
                {41,number(parameterForStyle(profile,vertex,offset,shift,90.0,90.0))},{41,number(0.0)},{75,"0"}});
        }
        const auto suffix=static_cast<std::size_t>(basePoint-fields.begin());
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(suffix),fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(suffix),generated.begin(),generated.end());
    }
    return fields;
}
bool retargetOutputProof(const std::filesystem::path& path,bool binary,
        const std::array<double,2>& targetOffsets=afterOffsets,double targetStartAngle=90.0,double targetEndAngle=90.0,
        int targetFlags=2,int entityFlags=1) {
    const auto bad=[](int line){std::cerr<<"retarget output proof mismatch line="<<line<<'\n';return false;};
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const mlineStyleAuthorityControls::Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    const mlineStyleAuthorityControls::Row* originalStyle=nullptr;const mlineStyleAuthorityControls::Row* targetStyle=nullptr;
    unsigned styleCount=0u,consumerCount=0u;
    for(const auto& row:rows)if(row.type=="MLINESTYLE") {
        ++styleCount;const auto name=values(row,2);
        if(name==std::vector<std::string>{"OLD_BODY_NAME"})originalStyle=&row;
        else if(name==std::vector<std::string>{"RETARGET_BODY"})targetStyle=&row;
        else return bad(__LINE__);
    }
    if(styleCount!=2u||!originalStyle||!targetStyle
        ||values(*originalStyle,49).size()!=2u
        ||!close(std::stod(values(*originalStyle,49)[0]),beforeOffsets[0])
        ||!close(std::stod(values(*originalStyle,49)[1]),beforeOffsets[1]))
        return bad(__LINE__);
    const auto offsets=values(*targetStyle,49),startAngles=values(*targetStyle,51),endAngles=values(*targetStyle,52);
    if(offsets.size()!=2u||!close(std::stod(offsets[0]),targetOffsets[0])
        ||!close(std::stod(offsets[1]),targetOffsets[1])||startAngles.size()!=1u||endAngles.size()!=1u
        ||!close(std::stod(startAngles.front()),targetStartAngle)||!close(std::stod(endAngles.front()),targetEndAngle)
        ||values(*targetStyle,70).size()!=1u||std::stod(values(*targetStyle,70).front())!=targetFlags) {
        return bad(__LINE__);
    }
    const auto targetHandle=static_cast<std::uint32_t>(std::stoul(targetStyle->id,nullptr,16));
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        if(!oneNumber(row,71,static_cast<double>(entityFlags)))return bad(__LINE__);
        if(profile>1u||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{targetStyle->id}
            ||row.section!=(profile?"BLOCKS":"ENTITIES")||!values(row,42).empty())
            return bad(__LINE__);
        const auto actual=values(row,41),mitersX=values(row,13),mitersY=values(row,23),mitersZ=values(row,33);
        if(actual.size()!=12u||mitersX.size()!=3u||mitersY.size()!=3u||mitersZ.size()!=3u)return bad(__LINE__);
        const double targetMinimum=*std::min_element(targetOffsets.begin(),targetOffsets.end());
        const double shift=justification(profile)==2u?-targetMinimum:0.0;const auto vertices=geometry(profile);
        std::size_t at=0u;
        for(unsigned vertex=0u;vertex<3u;++vertex)for(unsigned element=0u;element<2u;++element)
            if(!close(std::stod(actual[at++]),parameterForStyle(profile,vertex,targetOffsets[element],shift,targetStartAngle,targetEndAngle))
                ||std::stod(actual[at++])!=0.0)return bad(__LINE__);
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto expected=miter(profile,vertices,vertex,targetStartAngle,targetEndAngle);
            if(!close(std::stod(mitersX[vertex]),expected.x)||!close(std::stod(mitersY[vertex]),expected.y)
                ||!close(std::stod(mitersZ[vertex]),expected.z))return bad(__LINE__);
        }
        ++consumerCount;
    }
    if(consumerCount!=2u)return bad(__LINE__);
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=2u)return bad(__LINE__);
    const DRW_MLineStyle* decodedTarget=nullptr;const DRW_MLineStyle* decodedOriginal=nullptr;
    for(const auto& style:actual.mLineStyles) {
        if(style.handle==targetHandle&&style.name=="RETARGET_BODY")decodedTarget=&style;
        if(style.name=="OLD_BODY_NAME")decodedOriginal=&style;
    }
    if(!decodedTarget||!decodedOriginal||decodedTarget->flags!=targetFlags
        ||decodedTarget->elements.size()!=2u||decodedOriginal->elements.size()!=2u
        ||!close(decodedTarget->elements[0].offset,targetOffsets[0])||!close(decodedTarget->elements[1].offset,targetOffsets[1])
        ||!close(decodedTarget->startAngle,targetStartAngle)||!close(decodedTarget->endAngle,targetEndAngle)
        ||!close(decodedOriginal->elements[0].offset,beforeOffsets[0])||!close(decodedOriginal->elements[1].offset,beforeOffsets[1]))return bad(__LINE__);
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u)return bad(__LINE__);
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        if(profile>1u||line->styleHandle!=targetHandle||line->styleName!="OLD_ENTITY_NAME"
            ||line->numVerts!=3u||line->numLines!=2u||line->openClosed!=entityFlags||line->vertlist.size()!=3u
            ||!close(line->scale,scale(profile)))return bad(__LINE__);
        const auto sameCoord=[](const DRW_Coord& actual,const Vec& expected) {
            return close(actual.x,expected.x)&&close(actual.y,expected.y)&&close(actual.z,expected.z);
        };
        const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        if(!sameCoord(line->extPoint,ext)||!sameCoord(line->basePoint,vertices.front().first))return bad(__LINE__);
        const double targetMinimum=*std::min_element(targetOffsets.begin(),targetOffsets.end());
        const double shift=justification(profile)==2u?-targetMinimum:0.0;
        for(unsigned vertex=0u;vertex<3u;++vertex)for(unsigned element=0u;element<2u;++element) {
            const auto& parameters=line->vertlist[vertex].segParms[element];
            if(parameters.size()!=2u||!close(parameters[0],parameterForStyle(profile,vertex,targetOffsets[element],shift,targetStartAngle,targetEndAngle))
                ||parameters[1]!=0.0||!line->vertlist[vertex].areaFillParms[element].empty())return bad(__LINE__);
        }
        for(unsigned vertex=0u;vertex<3u;++vertex)
            if(!sameCoord(line->vertlist[vertex].position,vertices[vertex].first)
                ||!sameCoord(line->vertlist[vertex].vertexDir,vertices[vertex].second)
                ||!sameCoord(line->vertlist[vertex].miterDir,miter(profile,vertices,vertex,targetStartAngle,targetEndAngle)))return bad(__LINE__);
    }
    return true;
}
bool retargetAppendOutputProof(const std::filesystem::path& path,bool binary,unsigned sourceCount=2u) {
    const auto bad=[](int line){std::cerr<<"retarget append output proof mismatch line="<<line<<'\n';return false;};
    if(sourceCount<2u||sourceCount>7u)return bad(__LINE__);
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const mlineStyleAuthorityControls::Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    using Row=mlineStyleAuthorityControls::Row;
    std::map<std::string,const Row*> ids;const Row* root=nullptr;const Row* owner=nullptr;
    const Row* oldStyle=nullptr;const Row* targetStyle=nullptr;unsigned styleCount=0u;
    for(const auto& row:rows) {
        if(!row.id.empty()&&!ids.emplace(row.id,&row).second)return bad(__LINE__);
        if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return bad(__LINE__);root=&row;}
        if(row.type!="MLINESTYLE")continue;
        ++styleCount;const auto name=values(row,2);
        if(name==std::vector<std::string>{"OLD_BODY_NAME"})oldStyle=&row;
        else if(name==std::vector<std::string>{"RETARGET_BODY"})targetStyle=&row;
        else return bad(__LINE__);
    }
    const auto entry=[&](const Row& dictionary,const std::string& key)->const Row* {
        const Row* selected=nullptr;
        for(std::size_t i=0u;i+1u<dictionary.fields.size();++i)if(dictionary.fields[i]==std::make_pair(3,key)) {
            const auto found=ids.find(dictionary.fields[i+1u].second);
            if(selected||dictionary.fields[i+1u].first!=350||found==ids.end())return nullptr;selected=found->second;
        }
        return selected;
    };
    std::vector<double> sourceOffsets{beforeOffsets[0],beforeOffsets[1]};
    std::vector<int> sourceColors{1,3};
    std::vector<std::string> sourceLinetypes{"ByLayer","Continuous"};
    std::vector<int> targetColors{5,7};
    std::vector<std::string> targetLinetypes{"ByLayer","Continuous"};
    for(unsigned element=2u;element<sourceCount;++element) {
        const double offset=retargetAppendSourceOffset(element);
        const int color=static_cast<int>(element)+2;
        const std::string linetype=(element%2u)==0u?"ByLayer":"Continuous";
        sourceOffsets.push_back(offset);sourceColors.push_back(color);sourceLinetypes.push_back(linetype);
        targetColors.push_back(color);targetLinetypes.push_back(linetype);
    }
    std::vector<double> targetOffsets=sourceOffsets;
    targetOffsets.push_back(sourceCount==2u?-1.25:sourceOffsets.back()-1.0);
    targetColors.push_back(4);targetLinetypes.push_back("ByLayer");
    const unsigned targetCount=sourceCount+1u;
    if(styleCount!=2u||!root||!oldStyle||!targetStyle)return bad(__LINE__);
    owner=entry(*root,"ACAD_MLINESTYLE");
    if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id
        ||oldStyle->owner!=owner->id||targetStyle->owner!=owner->id
        ||entry(*owner,"EFFECTIVE_STYLE")!=oldStyle||entry(*owner,"RETARGET_STYLE")!=targetStyle)return bad(__LINE__);
    if(values(*oldStyle,70).size()!=1u||std::stod(values(*oldStyle,70).front())!=2.0
        ||values(*oldStyle,71).size()!=1u||std::stoul(values(*oldStyle,71).front())!=sourceCount
        ||values(*oldStyle,49).size()!=sourceCount)return bad(__LINE__);
    for(std::size_t i=0u;i<sourceOffsets.size();++i)
        if(!close(std::stod(values(*oldStyle,49)[i]),sourceOffsets[i]))return bad(__LINE__);
    if(values(*targetStyle,70).size()!=1u||std::stod(values(*targetStyle,70).front())!=2.0
        ||values(*targetStyle,71).size()!=1u||std::stoul(values(*targetStyle,71).front())!=targetCount
        ||values(*targetStyle,51).size()!=1u||std::stod(values(*targetStyle,51).front())!=90.0
        ||values(*targetStyle,52).size()!=1u||std::stod(values(*targetStyle,52).front())!=90.0
        ||values(*targetStyle,49).size()!=targetCount)return bad(__LINE__);
    for(std::size_t i=0u;i<targetOffsets.size();++i)
        if(!close(std::stod(values(*targetStyle,49)[i]),targetOffsets[i]))return bad(__LINE__);
    const auto checkTuples=[&](const Row& style,const std::vector<double>& offsets,
            const std::vector<int>& colors,const std::vector<std::string>& linetypes) {
        std::vector<std::pair<int,std::string>> tuples;bool body=false,started=false;
        for(const auto& field:style.fields) {
            if(field.first==100){body=field.second=="AcDbMlineStyle";continue;}
            if(!body)continue;if(field.first==49)started=true;
            if(started&&(field.first==49||field.first==62||field.first==6))tuples.push_back(field);
        }
        if(tuples.size()!=offsets.size()*3u)return false;
        for(std::size_t i=0u;i<offsets.size();++i)
            if(tuples[3u*i].first!=49||!close(std::stod(tuples[3u*i].second),offsets[i])
                ||tuples[3u*i+1u].first!=62||std::stoi(tuples[3u*i+1u].second)!=colors[i]
                ||tuples[3u*i+2u]!=std::make_pair(6,linetypes[i]))return false;
        return true;
    };
    if(!checkTuples(*oldStyle,sourceOffsets,sourceColors,sourceLinetypes)
        ||!checkTuples(*targetStyle,targetOffsets,targetColors,targetLinetypes))return bad(__LINE__);
    const auto targetHandle=static_cast<std::uint32_t>(std::stoul(targetStyle->id,nullptr,16));
    unsigned entityConsumers=0u,blockConsumers=0u;
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        const auto ownerRow=ids.find(row.owner);
        if(profile>1u||ownerRow==ids.end()||ownerRow->second->type!="BLOCK_RECORD"
            ||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{targetStyle->id}
            ||values(row,73).size()!=1u||std::stoul(values(row,73).front())!=targetCount
            ||values(row,74).size()!=targetCount*3u||values(row,75).size()!=targetCount*3u
            ||values(row,41).size()!=targetCount*3u*2u||!values(row,42).empty()
            ||values(row,13).size()!=3u||values(row,23).size()!=3u||values(row,33).size()!=3u)return bad(__LINE__);
        for(const auto& count:values(row,74))if(std::stod(count)!=2.0)return bad(__LINE__);
        for(const auto& count:values(row,75))if(std::stod(count)!=0.0)return bad(__LINE__);
        const auto space=values(*ownerRow->second,2);
        if((profile==0u&&space!=std::vector<std::string>{"*Model_Space"})
            ||(profile==1u&&space!=std::vector<std::string>{"AuthorityBlock"}))return bad(__LINE__);
        const double minimum=*std::min_element(targetOffsets.begin(),targetOffsets.end());
        const double shift=justification(profile)==2u?-minimum:0.0;
        std::size_t at=0u;
        for(unsigned vertex=0u;vertex<3u;++vertex)for(unsigned element=0u;element<targetCount;++element)
            if(!close(std::stod(values(row,41)[at++]),parameterForStyle(profile,vertex,targetOffsets[element],shift,90.0,90.0))
                ||std::stod(values(row,41)[at++])!=0.0)return bad(__LINE__);
        const auto vertices=geometry(profile);
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto expected=miter(profile,vertices,vertex,90.0,90.0);
            if(!close(std::stod(values(row,13)[vertex]),expected.x)
                ||!close(std::stod(values(row,23)[vertex]),expected.y)
                ||!close(std::stod(values(row,33)[vertex]),expected.z))return bad(__LINE__);
        }
        if(profile==0u)++entityConsumers;else ++blockConsumers;
    }
    if(entityConsumers!=1u||blockConsumers!=1u)return bad(__LINE__);
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=2u)return bad(__LINE__);
    const DRW_MLineStyle* decodedTarget=nullptr;const DRW_MLineStyle* decodedOld=nullptr;
    for(const auto& style:actual.mLineStyles) {
        if(style.handle==targetHandle&&style.name=="RETARGET_BODY")decodedTarget=&style;
        if(style.name=="OLD_BODY_NAME")decodedOld=&style;
    }
    if(!decodedTarget||!decodedOld||decodedTarget->flags!=2||decodedTarget->elements.size()!=targetCount
        ||decodedOld->elements.size()!=sourceCount)return bad(__LINE__);
    for(std::size_t i=0u;i<targetOffsets.size();++i)
        if(!close(decodedTarget->elements[i].offset,targetOffsets[i])||decodedTarget->elements[i].color!=targetColors[i]
            ||decodedTarget->elements[i].linetype!=targetLinetypes[i])return bad(__LINE__);
    const auto lines=mlineStyleAuthorityControls::consumers(actual);
    if(lines.size()!=2u)return bad(__LINE__);
    const auto sameCoord=[](const DRW_Coord& actual,const Vec& expected) {
        return close(actual.x,expected.x)&&close(actual.y,expected.y)&&close(actual.z,expected.z);
    };
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        if(profile>1u||line->styleHandle!=targetHandle||line->styleName!="OLD_ENTITY_NAME"
            ||line->numLines!=targetCount||line->numVerts!=3u||line->vertlist.size()!=3u)return bad(__LINE__);
        const double minimum=*std::min_element(targetOffsets.begin(),targetOffsets.end());
        const double shift=justification(profile)==2u?-minimum:0.0;const auto vertices=geometry(profile);
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto& point=line->vertlist[vertex];
            if(point.segParms.size()!=targetCount||point.areaFillParms.size()!=targetCount
                ||!sameCoord(point.position,vertices[vertex].first)
                ||!sameCoord(point.vertexDir,vertices[vertex].second)
                ||!sameCoord(point.miterDir,miter(profile,vertices,vertex,90.0,90.0)))return bad(__LINE__);
            for(unsigned element=0u;element<targetCount;++element)
                if(point.segParms[element].size()!=2u
                    ||!close(point.segParms[element][0],parameterForStyle(profile,vertex,targetOffsets[element],shift,90.0,90.0))
                    ||point.segParms[element][1]!=0.0||!point.areaFillParms[element].empty())return bad(__LINE__);
        }
    }
    return true;
}
struct Editing:dx_iface {
    bool active=true;std::function<void()> change;
    void writeEntities()override{dx_iface::writeEntities();if(active&&change)change();}
};
bool runRetargetAppend(const std::filesystem::path& dir) {
    const auto input=dir/"retarget-append-input.dxf",output=dir/"retarget-append-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE retarget append line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto append=[](dx_data& data,unsigned sourceCount) {
        auto& target=mlineRetargetControls::style(data,0xD2u);
        if(target.elements.size()!=sourceCount)throw std::runtime_error("retarget append source arity");
        auto added=target.elements.front();added.offset=sourceCount==2u?-1.25:target.elements.back().offset-1.0;added.color=4;
        target.elements.push_back(std::move(added));
    };
    for(unsigned sourceCount:{2u,3u,4u,5u,6u,7u})for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetAppendRecipe(sourceBinary,sourceCount),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);append(data,sourceCount);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetAppendOutputProof(output,outputBinary,sourceCount)||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(unsigned sourceCount:{2u,3u,4u,5u,6u,7u})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetAppendRecipe(false,sourceCount),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        mlineRetargetControls::request(data,3u);append(data,sourceCount);
        const mlineRetargetControls::Snapshot correct(data);
        mlineRetargetControls::style(data,0xD2u).elements[0].offset+=.125;
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetAppendOutputProof(output,outputBinary,sourceCount)||!correct.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(unsigned sourceCount:{2u,3u,4u,5u,6u,7u})for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,retargetAppendRecipe(false,sourceCount),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        mlineRetargetControls::request(data,3u);append(data,sourceCount);
        const mlineRetargetControls::Snapshot caller(data);
        const auto consumers=mlineStyleAuthorityControls::consumers(data);
        if(consumers.size()!=2u)return fail(__LINE__);
        bool hit=false;adapter.change=[&]{hit=true;consumers.front()->vertlist.front().segParms.front().front()+=.25;};
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetAppendOutputProof(output,outputBinary,sourceCount)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE retarget append profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==24u&&readbacks==48u&&refusals==12u&&late==12u&&retries==24u;
}
bool runRetargetAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-retarget-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runRetargetAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE retarget append artifacts: "<<dir<<'\n';
    return passed;
}
bool retargetRemovalOutputProof(const std::filesystem::path& path,bool binary,
        unsigned sourceCount,unsigned removedIndex) {
    using Row=mlineStyleAuthorityControls::Row;
    const auto bad=[](int line){std::cerr<<"MLINE retarget removal output proof line="<<line<<'\n';return false;};
    if(sourceCount<3u||sourceCount>retargetRemovalMaxSourceCount||removedIndex>=sourceCount)return bad(__LINE__);
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    const auto number=[&](const Row& row,int code,unsigned expected) {
        const auto fields=values(row,code);return fields.size()==1u&&std::stoul(fields.front())==expected;
    };
    std::map<std::string,const Row*> ids;const Row* root=nullptr;const Row* owner=nullptr;
    const Row* oldStyle=nullptr;const Row* targetStyle=nullptr;unsigned styleCount=0u;
    for(const auto& row:rows) {
        if(!row.id.empty()&&!ids.emplace(row.id,&row).second)return bad(__LINE__);
        if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return bad(__LINE__);root=&row;}
        if(row.type!="MLINESTYLE")continue;
        ++styleCount;const auto name=values(row,2);
        if(name==std::vector<std::string>{"OLD_BODY_NAME"})oldStyle=&row;
        else if(name==std::vector<std::string>{"RETARGET_BODY"})targetStyle=&row;
        else return bad(__LINE__);
    }
    const auto entry=[&](const Row& dictionary,const std::string& key)->const Row* {
        const Row* selected=nullptr;
        for(std::size_t i=0u;i+1u<dictionary.fields.size();++i)if(dictionary.fields[i]==std::make_pair(3,key)) {
            const auto found=ids.find(dictionary.fields[i+1u].second);
            if(selected||dictionary.fields[i+1u].first!=350||found==ids.end())return nullptr;
            selected=found->second;
        }
        return selected;
    };
    if(styleCount!=2u||!root||!oldStyle||!targetStyle)return bad(__LINE__);
    owner=entry(*root,"ACAD_MLINESTYLE");
    if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id
        ||oldStyle->owner!=owner->id||targetStyle->owner!=owner->id
        ||entry(*owner,"EFFECTIVE_STYLE")!=oldStyle||entry(*owner,"RETARGET_STYLE")!=targetStyle)return bad(__LINE__);
    std::vector<double> oldOffsets{beforeOffsets[0],beforeOffsets[1]};
    std::vector<int> oldColors{1,3},targetColors{5,7};
    std::vector<std::string> oldLinetypes{"ByLayer","Continuous"},targetLinetypes{"ByLayer","Continuous"};
    for(unsigned element=2u;element<sourceCount;++element) {
        const double offset=retargetAppendSourceOffset(element);
        const int color=static_cast<int>(element)+2;
        const std::string linetype=(element%2u)==0u?"ByLayer":"Continuous";
        oldOffsets.push_back(offset);oldColors.push_back(color);oldLinetypes.push_back(linetype);
        targetColors.push_back(color);targetLinetypes.push_back(linetype);
    }
    std::vector<double> targetOffsets=oldOffsets;
    targetOffsets.erase(targetOffsets.begin()+static_cast<std::ptrdiff_t>(removedIndex));
    targetColors.erase(targetColors.begin()+static_cast<std::ptrdiff_t>(removedIndex));
    targetLinetypes.erase(targetLinetypes.begin()+static_cast<std::ptrdiff_t>(removedIndex));
    const auto targetCount=static_cast<unsigned>(targetOffsets.size());
    const auto checkStyle=[&](const Row& style,const char* name,const std::vector<double>& offsets,
            const std::vector<int>& colors,const std::vector<std::string>& linetypes) {
        if(values(style,2)!=std::vector<std::string>{name}
            ||!number(style,70,2u)||!number(style,71,static_cast<unsigned>(offsets.size()))
            ||values(style,51).size()!=1u||!close(std::stod(values(style,51).front()),90.0)
            ||values(style,52).size()!=1u||!close(std::stod(values(style,52).front()),90.0)
            ||values(style,49).size()!=offsets.size()
            ||values(style,62).size()!=offsets.size()+1u
            ||values(style,6).size()!=linetypes.size())return false;
        for(std::size_t i=0u;i<offsets.size();++i)
            if(!close(std::stod(values(style,49)[i]),offsets[i])
                ||std::stoi(values(style,62)[i+1u])!=colors[i]
                ||values(style,6)[i]!=linetypes[i])return false;
        std::vector<std::pair<int,std::string>> tuples;bool body=false,started=false;
        for(const auto& field:style.fields) {
            if(field.first==100){body=field.second=="AcDbMlineStyle";continue;}
            if(!body)continue;if(field.first==49)started=true;
            if(started&&(field.first==49||field.first==62||field.first==6))tuples.push_back(field);
        }
        if(tuples.size()!=offsets.size()*3u)return false;
        for(std::size_t i=0u;i<offsets.size();++i)
            if(tuples[3u*i].first!=49||!close(std::stod(tuples[3u*i].second),offsets[i])
                ||tuples[3u*i+1u].first!=62||std::stoi(tuples[3u*i+1u].second)!=colors[i]
                ||tuples[3u*i+2u]!=std::make_pair(6,linetypes[i]))return false;
        return true;
    };
    if(!checkStyle(*oldStyle,"OLD_BODY_NAME",oldOffsets,oldColors,oldLinetypes)
        ||!checkStyle(*targetStyle,"RETARGET_BODY",targetOffsets,targetColors,targetLinetypes))return bad(__LINE__);
    const auto targetHandle=static_cast<std::uint32_t>(std::stoul(targetStyle->id,nullptr,16));
    unsigned entityConsumers=0u,blockConsumers=0u;
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        const auto ownerRow=ids.find(row.owner);
        if(profile>1u||ownerRow==ids.end()||ownerRow->second->type!="BLOCK_RECORD"
            ||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{targetStyle->id}
            ||!number(row,70,justification(profile))||!number(row,71,1u)||!number(row,72,3u)
            ||!number(row,73,targetCount)
            ||values(row,74).size()!=3u*targetCount||values(row,75).size()!=3u*targetCount
            ||values(row,41).size()!=6u*targetCount||!values(row,42).empty()
            ||values(row,13).size()!=3u||values(row,23).size()!=3u||values(row,33).size()!=3u)return bad(__LINE__);
        for(const auto& count:values(row,74))if(std::stoul(count)!=2u)return bad(__LINE__);
        for(const auto& count:values(row,75))if(std::stoul(count)!=0u)return bad(__LINE__);
        const auto space=values(*ownerRow->second,2);
        if((profile==0u&&space!=std::vector<std::string>{"*Model_Space"})
            ||(profile==1u&&space!=std::vector<std::string>{"AuthorityBlock"}))return bad(__LINE__);
        const double minimum=*std::min_element(targetOffsets.begin(),targetOffsets.end());
        const double shift=justification(profile)==2u?-minimum:0.0;std::size_t at=0u;
        const auto vertices=geometry(profile);
        for(unsigned vertex=0u;vertex<3u;++vertex)for(const double offset:targetOffsets)
            if(!close(std::stod(values(row,41)[at++]),parameterForStyle(profile,vertex,offset,shift,90.0,90.0))
                ||std::stod(values(row,41)[at++])!=0.0)return bad(__LINE__);
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto expected=miter(profile,vertices,vertex,90.0,90.0);
            if(!close(std::stod(values(row,13)[vertex]),expected.x)
                ||!close(std::stod(values(row,23)[vertex]),expected.y)
                ||!close(std::stod(values(row,33)[vertex]),expected.z))return bad(__LINE__);
        }
        if(profile==0u)++entityConsumers;else ++blockConsumers;
    }
    if(entityConsumers!=1u||blockConsumers!=1u)return bad(__LINE__);
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=2u)return bad(__LINE__);
    const DRW_MLineStyle* decodedTarget=nullptr;const DRW_MLineStyle* decodedOld=nullptr;
    for(const auto& style:actual.mLineStyles) {
        if(style.handle==targetHandle&&style.name=="RETARGET_BODY")decodedTarget=&style;
        if(style.name=="OLD_BODY_NAME")decodedOld=&style;
    }
    if(!decodedTarget||!decodedOld||decodedTarget->flags!=2||decodedTarget->elements.size()!=targetCount
        ||decodedOld->elements.size()!=sourceCount)return bad(__LINE__);
    for(std::size_t i=0u;i<targetOffsets.size();++i)
        if(!close(decodedTarget->elements[i].offset,targetOffsets[i])||decodedTarget->elements[i].color!=targetColors[i]
            ||decodedTarget->elements[i].linetype!=targetLinetypes[i])return bad(__LINE__);
    for(std::size_t i=0u;i<oldOffsets.size();++i)
        if(!close(decodedOld->elements[i].offset,oldOffsets[i])||decodedOld->elements[i].color!=oldColors[i]
            ||decodedOld->elements[i].linetype!=oldLinetypes[i])return bad(__LINE__);
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u)return bad(__LINE__);
    const auto sameCoord=[](const DRW_Coord& actual,const Vec& expected) {
        return close(actual.x,expected.x)&&close(actual.y,expected.y)&&close(actual.z,expected.z);
    };
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        if(profile>1u||line->styleHandle!=targetHandle||line->styleName!="OLD_ENTITY_NAME"
            ||line->numLines!=targetCount||line->numVerts!=3u||line->vertlist.size()!=3u)return bad(__LINE__);
        const double minimum=*std::min_element(targetOffsets.begin(),targetOffsets.end());
        const double shift=justification(profile)==2u?-minimum:0.0;const auto vertices=geometry(profile);
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto& point=line->vertlist[vertex];
            if(point.segParms.size()!=targetCount||point.areaFillParms.size()!=targetCount
                ||!sameCoord(point.position,vertices[vertex].first)
                ||!sameCoord(point.vertexDir,vertices[vertex].second)
                ||!sameCoord(point.miterDir,miter(profile,vertices,vertex,90.0,90.0)))return bad(__LINE__);
            for(unsigned element=0u;element<targetCount;++element)
                if(point.segParms[element].size()!=2u
                    ||!close(point.segParms[element][0],parameterForStyle(profile,vertex,targetOffsets[element],shift,90.0,90.0))
                    ||point.segParms[element][1]!=0.0||!point.areaFillParms[element].empty())return bad(__LINE__);
        }
    }
    return true;
}
bool runRetargetRemoval(const std::filesystem::path& dir) {
    const auto input=dir/"retarget-removal-input.dxf",output=dir/"retarget-removal-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE retarget removal line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    const auto prepare=[&](dx_iface& adapter,dx_data& data,bool sourceBinary,
            unsigned sourceCount,unsigned removedIndex) {
        if(!write(input,retargetAppendRecipe(sourceBinary,sourceCount),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return false;
        mlineRetargetControls::request(data,3u);
        auto& target=mlineRetargetControls::style(data,0xD2u);
        if(target.elements.size()!=sourceCount||removedIndex>=sourceCount)return false;
        target.elements.erase(target.elements.begin()+static_cast<std::ptrdiff_t>(removedIndex));
        return true;
    };
    std::vector<std::pair<unsigned,unsigned>> selected{{3u,1u}};
    for(unsigned sourceCount=4u;sourceCount<=retargetRemovalMaxSourceCount;++sourceCount)
        for(unsigned removedIndex=0u;removedIndex<sourceCount;++removedIndex)
            selected.emplace_back(sourceCount,removedIndex);
    for(const auto& selection:selected)for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!prepare(adapter,data,sourceBinary,selection.first,selection.second))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetRemovalOutputProof(output,outputBinary,selection.first,selection.second)
            ||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(unsigned removedIndex=0u;removedIndex<retargetRemovalMaxSourceCount;++removedIndex)for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!prepare(adapter,data,false,retargetRemovalMaxSourceCount,removedIndex))return fail(__LINE__);
        const mlineRetargetControls::Snapshot correct(data);
        mlineRetargetControls::style(data,0xD2u).elements.front().offset+=.125;
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;correct.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetRemovalOutputProof(output,outputBinary,retargetRemovalMaxSourceCount,removedIndex)||!correct.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(unsigned removedIndex=0u;removedIndex<retargetRemovalMaxSourceCount;++removedIndex)for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!prepare(adapter,data,false,retargetRemovalMaxSourceCount,removedIndex))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        const auto consumers=mlineStyleAuthorityControls::consumers(data);
        if(consumers.size()!=2u)return fail(__LINE__);
        bool hit=false;adapter.change=[&]{hit=true;consumers.front()->vertlist.front().segParms.front().front()+=.25;};
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!hit||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;adapter.active=false;caller.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetRemovalOutputProof(output,outputBinary,retargetRemovalMaxSourceCount,removedIndex)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE retarget removal profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    constexpr std::size_t positivePositions=1u+retargetRemovalMaxSourceCount*(retargetRemovalMaxSourceCount+1u)/2u-6u;
    constexpr std::size_t expectedProfiles=4u*positivePositions;
    constexpr std::size_t expectedControls=2u*retargetRemovalMaxSourceCount;
    constexpr std::size_t expectedRetries=2u*expectedControls;
    return profiles==expectedProfiles&&readbacks==expectedProfiles+expectedRetries
        &&refusals==expectedControls&&late==expectedControls&&retries==expectedRetries;
}
bool runRetargetRemovalTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-retarget-removal-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runRetargetRemoval(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE retarget removal artifacts: "<<dir<<'\n';
    return passed;
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-offset-input.dxf",output=dir/"consumed-offset-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u;
    const auto fail=[&](int line){std::cerr<<"MLINE consumed offset line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
        <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;};
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        const auto fields=recipe(sourceBinary);
        if(!write(input,fields,sourceBinary,"AC1027")){std::cerr<<"consumed MLINE fixture writer rejected authored tags\n";return fail(__LINE__);}
        if(!adapter.fileImport(input.string(),&data,false)){std::cerr<<"consumed MLINE input rejected\n";return fail(__LINE__);}
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u||lines[0]->vertlist.size()!=3u||lines[1]->vertlist.size()!=3u
            ||data.mLineStyles.size()!=1u||data.mLineStyles.front().flags!=2
            ||!close(data.mLineStyles.front().elements[0].offset,beforeOffsets[0])
            ||!close(data.mLineStyles.front().elements[1].offset,beforeOffsets[1]))return fail(__LINE__);
        data.mLineStyles.front().elements[0].offset=afterOffsets[0];const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true))return fail(__LINE__);
        if(!outputProof(output,outputBinary)){std::cerr<<"consumed MLINE output proof failed binary="<<outputBinary<<'\n';return fail(__LINE__);}
        if(!caller.same(data)){std::cerr<<"consumed MLINE caller preservation failed\n";return fail(__LINE__);}
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false,true),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=1u)return fail(__LINE__);
        data.mLineStyles.front().elements[0].offset=afterOffsets[0];sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++refusals;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=1u)return fail(__LINE__);
        data.mLineStyles.front().elements[0].offset=afterOffsets[0];const mlineRetargetControls::Snapshot expected(data);
        auto lines=mlineStyleAuthorityControls::consumers(data);if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++late;
        adapter.active=false;expected.restore(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary)||!expected.same(data))return fail(__LINE__);++retries;++readbacks;
    }
    std::cout<<"MLINE consumed offset profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==6u&&refusals==2u&&late==2u&&retries==2u;
}
Tags consumedOffsetCapSourceCountRecipe(bool binary,unsigned sourceCount,int entityFlags) {
    Tags fields=sourceCount==2u?recipe(binary,false,entityFlags):consumedSourceCountRecipe(binary,sourceCount);
    if(sourceCount==2u)return fields;
    for(std::size_t begin=0u;begin<fields.size();) {
        if(fields[begin].first!=0){++begin;continue;}
        std::size_t end=begin+1u;while(end<fields.size()&&fields[end].first!=0)++end;
        if(fields[begin].second=="MLINE")setRecordValue(fields,begin,end,71,std::to_string(entityFlags));
        begin=end;
    }
    return fields;
}
bool runConsumedOffsetCapFlags(const std::filesystem::path& dir) {
    const auto input=dir/"consumed-offset-caps-input.dxf",output=dir/"consumed-offset-caps-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed offset cap flags line="<<line<<" profiles="<<profiles
            <<" readbacks="<<readbacks<<" refusals="<<refusals
            <<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    for(const int entityFlags:{5,9,13})
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,recipe(sourceBinary,false,entityFlags),sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
                ||data.mLineStyles.front().elements.size()!=2u)return fail(__LINE__);
            const auto lines=mlineStyleAuthorityControls::consumers(data);
            if(lines.size()!=2u||lines[0]->openClosed!=entityFlags
                ||lines[1]->openClosed!=entityFlags)return fail(__LINE__);
            data.mLineStyles.front().elements[0].offset=afterOffsets[0];
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!outputProof(output,outputBinary,entityFlags)||!caller.same(data))return fail(__LINE__);
            ++profiles;++readbacks;
        }
    // Closed MLINEs and unknown group-71 bits remain refused. A fresh valid
    // source is then exported through the same adapter instance.
    for(const int entityFlags:{3,17})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(false,false,entityFlags),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u)return fail(__LINE__);
        data.mLineStyles.front().elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!caller.same(data))return fail(__LINE__);
        ++refusals;
        dx_iface correctedReader;dx_data correctedData;
        if(!write(input,recipe(false,false,13),false,"AC1027")
            ||!correctedReader.fileImport(input.string(),&correctedData,false)
            ||correctedData.mLineStyles.size()!=1u)return fail(__LINE__);
        correctedData.mLineStyles.front().elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot corrected(correctedData);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&correctedData,false,true)
            ||!outputProof(output,outputBinary,13)||!corrected.same(correctedData))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false,false,13),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u)return fail(__LINE__);
        data.mLineStyles.front().elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot caller(data);
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary,13)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::size_t countProfiles=0u,countReadbacks=0u,countRefusals=0u,countLate=0u,countRetries=0u;
    const std::array<unsigned,7> sourceCounts{{3u,4u,8u,32u,128u,254u,255u}};
    for(const unsigned sourceCount:sourceCounts) {
        const std::array<int,3> allCapFlags{{5,9,13}};
        const std::array<int,1> endCapOnly{{13}};
        const auto runFlags=sourceCount==3u||sourceCount==8u||sourceCount==255u
            ?std::vector<int>(allCapFlags.begin(),allCapFlags.end())
            :std::vector<int>(endCapOnly.begin(),endCapOnly.end());
        for(const int entityFlags:runFlags)
            for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
                dx_iface adapter;dx_data data;
                if(!write(input,consumedOffsetCapSourceCountRecipe(sourceBinary,sourceCount,entityFlags),
                        sourceBinary,"AC1027")
                    ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
                    ||data.mLineStyles.front().elements.size()!=sourceCount||data.mLineStyles.front().flags!=2)
                    return fail(__LINE__);
                const auto lines=mlineStyleAuthorityControls::consumers(data);
                if(lines.size()!=2u||lines[0]->openClosed!=entityFlags||lines[1]->openClosed!=entityFlags
                    ||lines[0]->numLines!=sourceCount||lines[1]->numLines!=sourceCount)return fail(__LINE__);
                data.mLineStyles.front().elements.front().offset=afterOffsets[0];
                const auto expectedStyle=data.mLineStyles.front();
                const mlineRetargetControls::Snapshot caller(data);
                if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)) {
                    std::cerr<<"multi-count MLINE offset export refused count="<<sourceCount
                        <<" flags="<<entityFlags<<" sourceBinary="<<sourceBinary
                        <<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
                }
                if(!outputProofElementCount(output,outputBinary,entityFlags,expectedStyle)) {
                    std::cerr<<"multi-count MLINE offset output proof failed count="<<sourceCount
                        <<" flags="<<entityFlags<<" sourceBinary="<<sourceBinary
                        <<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
                }
                if(!caller.same(data)) {
                    std::cerr<<"multi-count MLINE offset caller changed count="<<sourceCount
                        <<" flags="<<entityFlags<<" sourceBinary="<<sourceBinary
                        <<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
                }
                ++countProfiles;++countReadbacks;
            }
    }
    for(const unsigned sourceCount:{3u,255u})for(const int entityFlags:{3,17})
        for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,consumedOffsetCapSourceCountRecipe(false,sourceCount,entityFlags),false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
                ||data.mLineStyles.front().elements.size()!=sourceCount)return fail(__LINE__);
            data.mLineStyles.front().elements.front().offset=afterOffsets[0];
            const mlineRetargetControls::Snapshot caller(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
            ++countRefusals;
            dx_iface correctedReader;dx_data correctedData;
            if(!write(input,consumedOffsetCapSourceCountRecipe(false,sourceCount,13),false,"AC1027")
                ||!correctedReader.fileImport(input.string(),&correctedData,false)
                ||correctedData.mLineStyles.size()!=1u
                ||correctedData.mLineStyles.front().elements.size()!=sourceCount)return fail(__LINE__);
            correctedData.mLineStyles.front().elements.front().offset=afterOffsets[0];
            const auto expectedStyle=correctedData.mLineStyles.front();
            const mlineRetargetControls::Snapshot corrected(correctedData);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&correctedData,false,true)
                ||!outputProofElementCount(output,outputBinary,13,expectedStyle)
                ||!corrected.same(correctedData))return fail(__LINE__);
            ++countRetries;++countReadbacks;
        }
    for(const unsigned sourceCount:{3u,255u})for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,consumedOffsetCapSourceCountRecipe(false,sourceCount,13),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
            ||data.mLineStyles.front().elements.size()!=sourceCount)return fail(__LINE__);
        data.mLineStyles.front().elements.front().offset=afterOffsets[0];
        const auto expectedStyle=data.mLineStyles.front();
        const mlineRetargetControls::Snapshot caller(data);
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u||lines.front()->vertlist.empty())return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++countLate;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProofElementCount(output,outputBinary,13,expectedStyle)||!caller.same(data))return fail(__LINE__);
        ++countRetries;++countReadbacks;
    }
    std::cout<<"MLINE consumed offset cap profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries
        <<"; multi-count profiles="<<countProfiles<<"; readbacks="<<countReadbacks
        <<"; refusals="<<countRefusals<<"; late="<<countLate<<"; retries="<<countRetries<<'\n';
    return profiles==12u&&readbacks==18u&&refusals==4u&&late==2u&&retries==6u
        &&countProfiles==52u&&countReadbacks==64u&&countRefusals==8u
        &&countLate==4u&&countRetries==12u;
}
bool runConsumedOffsetCapFlagsTemporary() {
    const auto dir=std::filesystem::temp_directory_path() /
        ("libdxfrw-mline-consumed-offset-caps-"
         +std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runConsumedOffsetCapFlags(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed offset cap artifacts: "<<dir<<'\n';
    return passed;
}
bool runVertexCountFlagProfiles(const std::filesystem::path& dir) {
    const auto input=dir/"vertex-flags-input.dxf",output=dir/"vertex-flags-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE vertex/group-71 line="<<line<<" profiles="<<profiles
            <<" readbacks="<<readbacks<<" refusals="<<refusals
            <<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    for(const unsigned vertexCount:{2u,4u})for(const int entityFlags:{1,5,9,13})
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,recipe(sourceBinary,false,entityFlags,vertexCount),sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
                ||data.mLineStyles.front().elements.size()!=2u)return fail(__LINE__);
            const auto lines=mlineStyleAuthorityControls::consumers(data);
            if(lines.size()!=2u||lines[0]->numVerts!=vertexCount||lines[1]->numVerts!=vertexCount
                ||lines[0]->openClosed!=entityFlags||lines[1]->openClosed!=entityFlags)return fail(__LINE__);
            data.mLineStyles.front().elements[0].offset=afterOffsets[0];
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!outputProof(output,outputBinary,entityFlags,vertexCount)||!caller.same(data))return fail(__LINE__);
            ++profiles;++readbacks;
        }
    // Group-71 closure and unknown bits are checked independently for each
    // vertex count. Correcting only to a documented open cap profile retries.
    for(const unsigned vertexCount:{2u,4u})for(const int entityFlags:{3,17})
        for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,recipe(false,false,entityFlags,vertexCount),false,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u)return fail(__LINE__);
            data.mLineStyles.front().elements[0].offset=afterOffsets[0];
            const mlineRetargetControls::Snapshot caller(data);sentinel(output);
            if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
                ||!caller.same(data))return fail(__LINE__);
            ++refusals;
            dx_iface correctedReader;dx_data correctedData;
            if(!write(input,recipe(false,false,13,vertexCount),false,"AC1027")
                ||!correctedReader.fileImport(input.string(),&correctedData,false)
                ||correctedData.mLineStyles.size()!=1u)return fail(__LINE__);
            correctedData.mLineStyles.front().elements[0].offset=afterOffsets[0];
            const mlineRetargetControls::Snapshot corrected(correctedData);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&correctedData,false,true)
                ||!outputProof(output,outputBinary,13,vertexCount)||!corrected.same(correctedData))return fail(__LINE__);
            ++retries;++readbacks;
        }
    for(const unsigned vertexCount:{2u,4u})for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,recipe(false,false,13,vertexCount),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u)return fail(__LINE__);
        data.mLineStyles.front().elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot caller(data);
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u||lines.front()->vertlist.empty())return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!outputProof(output,outputBinary,13,vertexCount)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE vertex/group-71 profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==32u&&readbacks==44u&&refusals==8u&&late==4u&&retries==12u;
}
bool runVertexCountFlagProfilesTemporary() {
    const auto dir=std::filesystem::temp_directory_path() /
        ("libdxfrw-mline-vertex-flags-"
         +std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runVertexCountFlagProfiles(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE vertex/group-71 artifacts: "<<dir<<'\n';
    return passed;
}
bool runFillParameterProfiles(const std::filesystem::path& dir) {
    const auto input=dir/"fill-parameter-input.dxf",output=dir/"fill-parameter-output.dxf";
    std::size_t projections=0u,wideProjections=0u,refusals=0u,retries=0u,readbacks=0u,late=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE fill-parameter profiles line="<<line<<" projections="<<projections
            <<" wide="<<wideProjections<<" refusals="<<refusals<<" retries="<<retries
            <<" readbacks="<<readbacks<<" late="<<late<<'\n';return false;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        for(const unsigned vertexCount:{2u,3u,4u})for(const int entityFlags:{1,5,9,13}) {
            dx_iface adapter;dx_data data;
            if(!write(input,recipe(sourceBinary,false,entityFlags,vertexCount,true),sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
                ||data.mLineStyles.front().elements.size()!=2u)return fail(__LINE__);
            const auto lines=mlineStyleAuthorityControls::consumers(data);
            if(lines.size()!=2u)return fail(__LINE__);
            for(const auto* line:lines) {
                if(line->openClosed!=entityFlags||line->vertlist.size()!=vertexCount)return fail(__LINE__);
                for(const auto& vertex:line->vertlist)for(const auto& fill:vertex.areaFillParms)
                    if(fill.size()!=2u)return fail(__LINE__);
            }
            data.mLineStyles.front().elements[0].offset=afterOffsets[0];
            const mlineRetargetControls::Snapshot changed(data);sentinel(output);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
                ||!fillParameterOutputProof(output,outputBinary,afterOffsets,2u,false,vertexCount,entityFlags)
                ||!changed.same(data))return fail(__LINE__);
            ++projections;++readbacks;
        }

        // A second interval is a cut profile. The first group-42 pair still
        // looks projectable, but rewriting it without an independently known
        // cut-boundary rule would corrupt the complete fill boundary.
        dx_iface cutAdapter;dx_data cutData;
        if(!write(input,recipe(sourceBinary,false,13,3u,true,4u),sourceBinary,"AC1027")
            ||!cutAdapter.fileImport(input.string(),&cutData,false)||cutData.mLineStyles.size()!=1u)
            return fail(__LINE__);
        const auto cutLines=mlineStyleAuthorityControls::consumers(cutData);
        if(cutLines.size()!=2u)return fail(__LINE__);
        for(const auto* line:cutLines)
            for(const auto& vertex:line->vertlist)for(const auto& fill:vertex.areaFillParms)
                if(fill.size()!=4u)return fail(__LINE__);
        cutData.mLineStyles.front().elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot cutChanged(cutData);sentinel(output);
        if(cutAdapter.fileExport(output.string(),DRW::AC1027,outputBinary,&cutData,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!cutChanged.same(cutData))return fail(__LINE__);
        ++refusals;
        cutData.mLineStyles.front().elements[0].offset=beforeOffsets[0];
        const mlineRetargetControls::Snapshot cutRetry(cutData);
        if(!cutAdapter.fileExport(output.string(),DRW::AC1027,outputBinary,&cutData,false,true)
            ||!fillParameterOutputProof(output,outputBinary,beforeOffsets,4u)
            ||!cutRetry.same(cutData))return fail(__LINE__);
        ++retries;++readbacks;

        // The simple pair must match the source style geometry on every
        // vertex. A late mismatch refuses atomically; unchanged retry still
        // preserves the exact original payload through the same adapter.
        dx_iface malformedAdapter;dx_data malformedData;
        if(!write(input,recipe(sourceBinary,false,13,3u,true,2u,true),sourceBinary,"AC1027")
            ||!malformedAdapter.fileImport(input.string(),&malformedData,false)
            ||malformedData.mLineStyles.size()!=1u)return fail(__LINE__);
        malformedData.mLineStyles.front().elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot malformedChanged(malformedData);sentinel(output);
        if(malformedAdapter.fileExport(output.string(),DRW::AC1027,outputBinary,&malformedData,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!malformedChanged.same(malformedData))return fail(__LINE__);
        ++refusals;
        malformedData.mLineStyles.front().elements[0].offset=beforeOffsets[0];
        const mlineRetargetControls::Snapshot malformedRetry(malformedData);
        if(!malformedAdapter.fileExport(output.string(),DRW::AC1027,outputBinary,&malformedData,false,true)
            ||!fillParameterOutputProof(output,outputBinary,beforeOffsets,2u,true)
            ||!malformedRetry.same(malformedData))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(const unsigned elementCount:{3u,8u,255u}) {
        const std::vector<int> flagProfiles=elementCount==3u
            ?std::vector<int>{1,5,9,13}:std::vector<int>{13};
        for(const int entityFlags:flagProfiles)
            for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
                dx_iface adapter;dx_data data;
                if(!write(input,simpleFillCountRecipe(sourceBinary,elementCount,entityFlags),
                          sourceBinary,"AC1027")
                    ||!adapter.fileImport(input.string(),&data,false)
                    ||data.mLineStyles.size()!=1u
                    ||data.mLineStyles.front().elements.size()!=elementCount)return fail(__LINE__);
                std::vector<double> expectedOffsets{beforeOffsets[0],beforeOffsets[1]};
                for(unsigned element=2u;element<elementCount;++element)
                    expectedOffsets.push_back(element==2u?-1.25
                        :-2.0-.5*static_cast<double>(element-3u));
                if(!fillParameterOutputProof(input,sourceBinary,expectedOffsets,2u,
                    false,3u,entityFlags))return fail(__LINE__);
                for(std::size_t element=0u;element<elementCount;++element)
                    if(!close(data.mLineStyles.front().elements[element].offset,expectedOffsets[element]))
                        return fail(__LINE__);
                expectedOffsets.back()+=.25;
                data.mLineStyles.front().elements.back().offset=expectedOffsets.back();
                const mlineRetargetControls::Snapshot changed(data);sentinel(output);
                if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)) {
                    std::cerr<<"MLINE fill count projection export failed count="<<elementCount
                        <<" flags="<<entityFlags<<" sourceBinary="<<sourceBinary
                        <<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
                }
                if(!fillParameterOutputProof(output,outputBinary,expectedOffsets,2u,
                    false,3u,entityFlags)||!changed.same(data))return fail(__LINE__);
                ++projections;++wideProjections;++readbacks;
            }
    }
    {
        Editing adapter;dx_data data;
        if(!write(input,simpleFillCountRecipe(false,255u,13),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=1u
            ||data.mLineStyles.front().elements.size()!=255u)return fail(__LINE__);
        std::vector<double> expectedOffsets{beforeOffsets[0],beforeOffsets[1]};
        for(unsigned element=2u;element<255u;++element)
            expectedOffsets.push_back(element==2u?-1.25
                :-2.0-.5*static_cast<double>(element-3u));
        if(!fillParameterOutputProof(input,false,expectedOffsets,2u,false,3u,13))
            return fail(__LINE__);
        for(std::size_t element=0u;element<255u;++element)
            if(!close(data.mLineStyles.front().elements[element].offset,expectedOffsets[element]))
                return fail(__LINE__);
        expectedOffsets.back()+=.25;
        data.mLineStyles.front().elements.back().offset=expectedOffsets.back();
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u||lines.front()->vertlist.empty())return fail(__LINE__);
        bool mutated=false;
        adapter.change=[&]{
            lines.front()->vertlist.back().areaFillParms.back()[0]+=.25;
            mutated=true;
        };
        const mlineRetargetControls::Snapshot changed(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,true,&data,false,true)
            ||!mutated||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++refusals;++late;
        changed.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,true,&data,false,true)
            ||!fillParameterOutputProof(output,true,expectedOffsets,2u,false,3u,13)
            ||!changed.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE simple fill projections="<<projections<<" (wide="<<wideProjections
        <<"); cut/malformed/late refusals="<<refusals<<"; retries="<<retries
        <<"; readbacks="<<readbacks<<"; late="<<late<<'\n';
    return projections==72u&&wideProjections==24u&&refusals==9u&&retries==9u
        &&readbacks==81u&&late==1u;
}
bool runFillParameterProfilesTemporary() {
    const auto dir=std::filesystem::temp_directory_path() /
        ("libdxfrw-mline-fill-parameter-profiles-"
         +std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runFillParameterProfiles(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE fill-parameter artifacts: "<<dir<<'\n';
    return passed;
}
bool runTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-offset-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=run(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed offset artifacts: "<<dir<<'\n';
    return passed;
}
bool runRetargetOffset(const std::filesystem::path& dir) {
    const auto input=dir/"retarget-offset-input.dxf",output=dir/"retarget-offset-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u;
    std::size_t capProfiles=0u,capReadbacks=0u,capRefusals=0u,capRetries=0u,capLate=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE retarget offset line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    for(bool targetStyleEdit:{false,true})for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(sourceBinary,false,!targetStyleEdit),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);
        if(targetStyleEdit)mlineRetargetControls::style(data,0xD2u).elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)) {
            std::cerr<<"retarget offset export failed sourceBinary="<<sourceBinary<<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
        }
        if(!retargetOutputProof(output,outputBinary)) {
            std::cerr<<"retarget offset output proof failed sourceBinary="<<sourceBinary<<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
        }
        if(!caller.same(data)){std::cerr<<"retarget offset caller state changed\n";return fail(__LINE__);}
        ++profiles;++readbacks;
    }
    // Offset-only group-340 retargets preserve the MLINE group-71 cap flags.
    // These flags do not change the per-vertex parameter arrays, so prove the
    // same physical groups and semantic readback for each documented cap mode.
    for(const int entityFlags:{5,9,13})
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,retargetRecipe(sourceBinary,false,true,entityFlags),
                    sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||data.mLineStyles.size()!=2u)return fail(__LINE__);
            const auto sourceLines=mlineStyleAuthorityControls::consumers(data);
            if(sourceLines.size()!=2u||sourceLines[0]->openClosed!=entityFlags
                ||sourceLines[1]->openClosed!=entityFlags)return fail(__LINE__);
            mlineRetargetControls::request(data,3u);
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                    &data,false,true)
                ||!retargetOutputProof(output,outputBinary,afterOffsets,90.0,90.0,
                    2,entityFlags)
                ||!caller.same(data))return fail(__LINE__);
            ++capProfiles;++capReadbacks;
        }
    // Closed and unknown group-71 flags still refuse without replacing the
    // destination or mutating caller state. A newly imported valid source is
    // retried through the same writer instance.
    for(const int entityFlags:{3,17})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(false,false,true,entityFlags),false,
                "AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!caller.same(data))return fail(__LINE__);
        ++capRefusals;
        dx_iface correctedReader;dx_data correctedData;
        if(!write(input,retargetRecipe(false,false,true,13),false,"AC1027")
            ||!correctedReader.fileImport(input.string(),&correctedData,false)
            ||correctedData.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(correctedData,3u);
        const mlineRetargetControls::Snapshot corrected(correctedData);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                &correctedData,false,true)
            ||!retargetOutputProof(output,outputBinary,afterOffsets,90.0,90.0,
                2,13)
            ||!corrected.same(correctedData))return fail(__LINE__);
        ++capRetries;++capReadbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,retargetRecipe(false,false,true,13),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);
        const mlineRetargetControls::Snapshot caller(data);
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                &data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return fail(__LINE__);
        ++capLate;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                &data,false,true)
            ||!retargetOutputProof(output,outputBinary,afterOffsets,90.0,90.0,
                2,13)
            ||!caller.same(data))return fail(__LINE__);
        ++capRetries;++capReadbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        mlineRetargetControls::request(data,3u);auto& target=mlineRetargetControls::style(data,0xD2u);
        target.flags=0;target.elements[0].offset=afterOffsets[0];const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;target.flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary)||!corrected.same(data))return fail(__LINE__);
        ++retries;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,retargetRecipe(false),false,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        mlineRetargetControls::request(data,3u);mlineRetargetControls::style(data,0xD2u).elements[0].offset=afterOffsets[0];
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE retarget offset profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<"; capProfiles="<<capProfiles
        <<"; capReadbacks="<<capReadbacks<<"; capRefusals="<<capRefusals
        <<"; capLate="<<capLate<<"; capRetries="<<capRetries<<'\n';
    return profiles==8u&&readbacks==10u&&refusals==2u&&late==2u&&retries==4u
        &&capProfiles==12u&&capReadbacks==18u&&capRefusals==4u
        &&capLate==2u&&capRetries==6u;
}
bool runRetargetOffsetTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-retarget-offset-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runRetargetOffset(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE retarget offset artifacts: "<<dir<<'\n';
    return passed;
}
bool runRetargetAngles(const std::filesystem::path& dir) {
    constexpr double targetStartAngle=60.0,targetEndAngle=120.0;
    const auto input=dir/"retarget-angles-input.dxf",output=dir/"retarget-angles-output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,late=0u;
    std::size_t flagOnlyRefusals=0u,flagOnlyRetries=0u;
    std::size_t capProfiles=0u,capReadbacks=0u,capRefusals=0u,capRetries=0u,capLate=0u;
    const std::array<double,2> combinedOffsets{{1.5,-1.25}};
    std::size_t combinedProfiles=0u,combinedReadbacks=0u,combinedRefusals=0u,combinedRetries=0u,combinedLate=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE retarget angles line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);
        auto& target=mlineRetargetControls::style(data,0xD2u);
        target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary,beforeOffsets,targetStartAngle,targetEndAngle)
            ||!caller.same(data))return fail(__LINE__);
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);auto& target=mlineRetargetControls::style(data,0xD2u);
        target.flags=0;target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;target.flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary,beforeOffsets,targetStartAngle,targetEndAngle)
            ||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,retargetRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);auto& target=mlineRetargetControls::style(data,0xD2u);
        target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary,beforeOffsets,targetStartAngle,targetEndAngle)
            ||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    // Isolate a documented MLINESTYLE flag change from angle, offset, arity,
    // and consumer-geometry edits. Adding bit 16 requests a square start cap;
    // the current projection must refuse rather than silently claim to model
    // that rendering change. Restoring the source flag must permit retry.
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);auto& target=mlineRetargetControls::style(data,0xD2u);
        if(target.flags!=2||target.elements.size()!=2u
            ||!close(target.elements[0].offset,beforeOffsets[0])||!close(target.elements[1].offset,beforeOffsets[1])
            ||!close(target.startAngle,90.0)||!close(target.endAngle,90.0))return fail(__LINE__);
        target.flags=18;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++flagOnlyRefusals;target.flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary,beforeOffsets,90.0,90.0)
            ||!corrected.same(data))return fail(__LINE__);
        ++flagOnlyRetries;++readbacks;
    }
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(sourceBinary),sourceBinary,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);auto& target=mlineRetargetControls::style(data,0xD2u);
        target.elements[0].offset=combinedOffsets[0];target.elements[1].offset=combinedOffsets[1];
        target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary,combinedOffsets,targetStartAngle,targetEndAngle)
            ||!caller.same(data))return fail(__LINE__);
        ++combinedProfiles;++combinedReadbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);auto& target=mlineRetargetControls::style(data,0xD2u);
        target.elements[0].offset=combinedOffsets[0];target.elements[1].offset=combinedOffsets[1];
        target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;target.flags=0;
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++combinedRefusals;target.flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary,combinedOffsets,targetStartAngle,targetEndAngle)
            ||!corrected.same(data))return fail(__LINE__);
        ++combinedRetries;++combinedReadbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!write(input,retargetRecipe(false),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);auto& target=mlineRetargetControls::style(data,0xD2u);
        target.elements[0].offset=combinedOffsets[0];target.elements[1].offset=combinedOffsets[1];
        target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++combinedLate;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!retargetOutputProof(output,outputBinary,combinedOffsets,targetStartAngle,targetEndAngle)
            ||!caller.same(data))return fail(__LINE__);
        ++combinedRetries;++combinedReadbacks;
    }
    // MLINE group 71 values 5, 9 and 13 retain the documented open/has-vertices
    // bit while suppressing the start cap, end cap, or both. These flags do
    // not add cuts to the element parameter arrays; prove the normal angle
    // retarget projection still updates endpoint miters and group-41 values.
    for(const int entityFlags:{5,9,13})
        for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
            dx_iface adapter;dx_data data;
            if(!write(input,retargetRecipe(sourceBinary,false,false,entityFlags),
                    sourceBinary,"AC1027")
                ||!adapter.fileImport(input.string(),&data,false)
                ||data.mLineStyles.size()!=2u)return fail(__LINE__);
            const auto sourceLines=mlineStyleAuthorityControls::consumers(data);
            if(sourceLines.size()!=2u
                ||sourceLines[0]->openClosed!=entityFlags
                ||sourceLines[1]->openClosed!=entityFlags)return fail(__LINE__);
            mlineRetargetControls::request(data,3u);
            auto& target=mlineRetargetControls::style(data,0xD2u);
            target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
            const mlineRetargetControls::Snapshot caller(data);
            if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,
                    &data,false,true)
                ||!retargetOutputProof(output,outputBinary,beforeOffsets,
                    targetStartAngle,targetEndAngle,2,entityFlags)
                ||!caller.same(data))return fail(__LINE__);
            ++capProfiles;++capReadbacks;
        }
    // Closed or unknown group-71 bits remain fail-closed. A corrected source
    // profile succeeds on the same adapter after each refusal.
    for(const int entityFlags:{3,17}) {
        dx_iface adapter;dx_data data;
        if(!write(input,retargetRecipe(false,false,false,entityFlags),false,
                "AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);
        auto& target=mlineRetargetControls::style(data,0xD2u);
        target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)
            ||!caller.same(data))return fail(__LINE__);
        ++capRefusals;
        dx_iface correctedReader;
        dx_data correctedData;
        if(!write(input,retargetRecipe(false,false,false,13),false,"AC1027")
            ||!correctedReader.fileImport(input.string(),&correctedData,false)
            ||correctedData.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(correctedData,3u);
        auto& correctedTarget=mlineRetargetControls::style(correctedData,0xD2u);
        correctedTarget.startAngle=targetStartAngle;
        correctedTarget.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot corrected(correctedData);
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&correctedData,false,true)
            ||!retargetOutputProof(output,false,beforeOffsets,targetStartAngle,
                targetEndAngle,2,13)
            ||!corrected.same(correctedData))return fail(__LINE__);
        ++capRetries;++capReadbacks;
    }
    {
        Editing adapter;dx_data data;
        if(!write(input,retargetRecipe(false,false,false,13),false,"AC1027")
            ||!adapter.fileImport(input.string(),&data,false)
            ||data.mLineStyles.size()!=2u)return fail(__LINE__);
        mlineRetargetControls::request(data,3u);
        auto& target=mlineRetargetControls::style(data,0xD2u);
        target.startAngle=targetStartAngle;target.endAngle=targetEndAngle;
        const mlineRetargetControls::Snapshot caller(data);
        const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};
        sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,true,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))
            return fail(__LINE__);
        ++capLate;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,true,&data,false,true)
            ||!retargetOutputProof(output,true,beforeOffsets,targetStartAngle,
                targetEndAngle,2,13)
            ||!caller.same(data))return fail(__LINE__);
        ++capRetries;++capReadbacks;
    }
    std::cout<<"MLINE retarget angle profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals
        <<"; late="<<late<<"; retries="<<retries<<"; combinedProfiles="<<combinedProfiles
        <<"; combinedReadbacks="<<combinedReadbacks<<"; combinedRefusals="<<combinedRefusals
        <<"; combinedLate="<<combinedLate<<"; combinedRetries="<<combinedRetries
        <<"; flagOnlyRefusals="<<flagOnlyRefusals<<"; flagOnlyRetries="<<flagOnlyRetries
        <<"; capProfiles="<<capProfiles<<"; capReadbacks="<<capReadbacks
        <<"; capRefusals="<<capRefusals<<"; capLate="<<capLate
        <<"; capRetries="<<capRetries<<'\n';
    return profiles==4u&&readbacks==10u&&refusals==2u&&late==2u&&retries==4u
        &&combinedProfiles==4u&&combinedReadbacks==8u&&combinedRefusals==2u&&combinedLate==2u&&combinedRetries==4u
        &&flagOnlyRefusals==2u&&flagOnlyRetries==2u&&capProfiles==12u
        &&capReadbacks==15u&&capRefusals==2u&&capLate==1u&&capRetries==3u;
}
bool runRetargetAnglesTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-retarget-angles-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runRetargetAngles(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE retarget angle artifacts: "<<dir<<'\n';
    return passed;
}
bool appendOutputProof(const std::filesystem::path& path,bool binary,int entityFlags=1) {
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const mlineStyleAuthorityControls::Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    const mlineStyleAuthorityControls::Row* style=nullptr;unsigned styles=0u,consumers=0u;
    for(const auto& row:rows)if(row.type=="MLINESTYLE") {
        style=&row;++styles;const auto offsets=values(row,49);
        if(values(row,2)!=std::vector<std::string>{"OLD_BODY_NAME"}||values(row,71).size()!=1u
            ||std::stod(values(row,71).front())!=3.0||values(row,70).size()!=1u
            ||std::stoi(values(row,70).front())!=2||offsets.size()!=3u
            ||!close(std::stod(offsets[0]),beforeOffsets[0])||!close(std::stod(offsets[1]),beforeOffsets[1])
            ||!close(std::stod(offsets[2]),-1.25))return false;
    }
    if(styles!=1u||!style)return false;
    const auto outputHandle=style->id;
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        if(profile>1u||row.section!=(profile?"BLOCKS":"ENTITIES")
            ||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{outputHandle}
            ||values(row,71).size()!=1u||std::stoi(values(row,71).front())!=entityFlags
            ||values(row,73).size()!=1u||std::stod(values(row,73).front())!=3.0
            ||!values(row,42).empty())return false;
        const auto segmentCounts=values(row,74),fillCounts=values(row,75),parameters=values(row,41);
        if(segmentCounts.size()!=9u||fillCounts.size()!=9u||parameters.size()!=18u)return false;
        for(const auto& count:segmentCounts)if(std::stod(count)!=2.0)return false;
        for(const auto& count:fillCounts)if(std::stod(count)!=0.0)return false;
        std::size_t at=0u;const double shift=justification(profile)==2u?1.25:0.0;
        for(unsigned vertex=0u;vertex<3u;++vertex)for(unsigned element=0u;element<3u;++element) {
            const double offset=element==0u?beforeOffsets[0]:element==1u?beforeOffsets[1]:-1.25;
            if(!close(std::stod(parameters[at++]),parameterForOffset(profile,vertex,offset,shift))
                ||std::stod(parameters[at++])!=0.0)return false;
        }
        ++consumers;
    }
    if(consumers!=2u)return false;
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().elements.size()!=3u
        ||!close(actual.mLineStyles.front().elements[0].offset,beforeOffsets[0])
        ||!close(actual.mLineStyles.front().elements[1].offset,beforeOffsets[1])
        ||!close(actual.mLineStyles.front().elements[2].offset,-1.25))return false;
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u)return false;
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        const auto sameCoord=[](const DRW_Coord& value,const Vec& expected) {
            return close(value.x,expected.x)&&close(value.y,expected.y)&&close(value.z,expected.z);
        };
        const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        if(profile>1u||line->numLines!=3u||line->numVerts!=3u||line->vertlist.size()!=3u
            ||line->openClosed!=entityFlags||!close(line->scale,scale(profile))
            ||!sameCoord(line->basePoint,vertices.front().first)||!sameCoord(line->extPoint,ext))return false;
        const double shift=justification(profile)==2u?1.25:0.0;
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto& point=line->vertlist[vertex];if(point.segParms.size()!=3u||point.areaFillParms.size()!=3u)return false;
            if(!sameCoord(point.position,vertices[vertex].first)
                ||!sameCoord(point.vertexDir,vertices[vertex].second)
                ||!sameCoord(point.miterDir,miter(profile,vertices,vertex)))return false;
            for(unsigned element=0u;element<3u;++element) {
                const double offset=element==0u?beforeOffsets[0]:element==1u?beforeOffsets[1]:-1.25;
                if(point.segParms[element].size()!=2u
                    ||!close(point.segParms[element][0],parameterForOffset(profile,vertex,offset,shift))
                    ||point.segParms[element][1]!=0.0||!point.areaFillParms[element].empty())return false;
            }
        }
    }
    return true;
}
bool removalOutputProof(const std::filesystem::path& path,bool binary,unsigned retainedElement=0u,
        int entityFlags=1) {
    if(retainedElement>1u)return false;
    const double retainedOffset=beforeOffsets[retainedElement];
    const int retainedColor=retainedElement?3:1;
    const std::string retainedLinetype=retainedElement?"Continuous":"ByLayer";
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const mlineStyleAuthorityControls::Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    const mlineStyleAuthorityControls::Row* style=nullptr;unsigned styles=0u,consumers=0u;
    for(const auto& row:rows)if(row.type=="MLINESTYLE") {
        style=&row;++styles;const auto offsets=values(row,49),colors=values(row,62),linetypes=values(row,6);
        const auto elementCount=values(row,71);
        if(values(row,2)!=std::vector<std::string>{"OLD_BODY_NAME"}||elementCount.size()!=1u
            ||std::stod(elementCount.front())!=1.0
            ||offsets.size()!=1u||!close(std::stod(offsets.front()),retainedOffset)
            ||colors.size()!=2u||std::stoi(colors[0])!=256||std::stoi(colors[1])!=retainedColor
            ||linetypes!=std::vector<std::string>{retainedLinetype}) {
            std::cerr<<"consumed removal style output mismatch name="<<(values(row,2).empty()?"":values(row,2).front())
                <<" count="<<(values(row,71).empty()?"":values(row,71).front())<<" offsets="<<offsets.size()
                <<" colors="<<colors.size()<<" linetypes="<<linetypes.size()<<'\n';return false;}
    }
    if(styles!=1u||!style) {std::cerr<<"consumed removal style count mismatch\n";return false;}
    const auto outputHandle=style->id;
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        const auto lineCounts=values(row,73);
        if(profile>1u||row.section!=(profile?"BLOCKS":"ENTITIES")
            ||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{outputHandle}
            ||values(row,71).size()!=1u||std::stoi(values(row,71).front())!=entityFlags
            ||lineCounts.size()!=1u||std::stod(lineCounts.front())!=1.0||!values(row,42).empty()) {std::cerr<<"consumed removal MLINE shape mismatch\n";return false;}
        const auto segmentCounts=values(row,74),fillCounts=values(row,75),parameters=values(row,41);
        if(segmentCounts.size()!=3u||fillCounts.size()!=3u||parameters.size()!=6u) {std::cerr<<"consumed removal MLINE array count mismatch\n";return false;}
        for(const auto& count:segmentCounts)if(std::stod(count)!=2.0) {std::cerr<<"consumed removal segment count value mismatch\n";return false;}
        for(const auto& count:fillCounts)if(std::stod(count)!=0.0) {std::cerr<<"consumed removal fill count value mismatch\n";return false;}
        const double shift=justification(profile)==2u?-retainedOffset:0.0;
        std::size_t at=0u;
        for(unsigned vertex=0u;vertex<3u;++vertex)
            if(!close(std::stod(parameters[at++]),parameterForOffset(profile,vertex,retainedOffset,shift))
                ||std::stod(parameters[at++])!=0.0) {std::cerr<<"consumed removal MLINE parameter mismatch profile="<<profile<<" vertex="<<vertex<<'\n';return false;}
        ++consumers;
    }
    if(consumers!=2u) {std::cerr<<"consumed removal MLINE record count mismatch\n";return false;}
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().elements.size()!=1u
        ||!close(actual.mLineStyles.front().elements.front().offset,retainedOffset)
        ||actual.mLineStyles.front().elements.front().color!=retainedColor
        ||actual.mLineStyles.front().elements.front().linetype!=retainedLinetype) {std::cerr<<"consumed removal style readback mismatch\n";return false;}
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u) {std::cerr<<"consumed removal MLINE readback count mismatch\n";return false;}
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        const auto sameCoord=[](const DRW_Coord& value,const Vec& expected) {
            return close(value.x,expected.x)&&close(value.y,expected.y)&&close(value.z,expected.z);
        };
        const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        if(profile>1u||line->numLines!=1u||line->numVerts!=3u||line->vertlist.size()!=3u
            ||line->openClosed!=entityFlags||!close(line->scale,scale(profile))
            ||!sameCoord(line->basePoint,vertices.front().first)||!sameCoord(line->extPoint,ext))return false;
        const double shift=justification(profile)==2u?-retainedOffset:0.0;
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto& point=line->vertlist[vertex];
            if(point.segParms.size()!=1u||point.areaFillParms.size()!=1u
                ||!sameCoord(point.position,vertices[vertex].first)
                ||!sameCoord(point.vertexDir,vertices[vertex].second)
                ||!sameCoord(point.miterDir,miter(profile,vertices,vertex))
                ||point.segParms.front().size()!=2u
                ||!close(point.segParms.front()[0],parameterForOffset(profile,vertex,retainedOffset,shift))
                ||point.segParms.front()[1]!=0.0||!point.areaFillParms.front().empty()) {std::cerr<<"consumed removal MLINE readback parameters mismatch profile="<<profile<<" vertex="<<vertex<<'\n';return false;}
        }
    }
    return true;
}
bool multiRemovalOutputProof(const std::filesystem::path& path,bool binary,
        const std::vector<std::size_t>& survivorIndices,const std::vector<double>& sourceOffsets,
        const std::vector<int>& sourceColors,const std::vector<std::string>& sourceLinetypes) {
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const mlineStyleAuthorityControls::Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    if(sourceOffsets.empty()||sourceOffsets.size()!=sourceColors.size()||sourceOffsets.size()!=sourceLinetypes.size()
        ||sourceOffsets.size()>UINT8_MAX||survivorIndices.empty()||survivorIndices.size()>=sourceOffsets.size())return false;
    std::vector<double> offsets;std::vector<int> colors;std::vector<std::string> linetypes;
    std::size_t previousIndex=0u;bool havePrevious=false;
    for(const auto index:survivorIndices) {
        if(index>=sourceOffsets.size()||(havePrevious&&index<=previousIndex))return false;
        offsets.push_back(sourceOffsets[index]);colors.push_back(sourceColors[index]);linetypes.push_back(sourceLinetypes[index]);
        previousIndex=index;havePrevious=true;
    }
    const double targetMinimum=*std::min_element(offsets.begin(),offsets.end());
    const mlineStyleAuthorityControls::Row* style=nullptr;unsigned styles=0u,consumers=0u;
    for(const auto& row:rows)if(row.type=="MLINESTYLE") {
        style=&row;++styles;const auto elementCounts=values(row,71),actualOffsets=values(row,49);
        const auto actualColors=values(row,62),actualLinetypes=values(row,6);
        if(values(row,2)!=std::vector<std::string>{"OLD_BODY_NAME"}||elementCounts.size()!=1u
            ||std::stod(elementCounts.front())!=static_cast<double>(offsets.size())||actualOffsets.size()!=offsets.size()
            ||actualColors.size()!=colors.size()+1u||actualLinetypes.size()!=linetypes.size())return false;
        for(std::size_t i=0u;i<offsets.size();++i)
            if(!close(std::stod(actualOffsets[i]),offsets[i])||std::stoi(actualColors[i+1u])!=colors[i]
                ||actualLinetypes[i]!=linetypes[i])return false;
        if(std::stoi(actualColors.front())!=256)return false;
    }
    if(styles!=1u||!style)return false;
    for(const std::string name:{"ByLayer","Continuous"}) {
        const mlineStyleAuthorityControls::Row* provider=nullptr;
        for(const auto& row:rows)if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{name}) {
            if(provider)return false;provider=&row;
        }
        if(!provider||provider->section!="TABLES"||provider->id.empty()||values(*provider,5).size()!=1u
            ||values(*provider,330).size()!=1u)return false;
        const auto table=std::find_if(rows.begin(),rows.end(),[&](const auto& row) {
            return row.id==provider->owner&&row.type=="TABLE"&&values(row,2)==std::vector<std::string>{"LTYPE"};
        });
        if(table==rows.end())return false;
    }
    const auto outputHandle=style->id;
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        const auto lineCounts=values(row,73),segmentCounts=values(row,74),fillCounts=values(row,75),parameters=values(row,41);
        if(profile>1u||row.section!=(profile?"BLOCKS":"ENTITIES")
            ||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{outputHandle}
            ||lineCounts.size()!=1u||std::stod(lineCounts.front())!=static_cast<double>(offsets.size())
            ||segmentCounts.size()!=3u*offsets.size()||fillCounts.size()!=3u*offsets.size()
            ||parameters.size()!=6u*offsets.size()||!values(row,42).empty())return false;
        for(const auto& count:segmentCounts)if(std::stod(count)!=2.0)return false;
        for(const auto& count:fillCounts)if(std::stod(count)!=0.0)return false;
        const double shift=justification(profile)==2u?-targetMinimum:0.0;std::size_t at=0u;
        for(unsigned vertex=0u;vertex<3u;++vertex)for(const double offset:offsets)
            if(!close(std::stod(parameters[at++]),parameterForOffset(profile,vertex,offset,shift))
                ||std::stod(parameters[at++])!=0.0)return false;
        ++consumers;
    }
    if(consumers!=2u)return false;
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().elements.size()!=offsets.size())return false;
    for(std::size_t i=0u;i<offsets.size();++i)if(!close(actual.mLineStyles.front().elements[i].offset,offsets[i])
        ||actual.mLineStyles.front().elements[i].color!=colors[i]
        ||actual.mLineStyles.front().elements[i].linetype!=linetypes[i])return false;
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u)return false;
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        const auto sameCoord=[](const DRW_Coord& value,const Vec& expected) {
            return close(value.x,expected.x)&&close(value.y,expected.y)&&close(value.z,expected.z);
        };
        const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        if(profile>1u||line->numLines!=offsets.size()||line->numVerts!=3u||line->vertlist.size()!=3u
            ||line->openClosed!=1u||!close(line->scale,scale(profile))
            ||!sameCoord(line->basePoint,vertices.front().first)||!sameCoord(line->extPoint,ext))return false;
        const double shift=justification(profile)==2u?-targetMinimum:0.0;
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto& point=line->vertlist[vertex];if(point.segParms.size()!=offsets.size()||point.areaFillParms.size()!=offsets.size()
                ||!sameCoord(point.position,vertices[vertex].first)
                ||!sameCoord(point.vertexDir,vertices[vertex].second)
                ||!sameCoord(point.miterDir,miter(profile,vertices,vertex)))return false;
            for(std::size_t element=0u;element<offsets.size();++element)
                if(point.segParms[element].size()!=2u
                    ||!close(point.segParms[element][0],parameterForOffset(profile,vertex,offsets[element],shift))
                    ||point.segParms[element][1]!=0.0||!point.areaFillParms[element].empty())return false;
        }
    }
    return true;
}
bool multiRemovalOutputProof(const std::filesystem::path& path,bool binary,
        const std::vector<std::size_t>& survivorIndices) {
    return multiRemovalOutputProof(path,binary,survivorIndices,
        {beforeOffsets[0],beforeOffsets[1],-1.25,-2.0},{1,3,4,5},
        {"ByLayer","Continuous","ByLayer","Continuous"});
}
bool multiAppendOutputProof(const std::filesystem::path& path,bool binary,unsigned targetCount=4u) {
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const mlineStyleAuthorityControls::Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    const std::array<double,10> initialOffsets{{beforeOffsets[0],beforeOffsets[1],-1.25,-2.0,-3.0,-4.0,-5.0,-6.0,-7.0,-8.0}};
    const std::array<int,10> initialColors{{1,3,4,5,6,7,8,9,10,11}};
    const std::array<std::string,10> initialLinetypes{{"ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous"}};
    if(targetCount<3u||targetCount>UINT8_MAX)return false;
    std::vector<double> offsets(initialOffsets.begin(),initialOffsets.end());
    std::vector<int> colors(initialColors.begin(),initialColors.end());
    std::vector<std::string> linetypes(initialLinetypes.begin(),initialLinetypes.end());
    for(std::size_t i=initialOffsets.size();i<targetCount;++i) {
        offsets.push_back(-static_cast<double>(i-1u));
        colors.push_back(12+static_cast<int>((i-initialOffsets.size())%244u));
        linetypes.push_back(i%2u==0u?"ByLayer":"Continuous");
    }
    const double targetMinimum=*std::min_element(offsets.begin(),offsets.begin()+static_cast<std::ptrdiff_t>(targetCount));
    const mlineStyleAuthorityControls::Row* style=nullptr;unsigned styles=0u,consumers=0u;
    for(const auto& row:rows)if(row.type=="MLINESTYLE") {
        style=&row;++styles;const auto elementCounts=values(row,71),actualOffsets=values(row,49);
        const auto actualColors=values(row,62),actualLinetypes=values(row,6);
        if(values(row,2)!=std::vector<std::string>{"OLD_BODY_NAME"}||elementCounts.size()!=1u
            ||std::stod(elementCounts.front())!=targetCount||actualOffsets.size()!=targetCount
            ||actualColors.size()!=targetCount+1u||actualLinetypes.size()!=targetCount)return false;
        for(std::size_t i=0u;i<targetCount;++i)
            if(!close(std::stod(actualOffsets[i]),offsets[i])||std::stoi(actualColors[i+1u])!=colors[i]
                ||actualLinetypes[i]!=linetypes[i])return false;
        if(std::stoi(actualColors.front())!=256)return false;
    }
    if(styles!=1u||!style)return false;
    for(const std::string name:{"ByLayer","Continuous"}) {
        const mlineStyleAuthorityControls::Row* provider=nullptr;
        for(const auto& row:rows)if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{name}) {
            if(provider)return false;provider=&row;
        }
        if(!provider||provider->section!="TABLES"||provider->id.empty()||values(*provider,5).size()!=1u
            ||values(*provider,330).size()!=1u)return false;
        const auto table=std::find_if(rows.begin(),rows.end(),[&](const auto& row) {
            return row.id==provider->owner&&row.type=="TABLE"&&values(row,2)==std::vector<std::string>{"LTYPE"};
        });
        if(table==rows.end())return false;
    }
    const auto outputHandle=style->id;
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        const auto lineCounts=values(row,73),segmentCounts=values(row,74),fillCounts=values(row,75),parameters=values(row,41);
        if(profile>1u||row.section!=(profile?"BLOCKS":"ENTITIES")
            ||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{outputHandle}
            ||lineCounts.size()!=1u||std::stod(lineCounts.front())!=targetCount
            ||segmentCounts.size()!=3u*targetCount||fillCounts.size()!=3u*targetCount
            ||parameters.size()!=6u*targetCount||!values(row,42).empty())return false;
        for(const auto& count:segmentCounts)if(std::stod(count)!=2.0)return false;
        for(const auto& count:fillCounts)if(std::stod(count)!=0.0)return false;
        const double shift=justification(profile)==2u?-targetMinimum:0.0;std::size_t at=0u;
        for(unsigned vertex=0u;vertex<3u;++vertex)for(std::size_t element=0u;element<targetCount;++element) {
            const double offset=offsets[element];
            if(!close(std::stod(parameters[at++]),parameterForOffset(profile,vertex,offset,shift))
                ||std::stod(parameters[at++])!=0.0)return false;
        }
        ++consumers;
    }
    if(consumers!=2u)return false;
    dx_iface reader;dx_data actual;if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().elements.size()!=targetCount)return false;
    for(std::size_t i=0u;i<targetCount;++i)if(!close(actual.mLineStyles.front().elements[i].offset,offsets[i])
        ||actual.mLineStyles.front().elements[i].color!=colors[i]
        ||actual.mLineStyles.front().elements[i].linetype!=linetypes[i])return false;
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u)return false;
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        const auto sameCoord=[](const DRW_Coord& value,const Vec& expected) {
            return close(value.x,expected.x)&&close(value.y,expected.y)&&close(value.z,expected.z);
        };
        const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        if(profile>1u||line->numLines!=targetCount||line->numVerts!=3u||line->vertlist.size()!=3u
            ||line->openClosed!=1u||!close(line->scale,scale(profile))
            ||!sameCoord(line->basePoint,vertices.front().first)||!sameCoord(line->extPoint,ext))return false;
        const double shift=justification(profile)==2u?-targetMinimum:0.0;
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto& point=line->vertlist[vertex];if(point.segParms.size()!=targetCount||point.areaFillParms.size()!=targetCount
                ||!sameCoord(point.position,vertices[vertex].first)
                ||!sameCoord(point.vertexDir,vertices[vertex].second)
                ||!sameCoord(point.miterDir,miter(profile,vertices,vertex)))return false;
            for(std::size_t element=0u;element<targetCount;++element)
                if(point.segParms[element].size()!=2u
                    ||!close(point.segParms[element][0],parameterForOffset(profile,vertex,offsets[element],shift))
                    ||point.segParms[element][1]!=0.0||!point.areaFillParms[element].empty())return false;
        }
    }
    return true;
}
bool sourceCountAppendOutputProof(const std::filesystem::path& path,bool binary,
        const std::vector<double>& offsets,const std::vector<int>& colors,const std::vector<std::string>& linetypes) {
    if(offsets.size()<3u||colors.size()!=offsets.size()||linetypes.size()!=offsets.size())return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto values=[](const mlineStyleAuthorityControls::Row& row,int code) {
        std::vector<std::string> result;for(const auto& field:row.fields)if(field.first==code)result.push_back(field.second);return result;
    };
    const auto fail=[](int line) {std::cerr<<"source-count output mismatch line="<<line<<'\n';return false;};
    const mlineStyleAuthorityControls::Row* style=nullptr;unsigned styles=0u,consumers=0u;
    for(const auto& row:rows)if(row.type=="MLINESTYLE") {
        style=&row;++styles;
        const auto actualOffsets=values(row,49),actualColors=values(row,62),actualLinetypes=values(row,6);
        const auto styleCounts=values(row,71);
        if(values(row,2)!=std::vector<std::string>{"OLD_BODY_NAME"}
            ||styleCounts.size()!=1u||std::stod(styleCounts.front())!=static_cast<double>(offsets.size())
            ||actualOffsets.size()!=offsets.size()||actualColors.size()!=offsets.size()+1u
            ||actualLinetypes.size()!=offsets.size()||std::stoi(actualColors.front())!=256) {
            std::cerr<<"style shape name="<<(values(row,2).empty()?"":values(row,2).front())
                <<" count="<<(values(row,71).empty()?"":values(row,71).front())
                <<" offsets="<<actualOffsets.size()<<" colors="<<actualColors.size()
                <<" linetypes="<<actualLinetypes.size()<<" firstColor="<<(actualColors.empty()?"":actualColors.front())<<'\n';
            return fail(__LINE__);
        }
        for(std::size_t i=0u;i<offsets.size();++i)
            if(!close(std::stod(actualOffsets[i]),offsets[i])||std::stoi(actualColors[i+1u])!=colors[i]
                ||actualLinetypes[i]!=linetypes[i])return fail(__LINE__);
    }
    if(styles!=1u||!style)return fail(__LINE__);
    for(const std::string name:{"ByLayer","Continuous"}) {
        const mlineStyleAuthorityControls::Row* provider=nullptr;
        for(const auto& row:rows)if(row.type=="LTYPE"&&values(row,2)==std::vector<std::string>{name}) {
            if(provider)return fail(__LINE__);provider=&row;
        }
        if(!provider||provider->section!="TABLES"||provider->id.empty()||values(*provider,5).size()!=1u
            ||values(*provider,330).size()!=1u)return fail(__LINE__);
        const auto table=std::find_if(rows.begin(),rows.end(),[&](const auto& row) {
            return row.id==provider->owner&&row.type=="TABLE"&&values(row,2)==std::vector<std::string>{"LTYPE"};
        });
        if(table==rows.end())return fail(__LINE__);
    }
    const auto outputHandle=style->id;const double targetMinimum=*std::min_element(offsets.begin(),offsets.end());
    for(const auto& row:rows)if(row.type=="MLINE") {
        const unsigned profile=row.section=="ENTITIES"?0u:row.section=="BLOCKS"?1u:2u;
        const auto segmentCounts=values(row,74),fillCounts=values(row,75),parameters=values(row,41);
        if(profile>1u||values(row,2)!=std::vector<std::string>{"OLD_ENTITY_NAME"}
            ||values(row,340)!=std::vector<std::string>{outputHandle}
            ||values(row,73).size()!=1u||std::stod(values(row,73).front())!=static_cast<double>(offsets.size())
            ||segmentCounts.size()!=3u*offsets.size()||fillCounts.size()!=3u*offsets.size()
            ||parameters.size()!=6u*offsets.size()||!values(row,42).empty())return fail(__LINE__);
        for(const auto& count:segmentCounts)if(std::stod(count)!=2.0)return fail(__LINE__);
        for(const auto& count:fillCounts)if(std::stod(count)!=0.0)return fail(__LINE__);
        const double shift=justification(profile)==2u?-targetMinimum:0.0;std::size_t at=0u;
        for(unsigned vertex=0u;vertex<3u;++vertex)for(const double offset:offsets)
            if(!close(std::stod(parameters[at++]),parameterForOffset(profile,vertex,offset,shift))
                ||std::stod(parameters[at++])!=0.0)return fail(__LINE__);
        ++consumers;
    }
    if(consumers!=2u)return fail(__LINE__);
    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)||actual.mLineStyles.size()!=1u
        ||actual.mLineStyles.front().elements.size()!=offsets.size())return fail(__LINE__);
    for(std::size_t i=0u;i<offsets.size();++i)
        if(!close(actual.mLineStyles.front().elements[i].offset,offsets[i])
            ||actual.mLineStyles.front().elements[i].color!=colors[i]
            ||actual.mLineStyles.front().elements[i].linetype!=linetypes[i])return fail(__LINE__);
    const auto lines=mlineStyleAuthorityControls::consumers(actual);if(lines.size()!=2u)return fail(__LINE__);
    for(const auto* line:lines) {
        const unsigned profile=line->justification==1u?0u:line->justification==2u?1u:2u;
        const auto sameCoord=[](const DRW_Coord& value,const Vec& expected) {
            return close(value.x,expected.x)&&close(value.y,expected.y)&&close(value.z,expected.z);
        };
        const auto vertices=geometry(profile);const auto ext=extrusion(profile);
        if(profile>1u||line->styleHandle!=std::stoul(outputHandle,nullptr,16)
            ||line->numLines!=offsets.size()
            ||line->numVerts!=3u||line->vertlist.size()!=3u||line->openClosed!=1u
            ||!close(line->scale,scale(profile))||!sameCoord(line->basePoint,vertices.front().first)
            ||!sameCoord(line->extPoint,ext))return fail(__LINE__);
        const double shift=justification(profile)==2u?-targetMinimum:0.0;
        for(unsigned vertex=0u;vertex<3u;++vertex) {
            const auto& point=line->vertlist[vertex];
            if(point.segParms.size()!=offsets.size()||point.areaFillParms.size()!=offsets.size()
                ||!sameCoord(point.position,vertices[vertex].first)
                ||!sameCoord(point.vertexDir,vertices[vertex].second)
                ||!sameCoord(point.miterDir,miter(profile,vertices,vertex)))return fail(__LINE__);
            for(std::size_t element=0u;element<offsets.size();++element)
                if(point.segParms[element].size()!=2u
                    ||!close(point.segParms[element][0],parameterForOffset(profile,vertex,offsets[element],shift))
                    ||point.segParms[element][1]!=0.0||!point.areaFillParms[element].empty())return fail(__LINE__);
        }
    }
    return true;
}
// Only the imported model is edited. Keep a separate immutable source per
// encoding, and import it anew for every mutation and transaction check.
template<class SourceRecipe>
bool writeConsumedSources(const std::filesystem::path& dir,const std::string& stem,
        SourceRecipe sourceRecipe,std::array<std::string,2>& inputs) {
    for(bool binary:{false,true}) {
        const auto file=dir/(stem+(binary?"-binary-input.dxf":"-input.dxf"));
        if(!write(file,sourceRecipe(binary),binary,"AC1027"))return false;
        inputs[binary]=file.string();
    }
    return true;
}
template<class SourceRecipe>
bool runConsumedSourceCountAppend(const std::filesystem::path& dir,unsigned sourceCount,SourceRecipe sourceRecipe,
        const std::vector<double>& offsets,const std::vector<int>& colors,const std::vector<std::string>& linetypes) {
    const auto stem="consumed-source-"+std::to_string(sourceCount)+"-append";
    const auto output=dir/(stem+"-output.dxf");
    std::size_t profiles=0u,readbacks=0u,refusals=0u,late=0u,retries=0u;
    const auto fail=[&](int line) {
        std::cerr<<"MLINE consumed source-count append line="<<line<<" sourceCount="<<sourceCount
            <<" profiles="<<profiles<<" readbacks="<<readbacks
            <<" refusals="<<refusals<<" late="<<late<<" retries="<<retries<<'\n';return false;
    };
    if(sourceCount<2u||offsets.size()<=sourceCount
        ||colors.size()!=offsets.size()||linetypes.size()!=offsets.size())return fail(__LINE__);
    std::array<std::string,2> inputs;
    if(!writeConsumedSources(dir,stem,sourceRecipe,inputs))return fail(__LINE__);
    const auto append=[&](dx_data& data) {
        if(data.mLineStyles.size()!=1u||data.mLineStyles.front().elements.size()!=sourceCount)return false;
        for(std::size_t index=sourceCount;index<offsets.size();++index) {
            auto element=data.mLineStyles.front().elements.front();
            element.offset=offsets[index];element.color=colors[index];element.linetype=linetypes[index];
            data.mLineStyles.front().elements.push_back(std::move(element));
        }
        return data.mLineStyles.front().elements.size()==offsets.size();
    };
    for(bool sourceBinary:{false,true})for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!adapter.fileImport(inputs[sourceBinary],&data,false)||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)) {
            std::cerr<<"source-count append export failed sourceBinary="<<sourceBinary<<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
        }
        if(!sourceCountAppendOutputProof(output,outputBinary,offsets,colors,linetypes)) {
            std::cerr<<"source-count append output proof failed sourceBinary="<<sourceBinary<<" outputBinary="<<outputBinary<<'\n';return fail(__LINE__);
        }
        if(!caller.same(data)) {std::cerr<<"source-count append changed caller state\n";return fail(__LINE__);}
        ++profiles;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        dx_iface adapter;dx_data data;
        if(!adapter.fileImport(inputs[0],&data,false)||!append(data))return fail(__LINE__);
        data.mLineStyles.front().flags=4;const mlineRetargetControls::Snapshot caller(data);sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output)||!caller.same(data))return fail(__LINE__);
        ++refusals;data.mLineStyles.front().flags=2;const mlineRetargetControls::Snapshot corrected(data);
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!sourceCountAppendOutputProof(output,outputBinary,offsets,colors,linetypes)||!corrected.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool outputBinary:{false,true}) {
        Editing adapter;dx_data data;
        if(!adapter.fileImport(inputs[0],&data,false)||!append(data))return fail(__LINE__);
        const mlineRetargetControls::Snapshot caller(data);const auto lines=mlineStyleAuthorityControls::consumers(data);
        if(lines.size()!=2u)return fail(__LINE__);
        adapter.change=[&]{lines.front()->vertlist.front().segParms.front().front()+=.25;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);
        ++late;caller.restore(data);adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,outputBinary,&data,false,true)
            ||!sourceCountAppendOutputProof(output,outputBinary,offsets,colors,linetypes)||!caller.same(data))return fail(__LINE__);
        ++retries;++readbacks;
    }
    std::cout<<"MLINE consumed source-count="<<sourceCount<<" append profiles="<<profiles<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; late="<<late<<"; retries="<<retries<<'\n';
    return profiles==4u&&readbacks==8u&&refusals==2u&&late==2u&&retries==4u;
}
double consumedAppendOffset(unsigned element) {
    if(element==0u)return 1.25;
    if(element==1u)return -.75;
    if(element==2u)return -1.25;
    return -2.0-.5*static_cast<double>(element-3u);
}
int consumedAppendColor(unsigned element) {
    if(element==0u)return 1;
    if(element==1u)return 3;
    if(element==254u)return 2;
    return static_cast<int>(element)+2;
}
bool runSelectedConsumedAppendSourceCounts(
        const std::filesystem::path& dir,unsigned first,unsigned last,unsigned appendCount=1u) {
    if(first<3u||last<first||last>254u||appendCount==0u)return false;
    for(unsigned sourceCount=first;sourceCount<=last;++sourceCount) {
        if(appendCount>UINT8_MAX-sourceCount)return false;
        const unsigned targetCount=sourceCount+appendCount;
        std::vector<double> offsets;
        std::vector<int> colors;
        std::vector<std::string> linetypes;
        offsets.reserve(targetCount);
        colors.reserve(targetCount);
        linetypes.reserve(targetCount);
        for(unsigned element=0u;element<targetCount;++element) {
            offsets.push_back(consumedAppendOffset(element));
            colors.push_back(consumedAppendColor(element));
            linetypes.emplace_back((element%2u)==0u?"ByLayer":"Continuous");
        }
        const auto sourceRecipe=[sourceCount](bool binary) {
            if(sourceCount==3u)return threeElementRecipe(binary);
            if(sourceCount==4u)return fourElementRecipe(binary);
            return consumedSourceCountRecipe(binary,sourceCount);
        };
        if(!runConsumedSourceCountAppend(dir,sourceCount,sourceRecipe,
                offsets,colors,linetypes))
            return false;
    }
    return true;
}
bool runConsumedFourSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,4u,fourElementRecipe,{1.25,-.75,-1.25,-2.0,-2.5},{1,3,4,5,6},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer"});
}
bool runConsumedThreeSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,3u,threeElementRecipe,{1.25,-.75,-1.25,-2.0},{1,3,4,5},
        {"ByLayer","Continuous","ByLayer","Continuous"});
}
bool runConsumedFiveSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,5u,fiveElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0},{1,3,4,5,6,7},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous"});
}
bool runConsumedSixSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,6u,sixElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0,-3.5},{1,3,4,5,6,7,8},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer"});
}
bool runConsumedSevenSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,7u,sevenElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0,-3.5,-4.0},{1,3,4,5,6,7,8,9},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous"});
}
bool runConsumedEightSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,8u,eightElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0,-3.5,-4.0,-4.5},{1,3,4,5,6,7,8,9,10},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer","Continuous","ByLayer"});
}
bool runConsumedNineSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,9u,nineElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0,-3.5,-4.0,-4.5,-5.0},
        {1,3,4,5,6,7,8,9,10,11},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer",
         "Continuous","ByLayer","Continuous","ByLayer","Continuous"});
}
bool runConsumedTenSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,10u,tenElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0,-3.5,-4.0,-4.5,-5.0,-5.5},
        {1,3,4,5,6,7,8,9,10,11,12},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer",
         "Continuous","ByLayer","Continuous","ByLayer","Continuous",
         "ByLayer"});
}
bool runConsumedElevenSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,11u,elevenElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0,-3.5,-4.0,-4.5,-5.0,-5.5,-6.0},
        {1,3,4,5,6,7,8,9,10,11,12,13},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer",
         "Continuous","ByLayer","Continuous","ByLayer","Continuous",
         "ByLayer","Continuous"});
}
bool runConsumedTwelveSourceAppend(const std::filesystem::path& dir) {
    return runConsumedSourceCountAppend(dir,12u,twelveElementRecipe,
        {1.25,-.75,-1.25,-2.0,-2.5,-3.0,-3.5,-4.0,-4.5,-5.0,-5.5,-6.0,-6.5},
        {1,3,4,5,6,7,8,9,10,11,12,13,14},
        {"ByLayer","Continuous","ByLayer","Continuous","ByLayer",
         "Continuous","ByLayer","Continuous","ByLayer","Continuous",
         "ByLayer","Continuous","ByLayer"});
}
bool runConsumedFourSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-four-source-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedFourSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed four-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedThreeSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-three-source-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedThreeSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed three-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedFiveSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-five-source-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedFiveSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed five-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedSixSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-six-source-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedSixSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed six-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedSevenSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-seven-source-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedSevenSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed seven-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedEightSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-eight-source-append-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);const bool passed=runConsumedEightSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed eight-source append artifacts: "<<dir<<'\n';
    return passed;
}
bool runConsumedNineSourceAppendTemporary() {
    const auto dir=std::filesystem::temp_directory_path()/
        ("libdxfrw-mline-consumed-nine-source-append-"+
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);
    const bool passed=runConsumedNineSourceAppend(dir);
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MLINE consumed nine-source append artifacts: "<<dir<<'\n';
    return passed;
}
}
}

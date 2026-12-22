namespace {
namespace mlineLtypeAppIdXdataControls {
Tags sourceWithBlockEntityHandleXdata(
        bool binary,std::string_view targetBlock="AuthorityBlock",
        std::string_view targetOwner="203",
        DRW::ETYPE entityType=DRW::LINE,bool multiInsert=false) {
    auto fields=source(binary);
    if(entityType==DRW::TEXT)
        fields=withXdataTargetTextStyle(std::move(fields));
    bool provider=false,selected=false,handleInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i].first==0) {
            if(selected&&fields[i].second!="SECTION")selected=false;
            provider=fields[i].second=="LTYPE";
        }
        if(provider&&fields[i]==std::make_pair(2,std::string("EditDash")))
            selected=true;
        if(selected&&fields[i]==std::make_pair(1000,std::string(payload))) {
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i+1u),
                          {1005,"A900"});
            handleInserted=true;
            break;
        }
    }
    if(!handleInserted)
        throw std::runtime_error("block-target LTYPE XDATA host missing");

    bool inBlocks=false,blockInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inBlocks=fields[i+1u]==std::make_pair(2,std::string("BLOCKS"));
            continue;
        }
        if(!inBlocks||fields[i]!=std::make_pair(0,std::string("BLOCK")))
            continue;
        std::size_t blockEnd=i+1u;
        while(blockEnd<fields.size()&&fields[blockEnd].first!=0)++blockEnd;
        bool selectedBlock=false;
        for(std::size_t field=i+1u;field<blockEnd;++field)
            if(fields[field]==std::make_pair(2,std::string(targetBlock)))
                selectedBlock=true;
        if(!selectedBlock) { i=blockEnd-1u; continue; }
        std::size_t endBlock=blockEnd;
        while(endBlock<fields.size()
            &&fields[endBlock]!=std::make_pair(0,std::string("ENDBLK")))
            ++endBlock;
        if(endBlock==fields.size())break;
        const Tags entity=entityType==DRW::ATTDEF
            ?Tags{{0,"ATTDEF"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbText"},
                {10,"1.25"},{20,"2.5"},{30,"3.75"},{40,"2.5"},
                {1,"TARGET_DEFAULT"},{7,"STANDARD"},{11,"4.5"},
                {21,"5.5"},{31,"6.5"},{50,"30"},
                {210,"0"},{220,"0"},{230,"1"},
                {100,"AcDbAttributeDefinition"},{3,"TARGET_PROMPT"},
                {2,"TARGET_TAG"},{70,"0"},{73,"0"},{74,"0"},{280,"0"}}
            :entityType==DRW::WIPEOUT
            ?Tags{{0,"WIPEOUT"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbWipeout"},{90,"0"},
                {10,"1"},{20,"2"},{30,"3"},
                {11,"4"},{21,"5"},{31,"6"},
                {12,"0"},{22,"0"},{32,"1"},{13,"10"},{23,"20"},
                {340,"0"},{70,"0"},{280,"1"},{281,"60"},
                {282,"55"},{283,"5"},{360,"0"},
                {71,"2"},{91,"3"},{14,"0"},{24,"0"},
                {14,"2"},{24,"0"},{14,"1"},{24,"1"},{290,"0"}}
            :entityType==DRW::VIEWPORT
            ?viewportXdataTarget(targetOwner)
            :entityType==DRW::POLYLINE
            ?Tags{{0,"POLYLINE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{39,"0.75"},
                {100,"AcDb2dPolyline"},{10,"0"},{20,"0"},{30,"4"},
                {40,"0.25"},{41,"0.5"},{70,"1"},
                {0,"VERTEX"},{5,"A901"},{330,"A900"},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbVertex"},
                {100,"AcDb2dVertex"},{10,"1"},{20,"2"},{30,"0"},
                {40,"0.5"},{41,"0.75"},{42,"0.25"},{70,"0"},{91,"3"},
                {0,"VERTEX"},{5,"A902"},{330,"A900"},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbVertex"},
                {100,"AcDb2dVertex"},{10,"5"},{20,"2"},{30,"0"},
                {40,"0.25"},{41,"0.5"},{42,"-0.375"},{70,"0"},{91,"5"},
                {0,"VERTEX"},{5,"A903"},{330,"A900"},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbVertex"},
                {100,"AcDb2dVertex"},{10,"3"},{20,"7"},{30,"0"},
                {40,"0.75"},{41,"0.25"},{42,"0.5"},{70,"0"},{91,"7"},
                {0,"SEQEND"},{5,"A904"},{330,"A900"},
                {100,"AcDbEntity"},{8,"SEQ_FOOTER"},{62,"4"}}
            :entityType==DRW::MPOLYGON
            ?Tags{{0,"MPOLYGON"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbMPolygon"},
                {70,"1"},{10,"0"},{20,"0"},{30,"0"},
                {210,"0"},{220,"0"},{230,"1"},{2,"SOLID"},
                {71,"1"},{91,"1"},{92,"0"},{93,"4"},
                {72,"1"},{10,"1"},{20,"2"},{11,"4"},{21,"2"},
                {72,"1"},{10,"4"},{20,"2"},{11,"4"},{21,"5"},
                {72,"1"},{10,"4"},{20,"5"},{11,"1"},{21,"5"},
                {72,"1"},{10,"1"},{20,"5"},{11,"1"},{21,"2"},
                {97,"0"},{75,"0"},{76,"1"},{78,"0"},{98,"0"},
                {11,"0"},{21,"0"},{99,"0"}}
            :entityType==DRW::HATCH
            ?Tags{{0,"HATCH"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbHatch"},
                {10,"0"},{20,"0"},{30,"0"},
                {210,"0"},{220,"0"},{230,"1"},{2,"SOLID"},
                {70,"1"},{71,"0"},{91,"1"},{92,"0"},{93,"4"},
                {72,"1"},{10,"1"},{20,"2"},{11,"4"},{21,"2"},
                {72,"1"},{10,"4"},{20,"2"},{11,"4"},{21,"5"},
                {72,"1"},{10,"4"},{20,"5"},{11,"1"},{21,"5"},
                {72,"1"},{10,"1"},{20,"5"},{11,"1"},{21,"2"},
                {97,"0"},{75,"0"},{76,"1"},{78,"0"},{98,"0"}}
            :entityType==DRW::TOLERANCE
            ?Tags{{0,"TOLERANCE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbFcf"},
                {3,"STANDARD"},{10,"12.25"},{20,"-7.5"},{30,"3"},
                {1,"POSITION_TOLERANCE"},{210,"0"},{220,"0"},{230,"1"},
                {11,"1"},{21,"0"},{31,"0"}}
            :entityType==DRW::LEADER
            ?Tags{{0,"LEADER"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{62,"2"},
                {100,"AcDbLeader"},{3,"STANDARD"},{71,"1"},
                {72,"0"},{73,"3"},{74,"1"},{75,"0"},
                {40,"2"},{41,"4"},{76,"2"},
                {10,"1"},{20,"2"},{30,"3"},
                {10,"4"},{20,"6"},{30,"0"},{77,"7"},
                {210,"0"},{220,"0.6"},{230,"0.8"},
                {211,"0"},{221,"1"},{231,"0"}}
            :entityType==DRW::MTEXT
            ?Tags{{0,"MTEXT"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbMText"},
                {10,"12.5"},{20,"-3"},{30,"4.25"},{40,"2.5"},
                {41,"18"},{71,"1"},{72,"1"},{1,"TARGET-MTEXT"},
                {7,"STANDARD"},{50,"30"},{73,"1"},{44,"1"},
                {210,"0"},{220,"0"},{230,"1"}}
            :entityType==DRW::TEXT
            ?Tags{{0,"TEXT"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbText"},
                {10,"1.25"},{20,"2.5"},{30,"3.75"},{40,"2.5"},
                {1,"TARGET-TEXT"},{50,"30"},{41,"1.25"},{51,"5"},
                {7,"XDATA_TARGET_STYLE"},{71,"2"},{72,"2"},
                {11,"4.5"},{21,"5.5"},{31,"6.5"},{73,"3"}}
            :entityType==DRW::LWPOLYLINE
            ?Tags{{0,"LWPOLYLINE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbPolyline"},
                {90,"3"},{70,"1"},{43,"0"},{38,"4"},
                {10,"1"},{20,"2"},{40,"0.5"},{41,"0.75"},
                {42,"0.25"},{91,"3"},
                {10,"5"},{20,"2"},{40,"0.25"},{41,"0.5"},
                {42,"-0.375"},{91,"5"},
                {10,"3"},{20,"7"},{40,"0.75"},{41,"0.25"},
                {42,"0.5"},{91,"7"}}
            :entityType==DRW::E3DFACE
            ?Tags{{0,"3DFACE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbFace"},
                {10,"1"},{20,"2"},{30,"3"},
                {11,"4"},{21,"2"},{31,"6"},
                {12,"4"},{22,"5"},{32,"9"},
                {13,"1"},{23,"5"},{33,"6"},{70,"5"}}
            :entityType==DRW::THREEDLINE
            ?Tags{{0,"3DLINE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},
                {10,"1.5"},{20,"-2"},{30,"3.25"},
                {11,"4.5"},{21,"5.5"},{31,"-6.5"},
                {39,"0.75"},{210,"0"},{220,"1"},{230,"0"}}
            :entityType==DRW::MESH
            ?Tags{{0,"MESH"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbSubDMesh"},
                {71,"2"},{72,"1"},{91,"2"},{92,"3"},
                {10,"1"},{20,"2"},{30,"3"},
                {10,"4"},{20,"2"},{30,"6"},
                {10,"4"},{20,"5"},{30,"9"},
                {93,"4"},{90,"3"},{90,"0"},{90,"1"},{90,"2"},
                {94,"0"},{95,"0"},{90,"0"}}
            :entityType==DRW::POINT
            ?Tags{{0,"POINT"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbPoint"},
                {10,"50"},{20,"60"},{30,"7"}}
            :entityType==DRW::CIRCLE
            ?Tags{{0,"CIRCLE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbCircle"},
                {10,"50"},{20,"60"},{30,"7"},{40,"5"}}
            :entityType==DRW::ARC
            ?Tags{{0,"ARC"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbCircle"},
                {100,"AcDbArc"},{10,"50"},{20,"60"},{30,"7"},
                {40,"5"},{50,"15"},{51,"75"}}
            :entityType==DRW::ELLIPSE
            ?Tags{{0,"ELLIPSE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbEllipse"},
                {10,"50"},{20,"60"},{30,"7"},
                {11,"8"},{21,"0"},{31,"0"},
                {40,"0.5"},{41,"0"},{42,"6.283185307179586"}}
            :entityType==DRW::SPLINE
            ?Tags{{0,"SPLINE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbSpline"},
                {70,"0"},{71,"3"},{72,"8"},{73,"4"},{74,"0"},
                {42,"1e-7"},{43,"1e-7"},{44,"1e-7"},
                {40,"0"},{40,"0"},{40,"0"},{40,"0"},
                {40,"1"},{40,"1"},{40,"1"},{40,"1"},
                {10,"0"},{20,"0"},{30,"0"},
                {10,"1"},{20,"2"},{30,"3"},
                {10,"3"},{20,"2"},{30,"1"},
                {10,"4"},{20,"0"},{30,"0"}}
            :entityType==DRW::HELIX
            ?Tags{{0,"HELIX"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbSpline"},
                {70,"0"},{71,"3"},{72,"8"},{73,"4"},{74,"0"},
                {42,"0.000001"},{43,"0.000001"},{44,"0.000001"},
                {40,"0"},{40,"0"},{40,"0"},{40,"0"},
                {40,"1"},{40,"1"},{40,"1"},{40,"1"},
                {10,"0"},{20,"0"},{30,"0"},
                {10,"1"},{20,"2"},{30,"3"},
                {10,"3"},{20,"2"},{30,"1"},
                {10,"4"},{20,"0"},{30,"0"},
                {100,"AcDbHelix"},{90,"1"},{91,"0"},
                {10,"0"},{20,"0"},{30,"0"},
                {11,"1"},{21,"0"},{31,"0"},
                {12,"0"},{22,"0"},{32,"1"},
                {40,"1"},{41,"2"},{42,"1.5"},{290,"1"},{280,"1"}}
            :entityType==DRW::INSERT
            ?Tags{{0,"INSERT"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},
                {100,multiInsert?"AcDbMInsertBlock":"AcDbBlockReference"},
                {2,"NestedTargetBlock"},{10,"3.5"},{20,"-2.25"},
                {30,"7.75"},{41,"2"},{42,"0.5"},{43,"1.5"},
                {50,"30"},{70,multiInsert?"2":"1"},
                {71,multiInsert?"3":"1"},
                {44,multiInsert?"6":"0"},{45,multiInsert?"8":"0"}}
            :entityType==DRW::RAY
            ?Tags{{0,"RAY"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbRay"},
                {10,"100.5"},{20,"2"},{30,"3.75"},
                {11,"0.6"},{21,"0"},{31,"0.8"}}
            :entityType==DRW::XLINE
            ?Tags{{0,"XLINE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbXline"},
                {10,"100.5"},{20,"2"},{30,"3.75"},
                {11,"0.6"},{21,"0"},{31,"0.8"}}
            :entityType==DRW::DXF_TRACE
            ?Tags{{0,"TRACE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbTrace"},
                {10,"1"},{20,"2"},{30,"3"},
                {11,"4"},{21,"2"},{31,"3"},
                {12,"4"},{22,"5"},{32,"3"},
                {13,"1"},{23,"5"},{33,"3"}}
            :entityType==DRW::SOLID
            ?Tags{{0,"SOLID"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbTrace"},
                {10,"1"},{20,"2"},{30,"3"},
                {11,"4"},{21,"2"},{31,"3"},
                {12,"4"},{22,"5"},{32,"3"},
                {13,"1"},{23,"5"},{33,"3"}}
            :Tags{{0,"LINE"},{5,"A900"},{330,std::string(targetOwner)},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbLine"},
                {10,"100.5"},{20,"2"},{30,"0"},
                {11,"101.5"},{21,"3"},{31,"0"}};
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(endBlock),
                      entity.begin(),entity.end());
        blockInserted=true;
        break;
    }
    if(!blockInserted)
        throw std::runtime_error("block-target container missing");
    if(entityType==DRW::INSERT) {
        std::size_t tableBegin=fields.size(),tableEnd=fields.size();
        bool inTables=false;
        for(std::size_t i=0u;i+1u<fields.size();++i) {
            if(fields[i]==std::make_pair(0,std::string("SECTION"))
                &&fields[i+1u]==std::make_pair(2,std::string("TABLES"))) {
                inTables=true;continue;
            }
            if(!inTables||fields[i]!=std::make_pair(0,std::string("TABLE"))
                ||i+1u>=fields.size()
                ||fields[i+1u]!=std::make_pair(2,std::string("BLOCK_RECORD")))
                continue;
            tableBegin=i;
            for(std::size_t j=i+2u;j<fields.size();++j)
                if(fields[j]==std::make_pair(0,std::string("ENDTAB"))) {
                    tableEnd=j;break;
                }
            break;
        }
        if(tableBegin==fields.size()||tableEnd==fields.size())
            throw std::runtime_error("nested INSERT BLOCK_RECORD table missing");
        bool tableCountUpdated=false;
        for(std::size_t i=tableBegin+2u;i<tableEnd;++i) {
            if(fields[i].first!=70)continue;
            fields[i].second=std::to_string(std::stoul(fields[i].second)+1u);
            tableCountUpdated=true;break;
        }
        if(!tableCountUpdated)
            throw std::runtime_error("nested INSERT BLOCK_RECORD count missing");
        const Tags record{{0,"BLOCK_RECORD"},{5,"204"},{330,"200"},
            {100,"AcDbSymbolTableRecord"},{100,"AcDbBlockTableRecord"},
            {2,"NestedTargetBlock"},{70,"0"}};
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(tableEnd),
                      record.begin(),record.end());
        const Tags nestedBlock{{0,"BLOCK"},{5,"320"},{330,"204"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockBegin"},
            {2,"NestedTargetBlock"},{70,"0"},{10,"0"},{20,"0"},
            {30,"0"},{3,"NestedTargetBlock"},{1,""},
            {0,"ENDBLK"},{5,"321"},{330,"204"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbBlockEnd"}};
        bool blocksEndInserted=false;
        for(std::size_t i=0u;i+1u<fields.size();++i) {
            if(fields[i]==std::make_pair(0,std::string("SECTION"))
                &&fields[i+1u]==std::make_pair(2,std::string("BLOCKS"))) {
                for(std::size_t j=i+2u;j<fields.size();++j) {
                    if(fields[j]!=std::make_pair(0,std::string("ENDSEC")))
                        continue;
                    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(j),
                                  nestedBlock.begin(),nestedBlock.end());
                    blocksEndInserted=true;break;
                }
                break;
            }
        }
        if(!blocksEndInserted)
            throw std::runtime_error("nested INSERT BLOCKS boundary missing");
    }
    return fields;
}

Tags sourceWithBlockCircleEntityHandleXdata(
        bool binary,std::string_view targetBlock="AuthorityBlock",
        std::string_view targetOwner="203") {
    return sourceWithBlockEntityHandleXdata(
        binary,targetBlock,targetOwner,DRW::CIRCLE);
}

Tags sourceWithBlockPointEntityHandleXdata(
        bool binary,std::string_view targetBlock="AuthorityBlock",
        std::string_view targetOwner="203") {
    return sourceWithBlockEntityHandleXdata(
        binary,targetBlock,targetOwner,DRW::POINT);
}

Tags sourceWithBlockLWPolylineEntityHandleXdata(
        bool binary,std::string_view targetBlock="AuthorityBlock",
        std::string_view targetOwner="203") {
    return sourceWithBlockEntityHandleXdata(
        binary,targetBlock,targetOwner,DRW::LWPOLYLINE);
}

Tags sourceWithBlock3dFaceEntityHandleXdata(
        bool binary,std::string_view targetBlock="AuthorityBlock",
        std::string_view targetOwner="203") {
    return sourceWithBlockEntityHandleXdata(
        binary,targetBlock,targetOwner,DRW::E3DFACE);
}

Tags sourceWithBlockArcEntityHandleXdata(
        bool binary,std::string_view targetBlock="AuthorityBlock",
        std::string_view targetOwner="203") {
    return sourceWithBlockEntityHandleXdata(
        binary,targetBlock,targetOwner,DRW::ARC);
}

Tags sourceWithBlockEllipseEntityHandleXdata(
        bool binary,std::string_view targetBlock="AuthorityBlock",
        std::string_view targetOwner="203") {
    return sourceWithBlockEntityHandleXdata(
        binary,targetBlock,targetOwner,DRW::ELLIPSE);
}

Tags sourceWithMixedSectionEntityHandleXdata(bool binary,
                                             bool traceModelTarget=false,
                                             bool faceBlockTarget=false,
                                             bool solidBlockTarget=false,
                                             bool threeDLineModelTarget=false,
                                             bool meshBlockTarget=false,
                                             bool meshModelTarget=false,
                                             bool threeDLineBlockTarget=false) {
    if(static_cast<unsigned>(traceModelTarget)
            +static_cast<unsigned>(threeDLineModelTarget)
            +static_cast<unsigned>(meshModelTarget)>1u
        ||static_cast<unsigned>(faceBlockTarget)
            +static_cast<unsigned>(solidBlockTarget)
            +static_cast<unsigned>(meshBlockTarget)
            +static_cast<unsigned>(threeDLineBlockTarget)>1u)
        throw std::runtime_error("invalid mixed-section target profile");
    auto fields=sourceWithManyEntityHandleXdata(binary,{"A900","A901"});
    bool inEntities=false,entityRemoved=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
            continue;
        }
        if(inEntities&&fields[i]==std::make_pair(0,std::string("ENDSEC")))
            break;
        if(!inEntities||fields[i]!=std::make_pair(0,std::string("LINE"))
            ||i+1u>=fields.size()
            ||fields[i+1u]!=std::make_pair(5,std::string("A901")))
            continue;
        std::size_t end=i+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(end==fields.size())break;
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        entityRemoved=true;
        break;
    }
    if(!entityRemoved)
        throw std::runtime_error("mixed-section model LINE source missing");

    bool inBlocks=false,blockInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inBlocks=fields[i+1u]==std::make_pair(2,std::string("BLOCKS"));
            continue;
        }
        if(!inBlocks||fields[i]!=std::make_pair(0,std::string("BLOCK")))
            continue;
        std::size_t headerEnd=i+1u;
        while(headerEnd<fields.size()&&fields[headerEnd].first!=0)
            ++headerEnd;
        const bool selectedBlock=std::find(
            fields.begin()+static_cast<std::ptrdiff_t>(i+1u),
            fields.begin()+static_cast<std::ptrdiff_t>(headerEnd),
            std::make_pair(2,std::string("AuthorityBlock")))
                !=fields.begin()+static_cast<std::ptrdiff_t>(headerEnd);
        if(!selectedBlock) {i=headerEnd-1u;continue;}
        std::size_t endBlock=headerEnd;
        while(endBlock<fields.size()
            &&fields[endBlock]!=std::make_pair(0,std::string("ENDBLK")))
            ++endBlock;
        if(endBlock==fields.size())break;
        const Tags line=faceBlockTarget
            ?Tags{{0,"3DFACE"},{5,"A901"},{330,"203"},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbFace"},
                {10,"100.5"},{20,"2"},{30,"0"},
                {11,"101.5"},{21,"2"},{31,"0"},
                {12,"101.5"},{22,"3"},{32,"0"},
                {13,"100.5"},{23,"3"},{33,"0"},{70,"15"}}
            :solidBlockTarget
            ?Tags{{0,"SOLID"},{5,"A901"},{330,"203"},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbTrace"},
                {10,"100.5"},{20,"2"},{30,"0"},
                {11,"101.5"},{21,"2"},{31,"0"},
                {12,"101.5"},{22,"3"},{32,"0"},
                {13,"100.5"},{23,"3"},{33,"0"}}
            :threeDLineBlockTarget
            ?Tags{{0,"3DLINE"},{5,"A901"},{330,"203"},
                {100,"AcDbEntity"},{8,"0"},
                {10,"1.5"},{20,"-2"},{30,"3.25"},
                {11,"4.5"},{21,"5.5"},{31,"-6.5"},
                {39,"0.75"},{210,"0"},{220,"1"},{230,"0"}}
            :meshBlockTarget
            ?Tags{{0,"MESH"},{5,"A901"},{330,"203"},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbSubDMesh"},
                {71,"2"},{72,"1"},{91,"2"},{92,"3"},
                {10,"100.5"},{20,"2"},{30,"0"},
                {10,"101.5"},{20,"2"},{30,"0"},
                {10,"101.5"},{20,"3"},{30,"0"},
                {93,"4"},{90,"3"},{90,"0"},{90,"1"},{90,"2"},
                {94,"0"},{95,"0"},{90,"0"}}
            :Tags{{0,"LINE"},{5,"A901"},{330,"203"},
                {100,"AcDbEntity"},{8,"0"},{100,"AcDbLine"},
                {10,"100.5"},{20,"2"},{30,"0"},
                {11,"101.5"},{21,"3"},{31,"0"}};
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(endBlock),
                      line.begin(),line.end());
        blockInserted=true;
        break;
    }
    if(!blockInserted)
        throw std::runtime_error("mixed-section AuthorityBlock missing");
    if(traceModelTarget||threeDLineModelTarget||meshModelTarget) {
        bool traceInserted=false;
        inEntities=false;
        for(std::size_t i=0u;i<fields.size();++i) {
            if(fields[i]==std::make_pair(0,std::string("SECTION"))
                &&i+1u<fields.size()) {
                inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
            const Tags trace=threeDLineModelTarget
                ?Tags{{0,"3DLINE"},{5,"A900"},{330,"201"},
                    {100,"AcDbEntity"},{8,"0"},
                    {10,"1.5"},{20,"-2"},{30,"3.25"},
                    {11,"4.5"},{21,"5.5"},{31,"-6.5"},
                    {39,"0.75"},{210,"0"},{220,"1"},{230,"0"}}
                :meshModelTarget
                ?Tags{{0,"MESH"},{5,"A900"},{330,"201"},
                    {100,"AcDbEntity"},{8,"0"},{100,"AcDbSubDMesh"},
                    {71,"2"},{72,"1"},{91,"2"},{92,"3"},
                    {10,"1"},{20,"2"},{30,"3"},
                    {10,"4"},{20,"2"},{30,"6"},
                    {10,"4"},{20,"5"},{30,"9"},
                    {93,"4"},{90,"3"},{90,"0"},{90,"1"},{90,"2"},
                    {94,"0"},{95,"0"},{90,"0"}}
                :Tags{{0,"TRACE"},{5,"A900"},{330,"201"},
                    {100,"AcDbEntity"},{8,"0"},{100,"AcDbTrace"},
                    {10,"1"},{20,"2"},{30,"3"},
                    {11,"4"},{21,"2"},{31,"3"},
                    {12,"4"},{22,"5"},{32,"3"},
                    {13,"1"},{23,"5"},{33,"3"}};
            fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                         fields.begin()+static_cast<std::ptrdiff_t>(end));
            fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                          trace.begin(),trace.end());
            traceInserted=true;
            break;
        }
        if(!traceInserted)
            throw std::runtime_error("mixed-section model TRACE source missing");
    }
    return fields;
}

Tags sourceWithTextEntityHandleXdata(bool binary) {
    auto fields=withXdataTargetTextStyle(
        sourceWithEntityHandleXdata(binary,true));
    bool inEntities=false,textInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags text{{0,"TEXT"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbText"},
            {10,"1.25"},{20,"2.5"},{30,"3.75"},{40,"2.5"},
            {1,"TARGET-TEXT"},{50,"30"},{41,"1.25"},{51,"5"},
            {7,"XDATA_TARGET_STYLE"},{71,"2"},{72,"2"},
            {11,"4.5"},{21,"5.5"},{31,"6.5"},{73,"3"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      text.begin(),text.end());
        textInserted=true;
        break;
    }
    if(!textInserted)
        throw std::runtime_error("TEXT XDATA target source missing");
    return fields;
}

Tags sourceWithMTextEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,mtextInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags mtext{{0,"MTEXT"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbMText"},
            {10,"12.5"},{20,"-3"},{30,"4.25"},{40,"2.5"},
            {41,"18"},{71,"1"},{72,"1"},{1,"TARGET-MTEXT"},
            {7,"STANDARD"},{50,"30"},{73,"1"},{44,"1"},
            {210,"0"},{220,"0"},{230,"1"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      mtext.begin(),mtext.end());
        mtextInserted=true;
        break;
    }
    if(!mtextInserted)
        throw std::runtime_error("MTEXT XDATA target source missing");
    return fields;
}

Tags sourceWithLeaderEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,leaderInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags leader{{0,"LEADER"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{62,"2"},
            {100,"AcDbLeader"},{3,"STANDARD"},{71,"1"},
            {72,"0"},{73,"3"},{74,"1"},{75,"0"},
            {40,"2"},{41,"4"},{76,"2"},
            {10,"1"},{20,"2"},{30,"3"},
            {10,"4"},{20,"6"},{30,"0"},{77,"7"},
            {210,"0"},{220,"0.6"},{230,"0.8"},
            {211,"0"},{221,"1"},{231,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      leader.begin(),leader.end());
        leaderInserted=true;
        break;
    }
    if(!leaderInserted)
        throw std::runtime_error("LEADER XDATA target source missing");
    return fields;
}

Tags sourceWithToleranceEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,toleranceInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags tolerance{{0,"TOLERANCE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbFcf"},
            {3,"STANDARD"},{10,"12.25"},{20,"-7.5"},{30,"3"},
            {1,"POSITION_TOLERANCE"},{210,"0"},{220,"0"},{230,"1"},
            {11,"1"},{21,"0"},{31,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      tolerance.begin(),tolerance.end());
        toleranceInserted=true;
        break;
    }
    if(!toleranceInserted)
        throw std::runtime_error("TOLERANCE XDATA target source missing");
    return fields;
}

Tags sourceWithHatchEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,hatchInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags hatch{{0,"HATCH"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbHatch"},
            {10,"0"},{20,"0"},{30,"0"},
            {210,"0"},{220,"0"},{230,"1"},{2,"SOLID"},
            {70,"1"},{71,"0"},{91,"1"},{92,"0"},{93,"4"},
            {72,"1"},{10,"1"},{20,"2"},{11,"4"},{21,"2"},
            {72,"1"},{10,"4"},{20,"2"},{11,"4"},{21,"5"},
            {72,"1"},{10,"4"},{20,"5"},{11,"1"},{21,"5"},
            {72,"1"},{10,"1"},{20,"5"},{11,"1"},{21,"2"},
            {97,"0"},{75,"0"},{76,"1"},{78,"0"},{98,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      hatch.begin(),hatch.end());
        hatchInserted=true;
        break;
    }
    if(!hatchInserted)
        throw std::runtime_error("HATCH XDATA target source missing");
    return fields;
}

Tags sourceWithMPolygonEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,polygonInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags polygon{{0,"MPOLYGON"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbMPolygon"},
            {70,"1"},{10,"0"},{20,"0"},{30,"0"},
            {210,"0"},{220,"0"},{230,"1"},{2,"SOLID"},
            {71,"1"},{91,"1"},{92,"0"},{93,"4"},
            {72,"1"},{10,"1"},{20,"2"},{11,"4"},{21,"2"},
            {72,"1"},{10,"4"},{20,"2"},{11,"4"},{21,"5"},
            {72,"1"},{10,"4"},{20,"5"},{11,"1"},{21,"5"},
            {72,"1"},{10,"1"},{20,"5"},{11,"1"},{21,"2"},
            {97,"0"},{75,"0"},{76,"1"},{78,"0"},{98,"0"},
            {11,"0"},{21,"0"},{99,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      polygon.begin(),polygon.end());
        polygonInserted=true;
        break;
    }
    if(!polygonInserted)
        throw std::runtime_error("MPOLYGON XDATA target source missing");
    return fields;
}

Tags sourceWithCircleEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,circleInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags circle{{0,"CIRCLE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbCircle"},
            {10,"50"},{20,"60"},{30,"7"},{40,"5"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      circle.begin(),circle.end());
        circleInserted=true;
        break;
    }
    if(!circleInserted)
        throw std::runtime_error("CIRCLE XDATA target source missing");
    return fields;
}

Tags sourceWith3DLineEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,lineInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags line{{0,"3DLINE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},
            {10,"1.5"},{20,"-2"},{30,"3.25"},
            {11,"4.5"},{21,"5.5"},{31,"-6.5"},
            {39,"0.75"},{210,"0"},{220,"1"},{230,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      line.begin(),line.end());
        lineInserted=true;
        break;
    }
    if(!lineInserted)
        throw std::runtime_error("3DLINE XDATA target source missing");
    return fields;
}

Tags sourceWithMeshEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,meshInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags mesh{{0,"MESH"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbSubDMesh"},
            {71,"2"},{72,"1"},{91,"2"},{92,"3"},
            {10,"1"},{20,"2"},{30,"3"},
            {10,"4"},{20,"2"},{30,"6"},
            {10,"4"},{20,"5"},{30,"9"},
            {93,"4"},{90,"3"},{90,"0"},{90,"1"},{90,"2"},
            {94,"0"},{95,"0"},{90,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      mesh.begin(),mesh.end());
        meshInserted=true;
        break;
    }
    if(!meshInserted)
        throw std::runtime_error("MESH XDATA target source missing");
    return fields;
}

Tags sourceWithSplineEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,splineInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags spline{{0,"SPLINE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbSpline"},
            {70,"0"},{71,"3"},{72,"8"},{73,"4"},{74,"0"},
            {42,"1e-7"},{43,"1e-7"},{44,"1e-7"},
            {40,"0"},{40,"0"},{40,"0"},{40,"0"},
            {40,"1"},{40,"1"},{40,"1"},{40,"1"},
            {10,"0"},{20,"0"},{30,"0"},
            {10,"1"},{20,"2"},{30,"3"},
            {10,"3"},{20,"2"},{30,"1"},
            {10,"4"},{20,"0"},{30,"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      spline.begin(),spline.end());
        splineInserted=true;
        break;
    }
    if(!splineInserted)
        throw std::runtime_error("SPLINE XDATA target source missing");
    return fields;
}

Tags sourceWithHelixEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,helixInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags helix{{0,"HELIX"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbSpline"},
            {70,"0"},{71,"3"},{72,"8"},{73,"4"},{74,"0"},
            {42,"0.000001"},{43,"0.000001"},{44,"0.000001"},
            {40,"0"},{40,"0"},{40,"0"},{40,"0"},
            {40,"1"},{40,"1"},{40,"1"},{40,"1"},
            {10,"0"},{20,"0"},{30,"0"},
            {10,"1"},{20,"2"},{30,"3"},
            {10,"3"},{20,"2"},{30,"1"},
            {10,"4"},{20,"0"},{30,"0"},
            {100,"AcDbHelix"},{90,"1"},{91,"0"},
            {10,"0"},{20,"0"},{30,"0"},
            {11,"1"},{21,"0"},{31,"0"},
            {12,"0"},{22,"0"},{32,"1"},
            {40,"1"},{41,"2"},{42,"1.5"},{290,"1"},{280,"1"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      helix.begin(),helix.end());
        helixInserted=true;
        break;
    }
    if(!helixInserted)
        throw std::runtime_error("HELIX XDATA target source missing");
    return fields;
}

Tags sourceWithInsertEntityHandleXdata(bool binary,bool multiInsert=false) {
    auto fields=sourceWithEntityHandleXdata(binary,true,true);
    const auto unusedReference=std::find(fields.begin(),fields.end(),
        std::make_pair(1005,std::string("A900")));
    if(unusedReference==fields.end())
        throw std::runtime_error("INSERT XDATA target reference missing");
    fields.erase(unusedReference);
    bool unusedLineRemoved=false;
    while(true) {
        bool inEntities=false,removedRecord=false;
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
            fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                         fields.begin()+static_cast<std::ptrdiff_t>(end));
            unusedLineRemoved=true;removedRecord=true;
            break;
        }
        if(!removedRecord)break;
    }
    if(!unusedLineRemoved)
        throw std::runtime_error("unused INSERT fixture line missing");
    bool insertInEntities=false,insertInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            insertInEntities=fields[i+1u]
                ==std::make_pair(2,std::string("ENTITIES"));
            continue;
        }
        if(insertInEntities&&fields[i]==std::make_pair(0,std::string("ENDSEC")))
            break;
        if(!insertInEntities||fields[i]!=std::make_pair(0,std::string("LINE"))
            ||i+1u>=fields.size()
            ||fields[i+1u]!=std::make_pair(5,std::string("A902")))
            continue;
        std::size_t end=i+1u;
        while(end<fields.size()&&fields[end].first!=0)++end;
        if(end==fields.size())break;
        const Tags insert{{0,"INSERT"},{5,"A902"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},
            {100,multiInsert?"AcDbMInsertBlock":"AcDbBlockReference"},
            {2,"AuthorityBlock"},{10,"3.5"},{20,"-2.25"},{30,"7.75"},
            {41,"2"},{42,"0.5"},{43,"1.5"},{50,"30"},
            {70,multiInsert?"2":"1"},{71,multiInsert?"3":"1"},
            {44,multiInsert?"6":"0"},{45,multiInsert?"8":"0"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      insert.begin(),insert.end());
        insertInserted=true;
        break;
    }
    if(!insertInserted)
        throw std::runtime_error("INSERT XDATA target source missing");
    return fields;
}

Tags sourceWithInfiniteLineEntityHandleXdata(bool binary,bool xline) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,entityInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags entity{{0,xline?"XLINE":"RAY"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,xline?"AcDbXline":"AcDbRay"},
            {10,"100.5"},{20,"2"},{30,"3.75"},
            {11,"0.6"},{21,"0"},{31,"0.8"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      entity.begin(),entity.end());
        entityInserted=true;
        break;
    }
    if(!entityInserted)
        throw std::runtime_error("RAY/XLINE XDATA target source missing");
    return fields;
}

Tags sourceWithQuadrilateralEntityHandleXdata(bool binary,
                                             DRW::ETYPE entityType) {
    if(entityType!=DRW::DXF_TRACE&&entityType!=DRW::SOLID)
        throw std::runtime_error("unsupported quadrilateral XDATA target");
    const std::string recordName=entityType==DRW::DXF_TRACE?"TRACE":"SOLID";
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,entityInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags quadrilateral{{0,recordName},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbTrace"},
            {10,"1"},{20,"2"},{30,"3"},
            {11,"4"},{21,"2"},{31,"3"},
            {12,"4"},{22,"5"},{32,"3"},
            {13,"1"},{23,"5"},{33,"3"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      quadrilateral.begin(),quadrilateral.end());
        entityInserted=true;
        break;
    }
    if(!entityInserted)
        throw std::runtime_error(recordName+" XDATA target source missing");
    return fields;
}

Tags sourceWithArcEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,arcInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags arc{{0,"ARC"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbCircle"},
            {100,"AcDbArc"},{10,"50"},{20,"60"},{30,"7"},
            {40,"5"},{50,"15"},{51,"75"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      arc.begin(),arc.end());
        arcInserted=true;
        break;
    }
    if(!arcInserted)
        throw std::runtime_error("ARC XDATA target source missing");
    return fields;
}

Tags sourceWithEllipseEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,ellipseInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags ellipse{{0,"ELLIPSE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbEllipse"},
            {10,"50"},{20,"60"},{30,"7"},
            {11,"8"},{21,"0"},{31,"0"},
            {40,"0.5"},{41,"0"},{42,"6.283185307179586"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      ellipse.begin(),ellipse.end());
        ellipseInserted=true;
        break;
    }
    if(!ellipseInserted)
        throw std::runtime_error("ELLIPSE XDATA target source missing");
    return fields;
}

Tags sourceWithPointEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,pointInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags point{{0,"POINT"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbPoint"},
            {10,"50"},{20,"60"},{30,"7"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      point.begin(),point.end());
        pointInserted=true;
        break;
    }
    if(!pointInserted)
        throw std::runtime_error("POINT XDATA target source missing");
    return fields;
}

Tags sourceWith3dFaceEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,faceInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags face{{0,"3DFACE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbFace"},
            {10,"1"},{20,"2"},{30,"3"},
            {11,"4"},{21,"2"},{31,"6"},
            {12,"4"},{22,"5"},{32,"9"},
            {13,"1"},{23,"5"},{33,"6"},{70,"5"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      face.begin(),face.end());
        faceInserted=true;
        break;
    }
    if(!faceInserted)
        throw std::runtime_error("3DFACE XDATA target source missing");
    return fields;
}

Tags sourceWithLWPolylineEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,polylineInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags polyline{{0,"LWPOLYLINE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbPolyline"},
            {90,"3"},{70,"1"},{43,"0"},{38,"4"},
            {10,"1"},{20,"2"},{40,"0.5"},{41,"0.75"},
            {42,"0.25"},{91,"3"},
            {10,"5"},{20,"2"},{40,"0.25"},{41,"0.5"},
            {42,"-0.375"},{91,"5"},
            {10,"3"},{20,"7"},{40,"0.75"},{41,"0.25"},
            {42,"0.5"},{91,"7"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      polyline.begin(),polyline.end());
        polylineInserted=true;
        break;
    }
    if(!polylineInserted)
        throw std::runtime_error("LWPOLYLINE XDATA target source missing");
    return fields;
}

Tags sourceWithPolylineEntityHandleXdata(bool binary) {
    auto fields=sourceWithEntityHandleXdata(binary,true);
    bool inEntities=false,polylineInserted=false;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(0,std::string("SECTION"))
            &&i+1u<fields.size()) {
            inEntities=fields[i+1u]==std::make_pair(2,std::string("ENTITIES"));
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
        const Tags polyline{{0,"POLYLINE"},{5,"A900"},{330,"201"},
            {100,"AcDbEntity"},{8,"0"},{39,"0.75"},
            {100,"AcDb2dPolyline"},{10,"0"},{20,"0"},{30,"4"},
            {40,"0.25"},{41,"0.5"},{70,"1"},
            {0,"VERTEX"},{5,"A901"},{330,"A900"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbVertex"},
            {100,"AcDb2dVertex"},{10,"1"},{20,"2"},{30,"0"},
            {40,"0.5"},{41,"0.75"},{42,"0.25"},{70,"0"},{91,"3"},
            {0,"VERTEX"},{5,"A902"},{330,"A900"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbVertex"},
            {100,"AcDb2dVertex"},{10,"5"},{20,"2"},{30,"0"},
            {40,"0.25"},{41,"0.5"},{42,"-0.375"},{70,"0"},{91,"5"},
            {0,"VERTEX"},{5,"A903"},{330,"A900"},
            {100,"AcDbEntity"},{8,"0"},{100,"AcDbVertex"},
            {100,"AcDb2dVertex"},{10,"3"},{20,"7"},{30,"0"},
            {40,"0.75"},{41,"0.25"},{42,"0.5"},{70,"0"},{91,"7"},
            {0,"SEQEND"},{5,"A904"},{330,"A900"},
            {100,"AcDbEntity"},{8,"SEQ_FOOTER"},{62,"4"}};
        fields.erase(fields.begin()+static_cast<std::ptrdiff_t>(i),
                     fields.begin()+static_cast<std::ptrdiff_t>(end));
        fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(i),
                      polyline.begin(),polyline.end());
        polylineInserted=true;
        break;
    }
    if(!polylineInserted)
        throw std::runtime_error("POLYLINE XDATA target source missing");
    return fields;
}

DRW_Line* blockTargetLine(dx_data& data,
                          std::string_view targetBlock="AuthorityBlock") {
    std::string expectedName;
    if(!dx_symbol_output::nameKey(targetBlock,expectedName))return nullptr;
    for(auto* block:data.blocks) {
        std::string actualName;
        if(block==nullptr
            ||!dx_symbol_output::nameKey(block->name,actualName)
            ||actualName!=expectedName)continue;
        for(auto* entity:block->ent) {
            auto* line=dynamic_cast<DRW_Line*>(entity);
            if(line!=nullptr&&line->basePoint.x==100.5
                &&line->basePoint.y==2.0&&line->secPoint.x==101.5
                &&line->secPoint.y==3.0)return line;
        }
    }
    if(expectedName!="*model_space"&&expectedName!="*paper_space")
        return nullptr;
    const auto owner=std::find_if(data.blockRecords.begin(),
        data.blockRecords.end(),[&](const DRW_Block_Record& record) {
            std::string actualName;
            return dx_symbol_output::nameKey(record.name,actualName)
                &&actualName==expectedName;
        });
    if(owner==data.blockRecords.end()||data.mBlock==nullptr)return nullptr;
    const auto expectedSpace=expectedName=="*paper_space"
        ?DRW::PaperSpace:DRW::ModelSpace;
    DRW_Line* selected=nullptr;
    const auto inspect=[&](const dx_ifaceBlock* block) {
        if(block==nullptr)return true;
        for(auto* entity:block->ent) {
            auto* line=dynamic_cast<DRW_Line*>(entity);
            if(line==nullptr||line->parentHandle!=owner->handle
                ||line->space!=expectedSpace
                ||line->basePoint.x!=100.5||line->basePoint.y!=2.0
                ||line->secPoint.x!=101.5||line->secPoint.y!=3.0)
                continue;
            if(selected!=nullptr)return false;
            selected=line;
        }
        return true;
    };
    if(!inspect(data.mBlock))return nullptr;
    for(const auto* block:data.blocks)
        if(block!=data.mBlock&&!inspect(block))return nullptr;
    return selected;
}

bool blockEntityHandleProviderProof(const std::filesystem::path& path,
                                    bool binary,bool requireRemap,
                                    std::string_view targetBlock="AuthorityBlock") {
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const mlineStyleAuthorityControls::Row* style=nullptr;
    const mlineStyleAuthorityControls::Row* app=nullptr;
    const mlineStyleAuthorityControls::Row* appTable=nullptr;
    const mlineStyleAuthorityControls::Row* target=nullptr;
    const mlineStyleAuthorityControls::Row* owner=nullptr;
    const auto value=[](const auto& row,int code) {
        const auto field=std::find_if(row.fields.begin(),row.fields.end(),
            [&](const auto& candidate){return candidate.first==code;});
        return field==row.fields.end()?std::string{}:field->second;
    };
    const auto realValue=[&](const auto& row,int code,double expected) {
        try {
            const auto text=value(row,code);
            return !text.empty()&&std::stod(text)==expected;
        } catch(...) {return false;}
    };
    std::string targetBlockKey;
    if(!dx_symbol_output::nameKey(targetBlock,targetBlockKey))return false;
    const auto targetSection=requireRemap
        &&(targetBlockKey=="*model_space"||targetBlockKey=="*paper_space")
        ?std::string_view("ENTITIES"):std::string_view("BLOCKS");
    for(const auto& row:rows) {
        if(row.type=="LTYPE"&&row.section=="TABLES"
            &&value(row,2)=="EditDash") {
            if(style!=nullptr)return false;
            style=&row;
        }
        if(row.type=="APPID"&&row.section=="TABLES"
            &&value(row,2)==appName) {
            if(app!=nullptr)return false;
            app=&row;
        }
        if(row.type=="TABLE"&&row.section=="TABLES"
            &&value(row,2)=="APPID") {
            if(appTable!=nullptr)return false;
            appTable=&row;
        }
        if(row.type=="LINE"&&row.section==targetSection
            &&realValue(row,10,100.5)&&realValue(row,20,2.0)) {
            if(target!=nullptr)return false;
            target=&row;
        }
        if(row.type=="BLOCK_RECORD"&&row.section=="TABLES") {
            std::string recordName;
            if(!dx_symbol_output::nameKey(value(row,2),recordName)
                ||recordName!=targetBlockKey)continue;
            if(owner!=nullptr)return false;
            owner=&row;
        }
    }
    if(style==nullptr||app==nullptr||appTable==nullptr||target==nullptr
        ||owner==nullptr||style->id.empty()||app->id.empty()
        ||appTable->id.empty()
        ||(requireRemap
            ?(app->id=="1F1"||app->owner!=appTable->id)
            :(app->id!="1F1"||app->owner!="1F0"))
        ||target->id.empty()||target->owner!=owner->id
        ||(requireRemap?target->id=="A900":target->id!="A900")) {
        std::cerr<<"BLOCKS proof row admission mismatch style="<<(style!=nullptr)
            <<" app="<<(app!=nullptr)<<" appTable="<<(appTable!=nullptr)
            <<" target="<<(target!=nullptr)<<" owner="<<(owner!=nullptr)
            <<" expectedSection="<<targetSection<<" targetId="
            <<(target?target->id:"<missing>")<<" targetOwner="
            <<(target?target->owner:"<missing>")<<" ownerId="
            <<(owner?owner->id:"<missing>")<<" appId="
            <<(app?app->id:"<missing>")<<" appOwner="
            <<(app?app->owner:"<missing>")<<" appTableId="
            <<(appTable?appTable->id:"<missing>")<<'\n';
        return false;
    }
    std::int64_t appFlags=1;
    if(!dx_raster_output::integer(value(*app,70),appFlags)||appFlags!=0) {
        std::cerr<<"BLOCKS proof APPID flags mismatch "<<appFlags<<'\n';
        return false;
    }
    std::vector<std::pair<int,std::string>> xdata;
    for(const auto& field:style->fields)
        if(field.first>=1000)xdata.push_back(field);
    if(xdata!=std::vector<std::pair<int,std::string>>{
            {1001,appName},{1000,payload},{1005,target->id}}) {
        std::cerr<<"BLOCKS proof XDATA sequence mismatch\n";return false;
    }

    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)) {
        std::cerr<<"BLOCKS proof readback import failed\n";return false;
    }
    const auto typedLine=blockTargetLine(actual,targetBlock);
    const auto matchesBlockName=[&](std::string_view name) {
        std::string key;
        return dx_symbol_output::nameKey(name,key)&&key==targetBlockKey;
    };
    const auto typedOwner=std::find_if(actual.blockRecords.begin(),
        actual.blockRecords.end(),[&](const DRW_Block_Record& record) {
            return matchesBlockName(record.name);
        });
    const auto typedStyle=std::find_if(actual.lineTypes.begin(),
        actual.lineTypes.end(),[](const DRW_LType& record) {
            return record.name=="EditDash";
        });
    if(typedLine==nullptr||typedOwner==actual.blockRecords.end()
        ||typedLine->handle!=std::stoul(target->id,nullptr,16)
        ||typedLine->parentHandle!=typedOwner->handle
        ||typedStyle==actual.lineTypes.end()||typedStyle->extData.size()!=3u) {
        std::cerr<<"BLOCKS proof typed identity mismatch line="
            <<(typedLine!=nullptr)<<" owner="
            <<(typedOwner!=actual.blockRecords.end())<<" style="
            <<(typedStyle!=actual.lineTypes.end())<<" ext="
            <<(typedStyle==actual.lineTypes.end()?0u:typedStyle->extData.size())
            <<'\n';
        return false;
    }
    const auto* appNameValue=typedStyle->extData[0];
    const auto* payloadValue=typedStyle->extData[1];
    const auto* handleValue=typedStyle->extData[2];
    const bool typedXdata=appNameValue!=nullptr&&appNameValue->code()==1001
        &&appNameValue->type()==DRW_Variant::STRING
        &&appNameValue->content.s!=nullptr&&*appNameValue->content.s==appName
        &&payloadValue!=nullptr&&payloadValue->code()==1000
        &&payloadValue->type()==DRW_Variant::STRING
        &&payloadValue->content.s!=nullptr&&*payloadValue->content.s==payload
        &&handleValue!=nullptr&&handleValue->code()==1005
        &&handleValue->type()==DRW_Variant::STRING
        &&handleValue->content.s!=nullptr&&*handleValue->content.s==target->id;
    if(!typedXdata)
        std::cerr<<"BLOCKS proof typed XDATA mismatch value="
            <<(handleValue!=nullptr&&handleValue->content.s
                ?*handleValue->content.s:std::string("<missing>"))
            <<" expected="<<target->id<<'\n';
    return typedXdata;
}

bool mixedSectionEntityHandleProviderProof(
        const std::filesystem::path& path,bool binary,bool requireRemap,
        bool traceModelTarget=false,bool faceBlockTarget=false,
        bool solidBlockTarget=false,bool threeDLineModelTarget=false,
        bool meshBlockTarget=false,bool meshModelTarget=false,
        bool threeDLineBlockTarget=false) {
    if(!providerProof(path,binary))return false;
    const auto rows=mlineStyleAuthorityControls::records(path,binary);
    const auto value=[](const auto& row,int code) {
        const auto field=std::find_if(row.fields.begin(),row.fields.end(),
            [&](const auto& candidate){return candidate.first==code;});
        return field==row.fields.end()?std::string{}:field->second;
    };
    const auto realValue=[&](const auto& row,int code,double expected) {
        double parsed=0.0;
        return dx_raster_output::finiteReal(value(row,code),parsed)
            &&parsed==expected;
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
    const auto normalizeHandle=[](const std::string& handle,
                                  std::uint32_t& parsed) {
        try {
            const auto value=std::stoul(handle,nullptr,16);
            if(value==0u||value>UINT32_MAX)return false;
            parsed=static_cast<std::uint32_t>(value);
            return true;
        } catch(...) {return false;}
    };
    const mlineStyleAuthorityControls::Row* style=nullptr;
    const mlineStyleAuthorityControls::Row* app=nullptr;
    const mlineStyleAuthorityControls::Row* appTable=nullptr;
    std::map<std::string,std::string> blockRecords;
    const mlineStyleAuthorityControls::Row* modelLine=nullptr;
    const mlineStyleAuthorityControls::Row* blockLine=nullptr;
    for(const auto& row:rows) {
        if(row.type=="LTYPE"&&row.section=="TABLES"
            &&value(row,2)=="EditDash") {
            if(style!=nullptr)return false;
            style=&row;
        }
        if(row.type=="APPID"&&row.section=="TABLES"
            &&value(row,2)==appName) {
            if(app!=nullptr)return false;
            app=&row;
        }
        if(row.type=="TABLE"&&row.section=="TABLES"
            &&value(row,2)=="APPID") {
            if(appTable!=nullptr)return false;
            appTable=&row;
        }
        if(row.type=="BLOCK_RECORD"&&row.section=="TABLES") {
            std::string nameKey;
            if(!dx_symbol_output::nameKey(value(row,2),nameKey)
                ||row.id.empty()||!blockRecords.emplace(nameKey,row.id).second)
                return false;
        }
        if(meshModelTarget&&row.type=="MESH"
            &&realValuesMatch(row,10,{1.0,4.0,4.0})
            &&realValuesMatch(row,20,{2.0,2.0,5.0})
            &&realValuesMatch(row,30,{3.0,6.0,9.0})
            &&integerValuesMatch(row,71,{2})
            &&integerValuesMatch(row,72,{1})
            &&integerValuesMatch(row,91,{2})
            &&integerValuesMatch(row,92,{3})
            &&integerValuesMatch(row,93,{4})
            &&integerValuesMatch(row,90,{3,0,1,2,0})
            &&integerValuesMatch(row,94,{0})
            &&integerValuesMatch(row,95,{0})) {
            std::vector<std::string> subclasses;
            for(const auto& field:row.fields)
                if(field.first==100)subclasses.push_back(field.second);
            if(subclasses!=std::vector<std::string>{
                    "AcDbEntity","AcDbSubDMesh"}
                ||modelLine!=nullptr)return false;
            modelLine=&row;
        } else if(threeDLineModelTarget&&row.type=="3DLINE"
            &&realValue(row,10,1.5)&&realValue(row,20,-2.0)
            &&realValue(row,30,3.25)&&realValue(row,11,4.5)
            &&realValue(row,21,5.5)&&realValue(row,31,-6.5)
            &&realValue(row,39,0.75)&&realValue(row,210,0.0)
            &&realValue(row,220,1.0)&&realValue(row,230,0.0)) {
            if(modelLine!=nullptr)return false;
            modelLine=&row;
        } else if(traceModelTarget&&row.type=="TRACE"
            &&realValue(row,10,1.0)&&realValue(row,20,2.0)
            &&realValue(row,30,3.0)&&realValue(row,11,4.0)
            &&realValue(row,21,2.0)&&realValue(row,31,3.0)
            &&realValue(row,12,4.0)&&realValue(row,22,5.0)
            &&realValue(row,32,3.0)&&realValue(row,13,1.0)
            &&realValue(row,23,5.0)&&realValue(row,33,3.0)) {
            std::vector<std::string> subclasses;
            for(const auto& field:row.fields)
                if(field.first==100)subclasses.push_back(field.second);
            if(subclasses!=std::vector<std::string>{"AcDbEntity","AcDbTrace"})
                return false;
            if(modelLine!=nullptr)return false;
            modelLine=&row;
        } else if(!traceModelTarget&&!threeDLineModelTarget
            &&!meshModelTarget
            &&row.type=="LINE"
            &&realValue(row,10,1.25)&&realValue(row,20,0.0)) {
            if(modelLine!=nullptr)return false;
            modelLine=&row;
        }
        const bool matchingBlockLine=!faceBlockTarget&&!solidBlockTarget
            &&!meshBlockTarget&&!threeDLineBlockTarget&&row.type=="LINE"
            &&realValue(row,10,100.5)&&realValue(row,20,2.0);
        const bool matchingBlockFace=faceBlockTarget&&row.type=="3DFACE"
            &&realValue(row,10,100.5)&&realValue(row,20,2.0)
            &&realValue(row,30,0.0)&&realValue(row,11,101.5)
            &&realValue(row,21,2.0)&&realValue(row,31,0.0)
            &&realValue(row,12,101.5)&&realValue(row,22,3.0)
            &&realValue(row,32,0.0)&&realValue(row,13,100.5)
            &&realValue(row,23,3.0)&&realValue(row,33,0.0);
        const bool matchingBlockSolid=solidBlockTarget&&row.type=="SOLID"
            &&realValue(row,10,100.5)&&realValue(row,20,2.0)
            &&realValue(row,30,0.0)&&realValue(row,11,101.5)
            &&realValue(row,21,2.0)&&realValue(row,31,0.0)
            &&realValue(row,12,101.5)&&realValue(row,22,3.0)
            &&realValue(row,32,0.0)&&realValue(row,13,100.5)
            &&realValue(row,23,3.0)&&realValue(row,33,0.0);
        const bool matchingBlockMesh=meshBlockTarget&&row.type=="MESH"
            &&realValuesMatch(row,10,{100.5,101.5,101.5})
            &&realValuesMatch(row,20,{2.0,2.0,3.0})
            &&realValuesMatch(row,30,{0.0,0.0,0.0})
            &&integerValuesMatch(row,71,{2})
            &&integerValuesMatch(row,72,{1})
            &&integerValuesMatch(row,91,{2})
            &&integerValuesMatch(row,92,{3})
            &&integerValuesMatch(row,93,{4})
            &&integerValuesMatch(row,90,{3,0,1,2,0})
            &&integerValuesMatch(row,94,{0})
            &&integerValuesMatch(row,95,{0});
        const bool matchingBlock3DLine=threeDLineBlockTarget
            &&row.type=="3DLINE"&&realValue(row,10,1.5)
            &&realValue(row,20,-2.0)&&realValue(row,30,3.25)
            &&realValue(row,11,4.5)&&realValue(row,21,5.5)
            &&realValue(row,31,-6.5)&&realValue(row,39,0.75)
            &&realValue(row,210,0.0)&&realValue(row,220,1.0)
            &&realValue(row,230,0.0);
        if(matchingBlockLine||matchingBlockFace||matchingBlockSolid
            ||matchingBlockMesh||matchingBlock3DLine) {
            if(matchingBlockFace) {
                std::vector<std::string> subclasses;
                for(const auto& field:row.fields)
                    if(field.first==100)subclasses.push_back(field.second);
                if(subclasses!=std::vector<std::string>{
                        "AcDbEntity","AcDbFace"}
                    ||!realValue(row,70,15.0))return false;
            }
            if(matchingBlockSolid) {
                std::vector<std::string> subclasses;
                for(const auto& field:row.fields)
                    if(field.first==100)subclasses.push_back(field.second);
                if(subclasses!=std::vector<std::string>{
                        "AcDbEntity","AcDbTrace"})return false;
            }
            if(matchingBlockMesh) {
                std::vector<std::string> subclasses;
                for(const auto& field:row.fields)
                    if(field.first==100)subclasses.push_back(field.second);
                if(subclasses!=std::vector<std::string>{
                        "AcDbEntity","AcDbSubDMesh"})return false;
            }
            if(blockLine!=nullptr)return false;
            blockLine=&row;
        }
    }
    const auto modelRecord=blockRecords.find("*model_space");
    const auto namedRecord=blockRecords.find("authorityblock");
    if(style==nullptr||app==nullptr||appTable==nullptr
        ||modelLine==nullptr||blockLine==nullptr
        ||modelRecord==blockRecords.end()||namedRecord==blockRecords.end()
        ||style->id.empty()||app->id.empty()||appTable->id.empty()
        ||modelLine->section!="ENTITIES"||blockLine->section!="BLOCKS"
        ||modelLine->owner!=modelRecord->second
        ||blockLine->owner!=namedRecord->second
        ||(requireRemap
            ?(modelLine->id=="A900"||blockLine->id=="A901")
            :(modelLine->id!="A900"||blockLine->id!="A901"))) {
        std::cerr<<"mixed source rows style="<<(style!=nullptr)
            <<" app="<<(app!=nullptr)<<" appTable="<<(appTable!=nullptr)
            <<" model="<<(modelLine!=nullptr)<<" block="<<(blockLine!=nullptr)
            <<" modelSection="<<(modelLine?modelLine->section:"<missing>")
            <<" blockSection="<<(blockLine?blockLine->section:"<missing>")
            <<" modelOwner="<<(modelLine?modelLine->owner:"<missing>")
            <<" expectedModelOwner="<<(modelRecord==blockRecords.end()
                ?"<missing>":modelRecord->second)
            <<" blockOwner="<<(blockLine?blockLine->owner:"<missing>")
            <<" expectedBlockOwner="<<(namedRecord==blockRecords.end()
                ?"<missing>":namedRecord->second)
            <<" modelId="<<(modelLine?modelLine->id:"<missing>")
            <<" blockId="<<(blockLine?blockLine->id:"<missing>")<<'\n';
        return false;
    }
    std::int64_t appFlags=1;
    if(!dx_raster_output::integer(value(*app,70),appFlags)||appFlags!=0
        ||app->owner!=appTable->id)return false;
    const std::vector<std::pair<int,std::string>> expectedXdata{
        {1001,appName},{1000,payload},{1005,modelLine->id},
        {1005,blockLine->id}};
    std::vector<std::pair<int,std::string>> physicalXdata;
    for(const auto& field:style->fields)
        if(field.first>=1000)physicalXdata.push_back(field);
    if(physicalXdata!=expectedXdata) {
        std::cerr<<"mixed source physical XDATA sequence mismatch\n";
        return false;
    }

    dx_iface reader;dx_data actual;
    if(!reader.fileImport(path.string(),&actual,false)
        ||actual.mBlock==nullptr)return false;
    const auto modelOwner=static_cast<std::uint32_t>(
        std::stoul(modelRecord->second,nullptr,16));
    const auto namedOwner=static_cast<std::uint32_t>(
        std::stoul(namedRecord->second,nullptr,16));
    unsigned lineTypes=0u;
    for(const auto& value:actual.lineTypes) {
        if(value.name!="EditDash")continue;
        if(value.extData.size()!=4u||value.extData[0]==nullptr
            ||value.extData[1]==nullptr||value.extData[2]==nullptr
            ||value.extData[3]==nullptr
            ||value.extData[0]->code()!=1001
            ||value.extData[0]->type()!=DRW_Variant::STRING
            ||value.extData[0]->content.s==nullptr
            ||*value.extData[0]->content.s!=appName
            ||value.extData[1]->code()!=1000
            ||value.extData[1]->type()!=DRW_Variant::STRING
            ||value.extData[1]->content.s==nullptr
            ||*value.extData[1]->content.s!=payload)
            return false;
        const std::array<std::pair<const DRW_Variant*,std::string>,2> refs{{
            {value.extData[2],modelLine->id},
            {value.extData[3],blockLine->id}}};
        for(const auto& ref:refs) {
            std::uint32_t parsed=0u;
            if(ref.first->code()!=1005
                ||ref.first->type()!=DRW_Variant::STRING
                ||ref.first->content.s==nullptr
                ||!normalizeHandle(*ref.first->content.s,parsed)
                ||parsed!=static_cast<std::uint32_t>(
                    std::stoul(ref.second,nullptr,16)))return false;
        }
        ++lineTypes;
    }
    if(lineTypes!=1u)return false;
    const auto model=std::find_if(actual.mBlock->ent.begin(),
        actual.mBlock->ent.end(),[&](const DRW_Entity* entity) {
            return entity!=nullptr
                &&entity->eType==(meshModelTarget?DRW::MESH
                    :threeDLineModelTarget?DRW::THREEDLINE
                    :traceModelTarget?DRW::DXF_TRACE:DRW::LINE)
                &&entity->handle==std::stoul(modelLine->id,nullptr,16);
        });
    if(model==actual.mBlock->ent.end()
        ||(*model)->parentHandle!=modelOwner)return false;
    if(meshModelTarget) {
        const auto* typedModel=dynamic_cast<const DRW_Mesh*>(*model);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_Mesh)
            ||typedModel->parentHandle!=modelOwner||typedModel->version!=2u
            ||!typedModel->blendCrease||typedModel->subdivisionLevel!=2
            ||typedModel->vertices.size()!=3u
            ||typedModel->faces!=std::vector<std::vector<std::int32_t>>{{0,1,2}}
            ||!typedModel->edges.empty()||!typedModel->creases.empty()
            ||!typedModel->propertyOverrides.empty())return false;
        const std::array<DRW_Coord,3> expected{{
            DRW_Coord(1.0,2.0,3.0),DRW_Coord(4.0,2.0,6.0),
            DRW_Coord(4.0,5.0,9.0)}};
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& vertex=typedModel->vertices[i];
            if(vertex.x!=expected[i].x||vertex.y!=expected[i].y
                ||vertex.z!=expected[i].z)return false;
        }
    } else if(threeDLineModelTarget) {
        const auto* typedModel=dynamic_cast<const DRW_3DLine*>(*model);
        if(typedModel==nullptr||typeid(*typedModel)!=typeid(DRW_3DLine)
            ||typedModel->parentHandle!=modelOwner
            ||typedModel->basePoint.x!=1.5||typedModel->basePoint.y!=-2.0
            ||typedModel->basePoint.z!=3.25||typedModel->secPoint.x!=4.5
            ||typedModel->secPoint.y!=5.5||typedModel->secPoint.z!=-6.5
            ||typedModel->thickness!=0.75||typedModel->extPoint.x!=0.0
            ||typedModel->extPoint.y!=1.0||typedModel->extPoint.z!=0.0)
            return false;
    } else if(traceModelTarget) {
        const auto* trace=dynamic_cast<const DRW_Trace*>(*model);
        if(trace==nullptr||typeid(*trace)!=typeid(DRW_Trace)
            ||trace->basePoint.x!=1.0||trace->basePoint.y!=2.0
            ||trace->basePoint.z!=3.0||trace->secPoint.x!=4.0
            ||trace->secPoint.y!=2.0||trace->secPoint.z!=3.0
            ||trace->thirdPoint.x!=4.0||trace->thirdPoint.y!=5.0
            ||trace->thirdPoint.z!=3.0||trace->fourPoint.x!=1.0
            ||trace->fourPoint.y!=5.0||trace->fourPoint.z!=3.0)return false;
    } else {
        const auto* typedModel=dynamic_cast<const DRW_Line*>(*model);
        if(typedModel==nullptr||typedModel->parentHandle!=modelOwner
            ||typedModel->basePoint.x!=1.25||typedModel->basePoint.y!=0.0
            ||typedModel->secPoint.x!=1.25||typedModel->secPoint.y!=1.0
            ||typedModel->secPoint.z!=1.0)return false;
    }
    const auto named=std::find_if(actual.blocks.begin(),actual.blocks.end(),
        [](const dx_ifaceBlock* block) {
            std::string key;
            return block!=nullptr
                &&dx_symbol_output::nameKey(block->name,key)
                &&key=="authorityblock";
        });
    if(named==actual.blocks.end())return false;
    const auto target=std::find_if((*named)->ent.begin(),(*named)->ent.end(),
        [&](const DRW_Entity* entity) {
            return entity!=nullptr
                &&entity->eType==(faceBlockTarget?DRW::E3DFACE
                    :solidBlockTarget?DRW::SOLID
                    :meshBlockTarget?DRW::MESH
                    :threeDLineBlockTarget?DRW::THREEDLINE:DRW::LINE)
                &&entity->handle==std::stoul(blockLine->id,nullptr,16);
        });
    if(target==(*named)->ent.end()
        ||(*target)->parentHandle!=namedOwner)return false;
    if(meshBlockTarget) {
        const auto* typedBlock=dynamic_cast<const DRW_Mesh*>(*target);
        if(typedBlock==nullptr||typeid(*typedBlock)!=typeid(DRW_Mesh)
            ||typedBlock->parentHandle!=namedOwner||typedBlock->version!=2u
            ||!typedBlock->blendCrease||typedBlock->subdivisionLevel!=2
            ||typedBlock->vertices.size()!=3u
            ||typedBlock->faces!=std::vector<std::vector<std::int32_t>>{{0,1,2}}
            ||!typedBlock->edges.empty()||!typedBlock->creases.empty()
            ||!typedBlock->propertyOverrides.empty())return false;
        const std::array<DRW_Coord,3> expected{{
            DRW_Coord(100.5,2.0,0.0),DRW_Coord(101.5,2.0,0.0),
            DRW_Coord(101.5,3.0,0.0)}};
        for(std::size_t i=0u;i<expected.size();++i) {
            const auto& vertex=typedBlock->vertices[i];
            if(vertex.x!=expected[i].x||vertex.y!=expected[i].y
                ||vertex.z!=expected[i].z)return false;
        }
    } else if(threeDLineBlockTarget) {
        const auto* typedBlock=dynamic_cast<const DRW_3DLine*>(*target);
        if(typedBlock==nullptr||typeid(*typedBlock)!=typeid(DRW_3DLine)
            ||typedBlock->parentHandle!=namedOwner
            ||typedBlock->basePoint.x!=1.5||typedBlock->basePoint.y!=-2.0
            ||typedBlock->basePoint.z!=3.25||typedBlock->secPoint.x!=4.5
            ||typedBlock->secPoint.y!=5.5||typedBlock->secPoint.z!=-6.5
            ||typedBlock->thickness!=0.75||typedBlock->extPoint.x!=0.0
            ||typedBlock->extPoint.y!=1.0||typedBlock->extPoint.z!=0.0)
            return false;
    } else if(faceBlockTarget) {
        const auto* face=dynamic_cast<const DRW_3Dface*>(*target);
        if(face==nullptr||typeid(*face)!=typeid(DRW_3Dface)
            ||face->basePoint.x!=100.5||face->basePoint.y!=2.0
            ||face->basePoint.z!=0.0||face->secPoint.x!=101.5
            ||face->secPoint.y!=2.0||face->secPoint.z!=0.0
            ||face->thirdPoint.x!=101.5||face->thirdPoint.y!=3.0
            ||face->thirdPoint.z!=0.0||face->fourPoint.x!=100.5
            ||face->fourPoint.y!=3.0||face->fourPoint.z!=0.0
            ||face->invisibleflag!=15)return false;
    } else if(solidBlockTarget) {
        const auto* solid=dynamic_cast<const DRW_Solid*>(*target);
        if(solid==nullptr||typeid(*solid)!=typeid(DRW_Solid)
            ||solid->basePoint.x!=100.5||solid->basePoint.y!=2.0
            ||solid->basePoint.z!=0.0||solid->secPoint.x!=101.5
            ||solid->secPoint.y!=2.0||solid->secPoint.z!=0.0
            ||solid->thirdPoint.x!=101.5||solid->thirdPoint.y!=3.0
            ||solid->thirdPoint.z!=0.0||solid->fourPoint.x!=100.5
            ||solid->fourPoint.y!=3.0||solid->fourPoint.z!=0.0)
            return false;
    } else {
        const auto* typedBlock=dynamic_cast<const DRW_Line*>(*target);
        if(typedBlock==nullptr||typedBlock->parentHandle!=namedOwner
            ||typedBlock->basePoint.x!=100.5||typedBlock->basePoint.y!=2.0
            ||typedBlock->secPoint.x!=101.5||typedBlock->secPoint.y!=3.0)
            return false;
    }
    return true;
}

Tags sourceWithTwoPairs(bool binary) {
    auto fields=source(binary);
    std::size_t appTable=fields.size(),appEnd=fields.size();std::string tableHandle;
    for(std::size_t i=0u;i+1u<fields.size();++i) {
        if(fields[i]!=std::make_pair(0,std::string("TABLE"))
            ||fields[i+1u]!=std::make_pair(2,std::string("APPID"))) continue;
        appTable=i;
        bool header=true;
        for(std::size_t j=i+2u;j<fields.size();++j) {
            if(fields[j].first==0) {
                if(fields[j]==std::make_pair(0,std::string("ENDTAB"))) {
                    appEnd=j;break;
                }
                header=false;continue;
            }
            if(header&&fields[j].first==5)tableHandle=fields[j].second;
            if(header&&fields[j].first==70)
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
        }
        break;
    }
    if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty())
        throw std::runtime_error("multiple-pair LTYPE APPID table missing");
    const Tags secondRecord{{0,"APPID"},{5,"1F2"},{330,tableHandle},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
        {2,secondAppName},{70,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
        secondRecord.begin(),secondRecord.end());

    bool provider=false,selected=false;std::size_t ltypeEnd=fields.size();
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i].first==0) {
            if(selected) {ltypeEnd=i;break;}
            provider=fields[i].second=="LTYPE";selected=false;
        }
        if(provider&&fields[i]==std::make_pair(2,std::string("EditDash")))selected=true;
    }
    if(!selected||ltypeEnd==fields.size())
        throw std::runtime_error("multiple-pair LTYPE provider missing");
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(ltypeEnd),
        {{1001,secondAppName},{1000,secondPayload}});
    return fields;
}

Tags sourceWithThreePairs(bool binary) {
    auto fields=sourceWithTwoPairs(binary);
    std::size_t appTable=fields.size(),appEnd=fields.size();std::string tableHandle;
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
            if(header&&fields[j].first==70)
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
        }
        break;
    }
    if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty())
        throw std::runtime_error("third-pair LTYPE APPID table missing");
    const Tags thirdRecord{{0,"APPID"},{5,"1F3"},{330,tableHandle},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
        {2,thirdAppName},{70,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
        thirdRecord.begin(),thirdRecord.end());
    const Tags secondPair{{1001,secondAppName},{1000,secondPayload}};
    const auto pair=std::search(fields.begin(),fields.end(),secondPair.begin(),
                                secondPair.end());
    if(pair==fields.end())
        throw std::runtime_error("second LTYPE XDATA pair missing");
    const auto after=pair+static_cast<std::ptrdiff_t>(secondPair.size());
    fields.insert(after,{{1001,thirdAppName},{1000,thirdPayload}});
    return fields;
}

Tags sourceWithFourPairs(bool binary) {
    auto fields=sourceWithThreePairs(binary);
    std::size_t appTable=fields.size(),appEnd=fields.size();std::string tableHandle;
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
            if(header&&fields[j].first==70)
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
        }
        break;
    }
    if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty())
        throw std::runtime_error("fourth-pair LTYPE APPID table missing");
    const Tags fourthRecord{{0,"APPID"},{5,"1F4"},{330,tableHandle},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
        {2,fourthAppName},{70,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
        fourthRecord.begin(),fourthRecord.end());
    const Tags thirdPair{{1001,thirdAppName},{1000,thirdPayload}};
    const auto pair=std::search(fields.begin(),fields.end(),thirdPair.begin(),
                                thirdPair.end());
    if(pair==fields.end())
        throw std::runtime_error("third LTYPE XDATA pair missing");
    const auto after=pair+static_cast<std::ptrdiff_t>(thirdPair.size());
    fields.insert(after,{{1001,fourthAppName},{1000,fourthPayload}});
    return fields;
}

Tags sourceWithFivePairs(bool binary) {
    auto fields=sourceWithFourPairs(binary);
    std::size_t appTable=fields.size(),appEnd=fields.size();std::string tableHandle;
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
            if(header&&fields[j].first==70)
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
        }
        break;
    }
    if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty())
        throw std::runtime_error("fifth-pair LTYPE APPID table missing");
    const Tags fifthRecord{{0,"APPID"},{5,"1F5"},{330,tableHandle},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
        {2,fifthAppName},{70,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
        fifthRecord.begin(),fifthRecord.end());
    const Tags fourthPair{{1001,fourthAppName},{1000,fourthPayload}};
    const auto pair=std::search(fields.begin(),fields.end(),fourthPair.begin(),
                                fourthPair.end());
    if(pair==fields.end())
        throw std::runtime_error("fourth LTYPE XDATA pair missing");
    const auto after=pair+static_cast<std::ptrdiff_t>(fourthPair.size());
    fields.insert(after,{{1001,fifthAppName},{1000,fifthPayload}});
    return fields;
}

Tags sourceWithSixPairs(bool binary) {
    auto fields=sourceWithFivePairs(binary);
    std::size_t appTable=fields.size(),appEnd=fields.size();std::string tableHandle;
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
            if(header&&fields[j].first==70)
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
        }
        break;
    }
    if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty())
        throw std::runtime_error("sixth-pair LTYPE APPID table missing");
    const Tags sixthRecord{{0,"APPID"},{5,"1F6"},{330,tableHandle},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
        {2,sixthAppName},{70,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
        sixthRecord.begin(),sixthRecord.end());
    const Tags fifthPair{{1001,fifthAppName},{1000,fifthPayload}};
    const auto pair=std::search(fields.begin(),fields.end(),fifthPair.begin(),
                                fifthPair.end());
    if(pair==fields.end())
        throw std::runtime_error("fifth LTYPE XDATA pair missing");
    const auto after=pair+static_cast<std::ptrdiff_t>(fifthPair.size());
    fields.insert(after,{{1001,sixthAppName},{1000,sixthPayload}});
    return fields;
}

Tags sourceWithSevenPairs(bool binary) {
    auto fields=sourceWithSixPairs(binary);
    std::size_t appTable=fields.size(),appEnd=fields.size();std::string tableHandle;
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
            if(header&&fields[j].first==70)
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
        }
        break;
    }
    if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty())
        throw std::runtime_error("seventh-pair LTYPE APPID table missing");
    const Tags seventhRecord{{0,"APPID"},{5,"1F7"},{330,tableHandle},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
        {2,seventhAppName},{70,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
        seventhRecord.begin(),seventhRecord.end());
    const Tags sixthPair{{1001,sixthAppName},{1000,sixthPayload}};
    const auto pair=std::search(fields.begin(),fields.end(),sixthPair.begin(),
                                sixthPair.end());
    if(pair==fields.end())
        throw std::runtime_error("sixth LTYPE XDATA pair missing");
    const auto after=pair+static_cast<std::ptrdiff_t>(sixthPair.size());
    fields.insert(after,{{1001,seventhAppName},{1000,seventhPayload}});
    return fields;
}

Tags sourceWithEightPairs(bool binary) {
    auto fields=sourceWithSevenPairs(binary);
    std::size_t appTable=fields.size(),appEnd=fields.size();std::string tableHandle;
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
            if(header&&fields[j].first==70)
                fields[j].second=std::to_string(std::stoi(fields[j].second)+1);
        }
        break;
    }
    if(appTable==fields.size()||appEnd==fields.size()||tableHandle.empty())
        throw std::runtime_error("eighth-pair LTYPE APPID table missing");
    const Tags eighthRecord{{0,"APPID"},{5,"1F8"},{330,tableHandle},
        {100,"AcDbSymbolTableRecord"},{100,"AcDbRegAppTableRecord"},
        {2,eighthAppName},{70,"0"}};
    fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(appEnd),
        eighthRecord.begin(),eighthRecord.end());
    const Tags seventhPair{{1001,seventhAppName},{1000,seventhPayload}};
    const auto pair=std::search(fields.begin(),fields.end(),seventhPair.begin(),
                                seventhPair.end());
    if(pair==fields.end())
        throw std::runtime_error("seventh LTYPE XDATA pair missing");
    const auto after=pair+static_cast<std::ptrdiff_t>(seventhPair.size());
    fields.insert(after,{{1001,eighthAppName},{1000,eighthPayload}});
    return fields;
}

std::pair<std::string,std::string> indexedAppIdPair(std::size_t index) {
    switch(index) {
    case 1u:return {appName,payload};
    case 2u:return {secondAppName,secondPayload};
    case 3u:return {thirdAppName,thirdPayload};
    case 4u:return {fourthAppName,fourthPayload};
    case 5u:return {fifthAppName,fifthPayload};
    case 6u:return {sixthAppName,sixthPayload};
    case 7u:return {seventhAppName,seventhPayload};
    case 8u:return {eighthAppName,eighthPayload};
    default:
        return {"MLINE_LTYPE_XDATA_"+std::to_string(index),
            "provider-"+std::to_string(index)+"-owned-xdata"};
    }
}

std::uint32_t indexedAppIdHandle(std::size_t index) {
    if(index==0u)throw std::runtime_error("APPID provider index must be nonzero");
    return index<=8u
        ? static_cast<std::uint32_t>(0x1F0u+index)
        : static_cast<std::uint32_t>(0xD101u+index-8u);
}

std::vector<std::pair<std::string,std::string>> indexedAppIdPairs(
        std::size_t count) {
    std::vector<std::pair<std::string,std::string>> result;
    result.reserve(count);
    for(std::size_t index=1u;index<=count;++index)
        result.push_back(indexedAppIdPair(index));
    return result;
}
}
}

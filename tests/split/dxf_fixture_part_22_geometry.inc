namespace {
namespace mlineLtypeAppIdXdataControls {
bool runMlineGeometrySectionControls(const std::filesystem::path& input,
                  const std::filesystem::path& output,
                  std::size_t& profiles, std::size_t& readbacks,
                  std::size_t& refusals, std::size_t& retries) {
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
    return true;
}
}
}

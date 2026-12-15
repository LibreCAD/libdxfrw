/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"

namespace {
using namespace drw_detail;

class DxfBlockEventSink final : public DRW_Interface {
public:
    explicit DxfBlockEventSink(DRW_Interface& target,dxfBlockDelivery::Capture* delivery=nullptr,
                              DRW_DxfBlockDeliveryHandler* handler=nullptr,DxfBlockPublication* publication=nullptr,
                              dxfBlockChildren::Capture* children=nullptr,DxfTablePublication* tablePublication=nullptr,DxfViewportPublication* viewportPublication=nullptr)
        :m_target(target),m_delivery(delivery),m_handler(handler),
         m_publication(publication),m_children(children),m_tablePublication(tablePublication),m_viewportPublication(viewportPublication),
         m_blockHandle(delivery?delivery->source().blockHandle:0u),m_scopeId(delivery?delivery->source().scopeId:0u){}

    void beginDispatch(dxfReader& input) noexcept {
        if(!m_delivery)return;
        DxfReadRecordView view;if(!input.currentRecordView(view))view.code=-1;
        m_delivery->begin(view);
    }
    void endDispatch(dxfReader& input) noexcept {
        if(!m_delivery)return;
        DxfReadRecordView view;if(!input.currentRecordView(view))view.code=-1;
        m_delivery->end(view);
    }

    DRW_DxfAttdefSourceHandler* attdefSourceHandler() const noexcept {
        return dynamic_cast<DRW_DxfAttdefSourceHandler*>(&m_target);
    }
    DRW_DxfTableSourceHandler* tableSourceHandler() const noexcept {
        return dynamic_cast<DRW_DxfTableSourceHandler*>(&m_target);
    }
    DRW_DxfRasterSourceHandler* rasterSourceHandler() const noexcept {
        return dynamic_cast<DRW_DxfRasterSourceHandler*>(&m_target);
    }

    bool stageImageSource(DRW_Image&& value, DRW_RawDxfObject&& source,
                          DRW_DxfRasterSourceHandler& handler) {
        if (m_failed) return false;
        struct Pair {
            DRW_Image value;
            const DRW_Image original;
            const DRW_RawDxfObject source;
            Pair(DRW_Image&& v, DRW_RawDxfObject&& s)
                : value(std::move(v)), original(value), source(std::move(s)) {}
        };
        try {
            auto pair=std::make_shared<Pair>(std::move(value),std::move(source));
            const auto typedPlan=plan(DRW_DxfBlockCallback::addImage,&pair->value);
            const auto sourcePlan=plan(DRW_DxfBlockCallback::ImageSource,&pair->original);
            if (typedPlan.index==dxfBlockDelivery::Capture::NoEvent||sourcePlan.index==dxfBlockDelivery::Capture::NoEvent) {
                m_events.emplace_back([pair=std::move(pair),&handler](DRW_Interface& target) {
                    target.addImage(&pair->value); handler.addDxfImageSource(pair->original,pair->source);
                });
            } else {
                m_events.emplace_back([this,pair=std::move(pair),&handler,typedPlan,sourcePlan](DRW_Interface& target) {
                    invoke(typedPlan,&pair->value,nullptr,[&](){target.addImage(&pair->value);});
                    invoke(sourcePlan,&pair->original,&pair->source,[&](){handler.addDxfImageSource(pair->original,pair->source);});
                });
            }
        } catch (...) {m_failed=true;}
        return !m_failed;
    }

    bool stageTableSource(DRW_Table&& value,DRW_RawDxfObject&& source,DRW_DxfTableSourceHandler& handler) {
        static_assert(std::is_nothrow_move_constructible<DRW_Table>::value,"TABLE staging must transfer payload and parser state");
        static_assert(std::is_nothrow_move_constructible<DRW_RawDxfObject>::value,"TABLE raw staging must transfer payload owners");
        if(m_failed)return false;
        struct Pair {
            DRW_Table value;
            const DRW_RawDxfObject source;
            Pair(DRW_Table&& v,DRW_RawDxfObject&& s):value(std::move(v)),source(std::move(s)){}
        };
        try {
            auto pair=std::make_shared<Pair>(std::move(value),std::move(source));
            const auto sourcePlan=plan(DRW_DxfBlockCallback::TableSource,&pair->value);
            const auto typedPlan=plan(DRW_DxfBlockCallback::addTable,&pair->value);
            if(sourcePlan.index==dxfBlockDelivery::Capture::NoEvent||typedPlan.index==dxfBlockDelivery::Capture::NoEvent) {
                m_events.emplace_back([this,pair=std::move(pair),&handler](DRW_Interface& target) {
                    DxfTablePublicationScope publication(m_tablePublication,{1u,&pair->value,&pair->source,true});
                    handler.addDxfTableSource(pair->value,pair->source);
                    if (m_tablePublication)
                        m_tablePublication->phase = 2u;
                    target.addTable(pair->value);
                });
            } else {
                m_events.emplace_back([this,pair=std::move(pair),&handler,sourcePlan,typedPlan](DRW_Interface& target) {
                    DxfTablePublicationScope publication(m_tablePublication,{1u,&pair->value,&pair->source,true});
                    invoke(sourcePlan,&pair->value,&pair->source,[&](){handler.addDxfTableSource(pair->value,pair->source);});
                    if(m_tablePublication)m_tablePublication->phase=2u;
                    invoke(typedPlan,&pair->value,nullptr,[&](){target.addTable(pair->value);});
                });
            }
        }catch(...){m_failed=true;}
        return !m_failed;
    }

    bool stageAttdefSource(DRW_Attdef&& value,DRW_RawDxfObject&& source,
                          DRW_DxfAttdefSourceContext context,
                          DRW_DxfAttdefSourceHandler& handler) {
        static_assert(std::is_nothrow_move_constructible<DRW_Attdef>::value,
                      "ATTDEF staging must transfer, not copy, payload owners");
        static_assert(std::is_nothrow_move_constructible<DRW_RawDxfObject>::value,
                      "ATTDEF raw staging must transfer payload owners");
        if(m_failed)return false;
        struct Pair {
            DRW_Attdef value;
            const DRW_RawDxfObject source;
            Pair(DRW_Attdef&& v,DRW_RawDxfObject&& s)
                :value(std::move(v)),source(std::move(s)){}
        };
        try {
            // Transfer both payload owners to one event. Do not clone raw
            // strings or retain a second independently queued typed value.
            auto pair=std::make_shared<Pair>(std::move(value),std::move(source));
            const auto sourcePlan=plan(DRW_DxfBlockCallback::AttdefSource,&pair->value);
            const auto typedPlan=plan(DRW_DxfBlockCallback::addAttDef,&pair->value);
            if(sourcePlan.index==dxfBlockDelivery::Capture::NoEvent||typedPlan.index==dxfBlockDelivery::Capture::NoEvent) {
                m_events.emplace_back([pair=std::move(pair),context,&handler](DRW_Interface& target) {
                    handler.addDxfAttdefSource(pair->value,pair->source,context);target.addAttDef(pair->value);
                });
            } else {
                m_events.emplace_back([this,pair=std::move(pair),context,&handler,sourcePlan,typedPlan](DRW_Interface& target) {
                    invoke(sourcePlan,&pair->value,&pair->source,[&](){handler.addDxfAttdefSource(pair->value,pair->source,context);});
                    invoke(typedPlan,&pair->value,nullptr,[&](){target.addAttDef(pair->value);});
                });
            }
        } catch (...) {m_failed=true;}
        return !m_failed;
    }

    bool failed() const noexcept { return m_failed; }

    bool flush() {
        if (m_failed)
            return false;
        for (auto& event : m_events)
            event(m_target);
        if(m_delivery&&m_handler&&m_delivery->completeManifest()) {
            auto view=publication(10u);DxfBlockPublicationScope scope(m_publication,view);
            m_handler->finishDxfBlockDelivery(m_scopeId,m_blockHandle);
        }
        return !m_failed;
    }

    void addHeader(const DRW_Header*) override {}
    void addLType(const DRW_LType&) override {}
    void addLayer(const DRW_Layer&) override {}
    void addDimStyle(const DRW_Dimstyle&) override {}
    void addVport(const DRW_Vport&) override {}
    void addTextStyle(const DRW_Textstyle&) override {}
    void addAppId(const DRW_AppId&) override {}
    void addBlock(const DRW_Block&) override {}
    void setBlock(int) override {}
    void endBlock() override {}

#define DRW_BLOCK_EVENT_VALUE(method, type) \
    void method(const type& data) override { \
        recordValue(data, DRW_DxfBlockCallback::method, [](DRW_Interface& target, const type& value) { \
            target.method(value); \
        }); \
    }

#define DRW_BLOCK_EVENT_POINTER(method, type) \
    void method(const type* data) override { \
        recordPointer(data, DRW_DxfBlockCallback::method, [](DRW_Interface& target, const type* value) { \
            target.method(value); \
        }); \
    }

    DRW_BLOCK_EVENT_VALUE(addPoint, DRW_Point)
    DRW_BLOCK_EVENT_VALUE(addLine, DRW_Line)
    DRW_BLOCK_EVENT_VALUE(add3DLine, DRW_3DLine)
    DRW_BLOCK_EVENT_VALUE(addRay, DRW_Ray)
    DRW_BLOCK_EVENT_VALUE(addXline, DRW_Xline)
    DRW_BLOCK_EVENT_VALUE(addArc, DRW_Arc)
    DRW_BLOCK_EVENT_VALUE(addCircle, DRW_Circle)
    DRW_BLOCK_EVENT_VALUE(addEllipse, DRW_Ellipse)
    DRW_BLOCK_EVENT_VALUE(addLWPolyline, DRW_LWPolyline)
    DRW_BLOCK_EVENT_POINTER(addMLine, DRW_MLine)
    DRW_BLOCK_EVENT_POINTER(addUnderlay, DRW_Underlay)
    DRW_BLOCK_EVENT_VALUE(addShape, DRW_Shape)
    DRW_BLOCK_EVENT_VALUE(addOle2Frame, DRW_Ole2Frame)
    DRW_BLOCK_EVENT_VALUE(addOleFrame, DRW_OleFrame)
    DRW_BLOCK_EVENT_VALUE(addProxyEntity, DRW_ProxyEntity)
    DRW_BLOCK_EVENT_VALUE(addPolyline, DRW_Polyline)
    DRW_BLOCK_EVENT_POINTER(addSpline, DRW_Spline)
    DRW_BLOCK_EVENT_POINTER(addHelix, DRW_Helix)
    DRW_BLOCK_EVENT_VALUE(addMesh, DRW_Mesh)
    void addKnot(const DRW_Entity&) override {}
    DRW_BLOCK_EVENT_VALUE(addInsert, DRW_Insert)
    DRW_BLOCK_EVENT_VALUE(addTable, DRW_Table)
    DRW_BLOCK_EVENT_VALUE(addTrace, DRW_Trace)
    DRW_BLOCK_EVENT_VALUE(add3dFace, DRW_3Dface)
    DRW_BLOCK_EVENT_VALUE(addSolid, DRW_Solid)
    DRW_BLOCK_EVENT_VALUE(addMText, DRW_MText)
    void addText(const DRW_Text& data) override {
        // These public 2D-compatible callbacks also carry richer concrete
        // models. Their eType intentionally aliases TEXT, so inspect RTTI
        // before copying instead of preserving an enum on a sliced base.
        if(const auto* rtext=dynamic_cast<const DRW_RText*>(&data))recordText(*rtext);
        else if(const auto* arc=dynamic_cast<const DRW_ArcAlignedText*>(&data))recordText(*arc);
        else recordText(data);
    }
    DRW_BLOCK_EVENT_VALUE(addAttDef, DRW_Attdef)
    DRW_BLOCK_EVENT_VALUE(addTolerance, DRW_Tolerance)
    DRW_BLOCK_EVENT_VALUE(addCamera, DRW_Camera)
    DRW_BLOCK_EVENT_VALUE(addLight, DRW_Light)
    DRW_BLOCK_EVENT_VALUE(addGeoPositionMarker, DRW_GeoPositionMarker)
    DRW_BLOCK_EVENT_VALUE(addSectionObject, DRW_SectionObject)
    DRW_BLOCK_EVENT_POINTER(addDimAlign, DRW_DimAligned)
    DRW_BLOCK_EVENT_POINTER(addDimLinear, DRW_DimLinear)
    void addDimRadial(const DRW_DimRadial* data) override {
        if(const auto* large=dynamic_cast<const DRW_DimLargeRadial*>(data))recordRadial(large);
        else recordRadial(data);
    }
    DRW_BLOCK_EVENT_POINTER(addDimDiametric, DRW_DimDiametric)
    DRW_BLOCK_EVENT_POINTER(addDimAngular, DRW_DimAngular)
    DRW_BLOCK_EVENT_POINTER(addDimAngular3P, DRW_DimAngular3p)
    DRW_BLOCK_EVENT_POINTER(addDimOrdinate, DRW_DimOrdinate)
    DRW_BLOCK_EVENT_POINTER(addDimArc, DRW_DimArc)
    DRW_BLOCK_EVENT_POINTER(addLeader, DRW_Leader)
    DRW_BLOCK_EVENT_POINTER(addHatch, DRW_Hatch)
    DRW_BLOCK_EVENT_POINTER(addMPolygon, DRW_MPolygon)
    void addViewport(const DRW_Viewport& data) override {
        if (m_failed)
            return;
        const auto event=plan(DRW_DxfBlockCallback::addViewport,&data);
        auto original=m_viewportPublication?*m_viewportPublication:DxfViewportPublication{};
        const bool published=original.model==&data;original.model=nullptr;
        try {m_events.emplace_back([this,value=data,original,published,event](DRW_Interface& target) {
            auto view=original;view.model=published?&value:nullptr;
            DxfViewportPublicationScope publication(m_viewportPublication,view);
            invoke(event,&value,nullptr,[&](){target.addViewport(value);});
        });}catch(...){m_failed=true;}
    }
    DRW_BLOCK_EVENT_POINTER(addImage, DRW_Image)
    DRW_BLOCK_EVENT_POINTER(addWipeout, DRW_Wipeout)
    DRW_BLOCK_EVENT_POINTER(addPointCloud, DRW_PointCloud)
    DRW_BLOCK_EVENT_POINTER(addPointCloudEx, DRW_PointCloudEx)
    DRW_BLOCK_EVENT_POINTER(addNavisworksModel, DRW_NavisworksModel)
    void addSurface(const DRW_Surface* data) override {
        if (data == nullptr) {
            m_failed = true;
            return;
        }
        // The public callback is polymorphic. Copying its static base type
        // loses subtype fields while retaining a misleading derived eType.
        switch (data->eType) {
        case DRW::PLANESURFACE: recordSurface<DRW_PlaneSurface>(data); break;
        case DRW::EXTRUDEDSURFACE: recordSurface<DRW_ExtrudedSurface>(data); break;
        case DRW::REVOLVEDSURFACE: recordSurface<DRW_RevolvedSurface>(data); break;
        case DRW::SWEPTSURFACE: recordSurface<DRW_SweptSurface>(data); break;
        case DRW::LOFTEDSURFACE: recordSurface<DRW_LoftedSurface>(data); break;
        case DRW::NURBSURFACE: recordSurface<DRW_NurbsSurface>(data); break;
        default: m_failed = true; break;
        }
    }
    DRW_BLOCK_EVENT_POINTER(addMLeader, DRW_MLeader)
    DRW_BLOCK_EVENT_VALUE(addModelerGeometry, DRW_ModelerGeometry)
    DRW_BLOCK_EVENT_VALUE(addRawDxfEntity, DRW_RawDxfObject)

#undef DRW_BLOCK_EVENT_POINTER
#undef DRW_BLOCK_EVENT_VALUE

    void linkImage(const DRW_ImageDef*) override {}
    void addComment(const char*) override {}
    void addPlotSettings(const DRW_PlotSettings*) override {}
    void writeHeader(DRW_Header&) override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}

private:
    using Event = std::function<void(DRW_Interface&)>;
    struct Planned {
        std::size_t index{dxfBlockDelivery::Capture::NoEvent};
    };
    Planned planValue(DRW_DxfBlockCallback callback,std::int32_t type,std::uint32_t handle,std::uint32_t owner,bool present) noexcept {
        if(!m_delivery)return {};
        const auto index=m_delivery->event(callback,type,handle,owner,present);
        if(index==dxfBlockDelivery::Capture::NoEvent)return {};
        return {index};
    }
    Planned plan(DRW_DxfBlockCallback callback,const DRW_Entity* value) noexcept {
        return planValue(callback,value?static_cast<std::int32_t>(value->eType):0,
                         value?value->handle:0u,value?value->parentHandle:0u,value!=nullptr);
    }
    Planned plan(DRW_DxfBlockCallback callback,const DRW_RawDxfObject* value) noexcept {
        return planValue(callback,0,value?value->handle:0u,value?value->parentHandle:0u,value!=nullptr);
    }
    DxfBlockPublication publication(std::uint8_t phase) const noexcept {
        DxfBlockPublication out;out.phase=phase;out.blockHandle=m_blockHandle;out.scope=m_scopeId;
        if(m_delivery){out.delivery=&m_delivery->source();out.blockRecord=out.delivery->blockRecord;}
        if(m_children)out.physical=&m_children->source();
        return out;
    }
    template<class Callback>void invoke(const Planned& planned,const DRW_Entity* entity,const DRW_RawDxfObject* raw,Callback callback) {
        const bool notify=m_delivery&&m_handler&&m_delivery->completeManifest()
            &&planned.index!=dxfBlockDelivery::Capture::NoEvent&&planned.index<m_delivery->source().events.size();
        // The completed manifest has moved into const storage before replay.
        // Bracket the actual staged value with that exact original event;
        // do not reconstruct metadata from mutable callback/model state.
        if(!notify){callback();return;}
        auto view=publication(7u);view.index=planned.index;view.event=&view.delivery->events[planned.index];view.entity=entity;view.raw=raw;
        if(entity){const auto state=dxfCompound::Decoder::observe(*entity).host;view.pendingXdata=state.present;view.coordinateMask=state.coordinateMask;}
        DxfBlockPublicationScope scope(m_publication,view);
        m_handler->beginDxfBlockDelivery(m_scopeId,m_blockHandle,planned.index,*view.event);
        if(m_publication)m_publication->phase=8u;
        callback();
        if(m_publication)m_publication->phase=9u;
        m_handler->endDxfBlockDelivery(m_scopeId,m_blockHandle,planned.index,*view.event);
    }
    static const DRW_Entity* entityPointer(const DRW_Entity* value) noexcept{return value;}
    static const DRW_Entity* entityPointer(const DRW_RawDxfObject*) noexcept{return nullptr;}
    static const DRW_RawDxfObject* rawPointer(const DRW_Entity*) noexcept{return nullptr;}
    static const DRW_RawDxfObject* rawPointer(const DRW_RawDxfObject* value) noexcept{return value;}

    template <typename T>
    void recordText(const T& data) {
        recordValue(data,DRW_DxfBlockCallback::addText,[](DRW_Interface& target,const T& value){target.addText(value);});
    }
    template <typename T>
    void recordRadial(const T* data) {
        recordPointer(data,DRW_DxfBlockCallback::addDimRadial,[](DRW_Interface& target,const T* value){target.addDimRadial(value);});
    }
    template <typename T>
    void recordSurface(const DRW_Surface* data) {
        const auto* typed = dynamic_cast<const T*>(data);
        if (typed == nullptr) {
            m_failed = true;
            return;
        }
        recordPointer(typed, DRW_DxfBlockCallback::addSurface, [](DRW_Interface& target, const T* value) {
            target.addSurface(value);
        });
    }

    template <typename T, typename Callback>
    void recordValue(const T& data, DRW_DxfBlockCallback kind, Callback callback) {
        if (m_failed)
            return;
        try {
            using Stored=typename std::conditional<std::is_same<T,DRW_RawDxfObject>::value,const T,T>::type;
            auto copy = std::make_shared<Stored>(data);
            const auto planned=plan(kind,copy.get());
            if(planned.index==dxfBlockDelivery::Capture::NoEvent) {
                m_events.emplace_back([copy=std::move(copy),callback](DRW_Interface& target){callback(target,*copy);});
            } else {
                m_events.emplace_back([this,copy=std::move(copy),callback,planned](DRW_Interface& target) {
                    invoke(planned,entityPointer(copy.get()),rawPointer(copy.get()),[&](){callback(target,*copy);});
                });
            }
        } catch (...) {
            m_failed = true;
        }
    }

    template <typename T, typename Callback>
    void recordPointer(const T* data, DRW_DxfBlockCallback kind, Callback callback) {
        if (m_failed)
            return;
        try {
            std::shared_ptr<T> copy;
            if (data != nullptr)
                copy = std::make_shared<T>(*data);
            const auto planned=plan(kind,copy.get());
            if(planned.index==dxfBlockDelivery::Capture::NoEvent) {
                m_events.emplace_back([copy=std::move(copy),callback](DRW_Interface& target){callback(target,copy.get());});
            } else {
                m_events.emplace_back([this,copy=std::move(copy),callback,planned](DRW_Interface& target) {
                    invoke(planned,entityPointer(copy.get()),rawPointer(copy.get()),[&](){callback(target,copy.get());});
                });
            }
        } catch (...) {
            m_failed = true;
        }
    }

    DRW_Interface& m_target;
    std::vector<Event> m_events;
    bool m_failed {false};
    dxfBlockDelivery::Capture* m_delivery;
    DRW_DxfBlockDeliveryHandler* m_handler;
    DxfBlockPublication* m_publication;
    dxfBlockChildren::Capture* m_children;
    DxfTablePublication* m_tablePublication;
    DxfViewportPublication* m_viewportPublication;
    const std::uint32_t m_blockHandle;
    const std::uint64_t m_scopeId;
};
} // namespace






dxfRW::DxfEntityBoundary dxfRW::setEntityBoundary(int code) {
    if (code != 0) {
        // A failed probe must not leave an earlier code-0 token available to
        // a later dispatcher.
        nextentity.clear();
        m_hasPendingEntityBoundary = false;
        return DxfEntityBoundary::Error;
    }

    nextentity = reader->takeString();
    m_hasPendingEntityBoundary = true;
    DRW_DBG(nextentity); DRW_DBG(" entity boundary\n");
    return classifyEntityBoundary();
}

dxfRW::DxfEntityBoundary dxfRW::classifyEntityBoundary() const {
    if (!m_hasPendingEntityBoundary || nextentity.empty())
        return DxfEntityBoundary::Error;
    if (dxfKeywordEquals(nextentity, "ENDSEC"))
        return DxfEntityBoundary::EndSection;
    if (dxfKeywordEquals(nextentity, "ENDBLK"))
        return DxfEntityBoundary::EndBlock;
    return DxfEntityBoundary::NextEntity;
}

bool dxfRW::acceptEntityCallbackBoundary() const {
    switch (classifyEntityBoundary()) {
    case DxfEntityBoundary::NextEntity:
        return true;
    case DxfEntityBoundary::EndSection:
        return !m_readingBlockEntities;
    case DxfEntityBoundary::EndBlock:
        return m_readingBlockEntities;
    case DxfEntityBoundary::Error:
        return false;
    }
    return false;
}

bool dxfRW::acceptObjectBoundary(int code) {
    const DxfEntityBoundary boundary = setEntityBoundary(code);
    return boundary == DxfEntityBoundary::NextEntity
        || boundary == DxfEntityBoundary::EndSection;
}

dxfRW::DxfEntityBoundary dxfRW::readEntityBoundary() {
    int code;
    if (!reader->readRec(&code)) {
        nextentity.clear();
        m_hasPendingEntityBoundary = false;
        return DxfEntityBoundary::Error;
    }
    return setEntityBoundary(code);
}

dxfRW::DxfEntityBoundary dxfRW::consumeEntityFooter(DRW_SeqEnd *footer) {
    int code;
    while (reader->readRec(&code)) {
        if (code != 0) {
            if (footer != nullptr && !dxfCompound::Decoder::parseEntity(*footer, code, reader))
                return DxfEntityBoundary::Error;
            continue;
        }
        return setEntityBoundary(code);
    }
    nextentity.clear();
    m_hasPendingEntityBoundary = false;
    return DxfEntityBoundary::Error;
}

bool dxfRW::processBlocks() {
    DRW_DBG("dxfRW::processBlocks\n");
    nextentity.clear();
    m_hasPendingEntityBoundary = false;
    while (true) {
        if (!m_hasPendingEntityBoundary) {
            const DxfEntityBoundary boundary = readEntityBoundary();
            if (boundary == DxfEntityBoundary::EndSection)
                return true;
            if (boundary != DxfEntityBoundary::NextEntity)
                return setError(DRW::BAD_READ_BLOCKS);
        }
        const DxfEntityBoundary boundary = classifyEntityBoundary();
        if (boundary == DxfEntityBoundary::EndSection)
            return true;
        if (boundary != DxfEntityBoundary::NextEntity
            || !dxfKeywordEquals(nextentity, "BLOCK"))
            return setError(DRW::BAD_READ_BLOCKS);
        try {
            if (!processBlock()) {
                nextentity.clear();
                m_hasPendingEntityBoundary = false;
                return false;
            }
        } catch (...) {
            nextentity.clear();
            m_hasPendingEntityBoundary = false;
            throw;
        }
    }
}

bool dxfRW::processBlock() {
    DRW_DBG("dxfRW::processBlock");
    int code;
    DRW_Block block;
    dxfBlock::Decoder beginDecoder(block,false);
    dxfBlockChildren::Capture childSource(*reader);
    dxfBlockDelivery::Capture deliverySource;
    bool blockPublished = false;
    bool hasStagedBlockRecord = false;
    DRW_ParsingContext::BlockRecordInfo stagedBlockRecord;
    auto* sourceHandler=dynamic_cast<DRW_DxfBlockSourceHandler*>(iface);
    auto* childrenHandler=dynamic_cast<DRW_DxfBlockChildrenSourceHandler*>(iface);
    const bool captureChildren=childrenHandler&&childrenHandler->wantsDxfBlockChildrenSource();
    auto* deliveryHandler=dynamic_cast<DRW_DxfBlockDeliveryHandler*>(iface);
    const bool captureDelivery=captureChildren&&deliveryHandler&&deliveryHandler->wantsDxfBlockDeliverySource();
    const bool captureSource=sourceHandler&&sourceHandler->wantsDxfBlockSource();
    bool beginSourceDelivered=false;
    std::uint32_t originalBlockHandle=0u,originalBlockRecord=0u;
    DRW_RawDxfObject beginSource;
    if(captureSource&&!copyRawDxfCarrierName(beginSource,nextentity))
        return setError(DRW::BAD_CODE_PARSED);

    // addBlock() establishes the destination for subsequent entity callbacks.
    // Once that scope is visible, every failure path must balance it so a
    // caller cannot remain attached to a malformed block.
    const auto closePublishedBlock = [&]() {
        if (!blockPublished)
            return;
        blockPublished = false;
        DxfBlockPublication view;view.phase=11u;view.blockHandle=originalBlockHandle;view.blockRecord=originalBlockRecord;view.block=&block;
        if(captureDelivery){view.scope=deliverySource.source().scopeId;view.delivery=&deliverySource.source();}
        if(captureChildren)view.physical=&childSource.source();
        DxfBlockPublicationScope scope(captureSource||captureDelivery?&reader->m_blockPublication:nullptr,view);
        iface->endBlock();
    };
    const auto closePublishedBlockAfterException = [&]() noexcept {
        try {
            closePublishedBlock();
        } catch (...) {
            // Cleanup must not replace the parse/replay exception already
            // being propagated. The public block scope is closed only once.
        }
    };
    const auto publishBlockRecord = [&]() {
        if (hasStagedBlockRecord) {
            m_readingContext.blockRecordMap[block.handle] =
                std::move(stagedBlockRecord);
        }
    };

    auto consumeEndBlock = [&]() -> bool {
        DRW_Block footer;
        dxfBlock::Decoder endDecoder(footer,true);
        DRW_RawDxfObject endSource;
        if(beginSourceDelivered&&!copyRawDxfCarrierName(endSource,"ENDBLK"))return false;
        while (reader->readRec(&code)) {
            if(beginSourceDelivered&&code!=0) {
                if(code==102) {
                    endDecoder.prepareCapturedApplication();
                    if(!captureRawDxfApplicationGroup(endSource,footer))return false;
                    continue;
                }
                if(!captureRawGroup(endSource,code,true))return false;
            }
            if (code != 0) {
                if(!endDecoder.parseCode(code,reader))return false;
                continue;
            }

            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || boundary == DxfEntityBoundary::EndBlock)
                return false;

            if(!endDecoder.finish(reader->getSourceVersion(),reader->hasSourceVersion(),block.parentHandle))return false;
            if (boundary != DxfEntityBoundary::NextEntity
                && boundary != DxfEntityBoundary::EndSection)
                return false;
            if(beginSourceDelivered) {
                endSource.handle=footer.handle;endSource.parentHandle=footer.parentHandle;
                if(!validateCapturedRawDxfObject(endSource,binFile,reader->classifierProfile()))return false;
            }
            const DRW_RawDxfObject original=std::move(endSource);
            DxfBlockPublication view;view.phase=3u;view.blockHandle=originalBlockHandle;view.blockRecord=originalBlockRecord;
            view.block=&footer;view.source=&original;
            const auto state=dxfCompound::Decoder::observe(footer).host;view.pendingXdata=state.present;view.coordinateMask=state.coordinateMask;
            if(beginSourceDelivered){DxfBlockPublicationScope scope(&reader->m_blockPublication,view);sourceHandler->addDxfBlockEndSource(footer,original);}
            view.phase=4u;
            {DxfBlockPublicationScope scope(beginSourceDelivered?&reader->m_blockPublication:nullptr,view);iface->addBlockEnd(footer);}
            return true;
        }
        return false;
    };

    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error ||
                boundary == DxfEntityBoundary::EndSection) {
                return setError(DRW::BAD_READ_BLOCKS);
            }
            if(!beginDecoder.finish(reader->getSourceVersion(),reader->hasSourceVersion())) {
                return setError(DRW::BAD_READ_BLOCKS);
            }
            if (block.handle != DRW::NoHandle
                && m_readingContext.blockRecordMap.find(block.handle)
                       != m_readingContext.blockRecordMap.end()) {
                // BLOCK begin handles are drawing-wide object handles. Do not
                // let a later duplicate overwrite the first block's
                // resolution entry or publish a second scope with the same id.
                return setError(DRW::BAD_READ_BLOCKS);
            }
            // Freeze source scope identity before either source or legacy
            // callbacks can expose the mutable parser-owned BLOCK view.
            originalBlockHandle=block.handle;
            originalBlockRecord=block.parentHandle;
            const auto recordName=block.parentHandle!=DRW::NoHandle
                ?m_readingContext.resolveBlockRecordName(block.parentHandle):UTF8STRING{};
            const bool dropBlock=recordName.empty()&&(!beginDecoder.hasDeclaredName()||block.name.empty());
            if(captureSource&&!dropBlock) {
                beginSource.handle=block.handle;beginSource.parentHandle=block.parentHandle;
                if(!validateCapturedRawDxfObject(beginSource,binFile,reader->classifierProfile()))
                    return setError(DRW::BAD_CODE_PARSED);
            }
            const DRW_RawDxfObject originalBegin=std::move(beginSource);
            DxfBlockPublication beginView;beginView.phase=1u;beginView.blockHandle=originalBlockHandle;beginView.blockRecord=originalBlockRecord;
            beginView.block=&block;beginView.source=&originalBegin;
            const auto beginState=dxfCompound::Decoder::observe(block).host;beginView.pendingXdata=beginState.present;beginView.coordinateMask=beginState.coordinateMask;
            if(captureSource&&!dropBlock){DxfBlockPublicationScope scope(&reader->m_blockPublication,beginView);
                sourceHandler->addDxfBlockBeginSource(block,originalBegin);beginSourceDelivered=true;}
            if (!beginDecoder.hasDeclaredName())
                block.name.clear();
            if (block.parentHandle != DRW::NoHandle) {
                if (!recordName.empty())
                    block.name = recordName;
                block.insUnits = m_readingContext.resolveBlockRecordInsUnits(block.parentHandle);
                block.previewData =
                    m_readingContext.resolveBlockRecordPreview(block.parentHandle);
            }
            if (block.handle != DRW::NoHandle && !block.name.empty()) {
                stagedBlockRecord.name = block.name;
                stagedBlockRecord.insUnits = block.insUnits;
                stagedBlockRecord.previewData = block.previewData;
                hasStagedBlockRecord = true;
            }
            // Entering addBlock exposes the public scope even when that
            // callback throws after establishing consumer state. Guard the
            // invocation itself, footer parsing/publication and child replay.
            try {
                if (!dropBlock) {
                    blockPublished = true;
                    beginView.phase=2u;DxfBlockPublicationScope scope(beginSourceDelivered?&reader->m_blockPublication:nullptr,beginView);
                    iface->addBlock(block);
                }
                if(captureChildren&&!dropBlock)
                    childSource.start(originalBlockHandle,originalBlockRecord,childrenHandler->dxfBlockChildrenSourceLimits());
                if(captureDelivery&&!dropBlock)
                    deliverySource.start(*reader,originalBlockHandle,originalBlockRecord,deliveryHandler->dxfBlockDeliveryLimits());
                if (boundary == DxfEntityBoundary::EndBlock) {
                    if (!consumeEndBlock()) {
                        closePublishedBlock();
                        return setError(DRW::BAD_READ_BLOCKS);
                    }
                    childSource.freeze();
                    if(captureChildren&&!dropBlock){DxfBlockPublication view;view.phase=5u;view.blockHandle=originalBlockHandle;view.blockRecord=originalBlockRecord;view.physical=&childSource.source();
                        DxfBlockPublicationScope scope(&reader->m_blockPublication,view);childrenHandler->addDxfBlockChildrenSource(childSource.source());}
                    if(captureDelivery&&!dropBlock) {
                        deliverySource.complete();deliverySource.freeze();const auto scopeId=deliverySource.source().scopeId;
                        DxfBlockPublication view;view.phase=6u;view.blockHandle=originalBlockHandle;view.blockRecord=originalBlockRecord;view.scope=scopeId;
                        view.physical=&childSource.source();view.delivery=&deliverySource.source();
                        {DxfBlockPublicationScope scope(&reader->m_blockPublication,view);deliveryHandler->addDxfBlockDeliverySource(deliverySource.source());}
                        if(deliverySource.completeManifest()){view.phase=10u;DxfBlockPublicationScope scope(&reader->m_blockPublication,view);deliveryHandler->finishDxfBlockDelivery(scopeId,originalBlockHandle);}
                    }
                    publishBlockRecord();
                    closePublishedBlock();
                    return true;  //found ENDBLK, terminate
                } else {
                    const bool previousBlockContext = m_readingBlockEntities;
                    DRW_Interface *const previousInterface = iface;
                    DxfBlockEventSink blockEvents(*previousInterface,
                        captureDelivery&&!dropBlock?&deliverySource:nullptr,captureDelivery&&!dropBlock?deliveryHandler:nullptr,
                        captureDelivery&&!dropBlock?&reader->m_blockPublication:nullptr,captureDelivery&&!dropBlock?&childSource:nullptr,&reader->tablePublication(),&reader->m_viewportPublication);
                    m_readingBlockEntities = true;
                    iface = &blockEvents;
                    bool entitiesProcessed = false;
                    try {
                        entitiesProcessed = processEntities(true);
                    } catch (...) {
                        iface = previousInterface;
                        m_readingBlockEntities = previousBlockContext;
                        throw;
                    }
                    iface = previousInterface;
                    m_readingBlockEntities = previousBlockContext;
                    if (!entitiesProcessed || blockEvents.failed()) {
                        closePublishedBlock();
                        return setError(DRW::BAD_READ_BLOCKS);
                    }
                    if (classifyEntityBoundary() != DxfEntityBoundary::EndBlock) {
                        closePublishedBlock();
                        return setError(DRW::BAD_READ_BLOCKS);
                    }
                    if (!consumeEndBlock()) {
                        closePublishedBlock();
                        return setError(DRW::BAD_READ_BLOCKS);
                    }
                    childSource.freeze();
                    if(captureChildren&&!dropBlock){DxfBlockPublication view;view.phase=5u;view.blockHandle=originalBlockHandle;view.blockRecord=originalBlockRecord;view.physical=&childSource.source();
                        DxfBlockPublicationScope scope(&reader->m_blockPublication,view);childrenHandler->addDxfBlockChildrenSource(childSource.source());}
                    if(captureDelivery&&!dropBlock) {
                        deliverySource.complete();deliverySource.freeze();DxfBlockPublication view;view.phase=6u;view.blockHandle=originalBlockHandle;view.blockRecord=originalBlockRecord;
                        view.scope=deliverySource.source().scopeId;view.physical=&childSource.source();view.delivery=&deliverySource.source();
                        DxfBlockPublicationScope scope(&reader->m_blockPublication,view);deliveryHandler->addDxfBlockDeliverySource(deliverySource.source());
                    }
                    if (!dropBlock && !blockEvents.flush()) {
                        closePublishedBlock();
                        return setError(DRW::BAD_READ_BLOCKS);
                    }
                    publishBlockRecord();
                    closePublishedBlock();
                    return true;  //found ENDBLK, terminate
                }
            } catch (...) {
                closePublishedBlockAfterException();
                throw;
            }
        }

        if(captureSource&&code==102) {
            beginDecoder.prepareCapturedApplication();
            if(!captureRawDxfApplicationGroup(beginSource,block))return setError(DRW::BAD_CODE_PARSED);
            continue;
        }
        if ((captureSource&&!captureRawGroup(beginSource,code,true))||!beginDecoder.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
}

    return setError(DRW::BAD_READ_BLOCKS);
}

bool dxfRW::processEntities(bool isblock) {
    DRW_DBG("dxfRW::processEntities\n");
    if (!isblock || !m_hasPendingEntityBoundary) {
        const DxfEntityBoundary boundary = readEntityBoundary();
        if (boundary == DxfEntityBoundary::Error ||
            (boundary == DxfEntityBoundary::EndBlock && !isblock)) {
            return setError(DRW::BAD_READ_ENTITIES);
        }
    }

    auto* entitiesHandler=isblock?nullptr:dynamic_cast<DRW_DxfEntitiesSourceHandler*>(iface);
    const bool captureEntities=entitiesHandler&&entitiesHandler->wantsDxfEntitiesSource();
    dxfEntitiesSource::Capture entitiesSource(*reader);
    if(captureEntities)entitiesSource.start(entitiesHandler->dxfEntitiesSourceLimits());
    auto* deliveryHandler=isblock?nullptr:dynamic_cast<DRW_DxfEntitiesDeliveryHandler*>(iface);
    const bool captureDelivery=captureEntities&&deliveryHandler&&deliveryHandler->wantsDxfEntitiesDeliverySource();
    dxfEntitiesDelivery::Capture entitiesDelivery;
    if(captureDelivery)entitiesDelivery.start(*reader,entitiesSource.source(),deliveryHandler->dxfEntitiesDeliveryLimits());
    DRW_Interface* const originalInterface=iface;
    struct InterfaceRestore final {
        DRW_Interface*& slot;DRW_Interface* original;
        ~InterfaceRestore(){slot=original;}
    } restore{iface,originalInterface};
    dxfEntitiesDelivery::Sink entitiesEvents(*originalInterface,entitiesDelivery,deliveryHandler);
    if(captureDelivery)iface=&entitiesEvents;
    const auto completeEntities=[&]() {
        iface=originalInterface;
        const bool authenticate=captureEntities&&m_dxfEntitiesDelivery.state.enabled
            &&entitiesSource.source().version==DRW::AC1018;
        std::size_t authenticated=(std::numeric_limits<std::size_t>::max)();
        struct ClearPublication {
            DxfEntitiesDeliveryLedger& value;
            ~ClearPublication(){value.sourcePublication=nullptr;value.manifestPublication=nullptr;value.activeTicket.reset();}
        } clearPublication{m_dxfEntitiesDelivery};
        if(captureEntities) {
            entitiesSource.detach();
            if(authenticate) {
                authenticated=captureDxfEntitiesSource(entitiesSource.source());
                if(authenticated<m_dxfEntitiesDelivery.scopes.size()) {
                    m_dxfEntitiesDelivery.activeTicket=m_dxfEntitiesDelivery.scopes[authenticated].ticket;
                    m_dxfEntitiesDelivery.sourcePublication=&entitiesSource.source();
                }
            }
            entitiesHandler->addDxfEntitiesSource(entitiesSource.source());
            m_dxfEntitiesDelivery.sourcePublication=nullptr;
        }
        if(captureDelivery) {
            entitiesDelivery.complete(entitiesSource.source());
            if(authenticate) {
                captureDxfEntitiesManifest(authenticated,entitiesDelivery.source());
                if(!m_dxfEntitiesDelivery.state.failed)m_dxfEntitiesDelivery.manifestPublication=&entitiesDelivery.source();
            }
            deliveryHandler->addDxfEntitiesDeliverySource(entitiesDelivery.source());
            m_dxfEntitiesDelivery.manifestPublication=nullptr;
        }
        return true;
    };

    while (true) {
        const DxfEntityBoundary boundary = classifyEntityBoundary();
        if (boundary == DxfEntityBoundary::Error)
            return setError(DRW::BAD_READ_ENTITIES);
        if (boundary == DxfEntityBoundary::EndSection)
            return completeEntities();
        if (boundary == DxfEntityBoundary::EndBlock) {
            if (isblock)
                return true;
            return setError(DRW::BAD_READ_ENTITIES);
        }
        // BLOCK starts a sibling definition, never a raw child of this one.
        // Without this guard a missing ENDBLK can absorb the next definition
        // and report success using its footer. Do not depend on opt-in source
        // capture to notice the broken enclosing boundary.
        if (isblock && dxfKeywordEquals(nextentity, "BLOCK"))
            return setError(DRW::BAD_READ_BLOCKS);

        class SemanticStringScope final {
        public:
            explicit SemanticStringScope(dxfReader* value) : reader(value) {
                if (reader != nullptr)
                    reader->setSemanticStringMode(true);
            }
            ~SemanticStringScope() {
                if (reader != nullptr)
                    reader->setSemanticStringMode(false);
            }
            SemanticStringScope(const SemanticStringScope&) = delete;
            SemanticStringScope& operator=(const SemanticStringScope&) = delete;

        private:
            dxfReader* reader;
        } semanticStrings(reader.get());

        auto* blockEvents=isblock?dynamic_cast<DxfBlockEventSink*>(iface):nullptr;
        if(blockEvents)blockEvents->beginDispatch(*reader);
        if(captureDelivery)entitiesDelivery.begin(*reader);
        bool processed {false};
        if (dxfKeywordEquals(nextentity, "POINT")) {
            processed = processPoint();
        } else if (dxfKeywordEquals(nextentity, "LINE")) {
            processed = processLine();
        } else if (dxfKeywordEquals(nextentity, "3DLINE")) {
            processed = process3DLine();
        }  else if (dxfKeywordEquals(nextentity, "CIRCLE")) {
            processed = processCircle();
        } else if (dxfKeywordEquals(nextentity, "ARC")) {
            processed = processArc();
        } else if (dxfKeywordEquals(nextentity, "ELLIPSE")) {
            processed = processEllipse();
        } else if (dxfKeywordEquals(nextentity, "TRACE")) {
            processed = processTrace();
        } else if (dxfKeywordEquals(nextentity, "SOLID")) {
            processed = processSolid();
        } else if (dxfKeywordEquals(nextentity, "SHAPE")) {
            processed = processShape();
        } else if (dxfKeywordEquals(nextentity, "OLEFRAME")) {
            processed = processOleFrame();
        } else if (dxfKeywordEquals(nextentity, "OLE2FRAME")) {
            processed = processOle2Frame();
        } else if (dxfKeywordEquals(nextentity, "INSERT")
                   || dxfKeywordEquals(nextentity, "MINSERT")) {
            processed = processInsert();
        } else if (dxfKeywordEquals(nextentity, "ACAD_TABLE")) {
            processed = processTable();
        } else if (dxfKeywordEquals(nextentity, "LWPOLYLINE")) {
            processed = processLWPolyline();
        } else if (dxfKeywordEquals(nextentity, "POLYLINE")) {
            processed = processPolyline();
        } else if (dxfKeywordEquals(nextentity, "TEXT")) {
            processed = processText();
        } else if (dxfKeywordEquals(nextentity, "ATTDEF")) {
            processed = processAttdef();
        } else if (dxfKeywordEquals(nextentity, "MTEXT")) {
            processed = processMText();
        } else if (dxfKeywordEquals(nextentity, "RTEXT")) {
            processed = processRText();
        } else if (dxfKeywordEquals(nextentity, "CAMERA")) {
            processed = processCamera();
        } else if (dxfKeywordEquals(nextentity, "LIGHT")) {
            processed = processLight();
        } else if (dxfKeywordEquals(nextentity, "GEOPOSITIONMARKER")
                   || dxfKeywordEquals(nextentity, "POSITIONMARKER")) {
            processed = processGeoPositionMarker();
        } else if (dxfKeywordEquals(nextentity, "SECTIONOBJECT")
                   || dxfKeywordEquals(nextentity, "SECTION_OBJECT")) {
            processed = processSectionObject();
        } else if (dxfKeywordEquals(nextentity, "ARCALIGNEDTEXT")
                   || dxfKeywordEquals(nextentity, "ARC_ALIGNED_TEXT")) {
            processed = processArcAlignedText();
        } else if (dxfKeywordEquals(nextentity, "MLINE")) {
            processed = processMLine();
        } else if (dxfKeywordEquals(nextentity, "PDFUNDERLAY")
                   || dxfKeywordEquals(nextentity, "PDFREFERENCE")
                   || dxfKeywordEquals(nextentity, "DGNUNDERLAY")
                   || dxfKeywordEquals(nextentity, "DWFUNDERLAY")) {
            processed = processUnderlay(nextentity);
        } else if (dxfKeywordEquals(nextentity, "HATCH")) {
            processed = processHatch();
        } else if (dxfKeywordEquals(nextentity, "MPOLYGON")) {
            processed = processMPolygon();
        } else if (dxfKeywordEquals(nextentity, "SPLINE")) {
            processed = processSpline();
        } else if (dxfKeywordEquals(nextentity, "HELIX")) {
            processed = processHelix();
        } else if (dxfKeywordEquals(nextentity, "3DFACE")) {
            processed = process3dface();
        } else if (dxfKeywordEquals(nextentity, "MESH")
                   || dxfKeywordEquals(nextentity, "SUBDIVISION")) {
            processed = processMesh();
        } else if (dxfKeywordEquals(nextentity, "VIEWPORT")) {
            processed = processViewport();
        } else if (dxfKeywordEquals(nextentity, "IMAGE")) {
            processed = processImage();
        } else if (dxfKeywordEquals(nextentity, "WIPEOUT")) {
            processed = processWipeout();
        } else if (dxfKeywordEquals(nextentity, "POINTCLOUD")) {
            processed = processPointCloud();
        } else if (dxfKeywordEquals(nextentity, "POINTCLOUDEX")) {
            processed = processPointCloudEx();
        } else if (dxfKeywordEquals(nextentity, "NAVISWORKSMODEL")) {
            processed = processNavisworksModel();
        } else if (dxfKeywordEquals(nextentity, "PLANESURFACE")
                   || dxfKeywordEquals(nextentity, "EXTRUDEDSURFACE")
                   || dxfKeywordEquals(nextentity, "REVOLVEDSURFACE")
                   || dxfKeywordEquals(nextentity, "SWEPTSURFACE")
                   || dxfKeywordEquals(nextentity, "LOFTEDSURFACE")
                   || dxfKeywordEquals(nextentity, "NURBSURFACE")
                   || dxfKeywordEquals(nextentity, "NURBSSURFACE")) {
            processed = processSurface();
        } else if (dxfKeywordEquals(nextentity, "3DSOLID")
                   || dxfKeywordEquals(nextentity, "REGION")
                   || dxfKeywordEquals(nextentity, "BODY")) {
            processed = processModelerGeometry();
        } else if (dxfKeywordEquals(nextentity, "MULTILEADER")) {
            processed = processMultiLeader();
        } else if (dxfKeywordEquals(nextentity, "DIMENSION")) {
            processed = processDimension();
        } else if (dxfKeywordEquals(nextentity, "ARC_DIMENSION")) {
            processed = processArcDimension();
        } else if (dxfKeywordEquals(nextentity, "LARGE_RADIAL_DIMENSION")) {
            processed = processLargeRadialDimension();
        } else if (dxfKeywordEquals(nextentity, "LEADER")) {
            processed = processLeader();
        } else if (dxfKeywordEquals(nextentity, "RAY")) {
            processed = processRay();
        } else if (dxfKeywordEquals(nextentity, "XLINE")) {
            processed = processXline();
        } else if (dxfKeywordEquals(nextentity, "TOLERANCE")) {
            processed = processTolerance();
        } else if (dxfKeywordEquals(nextentity, "ACAD_PROXY_ENTITY")) {
            reader->setSemanticStringMode(false);
            processed = processProxyEntity();
        } else {
            // Slice A4: capture an unmodeled entity verbatim rather than dropping it.
            reader->setSemanticStringMode(false);
            processed = processRawEntity();
        }
        if (!processed) {
            return error == DRW::BAD_NONE
                ? setError(DRW::BAD_READ_ENTITIES)
                : false;
        }
        if(blockEvents)blockEvents->endDispatch(*reader);
        if(captureDelivery)entitiesDelivery.end(*reader);

        const DxfEntityBoundary nextBoundary = classifyEntityBoundary();
        if (nextBoundary == DxfEntityBoundary::Error)
            return setError(DRW::BAD_READ_ENTITIES);
        if (nextBoundary == DxfEntityBoundary::EndSection)
            return completeEntities();
        if (nextBoundary == DxfEntityBoundary::EndBlock) {
            if (isblock)
                return true;
            return setError(DRW::BAD_READ_ENTITIES);
        }
    }
}

bool dxfRW::processEllipse() {
    DRW_DBG("dxfRW::processEllipse");
    int code;
    DRW_Ellipse ellipse;
    bool hasCenterX = false;
    bool hasCenterY = false;
    bool hasMajorAxisX = false;
    bool hasMajorAxisY = false;
    bool hasRatio = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasCenterX || !hasCenterY || !hasMajorAxisX
                || !hasMajorAxisY || !hasRatio
                || !isValidDxfEllipseGeometry(ellipse))
                return setError(DRW::BAD_CODE_PARSED);
            // DXF ELLIPSE center and major-axis vector are already WCS values.
            // Unlike CIRCLE/ARC, its extrusion code supplies the plane normal;
            // applying the OCS-to-WCS helper here would rotate valid WCS data
            // a second time (notably in the legacy ext=true consumer path).
            iface->addEllipse(ellipse);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasCenterX = hasCenterX || code == 10;
        hasCenterY = hasCenterY || code == 20;
        hasMajorAxisX = hasMajorAxisX || code == 11;
        hasMajorAxisY = hasMajorAxisY || code == 21;
        hasRatio = hasRatio || code == 40;

        if (!ellipse.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processTrace() {
    DRW_DBG("dxfRW::processTrace");
    int code;
    DRW_Trace trace;
    bool hasFirstX = false;
    bool hasFirstY = false;
    bool hasSecondX = false;
    bool hasSecondY = false;
    bool hasThirdX = false;
    bool hasThirdY = false;
    bool hasFourthX = false;
    bool hasFourthY = false;
    bool hasFourthZ = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasFirstX || !hasFirstY || !hasSecondX || !hasSecondY
                || !hasThirdX || !hasThirdY
                || hasFourthX != hasFourthY || (hasFourthZ && !hasFourthX))
                return setError(DRW::BAD_CODE_PARSED);
            if (!hasFourthX)
                trace.fourPoint = trace.thirdPoint;
            if (applyExt)
                trace.applyExtrusion();
            iface->addTrace(trace);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasFirstX = hasFirstX || code == 10;
        hasFirstY = hasFirstY || code == 20;
        hasSecondX = hasSecondX || code == 11;
        hasSecondY = hasSecondY || code == 21;
        hasThirdX = hasThirdX || code == 12;
        hasThirdY = hasThirdY || code == 22;
        hasFourthX = hasFourthX || code == 13;
        hasFourthY = hasFourthY || code == 23;
        hasFourthZ = hasFourthZ || code == 33;

        if (!trace.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processSolid() {
    DRW_DBG("dxfRW::processSolid");
    int code;
    DRW_Solid solid;
    bool hasFirstX = false;
    bool hasFirstY = false;
    bool hasSecondX = false;
    bool hasSecondY = false;
    bool hasThirdX = false;
    bool hasThirdY = false;
    bool hasFourthX = false;
    bool hasFourthY = false;
    bool hasFourthZ = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasFirstX || !hasFirstY || !hasSecondX || !hasSecondY
                || !hasThirdX || !hasThirdY
                || hasFourthX != hasFourthY || (hasFourthZ && !hasFourthX))
                return setError(DRW::BAD_CODE_PARSED);
            if (!hasFourthX)
                solid.fourPoint = solid.thirdPoint;
            if (applyExt)
                solid.applyExtrusion();
            iface->addSolid(solid);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasFirstX = hasFirstX || code == 10;
        hasFirstY = hasFirstY || code == 20;
        hasSecondX = hasSecondX || code == 11;
        hasSecondY = hasSecondY || code == 21;
        hasThirdX = hasThirdX || code == 12;
        hasThirdY = hasThirdY || code == 22;
        hasFourthX = hasFourthX || code == 13;
        hasFourthY = hasFourthY || code == 23;
        hasFourthZ = hasFourthZ || code == 33;

        if (!solid.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processShape() {
    DRW_DBG("dxfRW::processShape\n");
    int code;
    DRW_Shape shape;
    bool hasStyleName = false;
    bool hasInsertionX = false;
    bool hasInsertionY = false;
    bool hasSize = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasStyleName || !hasInsertionX || !hasInsertionY || !hasSize)
                return setError(DRW::BAD_CODE_PARSED);
            const auto finite = [](const DRW_Coord& point) {
                return std::isfinite(point.x) && std::isfinite(point.y)
                       && std::isfinite(point.z);
            };
            if (!finite(shape.m_insertionPoint)
                || !finite(shape.m_extrusion)
                || !std::isfinite(shape.m_scale)
                || !std::isfinite(shape.m_rotation)
                || !std::isfinite(shape.m_widthFactor)
                || !std::isfinite(shape.m_oblique)
                || !std::isfinite(shape.m_thickness)) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            iface->addShape(shape);
            return true;
        }

        hasInsertionX = hasInsertionX || code == 10;
        hasInsertionY = hasInsertionY || code == 20;
        hasSize = hasSize || code == 40;

        if (!shape.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 2)
            hasStyleName = !shape.m_styleName.empty();
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processOle2Frame() {
    DRW_DBG("dxfRW::processOle2Frame\n");
    int code;
    DRW_Ole2Frame frame;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!frame.m_dxfPayloadLengthSpecified
                || frame.m_payloadTooLarge
                || frame.m_payloadTruncated
                || frame.m_declaredPayloadLength != frame.m_payloadBytes.size()
                || !std::isfinite(frame.m_pt1.x)
                || !std::isfinite(frame.m_pt1.y)
                || !std::isfinite(frame.m_pt1.z)
                || !std::isfinite(frame.m_pt2.x)
                || !std::isfinite(frame.m_pt2.y)
                || !std::isfinite(frame.m_pt2.z)) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            frame.m_payloadByteCount = static_cast<std::uint32_t>(
                frame.m_payloadBytes.size());
            frame.m_payloadPresent = !frame.m_payloadBytes.empty();
            iface->addOle2Frame(frame);
            return true;
        }
        if (!frame.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processOleFrame() {
    DRW_DBG("dxfRW::processOleFrame\n");
    int code;
    DRW_OleFrame frame;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!frame.m_dxfPayloadLengthSpecified
                || frame.m_payloadTooLarge
                || frame.m_payloadTruncated
                || frame.m_declaredPayloadLength != frame.m_payloadBytes.size()) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            frame.m_payloadByteCount = static_cast<std::uint32_t>(
                frame.m_payloadBytes.size());
            frame.m_payloadPresent = !frame.m_payloadBytes.empty();
            iface->addOleFrame(frame);
            return true;
        }
        if (!frame.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processMesh() {
    DRW_DBG("dxfRW::processMesh");
    int code;
    DRW_Mesh mesh;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!mesh.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addMesh(mesh);
            return true;
        }
        if (!mesh.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::process3dface() {
    DRW_DBG("dxfRW::process3dface");
    int code;
    DRW_3Dface face;
    bool hasFirstX = false;
    bool hasFirstY = false;
    bool hasSecondX = false;
    bool hasSecondY = false;
    bool hasThirdX = false;
    bool hasThirdY = false;
    bool hasFourthX = false;
    bool hasFourthY = false;
    bool hasFourthZ = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasFirstX || !hasFirstY || !hasSecondX || !hasSecondY
                || !hasThirdX || !hasThirdY
                || hasFourthX != hasFourthY || (hasFourthZ && !hasFourthX))
                return setError(DRW::BAD_CODE_PARSED);
            if (!hasFourthX)
                face.fourPoint = face.thirdPoint;
            iface->add3dFace(face);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasFirstX = hasFirstX || code == 10;
        hasFirstY = hasFirstY || code == 20;
        hasSecondX = hasSecondX || code == 11;
        hasSecondY = hasSecondY || code == 21;
        hasThirdX = hasThirdX || code == 12;
        hasThirdY = hasThirdY || code == 22;
        hasFourthX = hasFourthX || code == 13;
        hasFourthY = hasFourthY || code == 23;
        hasFourthZ = hasFourthZ || code == 33;

        if (!face.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processViewport() {
    DRW_DBG("dxfRW::processViewport");
    int code;
    DRW_Viewport vp;
    dxfCompound::Decoder decoder(vp);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!decoder.finish())
                return setError(DRW::BAD_CODE_PARSED);
            const auto state=dxfCompound::Decoder::observe(vp);
            DxfViewportPublicationScope publication(&reader->m_viewportPublication,{&vp,m_readingBlockEntities,state.host.present,state.host.coordinateMask});
            iface->addViewport(vp);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!decoder.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processPoint() {
    DRW_DBG("dxfRW::processPoint\n");
    int code;
    DRW_Point point;
    dxfCompound::Decoder decoder(point);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!decoder.finish())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addPoint(point);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!decoder.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processLine() {
    DRW_DBG("dxfRW::processLine\n");
    int code;
    DRW_Line line;
    dxfCompound::Decoder decoder(line);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!decoder.finish())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addLine(line);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!decoder.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::process3DLine() {
    DRW_DBG("dxfRW::process3DLine\n");
    int code;
    DRW_3DLine line;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            iface->add3DLine(line);
            return true;
        }

        if (!line.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processMLine() {
    DRW_DBG("dxfRW::processMLine\n");
    int code;
    DRW_MLine mline;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!mline.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            // MLINE group 2 is a semantic style name. The frozen parser
            // retains its raw getString() call, so normalize once at the
            // callback boundary using the active DXF code page.
            mline.styleName = reader->toUtf8String(mline.styleName, 2);
            iface->addMLine(&mline);
            return true;
        }
        if (!mline.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processUnderlay(const std::string& kind) {
    DRW_DBG("dxfRW::processUnderlay\n");
    int code;
    DRW_Underlay u;
    if (dxfKeywordEquals(kind, "DGNUNDERLAY")) u.kind = DRW_Underlay::DGN;
    else if (dxfKeywordEquals(kind, "DWFUNDERLAY")) u.kind = DRW_Underlay::DWF;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (applyExt)
                u.applyExtrusion();
            iface->addUnderlay(&u);
            return true;
        }
        if (!u.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processRay() {
    DRW_DBG("dxfRW::processRay\n");
    int code;
    DRW_Ray line;
    bool hasStartX = false;
    bool hasStartY = false;
    bool hasDirectionX = false;
    bool hasDirectionY = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasStartX || !hasStartY || !hasDirectionX || !hasDirectionY)
                return setError(DRW::BAD_CODE_PARSED);
            iface->addRay(line);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasStartX = hasStartX || code == 10;
        hasStartY = hasStartY || code == 20;
        hasDirectionX = hasDirectionX || code == 11;
        hasDirectionY = hasDirectionY || code == 21;

        if (!line.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processXline() {
    DRW_DBG("dxfRW::processXline\n");
    int code;
    DRW_Xline line;
    bool hasStartX = false;
    bool hasStartY = false;
    bool hasDirectionX = false;
    bool hasDirectionY = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasStartX || !hasStartY || !hasDirectionX || !hasDirectionY)
                return setError(DRW::BAD_CODE_PARSED);
            iface->addXline(line);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasStartX = hasStartX || code == 10;
        hasStartY = hasStartY || code == 20;
        hasDirectionX = hasDirectionX || code == 11;
        hasDirectionY = hasDirectionY || code == 21;

        if (!line.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processCircle() {
    DRW_DBG("dxfRW::processPoint\n");
    int code;
    DRW_Circle circle;
    bool hasCenterX = false;
    bool hasCenterY = false;
    bool hasRadius = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasCenterX || !hasCenterY || !hasRadius
                || !isValidDxfCircleGeometry(circle))
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                circle.applyExtrusion();
            iface->addCircle(circle);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasCenterX = hasCenterX || code == 10;
        hasCenterY = hasCenterY || code == 20;
        hasRadius = hasRadius || code == 40;

        if (!circle.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processArc() {
    DRW_DBG("dxfRW::processPoint\n");
    int code;
    DRW_Arc arc;
    bool hasCenterX = false;
    bool hasCenterY = false;
    bool hasRadius = false;
    bool hasStartAngle = false;
    bool hasEndAngle = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasCenterX || !hasCenterY || !hasRadius
                || !hasStartAngle || !hasEndAngle
                || !isValidDxfArcGeometry(arc))
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                arc.applyExtrusion();
            iface->addArc(arc);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasCenterX = hasCenterX || code == 10;
        hasCenterY = hasCenterY || code == 20;
        hasRadius = hasRadius || code == 40;
        hasStartAngle = hasStartAngle || code == 50;
        hasEndAngle = hasEndAngle || code == 51;

        if (!arc.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processInsert() {
    DRW_DBG("dxfRW::processInsert");
    int code;
    DRW_Insert insert;
    dxfCompound::Decoder decoder(insert);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (boundary == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!decoder.finish())
                return setError(DRW::BAD_CODE_PARSED);
            // Attribute flag (66=1) signals trailing ATTRIB entities; mirror
            // the POLYLINE/VERTEX/SEQEND pattern and gate on the next entity
            // name rather than the flag (some writers omit code 66). Retain
            // an explicitly present footer even for an empty attribute chain.
            if (dxfKeywordEquals(nextentity, "ATTRIB")) {
                if (!processAttrib(&insert))
                    return false;
                if (!dxfKeywordEquals(nextentity, "SEQEND"))
                    return setError(DRW::BAD_READ_ENTITIES);
            }
            if (dxfKeywordEquals(nextentity, "SEQEND")) {
                insert.seqEndEntity = std::make_shared<DRW_SeqEnd>();
                if (consumeEntityFooter(insert.seqEndEntity.get())
                        == DxfEntityBoundary::Error
                    || !acceptEntityCallbackBoundary())
                    return setError(DRW::BAD_READ_ENTITIES);
            } else if (!acceptEntityCallbackBoundary()) {
                return setError(DRW::BAD_READ_ENTITIES);
            }
            if (applyExt)
                insert.applyExtrusion();
            iface->addInsert(insert);
            return true;
        }

        if (!decoder.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processTable() {
    DRW_DBG("dxfRW::processTable");
    int code;
    DRW_Table table;
    dxfTable::Decoder decoder(table);
    auto* blockEvents=dynamic_cast<DxfBlockEventSink*>(iface);
    auto* sourceHandler = blockEvents?blockEvents->tableSourceHandler():dynamic_cast<DRW_DxfTableSourceHandler*>(iface);
    const bool captureSource = sourceHandler != nullptr
        && sourceHandler->wantsDxfTableSource();
    DRW_RawDxfObject raw;
    if (captureSource && !copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        decoder.beforeRecord(code);
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (boundary == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (dxfKeywordEquals(nextentity, "ATTRIB")) {
                if (!processAttrib(&table))
                    return false;
                if (!dxfKeywordEquals(nextentity, "SEQEND"))
                    return setError(DRW::BAD_READ_ENTITIES);
            }
            if (dxfKeywordEquals(nextentity, "SEQEND")) {
                table.seqEndEntity = std::make_shared<DRW_SeqEnd>();
                if (consumeEntityFooter(table.seqEndEntity.get())
                        == DxfEntityBoundary::Error
                    || !acceptEntityCallbackBoundary())
                    return setError(DRW::BAD_READ_ENTITIES);
            } else if (!acceptEntityCallbackBoundary()) {
                return setError(DRW::BAD_READ_ENTITIES);
            }
            decoder.finish();
            if (captureSource) {
                if (!validateCapturedRawDxfObject(
                        raw, binFile, reader->classifierProfile()))
                    return setError(DRW::BAD_CODE_PARSED);
                if(blockEvents) {
                    if(!blockEvents->stageTableSource(std::move(table),std::move(raw),*sourceHandler))
                        return setError(DRW::BAD_READ_ENTITIES);
                    return true;
                }
                const DRW_RawDxfObject original(std::move(raw));
                DxfTablePublicationScope publication(&reader->tablePublication(),{1u,&table,&original,false});
                sourceHandler->addDxfTableSource(table, original);
                reader->tablePublication().phase=2u;
                iface->addTable(table);
                return true;
            }
            iface->addTable(table);
            return true;
        }

        if (captureSource ? !captureAndParseRawDxfGroup(raw, code, table)
                          : !decoder.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processAttrib(DRW_Insert *insert) {
    DRW_DBG("dxfRW::processAttrib");
    int code;
    auto att = std::make_shared<DRW_Attrib>();
    dxfCompound::Decoder decoder(*att);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (boundary != DxfEntityBoundary::NextEntity)
                return setError(DRW::BAD_READ_ENTITIES);
            if (dxfKeywordEquals(nextentity, "SEQEND")) {
                if (!decoder.finish())
                    return setError(DRW::BAD_CODE_PARSED);
                if (applyExt)
                    att->applyExtrusion();
                insert->attlist.push_back(att);
                return true;  //found SEQEND, no more attribs, terminate
            }
            if (dxfKeywordEquals(nextentity, "ATTRIB")) {
                if (!decoder.finish())
                    return setError(DRW::BAD_CODE_PARSED);
                if (applyExt)
                    att->applyExtrusion();
                insert->attlist.push_back(att);
                att = std::make_shared<DRW_Attrib>(); //another attrib
                decoder.reset(*att);
                continue;
            }
            return setError(DRW::BAD_READ_ENTITIES);
        }

        if (!decoder.parseCode(code, reader)) { //members of att are reinitialized here
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processAttdef() {
    DRW_DBG("dxfRW::processAttdef");
    int code;
    DRW_Attdef attdef;
    dxfAttdef::Decoder decoder(attdef);
    auto* blockEvents=dynamic_cast<DxfBlockEventSink*>(iface);
    auto* sourceHandler=blockEvents?blockEvents->attdefSourceHandler()
        :dynamic_cast<DRW_DxfAttdefSourceHandler*>(iface);
    const bool captureSource=sourceHandler&&sourceHandler->wantsDxfAttdefSource();
    const DRW_DxfAttdefSourceContext context{applyExt,m_readingBlockEntities};
    DRW_RawDxfObject raw;
    if(captureSource&&!copyRawDxfCarrierName(raw,nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!decoder.finish(applyExt))
                return setError(DRW::BAD_CODE_PARSED);
            if(captureSource) {
                // Embedded/opaque group handles do not define the host row.
                raw.handle=attdef.handle;raw.parentHandle=attdef.parentHandle;
                if(!validateCapturedRawDxfObject(raw,binFile,reader->classifierProfile()))
                    return setError(DRW::BAD_CODE_PARSED);
                if(blockEvents) {
                    if(!blockEvents->stageAttdefSource(std::move(attdef),std::move(raw),context,*sourceHandler))
                        return setError(DRW::BAD_READ_ENTITIES);
                    return true;
                }
                sourceHandler->addDxfAttdefSource(attdef,raw,context);
            }
            iface->addAttDef(attdef);
            return true;
        }
        if(captureSource&&code==102) {
            auto& entity=decoder.applicationEntity();
            entity.clearParserCursor();
            if(!captureRawDxfApplicationGroup(raw,entity))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }
        if ((captureSource&&!captureRawGroup(raw,code,true))
            || !decoder.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processLWPolyline() {
    DRW_DBG("dxfRW::processLWPolyline");
    int code;
    DRW_LWPolyline pl;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!pl.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                pl.applyExtrusion();
            iface->addLWPolyline(pl);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!pl.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processPolyline() {
    DRW_DBG("dxfRW::processPolyline");
    int code;
    DRW_Polyline pl;
    dxfCompound::Decoder decoder(pl);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (boundary != DxfEntityBoundary::NextEntity
                || (!dxfKeywordEquals(nextentity, "VERTEX")
                    && !dxfKeywordEquals(nextentity, "SEQEND"))) {
                // POLYLINE owns a VERTEX...SEQEND chain.  A section or block
                // boundary before SEQEND is a truncated child sequence; do
                // not publish the parent with partial geometry.
                return setError(DRW::BAD_READ_ENTITIES);
            }
            // An empty linked sequence still owns its SEQEND. Do not invent a
            // vertex (or accept a section/block boundary in place of the footer).
            if (dxfKeywordEquals(nextentity, "VERTEX") && !processVertex(&pl))
                return false;
            if (!dxfKeywordEquals(nextentity, "SEQEND"))
                return setError(DRW::BAD_READ_ENTITIES);
            pl.seqEndEntity = std::make_shared<DRW_SeqEnd>();
            if (consumeEntityFooter(pl.seqEndEntity.get())
                    == DxfEntityBoundary::Error
                || !acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!decoder.finish())
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                pl.applyExtrusion();
            iface->addPolyline(pl);
            return true;
        }

        if (!decoder.parseCode(code, reader)) { //parseCode just initialize the members of pl
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processVertex(DRW_Polyline *pl) {
    DRW_DBG("dxfRW::processVertex");
    int code;
    auto v = std::make_shared<DRW_Vertex>();
    dxfCompound::Decoder decoder(*v);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if(0 == code)  {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (boundary != DxfEntityBoundary::NextEntity)
                return setError(DRW::BAD_READ_ENTITIES);
            // POLYFACE face locations are geometrically irrelevant; their
            // signed indices define the primitive. Tolerate omitted/partial
            // ignored coordinates consistently, including a face-first file.
            // Coordinate children retain the existing paired-X/Y read policy.
            if (!decoder.finish(pl))
                return setError(DRW::BAD_CODE_PARSED);
            if (dxfKeywordEquals(nextentity, "SEQEND")) {
                pl->appendVertex(v);
                return true;  //found SEQEND no more vertex, terminate
            }
            if (dxfKeywordEquals(nextentity, "VERTEX")){
                pl->appendVertex(v);
                v = std::make_shared<DRW_Vertex>(); //another vertex
                decoder.reset(*v);
                continue;
            }
            return setError(DRW::BAD_READ_ENTITIES);
        }

        if (!decoder.parseCode(code, reader)) { //the members of v are reinitialized here
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processTolerance() {
    DRW_DBG("dxfRW::processTolerance");
    int code;
    DRW_Tolerance tol;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            iface->addTolerance(tol);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!tol.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processText() {
    DRW_DBG("dxfRW::processText");
    int code;
    DRW_Text txt;
    bool hasText = false;
    bool hasInsertionX = false;
    bool hasInsertionY = false;
    bool hasHeight = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasText || !hasInsertionX || !hasInsertionY || !hasHeight)
                return setError(DRW::BAD_CODE_PARSED);
            if (applyExt)
                txt.applyExtrusion();
            iface->addText(txt);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasText = hasText || code == 1;
        hasInsertionX = hasInsertionX || code == 10;
        hasInsertionY = hasInsertionY || code == 20;
        hasHeight = hasHeight || code == 40;

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processMText() {
    DRW_DBG("dxfRW::processMText");
    int code;
    DRW_MText txt;
    bool hasText = false;
    bool hasInsertionX = false;
    bool hasInsertionY = false;
    bool hasHeight = false;
    // A legacy MTEXT column run reuses 48 (common linetype scale) and 50
    // (MTEXT rotation). Keep the ordered run outside the base MTEXT model.
    // Only the explicitly scoped, canonical order is decoded here.
    DRW_MTextLegacyColumns columns;
    std::shared_ptr<DRW_MTextLegacyColumns::Source> columnSource;
    bool inMTextSubclass = false, inEmbeddedObject = false, legacyColumns = false;
    bool sawSubclassMarker = false;
    bool preTypeColumnField = false;
    unsigned seenColumns = 0u;
    int remainingHeights = -1;
    constexpr unsigned requiredColumns = 0x3fu; // 75,76,78,79,48,49
    constexpr std::size_t maxColumnGroups = 4103u;
    const auto appendColumn = [&](int groupCode, double value) {
        if (!std::isfinite(value))
            return false;
        if (!columnSource) {
            columnSource = std::make_shared<DRW_MTextLegacyColumns::Source>();
            columnSource->retainedLease = std::make_shared<DxfReadRetainedLease>(reader->retainedByteBudget());
        }
        if (columnSource->groups.size() >= maxColumnGroups) return false;
        const std::size_t previous = sizeof(DRW_MTextLegacyColumns::Source)
            + columnSource->groups.size() * sizeof(DRW_MTextLegacyColumns::Group);
        if (!columnSource->retainedLease->resizeTo(previous + sizeof(DRW_MTextLegacyColumns::Group)))
            return false;
        try {
            columnSource->groups.push_back({groupCode, value});
        } catch (...) {
            (void)columnSource->retainedLease->resizeTo(previous);
            throw;
        }
        return true;
    };
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasText || !hasInsertionX || !hasInsertionY || !hasHeight)
                return setError(DRW::BAD_CODE_PARSED);
            if (legacyColumns && (remainingHeights > 0 || seenColumns != requiredColumns))
                return setError(DRW::BAD_CODE_PARSED);
            if (!txt.finalizeDxfColumnObject())
                return setError(DRW::BAD_CODE_PARSED);
            txt.updateAngle();
            if (legacyColumns) {
                columnSource->version = reader->getSourceVersion();
                columnSource->binary = reader->isBinary();
                columns.columnSource = std::move(columnSource);
                static_cast<DRW_MText&>(columns) = std::move(txt);
                iface->addMText(columns);
            } else {
                iface->addMText(txt);
            }
            return true;  //found new entity or ENDSEC, terminate
        }

        if (legacyColumns && remainingHeights > 0 && code != 50)
            return setError(DRW::BAD_CODE_PARSED);
        if (code == 100) {
            const auto marker = reader->getStringView();
            sawSubclassMarker = true;
            inMTextSubclass = marker == "AcDbMText";
        } else if (code == 101 && reader->getStringView() == "Embedded Object") {
            if (legacyColumns) return setError(DRW::BAD_CODE_PARSED);
            inEmbeddedObject = true;
        } else if (code >= 1000) {
            if (legacyColumns && remainingHeights > 0)
                return setError(DRW::BAD_CODE_PARSED);
            inMTextSubclass = false;
            inEmbeddedObject = false;
        }
        if (!inEmbeddedObject && inMTextSubclass && !legacyColumns
            && (code == 76 || code == 78 || code == 79 || code == 48 || code == 49))
            preTypeColumnField = true;
        if (!inEmbeddedObject && inMTextSubclass && code == 75 && !legacyColumns) {
            if (preTypeColumnField) return setError(DRW::BAD_CODE_PARSED);
            legacyColumns = true;
        }
        if (legacyColumns && !inEmbeddedObject && inMTextSubclass) {
            unsigned bit = 0u;
            if (code == 75) bit = 0x01u;
            else if (code == 76) bit = 0x02u;
            else if (code == 78) bit = 0x04u;
            else if (code == 79) bit = 0x08u;
            else if (code == 48) bit = 0x10u;
            else if (code == 49) bit = 0x20u;
            if (bit != 0u) {
                if ((seenColumns & bit) != 0u || remainingHeights >= 0)
                    return setError(DRW::BAD_CODE_PARSED);
                const double value = bit <= 0x08u ? static_cast<double>(reader->getInt32()) : reader->getDouble();
                if ((code == 75 && (value < 0 || value > 2))
                    || (code == 76 && (value < 0 || value > 4096))
                    || ((code == 78 || code == 79) && value != 0 && value != 1)
                    || !appendColumn(code, value)) return setError(DRW::BAD_CODE_PARSED);
                seenColumns |= bit;
                continue;
            }
            if (code == 50) {
                const double value = reader->getDouble();
                if (seenColumns != requiredColumns || !appendColumn(code, value))
                    return setError(DRW::BAD_CODE_PARSED);
                if (remainingHeights < 0) {
                    if (value < 1.0 || value > 4096.0 || std::floor(value) != value)
                        return setError(DRW::BAD_CODE_PARSED);
                    remainingHeights = static_cast<int>(value);
                } else if (remainingHeights == 0) {
                    return setError(DRW::BAD_CODE_PARSED);
                } else {
                    --remainingHeights;
                }
                continue;
            }
        } else if (!inEmbeddedObject && !sawSubclassMarker && code == 75) {
            return setError(DRW::BAD_CODE_PARSED);
        }

        hasText = hasText || code == 1 || code == 3;
        hasInsertionX = hasInsertionX || code == 10;
        hasInsertionY = hasInsertionY || code == 20;
        hasHeight = hasHeight || code == 40;

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processRText() {
    DRW_DBG("dxfRW::processRText");
    int code;
    DRW_RText txt;
    bool hasText = false;
    bool hasInsertionX = false;
    bool hasInsertionY = false;
    bool hasHeight = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hasText || !hasInsertionX || !hasInsertionY || !hasHeight)
                return setError(DRW::BAD_CODE_PARSED);
            iface->addText(txt);
            return true;  //found new entity or ENDSEC, terminate
        }

        hasText = hasText || code == 1;
        hasInsertionX = hasInsertionX || code == 10;
        hasInsertionY = hasInsertionY || code == 20;
        hasHeight = hasHeight || code == 40;

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processCamera() {
    DRW_DBG("dxfRW::processCamera");
    int code;
    DRW_Camera camera;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            iface->addCamera(camera);
            return true;
        }
        if (!camera.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processLight() {
    DRW_DBG("dxfRW::processLight");
    int code;
    DRW_Light light;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            iface->addLight(light);
            return true;
        }
        if (!light.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processGeoPositionMarker() {
    DRW_DBG("dxfRW::processGeoPositionMarker");
    int code;
    DRW_GeoPositionMarker marker;
    DRW_RawDxfObject raw;
    bool readingEmbeddedMText = false;
    bool embeddedBaseXSeen = false;
    bool embeddedBaseYSeen = false;
    bool embeddedHeightSeen = false;
    bool embeddedTextSeen = false;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (marker.m_enableFrameText != (marker.mtext != nullptr)
                || (marker.mtext != nullptr
                    && (!embeddedBaseXSeen || !embeddedBaseYSeen
                        || !embeddedHeightSeen || !embeddedTextSeen)))
                return setError(DRW::BAD_CODE_PARSED);
            if (marker.mtext != nullptr)
                marker.mtext->updateAngle();
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            marker.handle = raw.handle;
            marker.parentHandle = raw.parentHandle;
            iface->addGeoPositionMarker(marker);
            iface->addRawDxfEntity(raw);
            return true;
        }

        if (code == 101 && reader->getStringView() == "Embedded Object") {
            if (readingEmbeddedMText || marker.mtext != nullptr
                || !captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            try {
                marker.mtext = std::make_unique<DRW_MText>();
            } catch (...) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            marker.mtext->m_dxfOrientationScope.mode =
                DRW_MText::DxfOrientationScope::Mode::EmbeddedAttributeMText;
            readingEmbeddedMText = true;
            continue;
        }

        // Embedded MTEXT uses ordinary entity group codes after its 101
        // marker. XDATA is the outer GEO marker tail in the supported profile;
        // the complete source record remains available for raw replay.
        if (readingEmbeddedMText
            && ((code == 100
                 && reader->getStringView() == "AcDbGeoPositionMarker")
                || code >= 1000))
            readingEmbeddedMText = false;
        if (readingEmbeddedMText) {
            if (!captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            switch (code) {
            case 10:
                if (embeddedBaseXSeen)
                    return setError(DRW::BAD_CODE_PARSED);
                embeddedBaseXSeen = true;
                break;
            case 20:
                if (embeddedBaseYSeen)
                    return setError(DRW::BAD_CODE_PARSED);
                embeddedBaseYSeen = true;
                break;
            case 40:
                if (embeddedHeightSeen)
                    return setError(DRW::BAD_CODE_PARSED);
                embeddedHeightSeen = true;
                break;
            case 1:
            case 3:
                embeddedTextSeen = true;
                break;
            default:
                break;
            }
            if (!marker.mtext->parseCode(code, reader))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }

        if (code == 102) {
            if (!captureRawDxfApplicationGroup(raw, marker))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }
        if (!captureRawGroup(raw, code, /*validateHandles=*/true)
            || raw.groups.empty()
            || !marker.parseDxfVariant(raw.groups.back())) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processSectionObject() {
    DRW_DBG("dxfRW::processSectionObject");
    int code;
    DRW_SectionObject section;
    DRW_RawDxfObject raw;
    bool inSectionBody = false;
    bool hasRawOnlyColor = false;
    struct VertexCursor {
        std::size_t count = 0u;
        int expected = 0;
        unsigned mask = 0u;
        bool countSeen = false;
    } vertices, backVertices;
    const auto complete = [](const VertexCursor& cursor) {
        return (cursor.mask == 0u || (cursor.mask & 2u) != 0u)
            && (!cursor.countSeen
                || cursor.count == static_cast<std::size_t>(cursor.expected));
    };
    const auto coordinate = [this](VertexCursor& cursor, unsigned component) {
        if (!std::isfinite(reader->getDouble()))
            return false;
        if (component == 1u) {
            if ((cursor.mask != 0u && (cursor.mask & 2u) == 0u)
                || cursor.count >= DRW_SectionObject::kMaxVertices)
                return false;
            ++cursor.count;
            cursor.mask = 1u;
            return true;
        }
        if ((cursor.mask & 1u) == 0u || (cursor.mask & component) != 0u)
            return false;
        cursor.mask |= component;
        return true;
    };
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!complete(vertices) || !complete(backVertices)
                || section.m_verts.size() != vertices.count
                || section.m_blVerts.size() != backVertices.count
                || section.m_verts.size() > DRW_SectionObject::kMaxVertices
                || section.m_blVerts.size() > DRW_SectionObject::kMaxVertices)
                return setError(DRW::BAD_CODE_PARSED);
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            if (hasRawOnlyColor) {
                const auto* policy = dynamic_cast<const DRW_DxfSectionObjectRaw411Policy*>(iface);
                if (policy == nullptr || !policy->wantsDxfSectionObjectRaw411Only()) {
                    recordOperationDiagnostic(
                        DRW::OperationPhase::Entities,
                        DRW::OperationCause::ValidationFailure,
                        "sectionobject-411-raw-only",
                        "SECTIONOBJECT group 411 requires the explicit raw-only callback policy; its typed color projection is incomplete",
                        0, false, section.handle, section.handle != DRW::NoHandle);
                    return setError(DRW::BAD_CODE_PARSED);
                }
                iface->addRawDxfEntity(raw);
                return true;
            }
            iface->addSectionObject(section);
            iface->addRawDxfEntity(raw);
            return true;
        }
        if (code == 100)
            inSectionBody = reader->getStringView() == "AcDbSection";
        if (code == 411 && inSectionBody)
            hasRawOnlyColor = true;
        if (inSectionBody && (code == 92 || code == 93)) {
            VertexCursor& cursor = code == 92 ? vertices : backVertices;
            const int count = reader->getInt32();
            if (cursor.countSeen || count < 0
                || static_cast<std::size_t>(count) > DRW_SectionObject::kMaxVertices
                || !captureRawGroup(raw, code, /*validateHandles=*/true))
                return setError(DRW::BAD_CODE_PARSED);
            cursor.expected = count;
            cursor.countSeen = true;
            continue;
        }
        if (inSectionBody) {
            VertexCursor* cursor = nullptr;
            unsigned component = 0u;
            if (code == 11 || code == 21 || code == 31) {
                cursor = &vertices;
                component = code == 11 ? 1u : code == 21 ? 2u : 4u;
            } else if (code == 12 || code == 22 || code == 32) {
                cursor = &backVertices;
                component = code == 12 ? 1u : code == 22 ? 2u : 4u;
            }
            if (cursor != nullptr && !coordinate(*cursor, component))
                return setError(DRW::BAD_CODE_PARSED);
        }
        if (!captureAndParseRawDxfGroup(raw, code, section))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processArcAlignedText() {
    DRW_DBG("dxfRW::processArcAlignedText");
    int code;
    DRW_ArcAlignedText txt;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            txt.applyArcApproximation();
            iface->addText(txt);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!txt.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processHatch() {
    DRW_DBG("dxfRW::processHatch");
    int code;
    DRW_Hatch hatch;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!hatch.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addHatch(&hatch);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!hatch.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
}
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processSpline() {
    DRW_DBG("dxfRW::processSpline");
    int code;
    DRW_Spline sp;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!sp.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addSpline(&sp);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!sp.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
}
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processHelix() {
    DRW_DBG("dxfRW::processHelix");
    int code;
    DRW_Helix helix;
    bool hasHelixSubclass = false;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            // The spline base data cannot establish an AcDbHelix record.
            if (!hasHelixSubclass || !helix.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addHelix(&helix);
            return true;
        }

        if (code == 100 && reader->getStringView() == "AcDbHelix")
            hasHelixSubclass = true;
        if (!helix.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processImage() {
    DRW_DBG("dxfRW::processImage");
    int code;
    DRW_Image img;
    auto* blockEvents = dynamic_cast<DxfBlockEventSink*>(iface);
    auto* sourceHandler = blockEvents ? blockEvents->rasterSourceHandler()
                                      : dynamic_cast<DRW_DxfRasterSourceHandler*>(iface);
    const bool captureSource = sourceHandler && sourceHandler->wantsDxfImageSource();
    DRW_RawDxfObject raw;
    if (captureSource && !copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            img.markIncompleteDxfClipBoundary();
            if (captureSource) {
                if (blockEvents) {
                    if (!blockEvents->stageImageSource(std::move(img),std::move(raw),*sourceHandler))
                        return setError(DRW::BAD_READ_ENTITIES);
                    return true;
                }
                try {
                    const DRW_Image original(img);
                    iface->addImage(&img);
                    sourceHandler->addDxfImageSource(original, raw);
                } catch (...) {
                    return setError(DRW::BAD_READ_ENTITIES);
                }
            } else {
                iface->addImage(&img);
            }
            return true;  //found new entity or ENDSEC, terminate
        }

        if (captureSource ? !captureAndParseRawDxfGroup(raw, code, img)
                          : !img.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processMultiLeader() {
    DRW_DBG("dxfRW::processMultiLeader");
    int code;
    DRW_MLeader e;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!e.isDxfContextClosed())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addMLeader(&e);
            return true;
        }
        if (!e.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processWipeout() {
    DRW_DBG("dxfRW::processWipeout");
    int code;
    DRW_Wipeout wipeout;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!wipeout.hasValidBoundary()) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            iface->addWipeout(&wipeout);
            return true;
        }

        if (!wipeout.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processPointCloud() {
    DRW_DBG("dxfRW::processPointCloud");
    int code;
    DRW_PointCloud pc;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!pc.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addPointCloud(&pc);
            return true;
        }

        if (!pc.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processPointCloudEx() {
    DRW_DBG("dxfRW::processPointCloudEx");
    int code;
    DRW_PointCloudEx pce;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!pce.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addPointCloudEx(&pce);
            return true;
        }

        if (!pce.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processNavisworksModel() {
    DRW_DBG("dxfRW::processNavisworksModel");
    int code;
    DRW_NavisworksModel model;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!model.finalizeDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addNavisworksModel(&model);
            return true;
        }
        if (!model.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processSurface() {
    DRW_DBG("dxfRW::processSurface");
    int code;
    std::unique_ptr<DRW_Surface> surf;
    if (dxfKeywordEquals(nextentity, "PLANESURFACE")) {
        surf = std::make_unique<DRW_PlaneSurface>();
    } else if (dxfKeywordEquals(nextentity, "EXTRUDEDSURFACE")) {
        surf = std::make_unique<DRW_ExtrudedSurface>();
    } else if (dxfKeywordEquals(nextentity, "REVOLVEDSURFACE")) {
        surf = std::make_unique<DRW_RevolvedSurface>();
    } else if (dxfKeywordEquals(nextentity, "SWEPTSURFACE")) {
        surf = std::make_unique<DRW_SweptSurface>();
    } else if (dxfKeywordEquals(nextentity, "LOFTEDSURFACE")) {
        surf = std::make_unique<DRW_LoftedSurface>();
    } else if (dxfKeywordEquals(nextentity, "NURBSURFACE")
               || dxfKeywordEquals(nextentity, "NURBSSURFACE")) {
        surf = std::make_unique<DRW_NurbsSurface>();
    } else {
        return setError(DRW::BAD_READ_ENTITIES);
    }

    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error) {
                return setError(DRW::BAD_READ_ENTITIES);
            }
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary()) {
                return setError(DRW::BAD_READ_ENTITIES);
            }
            if (!surf->finalizeDxf()) {
                return setError(DRW::BAD_CODE_PARSED);
            }
            iface->addSurface(surf.get());
            return true;
        }

        if (!surf->parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processModelerGeometry() {
    DRW_DBG("dxfRW::processModelerGeometry");
    int code;
    DRW::ETYPE type = DRW::UNKNOWN;
    if (dxfKeywordEquals(nextentity, "3DSOLID")) {
        type = DRW::E3DSOLID;
    } else if (dxfKeywordEquals(nextentity, "REGION")) {
        type = DRW::REGION;
    } else if (dxfKeywordEquals(nextentity, "BODY")) {
        type = DRW::BODY;
    } else {
        return setError(DRW::BAD_READ_ENTITIES);
    }

    DRW_ModelerGeometry geom(type);
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!geom.m_dxfPayloadChunks.empty()
                && (geom.m_dxfPayloadChunks.back().m_groupCode == 1
                    || geom.m_dxfPayloadChunks.back().m_groupCode == 3)) {
                if (geom.m_rawBytes.size()
                    >= DRW::kMaxDxfBinaryPayloadBytes)
                    return setError(DRW::BAD_CODE_PARSED);
                DxfReadRetainedLeaseCheckpoint retainedCheckpoint(
                    geom.m_dxfRetainedStringLease);
                if (!retainDxfReadBytes(
                        geom.m_dxfRetainedStringLease,
                        reader->retainedByteBudget(), 1u))
                    return setError(DRW::BAD_CODE_PARSED);
                try {
                    geom.m_rawBytes.push_back('\n');
                } catch (...) {
                    return setError(DRW::BAD_CODE_PARSED);
                }
                retainedCheckpoint.commit();
            }
            iface->addModelerGeometry(std::move(geom));
            return true;
        }

        if (!geom.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processMPolygon() {
    DRW_DBG("dxfRW::processMPolygon");
    int code;
    DRW_MPolygon poly;
    // Group 71 is MPOLYGON's solid-fill flag. When it is absent, use the
    // pattern-fill default; leave the general HATCH and DWG defaults intact.
    poly.solid = 0;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!poly.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addMPolygon(&poly);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!poly.parseCode(code, reader)) {
            return setError(DRW::BAD_CODE_PARSED);
}
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

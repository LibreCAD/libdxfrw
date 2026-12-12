// SPDX-License-Identifier: GPL-2.0-or-later
#line 2139 "tests/dwg_entity_table_ref_diagnostic_tests.cpp"
namespace {
bool oldArcTrueColorControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](int rgb) {dxfRW reader(output.string().c_str());ColorArcReader sink;return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==rgb && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(int rgb:{0,0x336699}) {
  const auto source=directory/(rgb==0?"black-source.dxf":"rgb-source.dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nARC\n100\nAcDbEntity\n8\n0\n62\n3\n420\n"<<rgb<<"\n100\nAcDbCircle\n10\n1\n20\n2\n30\n3\n40\n4\n100\nAcDbArc\n50\n45\n51\n150\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=std::string(rgb==0?"black":"rgb")+(binary?"-binary-":"-ascii-");
   for(unsigned route=0;route<3u;++route) {
    dxfRW writer(output.string().c_str());ColorArcAuthor author(writer,route);
    for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
     author.selected()->color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,version,binary) || author.written || !preserved())return false;
     author.selected()->color24=-1;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(-1))return false;
     const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
     if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
    }
    author.selected()->color24=rgb;author.written=false;
    if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(rgb))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
    if(route==0u) {
     // The ARC writer still emits ARC if its public tag was changed; ensure
     // that tag mutation cannot bypass the selected truecolor refusal.
     author.arc.eType=DRW::LINE;author.arc.color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
     author.arc.eType=DRW::ARC;author.arc.color24=-1;author.written=false;
     if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(-1))return false;
    }
    if(route==2u) {
     // Preserve writeCircle's existing derived-subtype refusal, then retry
     // the same writer via its actual ARC entry point.
     author.route=3u;author.derived.color24=-1;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1018,binary) || author.written || !preserved())return false;
     author.route=2u;author.written=false;
     if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(-1))return false;
    }
   }
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* arc=dynamic_cast<DRW_Arc*>(data.mBlock->ent.front());
    if(!arc || arc->eType!=DRW::ARC || arc->color!=3 || arc->color24!=rgb)return false;
    if(!seed() || adapter.fileExport(output.string(),version,binary,&data,false) || !preserved())return false;
    arc->color24=-1;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(-1))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"adapter-"+rev+"-corrected.dxf"))return false;
   }
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1018,binary,&data,false) || !check(rgb))return false;
   if(!copy(prefix+"adapter-r2004.dxf"))return false;
   // LINE now has its own truecolor refusal; ARC coverage retains its retry.
   dxfRW other(output.string().c_str());R12LineAuthor line(other);line.line.color24=rgb;
   if(!seed() || other.write(&line,DRW::AC1014,binary) || line.written || !preserved())return false;
   line.line.color24=-1;line.written=false;
   if(!other.write(&line,DRW::AC1014,binary) || !line.written)return false;
  }
 }
 return true;
}
}

namespace {
class CustomVisibilityText final : public DRW_Text {};
class VisibilityTextAuthor final : public LC3CompatCheck {
public:
 VisibilityTextAuthor(dxfRW& writer,unsigned mode):output(writer),route(mode) {
  for(auto* value:{&text,static_cast<DRW_Text*>(&derived)}) {
   value->basePoint={1.,2.,0.};value->height=2.5;value->text="HIDDEN";
  }
 }
 DRW_Text* selected() {return route>=3u ? static_cast<DRW_Text*>(&derived) : &text;}
 void writeEntities() override {
  if(route==1u || route==4u) {DRW_Line* base=selected();written=output.writeLine(base);}
  else if(route==2u || route==5u) {DRW_Point* base=selected();written=output.writePoint(base);}
  else written=output.writeText(selected());
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Text text;CustomVisibilityText derived;bool written=false;
};
class VisibilityTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;visible=value.visible;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5;
 }
 unsigned count=0;bool visible=false,geometry=false;
};
bool r12TextVisibilityControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](bool visible) {dxfRW reader(output.string().c_str());VisibilityTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.visible==visible && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const auto source=directory/"source.dxf";
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
  "0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n60\n1\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());VisibilityTextAuthor author(writer,route);
   author.selected()->visible=false;author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return false;
   author.selected()->visible=true;author.written=false;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(true))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r12-corrected.dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015})for(bool visible:{false,true}) {
    author.selected()->visible=visible;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(visible))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+(visible?"visible.dxf":"hidden.dxf")))return false;
   }
   if(route==0u) {
    // Preserve writeText's existing public-tag mismatch refusal and retry.
    author.text.eType=DRW::LINE;author.text.visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.text.eType=DRW::TEXT;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(true))return false;
   }
   if(route==3u) {
    // The existing inherited LINE dispatch rejects further-derived TEXT;
    // preserve that behavior and retry the same writer via writeText.
    author.route=4u;author.derived.visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.route=3u;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(true))return false;
   }
  }
  dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
  auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT || text->visible)return false;
  if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved())return false;
  text->visible=true;
  if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(true))return false;
  if(!copy(prefix+"adapter-r12-corrected.dxf"))return false;
  for(auto version:{DRW::AC1014,DRW::AC1015})for(bool visible:{false,true}) {
   text->visible=visible;if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(visible))return false;
   if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+(visible?"visible.dxf":"hidden.dxf")))return false;
  }
  // A default CIRCLE remains writable under the separate CIRCLE policy.
  dxfRW other(output.string().c_str());R12CircleAuthor circle(other);circle.circle.ltypeScale=1.;circle.circle.visible=true;
  if(!other.write(&circle,DRW::AC1009,binary) || !circle.written)return false;
 }
 return true;
}
}

namespace {
// Compare every public scalar/string and coordinate modeled by these TEXT
// samples; sidecar containers must be empty both before and after refusal.
bool sameScaleTextCallerState(const DRW_Text& a,const DRW_Text& b) {
 const auto coord=[](const DRW_Coord& x,const DRW_Coord& y) {return x.x==y.x && x.y==y.y && x.z==y.z;};
 const auto handle=[](const dwgHandle& x,const dwgHandle& y) {return x.code==y.code && x.size==y.size && x.rawCode==y.rawCode && x.ref==y.ref && x.ref64==y.ref64;};
 return a.eType==b.eType && a.handle==b.handle && a.parentHandle==b.parentHandle
  && a.space==b.space && a.layer==b.layer && a.lineType==b.lineType && a.material==b.material
  && a.color==b.color && a.lWeight==b.lWeight && a.ltypeScale==b.ltypeScale && a.visible==b.visible
  && a.numProxyGraph==b.numProxyGraph && a.proxyGraphics==b.proxyGraphics
  && a.color24==b.color24 && a.colorName==b.colorName && a.transparency==b.transparency
  && a.plotStyle==b.plotStyle && a.shadow==b.shadow && a.shadowHandle==b.shadowHandle
  && a.fullVisualStyleHandle==b.fullVisualStyleHandle && a.faceVisualStyleHandle==b.faceVisualStyleHandle
  && a.edgeVisualStyleHandle==b.edgeVisualStyleHandle && a.xDictHandle==b.xDictHandle
  && a.hasDataStorageRecord==b.hasDataStorageRecord && a.dataStorageHandle==b.dataStorageHandle
  && a.dataStorageHandleKey==b.dataStorageHandleKey && a.dataStorageData==b.dataStorageData
  && a.dataStorageSegmentIndex==b.dataStorageSegmentIndex && a.dataStorageSchemaIndex==b.dataStorageSchemaIndex
  && a.hasDataStoragePayloadMarker==b.hasDataStoragePayloadMarker
  && a.dataStoragePayloadMarkerOffset==b.dataStoragePayloadMarkerOffset
  && a.dataStoragePayloadMarkerLength==b.dataStoragePayloadMarkerLength
  && a.dataStoragePayloadMarkerSection==b.dataStoragePayloadMarkerSection
  && a.hasDataStorageBinaryData()==b.hasDataStorageBinaryData() && a.haveExtrusion==b.haveExtrusion
  && a.dwgReactorCount()==b.dwgReactorCount() && a.dwgXDictionaryFlag()==b.dwgXDictionaryFlag()
  && a.hasDwgCommonLinkTail()==b.hasDwgCommonLinkTail() && a.dwgLayerHandle()==b.dwgLayerHandle()
  && a.dwgLayerHandle64()==b.dwgLayerHandle64() && a.dwgLayerHandleRole()==b.dwgLayerHandleRole()
  && a.dwgLinetypeHandle()==b.dwgLinetypeHandle() && a.hasDwgAcDbColorHandle()==b.hasDwgAcDbColorHandle()
  && a.dwgAcDbColorHandle()==b.dwgAcDbColorHandle() && coord(a.basePoint,b.basePoint)
  && coord(a.secPoint,b.secPoint) && coord(a.extPoint,b.extPoint)
  && a.thickness==b.thickness && a.xAxisAngle==b.xAxisAngle && a.height==b.height
  && a.text==b.text && a.angle==b.angle && a.widthscale==b.widthscale && a.oblique==b.oblique
  && a.style==b.style && a.textgen==b.textgen && a.alignH==b.alignH && a.alignV==b.alignV
  && handle(a.styleH,b.styleH) && a.appData.empty() && b.appData.empty()
  && a.extData.empty() && b.extData.empty() && a.reactorHandles.empty() && b.reactorHandles.empty()
  && a.pendingAppIdResolutions.empty() && b.pendingAppIdResolutions.empty()
  && a.pendingLayerRefResolutions.empty() && b.pendingLayerRefResolutions.empty();
}
class ScaleTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;scale=value.ltypeScale;visible=value.visible;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5;
 }
 unsigned count=0;double scale=0.;bool visible=false,geometry=false;
};
bool r12TextLinetypeScaleControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale) {dxfRW reader(output.string().c_str());ScaleTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.visible && sink.geometry && sink.scale==scale;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
  "0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n48\n2.5\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) for(bool lossless:{false,true}) {
  const std::string prefix=std::string(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());
   if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   text->ltypeScale=2.5;author.written=false;const DRW_Text original=*text;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || !sameScaleTextCallerState(*text,original)) return false;
   text->ltypeScale=1.;author.written=false;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r12-corrected.dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    text->ltypeScale=2.5;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(2.5))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14.dxf":"-r2000.dxf")))return false;
   }
   if(route==0u) {
    text->eType=DRW::LINE;text->ltypeScale=1.;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return false;
    text->eType=DRW::TEXT;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.))return false;
    // Preserve the separate pre-existing invisibility refusal and retry.
    text->visible=false;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return false;
    text->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.))return false;
   }
   if(route==3u) {
    // Further-derived TEXT is rejected through LINE/POINT, even at scale 1.
    text->ltypeScale=1.;author.route=4u;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.route=3u;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(1.))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());
   if(!text || text->eType!=DRW::TEXT || !text->visible || text->ltypeScale!=2.5)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const DRW_Text original=*text;
   if(!seed() || write(DRW::AC1009) || !preserved() || !sameScaleTextCallerState(*text,original))return false;
   text->ltypeScale=1.;if(!write(DRW::AC1009) || !check(1.))return false;
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   if(!copy(adapterPrefix+"r12-corrected.dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    text->ltypeScale=2.5;if(!write(version) || !check(2.5))return false;
    if(!copy(adapterPrefix+(version==DRW::AC1014?"r14.dxf":"r2000.dxf")))return false;
   }
  }
 }
 return true;
}

class ColorNameTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;name=value.colorName;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5 && value.style=="STANDARD";
 }
 unsigned count=0;std::string name;bool geometry=false;
};
bool oldTextColorNameControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](const std::string& name) {dxfRW reader(output.string().c_str());ColorNameTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.geometry && sink.name==name;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const std::string name="ExampleBook$Amber";
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
  "0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n430\nExampleBook$Amber\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) for(bool lossless:{false,true}) {
  const std::string prefix=std::string(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    text->colorName=name;author.written=false;const DRW_Text before=*text;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
       || !sameScaleTextCallerState(*text,before)
       || writer.leftOut().count("TEXT (color name is not preserved by this DXF writer)")!=1u)return false;
    text->colorName.clear();author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(""))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
   }
   text->colorName=name;author.written=false;
   if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(name))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
   if(route==0u) {
    text->colorName=name;text->visible=false;text->ltypeScale=2.5;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || !preserved()
       || writer.leftOut().count("TEXT (visibility is not preserved by this DXF writer)")!=1u)return false;
    text->visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || !preserved()
       || writer.leftOut().count("TEXT (linetype scale is not preserved by this DXF writer)")!=1u)return false;
    text->ltypeScale=1.;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || !preserved()
       || writer.leftOut().count("TEXT (color name is not preserved by this DXF writer)")!=1u)return false;
    text->colorName.clear();author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(""))return false;
    text->eType=DRW::LINE;text->colorName=name;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    text->eType=DRW::TEXT;text->colorName.clear();author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(""))return false;
   }
   if(route==3u) for(unsigned baseRoute:{4u,5u}) {
    text->colorName.clear();author.route=baseRoute;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved())return false;
    author.route=3u;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(""))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT || text->colorName!=name)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    text->colorName=name;const DRW_Text before=*text;
    if(!seed() || write(version) || !preserved() || !sameScaleTextCallerState(*text,before))return false;
    text->colorName.clear();if(!write(version) || !check(""))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(adapterPrefix+rev+"-corrected.dxf"))return false;
   }
   text->colorName=name;if(!write(DRW::AC1018) || !check(name))return false;
   if(!copy(adapterPrefix+"r2004.dxf"))return false;
  }
 }
 return true;
}

class AppearanceTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count; color24=value.color24; transparency=value.transparency; weight=value.lWeight;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5 && value.style=="STANDARD";
 }
 unsigned count=0;int color24=-1,transparency=DRW::Opaque;
 DRW_LW_Conv::lineWidth weight=DRW_LW_Conv::widthByLayer;bool geometry=false;
};
bool legacyTextAppearanceControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const auto set=[](DRW_Text& text,unsigned field,bool enabled) {
  if(field==0u)text.color24=enabled?0x1276ab:-1;
  if(field==1u)text.transparency=enabled?0x03000080:DRW::Opaque;
  if(field==2u)text.lWeight=enabled?DRW_LW_Conv::width07:DRW_LW_Conv::widthByLayer;
 };
 const auto check=[&](unsigned field,bool enabled) {
  dxfRW reader(output.string().c_str());AppearanceTextReader sink;
  if(!reader.read(&sink,false) || sink.count!=1u || !sink.geometry)return false;
  return field==0u?sink.color24==(enabled?0x1276ab:-1):field==1u?sink.transparency==(enabled?0x03000080:DRW::Opaque):sink.weight==(enabled?DRW_LW_Conv::width07:DRW_LW_Conv::widthByLayer);
 };
 const char* reasons[]={"TEXT (truecolor is not preserved by this DXF writer)","TEXT (explicit transparency is not retained for this DXF target)","TEXT (lineweight is not preserved by this DXF writer)"};
 for(unsigned field=0;field<3u;++field) for(bool binary:{false,true}) for(bool lossless:{false,true}) {
  const std::string prefix=std::to_string(field)+"-"+(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n";
   if(field==0u)f<<"420\n1210027\n";else if(field==1u)f<<"440\n33554560\n";else f<<"370\n25\n";
   f<<"100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    set(*text,field,true);author.written=false;const DRW_Text before=*text;const bool reject=field!=2u || version!=DRW::AC1015;
    if(!seed())return false;
    const bool ok=writer.write(&author,version,binary);
    if(reject) {
     if(ok || author.written || !preserved() || !sameScaleTextCallerState(*text,before) || writer.leftOut().count(reasons[field])!=1u)return false;
     set(*text,field,false);author.written=false;if(!writer.write(&author,version,binary) || !author.written || !check(field,false))return false;
    } else if(!ok || !author.written || !check(field,true))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+".dxf"))return false;
   }
   set(*text,field,true);author.written=false;if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(field,true))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
   if(route==0u) {
    text->eType=DRW::LINE;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("TEXT (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    text->eType=DRW::TEXT;set(*text,field,false);author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(field,false))return false;
   }
   if(route==3u) for(unsigned baseRoute:{4u,5u}) {
    set(*text,field,true);author.route=baseRoute;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("LINE (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    author.route=3u;set(*text,field,false);author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(field,false))return false;
   }
   if(field==0u && route==0u) {
    text->visible=false;text->ltypeScale=2.5;text->colorName="ExampleBook$Amber";text->color24=0x1276ab;text->transparency=0x03000080;text->lWeight=DRW_LW_Conv::width07;
    const auto fails=[&](const char* reason) {author.written=false;const DRW_Text before=*text;return seed() && !writer.write(&author,DRW::AC1009,binary) && !author.written && preserved() && sameScaleTextCallerState(*text,before) && writer.leftOut().count(reason)==1u;};
    if(!fails("TEXT (visibility is not preserved by this DXF writer)"))return false;
    text->visible=true;
    if(!fails("TEXT (linetype scale is not preserved by this DXF writer)"))return false;
    text->ltypeScale=1.;
    if(!fails("TEXT (color name is not preserved by this DXF writer)"))return false;
    text->colorName.clear();
    if(!fails(reasons[0]))return false;
    text->color24=-1;
    if(!fails(reasons[1]))return false;
    text->transparency=DRW::Opaque;
    if(!fails(reasons[2]))return false;
    text->lWeight=DRW_LW_Conv::widthByLayer;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(0u,false))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    set(*text,field,true);const DRW_Text before=*text;const bool reject=field!=2u || version!=DRW::AC1015;
    if(!seed())return false;
    const bool ok=write(version);
    if(reject) {if(ok || !preserved() || !sameScaleTextCallerState(*text,before))return false;set(*text,field,false);if(!write(version) || !check(field,false))return false;}
    else if(!ok || !check(field,true))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";if(!copy(adapterPrefix+rev+".dxf"))return false;
   }
   set(*text,field,true);if(!write(DRW::AC1018) || !check(field,true) || !copy(adapterPrefix+"r2004.dxf"))return false;
  }
 }
 return true;
}

class ShadowTextReader final : public LC3CompatCheck {
public:
 void addText(const DRW_Text& value) override {
  ++count;shadow=value.shadow;
  geometry=value.text=="HIDDEN" && value.basePoint.x==1. && value.basePoint.y==2.
   && value.basePoint.z==0. && value.height==2.5 && value.style=="STANDARD";
 }
 unsigned count=0;DRW::ShadowMode shadow=DRW::CastAndReceieveShadows;bool geometry=false;
};
bool oldTextShadowControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return f && std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 const auto check=[&](DRW::ShadowMode expected) {dxfRW reader(output.string().c_str());ShadowTextReader sink;return reader.read(&sink,false) && sink.count==1u && sink.geometry && sink.shadow==expected;};
 for(auto mode:{DRW::CastShadows,DRW::ReceiveShadows,DRW::IgnoreShadows})for(bool binary:{false,true})for(bool lossless:{false,true}) {
  const std::string prefix=std::to_string(static_cast<int>(mode))+"-"+(binary?"binary-":"ascii-")+(lossless?"lossless-":"compatible-");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nTEXT\n100\nAcDbEntity\n8\n0\n284\n"<<static_cast<int>(mode)<<"\n100\nAcDbText\n10\n1\n20\n2\n30\n0\n40\n2.5\n1\nHIDDEN\n50\n0\n7\nSTANDARD\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());if(lossless)writer.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
   VisibilityTextAuthor author(writer,route);auto* text=author.selected();
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018}) {
    text->shadow=mode;author.written=false;const DRW_Text before=*text;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved() || !sameScaleTextCallerState(*text,before)
       || writer.leftOut().count("TEXT (shadow mode is not retained for this DXF target)")!=1u)return false;
    text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":version==DRW::AC1015?"r2000":"r2004";
    if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+".dxf"))return false;
   }
   text->shadow=mode;author.written=false;if(!writer.write(&author,DRW::AC1021,binary) || !author.written || !check(mode))return false;
   if(!copy(prefix+"direct"+std::to_string(route)+"-r2007.dxf"))return false;
   if(route==0u) {
    text->eType=DRW::LINE;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("TEXT (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    text->eType=DRW::TEXT;text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
   }
   if(route==3u)for(unsigned baseRoute:{4u,5u}) {
    text->shadow=mode;author.route=baseRoute;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
       || writer.leftOut().count("LINE (runtime type and entity tag disagree or subtype is not supported)")!=1u)return false;
    author.route=3u;text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
   }
   if(route==0u && mode==DRW::CastShadows) {
    text->visible=false;text->ltypeScale=2.5;text->colorName="ExampleBook$Amber";text->color24=0x1276ab;text->transparency=0x03000080;text->lWeight=DRW_LW_Conv::width07;text->shadow=mode;
    const auto fails=[&](const char* reason) {author.written=false;const DRW_Text before=*text;return seed() && !writer.write(&author,DRW::AC1009,binary) && !author.written && preserved() && sameScaleTextCallerState(*text,before) && writer.leftOut().count(reason)==1u;};
    if(!fails("TEXT (visibility is not preserved by this DXF writer)"))return false;
    text->visible=true;
    if(!fails("TEXT (linetype scale is not preserved by this DXF writer)"))return false;
    text->ltypeScale=1.;
    if(!fails("TEXT (color name is not preserved by this DXF writer)"))return false;
    text->colorName.clear();
    if(!fails("TEXT (truecolor is not preserved by this DXF writer)"))return false;
    text->color24=-1;
    if(!fails("TEXT (explicit transparency is not retained for this DXF target)"))return false;
    text->transparency=DRW::Opaque;
    if(!fails("TEXT (lineweight is not preserved by this DXF writer)"))return false;
    text->lWeight=DRW_LW_Conv::widthByLayer;
    if(!fails("TEXT (shadow mode is not retained for this DXF target)"))return false;
    text->shadow=DRW::CastAndReceieveShadows;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(DRW::CastAndReceieveShadows))return false;
   }
  }
  for(bool strict:{false,true}) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* text=dynamic_cast<DRW_Text*>(data.mBlock->ent.front());if(!text || text->eType!=DRW::TEXT || text->shadow!=mode || text->shadowHandle!=0)return false;
   const auto textPolicy=lossless?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible;
   const auto sourcePolicy=strict?dx_dxfSourceTextPolicy::RequireValidSource:dx_dxfSourceTextPolicy::Compatible;
   const auto proxyPolicy=strict?dx_dxfProxyGraphicsPolicy::FailIfNotPreserved:dx_dxfProxyGraphicsPolicy::Compatible;
   const auto completeness=strict?dx_dwgReadCompletenessPolicy::RequireComplete:dx_dwgReadCompletenessPolicy::Legacy;
   const auto write=[&](DRW::Version version) {return adapter.fileExport(output.string(),version,binary,&data,false,strict,sourcePolicy,textPolicy,proxyPolicy,completeness);};
   const std::string adapterPrefix=prefix+(strict?"adapter-strict-":"adapter-compatible-");
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018}) {
    text->shadow=mode;const DRW_Text before=*text;
    if(!seed() || write(version) || !preserved() || !sameScaleTextCallerState(*text,before))return false;
    text->shadow=DRW::CastAndReceieveShadows;if(!write(version) || !check(DRW::CastAndReceieveShadows))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":version==DRW::AC1015?"r2000":"r2004";
    if(!copy(adapterPrefix+rev+".dxf"))return false;
   }
   text->shadow=mode;if(!write(DRW::AC1021) || !check(mode) || !copy(adapterPrefix+"r2007.dxf"))return false;
  }
 }
 return true;
}

}

namespace {
class CustomColorPoint final : public DRW_Point {};
class ColorPointAuthor final : public LC3CompatCheck {
public:
 ColorPointAuthor(dxfRW& writer,unsigned mode):output(writer),route(mode) {
  for(auto* p:{&point,static_cast<DRW_Point*>(&derived)}) {p->basePoint={1.,2.,3.};p->color=3;}
 }
 DRW_Point* selected() {return route==2u ? static_cast<DRW_Point*>(&derived) : &point;}
 void writeEntities() override {
  if(route==1u) {DRW_Entity* base=selected();written=output.writePoint(dynamic_cast<DRW_Point*>(base));}
  else written=output.writePoint(selected());
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Point point;CustomColorPoint derived;bool written=false;
};
class ColorPointReader final : public LC3CompatCheck {
public:
 void addPoint(const DRW_Point& point) override {
  ++count;color=point.color;rgb=point.color24;
  geometry=point.basePoint.x==1. && point.basePoint.y==2. && point.basePoint.z==3.;
 }
 unsigned count=0;int color=0,rgb=-2;bool geometry=false;
};
class PointLineDispatchAuthor final : public LC3CompatCheck {
public:
 explicit PointLineDispatchAuthor(dxfRW& writer):output(writer) {line.basePoint={1.,2.,0.};line.secPoint={3.,4.,0.};}
 void writeEntities() override {DRW_Point* base=&line;written=output.writePoint(base);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Line line;bool written=false;
};
bool oldPointTrueColorControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](int rgb) {dxfRW reader(output.string().c_str());ColorPointReader sink;return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==rgb && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(int rgb:{0,0x336699}) {
  const auto source=directory/(rgb==0?"black-source.dxf":"rgb-source.dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nPOINT\n100\nAcDbEntity\n8\n0\n62\n3\n420\n"<<rgb<<"\n100\nAcDbPoint\n10\n1\n20\n2\n30\n3\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=std::string(rgb==0?"black":"rgb")+(binary?"-binary-":"-ascii-");
   for(unsigned route=0;route<3u;++route) {
    dxfRW writer(output.string().c_str());ColorPointAuthor author(writer,route);
    for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
     author.selected()->color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,version,binary) || author.written || !preserved())return false;
     author.selected()->color24=-1;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(-1))return false;
     const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
     if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
    }
    author.selected()->color24=rgb;author.written=false;
    if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(rgb))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
    if(route==0u) {
     // Preserve the existing public-tag mismatch refusal and corrected retry.
     author.point.eType=DRW::ARC;author.point.color24=-1;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1018,binary) || author.written || !preserved())return false;
     author.point.eType=DRW::POINT;author.written=false;
     if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(-1))return false;
    }
   }
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* point=dynamic_cast<DRW_Point*>(data.mBlock->ent.front());
    if(!point || point->eType!=DRW::POINT || point->color!=3 || point->color24!=rgb)return false;
    if(!seed() || adapter.fileExport(output.string(),version,binary,&data,false) || !preserved())return false;
    point->color24=-1;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(-1))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"adapter-"+rev+"-corrected.dxf"))return false;
   }
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1018,binary,&data,false) || !check(rgb))return false;
   if(!copy(prefix+"adapter-r2004.dxf"))return false;
   // A LINE sent through its POINT base reaches LINE's truecolor refusal.
   dxfRW other(output.string().c_str());PointLineDispatchAuthor line(other);line.line.color24=rgb;
   if(!seed() || other.write(&line,DRW::AC1014,binary) || line.written || !preserved())return false;
   line.line.color24=-1;line.written=false;
   if(!other.write(&line,DRW::AC1014,binary) || !line.written)return false;
  }
 }
 return true;
}
}

namespace {
class CustomLossInsert final : public DRW_Insert {};
class InsertLossAuthor final : public LC3CompatCheck {
public:
 InsertLossAuthor(dxfRW& writer,unsigned selectedRoute):output(writer),route(selectedRoute) {
  for(auto* value:{&plain,static_cast<DRW_Insert*>(&derived)}) {
   value->name="INSERT_CONTROL";value->basePoint={10.,20.,30.};
   value->handle=0x320;auto attribute=std::make_shared<DRW_Attrib>();
   attribute->handle=0x321;attribute->tag="LABEL";attribute->text="VALUE";attribute->height=1.;
   value->attlist.push_back(attribute);value->seqEndEntity=std::make_shared<DRW_SeqEnd>();value->seqEndEntity->handle=0x322;
  }
 }
 DRW_Insert* selected() {return route>=2u?static_cast<DRW_Insert*>(&derived):&plain;}
 void writeBlockRecords() override {blockRecordWritten=output.writeBlockRecord("INSERT_CONTROL");}
 void writeBlocks() override {DRW_Block block;block.name="INSERT_CONTROL";blockWritten=output.writeBlock(&block) && output.writeBlockEnd();}
 void writeEntities() override {written=(route==1u || route==3u)?output.writePoint(selected()):output.writeInsert(selected());}
 bool finalizeDxfWrite() override {return written && blockWritten;}
 dxfRW& output;unsigned route;DRW_Insert plain;CustomLossInsert derived;bool written=false,blockWritten=false,blockRecordWritten=false;
};
class InsertLossReader final : public LC3CompatCheck {
public:
 void addInsert(const DRW_Insert& value) override {++count;scale=value.ltypeScale;visible=value.visible;geometry=value.name=="INSERT_CONTROL" && value.basePoint.x==10. && value.basePoint.y==20. && value.basePoint.z==30.;children=value.attlist.size()==1u && value.attlist.front() && value.attlist.front()->tag=="LABEL" && value.attlist.front()->text=="VALUE" && value.seqEndEntity!=nullptr;}
 unsigned count=0;double scale=0.;bool visible=false,geometry=false,children=false;
};
class TableAsInsertAuthor final : public LC3CompatCheck {
public:
 explicit TableAsInsertAuthor(dxfRW& writer):output(writer) {
  table.name="CONTROL";table.ltypeScale=2.5;table.visible=false;
 }
 void writeEntities() override {written=output.writeInsert(&table);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Table table;bool written=false;
};
bool r12InsertLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale,bool visible) {dxfRW reader(output.string().c_str());InsertLossReader sink;return reader.read(&sink,false) && sink.count==1u && sink.scale==scale && sink.visible==visible && sink.geometry && sink.children;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {const auto full=directory/"full-source.dxf";dxfRW writer(full.string().c_str());InsertLossAuthor author(writer,0u);
  if(!writer.write(&author,DRW::AC1015,false) || !author.written || !author.blockWritten)return false;
  std::ifstream input(full);std::ofstream stripped(source);std::string code,value;bool skip=false,section=false;stripped<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n";
  while(std::getline(input,code) && std::getline(input,value)) {
   const int group=std::stoi(code);
   if(group==0 && value=="SECTION") {section=true;continue;}
   if(section) {if(group!=2)return false;skip=value!="BLOCKS" && value!="ENTITIES";section=false;if(!skip)stripped<<"0\nSECTION\n2\n"<<value<<'\n';continue;}
   if(group==0 && value=="ENDSEC" && skip) {skip=false;continue;}
   if(!skip)stripped<<code<<'\n'<<value<<'\n';
  }
  if(!input.eof() || !stripped)return false;}

 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  // DRW_Table inherits DRW_Insert. Preserve its existing direct writeInsert
  // behavior; this is not a TABLE-fidelity qualification.
  {dxfRW tableWriter(output.string().c_str());TableAsInsertAuthor table(tableWriter);
   if(!tableWriter.write(&table,DRW::AC1009,binary) || !table.written)return false;}
  for(unsigned route=0;route<3u;++route) {
   dxfRW writer(output.string().c_str());InsertLossAuthor author(writer,route);auto* insert=author.selected();
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   if(!copy(prefix+"direct"+std::to_string(route)+"-r12-default.dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   for(unsigned mode=1u;mode<=3u;++mode) {
    insert->ltypeScale=(mode&1u)?2.5:1.;insert->visible=(mode&2u)==0u;author.written=false;
    const auto ih=insert->handle,ah=insert->attlist.front()->handle,sh=insert->seqEndEntity->handle;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
       || insert->handle!=ih || insert->attlist.front()->handle!=ah || insert->seqEndEntity->handle!=sh)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    insert->ltypeScale=1.;insert->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    if(!copy(prefix+"direct"+std::to_string(route)+"-r12-corrected-"+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   }
   if(route==1u) {
    insert->eType=DRW::POINT;insert->ltypeScale=1.;insert->visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved())return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    insert->eType=DRW::INSERT;author.written=false;
    if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   }
   if(route==2u) {
    // Preserve POINT's existing refusal for further-derived INSERTs, then
    // retry the same writer through the admitted direct INSERT entry.
    author.route=3u;insert->ltypeScale=1.;insert->visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved())return false;
    author.route=2u;author.written=false;
    if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(1.,true))return false;
   }
   for(auto version:{DRW::AC1014,DRW::AC1015})for(unsigned mode=0u;mode<=3u;++mode) {
    const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;
    insert->ltypeScale=scale;insert->visible=visible;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(scale,visible))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
    if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   }
  }
  dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  DRW_Insert* insert=nullptr;for(auto* entity:data.mBlock->ent)if(auto* value=dynamic_cast<DRW_Insert*>(entity)){if(insert)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);insert=value;}if(!insert)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  if(insert->attlist.size()!=1u || !insert->attlist.front() || !insert->seqEndEntity)return false;
  if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(1.,true))return false;
  if(!copy(prefix+"adapter-r12-default.dxf"))return false;
  for(unsigned mode=1u;mode<=3u;++mode) {
   insert->ltypeScale=(mode&1u)?2.5:1.;insert->visible=(mode&2u)==0u;
   const auto ih=insert->handle,ah=insert->attlist.front()->handle,sh=insert->seqEndEntity->handle;
   if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved()
      || insert->handle!=ih || insert->attlist.front()->handle!=ah || insert->seqEndEntity->handle!=sh)return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   insert->ltypeScale=1.;insert->visible=true;
   if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(1.,true))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   if(!copy(prefix+"adapter-r12-corrected-"+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  }
  for(auto version:{DRW::AC1014,DRW::AC1015})for(unsigned mode=0u;mode<=3u;++mode) {
   const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;insert->ltypeScale=scale;insert->visible=visible;
   if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(scale,visible))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
   if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return (std::cerr << "INSERT control line " << __LINE__ << "\n",false);
  }
 }
 return true;
}
}

namespace {
class CustomColorLine final : public DRW_Line {};
class ColorLineAuthor final : public LC3CompatCheck {
public:
 ColorLineAuthor(dxfRW& writer,unsigned mode):output(writer),route(mode) {
  for(auto* line:{&plain,static_cast<DRW_Line*>(&derived)}) {
   line->basePoint={1.,2.,3.};line->secPoint={4.,5.,6.};line->color=3;
  }
 }
 DRW_Line* selected() {return route>=2u?static_cast<DRW_Line*>(&derived):&plain;}
 void writeEntities() override {
  if(route==1u || route==3u) {DRW_Point* base=selected();written=output.writePoint(base);}
  else written=output.writeLine(selected());
 }
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Line plain;CustomColorLine derived;bool written=false;
};
class ColorLineReader final : public LC3CompatCheck {
public:
 void addLine(const DRW_Line& line) override {
  ++count;color=line.color;rgb=line.color24;name=line.colorName;
  geometry=line.basePoint.x==1. && line.basePoint.y==2. && line.basePoint.z==3.
   && line.secPoint.x==4. && line.secPoint.y==5. && line.secPoint.z==6.;
 }
 unsigned count=0;int color=0,rgb=-2;bool geometry=false;std::string name;
};
bool oldLineColorNameControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](const std::string& name) {dxfRW reader(output.string().c_str());ColorLineReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==-1 && sink.geometry && sink.name==name;};
 const auto same=[&](const DRW_Line& a,const DRW_Line& b) {
  const auto coord=[](const DRW_Coord& x,const DRW_Coord& y) {return x.x==y.x && x.y==y.y && x.z==y.z;};
  const auto& ap=a.proxyGraphicsProvenance();const auto& bp=b.proxyGraphicsProvenance();
  return a.eType==b.eType && a.handle==b.handle && a.parentHandle==b.parentHandle && a.space==b.space
   && a.layer==b.layer && a.lineType==b.lineType && a.material==b.material && a.color==b.color
   && a.lWeight==b.lWeight && a.ltypeScale==b.ltypeScale && a.visible==b.visible
   && a.numProxyGraph==b.numProxyGraph && a.proxyGraphics==b.proxyGraphics
   && ap.origin==bp.origin && ap.encoding==bp.encoding && ap.sourceVersion==bp.sourceVersion
   && ap.sourceCodePage==bp.sourceCodePage && ap.countCode==bp.countCode
   && ap.declaredByteCount==bp.declaredByteCount && ap.replayAuthorized==bp.replayAuthorized
   && ap.resourceIndicesRemappedForDxf==bp.resourceIndicesRemappedForDxf
   && a.color24==b.color24 && a.colorName==b.colorName && a.transparency==b.transparency
   && a.plotStyle==b.plotStyle && a.shadow==b.shadow && a.shadowHandle==b.shadowHandle
   && a.fullVisualStyleHandle==b.fullVisualStyleHandle && a.faceVisualStyleHandle==b.faceVisualStyleHandle
   && a.edgeVisualStyleHandle==b.edgeVisualStyleHandle && a.reactorHandles==b.reactorHandles
   && a.xDictHandle==b.xDictHandle && a.haveExtrusion==b.haveExtrusion
   && a.hasDataStorageRecord==b.hasDataStorageRecord && a.dataStorageHandle==b.dataStorageHandle
   && a.dataStorageHandleKey==b.dataStorageHandleKey && a.dataStorageData==b.dataStorageData
   && a.dataStorageSegmentIndex==b.dataStorageSegmentIndex && a.dataStorageSchemaIndex==b.dataStorageSchemaIndex
   && a.hasDataStoragePayloadMarker==b.hasDataStoragePayloadMarker
   && a.dataStoragePayloadMarkerOffset==b.dataStoragePayloadMarkerOffset
   && a.dataStoragePayloadMarkerLength==b.dataStoragePayloadMarkerLength
   && a.dataStoragePayloadMarkerSection==b.dataStoragePayloadMarkerSection
   && a.hasDataStorageBinaryData()==b.hasDataStorageBinaryData() && a.dwgReactorCount()==b.dwgReactorCount()
   && a.dwgXDictionaryFlag()==b.dwgXDictionaryFlag() && a.hasDwgCommonLinkTail()==b.hasDwgCommonLinkTail()
   && a.dwgLayerHandle()==b.dwgLayerHandle() && a.dwgLayerHandle64()==b.dwgLayerHandle64()
   && a.dwgLayerHandleRole()==b.dwgLayerHandleRole() && a.dwgLinetypeHandle()==b.dwgLinetypeHandle()
   && a.hasDwgAcDbColorHandle()==b.hasDwgAcDbColorHandle() && a.dwgAcDbColorHandle()==b.dwgAcDbColorHandle()
   && a.appData.empty() && b.appData.empty() && a.extData.empty() && b.extData.empty()
   && a.pendingAppIdResolutions.empty() && b.pendingAppIdResolutions.empty()
   && a.pendingLayerRefResolutions.empty() && b.pendingLayerRefResolutions.empty()
   && coord(a.basePoint,b.basePoint) && coord(a.secPoint,b.secPoint) && coord(a.extPoint,b.extPoint)
   && a.thickness==b.thickness && a.xAxisAngle==b.xAxisAngle;
 };
 for(bool binary:{false,true}) {
  dxfRW writer(output.string().c_str());ColorLineAuthor author(writer,0u);
  for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
   author.plain.colorName="Palette$Blue";author.written=false;
   const DRW_Line before=author.plain;
   if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
      || !same(author.plain,before))return false;
   author.plain.colorName.clear();author.written=false;
   if(!writer.write(&author,version,binary) || !author.written || !check(""))return false;
  }
  author.plain.colorName="Palette$Blue";author.written=false;
  if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check("Palette$Blue"))return false;
 }
 return true;
}
class RoutedColorLineSubtypeAuthor final : public LC3CompatCheck {
public:
 RoutedColorLineSubtypeAuthor(dxfRW& writer,bool threeD,int rgb):output(writer),isThreeD(threeD) {
  ray.basePoint={1.,2.,0.};ray.secPoint={0.6,0.8,0.};ray.color24=rgb;
  line3d.basePoint={1.,2.,3.};line3d.secPoint={4.,5.,6.};line3d.color24=rgb;
 }
 void writeEntities() override {DRW_Line* base=isThreeD?static_cast<DRW_Line*>(&line3d):static_cast<DRW_Line*>(&ray);written=output.writeLine(base);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;bool isThreeD;DRW_Ray ray;DRW_3DLine line3d;bool written=false;
};
class RoutedColorLineSubtypeReader final : public LC3CompatCheck {
public:
 void addRay(const DRW_Ray& ray) override {
  ++rays;rayGeometry=ray.basePoint.x==1. && ray.basePoint.y==2.
   && std::fabs(ray.secPoint.x-0.6)<1e-10 && std::fabs(ray.secPoint.y-0.8)<1e-10;
 }
 void add3DLine(const DRW_3DLine& line) override {
  ++lines3d;lineGeometry=line.basePoint.x==1. && line.basePoint.y==2. && line.basePoint.z==3.
   && line.secPoint.x==4. && line.secPoint.y==5. && line.secPoint.z==6.;
 }
 unsigned rays=0,lines3d=0;bool rayGeometry=false,lineGeometry=false;
};
bool oldLineTrueColorControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](int rgb) {dxfRW reader(output.string().c_str());ColorLineReader sink;return reader.read(&sink,false) && sink.count==1u && sink.color==3 && sink.rgb==rgb && sink.geometry;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 for(int rgb:{0,0x336699}) {
  const auto source=directory/(rgb==0?"black-source.dxf":"rgb-source.dxf");
  {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n0\nENDSEC\n"
   "0\nSECTION\n2\nENTITIES\n0\nLINE\n100\nAcDbEntity\n8\n0\n62\n3\n420\n"<<rgb<<"\n100\nAcDbLine\n10\n1\n20\n2\n30\n3\n11\n4\n21\n5\n31\n6\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
  for(bool binary:{false,true}) {
   const std::string prefix=std::string(rgb==0?"black":"rgb")+(binary?"-binary-":"-ascii-");
   for(unsigned route=0;route<4u;++route) {
    dxfRW writer(output.string().c_str());ColorLineAuthor author(writer,route);
    for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
     author.selected()->color24=rgb;author.written=false;
     if(!seed() || writer.write(&author,version,binary) || author.written || !preserved())return false;
     author.selected()->color24=-1;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(-1))return false;
     const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
     if(!copy(prefix+"direct"+std::to_string(route)+"-"+rev+"-corrected.dxf"))return false;
    }
    author.selected()->color24=rgb;author.written=false;
    if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(rgb))return false;
    if(!copy(prefix+"direct"+std::to_string(route)+"-r2004.dxf"))return false;
    if(route==0u) {
     author.plain.eType=DRW::POINT;author.plain.color24=-1;author.written=false;
     if(!seed() || writer.write(&author,DRW::AC1018,binary) || author.written || !preserved())return false;
     author.plain.eType=DRW::LINE;author.written=false;
     if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(-1))return false;
    }
   }
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
    auto* line=dynamic_cast<DRW_Line*>(data.mBlock->ent.front());
    if(!line || line->eType!=DRW::LINE || line->color!=3 || line->color24!=rgb)return false;
    if(!seed() || adapter.fileExport(output.string(),version,binary,&data,false) || !preserved())return false;
    line->color24=-1;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(-1))return false;
    const char* rev=version==DRW::AC1009?"r12":version==DRW::AC1014?"r14":"r2000";
    if(!copy(prefix+"adapter-"+rev+"-corrected.dxf"))return false;
   }
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false))return false;
   if(!adapter.fileExport(output.string(),DRW::AC1018,binary,&data,false) || !check(rgb))return false;
   if(!copy(prefix+"adapter-r2004.dxf"))return false;
   // These exact derived entities keep their established, separate writers.
   dxfRW rayWriter(output.string().c_str());RoutedColorLineSubtypeAuthor ray(rayWriter,false,rgb);
   if(!rayWriter.write(&ray,DRW::AC1014,binary) || !ray.written)return false;
   {dxfRW reader(output.string().c_str());RoutedColorLineSubtypeReader sink;
    if(!reader.read(&sink,false) || sink.rays!=1u || sink.lines3d!=0u || !sink.rayGeometry)return false;}
   dxfRW line3dWriter(output.string().c_str());RoutedColorLineSubtypeAuthor line3d(line3dWriter,true,rgb);
   if(!line3dWriter.write(&line3d,DRW::AC1015,binary) || !line3d.written)return false;
   {dxfRW reader(output.string().c_str());RoutedColorLineSubtypeReader sink;
    if(!reader.read(&sink,false) || sink.rays!=0u || sink.lines3d!=1u || !sink.lineGeometry)return false;}
  }
 }
 return true;
}
}

namespace {
class R12DerivedCircle final : public DRW_Circle {};
class R12CircleLossAuthor final : public LC3CompatCheck {
public:
 R12CircleLossAuthor(dxfRW& out,unsigned mode):output(out),route(mode) {
  for(auto* c:{&circle,static_cast<DRW_Circle*>(&derived)}) {c->basePoint={1.,2.,3.};c->radious=4.;}
 }
 DRW_Circle* selected() {return route>=2u?static_cast<DRW_Circle*>(&derived):&circle;}
 void writeEntities() override {if(route%2u) {DRW_Point* p=selected();written=output.writePoint(p);} else written=output.writeCircle(selected());}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Circle circle;R12DerivedCircle derived;bool written=false;
};
class R12CircleLossReader final : public LC3CompatCheck {
public:
 void addCircle(const DRW_Circle& c) override {++count;scale=c.ltypeScale;visible=c.visible;geometry=c.basePoint.x==1. && c.basePoint.y==2. && c.basePoint.z==3. && c.radious==4.;}
 void addArc(const DRW_Arc& a) override {++arcs;arcGeometry=a.radious==4. && a.basePoint.x==1.;}
 unsigned count=0,arcs=0;double scale=0.;bool visible=false,geometry=false,arcGeometry=false;
};
class R12ArcRouteAuthor final : public LC3CompatCheck {
public:
 R12ArcRouteAuthor(dxfRW& out,bool viaPoint):output(out),point(viaPoint) {arc.basePoint={1.,2.,3.};arc.radious=4.;arc.staangle=0.;arc.endangle=1.;arc.ltypeScale=2.5;arc.visible=false;}
 void writeEntities() override {if(point){DRW_Point* p=&arc;written=output.writePoint(p);} else {DRW_Circle* c=&arc;written=output.writeCircle(c);}}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;bool point;DRW_Arc arc;bool written=false;
};
bool r12CircleLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale,bool visible) {dxfRW reader(output.string().c_str());R12CircleLossReader sink;return reader.read(&sink,false) && sink.count==1u && sink.arcs==0u && sink.geometry && sink.scale==scale && sink.visible==visible;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
 "0\nSECTION\n2\nENTITIES\n0\nCIRCLE\n100\nAcDbEntity\n8\n0\n48\n2.5\n60\n1\n100\nAcDbCircle\n10\n1\n20\n2\n30\n3\n40\n4\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  for(unsigned route=0;route<4u;++route) {
   dxfRW writer(output.string().c_str());R12CircleLossAuthor author(writer,route);
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return false;
   if(route==0u) {
    author.circle.eType=DRW::POINT;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved())return false;
    author.circle.eType=DRW::CIRCLE;author.written=false;
    if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(1.,true))return false;
   }
   for(unsigned mode=1;mode<=3u;++mode) {
    author.selected()->ltypeScale=(mode&1u)?2.5:1.;author.selected()->visible=(mode&2u)==0u;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved())return (std::cerr<<"CIRCLE refusal line "<<__LINE__<<'\n',false);
    author.selected()->ltypeScale=1.;author.selected()->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(1.,true))return (std::cerr<<"CIRCLE retry line "<<__LINE__<<'\n',false);
    if(!copy(prefix+"direct"+std::to_string(route)+"-r12-"+std::to_string(mode)+".dxf"))return false;
    for(auto version:{DRW::AC1014,DRW::AC1015}) {
     const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;
     author.selected()->ltypeScale=scale;author.selected()->visible=visible;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !check(scale,visible))return (std::cerr<<"CIRCLE modern line "<<__LINE__<<'\n',false);
     if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
    }
   }
  }
  for(unsigned mode=1;mode<=3u;++mode) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* c=dynamic_cast<DRW_Circle*>(data.mBlock->ent.front());if(!c || c->eType!=DRW::CIRCLE)return false;
   c->ltypeScale=(mode&1u)?2.5:1.;c->visible=(mode&2u)==0u;
   if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved())return false;
   c->ltypeScale=1.;c->visible=true;
   if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !check(1.,true))return false;
   if(!copy(prefix+"adapter-r12-"+std::to_string(mode)+".dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;c->ltypeScale=scale;c->visible=visible;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !check(scale,visible))return false;
    if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
   }
  }
  // The exact ARC route remains separate; its existing nondefault-field loss
  // is outside the selected CIRCLE policy and remains unqualified.
  for(bool point:{false,true}) {dxfRW writer(output.string().c_str());R12ArcRouteAuthor arc(writer,point);
   if(!writer.write(&arc,DRW::AC1009,binary) || !arc.written)return false;
   dxfRW reader(output.string().c_str());R12CircleLossReader sink;
   if(!reader.read(&sink,false) || sink.arcs!=1u || sink.count!=0u || !sink.arcGeometry)return false;
  }
 }
 return true;
}
}

namespace {
class R12DerivedPolyline final : public DRW_Polyline {};
class R12PolylineLossAuthor final : public LC3CompatCheck {
public:
 R12PolylineLossAuthor(dxfRW& out,unsigned mode):output(out),route(mode) {
  for(auto* p:{&poly,static_cast<DRW_Polyline*>(&derived)}) {
   p->handle=0xb100u;p->addVertex(DRW_Vertex(1.,2.,0.,0.));p->addVertex(DRW_Vertex(4.,5.,0.,0.));
   p->vertlist[0]->handle=0xb101u;p->vertlist[1]->handle=0xb102u;
   p->seqEndEntity=std::make_shared<DRW_SeqEnd>();p->seqEndEntity->handle=0xb103u;
  }
 }
 DRW_Polyline* selected(){return route>=2u?static_cast<DRW_Polyline*>(&derived):&poly;}
 bool unchanged() {auto* p=selected();return p->handle==0xb100u && p->vertlist.size()==2u && p->vertlist[0]->handle==0xb101u && p->vertlist[1]->handle==0xb102u && p->seqEndEntity && p->seqEndEntity->handle==0xb103u;}
 void writeEntities() override {if(route%2u){DRW_Point* point=selected();written=output.writePoint(point);}else written=output.writePolyline(selected());}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;unsigned route;DRW_Polyline poly;R12DerivedPolyline derived;bool written=false;
};
class R12PolylineLossReader final : public LC3CompatCheck {
public:
 void addPolyline(const DRW_Polyline& p) override {++count;scale=p.ltypeScale;visible=p.visible;flags=p.flags;vertices=p.vertlist.size();footer=static_cast<bool>(p.seqEndEntity);geometry=p.flags==0 && p.vertlist.size()==2u && p.vertlist[0] && p.vertlist[1] && p.vertlist[0]->basePoint.x==1. && p.vertlist[0]->basePoint.y==2. && p.vertlist[1]->basePoint.x==4. && p.vertlist[1]->basePoint.y==5.;}
 unsigned count=0;std::size_t vertices=0;int flags=0;double scale=0.;bool visible=false,geometry=false,footer=false;
};
class R12PolylineEllipseAuthor final : public LC3CompatCheck {
public:
 R12PolylineEllipseAuthor(dxfRW& out,bool tilted,bool nondefault):output(out) {
  ellipse.basePoint={1.,2.,tilted?3.:0.};ellipse.secPoint={4.,0.,0.};ellipse.ratio=.5;ellipse.staparam=0.;ellipse.endparam=1.;
  if(nondefault){ellipse.ltypeScale=2.5;ellipse.visible=false;}
 }
 void writeEntities() override {written=output.writeEllipse(&ellipse);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& output;DRW_Ellipse ellipse;bool written=false;
};
bool r12PolylineLossControls(const std::filesystem::path& directory,bool keep) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;bool keep;~Cleanup(){if(!keep){std::error_code e;std::filesystem::remove_all(root,e);}}} cleanup{directory,keep};
 const auto output=directory/"output.dxf",source=directory/"source.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](double scale,bool visible) {dxfRW reader(output.string().c_str());R12PolylineLossReader sink;return reader.read(&sink,false) && sink.count==1u && sink.geometry && sink.footer && sink.scale==scale && sink.visible==visible;};
 const auto copy=[&](const std::string& name) {if(!keep)return true;std::error_code e;std::filesystem::copy_file(output,directory/name,std::filesystem::copy_options::overwrite_existing,e);return !e;};
 {std::ofstream f(source,std::ios::binary|std::ios::trunc);f<<"0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
 "0\nSECTION\n2\nENTITIES\n0\nPOLYLINE\n5\nB100\n100\nAcDbEntity\n8\n0\n48\n2.5\n60\n1\n100\nAcDb2dPolyline\n66\n1\n10\n0\n20\n0\n30\n0\n70\n0\n"
 "0\nVERTEX\n5\nB101\n100\nAcDbEntity\n8\n0\n100\nAcDbVertex\n100\nAcDb2dVertex\n10\n1\n20\n2\n30\n0\n70\n0\n"
 "0\nVERTEX\n5\nB102\n100\nAcDbEntity\n8\n0\n100\nAcDbVertex\n100\nAcDb2dVertex\n10\n4\n20\n5\n30\n0\n70\n0\n0\nSEQEND\n5\nB103\n0\nENDSEC\n0\nEOF\n";if(!f)return false;}
 for(bool binary:{false,true}) {
  const std::string prefix=binary?"binary-":"ascii-";
  for(unsigned route=0;route<3u;++route) {
   dxfRW writer(output.string().c_str());R12PolylineLossAuthor author(writer,route);
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return (std::cerr<<"POLYLINE default "<<__LINE__<<'\n',false);
   for(unsigned mode=1;mode<=3u;++mode) {
    author.selected()->ltypeScale=(mode&1u)?2.5:1.;author.selected()->visible=(mode&2u)==0u;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved() || !author.unchanged())return (std::cerr<<"POLYLINE refuse "<<__LINE__<<'\n',false);
    author.selected()->ltypeScale=1.;author.selected()->visible=true;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return (std::cerr<<"POLYLINE retry "<<__LINE__<<'\n',false);
    if(!copy(prefix+"direct"+std::to_string(route)+"-r12-"+std::to_string(mode)+".dxf"))return false;
    for(auto version:{DRW::AC1014,DRW::AC1015}) {
     const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;
     author.selected()->ltypeScale=scale;author.selected()->visible=visible;author.written=false;
     if(!writer.write(&author,version,binary) || !author.written || !author.unchanged() || !check(scale,visible))return (std::cerr<<"POLYLINE modern "<<__LINE__<<'\n',false);
     if(!copy(prefix+"direct"+std::to_string(route)+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
    }
   }
   if(route==0u) {
    author.poly.eType=DRW::LINE;author.poly.ltypeScale=2.5;author.poly.visible=true;author.written=false;
    if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved() || !author.unchanged())return false;
    author.poly.ltypeScale=1.;author.written=false;
    if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return false;
   }
  }
  // Caller-derived polyline through POINT remains unsupported by pre-existing dispatch.
  {dxfRW writer(output.string().c_str());R12PolylineLossAuthor author(writer,3u);
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved() || !author.unchanged())return false;
   author.route=2u;author.written=false;if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged() || !check(1.,true))return false;}
  for(unsigned mode=1;mode<=3u;++mode) {
   dx_iface adapter;dx_data data;if(!adapter.fileImport(source.string(),&data,false) || !data.mBlock || data.mBlock->ent.size()!=1u)return false;
   auto* p=dynamic_cast<DRW_Polyline*>(data.mBlock->ent.front());if(!p || p->eType!=DRW::POLYLINE || p->vertlist.size()!=2u || !p->seqEndEntity
      || p->handle!=0xb100u || p->vertlist[0]->handle!=0xb101u || p->vertlist[1]->handle!=0xb102u
      || p->seqEndEntity->handle!=0xb103u)return (std::cerr<<"POLYLINE adapter handles "<<__LINE__<<'\n',false);
   const auto parent=p->handle,v0=p->vertlist[0]->handle,v1=p->vertlist[1]->handle,seq=p->seqEndEntity?p->seqEndEntity->handle:0u;
   const auto unchanged=[&]{return p->handle==parent && p->vertlist[0]->handle==v0 && p->vertlist[1]->handle==v1 && (p->seqEndEntity?p->seqEndEntity->handle:0u)==seq;};
   p->ltypeScale=(mode&1u)?2.5:1.;p->visible=(mode&2u)==0u;
   if(!seed() || adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !preserved() || !unchanged())return false;
   p->ltypeScale=1.;p->visible=true;if(!adapter.fileExport(output.string(),DRW::AC1009,binary,&data,false) || !unchanged() || !check(1.,true))return false;
   if(!copy(prefix+"adapter-r12-"+std::to_string(mode)+".dxf"))return false;
   for(auto version:{DRW::AC1014,DRW::AC1015}) {
    const double scale=(mode&1u)?2.5:1.;const bool visible=(mode&2u)==0u;p->ltypeScale=scale;p->visible=visible;
    if(!adapter.fileExport(output.string(),version,binary,&data,false) || !unchanged() || !check(scale,visible))return false;
    if(!copy(prefix+"adapter"+(version==DRW::AC1014?"-r14-":"-r2000-")+std::to_string(mode)+".dxf"))return false;
   }
  }
  // Default closed and 3D classic POLYLINE topology still writes on R12.
  for(int flags:{1,8}) {dxfRW writer(output.string().c_str());R12PolylineLossAuthor author(writer,0u);
   author.poly.flags=flags;if(flags==8)for(auto& v:author.poly.vertlist)v->flags=32;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !author.unchanged())return false;
   dxfRW reader(output.string().c_str());R12PolylineLossReader sink;
   if(!reader.read(&sink,false) || sink.count!=1u || sink.flags!=flags || sink.vertices!=2u || !sink.footer)return false;
  }
  // Existing ellipse fallback behavior is unchanged; its property fidelity is unqualified.
  for(bool tilted:{false,true})for(bool nondefault:{false,true}) {dxfRW writer(output.string().c_str());R12PolylineEllipseAuthor ellipse(writer,tilted,nondefault);
   if(!writer.write(&ellipse,DRW::AC1009,binary) || !ellipse.written)return false;}
 }
 return true;
}
}

namespace {
class PrimitiveNameAuthor final : public LC3CompatCheck {
public:
 PrimitiveNameAuthor(dxfRW& w,unsigned k):writer(w),kind(k) {
  for(DRW_Point* p:{&point,static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&arc)})
   {p->basePoint={1.,2.,3.};p->color=3;p->color24=-1;}
  circle.radious=4.;arc.radious=4.;arc.staangle=0.25;arc.endangle=1.25;
 }
 DRW_Point& selected(){return kind==0u?point:kind==1u?static_cast<DRW_Point&>(circle):static_cast<DRW_Point&>(arc);}
 void writeEntities() override {written=kind==0u?writer.writePoint(&point):kind==1u?writer.writeCircle(&circle):writer.writeArc(&arc);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;unsigned kind;bool written=false;DRW_Point point;DRW_Circle circle;DRW_Arc arc;
};
class PrimitiveNameReader final : public LC3CompatCheck {
public:
 void addPoint(const DRW_Point& p) override {capture(p,0u);}
 void addCircle(const DRW_Circle& p) override {capture(p,1u);geometry=geometry && p.radious==4.;}
 void addArc(const DRW_Arc& p) override {capture(p,2u);geometry=geometry && p.radious==4.
  && std::fabs(p.staangle-0.25)<1e-10 && std::fabs(p.endangle-1.25)<1e-10;}
 void capture(const DRW_Point& p,unsigned k){++count;kind=k;name=p.colorName;
  geometry=p.color==3 && p.color24==-1 && p.basePoint.x==1. && p.basePoint.y==2. && p.basePoint.z==3.;}
 unsigned count=0,kind=3;bool geometry=false;std::string name;
};
bool oldPrimitiveColorNameControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](unsigned kind,const std::string& name) {dxfRW reader(output.string().c_str());PrimitiveNameReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.kind==kind && sink.geometry && sink.name==name;};
 for(bool binary:{false,true}) for(unsigned kind=0;kind<3u;++kind) {
  dxfRW writer(output.string().c_str());PrimitiveNameAuthor author(writer,kind);
  for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
   auto& p=author.selected();p.colorName="Palette$Blue";author.written=false;
   const auto oldType=p.eType;const auto oldHandle=p.handle;const auto oldLayer=p.layer;const auto oldLineType=p.lineType;
   if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
      || p.eType!=oldType || p.handle!=oldHandle || p.layer!=oldLayer || p.lineType!=oldLineType
      || p.colorName!="Palette$Blue" || p.color!=3 || p.color24!=-1
      || p.basePoint.x!=1. || p.basePoint.y!=2. || p.basePoint.z!=3.
      || author.circle.radious!=4. || author.arc.radious!=4.
      || author.arc.staangle!=0.25 || author.arc.endangle!=1.25)return false;
   p.colorName.clear();author.written=false;
   if(!writer.write(&author,version,binary) || !author.written || !check(kind,""))return false;
  }
  author.selected().colorName="Palette$Blue";author.written=false;
  if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(kind,"Palette$Blue"))return false;
  if(kind==1u) {
   // Preserve R12 diagnostic precedence when both scale and color name would be lost.
   author.circle.ltypeScale=2.5;author.circle.colorName="Palette$Blue";author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count("CIRCLE (linetype scale or visibility is not preserved by this DXF writer)")!=1u
      || writer.leftOut().count("CIRCLE (color name is not preserved by this DXF writer)")!=0u)return false;
   author.circle.ltypeScale=1.;author.written=false;
   if(!seed() || writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count("CIRCLE (color name is not preserved by this DXF writer)")!=1u)return false;
   author.circle.colorName.clear();author.written=false;
   if(!writer.write(&author,DRW::AC1009,binary) || !author.written || !check(kind,""))return false;
  }
 }
 return true;
}

class PrimitiveAlphaAuthor final : public LC3CompatCheck {
public:
 PrimitiveAlphaAuthor(dxfRW& w,unsigned k):writer(w),kind(k) {
  for(DRW_Point* p:{static_cast<DRW_Point*>(&line),static_cast<DRW_Point*>(&circle),static_cast<DRW_Point*>(&arc)})
   {p->basePoint={1.,2.,3.};p->color=3;}
  line.secPoint={4.,5.,6.};circle.radious=arc.radious=4.;arc.staangle=0.25;arc.endangle=1.25;
 }
 DRW_Point& selected(){return kind==0u?static_cast<DRW_Point&>(line):kind==1u?static_cast<DRW_Point&>(circle):static_cast<DRW_Point&>(arc);}
 void writeEntities() override {written=kind==0u?writer.writeLine(&line):kind==1u?writer.writeCircle(&circle):writer.writeArc(&arc);}
 bool finalizeDxfWrite() override {return written;}
 dxfRW& writer;unsigned kind;bool written=false;DRW_Line line;DRW_Circle circle;DRW_Arc arc;
};
class PrimitiveAlphaReader final : public LC3CompatCheck {
public:
 void addLine(const DRW_Line& p) override {capture(p,0u);geometry=geometry && p.secPoint.x==4. && p.secPoint.y==5. && p.secPoint.z==6.;}
 void addCircle(const DRW_Circle& p) override {capture(p,1u);geometry=geometry && p.radious==4.;}
 void addArc(const DRW_Arc& p) override {capture(p,2u);geometry=geometry && p.radious==4.
  && std::fabs(p.staangle-0.25)<1e-10 && std::fabs(p.endangle-1.25)<1e-10;}
 void capture(const DRW_Point& p,unsigned k){++count;kind=k;alpha=p.transparency;weight=DRW_LW_Conv::lineWidth2dxfInt(p.lWeight);
  geometry=p.color==3 && p.basePoint.x==1. && p.basePoint.y==2. && p.basePoint.z==3.;}
 unsigned count=0,kind=3;int alpha=-2,weight=-4;bool geometry=false;
};
bool oldPrimitiveAlphaControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](unsigned kind,int alpha) {dxfRW reader(output.string().c_str());PrimitiveAlphaReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.kind==kind && sink.geometry && sink.alpha==alpha;};
 for(bool binary:{false,true}) for(unsigned kind=0;kind<3u;++kind) {
  dxfRW writer(output.string().c_str());PrimitiveAlphaAuthor author(writer,kind);
  for(int alpha:{0x02000000,0x02000080,0x020000ff,0x03000000,0x03000080,0x030000ff,-1}) {
   for(auto version:{DRW::AC1009,DRW::AC1014,DRW::AC1015}) {
    auto& p=author.selected();p.transparency=alpha;author.written=false;
    const auto type=p.eType;const auto handle=p.handle;const auto layer=p.layer;const auto lineType=p.lineType;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
       || p.eType!=type || p.handle!=handle || p.layer!=layer || p.lineType!=lineType
       || p.transparency!=alpha || p.color!=3 || p.basePoint.x!=1. || p.basePoint.y!=2. || p.basePoint.z!=3.
       || author.line.secPoint.x!=4. || author.line.secPoint.y!=5. || author.line.secPoint.z!=6.
       || author.circle.radious!=4. || author.arc.radious!=4. || author.arc.staangle!=0.25 || author.arc.endangle!=1.25)return false;
    p.transparency=DRW::Opaque;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(kind,0))return false;
   }
   author.selected().transparency=alpha;author.written=false;
   const int decoded=0x03000000 | (alpha==-1?0:(alpha&0xff));
   if(!writer.write(&author,DRW::AC1018,binary) || !author.written || !check(kind,decoded))return false;
  }
  for(int inherited:{0,0x01000000}) {
   author.selected().transparency=inherited;author.written=false;
   if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(kind,0))return false;
  }
  auto& p=author.selected();p.transparency=0x03000080;p.colorName="Palette$Blue";author.written=false;
  const std::string label=kind==0u?"LINE":kind==1u?"CIRCLE":"ARC";
  if(!seed() || writer.write(&author,DRW::AC1015,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (color name is not preserved by this DXF writer)")!=1u)return false;
  p.colorName.clear();p.color24=0;author.written=false;
  const std::string truecolorReason=kind==1u?"DXF before R2004 cannot represent truecolor":"truecolor is not preserved by this DXF writer";
  if(writer.write(&author,DRW::AC1015,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" ("+truecolorReason+")")!=1u)return false;
  p.color24=-1;author.written=false;
  if(writer.write(&author,DRW::AC1015,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (explicit transparency is not retained for this DXF target)")!=1u)return false;
  if(kind!=2u) {
   p.ltypeScale=2.5;author.written=false;
   const std::string scaleReason=kind==0u?"R12 cannot represent nondefault linetype scale or visibility":"linetype scale or visibility is not preserved by this DXF writer";
   if(writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count(label+" ("+scaleReason+")")!=1u)return false;
   p.ltypeScale=1.;
  }
  p.transparency=0;author.written=false;
  if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(kind,0))return false;
 }
 return true;
}

bool oldPrimitiveLineweightControls(const std::filesystem::path& directory) {
 std::error_code error;std::filesystem::create_directories(directory,error);if(error)return false;
 struct Cleanup {std::filesystem::path root;~Cleanup(){std::error_code e;std::filesystem::remove_all(root,e);}} cleanup{directory};
 const auto output=directory/"output.dxf";
 const auto seed=[&] {std::ofstream f(output,std::ios::binary|std::ios::trunc);f<<"SENTINEL";return static_cast<bool>(f);};
 const auto preserved=[&] {std::ifstream f(output,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{})=="SENTINEL";};
 const auto check=[&](unsigned kind,int weight) {dxfRW reader(output.string().c_str());PrimitiveAlphaReader sink;
  return reader.read(&sink,false) && sink.count==1u && sink.kind==kind && sink.geometry && sink.weight==weight;};
 for(bool binary:{false,true}) for(unsigned kind=0;kind<3u;++kind) {
  dxfRW writer(output.string().c_str());PrimitiveAlphaAuthor author(writer,kind);auto& p=author.selected();
  for(int index=0;index<=23;++index) {
   const auto weight=static_cast<DRW_LW_Conv::lineWidth>(index);const int dxfWeight=DRW_LW_Conv::lineWidth2dxfInt(weight);
   for(auto version:{DRW::AC1009,DRW::AC1014}) {
    p.lWeight=weight;author.written=false;const auto type=p.eType;const auto handle=p.handle;
    if(!seed() || writer.write(&author,version,binary) || author.written || !preserved()
       || p.eType!=type || p.handle!=handle || p.lWeight!=weight || p.color!=3
       || p.basePoint.x!=1. || p.basePoint.y!=2. || p.basePoint.z!=3.
       || author.line.secPoint.x!=4. || author.line.secPoint.y!=5. || author.line.secPoint.z!=6.
       || author.circle.radious!=4. || author.arc.radious!=4. || author.arc.staangle!=0.25 || author.arc.endangle!=1.25)return false;
    p.lWeight=DRW_LW_Conv::widthByLayer;author.written=false;
    if(!writer.write(&author,version,binary) || !author.written || !check(kind,-1))return false;
   }
   p.lWeight=weight;author.written=false;
   if(!writer.write(&author,DRW::AC1015,binary) || !author.written || !check(kind,dxfWeight))return false;
  }
  for(auto weight:{DRW_LW_Conv::widthByLayer,DRW_LW_Conv::widthByBlock,DRW_LW_Conv::widthDefault}) {
   p.lWeight=weight;author.written=false;
   if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(kind,-1))return false;
  }
  const std::string label=kind==0u?"LINE":kind==1u?"CIRCLE":"ARC";
  p.lWeight=DRW_LW_Conv::width09;p.transparency=0x03000080;p.colorName="Palette$Blue";p.color24=0;author.written=false;
  const std::string truecolorReason=kind==1u?"DXF before R2004 cannot represent truecolor":"truecolor is not preserved by this DXF writer";
  if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" ("+truecolorReason+")")!=1u)return false;
  p.color24=-1;author.written=false;
  if(writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (color name is not preserved by this DXF writer)")!=1u)return false;
  p.colorName.clear();author.written=false;
  if(!seed() || writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (explicit transparency is not retained for this DXF target)")!=1u)return false;
  p.transparency=0;author.written=false;
  if(writer.write(&author,DRW::AC1014,binary) || author.written || !preserved()
     || writer.leftOut().count(label+" (lineweight is not preserved by this DXF writer)")!=1u)return false;
  if(kind!=2u) {
   p.ltypeScale=2.5;author.written=false;
   const std::string scaleReason=kind==0u?"R12 cannot represent nondefault linetype scale or visibility":"linetype scale or visibility is not preserved by this DXF writer";
   if(writer.write(&author,DRW::AC1009,binary) || author.written || !preserved()
      || writer.leftOut().count(label+" ("+scaleReason+")")!=1u)return false;
   p.ltypeScale=1.;
  }
  p.lWeight=DRW_LW_Conv::widthByLayer;author.written=false;
  if(!writer.write(&author,DRW::AC1014,binary) || !author.written || !check(kind,-1))return false;
 }
 return true;
}
}

int main(int argc,char** argv){
 if(argc==3 && std::string(argv[1])=="--keep-r12-polyline-loss") return r12PolylineLossControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-r12-circle-loss") return r12CircleLossControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-old-line-truecolor") {
  const bool passed=oldLineTrueColorControls(argv[2],true);
  std::cout << "LINE truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-insert-loss") {
  return r12InsertLossControls(argv[2],true)?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-old-point-truecolor") {
  const bool passed=oldPointTrueColorControls(argv[2],true);
  std::cout << "POINT truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-old-text-shadow") return oldTextShadowControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-legacy-text-appearance") return legacyTextAppearanceControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-old-text-color-name") return oldTextColorNameControls(argv[2],true)?0:1;
 if(argc==3 && std::string(argv[1])=="--keep-r12-text-scale") {
  const bool passed=r12TextLinetypeScaleControls(argv[2],true);
  std::cout << "R12 TEXT linetype-scale refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-text-visibility") {
  const bool passed=r12TextVisibilityControls(argv[2],true);
  std::cout << "R12 TEXT visibility refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-old-arc-truecolor") {
  const bool passed=oldArcTrueColorControls(argv[2],true);
  std::cout << "ARC truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r14-polyline-weight") {
  const bool passed=r14PolylineWeightControls(argv[2],true);
  std::cout << "R14 LWPOLYLINE lineweight refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-face-shadow") {
  const bool passed=faceShadowControls(argv[2],true);
  std::cout << "3DFACE shadow refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-point-transparency") {
  const bool passed=pointTransparencyControls(argv[2],true);
  std::cout << "POINT transparency refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-circle-color") {
  const bool passed=circleColorControls(argv[2],true);
  std::cout << "CIRCLE truecolor refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-infinite-loss") {
  const bool passed=r12InfiniteLossControls(argv[2],true);
  std::cout << "R12 infinite-line loss refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-r12-line-loss") {
  const bool passed=r12LineLossControls(argv[2],true);
  std::cout << "R12 LINE loss refusal and retry: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--keep-line-eed-appid") {
  const std::filesystem::path directory(argv[2]);std::error_code error;
  std::filesystem::create_directories(directory,error);if(error)return 1;
  const auto working=directory/"working.dwg";
  const bool passed=eedAliasControls(working,&directory);
  std::filesystem::remove(working,error);
  std::cout << "Generated AC1024 LINE EED APPID: " << (passed?"PASS":"FAIL") << '\n';
  return passed?0:1;
 }
 if(argc==3 && std::string(argv[1])=="--oda-line-eed-appid") {
  const bool passed=producerEedControls(argv[2]);std::cout << "ODA AC1024 LINE EED APPID: " << (passed?"PASS":"FAIL") << '\n';return passed?0:1;
 }

 if(argc==3 && std::string(argv[1])=="--keep-wide-minsert") {
  const std::filesystem::path directory(argv[2]);
  std::filesystem::create_directories(directory);
  const bool passed=wideMInsertRoleControls(directory/"working.dwg",&directory);
  std::error_code ignored;std::filesystem::remove(directory/"working.dwg",ignored);
  std::cout << "Generated AC1024 wide MINSERT role and retry: " << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }
 if(argc==3 && std::string(argv[1])=="--oda-wide-minsert") {
  const bool passed=wideProducerControls(argv[2]);
  std::cout << "ODA AC1024 wide MINSERT role and retry: " << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }

 if(argc==3 && std::string(argv[1])=="--producer-text-style") {
  const bool passed=producerTextPositive(argv[2]);
  std::cout << "AC1024 producer TEXT style positive: " << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }

 if(argc==3 && std::string(argv[1])=="--oda-linear-dim-block") {
  const bool passed=producerDimensionControls(argv[2]);
  std::cout << "ODA AC1024 LINEAR DIMENSION block role and retry: "
            << (passed ? "PASS" : "FAIL") << '\n';
  return passed ? 0 : 1;
 }
 if(argc!=1)return 2;
 if(!textStyleReferenceDiagnostics()) {std::cerr << "TEXT style reference diagnostics failed\n";return 16;}
 if(!linearDimensionBlockRoleDiagnostics()) {std::cerr << "DIMENSION block role diagnostics failed\n";return 14;}
 if(!minsertBlockDiagnostics()) {std::cerr << "MINSERT block diagnostics failed\n";return 13;}
 const auto dimensionFile = std::filesystem::temp_directory_path() / ("libdxfrw-dimension-style-"
     + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dwg");
 struct Cleanup {
     std::filesystem::path file;
     ~Cleanup() { std::error_code ignored; std::filesystem::remove(file, ignored); }
 } cleanup{dimensionFile};
 if (!faceShadowControls(dimensionFile.string()+"-face-shadow",false)) { std::cerr << "3DFACE shadow controls failed\n"; return 23; }
 if (!pointTransparencyControls(dimensionFile.string()+"-point-transparency",false)) { std::cerr << "POINT transparency controls failed\n"; return 22; }
 if (!oldLineTrueColorControls(dimensionFile.string()+"-line-truecolor",false)) { std::cerr << "LINE truecolor controls failed\n"; return 27; }
 if (!oldLineColorNameControls(dimensionFile.string()+"-line-color-name")) { std::cerr << "LINE color-name controls failed\n"; return 29; }
 if (!oldPrimitiveColorNameControls(dimensionFile.string()+"-primitive-color-name")) { std::cerr << "POINT/CIRCLE/ARC color-name controls failed\n"; return 30; }
 if (!oldPrimitiveAlphaControls(dimensionFile.string()+"-primitive-alpha")) { std::cerr << "LINE/CIRCLE/ARC alpha controls failed\n"; return 31; }
 if (!oldPrimitiveLineweightControls(dimensionFile.string()+"-primitive-lineweight")) { std::cerr << "LINE/CIRCLE/ARC lineweight controls failed\n"; return 32; }
 if (!r12InsertLossControls(dimensionFile.string()+"-r12-insert",false)) { std::cerr << "R12 INSERT loss controls failed\n"; return 26; }
 if (!oldPointTrueColorControls(dimensionFile.string()+"-point-truecolor",false)) { std::cerr << "POINT truecolor controls failed\n"; return 25; }
 if (!oldTextShadowControls(dimensionFile.string()+"-old-text-shadow",false)) { std::cerr << "TEXT shadow-mode controls failed\n"; return 35; }
 if (!legacyTextAppearanceControls(dimensionFile.string()+"-legacy-text-appearance",false)) { std::cerr << "TEXT legacy appearance controls failed\n"; return 34; }
 if (!oldTextColorNameControls(dimensionFile.string()+"-old-text-color-name",false)) { std::cerr << "TEXT color-name controls failed\n"; return 33; }
 if (!r12TextLinetypeScaleControls(dimensionFile.string()+"-r12-text-scale",false)) { std::cerr << "R12 TEXT linetype-scale controls failed\n"; return 29; }
 if (!r12TextVisibilityControls(dimensionFile.string()+"-r12-text-visibility",false)) { std::cerr << "R12 TEXT visibility controls failed\n"; return 24; }
 if (!oldArcTrueColorControls(dimensionFile.string()+"-arc-truecolor",false)) { std::cerr << "ARC truecolor controls failed\n"; return 23; }
 if (!r14PolylineWeightControls(dimensionFile.string()+"-r14-polyline-weight",false)) { std::cerr << "R14 LWPOLYLINE lineweight controls failed\n"; return 22; }
 if (!circleColorControls(dimensionFile.string()+"-circle-color",false)) { std::cerr << "CIRCLE truecolor controls failed\n"; return 21; }
 if (!r12InfiniteLossControls(dimensionFile.string()+"-r12-infinite",false)) { std::cerr << "R12 infinite-line loss controls failed\n"; return 20; }
 if (!r12PolylineLossControls(dimensionFile.string()+"-r12-polyline",false)) { std::cerr << "R12 POLYLINE loss controls failed\n"; return 28; }
 if (!r12CircleLossControls(dimensionFile.string()+"-r12-circle",false)) { std::cerr << "R12 CIRCLE loss controls failed\n"; return 26; }
 if (!r12LineLossControls(dimensionFile.string()+"-r12-line",false)) { std::cerr << "R12 LINE loss controls failed\n"; return 19; }
 if (!eedAliasControls(dimensionFile)) { std::cerr << "LINE EED APPID alias controls failed\n"; return 18; }
 if (!wideMInsertRoleControls(dimensionFile)) { std::cerr << "wide MINSERT role controls failed\n"; return 17; }
 if (!textStyleTargetControls(dimensionFile)) { std::cerr << "TEXT style target controls failed\n"; return 15; }
 for(const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032}) {
 if(!controls<DRW_Point>(version) || !controls<DRW_Line>(version) || !controls<DRW_Arc>(version) || !controls<DRW_Circle>(version)
    || !controls<DRW_Ellipse>(version) || !controls<DRW_Solid>(version) || !controls<DRW_Trace>(version) || !controls<DRW_3Dface>(version)
    || !controls<DRW_Block>(version) || !controls<DRW_Insert>(version) || !controls<DRW_Attrib>(version) || !controls<DRW_Attdef>(version)
    || !controls<DRW_Vertex>(version) || !controls<DRW_SeqEnd>(version) || !controls<DRW_Polyline>(version)
    || !controls<DRW_LWPolyline>(version) || !controls<DRW_Spline>(version) || !controls<DRW_Hatch>(version)
    || !controls<DRW_Text>(version) || !controls<DRW_MText>(version) || !controls<DRW_DimLinear>(version) || !controls<DRW_DimRadial>(version)
    || !layerControls(version))return 1;
    if (!checkDimensionStyleWrites(dimensionFile, version)) {
        std::cerr << "DIMENSION style write/retry failed at DWG version " << version << '\n';
        return 5;
    }
 }

 if (!checkViewUcsControlRoles(dimensionFile)) {
    std::cerr << "AC1024 VIEW/UCS control roles and retry failed\n";
    return 6;
 }
 if (!checkViewUcsControlBacklinks(dimensionFile, false)
     || !checkViewUcsControlBacklinks(dimensionFile, true)) {
    std::cerr << "AC1024 VIEW/UCS control backlinks and retry failed\n";
    return 7;
 }
 if (!checkR2007ViewUcsControl(dimensionFile)) {
    std::cerr << "AC1021 VIEW/UCS control references and retry failed\n";
    return 8;
 }
 if (!checkAc1024TableReferences<LayerControlAuthor, LayerControlReader>(dimensionFile, kLayerReferences)) {
    std::cerr << "AC1024 LAYER control references and retry failed\n";
    return 9;
 }
 if (!checkAc1024TableReferences<AppIdControlAuthor, AppIdControlReader>(dimensionFile, kAppIdReferences)) {
    std::cerr << "AC1024 APPID control references and retry failed\n";
    return 10;
 }
 if (!checkAc1024TableReferences<TextStyleControlAuthor, TextStyleControlReader>(dimensionFile, kStyleReferences)) {
    std::cerr << "AC1024 STYLE control references and retry failed\n";
    return 11;
 }
 if (!checkAc1024TableReferences<DimstyleControlAuthor, DimstyleControlReader>(dimensionFile, kDimstyleReferences)) {
    std::cerr << "AC1024 DIMSTYLE control references and retry failed\n";
    return 12;
 }
 Reader reader;Entity<DRW_Line> line;line.setup(0x7e,0,0);
 for(std::size_t i=0;i<dwgSafety::MaxIntegrityDiagnostics;++i)reader.addRow(DwgIntegritySeverity::Warning);
 reader.parseAttribs(&line);
 if(reader.m_integrityDiagnostics.size()!=dwgSafety::MaxIntegrityDiagnostics || reader.m_integrityDiagnosticsDropped!=1u)return 2;
 Reader vectorFailure;failAfter=0;vectorFailure.parseAttribs(&line);failAfter=-1;
 if(!vectorFailure.m_integrityDiagnostics.empty() || vectorFailure.m_integrityDiagnosticsDropped!=1u)return 3;
 Reader constructionFailure;failAfter=0;
 constructionFailure.addRow(DwgIntegritySeverity::Error,"an intentionally long section name that cannot fit small string storage");failAfter=-1;
 if(!constructionFailure.m_integrityDiagnostics.empty() || constructionFailure.m_integrityDiagnosticsDropped!=1u)return 4;
 return 0;
}

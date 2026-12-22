namespace {
namespace materialBodyControls {
std::vector<Edit> edits(){
    std::vector<Edit> result{
        {"description",[](auto& m){m.m_description="edited-description-Ω \\U+1234";}},
        {"ambient-method",[](auto& m){m.m_ambientColorMethod=0u;}},
        {"ambient-factor",[](auto& m){m.m_ambientColorFactor=.125;}},
        {"ambient-color",[](auto& m){m.m_ambientColorValue=0xF12345ABu;}},
        {"diffuse-method",[](auto& m){m.m_diffuseColorMethod=0u;}},
        {"diffuse-factor",[](auto& m){m.m_diffuseColorFactor=.125;}},
        {"diffuse-color",[](auto& m){m.m_diffuseColorValue=0xE12345ABu;}},
        {"specular-gloss",[](auto& m){m.m_specularGlossFactor=.125;}},
        {"specular-method",[](auto& m){m.m_specularColorMethod=0u;}},
        {"specular-factor",[](auto& m){m.m_specularColorFactor=.125;}},
        {"specular-color",[](auto& m){m.m_specularColorValue=0xD12345ABu;}},
        {"opacity",[](auto& m){m.m_opacityPercent=.125;}},
        {"refraction",[](auto& m){m.m_refractionIndex=1.5;}},
        {"bleed",[](auto& m){m.m_colorBleedScale=.125;}},
        {"dump",[](auto& m){m.m_indirectDumpScale=.125;}},
        {"reflectance",[](auto& m){m.m_reflectanceScale=.125;}},
        {"transmittance",[](auto& m){m.m_transmittanceScale=.125;}},
        {"two-sided",[](auto& m){m.m_twoSidedMaterial=false;}},
        {"luminance",[](auto& m){m.m_luminance=.125;}},
        {"luminance-mode",[](auto& m){m.m_luminanceMode=7;}},
        {"normal-method",[](auto& m){m.m_normalMapMethod=7;}},
        {"normal-strength",[](auto& m){m.m_normalMapStrength=.125;}},
        {"anonymous",[](auto& m){m.m_materialsAnonymous=false;}},
        {"GI",[](auto& m){m.m_globalIlluminationMode=7;}},
        {"FG",[](auto& m){m.m_finalGatherMode=7;}},
        {"end",[](auto& m){m.m_genProcTableEnd=false;}},
        {"utile",[](auto& m){m.m_mapUTile=7;}},
        {"translucence",[](auto& m){m.m_translucence=.125;}},
        {"reflectivity",[](auto& m){m.m_reflectivity=.125;}},
        {"illumination",[](auto& m){m.m_illuminationModel=-17;}},
        {"channels",[](auto& m){m.m_channelFlags=-33;}}
    };
    result.push_back({"diffuse-BlendFactor",[](auto& m){m.m_diffuseMapBlendFactor=.125;}});
    result.push_back({"diffuse-Source",[](auto& m){m.m_diffuseMapSource=0u;}});
    result.push_back({"diffuse-FileName",[](auto& m){m.m_diffuseMapFileName="edited-diffuse-Ω \\U+1234.png";}});
    result.push_back({"diffuse-Projection",[](auto& m){m.m_diffuseMapProjection=1u;}});
    result.push_back({"diffuse-Tiling",[](auto& m){m.m_diffuseMapTiling=1u;}});
    result.push_back({"diffuse-AutoTransform",[](auto& m){m.m_diffuseMapAutoTransform=0u;}});
    result.push_back({"diffuse-matrix-0",[](auto& m){m.m_diffuseMapTransform[0]=9876.5+0;}});
    result.push_back({"diffuse-matrix-1",[](auto& m){m.m_diffuseMapTransform[1]=9876.5+1;}});
    result.push_back({"diffuse-matrix-2",[](auto& m){m.m_diffuseMapTransform[2]=9876.5+2;}});
    result.push_back({"diffuse-matrix-3",[](auto& m){m.m_diffuseMapTransform[3]=9876.5+3;}});
    result.push_back({"diffuse-matrix-4",[](auto& m){m.m_diffuseMapTransform[4]=9876.5+4;}});
    result.push_back({"diffuse-matrix-5",[](auto& m){m.m_diffuseMapTransform[5]=9876.5+5;}});
    result.push_back({"diffuse-matrix-6",[](auto& m){m.m_diffuseMapTransform[6]=9876.5+6;}});
    result.push_back({"diffuse-matrix-7",[](auto& m){m.m_diffuseMapTransform[7]=9876.5+7;}});
    result.push_back({"diffuse-matrix-8",[](auto& m){m.m_diffuseMapTransform[8]=9876.5+8;}});
    result.push_back({"diffuse-matrix-9",[](auto& m){m.m_diffuseMapTransform[9]=9876.5+9;}});
    result.push_back({"diffuse-matrix-10",[](auto& m){m.m_diffuseMapTransform[10]=9876.5+10;}});
    result.push_back({"diffuse-matrix-11",[](auto& m){m.m_diffuseMapTransform[11]=9876.5+11;}});
    result.push_back({"diffuse-matrix-12",[](auto& m){m.m_diffuseMapTransform[12]=9876.5+12;}});
    result.push_back({"diffuse-matrix-13",[](auto& m){m.m_diffuseMapTransform[13]=9876.5+13;}});
    result.push_back({"diffuse-matrix-14",[](auto& m){m.m_diffuseMapTransform[14]=9876.5+14;}});
    result.push_back({"diffuse-matrix-15",[](auto& m){m.m_diffuseMapTransform[15]=9876.5+15;}});
    result.push_back({"specular-BlendFactor",[](auto& m){m.m_specularMapBlendFactor=.125;}});
    result.push_back({"specular-Source",[](auto& m){m.m_specularMapSource=0u;}});
    result.push_back({"specular-FileName",[](auto& m){m.m_specularMapFileName="edited-specular-Ω \\U+1234.png";}});
    result.push_back({"specular-Projection",[](auto& m){m.m_specularMapProjection=1u;}});
    result.push_back({"specular-Tiling",[](auto& m){m.m_specularMapTiling=1u;}});
    result.push_back({"specular-AutoTransform",[](auto& m){m.m_specularMapAutoTransform=0u;}});
    result.push_back({"specular-matrix-0",[](auto& m){m.m_specularMapTransform[0]=9876.5+0;}});
    result.push_back({"specular-matrix-1",[](auto& m){m.m_specularMapTransform[1]=9876.5+1;}});
    result.push_back({"specular-matrix-2",[](auto& m){m.m_specularMapTransform[2]=9876.5+2;}});
    result.push_back({"specular-matrix-3",[](auto& m){m.m_specularMapTransform[3]=9876.5+3;}});
    result.push_back({"specular-matrix-4",[](auto& m){m.m_specularMapTransform[4]=9876.5+4;}});
    result.push_back({"specular-matrix-5",[](auto& m){m.m_specularMapTransform[5]=9876.5+5;}});
    result.push_back({"specular-matrix-6",[](auto& m){m.m_specularMapTransform[6]=9876.5+6;}});
    result.push_back({"specular-matrix-7",[](auto& m){m.m_specularMapTransform[7]=9876.5+7;}});
    result.push_back({"specular-matrix-8",[](auto& m){m.m_specularMapTransform[8]=9876.5+8;}});
    result.push_back({"specular-matrix-9",[](auto& m){m.m_specularMapTransform[9]=9876.5+9;}});
    result.push_back({"specular-matrix-10",[](auto& m){m.m_specularMapTransform[10]=9876.5+10;}});
    result.push_back({"specular-matrix-11",[](auto& m){m.m_specularMapTransform[11]=9876.5+11;}});
    result.push_back({"specular-matrix-12",[](auto& m){m.m_specularMapTransform[12]=9876.5+12;}});
    result.push_back({"specular-matrix-13",[](auto& m){m.m_specularMapTransform[13]=9876.5+13;}});
    result.push_back({"specular-matrix-14",[](auto& m){m.m_specularMapTransform[14]=9876.5+14;}});
    result.push_back({"specular-matrix-15",[](auto& m){m.m_specularMapTransform[15]=9876.5+15;}});
    result.push_back({"reflection-BlendFactor",[](auto& m){m.m_reflectionMapBlendFactor=.125;}});
    result.push_back({"reflection-Source",[](auto& m){m.m_reflectionMapSource=0u;}});
    result.push_back({"reflection-FileName",[](auto& m){m.m_reflectionMapFileName="edited-reflection-Ω \\U+1234.png";}});
    result.push_back({"reflection-Projection",[](auto& m){m.m_reflectionMapProjection=1u;}});
    result.push_back({"reflection-Tiling",[](auto& m){m.m_reflectionMapTiling=1u;}});
    result.push_back({"reflection-AutoTransform",[](auto& m){m.m_reflectionMapAutoTransform=0u;}});
    result.push_back({"reflection-matrix-0",[](auto& m){m.m_reflectionMapTransform[0]=9876.5+0;}});
    result.push_back({"reflection-matrix-1",[](auto& m){m.m_reflectionMapTransform[1]=9876.5+1;}});
    result.push_back({"reflection-matrix-2",[](auto& m){m.m_reflectionMapTransform[2]=9876.5+2;}});
    result.push_back({"reflection-matrix-3",[](auto& m){m.m_reflectionMapTransform[3]=9876.5+3;}});
    result.push_back({"reflection-matrix-4",[](auto& m){m.m_reflectionMapTransform[4]=9876.5+4;}});
    result.push_back({"reflection-matrix-5",[](auto& m){m.m_reflectionMapTransform[5]=9876.5+5;}});
    result.push_back({"reflection-matrix-6",[](auto& m){m.m_reflectionMapTransform[6]=9876.5+6;}});
    result.push_back({"reflection-matrix-7",[](auto& m){m.m_reflectionMapTransform[7]=9876.5+7;}});
    result.push_back({"reflection-matrix-8",[](auto& m){m.m_reflectionMapTransform[8]=9876.5+8;}});
    result.push_back({"reflection-matrix-9",[](auto& m){m.m_reflectionMapTransform[9]=9876.5+9;}});
    result.push_back({"reflection-matrix-10",[](auto& m){m.m_reflectionMapTransform[10]=9876.5+10;}});
    result.push_back({"reflection-matrix-11",[](auto& m){m.m_reflectionMapTransform[11]=9876.5+11;}});
    result.push_back({"reflection-matrix-12",[](auto& m){m.m_reflectionMapTransform[12]=9876.5+12;}});
    result.push_back({"reflection-matrix-13",[](auto& m){m.m_reflectionMapTransform[13]=9876.5+13;}});
    result.push_back({"reflection-matrix-14",[](auto& m){m.m_reflectionMapTransform[14]=9876.5+14;}});
    result.push_back({"reflection-matrix-15",[](auto& m){m.m_reflectionMapTransform[15]=9876.5+15;}});
    result.push_back({"opacity-BlendFactor",[](auto& m){m.m_opacityMapBlendFactor=.125;}});
    result.push_back({"opacity-Source",[](auto& m){m.m_opacityMapSource=0u;}});
    result.push_back({"opacity-FileName",[](auto& m){m.m_opacityMapFileName="edited-opacity-Ω \\U+1234.png";}});
    result.push_back({"opacity-Projection",[](auto& m){m.m_opacityMapProjection=1u;}});
    result.push_back({"opacity-Tiling",[](auto& m){m.m_opacityMapTiling=1u;}});
    result.push_back({"opacity-AutoTransform",[](auto& m){m.m_opacityMapAutoTransform=0u;}});
    result.push_back({"opacity-matrix-0",[](auto& m){m.m_opacityMapTransform[0]=9876.5+0;}});
    result.push_back({"opacity-matrix-1",[](auto& m){m.m_opacityMapTransform[1]=9876.5+1;}});
    result.push_back({"opacity-matrix-2",[](auto& m){m.m_opacityMapTransform[2]=9876.5+2;}});
    result.push_back({"opacity-matrix-3",[](auto& m){m.m_opacityMapTransform[3]=9876.5+3;}});
    result.push_back({"opacity-matrix-4",[](auto& m){m.m_opacityMapTransform[4]=9876.5+4;}});
    result.push_back({"opacity-matrix-5",[](auto& m){m.m_opacityMapTransform[5]=9876.5+5;}});
    result.push_back({"opacity-matrix-6",[](auto& m){m.m_opacityMapTransform[6]=9876.5+6;}});
    result.push_back({"opacity-matrix-7",[](auto& m){m.m_opacityMapTransform[7]=9876.5+7;}});
    result.push_back({"opacity-matrix-8",[](auto& m){m.m_opacityMapTransform[8]=9876.5+8;}});
    result.push_back({"opacity-matrix-9",[](auto& m){m.m_opacityMapTransform[9]=9876.5+9;}});
    result.push_back({"opacity-matrix-10",[](auto& m){m.m_opacityMapTransform[10]=9876.5+10;}});
    result.push_back({"opacity-matrix-11",[](auto& m){m.m_opacityMapTransform[11]=9876.5+11;}});
    result.push_back({"opacity-matrix-12",[](auto& m){m.m_opacityMapTransform[12]=9876.5+12;}});
    result.push_back({"opacity-matrix-13",[](auto& m){m.m_opacityMapTransform[13]=9876.5+13;}});
    result.push_back({"opacity-matrix-14",[](auto& m){m.m_opacityMapTransform[14]=9876.5+14;}});
    result.push_back({"opacity-matrix-15",[](auto& m){m.m_opacityMapTransform[15]=9876.5+15;}});
    result.push_back({"bump-BlendFactor",[](auto& m){m.m_bumpMapBlendFactor=.125;}});
    result.push_back({"bump-Source",[](auto& m){m.m_bumpMapSource=0u;}});
    result.push_back({"bump-FileName",[](auto& m){m.m_bumpMapFileName="edited-bump-Ω \\U+1234.png";}});
    result.push_back({"bump-Projection",[](auto& m){m.m_bumpMapProjection=1u;}});
    result.push_back({"bump-Tiling",[](auto& m){m.m_bumpMapTiling=1u;}});
    result.push_back({"bump-AutoTransform",[](auto& m){m.m_bumpMapAutoTransform=0u;}});
    result.push_back({"bump-matrix-0",[](auto& m){m.m_bumpMapTransform[0]=9876.5+0;}});
    result.push_back({"bump-matrix-1",[](auto& m){m.m_bumpMapTransform[1]=9876.5+1;}});
    result.push_back({"bump-matrix-2",[](auto& m){m.m_bumpMapTransform[2]=9876.5+2;}});
    result.push_back({"bump-matrix-3",[](auto& m){m.m_bumpMapTransform[3]=9876.5+3;}});
    result.push_back({"bump-matrix-4",[](auto& m){m.m_bumpMapTransform[4]=9876.5+4;}});
    result.push_back({"bump-matrix-5",[](auto& m){m.m_bumpMapTransform[5]=9876.5+5;}});
    result.push_back({"bump-matrix-6",[](auto& m){m.m_bumpMapTransform[6]=9876.5+6;}});
    result.push_back({"bump-matrix-7",[](auto& m){m.m_bumpMapTransform[7]=9876.5+7;}});
    result.push_back({"bump-matrix-8",[](auto& m){m.m_bumpMapTransform[8]=9876.5+8;}});
    result.push_back({"bump-matrix-9",[](auto& m){m.m_bumpMapTransform[9]=9876.5+9;}});
    result.push_back({"bump-matrix-10",[](auto& m){m.m_bumpMapTransform[10]=9876.5+10;}});
    result.push_back({"bump-matrix-11",[](auto& m){m.m_bumpMapTransform[11]=9876.5+11;}});
    result.push_back({"bump-matrix-12",[](auto& m){m.m_bumpMapTransform[12]=9876.5+12;}});
    result.push_back({"bump-matrix-13",[](auto& m){m.m_bumpMapTransform[13]=9876.5+13;}});
    result.push_back({"bump-matrix-14",[](auto& m){m.m_bumpMapTransform[14]=9876.5+14;}});
    result.push_back({"bump-matrix-15",[](auto& m){m.m_bumpMapTransform[15]=9876.5+15;}});
    result.push_back({"refraction-BlendFactor",[](auto& m){m.m_refractionMapBlendFactor=.125;}});
    result.push_back({"refraction-Source",[](auto& m){m.m_refractionMapSource=0u;}});
    result.push_back({"refraction-FileName",[](auto& m){m.m_refractionMapFileName="edited-refraction-Ω \\U+1234.png";}});
    result.push_back({"refraction-Projection",[](auto& m){m.m_refractionMapProjection=1u;}});
    result.push_back({"refraction-Tiling",[](auto& m){m.m_refractionMapTiling=1u;}});
    result.push_back({"refraction-AutoTransform",[](auto& m){m.m_refractionMapAutoTransform=0u;}});
    result.push_back({"refraction-matrix-0",[](auto& m){m.m_refractionMapTransform[0]=9876.5+0;}});
    result.push_back({"refraction-matrix-1",[](auto& m){m.m_refractionMapTransform[1]=9876.5+1;}});
    result.push_back({"refraction-matrix-2",[](auto& m){m.m_refractionMapTransform[2]=9876.5+2;}});
    result.push_back({"refraction-matrix-3",[](auto& m){m.m_refractionMapTransform[3]=9876.5+3;}});
    result.push_back({"refraction-matrix-4",[](auto& m){m.m_refractionMapTransform[4]=9876.5+4;}});
    result.push_back({"refraction-matrix-5",[](auto& m){m.m_refractionMapTransform[5]=9876.5+5;}});
    result.push_back({"refraction-matrix-6",[](auto& m){m.m_refractionMapTransform[6]=9876.5+6;}});
    result.push_back({"refraction-matrix-7",[](auto& m){m.m_refractionMapTransform[7]=9876.5+7;}});
    result.push_back({"refraction-matrix-8",[](auto& m){m.m_refractionMapTransform[8]=9876.5+8;}});
    result.push_back({"refraction-matrix-9",[](auto& m){m.m_refractionMapTransform[9]=9876.5+9;}});
    result.push_back({"refraction-matrix-10",[](auto& m){m.m_refractionMapTransform[10]=9876.5+10;}});
    result.push_back({"refraction-matrix-11",[](auto& m){m.m_refractionMapTransform[11]=9876.5+11;}});
    result.push_back({"refraction-matrix-12",[](auto& m){m.m_refractionMapTransform[12]=9876.5+12;}});
    result.push_back({"refraction-matrix-13",[](auto& m){m.m_refractionMapTransform[13]=9876.5+13;}});
    result.push_back({"refraction-matrix-14",[](auto& m){m.m_refractionMapTransform[14]=9876.5+14;}});
    result.push_back({"refraction-matrix-15",[](auto& m){m.m_refractionMapTransform[15]=9876.5+15;}});
    result.push_back({"normal-BlendFactor",[](auto& m){m.m_normalMapBlendFactor=.125;}});
    result.push_back({"normal-Source",[](auto& m){m.m_normalMapSource=1u;}});
    result.push_back({"normal-FileName",[](auto& m){m.m_normalMapFileName="edited-normal-Ω \\U+1234.png";}});
    result.push_back({"normal-Projection",[](auto& m){m.m_normalMapProjection=1u;}});
    result.push_back({"normal-Tiling",[](auto& m){m.m_normalMapTiling=1u;}});
    result.push_back({"normal-AutoTransform",[](auto& m){m.m_normalMapAutoTransform=0u;}});
    result.push_back({"normal-matrix-0",[](auto& m){m.m_normalMapTransform[0]=9876.5+0;}});
    result.push_back({"normal-matrix-1",[](auto& m){m.m_normalMapTransform[1]=9876.5+1;}});
    result.push_back({"normal-matrix-2",[](auto& m){m.m_normalMapTransform[2]=9876.5+2;}});
    result.push_back({"normal-matrix-3",[](auto& m){m.m_normalMapTransform[3]=9876.5+3;}});
    result.push_back({"normal-matrix-4",[](auto& m){m.m_normalMapTransform[4]=9876.5+4;}});
    result.push_back({"normal-matrix-5",[](auto& m){m.m_normalMapTransform[5]=9876.5+5;}});
    result.push_back({"normal-matrix-6",[](auto& m){m.m_normalMapTransform[6]=9876.5+6;}});
    result.push_back({"normal-matrix-7",[](auto& m){m.m_normalMapTransform[7]=9876.5+7;}});
    result.push_back({"normal-matrix-8",[](auto& m){m.m_normalMapTransform[8]=9876.5+8;}});
    result.push_back({"normal-matrix-9",[](auto& m){m.m_normalMapTransform[9]=9876.5+9;}});
    result.push_back({"normal-matrix-10",[](auto& m){m.m_normalMapTransform[10]=9876.5+10;}});
    result.push_back({"normal-matrix-11",[](auto& m){m.m_normalMapTransform[11]=9876.5+11;}});
    result.push_back({"normal-matrix-12",[](auto& m){m.m_normalMapTransform[12]=9876.5+12;}});
    result.push_back({"normal-matrix-13",[](auto& m){m.m_normalMapTransform[13]=9876.5+13;}});
    result.push_back({"normal-matrix-14",[](auto& m){m.m_normalMapTransform[14]=9876.5+14;}});
    result.push_back({"normal-matrix-15",[](auto& m){m.m_normalMapTransform[15]=9876.5+15;}});
    return result;
}
Tags fullRecipe(const std::filesystem::path& dir,const std::string& version) {
    auto result=recipe(dir,version,false);Tags tail{{293,"1"},{272,"2"},{273,"3"},{300,"opaque-procedure"},
        {291,"1"},{271,"123"},{469,"0.875"},{301,"opaque-text"},{62,"5"},{420,"1122867"},{430,"GeneratedBook$Azure"},
        {292,"1"},{270,"4"},{148,"0.33"},{90,"123456789"},{468,"0.77"},{93,"17"},{94,"1056816"},{309,"opaque-extension"}};
    std::vector<std::size_t> ends;
    for(std::size_t i=0;i<result.size();++i)if(result[i]==std::make_pair(0,std::string("MATERIAL"))){
        auto end=i+1u;while(end<result.size()&&result[end].first!=0)++end;ends.push_back(end);i=end-1u;
    }
    for(auto i=ends.rbegin();i!=ends.rend();++i)result.insert(result.begin()+static_cast<std::ptrdiff_t>(*i),tail.begin(),tail.end());
    return result;
}
Tags physicalTags(const std::filesystem::path& path,bool binary) {
    if(!binary)return tags(path);
    std::ifstream file(path,std::ios::binary);const std::string bytes((std::istreambuf_iterator<char>(file)),{});
    // Decode the same captured bytes used to inspect the raw numeric fields.
    std::istringstream input(bytes,std::ios::binary);
    Tags result;
    for(const auto& field:binaryWire(input)) {
        const auto little=[&](unsigned width){std::uint64_t value=0u;for(unsigned i=0;i<width;++i)value|=static_cast<std::uint64_t>(static_cast<unsigned char>(bytes.at(field.value+i)))<<(i*8u);return value;};
        std::string text=field.text;
        switch(dxfValueKindForCode(field.code)) {
        case DxfValueKind::Dbl:{const auto bits=little(8u);double value=0;std::memcpy(&value,&bits,sizeof(value));text=std::to_string(value);break;}
        case DxfValueKind::I16:text=std::to_string(static_cast<std::int16_t>(little(2u)));break;
        case DxfValueKind::I32:text=std::to_string(static_cast<std::int32_t>(little(4u)));break;
        case DxfValueKind::I64:text=std::to_string(static_cast<std::int64_t>(little(8u)));break;
        case DxfValueKind::Bln:text=std::to_string(little(1u));break;
        default:break;
        }
        result.emplace_back(field.code,std::move(text));
    }
    return result;
}
std::string encodedText(const std::string& text,const std::string& version,bool binary,const std::string& page="") {
    std::ostringstream stream;std::unique_ptr<dxfWriter> writer=binary?std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream)):std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion(version,true);writer->setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
    if(!page.empty())writer->setCodePage(page);
    if(!writer->writeUtf8String(1,text))throw std::runtime_error("material text recipe encoding failed");
    const auto value=stream.str();if(binary)return value.substr(2u,value.size()-3u);
    const auto begin=value.find('\n');return value.substr(begin+1u,value.size()-begin-2u);
}
DRW_RawDxfObject& raw(dx_data& data){return data.rawMaterialObjects.front();}
void clearSpelling(DRW_RawDxfObject& value){value.hasRawValues=false;value.rawValues.clear();}
void rawFactor(dx_data& data,double value){auto& record=raw(data);for(auto& field:record.groups)if(field.code()==40){field=DRW_Variant(40,value);break;}clearSpelling(record);}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,values=0u,presence=0u,compositions=0u,refusals=0u,retries=0u,callbacks=0u,lexical=0u,corruptions=0u,signedZeros=0u,opaqueReplays=0u,allocationFaults=0u,baselineSwaps=0u,textProfiles=0u;
    const auto fail=[&](int line){materialAllocationCountdown=-1;std::cerr<<"MATERIAL body line="<<line<<" profiles="<<profiles<<" values="<<values<<" presence="<<presence<<" callbacks="<<callbacks<<'\n';return false;};
    const auto all=edits();
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        dx_iface adapter;dx_data data;
        if(!write(input,fullRecipe(dir,version),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        for(const auto& edit:all)edit.second(data.materials.front());
        if(!adapter.fileExport(output.string(),v,binary,&data,false))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false))return fail(__LINE__);
        const auto& m=actual.materials.front();
        if(m.m_ambientColorFactor!=.125||m.m_ambientColorValue!=0xF12345ABu||m.m_diffuseColorValue!=0xE12345ABu||m.m_specularColorValue!=0xD12345ABu
            ||m.m_description!="edited-description-Ω \\U+1234"||m.m_illuminationModel!=-17||m.m_channelFlags!=-33
            ||m.m_finalGatherMode!=7||m.m_normalMapMethod!=7||m.m_mapUTile!=7)return fail(__LINE__);
        if(m.m_diffuseMapFileName!="edited-diffuse-Ω \\U+1234.png"||m.m_diffuseMapBlendFactor!=.125||m.m_diffuseMapProjection!=1u||m.m_diffuseMapTiling!=1u||m.m_diffuseMapAutoTransform!=0u)return fail(__LINE__);
        for(std::size_t i=0;i<16u;++i)if(m.m_diffuseMapTransform[i]!=9876.5+i)return fail(__LINE__);
        if(m.m_specularMapFileName!="edited-specular-Ω \\U+1234.png"||m.m_specularMapBlendFactor!=.125||m.m_specularMapProjection!=1u||m.m_specularMapTiling!=1u||m.m_specularMapAutoTransform!=0u)return fail(__LINE__);
        for(std::size_t i=0;i<16u;++i)if(m.m_specularMapTransform[i]!=9876.5+i)return fail(__LINE__);
        if(m.m_reflectionMapFileName!="edited-reflection-Ω \\U+1234.png"||m.m_reflectionMapBlendFactor!=.125||m.m_reflectionMapProjection!=1u||m.m_reflectionMapTiling!=1u||m.m_reflectionMapAutoTransform!=0u)return fail(__LINE__);
        for(std::size_t i=0;i<16u;++i)if(m.m_reflectionMapTransform[i]!=9876.5+i)return fail(__LINE__);
        if(m.m_opacityMapFileName!="edited-opacity-Ω \\U+1234.png"||m.m_opacityMapBlendFactor!=.125||m.m_opacityMapProjection!=1u||m.m_opacityMapTiling!=1u||m.m_opacityMapAutoTransform!=0u)return fail(__LINE__);
        for(std::size_t i=0;i<16u;++i)if(m.m_opacityMapTransform[i]!=9876.5+i)return fail(__LINE__);
        if(m.m_bumpMapFileName!="edited-bump-Ω \\U+1234.png"||m.m_bumpMapBlendFactor!=.125||m.m_bumpMapProjection!=1u||m.m_bumpMapTiling!=1u||m.m_bumpMapAutoTransform!=0u)return fail(__LINE__);
        for(std::size_t i=0;i<16u;++i)if(m.m_bumpMapTransform[i]!=9876.5+i)return fail(__LINE__);
        if(m.m_refractionMapFileName!="edited-refraction-Ω \\U+1234.png"||m.m_refractionMapBlendFactor!=.125||m.m_refractionMapProjection!=1u||m.m_refractionMapTiling!=1u||m.m_refractionMapAutoTransform!=0u)return fail(__LINE__);
        for(std::size_t i=0;i<16u;++i)if(m.m_refractionMapTransform[i]!=9876.5+i)return fail(__LINE__);
        if(m.m_normalMapFileName!="edited-normal-Ω \\U+1234.png"||m.m_normalMapBlendFactor!=.125||m.m_normalMapProjection!=1u||m.m_normalMapTiling!=1u||m.m_normalMapAutoTransform!=0u)return fail(__LINE__);
        for(std::size_t i=0;i<16u;++i)if(m.m_normalMapTransform[i]!=9876.5+i)return fail(__LINE__);
        // Independent wire checks constrain reused 3/43/270/271 and opaque
        // procedure roles without asking the owning parser to prove itself.
        const auto fields=physicalTags(output,binary);bool selected=false;std::map<int,std::vector<std::string>> body;
        for(const auto& field:fields){if(field.first==0){if(selected)break;selected=field.second=="MATERIAL";continue;}if(selected)body[field.first].push_back(field.second);}
        if(body[3].size()!=2u||body[43].size()!=32u||body[270].size()!=3u||body[271].size()!=3u
            ||body[300]!=std::vector<std::string>{"opaque-procedure"}||body[301]!=std::vector<std::string>{"opaque-text"}
            ||body[469].size()!=1u||std::stod(body[469][0])!=.875||std::stoll(body[271][2])!=123
            ||std::stoll(body[90].back())!=123456789||std::stod(body[43][7])!=9883.5||std::stod(body[43][23])!=9883.5)return fail(__LINE__);
        values+=all.size();++profiles;++readbacks;
    }
    // Semantic strings have distinct ASCII caret and binary byte contracts.
    // Exercise all nine represented text fields in both directions, with and
    // without edits, rather than treating source binary text as ASCII tokens.
    const std::vector<std::string> textValues{"literal^A_Ω\\U+1234",std::string("control")+char(1)+"_value","carets^^?^_Ω"};
    const std::vector<UTF8STRING DRW_Material::*> textFiles{&DRW_Material::m_diffuseMapFileName,&DRW_Material::m_specularMapFileName,&DRW_Material::m_reflectionMapFileName,
        &DRW_Material::m_opacityMapFileName,&DRW_Material::m_bumpMapFileName,&DRW_Material::m_refractionMapFileName,&DRW_Material::m_normalMapFileName};
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool edit:{false,true})for(const auto& text:textValues) {
        auto fields=fullRecipe(dir,version);const std::string name="Caret^A_Ω",fileName=text+".png";
        const auto nameWire=encodedText(name,version,sourceBinary),textWire=encodedText(text,version,sourceBinary),fileWire=encodedText(fileName,version,sourceBinary);
        bool selected=false;unsigned materials=0u;
        const std::set<std::string> oldFiles{"diffuse-map.png","specular-map.hdr","reflection-map.exr","opacity-map.png","bump-map.png","refraction-map.exr","normal-map.png"};
        for(auto& field:fields){
            if(field.first==0){if(field.second=="MATERIAL")selected=++materials==1u;else selected=false;}
            if(field.first==3&&field.second=="Paint")field.second=nameWire;
            if(selected){if(field.first==1)field.second=nameWire;else if(field.first==2)field.second=textWire;else if(oldFiles.count(field.second))field.second=fileWire;}
        }
        dx_iface adapter;dx_data data;if(!write(input,fields,sourceBinary,version)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& material=data.materials.front();if(material.m_name!=name||material.m_description!=text)return fail(__LINE__);
        for(auto field:textFiles)if(material.*field!=fileName)return fail(__LINE__);
        const std::string wantedName=edit?"Edited^A_Ω":name,wantedText=edit?"edited-"+text:text,wantedFile=edit?"edited-"+fileName:fileName;
        if(edit){material.m_name=wantedName;material.m_description=wantedText;for(auto field:textFiles)material.*field=wantedFile;
            for(auto& dict:data.dictionaries)for(auto& entry:dict.m_entries)if(entry.m_handle==2u)entry.m_name=wantedName;}
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        if(!adapter.fileExport(output.string(),v,binary,&data,false))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||actual.materials.front().m_name!=wantedName||actual.materials.front().m_description!=wantedText)return fail(__LINE__);
        for(auto field:textFiles)if(actual.materials.front().*field!=wantedFile)return fail(__LINE__);
        ++readbacks;++textProfiles;
    }
    // Each represented scalar/map/matrix edit is also isolated, so a missing
    // writer branch cannot hide behind another field's changed boundary.
    for(bool binary:{false,true})for(const auto& edit:all){
        dx_iface adapter;dx_data data;if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        edit.second(data.materials.front());
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)){std::cerr<<edit.first<<'\n';return fail(__LINE__);}
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false))return fail(__LINE__);
        auto expected=actual.materials.front();edit.second(expected);
        // Test the active value through the individual edit's idempotence;
        // the combined profiles above supply independent literal wire proof.
        if(!dxfMaterial::sameState(expected,actual.materials.front()))return fail(__LINE__);
        ++values;++readbacks;
    }
    const std::vector<bool DRW_Material::*> flags={
        &DRW_Material::m_hasAmbientColorMethod,
        &DRW_Material::m_hasAmbientColorFactor,
        &DRW_Material::m_hasAmbientColorValue,
        &DRW_Material::m_hasDiffuseColorMethod,
        &DRW_Material::m_hasDiffuseColorFactor,
        &DRW_Material::m_hasDiffuseColorValue,
        &DRW_Material::m_hasDiffuseMapBlendFactor,
        &DRW_Material::m_hasDiffuseMapSource,
        &DRW_Material::m_hasDiffuseMapFileName,
        &DRW_Material::m_hasDiffuseMapProjection,
        &DRW_Material::m_hasDiffuseMapTiling,
        &DRW_Material::m_hasDiffuseMapAutoTransform,
        &DRW_Material::m_hasDiffuseMapTransform,
        &DRW_Material::m_hasSpecularGlossFactor,
        &DRW_Material::m_hasSpecularColorMethod,
        &DRW_Material::m_hasSpecularColorFactor,
        &DRW_Material::m_hasSpecularColorValue,
        &DRW_Material::m_hasSpecularMapBlendFactor,
        &DRW_Material::m_hasSpecularMapSource,
        &DRW_Material::m_hasSpecularMapFileName,
        &DRW_Material::m_hasSpecularMapProjection,
        &DRW_Material::m_hasSpecularMapTiling,
        &DRW_Material::m_hasSpecularMapAutoTransform,
        &DRW_Material::m_hasSpecularMapTransform,
        &DRW_Material::m_hasReflectionMapBlendFactor,
        &DRW_Material::m_hasReflectionMapSource,
        &DRW_Material::m_hasReflectionMapFileName,
        &DRW_Material::m_hasReflectionMapProjection,
        &DRW_Material::m_hasReflectionMapTiling,
        &DRW_Material::m_hasReflectionMapAutoTransform,
        &DRW_Material::m_hasReflectionMapTransform,
        &DRW_Material::m_hasOpacityPercent,
        &DRW_Material::m_hasOpacityMapBlendFactor,
        &DRW_Material::m_hasOpacityMapSource,
        &DRW_Material::m_hasOpacityMapFileName,
        &DRW_Material::m_hasOpacityMapProjection,
        &DRW_Material::m_hasOpacityMapTiling,
        &DRW_Material::m_hasOpacityMapAutoTransform,
        &DRW_Material::m_hasOpacityMapTransform,
        &DRW_Material::m_hasBumpMapBlendFactor,
        &DRW_Material::m_hasBumpMapSource,
        &DRW_Material::m_hasBumpMapFileName,
        &DRW_Material::m_hasBumpMapProjection,
        &DRW_Material::m_hasBumpMapTiling,
        &DRW_Material::m_hasBumpMapAutoTransform,
        &DRW_Material::m_hasBumpMapTransform,
        &DRW_Material::m_hasRefractionIndex,
        &DRW_Material::m_hasRefractionMapBlendFactor,
        &DRW_Material::m_hasRefractionMapSource,
        &DRW_Material::m_hasRefractionMapFileName,
        &DRW_Material::m_hasRefractionMapProjection,
        &DRW_Material::m_hasRefractionMapTiling,
        &DRW_Material::m_hasRefractionMapAutoTransform,
        &DRW_Material::m_hasRefractionMapTransform,
        &DRW_Material::m_hasColorBleedScale,
        &DRW_Material::m_hasIndirectDumpScale,
        &DRW_Material::m_hasReflectanceScale,
        &DRW_Material::m_hasTransmittanceScale,
        &DRW_Material::m_hasTwoSidedMaterial,
        &DRW_Material::m_hasMaterialsAnonymous,
        &DRW_Material::m_hasLuminance,
        &DRW_Material::m_hasLuminanceMode,
        &DRW_Material::m_hasNormalMapMethod,
        &DRW_Material::m_hasNormalMapStrength,
        &DRW_Material::m_hasNormalMapBlendFactor,
        &DRW_Material::m_hasNormalMapSource,
        &DRW_Material::m_hasNormalMapFileName,
        &DRW_Material::m_hasNormalMapProjection,
        &DRW_Material::m_hasNormalMapTiling,
        &DRW_Material::m_hasNormalMapAutoTransform,
        &DRW_Material::m_hasNormalMapTransform,
        &DRW_Material::m_hasGlobalIlluminationMode,
        &DRW_Material::m_hasFinalGatherMode,
        &DRW_Material::m_hasGenProcTableEnd,
        &DRW_Material::m_hasMapUTile,
        &DRW_Material::m_hasTranslucence,
        &DRW_Material::m_hasReflectivity,
        &DRW_Material::m_hasIlluminationModel,
        &DRW_Material::m_hasChannelFlags
    };
    for(bool binary:{false,true})for(auto flag:flags){
        dx_iface adapter;dx_data data;if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& material=data.materials.front();material.*flag=false;sentinel(output);
        const bool dependent=flag==&DRW_Material::m_hasGenProcTableEnd;
        const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false);
        if(dependent){if(exported||!kept(output))return fail(__LINE__);++refusals;}
        else {dx_iface reader;dx_data actual;if(!exported||!reader.fileImport(output.string(),&actual,false)||actual.materials.front().*flag)return fail(__LINE__);++readbacks;++presence;}
        material.*flag=true;if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
    }
    // Start with genuinely absent optional source fields, then synthesize them
    // at their semantic boundary. New matrices use all16 explicit typed values.
    auto minimal=fullRecipe(dir,"AC1027");bool selected=false;
    minimal.erase(std::remove_if(minimal.begin(),minimal.end(),[&](const auto& field){
        if(field.first==0){selected=field.second=="MATERIAL";return false;}
        return selected&&field.first!=5&&field.first!=330&&field.first!=100&&field.first!=1&&field.first!=2;
    }),minimal.end());
    for(bool binary:{false,true})for(auto flag:flags) {
        dx_iface adapter;dx_data data;if(!write(input,minimal,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& material=data.materials.front();material.*flag=true;
        if(flag==&DRW_Material::m_hasLuminanceMode||flag==&DRW_Material::m_hasNormalMapMethod
            ||flag==&DRW_Material::m_hasNormalMapBlendFactor||flag==&DRW_Material::m_hasNormalMapSource
            ||flag==&DRW_Material::m_hasNormalMapFileName||flag==&DRW_Material::m_hasNormalMapProjection
            ||flag==&DRW_Material::m_hasNormalMapTiling||flag==&DRW_Material::m_hasNormalMapAutoTransform
            ||flag==&DRW_Material::m_hasNormalMapTransform||flag==&DRW_Material::m_hasGlobalIlluminationMode
            ||flag==&DRW_Material::m_hasFinalGatherMode||flag==&DRW_Material::m_hasMapUTile)material.m_hasLuminance=true;
        if(flag==&DRW_Material::m_hasMapUTile||flag==&DRW_Material::m_hasTranslucence
            ||flag==&DRW_Material::m_hasReflectivity||flag==&DRW_Material::m_hasIlluminationModel
            ||flag==&DRW_Material::m_hasChannelFlags)material.m_hasGenProcTableEnd=true;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||!(actual.materials.front().*flag))return fail(__LINE__);
        ++presence;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned mode=0u;mode<8u;++mode){
        dx_iface adapter;dx_data data;if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto saved=raw(data);
        rawFactor(data,.25);if(mode==1u)data.materials.front().m_reflectivity=.625;
        if(mode==2u)data.materials.front().m_ambientColorFactor=.25;
        if(mode==3u)data.materials.front().m_ambientColorFactor=.5;
        if(mode==4u){data.materials.front().m_name="Renamed";for(auto& dict:data.dictionaries)for(auto& entry:dict.m_entries)if(entry.m_handle==2u)entry.m_name="Renamed";}
        if(mode==5u){for(auto& field:raw(data).groups)if(field.code()==1)field=DRW_Variant(1,UTF8STRING("RawRenamed"));for(auto& dict:data.dictionaries)for(auto& entry:dict.m_entries)if(entry.m_handle==2u)entry.m_name="RawRenamed";}
        if(mode==6u){data.materials.front().m_description="TypedDescription";for(auto& field:raw(data).groups)if(field.code()==301)field=DRW_Variant(301,UTF8STRING("RawProcedureText"));}
        if(mode==7u){auto& groups=raw(data).groups;groups.erase(std::remove_if(groups.begin(),groups.end(),[](const auto& field){return field.code()==40;}),groups.end());data.materials.front().m_ambientColorFactor=.5;}
        sentinel(output);const bool exported=adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false);
        if(mode==3u||mode==7u){if(exported||!kept(output))return fail(__LINE__);++refusals;data.materials.front().m_ambientColorFactor=.25;if(mode==7u){raw(data)=saved;rawFactor(data,.25);}}
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||actual.materials.front().m_ambientColorFactor!=.25
            ||(mode==1u&&actual.materials.front().m_reflectivity!=.625)||(mode==4u&&actual.materials.front().m_name!="Renamed")
            ||(mode==5u&&actual.materials.front().m_name!="RawRenamed")||(mode==6u&&actual.materials.front().m_description!="TypedDescription"))return fail(__LINE__);
        ++compositions;++retries;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned mode=0u;mode<13u;++mode) {
        dx_iface adapter;dx_data data;if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& material=data.materials.front();const auto saved=material;
        if(mode==0u)material.m_ambientColorFactor=std::numeric_limits<double>::quiet_NaN();
        if(mode==1u)material.m_diffuseMapAutoTransform=8u;
        if(mode==2u)material.m_normalMapSource=2u;
        if(mode==3u)material.m_normalMapFileName=std::string("nul\0file",8u);
        if(mode==4u)material.m_refractionMapTransform[3]=std::numeric_limits<double>::infinity();
        if(mode==5u)material.m_name="UncoupledRename";
        const std::vector<UTF8STRING DRW_Material::*> files{&DRW_Material::m_diffuseMapFileName,&DRW_Material::m_specularMapFileName,&DRW_Material::m_reflectionMapFileName,
            &DRW_Material::m_opacityMapFileName,&DRW_Material::m_bumpMapFileName,&DRW_Material::m_refractionMapFileName,&DRW_Material::m_normalMapFileName};
        if(mode>=6u)(material.*files[mode-6u]).assign(DRW::kMaxDxfBinaryPayloadBytes/64u,'x');
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++refusals;
        material=saved;if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned mode=0u;mode<8u;++mode){
        Editing adapter;adapter.phase=phase;dx_data data;if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto saved=data.materials.front();const auto source=raw(data);
        adapter.change=[&]{auto& m=data.materials.front();if(mode==0u)m.m_reflectivity=.125;if(mode==1u)m.m_normalMapFileName="late";
            if(mode==2u)m.m_diffuseMapTransform[15]=9000;if(mode==3u)m.m_hasChannelFlags=false;if(mode==4u)m.m_ambientColorValue=0u;
            if(mode==5u)m.m_opacityMapBlendFactor=.125;if(mode==6u)m.m_reflectionMapProjection=1u;if(mode==7u)rawFactor(data,.125);};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.materials.front()=saved;raw(data)=source;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0;phase<4u;++phase) {
        Editing adapter;adapter.phase=phase;dx_data data,other;dx_iface importer;
        if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto alternate=fullRecipe(dir,"AC1027");bool selected=false,changed=false;
        for(auto& field:alternate){if(field.first==0)selected=field.second=="MATERIAL";if(selected&&!changed&&field.first==40){field.second=".125";changed=true;}}
        if(!write(input,alternate,binary,"AC1027")||!importer.fileImport(input.string(),&other,false))return fail(__LINE__);
        data.materials.front().m_ambientColorFactor=.125;
        other.materials=data.materials;other.rawMaterialObjects=data.rawMaterialObjects;other.materialImport=data.materialImport;
        adapter.change=[&]{
            // Keep the original owned block pointers while assigning the rest
            // of a real imported container. Public material snapshots match;
            // the new immutable import baseline gives those edits new meaning.
            auto* root=data.mBlock;auto blocks=std::move(data.blocks);
            data=other;data.mBlock=root;data.blocks=std::move(blocks);
        };
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);
        ++callbacks;++baselineSwaps;adapter.active=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||actual.materials.front().m_ambientColorFactor!=.8)return fail(__LINE__);
        ++retries;++readbacks;
    }
    for(bool binary:{false,true})for(bool negative:{false,true}) {
        auto fields=fullRecipe(dir,"AC1027");for(auto& field:fields)if(field.first==465)field.second=negative?"-0":"0";
        dx_iface adapter;dx_data data;if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(std::signbit(data.materials.front().m_normalMapStrength)!=negative)return fail(__LINE__);
        data.materials.front().m_normalMapStrength=negative?0.0:-0.0;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||std::signbit(actual.materials.front().m_normalMapStrength)==negative)return fail(__LINE__);
        ++signedZeros;++readbacks;++values;
    }
    for(bool binary:{false,true})for(unsigned mode=0;mode<2u;++mode) {
        auto fields=recipe(dir,"AC1027",false);std::vector<std::size_t> ends;
        for(std::size_t i=0;i<fields.size();++i)if(fields[i]==std::make_pair(0,std::string("MATERIAL"))){auto end=i+1u;while(end<fields.size()&&fields[end].first!=0)++end;ends.push_back(end);i=end-1u;}
        const Tags extra=mode?Tags{{100,"AcDbFutureMaterial"},{309,"opaque-extension"}}:Tags{{300,"opaque-unrepresented-tail"}};
        for(auto i=ends.rbegin();i!=ends.rend();++i)fields.insert(fields.begin()+static_cast<std::ptrdiff_t>(*i),extra.begin(),extra.end());
        dx_iface adapter;dx_data data;if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false))return fail(__LINE__);++opaqueReplays;++readbacks;
        const auto saved=data.materials.front();data.materials.front().m_ambientColorFactor=.125;sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++refusals;
        data.materials.front()=saved;if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
    }
    // Preserve an unusual source numeric spelling while changing another field.
    auto fields=fullRecipe(dir,"AC1027");for(auto& field:fields)if(field.first==40)field.second=" +8.0000000000000004e-1 ";
    {std::ofstream file(input,std::ios::binary);for(const auto& field:fields)file<<field.first<<'\n'<<field.second<<'\n';if(!file)return fail(__LINE__);}
    {dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.materials.front().m_reflectivity=.125;if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false))return fail(__LINE__);
        bool selected=false;for(const auto& field:tags(output)){
            if(field.first==0)selected=field.second=="MATERIAL";
            if(selected&&field.first==40){if(field.second!=" +8.0000000000000004e-1 ")return fail(__LINE__);++lexical;}
        }
    }
    for(bool binary:{false,true}) {
        OutputReplay adapter;adapter.binary=binary;adapter.previous=dir/(binary?"proof-binary.dxf":"proof-ascii.dxf");dx_data data;
        if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.materials.front().m_ambientColorFactor=.125;
        dx_iface initial;if(!initial.fileExport(adapter.previous.string(),DRW::AC1027,binary,&data,false)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        corruptions+=adapter.corruptions;
    }
    // Persistent failure in the actual facade preparation helper, before any
    // writer is active. Each failure is followed by a complete corrected export
    // and readback through the same adapter. This is a capped allocation prefix.
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.materials.front().m_reflectivity=.125;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        for(long offset=0;offset<128;++offset) {
            const auto before=materialFailedAllocations;sentinel(output);
            if(A::prepareBody(adapter,offset,binary)||materialFailedAllocations==before||!kept(output))return fail(__LINE__);++allocationFaults;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
            dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||actual.materials.front().m_reflectivity!=.125)return fail(__LINE__);
            ++retries;++readbacks;
        }
    }
    std::cout<<"MATERIAL body profiles="<<profiles<<"; values="<<values<<"; presence="<<presence<<"; readbacks="<<readbacks
        <<"; compositions="<<compositions<<"; refusals="<<refusals<<"; callbacks="<<callbacks<<"; retries="<<retries<<"; lexical="<<lexical<<"; corruptions="<<corruptions
        <<"; signedZeros="<<signedZeros<<"; opaqueReplays="<<opaqueReplays<<"; allocationFaults="<<allocationFaults<<"; baselineSwaps="<<baselineSwaps<<"; textProfiles="<<textProfiles<<'\n';
    return true;
}
}

void testMaterialBodyTransactions(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-material-body-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);bool passed=false;
    try {passed=materialBodyControls::run(dir);}catch(const std::exception& error){std::cerr<<"MATERIAL control error: "<<error.what()<<'\n';}
    t.expect(passed,"MATERIAL typed body edits survive export");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}
    else std::cerr<<"MATERIAL body evidence: "<<dir<<'\n';
}

namespace materialNormalBoundaryControls {
using namespace materialBodyControls;
Tags alternate(const std::filesystem::path& dir,const std::string& version,unsigned modes=3u) {
    const auto source=fullRecipe(dir,version);Tags result;
    bool selected=false,header=false;
    for(const auto& field:source) {
        if(field.first==0){selected=field.second=="MATERIAL";header=false;}
        if(selected&&field.first==464){header=true;continue;}
        if(header&&(field.first==270||field.first==271))continue;
        result.push_back(field);
        if(selected&&field.first==465){
            header=false;
            if(modes&1u)result.emplace_back(270,"3");
            if(modes&2u)result.emplace_back(271,"2");
        }
    }
    return result;
}
bool proof(const std::filesystem::path& path,bool binary,bool luminance,
           bool mode,bool method,int wantedMode,int wantedMethod) {
    bool selected=false,normal=false,procedure=false;
    std::vector<int> bumpModes,bumpMethods,normalModes,normalMethods;
    unsigned luminances=0u,strengths=0u;std::vector<double> normalMatrix;
    std::vector<std::string> normalFiles;
    for(const auto& field:physicalTags(path,binary)) {
        if(field.first==0){if(selected)break;selected=field.second=="MATERIAL";continue;}
        if(!selected)continue;
        if(field.first==464){normal=true;++luminances;}
        if(field.first==465){normal=true;++strengths;}
        if(field.first==300||field.first==292)procedure=true;
        if(procedure)continue;
        if(field.first==270)(normal?normalModes:bumpModes).push_back(std::stoi(field.second));
        if(field.first==271)(normal?normalMethods:bumpMethods).push_back(std::stoi(field.second));
        if(normal&&field.first==3)normalFiles.push_back(field.second);
        if(normal&&field.first==43)normalMatrix.push_back(std::stod(field.second));
    }
    return luminances==(luminance?1u:0u)&&strengths==1u
        &&bumpModes==std::vector<int>{2}&&bumpMethods==std::vector<int>{3}
        &&normalModes==(mode?std::vector<int>{wantedMode}:std::vector<int>{})
        &&normalMethods==(method?std::vector<int>{wantedMethod}:std::vector<int>{})
        &&normalFiles.size()==1u&&normalMatrix.size()==16u;
}
bool readback(const std::filesystem::path& path,bool luminance,bool mode,bool method,
              int wantedMode,int wantedMethod) {
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false)||data.materials.size()!=2u)return false;
    const auto& value=data.materials.front();
    return value.m_hasLuminance==luminance&&value.m_hasNormalMapStrength
        &&value.m_hasLuminanceMode==mode&&value.m_hasNormalMapMethod==method
        &&(!mode||value.m_luminanceMode==wantedMode)&&(!method||value.m_normalMapMethod==wantedMethod)
        &&value.m_bumpMapProjection==2u&&value.m_bumpMapTiling==3u
        &&value.m_diffuseMapFileName=="diffuse-map.png"&&value.m_normalMapFileName=="normal-map.png"
        &&value.m_diffuseMapTransform[15]==115.0&&value.m_normalMapTransform[15]==215.0
        &&value.m_hasMapUTile&&value.m_mapUTile==4;
}
struct Direct:dx_iface {
    DRW_Material material;bool written=false;
    void writeHeader(DRW_Header& header)override{header.vars.clear();}
    void writeBlockRecords()override{}
    void writeObjects()override{written=dxfW->writeMaterial(&material);}
    // This control calls dxfRW directly, without preparing dx_iface's
    // whole-document graph transaction.
    bool finalizeDxfWrite()override{return written;}
};
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,insertions=0u,removals=0u,readbacks=0u,refusals=0u,retries=0u,callbacks=0u,direct=0u,transitions=0u,compositions=0u,lexical=0u,corruptions=0u;
    const auto fail=[&](int line){std::cerr<<"MATERIAL boundary line="<<line<<" profiles="<<profiles<<" insertions="<<insertions<<" removals="<<removals<<'\n';return false;};
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        for(unsigned modes=0u;modes<4u;++modes) {
            dx_iface adapter;dx_data data;if(!write(input,alternate(dir,version,modes),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
            auto& value=data.materials.front();if(value.m_hasLuminance||value.m_hasLuminanceMode!=bool(modes&1u)||value.m_hasNormalMapMethod!=bool(modes&2u))return fail(__LINE__);
            value.m_luminanceMode=-7;value.m_hasLuminanceMode=true;value.m_normalMapMethod=7;value.m_hasNormalMapMethod=true;
            if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,false,true,true,-7,7)||!readback(output,false,true,true,-7,7))return fail(__LINE__);
            ++profiles;++readbacks;insertions+=2u-unsigned(bool(modes&1u))-unsigned(bool(modes&2u));
            for(unsigned keep=0u;keep<4u;++keep) {
                value.m_hasLuminanceMode=bool(keep&1u);value.m_hasNormalMapMethod=bool(keep&2u);
                if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,false,bool(keep&1u),bool(keep&2u),-7,7)
                    ||!readback(output,false,bool(keep&1u),bool(keep&2u),-7,7))return fail(__LINE__);
                ++readbacks;
            }
            value.m_luminance=.2;value.m_hasLuminance=true;
            if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,true,true,true,-7,7)||!readback(output,true,true,true,-7,7))return fail(__LINE__);
            ++transitions;++readbacks;
            value.m_hasLuminance=false;
            if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,false,true,true,-7,7)||!readback(output,false,true,true,-7,7))return fail(__LINE__);
            ++transitions;++readbacks;
        }
        dx_iface adapter;dx_data data;if(!write(input,fullRecipe(dir,version),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& value=data.materials.front();value.m_hasLuminance=false;
        if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,false,true,true,3,2)||!readback(output,false,true,true,3,2))return fail(__LINE__);
        ++removals;++readbacks;
        value.m_hasLuminance=true;if(!adapter.fileExport(output.string(),v,binary,&data,false)||!readback(output,true,true,true,3,2))return fail(__LINE__);++retries;++readbacks;
        bool normal=false;
        for(std::size_t i=0u;i<raw(data).groups.size();++i) {
            auto& field=raw(data).groups[i];if(field.code()==464)normal=true;
            if(normal&&field.code()==270){field=DRW_Variant(270,std::int32_t(8));if(raw(data).hasRawValues)raw(data).rawValues[i]="8";break;}
        }
        value.m_hasLuminance=false;
        if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,false,true,true,8,2)||!readback(output,false,true,true,8,2))return fail(__LINE__);
        ++compositions;++readbacks;
        value.m_normalMapStrength=.125;
        if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,false,true,true,8,2)||!readback(output,false,true,true,8,2))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||actual.materials.front().m_normalMapStrength!=.125)return fail(__LINE__);
        ++compositions;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<3u;++kind) {
        Editing adapter;adapter.phase=phase;dx_data data;if(!write(input,alternate(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto saved=data.materials.front();data.materials.front().m_luminanceMode=-7;
        adapter.change=[&]{auto& value=data.materials.front();if(kind==0u)value.m_hasNormalMapStrength=false;if(kind==1u)value.m_hasLuminance=true;if(kind==2u)value.m_normalMapMethod=9;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.materials.front()=saved;data.materials.front().m_luminanceMode=-7;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output,false,true,true,-7,2))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,alternate(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto saved=raw(data);bool boundary=false;
        for(auto& field:raw(data).groups){if(field.code()==465)boundary=true;if(boundary&&field.code()==271){field=DRW_Variant(271,std::int32_t(8));break;}}
        clearSpelling(raw(data));data.materials.front().m_normalMapMethod=9;sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++refusals;
        data.materials.front().m_normalMapMethod=8;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output,false,true,true,3,8))return fail(__LINE__);++retries;++readbacks;
        raw(data)=saved;data.materials.front().m_normalMapMethod=2;data.materials.front().m_hasNormalMapStrength=false;sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++refusals;
        data.materials.front().m_hasNormalMapStrength=true;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output,false,true,true,3,2))return fail(__LINE__);++retries;++readbacks;
        Direct directWriter;dx_data directData;directWriter.cData=&directData;directWriter.currentBlock=directData.mBlock;
        directWriter.material=data.materials.front();directWriter.material.handle=0xF002u;directWriter.material.parentHandle=0xCu;
        const auto filename=output.string();dxfRW writer(filename.c_str());directWriter.dxfW=&writer;
        if(!writer.write(&directWriter,DRW::AC1027,binary)||!directWriter.written||!proof(output,binary,false,true,true,3,2))return fail(__LINE__);++direct;
        directWriter.material.m_hasNormalMapStrength=false;sentinel(output);
        if(writer.write(&directWriter,DRW::AC1027,binary)||!kept(output))return fail(__LINE__);++refusals;
        directWriter.material.m_hasNormalMapStrength=true;
        if(!writer.write(&directWriter,DRW::AC1027,binary)||!directWriter.written||!proof(output,binary,false,true,true,3,2))return fail(__LINE__);++retries;++direct;
    }
    for(const std::string spelling:{" +5.0000000000000000e-1 ","-0.00000"}) {
        auto fields=fullRecipe(dir,"AC1027");for(auto& field:fields)if(field.first==465)field.second=spelling;
        {std::ofstream file(input,std::ios::binary);for(const auto& field:fields)file<<field.first<<'\n'<<field.second<<'\n';if(!file)return fail(__LINE__);}
        dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.materials.front().m_hasLuminance=false;
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false)||!proof(output,false,false,true,true,3,2)||!readback(output,false,true,true,3,2))return fail(__LINE__);
        bool selected=false;unsigned matched=0u;
        for(const auto& field:tags(output)){if(field.first==0)selected=field.second=="MATERIAL";if(selected&&field.first==465){if(field.second!=spelling)return fail(__LINE__);++matched;}}
        if(matched!=2u)return fail(__LINE__);lexical+=matched;++readbacks;
    }
    for(bool binary:{false,true}) {
        OutputReplay adapter;adapter.binary=binary;adapter.previous=dir/(binary?"proof-binary.dxf":"proof-ascii.dxf");dx_data data;
        if(!write(input,fullRecipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.materials.front().m_hasLuminance=false;data.materials.front().m_luminanceMode=-7;
        dx_iface initial;if(!initial.fileExport(adapter.previous.string(),DRW::AC1027,binary,&data,false)||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        corruptions+=adapter.corruptions;
    }
    std::cout<<"MATERIAL normal-boundary profiles="<<profiles<<"; insertions="<<insertions<<"; removals="<<removals<<"; readbacks="<<readbacks
        <<"; refusals="<<refusals<<"; callbacks="<<callbacks<<"; retries="<<retries<<"; direct="<<direct<<"; transitions="<<transitions<<"; compositions="<<compositions
        <<"; lexical="<<lexical<<"; corruptions="<<corruptions<<'\n';return true;
}
}
void testMaterialNormalBoundaries(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-material-normal-boundaries-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(dir);bool passed=false;
    try{passed=materialNormalBoundaryControls::run(dir);}catch(const std::exception& error){std::cerr<<"MATERIAL boundary error: "<<error.what()<<'\n';}
    t.expect(passed,"MATERIAL alternate normal boundary survives edits and retries");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"MATERIAL boundary evidence: "<<dir<<'\n';
}

namespace materialSourceOrderControls {
using namespace materialBodyControls;
Tags specularRecipe(const std::filesystem::path& dir,const std::string& version,bool malformed=false) {
    auto fields=fullRecipe(dir,version);unsigned materials=0u,projections=0u;
    bool selected=false;
    for(auto& field:fields) {
        if(field.first==0)selected=field.second=="MATERIAL" && ++materials==1u;
        if(!selected)continue;
        if(field.first==73 && ++projections==1u)field.second="3";
        if(field.first==76){field.first=malformed?73:76;field.second="0";}
    }
    return fields;
}
bool specularState(const DRW_Material& value) {
    return value.m_hasDiffuseMapProjection && value.m_diffuseMapProjection==3u
        &&value.m_hasSpecularColorMethod && value.m_specularColorMethod==0u
        &&value.m_hasSpecularGlossFactor && value.m_specularGlossFactor==.65
        &&value.m_hasSpecularColorFactor && value.m_specularColorFactor==.8
        &&value.m_hasSpecularColorValue && value.m_specularColorValue==0xFEDCBA98u
        &&value.m_hasSpecularMapBlendFactor && value.m_specularMapBlendFactor==.45
        &&value.m_diffuseMapFileName=="diffuse-map.png" && value.m_specularMapFileName=="specular-map.hdr"
        &&value.m_diffuseMapTransform[15]==115.0 && value.m_specularMapTransform[15]==315.0
        &&value.m_hasNormalMapProjection && value.m_normalMapProjection==4u;
}
bool specularProof(const std::filesystem::path& path,bool binary,bool alternate=false) {
    bool selected=false;std::map<int,std::vector<std::string>> groups;
    for(const auto& field:physicalTags(path,binary)) {
        if(field.first==0){if(selected)break;selected=field.second=="MATERIAL";continue;}
        if(selected)groups[field.first].push_back(field.second);
    }
    const auto integers=[&](int code){std::vector<int> values;for(const auto& text:groups[code])values.push_back(std::stoi(text));return values;};
    const auto number=[&](int code,double value){return groups[code].size()==1u&&std::stod(groups[code].front())==value;};
    const auto projections=alternate?std::vector<int>{3,0,4}:std::vector<int>{3,4};
    const auto methods=alternate?std::vector<int>{}:std::vector<int>{0};
    if(integers(73)!=projections || integers(76)!=methods
        ||integers(74)!=std::vector<int>{3,2} || integers(75)!=std::vector<int>{3,4}
        ||!number(44,.65)||!number(45,.8)||!number(46,.45)
        ||groups[92].size()!=1u||static_cast<std::uint32_t>(std::stoll(groups[92].front()))!=0xFEDCBA98u
        ||groups[3]!=std::vector<std::string>{"diffuse-map.png","normal-map.png"}
        ||groups[4]!=std::vector<std::string>{"specular-map.hdr"}
        ||groups[43].size()!=32u||groups[47].size()!=16u)return false;
    for(std::size_t i=0u;i<16u;++i)
        if(std::stod(groups[43][i])!=100.0+i||std::stod(groups[43][16u+i])!=200.0+i
            ||std::stod(groups[47][i])!=300.0+i)return false;
    return true;
}
Tags recipe(const std::filesystem::path& dir,const std::string& version,unsigned modes=3u) {
    const auto source=fullRecipe(dir,version);Tags result,late;
    bool selected=false,header=false;
    for(auto field:source) {
        if(field.first==0){selected=field.second=="MATERIAL";header=false;}
        if(selected&&(field.first==290||(field.first>=460&&field.first<=463))){late.push_back(field);continue;}
        if(selected&&field.first==464){header=true;continue;}
        if(header&&field.first==270){if(!(modes&1u))continue;field.second="-7";}
        if(header&&field.first==271){if(!(modes&2u))continue;field.second="7";}
        if(selected&&field.first==465)header=false;
        if(selected&&field.first==293){result.insert(result.end(),late.begin(),late.end());late.clear();}
        result.push_back(std::move(field));
    }
    return result;
}
bool state(const DRW_Material& value,bool mode,bool method,int wantedMode,int wantedMethod,double scale) {
    return !value.m_hasLuminance&&value.m_hasNormalMapStrength&&value.m_normalMapStrength==.5
        &&value.m_hasLuminanceMode==mode&&value.m_hasNormalMapMethod==method
        &&(!mode||value.m_luminanceMode==wantedMode)&&(!method||value.m_normalMapMethod==wantedMethod)
        &&value.m_bumpMapProjection==2u&&value.m_bumpMapTiling==3u
        &&value.m_refractionMapTransform[15]==1115.0&&value.m_normalMapTransform[15]==215.0
        &&value.m_hasColorBleedScale&&value.m_colorBleedScale==scale
        &&value.m_hasIndirectDumpScale&&value.m_indirectDumpScale==.7
        &&value.m_hasReflectanceScale&&value.m_reflectanceScale==.8
        &&value.m_hasTransmittanceScale&&value.m_transmittanceScale==.9
        &&value.m_hasTwoSidedMaterial&&value.m_twoSidedMaterial;
}
bool proof(const std::filesystem::path& path,bool binary,bool mode,bool method,int wantedMode,int wantedMethod,double scale) {
    bool selected=false;std::map<int,std::vector<std::string>> groups;
    for(const auto& field:physicalTags(path,binary)) {
        if(field.first==0){if(selected)break;selected=field.second=="MATERIAL";continue;}
        if(selected)groups[field.first].push_back(field.second);
    }
    const auto ints=[&](int code){std::vector<int> result;for(const auto& text:groups[code])result.push_back(std::stoi(text));return result;};
    const auto expectedModes=mode?std::vector<int>{2,wantedMode,4}:std::vector<int>{2,4};
    const auto expectedMethods=method?std::vector<int>{3,wantedMethod,123}:std::vector<int>{3,123};
    return groups[464].empty()&&groups[465].size()==1u&&ints(270)==expectedModes&&ints(271)==expectedMethods
        &&groups[147].size()==16u&&groups[43].size()==32u&&groups[460].size()==1u&&std::stod(groups[460].front())==scale
        &&groups[300]==std::vector<std::string>{"opaque-procedure"}&&groups[301]==std::vector<std::string>{"opaque-text"};
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,callbacks=0u,reorderedBase=0u;
    std::size_t specularSources=0u,specularReadbacks=0u,specularImportRefusals=0u,specularImportRetries=0u,specularOutputRefusals=0u,specularOutputRetries=0u,specularLegacyRefusals=0u;
    const auto fail=[&](int line){std::cerr<<"MATERIAL source-order line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks<<'\n';return false;};
    // A complete diffuse matrix and gloss disambiguate a producer's 73 from
    // diffuse projection. Raw replay preserves the producer's spelling.
    for(const std::string version:{"AC1018","AC1021"})for(bool binary:{false,true}) {
        const auto alternate=specularRecipe(dir,version,true);
        dx_iface adapter;dx_data data;
        if(!write(input,alternate,binary,version)||!adapter.fileImport(input.string(),&data,false)
            ||data.materials.size()!=2u||!specularState(data.materials.front()))return fail(__LINE__);
        if(version=="AC1021")for(bool outputBinary:{false,true}) {
            if(!adapter.fileExport(output.string(),DRW::AC1021,outputBinary,&data,false)
                ||!specularProof(output,outputBinary,true))return fail(__LINE__);
            dx_iface reader;dx_data actual;
            if(!reader.fileImport(output.string(),&actual,false)||actual.materials.size()!=2u
                ||!specularState(actual.materials.front()))return fail(__LINE__);
        }
    }
    for(const std::string version:{"AC1018","AC1021"})for(bool sourceBinary:{false,true}) {
        const auto target=version=="AC1018"?DRW::AC1018:DRW::AC1021;
        const auto canonical=specularRecipe(dir,version);auto malformed=specularRecipe(dir,version,true);
        std::size_t differences=0u;
        if(canonical.size()!=malformed.size())return fail(__LINE__);
        for(std::size_t i=0u;i<canonical.size();++i)if(canonical[i]!=malformed[i]) {
            if(canonical[i]!=std::make_pair(76,std::string("0"))
                ||malformed[i]!=std::make_pair(73,std::string("0")))return fail(__LINE__);
            malformed[i].second="2";
            ++differences;
        }
        if(differences!=1u||!write(input,canonical,sourceBinary,version)
            ||!specularProof(input,sourceBinary))return fail(__LINE__);
        dx_iface adapter;dx_data data;
        if(!adapter.fileImport(input.string(),&data,false)||data.materials.size()!=2u
            ||!specularState(data.materials.front()))return fail(__LINE__);
        ++specularSources;
        for(bool binary:{false,true}) {
            // The field grammar predates the adapter's qualified replay route.
            // Preserve its AC1021+ admission instead of widening it in a test.
            if(target==DRW::AC1018) {
                sentinel(output);
                if(adapter.fileExport(output.string(),target,binary,&data,false)||!kept(output)
                    ||!specularState(data.materials.front()))return fail(__LINE__);
                ++specularLegacyRefusals;continue;
            }
            if(!adapter.fileExport(output.string(),target,binary,&data,false)
                ||!specularProof(output,binary))return fail(__LINE__);
            dx_iface reader;dx_data actual;
            if(!reader.fileImport(output.string(),&actual,false)||actual.materials.size()!=2u
                ||!specularState(actual.materials.front()))return fail(__LINE__);
            ++specularReadbacks;
            auto& record=raw(data);const auto saved=record;
            const auto field=std::find_if(record.groups.begin(),record.groups.end(),[](const auto& item){return item.code()==76;});
            if(field==record.groups.end())return fail(__LINE__);
            *field=DRW_Variant(76,2);sentinel(output);
            if(adapter.fileExport(output.string(),target,binary,&data,false)||!kept(output))return fail(__LINE__);
            ++specularOutputRefusals;record=saved;
            if(!adapter.fileExport(output.string(),target,binary,&data,false)
                ||!specularProof(output,binary)||!specularState(data.materials.front()))return fail(__LINE__);
            ++specularOutputRetries;
        }
        if(!write(input,malformed,sourceBinary,version))return fail(__LINE__);
        dx_iface retry;dx_data rejected;sentinel(output);
        if(retry.fileImport(input.string(),&rejected,false)||!rejected.materials.empty()
            ||!rejected.rawMaterialObjects.empty()||!kept(output))return fail(__LINE__);
        ++specularImportRefusals;
        dx_data corrected;
        if(!write(input,canonical,sourceBinary,version)||!retry.fileImport(input.string(),&corrected,false)
            ||corrected.materials.size()!=2u||!specularState(corrected.materials.front()))return fail(__LINE__);
        if(target>=DRW::AC1021&&(!retry.fileExport(output.string(),target,sourceBinary,&corrected,false)
            ||!specularProof(output,sourceBinary)))return fail(__LINE__);
        ++specularImportRetries;
    }
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(unsigned modes=0u;modes<4u;++modes) {
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        dx_iface adapter;dx_data data;
        if(!write(input,recipe(dir,version,modes),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false)
            ||!state(data.materials.front(),bool(modes&1u),bool(modes&2u),-7,7,.6))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,bool(modes&1u),bool(modes&2u),-7,7,.6))return fail(__LINE__);
        {dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||!state(actual.materials.front(),bool(modes&1u),bool(modes&2u),-7,7,.6))return fail(__LINE__);}++readbacks;
        auto& value=data.materials.front();value.m_hasLuminanceMode=true;value.m_luminanceMode=9;value.m_hasNormalMapMethod=true;value.m_normalMapMethod=-9;value.m_colorBleedScale=.125;
        if(!adapter.fileExport(output.string(),v,binary,&data,false)||!proof(output,binary,true,true,9,-9,.125))return fail(__LINE__);
        {dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||!state(actual.materials.front(),true,true,9,-9,.125))return fail(__LINE__);}++readbacks;++profiles;
    }
    // A first base-mapper role can be reordered after its matrix/refraction
    // block. It must not be promoted to a normal role merely by that position.
    for(bool binary:{false,true}) {
        const auto source=recipe(dir,"AC1027",0u);Tags fields,pending;
        bool selected=false;
        for(const auto& field:source) {
            if(field.first==0)selected=field.second=="MATERIAL";
            if(selected&&((field.first==270&&field.second=="2")||(field.first==271&&field.second=="3"))){pending.push_back(field);continue;}
            if(selected&&field.first==465){fields.insert(fields.end(),pending.begin(),pending.end());pending.clear();}
            fields.push_back(field);
        }
        dx_iface adapter;dx_data data;
        if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)||!state(data.materials.front(),false,false,0,0,.6))return fail(__LINE__);
        data.materials.front().m_colorBleedScale=.125;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!proof(output,binary,false,false,0,0,.125))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||!state(actual.materials.front(),false,false,0,0,.125))return fail(__LINE__);
        ++reorderedBase;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<6u;++kind) {
        auto fields=recipe(dir,"AC1027");bool selected=false;
        if(kind<4u)fields.erase(std::remove_if(fields.begin(),fields.end(),[&](const auto& field){
            if(field.first==0){selected=field.second=="MATERIAL";return false;}
            return selected&&field.first==(kind==0u?465:kind==1u?147:kind==2u?270:271);
        }),fields.end());
        // Kinds2/3 retain the other inferred mode and lose its actual boundary.
        if(kind==2u||kind==3u)fields.erase(std::remove_if(fields.begin(),fields.end(),[](const auto& field){return field.first==465;}),fields.end());
        if(!write(input,fields,binary,"AC1027"))return fail(__LINE__);
        if(kind>=4u) {
            if(binary) {
                std::ifstream stream(input,std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(stream)),{});
                for(const auto& field:wire(input,true))if(field.code==(kind==4u?460:290)) {
                    if(kind==4u){const std::uint64_t bits=0x7ff8000000000000ULL;for(unsigned i=0u;i<8u;++i)bytes[field.value+i]=static_cast<char>((bits>>(8u*i))&255u);}
                    else bytes[field.value]=2;break;
                }
                std::ofstream file(input,std::ios::binary|std::ios::trunc);file.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));if(!file)return fail(__LINE__);
            } else if(!replaceAsciiDxfGroupValue(input,kind==4u?460:290,kind==4u?"nan":"2",0u))return fail(__LINE__);
        }
        dx_iface adapter;dx_data data;if(adapter.fileImport(input.string(),&data,false)||!data.materials.empty()||!data.rawMaterialObjects.empty())return fail(__LINE__);++refusals;
        dx_data corrected;if(!write(input,recipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&corrected,false)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&corrected,false))return fail(__LINE__);++retries;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase) {
        Editing adapter;adapter.phase=phase;dx_data data;if(!write(input,recipe(dir,"AC1027"),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        adapter.change=[&]{data.materials.front().m_normalMapMethod=99;};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.materials.front().m_normalMapMethod=7;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!proof(output,binary,true,true,-7,7,.6))return fail(__LINE__);++retries;
    }
    std::cout<<"MATERIAL source-order profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals<<"; retries="<<retries<<"; callbacks="<<callbacks<<"; reorderedBase="<<reorderedBase
        <<"; specularSources="<<specularSources<<"; specularReadbacks="<<specularReadbacks<<"; specularImportRefusals="<<specularImportRefusals<<"; specularImportRetries="<<specularImportRetries
        <<"; specularOutputRefusals="<<specularOutputRefusals<<"; specularOutputRetries="<<specularOutputRetries<<"; specularLegacyRefusals="<<specularLegacyRefusals<<'\n';
    return specularSources==4u&&specularReadbacks==4u&&specularImportRefusals==4u&&specularImportRetries==4u&&specularOutputRefusals==4u&&specularOutputRetries==4u&&specularLegacyRefusals==4u;
}
bool peer(const std::filesystem::path& path) {
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false))return false;
    for(const auto& value:data.materials)if(value.m_name=="PeerSurface") {
        const bool matched=!value.m_hasLuminance&&!value.m_hasLuminanceMode&&value.m_hasNormalMapMethod&&value.m_normalMapMethod==7
            &&value.m_hasNormalMapStrength&&value.m_normalMapStrength==.5&&value.m_normalMapFileName=="peer-normal.png"
            &&value.m_bumpMapProjection==2u&&value.m_bumpMapTiling==3u&&value.m_diffuseMapTransform[15]==115.0
            &&value.m_bumpMapTransform[15]==915.0&&value.m_refractionMapTransform[15]==1115.0&&value.m_normalMapTransform[15]==215.0
            &&value.m_hasColorBleedScale&&value.m_colorBleedScale==.6&&value.m_hasIndirectDumpScale&&value.m_indirectDumpScale==.7
            &&value.m_hasReflectanceScale&&value.m_reflectanceScale==.8&&value.m_hasTransmittanceScale&&value.m_transmittanceScale==.9
            &&value.m_hasTwoSidedMaterial&&value.m_twoSidedMaterial;
        if(matched)std::cout<<"Independent MATERIAL producer selected body: PASS\n";return matched;
    }
    return false;
}
}
void testMaterialSourceOrder(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-material-source-order-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=materialSourceOrderControls::run(dir);t.expect(passed,"MATERIAL observed source ordering preserves selected body semantics");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"MATERIAL source-order evidence: "<<dir<<'\n';
}

namespace customDictionaryVarControls {
using namespace materialConsumerControls;
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});std::size_t begin=0u,end=0u;
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].text=="SECTION"&&fields[i+1u].text=="OBJECTS") {
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
        }
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        if(!A::customVariableReplay(*this,view))return false;bool variable=false;
        for(const auto& field:fields) {
            if(field.code==0)variable=field.text=="DICTIONARYVAR";
            if(!variable||field.begin<begin||field.begin>=end)continue;
            auto changed=body;auto at=field.value-begin;
            if(binary)changed.at(at)^=1;
            else{while(changed.at(at)==' '||changed.at(at)=='\t')++at;changed.at(at)=changed.at(at)=='F'?'E':'F';}
            auto bad=view;bad.bytes=changed;if(A::customVariableReplay(*this,bad)||!A::customVariableReplay(*this,view))return false;++corruptions;
        }
        return dx_iface::finalizeDxfWrite();
    }
};
Tags recipe(const std::string& version,bool nested,bool canonical,bool hard) {
    const int role=hard?360:350;
    Tags result{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,version},{0,"ENDSEC"},
        {0,"SECTION"},{2,"OBJECTS"},{0,"DICTIONARY"},{5,"C"},{330,"0"},{100,"AcDbDictionary"},{280,"0"},{281,"1"},
        {3,"CUSTOM_META"},{350,"A"}};
    if(canonical)result.insert(result.end(),{{3,"AcDbVariableDictionary"},{350,"21"}});
    result.insert(result.end(),{{0,"DICTIONARY"},{5,"A"},{330,"C"},{100,"AcDbDictionary"},{280,hard?"1":"0"},{281,"1"}});
    if(nested)result.insert(result.end(),{{3,"SUBMETA"},{role,"B"},{0,"DICTIONARY"},{5,"B"},{330,"A"},{100,"AcDbDictionary"},{280,hard?"1":"0"},{281,"1"}});
    result.insert(result.end(),{{3,"DATA_Ω"},{role,"D"},{3,"OTHER"},{role,"E"},
        {0,"DICTIONARYVAR"},{5,"D"},{330,nested?"B":"A"},{100,"DictionaryVariables"},{280,"0"},{1,"custom-Ω"},{300,"opaque-variable-tag"},
        {0,"DICTIONARYVAR"},{5,"E"},{330,nested?"B":"A"},{100,"DictionaryVariables"},{280,"0"},{1,"second"}});
    if(canonical)result.insert(result.end(),{{0,"DICTIONARY"},{5,"21"},{330,"C"},{100,"AcDbDictionary"},{280,"0"},{281,"1"},
        {3,"CANONICAL_VALUE"},{350,"F"},{0,"DICTIONARYVAR"},{5,"F"},{330,"21"},{100,"DictionaryVariables"},{280,"0"},{1,"system-like"}});
    result.insert(result.end(),{{0,"ENDSEC"},{0,"EOF"}});return result;
}
struct Row {std::string type,id,owner;Tags fields;};
bool proof(const std::filesystem::path& path,bool binary,bool nested,bool canonical,bool hard,const std::string& first="custom-Ω") {
    std::vector<Row> rows;
    for(const auto& field:materialBodyControls::physicalTags(path,binary)) {
        if(field.first==0){rows.push_back({field.second,{},{},{}});continue;}
        if(rows.empty())continue;auto& row=rows.back();row.fields.push_back(field);
        if(field.first==5)row.id=field.second;if(field.first==330)row.owner=field.second;
    }
    const auto find=[&](const std::string& id)->const Row*{const Row* result=nullptr;for(const auto& row:rows)if(row.id==id){if(result)return nullptr;result=&row;}return result;};
    const auto entry=[&](const Row& row,const std::string& key,int role)->const Row* {
        const Row* result=nullptr;
        for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,key)) {
            if(result||row.fields[i+1u].first!=role)return nullptr;result=find(row.fields[i+1u].second);
        }
        return result;
    };
    const Row* root=nullptr;for(const auto& row:rows)if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
    if(!root)return false;const auto* custom=entry(*root,"CUSTOM_META",350);if(!custom||custom->type!="DICTIONARY"||custom->owner!=root->id)return false;
    const auto* leaf=nested?entry(*custom,"SUBMETA",hard?360:350):custom;
    if(!leaf||leaf->type!="DICTIONARY"||(nested&&leaf->owner!=custom->id))return false;
    for(const auto& value:std::vector<std::pair<std::string,std::string>>{{"DATA_Ω",first},{"OTHER","second"}}) {
        const auto* variable=entry(*leaf,value.first,hard?360:350);
        if(!variable||variable->type!="DICTIONARYVAR"||variable->owner!=leaf->id)return false;
        std::vector<int> schemas;std::vector<std::string> values,opaque;
        for(const auto& field:variable->fields){if(field.first==280)schemas.push_back(std::stoi(field.second));if(field.first==1)values.push_back(field.second);if(field.first==300)opaque.push_back(field.second);}
        if(schemas!=std::vector<int>{0}||values!=std::vector<std::string>{materialBodyControls::encodedText(value.second,"AC1027",binary)}
            ||opaque!=(value.first=="DATA_Ω"?std::vector<std::string>{"opaque-variable-tag"}:std::vector<std::string>{}))return false;
    }
    if(canonical){const auto* dictionary=entry(*root,"AcDbVariableDictionary",350);if(!dictionary||dictionary->type!="DICTIONARY"||dictionary->owner!=root->id)return false;
        const auto* variable=entry(*dictionary,"CANONICAL_VALUE",350);if(!variable||variable->type!="DICTIONARYVAR"||variable->owner!=dictionary->id)return false;}
    return true;
}
bool readback(const std::filesystem::path& path,bool canonical,const std::string& first="custom-Ω") {
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false)||data.dictionaryVars.size()!=(canonical?3u:2u))return false;
    std::set<std::string> values;for(const auto& value:data.dictionaryVars){if(value.m_schema!=0)return false;values.insert(value.m_value);}
    auto expected=std::set<std::string>{first,"second"};if(canonical)expected.insert("system-like");return values==expected;
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";std::size_t profiles=0u,refusals=0u,retries=0u,callbacks=0u,highHandles=0u,textProfiles=0u,corruptions=0u,identityGuards=0u;
    const auto fail=[&](int line){std::cerr<<"Custom DICTIONARYVAR line="<<line<<" profiles="<<profiles<<" refusals="<<refusals<<" callbacks="<<callbacks<<'\n';return false;};
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool nested:{false,true})for(bool canonical:{false,true})for(bool hard:{false,true}) {
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        dx_iface adapter;dx_data data;if(!write(input,recipe(version,nested,canonical,hard),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(!adapter.fileExport(output.string(),v,binary,&data,false,true)||!proof(output,binary,nested,canonical,hard)||!readback(output,canonical))return fail(__LINE__);++profiles;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true}) {
        auto fields=recipe("AC1027",true,false,false);
        for(auto& field:fields)if((field.first==5||field.first==350)&&field.second=="D")field.second="33";
        dx_iface adapter;dx_data data;if(!write(input,fields,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,true,false,false)||!readback(output,false))return fail(__LINE__);++highHandles;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(const std::string text:std::vector<std::string>{"literal^A_Ω",std::string("control")+char(1)+"_Ω","literal\\U+1234_Ω"}) {
        auto fields=recipe("AC1027",true,false,false);
        for(auto& field:fields)if(field.first==1&&field.second=="custom-Ω")field.second=materialBodyControls::encodedText(text,"AC1027",sourceBinary);
        dx_iface adapter;dx_data data;if(!write(input,fields,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,true,false,false,text)||!readback(output,false,text))return fail(__LINE__);++textProfiles;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",true,true,false),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto variables=data.dictionaryVars;const auto dictionaries=data.dictionaries;const auto root=data.namedObjectDictionary;const auto raw=data.rawNamedResourceObjects;
        for(unsigned kind=0u;kind<12u;++kind) {
            if(kind==0u)data.dictionaryVars.front().parentHandle=0xEA01u;
            if(kind==1u){data.dictionaryVars.front().m_value="unmatched-value";auto& carrier=data.rawNamedResourceObjects.front();
                for(std::size_t i=0u;i<carrier.groups.size();++i)if(carrier.groups[i].code()==1){carrier.groups[i]=DRW_Variant(1,UTF8STRING("conflicting-raw-value"));if(carrier.hasRawValues)carrier.rawValues[i]="conflicting-raw-value";break;}}
            if(kind==2u)for(auto& dictionary:data.dictionaries)if(dictionary.handle==0xBu)dictionary.m_entries.erase(dictionary.m_entries.begin());
            if(kind==3u)data.namedObjectDictionary.m_entries.erase(data.namedObjectDictionary.m_entries.begin());
            if(kind==4u)data.dictionaryVars.push_back(data.dictionaryVars.front());
            if(kind==5u)data.rawNamedResourceObjects.pop_back();
            if(kind==6u)for(auto& dictionary:data.dictionaries)if(dictionary.handle==0xBu)dictionary.m_entries.front().m_handle=0xEA02u;
            if(kind==7u)for(auto& dictionary:data.dictionaries)if(dictionary.handle==0xBu)dictionary.parentHandle=0xEA03u;
            if(kind==8u)data.hasNamedObjectDictionary=false;
            if(kind==9u)for(auto& dictionary:data.dictionaries)if(dictionary.handle==0xBu){auto alias=dictionary.m_entries.front();alias.m_name="ALIAS";dictionary.m_entries.push_back(std::move(alias));}
            if(kind==10u){auto& carrier=data.rawNamedResourceObjects.front();carrier.groups.emplace_back(1,UTF8STRING("duplicate-value"));if(carrier.hasRawValues)carrier.rawValues.push_back("duplicate-value");}
            if(kind==11u)data.dictionaryVars.front().m_schema=256;
            sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!kept(output))return fail(__LINE__);++refusals;
            data.dictionaryVars=variables;data.dictionaries=dictionaries;data.namedObjectDictionary=root;data.rawNamedResourceObjects=raw;data.hasNamedObjectDictionary=true;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,true,true,false)||!readback(output,true))return fail(__LINE__);++retries;
        }
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<5u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe("AC1027",true,false,true),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto dictionaries=data.dictionaries;const auto variables=data.dictionaryVars;const auto raws=data.rawNamedResourceObjects;bool identityGuard=true;
        adapter.change=[&]{if(kind==0u)data.dictionaryVars.front().m_value="late-value";if(kind==1u)data.dictionaryVars.front().parentHandle=0xEA04u;
            if(kind==2u)for(auto& dictionary:data.dictionaries)if(dictionary.handle==0xBu)dictionary.m_entries.front().m_handle=0xEA05u;
            if(kind==3u)data.dictionaryVars.back()=data.dictionaryVars.front();
            if(kind==4u)data.rawNamedResourceObjects.back()=data.rawNamedResourceObjects.front();
            if(kind>=3u){identityGuard=!A::customVariableUnchanged(adapter);if(identityGuard)++identityGuards;}
        };sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!kept(output)||!identityGuard)return fail(__LINE__);++callbacks;
        adapter.active=false;data.dictionaryVars=variables;data.rawNamedResourceObjects=raws;data.dictionaries=dictionaries;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,true,false,true)||!readback(output,false))return fail(__LINE__);++retries;
    }
    for(bool binary:{false,true}) {
        Replay adapter;adapter.binary=binary;adapter.previous=dir/(binary?"previous-bin.dxf":"previous-asc.dxf");dx_data data;
        if(!write(input,recipe("AC1027",true,false,true),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        dx_iface initial;if(!initial.fileExport(adapter.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);corruptions+=adapter.corruptions;
    }
    std::cout<<"Custom DICTIONARYVAR profiles="<<profiles<<"; refusals="<<refusals<<"; callbacks="<<callbacks<<"; retries="<<retries<<"; highHandles="<<highHandles<<"; textProfiles="<<textProfiles<<"; corruptions="<<corruptions<<"; identityGuards="<<identityGuards<<'\n';return true;
}
}
void testCustomDictionaryVarOwners(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-custom-dictionaryvar-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=customDictionaryVarControls::run(dir);t.expect(passed,"custom DICTIONARYVAR owners preserve graph and values");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"Custom DICTIONARYVAR evidence: "<<dir<<'\n';
}

void testDictionaryVarObjectsAllocationRetry(TestContext& t) {
    class DictionaryVarAllocationWriter final : public dx_iface {
    public:
        void writeObjects() override {
            objectsCallbackReached = true;
            if (!armAllocationFailure) {
                dx_iface::writeObjects();
                return;
            }
            materialAllocationCountdown = allocationOffset;
            dx_iface::writeObjects();
            remainingAllocationCountdown = materialAllocationCountdown;
            materialAllocationCountdown = -1;
        }

        bool armAllocationFailure{false};
        bool objectsCallbackReached{false};
        long allocationOffset{0L};
        long remainingAllocationCountdown{-1L};
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-dictionaryvar-objects-allocation-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false,
                 "temporary DICTIONARYVAR OBJECTS allocation directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    const auto inputPath = directory / "source.dxf";
    const auto outputPath = directory / "dictionaryvar-objects.dxf";
    const std::string inputFilename = inputPath.string();
    const std::string outputFilename = outputPath.string();
    const auto outputBytes = [&outputPath]() {
        std::ifstream input(outputPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    if (!materialConsumerControls::write(
            inputPath,
            customDictionaryVarControls::recipe(
                "AC1027", true, false, false),
            false, "AC1027")) {
        t.expect(false, "generated DICTIONARYVAR source profile is writable");
        return;
    }
    const auto importSource = [&inputFilename](
            DictionaryVarAllocationWriter& adapter, dx_data& data) {
        return adapter.fileImport(inputFilename, &data, false)
            && data.hasNamedObjectDictionary
            && data.dictionaryVars.size() == 2u;
    };
    const auto sourceUnchanged = [](const dx_data& data) {
        if (!data.hasNamedObjectDictionary
            || data.namedObjectDictionary.handle != 0xCu
            || data.namedObjectDictionary.m_entries.size() != 1u
            || data.namedObjectDictionary.m_entries.front().m_name
                != "CUSTOM_META"
            || data.namedObjectDictionary.m_entries.front().m_handle != 0xAu
            || data.namedObjectDictionary.m_entries.front().m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
            || data.dictionaryVars.size() != 2u
            || data.dictionaries.size() != 2u
            || data.rawNamedResourceObjects.size() != 2u)
            return false;
        const auto custom = std::find_if(
            data.dictionaryVars.begin(), data.dictionaryVars.end(),
            [](const DRW_DictionaryVar& value) {
                return value.handle == 0xDu;
            });
        const auto second = std::find_if(
            data.dictionaryVars.begin(), data.dictionaryVars.end(),
            [](const DRW_DictionaryVar& value) {
                return value.handle == 0xEu;
            });
        const auto firstDictionary = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& value) {
                return value.handle == 0xAu;
            });
        const auto nestedDictionary = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& value) {
                return value.handle == 0xBu;
            });
        const auto rawCustom = std::find_if(
            data.rawNamedResourceObjects.begin(),
            data.rawNamedResourceObjects.end(),
            [](const DRW_RawDxfObject& value) {
                return value.handle == 0xDu;
            });
        const auto rawSecond = std::find_if(
            data.rawNamedResourceObjects.begin(),
            data.rawNamedResourceObjects.end(),
            [](const DRW_RawDxfObject& value) {
                return value.handle == 0xEu;
            });
        return custom != data.dictionaryVars.end()
            && custom->parentHandle == 0xBu && custom->m_schema == 0
            && custom->m_value == "custom-Ω"
            && rawCustom != data.rawNamedResourceObjects.end()
            && rawCustom->name == "DICTIONARYVAR"
            && rawCustom->parentHandle == 0xBu
            && second != data.dictionaryVars.end()
            && second->parentHandle == 0xBu && second->m_schema == 0
            && second->m_value == "second"
            && rawSecond != data.rawNamedResourceObjects.end()
            && rawSecond->name == "DICTIONARYVAR"
            && rawSecond->parentHandle == 0xBu
            && firstDictionary != data.dictionaries.end()
            && firstDictionary->parentHandle == 0xCu
            && firstDictionary->m_entries.size() == 1u
            && firstDictionary->m_entries.front().m_name == "SUBMETA"
            && firstDictionary->m_entries.front().m_handle == 0xBu
            && nestedDictionary != data.dictionaries.end()
            && nestedDictionary->parentHandle == 0xAu
            && nestedDictionary->m_entries.size() == 2u;
    };
    const auto readbackMatches = [&outputFilename](bool binary) {
        return customDictionaryVarControls::proof(
                   outputFilename, binary, true, false, false)
            && customDictionaryVarControls::readback(
                   outputFilename, false);
    };

    for (const bool binary : {false, true}) {
        constexpr long allocationProbe = 1000000L;
        DictionaryVarAllocationWriter measureAdapter;
        dx_data measureData;
        const bool imported = importSource(measureAdapter, measureData);
        measureAdapter.armAllocationFailure = true;
        measureAdapter.allocationOffset = allocationProbe;
        const bool measuredWrite = imported && measureAdapter.fileExport(
            outputFilename, DRW::AC1027, binary, &measureData, false, true);
        const long objectAllocations = allocationProbe
            - measureAdapter.remainingAllocationCountdown;
        const bool calibrated = measuredWrite
            && measureAdapter.objectsCallbackReached
            && measureAdapter.remainingAllocationCountdown > 0L
            && measureAdapter.remainingAllocationCountdown < allocationProbe
            && objectAllocations > 0L
            && sourceUnchanged(measureData)
            && readbackMatches(binary);
        if (!calibrated) {
            std::cerr << "DICTIONARYVAR OBJECTS allocation calibration binary="
                      << binary << " imported=" << imported
                      << " written=" << measuredWrite
                      << " callback=" << measureAdapter.objectsCallbackReached
                      << " remaining="
                      << measureAdapter.remainingAllocationCountdown
                      << " allocations=" << objectAllocations << '\n';
        }

        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long injectedFailures = 0L;
        long firstRollbackFailure = -1L;
        long firstRetryFailure = -1L;
        for (long offset = 0L; calibrated && offset < objectAllocations;
             ++offset) {
            const std::string sentinel =
                "DICTIONARYVAR OBJECTS allocation sentinel\n";
            {
                std::ofstream seed(outputPath,
                                   std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }

            DictionaryVarAllocationWriter adapter;
            dx_data data;
            const bool sourceImported = importSource(adapter, data);
            adapter.armAllocationFailure = true;
            adapter.allocationOffset = offset;
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = sourceImported && !adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &data, false, true);
            materialAllocationCountdown = -1;
            const bool rolledBack = failed
                && adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && outputBytes() == sentinel
                && sourceUnchanged(data);
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;
            else if (firstRollbackFailure < 0L)
                firstRollbackFailure = offset;

            adapter.armAllocationFailure = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &data, false, true);
            const bool retryReadback = retried
                && adapter.objectsCallbackReached
                && sourceUnchanged(data)
                && readbackMatches(binary);
            everyOffsetRetried = everyOffsetRetried && retryReadback;
            if (rolledBack && !retryReadback && firstRetryFailure < 0L)
                firstRetryFailure = offset;
        }

        if (!everyOffsetRolledBack || !everyOffsetRetried) {
            std::cerr << "DICTIONARYVAR OBJECTS allocation summary binary="
                      << binary << " calibrated=" << calibrated
                      << " allocations=" << objectAllocations
                      << " injectedFailures=" << injectedFailures
                      << " firstRollbackFailure=" << firstRollbackFailure
                      << " firstRetryFailure=" << firstRetryFailure << '\n';
        }
        t.expect(calibrated && everyOffsetRolledBack
                     && injectedFailures == objectAllocations,
                 binary
                     ? "binary DICTIONARYVAR OBJECTS sweep rolls back every measured allocation"
                     : "ASCII DICTIONARYVAR OBJECTS sweep rolls back every measured allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary DICTIONARYVAR OBJECTS sweep retries on the same adapter and reads back the owner graph"
                     : "ASCII DICTIONARYVAR OBJECTS sweep retries on the same adapter and reads back the owner graph");
        std::cout << "DICTIONARYVAR OBJECTS allocation profile binary="
                  << binary << " measured=" << objectAllocations
                  << " rolledBack=" << injectedFailures
                  << " retry=" << everyOffsetRetried << '\n';
    }
}

namespace dictionaryVarTransactionControls {
using namespace customDictionaryVarControls;
Tags recipe(const std::string& version,bool custom,bool hard) {
    auto fields=customDictionaryVarControls::recipe(version,false,false,hard);
    if(!custom)for(auto& field:fields)if(field.first==3&&field.second=="CUSTOM_META")field.second="AcDbVariableDictionary";
    return fields;
}
bool values(const std::filesystem::path& output,int schema,const std::string& value) {
    dx_iface reader;dx_data data;if(!reader.fileImport(output.string(),&data,false)||data.dictionaryVars.size()!=2u)return false;
    const auto found=std::find_if(data.dictionaryVars.begin(),data.dictionaryVars.end(),[&](const auto& row){return row.m_value==value;});
    if(found==data.dictionaryVars.end()||found->m_schema!=schema)return false;
    const auto dictionary=std::find_if(data.dictionaries.begin(),data.dictionaries.end(),[&](const auto& row){return row.handle==found->parentHandle;});
    if(dictionary==data.dictionaries.end()||dictionary->parentHandle!=data.namedObjectDictionary.handle)return false;
    return std::any_of(dictionary->m_entries.begin(),dictionary->m_entries.end(),[&](const auto& row){return row.m_name=="DATA_Ω"&&row.m_handle==found->handle;});
}
bool proof(const std::filesystem::path& output,bool binary,int schema,const std::string& value,bool schemaPresent=true,bool valuePresent=true,const std::string& opaqueExpected="opaque-variable-tag") {
    const auto fields=materialBodyControls::physicalTags(output,binary);std::vector<int> schemas;std::vector<std::string> strings;bool selected=false,opaque=false;
    for(std::size_t i=0;i<fields.size();++i) {
        if(fields[i].first==0) {
            if(opaque)break;selected=fields[i].second=="DICTIONARYVAR";schemas.clear();strings.clear();
        }
        if(!selected)continue;
        if(fields[i].first==280)schemas.push_back(std::stoi(fields[i].second));
        if(fields[i].first==1)strings.push_back(fields[i].second);
        if(fields[i]==std::make_pair(300,opaqueExpected))opaque=true;
    }
    return opaque&&schemas==(schemaPresent?std::vector<int>{schema}:std::vector<int>{})
        &&strings==(valuePresent?std::vector<std::string>{materialBodyControls::encodedText(value,"AC1027",binary)}:std::vector<std::string>{});
}
void rawValue(dx_data& data,int code,const std::string& text,bool binary) {
    auto& raw=data.rawNamedResourceObjects.front();
    for(std::size_t i=0;i<raw.groups.size();++i)if(raw.groups[i].code()==code) {
        raw.groups[i]=(code==1||code==300)?DRW_Variant(code,UTF8STRING(materialBodyControls::encodedText(text,"AC1027",binary))):DRW_Variant(code,std::int32_t(std::stoi(text)));
        if(raw.hasRawValues)raw.rawValues[i]=(code==1||code==300)?materialBodyControls::encodedText(text,"AC1027",binary):text;return;
    }
    throw std::runtime_error("missing transaction raw slot");
}
bool peer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary,std::string_view expected="") {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;
    std::uint32_t owner=0u,target=0u;
    for(const auto& entry:data.namedObjectDictionary.m_entries)if(entry.m_name=="EZDXF_META") {
        if(owner)return false;owner=entry.m_handle;
    }
    for(const auto& dictionary:data.dictionaries)if(dictionary.handle==owner)
        for(const auto& entry:dictionary.m_entries)if(entry.m_name=="CREATED_BY_EZDXF") {
            if(target)return false;target=entry.m_handle;
        }
    unsigned edited=0u;
    for(auto& variable:data.dictionaryVars)if(variable.handle==target&&variable.parentHandle==owner) {
        if(!expected.empty()&&variable.m_value!=expected)return false;
        variable.m_value=UTF8STRING("edited peer_Ω^A\\U+1234")+char(1);++edited;
    }
    return edited==1u&&adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
bool keptWithoutTemporary(const std::filesystem::path& output) {
    if(!kept(output))return false;
    for(const auto& row:std::filesystem::directory_iterator(output.parent_path()))
        if(row.path().filename().string().find(".libdxfrw-")!=std::string::npos)return false;
    return true;
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,callbacks=0u,presence=0u,lexical=0u,prepFaults=0u,corruptions=0u;
    const auto fail=[&](int line){std::cerr<<"DICTIONARYVAR transaction line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks<<" refusals="<<refusals<<'\n';return false;};
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool custom:{false,true}) {
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        dx_iface adapter;dx_data data;if(!write(input,recipe(version,custom,true),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.dictionaryVars;const auto raw=data.rawNamedResourceObjects;
        const auto reset=[&]{data.dictionaryVars=typed;data.rawNamedResourceObjects=raw;};
        const auto check=[&](int schema,const std::string& text,const std::string& opaqueExpected="opaque-variable-tag"){
            const bool ok=adapter.fileExport(output.string(),v,binary,&data,false,true)&&proof(output,binary,schema,text,true,true,opaqueExpected)&&values(output,schema,text);if(ok)++readbacks;return ok;};
        if(!check(0,"custom-Ω"))return fail(__LINE__);
        data.dictionaryVars.front().m_value="edited_Ω^A";
        if(!check(0,"edited_Ω^A"))return fail(__LINE__);
        data.dictionaryVars.front().m_schema=7;if(!check(7,"edited_Ω^A"))return fail(__LINE__);
        reset();rawValue(data,1,"raw_Ω^A",sourceBinary);if(!check(0,"raw_Ω^A"))return fail(__LINE__);
        reset();rawValue(data,280,"003",sourceBinary);data.dictionaryVars.front().m_value="disjoint_Ω";
        if(!check(3,"disjoint_Ω"))return fail(__LINE__);
        reset();rawValue(data,280,"005",sourceBinary);data.dictionaryVars.front().m_schema=5;
        rawValue(data,1,"agreed_Ω",sourceBinary);data.dictionaryVars.front().m_value="agreed_Ω";
        if(!check(5,"agreed_Ω"))return fail(__LINE__);
        for(unsigned kind=0u;kind<2u;++kind) {
            reset();if(kind==0u){rawValue(data,1,"raw-conflict",sourceBinary);data.dictionaryVars.front().m_value="typed-conflict";}
            else{rawValue(data,280,"3",sourceBinary);data.dictionaryVars.front().m_schema=4;}
            sentinel(output);if(adapter.fileExport(output.string(),v,binary,&data,false,true)||!keptWithoutTemporary(output))return fail(__LINE__);++refusals;
            if(kind==0u)data.dictionaryVars.front().m_value="raw-conflict";else data.dictionaryVars.front().m_schema=3;
            if(!check(kind==0u?0:3,kind==0u?"raw-conflict":"custom-Ω"))return fail(__LINE__);++retries;
        }
        reset();rawValue(data,300,"opaque-edited-tag",sourceBinary);
        if(!check(0,"custom-Ω","opaque-edited-tag"))return fail(__LINE__);
        ++profiles;
    }
    for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool custom:{false,true})for(unsigned mask=0u;mask<4u;++mask) {
        auto fields=recipe("AC1027",custom,false);unsigned variable=0u;
        fields.erase(std::remove_if(fields.begin(),fields.end(),[&](const auto& field){
            if(field.first==0&&field.second=="DICTIONARYVAR")++variable;
            return variable==1u&&((field.first==280&&!(mask&1u))||(field.first==1&&!(mask&2u)));}),fields.end());
        dx_iface adapter;dx_data data;if(!write(input,fields,sourceBinary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const std::string old=(mask&2u)?"custom-Ω":"";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)
            ||!proof(output,binary,0,old,bool(mask&1u),bool(mask&2u))||!values(output,0,old))return fail(__LINE__);++readbacks;
        data.dictionaryVars.front().m_schema=9;data.dictionaryVars.front().m_value="inserted_Ω";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,9,"inserted_Ω")||!values(output,9,"inserted_Ω"))return fail(__LINE__);
        ++readbacks;++presence;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<5u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe("AC1027",false,true),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.dictionaryVars.front().m_value="planned-edit";const auto typed=data.dictionaryVars;const auto raw=data.rawNamedResourceObjects;const auto dictionaries=data.dictionaries;
        adapter.change=[&]{if(kind==0u)data.dictionaryVars.front().m_value="late-value";if(kind==1u)rawValue(data,1,"late-raw",binary);
            if(kind==2u)data.dictionaryVars.back()=data.dictionaryVars.front();if(kind==3u)data.rawNamedResourceObjects.back()=data.rawNamedResourceObjects.front();
            if(kind==4u)data.dictionaries.front().m_entries.front().m_handle=0xEA09u;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!keptWithoutTemporary(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.dictionaryVars=typed;data.rawNamedResourceObjects=raw;data.dictionaries=dictionaries;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,0,"planned-edit")||!values(output,0,"planned-edit"))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool binary:{false,true})for(bool custom:{false,true})for(int invalid:{-1,256}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",custom,false),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.dictionaryVars.front().m_schema=invalid;sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!keptWithoutTemporary(output))return fail(__LINE__);++refusals;
        data.dictionaryVars.front().m_schema=0;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,0,"custom-Ω")||!values(output,0,"custom-Ω"))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool custom:{false,true}) {
        auto fields=recipe("AC1027",custom,false);for(auto& field:fields)if(field.first==280)field.second=" 0000 ";
        {std::ofstream file(input,std::ios::binary);for(const auto& field:fields)file<<field.first<<'\n'<<field.second<<'\n';if(!file)return fail(__LINE__);}
        dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.dictionaryVars.front().m_value="lexical-edit";
        if(!adapter.fileExport(output.string(),DRW::AC1027,false,&data,false,true)||!values(output,0,"lexical-edit"))return fail(__LINE__);
        bool variable=false;unsigned matched=0u;for(const auto& field:materialBodyControls::physicalTags(output,false)) {
            if(field.first==0)variable=field.second=="DICTIONARYVAR";
            if(variable&&field.first==280){if(field.second!=" 0000 ")return fail(__LINE__);++matched;}
        }
        if(matched!=2u)return fail(__LINE__);++lexical;++readbacks;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",false,true),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.dictionaryVars.front().m_value="fault-edit";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);
        for(long offset:{0L,1L,2L,4L,8L,16L,32L,64L,128L,256L}) {
            sentinel(output);const auto before=materialFailedAllocations;const bool prepared=A::prepareVariables(adapter,offset,binary);const bool injected=materialFailedAllocations!=before;
            if(prepared==injected||!keptWithoutTemporary(output))return fail(__LINE__);if(injected)++prepFaults;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,0,"fault-edit")||!values(output,0,"fault-edit"))return fail(__LINE__);++retries;++readbacks;
        }
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"canonical-proof-bin.dxf":"canonical-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)
            ||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);corruptions+=replay.corruptions;
    }
    std::cout<<"DICTIONARYVAR transaction profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals<<"; retries="<<retries<<"; callbacks="<<callbacks<<"; presence="<<presence<<"; lexical="<<lexical<<"; prepFaults="<<prepFaults<<"; corruptions="<<corruptions<<'\n';return true;
}
}
void testDictionaryVarTransactions(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-dictionaryvar-transactions-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=dictionaryVarTransactionControls::run(dir);t.expect(passed,"DICTIONARYVAR body transactions preserve represented edits");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"DICTIONARYVAR transaction evidence: "<<dir<<'\n';
}

namespace legacyDictionaryVarControls {
using namespace dictionaryVarTransactionControls;
bool source(const std::filesystem::path& path,const std::string& version,bool binary,const std::string& page,const std::string& value,bool custom=false,bool suffix=false) {
    auto fields=dictionaryVarTransactionControls::recipe(version,custom,true);
    for(auto& field:fields){if(field.first==3&&field.second=="DATA_Ω")field.second="DATA";if(field.first==1&&field.second=="custom-Ω")field.second=value;}
    if(suffix) {
        unsigned variable=0u;Tags amended;
        for(const auto& field:fields) {
            if(field.first==0&&field.second=="DICTIONARYVAR")++variable;
            if(variable==1u&&(field.first==280||field.first==1))continue;
            amended.push_back(field);
            if(variable==1u&&field.first==300)amended.insert(amended.end(),{{100,"VendorSuffix"},{301,"Привет"}});
        }
        fields=std::move(amended);
    }
    const auto end=std::find(fields.begin(),fields.end(),std::make_pair(0,std::string("ENDSEC")));fields.insert(end,{{9,"$DWGCODEPAGE"},{3,page}});
    std::ofstream file(path,std::ios::binary);if(binary)file.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    std::unique_ptr<dxfWriter> writer=binary?std::unique_ptr<dxfWriter>(new dxfWriterBinary(&file)):std::unique_ptr<dxfWriter>(new dxfWriterAscii(&file));writer->setVersion(version,true);writer->setCodePage(page);writer->setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
    for(const auto& field:fields) {
        const auto code=field.first;bool good=false;
        if(dxfValueKindForCode(code)==DxfValueKind::Str)good=writer->writeUtf8String(code,field.second);
        else good=writer->writeInt16(code,std::stoi(field.second));
        if(!good)return false;
    }
    return file.good()&&!writer->hasWriteError();
}
bool value(const std::filesystem::path& path,const std::string& text) {
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false)||data.dictionaryVars.size()!=2u)return false;
    return data.dictionaryVars.front().m_value==text;
}
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,pageChanges=0u,callbacks=0u,opaqueRefusals=0u,modernOpaque=0u,strictReadbacks=0u,budgetRefusals=0u,unknownSuffixRefusals=0u;
    const auto fail=[&](int line){std::cerr<<"Legacy DICTIONARYVAR line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks<<'\n';return false;};
    const std::string edited=std::string("edited_Ω^A\\U+1234")+char(1);
    for(const std::string version:{"AC1014","AC1015","AC1018"})for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool custom:{false,true})
        for(const auto& pair:std::vector<std::pair<std::string,std::string>>{{"ANSI_1252","café"},{"ANSI_1251","Привет"},{"ANSI_932","表タ"}}) {
        const auto v=version=="AC1014"?DRW::AC1014:version=="AC1015"?DRW::AC1015:DRW::AC1018;const auto& page=pair.first;const auto& initial=pair.second;
        dx_iface adapter;dx_data data;if(!source(input,version,sourceBinary,page,initial,custom)||!adapter.fileImport(input.string(),&data,false)||data.dictionaryVars.front().m_value!=initial)return fail(__LINE__);
        const auto typed=data.dictionaryVars;const auto raw=data.rawNamedResourceObjects;
        const auto reset=[&]{data.dictionaryVars=typed;data.rawNamedResourceObjects=raw;};
        const auto check=[&](const std::string& text,const std::string& outputPage,bool strict=false){
            if(!adapter.fileExport(output.string(),v,binary,&data,false,true,dx_dxfSourceTextPolicy::Compatible,
                strict?DRW::DxfTextWritePolicy::RequireLossless:DRW::DxfTextWritePolicy::Compatible)||!value(output,text))return false;
            unsigned selected=0u;bool variable=false;for(const auto& field:materialBodyControls::physicalTags(output,binary)) {
                if(field.first==0)variable=field.second=="DICTIONARYVAR";
                if(variable&&field.first==1&&selected++==0u&&field.second!=materialBodyControls::encodedText(text,version,binary,outputPage))return false;
            }
            if(selected!=2u)return false;++readbacks;if(strict)++strictReadbacks;return true;
        };
        if(!check(initial,page)||!check(initial,page,true))return fail(__LINE__);
        data.dictionaryVars.front().m_value=edited;if(!check(edited,page)||!check(edited,page,true))return fail(__LINE__);
        reset();auto& record=data.rawNamedResourceObjects.front();
        for(std::size_t i=0u;i<record.groups.size();++i)if(record.groups[i].code()==1) {
            const auto encoded=materialBodyControls::encodedText("raw_"+initial,version,sourceBinary,page);record.groups[i]=DRW_Variant(1,UTF8STRING(encoded));if(record.hasRawValues)record.rawValues[i]=encoded;break;
        }
        if(!check("raw_"+initial,page))return fail(__LINE__);
        data.dictionaryVars.front().m_value="conflict";sentinel(output);
        if(adapter.fileExport(output.string(),v,binary,&data,false,true)||!keptWithoutTemporary(output))return fail(__LINE__);++refusals;
        data.dictionaryVars.front().m_value="raw_"+initial;if(!check("raw_"+initial,page))return fail(__LINE__);++retries;
        reset();data.dictionaryVars.front().m_value=edited;
        auto header=data.headerC.vars.find("$DWGCODEPAGE");if(header==data.headerC.vars.end()||!header->second||!header->second->content.s)return fail(__LINE__);
        const std::string next=page=="ANSI_1251"?"ANSI_1252":"ANSI_1251";*header->second->content.s=next;
        if(!check(edited,next))return fail(__LINE__);++pageChanges;++profiles;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<3u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!source(input,"AC1015",binary,"ANSI_1251","Привет",true)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.dictionaryVars;const auto raw=data.rawNamedResourceObjects;
        auto page=data.headerC.vars.find("$DWGCODEPAGE");if(page==data.headerC.vars.end())return fail(__LINE__);
        data.dictionaryVars.front().m_value=edited;
        adapter.change=[&]{if(kind==0u)data.dictionaryVars.front().m_value="late";
            if(kind==1u)*page->second->content.s="ANSI_1252";
            if(kind==2u)data.rawNamedResourceObjects.front().groups.emplace_back(300,UTF8STRING("late-opaque"));};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!keptWithoutTemporary(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.dictionaryVars=typed;data.dictionaryVars.front().m_value=edited;data.rawNamedResourceObjects=raw;*page->second->content.s="ANSI_1251";
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!value(output,edited))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!source(input,"AC1015",binary,"ANSI_1251","Привет")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& raw=data.rawNamedResourceObjects.front();for(std::size_t i=0u;i<raw.groups.size();++i)if(raw.groups[i].code()==300) {
            const auto text=materialBodyControls::encodedText("Привет","AC1015",binary,"ANSI_1251");raw.groups[i]=DRW_Variant(300,UTF8STRING(text));if(raw.hasRawValues)raw.rawValues[i]=text;
        }
        auto page=data.headerC.vars.find("$DWGCODEPAGE");*page->second->content.s="ANSI_1252";sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!keptWithoutTemporary(output))return fail(__LINE__);++opaqueRefusals;
        *page->second->content.s="ANSI_1251";if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!value(output,"Привет"))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!source(input,"AC1027",binary,"ANSI_1252","café")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& raw=data.rawNamedResourceObjects.front();for(std::size_t i=0u;i<raw.groups.size();++i)if(raw.groups[i].code()==300) {
            raw.groups[i]=DRW_Variant(300,UTF8STRING("opaque-Ω"));if(raw.hasRawValues)raw.rawValues[i]="opaque-Ω";
        }
        auto page=data.headerC.vars.find("$DWGCODEPAGE");*page->second->content.s="ANSI_1251";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!value(output,"café"))return fail(__LINE__);
        unsigned matched=0u;for(const auto& field:materialBodyControls::physicalTags(output,binary))if(field==std::make_pair(300,std::string("opaque-Ω")))++matched;
        if(matched!=1u)return fail(__LINE__);++modernOpaque;++readbacks;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!source(input,"AC1015",binary,"ANSI_1252","café")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.dictionaryVars.front().m_value.assign(1024u*1024u,'A');sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!keptWithoutTemporary(output))return fail(__LINE__);++budgetRefusals;
        data.dictionaryVars.front().m_value="café";if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!value(output,"café"))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!source(input,"AC1015",binary,"ANSI_1251","",true,true)||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.dictionaryVars.front().m_schema=3;sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true,dx_dxfSourceTextPolicy::Compatible,DRW::DxfTextWritePolicy::RequireLossless)||!keptWithoutTemporary(output))return fail(__LINE__);++unknownSuffixRefusals;
        if(!adapter.fileExport(output.string(),DRW::AC1015,binary,&data,false,true)||!value(output,""))return fail(__LINE__);
        unsigned variable=0u,values=0u,suffixes=0u,schemas=0u;
        for(const auto& field:materialBodyControls::physicalTags(output,binary)) {
            if(field.first==0&&field.second=="DICTIONARYVAR")++variable;
            if(variable!=1u)continue;if(field.first==1)++values;
            if(field.first==280&&std::stoi(field.second)==3)++schemas;
            if(field.first==301&&field.second==materialBodyControls::encodedText("Привет","AC1015",binary,"ANSI_1251"))++suffixes;
        }
        if(values||schemas!=1u||suffixes!=1u)return fail(__LINE__);++retries;++readbacks;
    }
    std::cout<<"Legacy DICTIONARYVAR profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals<<"; retries="<<retries<<"; pageChanges="<<pageChanges<<"; callbacks="<<callbacks<<"; opaqueRefusals="<<opaqueRefusals<<"; modernOpaque="<<modernOpaque<<"; strictReadbacks="<<strictReadbacks<<"; budgetRefusals="<<budgetRefusals<<"; unknownSuffixRefusals="<<unknownSuffixRefusals<<'\n';return true;
}
}
void testLegacyDictionaryVars(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-legacy-dictionaryvar-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=legacyDictionaryVarControls::run(dir);t.expect(passed,"legacy variable transactions preserve codepage text");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"Legacy DICTIONARYVAR evidence: "<<dir<<'\n';
}

namespace scaleBodyTransactionControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
struct State {
    std::string name="source café^A\\U+1234";
    std::uint16_t flag=0u;
    double paper=2.0,drawing=3.0;
    bool unit=false;
};
Tags recipe(const std::string& version,bool binary,bool hard,unsigned mask=31u) {
    const int role=hard?360:350;
    Tags fields{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,version},{9,"$DWGCODEPAGE"},{3,"ANSI_1252"},{0,"ENDSEC"},
        {0,"SECTION"},{2,"OBJECTS"},{0,"DICTIONARY"},{5,"C"},{330,"0"},{100,"AcDbDictionary"},{280,"0"},{281,"1"},
        {3,"ACAD_SCALELIST"},{350,"A"},{0,"DICTIONARY"},{5,"A"},{330,"C"},{100,"AcDbDictionary"},{280,hard?"1":"0"},{281,"1"},
        {3,"KEY_ALPHA"},{role,"D"},{3,"KEY_BETA"},{role,"E"},{0,"SCALE"},{5,"D"},
        {102,"{SCALE_META"},{5,"BEEF"},{320,"DEAD"},{102,"}"},{330,"A"},{100,"AcDbScale"}};
    if(mask&1u)fields.emplace_back(70,"0");
    if(mask&2u)fields.emplace_back(300,materialBodyControls::encodedText(State{}.name,version,binary,"ANSI_1252"));
    if(mask&4u)fields.emplace_back(140,"2");
    if(mask&8u)fields.emplace_back(141,"3");
    if(mask&16u)fields.emplace_back(290,"0");
    fields.insert(fields.end(),{{301,"opaque-scale-tail"},{320,"CAFE"},
        {0,"SCALE"},{5,"E"},{330,"A"},{100,"AcDbScale"},{70,"7"},{300,"second display label"},{140,"1"},{141,"1"},{290,"1"},
        {0,"ENDSEC"},{0,"EOF"}});return fields;
}
DRW_RawDxfObject& raw(dx_data& data) {
    for(auto& row:data.rawNamedResourceObjects)if(row.handle==data.scales.front().handle)return row;
    throw std::runtime_error("SCALE raw source missing");
}
void rawValue(dx_data& data,int code,const std::string& value,bool binary,const std::string& version="AC1027") {
    auto& row=raw(data);
    for(std::size_t i=0u;i<row.groups.size();++i)if(row.groups[i].code()==code) {
        if(code==300||code==301)row.groups[i]=DRW_Variant(code,UTF8STRING(materialBodyControls::encodedText(value,version,binary,"ANSI_1252")));
        else if(code==140||code==141)row.groups[i]=DRW_Variant(code,std::stod(value));
        else row.groups[i]=DRW_Variant(code,std::int32_t(std::stoi(value)));
        if(row.hasRawValues)row.rawValues[i]=(code==300||code==301)?materialBodyControls::encodedText(value,version,binary,"ANSI_1252"):value;
        return;
    }
    throw std::runtime_error("SCALE raw role missing");
}
bool values(const std::filesystem::path& path,const State& wanted) {
    dx_iface reader;dx_data data;if(!reader.fileImport(path.string(),&data,false)||data.scales.size()!=2u)return false;
    std::uint32_t owner=0u,target=0u;
    for(const auto& row:data.namedObjectDictionary.m_entries)if(row.m_name=="ACAD_SCALELIST") {if(owner)return false;owner=row.m_handle;}
    for(const auto& row:data.dictionaries)if(row.handle==owner)
        for(const auto& entry:row.m_entries)if(entry.m_name=="KEY_ALPHA") {if(target)return false;target=entry.m_handle;}
    const auto first=std::find_if(data.scales.begin(),data.scales.end(),[&](const auto& row){return row.handle==target;});
    return owner&&target&&first!=data.scales.end()&&first->parentHandle==owner
        &&first->name==wanted.name&&first->flag==wanted.flag&&first->paperUnits==wanted.paper
        &&first->drawingUnits==wanted.drawing&&first->isUnitScale==wanted.unit;
}
bool proof(const std::filesystem::path& path,bool binary,const std::string& version,bool hard,const State& wanted,unsigned mask=31u,const std::string& opaque="opaque-scale-tail") {
    using Row=customDictionaryVarControls::Row;std::vector<Row> rows;unsigned scope=0u;
    for(const auto& field:materialBodyControls::physicalTags(path,binary)) {
        if(field.first==0){rows.push_back({field.second,{},{},{}});scope=0u;continue;}
        if(rows.empty())continue;auto& row=rows.back();row.fields.push_back(field);
        if(field.first==102){if(!field.second.empty()&&field.second.front()=='{')++scope;else if(field.second=="}"&&scope)--scope;continue;}
        if(!scope&&field.first==5&&row.id.empty())row.id=field.second;
        if(!scope&&field.first==330&&row.owner.empty())row.owner=field.second;
    }
    const auto find=[&](const std::string& handle)->const Row*{const Row* result=nullptr;for(const auto& row:rows)if(row.id==handle){if(result)return nullptr;result=&row;}return result;};
    const auto entry=[&](const Row& row,const std::string& key,int role)->const Row* {
        const Row* result=nullptr;
        for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,key)) {
            if(result||row.fields[i+1u].first!=role)return nullptr;result=find(row.fields[i+1u].second);
        }return result;
    };
    const Row* root=nullptr;for(const auto& row:rows)if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
    if(!root)return false;const auto* owner=entry(*root,"ACAD_SCALELIST",350);
    if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id)return false;
    const auto* first=entry(*owner,"KEY_ALPHA",hard?360:350);const auto* second=entry(*owner,"KEY_BETA",hard?360:350);
    if(!first||!second||first==second||first->type!="SCALE"||second->type!="SCALE"||first->owner!=owner->id||second->owner!=owner->id)return false;
    std::map<int,std::vector<std::string>> following;
    for(const auto& field:second->fields)following[field.first].push_back(field.second);
    if(following[300]!=std::vector<std::string>{"second display label"}
        ||following[70].size()!=1u||std::stoi(following[70].front())!=7
        ||following[140].size()!=1u||std::stod(following[140].front())!=1.0
        ||following[141].size()!=1u||std::stod(following[141].front())!=1.0
        ||following[290].size()!=1u||std::stoi(following[290].front())!=1)return false;
    std::map<int,std::vector<std::string>> actual;scope=0u;
    for(const auto& field:first->fields) {
        if(field.first==102){if(!field.second.empty()&&field.second.front()=='{')++scope;else if(field.second=="}"&&scope)--scope;continue;}
        if(!scope)actual[field.first].push_back(field.second);
    }
    const auto one=[&](int code,const std::string& value,bool present){return actual[code]==(present?std::vector<std::string>{value}:std::vector<std::string>{});};
    const auto number=[&](int code,double value,bool present){return actual[code].size()==(present?1u:0u)&&(!present||std::stod(actual[code].front())==value);};
    const bool flagMatched=actual[70].size()==((mask&1u)?1u:0u)
        &&(!(mask&1u)||(std::stoll(actual[70].front())>=-32768&&std::stoll(actual[70].front())<=65535
            &&static_cast<std::uint16_t>(std::stoll(actual[70].front()))==wanted.flag));
    if(!flagMatched||!one(300,materialBodyControls::encodedText(wanted.name,version,binary,"ANSI_1252"),bool(mask&2u))
        ||!number(140,wanted.paper,bool(mask&4u))||!number(141,wanted.drawing,bool(mask&8u))||!number(290,wanted.unit?1.0:0.0,bool(mask&16u))
        ||!one(301,opaque,true)||!one(320,"CAFE",true))return false;
    // Application-local group 5 and arbitrary group 320 are data, not aliases
    // for the record identity or remappable pointers.
    return std::count(first->fields.begin(),first->fields.end(),std::make_pair(5,std::string("BEEF")))==1
        &&std::count(first->fields.begin(),first->fields.end(),std::make_pair(320,std::string("DEAD")))==1;
}
bool peer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false)||data.scales.empty())return false;
    auto& value=data.scales.front();value.name="edited peer café^A\\U+1234";value.paperUnits=2.5;value.drawingUnits=7.5;value.flag=9;value.isUnitScale=false;
    return adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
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
            auto stop=i+1u;while(stop<fields.size()&&fields[stop].code!=0)++stop;bool ownsScale=false;
            for(auto j=i+1u;j<stop;++j)if(fields[j].code==3&&fields[j].text=="KEY_ALPHA")ownsScale=true;
            if(ownsScale){if(dictionaryEnd)return false;dictionaryBegin=fields[i].begin;dictionaryEnd=stop<fields.size()?fields[stop].begin:end;}
        }
        if(!dictionaryEnd)return false;
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        const auto refused=[&](const std::string& changed){auto bad=view;bad.bytes=changed;return !A::scalesReplay(*this,bad)&&A::scalesReplay(*this,view);};
        if(!A::scalesReplay(*this,view))return false;bool selected=false;
        for(const auto& field:fields) {
            if(field.code==0)selected=field.text=="SCALE";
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
bool run(const std::filesystem::path& dir) {
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,readbacks=0u,refusals=0u,retries=0u,callbacks=0u,presence=0u,lexical=0u,prepFaults=0u,corruptions=0u,budgetRefusals=0u,highFlags=0u,scopeControls=0u,headerCallbacks=0u,noNod=0u;
    const auto fail=[&](int line){materialAllocationCountdown=-1;std::cerr<<"SCALE transaction line="<<line<<" profiles="<<profiles<<" readbacks="<<readbacks<<" refusals="<<refusals<<'\n';return false;};
    for(const std::string version:{"AC1015","AC1027"})for(bool sourceBinary:{false,true})for(bool binary:{false,true})for(bool hard:{false,true}) {
        const auto v=version=="AC1015"?DRW::AC1015:DRW::AC1027;dx_iface adapter;dx_data data;
        if(!write(input,recipe(version,sourceBinary,hard),sourceBinary,version)||!adapter.fileImport(input.string(),&data,false)||data.scales.size()!=2u)return fail(__LINE__);
        const auto typed=data.scales;const auto raws=data.rawNamedResourceObjects;
        const auto reset=[&]{data.scales=typed;data.rawNamedResourceObjects=raws;};
        const auto check=[&](const State& wanted,const std::string& opaque="opaque-scale-tail") {
            const bool ok=adapter.fileExport(output.string(),v,binary,&data,false,true,dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless)
                &&proof(output,binary,version,hard,wanted,31u,opaque)&&values(output,wanted);if(ok)++readbacks;return ok;};
        State wanted;if(!check(wanted))return fail(__LINE__);
        wanted.name="edited café^A\\U+1234";data.scales.front().name=wanted.name;if(!check(wanted))return fail(__LINE__);
        wanted.paper=4;data.scales.front().paperUnits=4;if(!check(wanted))return fail(__LINE__);
        wanted.drawing=4;data.scales.front().drawingUnits=4;wanted.unit=true;data.scales.front().isUnitScale=true;
        wanted.flag=9;data.scales.front().flag=9;if(!check(wanted))return fail(__LINE__);
        wanted.flag=65535u;data.scales.front().flag=65535u;if(!check(wanted))return fail(__LINE__);
        reset();wanted=State{};wanted.name="raw café^A";rawValue(data,300,wanted.name,sourceBinary,version);if(!check(wanted))return fail(__LINE__);
        reset();wanted=State{};wanted.paper=5;rawValue(data,140,"5",sourceBinary,version);wanted.name="disjoint café";data.scales.front().name=wanted.name;if(!check(wanted))return fail(__LINE__);
        reset();wanted=State{};wanted.drawing=6;rawValue(data,141,"6",sourceBinary,version);data.scales.front().drawingUnits=6;
        wanted.flag=8;rawValue(data,70,"8",sourceBinary,version);data.scales.front().flag=8;if(!check(wanted))return fail(__LINE__);
        reset();wanted=State{};rawValue(data,301,"edited-opaque-tail",sourceBinary,version);if(!check(wanted,"edited-opaque-tail"))return fail(__LINE__);
        for(unsigned kind=0u;kind<4u;++kind) {
            reset();wanted=State{};
            if(kind==0u){rawValue(data,300,"raw-conflict",sourceBinary,version);data.scales.front().name="typed-conflict";}
            if(kind==1u){rawValue(data,140,"5",sourceBinary,version);data.scales.front().paperUnits=6;}
            if(kind==2u){rawValue(data,141,"7",sourceBinary,version);data.scales.front().drawingUnits=8;}
            if(kind==3u){rawValue(data,70,"3",sourceBinary,version);data.scales.front().flag=4;}
            sentinel(output);if(adapter.fileExport(output.string(),v,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;
            reset();if(!check(wanted))return fail(__LINE__);++retries;
        }
        ++profiles;
    }
    for(bool binary:{false,true})for(unsigned mask:{0u,30u,29u,27u,23u,15u}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary,false,mask),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        State wanted;if(!(mask&2u))wanted.name.clear();if(!(mask&4u))wanted.paper=1;if(!(mask&8u))wanted.drawing=1;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted,mask)||!values(output,wanted))return fail(__LINE__);++readbacks;
        wanted.name="inserted café";wanted.paper=5;wanted.drawing=10;wanted.flag=9;wanted.unit=true;
        auto& value=data.scales.front();value.name=wanted.name;value.paperUnits=wanted.paper;value.drawingUnits=wanted.drawing;value.flag=wanted.flag;value.isUnitScale=wanted.unit;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted)||!values(output,wanted))return fail(__LINE__);++readbacks;++presence;
    }
    for(bool binary:{false,true})for(unsigned kind=0u;kind<8u;++kind) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary,false),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        const auto typed=data.scales;const auto raws=data.rawNamedResourceObjects;
        if(kind==0u)data.scales.front().paperUnits=0;if(kind==1u)data.scales.front().drawingUnits=-1;
        if(kind==2u)data.scales.front().paperUnits=std::numeric_limits<double>::quiet_NaN();
        if(kind==3u)data.scales.front().drawingUnits=std::numeric_limits<double>::infinity();
        if(kind==4u)rawValue(data,290,"2",binary);if(kind==5u)rawValue(data,70,"65536",binary);
        if(kind==6u){auto& row=raw(data);row.groups.emplace_back(140,2.0);if(row.hasRawValues)row.rawValues.emplace_back("2");}
        if(kind==7u){auto& row=raw(data);row.groups.emplace_back(300,UTF8STRING("duplicate"));if(row.hasRawValues)row.rawValues.emplace_back("duplicate");}
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;
        data.scales=typed;data.rawNamedResourceObjects=raws;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,State{})||!values(output,State{}))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned kind=0u;kind<4u;++kind) {
        materialBodyControls::Editing adapter;adapter.phase=phase;dx_data data;
        if(!write(input,recipe("AC1027",binary,false),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.scales.front().paperUnits=4;const auto typed=data.scales;const auto raws=data.rawNamedResourceObjects;const auto dictionaries=data.dictionaries;
        adapter.change=[&]{if(kind==0u)data.scales.front().paperUnits=8;if(kind==1u)rawValue(data,300,"late raw",binary);
            if(kind==2u)data.scales.back()=data.scales.front();if(kind==3u)data.dictionaries.front().m_entries.front().m_handle=0xEA09u;};
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++callbacks;
        adapter.active=false;data.scales=typed;data.rawNamedResourceObjects=raws;data.dictionaries=dictionaries;State wanted;wanted.paper=4;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted)||!values(output,wanted))return fail(__LINE__);++retries;++readbacks;
    }
    for(bool binary:{false,true}) {
        auto fields=recipe("AC1027",false,false);for(auto& field:fields)if(field.first==140){field.second=" 0002.000 ";break;}
        {std::ofstream file(input,std::ios::binary);for(const auto& field:fields)file<<field.first<<'\n'<<field.second<<'\n';if(!file)return fail(__LINE__);}
        dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.scales.front().name="lexical edit";State wanted;wanted.name="lexical edit";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted)||!values(output,wanted))return fail(__LINE__);++readbacks;
        if(!binary){unsigned selected=0u;for(const auto& field:materialBodyControls::physicalTags(output,false))if(field.first==140&&field.second==" 0002.000 ")++selected;if(selected!=1u)return fail(__LINE__);++lexical;}
    }
    for(bool binary:{false,true}) {
        dx_iface adapter;dx_data data;if(!write(input,recipe("AC1027",binary,false),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.scales.front().name="fault edit";State wanted;wanted.name="fault edit";
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);
        for(long offset:{0L,1L,2L,4L,8L,16L,32L,64L,128L}) {
            sentinel(output);const auto before=materialFailedAllocations;const bool prepared=A::prepareScales(adapter,offset,binary);const bool injected=materialFailedAllocations!=before;
            if(prepared==injected||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);if(injected)++prepFaults;
            if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted)||!values(output,wanted))return fail(__LINE__);++retries;++readbacks;
        }
        data.scales.front().name.assign(1024u*1024u,'A');sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++budgetRefusals;
        data.scales.front().name=wanted.name;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted)||!values(output,wanted))return fail(__LINE__);++retries;++readbacks;
        Replay replay;replay.binary=binary;replay.previous=dir/(binary?"scale-proof-bin.dxf":"scale-proof-asc.dxf");
        if(!adapter.fileExport(replay.previous.string(),DRW::AC1027,binary,&data,false,true)||!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);corruptions+=replay.corruptions;
    }
    for(bool binary:{false,true}) {
        auto fields=recipe("AC1027",true,false);for(auto& field:fields)if(field.first==70){field.second="-1";break;}
        dx_iface adapter;dx_data data;if(!write(input,fields,true,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.scales.front().paperUnits=4;State wanted;wanted.paper=4;wanted.flag=65535u;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted)||!values(output,wanted))return fail(__LINE__);++readbacks;++highFlags;
    }
    for(bool binary:{false,true}) {
        auto fields=recipe("AC1027",binary,false);const auto where=std::find(fields.begin(),fields.end(),std::make_pair(320,std::string("CAFE")));
        if(where==fields.end())return fail(__LINE__);fields.insert(where+1,{{100,"VendorScaleSuffix"},{301,"vendor-scale-payload"}});
        dx_iface adapter;dx_data data;if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        data.scales.front().paperUnits=4;State wanted;wanted.paper=4;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!values(output,wanted))return fail(__LINE__);
        const auto outputFields=materialBodyControls::physicalTags(output,binary);const auto suffix=std::find(outputFields.begin(),outputFields.end(),std::make_pair(100,std::string("VendorScaleSuffix")));
        if(suffix==outputFields.end()||suffix+1==outputFields.end()||*(suffix+1)!=std::make_pair(301,std::string("vendor-scale-payload")))return fail(__LINE__);++readbacks;++scopeControls;
        auto& body=raw(data);body.groups.emplace_back(300,UTF8STRING("shadow-name"));if(body.hasRawValues)body.rawValues.emplace_back("shadow-name");
        sentinel(output);if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++refusals;++scopeControls;
        body.groups.pop_back();if(body.hasRawValues)body.rawValues.pop_back();
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!values(output,wanted))return fail(__LINE__);++readbacks;++retries;
    }
    for(bool binary:{false,true}) {
        materialBodyControls::Editing adapter;adapter.phase=0u;dx_data data;
        if(!write(input,recipe("AC1027",binary,false),binary,"AC1027")||!adapter.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto page=data.headerC.vars.find("$DWGCODEPAGE");if(page==data.headerC.vars.end()||!page->second||!page->second->content.s)return fail(__LINE__);
        data.scales.front().paperUnits=4;adapter.change=[&]{*page->second->content.s="ANSI_1251";};sentinel(output);
        if(adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!dictionaryVarTransactionControls::keptWithoutTemporary(output))return fail(__LINE__);++headerCallbacks;
        adapter.active=false;*page->second->content.s="ANSI_1252";State wanted;wanted.paper=4;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true)||!proof(output,binary,"AC1027",false,wanted)||!values(output,wanted))return fail(__LINE__);++readbacks;++retries;
    }
    // A supported extension-graph root need not come from a canonical NOD.
    // This is transport/inspector evidence, not native annotation-scale meaning.
    for(bool binary:{false,true}) {
        Tags fields{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,"AC1027"},{0,"ENDSEC"},
            {0,"SECTION"},{2,"TABLES"},{0,"TABLE"},{2,"LTYPE"},{5,"100"},{100,"AcDbSymbolTable"},{70,"1"},
            {0,"LTYPE"},{5,"101"},{102,"{ACAD_XDICTIONARY"},{360,"200"},{102,"}"},{330,"100"},{100,"AcDbSymbolTableRecord"},{100,"AcDbLinetypeTableRecord"},
            {2,"ByLayer"},{70,"0"},{3,""},{72,"65"},{73,"0"},{40,"0"},{0,"ENDTAB"},{0,"ENDSEC"},
            {0,"SECTION"},{2,"OBJECTS"},{0,"SCALE"},{5,"D"},{330,"200"},{100,"AcDbScale"},{70,"0"},{300,"extension label"},{140,"2"},{141,"3"},{290,"0"},
            {0,"DICTIONARY"},{5,"200"},{330,"101"},{100,"AcDbDictionary"},{280,"0"},{281,"1"},{3,"SCALE_TEST"},{350,"D"},{0,"ENDSEC"},{0,"EOF"}};
        dx_iface adapter;dx_data data;if(!write(input,fields,binary,"AC1027")||!adapter.fileImport(input.string(),&data,false)||data.hasNamedObjectDictionary||data.scales.size()!=1u)return fail(__LINE__);
        data.scales.front().paperUnits=4;
        if(!adapter.fileExport(output.string(),DRW::AC1027,binary,&data,false,true))return fail(__LINE__);
        dx_iface reader;dx_data actual;if(!reader.fileImport(output.string(),&actual,false)||actual.scales.size()!=1u||actual.scales.front().paperUnits!=4)return fail(__LINE__);
        if(!A::scalesUnchanged(adapter))return fail(__LINE__);++readbacks;++noNod;
    }
    std::cout<<"SCALE transaction profiles="<<profiles<<"; readbacks="<<readbacks<<"; refusals="<<refusals<<"; retries="<<retries<<"; callbacks="<<callbacks<<"; presence="<<presence<<"; lexical="<<lexical<<"; prepFaults="<<prepFaults<<"; corruptions="<<corruptions<<"; budgetRefusals="<<budgetRefusals<<"; highFlags="<<highFlags<<"; scopeControls="<<scopeControls<<"; headerCallbacks="<<headerCallbacks<<"; noNod="<<noNod<<'\n';return profiles==16u&&prepFaults>0u&&corruptions>0u&&budgetRefusals==2u&&highFlags==2u&&scopeControls==4u&&headerCallbacks==2u&&noNod==2u;
}
}
void testScaleBodyTransactions(TestContext& t) {
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-scale-body-transactions-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=scaleBodyTransactionControls::run(dir);t.expect(passed,"SCALE body transactions preserve represented edits");
    if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"SCALE transaction evidence: "<<dir<<'\n';
}

namespace mlineLtypeProviderControls {bool run(const std::filesystem::path& dir);}
namespace mlineLtypeEditControls {bool run(const std::filesystem::path& dir);}
namespace mlineLtypeDefaultFlagControls {bool run(const std::filesystem::path& dir);}
namespace mlineLtypeReferencedFlagControls {bool run(const std::filesystem::path& dir);}
namespace mlineLtypeMixedShapeTextControls {bool runTemporary();bool runReverseTemporary();}
namespace mlineRetargetControls {bool run(const std::filesystem::path& dir);}
namespace mlineUnusedOffsetControls {bool run(const std::filesystem::path& dir);}
namespace mlineStyleBodyTransactionControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
const std::string initialDescription="source description café^A\\U+1234";
const std::string editedDescription="edited description café^A\\U+1234";
struct Scalars {int flags=0,fill=256;double start=90.0,end=90.0;};
using AciColors=std::array<int,2>;
using LtypeNames=std::array<std::string,2>;
void setScalars(dx_data& data,const Scalars& value) {
    auto& style=data.mLineStyles.front();style.flags=value.flags;style.fillColor=value.fill;style.startAngle=value.start;style.endAngle=value.end;
}
Tags recipe(const std::string& version,bool binary=false,bool description=true,bool angles=true,unsigned scalarMask=15u) {
    Tags fields{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,version},{9,"$DWGCODEPAGE"},{3,"ANSI_1252"},{0,"ENDSEC"},
        {0,"SECTION"},{2,"TABLES"},{0,"TABLE"},{2,"LTYPE"},{5,"100"},{100,"AcDbSymbolTable"},{70,"2"},
        {0,"LTYPE"},{5,"101"},{330,"100"},{100,"AcDbSymbolTableRecord"},{100,"AcDbLinetypeTableRecord"},{2,"ByLayer"},{70,"0"},{3,""},{72,"65"},{73,"0"},{40,"0"},
        {0,"LTYPE"},{5,"102"},{330,"100"},{100,"AcDbSymbolTableRecord"},{100,"AcDbLinetypeTableRecord"},{2,"Continuous"},{70,"0"},{3,""},{72,"65"},{73,"0"},{40,"0"},{0,"ENDTAB"},{0,"ENDSEC"},
        {0,"SECTION"},{2,"OBJECTS"},{0,"DICTIONARY"},{5,"C"},{330,"0"},{100,"AcDbDictionary"},{280,"0"},{281,"1"},
        {3,"ACAD_MLINESTYLE"},{350,"A"},{0,"DICTIONARY"},{5,"A"},{330,"C"},{100,"AcDbDictionary"},{280,"0"},{281,"1"},
        {3,"BODY_STYLE"},{350,"D"},{0,"MLINESTYLE"},{5,"D"},{330,"A"},{100,"AcDbMlineStyle"},{2,"BODY_STYLE"}};
    if(scalarMask&1u)fields.emplace_back(70,"0");
    if(description)fields.emplace_back(3,materialBodyControls::encodedText(initialDescription,version,binary,"ANSI_1252"));
    if(scalarMask&2u)fields.emplace_back(62,"256");
    if(angles&&(scalarMask&4u))fields.emplace_back(51,"90");if(angles&&(scalarMask&8u))fields.emplace_back(52,"90");
    fields.insert(fields.end(),{{71,"2"},{49,"0.5"},{62,"1"},{6,"ByLayer"},{49,"-0.25"},{62,"3"},{6,"Continuous"},{301,"opaque-mline-tail"},
        {0,"ENDSEC"},{0,"EOF"}});return fields;
}
DRW_RawDxfObject& raw(dx_data& data) {
    for(auto& row:data.rawNamedResourceObjects)if(row.handle==data.mLineStyles.front().handle)return row;
    throw std::runtime_error("MLINESTYLE raw source missing");
}
void rawValue(dx_data& data,int code,const std::string& text,bool binary,const std::string& version="AC1027") {
    auto& row=raw(data);
    for(std::size_t i=0u;i<row.groups.size();++i)if(row.groups[i].code()==code) {
        if(code==2||code==3||code==6||code==301)row.groups[i]=DRW_Variant(code,UTF8STRING(materialBodyControls::encodedText(text,version,binary,"ANSI_1252")));
        else if(code==70||code==62)row.groups[i]=DRW_Variant(code,std::int32_t(std::stoi(text)));
        else row.groups[i]=DRW_Variant(code,std::stod(text));
        if(row.hasRawValues)row.rawValues[i]=(code==2||code==3||code==6||code==301)?materialBodyControls::encodedText(text,version,binary,"ANSI_1252"):text;
        return;
    }
    throw std::runtime_error("MLINESTYLE raw role missing");
}
std::vector<std::size_t> elementColorSlots(const DRW_RawDxfObject& record) {
    std::vector<std::size_t> result;unsigned depth=0u,elements=0u;bool body=false;
    for(std::size_t i=0u;i<record.groups.size();++i) {
        const auto& field=record.groups[i];const auto code=field.code();
        if(code==102){if(field.type()!=DRW_Variant::STRING||!field.content.s)throw std::runtime_error("ACI application marker");
            if(*field.content.s=="}"){if(!depth)throw std::runtime_error("ACI application depth");--depth;}else ++depth;continue;}
        if(depth)continue;
        if(code==100){body=field.type()==DRW_Variant::STRING&&field.content.s&&*field.content.s=="AcDbMlineStyle";continue;}
        if(!body)continue;if(code==49)++elements;
        if(code==62&&elements){if(result.size()!=elements-1u)throw std::runtime_error("ACI tuple color count");result.push_back(i);}
    }
    if(depth||result.size()!=elements)throw std::runtime_error("ACI tuple color scope");return result;
}
void rawElementColor(dx_data& data,std::size_t element,int color) {
    auto& record=raw(data);const auto slots=elementColorSlots(record);if(element>=slots.size())throw std::runtime_error("ACI element missing");
    record.groups[slots[element]]=DRW_Variant(62,std::int32_t(color));if(record.hasRawValues)record.rawValues[slots[element]]=std::to_string(color);
}
bool sameDoubleRepresentation(double a,double b) {
    std::uint64_t x=0u,y=0u;std::memcpy(&x,&a,sizeof(x));std::memcpy(&y,&b,sizeof(y));return x==y;
}
bool aciRawUnchanged(const DRW_RawDxfObject& a,const DRW_RawDxfObject& b) {
    if(a.name!=b.name||a.handle!=b.handle||a.parentHandle!=b.parentHandle||a.m_version!=b.m_version
        ||a.hasRawValues!=b.hasRawValues||a.rawValues!=b.rawValues||a.groups.size()!=b.groups.size())return false;
    for(std::size_t i=0u;i<a.groups.size();++i) {
        const auto& x=a.groups[i];const auto& y=b.groups[i];if(x.code()!=y.code()||x.type()!=y.type())return false;
        if(x.type()==DRW_Variant::STRING){if(!x.content.s||!y.content.s||*x.content.s!=*y.content.s)return false;}
        else if(x.type()==DRW_Variant::INTEGER){if(x.i_val()!=y.i_val())return false;}
        else if(x.type()==DRW_Variant::DOUBLE){if(!sameDoubleRepresentation(x.d_val(),y.d_val()))return false;}
        else return false;
    }
    return true;
}
bool modelValues(const dx_data& data,const std::string& description,double start=90.0,double end=90.0,double firstOffset=.5,int flags=0,int fill=256,const AciColors& colors=AciColors{{1,3}},const LtypeNames& names=LtypeNames{{"ByLayer","Continuous"}}) {
    if(data.mLineStyles.size()!=1u)return false;
    const auto& value=data.mLineStyles.front();
    return value.name=="BODY_STYLE"&&value.description==description&&static_cast<std::uint16_t>(value.flags)==static_cast<std::uint16_t>(flags)&&value.fillColor==fill
        &&value.startAngle==start&&value.endAngle==end
        &&std::signbit(value.startAngle)==std::signbit(start)&&std::signbit(value.endAngle)==std::signbit(end)&&value.elements.size()==2u
        &&value.elements[0].offset==firstOffset&&value.elements[0].color==colors[0]&&value.elements[0].linetype==names[0]
        &&value.elements[1].offset==-.25&&value.elements[1].color==colors[1]&&value.elements[1].linetype==names[1];
}
bool values(const std::filesystem::path& path,const std::string& description,double start=90.0,double end=90.0,double firstOffset=.5,int flags=0,int fill=256,const AciColors& colors=AciColors{{1,3}},const LtypeNames& names=LtypeNames{{"ByLayer","Continuous"}}) {
    dx_iface reader;dx_data data;return reader.fileImport(path.string(),&data,false)&&modelValues(data,description,start,end,firstOffset,flags,fill,colors,names);
}
bool proof(const std::filesystem::path& path,bool binary,const std::string& version,const std::string& description,bool descriptionPresent=true,double start=90.0,bool angles=true,const std::string& opaque="opaque-mline-tail",double firstOffset=.5,double end=90.0,int flags=0,int fill=256,unsigned scalarMask=15u,const AciColors& colors=AciColors{{1,3}},const LtypeNames& names=LtypeNames{{"ByLayer","Continuous"}}) {
    using Row=customDictionaryVarControls::Row;std::vector<Row> rows;
    for(const auto& field:materialBodyControls::physicalTags(path,binary)) {
        if(field.first==0){rows.push_back({field.second,{},{},{}});continue;}
        if(rows.empty())continue;auto& row=rows.back();row.fields.push_back(field);
        if(field.first==5&&row.id.empty())row.id=field.second;if(field.first==330&&row.owner.empty())row.owner=field.second;
    }
    const auto find=[&](const std::string& handle)->const Row*{const Row* result=nullptr;for(const auto& row:rows)if(row.id==handle){if(result)return nullptr;result=&row;}return result;};
    const auto entry=[&](const Row& row,const std::string& key)->const Row* {
        const Row* result=nullptr;for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,key)) {
            if(result||row.fields[i+1u].first!=350)return nullptr;result=find(row.fields[i+1u].second);
        }return result;
    };
    const Row* root=nullptr;for(const auto& row:rows)if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
    if(!root)return false;const auto* owner=entry(*root,"ACAD_MLINESTYLE");if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id)return false;
    const auto* style=entry(*owner,"BODY_STYLE");if(!style||style->type!="MLINESTYLE"||style->owner!=owner->id)return false;
    std::map<int,std::vector<std::string>> fields;for(const auto& field:style->fields)fields[field.first].push_back(field.second);
    const auto nums=[&](int code,const std::vector<double>& expected){if(fields[code].size()!=expected.size())return false;for(std::size_t i=0u;i<expected.size();++i)if(std::stod(fields[code][i])!=expected[i]||std::signbit(std::stod(fields[code][i]))!=std::signbit(expected[i]))return false;return true;};
    const bool flagMatched=fields[70].size()==((scalarMask&1u)?1u:0u)
        &&(!(scalarMask&1u)||(std::stoll(fields[70].front())>=-32768&&std::stoll(fields[70].front())<=65535
            &&static_cast<std::uint16_t>(std::stoll(fields[70].front()))==static_cast<std::uint16_t>(flags)));
    return fields[2]==std::vector<std::string>{"BODY_STYLE"}&&fields[3]==(descriptionPresent?std::vector<std::string>{materialBodyControls::encodedText(description,version,binary,"ANSI_1252")}:std::vector<std::string>{})
        &&flagMatched&&nums(62,(scalarMask&2u)?std::vector<double>{double(fill),double(colors[0]),double(colors[1])}:std::vector<double>{double(colors[0]),double(colors[1])})
        &&nums(51,(angles&&(scalarMask&4u))?std::vector<double>{start}:std::vector<double>{})&&nums(52,(angles&&(scalarMask&8u))?std::vector<double>{end}:std::vector<double>{})
        &&nums(71,{2})&&nums(49,{firstOffset,-.25})&&fields[6]==std::vector<std::string>{names[0],names[1]}&&fields[301]==std::vector<std::string>{opaque};
}
bool aciLiteral(const std::filesystem::path& path,bool binary,const AciColors& colors,int fill=256) {
    std::vector<std::pair<int,std::string>> selected;bool style=false,body=false;unsigned depth=0u,styles=0u;
    for(const auto& field:materialBodyControls::physicalTags(path,binary)) {
        if(field.first==0){style=field.second=="MLINESTYLE";body=false;depth=0u;if(style)++styles;continue;}
        if(!style)continue;
        if(field.first==102){if(field.second=="}"){if(!depth)return false;--depth;}else ++depth;continue;}
        if(depth)continue;if(field.first==100){body=field.second=="AcDbMlineStyle";continue;}
        if(body&&(field.first==49||field.first==62||field.first==6))selected.push_back(field);
    }
    const std::array<int,7> codes{{62,49,62,6,49,62,6}};
    if(styles!=1u||selected.size()!=codes.size())return false;
    for(std::size_t i=0u;i<codes.size();++i)if(selected[i].first!=codes[i])return false;
    std::int64_t a=0,b=0,c=0;
    return dx_raster_output::integer(selected[0].second,a)&&a==fill
        &&dx_raster_output::integer(selected[2].second,b)&&b==colors[0]
        &&dx_raster_output::integer(selected[5].second,c)&&c==colors[1]
        &&std::stod(selected[1].second)==.5&&std::stod(selected[4].second)==-.25
        &&selected[3].second=="ByLayer"&&selected[6].second=="Continuous";
}
bool aciProof(const std::filesystem::path& path,bool binary,const AciColors& colors,const std::string& description=initialDescription,int fill=256) {
    return proof(path,binary,"AC1027",description,true,90,true,"opaque-mline-tail",.5,90,0,fill,15u,colors)
        &&values(path,description,90,90,.5,0,fill,colors)&&aciLiteral(path,binary,colors,fill);
}
bool ltypeBasicProof(const std::filesystem::path& path,bool binary,const LtypeNames& names) {
    return proof(path,binary,"AC1027",initialDescription,true,90,true,"opaque-mline-tail",.5,90,0,256,15u,{{1,3}},names)
        &&values(path,initialDescription,90,90,.5,0,256,{{1,3}},names);
}
bool scalarProof(const std::filesystem::path& path,bool binary,const std::string& version,const std::string& description,const Scalars& wanted,unsigned mask=15u) {
    return proof(path,binary,version,description,true,wanted.start,true,"opaque-mline-tail",.5,wanted.end,wanted.flags,wanted.fill,mask)
        &&values(path,description,wanted.start,wanted.end,.5,wanted.flags,wanted.fill);
}
Tags textRecipe(const std::string& version,bool binary,int role,const std::string& text,unsigned mask=15u) {
    auto fields=recipe(version,binary,true,true,mask);bool style=false;
    const auto encoded=materialBodyControls::encodedText(text,version,binary,"ANSI_1252");
    for(auto& field:fields) {
        if(field.first==0)style=field.second=="MLINESTYLE";
        if(role==2&&field.first==3&&field.second=="BODY_STYLE")field.second=encoded;
        if(role==2&&style&&field.first==2)field.second=encoded;
        if(role==6&&field.first==2&&field.second=="Continuous")field.second=encoded;
        if(role==6&&style&&field.first==6&&field.second=="Continuous")field.second=encoded;
    }
    return fields;
}
bool textProof(const std::filesystem::path& path,bool binary,const std::string& version,
        const std::string& page,const std::string& name,const std::string& linetype,
        const std::string& description,const Scalars& scalars=Scalars{},unsigned mask=15u) {
    dx_iface reader;dx_data data;
    if(!reader.fileImport(path.string(),&data,false)||data.mLineStyles.size()!=1u)return false;
    const auto& value=data.mLineStyles.front();
    if(value.name!=name||value.description!=description||value.flags!=scalars.flags||value.fillColor!=scalars.fill
        ||value.startAngle!=scalars.start||value.endAngle!=scalars.end||value.elements.size()!=2u
        ||value.elements[0].offset!=.5||value.elements[0].color!=1||value.elements[0].linetype!="ByLayer"
        ||value.elements[1].offset!=-.25||value.elements[1].color!=3||value.elements[1].linetype!=linetype)return false;
    unsigned linetypes=0u;for(const auto& line:data.lineTypes)if(line.name==linetype)++linetypes;
    if(linetypes!=1u)return false;
    using Row=customDictionaryVarControls::Row;std::vector<Row> rows;
    for(const auto& field:materialBodyControls::physicalTags(path,binary)) {
        if(field.first==0){rows.push_back({field.second,{},{},{}});continue;}
        if(rows.empty())continue;auto& row=rows.back();row.fields.push_back(field);
        if(field.first==5&&row.id.empty())row.id=field.second;
        if(field.first==330&&row.owner.empty())row.owner=field.second;
    }
    const auto find=[&](const std::string& handle)->const Row* {
        const Row* result=nullptr;for(const auto& row:rows)if(row.id==handle){if(result)return nullptr;result=&row;}return result;
    };
    const auto entry=[&](const Row& row,const std::string& key)->const Row* {
        const Row* result=nullptr;
        for(std::size_t i=0u;i+1u<row.fields.size();++i)if(row.fields[i]==std::make_pair(3,key)) {
            if(result||row.fields[i+1u].first!=350)return nullptr;result=find(row.fields[i+1u].second);
        }
        return result;
    };
    const auto encoded=[&](const std::string& text){return materialBodyControls::encodedText(text,version,binary,page);};
    const Row* root=nullptr;for(const auto& row:rows)if(row.type=="DICTIONARY"&&row.owner=="0"){if(root)return false;root=&row;}
    if(!root)return false;const auto* owner=entry(*root,"ACAD_MLINESTYLE");
    if(!owner||owner->type!="DICTIONARY"||owner->owner!=root->id)return false;
    const auto* style=entry(*owner,encoded(name));
    if(!style||style->type!="MLINESTYLE"||style->owner!=owner->id)return false;
    std::map<int,std::vector<std::string>> fields;for(const auto& field:style->fields)fields[field.first].push_back(field.second);
    const auto numbers=[&](int code,const std::vector<double>& expected) {
        if(fields[code].size()!=expected.size())return false;
        for(std::size_t i=0u;i<expected.size();++i)if(std::stod(fields[code][i])!=expected[i])return false;
        return true;
    };
    unsigned linetypeBodies=0u;
    for(const auto& row:rows)if(row.type=="LTYPE")for(const auto& field:row.fields)
        if(field==std::make_pair(2,encoded(linetype)))++linetypeBodies;
    return linetypeBodies==1u&&fields[2]==std::vector<std::string>{encoded(name)}
        &&fields[3]==std::vector<std::string>{encoded(description)}
        &&fields[6]==std::vector<std::string>{"ByLayer",encoded(linetype)}
        &&fields[301]==std::vector<std::string>{"opaque-mline-tail"}
        &&numbers(70,(mask&1u)?std::vector<double>{double(scalars.flags)}:std::vector<double>{})
        &&numbers(62,(mask&2u)?std::vector<double>{double(scalars.fill),1,3}:std::vector<double>{1,3})
        &&numbers(51,(mask&4u)?std::vector<double>{scalars.start}:std::vector<double>{})
        &&numbers(52,(mask&8u)?std::vector<double>{scalars.end}:std::vector<double>{})
        &&numbers(71,{2})&&numbers(49,{.5,-.25});
}
bool peer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;unsigned edited=0u;
    for(auto& value:data.mLineStyles)if(value.name=="PeerMline"){value.description="edited peer café^A\\U+1234";++edited;}
    return edited==1u&&adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
bool scalarPeer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;unsigned edited=0u;
    for(auto& value:data.mLineStyles)if(value.name=="PeerMline") {
        value.description="edited peer café^A\\U+1234";value.flags=273;value.fillColor=6;value.startAngle=22.5;value.endAngle=157.5;++edited;
    }
    return edited==1u&&adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
bool textPeer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary,std::string_view page) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;
    if(!page.empty()) {
        auto header=data.headerC.vars.find("$DWGCODEPAGE");
        if(header==data.headerC.vars.end()||!header->second||!header->second->content.s)return false;
        *header->second->content.s=std::string(page);
    }
    return adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
bool aciPeer(const std::filesystem::path& input,const std::filesystem::path& output,bool binary) {
    dx_iface adapter;dx_data data;if(!adapter.fileImport(input.string(),&data,false))return false;DRW_MLineStyle* selected=nullptr;
    for(const auto& dictionary:data.dictionaries)for(const auto& entry:dictionary.m_entries)if(entry.m_name=="PeerMline")
        for(auto& style:data.mLineStyles)if(style.handle==entry.m_handle&&style.parentHandle==dictionary.handle) {
            if(selected)return false;selected=&style;
        }
    if(!selected||selected->elements.size()!=2u)return false;selected->elements[0].color=0;selected->elements[1].color=256;
    return adapter.fileExport(output.string(),data.sourceVersion,binary,&data,false,true,
        dx_dxfSourceTextPolicy::RequireValidSource,DRW::DxfTextWritePolicy::RequireLossless);
}
Tags aciScopedRecipe(bool binary) {
    auto fields=recipe("AC1027",binary);const auto where=std::find(fields.begin(),fields.end(),std::make_pair(49,std::string("0.5")));
    if(where==fields.end())throw std::runtime_error("ACI offset witness missing");
    fields.insert(where+1,{{102,"{ACI_META"},{62,"-300"},{102,"}"}});return fields;
}
bool aciOpaque(const std::filesystem::path& path,bool binary) {
    const auto fields=materialBodyControls::physicalTags(path,binary);unsigned groups=0u,tails=0u;
    for(std::size_t i=0u;i<fields.size();++i) {
        if(fields[i]==std::make_pair(301,std::string("opaque-mline-tail")))++tails;
        if(fields[i]==std::make_pair(102,std::string("{ACI_META"))) {
            std::int64_t value=0;
            if(i+2u>=fields.size()||fields[i+1u].first!=62||!dx_raster_output::integer(fields[i+1u].second,value)
                ||value!=-300||fields[i+2u]!=std::make_pair(102,std::string("}")))return false;++groups;
        }
    }
    return groups==1u&&tails==1u;
}
struct AciReplay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});std::size_t begin=0u,end=0u;
        for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].code==0&&fields[i].text=="SECTION"&&fields[i+1u].text=="OBJECTS") {
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
        }
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        if(!A::mlineStylesReplay(*this,view))return false;bool selected=false,owning=false;unsigned depth=0u,element=0u;
        for(const auto& field:fields) {
            if(field.code==0){selected=field.text=="MLINESTYLE";owning=false;depth=0u;element=0u;continue;}
            if(!selected||field.begin<begin||field.begin>=end)continue;
            if(field.code==102){if(field.text=="}"){if(!depth)return false;--depth;}else ++depth;continue;}
            if(depth)continue;if(field.code==100){owning=field.text=="AcDbMlineStyle";continue;}
            if(!owning)continue;if(field.code==49)++element;
            if(field.code!=62||!element)continue;if(element>2u)return false;
            auto changed=body;auto at=field.value-begin;const int color=element==1u?1:255;
            if(binary) {
                if(field.end<field.value||field.end-field.value!=2u)return false;
                changed.at(at)=static_cast<char>(color&255);changed.at(at+1u)=static_cast<char>((color>>8)&255);
            } else {
                while(changed.at(at)==' '||changed.at(at)=='\t')++at;
                const auto stop=changed.find('\n',at);if(stop==std::string::npos)return false;
                changed.replace(at,stop-at,std::to_string(color));
            }
            auto bad=view;bad.bytes=changed;
            if(A::mlineStylesReplay(*this,bad)||!A::mlineStylesReplay(*this,view))return false;++corruptions;
        }
        return corruptions==2u&&dx_iface::finalizeDxfWrite();
    }
};
}
}

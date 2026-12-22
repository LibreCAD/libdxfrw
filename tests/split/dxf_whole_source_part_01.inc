#line 2196 "tests/dxf_whole_source_tests.cpp"
static bool binaryDxfXrecordTextGroups300To309FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordTextGroups300To309CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-text-300-309-callback-boundary.dxf";
    BinaryDxfXrecordTextSink300To309 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-text-groups-300-309-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    const std::string value="xrecord-test-val";
    for(int code=300;code<=309;++code){
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(code)+"-text-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXrecordGroup102ControlStringCliCorpus(
    const std::filesystem::path& directory){
    const std::array<std::string,2> values{{"{","}"}};
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n2C\n330\n0\n100\nAcDbXrecord\n";
    for(const auto& value:values)text+="102\n"+value+"\n";
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-group102-control-strings-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(std::size_t i=0u;i<values.size();++i){
        const auto at=complete.find(values[i],searchFrom);
        if(at==std::string::npos||at+values[i].size()>=complete.size()
            ||complete[at+values[i].size()]!='\0')return false;
        const std::size_t payloadAt=at;
        searchFrom=at+values[i].size()+1u;
        const char* role=i==0u?"open":"close";
        for(std::size_t prefix=0u;prefix<=values[i].size();++prefix){
            const auto malformed=complete.substr(0u,payloadAt+prefix);
            const auto name=std::string("group102-")+role+"-payload-prefix-"
                +std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordGroup102ControlStringSink:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=2u){xrecordValuesValid=false;return;}
        const std::array<std::string,2> expected{{"{","}"}};
        for(std::size_t i=0u;i<expected.size();++i){
            if(values[i].code()!=102||values[i].type()!=DRW_Variant::STRING
                ||!values[i].content.s||*values[i].content.s!=expected[i])
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordGroup102ControlStringFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordGroup102ControlStringCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-group102-callback-boundary.dxf";
    BinaryDxfXrecordGroup102ControlStringSink sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-group102-control-strings-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(const char* role:{"open","close"}){
        for(unsigned prefix=0u;prefix<2u;++prefix){
            const auto malformedPath=directory/(
                std::string("group102-")+role+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static std::array<std::uint8_t,3> binaryDxfXrecordChunkValue310To319(int code){
    return {{0xA1u,static_cast<std::uint8_t>(code-310),0x7Fu}};
}
static bool writeBinaryDxfXrecordChunks310To319CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2D")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    static const char hex[]="0123456789ABCDEF";
    for(int code=310;code<=319&&ok;++code){
        const auto value=binaryDxfXrecordChunkValue310To319(code);
        std::string encoded;
        for(const auto byte:value){
            encoded.push_back(hex[(byte>>4)&0x0Fu]);
            encoded.push_back(hex[byte&0x0Fu]);
        }
        ok=writer.writeString(code,encoded);
    }
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-binary-groups-310-319-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=310;code<=319;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        if(at==std::string::npos||at+2u>=complete.size()
            ||static_cast<unsigned char>(complete[at+2u])!=3u)return false;
        const auto value=binaryDxfXrecordChunkValue310To319(code);
        if(complete.compare(at+3u,value.size(),
                reinterpret_cast<const char*>(value.data()),value.size())!=0)
            return false;
        const std::string record=complete.substr(at,6u);
        searchFrom=at+record.size();
        const std::string group="group"+std::to_string(code);
        if(!writeFile(directory/(group+"-length-truncated.dxf"),
                      complete.substr(0u,at+2u)))return false;
        for(std::size_t payloadBytes=0u;payloadBytes<value.size();++payloadBytes){
            if(!writeFile(directory/(group+"-payload-truncated-"
                    +std::to_string(payloadBytes)+".dxf"),
                    complete.substr(0u,at+3u+payloadBytes)))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordChunkSink310To319:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int code=310+static_cast<int>(i);
            const auto* binary=values[i].binary();
            const auto expected=binaryDxfXrecordChunkValue310To319(code);
            if(values[i].code()!=code||values[i].type()!=DRW_Variant::BINARY
                ||binary==nullptr||binary->size()!=expected.size()){
                xrecordValuesValid=false;
                continue;
            }
            for(std::size_t byte=0u;byte<expected.size();++byte)
                if((*binary)[byte]!=expected[byte])xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordChunks310To319FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordChunks310To319CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-chunks-310-319-callback-boundary.dxf";
    BinaryDxfXrecordChunkSink310To319 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-binary-groups-310-319-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=310;code<=319;++code){
        const std::string group="group"+std::to_string(code);
        const std::vector<std::string> cases{
            group+"-length-truncated",
            group+"-payload-truncated-0",
            group+"-payload-truncated-1",
            group+"-payload-truncated-2"};
        for(const auto& caseName:cases){
            std::ifstream malformedInput(directory/(caseName+".dxf"),
                                         std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordHandleValue320To329(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-320);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordHandles320To329CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2D")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=320;code<=329&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-320));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-handle-groups-320-329-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int code=320;code<=329;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-320);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-handle-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordHandleSink320To329:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=320+static_cast<int>(i);
            const auto expected=binaryDxfXrecordHandleValue320To329(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordHandles320To329FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordHandles320To329CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-handles-320-329-callback-boundary.dxf";
    BinaryDxfXrecordHandleSink320To329 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-handle-groups-320-329-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=320;code<=329;++code){
        const std::string value=std::to_string(32+code-320);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-handle-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordSoftPointerValue330To339(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-330);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordSoftPointers330To339CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2E")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=330;code<=339&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-330));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-soft-pointer-groups-330-339-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=330;code<=339;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-330);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-soft-pointer-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordSoftPointerSink330To339:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=330+static_cast<int>(i);
            const auto expected=binaryDxfXrecordSoftPointerValue330To339(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordSoftPointers330To339FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordSoftPointers330To339CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-soft-pointers-330-339-callback-boundary.dxf";
    BinaryDxfXrecordSoftPointerSink330To339 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-soft-pointer-groups-330-339-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=330;code<=339;++code){
        const std::string value=std::to_string(32+code-330);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-soft-pointer-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordHardPointerValue340To349(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-340);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordHardPointers340To349CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"2F")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=340;code<=349&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-340));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-hard-pointer-groups-340-349-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=340;code<=349;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-340);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-hard-pointer-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordHardPointerSink340To349:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=340+static_cast<int>(i);
            const auto expected=binaryDxfXrecordHardPointerValue340To349(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordHardPointers340To349FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordHardPointers340To349CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-hard-pointers-340-349-callback-boundary.dxf";
    BinaryDxfXrecordHardPointerSink340To349 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-hard-pointer-groups-340-349-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=340;code<=349;++code){
        const std::string value=std::to_string(32+code-340);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-hard-pointer-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordSoftOwnerValue350To359(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-350);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordSoftOwners350To359CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"30")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=350;code<=359&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-350));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-soft-owner-groups-350-359-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=350;code<=359;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-350);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-soft-owner-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordSoftOwnerSink350To359:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=350+static_cast<int>(i);
            const auto expected=binaryDxfXrecordSoftOwnerValue350To359(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordSoftOwners350To359FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordSoftOwners350To359CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-soft-owners-350-359-callback-boundary.dxf";
    BinaryDxfXrecordSoftOwnerSink350To359 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-soft-owner-groups-350-359-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=350;code<=359;++code){
        const std::string value=std::to_string(32+code-350);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-soft-owner-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static std::uint32_t binaryDxfXrecordHardOwnerValue360To369(int code){
    const unsigned decimal=32u+static_cast<unsigned>(code-360);
    return static_cast<std::uint32_t>((decimal/10u)*16u+decimal%10u);
}
static bool writeBinaryDxfXrecordHardOwners360To369CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"31")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord");
    for(int code=360;code<=369&&ok;++code)
        ok=writer.writeString(code,std::to_string(32+code-360));
    ok=ok&&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-hard-owner-groups-360-369-complete.dxf",complete))
        return false;
    const std::string body="AcDbXrecord";
    const auto bodyAt=complete.find(body);
    if(bodyAt==std::string::npos||bodyAt+body.size()>=complete.size()
        ||complete[bodyAt+body.size()]!='\0')return false;
    std::size_t searchFrom=bodyAt+body.size()+1u;
    for(int code=360;code<=369;++code){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker,searchFrom);
        const std::string value=std::to_string(32+code-360);
        if(at==std::string::npos||at+2u+value.size()>=complete.size()
            ||complete.compare(at+2u,value.size(),value)!=0
            ||complete[at+2u+value.size()]!='\0')return false;
        searchFrom=at+2u+value.size()+1u;
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformed=complete.substr(0u,at+2u+prefix);
            const auto name="group"+std::to_string(code)
                +"-hard-owner-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
class BinaryDxfXrecordHardOwnerSink360To369:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(!record.m_values.empty()||record.m_handleValues.size()!=10u
            ||record.m_dataEntries.size()!=10u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<record.m_handleValues.size();++i){
            const int code=360+static_cast<int>(i);
            const auto expected=binaryDxfXrecordHardOwnerValue360To369(code);
            const auto& entry=record.m_dataEntries[i];
            if(record.m_handleValues[i]
                    !=std::make_pair(code,expected)
                ||entry.code()!=code||entry.type()!=DRW_Variant::INTEGER64
                ||static_cast<std::uint64_t>(entry.content.i64)!=expected)
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordHardOwners360To369FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordHardOwners360To369CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-hard-owners-360-369-callback-boundary.dxf";
    BinaryDxfXrecordHardOwnerSink360To369 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-hard-owner-groups-360-369-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code=360;code<=369;++code){
        const std::string value=std::to_string(32+code-360);
        for(std::size_t prefix=0u;prefix<=value.size();++prefix){
            const auto malformedPath=directory/("group"+std::to_string(code)
                +"-hard-owner-prefix-"+std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXrecordMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static int binaryDxfXrecordByteValue280To289(int code){
    static constexpr int values[]{0,255,128,127,1,2,3,64,200,42};
    return code>=280&&code<=289?values[code-280]:-1;
}
static bool writeBinaryDxfXrecordByteGroups280To289CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"XRECORD")
        &&writer.writeString(5,"31")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbXrecord")
        &&writer.writeInt16(280,4);
    for(int code=280;code<=289&&ok;++code)
        ok=writer.writeInt16(code,binaryDxfXrecordByteValue280To289(code));
    ok=ok&&writer.writeString(300,"tail-after-byte-values")
        &&writer.writeString(0,"ENDSEC")&&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"xrecord-byte-groups-280-289-complete.dxf",complete))
        return false;
    const std::string subclass="AcDbXrecord";
    const auto bodyAt=complete.find(subclass);
    if(bodyAt==std::string::npos||bodyAt+subclass.size()+1u>=complete.size()
        ||complete[bodyAt+subclass.size()]!='\0')return false;
    std::size_t cursor=bodyAt+subclass.size()+1u;
    const auto codeAt=[&](std::size_t at,int code){
        return at+2u<=complete.size()
            &&static_cast<unsigned char>(complete[at])
                ==static_cast<unsigned char>(code&0xff)
            &&static_cast<unsigned char>(complete[at+1u])
                ==static_cast<unsigned char>((code>>8)&0xff);
    };
    if(!codeAt(cursor,280)||cursor+4u>complete.size()
        ||static_cast<unsigned char>(complete[cursor+2u])!=4u
        ||complete[cursor+3u]!='\0')return false;
    cursor+=4u;
    for(int code=280;code<=289;++code){
        if(!codeAt(cursor,code)||cursor+4u>complete.size()
            ||static_cast<unsigned char>(complete[cursor+2u])
                !=binaryDxfXrecordByteValue280To289(code)
            ||complete[cursor+3u]!='\0')return false;
        const auto malformed=complete.substr(0u,cursor+2u);
        if(!writeFile(directory/("group"+std::to_string(code)
                +"-byte-missing-payload.dxf"),malformed))return false;
        cursor+=4u;
    }
    if(!codeAt(cursor,300))return false;

    const std::string asciiPrefix=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n0\nXRECORD\n5\n31\n330\n0\n"
        "100\nAcDbXrecord\n280\n4\n300\ntail\n280\n";
    const std::string asciiSuffix="\n0\nENDSEC\n0\nEOF\n";
    return writeFile(directory/"xrecord-byte-ascii-overflow-256.dxf",
                     asciiPrefix+"256"+asciiSuffix)
        &&writeFile(directory/"xrecord-byte-ascii-negative.dxf",
                    asciiPrefix+"-1"+asciiSuffix);
}
class BinaryDxfXrecordByteSink280To289:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        if(record.m_cloning!=4||record.m_values.size()!=11u
            ||record.m_dataEntries.size()!=11u){
            xrecordValuesValid=false;return;
        }
        for(std::size_t i=0u;i<10u;++i){
            const int code=280+static_cast<int>(i);
            const int expected=binaryDxfXrecordByteValue280To289(code);
            const auto& value=record.m_values[i];
            const auto& entry=record.m_dataEntries[i];
            if(value.code()!=code||value.type()!=DRW_Variant::INTEGER
                ||value.i_val()!=expected||entry.code()!=code
                ||entry.type()!=DRW_Variant::INTEGER||entry.i_val()!=expected)
                xrecordValuesValid=false;
        }
        const auto& tail=record.m_dataEntries.back();
        if(tail.code()!=300||tail.type()!=DRW_Variant::STRING
            ||tail.content.s==nullptr||*tail.content.s!="tail-after-byte-values")
            xrecordValuesValid=false;
    }
};
static bool binaryDxfXrecordByteGroups280To289FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordByteGroups280To289CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-byte-groups-280-289-callback-boundary.dxf";
    BinaryDxfXrecordByteSink280To289 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    const auto retry=[&](const std::filesystem::path& malformedPath){
        std::ifstream malformedInput(malformedPath,std::ios::binary);
        if(!malformedInput)return false;
        const std::string malformed(
            (std::istreambuf_iterator<char>(malformedInput)),{});
        const unsigned previous=sink.xrecordCallbacks;
        if(!writeFile(path,malformed)||reader.read(&sink,false)
            ||sink.xrecordCallbacks!=previous)return false;
        std::ifstream completeInput(
            directory/"xrecord-byte-groups-280-289-complete.dxf",std::ios::binary);
        if(!completeInput)return false;
        const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
        return writeFile(path,complete)&&reader.read(&sink,false)
            &&sink.xrecordCallbacks==previous+1u&&sink.xrecordValuesValid;
    };
    for(int code=280;code<=289;++code)
        if(!retry(directory/("group"+std::to_string(code)
                +"-byte-missing-payload.dxf")))return false;
    return retry(directory/"xrecord-byte-ascii-overflow-256.dxf")
        &&retry(directory/"xrecord-byte-ascii-negative.dxf");
}
static bool writeBinaryDxfDictionaryByteGroups280To281CliCorpus(
    const std::filesystem::path& directory){
    std::ostringstream bytes(std::ios::out|std::ios::binary);
    bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    dxfWriterBinary writer(&bytes);
    writer.setVersion("AC1027",true);
    const bool ok=writer.writeString(0,"SECTION")
        &&writer.writeString(2,"HEADER")
        &&writer.writeString(9,"$ACADVER")
        &&writer.writeString(1,"AC1027")
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"SECTION")
        &&writer.writeString(2,"OBJECTS")
        &&writer.writeString(0,"DICTIONARY")
        &&writer.writeString(5,"1")
        &&writer.writeString(330,"0")
        &&writer.writeString(100,"AcDbDictionary")
        &&writer.writeInt16(280,1)
        &&writer.writeInt16(281,5)
        &&writer.writeString(0,"ENDSEC")
        &&writer.writeString(0,"EOF")
        &&!writer.hasWriteError();
    if(!ok)return false;
    const std::string complete=bytes.str();
    if(!writeFile(directory/"dictionary-byte-groups-280-281-complete.dxf",complete))
        return false;
    const std::string subclass="AcDbDictionary";
    const auto bodyAt=complete.find(subclass);
    if(bodyAt==std::string::npos||bodyAt+subclass.size()+1u>=complete.size()
        ||complete[bodyAt+subclass.size()]!='\0')return false;
    std::size_t cursor=bodyAt+subclass.size()+1u;
    const auto codeAt=[&](std::size_t at,int code){
        return at+2u<=complete.size()
            &&static_cast<unsigned char>(complete[at])
                ==static_cast<unsigned char>(code&0xff)
            &&static_cast<unsigned char>(complete[at+1u])
                ==static_cast<unsigned char>((code>>8)&0xff);
    };
    for(const auto& pair:{std::pair<int,int>{280,1},{281,5}}){
        if(!codeAt(cursor,pair.first)||cursor+4u>complete.size()
            ||static_cast<unsigned char>(complete[cursor+2u])
                !=static_cast<unsigned char>(pair.second)
            ||complete[cursor+3u]!='\0')return false;
        if(!writeFile(directory/("group"+std::to_string(pair.first)
                +"-dictionary-byte-missing-payload.dxf"),
                complete.substr(0u,cursor+2u)))return false;
        cursor+=4u;
    }
    if(!codeAt(cursor,0)||cursor+2u>=complete.size()
        ||complete.compare(cursor+2u,7u,"ENDSEC\0",7u)!=0)return false;

    const std::string asciiPrefix=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n0\nDICTIONARY\n5\n1\n330\n0\n"
        "100\nAcDbDictionary\n280\n1\n281\n";
    const std::string asciiSuffix="\n0\nENDSEC\n0\nEOF\n";
    return writeFile(directory/"dictionary-byte-ascii-overflow-256.dxf",
                     asciiPrefix+"256"+asciiSuffix)
        &&writeFile(directory/"dictionary-byte-ascii-negative.dxf",
                    asciiPrefix+"-1"+asciiSuffix)
        &&writeFile(directory/"dictionary-byte-ascii-invalid-cloning-6.dxf",
                    asciiPrefix+"6"+asciiSuffix);
}
class BinaryDxfDictionaryByteSink280To281:public Bare{
public:
    unsigned dictionaryCallbacks=0u;
    bool dictionaryValuesValid=true;
    void addNamedObjectDictionary(const DRW_Dictionary& dictionary) override{
        observe(dictionary);
    }
    void addDictionary(const DRW_Dictionary& dictionary) override{
        observe(dictionary);
    }
private:
    void observe(const DRW_Dictionary& dictionary){
        ++dictionaryCallbacks;
        if(dictionary.hardOwner!=1||dictionary.cloning!=5
            ||!dictionary.m_entries.empty())
            dictionaryValuesValid=false;
    }
};
static bool binaryDxfDictionaryByteGroups280To281FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfDictionaryByteGroups280To281CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-dictionary-byte-groups-280-281-callback-boundary.dxf";
    BinaryDxfDictionaryByteSink280To281 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    const auto retry=[&](const std::filesystem::path& sourcePath){
        std::ifstream input(sourcePath,std::ios::binary);
        if(!input)return false;
        const std::string source((std::istreambuf_iterator<char>(input)),{});
        const unsigned previous=sink.dictionaryCallbacks;
        if(!writeFile(path,source)||reader.read(&sink,false)
            ||sink.dictionaryCallbacks!=previous)return false;
        std::ifstream completeInput(
            directory/"dictionary-byte-groups-280-281-complete.dxf",std::ios::binary);
        if(!completeInput)return false;
        const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
        return writeFile(path,complete)&&reader.read(&sink,false)
            &&sink.dictionaryCallbacks==previous+1u&&sink.dictionaryValuesValid;
    };
    for(const int code:{280,281})
        if(!retry(directory/("group"+std::to_string(code)
                +"-dictionary-byte-missing-payload.dxf")))return false;
    return retry(directory/"dictionary-byte-ascii-overflow-256.dxf")
        &&retry(directory/"dictionary-byte-ascii-negative.dxf")
        &&retry(directory/"dictionary-byte-ascii-invalid-cloning-6.dxf");
}
static double binaryDxfXrecordPointValue10To17(int pointCode,int component){
    return static_cast<double>(pointCode*10+component)+0.125;
}
static std::string binaryDxfDoubleBytes(double value){
    std::uint64_t bits=0u;
    std::memcpy(&bits,&value,sizeof(bits));
    char bytes[sizeof(bits)];
    for(std::size_t i=0u;i<sizeof(bits);++i)
        bytes[i]=static_cast<char>((bits>>(i*8u))&0xffu);
    return std::string(bytes,sizeof(bytes));
}
static bool writeBinaryDxfXrecordPoints10To17CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n29\n330\n0\n100\nAcDbXrecord\n";
    for(int pointCode=10;pointCode<=17;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            text+=std::to_string(code)+"\n"
                +std::to_string(binaryDxfXrecordPointValue10To17(
                    pointCode,component))+"\n";
        }
    }
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-points-groups-10-17-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int pointCode=10;pointCode<=17;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            const unsigned char codeBytes[]{
                static_cast<unsigned char>(code&0xff),
                static_cast<unsigned char>((code>>8)&0xff)};
            const std::string codeMarker(
                reinterpret_cast<const char*>(codeBytes),sizeof(codeBytes));
            const auto at=complete.find(codeMarker,searchFrom);
            if(at==std::string::npos)return false;
            const std::size_t payloadAt=at+sizeof(codeBytes);
            const auto payload=binaryDxfDoubleBytes(
                binaryDxfXrecordPointValue10To17(pointCode,component));
            if(complete.compare(payloadAt,payload.size(),payload)!=0)return false;
            searchFrom=payloadAt+payload.size();
            for(std::size_t prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformed=complete.substr(0u,payloadAt+prefix);
                const auto name="point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf";
                if(!writeFile(directory/name,malformed))return false;
            }
        }
    }
    return true;
}
class BinaryDxfXrecordPointSink10To17:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=8u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int pointCode=10+static_cast<int>(i);
            const auto* point=values[i].coord();
            if(values[i].code()!=pointCode
                ||values[i].type()!=DRW_Variant::COORD||point==nullptr
                ||point->x!=binaryDxfXrecordPointValue10To17(pointCode,0)
                ||point->y!=binaryDxfXrecordPointValue10To17(pointCode,1)
                ||point->z!=binaryDxfXrecordPointValue10To17(pointCode,2))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordPoints10To17FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordPoints10To17CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-points-10-17-callback-boundary.dxf";
    BinaryDxfXrecordPointSink10To17 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-points-groups-10-17-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int pointCode=10;pointCode<=17;++pointCode){
        for(int component=0;component<3;++component){
            for(unsigned prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformedPath=directory/(
                    "point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf");
                std::ifstream malformedInput(malformedPath,std::ios::binary);
                if(!malformedInput)return false;
                const std::string malformed(
                    (std::istreambuf_iterator<char>(malformedInput)),{});
                const unsigned previous=sink.xrecordCallbacks;
                if(!writeFile(path,malformed)||reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous)return false;
                if(!writeFile(path,complete)||!reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous+1u
                    ||!sink.xrecordValuesValid)return false;
            }
        }
    }
    return true;
}
static double binaryDxfXrecordPointValue210To219(int pointCode,int component){
    return static_cast<double>(pointCode*10+component)+0.125;
}
static bool writeBinaryDxfXrecordPoints210To219CliCorpus(
    const std::filesystem::path& directory){
    std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nXRECORD\n5\n2A\n330\n0\n100\nAcDbXrecord\n";
    for(int pointCode=210;pointCode<=219;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            text+=std::to_string(code)+"\n"
                +std::to_string(binaryDxfXrecordPointValue210To219(
                    pointCode,component))+"\n";
        }
    }
    text+="0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xrecord-points-groups-210-219-complete.dxf",complete))
        return false;
    std::size_t searchFrom=0u;
    for(int pointCode=210;pointCode<=219;++pointCode){
        for(int component=0;component<3;++component){
            const int code=pointCode+component*10;
            const unsigned char codeBytes[]{
                static_cast<unsigned char>(code&0xff),
                static_cast<unsigned char>((code>>8)&0xff)};
            const std::string codeMarker(
                reinterpret_cast<const char*>(codeBytes),sizeof(codeBytes));
            const auto at=complete.find(codeMarker,searchFrom);
            if(at==std::string::npos)return false;
            const std::size_t payloadAt=at+sizeof(codeBytes);
            const auto payload=binaryDxfDoubleBytes(
                binaryDxfXrecordPointValue210To219(pointCode,component));
            if(complete.compare(payloadAt,payload.size(),payload)!=0)return false;
            searchFrom=payloadAt+payload.size();
            for(std::size_t prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformed=complete.substr(0u,payloadAt+prefix);
                const auto name="point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf";
                if(!writeFile(directory/name,malformed))return false;
            }
        }
    }
    return true;
}
class BinaryDxfXrecordPointSink210To219:public Bare{
public:
    unsigned xrecordCallbacks=0u;
    bool xrecordValuesValid=true;
    void addXRecord(const DRW_XRecord& record) override{
        ++xrecordCallbacks;
        const auto& values=record.m_dataEntries.empty()
            ?record.m_values:record.m_dataEntries;
        if(values.size()!=10u){xrecordValuesValid=false;return;}
        for(std::size_t i=0u;i<values.size();++i){
            const int pointCode=210+static_cast<int>(i);
            const auto* point=values[i].coord();
            if(values[i].code()!=pointCode
                ||values[i].type()!=DRW_Variant::COORD||point==nullptr
                ||point->x!=binaryDxfXrecordPointValue210To219(pointCode,0)
                ||point->y!=binaryDxfXrecordPointValue210To219(pointCode,1)
                ||point->z!=binaryDxfXrecordPointValue210To219(pointCode,2))
                xrecordValuesValid=false;
        }
    }
};
static bool binaryDxfXrecordPoints210To219FileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXrecordPoints210To219CliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xrecord-points-210-219-callback-boundary.dxf";
    BinaryDxfXrecordPointSink210To219 sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(
        directory/"xrecord-points-groups-210-219-complete.dxf",std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int pointCode=210;pointCode<=219;++pointCode){
        for(int component=0;component<3;++component){
            for(unsigned prefix=0u;prefix<sizeof(double);++prefix){
                const auto malformedPath=directory/(
                    "point"+std::to_string(pointCode)
                    +"-component"+std::to_string(component)
                    +"-payload-prefix-"+std::to_string(prefix)+".dxf");
                std::ifstream malformedInput(malformedPath,std::ios::binary);
                if(!malformedInput)return false;
                const std::string malformed(
                    (std::istreambuf_iterator<char>(malformedInput)),{});
                const unsigned previous=sink.xrecordCallbacks;
                if(!writeFile(path,malformed)||reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous)return false;
                if(!writeFile(path,complete)||!reader.read(&sink,false)
                    ||sink.xrecordCallbacks!=previous+1u
                    ||!sink.xrecordValuesValid)return false;
            }
        }
    }
    return true;
}
static bool writeBinaryDxfXdataIntegerCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1070\n2345\n1071\n-1234567\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-integer-complete.dxf",complete))
        return false;

    for(const auto& field:std::vector<std::pair<int,unsigned>>{
            {1070,2u},{1071,4u}}){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(field.first&0xff),
            static_cast<unsigned char>((field.first>>8)&0xff)};
        const std::string marker(reinterpret_cast<const char*>(codeBytes),
                                 sizeof(codeBytes));
        const auto at=complete.find(marker);
        if(at==std::string::npos||complete.find(marker,at+1u)!=std::string::npos)
            return false;
        for(unsigned prefix=0u;prefix<field.second;++prefix){
            const auto malformed=complete.substr(0u,at+sizeof(codeBytes)+prefix);
            const auto name="group"+std::to_string(field.first)
                +"-payload-prefix-"+std::to_string(prefix)+".dxf";
            if(!writeFile(directory/name,malformed))return false;
        }
    }
    return true;
}
static bool binaryDxfXdataIntegerFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataIntegerCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-integer-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-integer-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(const auto& field:std::vector<std::pair<int,unsigned>>{
            {1070,2u},{1071,4u}}){
        for(unsigned prefix=0u;prefix<field.second;++prefix){
            const auto malformedPath=directory/(
                "group"+std::to_string(field.first)+"-payload-prefix-"
                +std::to_string(prefix)+".dxf");
            std::ifstream malformedInput(malformedPath,std::ios::binary);
            if(!malformedInput)return false;
            const std::string malformed(
                (std::istreambuf_iterator<char>(malformedInput)),{});
            if(!checkXdataMalformedAndRetry(
                   reader,sink,path,malformed,complete))return false;
        }
    }
    return true;
}
static bool writeBinaryDxfXdataUnknownTypeCliCorpus(
    const std::filesystem::path& directory){
    const std::string text=
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nA\n330\n9\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbRegAppTableRecord\n2\nSECURITY_APP\n70\n0\n0\nENDTAB\n"
        "0\nTABLE\n2\nLAYER\n5\nB\n330\n0\n100\nAcDbSymbolTable\n70\n1\n"
        "0\nLAYER\n5\nC\n330\nB\n100\nAcDbSymbolTableRecord\n"
        "100\nAcDbLayerTableRecord\n2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nENDTAB\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nPOINT\n5\n1\n8\n0\n10\n1\n20\n2\n30\n3\n"
        "0\nLINE\n5\n2\n8\n0\n10\n4e+2\n20\n5\n30\n6\n"
        "11\n7\n21\n8\n31\n9\n1001\nSECURITY_APP\n"
        "1000\naccepted XDATA control\n"
        "0\nENDSEC\n0\nEOF\n";
    std::string complete;
    if(!encodeBinary(text,complete)
        ||!writeFile(directory/"xdata-unknown-type-complete.dxf",complete))
        return false;
    const char endSection[]{0,'\0','E','N','D','S','E','C','\0'};
    const std::string marker(endSection,sizeof(endSection));
    const auto at=complete.rfind(marker);
    if(at==std::string::npos)return false;
    for(int code:{1006,1007,1008,1009}){
        const unsigned char codeBytes[]{
            static_cast<unsigned char>(code&0xff),
            static_cast<unsigned char>((code>>8)&0xff)};
        std::string malformed=complete;
        malformed.insert(at,reinterpret_cast<const char*>(codeBytes),
                         sizeof(codeBytes));
        const auto name="group"+std::to_string(code)+"-unknown-type.dxf";
        if(!writeFile(directory/name,malformed))return false;
    }
    return true;
}
static bool binaryDxfXdataUnknownTypeFileCallbackBoundary(
    const std::filesystem::path& directory){
    if(!writeBinaryDxfXdataUnknownTypeCliCorpus(directory))return false;
    const auto path=directory/"binary-dxf-xdata-unknown-type-callback-boundary.dxf";
    Bare sink;sink.enabled=false;
    dxfRW reader(path.string().c_str());
    std::ifstream completeInput(directory/"xdata-unknown-type-complete.dxf",
        std::ios::binary);
    if(!completeInput)return false;
    const std::string complete((std::istreambuf_iterator<char>(completeInput)),{});
    for(int code:{1006,1007,1008,1009}){
        const auto malformedPath=directory/(
            "group"+std::to_string(code)+"-unknown-type.dxf");
        std::ifstream malformedInput(malformedPath,std::ios::binary);
        if(!malformedInput)return false;
        const std::string malformed(
            (std::istreambuf_iterator<char>(malformedInput)),{});
        if(!checkXdataMalformedAndRetry(
               reader,sink,path,malformed,complete))return false;
    }
    return true;
}
static bool generateInputs(const std::filesystem::path& directory) {
    const std::string ascii=sourceText();auto hidden=ascii;
    const std::string marker="5\n1E1\n";const auto at=hidden.find(marker);
    if(at==std::string::npos||hidden.find(marker,at+marker.size())!=std::string::npos)return false;
    hidden.insert(at+marker.size(),"102\n{TEST_HIDDEN\n340\nD\n102\n}\n");
    auto comments=ascii;comments.insert(at+marker.size(),"999\nignored inside LAYER\n");
    std::string cleanBinary,hiddenBinary,commentBinary;
    if(!encodeBinary(ascii,cleanBinary)||!encodeBinary(hidden,hiddenBinary)||!encodeBinary(comments,commentBinary))return false;
    for(const auto& entry:std::vector<std::pair<std::string,std::string>>{{"ascii",ascii},{"binary",cleanBinary}}) {
        const auto& kind=entry.first;const auto& data=entry.second;
        if(data.size()<7u||!writeFile(directory/("clean-"+kind+".dxf"),data)
            ||!writeFile(directory/("hidden-"+kind+".dxf"),kind=="ascii"?hidden:hiddenBinary)
            ||!writeFile(directory/("comments-"+kind+".dxf"),kind=="ascii"?comments:commentBinary)
            ||!writeFile(directory/("trailing-"+kind+".dxf"),data+"TRAILING")
            ||!writeFile(directory/("truncated-"+kind+".dxf"),data.substr(0,data.size()-7u)))return false;
    }
    return true;
}
static bool visibilityFileCallbacks(const std::filesystem::path& directory,
                                    const char* version, DRW::Version expectedVersion) {
    struct Capture final : Consumer {
        void addLine(const DRW_Line& line) override { lines.push_back(line.visible); }
        void addProxyEntity(const DRW_ProxyEntity& proxy) override { proxies.push_back(proxy.visible); }
        std::vector<bool> lines, proxies;
    };
    for (bool binary : {false, true}) {
        const auto path = directory / (binary ? "visibility-bin.dxf" : "visibility.dxf");
        {
            std::ofstream out(path, std::ios::binary);
            std::unique_ptr<dxfWriter> writer;
            if (binary) {
                out.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
                writer = std::make_unique<dxfWriterBinary>(&out);
            } else {
                writer = std::make_unique<dxfWriterAscii>(&out);
            }
            writer->setVersion(version, true);
            if (!writer->writeString(0, "SECTION") || !writer->writeString(2, "HEADER")
                || !writer->writeString(9, "$ACADVER") || !writer->writeString(1, version)
                || !writer->writeString(0, "ENDSEC"))
                return false;
            if (!writer->writeString(0, "SECTION") || !writer->writeString(2, "ENTITIES"))
                return false;
            int handle = 40;
            for (int value : {0, 1, 2, -2}) {
                if (!writer->writeString(0, "LINE") || !writer->writeString(5, std::to_string(handle++))
                    || !writer->writeString(100, "AcDbEntity") || !writer->writeInt16(60, value)
                    || !writer->writeString(100, "AcDbLine")
                    || !writer->writeDouble(10, 0) || !writer->writeDouble(20, 0)
                    || !writer->writeDouble(11, 1) || !writer->writeDouble(21, 1)
                    || !writer->writeString(0, "ACAD_PROXY_ENTITY")
                    || !writer->writeString(5, std::to_string(handle++))
                    || !writer->writeString(100, "AcDbEntity") || !writer->writeInt16(60, value)
                    || !writer->writeString(100, "AcDbProxyEntity") || !writer->writeInt32(90, 501)
                    || !writer->writeInt32(91, 600) || !writer->writeInt32(92, 1)
                    || !writer->writeString(310, "AB"))
                    return false;
            }
            if (!writer->writeString(0, "ENDSEC") || !writer->writeString(0, "EOF"))
                return false;
        }
        Capture capture;
        dx_data data;
        const std::vector<bool> expected{true, false, false, false};
        const bool read = capture.import(path.string(), data);
        if (!read || data.sourceVersion != expectedVersion || capture.lines != expected || capture.proxies != expected) {
            std::cerr << version << " group 60 visibility mismatch in " << path
                      << " read=" << read << " version=" << data.sourceVersion
                      << " lines=" << capture.lines.size() << " proxies=" << capture.proxies.size() << '\n';
            return false;
        }
    }
    return true;
}

int main(int argc,char* argv[]) {
    if(argc==3&&std::string(argv[1])=="--write-binary-group90-cli-corpus"){
        return writeBinaryGroup90CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-ascii-group10-cli-corpus"){
        return writeAsciiGroup10CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group10-cli-corpus"){
        return writeBinaryGroup10CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group310-cli-corpus"){
        return writeBinaryGroup310CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group310-limit-corpus"){
        return writeBinaryGroup310LimitCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-group319-cli-corpus"){
        return writeBinaryGroup319CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-chunk-code-family-cli-corpus"){
        return writeBinaryDxfChunkCodeFamilyCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-group1004-cli-corpus"){
        return writeBinaryDxfGroup1004CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-group1004-limit-cli-corpus"){
        return writeBinaryDxfGroup1004LimitCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-group1001-terminator-cli-corpus"){
        return writeBinaryDxfGroup1001TerminatorCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-string-family-cli-corpus"){
        return writeBinaryDxfXdataStringFamilyCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-brace-cli-corpus"){
        return writeBinaryDxfXdataBraceCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-vector-family-cli-corpus"){
        return writeBinaryDxfXdataVectorFamilyCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-scalar-double-cli-corpus"){
        return writeBinaryDxfXdataScalarDoubleCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-double-1043-cli-corpus"){
        return writeBinaryDxfXdataDouble1043CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-doubles-1044-1059-cli-corpus"){
        return writeBinaryDxfXdataDoubles1044To1059CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-integers-1060-1069-cli-corpus"){
        return writeBinaryDxfXdataIntegers1060To1069CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i64-160-169-cli-corpus"){
        return writeBinaryDxfXrecordI64Groups160To169CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i16-170-179-cli-corpus"){
        return writeBinaryDxfXrecordI16Groups170To179CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i16-60-79-cli-corpus"){
        return writeBinaryDxfXrecordI16Groups60To79CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i16-270-279-cli-corpus"){
        return writeBinaryDxfXrecordI16Groups270To279CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-i32-90-99-cli-corpus"){
        return writeBinaryDxfXrecordI32Groups90To99CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-doubles-140-149-cli-corpus"){
        return writeBinaryDxfXrecordDoubles140To149CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-doubles-38-59-cli-corpus"){
        return writeBinaryDxfXrecordDoubles38To59CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-text-1-4-cli-corpus"){
        return writeBinaryDxfXrecordTextGroups1To4CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-text-6-9-cli-corpus"){
        return writeBinaryDxfXrecordTextGroups6To9CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-text-300-309-cli-corpus"){
        return writeBinaryDxfXrecordTextGroups300To309CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-group102-control-cli-corpus"){
        return writeBinaryDxfXrecordGroup102ControlStringCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-binary-310-319-cli-corpus"){
        return writeBinaryDxfXrecordChunks310To319CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-handles-320-329-cli-corpus"){
        return writeBinaryDxfXrecordHandles320To329CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-soft-pointers-330-339-cli-corpus"){
        return writeBinaryDxfXrecordSoftPointers330To339CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-hard-pointers-340-349-cli-corpus"){
        return writeBinaryDxfXrecordHardPointers340To349CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-soft-owners-350-359-cli-corpus"){
        return writeBinaryDxfXrecordSoftOwners350To359CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-hard-owners-360-369-cli-corpus"){
        return writeBinaryDxfXrecordHardOwners360To369CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-byte-280-289-cli-corpus"){
        return writeBinaryDxfXrecordByteGroups280To289CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-dictionary-byte-280-281-cli-corpus"){
        return writeBinaryDxfDictionaryByteGroups280To281CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-points-10-17-cli-corpus"){
        return writeBinaryDxfXrecordPoints10To17CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xrecord-points-210-219-cli-corpus"){
        return writeBinaryDxfXrecordPoints210To219CliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-integer-cli-corpus"){
        return writeBinaryDxfXdataIntegerCliCorpus(argv[2])?0:1;
    }
    if(argc==3&&std::string(argv[1])=="--write-binary-dxf-xdata-unknown-type-cli-corpus"){
        return writeBinaryDxfXdataUnknownTypeCliCorpus(argv[2])?0:1;
    }
    const auto directory=std::filesystem::temp_directory_path()/
        ("dxf-whole-source-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(directory);struct Clean {std::filesystem::path p;~Clean(){std::error_code ec;std::filesystem::remove_all(p,ec);}} cleanup{directory};
    const std::string root=directory.string()+"/";
    if(!generateInputs(directory))return 27;
    for (const auto& version : DRW::dwgVersionStrings) {
        if (version.second >= DRW::AC1015 && version.second <= DRW::AC1032
            && !visibilityFileCallbacks(directory, version.first, version.second))
            return 94;
    }
    if(!binaryGroup90FileCallbackBoundary(directory))return 54;
    if(!asciiGroup10FileCallbackBoundary(directory))return 55;
    if(!binaryGroup10FileCallbackBoundary(directory))return 56;
    if(!binaryGroup310FileCallbackBoundary(directory))return 57;
    if(!binaryGroup310LengthLimitBoundary(directory))return 58;
    if(!binaryGroup319FileCallbackBoundary(directory))return 59;
    if(!binaryDxfChunkCodeFamilyFileCallbackBoundary(directory))return 60;
    if(!binaryDxfGroup1004FileCallbackBoundary(directory))return 61;
    if(!binaryDxfGroup1004LengthLimitBoundary(directory))return 62;
    if(!binaryDxfGroup1001TerminatorFileCallbackBoundary(directory))return 63;
    if(!binaryDxfXdataStringFamilyFileCallbackBoundary(directory))return 64;
    if(!binaryDxfXdataBraceFileReaderBoundary(directory))return 65;
    if(!binaryDxfXdataVectorFamilyFileCallbackBoundary(directory))return 66;
    if(!binaryDxfXdataScalarDoubleFileCallbackBoundary(directory))return 67;
    if(!binaryDxfXdataDouble1043FileCallbackBoundary(directory))return 70;
    if(!binaryDxfXdataDoubles1044To1059FileCallbackBoundary(directory))return 71;
    if(!binaryDxfXdataIntegers1060To1069FileCallbackBoundary(directory))return 72;
    if(!binaryDxfXrecordI64Groups160To169FileCallbackBoundary(directory))return 73;
    if(!binaryDxfXrecordI16Groups170To179FileCallbackBoundary(directory))return 74;
    if(!binaryDxfXrecordI16Groups60To79FileCallbackBoundary(directory))return 75;
    if(!binaryDxfXrecordI16Groups270To279FileCallbackBoundary(directory))return 76;
    if(!binaryDxfXrecordI32Groups90To99FileCallbackBoundary(directory))return 77;
    if(!binaryDxfXrecordDoubles140To149FileCallbackBoundary(directory))return 78;
    if(!binaryDxfXrecordDoubles38To59FileCallbackBoundary(directory))return 84;
    if(!binaryDxfXrecordTextGroups1To4FileCallbackBoundary(directory))return 79;
    if(!binaryDxfXrecordTextGroups6To9FileCallbackBoundary(directory))return 80;
    if(!binaryDxfXrecordTextGroups300To309FileCallbackBoundary(directory))return 81;
    if(!binaryDxfXrecordGroup102ControlStringFileCallbackBoundary(directory))return 85;
    if(!binaryDxfXrecordChunks310To319FileCallbackBoundary(directory))return 86;
    if(!binaryDxfXrecordHandles320To329FileCallbackBoundary(directory))return 87;
    if(!binaryDxfXrecordSoftPointers330To339FileCallbackBoundary(directory))return 88;
    if(!binaryDxfXrecordHardPointers340To349FileCallbackBoundary(directory))return 89;
    if(!binaryDxfXrecordSoftOwners350To359FileCallbackBoundary(directory))return 90;
    if(!binaryDxfXrecordHardOwners360To369FileCallbackBoundary(directory))return 91;
    if(!binaryDxfXrecordByteGroups280To289FileCallbackBoundary(directory))return 92;
    if(!binaryDxfDictionaryByteGroups280To281FileCallbackBoundary(directory))return 93;
    if(!binaryDxfXrecordPoints10To17FileCallbackBoundary(directory))return 82;
    if(!binaryDxfXrecordPoints210To219FileCallbackBoundary(directory))return 83;
    if(!binaryDxfXdataIntegerFileCallbackBoundary(directory))return 68;
    if(!binaryDxfXdataUnknownTypeFileCallbackBoundary(directory))return 69;
    std::size_t arithmetic=0;if(sum((std::numeric_limits<std::size_t>::max)(),1u,arithmetic)
       ||product((std::numeric_limits<std::size_t>::max)(),2u,arithmetic))return 1;
    unsigned versions=0u;
    for(const char* version:{"AC1009","AC1012","AC1014","AC1015","AC1018","AC1021","AC1024","AC1027","AC1032"}) {
        const std::string text=std::string("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n")+version+"\n0\nENDSEC\n0\nEOF\n";
        std::string binary;if(!encodeBinary(text,binary))return 28;
        for(bool isBinary:{false,true}) {
            const auto path=directory/(std::string("version-")+version+(isBinary?"-binary.dxf":"-ascii.dxf"));
            if(!writeFile(path,isBinary?binary:text))return 29;
            auto adapter=std::make_unique<Consumer>();adapter->enableWholeDxfSourceObservation();
            auto data=std::make_unique<dx_data>();if(!adapter->import(path.string(),*data)
                ||!ConsumerAccess::get(*adapter,*data)||ConsumerAccess::get(*adapter,*data)->binary()!=isBinary)return 30;
            ++versions;
        }
    }
    std::cout<<"version-header-captures="<<versions<<"\n";
    for(const char* kind:{"ascii","binary"}) {
        const auto clean=root+"clean-"+kind+".dxf",unsafe=root+"hidden-"+kind+".dxf";
        auto c=std::make_unique<Adversary>();auto data=std::make_unique<dx_data>();
        c->enableWholeDxfSourceObservation(false);if(!c->import(clean,*data)||ConsumerAccess::get(*c,*data))return 2;
        c->enableWholeDxfSourceObservation(true);data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 3;
        const auto first=ConsumerAccess::get(*c,*data);if(first->fieldCount()!=315u||hidden(*first))return 4;
        auto other=std::make_unique<dx_data>();if(ConsumerAccess::get(*c,*other))return 22;
        const auto originalGeneration=data->importGeneration;const auto originalVersion=data->sourceVersion;
        ++data->importGeneration;if(ConsumerAccess::get(*c,*data))return 23;data->importGeneration=originalGeneration;
        data->sourceVersion=DRW::UNKNOWNV;if(ConsumerAccess::get(*c,*data))return 24;data->sourceVersion=originalVersion;
        auto peak=first->peakBytes();auto work=first->workUsed();auto fields=first->fieldCount();
        const auto baseline=first->field(0).code;
        data=std::make_unique<dx_data>();if(!c->import(unsafe,*data)||!ConsumerAccess::get(*c,*data)||!hidden(*ConsumerAccess::get(*c,*data))||first==ConsumerAccess::get(*c,*data))return 5;
        data=std::make_unique<dx_data>();if(!c->import(root+"comments-"+kind+".dxf",*data)||!ConsumerAccess::get(*c,*data))return 38;
        bool ignored=false;const auto commentSource=ConsumerAccess::get(*c,*data);
        for(std::size_t i=0;i<commentSource->fieldCount();++i){const auto f=commentSource->field(i);
            if(f.code==999&&f.ignored&&commentSource->bounds(f)&&commentSource->value(f)=="ignored inside LAYER")ignored=true;}
        if(!ignored)return 39;
        for(auto mode:{Adversary::Mode::Before,Adversary::Mode::Skip,Adversary::Mode::Duplicate,Adversary::Mode::Cross,
                Adversary::Mode::WrongData,Adversary::Mode::Generation,Adversary::Mode::SkipFinish,Adversary::Mode::DuplicateFinish,Adversary::Mode::QuotaPoison}) {
            c->mode=mode;if(mode==Adversary::Mode::QuotaPoison)DxWholeSourceTestAccess::limits(*c,Limits{1000000u,64u*1024u*1024u,work});
            data=std::make_unique<dx_data>();if(!c->import(clean,*data)||ConsumerAccess::get(*c,*data))return 6;
            DxWholeSourceTestAccess::limits(*c,{});
        }
        c->mode=Adversary::Mode::CrossTicket;c->reentryPath=unsafe;c->foreignHit=false;c->foreignRead=false;
        data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!c->foreignHit||!c->foreignRead
            ||ConsumerAccess::get(*c,*data))return 40;
        c->mode=Adversary::Mode::CrossFinish;c->reentryPath=unsafe;c->foreignHit=false;c->foreignRead=false;
        data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!c->foreignHit||!c->foreignRead
            ||ConsumerAccess::get(*c,*data))return 42;
        c->mode=Adversary::Mode::CopyField;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 14;
        c->mode=Adversary::Mode::After;data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data)
            ||ConsumerAccess::get(*c,*data)->field(0).code!=baseline||first->field(0).code!=baseline
            ||ConsumerAccess::get(*c,*data)->value(ConsumerAccess::get(*c,*data)->field(0))!="SECTION")return 7;
        c->mode=Adversary::Mode::ThrowRecord;data=std::make_unique<dx_data>();bool caught=false;
        try{(void)c->import(clean,*data);}catch(const std::runtime_error&){caught=true;}
        if(!caught||ConsumerAccess::get(*c,*data))return 25;
        c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 26;
        data=std::make_unique<dx_data>();if(!c->import(root+"trailing-"+kind+".dxf",*data)||ConsumerAccess::get(*c,*data))return 8;
        data=std::make_unique<dx_data>();if(c->import(root+"truncated-"+kind+".dxf",*data)||ConsumerAccess::get(*c,*data))return 9;
        DxWholeSourceTestAccess::limits(*c,Limits{fields,peak,work});data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 10;
        for(int i=0;i<3;++i) {
            auto limited=Limits{fields,peak,work};if(i==0)--limited.fields;if(i==1)--limited.bytes;if(i==2)--limited.work;
            DxWholeSourceTestAccess::limits(*c,limited);
            data=std::make_unique<dx_data>();if(!c->import(clean,*data)||ConsumerAccess::get(*c,*data))return 11;
            DxWholeSourceTestAccess::limits(*c,Limits{fields,peak,work});data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 12;
        }
        DxWholeSourceTestAccess::limits(*c,{});c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 31;
        if(c->import(root+"missing-file.dxf",*data)||ConsumerAccess::get(*c,*data))return 32;
        data=std::make_unique<dx_data>();if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 33;
        c->mode=Adversary::Mode::ThrowRecord;caught=false;
        try{(void)c->import(clean,*data);}catch(const std::runtime_error&){caught=true;}
        if(!caught||ConsumerAccess::get(*c,*data))return 34;
        c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 35;
        c->mode=Adversary::Mode::Reentry;c->reentryPath=clean;c->reentryHit=false;data=std::make_unique<dx_data>();
        (void)c->import(clean,*data);if(!c->reentryHit||c->reentryAccepted||ConsumerAccess::get(*c,*data))return 36;
        c->mode=Adversary::Mode::None;data=std::make_unique<dx_data>();
        if(!c->import(clean,*data)||!ConsumerAccess::get(*c,*data))return 37;
        for(std::size_t i=0;i<first->fieldCount();++i) {const auto& f=first->field(i);if(!first->bounds(f))return 13;
            if(first->binary()&&f.kind!=DxfReadRecordView::Text&&f.kind!=DxfReadRecordView::Binary
            &&(!first->value(f).empty()||!first->raw(f).empty()))return 13;}
        auto bad=first->field(0);bad.rawOffset=(std::numeric_limits<std::size_t>::max)();
        if(first->bounds(bad)||!first->raw(bad).empty()||!first->value(bad).empty())return 15;
        { Bare bare;dxfRW direct(clean.c_str());direct.setDxfReadRetainedByteBudget(50000u);bare.enabled=false;
          if(!direct.read(&bare,false)||bare.hasAuthority())return 16;
          bare.enabled=true;if(direct.read(&bare,false)||bare.hasAuthority())return 17;
          direct.setDxfReadRetainedByteBudget(4u*1024u*1024u);
          if(!direct.read(&bare,false)||!bare.hasAuthority())return 18;
          if(!direct.read(&bare,true)||!bare.hasAuthority())return 41;
        }
        {
            std::ifstream file(clean,std::ios::binary);std::string content((std::istreambuf_iterator<char>(file)),{});
            Bare bare;dxfRW direct("");
            if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 43;
            auto truncated=content;if(truncated.size()<4u)return 44;truncated.resize(truncated.size()-4u);
            if(direct.readBuffer(&bare,false,truncated)||bare.hasAuthority())return 45;
            if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 46;
            auto trailing=content;trailing+="TRAILING";
            if(!direct.readBuffer(&bare,false,trailing)||bare.hasAuthority())return 47;
            if(std::string(kind)=="binary") {
                const std::string sentinelPrefix="AutoCAD Binary DXF\r\n\x1a";
                if(sentinelPrefix.size()!=21u||content.size()<sentinelPrefix.size()
                    ||content.compare(0,sentinelPrefix.size(),sentinelPrefix)!=0)return 48;
                const std::string truncatedHeader=content.substr(0,sentinelPrefix.size());
                if(direct.readBuffer(&bare,false,truncatedHeader)||bare.hasAuthority())return 49;
                if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 50;
                auto bodyPresentTruncation=content;
                bodyPresentTruncation.erase(21u,1u);
                const std::string binarySentinel("AutoCAD Binary DXF\r\n\x1a\0",22u);
                if(content.size()<=22u||bodyPresentTruncation.size()+1u!=content.size()
                    ||static_cast<unsigned char>(bodyPresentTruncation[21])!=0u
                    ||bodyPresentTruncation.compare(0u,22u,binarySentinel)!=0
                    ||bodyPresentTruncation.substr(21u)!=content.substr(22u))return 51;
                if(direct.readBuffer(&bare,false,bodyPresentTruncation)||bare.hasAuthority())return 52;
                if(!direct.readBuffer(&bare,false,content)||!bare.hasAuthority())return 53;
            }
        }
        if(std::string(kind)=="ascii") {
            std::ifstream file(clean,std::ios::binary);std::string content((std::istreambuf_iterator<char>(file)),{});
            Bare bare;dxfRW direct("");if(!direct.readAscii(&bare,false,content)||!bare.hasAuthority())return 19;
            auto noNewline=content;if(!noNewline.empty()&&noNewline.back()=='\n')noNewline.pop_back();
            if(!direct.readAscii(&bare,false,noNewline)||!bare.hasAuthority())return 20;
            content+="TRAILING";if(!direct.readAscii(&bare,false,content)||bare.hasAuthority())return 21;
        }
        std::cout<<kind<<" off=pass hidden=observed ignored-comment=observed cross-reader-tickets=refused minting-api=private hostile-callbacks=9 refused context/throw-retry=pass metadata-copy-isolation=pass after-base-byte-isolation=pass trailing=refused truncated=refused exact=pass 3-under/retry=pass shared-cap-fail/retry=pass stale/reentry-retry=pass fields="<<fields<<" peak="<<peak<<" work="<<work<<"\n";
    }
}

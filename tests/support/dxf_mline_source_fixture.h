// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "intern/dxfwriter.h"
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

// Shared generated fixture; each suite retains its own behavior assertions.
static std::string sourceText() {
    const std::pair<int,const char*> tags[] = {
        {  0, "SECTION"}, {  2, "HEADER"}, {  9, "$ACADVER"}, {  1, "AC1027"},
        {  9, "$DWGCODEPAGE"}, {  3, "ANSI_1252"}, {  0, "ENDSEC"}, {  0, "SECTION"},
        {  2, "TABLES"}, {  0, "TABLE"}, {  2, "LTYPE"}, {  5, "100"},
        {100, "AcDbSymbolTable"}, { 70, "    2"}, {  0, "LTYPE"}, {  5, "101"},
        {330, "100"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbLinetypeTableRecord"}, {  2, "ByLayer"},
        { 70, "    0"}, {  3, ""}, { 72, "   65"}, { 73, "    0"},
        { 40, "0"}, {  0, "LTYPE"}, {  5, "102"}, {330, "100"},
        {100, "AcDbSymbolTableRecord"}, {100, "AcDbLinetypeTableRecord"}, {  2, "Continuous"}, { 70, "    0"},
        {  3, ""}, { 72, "   65"}, { 73, "    0"}, { 40, "0"},
        {  0, "ENDTAB"}, {  0, "TABLE"}, {  2, "LAYER"}, {  5, "1E0"},
        {100, "AcDbSymbolTable"}, { 70, "    1"}, {  0, "LAYER"}, {  5, "1E1"},
        {330, "1E0"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbLayerTableRecord"}, {  2, "0"},
        { 70, "    0"}, { 62, "    7"}, {  6, "Continuous"}, {  0, "ENDTAB"},
        {  0, "TABLE"}, {  2, "BLOCK_RECORD"}, {  5, "200"}, {100, "AcDbSymbolTable"},
        { 70, "    3"}, {  0, "BLOCK_RECORD"}, {  5, "201"}, {330, "200"},
        {100, "AcDbSymbolTableRecord"}, {100, "AcDbBlockTableRecord"}, {  2, "*Model_Space"}, { 70, "    0"},
        {  0, "BLOCK_RECORD"}, {  5, "202"}, {330, "200"}, {100, "AcDbSymbolTableRecord"},
        {100, "AcDbBlockTableRecord"}, {  2, "*Paper_Space"}, { 70, "    0"}, {  0, "BLOCK_RECORD"},
        {  5, "203"}, {330, "200"}, {100, "AcDbSymbolTableRecord"}, {100, "AcDbBlockTableRecord"},
        {  2, "AuthorityBlock"}, { 70, "    0"}, {  0, "ENDTAB"}, {  0, "ENDSEC"},
        {  0, "SECTION"}, {  2, "BLOCKS"}, {  0, "BLOCK"}, {  5, "310"},
        {330, "201"}, {100, "AcDbEntity"}, {  8, "0"}, {100, "AcDbBlockBegin"},
        {  2, "*Model_Space"}, { 70, "    0"}, { 10, "0"}, { 20, "0"},
        { 30, "0"}, {  3, "*Model_Space"}, {  1, ""}, {  0, "ENDBLK"},
        {  5, "311"}, {330, "201"}, {100, "AcDbEntity"}, {  8, "0"},
        {100, "AcDbBlockEnd"}, {  0, "BLOCK"}, {  5, "312"}, {330, "202"},
        {100, "AcDbEntity"}, {  8, "0"}, {100, "AcDbBlockBegin"}, {  2, "*Paper_Space"},
        { 70, "    0"}, { 10, "0"}, { 20, "0"}, { 30, "0"},
        {  3, "*Paper_Space"}, {  1, ""}, {  0, "ENDBLK"}, {  5, "313"},
        {330, "202"}, {100, "AcDbEntity"}, {  8, "0"}, {100, "AcDbBlockEnd"},
        {  0, "BLOCK"}, {  5, "300"}, {330, "203"}, {100, "AcDbEntity"},
        {  8, "0"}, {100, "AcDbBlockBegin"}, {  2, "AuthorityBlock"}, { 70, "    0"},
        { 10, "0"}, { 20, "0"}, { 30, "0"}, {  3, "AuthorityBlock"},
        {  1, ""}, {  0, "MLINE"}, {  5, "D101"}, {330, "203"},
        {100, "AcDbEntity"}, { 62, "    2"}, { 48, "1.25"}, {  8, "0"},
        {100, "AcDbMline"}, {  2, "OLD_ENTITY_NAME"}, {340, "D"}, { 40, "1"},
        { 70, "    1"}, { 71, "    1"}, { 72, "    2"}, { 73, "    2"},
        { 10, "4"}, { 20, "2"}, { 30, "3"}, {210, "0"},
        {220, "0"}, {230, "1"}, { 11, "4"}, { 21, "2"},
        { 31, "3"}, { 12, "1"}, { 22, "0"}, { 32, "0"},
        { 13, "0"}, { 23, "1"}, { 33, "0"}, { 74, "    2"},
        { 41, "0.5"}, { 41, "0"}, { 75, "    0"}, { 74, "    2"},
        { 41, "-0.25"}, { 41, "0"}, { 75, "    0"}, { 11, "14"},
        { 21, "2"}, { 31, "3"}, { 12, "1"}, { 22, "0"},
        { 32, "0"}, { 13, "0"}, { 23, "1"}, { 33, "0"},
        { 74, "    2"}, { 41, "0.5"}, { 41, "0"}, { 75, "    0"},
        { 74, "    2"}, { 41, "-0.25"}, { 41, "0"}, { 75, "    0"},
        {  0, "ENDBLK"}, {  5, "301"}, {330, "203"}, {100, "AcDbEntity"},
        {  8, "0"}, {100, "AcDbBlockEnd"}, {  0, "ENDSEC"}, {  0, "SECTION"},
        {  2, "ENTITIES"}, {  0, "MLINE"}, {  5, "D100"}, {330, "201"},
        {100, "AcDbEntity"}, { 62, "    2"}, { 48, "1.25"}, {  8, "0"},
        {100, "AcDbMline"}, {  2, "OLD_ENTITY_NAME"}, {340, "D"}, { 40, "1"},
        { 70, "    1"}, { 71, "    1"}, { 72, "    2"}, { 73, "    2"},
        { 10, "1"}, { 20, "2"}, { 30, "3"}, {210, "0"},
        {220, "0"}, {230, "1"}, { 11, "1"}, { 21, "2"},
        { 31, "3"}, { 12, "1"}, { 22, "0"}, { 32, "0"},
        { 13, "0"}, { 23, "1"}, { 33, "0"}, { 74, "    2"},
        { 41, "0.5"}, { 41, "0"}, { 75, "    0"}, { 74, "    2"},
        { 41, "-0.25"}, { 41, "0"}, { 75, "    0"}, { 11, "11"},
        { 21, "2"}, { 31, "3"}, { 12, "1"}, { 22, "0"},
        { 32, "0"}, { 13, "0"}, { 23, "1"}, { 33, "0"},
        { 74, "    2"}, { 41, "0.5"}, { 41, "0"}, { 75, "    0"},
        { 74, "    2"}, { 41, "-0.25"}, { 41, "0"}, { 75, "    0"},
        {  0, "ENDSEC"}, {  0, "SECTION"}, {  2, "OBJECTS"}, {  0, "DICTIONARY"},
        {  5, "C"}, {330, "0"}, {100, "AcDbDictionary"}, {280, "    0"},
        {281, "    1"}, {  3, "ACAD_MLINESTYLE"}, {350, "A"}, {  0, "DICTIONARY"},
        {  5, "A"}, {330, "C"}, {100, "AcDbDictionary"}, {280, "    0"},
        {281, "    1"}, {  3, "EFFECTIVE_STYLE"}, {350, "D"}, {  3, "RETARGET_STYLE"},
        {350, "D2"}, {  0, "MLINESTYLE"}, {  5, "D"}, {102, "{ACAD_REACTORS"},
        {330, "A"}, {102, "}"}, {330, "A"}, {100, "AcDbMlineStyle"},
        {  2, "OLD_BODY_NAME"}, { 70, "    2"}, {  3, "source description caf\u00e9^ A\\U+005CU+1234"}, { 62, "  256"},
        { 51, "90"}, { 52, "90"}, { 71, "    2"}, { 49, "0.5"},
        { 62, "    1"}, {  6, "ByLayer"}, { 49, "-0.25"}, { 62, "    3"},
        {  6, "Continuous"}, {  0, "MLINESTYLE"}, {  5, "D2"}, {102, "{ACAD_REACTORS"},
        {330, "A"}, {102, "}"}, {330, "A"}, {100, "AcDbMlineStyle"},
        {  2, "RETARGET_BODY"}, { 70, "    0"}, {  3, "retarget description"}, { 62, "    6"},
        { 51, "90"}, { 52, "90"}, { 71, "    2"}, { 49, "0.5"},
        { 62, "    5"}, {  6, "ByLayer"}, { 49, "-0.25"}, { 62, "    7"},
        {  6, "Continuous"}, {  0, "ENDSEC"}, {  0, "EOF"},
    };
    std::ostringstream out;for(const auto& tag:tags)out<<tag.first<<'\n'<<tag.second<<'\n';return out.str();
}

static bool writeFile(const std::filesystem::path& path,const std::string& bytes){
    std::ofstream out(path,std::ios::binary);out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));return static_cast<bool>(out);
}

static bool encodeBinary(const std::string& text,std::string& result){
    std::ostringstream bytes(std::ios::binary);bytes.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    const bool r12=text.find("AC1009")!=std::string::npos;
    std::unique_ptr<dxfWriter> writer=r12?std::unique_ptr<dxfWriter>(new dxfWriterBinaryR12(&bytes))
        :std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes));
    std::istringstream input(text);std::string code,value;
    while(std::getline(input,code)&&std::getline(input,value)) {
        const auto n=std::stoi(code);bool ok=false;
        // The production binary writer deliberately rejects 999. This local
        // physical decoder probe emits the two-byte code directly; it does not
        // establish native validity of binary 999 comments.
        if(n==999&&!r12){const char marker[]={static_cast<char>(0xe7),static_cast<char>(0x03)};
            bytes.write(marker,2);bytes.write(value.c_str(),static_cast<std::streamsize>(value.size()+1u));continue;}
        switch(dxfValueKindForCode(n)) {
        case DxfValueKind::Str:ok=writer->writeString(n,value);break;
        case DxfValueKind::Dbl:ok=writer->writeDouble(n,std::stod(value));break;
        case DxfValueKind::I16:ok=writer->writeInt16(n,std::stoi(value));break;
        case DxfValueKind::I32:ok=writer->writeInt32(n,std::stoi(value));break;
        case DxfValueKind::I64:ok=writer->writeInt64(n,std::stoll(value));break;
        case DxfValueKind::Bln:ok=writer->writeBool(n,std::stoi(value)!=0);break;
        default:return false;
        }
        if(!ok)return false;
    }
    result=bytes.str();return static_cast<bool>(bytes);
}

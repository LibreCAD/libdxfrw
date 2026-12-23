// SPDX-License-Identifier: GPL-2.0-or-later
#include "drw_entities.h"
#include "drw_objects.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"

#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {
struct Entity : DRW_Line { using DRW_Entity::parseCode; };
struct Table : DRW_Layer { using DRW_TableEntry::parseCode; };

bool check(const DRW_Variant& value, int code) {
    if (value.code() != code) return false;
    if (code >= 1000 && code <= 1005) {
        const std::string expected = code == 1004 ? "A1B2" : code == 1005 ? "ABC123" : "sample";
        return value.stringEquals(expected);
    }
    if (code >= 1040 && code <= 1042)
        return value.type() == DRW_Variant::DOUBLE && value.d_val() == 1.25;
    return value.type() == DRW_Variant::INTEGER
        && value.i_val() == (code == 1070 ? -123 : 123456);
}

bool exercise(bool binary) {
    std::ostringstream bytes;
    std::unique_ptr<dxfWriter> writer;
    if (binary) writer = std::make_unique<dxfWriterBinary>(&bytes);
    else writer = std::make_unique<dxfWriterAscii>(&bytes);
    const int codes[] = {1000, 1001, 1002, 1003, 1004, 1005, 1040, 1041, 1042, 1070, 1071};
    for (int code : codes) {
        bool ok;
        if (code <= 1005) ok = writer->writeString(code, code == 1004 ? "A1B2" : code == 1005 ? "ABC123" : "sample");
        else if (code <= 1042) ok = writer->writeDouble(code, 1.25);
        else if (code == 1070) ok = writer->writeInt16(code, -123);
        else ok = writer->writeInt32(code, 123456);
        if (!ok) return false;
    }
    std::istringstream entityInput(bytes.str()), tableInput(bytes.str());
    auto makeReader = [binary](std::istream& input) -> std::unique_ptr<dxfReader> {
        if (binary) return std::make_unique<dxfReaderBinary>(&input);
        return std::make_unique<dxfReaderAscii>(&input);
    };
    auto entityReader = makeReader(entityInput);
    auto tableReader = makeReader(tableInput);
    Entity entity;
    Table table;
    for (int expected : codes) {
        int code = 0, tableCode = 0;
        if (!entityReader->readRec(&code) || !tableReader->readRec(&tableCode)
            || code != expected || tableCode != expected
            || !entity.parseCode(code, entityReader) || !table.parseCode(tableCode, tableReader))
            { std::cerr << "Read/parse failure at " << expected << " binary=" << binary << " codes=" << code << ',' << tableCode << '\n'; return false; }
        const auto& e = entity.extData.back();
        const auto* t = table.extData.back();
        if (!e || !t || !check(*e, code) || !check(*t, code)) {
            std::cerr << "Value mismatch at " << code << " binary=" << binary << '\n';
            return false;
        }
    }
    return entity.extData.size() == sizeof(codes)/sizeof(codes[0])
        && table.extData.size() == entity.extData.size();
}
}

int main() {
    if (!exercise(false) || !exercise(true)) {
        std::cerr << "DXF XDATA scalar profile mismatch\n";
        return 1;
    }
}

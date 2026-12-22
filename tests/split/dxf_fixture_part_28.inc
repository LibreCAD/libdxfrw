namespace {

void testDictionaryWithoutOwner(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    const std::string contents = R"DXF(0
SECTION
2
HEADER
9
$ACADVER
1
AC1015
0
ENDSEC
0
SECTION
2
OBJECTS
0
DICTIONARY
5
C
100
AcDbDictionary
281
1
3
ACAD_MYAPP
350
1A
0
DICTIONARY
5
1A
100
AcDbDictionary
281
1
3
LC_ENTRY
350
1B
0
ACDBPLACEHOLDER
5
1B
330
1A
0
ENDSEC
0
EOF
)DXF";
    t.expect(importTemporaryDxf("dictionary-without-owner-r2000", contents,
                                interface_, data),
             "no-owner dictionary fixture imports");

    // Code 330 is optional on a DICTIONARY and R2000-era writers routinely omit
    // it. The root is told apart by its handle and its position, not by the
    // absence of an owner group -- so the named dictionary at 1A has to reach
    // the raw net, and the root at C must not, because the writer regenerates
    // that one and a second copy would be a second NamedObjectsDictionary.
    std::size_t rawDictionaries = 0;
    bool rootRouted = false;
    bool namedRouted = false;
    for (const DRW_RawDxfObject& object : interface_.rawObjects) {
        if (object.name != "DICTIONARY")
            continue;
        ++rawDictionaries;
        if (object.handle == 0xCu)
            rootRouted = true;
        if (object.handle == 0x1Au)
            namedRouted = true;
    }

    t.expect(interface_.dictionaries.size() == 2,
             "both dictionaries reach the typed callback");
    t.expect(namedRouted,
             "a named dictionary with no owner group is preserved");
    t.expect(!rootRouted,
             "the root dictionary is not preserved, the writer regenerates it");
    t.expect(rawDictionaries == 1,
             "exactly one dictionary is routed to the raw net");
}

void testMTextBackgroundFillAndDefinedHeight(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    // An R2007 MTEXT with a defined column height and a filled background,
    // with the colour given three ways at once -- which is what the reference
    // asks for: 63 is required even when 421 or 431 carries the answer.
    const std::string contents = R"DXF(0
SECTION
2
HEADER
9
$ACADVER
1
AC1021
0
ENDSEC
0
SECTION
2
ENTITIES
0
MTEXT
5
30
8
0
10
1.0
20
2.0
30
0.0
40
2.5
41
100.0
46
12.5
71
1
72
5
1
filled
73
1
44
1.0
45
1.5
90
1
63
5
421
3368601
431
my colour
441
25
0
ENDSEC
0
EOF
)DXF";
    t.expect(importTemporaryDxf("mtext-background-fill-r2007", contents,
                                interface_, data),
             "MTEXT background fill fixture imports");

    const DRW_MText* mtext = findMText(data);
    t.expect(mtext != nullptr, "the MTEXT reaches the interface");
    if (mtext == nullptr)
        return;

    // Read. Code 46 had no case anywhere in the MTEXT -> TEXT -> LINE ->
    // POINT -> ENTITY chain and fell to the default.
    t.expect(mtext->m_definedHeight == 12.5,
             "code 46, the defined column height, is read");
    t.expect(mtext->m_backgroundFlags == 1, "code 90 is read");
    t.expect(mtext->m_backgroundScale == 1.5, "code 45 is read");
    // 63 and 421 shared one member, so whichever arrived last won.
    t.expect(mtext->m_backgroundColor == 5,
             "code 63 keeps the ACI index once 421 has its own field");
    t.expect(mtext->m_backgroundColorTrue == 3368601,
             "code 421 is read as a true colour of its own");
    t.expect(mtext->m_backgroundColorName == "my colour",
             "code 431 is read");
    t.expect(mtext->m_backgroundTransparency == 25, "code 441 is read");

    // Write. Every one of these was read and none of them was written, so a
    // DXF-to-DXF pass produced an MTEXT with no fill and no defined height.
    interface_.attach(&data);
    const std::filesystem::path output =
        std::filesystem::temp_directory_path() / "libdxfrw-mtext-background.dxf";
    std::error_code error;
    std::filesystem::remove(output, error);
    const bool written = interface_.fileExport(output.string(), DRW::AC1021,
                                               false, &data, false);
    t.expect(written, "the MTEXT is written back out");
    if (!written) {
        std::filesystem::remove(output, error);
        return;
    }

    const auto groups = groupsOfRecord(output, "MTEXT");
    t.expect(!groups.empty(), "the written file holds an MTEXT");
    t.expect(hasGroup(groups, 46), "code 46 is written back");
    t.expect(groupValue(groups, 46) == "12.5", "code 46 keeps its value");
    t.expect(hasGroup(groups, 45), "code 45 is written back");
    t.expect(hasGroup(groups, 90), "code 90 is written back");
    t.expect(hasGroup(groups, 63), "code 63 is written back");
    t.expect(groupValue(groups, 63) == "5", "code 63 keeps the ACI index");
    t.expect(hasGroup(groups, 421), "code 421 is written back");
    t.expect(groupValue(groups, 421) == "3368601", "code 421 keeps its value");
    t.expect(hasGroup(groups, 431), "code 431 is written back");
    t.expect(groupValue(groups, 431) == "my colour", "code 431 keeps its value");
    t.expect(hasGroup(groups, 441), "code 441 is written back");

    std::filesystem::remove(output, error);
}

void testMTextDefinedHeightPresence(TestContext& t) {
    // Authored here from scratch: an explicit zero is distinct from an absent
    // height, and a redundant R2018 context height is not the main group 46.
    const std::string prefix =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1032\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nMTEXT\n10\n11\n20\n22\n"
        "40\n2.5\n41\n35\n1\nheight control\n";
    for (const bool explicitZero : {false, true}) {
        FixtureInterface interface_;
        dx_data data;
        t.expect(importTemporaryDxf("mtext-defined-height-presence",
                     prefix + (explicitZero ? "46\n0\n" : "")
                         + "0\nENDSEC\n0\nEOF\n", interface_, data),
                 "MTEXT height presence control imports");
        const DRW_MText* parsed = findMText(data);
        if (parsed == nullptr) {
            t.expect(false, "MTEXT height presence control is published");
            continue;
        }
        auto* text = const_cast<DRW_MText*>(parsed);
        text->m_r2018RectHeight = 99.0;
        t.expect(text->m_definedHeightPresent == explicitZero,
                 "MTEXT records the source's defined-height presence");
        const DRW_MText copied(*text);
        t.expect(copied.m_definedHeightPresent == explicitZero,
                 "MTEXT copy retains defined-height presence");
        interface_.attach(&data);
        const auto output = std::filesystem::temp_directory_path()
            / "libdxfrw-mtext-height-presence-output.dxf";
        for (const bool binary : {false, true}) {
            t.expect(interface_.fileExport(output.string(), DRW::AC1032,
                                           binary, &data, false),
                     "MTEXT height presence control exports");
            if (!binary) {
                const auto groups = groupsOfRecord(output, "MTEXT");
                t.expect(hasGroup(groups, 46) == explicitZero,
                         "MTEXT distinguishes explicit zero height from absence");
                if (explicitZero && hasGroup(groups, 46))
                    t.expect(std::stod(groupValue(groups, 46)) == 0.0,
                             "MTEXT zero is not the redundant context height");
            }
            FixtureInterface readback;
            dx_data reread;
            t.expect(readback.fileImport(output.string(), &reread, false),
                     "MTEXT height presence output reopens");
            const DRW_MText* reopened = findMText(reread);
            t.expect(reopened != nullptr
                         && reopened->m_definedHeightPresent == explicitZero
                         && reopened->m_definedHeight == 0.0,
                     "ASCII/binary MTEXT preserves zero versus absent height");
        }
        std::error_code error;
        std::filesystem::remove(output, error);
    }
    class ResetProbe final : public DRW_MText {
    public:
        using DRW_MText::resetDwgState;
    };
    ResetProbe reset;
    reset.m_definedHeight = 9.0;
    reset.m_definedHeightPresent = true;
    reset.resetDwgState();
    t.expect(reset.m_definedHeight == 0.0 && !reset.m_definedHeightPresent,
             "MTEXT reset clears defined-height source state");
}

void testMTextWithoutBackgroundFillIsUnchanged(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    // The other half of the promise: an MTEXT that asks for none of this must
    // not acquire any of it. The optional groups are written only when set.
    const std::string contents = R"DXF(0
SECTION
2
HEADER
9
$ACADVER
1
AC1021
0
ENDSEC
0
SECTION
2
ENTITIES
0
MTEXT
5
30
8
0
10
1.0
20
2.0
30
0.0
40
2.5
41
0.0
71
1
72
5
1
plain
73
1
44
1.0
0
ENDSEC
0
EOF
)DXF";
    t.expect(importTemporaryDxf("mtext-plain-r2007", contents, interface_, data),
             "plain MTEXT fixture imports");

    const DRW_MText* mtext = findMText(data);
    t.expect(mtext != nullptr, "the MTEXT reaches the interface");
    if (mtext == nullptr)
        return;

    interface_.attach(&data);
    const std::filesystem::path output =
        std::filesystem::temp_directory_path() / "libdxfrw-mtext-plain.dxf";
    std::error_code error;
    std::filesystem::remove(output, error);
    t.expect(interface_.fileExport(output.string(), DRW::AC1021, false, &data, false),
             "the plain MTEXT is written back out");

    const auto groups = groupsOfRecord(output, "MTEXT");
    t.expect(!groups.empty(), "the written file holds an MTEXT");
    t.expect(!hasGroup(groups, 46), "no defined height is invented");
    t.expect(!hasGroup(groups, 45), "no background scale is invented");
    t.expect(!hasGroup(groups, 90), "no background flags are invented");
    t.expect(!hasGroup(groups, 63), "no background colour is invented");
    t.expect(!hasGroup(groups, 421), "no true colour is invented");
    t.expect(!hasGroup(groups, 431), "no colour name is invented");
    t.expect(!hasGroup(groups, 441), "no transparency is invented");

    std::filesystem::remove(output, error);
}

void testMTextBackgroundModesWriteOnlyTheirOwnGroups(TestContext& t) {
    // Group 90 says which background mode is in use. 45 (the fill box scale)
    // and 63 (the fill colour) describe a COLOUR fill and belong only to the
    // mode that has one. Writing them whenever 90 is non-zero turns "absent"
    // into "present and zero": a text-frame-only MTEXT came out carrying a
    // zero box scale, where the convention is that the tag is absent and the
    // scale is 1.5.
    struct {
        const char* label;
        const char* groups;
        bool expectColourGroups;
    } cases[] = {
        {"colour fill (90 = 1)", "45\n1.5\n90\n1\n63\n5\n", true},
        {"text frame only (90 = 16)", "90\n16\n", false},
        {"drawing window colour (90 = 2)", "90\n2\n", false},
        {"frame and fill (90 = 17)", "45\n1.5\n90\n17\n63\n5\n", true},
    };

    for (const auto& item : cases) {
        FixtureInterface interface_;
        dx_data data;
        const std::string contents =
            std::string("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n0\nENDSEC\n")
            + "0\nSECTION\n2\nENTITIES\n"
            + "0\nMTEXT\n5\n30\n8\n0\n10\n1.0\n20\n2.0\n30\n0.0\n"
            + "40\n2.5\n41\n0.0\n1\nfilled\n71\n1\n72\n5\n73\n1\n44\n1.0\n"
            + item.groups + "0\nENDSEC\n0\nEOF\n";
        t.expect(importTemporaryDxf("mtext-background-mode", contents, interface_, data),
                 "background mode fixture imports");
        if (findMText(data) == nullptr) {
            t.expect(false, "the MTEXT reaches the interface");
            continue;
        }

        interface_.attach(&data);
        const std::filesystem::path output =
            std::filesystem::temp_directory_path() / "libdxfrw-mtext-background-mode.dxf";
        std::error_code error;
        std::filesystem::remove(output, error);
        if (!interface_.fileExport(output.string(), DRW::AC1021, false, &data, false)) {
            t.expect(false, "the MTEXT is written back out");
            continue;
        }

        const auto groups = groupsOfRecord(output, "MTEXT");
        t.expect(hasGroup(groups, 90), "the background mode itself is always written");
        t.expect(hasGroup(groups, 45) == item.expectColourGroups,
                 item.expectColourGroups ? "a colour fill writes its box scale"
                                         : "a mode with no colour fill invents no box scale");
        t.expect(hasGroup(groups, 63) == item.expectColourGroups,
                 item.expectColourGroups ? "a colour fill writes its colour"
                                         : "a mode with no colour fill invents no colour");
        std::filesystem::remove(output, error);
    }
}

void testMTextLegacyTrueColorCompatibility(TestContext& t) {
    const std::string contents = R"DXF(0
SECTION
2
HEADER
9
$ACADVER
1
AC1021
0
ENDSEC
0
SECTION
2
ENTITIES
0
MTEXT
5
30
8
0
10
1.0
20
2.0
30
0.0
40
2.5
41
0.0
1
compatibility
71
1
72
5
73
1
44
1.0
45
1.5
90
1
63
5
0
ENDSEC
0
EOF
)DXF";

    const auto run = [&](const std::string& name, std::int32_t legacy,
                         std::int32_t current, bool expectedWrite,
                         const std::string& expectedColor) {
        FixtureInterface interface_;
        dx_data data;
        const std::string stem = "mtext-legacy-truecolor-" + name;
        t.expect(importTemporaryDxf(stem.c_str(), contents, interface_, data),
                 "legacy API MTEXT source imports");
        const DRW_MText* parsed = findMText(data);
        t.expect(parsed != nullptr, "MTEXT source reaches the writer");
        if (parsed == nullptr)
            return;
        auto* mtext = const_cast<DRW_MText*>(parsed);
        mtext->m_backgroundTrueColor = legacy;
        mtext->m_backgroundColorTrue = current;
        interface_.attach(&data);

        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-mtext-legacy-truecolor-" + name + ".dxf");
        std::error_code error;
        std::filesystem::remove(output, error);
        if (!expectedWrite) {
            std::ofstream sentinel(output, std::ios::binary);
            sentinel << "LEGACY_COLOR_SENTINEL";
            sentinel.close();
        }

        const bool written = interface_.fileExport(
            output.string(), DRW::AC1021, false, &data, false);
        t.expect(written == expectedWrite,
                 expectedWrite ? "compatible MTEXT true colour writes"
                               : "invalid current true colour is rejected");
        if (expectedWrite) {
            const auto groups = groupsOfRecord(output, "MTEXT");
            t.expect(hasGroup(groups, 421)
                         && groupValue(groups, 421) == expectedColor,
                     "MTEXT emits the reconciled true colour");
        } else {
            std::ifstream saved(output, std::ios::binary);
            const std::string value((std::istreambuf_iterator<char>(saved)),
                                    std::istreambuf_iterator<char>());
            t.expect(value == "LEGACY_COLOR_SENTINEL",
                     "invalid true colour preserves the existing destination");
        }
        std::filesystem::remove(output, error);
    };

    run("legacy-field", 0x123456, -1, true, "1193046");
    run("current-field-wins", 0x123456, 0x654321, true, "6636321");
    run("invalid-current-field", 0x123456, -2, false, std::string());
}

void testMTextBlackBackgroundColourSurvives(TestContext& t) {
    // 421 is a 24-bit RGB in which 0 is a legal value: pure black. A zero
    // sentinel for "absent" silently dropped it -- the same class of loss this
    // change exists to fix for 63. -1 is the sentinel, matching
    // DRW_Entity::color24.
    FixtureInterface interface_;
    dx_data data;
    const std::string contents = R"DXF(0
SECTION
2
HEADER
9
$ACADVER
1
AC1021
0
ENDSEC
0
SECTION
2
ENTITIES
0
MTEXT
5
30
8
0
10
1.0
20
2.0
30
0.0
40
2.5
41
0.0
1
black
71
1
72
5
73
1
44
1.0
45
1.5
90
1
63
5
421
0
0
ENDSEC
0
EOF
)DXF";
    t.expect(importTemporaryDxf("mtext-black-background", contents, interface_, data),
             "black background fixture imports");
    const DRW_MText* mtext = findMText(data);
    t.expect(mtext != nullptr, "the MTEXT reaches the interface");
    if (mtext == nullptr)
        return;
    t.expect(mtext->m_backgroundColorTrue == 0,
             "a true colour of 0 is read as black, not as absent");

    interface_.attach(&data);
    const std::filesystem::path output =
        std::filesystem::temp_directory_path() / "libdxfrw-mtext-black-background.dxf";
    std::error_code error;
    std::filesystem::remove(output, error);
    t.expect(interface_.fileExport(output.string(), DRW::AC1021, false, &data, false),
             "the MTEXT is written back out");

    const auto groups = groupsOfRecord(output, "MTEXT");
    t.expect(hasGroup(groups, 421), "a black background colour is written back");
    t.expect(groupValue(groups, 421) == "0", "and it is still black");

    std::filesystem::remove(output, error);
}

void testMTextRejectsAnUnsafeBackgroundColourName(TestContext& t) {
    // Group 431 is a string, and it reaches writeUtf8String, which refuses a
    // string carrying a control character. That refusal is a STICKY write
    // error: without screening the field in the write preflight, the record
    // was dropped from the output while fileExport still reported success --
    // a silently missing MTEXT in a file the caller was told was fine.
    FixtureInterface interface_;
    dx_data data;
    std::string contents =
        std::string("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n0\nENDSEC\n")
        + "0\nSECTION\n2\nENTITIES\n"
        + "0\nMTEXT\n5\n30\n8\n0\n10\n1.0\n20\n2.0\n30\n0.0\n"
        + "40\n2.5\n41\n0.0\n1\nhi\n71\n1\n72\n5\n73\n1\n44\n1.0\n"
        + "45\n1.5\n90\n1\n63\n5\n431\nmy";
    contents += '\r';                 // an embedded CR, which readString keeps
    contents += "colour\n0\nENDSEC\n0\nEOF\n";

    t.expect(importTemporaryDxf("mtext-unsafe-colour-name", contents, interface_, data),
             "the fixture still imports; the value is only unwritable, not unreadable");
    const DRW_MText* mtext = findMText(data);
    t.expect(mtext != nullptr, "the MTEXT reaches the interface");
    if (mtext == nullptr)
        return;

    interface_.attach(&data);
    const std::filesystem::path output =
        std::filesystem::temp_directory_path() / "libdxfrw-mtext-unsafe-colour-name.dxf";
    std::error_code error;
    std::filesystem::remove(output, error);
    const bool written =
        interface_.fileExport(output.string(), DRW::AC1021, false, &data, false);

    t.expect(!written,
             "an unwritable colour name fails the export instead of deleting the record");

    std::filesystem::remove(output, error);
}


void testXRecordDataOrder(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    const std::string contents = R"DXF(0
SECTION
2
HEADER
9
$ACADVER
1
AC1014
0
ENDSEC
0
SECTION
2
OBJECTS
0
XRECORD
5
210
330
200
100
AcDbXrecord
102
EXTNAMES
1
BYBLOCK
2
ByBlock
0
ENDSEC
0
EOF
)DXF";
    t.expect(importTemporaryDxf("xrecord-ordered-data-r14", contents,
                                interface_, data),
             "ordered XRECORD body fixture imports");
    t.expect(interface_.xrecords.size() == 1,
             "ordered XRECORD body reaches the typed callback");
    if (interface_.xrecords.size() == 1) {
        const DRW_XRecord& record = interface_.xrecords.front();
        t.expect(record.m_dataEntries.size() == 3,
                 "XRECORD callback retains its ordered body view");
        t.expect(record.m_dataEntries.size() == 3
                     && record.m_dataEntries[0].code() == 102
                     && record.m_dataEntries[1].code() == 1
                     && record.m_dataEntries[2].code() == 2,
                 "XRECORD body pair order is retained across group 102");
    }
}

std::string xRecordCoordinateSource(const std::vector<DRW_Variant>& payload,
                                    bool binary, int cloning = 2) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer;
    if (binary)
        writer = std::make_unique<dxfWriterBinary>(&bytes);
    else
        writer = std::make_unique<dxfWriterAscii>(&bytes);
    for (const auto& field : std::vector<std::pair<int, std::string>>{
             {0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1015"},
             {0, "ENDSEC"}, {0, "SECTION"}, {2, "OBJECTS"}, {0, "XRECORD"},
             {5, "210"}, {330, "200"}, {100, "AcDbXrecord"}})
        writer->writeString(field.first, field.second);
    writer->writeInt16(280, cloning);
    for (const auto& tag : payload) {
        if (tag.type() == DRW_Variant::DOUBLE)
            writer->writeDouble(tag.code(), tag.d_val());
        else if (tag.type() == DRW_Variant::INTEGER)
            writer->writeInt16(tag.code(), tag.i_val());
        else
            writer->writeString(tag.code(), tag.c_str());
    }
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return writer->hasWriteError() ? std::string{} : bytes.str();
}

bool xRecordPointsEqual(const std::vector<DRW_Variant>& values) {
    const std::array<DRW_Coord, 3> expected{{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}}};
    if (values.size() != 5 || values[2].code() != 1 || values[4].code() != 280
        || values[4].i_val() != 9)
        return false;
    const std::array<std::size_t, 3> indices{{0, 1, 3}};
    for (std::size_t index = 0; index < indices.size(); ++index) {
        const auto& value = values[indices[index]];
        const auto& point = expected[index];
        if (value.type() != DRW_Variant::COORD || value.code() != 10
            || value.coord()->x != point.x || value.coord()->y != point.y
            || value.coord()->z != point.z)
            return false;
    }
    return std::string(values[2].c_str()) == "boundary";
}

class XRecordCoordinateWriter final : public dx_iface {
public:
    DRW_XRecord value;
    bool wrote = false;
    void writeObjects() override { wrote = dxfW->writeXRecord(&value); }
};

class XRecordCoordinateProbe : public DRW_XRecord {
public:
    XRecordCoordinateProbe() = default;
    explicit XRecordCoordinateProbe(const DRW_XRecord& value) : DRW_XRecord(value) {}
    using DRW_XRecord::encodeDwg;
};

bool generateXRecordCoordinateDxf(const std::filesystem::path& path,
                                   bool sourceBinary, bool outputBinary) {
    const std::vector<DRW_Variant> payload{
        {10, 1.0}, {20, 2.0}, {30, 3.0}, {10, 4.0}, {20, 5.0}, {30, 6.0},
        {1, std::string("boundary")}, {10, 7.0}, {20, 8.0}, {30, 9.0}, {280, 9}};
    FixtureInterface interface_;
    dx_data imported;
    if (!importTemporaryDxf("xrecord-coordinate-generator",
            xRecordCoordinateSource(payload, sourceBinary), interface_, imported)
        || interface_.xrecords.size() != 1)
        return false;
    XRecordCoordinateWriter writer;
    writer.value = interface_.xrecords.front();
    writer.value.parentHandle = 0;
    dx_data output;
    return writer.fileExport(path.string(), DRW::AC1015, outputBinary, &output, false)
        && writer.wrote;
}

void testXRecordCoordinateTuples(TestContext& t) {
    const std::vector<DRW_Variant> payload{
        {10, 1.0}, {20, 2.0}, {30, 3.0}, {10, 4.0}, {20, 5.0}, {30, 6.0},
        {1, std::string("boundary")}, {10, 7.0}, {20, 8.0}, {30, 9.0}, {280, 9}};
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        FixtureInterface interface_;
        dx_data data;
        t.expect(importTemporaryDxf(binary ? "xrecord-coordinate-binary" : "xrecord-coordinate-ascii",
                     xRecordCoordinateSource(payload, binary), interface_, data)
                     && interface_.xrecords.size() == 1,
                 "literal ASCII/binary repeated XRECORD coordinates import");
        if (interface_.xrecords.size() != 1)
            continue;
        const auto& record = interface_.xrecords.front();
        t.expect(record.hasExactDxfCoordinateTuples()
                     && record.m_cloning == 2 && xRecordPointsEqual(record.m_values)
                     && xRecordPointsEqual(record.m_dataEntries),
                 "both typed XRECORD views retain three distinct same-code tuples");
        bool rawComplete = false;
        for (const auto& raw : interface_.rawObjects) {
            if (raw.name != "XRECORD")
                continue;
            std::vector<double> coordinates;
            for (const auto& tag : raw.groups)
                if (tag.code() == 10 || tag.code() == 20 || tag.code() == 30)
                    coordinates.push_back(tag.d_val());
            rawComplete = coordinates == std::vector<double>{1, 2, 3, 4, 5, 6, 7, 8, 9};
        }
        t.expect(rawComplete, "raw companion retains all nine physical coordinate tags");
        DRW_XRecord copied(record);
        DRW_XRecord assigned;
        assigned = record;
        t.expect(xRecordPointsEqual(copied.m_values) && xRecordPointsEqual(copied.m_dataEntries)
                     && xRecordPointsEqual(assigned.m_values) && xRecordPointsEqual(assigned.m_dataEntries),
                 "XRECORD tuple identity survives both deep-copy routes");
        for (const bool outputBinary : {false, true}) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-xrecord-coordinate-" + std::to_string(nonce)
                   + (binary ? "-binary" : "-ascii")
                   + (outputBinary ? "-to-binary.dxf" : "-to-ascii.dxf"));
            XRecordCoordinateWriter writer;
            writer.value = copied;
            writer.value.parentHandle = 0; // isolated API record, not a graph qualification
            dx_data output;
            const bool written = writer.fileExport(path.string(), DRW::AC1015,
                outputBinary, &output, false);
            FixtureInterface rereader;
            dx_data reread;
            t.expect(written && writer.wrote
                         && rereader.fileImport(path.string(), &reread, false)
                         && rereader.xrecords.size() == 1
                         && xRecordPointsEqual(rereader.xrecords.front().m_values)
                         && xRecordPointsEqual(rereader.xrecords.front().m_dataEntries),
                     "typed XRECORD emits all tuples in ASCII/binary without whole-CLI graph masking");
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    }
}

void testXRecordCoordinateBoundaries(TestContext& t) {
    const std::vector<std::vector<DRW_Variant>> negatives{
        {{10, 1.0}}, // end-of-record partial
        {{10, 1.0}, {20, 2.0}, {1, std::string("interrupt")}, {30, 3.0}},
        {{10, 1.0}, {10, 4.0}, {20, 5.0}, {30, 6.0}},
        {{10, 1.0}, {20, 2.0}, {20, 8.0}, {30, 3.0}},
        {{10, 1.0}, {30, 3.0}, {20, 2.0}},
        {{20, 2.0}, {30, 3.0}, {10, 1.0}},
        {{10, 1.0}, {21, 2.0}, {31, 3.0}},
        {{20, 2.0}, {30, 3.0}}, // completed preceding tuple cannot be reused
        {{10, 1.0}, {20, 2.0}, {330, std::string("101")}, {30, 3.0}}};
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    unsigned number = 0;
    for (const bool binary : {false, true}) {
        for (const auto& negative : negatives) {
            std::vector<DRW_Variant> payload{{10, 91.0}, {20, 92.0}, {30, 93.0}};
            payload.insert(payload.end(), negative.begin(), negative.end());
            FixtureInterface interface_;
            dx_data data;
            t.expect(importTemporaryDxf("xrecord-coordinate-boundary",
                         xRecordCoordinateSource(payload, binary), interface_, data)
                         && interface_.xrecords.size() == 1,
                     "partial/repeated/unordered XRECORD remains tolerant-readable");
            if (interface_.xrecords.size() != 1)
                continue;
            const auto& record = interface_.xrecords.front();
            const auto stableFirst = [](const std::vector<DRW_Variant>& values) {
                return !values.empty() && values.front().type() == DRW_Variant::COORD
                    && values.front().coord()->x == 91 && values.front().coord()->y == 92
                    && values.front().coord()->z == 93;
            };
            t.expect(!record.hasExactDxfCoordinateTuples()
                         && stableFirst(record.m_values) && stableFirst(record.m_dataEntries),
                     "inexact tuples never mutate an earlier complete coordinate");
            DRW_XRecord copied(record);
            DRW_XRecord assigned;
            assigned = copied;
            DRW_XRecord moved(std::move(assigned));
            DRW_XRecord moveAssigned;
            moveAssigned = std::move(moved);
            t.expect(!copied.hasExactDxfCoordinateTuples()
                         && !moveAssigned.hasExactDxfCoordinateTuples(),
                     "copy/move retains inexact disposition without retaining parser cursors");
            bool rawComplete = false;
            for (const auto& raw : interface_.rawObjects) {
                if (raw.name != "XRECORD")
                    continue;
                std::vector<std::pair<int, double>> rawPoints, expected;
                for (const auto& tag : raw.groups) {
                    if (tag.type() == DRW_Variant::DOUBLE)
                        rawPoints.emplace_back(tag.code(), tag.d_val());
                }
                for (const auto& tag : payload) {
                    if (tag.type() == DRW_Variant::DOUBLE)
                        expected.emplace_back(tag.code(), tag.d_val());
                }
                rawComplete = rawPoints == expected;
            }
            t.expect(rawComplete, "raw companion retains inexact physical order and absent components");

            XRecordCoordinateProbe probe(copied);
            dwgBufferW body, strings, handles;
            t.expect(!probe.encodeDwg(DRW::AC1015, &body, &strings, &handles)
                         && body.data().empty() && strings.data().empty() && handles.data().empty(),
                     "typed DWG loss guard rejects partial coordinates before bytes are emitted");
            for (const bool outputBinary : {false, true}) {
                const auto path = std::filesystem::temp_directory_path()
                    / ("libdxfrw-xrecord-inexact-" + std::to_string(nonce)
                       + "-" + std::to_string(number++) + ".dxf");
                const std::string sentinel("original destination\n");
                { std::ofstream stream(path, std::ios::binary); stream << sentinel; }
                XRecordCoordinateWriter writer;
                writer.value = copied;
                writer.value.parentHandle = 0;
                dx_data output;
                const bool written = writer.fileExport(path.string(), DRW::AC1015,
                    outputBinary, &output, false);
                std::ifstream stream(path, std::ios::binary);
                const std::string actual((std::istreambuf_iterator<char>(stream)), {});
                t.expect(!written && !writer.wrote && actual == sentinel,
                         "typed DXF rejects inexact coordinates transactionally instead of inventing components");
                writer.value.reset();
                writer.value.handle = 0x210;
                writer.value.m_values.emplace_back(10, DRW_Coord(1, 2, 3));
                writer.value.m_dataEntries = writer.value.m_values;
                t.expect(writer.fileExport(path.string(), DRW::AC1015, outputBinary, &output, false)
                             && writer.wrote && writer.value.hasExactDxfCoordinateTuples(),
                         "failed-then-reset/from-API DXF write clears prior rejection state");
                std::error_code error;
                std::filesystem::remove(path, error);
            }
            // Explicit reconstruction is intentional, not a silent repair of
            // source presence/order. Clearing the public views alone retains
            // the original inexact disposition until reset().
            copied.m_values.clear();
            copied.m_dataEntries.clear();
            t.expect(!copied.hasExactDxfCoordinateTuples(),
                     "vector replacement alone cannot hide inexact source provenance");
            copied.reset();
            copied.handle = 0x210;
            copied.m_values.emplace_back(10, DRW_Coord(1, 2, 3));
            copied.m_dataEntries = copied.m_values;
            t.expect(copied.hasExactDxfCoordinateTuples(),
                     "reset and explicit from-API reconstruction clears prior disposition");
            XRecordCoordinateProbe restored(copied);
            dwgBufferW restoredBody;
            t.expect(restored.encodeDwg(DRW::AC1015, &restoredBody)
                         && !restoredBody.data().empty(),
                     "reset reconstruction restores typed write eligibility");
        }
        FixtureInterface reuse;
        dx_data reused;
        t.expect(!importTemporaryDxf("xrecord-coordinate-invalid-header",
                     xRecordCoordinateSource({{10, 1.0}}, binary, 6), reuse, reused)
                     && reuse.xrecords.empty(),
                 "invalid cloning header publishes no partial XRECORD");
        t.expect(importTemporaryDxf("xrecord-coordinate-valid-reuse",
                     xRecordCoordinateSource({{10, 1.0}, {20, 2.0}, {30, 3.0}, {280, 9}}, binary),
                     reuse, reused) && reuse.xrecords.size() == 1
                     && reuse.xrecords.front().hasExactDxfCoordinateTuples()
                     && reuse.xrecords.front().m_cloning == 2,
                 "failed-then-valid import does not retain tuple/header failure state");
    }
}

void testXRecordCoordinateWriterDomain(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    const std::vector<int> invalidCoordinateBases = {19, 20, 30, 38};
    unsigned index = 0;
    for (const bool binary : {false, true}) {
        for (const int code : invalidCoordinateBases) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-xrecord-coordinate-domain-"
                   + std::to_string(nonce) + "-" + std::to_string(index++)
                   + ".dxf");
            const std::string sentinel = "existing-xrecord-destination\n";
            {
                std::ofstream output(path, std::ios::binary | std::ios::trunc);
                output << sentinel;
            }
            XRecordCoordinateWriter writer;
            writer.value.handle = 0x210u;
            writer.value.m_values.emplace_back(
                code, DRW_Coord(1.0, 2.0, 3.0));
            writer.value.m_dataEntries = writer.value.m_values;
            dx_data outputData;
            const bool written = writer.fileExport(
                path.string(), DRW::AC1015, binary, &outputData, false);
            std::ifstream output(path, std::ios::binary);
            const std::string bytes(
                std::istreambuf_iterator<char>(output), {});
            t.expect(!written && !writer.wrote && bytes == sentinel,
                     "XRECORD refuses component/non-point COORD bases before publication");
            std::error_code error;
            std::filesystem::remove(path, error);
        }

        const auto validPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-xrecord-coordinate-domain-valid-"
               + std::to_string(nonce) + (binary ? "-binary.dxf" : "-ascii.dxf"));
        XRecordCoordinateWriter validWriter;
        validWriter.value.handle = 0x211u;
        validWriter.value.m_values.emplace_back(
            17, DRW_Coord(4.0, 5.0, 6.0));
        validWriter.value.m_dataEntries = validWriter.value.m_values;
        dx_data validOutputData;
        const bool validWritten = validWriter.fileExport(
            validPath.string(), DRW::AC1015, binary, &validOutputData, false);
        FixtureInterface reader;
        dx_data readData;
        const bool validRead = reader.fileImport(validPath.string(), &readData, false);
        t.expect(validWritten && validWriter.wrote && validRead
                     && reader.xrecords.size() == 1u
                     && reader.xrecords.front().m_dataEntries.size() == 1u
                     && reader.xrecords.front().m_dataEntries.front().code() == 17
                     && reader.xrecords.front().m_dataEntries.front().coord() != nullptr
                     && reader.xrecords.front().m_dataEntries.front().coord()->x == 4.0
                     && reader.xrecords.front().m_dataEntries.front().coord()->y == 5.0
                     && reader.xrecords.front().m_dataEntries.front().coord()->z == 6.0,
                 "XRECORD accepts point base 17 and round-trips it");
        std::error_code error;
        std::filesystem::remove(validPath, error);

        for (const bool ordered : {false, true}) for (const int code : {70, 170}) {
            for (const int high : {32768, 65535}) {
                const auto path = std::filesystem::temp_directory_path()
                    / ("libdxfrw-xrecord-int16-domain-" + std::to_string(nonce)
                       + "-" + std::to_string(index++) + ".dxf");
                const std::string sentinel = "existing-xrecord-destination\n";
                { std::ofstream output(path, std::ios::binary | std::ios::trunc); output << sentinel; }
                XRecordCoordinateWriter writer;
                writer.value.handle = 0x213u;
                auto& values = ordered ? writer.value.m_dataEntries : writer.value.m_values;
                values.emplace_back(code, high);
                dx_data outputData;
                const bool wroteHigh = writer.fileExport(path.string(), DRW::AC1015, binary, &outputData, false);
                if (binary) {
                    std::ifstream prior(path, std::ios::binary);
                    const std::string retained(std::istreambuf_iterator<char>(prior), {});
                    t.expect(!wroteHigh && !writer.wrote && retained == sentinel,
                        "binary XRECORD refuses a positive Int16 pattern that would reopen as negative");
                } else {
                    FixtureInterface capture; dx_data data;
                    const bool read = wroteHigh && capture.fileImport(path.string(), &data, false);
                    t.expect(wroteHigh && writer.wrote && read && capture.xrecords.size() == 1u
                        && capture.xrecords.front().m_dataEntries.size() == 1u
                        && capture.xrecords.front().m_dataEntries.front().i_val() == high,
                        "ASCII XRECORD retains a positive Int16 bit pattern");
                }
                values.clear(); values.emplace_back(code, -1); writer.wrote = false;
                const bool wrote = writer.fileExport(path.string(), DRW::AC1015, binary, &outputData, false);
                FixtureInterface capture; dx_data data;
                const bool read = wrote && capture.fileImport(path.string(), &data, false);
                t.expect(wrote && writer.wrote && read && capture.xrecords.size() == 1u
                    && capture.xrecords.front().m_dataEntries.size() == 1u
                    && capture.xrecords.front().m_dataEntries.front().i_val() == -1,
                    "corrected signed XRECORD Int16 retries and reads back");
                std::error_code cleanup;
                std::filesystem::remove(path, cleanup);
            }
        }

        for (const bool ordered : {false, true}) for (const int high : {32768, 65535}) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-xrecord-byte-domain-" + std::to_string(nonce)
                   + "-" + std::to_string(index++) + ".dxf");
            const std::string sentinel = "existing-xrecord-destination\n";
            { std::ofstream output(path, std::ios::binary | std::ios::trunc); output << sentinel; }
            XRecordCoordinateWriter writer;
            writer.value.handle = 0x213u;
            auto& values = ordered ? writer.value.m_dataEntries : writer.value.m_values;
            values.emplace_back(280, high);
            dx_data outputData;
            const bool refused = !writer.fileExport(path.string(), DRW::AC1015, binary,
                                                     &outputData, false)
                && !writer.wrote;
            std::ifstream prior(path, std::ios::binary);
            const std::string retained(std::istreambuf_iterator<char>(prior), {});
            prior.close();
            values.clear();
            values.emplace_back(280, 9);
            writer.wrote = false;
            const bool wrote = writer.fileExport(path.string(), DRW::AC1015, binary,
                                                  &outputData, false);
            FixtureInterface capture;
            dx_data readback;
            const bool read = wrote && capture.fileImport(path.string(), &readback, false);
            t.expect(refused && retained == sentinel && wrote && writer.wrote && read
                         && capture.xrecords.size() == 1u
                         && capture.xrecords.front().m_dataEntries.size() == 1u
                         && capture.xrecords.front().m_dataEntries.front().code() == 280
                         && capture.xrecords.front().m_dataEntries.front().i_val() == 9,
                     "XRECORD byte group 280 refuses out-of-range values and retries valid byte");
            std::error_code cleanup;
            std::filesystem::remove(path, cleanup);
        }

        for (const bool ordered : {false, true}) for (const int code : {290, 299}) {
            for (const int invalid : {-1, 2, 255}) {
                const auto path = std::filesystem::temp_directory_path()
                    / ("libdxfrw-xrecord-bool-domain-" + std::to_string(nonce)
                       + "-" + std::to_string(index++) + ".dxf");
                const std::string sentinel = "existing-xrecord-destination\n";
                { std::ofstream output(path, std::ios::binary | std::ios::trunc); output << sentinel; }
                XRecordCoordinateWriter writer;
                writer.value.handle = 0x212u;
                auto& values = ordered ? writer.value.m_dataEntries : writer.value.m_values;
                values.emplace_back(code, invalid);
                dx_data outputData;
                const bool refused = !writer.fileExport(path.string(), DRW::AC1015, binary, &outputData, false)
                    && !writer.wrote;
                std::ifstream prior(path, std::ios::binary);
                const std::string retained(std::istreambuf_iterator<char>(prior), {});
                prior.close();
                for (const int valid : {0, 1}) {
                    values.clear(); values.emplace_back(code, valid); writer.wrote = false;
                    const bool wrote = writer.fileExport(path.string(), DRW::AC1015, binary, &outputData, false);
                    FixtureInterface capture; dx_data readback;
                    const bool read = wrote && capture.fileImport(path.string(), &readback, false);
                    t.expect(refused && retained == sentinel && wrote && writer.wrote && read
                        && capture.xrecords.size() == 1u
                        && capture.xrecords.front().m_dataEntries.size() == 1u
                        && capture.xrecords.front().m_dataEntries.front().code() == code
                        && capture.xrecords.front().m_dataEntries.front().i_val() == valid,
                        "noncanonical XRECORD Boolean refuses atomically; corrected value retries and reads back");
                }
                std::error_code cleanup;
                std::filesystem::remove(path, cleanup);
            }
        }
    }
}

void testXRecordPoint18(TestContext& t) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-point18-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) break;
    }
    t.expect(!directory.empty(),"point18 controls own an exclusive scratch directory");
    if (directory.empty()) return;
    const auto path = directory / "point.dxf";
    struct Cleanup { std::filesystem::path path, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path,error); std::filesystem::remove(directory,error);
    } } cleanup{path,directory};
    const std::vector<DRW_Variant> expected{{38,1.25},{39,-2.5},
        {18,DRW_Coord(-0.0,(std::numeric_limits<double>::min)(),(std::numeric_limits<double>::max)())},
        {38,4.25},{39,-8.5},{18,DRW_Coord(std::numeric_limits<double>::denorm_min(),-2.5,0.0)},
        {18,DRW_Coord(1,2,3)},{1,std::string("after-point18")}};
    const auto valuesEqual = [&](const auto& values) {
        if (values.size() != expected.size()) return false;
        const auto bits = [](double a, double b) { return std::memcmp(&a,&b,sizeof(a)) == 0; };
        for (std::size_t n = 0u; n < values.size(); ++n) {
            const auto& a = values[n]; const auto& b = expected[n];
            if (a.code() != b.code() || a.type() != b.type()) return false;
            if (a.type() == DRW_Variant::DOUBLE) { if (!bits(a.d_val(),b.d_val())) return false; }
            else if (a.type() == DRW_Variant::COORD) {
                if (!a.coord() || !bits(a.coord()->x,b.coord()->x) || !bits(a.coord()->y,b.coord()->y) || !bits(a.coord()->z,b.coord()->z)) return false;
            } else if (!a.content.s || *a.content.s != *b.content.s) return false;
        }
        return true;
    };
    const auto check = [&](const DRW_XRecord& record, int cloning) {
        return record.hasExactDxfCoordinateTuples() && record.m_cloning == cloning && valuesEqual(record.m_dataEntries) && valuesEqual(record.m_values);
    };
    unsigned cells = 0u, reexports = 0u, sourceRetries = 0u, budgets = 0u, inexactRetries = 0u;
    for (const auto version : {DRW::AC1014,DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032})
      for (const bool binary : {false,true}) for (const bool compatibilityValues : {false,true}) {
        XRecordCoordinateWriter writer; dx_data storage;
        writer.value.handle = 0xA018u; writer.value.m_cloning = version == DRW::AC1014 ? 0 : 2;
        if (compatibilityValues) writer.value.m_values = expected; else writer.value.m_dataEntries = expected;
        const auto baseline = writer.value;
        const auto write = [&]() { writer.wrote = false; return writer.fileExport(path.string(),version,binary,&storage,false) && writer.wrote; };
        const auto readback = [&](const auto& input) {
            FixtureInterface reader; dx_data actual;
            return reader.fileImport(input,&actual,false) && reader.xrecords.size() == 1u && check(reader.xrecords.front(),baseline.m_cloning);
        };
        const bool wrote = write();
        t.expect(wrote && readback(path.string()),"point18 and standalone38/39 preserve order, exact finite bits and both payload views");
        if (!wrote || !readback(path.string())) return;
        ++cells;
        FixtureInterface first; dx_data data;
        if (!first.fileImport(path.string(),&data,false) || first.xrecords.size() != 1u) { t.expect(false,"point18 actual source import succeeds"); return; }
        writer.value = first.xrecords.front();
        const bool reexported = writer.fileExport(path.string(),version,!binary,&storage,false);
        t.expect(reexported && readback(path.string()),"actual parsed point18 cross-encoding reexport preserves distinct points and standalone scalars");
        if (!reexported || !readback(path.string())) return;
        ++reexports; writer.value = baseline;
        if (version != DRW::AC1032) continue;
        dxfRW input(path.string().c_str());
        const auto admitted = [&](std::size_t cap) {
            input.setDxfReadTypedVariantNodeBudget(cap);
            FixtureInterface reader; dx_data actual; reader.cData = &actual; reader.currentBlock = actual.mBlock;
            const bool read = input.read(&reader,false);
            t.expect(read || reader.xrecords.empty(),"point18 node refusal publishes no partial XRECORD callback");
            return read && reader.xrecords.size() == 1u && check(reader.xrecords.front(),baseline.m_cloning);
        };
        std::size_t low = 0u, high = 65536u;
        t.expect(admitted(high),"point18 public node-budget upper premise succeeds");
        while (low < high) { const auto middle = low + (high - low) / 2u; if (admitted(middle)) high = middle; else low = middle + 1u; }
        t.expect(low != 0u && !admitted(low - 1u) && admitted(low),"point18 exact/one-node-under same-reader retries preserve tuple atomicity");
        ++budgets;
        std::vector<DRW_Variant> invalid{{18,std::string("wrong")},{18,static_cast<std::int32_t>(7)},{18,static_cast<std::int64_t>(7)},{18,std::vector<std::uint8_t>{1}}};
        for (unsigned axis = 0u; axis != 3u; ++axis) for (const double value : {std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity()}) {
            DRW_Coord point(1,2,3); if (axis == 0u) point.x = value; else if (axis == 1u) point.y = value; else point.z = value;
            invalid.emplace_back(18,point);
        }
        for (const auto& value : invalid) {
            auto& values = compatibilityValues ? writer.value.m_values : writer.value.m_dataEntries; values[2] = value;
            const std::string sentinel = "POINT18_ATOMIC_DESTINATION";
            { std::ofstream prior(path,std::ios::binary); prior << sentinel; }
            const bool accepted = write(); std::ifstream prior(path,std::ios::binary);
            const std::string retained((std::istreambuf_iterator<char>(prior)),{}); prior.close();
            writer.value = baseline;
            t.expect(!accepted && retained == sentinel && write() && readback(path.string()),"point18 wrong-kind/nonfinite source refuses atomically and restored source retries");
            ++sourceRetries;
        }
    }
    const std::vector<std::vector<DRW_Variant>> malformed{
        {{18,1.0},{28,2.0},{1,std::string("interrupt")},{38,3.0}},
        {{18,1.0},{38,3.0},{28,2.0}},
        {{18,1.0},{28,2.0},{28,4.0},{38,3.0}},
        {{18,1.0},{28,2.0}}
    };
    for (const bool binary : {false,true}) for (const auto& fields : malformed) {
        FixtureInterface reader; dx_data data;
        const bool read = importTemporaryDxf("point18-inexact",xRecordCoordinateSource(fields,binary),reader,data);
        t.expect(read && reader.xrecords.size() == 1u && !reader.xrecords.front().hasExactDxfCoordinateTuples(),"interrupted/reordered/incomplete point18 remains explicitly inexact");
        if (!read || reader.xrecords.size() != 1u) continue;
        XRecordCoordinateWriter writer; dx_data storage; writer.value = reader.xrecords.front();
        const std::string sentinel = "POINT18_INEXACT_DESTINATION";
        { std::ofstream prior(path,std::ios::binary); prior << sentinel; }
        const bool accepted = writer.fileExport(path.string(),DRW::AC1032,binary,&storage,false);
        std::ifstream prior(path,std::ios::binary); const std::string retained((std::istreambuf_iterator<char>(prior)),{}); prior.close();
        writer.value.reset(); writer.value.handle = 0xA018u; writer.value.m_cloning = 2; writer.value.m_dataEntries = expected;
        FixtureInterface restored; dx_data actual;
        t.expect(!accepted && retained == sentinel && writer.fileExport(path.string(),DRW::AC1032,binary,&storage,false)
            && restored.fileImport(path.string(),&actual,false) && restored.xrecords.size() == 1u && check(restored.xrecords.front(),2),
            "inexact point18 refuses typed output and explicit reset reconstruction retries");
        ++inexactRetries;
    }
    t.expect(cells == 28u && reexports == 28u && sourceRetries == 52u && budgets == 4u && inexactRetries == 8u,"point18 matrix covers every planned cell");
    std::cout << "Point18 authored cells=" << cells << " actual-import reexports=" << reexports << " source retries=" << sourceRetries
        << " exact node boundaries=" << budgets << " inexact reconstruction retries=" << inexactRetries << '\n';
}

void testTableEntryDataStorageRefusal(TestContext& t) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-table-storage-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) break;
    }
    t.expect(!directory.empty(),"table-entry DataStorage controls own an exclusive scratch directory");
    if (directory.empty()) return;
    const auto path = directory / "target.dxf";
    struct Cleanup { std::filesystem::path path,directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path,error); std::filesystem::remove(directory,error);
    } } cleanup{path,directory};
    class Author final : public dx_iface {
    public:
        DRW_XRecord record; DRW_Dictionary dictionary; DRW_Layer layer; DRW_AppId app; DRW_Group group;
        unsigned kind{0u}; bool wrote{false};
        DRW_TableEntry& entry() {
            if (kind == 0u) return record;
            if (kind == 1u) return dictionary;
            if (kind == 2u) return layer;
            if (kind == 3u) return app;
            return group;
        }
        void writeHeader(DRW_Header& header) override { header.vars.clear(); }
        void writeEntities() override {}
        void writeObjects() override {
            if (kind == 0u) wrote = dxfW->writeXRecord(&record);
            if (kind == 1u) wrote = dxfW->writeDictionary(&dictionary);
            if (kind == 4u) wrote = true; // GROUP is emitted by the codec before this callback.
        }
        void writeLayers() override { if (kind == 2u) wrote = dxfW->writeLayer(&layer); }
        void writeAppId() override { if (kind == 3u) wrote = dxfW->writeAppId(&app); }
        bool finalizeDxfWrite() override { return wrote; }
    } author;
    dx_data storage; author.cData = &storage; author.currentBlock = storage.mBlock;
    author.record.handle = 0xA910u; author.record.m_dataEntries = {{1,std::string("storage-guard-payload")}};
    author.dictionary.handle = 0xA920u; author.dictionary.cloning = 2; author.dictionary.hardOwner = 1;
    author.layer.handle = 0xA930u; author.layer.name = "STORAGE_GUARD_LAYER";
    author.app.handle = 0xA940u; author.app.name = "STORAGE_GUARD_APP";
    author.group.handle = 0xA950u; author.group.name = "STORAGE_GUARD_GROUP"; author.group.m_description = "planned-storage-guard";
    unsigned refusals = 0u, retries = 0u;
    for (const auto version : {DRW::AC1014,DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032})
      for (const bool binary : {false,true}) for (unsigned kind = 0u; kind != 5u; ++kind) {
        author.kind = kind; auto& entry = author.entry(); entry.setDwgCommonObjectState(0,1,true);
        author.dictionary.cloning = version == DRW::AC1014 ? 0 : 2;
        dxfRW codec(path.string().c_str()); author.dxfW = &codec; author.wrote = false;
        if (kind == 4u) codec.setGroups({author.group});
        const std::string sentinel = "TABLE_ENTRY_STORAGE_ATOMIC_DESTINATION";
        { std::ofstream prior(path,std::ios::binary); prior << sentinel; }
        const bool accepted = codec.write(&author,version,binary);
        const auto diagnostic = codec.getLastDiagnostic();
        std::ifstream prior(path,std::ios::binary); const std::string retained((std::istreambuf_iterator<char>(prior)),{}); prior.close();
        const bool refused = !accepted && !author.wrote && retained == sentinel && entry.hasDataStorageBinaryData()
            && diagnostic.code == "table-entry-datastorage-unsupported";
        t.expect(refused,"typed table/object DataStorage presence cannot silently lose its unmodeled raw carrier");
        if (!refused) {
            std::cerr << "DataStorage refusal control kind=" << kind << " target=" << version << " binary=" << binary
                << " accepted=" << accepted << " recordWrote=" << author.wrote << " sentinel=" << (retained == sentinel)
                << " diagnostic=" << diagnostic.code << '\n';
            author.dxfW = nullptr; return;
        }
        ++refusals;
        entry.setDwgCommonObjectState(0,1,false); author.wrote = false;
        if (kind == 4u) codec.setGroups({author.group});
        const bool retried = codec.write(&author,version,binary) && author.wrote;
        FixtureInterface reader; dx_data actual;
        bool readback = retried && reader.fileImport(path.string(),&actual,false);
        if (kind == 0u) readback = readback && reader.xrecords.size() == 1u && !reader.xrecords.front().hasDataStorageBinaryData()
            && reader.xrecords.front().m_dataEntries.size() == 1u && reader.xrecords.front().m_dataEntries.front().c_str()
            && std::string(reader.xrecords.front().m_dataEntries.front().c_str()) == "storage-guard-payload";
        if (kind == 1u) readback = readback && std::any_of(reader.dictionaries.begin(),reader.dictionaries.end(),[&](const auto& value) {
            return value.handle == 0xA920u && !value.hasDataStorageBinaryData() && value.m_entries.empty()
                && value.cloning == author.dictionary.cloning && value.hardOwner == 1;
        });
        if (kind == 2u) readback = readback && std::any_of(actual.layers.begin(),actual.layers.end(),[](const auto& value) {
            return value.name == "STORAGE_GUARD_LAYER" && !value.hasDataStorageBinaryData();
        });
        if (kind == 3u) readback = readback && std::any_of(actual.appIds.begin(),actual.appIds.end(),[](const auto& value) {
            return value.name == "STORAGE_GUARD_APP" && !value.hasDataStorageBinaryData();
        });
        if (kind == 4u) readback = readback && reader.groups.size() == 1u && !reader.groups.front().hasDataStorageBinaryData()
            && reader.groups.front().m_description == "planned-storage-guard" && reader.groups.front().m_entityHandles.empty();
        t.expect(readback,"explicitly corrected carrier state retries with the same codec and actual typed readback");
        if (!readback) { author.dxfW = nullptr; return; }
        ++retries; author.dxfW = nullptr;
    }
    t.expect(refusals == 70u && retries == 70u,"table-entry DataStorage matrix covers both sections, encodings and every revision");
    std::cout << "Table-entry DataStorage atomic refusals=" << refusals << " same-codec corrected-state readbacks=" << retries << '\n';
}

DRW_XRecord xRecordXdataControl() {
    DRW_XRecord record;
    record.handle = 0xA753u;
    record.m_cloning = 2;
    record.m_dataEntries = {{102, std::string("BODY_CONTROL")},
        {1, std::string("caf\xC3\xA9 payload")}, {280, 7},
        {330, std::uint64_t(record.handle)},
        {310, std::vector<std::uint8_t>{0x13u, 0xA5u}},
        {10, DRW_Coord(1.25, 2.5, 3.75)}};
    const std::vector<DRW_Variant> xdata{
        {1001, std::string("XRECORD_APP_A")}, {1000, std::string("caf\xC3\xA9 trailing")},
        {1002, std::string("{")}, {1070, -7}, {1002, std::string("}")},
        {1005, std::string("A753")}, {1004, std::vector<std::uint8_t>{0x13u, 0xA5u}},
        {1011, DRW_Coord(7.0, 8.0, 9.0)},
        {1001, std::string("XRECORD_APP_B")}, {1040, 1.25}, {1071, 1234567}};
    for (const auto& value : xdata)
        (void)record.addExtData(std::make_unique<DRW_Variant>(value));
    return record;
}

bool writeXRecordXdataControl(const std::filesystem::path& path,
                             DRW::Version version, bool binary,
                             XRecordCoordinateWriter& writer) {
    dx_data data;
    for (const char* name : {"XRECORD_APP_A", "XRECORD_APP_B"}) {
        DRW_AppId app;
        app.name = name;
        data.appIds.push_back(app);
    }
    writer.wrote = false;
    return writer.fileExport(path.string(), version, binary, &data, false);
}

bool hasXRecordXdataControl(const DRW_XRecord& record, int cloning = 2) {
    const auto& body = record.m_dataEntries;
    const auto& xdata = record.extData;
    return record.m_cloning == cloning && body.size() == 6u && record.m_values.size() == 5u
        && record.m_handleValues.size() == 1u
        && body[0].code() == 102 && body[0].content.s && *body[0].content.s == "BODY_CONTROL"
        && body[1].code() == 1 && body[1].content.s && *body[1].content.s == "caf\xC3\xA9 payload"
        && body[2].code() == 280 && body[2].i_val() == 7
        && body[3].code() == 330 && body[3].i64_val() == record.handle
        && body[4].binary() && *body[4].binary() == std::vector<std::uint8_t>({0x13u, 0xA5u})
        && body[5].coord() && body[5].coord()->x == 1.25 && body[5].coord()->y == 2.5 && body[5].coord()->z == 3.75
        && xdata.size() == 11u
        && xdata[0]->code() == 1001 && *xdata[0]->content.s == "XRECORD_APP_A"
        && xdata[1]->code() == 1000 && *xdata[1]->content.s == "caf\xC3\xA9 trailing"
        && xdata[2]->code() == 1002 && *xdata[2]->content.s == "{"
        && xdata[3]->code() == 1070 && xdata[3]->i_val() == -7
        && xdata[4]->code() == 1002 && *xdata[4]->content.s == "}"
        && xdata[5]->code() == 1005 && xdata[5]->content.s
        && std::stoul(*xdata[5]->content.s, nullptr, 16) == record.handle
        && xdata[6]->code() == 1004 && xdata[6]->content.s && *xdata[6]->content.s == "13A5"
        && xdata[7]->code() == 1011 && xdata[7]->coord()
        && xdata[7]->coord()->x == 7.0 && xdata[7]->coord()->y == 8.0 && xdata[7]->coord()->z == 9.0
        && xdata[8]->code() == 1001 && *xdata[8]->content.s == "XRECORD_APP_B"
        && xdata[9]->code() == 1040 && xdata[9]->d_val() == 1.25
        && xdata[10]->code() == 1071 && xdata[10]->i_val() == 1234567;
}

void testXRecordNormalStringCodes(TestContext& t) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-xrecord-strings-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) break;
    }
    t.expect(!directory.empty(), "XRECORD string controls own an exclusive scratch directory");
    if (directory.empty()) return;
    const auto path = directory / "strings.dxf";
    struct Cleanup { std::filesystem::path path, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path,error); std::filesystem::remove(directory,error);
    } } cleanup{path,directory};
    const std::array<int,6> codes{{103,104,106,107,108,109}};
    const std::array<std::string,3> forms{{"","literal {string}","caf\xC3\xA9 string"}};
    const auto source = [&]() {
        auto value = xRecordXdataControl();
        for (const auto code : codes) for (const auto& text : forms) value.m_dataEntries.emplace_back(code,text);
        value.m_dataEntries.emplace_back(1,std::string("after-normal-strings"));
        return value;
    };
    const auto check = [&](const DRW_XRecord& record, int cloning) {
        if (record.m_dataEntries.size() != 25u || record.m_values.size() != 24u || record.m_handleValues.size() != 1u) return false;
        DRW_XRecord prefix(record);
        prefix.m_dataEntries.resize(6u); prefix.m_values.resize(5u);
        if (!hasXRecordXdataControl(prefix,cloning)) return false;
        std::size_t next = 6u;
        for (const auto code : codes) for (const auto& text : forms) {
            const auto& value = record.m_dataEntries[next++];
            if (value.code() != code || value.type() != DRW_Variant::STRING || !value.content.s || *value.content.s != text) return false;
        }
        const auto& last = record.m_dataEntries.back();
        return last.code() == 1 && last.content.s && *last.content.s == "after-normal-strings";
    };
    unsigned cells = 0u, reexports = 0u;
    for (const auto version : {DRW::AC1014,DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032})
      for (const bool binary : {false,true}) for (const bool compatibilityValues : {false,true}) {
        XRecordCoordinateWriter writer;
        writer.value = source();
        const int cloning = version == DRW::AC1014 ? 0 : 2;
        writer.value.m_cloning = cloning;
        if (compatibilityValues) { writer.value.m_values = writer.value.m_dataEntries; writer.value.m_dataEntries.clear(); }
        const bool wrote = writeXRecordXdataControl(path,version,binary,writer);
        FixtureInterface reader; dx_data data;
        const bool read = wrote && reader.fileImport(path.string(),&data,false);
        const bool valid = wrote && writer.wrote && read && reader.xrecords.size() == 1u && check(reader.xrecords.front(),cloning);
        t.expect(valid, "public XRECORD writer/readback preserves every normal string code in ordered and compatibility payloads");
        if (!valid) {
            std::cerr << "XRECORD strings version=" << static_cast<int>(version) << " binary=" << binary << " compatibilityValues=" << compatibilityValues
                << " wrote=" << wrote << " callbackWrote=" << writer.wrote << " read=" << read << " records=" << reader.xrecords.size() << '\n';
            return;
        }
        ++cells;
        const auto parsed = reader.xrecords.front();
        DRW_XRecord copied(parsed), assigned; assigned = parsed;
        t.expect(check(copied,cloning) && check(assigned,cloning), "normal XRECORD string copies retain both exact owned payload views");
        writer.value = assigned;
        FixtureInterface second; dx_data secondData;
        t.expect(writeXRecordXdataControl(path,version,!binary,writer) && writer.wrote
            && second.fileImport(path.string(),&secondData,false) && second.xrecords.size() == 1u && check(second.xrecords.front(),cloning),
            "actual parsed XRECORD strings and common XDATA reexport across encodings without merging channels");
        ++reexports;
    }
    unsigned refusals = 0u, commonRefusals = 0u, legacyCells = 0u, legacyReexports = 0u, profileRetries = 0u;
    for (const bool binary : {false,true}) for (const bool compatibilityValues : {false,true}) {
        XRecordCoordinateWriter writer;
        const auto restore = [&]() {
            writer.value = source();
            if (compatibilityValues) { writer.value.m_values = writer.value.m_dataEntries; writer.value.m_dataEntries.clear(); }
        };
        const auto retry = [&]() {
            restore(); FixtureInterface reader; dx_data data;
            return writeXRecordXdataControl(path,DRW::AC1032,binary,writer) && writer.wrote
                && reader.fileImport(path.string(),&data,false) && reader.xrecords.size() == 1u && check(reader.xrecords.front(),2);
        };
        const auto atomicRefusal = [&]() {
            const std::string sentinel = "XRECORD_STRING_DOMAIN_DESTINATION_UNCHANGED";
            { std::ofstream prior(path,std::ios::binary); prior << sentinel; }
            const bool wrote = writeXRecordXdataControl(path,DRW::AC1032,binary,writer);
            std::ifstream prior(path,std::ios::binary);
            const std::string retained((std::istreambuf_iterator<char>(prior)),std::istreambuf_iterator<char>());
            prior.close();
            return !wrote && !writer.wrote && retained == sentinel;
        };
        for (const auto code : codes) for (unsigned type = 0u; type < 3u; ++type) {
            restore();
            auto& values = compatibilityValues ? writer.value.m_values : writer.value.m_dataEntries;
            if (type == 0u) values[6].addInt(code,17);
            if (type == 1u) values[6].addInt64(code,17);
            if (type == 2u) values[6].addDouble(code,17.0);
            t.expect(atomicRefusal() && retry(), "normal string codes reject nonstring variants atomically and permit restored-source retry");
            ++refusals;
        }
        for (const auto code : {5,105}) {
            restore();
            auto& values = compatibilityValues ? writer.value.m_values : writer.value.m_dataEntries;
            values[6].addString(code,"ABCD");
            t.expect(atomicRefusal() && retry(), "expanded XRECORD strings do not admit self handles as application strings");
            ++refusals;
        }
    }
    for (const bool binary : {false,true}) {
        const std::vector<DRW_Variant> common{{1,std::string("body")},{1001,std::string("APP")},{1000,std::string("common")}};
        FixtureInterface control; dx_data controlData;
        t.expect(importTemporaryDxf("xrecord-string-common-control",xRecordCoordinateSource(common,binary),control,controlData)
            && control.xrecords.size() == 1u, "ordinary XRECORD common-XDATA control is valid before adding a late application field");
        for (const auto code : codes) {
            auto malformed = common; malformed.emplace_back(code,std::string("late-application-string"));
            FixtureInterface reader; dx_data data;
            const bool refused = !importTemporaryDxf("xrecord-string-late-common",xRecordCoordinateSource(malformed,binary),reader,data) && reader.xrecords.empty();
            XRecordCoordinateWriter writer; writer.value = source();
            t.expect(refused && writeXRecordXdataControl(path,DRW::AC1032,binary,writer) && writer.wrote
                && reader.fileImport(path.string(),&data,false) && reader.xrecords.size() == 1u && check(reader.xrecords.front(),2),
                "normal strings cannot reopen application payload after common XDATA; corrected same-reader import recovers");
            ++commonRefusals;
        }
    }
    for (const bool binary : {false,true}) {
        XRecordCoordinateWriter writer; dx_data seed;
        writer.cData = &seed; writer.currentBlock = seed.mBlock;
        writer.value.handle = 0xA753u; writer.value.parentHandle = 0xCu;
        for (const auto range : {std::make_pair(80,89),std::make_pair(150,159),std::make_pair(180,209)})
            for (int code = range.first; code <= range.second; ++code) writer.value.m_dataEntries.emplace_back(code,"legacy-string-" + std::to_string(code));
        const auto expected = writer.value.m_dataEntries;
        const auto legacyCheck = [&](const DRW_XRecord& value) {
            if (value.m_dataEntries.size() != 50u || value.m_values.size() != 50u || !value.m_handleValues.empty() || !value.extData.empty()) return false;
            for (std::size_t n = 0u; n < expected.size(); ++n) if (value.m_dataEntries[n].code() != expected[n].code()
                || value.m_dataEntries[n].type() != DRW_Variant::STRING || !value.m_dataEntries[n].content.s
                || *value.m_dataEntries[n].content.s != *expected[n].content.s) return false;
            return true;
        };
        dxfRW output(path.string().c_str()); writer.dxfW = &output;
        output.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        writer.wrote = false;
        const bool wrote = output.write(&writer,DRW::AC1032,binary) && writer.wrote;
        t.expect(wrote, "explicit legacy public writer emits its50 allowed normal application string codes");
        if (!wrote) return;
        FixtureInterface reader; dx_data data;
        reader.cData = &data; reader.currentBlock = data.mBlock;
        dxfRW input(path.string().c_str());
        const bool refused = !input.read(&reader,false) && reader.xrecords.empty();
        input.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        const bool read = input.read(&reader,false) && reader.xrecords.size() == 1u && legacyCheck(reader.xrecords.front());
        t.expect(refused && read, "standalone profile stays closed while corrected explicit legacy profile permits same-codec read retry");
        if (!read) return;
        ++profileRetries; ++legacyCells;
        writer.value = reader.xrecords.front(); writer.wrote = false;
        FixtureInterface second; dx_data secondData; second.cData = &secondData; second.currentBlock = secondData.mBlock;
        dxfRW secondInput(path.string().c_str()); secondInput.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        t.expect(output.write(&writer,DRW::AC1032,!binary) && writer.wrote && secondInput.read(&second,false)
            && second.xrecords.size() == 1u && legacyCheck(second.xrecords.front()), "explicit legacy string carriers reexport across encodings through public codecs");
        ++legacyReexports;
    }
    t.expect(cells == 28u && reexports == 28u && refusals == 80u && commonRefusals == 12u
        && legacyCells == 2u && legacyReexports == 2u && profileRetries == 2u, "normal XRECORD string matrix exercises every revision/encoding/payload carrier and guard");
    std::cout << "XRECORD normal string authored cells=" << cells << " actual-import cross-encoding reexports=" << reexports
        << " atomic source-domain retries=" << refusals << " common-boundary read retries=" << commonRefusals
        << " legacy authored/reexport cells=" << legacyCells << '/' << legacyReexports << " profile retries=" << profileRetries << '\n';
}

void testXRecordLegacyScalarKinds(TestContext& t, bool booleans) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path directory;
    for (unsigned n = 0u; n != 64u; ++n) {
        const auto candidate = std::filesystem::temp_directory_path() / ("libdxfrw-xrecord-scalars-" + std::to_string(stamp) + "-" + std::to_string(n));
        std::error_code error;
        if (std::filesystem::create_directory(candidate,error)) { directory = candidate; break; }
        if (error && error != std::errc::file_exists) break;
    }
    t.expect(!directory.empty(), "legacy XRECORD scalar controls own an exclusive scratch directory");
    if (directory.empty()) return;
    const auto path = directory / "scalar.dxf";
    struct Cleanup { std::filesystem::path path, directory; ~Cleanup() {
        std::error_code error; std::filesystem::remove(path,error); std::filesystem::remove(directory,error);
    } } cleanup{path,directory};
    const auto source = [&]() {
        DRW_XRecord record; record.handle = 0xA763u; record.parentHandle = 0xCu;
        record.m_dataEntries.emplace_back(1,std::string("before-scalars"));
        if (booleans) {
            for (int code = 260; code <= 269; ++code) for (const int value : {0,1}) record.m_dataEntries.emplace_back(code,value);
        } else {
            const std::array<double,7> values{{0.0,-0.0,1.25,-2.5,(std::numeric_limits<double>::min)(),
                (std::numeric_limits<double>::max)(),std::numeric_limits<double>::denorm_min()}};
            for (int code = 240; code <= 259; ++code) for (const auto value : values) record.m_dataEntries.emplace_back(code,value);
        }
        record.m_dataEntries.emplace_back(1,std::string("after-scalars"));
        record.extData.push_back(new DRW_Variant(1001,std::string("LEGACY_SCALAR_APP")));
        record.extData.push_back(new DRW_Variant(1000,std::string("common-after-scalars")));
        record.extData.push_back(new DRW_Variant(1071,-1234567));
        return record;
    };
    const auto expected = source();
    const auto check = [&](const DRW_XRecord& value) {
        if (value.m_dataEntries.size() != expected.m_dataEntries.size() || value.m_values.size() != expected.m_dataEntries.size()
            || !value.m_handleValues.empty() || value.extData.size() != 3u) return false;
        for (std::size_t n = 0u; n < expected.m_dataEntries.size(); ++n) {
            const auto& a = expected.m_dataEntries[n];
            for (const auto* actual : {&value.m_dataEntries[n],&value.m_values[n]}) {
                if (actual->code() != a.code() || actual->type() != a.type()) return false;
                if (a.type() == DRW_Variant::STRING && (!actual->content.s || *actual->content.s != *a.content.s)) return false;
                if (a.type() == DRW_Variant::INTEGER && actual->i_val() != a.i_val()) return false;
                if (a.type() == DRW_Variant::DOUBLE) { const double x = actual->d_val(), y = a.d_val(); if (std::memcmp(&x,&y,sizeof(x))) return false; }
            }
        }
        return value.extData[0] && value.extData[0]->code() == 1001 && value.extData[0]->content.s
            && *value.extData[0]->content.s == "LEGACY_SCALAR_APP" && value.extData[1] && value.extData[1]->code() == 1000
            && value.extData[1]->content.s && *value.extData[1]->content.s == "common-after-scalars"
            && value.extData[2] && value.extData[2]->code() == 1071 && value.extData[2]->i_val() == -1234567;
    };
    unsigned cells = 0u, reexports = 0u, profileRetries = 0u, budgets = 0u;
    for (const auto version : {DRW::AC1014,DRW::AC1015,DRW::AC1018,DRW::AC1021,DRW::AC1024,DRW::AC1027,DRW::AC1032})
      for (const bool binary : {false,true}) for (const bool compatibilityValues : {false,true}) {
        XRecordCoordinateWriter writer; dx_data seed;
        DRW_AppId app; app.name = "LEGACY_SCALAR_APP"; seed.appIds.push_back(app);
        writer.cData = &seed; writer.currentBlock = seed.mBlock; writer.value = expected;
        if (compatibilityValues) { writer.value.m_values = writer.value.m_dataEntries; writer.value.m_dataEntries.clear(); }
        dxfRW output(path.string().c_str()); writer.dxfW = &output;
        output.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        const bool wrote = output.write(&writer,version,binary) && writer.wrote;
        FixtureInterface reader; dx_data data; reader.cData = &data; reader.currentBlock = data.mBlock;
        dxfRW input(path.string().c_str());
        const bool refused = wrote && !input.read(&reader,false) && reader.xrecords.empty();
        input.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        const bool read = wrote && input.read(&reader,false) && reader.xrecords.size() == 1u && check(reader.xrecords.front());
        t.expect(wrote && refused && read, "explicit legacy scalar writer/readback is exact while standalone stays closed and permits corrected profile retry");
        if (!wrote || !refused || !read) {
            std::cerr << "Legacy XRECORD kind=" << (booleans ? "Boolean" : "double") << " version=" << static_cast<int>(version)
                << " binary=" << binary << " compatibilityValues=" << compatibilityValues << " wrote=" << wrote << " callbackWrote=" << writer.wrote
                << " standaloneRefused=" << refused << " legacyRead=" << read << " records=" << reader.xrecords.size() << '\n';
            return;
        }
        ++cells; ++profileRetries;
        if (version == DRW::AC1032 && !compatibilityValues) {
            const auto admitted = [&](std::size_t cap) {
                input.setDxfReadTypedVariantNodeBudget(cap);
                FixtureInterface capture; dx_data captured; capture.cData = &captured; capture.currentBlock = captured.mBlock;
                const bool success = input.read(&capture,false);
                t.expect(success || capture.xrecords.empty(), "scalar node-budget refusal publishes no partial XRECORD callback");
                return success && capture.xrecords.size() == 1u && check(capture.xrecords.front());
            };
            std::size_t low = 0u, high = 65536u;
            t.expect(admitted(high), "legacy scalar public-node budget search has an admitted upper control");
            while (low < high) { const auto middle = low + (high - low) / 2u; if (admitted(middle)) high = middle; else low = middle + 1u; }
            t.expect(low != 0u && !admitted(low - 1u) && admitted(low), "computed exact public scalar-node allowance admits and one-node-under retries cleanly");
            ++budgets;
        }
        const auto parsed = reader.xrecords.front(); DRW_XRecord copied(parsed), assigned; assigned = parsed;
        t.expect(check(copied) && check(assigned), "legacy scalar copies preserve both exact typed payload views and common XDATA");
        writer.value = assigned; writer.wrote = false;
        FixtureInterface second; dx_data secondData; second.cData = &secondData; second.currentBlock = secondData.mBlock;
        dxfRW secondInput(path.string().c_str()); secondInput.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        t.expect(output.write(&writer,version,!binary) && writer.wrote && secondInput.read(&second,false) && second.xrecords.size() == 1u
            && check(second.xrecords.front()), "actual parsed legacy scalars cross-encode exactly without losing signed zero or common XDATA");
        ++reexports;
    }
    unsigned sourceRetries = 0u, rawRetries = 0u;
    for (const bool binary : {false,true}) for (const bool compatibilityValues : {false,true}) {
        XRecordCoordinateWriter writer; dx_data seed;
        DRW_AppId app; app.name = "LEGACY_SCALAR_APP"; seed.appIds.push_back(app);
        writer.cData = &seed; writer.currentBlock = seed.mBlock;
        dxfRW output(path.string().c_str()); writer.dxfW = &output;
        output.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        const auto restore = [&]() {
            writer.value = expected;
            if (compatibilityValues) { writer.value.m_values = writer.value.m_dataEntries; writer.value.m_dataEntries.clear(); }
        };
        const auto readback = [&]() {
            FixtureInterface capture; dx_data captured; capture.cData = &captured; capture.currentBlock = captured.mBlock;
            dxfRW input(path.string().c_str()); input.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
            return input.read(&capture,false) && capture.xrecords.size() == 1u && check(capture.xrecords.front());
        };
        const auto retry = [&]() { restore(); writer.wrote = false; return output.write(&writer,DRW::AC1032,binary) && writer.wrote && readback(); };
        const auto atomic = [&]() {
            const std::string sentinel = "LEGACY_SCALAR_SOURCE_DESTINATION_UNCHANGED";
            { std::ofstream prior(path,std::ios::binary); prior << sentinel; }
            writer.wrote = false; const bool wrote = output.write(&writer,DRW::AC1032,binary);
            std::ifstream prior(path,std::ios::binary); const std::string retained((std::istreambuf_iterator<char>(prior)),std::istreambuf_iterator<char>());
            return !wrote && !writer.wrote && retained == sentinel;
        };
        for (const int code : {booleans ? 260 : 240, booleans ? 269 : 259}) {
            for (unsigned fault = 0u; fault < 4u; ++fault) {
                restore(); auto& values = compatibilityValues ? writer.value.m_values : writer.value.m_dataEntries;
                if (fault == 0u) values[1].addString(code,"wrong-type");
                if (fault == 1u) values[1].addInt64(code,17);
                if (fault == 2u) { if (booleans) values[1].addDouble(code,1.0); else values[1].addInt(code,17); }
                if (fault == 3u) values[1] = DRW_Variant(code,DRW_Coord(1,2,3));
                t.expect(atomic() && retry(), "legacy scalar wrong types refuse atomically and corrected source retries on same output codec");
                ++sourceRetries;
            }
            if (!booleans) for (const auto value : {std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity()}) {
                restore(); auto& values = compatibilityValues ? writer.value.m_values : writer.value.m_dataEntries; values[1].addDouble(code,value);
                t.expect(atomic() && retry(), "legacy scalar nonfinite source refuses atomic publication and permits restored-value retry");
                ++sourceRetries;
            }
        }
        restore(); output.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::StandaloneSafe);
        const bool refused = atomic(); output.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        t.expect(refused && retry(), "standalone scalar output cannot guess legacy widths and corrected profile retries on same codec");
        ++sourceRetries;
        if (compatibilityValues) continue;
        std::ifstream published(path,std::ios::binary); const std::string original((std::istreambuf_iterator<char>(published)),std::istreambuf_iterator<char>()); published.close();
        const std::size_t prefix = binary ? 22u : 0u;
        std::istringstream bytes(original.substr(prefix),std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> raw = binary ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&bytes)) : std::unique_ptr<dxfReader>(new dxfReaderAscii(&bytes));
        raw->setVersion("AC1032",true); raw->setClassifierProfile(DxfClassifierProfile::LibreCadMasterLegacy); raw->setIgnoreComments(false);
        struct Span { int code; std::size_t begin, end; };
        std::vector<Span> fields; std::size_t recordEnd = 0u; bool selected = false;
        while (bytes.good()) {
            const auto position = bytes.tellg(); if (position < 0) break;
            const auto begin = prefix + static_cast<std::size_t>(position); int code = 0;
            if (!raw->readRec(&code)) break;
            if (code == 0) {
                if (selected) { recordEnd = begin; break; }
                selected = raw->getStringView() == "XRECORD";
            }
            if (selected && (code == (booleans ? 260 : 240) || code == (booleans ? 269 : 259))
                && std::none_of(fields.begin(),fields.end(),[&](const auto& value) { return value.code == code; }))
                fields.push_back({code,begin,prefix + static_cast<std::size_t>(bytes.tellg())});
        }
        t.expect(fields.size() == 2u && recordEnd > fields.back().end, "raw scalar fault controls locate both boundary fields in actual public output");
        if (fields.size() != 2u || recordEnd <= fields.back().end) return;
        dxfRW input(path.string().c_str()); input.setDxfCompatibilityProfile(dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy);
        const auto rawRead = [&](const std::string& sourceBytes, bool expectSuccess) {
            { std::ofstream file(path,std::ios::binary); file.write(sourceBytes.data(),static_cast<std::streamsize>(sourceBytes.size())); if (!file.good()) return false; }
            FixtureInterface capture; dx_data captured; capture.cData = &captured; capture.currentBlock = captured.mBlock;
            const bool read = input.read(&capture,false);
            return expectSuccess ? read && capture.xrecords.size() == 1u && check(capture.xrecords.front()) : !read && capture.xrecords.empty();
        };
        for (const auto& field : fields) {
            const unsigned malformedValues = booleans ? (binary ? 2u : 3u) : 3u;
            for (unsigned value = 0u; value < malformedValues; ++value) {
                std::string changed = original;
                if (binary) {
                    if (booleans) changed[field.begin + 2u] = static_cast<char>(value == 0u ? 2u : 255u);
                    else {
                        const double invalid = value == 0u ? std::numeric_limits<double>::quiet_NaN()
                            : value == 1u ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
                        std::uint64_t bits = 0u; std::memcpy(&bits,&invalid,sizeof(bits));
                        for (unsigned n = 0u; n < 8u; ++n) changed[field.begin + 2u + n] = static_cast<char>((bits >> (8u * n)) & 255u);
                    }
                } else {
                    const auto start = changed.find('\n',field.begin) + 1u;
                    changed.replace(start,changed.find('\n',start) - start,booleans
                        ? value == 0u ? "2" : value == 1u ? "255" : "-1"
                        : value == 0u ? "nan" : value == 1u ? "inf" : "-inf");
                }
                t.expect(rawRead(changed,false) && rawRead(original,true), "malformed legacy scalar wire publishes no partial callback and corrected bytes retry on same input codec");
                ++rawRetries;
            }
            std::string reordered = original;
            const auto tag = reordered.substr(field.begin,field.end - field.begin);
            reordered.erase(field.begin,field.end - field.begin); reordered.insert(recordEnd - (field.end - field.begin),tag);
            t.expect(rawRead(reordered,false) && rawRead(original,true), "legacy scalar cannot reopen application payload after common XDATA and corrected bytes retry");
            ++rawRetries;
        }
    }
    t.expect(cells == 28u && reexports == 28u && profileRetries == 28u && budgets == 2u
        && sourceRetries == (booleans ? 36u : 60u) && rawRetries == (booleans ? 14u : 16u), "legacy scalar matrix exercises every revision/encoding/carrier/profile and fault control");
    std::cout << "Legacy XRECORD " << (booleans ? "Boolean" : "double") << " authored=" << cells << " reexports=" << reexports
        << " standalone/profile retries=" << profileRetries << " node-budget boundaries=" << budgets << " atomic source retries=" << sourceRetries
        << " malformed-wire/common-boundary retries=" << rawRetries << '\n';
}

void testXRecordXdataChannels(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-xrecord-xdata-channels-" + std::to_string(nonce) + ".dxf");
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); } } cleanup{path};
    unsigned cells = 0u, refusals = 0u;
    for (const auto version : {DRW::AC1014, DRW::AC1015, DRW::AC1018, DRW::AC1021,
            DRW::AC1024, DRW::AC1027, DRW::AC1032}) for (const bool binary : {false, true}) {
        XRecordCoordinateWriter writer;
        writer.value = xRecordXdataControl();
        const int cloning = version == DRW::AC1014 ? 0 : 2;
        writer.value.m_cloning = cloning; // R14 has no cloning header.
        const bool written = writeXRecordXdataControl(path, version, binary, writer);
        FixtureInterface reader;
        dx_data data;
        const bool read = written && reader.fileImport(path.string(), &data, false);
        t.expect(read && writer.wrote && reader.xrecords.size() == 1u
                     && hasXRecordXdataControl(reader.xrecords.front(), cloning),
                 "public XRECORD keeps ordered payload separate from complete common XDATA across target profiles");
        if (reader.xrecords.size() == 1u) {
            const auto& value = reader.xrecords.front();
            DRW_XRecord copy(value), assigned;
            assigned = value;
            t.expect(hasXRecordXdataControl(copy, cloning) && hasXRecordXdataControl(assigned, cloning),
                     "XRECORD copy/assignment preserves both owned channels without parser-state leakage");
            writer.value = copy;
            FixtureInterface retryReader;
            dx_data retryData;
            t.expect(writeXRecordXdataControl(path, version, binary, writer) && writer.wrote
                         && retryReader.fileImport(path.string(), &retryData, false)
                         && retryReader.xrecords.size() == 1u && hasXRecordXdataControl(retryReader.xrecords.front(), cloning),
                     "parsed XRECORD re-emits common XDATA exactly once rather than folding it into the payload");
        }
        ++cells;
    }
    for (const bool binary : {false, true}) {
        const std::vector<DRW_Variant> malformed{
            {1, std::string("body")}, {1001, std::string("APP")},
            {1000, std::string("common")}, {1, std::string("late-body")}};
        FixtureInterface reader;
        dx_data data;
        t.expect(!importTemporaryDxf(binary ? "xrecord-after-xdata-binary" : "xrecord-after-xdata-ascii",
                     xRecordCoordinateSource(malformed, binary), reader, data)
                     && reader.xrecords.empty(),
                 "an ordinary payload group cannot reopen XRECORD application data after trailing XDATA");
    }
    for (const bool binary : {false, true}) for (const int cloning : {1, 2, 5}) {
        const std::string sentinel = "PRESERVE_NONREPRESENTABLE_R14_CLONING";
        { std::ofstream previous(path, std::ios::binary); previous << sentinel; }
        XRecordCoordinateWriter writer;
        writer.value = xRecordXdataControl();
        writer.value.m_cloning = cloning;
        const bool written = writeXRecordXdataControl(path, DRW::AC1014, binary, writer);
        std::ifstream previous(path, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(previous)), std::istreambuf_iterator<char>());
        previous.close();
        t.expect(!written && !writer.wrote && retained == sentinel,
                 "R14 cannot silently discard a nonzero XRECORD cloning policy");
        writer.value.m_cloning = 0;
        t.expect(writeXRecordXdataControl(path, DRW::AC1014, binary, writer) && writer.wrote,
                 "representable R14 cloning correction permits same-adapter retry");
    }
    for (const bool binary : {false, true}) for (const int code : {5, 105, 370, 390, 480, 999, 1000, 1001, 1010, 1071}) {
      for (unsigned carrier = 0u; carrier < 3u; ++carrier) {
        const std::string sentinel = "UNCHANGED_XRECORD_XDATA_DESTINATION";
        { std::ofstream previous(path, std::ios::binary); previous << sentinel; }
        XRecordCoordinateWriter writer;
        writer.value.handle = 0xA753u;
        if (carrier == 0u) writer.value.m_values.emplace_back(code, std::string("application"));
        else if (carrier == 1u) writer.value.m_dataEntries.emplace_back(code, std::string("application"));
        else writer.value.m_handleValues.emplace_back(code, 0xA753u);
        const bool wrote = writeXRecordXdataControl(path, DRW::AC1032, binary, writer);
        std::ifstream previous(path, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(previous)), std::istreambuf_iterator<char>());
        previous.close();
        t.expect(!wrote && !writer.wrote && retained == sentinel,
                 "out-of-schema XRECORD application/self/XDATA groups refuse atomic publication in every payload carrier");
        writer.value = xRecordXdataControl();
        t.expect(writeXRecordXdataControl(path, DRW::AC1032, binary, writer) && writer.wrote,
                 "corrected XRECORD application/XDATA channels permit same-adapter retry");
        ++refusals;
      }
    }
    std::cout << "XRECORD payload/common-XDATA profile cells=" << cells << " refusal/retry cells=" << refusals << '\n';
}

void testXRecordVersionedHeaderAndPayload(TestContext& t) {
    const std::array<std::pair<DRW::Version, const char*>, 4> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1021, "AC1021"}, {DRW::AC1032, "AC1032"}}};
    for (const auto& version : versions) {
        const bool hasCloningHeader = version.first >= DRW::AC1015;
        const std::string contents =
            std::string("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n")
            + version.second + "\n0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
            + "0\nXRECORD\n5\n210\n330\n200\n100\nAcDbXrecord\n"
            + (hasCloningHeader ? "280\n0\n" : "")
            + "280\n7\n1\nfirst\n280\n9\n330\n101\n1\nlast\n"
            + "0\nENDSEC\n0\nEOF\n";
        FixtureInterface capture;
        dx_data imported;
        t.expect(importTemporaryDxf("xrecord-header-payload", contents,
                                    capture, imported),
                 "versioned XRECORD header/payload fixture imports");
        if (capture.xrecords.size() != 1u) {
            t.expect(false, "versioned XRECORD reaches its typed callback");
            continue;
        }
        const DRW_XRecord& record = capture.xrecords.front();
        const auto hasExpectedPayload = [](const DRW_XRecord& value) {
            return value.m_cloning == 0 && value.m_values.size() == 4u
                && value.m_handleValues.size() == 1u
                && value.m_dataEntries.size() == 5u
                && value.m_dataEntries[0].code() == 280
                && value.m_dataEntries[0].i_val() == 7
                && value.m_dataEntries[1].code() == 1
                && std::string(value.m_dataEntries[1].c_str()) == "first"
                && value.m_dataEntries[2].code() == 280
                && value.m_dataEntries[2].i_val() == 9
                && value.m_dataEntries[3].code() == 330
                && value.m_dataEntries[4].code() == 1
                && std::string(value.m_dataEntries[4].c_str()) == "last";
        };
        t.expect(hasExpectedPayload(record),
                 "XRECORD keeps application 280 fields and ordered compatibility views");

        dx_data source;
        DRW_LType lineType;
        lineType.handle = 0x101u;
        lineType.name = "ByLayer";
        lineType.xDictHandle = 0x200u;
        source.lineTypes.push_back(lineType);
        DRW_Dictionary dictionary;
        dictionary.handle = 0x200u;
        dictionary.parentHandle = lineType.handle;
        dictionary.m_entries.push_back({"LOCAL_XRECORD", 0x210u});
        source.dictionaries.push_back(dictionary);
        source.xRecords.push_back(record);
        for (const bool binary : {false, true}) {
            const auto output = std::filesystem::temp_directory_path()
                / (std::string("libdxfrw-xrecord-versioned-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            std::error_code error;
            std::filesystem::remove(output, error);
            dx_iface exporter;
            const bool written = exporter.fileExport(
                output.string(), version.first, binary, &source, false);
            t.expect(written, "versioned XRECORD payload exports");
            if (written) {
                FixtureInterface reread;
                dx_data roundTrip;
                t.expect(reread.fileImport(output.string(), &roundTrip, false)
                             && reread.xrecords.size() == 1u
                             && hasExpectedPayload(reread.xrecords.front()),
                         "ASCII/binary XRECORD readback retains header and application order");
                if (!binary) {
                    const auto groups = groupsOfRecord(output, "XRECORD");
                    const auto marker = std::find(
                        groups.begin(), groups.end(),
                        std::make_pair(100, std::string("AcDbXrecord")));
                    const std::vector<std::pair<int, std::string>> expected =
                        hasCloningHeader
                            ? std::vector<std::pair<int, std::string>>{
                                  {280, "0"}, {280, "7"}, {1, "first"},
                                  {280, "9"}, {330, "15"}, {1, "last"}}
                            : std::vector<std::pair<int, std::string>>{
                                  {280, "7"}, {1, "first"}, {280, "9"},
                                  {330, "15"}, {1, "last"}};
                    t.expect(marker != groups.end()
                                 && std::vector<std::pair<int, std::string>>(
                                        marker + 1, groups.end()) == expected,
                             "literal XRECORD wire tags distinguish explicit zero header from payload");
                }
            }
            std::filesystem::remove(output, error);
        }
    }

    const std::string prefix =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
        "0\nSECTION\n2\nOBJECTS\n0\nXRECORD\n5\n210\n330\n200\n"
        "100\nAcDbXrecord\n";
    const std::string suffix = "0\nENDSEC\n0\nEOF\n";
    FixtureInterface malformed;
    dx_data malformedData;
    t.expect(!importTemporaryDxf("xrecord-invalid-cloning",
                                 prefix + "280\n6\n" + suffix,
                                 malformed, malformedData)
                 && malformed.xrecords.empty(),
             "invalid XRECORD cloning header is rejected before publication");
    FixtureInterface omitted;
    dx_data omittedData;
    t.expect(importTemporaryDxf("xrecord-omitted-cloning",
                                prefix + "1\nlegacy\n280\n7\n" + suffix,
                                omitted, omittedData)
                 && omitted.xrecords.size() == 1u
                 && omitted.xrecords.front().m_cloning == 0
                 && omitted.xrecords.front().m_dataEntries.size() == 2u
                 && omitted.xrecords.front().m_dataEntries[1].code() == 280,
             "legacy omitted header does not consume a later application 280");
    FixtureInterface repeatedMarker;
    dx_data repeatedMarkerData;
    t.expect(importTemporaryDxf(
                 "xrecord-payload-subclass-marker",
                 prefix + "280\n0\n100\nAcDbXrecord\n280\n7\n" + suffix,
                 repeatedMarker, repeatedMarkerData)
                 && repeatedMarker.xrecords.size() == 1u
                 && repeatedMarker.xrecords.front().m_dataEntries.size() == 2u
                 && repeatedMarker.xrecords.front().m_dataEntries[0].code() == 100
                 && repeatedMarker.xrecords.front().m_dataEntries[1].code() == 280,
             "application subclass-marker spelling cannot reopen the XRECORD header");
    FixtureInterface unknownVersion;
    dx_data unknownVersionData;
    t.expect(importTemporaryDxf(
                 "xrecord-unknown-version",
                 "0\nSECTION\n2\nOBJECTS\n0\nXRECORD\n5\n210\n"
                 "100\nAcDbXrecord\n280\n2\n1\napplication\n"
                 "0\nENDSEC\n0\nEOF\n",
                 unknownVersion, unknownVersionData)
                 && unknownVersion.xrecords.size() == 1u
                 && unknownVersion.xrecords.front().m_cloning == 0
                 && unknownVersion.xrecords.front().m_dataEntries.size() == 2u
                 && unknownVersion.xrecords.front().m_dataEntries[0].code() == 280
                 && unknownVersion.xrecords.front().m_dataEntries[0].i_val() == 2,
             "unknown source version preserves ambiguous leading 280 as application data");
}

void testComplexLTypeR12RefusalAndRetry(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-complex-ltype-r12-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary complex-LTYPE directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    class DirectLTypeWriter final : public dx_iface {
    public:
        DRW_LType ltype;
        bool emitted = false;
        void writeLTypes() override {
            emitted = dxfW->writeLineType(&ltype);
        }
    };

    for (const bool binary : {false, true}) {
        const auto output = directory
            / (binary ? "complex-binary.dxf" : "complex-ascii.dxf");
        const std::string sentinel = "complex-ltype-r12-sentinel";
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
        }

        DirectLTypeWriter writer;
        dx_data data;
        writer.cData = &data;
        writer.currentBlock = data.mBlock;
        writer.ltype.name = "COMPLEX_TEXT";
        writer.ltype.desc = "text dash";
        writer.ltype.size = 1;
        writer.ltype.length = 1.5;
        writer.ltype.path = {1.5};
        DRW_LTypeSegment segment;
        segment.length = 1.5;
        segment.shapeFlags = 2;
        segment.text = "X";
        writer.ltype.segments = {segment};
        dxfRW codec(output.string().c_str());
        writer.dxfW = &codec;

        const bool refused = !codec.write(&writer, DRW::AC1009, binary);
        std::ifstream prior(output, std::ios::binary);
        const std::string priorContents(
            (std::istreambuf_iterator<char>(prior)),
            std::istreambuf_iterator<char>());
        const bool refusalIsAtomic = refused && !writer.emitted
            && priorContents == sentinel;
        t.expect(refusalIsAtomic,
            binary ? "binary AC1009 refuses complex LTYPE without replacing destination"
                   : "ASCII AC1009 refuses complex LTYPE without replacing destination");
        if (!refusalIsAtomic)
            continue;

        const bool retried = codec.write(&writer, DRW::AC1014, binary);
        dx_iface reader;
        dx_data readback;
        const bool loaded = retried && reader.fileImport(
            output.string(), &readback, false);
        const auto found = std::find_if(readback.lineTypes.begin(),
            readback.lineTypes.end(), [](const DRW_LType& value) {
                return value.name == "COMPLEX_TEXT";
            });
        const bool matches = loaded && found != readback.lineTypes.end()
            && found->size == 1 && found->segments.size() == 1u
            && found->segments.front().length == 1.5
            && found->segments.front().shapeFlags == 2
            && found->segments.front().text == "X";
        t.expect(matches,
            binary ? "binary AC1014 same-writer retry preserves complex LTYPE data"
                   : "ASCII AC1014 same-writer retry preserves complex LTYPE data");
    }
}
}

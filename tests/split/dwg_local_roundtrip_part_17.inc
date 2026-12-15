namespace mline_style_wire {
class MLineFixture final : public DRW_MLine {
public:
    explicit MLineFixture(StyleWire wire, std::uint8_t lineCount=2u) : wire(wire) {
        handle = multilineHandle;
        styleHandle = 0x1234u;
        layer = "0";
        basePoint = {1, 2, 0};
        extPoint = {0, 0, 1};
        numLines = lineCount;
        numVerts = 2;
        for (int n = 0; n < 2; ++n) {
            DRW_MLineVertex vertex;
            vertex.position = {1.0 + n * 4.0, 2, 0};
            vertex.vertexDir = {1, 0, 0};
            vertex.miterDir = {0, 1, 0};
            vertex.segParms = {{0.5, 4.0}, {-0.5, 4.0}};
            vertex.areaFillParms = {{}, {}};
            while (vertex.segParms.size()<lineCount) {
                vertex.segParms.push_back({static_cast<double>(vertex.segParms.size()), 4.0});
                vertex.areaFillParms.emplace_back();
            }
            vertlist.push_back(std::move(vertex));
        }
    }
    std::vector<std::uint8_t> fieldBytes;


protected:
    bool encodeDwg(DRW::Version version, dwgBufferW* body, std::uint32_t bs,
                   dwgBufferW* strings, dwgBufferW* handles) override {
        if (!DRW_MLine::encodeDwg(version, body, bs, strings, handles))
            return false;
        dwgBufferW* output = handles ? handles : body;
        if (output->bitCount() < 24u) return false;
        const auto fieldBit = output->bitCount() - 24u;
        switch (wire) {
        case StyleWire::HardPointer:
            return true;
        case StyleWire::SoftPointer:
            fieldBytes = {0x42u, 0x12u, 0x34u};
            break;
        case StyleWire::WideHardPointer:
            fieldBytes = {0x55u, 1u, 0u, 0u, 0x12u, 0x34u};
            break;
        case StyleWire::WrongKind:
            fieldBytes = {0x52u, 0xC1u, 0x01u}; // valid LINE, not MLINESTYLE
            break;
        case StyleWire::Truncated:
        case StyleWire::Absent:
            // Reassemble a complete object frame with either an incomplete
            // handle token or no style token at all.
            if (!handles || (fieldBit & 7u) != 0u) return false;
            output->truncate(fieldBit / 8u
                + (wire == StyleWire::Truncated ? 2u : 0u));
            return true;
        }
        if (!output->patchRawBytesAtBit(fieldBit, fieldBytes.data(), 3u))
            return false;
        for (std::size_t i = 3u; i < fieldBytes.size(); ++i)
            output->putRawChar8(fieldBytes[i]);
        return true;
    }
private:
    StyleWire wire;
};

class Author : public dx_iface {
public:
    Author(dwgRW& writer, StyleWire wire, std::uint8_t lineCount=2u,
           std::uint8_t styleCount=2u, bool wideOffsets=false, bool longColorNames=false,
           std::uint32_t firstLtype=0u, std::uint32_t secondLtype=0u)
        : writer(writer), fixture(wire,lineCount), styleCount(styleCount),
          wideOffsets(wideOffsets), longColorNames(longColorNames),
          firstLtype(firstLtype), secondLtype(secondLtype) {}
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {
        wrote = writer.registerDwgNamedObjectDictionaryEntry("ACAD_MLINESTYLE", dictionaryHandle);
    }
    void collectDwgAppIds() override {}
    void writeAppId() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeBlocks() override {}
    void writeEntities() override {
        wrote = wrote && writer.writeMLine(&fixture) && writer.getLastDwgObjectFrame(frame);
        DRW_Line line;
        line.handle = lineHandle;
        line.layer = "0";
        line.basePoint = {11, 12, 13};
        line.secPoint = {14, 15, 16};
        wrote = writer.writeLine(&line) && wrote;
    }
    void writeObjects() override {
        DRW_Dictionary dictionary;
        dictionary.handle = dictionaryHandle;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dictionary.hardOwner = 0;
        dictionary.cloning = 1;
        dictionary.m_entries = {{"Standard", styleHandle}};
        dictionary.reactorHandles = {DRW::DwgNamedObjectsDictionaryHandle};
        dictionary.setDwgCommonObjectState(1,1,false);
        DRW_MLineStyle style;
        style.handle = styleHandle;
        style.parentHandle = dictionaryHandle;
        style.name = "STANDARD";
        style.fillColor = 256;
        style.startAngle = 90.0;
        style.endAngle = 90.0;
        style.reactorHandles = {dictionaryHandle};
        style.setDwgCommonObjectState(1,1,false);
        for (std::uint8_t index=0; index<styleCount; ++index) {
            auto& element = style.elements.emplace_back();
            element.offset = index==0u ? 0.5 : index==1u ? -0.5
                : index<5u || wideOffsets ? static_cast<double>(index) : 0.0;
            element.color = 256;
            element.linetypeIndex = 32767;
            element.linetypeHandle = index==0u ? firstLtype : secondLtype;
            if (longColorNames) {
                element.color24 = 0x123456;
                element.colorFlags = 3u;
                element.colorName.assign(16u,'n');
                element.colorBookName.assign(16u,'b');
            }
        }
        wrote = writer.writeDictionary(&dictionary) && writer.writeMLineStyle(&style) && wrote;
    }
    bool finalizeDwgWrite() override { return wrote; }
    dwgRW& writer;
    MLineFixture fixture;
    std::uint8_t styleCount;
    bool wideOffsets, longColorNames;
    std::uint32_t firstLtype, secondLtype;
    DRW::DwgObjectFrameReceipt frame;
    bool wrote{true};
};

class Reader : public dx_iface {
public:
    void addMLine(const DRW_MLine* value) override {
        if (value) {
            lines.push_back(*value);
            order.push_back('M');
        }
        dx_iface::addMLine(value);
    }
    void addLine(const DRW_Line& value) override {
        if (value.basePoint.x == 11 && value.secPoint.x == 14) {
            ++laterLines;
            order.push_back('L');
        }
        dx_iface::addLine(value);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_handle == multilineHandle) {
            raw.push_back(value);
            order.push_back('R');
        }
        dx_iface::addUnsupportedObject(value);
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_handle == multilineHandle)
            publications.push_back(value);
        dx_iface::addDwgFramePublication(value);
    }
    std::vector<DRW_MLine> lines;
    std::vector<DRW_UnsupportedObject> raw;
    std::vector<DRW_DwgFramePublication> publications;
    unsigned laterLines{0};
    std::vector<char> order;
};

std::string load(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}

bool matchesBits(const std::vector<std::uint8_t>& actual, std::size_t start,
                 const std::vector<std::uint8_t>& expected) {
    if (start + expected.size() * 8u > actual.size() * 8u) return false;
    for (std::size_t offset = 0; offset < expected.size() * 8u; ++offset) {
        const auto pos = start + offset;
        if (((actual[pos / 8u] >> (7 - pos % 8u)) & 1u)
            != ((expected[offset / 8u] >> (7 - offset % 8u)) & 1u))
            return false;
    }
    return true;
}

bool matchesTail(const std::vector<std::uint8_t>& raw,
                 const std::vector<std::uint8_t>& field) {
    if (raw.size() < field.size()) return false;
    const auto unpadded = (raw.size() - field.size()) * 8u;
    for (std::size_t padding = 0; padding <= std::min<std::size_t>(7u, unpadded);
         ++padding) {
        const unsigned mask = (1u << padding) - 1u;
        if ((raw.back() & mask) == 0u
            && matchesBits(raw, unpadded - padding, field))
            return true;
    }
    return false;
}

bool run() {
    std::error_code error;
    const auto directory = libdxfrw_test::reserveTestScratch(
        std::filesystem::temp_directory_path(), "libdxfrw-mline-style-wire", error);
    if (error || directory.empty()) return false;
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() { std::error_code ec; std::filesystem::remove_all(directory,ec); }
    } cleanup{directory};

    unsigned checked = 0, partialReadbacks = 0, strictRefusals = 0, strictReadbacks = 0;
    unsigned rawFrames = 0, truncatedFrames = 0, absentFields = 0;
    for (const auto version : {DRW::AC1018, DRW::AC1024}) {
        Reader importer;
        dx_iface exporter;
        for (const auto wire : {StyleWire::SoftPointer, StyleWire::WideHardPointer,
                                StyleWire::Truncated, StyleWire::Absent, StyleWire::HardPointer}) {
            const auto label = "v" + std::to_string(version)
                + "-style" + std::to_string(static_cast<int>(wire));
            const auto fail = [&label](const char* context) {
                std::cerr << label << ' ' << context << '\n';
                return false;
            };
            const auto source = directory / (label + ".dwg");
            dwgRW writer(source.string().c_str());
            Author author(writer, wire);
            if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
                || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
                || !writer.write(&author, version, true) || !author.wrote)
                return fail("native author failed");

            importer.lines.clear(); importer.raw.clear(); importer.publications.clear();
            importer.laterLines = 0; importer.order.clear();
            dx_data data;
            const bool imported = importer.fileImport(source.string(), &data, false);
            const auto& outcome = data.dwgReadOutcome;
            using Carrier = DRW_DwgFramePublication::Carrier;
            const bool good = wire == StyleWire::HardPointer;
            const bool absent = wire == StyleWire::Absent;
            const bool truncated = wire == StyleWire::Truncated;
            const bool typed = good || absent;
            const auto delivery = truncated ? std::vector<char>{'L'}
                : std::vector<char>{typed ? 'M' : 'R', 'L'};
            const auto& observed = outcome.observations;
            const auto failed = static_cast<std::size_t>(DRW_DwgFrameDisposition::Failed);
            if (!imported || !outcome.operationSucceeded || data.sourceVersion != version
                || data.mLineStyles.size() != 1u || data.mLineStyles.front().handle != styleHandle
                || data.mLineStyles.front().name != "STANDARD" || importer.laterLines != 1u
                || importer.order != delivery || importer.lines.size() != (typed ? 1u : 0u)
                || importer.raw.size() != (typed || truncated ? 0u : 1u)
                || importer.publications.size() != (truncated ? 0u : 1u)
                || observed.frames.dispositions[failed] != (truncated ? 1u : 0u)
                || observed.entityParseFailures != (typed ? 0u : 1u)) {
                std::cerr << "MLINE typed=" << importer.lines.size() << " raw=" << importer.raw.size()
                          << " incomplete=" << observed.entityParseFailures << '\n';
                return fail("source delivery mismatch");
            }
            if (!truncated) {
                const auto& publication = importer.publications.front();
                if (!publication.m_hasSourceLocation || !publication.m_isEntity
                    || publication.m_carrier != (typed ? Carrier::Typed : Carrier::Raw))
                    return fail("incorrect frame publication carrier");
            }
            if (typed) {
                if (importer.lines.front().styleHandle != (absent ? 0u : styleHandle)
                    || importer.lines.front().vertlist.size() != 2u)
                    return fail("typed MLINE changed style identity or vertices");
            } else if (!truncated) {
                const auto& raw = importer.raw.front();
                if (!raw.m_isEntity || raw.m_isCustomClass || raw.m_objectType != 47
                    || raw.m_typedPayloadValidated || raw.m_objectSize != raw.m_rawBytes.size()
                    || raw.m_objectOffset != importer.publications.front().m_sourceOffset
                    || !matchesTail(raw.m_rawBytes, author.fixture.fieldBytes)
                    || (version == DRW::AC1024 && raw.m_bodyBitSize != author.frame.handleBitSize))
                    return fail("raw callback did not retain the exact style field");
                ++rawFrames;
            }
            ++checked;
            if (truncated) ++truncatedFrames;
            if (absent) {
                // Reader compatibility test only. An unresolved style does
                // not establish a projected DXF graph.
                ++absentFields;
                continue;
            }

            for (const bool binary : {false, true}) {
                const auto target = directory / (std::to_string(version)
                    + (binary ? "-binary.dxf" : "-ascii.dxf"));
                const std::string original = "PRESERVE_DESTINATION";
                {
                    std::ofstream stream(target, std::ios::binary);
                    if (!(stream << original)) return fail("could not seed destination");
                }
                const auto save = [&](dx_dwgReadCompletenessPolicy policy) {
                    return exporter.fileExport(target.string(),version,binary,&data,false,true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible,policy);
                };
                const auto readback = [&]() {
                    dx_data drawing;
                    Reader follow;
                    if (!follow.fileImport(target.string(),&drawing,false)
                        || follow.laterLines != 1u || follow.lines.size() != (good ? 1u : 0u))
                        return false;
                    return !good || (follow.lines.front().styleName == "STANDARD"
                        && follow.lines.front().vertlist.size() == 2u);
                };
                // AC1018's other generated opaque records do not have a
                // same-version strict output profile. Exercise the strict
                // success retry where that profile is available in AC1024.
                if (!good || version == DRW::AC1024) {
                    std::ostringstream diagnostics;
                    bool strict = false;
                    {
                        struct Redirect {
                            std::streambuf* old;
                            ~Redirect() { std::cerr.rdbuf(old); }
                        } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                        strict = save(dx_dwgReadCompletenessPolicy::RequireComplete);
                    }
                    if (good) {
                        if (!strict || !readback())
                            return fail("corrected native source did not pass strict output/readback");
                        ++strictReadbacks;
                    } else {
                        if (strict || load(target) != original || diagnostics.str().find(
                            "strict-complete conversion requires successful, complete DWG read disposition")
                                == std::string::npos)
                            return fail("strict completeness did not preserve the destination");
                        ++strictRefusals;
                    }
                }
                if (!save(dx_dwgReadCompletenessPolicy::AllowPartial) || !readback())
                    return fail("bounded partial output/readback did not preserve admitted entities");
                ++partialReadbacks;
            }
        }
    }
    std::cout << "MLINE DWG style-handle inputs=" << checked
              << " partial readbacks=" << partialReadbacks
              << " strict refusals=" << strictRefusals
              << " corrected strict readbacks=" << strictReadbacks
              << " exact raw frames=" << rawFrames << " truncated frames=" << truncatedFrames
              << " absent fields=" << absentFields << '\n';
    return checked == 10u && partialReadbacks == 16u && strictRefusals == 12u
        && strictReadbacks == 2u && rawFrames == 4u && truncatedFrames == 2u && absentFields == 2u;
}

// Damage only the selected style object CRC, then reseal its uncompressed
// AC1018/AC1024 data page. This keeps page integrity separate from object
// integrity and proves that the requested target, rather than the container,
// is what fails the preview. Reject ambiguous byte matches and compressed pages.
class RawStyleSink final : public LC3CompatCheck {
public:
    DRW_UnsupportedObject style;
    unsigned matches{0}, entityFrames{0}, styleFrames{0};
    std::uint32_t entityOffset{0u}, styleOffset{0u};
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_handle==multilineHandle) { entityOffset=value.m_sourceOffset; ++entityFrames; }
        if (value.m_handle==styleHandle) { styleOffset=value.m_sourceOffset; ++styleFrames; }
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_handle == styleHandle) { style = value; ++matches; }
    }
};
std::uint32_t crcFixtureGet32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8u
        | static_cast<std::uint32_t>(p[2]) << 16u | static_cast<std::uint32_t>(p[3]) << 24u;
}
void crcFixturePut32(std::uint8_t* p, std::uint32_t value) {
    for (unsigned i=0; i<4u; ++i) p[i] = static_cast<std::uint8_t>(value >> (8u*i));
}
bool corruptStyleCrc(const std::filesystem::path& path, DRW::Version version,
                     std::vector<std::uint8_t>& original) {
    dwgR reader(path.string().c_str()); RawStyleSink sink;
    if (!reader.read(&sink,false) || sink.matches != 1u || sink.style.m_rawBytes.empty()) return false;
    std::ifstream input(path,std::ios::binary);
    original.assign(std::istreambuf_iterator<char>(input),{});
    if (!input) return false;
    const auto &body=sink.style.m_rawBytes;
    const auto hit=std::search(original.cbegin(),original.cend(),body.cbegin(),body.cend());
    if (hit==original.cend() || std::search(std::next(hit),original.cend(),body.cbegin(),body.cend())!=original.cend()) return false;
    const auto at=static_cast<std::size_t>(hit-original.cbegin());
    dwgBuffer in(original.data(),original.size(),nullptr); DwgObjectFrame frame;
    bool found=false; std::size_t frameOffset=0u;
    for (std::size_t prefix=2u; prefix<=10u; ++prefix) {
        if (at>=prefix && frame.readAt(in,version,at-prefix) && frame.body()==body
            && in.getPosition()==at+body.size()+2u) { found=true; frameOffset=at-prefix; break; }
    }
    if (!found) return false;
    std::size_t page=0u; std::vector<std::uint8_t> header(32u);
    for (std::size_t p=0x100u; p+32u<=at; p+=0x20u) {
        std::copy_n(original.data()+p,32u,header.data());
        dwgCompressor::decrypt18Hdr(header.data(),32u,p);
        const auto size=crcFixtureGet32(header.data()+8u);
        if (crcFixtureGet32(header.data())!=0x4163043bu || size!=crcFixtureGet32(header.data()+12u)
            || size>original.size()-(p+32u) || at<p+32u || at+body.size()+2u>p+32u+size) continue;
        const auto dataCrc=dwgUtil::checksum18(0u,original.data()+p+32u,size);
        const auto headerCrc=crcFixtureGet32(header.data()+24u); crcFixturePut32(header.data()+24u,0u);
        if (dataCrc!=crcFixtureGet32(header.data()+28u) || dwgUtil::checksum18(dataCrc,header.data(),32u)!=headerCrc) continue;
        if (page) return false;
        page=p;
    }
    if (!page) return false;
    auto damaged=original; damaged[at+body.size()] ^= 1u;
    std::copy_n(damaged.data()+page,32u,header.data()); dwgCompressor::decrypt18Hdr(header.data(),32u,page);
    const auto size=crcFixtureGet32(header.data()+8u);
    const auto dataCrc=dwgUtil::checksum18(0u,damaged.data()+page+32u,size);
    crcFixturePut32(header.data()+28u,dataCrc); crcFixturePut32(header.data()+24u,0u);
    crcFixturePut32(header.data()+24u,dwgUtil::checksum18(dataCrc,header.data(),32u));
    dwgCompressor::decrypt18Hdr(header.data(),32u,page);
    std::copy(header.begin(),header.end(),damaged.begin()+static_cast<std::ptrdiff_t>(page));
    // Recheck the resulting enclosing page independently of frame validity.
    auto verifiedHeader=std::vector<std::uint8_t>(damaged.begin()+static_cast<std::ptrdiff_t>(page),
                                                  damaged.begin()+static_cast<std::ptrdiff_t>(page+32u));
    dwgCompressor::decrypt18Hdr(verifiedHeader.data(),32u,page);
    const auto verifiedDataCrc=dwgUtil::checksum18(0u,damaged.data()+page+32u,size);
    const auto verifiedHeaderCrc=crcFixtureGet32(verifiedHeader.data()+24u);
    crcFixturePut32(verifiedHeader.data()+24u,0u);
    if (crcFixtureGet32(verifiedHeader.data()+28u)!=verifiedDataCrc
        || dwgUtil::checksum18(verifiedDataCrc,verifiedHeader.data(),32u)!=verifiedHeaderCrc
        || damaged[at+body.size()] != static_cast<std::uint8_t>(original[at+body.size()] ^ 1u)) return false;
    dwgBuffer check(damaged.data(),damaged.size(),nullptr);
    if (frame.readAt(check,version,frameOffset)) return false;
    std::ofstream output(path,std::ios::binary|std::ios::trunc);
    output.write(reinterpret_cast<const char*>(damaged.data()),static_cast<std::streamsize>(damaged.size()));
    return static_cast<bool>(output);
}

class BulkAuthor final : public Author {
public:
    explicit BulkAuthor(dwgRW& writer, std::uint32_t count=513u,
                        std::uint8_t lineCount=2u, std::uint8_t styleCount=2u,
                        bool wideOffsets=false)
        : Author(writer, StyleWire::HardPointer,lineCount,styleCount,wideOffsets), count(count) {}
    void writeEntities() override {
        for (std::uint32_t i=0; i<count; ++i) {
            fixture.handle=0x2000u+i;
            if (!writer.writeMLine(&fixture)) { wrote=false; return; }
        }
    }
    std::uint32_t count;
};

bool writePreviewCliFixtures(const std::filesystem::path& directory) {
    std::error_code error;
    std::filesystem::create_directories(directory,error);
    if (error) return false;
    for (const auto wire : {StyleWire::HardPointer, StyleWire::SoftPointer,
                            StyleWire::Absent, StyleWire::Truncated}) {
        const auto path=directory/(std::to_string(static_cast<int>(wire))+".dwg");
        dwgRW writer(path.string().c_str()); Author author(writer,wire);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
    }
    for (const auto wire : {StyleWire::HardPointer, StyleWire::SoftPointer, StyleWire::Absent}) {
        const auto path=directory/("21-"+std::to_string(static_cast<int>(wire))+".dwg");
        dwgRW writer(path.string().c_str()); Author author(writer,wire);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,DRW::AC1021,true) || !author.wrote) return false;
    }
    for (const auto wire : {StyleWire::HardPointer, StyleWire::SoftPointer, StyleWire::Absent}) {
        const auto path=directory/("27-"+std::to_string(static_cast<int>(wire))+".dwg");
        dwgRW writer(path.string().c_str()); Author author(writer,wire);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,DRW::AC1027,true) || !author.wrote) return false;
    }
    {
        const auto corrupt27=directory/"27-bad-crc.dwg";
        std::filesystem::copy_file(directory/"27-0.dwg",corrupt27,
            std::filesystem::copy_options::overwrite_existing,error);
        std::vector<std::uint8_t> original27;
        if (error || !corruptStyleCrc(corrupt27,DRW::AC1027,original27)) return false;
    }
    const auto bulkPath=directory/"6.dwg";
    dwgRW bulkWriter(bulkPath.string().c_str()); BulkAuthor bulk(bulkWriter);
    if (!bulkWriter.reserveHandle(styleHandle) || !bulkWriter.reserveHandle(dictionaryHandle)) return false;
    for (std::uint32_t i=0; i<bulk.count; ++i)
        if (!bulkWriter.reserveHandle(0x2000u+i)) return false;
    if (!bulkWriter.write(&bulk,DRW::AC1024,true) || !bulk.wrote) return false;
    for (const auto shape : {std::pair<int,int>{5,5}, {6,6}, {17,17}, {5,6}, {255,255}, {255,254}}) {
        const auto path=directory/("elements-"+std::to_string(shape.first)
                                  +"-"+std::to_string(shape.second)+".dwg");
        dwgRW writer(path.string().c_str());
        Author author(writer,StyleWire::HardPointer,static_cast<std::uint8_t>(shape.first),
                      static_cast<std::uint8_t>(shape.second));
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
    }
    {
        const auto path=directory/"elements-255-wide.dwg";
        dwgRW writer(path.string().c_str()); Author author(writer,StyleWire::HardPointer,255u,255u,true);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
    }
    {
        const auto path=directory/"elements-255-over-cap.dwg";
        dwgRW writer(path.string().c_str()); Author author(writer,StyleWire::HardPointer,255u,255u,true,true);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
    }
    const auto maxCorrupt=directory/"elements-255-bad-crc.dwg";
    std::filesystem::copy_file(directory/"elements-255-255.dwg",maxCorrupt,
                               std::filesystem::copy_options::overwrite_existing,error);
    std::vector<std::uint8_t> maxOriginal;
    if (error || !corruptStyleCrc(maxCorrupt,DRW::AC1024,maxOriginal)) return false;
    const auto fiveCorrupt=directory/"elements-5-bad-crc.dwg";
    std::filesystem::copy_file(directory/"elements-5-5.dwg",fiveCorrupt,
                               std::filesystem::copy_options::overwrite_existing,error);
    std::vector<std::uint8_t> fiveOriginal;
    if (error || !corruptStyleCrc(fiveCorrupt,DRW::AC1024,fiveOriginal)) return false;
    const auto corrupt=directory/"5.dwg";
    std::filesystem::copy_file(directory/"0.dwg",corrupt,std::filesystem::copy_options::overwrite_existing,error);
    std::vector<std::uint8_t> original;
    return !error && corruptStyleCrc(corrupt,DRW::AC1024,original);
}

class SameReaderSink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    bool shouldThrow{true}, allowMissing{false};
    unsigned previews{0u}, unavailable{0u}, mlines{0u}, styles{0u};
    std::uint32_t requiredLtype{0u};
    bool wantsDwgMLineStylePreview() const noexcept override { return true; }
    void previewDwgMLineStyle(std::uint32_t, std::uint32_t, const DRW_MLineStyle* style) override {
        ++previews;
        if (shouldThrow) throw std::runtime_error("injected preview failure");
        if (!style) {
            ++unavailable;
            if (!allowMissing) throw std::runtime_error("missing preview");
        } else if (style->name != "STANDARD" || (requiredLtype != 0u
                   && (style->elements.size()!=2u
                       || style->elements[0].linetypeHandle!=requiredLtype
                       || style->elements[1].linetypeHandle!=requiredLtype)))
            throw std::runtime_error("wrong preview");
    }
    void addMLine(const DRW_MLine*) override { ++mlines; }
    void addMLineStyle(const DRW_MLineStyle&) override { ++styles; }
};

// AC1021 uses a distinct page encoding. Decode through that reader, then
// inject a damaged style-frame CRC in the decoded OBJECTS stream and exercise
// the actual entity dispatch without changing the page or parser contracts.
class Ac1021DecodedPreviewReader final : public dwgReader21 {
public:
    explicit Ac1021DecodedPreviewReader(std::vector<std::uint8_t>& file)
        : dwgReader21(std::make_unique<dwgBuffer>(file.data(),file.size()),nullptr) {
        version=DRW::AC1021; decoder.setVersion(version,false);
    }
    bool decode(std::vector<std::uint8_t>& objects) {
        if (!readFileHeader()) return false;
        const auto section=sections.find(secEnum::OBJECTS);
        if (section==sections.end() || section->second.size==0u
            || section->second.size>std::numeric_limits<std::size_t>::max()) return false;
        objects.resize(static_cast<std::size_t>(section->second.size));
        return parseDataPage(section->second,objects.data());
    }
    void setStyleOffset(std::uint32_t offset) {
        ObjectMap.clear();
        ObjectMap.emplace(styleHandle,objHandle(dwgObjType::MLINESTYLE,styleHandle,offset));
    }
    bool styleStillMapped() const { return ObjectMap.find(styleHandle)!=ObjectMap.end(); }
    bool dispatch(std::vector<std::uint8_t>& bytes, std::uint32_t offset, DRW_Interface& sink) {
        dwgBuffer input(bytes.data(),bytes.size(),&decoder);
        objHandle object(dwgType::MLINE,multilineHandle,offset);
        return readDwgEntity(&input,object,sink);
    }
};

class FiveElementSink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    FiveElementSink(unsigned lines, unsigned styles, bool available, dwgRW* reader=nullptr)
        : expectedLines(lines), expectedStyles(styles), expectAvailable(available), reader(reader) {}
    bool wantsDwgMLineStylePreview() const noexcept override { return true; }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t style,
                              const DRW_MLineStyle* value) override {
        if (throwPreview) throw std::runtime_error("injected five-element preview exception");
        if (previews==0u && reader)
            ok=ok && DwgReadObservationTestAccess::misses(*reader)==1u
                && DwgReadObservationTestAccess::accounted(*reader)>0u
                && DwgReadObservationTestAccess::accounted(*reader)<32u*1024u*1024u;
        ok=ok && !pending && style==styleHandle && (value!=nullptr)==expectAvailable;
        if (value) {
            ok=ok && value->handle==styleHandle && value->name=="STANDARD"
                && value->elements.size()==expectedStyles;
            if (value->elements.size()==5u)
                ok=ok && value->elements[0].offset==0.5 && value->elements[1].offset==-0.5
                    && value->elements[2].offset==2.0 && value->elements[3].offset==3.0
                    && value->elements[4].offset==4.0;
            ++available;
        }
        pending=true; pendingEntity=entity; ++previews;
    }
    void addMLine(const DRW_MLine* value) override {
        ok=ok && pending && value && value->handle==pendingEntity
            && value->styleHandle==styleHandle && value->numLines==expectedLines
            && value->vertlist.size()==2u;
        if (value) for (const auto& vertex:value->vertlist)
            ok=ok && vertex.segParms.size()==expectedLines && vertex.areaFillParms.size()==expectedLines;
        pending=false; ++mlines;
    }
    void addMLineStyle(const DRW_MLineStyle& value) override {
        ok=ok && value.handle==styleHandle && value.elements.size()==expectedStyles;
        ++styles;
    }
    unsigned expectedLines,expectedStyles;
    bool expectAvailable,throwPreview{false},ok{true},pending{false};
    dwgRW* reader;
    std::uint32_t pendingEntity{0u};
    unsigned previews{0u},available{0u},mlines{0u},styles{0u};
};

class PreviewBudgetSink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    PreviewBudgetSink(dwgRW& reader, std::filesystem::path file)
        : reader(reader), file(std::move(file)) {}
    bool wantsDwgMLineStylePreview() const noexcept override { return true; }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t style,
                              const DRW_MLineStyle* value) override {
        ok=ok && !pending && style==styleHandle && value && value->elements.size()==255u;
        if (previews==0u) {
            constexpr std::size_t limit=32u*1024u*1024u;
            const auto charge=DwgReadObservationTestAccess::accounted(reader);
            const auto original=DwgReadObservationTestAccess::snapshot(reader,styleHandle,255u);
            const auto zeroCount=DwgReadObservationTestAccess::snapshot(reader,styleHandle,0u);
            ok=ok && charge>=16384u+1024u && charge<limit && original && value==original.get()
                && !zeroCount && DwgReadObservationTestAccess::accounted(reader)==charge;
            // Exact near-budget admission using a file-backed decoded section;
            // no stable backing identity means the result cannot enter cache.
            const bool seeded=DwgReadObservationTestAccess::setAccounted(reader,limit-charge);
            const bool fileAccepted=DwgReadObservationTestAccess::noncontiguous(reader,styleHandle,255u,file);
            const auto atLimit=DwgReadObservationTestAccess::accounted(reader);
            const auto cacheHit=DwgReadObservationTestAccess::snapshot(reader,styleHandle,255u);
            const bool fileRejected=DwgReadObservationTestAccess::noncontiguous(reader,styleHandle,255u,file);
            const bool changed=DwgReadObservationTestAccess::changeStyleName(reader,styleHandle,"STANDARD","STANDARC");
            const auto rejectedReplacement=DwgReadObservationTestAccess::snapshot(reader,styleHandle,255u);
            const bool restored=DwgReadObservationTestAccess::changeStyleName(reader,styleHandle,"STANDARC","STANDARD");
            const auto hitAfterRestore=DwgReadObservationTestAccess::snapshot(reader,styleHandle,255u);
            ok=ok && seeded && fileAccepted && atLimit==limit && cacheHit==original
                && !fileRejected && changed && !rejectedReplacement && restored
                && hitAfterRestore==original && original->name=="STANDARD"
                && DwgReadObservationTestAccess::accounted(reader)==limit;
        }
        ++previews;pending=true;pendingEntity=entity;
    }
    void addMLine(const DRW_MLine* value) override {
        ok=ok && pending && value && value->handle==pendingEntity && value->numLines==255u;
        pending=false;++lines;
    }
    void addMLineStyle(const DRW_MLineStyle&) override { ++styles; }
    dwgRW& reader;
    std::filesystem::path file;
    std::uint32_t pendingEntity{0u};
    unsigned previews{0u},lines{0u},styles{0u};
    bool ok{true},pending{false};
};

// Test-only injection during the actual public adapter's opt-in callback.
// Entity previews are journaled before replay, so this is the callback that
// runs between their probe operations. The original input stays unchanged.
class PreviewBudgetEventSink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    explicit PreviewBudgetEventSink(dwgRW& reader) : reader(reader) {}
    bool wantsDwgMLineStylePreview() const noexcept override {
        ++requests;
        try {
            if (requests==2u)
                ok=ok && DwgReadObservationTestAccess::setAccounted(reader,32u*1024u*1024u);
            if (requests==3u)
                ok=ok && DwgReadObservationTestAccess::changeStyleName(reader,styleHandle,"STANDARD","STANDARC");
        } catch (...) { ok=false; }
        return true;
    }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t style,
                              const DRW_MLineStyle* value) override {
        ok=ok && !pending && style==styleHandle && previews<3u;
        if (previews==0u) {
            first=value;
            ok=ok && value && value->name=="STANDARD"
                && DwgReadObservationTestAccess::misses(reader)==2u
                && DwgReadObservationTestAccess::accounted(reader)==32u*1024u*1024u
                && DwgReadObservationTestAccess::changeStyleName(reader,styleHandle,"STANDARC","STANDARD");
        } else if (previews==1u) ok=ok && value && value==first;
        else ok=ok && !value;
        ++previews; pending=true; pendingEntity=entity;
    }
    void addMLine(const DRW_MLine* value) override {
        ok=ok && pending && value && value->handle==pendingEntity && value->numLines==255u;
        pending=false; ++lines;
    }
    void addMLineStyle(const DRW_MLineStyle& value) override {
        ok=ok && value.name=="STANDARD" && value.elements.size()==255u; ++styles;
    }
    dwgRW& reader;
    mutable unsigned requests{0u};
    mutable bool ok{true};
    const DRW_MLineStyle* first{nullptr};
    std::uint32_t pendingEntity{0u};
    unsigned previews{0u},lines{0u},styles{0u};
    bool pending{false};
};

class CacheMutationSink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    explicit CacheMutationSink(dwgRW& reader, std::uint8_t elements=2u) : reader(reader), elements(elements) {}
    bool wantsDwgMLineStylePreview() const noexcept override { return true; }
    void previewDwgMLineStyle(std::uint32_t, std::uint32_t styleHandleValue,
                              const DRW_MLineStyle* style) override {
        ++previews;
        if (styleHandleValue!=styleHandle) { ok=false; return; }
        if (previews==1u) {
            first=style;
            crc=DwgReadObservationTestAccess::styleCrcOffset(reader,styleHandle);
            ok=style && style->name=="STANDARD" && crc
                && DwgReadObservationTestAccess::attempts(reader)==3u
                && DwgReadObservationTestAccess::misses(reader)==1u;
            // Entity events are staged before replay. Exercise the live probe
            // directly between callbacks so a changed frame is revalidated.
            const bool flipped=crc && DwgReadObservationTestAccess::flipAt(reader,crc);
            const bool corruptedAccepted=DwgReadObservationTestAccess::probe(reader,styleHandle,elements);
            const bool restored=flipped && DwgReadObservationTestAccess::flipAt(reader,crc);
            const bool cachedAgain=DwgReadObservationTestAccess::probe(reader,styleHandle,elements);
            ok=ok && flipped && !corruptedAccepted && restored && cachedAgain
                && DwgReadObservationTestAccess::misses(reader)==2u;
            const auto originalSnapshot=DwgReadObservationTestAccess::snapshot(reader,styleHandle,elements);
            const auto originalCharge=DwgReadObservationTestAccess::accounted(reader);
            const bool changed=DwgReadObservationTestAccess::changeStyleName(reader,styleHandle,"STANDARD","STANDARC");
            const auto changedSnapshot=DwgReadObservationTestAccess::snapshot(reader,styleHandle,elements);
            const auto changedCharge=DwgReadObservationTestAccess::accounted(reader);
            const bool reverted=DwgReadObservationTestAccess::changeStyleName(reader,styleHandle,"STANDARC","STANDARD");
            const auto restoredSnapshot=DwgReadObservationTestAccess::snapshot(reader,styleHandle,elements);
            const auto restoredCharge=DwgReadObservationTestAccess::accounted(reader);
            ok=ok && changed && reverted && originalSnapshot && changedSnapshot && restoredSnapshot
                && originalSnapshot->name=="STANDARD" && changedSnapshot->name=="STANDARC"
                && restoredSnapshot->name=="STANDARD" && changedCharge>originalCharge
                && restoredCharge>changedCharge && DwgReadObservationTestAccess::misses(reader)==4u;
            for (unsigned i=0; i<508u; ++i)
                if (DwgReadObservationTestAccess::probe(reader,styleHandle,1u)) ok=false;
            const bool rejectedMiss=DwgReadObservationTestAccess::probe(reader,styleHandle,1u);
            const bool acceptedHit=DwgReadObservationTestAccess::probe(reader,styleHandle,elements);
            ok=ok && DwgReadObservationTestAccess::misses(reader)==512u
                && !rejectedMiss && acceptedHit;
            while (ok && DwgReadObservationTestAccess::attempts(reader)<4096u)
                ok=DwgReadObservationTestAccess::probe(reader,styleHandle,elements);
            const bool exceeded=DwgReadObservationTestAccess::probe(reader,styleHandle,elements);
            ok=ok && !exceeded && DwgReadObservationTestAccess::attempts(reader)==4096u;
        } else if (previews<=3u) {
            ok=ok && style && style==first;
        } else ok=false;
    }
    void addMLine(const DRW_MLine*) override { ++lines; }
    void addMLineStyle(const DRW_MLineStyle&) override { ++styles; }
    dwgRW& reader;
    std::uint8_t elements;
    const DRW_MLineStyle* first{nullptr};
    std::size_t crc{0u};
    unsigned previews{0u}, lines{0u}, styles{0u};
    bool ok{true};
};

class CacheMetricsSink final : public LC3CompatCheck, public DRW_DwgMLineStylePreviewHandler {
public:
    explicit CacheMetricsSink(dwgRW& reader) : reader(reader) {}
    bool wantsDwgMLineStylePreview() const noexcept override { return true; }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t styleHandleValue,
                              const DRW_MLineStyle* style) override {
        if (++previews==1u)
            ok=ok && DwgReadObservationTestAccess::attempts(reader)==4096u
                && DwgReadObservationTestAccess::misses(reader)==1u;
        ok=ok && !pending && styleHandleValue==styleHandle;
        if (style) ++available;
        pending=true; expected=entity;
    }
    void addMLine(const DRW_MLine* value) override {
        ok=ok && pending && value && value->handle==expected;
        pending=false; ++lines;
    }
    void addMLineStyle(const DRW_MLineStyle&) override { ++styles; }
    dwgRW& reader;
    std::uint32_t expected{0u};
    unsigned previews{0u}, available{0u}, lines{0u}, styles{0u};
    bool ok{true}, pending{false};
};

class BlockAuthor final : public Author {
public:
    explicit BlockAuthor(dwgRW& writer) : Author(writer, StyleWire::HardPointer) {}
    void writeBlocks() override {
        const auto handle = writer.defineBlock("PREVIEW_BLOCK", DRW_Coord(), 0);
        if (!handle || !writer.beginBlockContent(handle) || !writer.writeMLine(&fixture)
            || !writer.endBlockContent()) wrote = false;
    }
    void writeEntities() override {
        DRW_Line line;
        line.handle = lineHandle;
        line.layer = "0";
        line.basePoint = {11, 12, 13};
        line.secPoint = {14, 15, 16};
        wrote = writer.writeLine(&line) && wrote;
    }
};

class PreviewReader final : public Reader {
public:
    unsigned previews{0}, available{0}, styles{0}, rawStyles{0}, stylePublications{0};
    bool throwPreview{false};
    std::string activeBlock, previewBlock;
    void addBlock(const DRW_Block& value) override {
        activeBlock = value.name;
        dx_iface::addBlock(value);
    }
    void endBlock() override {
        activeBlock.clear();
        dx_iface::endBlock();
    }
    void previewDwgMLineStyle(std::uint32_t entity, std::uint32_t style,
                              const DRW_MLineStyle* value) override {
        ++previews;
        previewBlock = activeBlock;
        if (value) ++available;
        if (throwPreview) throw std::runtime_error("injected preview failure");
        dx_iface::previewDwgMLineStyle(entity, style, value);
    }
    void addMLineStyle(const DRW_MLineStyle& value) override {
        ++styles; dx_iface::addMLineStyle(value);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_handle == styleHandle) ++rawStyles;
        Reader::addUnsupportedObject(value);
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (value.m_handle == styleHandle) ++stylePublications;
        Reader::addDwgFramePublication(value);
    }
    void resetObservations() {
        previews=available=styles=rawStyles=stylePublications=0u;
        lines.clear(); raw.clear(); publications.clear(); laterLines=0u; order.clear();
        activeBlock.clear(); previewBlock.clear();
    }
};

bool previewTest() {
    std::error_code error;
    const auto directory=libdxfrw_test::reserveTestScratch(
        std::filesystem::temp_directory_path(), "libdxfrw-mline-preview", error);
    if (error || directory.empty()) return false;
    struct Cleanup { std::filesystem::path p; ~Cleanup(){std::error_code e;std::filesystem::remove_all(p,e);} } cleanup{directory};
    const auto model = [](const dx_data& data) -> const DRW_MLine* {
        if (!data.mBlock) return nullptr;
        for (const auto* entity : data.mBlock->ent)
            if (entity && entity->handle == multilineHandle)
                return dynamic_cast<const DRW_MLine*>(entity);
        return nullptr;
    };
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027}) {
        PreviewReader reader;
        reader.requireDwgMLineStylePreview(true);
        for (const auto wire : {StyleWire::HardPointer, StyleWire::Absent,
                                StyleWire::WrongKind, StyleWire::SoftPointer}) {
            const auto path=directory/(std::to_string(version)+"-"+std::to_string(static_cast<int>(wire))+".dwg");
            dwgRW writer(path.string().c_str()); Author author(writer,wire);
            if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
                || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
                || !writer.write(&author,version,true) || !author.wrote) return false;
            reader.resetObservations(); dx_data data;
            if (!reader.fileImport(path.string(),&data,false) || !data.dwgReadOutcome.operationSucceeded)
                return false;
            const bool rawOnly=wire==StyleWire::SoftPointer;
            const bool available=wire==StyleWire::HardPointer;
            if (reader.previews != (rawOnly ? 0u : 1u) || reader.available != (available ? 1u : 0u)
                || reader.dwgMLineStylePreviewFailed() != !available
                || reader.styles != 1u || reader.rawStyles != 1u || reader.stylePublications != 1u
                || data.mLineStyles.size() != 1u || reader.laterLines != 1u)
                return false;
            if (rawOnly) { if (reader.raw.size()!=1u || model(data)!=nullptr
                    || reader.dwgMLineStylePreviewFailedEntity()!=multilineHandle) return false; }
            else {
                const auto* value=model(data);
                if (!value || (available && value->styleName!="STANDARD")
                    || (!available && !value->styleName.empty())) return false;
                if (!available && (reader.dwgMLineStylePreviewFailedEntity()!=multilineHandle
                    || reader.dwgMLineStylePreviewFailedStyle()!=(wire==StyleWire::Absent ? 0u : lineHandle)))
                    return false;
            }
            if (available) {
                reader.resetObservations(); reader.throwPreview=true; dx_data failed;
                if (reader.fileImport(path.string(),&failed,false)) return false;
                reader.resetObservations(); reader.throwPreview=false; dx_data retried;
                if (!reader.fileImport(path.string(),&retried,false) || reader.dwgMLineStylePreviewFailed()
                    || reader.previews!=1u || reader.available!=1u || !model(retried)
                    || model(retried)->styleName!="STANDARD") return false;
            }
        }
    }
    // Generated R2018 style controls. Both non-null element handles must
    // identify the same already-admitted LTYPE; null, wrong-kind, missing,
    // and distinct LTYPE targets remain unavailable for this profile.
    {
        const auto target=DRW::DwgLtypeContinuousHandle;
        struct Shape { std::uint32_t first, second; bool available; const char* label; };
        const Shape shapes[]={{target,target,true,"valid"},{0u,0u,false,"null"},
            {target,lineHandle,false,"wrong-kind"},{target,0xeeu,false,"missing"},
            {target,DRW::DwgLtypeByLayerHandle,false,"different"}};
        std::vector<std::string> bytes;
        for (const auto& shape:shapes) {
            const auto path=directory/(std::string("ac1032-ltype-")+shape.label+".dwg");
            dwgRW writer(path.string().c_str());
            Author author(writer,StyleWire::HardPointer,2u,2u,false,false,shape.first,shape.second);
            if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
                || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
                || !writer.write(&author,DRW::AC1032,true) || !author.wrote) return false;
            bytes.push_back(load(path)); if (bytes.back().empty()) return false;
        }
        dwgR reader((directory/"ac1032-ltype-valid.dwg").string().c_str());
        for (bool extrusion : {false,true}) {
            for (std::size_t i=0;i<bytes.size();++i) {
                SameReaderSink sink; sink.shouldThrow=false; sink.allowMissing=!shapes[i].available;
                if (shapes[i].available) sink.requiredLtype=target;
                if (!reader.readBuffer(reinterpret_cast<const std::uint8_t*>(bytes[i].data()),
                        bytes[i].size(),&sink,extrusion) || sink.previews!=1u
                    || sink.unavailable!=(shapes[i].available ? 0u : 1u)
                    || sink.mlines!=1u || sink.styles!=1u) {
                    std::cerr << "AC1032 generated LTYPE control failed: " << shapes[i].label << '\n';
                    return false;
                }
                SameReaderSink retry; retry.shouldThrow=false; retry.requiredLtype=target;
                if (!reader.readBuffer(reinterpret_cast<const std::uint8_t*>(bytes[0].data()),
                        bytes[0].size(),&retry,extrusion) || retry.previews!=1u
                    || retry.unavailable!=0u || retry.mlines!=1u || retry.styles!=1u) return false;
            }
            SameReaderSink throwing;
            if (reader.readBuffer(reinterpret_cast<const std::uint8_t*>(bytes[0].data()),
                    bytes[0].size(),&throwing,extrusion) || throwing.previews!=1u) return false;
            SameReaderSink retry; retry.shouldThrow=false; retry.requiredLtype=target;
            if (!reader.readBuffer(reinterpret_cast<const std::uint8_t*>(bytes[0].data()),
                    bytes[0].size(),&retry,extrusion) || retry.previews!=1u
                || retry.unavailable!=0u || retry.mlines!=1u || retry.styles!=1u) return false;
        }
    }
    // Selected AC1021 target CRC refusal in the actual decoded object stream.
    // This is a decoded-stream control, not an altered whole DWG page.
    {
        const auto path=directory/(std::to_string(DRW::AC1021)+"-0.dwg");
        RawStyleSink provenance; dwgR readOffsets(path.string().c_str());
        if (!readOffsets.read(&provenance,false) || provenance.entityFrames!=1u
            || provenance.styleFrames!=1u || provenance.matches!=1u) return false;
        const auto file=load(path);
        std::vector<std::uint8_t> fileBytes(file.begin(),file.end()), objects;
        Ac1021DecodedPreviewReader reader(fileBytes);
        if (!reader.decode(objects)) return false;
        reader.setStyleOffset(provenance.styleOffset);
        dwgBuffer intact(objects.data(),objects.size(),nullptr); DwgObjectFrame style;
        if (!style.readAt(intact,DRW::AC1021,provenance.styleOffset)
            || style.body()!=provenance.style.m_rawBytes || intact.getPosition()<2u) return false;
        const auto crcOffset=static_cast<std::size_t>(intact.getPosition()-2u);
        if (crcOffset>=objects.size()) return false;
        auto broken=objects; broken[crcOffset]^=1u;
        dwgBuffer crcProbe(broken.data(),broken.size(),nullptr); DwgObjectFrame damaged;
        if (damaged.readAt(crcProbe,DRW::AC1021,provenance.styleOffset)) return false;
        SameReaderSink sink; sink.shouldThrow=false; sink.allowMissing=true;
        if (!reader.dispatch(broken,provenance.entityOffset,sink) || sink.previews!=1u
            || sink.unavailable!=1u || sink.mlines!=1u || !reader.styleStillMapped()) return false;
        sink.previews=sink.unavailable=sink.mlines=sink.styles=0u; sink.allowMissing=false;
        if (!reader.dispatch(objects,provenance.entityOffset,sink) || sink.previews!=1u
            || sink.unavailable!=0u || sink.mlines!=1u || !reader.styleStillMapped()) return false;
    }
    // A named block replays its entity callbacks within the block scope.
    for (const auto version : {DRW::AC1018, DRW::AC1024, DRW::AC1027}) {
        const auto path = directory / ("block-" + std::to_string(version) + ".dwg");
        dwgRW writer(path.string().c_str()); BlockAuthor author(writer);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,version,true) || !author.wrote) return false;
        PreviewReader reader; reader.requireDwgMLineStylePreview(true); dx_data data;
        if (!reader.fileImport(path.string(),&data,false) || reader.previewBlock != "PREVIEW_BLOCK"
            || reader.previews != 1u || reader.available != 1u || reader.styles != 1u
            || reader.rawStyles != 1u || reader.stylePublications != 1u || reader.laterLines != 1u
            || reader.dwgMLineStylePreviewFailed()) return false;
        bool found = false;
        for (const auto* block : data.blocks) {
            if (!block || block->name != "PREVIEW_BLOCK") continue;
            for (const auto* entity : block->ent) {
                const auto* line = dynamic_cast<const DRW_MLine*>(entity);
                if (line && line->handle == multilineHandle && line->styleName == "STANDARD") found = true;
            }
        }
        if (!found) return false;
        reader.resetObservations(); reader.throwPreview = true; dx_data failed;
        if (reader.fileImport(path.string(),&failed,false)) return false;
        reader.resetObservations(); reader.throwPreview = false; dx_data retry;
        if (!reader.fileImport(path.string(),&retry,false) || reader.previewBlock != "PREVIEW_BLOCK"
            || reader.previews != 1u || reader.available != 1u || reader.dwgMLineStylePreviewFailed()) return false;
    }
    // Reuse the actual same library reader after a callback throws.
    for (const auto version : {DRW::AC1024, DRW::AC1027}) {
        const auto path = directory / (std::to_string(version) + "-0.dwg");
        dwgR reader(path.string().c_str()); SameReaderSink sink;
        if (reader.read(&sink, false) || sink.previews != 1u) return false;
        sink.shouldThrow = false; sink.previews = sink.mlines = sink.styles = 0u;
        if (!reader.read(&sink, false) || sink.previews != 1u || sink.mlines != 1u
            || sink.styles != 1u) return false;
    }
    // The enclosing page remains valid but the selected style frame CRC is
    // bad. The MLINE still arrives with an unavailable preview; corrected
    // bytes must succeed through the exact same library reader instance.
    for (const auto version : {DRW::AC1018, DRW::AC1024, DRW::AC1027}) {
        const auto good = directory/(std::to_string(version)+"-0.dwg");
        const auto bad = directory/("bad-style-crc-"+std::to_string(version)+".dwg");
        std::filesystem::copy_file(good,bad,std::filesystem::copy_options::overwrite_existing,error);
        std::vector<std::uint8_t> original;
        if (error || !corruptStyleCrc(bad,version,original)) return false;
        const auto badBytes=load(bad);
        if (badBytes.size()!=original.size() || badBytes == std::string(
                reinterpret_cast<const char*>(original.data()), original.size())) return false;
        dwgR reader(bad.string().c_str()); SameReaderSink sink;
        sink.shouldThrow=false; sink.allowMissing=true;
        if (reader.readBuffer(reinterpret_cast<const std::uint8_t*>(badBytes.data()),badBytes.size(),&sink,false)
            || sink.previews!=1u || sink.unavailable!=1u || sink.mlines!=1u || sink.styles!=0u) return false;
        sink.previews=sink.unavailable=sink.mlines=sink.styles=0u; sink.allowMissing=false;
        if (!reader.readBuffer(original.data(),original.size(),&sink,false)
            || sink.previews!=1u || sink.unavailable!=0u || sink.mlines!=1u || sink.styles!=1u) return false;
    }
    // Mutating the already-cached style CRC in the live decoded backing
    // must make the very next preview unavailable. Restoring it permits the
    // cached object again; the same read then exercises both quotas.
    {
        const auto path=directory/"cache-mutation.dwg";
        dwgRW writer(path.string().c_str()); BulkAuthor author(writer,3u);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)) return false;
        for (std::uint32_t i=0; i<author.count; ++i)
            if (!writer.reserveHandle(0x2000u+i)) return false;
        if (!writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
        dwgRW reader(path.string().c_str()); CacheMutationSink sink(reader);
        const bool read = reader.read(&sink,false);
        if (!read || !sink.ok || sink.previews!=3u || sink.lines!=3u || sink.styles!=1u) {
            std::cerr << "cache mutation: read=" << read << " ok=" << sink.ok
                      << " previews=" << sink.previews << " lines=" << sink.lines
                      << " styles=" << sink.styles << " crc=" << sink.crc << '\n';
            return false;
        }
        SameReaderSink retry; retry.shouldThrow=false;
        if (!reader.read(&retry,false) || retry.previews!=3u
            || retry.unavailable!=0u || retry.mlines!=3u || retry.styles!=1u) return false;
    }
    // Revalidate the enlarged (>4096-byte) frame on cache hits, CRC changes,
    // CRC-resealed source replacement and same-reader retry as for small frames.
    {
        const auto path=directory/"cache-mutation-wide.dwg";
        dwgRW writer(path.string().c_str()); BulkAuthor author(writer,3u,255u,255u,true);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)) return false;
        for (std::uint32_t i=0; i<author.count; ++i)
            if (!writer.reserveHandle(0x2000u+i)) return false;
        if (!writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
        dwgRW reader(path.string().c_str()); CacheMutationSink sink(reader,255u);
        if (!reader.read(&sink,false) || !sink.ok || sink.previews!=3u
            || sink.lines!=3u || sink.styles!=1u) return false;
        FiveElementSink retry(255,255,true);
        if (!reader.read(&retry,false) || !retry.ok || retry.previews!=3u
            || retry.available!=3u || retry.mlines!=3u || retry.styles!=1u) return false;
    }
    // The total event budget is enforced independently of the miss budget.
    // One validated style parse serves 4096 successful previews; the next
    // entity still gets a null preview and exactly one typed callback.
    {
        const auto path=directory/"cache-event-limit.dwg";
        dwgRW writer(path.string().c_str()); BulkAuthor author(writer,4097u);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)) return false;
        for (std::uint32_t i=0; i<author.count; ++i)
            if (!writer.reserveHandle(0x2000u+i)) return false;
        if (!writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
        dwgRW reader(path.string().c_str()); CacheMetricsSink sink(reader);
        if (!reader.read(&sink,false) || !sink.ok || sink.pending || sink.previews!=4097u
            || sink.available!=4096u || sink.lines!=4097u || sink.styles!=1u) return false;
        const auto good=load(directory/"cache-mutation.dwg");
        SameReaderSink retry; retry.shouldThrow=false;
        if (!reader.readBuffer(reinterpret_cast<const std::uint8_t*>(good.data()),good.size(),&retry,false)
            || retry.previews!=3u || retry.unavailable!=0u || retry.mlines!=3u || retry.styles!=1u) return false;
    }
    // Nonzero RC element counts, including 255, are admitted when the
    // referenced style has the same count; mismatches remain unavailable.
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027}) {
        for (const auto shape : {std::pair<int,int>{5,5}, {6,6}, {17,17}, {5,6}, {255,255}, {255,254}}) {
            const auto path=directory/("five-boundary-"+std::to_string(version)+"-"
                                      +std::to_string(shape.first)+"-"+std::to_string(shape.second)+".dwg");
            dwgRW writer(path.string().c_str());
            Author author(writer,StyleWire::HardPointer,static_cast<std::uint8_t>(shape.first),
                          static_cast<std::uint8_t>(shape.second));
            if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
                || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
                || !writer.write(&author,version,true) || !author.wrote) return false;
            const bool available=shape.first==shape.second;
            dwgR reader(path.string().c_str());
            for (bool extrusion : {false,true}) {
                FiveElementSink sink(shape.first,shape.second,available);
                if (!reader.read(&sink,extrusion) || !sink.ok || sink.pending
                    || sink.previews!=1u || sink.available!=(available ? 1u : 0u)
                    || sink.mlines!=1u || sink.styles!=1u) return false;
            }
            if (available) {
                FiveElementSink fail(shape.first,shape.second,true); fail.throwPreview=true;
                if (reader.read(&fail,false)) return false;
                FiveElementSink retry(shape.first,shape.second,true);
                if (!reader.read(&retry,false) || !retry.ok || retry.previews!=1u
                    || retry.available!=1u || retry.mlines!=1u || retry.styles!=1u) return false;
            }
        }
    }
    // Three five-element consumers reuse one style decode while retaining
    // per-entity ordering and ordinary style publication.
    {
        const auto path=directory/"five-cached.dwg";
        dwgRW writer(path.string().c_str()); BulkAuthor author(writer,3u,5u,5u);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)) return false;
        for (std::uint32_t i=0; i<author.count; ++i)
            if (!writer.reserveHandle(0x2000u+i)) return false;
        if (!writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
        dwgRW reader(path.string().c_str()); FiveElementSink sink(5,5,true,&reader);
        if (!reader.read(&sink,false) || !sink.ok || sink.pending || sink.previews!=3u
            || sink.available!=3u || sink.mlines!=3u || sink.styles!=1u) return false;
    }
    // The largest RC count also reuses a single style snapshot.
    {
        const auto path=directory/"max-elements-cached.dwg";
        dwgRW writer(path.string().c_str()); BulkAuthor author(writer,3u,255u,255u);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)) return false;
        for (std::uint32_t i=0; i<author.count; ++i)
            if (!writer.reserveHandle(0x2000u+i)) return false;
        if (!writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
        dwgRW reader(path.string().c_str()); FiveElementSink sink(255,255,true,&reader);
        if (!reader.read(&sink,false) || !sink.ok || sink.pending || sink.previews!=3u
            || sink.available!=3u || sink.mlines!=3u || sink.styles!=1u) return false;
    }
    // The previous 4137-byte boundary is now accepted. A style with long
    // color names exceeds the new 16 KiB frame cap and must still be refused;
    // corrected compact bytes work through the same reader.
    {
        const auto wide=directory/"max-elements-wide.dwg";
        dwgRW writer(wide.string().c_str()); Author author(writer,StyleWire::HardPointer,255u,255u,true);
        if (!writer.reserveHandle(styleHandle) || !writer.reserveHandle(dictionaryHandle)
            || !writer.reserveHandle(multilineHandle) || !writer.reserveHandle(lineHandle)
            || !writer.write(&author,DRW::AC1024,true) || !author.wrote) return false;
        dwgR reader(wide.string().c_str()); RawStyleSink raw;
        if (!reader.read(&raw,false) || raw.matches!=1u || raw.style.m_rawBytes.size()<=4096u
            || raw.style.m_rawBytes.size()>16384u) return false;
        FiveElementSink accepted(255,255,true);
        if (!reader.read(&accepted,false) || !accepted.ok || accepted.previews!=1u
            || accepted.available!=1u || accepted.mlines!=1u || accepted.styles!=1u) return false;
        const auto over=directory/"elements-255-over-cap.dwg";
        dwgRW overWriter(over.string().c_str()); Author large(overWriter,StyleWire::HardPointer,255u,255u,true,true);
        if (!overWriter.reserveHandle(styleHandle) || !overWriter.reserveHandle(dictionaryHandle)
            || !overWriter.reserveHandle(multilineHandle) || !overWriter.reserveHandle(lineHandle)
            || !overWriter.write(&large,DRW::AC1024,true) || !large.wrote) return false;
        dwgR overReader(over.string().c_str()); RawStyleSink overRaw;
        if (!overReader.read(&overRaw,false) || overRaw.matches!=1u
            || overRaw.style.m_rawBytes.size()<=16384u) return false;
        FiveElementSink refused(255,255,false);
        if (!overReader.read(&refused,false) || !refused.ok || refused.previews!=1u
            || refused.available!=0u || refused.mlines!=1u || refused.styles!=1u) return false;
        const auto good=load(directory/("five-boundary-"+std::to_string(DRW::AC1024)+"-255-255.dwg"));
        FiveElementSink retry(255,255,true);
        if (!overReader.readBuffer(reinterpret_cast<const std::uint8_t*>(good.data()),good.size(),&retry,false)
            || !retry.ok || retry.previews!=1u || retry.available!=1u || retry.mlines!=1u || retry.styles!=1u) return false;
    }
    // Exercise budget refusal and an existing cache hit through actual
    // public-adapter preview events. Counter seeding is a test-only injection:
    // the normal distinct-style and frame limits need not naturally exhaust it.
    {
        const auto path=directory/"max-elements-cached.dwg";
        dwgRW reader(path.string().c_str()); PreviewBudgetEventSink sink(reader);
        const bool result=reader.read(&sink,false);
        if (!result || !sink.ok || sink.pending || sink.requests!=3u
            || sink.previews!=3u || sink.lines!=3u || sink.styles!=1u) {
            std::cerr << "budget event: read=" << result << " ok=" << sink.ok
                      << " requests=" << sink.requests << " previews=" << sink.previews
                      << " lines=" << sink.lines << " styles=" << sink.styles << '\n';
            return false;
        }
        FiveElementSink retry(255,255,true,&reader);
        if (!reader.read(&retry,false) || !retry.ok || retry.pending || retry.previews!=3u
            || retry.available!=3u || retry.mlines!=3u || retry.styles!=1u) return false;
    }
    // Account both file-backed fallback snapshots and cache replacements,
    // retain old journal snapshots, and reset the budget on a corrected read.
    {
        if (!DwgReadObservationTestAccess::arithmeticBoundaries()) return false;
        const auto path=directory/"max-elements-cached.dwg";
        dwgRW reader(path.string().c_str());
        PreviewBudgetSink budget(reader,directory/"decoded-objects.bin");
        if (!reader.read(&budget,false) || !budget.ok || budget.pending
            || budget.previews!=3u || budget.lines!=3u || budget.styles!=1u) return false;
        FiveElementSink retry(255,255,true,&reader);
        if (!reader.read(&retry,false) || !retry.ok || retry.previews!=3u
            || retry.available!=3u || retry.mlines!=3u || retry.styles!=1u) return false;
    }
    // A selected style with a broken object CRC must not be previewed;
    // corrected bytes succeed on the exact same reader.
    for (const auto version : {DRW::AC1018, DRW::AC1024, DRW::AC1027}) {
        for (const int count : {5,255}) {
            const auto suffix=std::to_string(count)+"-"+std::to_string(count)+".dwg";
            const auto good=directory/("five-boundary-"+std::to_string(version)+"-"+suffix);
            const auto bad=directory/("style-bad-crc-"+std::to_string(version)+"-"+suffix);
            std::filesystem::copy_file(good,bad,std::filesystem::copy_options::overwrite_existing,error);
            std::vector<std::uint8_t> original;
            if (error || !corruptStyleCrc(bad,version,original)) return false;
            const auto badBytes=load(bad); dwgR reader(bad.string().c_str());
            FiveElementSink refused(count,count,false);
            if (reader.readBuffer(reinterpret_cast<const std::uint8_t*>(badBytes.data()),badBytes.size(),&refused,false)
                || !refused.ok || refused.previews!=1u || refused.available!=0u
                || refused.mlines!=1u || refused.styles!=0u) return false;
            FiveElementSink retry(count,count,true);
            if (!reader.readBuffer(original.data(),original.size(),&retry,false) || !retry.ok
                || retry.previews!=1u || retry.available!=1u || retry.mlines!=1u || retry.styles!=1u) return false;
        }
    }
    // Repeated references share a validated style snapshot; all still receive
    // their own preview event immediately before the corresponding MLINE.
    for (const auto version : {DRW::AC1021, DRW::AC1024, DRW::AC1027}) {
        const auto bulkPath=directory/("bulk-"+std::to_string(version)+".dwg");
        dwgRW bulkWriter(bulkPath.string().c_str()); BulkAuthor bulk(bulkWriter);
        if (!bulkWriter.reserveHandle(styleHandle) || !bulkWriter.reserveHandle(dictionaryHandle)) return false;
        for (std::uint32_t i=0; i<513u; ++i)
            if (!bulkWriter.reserveHandle(0x2000u+i)) return false;
        if (!bulkWriter.write(&bulk,version,true) || !bulk.wrote) return false;
        PreviewReader bounded; bounded.requireDwgMLineStylePreview(true); dx_data bulkData;
        if (!bounded.fileImport(bulkPath.string(),&bulkData,false)
            || bounded.previews!=513u || bounded.available!=513u
            || bounded.lines.size()!=513u || bounded.styles!=1u || bounded.rawStyles!=1u
            || bounded.stylePublications!=1u || bounded.dwgMLineStylePreviewFailed()) return false;
        bounded.resetObservations(); dx_data retry;
        const auto validPath=directory/(std::to_string(version)+"-0.dwg");
        if (!bounded.fileImport(validPath.string(),&retry,false) || bounded.dwgMLineStylePreviewFailed()
            || bounded.previews!=1u || bounded.available!=1u || !model(retry)
            || model(retry)->styleName!="STANDARD") return false;
    }
    std::cout << "MLINE preview valid/unavailable/wrong-kind/raw, quota, bad CRC, exception, same-adapter and same-reader retry passed\n";
    return true;
}
} // namespace mline_style_wire

namespace {
constexpr int kNoLocalRoundTripCommand = std::numeric_limits<int>::min();

int dispatchLocalRoundTripCommandGroup1(int argc, char** argv) {
    if (argc == 4 && std::string(argv[1]) == "--write-dwg-golden-control") {
        const std::string versionToken(argv[3]);
        DRW::Version version = DRW::UNKNOWNV;
        if (versionToken == "2000") version = DRW::AC1015;
        else if (versionToken == "2004") version = DRW::AC1018;
        else if (versionToken == "2007") version = DRW::AC1021;
        else if (versionToken == "2010") version = DRW::AC1024;
        else if (versionToken == "2013") version = DRW::AC1027;
        else if (versionToken == "2018") version = DRW::AC1032;
        else {
            std::cerr << "Unsupported DWG golden control version\n";
            return 2;
        }

        const std::filesystem::path outputPath(argv[2]);
        if (std::filesystem::exists(outputPath)) {
            std::cerr << "Refusing to replace an existing DWG golden control\n";
            return 2;
        }
        dwgRW writer(outputPath.string().c_str());
        bool reservedRetryHandles = true;
        for (std::uint32_t handle = 0xFB00u; handle <= 0xFB08u; ++handle)
            reservedRetryHandles = writer.reserveHandle(handle)
                && reservedRetryHandles;
        LocalDwgInterface source(&writer, version);
        if (!reservedRetryHandles || !writer.write(&source, version, true)) {
            const DRW::OperationDiagnostic diagnostic = writer.getLastDiagnostic();
            std::cerr << "DWG golden control write failed";
            if (!diagnostic.code.empty())
                std::cerr << " [" << diagnostic.code << "]";
            if (!diagnostic.message.empty())
                std::cerr << ": " << diagnostic.message;
            std::cerr << '\n';
            return 1;
        }
        if (!std::filesystem::is_regular_file(outputPath)
            || std::filesystem::file_size(outputPath) == 0u) {
            std::cerr << "DWG golden control is missing or empty\n";
            return 1;
        }
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--mline-preview-create-fixtures")
        return mline_style_wire::writePreviewCliFixtures(argv[2]) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--mline-style-preview")
        return mline_style_wire::previewTest() ? 0 : 1;
    if (argc == 2
        && std::string(argv[1]) == "--table-ac1018-extension-expect-refusal") {
        const auto path = std::filesystem::temp_directory_path()
            / "libdxfrw-table-extension-disabled-common-header.dwg";
        const std::string sentinel = "extension disabled sentinel\n";
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out << sentinel;
        }
        dx_data data;
        dwgRW output(path.string().c_str());
        TableStyleNodWholeFileAdapter producer(&output, &data, true, false, false);
        const bool reserved = output.reserveHandle(producer.kExtensionHandle);
        producer.setExtensionMode(6);
        const bool rejected = reserved && !output.write(&producer, DRW::AC1018, true);
        std::ifstream in(path, std::ios::binary);
        const std::string after((std::istreambuf_iterator<char>(in)),
                                std::istreambuf_iterator<char>());
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        const bool passed = rejected && after == sentinel
            && producer.table.handle == 0xA720u
            && producer.table.blockRecH.ref == 0u;
        std::cout << "Disabled common header TABLE extension refusal: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 3
        && std::string(argv[1]) == "--inspect-physical-table-codec") {
        return inspectPhysicalTableDirectCodec(argv[2]) ? 0 : 1;
    }
    if (argc == 4
        && std::string(argv[1])
            == "--physical-ac1018-table-body-roundtrip") {
        const bool passed = testPhysicalAc1018TableBodyWholeFileRoundTrip(
            argv[2], argv[3]);
        return passed ? 0 : 1;
    }
    if (argc == 3
        && std::string(argv[1]) == "--inspect-physical-style-eed-appid") {
        return inspectPhysicalStyleEedAppIdBinding(argv[2]) ? 0 : 1;
    }
    if (argc == 3
        && std::string(argv[1]) == "--inspect-physical-style-resource-adapter") {
        return inspectPhysicalStyleResourceAdapterBinding(argv[2]) ? 0 : 1;
    }
    if ((argc == 2 || argc == 3)
        && std::string(argv[1]) == "--tablestyle-nod-whole-file-roundtrip") {
        const bool passed = testTableStyleNodWholeFileRoundTrip(
            argc == 3 ? argv[2] : nullptr);
        std::cout << "AC1018 TABLESTYLE NOD whole-file round-trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if ((argc == 2 || argc == 3)
        && std::string(argv[1]) == "--table-ac1018-whole-file-roundtrip") {
        const bool passed = testTableStyleNodWholeFileRoundTrip(
            argc == 3 ? argv[2] : nullptr, true);
        std::cout << "AC1018 TABLE cached-geometry whole-file round-trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if ((argc == 2 || argc == 3)
        && std::string(argv[1]) == "--table-ac1018-empty-extension-roundtrip") {
        const bool passed = testTableStyleNodWholeFileRoundTrip(
            argc == 3 ? argv[2] : nullptr, true, false, true);
        std::cout << "AC1018 TABLE empty extension round-trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if ((argc == 2 || argc == 3)
        && std::string(argv[1]) == "--table-ac1018-zero-mask-extension-roundtrip") {
        const bool passed = testTableStyleNodWholeFileRoundTrip(
            argc == 3 ? argv[2] : nullptr, true, false, true, true);
        std::cout << "AC1018 TABLE zero-mask ranges with extension round-trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if ((argc == 2 || argc == 3)
        && std::string(argv[1]) == "--table-ac1018-zero-mask-scalars-extension-roundtrip") {
        const bool passed = testTableStyleNodWholeFileRoundTrip(
            argc == 3 ? argv[2] : nullptr, true, false, true, true, true);
        std::cout << "AC1018 TABLE zero-mask ranges with scalar overrides and extension round-trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if ((argc == 2 || argc == 3)
        && std::string(argv[1]) == "--table-ac1018-dbcolor-whole-file-roundtrip") {
        const bool passed = testTableStyleNodWholeFileRoundTrip(
            argc == 3 ? argv[2] : nullptr, true, true);
        std::cout << "AC1018 TABLE with DBCOLOR whole-file round-trip: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--sab21200-sat-v1-controls") {
        const bool passed = runAcisSab21200SatV1Controls();
        std::cout << "ACIS SAB 21200 to SAT v1 token controls: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 5
        && std::string(argv[1]) == "--convert-acsh-torus-source") {
        DRW::Version target = DRW::UNKNOWNV;
        const std::string version(argv[3]);
        if (version == "AC1015") target = DRW::AC1015;
        else if (version == "AC1018") target = DRW::AC1018;
        else if (version == "AC1021") target = DRW::AC1021;
        else if (version == "AC1024") target = DRW::AC1024;
        else if (version == "AC1027") target = DRW::AC1027;
        else if (version == "AC1032") target = DRW::AC1032;
        const bool passed = target != DRW::UNKNOWNV
            && writeAcshTorusSourceSat(argv[2], argv[4], target);
        std::cout << "AC1021 inline SAB to SAT v1: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--rastervariables-dwg-scalar-domain") {
        const bool passed = runRasterVariablesDwgDomainRefusal();
        std::cout << "DWG RASTERVARIABLES scalar domain: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-dwg-scalar-domain") {
        const bool passed = runWipeoutVariablesDwgDomainRefusal();
        std::cout << "DWG WIPEOUTVARIABLES scalar domain: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--dwg-ellipse-wcs-oda-source") {
        return runDwgEllipseWcsOdaSource(argv[2]) ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dwg-fixed-metadata-pointer") {
        const bool passed = runDwgFixedMetadataPointerControls(std::filesystem::temp_directory_path());
        std::cout << "DWG fixed metadata header pointer: " << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--spline-bitlong-boundary") {
        int failures = 0;
        expect(runR2013SplineBitLongBoundaryTest(),
               "synthetic AC1027 SPLINE BL fields preserve body-boundary alignment",
               failures);
        expect(runAc1024SplineVersionBoundaryTest(),
               "synthetic AC1024 SPLINE excludes R2013+ fields and preserves alignment",
               failures);
        std::cout << "SPLINE versioned BL field boundaries: "
                  << (failures == 0 ? "PASS" : "FAIL") << '\n';
        return failures == 0 ? 0 : 1;
    }
    if ((argc == 3 || argc == 4)
        && std::string(argv[1]) == "--generate-plotsettings-nod-graph") {
        DRW::Version version = DRW::AC1015;
        if (argc == 4) {
            const std::string token = argv[3];
            if (token == "AC1015") version = DRW::AC1015;
            else if (token == "AC1027") version = DRW::AC1027;
            else if (token == "AC1032") version = DRW::AC1032;
            else {
                std::cerr << "Unsupported PlotSettings graph version\n";
                return 1;
            }
        }
        return runPlotSettingsNodGraphRoundTrip(argv[2], version) ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--plotsettings-nod-graph") {
        const auto nonce = std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count());
        const auto base = std::filesystem::temp_directory_path()
            / ("libdxfrw-plotsettings-nod-graph-" + nonce);
        std::error_code ignored;
        bool passed = true;
        for (const auto& version : {
                 std::pair<const char*, DRW::Version>{"AC1015", DRW::AC1015},
                 {"AC1027", DRW::AC1027}}) {
            const std::string stem = base.string() + "-" + version.first;
            const std::array<std::tuple<const char*, bool, bool>, 3> cases{{
                {"generated", false, false},
                {"explicit", true, false},
                {"explicit-unnamed", true, true},
            }};
            for (const auto& testCase : cases) {
                const std::filesystem::path outputPath = stem + "-"
                    + std::get<0>(testCase) + ".dwg";
                passed = runPlotSettingsNodGraphRoundTrip(
                             outputPath, version.second,
                             std::get<1>(testCase), std::get<2>(testCase))
                    && passed;
                std::filesystem::remove(outputPath, ignored);
            }
        }
        std::cout << "Generated PlotSettings NOD graph round trips: "
                  << (passed ? "PASS" : "FAIL") << '\n';
        return passed ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--count-dxf-lines") {
        dxfRW reader(argv[2]);
        ReadOutcomeControl capture(nullptr, 0);
        if (!reader.read(&capture, false)) {
            std::cerr << "Could not read DXF line-count source\n";
            return 1;
        }
        std::cout << "lineCount=" << capture.lines
                  << " vportCount=" << capture.vports << '\n';
        return 0;
    }
    if (argc == 3 && std::string(argv[1]) == "--count-dwg-lines") {
        dwgRW reader(argv[2]);
        ReadOutcomeControl capture(nullptr, 0, &reader);
        const bool read = reader.read(&capture, false);
        const DwgReadObservations observations = reader.getReadObservations();
        std::cout << "readSucceeded=" << (read ? "true" : "false")
                  << " lineCount=" << capture.lines
                  << " entityParseFailures=" << reader.getEntityParseFailures()
                  << " objectParseFailures=" << reader.getObjectParseFailures()
                  << " sourceFrames=" << observations.frames.sourceFrames
                  << " publishedFrames=" << observations.frames.dispositions[
                         static_cast<std::size_t>(
                             DRW_DwgFrameDisposition::Published)]
                  << " failedFrames=" << observations.frames.dispositions[
                         static_cast<std::size_t>(
                             DRW_DwgFrameDisposition::Failed)] << '\n';
        return read ? 0 : 1;
    }
    return kNoLocalRoundTripCommand;
}

struct MalformedObjectSourceOptions {
    bool malformedBodySource = false;
    bool malformedPrologueSource = false;
    bool malformedDbColorBodySource = false;
    bool malformedXRecordBodySource = false;
    bool malformedDictionaryVarBodySource = false;
    bool malformedVbaProjectBodySource = false;
    bool malformedBlockRepresentationBodySource = false;
    bool malformedGroupBodySource = false;
    bool malformedDictionaryBodySource = false;
    bool malformedVxControlBodySource = false;
    bool malformedVxTableRecordBodySource = false;
    bool malformedTvDevicePropertiesBodySource = false;
    bool malformedPointPathBodySource = false;
    bool malformedPartialViewingIndexBodySource = false;
    bool malformedCurvePathBodySource = false;
    bool malformedPlotSettingsBodySource = false;
    bool malformedUnderlayDefinitionBodySource = false;
    bool malformedMaterialBodySource = false;
    bool malformedVisualStyleBodySource = false;
    bool malformedWipeoutVariablesBodySource = false;
    bool malformedRasterVariablesBodySource = false;
    bool malformedBackgroundSolidBodySource = false;
    bool malformedBackgroundGroundPlaneBodySource = false;
    bool malformedBackgroundGradientBodySource = false;
    bool malformedBackgroundImageBodySource = false;
    bool malformedBackgroundIblBodySource = false;
    bool malformedBackgroundSkylightHandleSource = false;
    bool malformedMotionPathBodySource = false;
    bool malformedSunStudyBodySource = false;
    bool malformedNavisworksModelDefBodySource = false;
    bool malformedSectionManagerBodySource = false;
    bool malformedSectionSettingsBodySource = false;
    bool malformedPointCloudColorMapBodySource = false;
    bool malformedPointCloudDefinitionBodySource = false;
    bool malformedPointCloudDefinitionExBodySource = false;
    bool malformedPointCloudReactorBodySource = false;
    bool malformedPointCloudReactorExBodySource = false;
    bool malformedSunBodySource = false;
    bool malformedMLeaderStyleBodySource = false;
    bool malformedSpatialFilterBodySource = false;
    bool malformedIdBufferBodySource = false;
    bool malformedLayerIndexBodySource = false;
    bool malformedSpatialIndexBodySource = false;
    bool malformedLightListBodySource = false;
    bool malformedGeoDataBodySource = false;
    bool malformedTableStyleBodySource = false;
    bool malformedFieldBodySource = false;
    bool malformedFieldListBodySource = false;
    bool malformedEvaluationGraphBodySource = false;
    bool malformedDimensionAssociationBodySource = false;
    bool malformedLayoutBodySource = false;
    bool malformedCsacDocumentOptionsBodySource = false;
    bool malformedDictionaryWithDefaultBodySource = false;
    bool malformedLayerFilterBodySource = false;
    bool malformedGeoMapImageBodySource = false;
    bool malformedProxyObjectBodySource = false;
    bool malformedRenderSettingsBodySource = false;
    int malformedRenderSettingsKind = -1;
    const char* malformedRenderSettingsObjectName = "RENDERSETTINGS";
};
}

// SPDX-License-Identifier: GPL-2.0-or-later
#include "libdxfrw.h"
#include "intern/dxfreader.h"
#include "intern/dxfwriter.h"
#include "lc3_compat_check.cpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>

namespace {
struct Capture final : LC3CompatCheck {
    void addMText(const DRW_MText& value) override {
        ++count; text = value.text; style = value.linespacingStyle;
    }
    void addAttDef(const DRW_Attdef& value) override {
        if (value.mtext) {
            ++embeddedCount; embeddedText = value.mtext->text;
            embeddedStyle = value.mtext->linespacingStyle;
            embeddedAngle = value.mtext->angle;
            embeddedDirection = value.mtext->secPoint;
            embeddedHasDirection = embeddedDirection.x != 0.0
                || embeddedDirection.y != 0.0 || embeddedDirection.z != 0.0;
        }
    }
    int count = 0;
    int embeddedCount = 0;
    std::uint16_t style = 0;
    std::uint16_t embeddedStyle = 0;
    double embeddedAngle = 0.0;
    DRW_Coord embeddedDirection;
    bool embeddedHasDirection = false;
    std::string text;
    std::string embeddedText;
};
struct Exporter final : LC3CompatCheck {
    Exporter(dxfRW& output, const std::string& content) : out(output) {
        value.text = content; value.height = 1.0; value.widthscale = 10.0;
    }
    void writeEntities() override { ok = out.writeMText(&value); }
    bool finalizeDxfWrite() override { return ok; }
    dxfRW& out;
    DRW_MText value;
    bool ok = false;
};
struct EmbeddedExporter final : LC3CompatCheck {
    EmbeddedExporter(dxfRW& output, const std::string& content) : out(output) {
        value.text = "fallback"; value.tag = "TAG"; value.prompt = "Prompt";
        value.height = 1.0; value.mtext = std::make_unique<DRW_MText>();
        value.mtext->text = content; value.mtext->height = 1.0;
        value.mtext->widthscale = 10.0;
    }
    void writeEntities() override { ok = out.writeAttdef(&value); }
    bool finalizeDxfWrite() override { return ok; }
    dxfRW& out; DRW_Attdef value; bool ok = false;
};
struct SingleLineCapture final : LC3CompatCheck {
    void addText(const DRW_Text& value) override { text = value.text; ++texts; }
    void addAttDef(const DRW_Attdef& value) override { definition = value.text; ++definitions; }
    void addInsert(const DRW_Insert& value) override {
        if (value.attlist.size() == 1u && value.attlist.front()) {
            attribute = value.attlist.front()->text; ++attributes;
        }
    }
    std::string text, definition, attribute;
    unsigned texts = 0, definitions = 0, attributes = 0;
};
struct SingleLineExporter final : LC3CompatCheck {
    explicit SingleLineExporter(dxfRW& output) : out(output) {
        text.height = definition.height = 1.0;
        definition.tag = "DEF"; definition.prompt = "Prompt";
        insert.name = "SAMPLE";
        attribute = std::make_shared<DRW_Attrib>();
        attribute->height = 1.0; attribute->tag = "ATTR";
        insert.attlist.push_back(attribute);
    }
    void setText(const std::string& value) {
        text.text = definition.text = attribute->text = value;
    }
    void writeEntities() override {
        ok = out.writeText(&text) && out.writeAttdef(&definition)
            && out.writeInsert(&insert);
    }
    bool finalizeDxfWrite() override { return ok; }
    dxfRW& out; DRW_Text text; DRW_Attdef definition; DRW_Insert insert;
    std::shared_ptr<DRW_Attrib> attribute; bool ok = false;
};
bool singleLineWire(const std::filesystem::path& path, bool binary,
                    const std::string& expected) {
    std::ifstream stream(path, std::ios::binary);
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::string type;
    unsigned count = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) type = reader->getRawValue();
        else if (code == 1 && (type == "TEXT" || type == "ATTDEF" || type == "ATTRIB")) {
            if (reader->getRawValue() != expected) return false;
            ++count;
        }
    }
    return count == 3u;
}
bool makeSource(const std::filesystem::path& path, bool binary,
                const std::string& text, const char* version) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) return false;
    if (binary) stream.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> w = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    w->setVersion(version, true);
    w->writeString(0, "SECTION"); w->writeString(2, "HEADER");
    w->writeString(9, "$ACADVER"); w->writeString(1, version);
    w->writeString(0, "ENDSEC"); w->writeString(0, "SECTION");
    w->writeString(2, "ENTITIES"); w->writeString(0, "MTEXT");
    w->writeString(100, "AcDbEntity"); w->writeString(8, "0");
    w->writeString(100, "AcDbMText"); w->writeDouble(10, 0.0);
    w->writeDouble(20, 0.0); w->writeDouble(40, 1.0);
    w->writeDouble(41, 10.0); w->writeInt16(71, 1);
    // Split immediately after a caret to exercise assembly before decoding.
    const auto split = text.find('^') + 1u;
    w->writeString(3, std::string_view(text).substr(0, split));
    w->writeString(1, std::string_view(text).substr(split));
    w->writeString(0, "ENDSEC"); w->writeString(0, "EOF");
    return !w->hasWriteError() && stream.good();
}
bool read(const std::filesystem::path& path, const std::string& expected) {
    dxfRW input(path.string().c_str()); Capture capture;
    return input.read(&capture, false) && capture.count == 1
        && capture.text == expected;
}
bool wireText(const std::filesystem::path& path, bool binary,
              const std::string& expected) {
    std::ifstream stream(path, std::ios::binary);
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> r = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::string text;
    bool inMText = false;
    int code = 0;
    while (r->readRec(&code)) {
        if (code == 0) inMText = r->getRawValue() == "MTEXT";
        else if (inMText && (code == 1 || code == 3)) {
            const auto chunk = r->getRawValue();
            if (code == 3 && !chunk.empty() && chunk.back() == '^') return false;
            text += chunk;
        }
    }
    return text == expected;
}
}

int main(int argc, char** argv) {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--output-dir"))
        return 2;
    const auto dir = argc == 3 ? std::filesystem::path(argv[2])
        : std::filesystem::temp_directory_path()
          / ("libdxfrw-mtext-caret-" + std::to_string(
              std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(dir);
    struct Cleanup { std::filesystem::path p; bool remove; ~Cleanup() {
        if (remove) { std::error_code ec; std::filesystem::remove_all(p, ec); }
    }} cleanup{dir, argc == 1};
    const std::string text = std::string(246u, 'A')
        + "\\S1^ 2;^Iitem\\P^Jline ^Z";
    for (DRW::Version version : {DRW::AC1018, DRW::AC1027}) {
      for (bool binary : {false, true}) {
        const std::string prefix = std::string(version == DRW::AC1018 ? "legacy-" : "modern-")
            + (binary ? "binary-" : "ascii-");
        const auto source = dir / (prefix + "source.dxf");
        if (!makeSource(source, binary, text,
                        version == DRW::AC1018 ? "AC1018" : "AC1027")
            || !read(source, text)) {
            std::cerr << "MTEXT source caret syntax was not preserved\n";
            return 1;
        }
        for (bool strict : {false, true}) {
            const auto target = dir / (prefix + (strict ? "strict.dxf" : "compat.dxf"));
            dxfRW output(target.string().c_str());
            if (strict) output.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
            Exporter exporter(output, text);
            if (!output.write(&exporter, version, binary) || !exporter.ok
                || !wireText(target, binary, text) || !read(target, text)) {
                std::cerr << "MTEXT caret export/readback failed binary="
                          << binary << " strict=" << strict << '\n';
                return 1;
            }
            const auto newlineTarget = dir / (prefix + (strict ? "strict-newline.dxf" : "compat-newline.dxf"));
            dxfRW newlineOutput(newlineTarget.string().c_str());
            if (strict) newlineOutput.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
            Exporter newlineExporter(newlineOutput, text + "\nnext");
            const std::string normalized = text + "\\Pnext";
            if (!newlineOutput.write(&newlineExporter, version, binary) || !newlineExporter.ok
                || !wireText(newlineTarget, binary, normalized) || !read(newlineTarget, normalized)) {
                std::cerr << "MTEXT caret/newline export failed binary=" << binary
                          << " strict=" << strict << '\n';
                return 1;
            }
        }
      }
    }
    for (bool binary : {false, true}) {
        for (bool strict : {false, true}) {
            const auto target = dir / (std::string(binary ? "embedded-binary-" : "embedded-ascii-")
                                       + (strict ? "strict.dxf" : "compat.dxf"));
            dxfRW output(target.string().c_str());
            if (strict) output.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
            EmbeddedExporter exporter(output, text);
            if (!output.write(&exporter, DRW::AC1032, binary) || !exporter.ok) {
                std::cerr << "embedded MTEXT caret export failed\n";
                return 1;
            }
            dxfRW input(target.string().c_str()); Capture capture;
            if (!input.read(&capture, false) || capture.embeddedCount != 1
                || capture.embeddedText != text) {
                std::cerr << "embedded MTEXT caret readback failed\n";
                return 1;
            }
        }
    }
    for (bool binary : {false, true}) for (bool strict : {false, true}) {
        for (bool characterLimit : {false, true}) {
            std::ostringstream bytes(std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
            writer->setVersion("AC1027", true);
            if (strict) writer->setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
            if (writer->writeUtf8MTextChunks("^I", 3, 1,
                    characterLimit ? 250u : 1u, characterLimit ? 1u : 250u)
                || !bytes.str().empty() || !writer->hasWriteError()) {
                std::cerr << "oversized MTEXT caret pair was not rejected atomically\n";
                return 1;
            }
        }
    }
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1027, DRW::AC1032}) {
      for (bool binary : {false, true}) for (const std::uint16_t style : {0u, 1u, 2u, 7u, 65535u}) {
        const auto expected = static_cast<std::uint16_t>(style == 2u ? 2u : 1u);
        const auto prefix = "spacing-" + std::to_string(static_cast<int>(version))
            + (binary ? "-binary-" : "-ascii-") + std::to_string(style);
        const auto target = dir / (prefix + ".dxf");
        dxfRW output(target.string().c_str()); Exporter exporter(output, "spacing");
        exporter.value.linespacingStyle = style;
        if (!output.write(&exporter, version, binary) || !exporter.ok
            || exporter.value.linespacingStyle != style) return 1;
        dxfRW input(target.string().c_str()); Capture capture;
        if (!input.read(&capture, false) || capture.count != 1
            || capture.style != expected) {
            std::cerr << "standalone MTEXT line spacing mismatch\n"; return 1;
        }
        if (version != DRW::AC1032) continue;
        const auto nestedTarget = dir / (prefix + "-embedded.dxf");
        dxfRW nestedOutput(nestedTarget.string().c_str());
        EmbeddedExporter nested(nestedOutput, "spacing");
        nested.value.mtext->linespacingStyle = style;
        if (!nestedOutput.write(&nested, version, binary) || !nested.ok
            || nested.value.mtext->linespacingStyle != style) return 1;
        dxfRW nestedInput(nestedTarget.string().c_str()); Capture nestedCapture;
        if (!nestedInput.read(&nestedCapture, false) || nestedCapture.embeddedCount != 1
            || nestedCapture.embeddedStyle != expected) {
            std::cerr << "embedded MTEXT line spacing mismatch\n"; return 1;
        }
      }
    }
    for (bool binary : {false, true}) {
        for (int profile = 0; profile < 4; ++profile) {
            const auto target = dir / (std::string("orientation-")
                + (binary ? "binary-" : "ascii-") + std::to_string(profile) + ".dxf");
            dxfRW output(target.string().c_str()); EmbeddedExporter exporter(output, "angle");
            auto& textValue = *exporter.value.mtext;
            textValue.angle = profile == 3 ? 30.0 + 1e-11 : 30.0;
            textValue.secPoint = profile == 0 ? DRW_Coord{0.0, 1.0, 0.0}
                : profile == 2 ? DRW_Coord{0.0, 1.0, 2.0}
                               : DRW_Coord{0.8660254037844386, 0.5, 0.0};
            const double originalAngle = textValue.angle;
            const auto originalDirection = textValue.secPoint;
            if (!output.write(&exporter, DRW::AC1032, binary) || !exporter.ok
                || textValue.angle != originalAngle || textValue.secPoint.x != originalDirection.x
                || textValue.secPoint.y != originalDirection.y
                || textValue.secPoint.z != originalDirection.z) return 1;
            dxfRW input(target.string().c_str()); Capture capture;
            if (!input.read(&capture, false) || capture.embeddedCount != 1
                || std::abs(capture.embeddedAngle - (profile == 2 ? 90.0 : originalAngle)) > 1e-10
                || capture.embeddedHasDirection != (profile == 1 || profile == 2)
                || (profile == 2 && capture.embeddedDirection.z != 2.0)) {
                std::cerr << "embedded legacy MTEXT orientation mismatch\n"; return 1;
            }
        }
    }
    // A missing HEADER must not disable text escapes or turn literal
    // identifier carets into control characters.
    {
        const auto source = dir / "headerless-caret.dxf";
        std::ofstream stream(source, std::ios::binary);
        stream << "0\nSECTION\n2\nENTITIES\n"
                  "0\nTEXT\n8\nA^IB\n10\n0\n20\n0\n40\n1\n1\nx^Iy\n"
                  "0\nTEXT\n8\n0\n10\n0\n20\n0\n40\n1\n1\nc^Md\n"
                  "0\nTEXT\n8\n0\n10\n0\n20\n0\n40\n1\n1\np^ q\n"
                  "0\nENDSEC\n0\nEOF\n";
        stream.close();
        struct HeaderlessCapture final : LC3CompatCheck {
            void addText(const DRW_Text& value) override {
                texts.push_back(value.text);
                layers.push_back(value.layer);
            }
            std::vector<std::string> texts, layers;
        } capture;
        dxfRW input(source.string().c_str());
        if (!input.read(&capture, false)
            || capture.texts != std::vector<std::string>{"x\ty", "c\rd", "p^q"}
            || capture.layers != std::vector<std::string>{"A^IB", "0", "0"}) {
            std::cerr << "headerless DXF caret decoding mismatch\n";
            return 1;
        }
    }
    const std::string semantic = "A\tB\nC\rD^I";
    for (const auto version : {DRW::AC1018, DRW::AC1027}) {
      for (bool binary : {false, true}) for (bool strict : {false, true}) {
        const auto target = dir / ("single-line-" + std::to_string(static_cast<int>(version))
            + (binary ? "-binary" : "-ascii") + (strict ? "-strict.dxf" : "-compat.dxf"));
        { std::ofstream initial(target, std::ios::binary); initial << "preserve destination"; }
        dxfRW output(target.string().c_str());
        if (strict) output.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
        SingleLineExporter exporter(output);
        exporter.setText(std::string("bad\0text", 8));
        if (output.write(&exporter, version, binary)) return 1;
        std::ifstream before(target, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(before)), {});
        if (retained != "preserve destination") return 1;
        before.close();
        exporter.setText("safe");
        exporter.definition.style = "bad\nstyle";
        if (output.write(&exporter, version, binary)) return 1;
        std::ifstream structural(target, std::ios::binary);
        const std::string stillRetained((std::istreambuf_iterator<char>(structural)), {});
        if (stillRetained != "preserve destination") return 1;
        structural.close();
        exporter.definition.style = "STANDARD";
        exporter.setText(semantic);
        if (!output.write(&exporter, version, binary) || !exporter.ok
            || !singleLineWire(target, binary, binary ? semantic : "A^IB^JC^MD^ I")) {
            std::cerr << "single-line control write/retry failed binary=" << binary
                      << " strict=" << strict << '\n';
            return 1;
        }
        dxfRW input(target.string().c_str()); SingleLineCapture capture;
        if (!input.read(&capture, false) || capture.texts != 1u
            || capture.definitions != 1u || capture.attributes != 1u
            || capture.text != semantic || capture.definition != semantic
            || capture.attribute != semantic) {
            std::cerr << "single-line control readback failed binary=" << binary
                      << " strict=" << strict << '\n';
            return 1;
        }
      }
    }
    std::cout << "MTEXT and single-line caret transport PASS\n";
}

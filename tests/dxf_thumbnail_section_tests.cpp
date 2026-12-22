// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdxfrw.h"
#include "test_scratch.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

struct ThumbnailReader final : LC3CompatCheck {
    std::vector<DRW_RawDxfSection> sections;
    void addRawDxfSection(const DRW_RawDxfSection &section) override {
        sections.push_back(section);
    }
};

static std::string contents(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

static DRW_RawDxfSection thumbnail() {
    DRW_RawDxfSection section;
    section.m_name = "THUMBNAILIMAGE";
    section.m_version = DRW::AC1027;
    section.m_groups.emplace_back(90, std::int32_t{4});
    section.m_groups.emplace_back(310, std::string("0001"));
    section.m_groups.emplace_back(310, std::string("FEFF"));
    return section;
}

int main() {
    std::error_code error;
    const auto dir = libdxfrw_test::reserveTestScratch(std::filesystem::temp_directory_path(),
                                                       "thumbnail-section", error);
    if (error || dir.empty())
        return 1;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{dir};
    const std::string path = (dir / "out.dxf").string();
    for (bool binary : {false, true}) {
        dxfRW writer(path.c_str());
        ThumbnailReader adapter;
        auto valid = thumbnail();
        std::vector<DRW_RawDxfSection> invalid;
        invalid.push_back(DRW_RawDxfSection{});
        invalid.back().m_name = "THUMBNAILIMAGE";
        auto bad = valid;
        bad.m_groups[0] = DRW_Variant(90, std::int32_t{3});
        invalid.push_back(bad);
        bad = valid;
        bad.m_groups[0] = DRW_Variant(90, std::int32_t{-1});
        invalid.push_back(bad);
        bad = valid;
        bad.m_groups.insert(bad.m_groups.begin(), DRW_Variant(310, std::string("00")));
        invalid.push_back(bad);
        bad = valid;
        bad.m_groups.emplace_back(90, std::int32_t{4});
        invalid.push_back(bad);
        bad = valid;
        bad.m_groups[1] = DRW_Variant(310, std::string("0G01"));
        invalid.push_back(bad);
        bad = valid;
        bad.m_groups[1] = DRW_Variant(310, std::string("001"));
        invalid.push_back(bad);
        bad = valid;
        bad.m_groups[1] = DRW_Variant(310, std::string(256, 'A'));
        invalid.push_back(bad);
        bad = valid;
        bad.m_groups[1] = DRW_Variant(311, std::string("0001"));
        invalid.push_back(bad);
        if (!binary) {
            bad = valid;
            bad.m_hasRawValues = true;
            bad.m_rawValues = {"3", "0001", "FEFF"};
            invalid.push_back(bad);
            bad.m_rawValues = {"4", "00", "FEFF"};
            invalid.push_back(bad);
        }
        for (const auto &section : invalid) {
            {
                std::ofstream out(path, std::ios::binary);
                out << "sentinel";
            }
            writer.setRawDxfSections({section});
            if (writer.write(&adapter, DRW::AC1027, binary) || contents(path) != "sentinel")
                return 2;
        }
        writer.setRawDxfSections({valid});
        if (!writer.write(&adapter, DRW::AC1027, binary))
            return 3;
        dxfRW reader(path.c_str());
        ThumbnailReader captured;
        if (!reader.read(&captured, false) || captured.sections.size() != 1u)
            return 4;
        const auto &groups = captured.sections.front().m_groups;
        if (groups.size() != 3u || groups[0].i_val() != 4 || groups[1].code() != 310 ||
            groups[2].code() != 310 || std::string(groups[1].c_str()) != "0001" ||
            std::string(groups[2].c_str()) != "FEFF")
            return 5;
        if (!binary) {
            std::string input = contents(path);
            const auto section = input.find("THUMBNAILIMAGE\n");
            const auto count =
                section == std::string::npos ? std::string::npos : input.find("\n    4\n", section);
            if (count == std::string::npos)
                return 9;
            input.replace(count, 7u, "\n    5\n");
            const std::string badPath = path + ".bad";
            {
                std::ofstream out(badPath, std::ios::binary);
                out << input;
            }
            dxfRW badReader(badPath.c_str());
            ThumbnailReader badCapture;
            if (!badReader.read(&badCapture, false) || badCapture.sections.size() != 1u)
                return 10;
            writer.setRawDxfSections(badCapture.sections);
            {
                std::ofstream out(path, std::ios::binary);
                out << "sentinel";
            }
            if (writer.write(&adapter, DRW::AC1027, false) || contents(path) != "sentinel")
                return 11;
        }
        // A raw input may be captured for inspection even if its byte count
        // is wrong; replay must refuse it without replacing the destination.
        auto malformed = captured.sections.front();
        malformed.m_groups[0] = DRW_Variant(90, std::int32_t{5});
        malformed.m_hasRawValues = false;
        writer.setRawDxfSections({malformed});
        {
            std::ofstream out(path, std::ios::binary);
            out << "sentinel";
        }
        if (writer.write(&adapter, DRW::AC1027, binary) || contents(path) != "sentinel")
            return 7;
        auto maximum = thumbnail();
        maximum.m_groups[0] = DRW_Variant(90, std::int32_t{127});
        maximum.m_groups.resize(1);
        maximum.m_groups.emplace_back(310, std::string(254, 'A'));
        writer.setRawDxfSections({maximum});
        if (!writer.write(&adapter, DRW::AC1027, binary))
            return 8;
        DRW_RawDxfSection empty;
        empty.m_name = "THUMBNAILIMAGE";
        empty.m_version = DRW::AC1027;
        empty.m_groups.emplace_back(90, std::int32_t{0});
        writer.setRawDxfSections({empty});
        if (!writer.write(&adapter, DRW::AC1027, binary))
            return 6;
    }
    return 0;
}

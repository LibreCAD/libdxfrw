#include <cstdint>
#include <iostream>
#include <unordered_map>
#include <vector>

#include "intern/dwgreader21.h"

namespace {

class PageMapAccess final : public dwgReader21 {
public:
    static bool parse(std::uint8_t* data, std::uint64_t size,
                      std::uint64_t expectedRecords, std::uint64_t maxPageId,
                      std::uint64_t fileSize,
                      std::unordered_map<std::uint64_t, dwgPageInfo>& pages,
                      PageMapFailure* failure) {
        return parseSectionPageMap(data, size, expectedRecords, maxPageId,
                                   fileSize, pages, failure);
    }
};

void putLe64(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    for (unsigned int shift = 0; shift < 64; shift += 8)
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
}

std::vector<std::uint8_t> makePageMapRecord(std::uint64_t pageSize) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(16u);
    putLe64(bytes, pageSize); // ODA page-map SIZE.
    putLe64(bytes, 1u); // ODA page-map ID.
    return bytes;
}

bool onlyPageSizeDiffers(const std::vector<std::uint8_t>& valid,
                         const std::vector<std::uint8_t>& malformed) {
    if (valid.size() != 16u || malformed.size() != valid.size())
        return false;
    bool changed = false;
    for (std::size_t index = 0; index < valid.size(); ++index) {
        if (valid[index] == malformed[index])
            continue;
        if (index >= 8u)
            return false;
        changed = true;
    }
    return changed;
}

bool mapHasExpectedPage(
    const std::unordered_map<std::uint64_t, dwgPageInfo>& pages) {
    const auto page = pages.find(1u);
    return pages.size() == 1u && page != pages.end()
        && page->second.Id == 1u && page->second.address == 0x480u
        && page->second.size == 0x80u;
}

} // namespace

int main() {
    constexpr std::uint64_t kFileSize = 0x500u;
    const std::vector<std::uint8_t> valid = makePageMapRecord(0x80u);
    std::vector<std::uint8_t> malformed = makePageMapRecord(0x81u);
    if (!onlyPageSizeDiffers(valid, malformed)) {
        std::cerr << "AC1021 page-map SIZE mutation changed another field\n";
        return 1;
    }

    std::unordered_map<std::uint64_t, dwgPageInfo> pages;
    dwgReader21::PageMapFailure failure = dwgReader21::PageMapFailure::None;
    std::vector<std::uint8_t> validInput = valid;
    if (!PageMapAccess::parse(validInput.data(), validInput.size(), 1u, 1u,
                              kFileSize, pages, &failure)
        || failure != dwgReader21::PageMapFailure::None
        || !mapHasExpectedPage(pages)) {
        std::cerr << "AC1021 page ending exactly at file size was refused\n";
        return 1;
    }

    failure = dwgReader21::PageMapFailure::None;
    if (PageMapAccess::parse(malformed.data(), malformed.size(), 1u, 1u,
                             kFileSize, pages, &failure)
        || failure != dwgReader21::PageMapFailure::PageRange
        || !mapHasExpectedPage(pages)) {
        std::cerr << "AC1021 page extending one byte past file size was not "
                     "refused before publication\n";
        return 1;
    }

    failure = dwgReader21::PageMapFailure::None;
    if (!PageMapAccess::parse(validInput.data(), validInput.size(), 1u, 1u,
                              kFileSize, pages, &failure)
        || failure != dwgReader21::PageMapFailure::None
        || !mapHasExpectedPage(pages)) {
        std::cerr << "AC1021 corrected page-map retry failed\n";
        return 1;
    }

    std::cout << "AC1021 page-map SIZE 0x80 accepted at file boundary; "
                 "count-preserving 0x81 mutation refused as PageRange, "
                 "prior map retained and corrected retry passed\n";
    return 0;
}

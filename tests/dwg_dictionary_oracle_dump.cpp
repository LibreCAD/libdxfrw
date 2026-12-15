// SPDX-License-Identifier: GPL-2.0-or-later
// Dump typed dictionary fields for comparison with an independent DWG reader.
#include "lc3_compat_check.cpp"
#include "libdwgr.h"

#include <iostream>
#include <map>

namespace {
class Capture final : public LC3CompatCheck {
public:
    void addDictionary(const DRW_Dictionary& value) override { save(value); }
    void addNamedObjectDictionary(const DRW_Dictionary& value) override {
        save(value);
    }

    std::map<std::uint32_t, DRW_Dictionary> dictionaries;
    bool duplicate = false;

private:
    void save(const DRW_Dictionary& value) {
        const auto inserted = dictionaries.emplace(value.handle, value);
        // Some readers deliver the root through both callbacks.
        if (!inserted.second) {
            const auto& previous = inserted.first->second;
            if (previous.parentHandle != value.parentHandle
                || previous.cloning != value.cloning
                || previous.hardOwner != value.hardOwner
                || previous.m_entries.size() != value.m_entries.size()) {
                duplicate = true;
                return;
            }
            for (std::size_t i = 0; i < value.m_entries.size(); ++i) {
                if (previous.m_entries[i].m_name != value.m_entries[i].m_name
                    || previous.m_entries[i].m_handle != value.m_entries[i].m_handle)
                    duplicate = true;
            }
        }
    }
};
}

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    Capture capture;
    dwgR reader(argv[1]);
    if (!reader.read(&capture, false) || capture.duplicate)
        return 3;
    constexpr char hex[] = "0123456789abcdef";
    for (const auto& item : capture.dictionaries) {
        const auto& dict = item.second;
        std::cout << "D " << dict.handle << ' ' << dict.parentHandle << ' '
                  << dict.cloning << ' ' << dict.hardOwner << ' '
                  << dict.m_entries.size() << '\n';
        for (const auto& entry : dict.m_entries) {
            std::cout << "E " << entry.m_handle << ' ';
            for (unsigned char byte : entry.m_name)
                std::cout << hex[byte >> 4] << hex[byte & 15];
            std::cout << '\n';
        }
    }
    return std::cout ? 0 : 4;
}

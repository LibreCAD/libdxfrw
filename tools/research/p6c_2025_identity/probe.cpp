// Selected callback correlation for a hash-bound AC1032 source; this does not
// establish native semantics, full graph closure or output eligibility.
#include "dx_iface.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Snapshot {
    unsigned tables = 0, dictionaries = 0, records = 0, rawContent = 0, rawGeometry = 0;
    std::uint32_t tableDictionary = 0, dictionaryOwner = 0, entryTarget = 0, recordOwner = 0;
    bool entriesComplete = false, rawRecord = true;
    std::uint32_t contentOwner = 0, geometryOwner = 0;
    bool contentLinksValid = false, geometryLinksValid = false;
    std::string contentClass, geometryClass;
    std::string entryName;
    std::vector<std::pair<int, std::uint32_t>> references;
};

static bool matches(const Snapshot& value) {
    return value.tables == 1 && value.dictionaries == 1 && value.records == 1
        && value.tableDictionary == 0xE61 && value.dictionaryOwner == 0xA35
        && value.entriesComplete && value.entryName == "ACAD_XREC_ROUNDTRIP"
        && value.entryTarget == 0xE62 && value.recordOwner == 0xE61 && !value.rawRecord
        && value.rawContent == 1 && value.rawGeometry == 1
        && value.contentOwner == 0xE62 && value.geometryOwner == 0xE62
        && value.contentLinksValid && value.geometryLinksValid
        && value.contentClass == "AcDbTableContent" && value.geometryClass == "AcDbTableGeometry"
        && value.references == std::vector<std::pair<int, std::uint32_t>>{{360, 0xE5F}, {361, 0xE60}};
}

class Probe final : public dx_iface {
public:
    Snapshot snapshot;
    void addTable(const DRW_Table& value) override {
        dx_iface::addTable(value);
        if (value.handle == 0xA35) {
            ++snapshot.tables;
            snapshot.tableDictionary = value.xDictHandle;
        }
    }
    void addDictionary(const DRW_Dictionary& value) override {
        dx_iface::addDictionary(value);
        if (value.handle == 0xE61) {
            ++snapshot.dictionaries;
            snapshot.dictionaryOwner = value.parentHandle;
            snapshot.entriesComplete = value.hasCompleteDwgEntries();
            if (value.m_entries.size() == 1) {
                snapshot.entryName = value.m_entries.front().m_name;
                snapshot.entryTarget = value.m_entries.front().m_handle;
            }
        }
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        dx_iface::addUnsupportedObject(value);
        if (value.m_handle == 0xE5F) {
            ++snapshot.rawContent;
            snapshot.contentOwner = value.m_parentHandle;
            snapshot.contentClass = value.m_className;
            snapshot.contentLinksValid = drwDwgCommonLinkEvidenceValidated(value.m_commonLinkEvidence);
        } else if (value.m_handle == 0xE60) {
            ++snapshot.rawGeometry;
            snapshot.geometryOwner = value.m_parentHandle;
            snapshot.geometryClass = value.m_className;
            snapshot.geometryLinksValid = drwDwgCommonLinkEvidenceValidated(value.m_commonLinkEvidence);
        }
    }
    void addXRecord(const DRW_XRecord& value) override {
        dx_iface::addXRecord(value);
        if (value.handle == 0xE62) {
            ++snapshot.records;
            snapshot.recordOwner = value.parentHandle;
            snapshot.rawRecord = value.m_rawDataValid;
            snapshot.references = value.m_handleValues;
        }
    }
};

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    auto data = std::make_unique<dx_data>();
    auto probe = std::make_unique<Probe>();
    if (!probe->fileImport(argv[1], data.get(), false) || !matches(probe->snapshot)) return 1;
    const auto original = probe->snapshot;
    for (unsigned index = 0; index < 7; ++index) {
        auto changed = original;
        switch (index) {
        case 0: ++changed.tableDictionary; break;
        case 1: ++changed.dictionaryOwner; break;
        case 2: ++changed.entryTarget; break;
        case 3: ++changed.recordOwner; break;
        case 4: ++changed.references.front().second; break;
        case 5: ++changed.contentOwner; break;
        default: changed.geometryLinksValid = false; break;
        }
        if (matches(changed)) return 1;
    }
    if (!matches(original)) return 1;
    std::cout << "AC1032_TABLE_LOCAL_GRAPH=PASS table=A35 dictionary=E61 xrecord=E62 "
                 "refs=360:E5F,361:E60 childOwners=E62 negative=7 retry=pass\n";
    return 0;
}

// SPDX-License-Identifier: GPL-2.0-or-later
#include "intern/dxfreader.h"

#include <iostream>
#include <sstream>
#include <string>

class RecordProbe : public DxfReadRecordObserver {
public:
    unsigned calls{0u};
    int code{0};
    double real{0.0};

    void observe(const DxfReadRecordView& record) noexcept override {
        ++calls;
        code = record.code;
        real = record.real;
    }
};

class ReaderProbe : public dxfReaderAscii {
public:
    using dxfReaderAscii::dxfReaderAscii;

    void replaceStream(std::istream* stream) { filestr = stream; }
    bool hasNoRecordData() const {
        return strData.empty() && rawData.empty();
    }
};

static bool run() {
    const std::string complete = "10\n1e+2\n";
    std::string truncated = complete;
    truncated.erase(truncated.size() - 2u, 1u);
    if (truncated != "10\n1e+\n")
        return false;

    std::istringstream firstInput(complete);
    ReaderProbe reader(&firstInput);
    RecordProbe observer;
    reader.exchangeRecordObserver(&observer);

    int code = 0;
    DxfReadRecordView published;
    if (!reader.readRec(&code) || code != 10
        || reader.type != dxfReader::DOUBLE || reader.getDouble() != 100.0
        || !reader.currentRecordView(published) || observer.calls != 1u
        || observer.code != 10 || observer.real != 100.0)
        return false;

    std::istringstream truncatedInput(truncated);
    reader.replaceStream(&truncatedInput);
    if (reader.readRec(&code) || reader.type != dxfReader::INVALID
        || !reader.hasNoRecordData()
        || reader.getDouble() != 0.0 || reader.currentRecordView(published)
        || observer.calls != 1u)
        return false;

    std::istringstream retryInput(complete);
    reader.replaceStream(&retryInput);
    if (!reader.readRec(&code) || code != 10
        || reader.type != dxfReader::DOUBLE || reader.getDouble() != 100.0
        || !reader.currentRecordView(published) || published.code != 10
        || observer.calls != 2u || observer.code != 10
        || observer.real != 100.0)
        return false;

    std::cout << "ASCII DXF group 10 truncated real field and retry: PASS"
              << " removedBytes=1 malformedPublished=0 retrySameReader=1\n";
    return true;
}

int main() {
    if (!run()) {
        std::cerr << "ASCII DXF group 10 truncated real field and retry: FAIL\n";
        return 1;
    }
    return 0;
}

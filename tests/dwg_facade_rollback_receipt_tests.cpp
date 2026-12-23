// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <algorithm>
#include <set>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <iterator>

namespace {
// Table receipts follow source order after their public callbacks, including
// the legacy viewport-entity control retained as a raw object.
struct TableReceiptReader final : LC3CompatCheck {
    std::set<std::uint32_t> layers;
    std::set<std::uint32_t> rawControls;
    std::set<std::uint32_t> receipts;
    std::uint64_t lastOrdinal=0;
    unsigned controls=0, layerReceipts=0, rawReceipts=0, reports=0;
    bool valid=true;
    void addLayer(const DRW_Layer& layer) override { layers.insert(layer.handle); }
    void addUnsupportedObject(const DRW_UnsupportedObject& raw) override {
        if (raw.m_recordName == DRW_UnsupportedObject::vportEntityHeaderControlRecordName())
            valid=rawControls.insert(raw.m_handle).second && valid;
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& p) override {
        if (p.m_carrier != DRW_DwgFramePublication::Carrier::Control
            && (p.m_isEntity || p.m_carrier != DRW_DwgFramePublication::Carrier::Typed)) return;
        if (!receipts.empty() && p.m_sourceMapOrdinal < lastOrdinal) valid=false;
        lastOrdinal=p.m_sourceMapOrdinal;
        valid=receipts.insert(p.m_handle).second && valid;
        if (p.m_carrier == DRW_DwgFramePublication::Carrier::Control) ++controls;
        if (p.m_recordName == "layer") {
            ++layerReceipts;
            valid=layers.count(p.m_handle)!=0u && valid;
        }
        if (p.m_recordName == DRW_UnsupportedObject::vportEntityHeaderControlRecordName()) {
            ++rawReceipts;
            valid=rawControls.count(p.m_handle)!=0u && valid;
        }
    }
    void addDwgFrameCoverageReport(const DRW_DwgFrameCoverageReport& report) override {
        ++reports;
        valid=report.m_status==DRW_DwgFrameCoverageStatus::FinalizedComplete && valid;
    }
};

bool checkTableReceiptOrder(const char* path) {
    TableReceiptReader probe;
    dwgRW input(path);
    return input.read(&probe,true) && probe.valid && probe.controls==10u
        && probe.layerReceipts>0u && probe.rawReceipts==1u
        && probe.rawControls.size()==1u && probe.reports==1u;
}

struct Writer final : LC3CompatCheck {
    explicit Writer(dwgRW& output) : output(output) {}
    void writeEntities() override {
        DRW_Line line;
        line.basePoint={1,2,0}; line.secPoint={3,4,0};
        const auto token=output.beginDwgWriteTransaction(false,true,true);
        if (!token || !output.writeLine(&line)) return;
        DRW::DwgObjectFrameReceipt frame;
        if (!output.getLastDwgObjectFrame(frame) || !frame.valid
            || frame.objectHandle!=line.handle) return;
        if (!output.rollbackDwgWriteTransaction(token)) return;
        frame={};
        if (output.getLastDwgObjectFrame(frame) || frame.valid
            || frame.objectHandle!=0 || line.handle!=0) return;
        if (!output.writeLine(&line) || !output.getLastDwgObjectFrame(frame)
            || !frame.valid || frame.objectHandle!=line.handle) return;
        valid=true;
    }
    dwgRW& output;
    bool valid=false;
};

struct Reader final : LC3CompatCheck {
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x==1 && line.basePoint.y==2
            && line.secPoint.x==3 && line.secPoint.y==4) ++count;
    }
    unsigned count=0;
};

// A class definition may be reused after CLASSES, but a new definition or
// instance cannot be added once the physical class table has been written.
struct FrozenClasses final : LC3CompatCheck {
    explicit FrozenClasses(dwgRW& output) : output(output) {}
    void writeDwgClasses() override {
        first.m_objectType=1900;
        first.m_isCustomClass=true;
        first.m_isEntity=true;
        first.m_className="AcDbLateClass";
        first.m_recordName="LATECLASS";
        first.m_hasClassDefinition=true;
        first.m_classProxyFlag=0x1234u;
        first.m_classAppName="TEST_APP";
        first.m_classWasProxy=true;
        first.m_classEntityFlagRaw=0x1F2u;
        first.m_classDwgVersion=1027;
        first.m_classMaintenanceVersion=329;
        first.m_classUnknown1=17;
        first.m_classUnknown2=23;
        registered=output.registerRawDwgObjectClass(&first);
        if (!registered) return;
        const auto token=output.beginDwgWriteTransaction(true,false,true);
        if (!token) return;
        auto instance=first;
        instance.m_handle=0xF123u;
        std::uint16_t classNumber=0;
        const bool staged=output.registerRawDwgObjectClass(&instance)
            && output.getDwgClassInstanceClass(instance.m_handle,classNumber)
            && classNumber==first.m_objectType;
        const bool rolledBack=output.rollbackDwgWriteTransaction(token);
        rollbackValid=staged && rolledBack
            && !output.getDwgClassInstanceClass(instance.m_handle,classNumber);
    }
    void writeEntities() override {
        const auto token=output.beginDwgWriteTransaction(true,false,true);
        if (!token || !registered) return;
        const bool reused=output.registerRawDwgObjectClass(&first);
        auto instance=first;
        instance.m_handle=0xF123u;
        const bool acceptedInstance=output.registerRawDwgObjectClass(&instance);
        auto other=first;
        other.m_objectType=1901;
        other.m_className="AcDbAnotherLateClass";
        other.m_recordName="ANOTHERLATECLASS";
        const bool acceptedClass=output.registerRawDwgObjectClass(&other);
        const bool rolledBack=output.rollbackDwgWriteTransaction(token);
        valid=rollbackValid && reused && !acceptedInstance && !acceptedClass && rolledBack;
    }
    dwgRW& output;
    DRW_UnsupportedObject first;
    bool registered=false, rollbackValid=false, valid=false;
};

struct ClassReader final : LC3CompatCheck {
    void addDwgClassCoverageReport(const DRW_DwgClassCoverageReport& report) override {
        for (const auto& entry : report.m_entries) {
            if (entry.m_classNumber!=1900u) continue;
            found=entry.m_className=="AcDbLateClass" && entry.m_recordName=="LATECLASS"
                && entry.m_appName=="TEST_APP" && entry.m_proxyFlag==0x1234
                && entry.m_wasAProxyFlag==1 && entry.m_entityFlagRaw==0x1F2u
                && entry.m_instanceCount==0;
            extended=entry.m_dwgVersion==1027 && entry.m_maintenanceVersion==329
                && entry.m_unknown1==17 && entry.m_unknown2==23;
        }
    }
    bool found=false, extended=false;
};

// A predeclared raw class must not retain an instance whose body cannot
// be replayed. The definition remains available for the other instances.
struct FailedRawReplay final : LC3CompatCheck {
    FailedRawReplay(dwgRW& output, DRW::Version version) : output(output) {
        raw.m_version=version;
        raw.m_objectType=1900;
        raw.m_handle=0xF902u;
        raw.m_objectSize=1;
        raw.m_isCustomClass=true;
        raw.m_className="AcDbFailedRawReplay";
        raw.m_recordName="FAILED_RAW_REPLAY";
        raw.m_rawBytes={0};
    }
    void writeDwgClasses() override {
        std::uint16_t number=0;
        registered=output.registerRawDwgObjectClass(&raw)
            && output.getDwgClassInstanceClass(raw.m_handle,number) && number==1900u;
    }
    void writeObjects() override {
        std::uint16_t number=0;
        const auto before=output.getWriteSkipCounters().rawObjectWrites;
        const bool accepted=output.writeRawDwgObject(&raw);
        valid=registered && !accepted && output.hasDwgClassDefinition(1900u)
            && !output.getDwgClassInstanceClass(raw.m_handle,number)
            && output.getWriteSkipCounters().rawObjectWrites==before+1u;
        const auto token=output.beginDwgWriteTransaction(true,false,true);
        if (!token) { valid=false; return; }
        const bool retried=output.writeRawDwgObject(&raw);
        const bool counted=output.getWriteSkipCounters().rawObjectWrites==before+2u;
        const bool rolledBack=output.rollbackDwgWriteTransaction(token);
        valid=valid && !retried && counted && rolledBack
            && output.getWriteSkipCounters().rawObjectWrites==before+1u
            && !output.getDwgClassInstanceClass(raw.m_handle,number);
    }
    dwgRW& output;
    DRW_UnsupportedObject raw;
    bool registered=false, valid=false;
};

// The standalone writer rejects unresolved EED references. Check the public
// failure and destination rollback for both application orders.
struct LayerEedWriter final : LC3CompatCheck {
    explicit LayerEedWriter(dwgRW& output) : output(output) {}
    using Values = std::vector<std::shared_ptr<DRW_Variant>>;
    static void kept(Values& data) {
        data.emplace_back(std::make_shared<DRW_Variant>(1001,"LC_KEPT"));
        data.emplace_back(std::make_shared<DRW_Variant>(1003,"KEPT_LAYER",true));
    }
    static void lost(Values& data) {
        data.emplace_back(std::make_shared<DRW_Variant>(1001,"LC_LOST"));
        data.emplace_back(std::make_shared<DRW_Variant>(1003,"NO_SUCH_LAYER",true));
    }
    void writeLayers() override {
        DRW_Layer layer; layer.name="KEPT_LAYER";
        valid=output.addLayer(&layer) && valid;
    }
    void writeAppId() override {
        for (const char* name : {"LC_KEPT","LC_LOST"}) {
            DRW_AppId app; app.name=name;
            valid=output.addAppId(&app) && valid;
        }
    }
    void writeEntities() override {
        DRW_Line line; line.secPoint={10,5,0};
        if (includeLost && lostFirst) lost(line.extData);
        kept(line.extData);
        if (includeLost && !lostFirst) lost(line.extData);
        accepted=output.writeLine(&line);
    }
    dwgRW& output;
    bool lostFirst=false, includeLost=false, valid=true, accepted=false;
};

struct LayerEedReader final : LC3CompatCheck {
    void addLine(const DRW_Line& line) override { lines.push_back(line); }
    std::vector<DRW_Line> lines;
};

// The public facade reports aggregate skips. A transaction restores those
// counters and caller state. Invalid EED still prevents file publication.
struct EedRollbackWriter final : LC3CompatCheck {
    explicit EedRollbackWriter(dwgRW& output) : output(output) {}
    void writeLayers() override {
        DRW_Layer layer;
        layer.name="KEPT_LAYER";
        valid=output.addLayer(&layer) && valid;
    }
    void writeAppId() override {
        for (const char* name : {"LC_KEPT","LC_LOST"}) {
            DRW_AppId app;
            app.name=name;
            valid=output.addAppId(&app) && valid;
        }
    }
    void writeEntities() override {
        DRW_Line rejected;
        LayerEedWriter::kept(rejected.extData);
        LayerEedWriter::lost(rejected.extData);
        const auto before=output.getWriteSkipCounters().entityWrites;
        const auto transaction=output.beginDwgWriteTransaction(true,true,true);
        if (!transaction) { valid=false; return; }
        const bool refused=!output.writeLine(&rejected);
        const bool counted=output.getWriteSkipCounters().entityWrites==before+1u;
        const bool rolledBack=output.rollbackDwgWriteTransaction(transaction);
        DRW::DwgObjectFrameReceipt frame;
        const bool hasFrame=output.getLastDwgObjectFrame(frame);
        valid=valid && refused && counted && rolledBack
            && output.getWriteSkipCounters().entityWrites==before
            && !hasFrame && !frame.valid
            && rejected.handle==0u;
        DRW_Line accepted;
        accepted.secPoint={10,5,0};
        LayerEedWriter::kept(accepted.extData);
        valid=output.writeLine(&accepted) && valid;
    }
    dwgRW& output;
    bool valid=true;
};

bool checkEedRollback(const std::filesystem::path& dir, DRW::Version version) {
    const auto path=(dir/"eed-rollback.dwg").string();
    const std::string sentinel="prior EED destination";
    { std::ofstream prior(path,std::ios::binary|std::ios::trunc); prior<<sentinel; }
    dwgRW output(path.c_str());
    EedRollbackWriter writer(output);
    if (output.write(&writer,version,false) || !writer.valid
        || output.getWriteSkipCounters().entityWrites!=0u
        || output.getLastDiagnostic().code!="dwg-entity-eed") return false;
    { std::ifstream prior(path,std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(prior),{})!=sentinel) return false; }
    LayerEedWriter retry(output);
    if (!output.write(&retry,version,false) || !retry.valid || !retry.accepted) return false;
    dwgRW input(path.c_str());
    LayerEedReader reader;
    if (!input.read(&reader,false) || reader.lines.size()!=1u) return false;
    const auto& data=reader.lines.front().extData;
    return data.size()==2u && data[0] && data[1]
        && std::string(data[0]->c_str())=="LC_KEPT"
        && std::string(data[1]->c_str())=="KEPT_LAYER" && data[1]->isLayerRef();
}

bool checkLayerEed(const std::filesystem::path& dir, DRW::Version version, bool lostFirst) {
    const auto path=(dir/"layer-eed.dwg").string();
    { std::ofstream prior(path,std::ios::binary); prior<<"prior destination"; }
    dwgRW output(path.c_str()); LayerEedWriter invalid(output);
    invalid.includeLost=true; invalid.lostFirst=lostFirst;
    if (output.write(&invalid,version,false) || !invalid.valid || invalid.accepted)
        return false;
    { std::ifstream prior(path,std::ios::binary);
      if (std::string(std::istreambuf_iterator<char>(prior),{})!="prior destination") return false; }
    LayerEedWriter valid(output);
    if (!output.write(&valid,version,false) || !valid.valid || !valid.accepted) return false;
    dwgRW input(path.c_str()); LayerEedReader reader;
    if (!input.read(&reader,false) || reader.lines.size()!=1) return false;
    const auto& data=reader.lines[0].extData;
    return data.size()==2 && data[0] && data[1]
        && std::string(data[0]->c_str())=="LC_KEPT"
        && std::string(data[1]->c_str())=="KEPT_LAYER" && data[1]->isLayerRef();
}

// The bundled safety suite also checks wide source handles. A standalone
// writer may replay an unchanged handle in its source version, but must
// refuse an unresolved reference after a version change or an edit.
struct WideEedWriter final : LC3CompatCheck {
    explicit WideEedWriter(dwgRW& output) : output(output) {}
    void writeEntities() override {
        DRW_Line line;
        line.secPoint={1,1,0};
        line.extData.emplace_back(std::make_shared<DRW_Variant>(1001,"ACAD"));
        auto layer=std::make_shared<DRW_Variant>(1003,"102030405060708",true);
        layer->setDwgRawLayerReference(UINT64_C(0x0102030405060708),DRW::AC1032);
        if (edited) layer->setLayerRefName("UNRESOLVED_LAYER");
        line.extData.emplace_back(std::move(layer));
        accepted=output.writeLine(&line);
    }
    dwgRW& output;
    bool edited=false, accepted=false;
};

bool checkWideEed(const std::filesystem::path& dir) {
    const auto path=(dir/"wide-eed.dwg").string();
    dwgRW output(path.c_str());
    const std::string sentinel="prior wide EED destination";
    for (const bool edited : {false,true}) {
        { std::ofstream prior(path,std::ios::binary|std::ios::trunc); prior<<sentinel; }
        WideEedWriter invalid(output);
        invalid.edited=edited;
        const auto target=edited ? DRW::AC1032 : DRW::AC1027;
        if (output.write(&invalid,target,false) || invalid.accepted) return false;
        std::ifstream prior(path,std::ios::binary);
        if (std::string(std::istreambuf_iterator<char>(prior),{})!=sentinel) return false;
    }
    WideEedWriter valid(output);
    if (!output.write(&valid,DRW::AC1032,false) || !valid.accepted) return false;
    dwgRW input(path.c_str()); LayerEedReader reader;
    if (!input.read(&reader,false) || reader.lines.size()!=1) return false;
    const auto& data=reader.lines.front().extData;
    return data.size()==2 && data[1] && data[1]->code()==1003
        && std::string(data[1]->c_str())=="102030405060708"
        && data[1]->canReplayDwgRawLayerReference(DRW::AC1032)
        && data[1]->rawDwgLayerReference()==UINT64_C(0x0102030405060708);
}

}

int main(int argc, char** argv) {
    if (argc==3 && std::string(argv[1])=="--table-order") {
        if (checkTableReceiptOrder(argv[2])) return 0;
        std::cerr << "TABLE receipt source order or callback delivery failed\n";
        return 1;
    }
    if (argc!=1) return 2;
    const auto dir=std::filesystem::temp_directory_path() /
        ("libdxfrw-rollback-receipt-"+std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(dir)) return 2;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path,error); }
    } cleanup{dir};
    for (const auto version : {DRW::AC1015,DRW::AC1018,DRW::AC1021,
                               DRW::AC1024,DRW::AC1027,DRW::AC1032}) {
        if (!checkEedRollback(dir,version)) {
            std::cerr<<"EED transaction rollback failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
        for (const bool lostFirst : {false,true}) {
            if (!checkLayerEed(dir,version,lostFirst)) {
                std::cerr<<"layer EED readback failed for "<<static_cast<int>(version)<<std::endl;
                return 1;
            }
        }
        const auto path=(dir/(std::to_string(static_cast<int>(version))+".dwg")).string();
        dwgRW output(path.c_str()); Writer writer(output);
        if (!output.write(&writer,version,false) || !writer.valid) {
            std::cerr<<"rollback receipt failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
        dwgRW input(path.c_str()); Reader reader;
        if (!input.read(&reader,false) || reader.count!=1) {
            std::cerr<<"rollback readback failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
        const auto frozenPath=(dir/"frozen.dwg").string();
        dwgRW frozenOutput(frozenPath.c_str()); FrozenClasses frozen(frozenOutput);
        if (!frozenOutput.write(&frozen,version,false) || !frozen.valid) {
            std::cerr<<"frozen class registration failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
        dwgRW frozenInput(frozenPath.c_str()); ClassReader classes;
        if (!frozenInput.read(&classes,false) || !classes.found
            || (version>DRW::AC1015 && !classes.extended)) {
            std::cerr<<"class metadata readback failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
        const auto rawPath=(dir/"failed-raw.dwg").string();
        dwgRW rawOutput(rawPath.c_str()); FailedRawReplay raw(rawOutput,version);
        if (!rawOutput.write(&raw,version,false) || !raw.valid) {
            std::cerr<<"raw replay rollback failed for "<<static_cast<int>(version)<<std::endl;
            return 1;
        }
    }
    if (!checkWideEed(dir)) {
        std::cerr<<"wide EED replay or refusal failed"<<std::endl;
        return 1;
    }
    return 0;
}

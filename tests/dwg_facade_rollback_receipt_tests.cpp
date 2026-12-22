// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <chrono>
#include <filesystem>
#include <iostream>

namespace {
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
}

int main() {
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
    return 0;
}

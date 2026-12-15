# P5.4 extension graph source-frame predicate traceability

## Scope and revisions

Commit `d76380465eaeccedfc34bcf33d9f5b4c27360df6` consolidates two frame checks in `validateExtensionGraphXRecordOutputReferences`; its parent is `0f030caa3f6c9aaf896fc2786b35c2070040a6a4`. This is a source-frame qualification check within the selected LayerState XRECORD route. It does not itself establish source graph closure, output, whole-file interoperability, or producer behavior.

| Parent control in `prepare_extension_object_graph_part_03.inc` | Retained helper and role at `d76380465` |
|---|---|
| Lines 91–117: `hasMatchedDictionaryFrame`, called at line 170 for an owner dictionary. | `extensionGraphStandardFrameMatches` in part 02 lines 1958–1984; the owner call at part 03 lines 118–120 passes `DICTIONARY`. |
| Lines 118–142: `hasMatchedXRecordFrame`, called at lines 160–162 for the selected root and line 165 for a current XRECORD. | The same helper receives `XRECORD` at part 03 lines 107–110 and 111–114, respectively. |

For each role, the retained helper checks: (1) a frame key consisting of the current import generation and typed object handle; (2) exactly one opaque source-frame identity and a present standard object frame for that key; (3) the role-specific raw object type, handle, and source version; (4) neither entity nor data-storage flag; (5) a matched payload, a present typed baseline, and no opaque payload; and (6) `standardDwgModelsEqual` for the original role-specific type. The LayerState traversal, owner membership checks, and evaluation order remain in their original call sites. Both removed predicate bodies match the helper after substituting the model identifier and role-specific type; the XRECORD body additionally needs whitespace normalization. The parent fragment reconstructs byte-for-byte after restoring both predicate blocks and the three calls. The preceding fragment is byte-identical to its parent before the appended helper.

Two incremental `tools/split_cpp.py` verifiers, using the original part-00 fragment as a forced include, observed 7 and 8 unchanged function bodies in parts 03 and 02 respectively. The following read-only revision comparison reproduces the predicate and whole-fragment comparisons:

```python
import subprocess

parent='d76380465^'
after='d76380465'
p2='dwg2dxf/dx_iface/prepare_extension_object_graph_part_02.inc'
p3='dwg2dxf/dx_iface/prepare_extension_object_graph_part_03.inc'
def get(rev,path):return subprocess.check_output(['git','show',rev+':'+path],text=True)
old=get(parent,p3); new=get(after,p3); before2=get(parent,p2); after2=get(after,p2)
a=old.index('                const auto hasMatchedDictionaryFrame =\n')
b=old.index('                const auto hasMatchedXRecordFrame =\n',a)
c=old.index('                const auto isSelectedLayerStateXRecord = [&]() {\n',b)
dictionary=old[a:b];xrecord=old[b:c]
marker='\nbool dx_iface::extensionGraphStandardFrameMatches(\n'; h=after2.index(marker); helper=after2[h+1:]
assert after2[:h]==before2

def lambda_body(block):
 start=block.index('                        const dx_data::StandardDwgFrameKey key{\n');end=block.index('                    };\n',start)
 return ''.join(line[20:] if line.startswith(' '*20) else line for line in block[start:end].splitlines(keepends=True))
body=helper[helper.index('    const dx_data::StandardDwgFrameKey key{\n'):helper.rindex('}\n')]
dbody=lambda_body(dictionary).replace('dictionary','object').replace('dwgObjType::DICTIONARY','objectType')
xbody=lambda_body(xrecord).replace('xrecord','object').replace('dwgObjType::XRECORD','objectType')
assert dbody==body and ''.join(xbody.split())==''.join(body.split())
oldcalls=(
'hasMatchedXRecordFrame(\n                                m_dwgLayerStateOutputSource\n                                    .layerStateRecord)',
'hasMatchedXRecordFrame(*current->second)',
'hasMatchedDictionaryFrame(*owner->second)')
newcalls=(
'extensionGraphStandardFrameMatches(\n                                data, m_dwgLayerStateOutputSource\n                                    .layerStateRecord, dwgObjType::XRECORD)',
'extensionGraphStandardFrameMatches(\n                                data, *current->second, dwgObjType::XRECORD)',
'extensionGraphStandardFrameMatches(\n                                data, *owner->second, dwgObjType::DICTIONARY)')
reverse=new
for original,replacement in zip(oldcalls,newcalls):
 assert reverse.count(replacement)==1;reverse=reverse.replace(replacement,original,1)
pos=reverse.index('                const auto isSelectedLayerStateXRecord = [&]() {\n');reverse=reverse[:pos]+dictionary+xrecord+reverse[pos:]
assert reverse==old
print('Original predicate bodies and both full fragments verified.')
```

## Focused verification and limits

In the local macOS builds made during the change, the registered `dwg2dxf_xrecord_owned_extension` and `dwg2dxf_xrecord_owned_extension_faults` CTests passed 2/2 normally and 2/2 under ASan/UBSan. The sanitizer tests took 25.44 and 15.14 seconds respectively. These are general generated extension and fault controls; they are not independent proof of the selected LayerState/SCALE graph. Their original CTest logs were later overwritten by other test runs, so those observations are recorded here from the run rather than represented as retained log artifacts. They ran on a working tree containing the change and are not exact-head hosted results.

A separate, temporary standalone control defined the existing `DxIfaceStandardDwgCaptureTestAccess` friend of `dx_data` and `dx_iface`, and linked the actual compiled adapter object. For both DICTIONARY and XRECORD it admitted a coherent synthetic frame, then independently rejected and recovered from nine alterations: missing identity, wrong type, wrong version, entity flag, data-storage flag, unmatched payload, opaque payload, missing baseline, and wrong generation-keyed handle. The unmodified control passed normally and under ASan/UBSan. It did not simulate an actual reader publication, separately mutate every predicate, validate the LayerState traversal, or qualify output.

For one isolated mutation, a copied adapter tree in `/private/tmp/pr106-extension-frame-mutant/` removed the shared raw object-type comparison. The production-linked control failed its wrong-type check independently for DICTIONARY (type 42) and XRECORD (type 79). Restoring the copied source byte-for-byte, rebuilding that adapter object, and rerunning the same control passed. No shared source or DWG parser body was mutated. This mutation proves sensitivity to that one check only; it is not independent producer evidence.

The following temporary artifacts were captured locally; paths may expire and their hashes identify exactly what was inspected:

| Artifact | SHA-256 |
|---|---|
| `/private/tmp/pr106-extension-frame-validation.log` (re-executed normal, sanitizer, mutant and restored controls) | `9880d90e7f02330f63f95989ae99d5b1b491bcc2571b5e596650f34478f69177` |
| `/private/tmp/pr106-extension-frame-mutant/mutation.diff` | `90559896594864e582d2101f6c1360b30eb7f6143c1080e2aa9c7259a943e087` |
| `/private/tmp/pr106-extension-frame-control.cpp` | `dc4798c151d68c9dd54bc6591ab7971d139479e79081f744f69a3794c6ffb492` |
| `/private/tmp/pr106-extension-frame-mutant/control` | `269d85fff698945d745909bf341898c18006661f6f097cb6b5ee44842e5fb428` |
| `/private/tmp/pr106-extension-frame-mutant/control-restored` | `72b665ce90bf0c57ee5e495788832fbc21d495d3623ae5c4c0abc17522216007` |

The exact standalone control source is included below to preserve the synthetic profiles even if `/private/tmp` is cleared. It is not a registered project test. Build it only against a matching adapter object and the matching test-support, core and candidate-support libraries; use ASan/UBSan consistently for the sanitizer case.

```cpp
#include "dx_iface.h"
#include "intern/dwgutil.h"
#include <iostream>
#include <memory>

class DxIfaceStandardDwgCaptureTestAccess {
public:
    static bool runCase(int type, const std::shared_ptr<DRW_TableEntry>& model) {
        dx_data data;
        data.sourceVersion=DRW::AC1024;
        data.importGeneration=7u;
        model->handle=0x123u;
        const dx_data::StandardDwgFrameKey key{data.importGeneration,model->handle};
        auto& frame=data.m_standardDwgObjectFrames[key];
        frame.raw.m_objectType=type;
        frame.raw.m_handle=model->handle;
        frame.raw.m_version=data.sourceVersion;
        frame.typedBaseline=model;
        frame.payloadMatched=true;
        data.m_opaqueDwgSourceFrameIdentities.insert(key);
        const auto match=[&] {return dx_iface::extensionGraphStandardFrameMatches(&data,*model,type);};
        const auto check=[&](bool ok,const char* label) {
            if (!ok) std::cerr<<"FAILED "<<label<<" type="<<type<<'\n';
            return ok;
        };
        if (!check(match(),"valid")) return false;
        data.m_opaqueDwgSourceFrameIdentities.erase(key);
        if (!check(!match(),"missing identity")) return false;
        data.m_opaqueDwgSourceFrameIdentities.insert(key);
        if (!check(match(),"identity retry")) return false;
        frame.raw.m_objectType=-1;
        if (!check(!match(),"wrong type")) return false;
        frame.raw.m_objectType=type;
        if (!check(match(),"type retry")) return false;
        frame.raw.m_version=DRW::AC1021;
        if (!check(!match(),"wrong version")) return false;
        frame.raw.m_version=data.sourceVersion;
        if (!check(match(),"version retry")) return false;
        frame.raw.m_isEntity=true;
        if (!check(!match(),"entity flag")) return false;
        frame.raw.m_isEntity=false;
        if (!check(match(),"entity retry")) return false;
        frame.raw.m_hasDataStorage=true;
        if (!check(!match(),"data-storage flag")) return false;
        frame.raw.m_hasDataStorage=false;
        if (!check(match(),"data-storage retry")) return false;
        frame.payloadMatched=false;
        if (!check(!match(),"payload unmatched")) return false;
        frame.payloadMatched=true;
        if (!check(match(),"payload retry")) return false;
        frame.opaquePayload=true;
        if (!check(!match(),"opaque payload")) return false;
        frame.opaquePayload=false;
        if (!check(match(),"opaque retry")) return false;
        frame.typedBaseline.reset();
        if (!check(!match(),"missing typed baseline")) return false;
        frame.typedBaseline=model;
        if (!check(match(),"baseline retry")) return false;
        model->handle=0x124u;
        if (!check(!match(),"missing generation-keyed handle")) return false;
        model->handle=0x123u;
        return check(match(),"handle retry");
    }
    static bool run() {
        if (!runCase(dwgObjType::DICTIONARY,std::make_shared<DRW_Dictionary>())) return false;
        if (!runCase(dwgObjType::XRECORD,std::make_shared<DRW_XRecord>())) return false;
        std::cout<<"PASS: dictionary and XRECORD frames; nine refusal/retry cases each\n";
        return true;
    }
};
int main(int argc, char** argv) {
    if (argc==2 && std::string(argv[1])=="dictionary")
        return DxIfaceStandardDwgCaptureTestAccess::runCase(dwgObjType::DICTIONARY,std::make_shared<DRW_Dictionary>())?0:1;
    if (argc==2 && std::string(argv[1])=="xrecord")
        return DxIfaceStandardDwgCaptureTestAccess::runCase(dwgObjType::XRECORD,std::make_shared<DRW_XRecord>())?0:1;
    return DxIfaceStandardDwgCaptureTestAccess::run()?0:1;
}
```

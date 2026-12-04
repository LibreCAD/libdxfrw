# AC1021 selected TABLE tail and style graph inventory

The exact AutoCAD 2007 witness in the prior 171-cell receipt is available at `/Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg` (SHA-256 `7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1`). A clean `git archive` of `29457247d3559c074eab679b0345f6f0f9d8c901` was configured and built separately from the concurrently edited candidate. An independent LibreDWG 0.14 JSON read and a read-only adapter callback probe both completed; no drawing was committed. The [machine receipt](p5-i-ac1021-table-tail-style-inventory-2026-12-03.json) records exact hashes, tree blobs, and full tabulated outputs.

For TABLE `0x2856e` and `0x2a974`, the adapter reports 9×9 and 10×9 rows/columns, respectively, and a four-bit `r2007-table-overrides` range at object-relative bits `[279994,279998)` and `[314207,314211)`. Those boundaries equal the previous ACadSharp 171-cell receipt's cell-body end and string-stream start after subtracting each recorded object start. This is a comparison to the **prior committed receipt**, not a fresh run of the old temporary instrumentation. The callback marks the ranges complete and the override masks zero; the boundary comparison alone does not independently decode the four bit values or qualify all TABLE semantics. ODA v5.4.1 §20.4.96.1 describes the versioned grid/cell bodies, table-level override flags, and subsequent block/style/value handle roles; §20.4.96 describes the anonymous `*T` block mechanism.

The peer sees layer `0xc3a8`, BLOCK_HEADERs `0x28497`/`0x2a987`, and extension dictionaries `0x2856f`/`0x2a975`. Its NOD `0xc` maps `ACAD_TABLESTYLE` to dictionary `0x6805`, with `Schedule` → `0x70e5` and `Standard` → `0x6806`; style `0x70e5` has reactors to `0x6805` and both TABLEs. The candidate callback reports `0x70e5` as each TABLE's style, while the peer JSON reports null; their reported table-value fields are 22 and 164 respectively. The candidate returns block names `*T25`/`*T26`, while the peer presents `*T` for both. These reports have **not** been independently shown to map identical physical wire positions or name representations, so they are unverified/incomparable, not proof of a format or parser defect. LibreDWG marks 23,066 and 24,994 bits unknown in the respective TABLEs. The style reactor graph is contextual evidence, not a substitute for the TABLE's physical style token.

Owners at the pinned tree: `src/intern/dwgreader.cpp` dispatches `AcDbTable` and `AcDbTableStyle`; `src/drw_entities.cpp` owns `DRW_Table::parseDwgWithR21Profile`, `readLegacyTableGrid`, `parseR2007TableCell` and `skipR2007TableOverrides`; `src/drw_objects.cpp` owns `DRW_TableStyle::parseDwg`; `dwg2dxf/dx_iface.h` owns typed TABLE retention and `writeBlocks`; `dwg2dxf/dx_iface.cpp` owns style/dependency and FIELD/FIELDLIST preflight; `src/libdxfrw.cpp` owns `dxfRW::writeTable` and `writeTableStyle`. The anonymous-block fallback is tied to those selected block records; its complete output/readback and graph closure remain open.

Strict conversion using the clean candidate exited 1 at the existing `FIELD/FIELDLIST carriers have no qualified DXF serializer` preflight and preserved an exact seeded destination. The prior General-value comparison remains unresolved. This is an inventory with a reproducible bounded comparison; it does not complete the parent P5-I gate, establish source identity fields, decode every retained tail, qualify DXF/native output, or promote support.

Reproduction: `mkdir -p /private/tmp/pr106-p5i-clean-source`; `git archive 29457247d3559c074eab679b0345f6f0f9d8c901 | tar -x -C /private/tmp/pr106-p5i-clean-source`; `cmake -S /private/tmp/pr106-p5i-clean-source -B /private/tmp/pr106-p5i-clean-build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=OFF -DLIBDXFRW_BUILD_DOC=OFF -DLIBDXFRW_BUILD_DWG2DXF=ON`; `cmake --build /private/tmp/pr106-p5i-clean-build --target dwg2dxf -j2`; compile the callback probe below with the clean include paths, `dwg2dxf/CMakeFiles/dwg2dxf.dir/dx_iface.cpp.o`, and the clean `libdxfrw.a` as done by the recorded command; run it against the named source. Separately run `dwgread -O JSON -o /private/tmp/pr106-p5i-metric-libredwg.json /Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg`, then run the comparison script with arguments `SOURCE PEER_JSON PROBE_LOG docs/research/p5-ac1021-autocad2007-table-full-cell-spans-2026-11-24.json`. The clean probe compile command was:

```sh
c++ -std=c++17 -I /private/tmp/pr106-p5i-clean-source/src -I /private/tmp/pr106-p5i-clean-source/src/intern -I /private/tmp/pr106-p5i-clean-source/dwg2dxf /private/tmp/pr106-p5i-probe.cpp /private/tmp/pr106-p5i-clean-build/dwg2dxf/CMakeFiles/dwg2dxf.dir/dx_iface.cpp.o /private/tmp/pr106-p5i-clean-build/libdxfrw.a -o /private/tmp/pr106-p5i-clean-probe
```

The preflight and destination preservation can be rechecked in isolation with:

```python
from pathlib import Path
import subprocess
out = Path('/private/tmp/pr106-p5i-clean-sentinel.dxf')
sentinel = b'p5i strict destination sentinel\x00\xff\n'
out.write_bytes(sentinel)
result = subprocess.run(['/private/tmp/pr106-p5i-clean-build/dwg2dxf/dwg2dxf',
    '/Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg', '-o', str(out),
    '-y', '-v2010'], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
assert result.returncode == 1
assert b'FIELD/FIELDLIST carriers have no qualified DXF serializer' in result.stdout
assert out.read_bytes() == sentinel
```

The exact scratch callback probe:

```cpp
#include "dx_iface.h"
#include <iostream>
class Probe final : public dx_iface {
public:
 void addTable(const DRW_Table& t) override {
   std::cout << "TABLE handle=0x" << std::hex << t.handle << " parent=0x" << t.parentHandle << " style=0x" << t.m_tableStyleHandle << std::dec << " block=" << t.name << " rows=" << t.rowcount << " columns=" << t.colcount << " semantic=" << t.m_hasSemanticContent << " complete=" << t.m_semanticContentComplete << " value_flags=" << t.m_valueFlag << " table_overrides=" << t.m_tableOverrideFlags << " border_color=" << t.m_borderColorOverrideFlags << " border_weight=" << t.m_borderLineweightOverrideFlags << " border_visibility=" << t.m_borderVisibilityOverrideFlags << " ranges=" << t.m_content.m_subrecordRanges.size() << "\n";
   for(const auto& x:t.m_content.m_subrecordRanges) std::cout << "RANGE handle=0x" << std::hex << t.handle << std::dec << " name=" << x.m_name << " start=" << x.m_startBit << " size=" << x.m_bitSize << " count=" << x.m_count << " complete=" << x.m_parseComplete << "\n";
   dx_iface::addTable(t);
 }
 void addTableStyle(const DRW_TableStyle& t) override {std::cout << "TABLESTYLE handle=0x" << std::hex << t.handle << std::dec << " name=" << t.m_name << "\n";dx_iface::addTableStyle(t);}
};
int main(int argc,char**argv){if(argc!=2)return 2;dx_data d;Probe p;bool ok=p.fileImport(argv[1],&d,false);std::cout << "IMPORT ok=" << ok << " error=" << d.dwgReadOutcome.error << " entity_failures=" << d.dwgReadOutcome.observations.entityParseFailures << " object_failures=" << d.dwgReadOutcome.observations.objectParseFailures << "\n";return ok?0:1;}
```

The exact peer/receipt comparison:

```python
import hashlib,json,re,sys
from pathlib import Path
source=Path(sys.argv[1]); peer=Path(sys.argv[2]); log=Path(sys.argv[3]); spans=Path(sys.argv[4])
assert hashlib.sha256(source.read_bytes()).hexdigest()=='7d5507da05fb70ba55875d99e676524ca2caa0ed7a5582ad130c3c06e8d925f1'
objects=json.loads(peer.read_text())['OBJECTS']; byh={o['handle'][2]:o for o in objects if 'handle' in o};assert len(byh)==len([o for o in objects if 'handle' in o])
assert byh[12]['items']['ACAD_TABLESTYLE'][-1]==0x6805
assert {k:v[-1] for k,v in byh[0x6805]['items'].items()}=={'Schedule':0x70e5,'Standard':0x6806}
assert [x[-1] for x in byh[0x70e5]['reactors']]==[0x6805,0x2856e,0x2a974]
assert [x[-1] for x in byh[0x6806]['reactors']]==[0x6805]
prior=json.loads(spans.read_text())['independentReaderTrace']['observations']['objects']; text=log.read_text();rows=[]
for h,block,xdict,rows_expected,columns in [(0x2856e,0x28497,0x2856f,9,9),(0x2a974,0x2a987,0x2a975,10,9)]:
 o=byh[h];assert o['entity']=='TABLE' and o['block_header'][-1]==block and o['layer'][-1]==0xc3a8 and o['xdicobjhandle'][-1]==xdict
 pat=rf'^TABLE handle=0x{h:x} parent=0x([0-9a-f]+) style=0x([0-9a-f]+) block=(\S+) rows=(\d+) columns=(\d+) semantic=(\d+) complete=(\d+) value_flags=(\d+) table_overrides=(\d+) border_color=(\d+) border_weight=(\d+) border_visibility=(\d+) ranges=(\d+)$'
 m=re.search(pat,text,re.M);assert m,(hex(h),'callback absent')
 assert int(m[4])==rows_expected and int(m[5])==columns
 m2=re.search(rf'^RANGE handle=0x{h:x} name=r2007-table-overrides start=(\d+) size=(\d+) count=(\d+) complete=(\d+)$',text,re.M);assert m2
 observed=next(z for z in prior if int(z['handle'],16)==h);expected_start=observed['cellBodyBitRange'][1]-observed['objectStartBit'];expected_end=observed['cellTextBitRange'][0]-observed['objectStartBit'];assert (int(m2[1]),int(m2[1])+int(m2[2]))==(expected_start,expected_end)
 row={'handle':hex(h),'candidate':{'style':hex(int(m[2],16)),'blockName':m[3],'rows':int(m[4]),'columns':int(m[5]),'valueFlag':int(m[8]),'tableOverrideBits':{'start':int(m2[1]),'length':int(m2[2]),'count':int(m2[3]),'markedComplete':bool(int(m2[4]))},'semanticCompleteReported':bool(int(m[7]))},'peer':{'blockHeader':hex(block),'blockName':byh[block]['name'],'extensionDictionary':hex(xdict),'layer':hex(o['layer'][-1]),'reportedTableStyle':hex(o['tablestyle'][-1]),'reportedValueFlag':o['flag_for_table_value'],'unknownBits':o['num_unknown_bits']},'independentCellSpanReceipt':{'objectStartBit':observed['objectStartBit'],'cellBodyEndBit':observed['cellBodyBitRange'][1],'cellTextStartBit':observed['cellTextBitRange'][0]}}
 rows.append(row)
assert len(re.findall(r'^TABLESTYLE handle=0x(?:70e5|6806) name=Standard$',text,re.M))==2
assert re.search(r'^IMPORT ok=1 error=0 entity_failures=0 object_failures=0$',text,re.M)
print(json.dumps({'tables':rows,'dictionary':'0x6805','peerReactors0x70e5':['0x6805','0x2856e','0x2a974'],'caveat':'Reported TABLE style/value fields have not been independently proven to map the same physical wire fields; do not call the differing values a wire contradiction.'},indent=2))
```

## Isolated candidate recheck

The current local parent `626cdcc1cdafdb80e09d4547b178b5ca2c6ade66` was rebuilt with clean production source files. Its TABLE callback probe and peer/previous-receipt comparison were byte-identical to the separately archived `29457247` results, and its strict conversion again refused at the FIELD/FIELDLIST preflight with the seeded sentinel intact. The current commit's exact source blobs and artifact hashes are in the machine receipt. The independent old cell-span instrumentation was not rerun; this current-candidate recheck does not resolve physical token identity or broaden the disposition.

```sh
cmake --build /private/tmp/libdxfrw-readonly-walk-build --target dwg2dxf -j2
c++ -std=c++17 -I src -I src/intern -I dwg2dxf /private/tmp/pr106-p5i-probe.cpp /private/tmp/libdxfrw-readonly-walk-build/dwg2dxf/CMakeFiles/dwg2dxf.dir/dx_iface.cpp.o /private/tmp/libdxfrw-readonly-walk-build/libdxfrw.a -o /private/tmp/pr106-p5i-current-probe
/private/tmp/pr106-p5i-current-probe /Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg > /private/tmp/pr106-p5i-current-probe.log 2> /private/tmp/pr106-p5i-current-probe.stderr
python3 -B /private/tmp/pr106-p5i-compare.py /Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg /private/tmp/pr106-p5i-metric-libredwg.json /private/tmp/pr106-p5i-current-probe.log docs/research/p5-ac1021-autocad2007-table-full-cell-spans-2026-11-24.json > /private/tmp/pr106-p5i-current-comparison.json
cmp /private/tmp/pr106-p5i-current-probe.log /private/tmp/pr106-p5i-clean-probe.log
cmp /private/tmp/pr106-p5i-current-comparison.json /private/tmp/pr106-p5i-comparison.json
```

For the current strict check, use the same sentinel Python shown above with `/private/tmp/libdxfrw-readonly-walk-build/dwg2dxf/dwg2dxf` as the executable and `/private/tmp/pr106-p5i-current-sentinel.dxf` as the output; exit 1, the FIELD/FIELDLIST diagnostic and exact bytes were asserted. Machine receipt SHA-256: `643982921303e3e03be66de9c82b3042baa9fe03f2c8645bea0e4d9c58d4e262`.

## Primary worktree recheck

The primary checkout at `21e0e290f1222e49167ea9fb6a8ac43c2ce28c06` contains uncommitted changes, so the exact `git hash-object` IDs for the working source files—not HEAD alone—are recorded in `currentWorktreeRecheck` in the machine receipt. A fresh build from this worktree succeeded with AppleClang 21.0.0.21000334. The same two-TABLE probe and LibreDWG/prior-span comparison were byte-identical to the isolated clean probe and comparison. Strict conversion again exited 1 at the FIELD/FIELDLIST serializer preflight and preserved the newly seeded destination byte for byte.

Reproduction from the primary worktree:

```sh
cmake -S . -B /private/tmp/libdxfrw-current-plan-audit-build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=OFF -DLIBDXFRW_BUILD_DOC=OFF -DLIBDXFRW_BUILD_DWG2DXF=ON -DLIBDXFRW_INSTALL_DEV=OFF
cmake --build /private/tmp/libdxfrw-current-plan-audit-build --target dwg2dxf -j2
c++ -std=c++17 -I src -I src/intern -I dwg2dxf /private/tmp/pr106-p5i-probe.cpp /private/tmp/libdxfrw-current-plan-audit-build/dwg2dxf/CMakeFiles/dwg2dxf.dir/dx_iface.cpp.o /private/tmp/libdxfrw-current-plan-audit-build/libdxfrw.a -o /private/tmp/libdxfrw-current-plan-audit-build/p5i-probe
/private/tmp/libdxfrw-current-plan-audit-build/p5i-probe /Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg > /private/tmp/libdxfrw-current-plan-audit-build/p5i-current-probe.log 2> /private/tmp/libdxfrw-current-plan-audit-build/p5i-current-probe.stderr
python3 -B /private/tmp/pr106-p5i-compare.py /Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg /private/tmp/pr106-p5i-metric-libredwg.json /private/tmp/libdxfrw-current-plan-audit-build/p5i-current-probe.log docs/research/p5-ac1021-autocad2007-table-full-cell-spans-2026-11-24.json > /private/tmp/libdxfrw-current-plan-audit-build/p5i-current-comparison.json
```

The strict sentinel command is the earlier Python control with `/private/tmp/libdxfrw-current-plan-audit-build/dwg2dxf/dwg2dxf` as the executable and `/private/tmp/libdxfrw-current-plan-audit-build/p5i-current-sentinel.dxf` as the destination. Current worktree artifact hashes and source blob IDs are in the machine receipt.

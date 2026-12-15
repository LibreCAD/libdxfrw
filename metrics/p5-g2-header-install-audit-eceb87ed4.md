# G2 installed and private headers at eceb87ed4

Source snapshot: `eceb87ed458f9fe20dc5a62ec5c7b545286864f4`, extracted using `git archive`. Compared with `c21bbd776cf309a1d00de9ba7363516f8c86f368`, the changes are two metrics documents and `source-release-files.am` / `source-release-files.txt`; `src/`, CMake package/build inputs, Automake installed-header list and the checker are unchanged. The CMake smoke below thus uses identical relevant inputs, but does not test the changed Automake release inventory.

`python3 /private/tmp/pr106-g2-eceb87ed/inventory.py > /private/tmp/pr106-g2-eceb87ed/header-inventory.tsv` classified all 140 source `.h` files: 22 public installed, four transitive installed and 114 private. The CMake and Automake installed-header sets match. Zero non-exempt files exceed 3,000 physical lines; the maxima are 2,537 public (`src/libdxfrw.h`), 440 transitive (`src/intern/dwgutil.h`) and 2,777 private (`src/intern/dwgreader.h`). Four private tables are over cap and are explicitly exempt data tables in the P2 plan: `drw_cptable932.h` 7,812, `drw_cptable936.h` 21,944, `drw_cptable949.h` 17,200, and `drw_cptable950.h` 18,751. Their generator provenance is not established here. The generated `drw_symbol_casefold_data.h` is 1,603 lines; the generated `drw_cptable_iso8859_4.h` is 30 lines; neither exceeds the cap. The TSV records every filename, count and classification.

Commands (local macOS, default static library, C++17):

```sh
git archive eceb87ed458f9fe20dc5a62ec5c7b545286864f4 | tar -x -C /private/tmp/pr106-g2-eceb87ed/source
cmake -S /private/tmp/pr106-g2-eceb87ed/source -B /private/tmp/pr106-g2-eceb87ed/build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release -DLIBDXFRW_BUILD_TESTS=OFF -DLIBDXFRW_BUILD_DWG2DXF=OFF -DCMAKE_INSTALL_PREFIX=/private/tmp/pr106-g2-eceb87ed/prefix
cmake --build /private/tmp/pr106-g2-eceb87ed/build -j 2
cmake --install /private/tmp/pr106-g2-eceb87ed/build
python3 /private/tmp/pr106-g2-eceb87ed/installed-check.py > /private/tmp/pr106-g2-eceb87ed/installed-headers.log
python3 /private/tmp/pr106-g2-eceb87ed/source/tools/check_staged_package.py --prefix /private/tmp/pr106-g2-eceb87ed/prefix --install-manifest /private/tmp/pr106-g2-eceb87ed/build/install_manifest.txt --relocation-smoke
```

All commands passed. `installed-check.py` confirmed exactly 26 installed headers and byte equality to the pinned source, including both umbrellas and all nine split fragments. The staged checker compiled its header entry points, validated the install manifest and license, and exercised archive-bound pkg-config and CMake CONFIG/MODULE consumers before and after copying the prefix to a path containing spaces. See `configure.log`, `build.log`, `install.log`, `installed-headers.log` and `relocation.log` under `/private/tmp/pr106-g2-eceb87ed/`. CLI and tests were disabled for this library-package smoke. It does not establish Windows, shared-library, Autotools-build or cross-compiler ABI behavior.

## Complete source-header inventory

Counts below are newline counts in the archived source. The installed categories are the public CMake list and the transitive CMake list, checked against `library_include_HEADERS` and `nobase_library_include_HEADERS` in `src/source-files.am`. The four marked P2 exceptions are private codepage data tables; all remaining headers are subject to the 3,000-line cap. The count script and its raw output are retained at the scratch paths above.

```text
237	private	none	src/acis/drw_acis_detail.h
2224	public-installed	none	src/drw_acis.h
1292	public-installed	none	src/drw_base.h
59	public-installed	none	src/drw_classes.h
324	public-installed	none	src/drw_datastorage.h
47	public-installed	none	src/drw_dwg_physical_source.h
8	public-installed	none	src/drw_dxf_capabilities.h
63	public-installed	none	src/drw_dxf_extrusion.h
60	public-installed	none	src/drw_entities.h
2099	public-installed	none	src/drw_entities_part_1.h
2136	public-installed	none	src/drw_entities_part_2.h
2071	public-installed	none	src/drw_entities_part_3.h
700	public-installed	none	src/drw_header.h
2042	public-installed	none	src/drw_interface.h
81	public-installed	none	src/drw_objects.h
2408	public-installed	none	src/drw_objects_part_1.h
1269	public-installed	none	src/drw_objects_part_2.h
1310	public-installed	none	src/drw_objects_part_2b.h
1288	public-installed	none	src/drw_objects_part_3.h
1279	public-installed	none	src/drw_objects_part_3b.h
2304	public-installed	none	src/drw_objects_part_4.h
177	private	none	src/dwg/libdwgr_detail.h
1341	private	none	src/dxf/libdxfrw_detail.h
483	private	none	src/entities/drw_entities_detail.h
1149	private	none	src/entities/drw_entities_surfaces_detail.h
6	private	none	src/entities/drw_entities_table_detail.h
1603	private	none	src/entities/drw_entities_table_detail_a.h
1560	private	none	src/entities/drw_entities_table_detail_b.h
314	private	none	src/entities/drw_entities_table_detail_decl.h
191	private	none	src/handle_allocator.h
31	private	none	src/header/drw_header_detail.h
7812	private	codepage-data-table-exemption	src/intern/drw_cptable932.h
21944	private	codepage-data-table-exemption	src/intern/drw_cptable936.h
17200	private	codepage-data-table-exemption	src/intern/drw_cptable949.h
18751	private	codepage-data-table-exemption	src/intern/drw_cptable950.h
30	private	none	src/intern/drw_cptable_iso8859_4.h
1631	private	none	src/intern/drw_cptables.h
168	private	none	src/intern/drw_dbg.h
84	private	none	src/intern/drw_dimvar_migration.h
192	private	none	src/intern/drw_reserve.h
1603	private	none	src/intern/drw_symbol_casefold_data.h
286	private	none	src/intern/drw_textcodec.h
41	private	none	src/intern/drw_utf8_scalar.h
78	private	none	src/intern/dwg_ac1024_ltype_control_wire.h
371	private	none	src/intern/dwg_ac1024_ltype_member_wire.h
78	private	none	src/intern/dwg_ac1024_oda_line_source.h
82	private	none	src/intern/dwg_ac1024_planar_line_wire.h
32	private	none	src/intern/dwg_ac1024_space_block_wire.h
88	private	none	src/intern/dwg_appdata.h
157	private	none	src/intern/dwg_body.h
87	private	none	src/intern/dwg_default_material.h
104	private	none	src/intern/dwg_dxf_output_transaction.h
59	transitive-installed	none	src/intern/dwg_fixed_handles.h
69	private	none	src/intern/dwg_header_time.h
103	private	none	src/intern/dwg_table_model.h
38	private	none	src/intern/dwg_tablecontent.h
89	private	none	src/intern/dwg_verified_line_layer_source.h
52	private	none	src/intern/dwg_wire_bits.h
218	private	none	src/intern/dwg_xrecord_verified_source.h
281	private	none	src/intern/dwgappinfo.h
287	private	none	src/intern/dwgbuffer.h
408	transitive-installed	none	src/intern/dwgbufferw.h
24	private	none	src/intern/dwghatchboundary.h
200	private	none	src/intern/dwgheadersection.h
56	private	none	src/intern/dwgobjectframe.h
2777	private	none	src/intern/dwgreader.h
49	private	none	src/intern/dwgreader15.h
131	private	none	src/intern/dwgreader18.h
94	private	none	src/intern/dwgreader21.h
36	private	none	src/intern/dwgreader24.h
36	private	none	src/intern/dwgreader27.h
34	private	none	src/intern/dwgreader32.h
184	private	none	src/intern/dwgreaderR11.h
50	private	none	src/intern/dwgreaderR1_40.h
156	private	none	src/intern/dwgreader_detail.h
315	transitive-installed	none	src/intern/dwgsafety.h
18	private	none	src/intern/dwgsortentsdiagnostic.h
106	private	none	src/intern/dwgtemplate.h
440	transitive-installed	none	src/intern/dwgutil.h
174	private	none	src/intern/dwgvaluekind.h
2325	private	none	src/intern/dwgwriter.h
1043	private	none	src/intern/dwgwriter15.h
273	private	none	src/intern/dwgwriter15_detail.h
78	private	none	src/intern/dwgwriter18.h
47	private	none	src/intern/dwgwriter21.h
70	private	none	src/intern/dwgwriter24.h
47	private	none	src/intern/dwgwriter27.h
38	private	none	src/intern/dwgwriter32.h
91	private	none	src/intern/dwgwriter_helpers.h
212	private	none	src/intern/dwgwriterlayoutvalidation.h
252	private	none	src/intern/dx_ac1027_material_wire.h
141	private	none	src/intern/dx_ac1027_plotstyle_wire.h
444	private	none	src/intern/dx_raster_dwg_wire.h
29	private	none	src/intern/dxf_ac1027_bound_layer.h
48	private	none	src/intern/dxf_hex.h
444	private	none	src/intern/dxf_raster_output.h
189	private	none	src/intern/dxf_source_continuous_transaction.h
1192	private	none	src/intern/dxf_staged_output.h
89	private	none	src/intern/dxf_symbol_name_key.h
343	private	none	src/intern/dxf_symbol_output.h
266	private	none	src/intern/dxfattdef.h
66	private	none	src/intern/dxfblock.h
25	private	none	src/intern/dxfblockchildren.h
104	private	none	src/intern/dxfblockdelivery.h
166	private	none	src/intern/dxfblockrecord.h
201	private	none	src/intern/dxfcode.h
178	private	none	src/intern/dxfcompound.h
63	private	none	src/intern/dxfentitiesauth.h
231	private	none	src/intern/dxfentitiesdelivery.h
27	private	none	src/intern/dxfentitiessource.h
384	private	none	src/intern/dxffield.h
194	private	none	src/intern/dxfidentitysource.h
50	private	none	src/intern/dxflayout.h
621	private	none	src/intern/dxfmaterial.h
93	private	none	src/intern/dxfmleadercolor.h
198	private	none	src/intern/dxfnumber.h
72	private	none	src/intern/dxfobjectphysicalsource.h
93	private	none	src/intern/dxfparserlimits.h
111	private	none	src/intern/dxfphysicalentities.h
1041	private	none	src/intern/dxfreader.h
141	private	none	src/intern/dxfrenderingsource.h
241	private	none	src/intern/dxfrendersettings.h
38	private	none	src/intern/dxfstylefont.h
128	private	none	src/intern/dxftable.h
25	private	none	src/intern/dxftablecapacity.h
358	private	none	src/intern/dxftablecontent.h
29	private	none	src/intern/dxftablereferences.h
104	private	none	src/intern/dxftransparency.h
35	private	none	src/intern/dxfvalue.h
66	private	none	src/intern/dxfviewucs.h
237	private	none	src/intern/dxfwholesource.h
443	private	none	src/intern/dxfwriter.h
83	private	none	src/intern/operation_error_mapping.h
150	private	none	src/intern/proxygraphicdecoder.h
93	private	none	src/intern/rscodec.h
23	private	none	src/intern/sabheader.h
1301	public-installed	none	src/libdwgr.h
2537	public-installed	none	src/libdxfrw.h
25	private	none	src/main_doc.h
536	private	none	src/objects/drw_objects_detail.h
SUMMARY headers=140 public=22 transitive=4 private=114 exemptions=4 overcap_nonexempt=0
MAX public-installed ('src/libdxfrw.h', 2537, 'public-installed', 'none')
MAX transitive-installed ('src/intern/dwgutil.h', 440, 'transitive-installed', 'none')
MAX private ('src/intern/dwgreader.h', 2777, 'private', 'none')

```

The inventory script used for the table is included here so that the audit can be repeated without the temporary copy:

```python
from pathlib import Path
import re
root = Path('/private/tmp/pr106-g2-eceb87ed/source')
text = (root/'libdxfrw_sources.cmake').read_text()
public_block = text.split('set(LIBDXFRW_PUBLIC_HEADERS\n', 1)[1].split('\n)', 1)[0]
public = set(re.findall(r'\$\{CMAKE_CURRENT_LIST_DIR\}/(src/[^"\n]+\.h)', public_block))
cmake = (root/'CMakeLists.txt').read_text()
trans_block = cmake.split('set(libdxfrw_transitive_hdrs\n', 1)[1].split('\n)', 1)[0]
transitive = set(re.findall(r'src/[^\s]+\.h', trans_block))
am = (root/'src/source-files.am').read_text()
def am_set(var):
    block = am.split(var + ' = \\\n', 1)[1].split('\n' + ('nobase_library_include_HEADERS' if var == 'library_include_HEADERS' else 'dist_noinst_HEADERS'), 1)[0]
    return {'src/' + v for v in re.findall(r'(?:intern/)?[A-Za-z0-9_]+\.h', block)}
assert public == am_set('library_include_HEADERS')
assert transitive == am_set('nobase_library_include_HEADERS')
headers = sorted(root.glob('src/**/*.h'))
exceptions = {'src/intern/drw_cptable932.h', 'src/intern/drw_cptable936.h', 'src/intern/drw_cptable949.h', 'src/intern/drw_cptable950.h'}
rows=[]
for f in headers:
    name=f.relative_to(root).as_posix()
    count=f.read_bytes().count(b'\n')
    kind = 'public-installed' if name in public else 'transitive-installed' if name in transitive else 'private'
    exemption = 'codepage-data-table-exemption' if name in exceptions else 'none'
    rows.append((name,count,kind,exemption))
    print(f'{count}\t{kind}\t{exemption}\t{name}')
assert len(public)==22 and len(transitive)==4
assert exceptions <= {r[0] for r in rows}
assert all(n<=3000 or e!='none' for _,n,_,e in rows)
print('SUMMARY headers=%d public=%d transitive=%d private=%d exemptions=%d overcap_nonexempt=%d' % (len(rows),len(public),len(transitive),len(rows)-len(public)-len(transitive),len(exceptions),sum(n>3000 and e=='none' for _,n,_,e in rows)))
for category in ['public-installed','transitive-installed','private']:
    group=[r for r in rows if r[2]==category and r[3]=='none']
    print('MAX',category,max(group,key=lambda r:r[1]))
```

The installed-header byte/set comparison was:

```python
from pathlib import Path
import hashlib
root=Path('/private/tmp/pr106-g2-eceb87ed/source')
installed=Path('/private/tmp/pr106-g2-eceb87ed/prefix/include/libdxfrw')
rows=[line.split('\t') for line in Path('/private/tmp/pr106-g2-eceb87ed/header-inventory.tsv').read_text().splitlines() if '\t' in line]
expected={name.removeprefix('src/'):root/name for count,kind,exception,name in rows if kind in {'public-installed','transitive-installed'}}
actual={p.relative_to(installed).as_posix():p for p in installed.rglob('*.h')}
assert set(expected)==set(actual), (set(expected)-set(actual),set(actual)-set(expected))
for name in sorted(expected):
    assert expected[name].read_bytes()==actual[name].read_bytes(),name
    print(hashlib.sha256(actual[name].read_bytes()).hexdigest(), name)
print('PASS: 26 installed headers match exact source bytes, no extras')

```

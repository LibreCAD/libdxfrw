from pathlib import Path
import hashlib,subprocess,sys,tempfile
root=Path(__file__).resolve().parent;repo=Path('/private/tmp/libdxfrw-text-appearance-implementation')
field=root/'field_verify.py';table=root/'table_verify.py';metric=Path('/Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg');dwg=Path('/Users/dli/dev/ACadSharp/samples/sample_AC1032.dwg');dxf=Path('/Users/dli/dev/ACadSharp/samples/sample_AC1032_ascii.dxf')
def check(label,args,out,needle):
 out.write_bytes(b'REVALIDATION_SENTINEL\n');p=subprocess.run(args,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
 if p.returncode==0 or out.read_bytes()!=b'REVALIDATION_SENTINEL\n' or needle not in p.stderr:raise RuntimeError(label+' guard failed: '+p.stderr[-400:])
 print(label,'rejected, destination preserved')
with tempfile.TemporaryDirectory(prefix='text-color-negative-',dir=root) as td:
 t=Path(td);bad=t/'mutant.dwg';blob=bytearray(metric.read_bytes());blob[-1]^=1;bad.write_bytes(blob);out=t/'field.json'
 check('FIELD changed DWG',['python3','-B',str(field),'--codec-repo',str(repo),'--source',str(bad),'--output',str(out)],out,'AssertionError')
 badx=t/'mutant.dxf';blob=bytearray(dxf.read_bytes());blob[-1]^=1;badx.write_bytes(blob);out=t/'table.json'
 check('TABLECONTENT changed DXF',['python3','-B',str(table),'--codec-repo',str(repo),'--dwg',str(dwg),'--dxf',str(badx),'--output',str(out)],out,'AssertionError')
 for label,script,rest in [('FIELD',field,['--source',str(metric)]),('TABLECONTENT',table,['--dwg',str(dwg),'--dxf',str(dxf)])]:
  out=t/(label+'.json');out.write_bytes(b'REVALIDATION_SENTINEL\n')
  p=subprocess.run(['python3','-O','-B',str(script),'--codec-repo',str(repo),*rest,'--output',str(out)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
  if p.returncode==0 or out.read_bytes()!=b'REVALIDATION_SENTINEL\n' or 'Run without Python optimization' not in p.stderr:raise RuntimeError(label+' optimization guard failed')
  print(label,'optimized Python rejected, destination preserved')
 original_cache=Path('/private/tmp/text-appearance-identity-fixed-build/CMakeCache.txt').read_text()
 for label,script,rest in [('FIELD',field,['--source',str(metric)]),('TABLECONTENT',table,['--dwg',str(dwg),'--dxf',str(dxf)])]:
  for mode in ('flags','shared'):
   fake=t/(label+'-'+mode);fake.mkdir();cache=original_cache
   if mode=='flags':cache=cache.replace('CMAKE_CXX_FLAGS_RELEASE:STRING=-O3 -DNDEBUG','CMAKE_CXX_FLAGS_RELEASE:STRING=-O0 -DNDEBUG')
   else:cache=cache.replace('BUILD_SHARED_LIBS:UNINITIALIZED=ON','BUILD_SHARED_LIBS:UNINITIALIZED=OFF')
   (fake/'CMakeCache.txt').write_text(cache)
   altered=t/(label+'-'+mode+'.py');altered.write_text(script.read_text().replace('/private/tmp/text-appearance-identity-fixed-build',str(fake)))
   out=t/(label+'-'+mode+'.json');out.write_bytes(b'REVALIDATION_SENTINEL\n')
   p=subprocess.run(['python3','-B',str(altered),'--codec-repo',str(repo),*rest,'--output',str(out)],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
   if p.returncode==0 or out.read_bytes()!=b'REVALIDATION_SENTINEL\n' or 'AssertionError' not in p.stderr:raise RuntimeError(label+' '+mode+' cache guard failed: '+p.stderr[-500:])
   print(label,'wrong '+mode+' cache rejected, destination preserved')
print('PASS negative controls; original source and candidate unchanged')

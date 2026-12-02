#!/usr/bin/env python3
"""Compare the actual DWG table-appData parser to a pre-port baseline."""
import argparse
import hashlib
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = Path('src/intern/dwgwriter15.cpp')
START = 'bool readDwgRepresentableTableAppDataHandle('
END = '\nbool hasOnlyRepresentedTableAppData('
PRELUDE = '''#include <cstdint>\n#include <string>\n#include "dxf_hex.h"\nstruct DRW_Variant { enum Kind { STRING, OTHER }; int n; Kind k; struct Content { std::string* s; } content; int code() const {return n;} Kind type() const {return k;} };\n'''
MAIN = r'''
static std::uint64_t checks=0;
static void compare(const std::string& token, int code=330, DRW_Variant::Kind kind=DRW_Variant::STRING, bool useNull=false) {
  auto local=token; DRW_Variant v{code,kind,{useNull?nullptr:&local}};
  for (std::uint32_t seed : {0u,0x12345678u,0xffffffffu}) {
    auto a=seed,b=seed; bool x=old(v,330,a),y=current(v,330,b); ++checks;
    if (x!=y || a!=b) {std::cerr<<"mismatch length="<<token.size()<<" old="<<x<<":"<<a<<" new="<<y<<":"<<b<<'\n';std::exit(1);}
  }
}
static void enumerate(std::string& s, const std::string& alphabet, unsigned depth) {
  compare(s); if(!depth)return; for(char c:alphabet){s.push_back(c);enumerate(s,alphabet,depth-1);s.pop_back();}
}
int main(){
  for(const auto& s:std::vector<std::string>{"", "0", "1z", "0x1", "+1", "-1", " 1", "FFFFFFFF", "100000000", "00000000000000001", "ffffffff", "80000000",std::string({'1',char(0),'a'})}) compare(s);
  compare("A612",360);compare("A612",330,DRW_Variant::OTHER);compare("A612",330,DRW_Variant::STRING,true);
  std::string s;enumerate(s,"019aAfFz+ -x",5);std::mt19937_64 rng(0x370330u);
  for(unsigned i=0;i<200000;++i){s.clear();const auto n=rng()%28;for(std::uint64_t k=0;k<n;++k)s.push_back(static_cast<char>(rng()%256));compare(s);}
  std::cout<<checks<<" exact-function comparisons passed\n";
}
'''


def extract(source, label):
    first = source.index(START)
    return source[first:source.index(END, first)].replace(
        'readDwgRepresentableTableAppDataHandle', label, 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', required=True, help='Git revision before the port')
    parser.add_argument('--clang', default='clang++')
    parser.add_argument('--gcc', default='g++')
    args = parser.parse_args()
    old = subprocess.check_output(['git', 'show', f'{args.baseline}:{SOURCE}'], cwd=ROOT, text=True)
    current = (ROOT / SOURCE).read_text()
    old_fn = extract(old, 'old')
    new_fn = extract(current, 'current')
    cxx14 = PRELUDE + new_fn + '''\nint main(){std::string s="a612";DRW_Variant v{330,DRW_Variant::STRING,{&s}};std::uint32_t h=0;return !(current(v,330,h)&&h==0xa612u);}\n'''
    differential = PRELUDE + '#include <charconv>\n#include <cstdlib>\n#include <iostream>\n#include <random>\n#include <vector>\n' + old_fn + '\n' + new_fn + '\n' + MAIN
    with tempfile.TemporaryDirectory(prefix='table-appdata-hex-') as tmp:
        path = Path(tmp)
        for compiler in (args.clang, args.gcc):
            if not shutil.which(compiler):
                raise SystemExit(f'compiler unavailable: {compiler}')
            for name, standard, code in (('strict', 'c++14', cxx14), ('differential', 'c++17', differential)):
                cpp = path / (name + '.cpp')
                binary = path / name
                cpp.write_text(code)
                subprocess.run([compiler, '-std=' + standard, '-pedantic-errors', '-Wall', '-Wextra', '-Werror', '-I' + str(ROOT / 'src/intern'), str(cpp), '-o', str(binary)], check=True)
                output = subprocess.check_output([str(binary)], text=True).strip()
                print(f'{compiler} {standard} {name}: PASS {output}')
    print('source SHA-256:', hashlib.sha256((ROOT / SOURCE).read_bytes()).hexdigest())


if __name__ == '__main__':
    main()

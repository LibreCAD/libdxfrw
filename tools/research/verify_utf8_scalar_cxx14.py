#!/usr/bin/env python3
"""Compare the current private scalar decoder with the pinned pre-move body.

This deliberately compiles the real new header in strict C++14. The reference
body is extracted from the recorded Git source, not copied from the new header.
The public text codec continues to require C++17; this checks only scalar logic.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile

BASE = '6d5289ac33db55ff0a53780ffd8cdce381813fc6'
SOURCE = 'src/intern/drw_textcodec.cpp'
START = '// Share the existing UTF8 scalar rules'
END = '\nbool asciiHex('

PROGRAM = r'''
#include "drw_utf8_scalar.h"
#include "old_scalar.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

struct View {
    const char* p; std::size_t n;
    bool empty() const { return n == 0; }
    std::size_t size() const { return n; }
    char front() const { return p[0]; }
    char operator[](std::size_t i) const { return p[i]; }
};
static std::uint64_t comparisons = 0;
template<class T> bool compare(const T& s) {
    int before = 7919, after = 7919;
    int a = old_scalar::decodeUtf8Scalar(s, &before);
    int b = drw_utf8_scalar::decodeUtf8Scalar(s, &after);
    ++comparisons;
    if (a != b || before != after) return false;
    ++comparisons;
    return old_scalar::decodeUtf8Scalar(s, nullptr) ==
           drw_utf8_scalar::decodeUtf8Scalar(s, nullptr);
}
static bool check(const std::array<char,4>& bytes, std::size_t n) {
    return compare(View{bytes.data(), n});
}
int main() {
    std::array<char,4> b{{0,0,0,0}};
    if (!check(b,0) || !compare(std::string())) return 1;
    for (unsigned a=0;a<256;++a) {
        b[0]=static_cast<char>(a);
        if (!check(b,1)) return 2;
        for (unsigned c=0;c<256;++c) {
            b[1]=static_cast<char>(c);
            if (!check(b,2)) return 3;
            for (unsigned d=0;d<256;++d) {
                b[2]=static_cast<char>(d);
                if (!check(b,3)) return 4;
            }
        }
    }
    for (std::uint32_t scalar=0x10000;scalar<=0x10ffff;++scalar) {
        b[0]=static_cast<char>(0xf0u | (scalar>>18));
        b[1]=static_cast<char>(0x80u | ((scalar>>12)&63u));
        b[2]=static_cast<char>(0x80u | ((scalar>>6)&63u));
        b[3]=static_cast<char>(0x80u | (scalar&63u));
        if (!check(b,4)) return 5;
        if (!check(b,3)) return 6;
    }
    std::uint32_t state=0x6d2b79f5u;
    for (unsigned n=0;n<1000000;++n) {
        for (unsigned i=0;i<4;++i) {
            state ^= state<<13; state ^= state>>17; state ^= state<<5;
            b[i]=static_cast<char>(state);
        }
        if (!check(b,4)) return 7;
    }
    const std::string owned("\xf0\x9f\x98\x80",4);
    if (!compare(owned)) return 8;
    std::printf("PASS: %llu result/consumption comparisons; full 1/2/3-byte space, all valid 4-byte scalar encodings and truncations, 1000000 random four-byte inputs, null result pointers and owning/view inputs\n", static_cast<unsigned long long>(comparisons));
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--compiler', default='c++')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    original = subprocess.check_output(['git', 'show', f'{BASE}:{SOURCE}'], cwd=root, text=True)
    if original.count(START) != 1 or original.count(END) != 1:
        raise SystemExit('baseline extraction anchors missing or ambiguous')
    body = original[original.index(START):original.index(END)]
    print('baseline source SHA-256:', hashlib.sha256(original.encode()).hexdigest(), flush=True)
    print('baseline body SHA-256:', hashlib.sha256(body.encode()).hexdigest(), flush=True)
    with tempfile.TemporaryDirectory(prefix='libdxfrw-utf8-cxx14-') as name:
        tmp = Path(name)
        (tmp/'old_scalar.h').write_text('#include <cstddef>\n#include <cstdint>\nnamespace old_scalar {\n'+body+'\n}\n')
        (tmp/'compare.cpp').write_text(PROGRAM)
        command = [args.compiler, '-std=c++14', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic-errors', '-I', str(root/'src/intern'), '-I', str(tmp), str(tmp/'compare.cpp'), '-o', str(tmp/'compare')]
        print('compile:', ' '.join(command), flush=True)
        subprocess.run(command, check=True)
        subprocess.run([str(tmp/'compare')], check=True)


if __name__ == '__main__':
    main()

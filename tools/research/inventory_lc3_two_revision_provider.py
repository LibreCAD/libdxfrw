#!/usr/bin/env python3
"""Inventory two pinned LibreCAD_3 provider configurations; no build or runtime claim."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

BUNDLED = '9162c85325fe548df8ceec0b32b1a202c5a78ce5'
INSTALLED = '132265a0573253980451facf9109678f8bffe743'
CODEC = 'd68fb1ed937ad2a74a54f6208277ec10a1b031b0'
COMMON = ['CMakeLists.txt', '.gitmodules', 'conanfile.py', 'persistence/CMakeLists.txt',
          'persistence/libdxfrw/dxfimpl.cpp', 'persistence/libdxfrw/dxfimpl.h', 'persistence/file.cpp']

def run(*args):
    return subprocess.check_output(args, text=True).strip()

def inspect(root, commit, files):
    if run('git','-C',str(root),'rev-parse','HEAD') != commit:
        raise ValueError('unexpected consumer commit: '+str(root))
    if run('git','-C',str(root),'status','--porcelain','--untracked-files=all'):
        raise ValueError('consumer checkout is not clean: '+str(root))
    hashes = {f: hashlib.sha256((root/f).read_bytes()).hexdigest() for f in files}
    conan=(root/'conanfile.py').read_text()
    declared=re.findall(r'self\.requires\("([^\"]+)"',conan)
    callbacks=(root/'persistence/libdxfrw/dxfimpl.cpp').read_text()
    for token in ('DXFimpl::addLine(', 'DXFimpl::addArc(', 'DXFimpl::addSpline(', 'DXFimpl::addText('):
        if token not in callbacks:raise ValueError('missing callback owner: '+token)
    return {'commit':commit,'sourceSha256':hashes,'declaredConanRequirements':declared,
            'callbackOwners':['DXFimpl::addLine','DXFimpl::addArc','DXFimpl::addSpline','DXFimpl::addText']}

def main():
    p=argparse.ArgumentParser();p.add_argument('--bundled',type=Path,required=True);p.add_argument('--installed',type=Path,required=True);p.add_argument('--codec-repo',type=Path,required=True);p.add_argument('--installed-library',type=Path);p.add_argument('--installed-header',type=Path);a=p.parse_args()
    b=inspect(a.bundled,BUNDLED,COMMON);i=inspect(a.installed,INSTALLED,COMMON+['persistence/cmake/Findlibdxfrw.cmake'])
    tree=run('git','-C',str(a.bundled),'ls-tree','HEAD','third_party/libdxfrw')
    if tree.split()[:3] != ['160000','commit',CODEC]:raise ValueError('unexpected bundled codec gitlink')
    if run('git','-C',str(a.installed),'ls-tree','HEAD','third_party/libdxfrw'):
        raise ValueError('installed revision unexpectedly has bundled gitlink')
    run('git','-C',str(a.codec_repo),'cat-file','-e',CODEC+'^{commit}')
    cmake_b=(a.bundled/'CMakeLists.txt').read_text();cmake_i=(a.installed/'CMakeLists.txt').read_text();find=(a.installed/'persistence/cmake/Findlibdxfrw.cmake').read_text()
    for token in ('add_subdirectory("third_party/libdxfrw")','add_library(libdxfrw::libdxfrw ALIAS dxfrw)'):
        if token not in cmake_b:raise ValueError('missing bundled provider anchor')
    for token in ('option(WITH_PERSISTENCE "Build dxf/dwg support" ON)',
                  'option(WITH_DWG_IMPORT "Read DWG files through libdxfrw (experimental)" OFF)'):
        if token not in cmake_b:raise ValueError('unexpected bundled provider defaults')
    if 'find_package(libdxfrw REQUIRED)' not in cmake_i or 'find_library(LIBDXFRW_LIBRARY' not in find or 'find_path(LIBDXFRW_INCLUDE_DIR' not in find:
        raise ValueError('missing installed provider anchors')
    b.update(provider='bundled gitlink and CMake add_subdirectory',codecGitlink=CODEC,withPersistenceDefault='ON',withDwgImportDefault='OFF')
    i.update(provider='installed find_package / Findlibdxfrw.cmake',codecGitlink=None)
    artifacts={}
    for key,path in [('library',a.installed_library),('header',a.installed_header)]:
        if path is not None:artifacts[key]={'path':str(path),'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'sourceBuildIdentity':'unknown; runtime use not demonstrated'}
    print(json.dumps({'bundledConsumer':b,'installedConsumer':i,'installedArtifacts':artifacts,
        'comparison':'Different consumer revisions; neither a same-revision provider differential nor evidence of an actual build or runtime.',
        'limits':'No dependency builds, warning bypass, producer/native, GUI, ABI, rendering or platform qualification.'},indent=2))
if __name__=='__main__':main()

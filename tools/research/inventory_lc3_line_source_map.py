#!/usr/bin/env python3
"""Check a pinned LibreCAD_3 3D LINE source/test map; never build or run it."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

CONSUMER='9162c85325fe548df8ceec0b32b1a202c5a78ce5'
PROVIDER='d68fb1ed937ad2a74a54f6208277ec10a1b031b0'
FILES={
 'persistence/libdxfrw/dxfimpl.cpp':'e2d7ad29e5eac55abc7b6de50be16d6408b0676c9c8a402575aee1fe4aae1b5c',
 'persistence/libdxfrw/dxfimpl.h':'745340ceea276635d9229188dfb1e549f018cfba747ed211708269cfc4f536fc',
 'persistence/file.cpp':'07598ec6178e9540c8f974c4db0d466a5f8ba7e6a82dd3ef1c3f7777ddc9a2ca',
 'lckernel/cad/builders/line.cpp':'f0db0552e5ef8919fa8c5b3d1285ff149f5e88565d56a0ab108df6834c2f39cc',
 'lckernel/cad/primitive/line.cpp':'0a2f7e45841b836a32754e49987501333db9c2fb57cf01d656c50da0989bf04a',
 'lckernel/cad/geometry/geocoordinate.h':'4190196c952a2567b697bd70ad8a0dbfa7f5e35863f7b5dfc13e0e173c54569e',
 'lckernel/cad/geometry/geovector.h':'d956212bf6eb31b8d6577aa1b39587cd1452786d8db29736fb7d54dd65fff6ce',
 'unittest/CMakeLists.txt':'5bb84cab8ca210345673ecadb0f1219ff875bcead58a02e4bd09553ebccbe89e',
 'unittest/persistence/dxfroundtriptest.cpp':'188147faebcf2c84847373b6449f50f0383d3ff2ad3a53df7f821a1d81f186ad',
 'unittest/persistence/dxfexporttest.cpp':'e11ab93e4e85074063d1b7aa044a54ef18ffbe661765e54bb9b621b9ec24f9e0',
 'CMakeLists.txt':'4649ba55b5233392d911629c746dd61f51b4d3289724bdb3f8a37729f1a6b35a'}
PROVIDER_FILES={'src/libdxfrw.cpp':'567649764d0bb30bb398139404a255afd8af29097a4778ff3c5c844782e7fe73','src/drw_interface.h':'c71b9179f0936cc40aeac61f49ed71ac90480d6259c11a5483a729394ea0ba15'}
def run(*args):return subprocess.check_output(args,text=True).strip()
def block(text,start,end):return text.split(start,1)[1].split(end,1)[0]
def contains(text,tokens):
 for token in tokens:
  if token not in text:raise ValueError('missing source anchor '+token)
def check(consumer,codec):
 if run('git','-C',str(consumer),'rev-parse','HEAD')!=CONSUMER:raise ValueError('unexpected consumer revision')
 if run('git','-C',str(consumer),'status','--porcelain','--untracked-files=all'):raise ValueError('consumer checkout is not clean')
 tree=run('git','-C',str(consumer),'ls-tree','HEAD','third_party/libdxfrw')
 if tree.split()[:3]!=['160000','commit',PROVIDER]:raise ValueError('unexpected provider gitlink')
 texts={}
 for f,want in FILES.items():
  data=(consumer/f).read_bytes()
  if hashlib.sha256(data).hexdigest()!=want:raise ValueError('consumer source mismatch '+f)
  texts[f]=data.decode()
 for f,want in PROVIDER_FILES.items():
  data=subprocess.check_output(['git','-C',str(codec),'show',PROVIDER+':'+f])
  if hashlib.sha256(data).hexdigest()!=want:raise ValueError('provider source mismatch '+f)
  texts['provider/'+f]=data.decode()
 add=block(texts['persistence/libdxfrw/dxfimpl.cpp'],'void DXFimpl::addLine(', 'void DXFimpl::addCircle(')
 contains(add,['guarded("LINE"','builder.setStart(coord(data.basePoint))','builder.setEnd(coord(data.secPoint))','deliver(builder.build())'])
 coord=block(texts['persistence/libdxfrw/dxfimpl.cpp'],'lc::geo::Coordinate DXFimpl::coord(', 'std::vector<lc::geo::Coordinate> DXFimpl::coords(')
 contains(coord,['return { coord.x, coord.y, coord.z }'])
 write=block(texts['persistence/libdxfrw/dxfimpl.cpp'],'void DXFimpl::writeLine(', 'void DXFimpl::writeCircle(')
 contains(write,['line.basePoint.x = l->start().x()','line.basePoint.y = l->start().y()','line.basePoint.z = l->start().z()','line.secPoint.x = l->end().x()','line.secPoint.y = l->end().y()','line.secPoint.z = l->end().z()','dxfW->writeLine(&line)'])
 contains(texts['lckernel/cad/builders/line.cpp'],['return entity::Line_CSPtr(new entity::Line(*this))'])
 contains(texts['lckernel/cad/primitive/line.cpp'],['geo::Vector(builder.start(), builder.end())'])
 contains(texts['persistence/file.cpp'],['File::Type File::open(', 'File::importFile(', 'File::exportFile(', 'bool File::save(', 'result.ok = writer.writeDXF(destination, type)'])
 contains(texts['provider/src/drw_interface.h'],['virtual void addLine(const DRW_Line &data) = 0'])
 contains(texts['provider/src/libdxfrw.cpp'],['iface->addLine(line)'])
 rt=texts['unittest/persistence/dxfroundtriptest.cpp'];insert=block(rt,'TEST(DxfRoundTripTest, ThreeDimensionalSegmentInsertsWithoutThrowing)', 'TEST(DxfRoundTripTest, EmptyHatchLoopDoesNotCrash)')
 contains(insert,['start(1.0, 2.0, 3.0)','end(7.0, 11.0, 13.0)','insertThroughBuilder','lineBox.minP().z(), 3.0','lineBox.maxP().z(), 13.0'])
 trip=block(rt,'TEST(DxfRoundTripTest, ThreeDimensionalSegmentSurvivesRoundTrip)', 'TEST(DxfRoundTripTest, ModelSpaceNameIsCaseInsensitive)')
 contains(trip,['start(1.0, 2.0, 3.0)','end(7.0, 11.0, 13.0)','File::save(','LIBDXFRW_DXF_R2000','File::open(',
                'line->start().x() - start.x()','line->start().y() - start.y()','line->start().z() - start.z()',
                'line->end().x() - end.x()','line->end().y() - end.y()','line->end().z() - end.z()',
                'box.minP().z(), 3.0','box.maxP().z(), 13.0'])
 export=block(texts['unittest/persistence/dxfexporttest.cpp'],'TEST(DxfExportTest, Phase2PreservesZAndTextAttributes)', '\n}')
 contains(export,['Coordinate(0, 0, 7)','Coordinate(10, 0, 8)','parsed.valuesFor("LINE", "30")','parsed.valuesFor("LINE", "31")','std::stod(z10.front()), 7.0','std::stod(z11.front()), 8.0'])
 contains(texts['unittest/CMakeLists.txt'],['if(WITH_PERSISTENCE)','list(APPEND src persistence/dxfexporttest.cpp)','list(APPEND src persistence/dxfroundtriptest.cpp)'])
 return {'consumerCommit':CONSUMER,'bundledProviderCommit':PROVIDER,'consumerSourceSha256':FILES,'providerSourceSha256':PROVIDER_FILES,
 'sourceMap':'LINE callback maps basePoint/secPoint XYZ through coord and LineBuilder to geometry; File open/save and DXFimpl writeLine are source owners.',
 'testSource':'Builder test uses endpoints (1,2,3) and (7,11,13); roundtrip test saves/reopens R2000 and asserts six endpoint coordinates plus Z bounds; export test authors (0,0,7) to (10,0,8) and checks LINE group 30=7 and 31=8 in emitted ASCII pairs.',
 'limits':'Source assertions only; no actual build/test, producer fixture, independent output, GUI, native edit, runtime/provider or platform qualification.'}
def main():
 p=argparse.ArgumentParser();p.add_argument('--consumer',type=Path,required=True);p.add_argument('--codec-repo',type=Path,required=True);a=p.parse_args();print(json.dumps(check(a.consumer,a.codec_repo),indent=2))
if __name__=='__main__':main()

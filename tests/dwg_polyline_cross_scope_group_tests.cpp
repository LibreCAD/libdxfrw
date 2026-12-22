// SPDX-License-Identifier: GPL-2.0-or-later
#include "lc3_compat_check.cpp"
#include "libdwgr.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

#include "support/dwg_polyline_group_controls.h"

int main() {
 const auto dir=std::filesystem::temp_directory_path()/("poly-owner-group-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::create_directories(dir);
 struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove_all(p,e);}} cleanup{dir};
 for (auto version : {DRW::AC1018,DRW::AC1024}) for(bool threeD : {false,true}) {
  const auto path=dir/"group.dwg"; dwgRW output(path.string().c_str());Author author(output);author.threeD=threeD;author.material=version==DRW::AC1024;
  for(auto mode : {Mode::Paper,Mode::Named}) {
   {std::ofstream f(path,std::ios::binary|std::ios::trunc);f<<"prior destination";}
   author.mode=mode; author.wroteGroup=author.wrotePolyline=author.registered=false;
   if(output.write(&author,version,true)||!author.registered||!author.wrotePolyline||author.wroteGroup){std::cerr<<"GROUP scope refusal "<<int(version)<<" mode "<<int(mode)<<"\n";return 1;}
   std::ifstream f(path,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(f),{})!="prior destination")return 1;f.close();
   author.mode=Mode::Parent;author.wroteGroup=author.wrotePolyline=author.registered=false;
   if(!output.write(&author,version,true)||!author.registered||!author.wrotePolyline||!author.wroteGroup) {std::cerr<<"GROUP parent retry "<<int(version)<<"\n";return 1;}
   dwgRW input(path.string().c_str()); Reader reader;reader.expected=0x451u;
   if(!input.read(&reader,false)||!reader.groupSeen||!reader.vertexSeen){std::cerr<<"GROUP native readback "<<int(version)<<"\n";return 1;}
  }
 }
 return 0;
}

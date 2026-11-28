#!/usr/bin/env python3
"""Production bounded completed-book cache enumeration; metadata loading is a link seam."""
from pathlib import Path
import argparse, os, subprocess, tempfile
R=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');a=p.parse_args()
with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as work:
 d=Path(work)
 (d/'HalStorage.h').write_text(r'''
#pragma once
#include <string>
#include <vector>
#include <cstdio>
struct HalFile {
 bool root=false;std::string name;size_t pos=0;
 explicit operator bool()const{return root || !name.empty();}bool isDirectory()const{return true;}
 HalFile openNextFile();size_t getName(char* b,size_t n){return snprintf(b,n,"%s",name.c_str());}void close(){}
};
inline std::vector<std::string> entries;
inline HalFile HalFile::openNextFile(){return pos<entries.size()?HalFile{false,entries[pos++],0}:HalFile{};}
struct Store {HalFile open(const char*){return {true,"",0};}};inline Store Storage;
''')
 (d/'HalClock.h').write_text('#pragma once\n#include <cstdint>\nstruct Clock {bool getDateTime(uint16_t&,uint8_t&,uint8_t&,uint8_t&,uint8_t&){return false;}};inline Clock halClock;\n')
 (d/'CrossPointSettings.h').write_text('#pragma once\nstruct Settings {int clockUtcOffsetQ=48;};inline Settings SETTINGS;\n')
 (d/'test.cpp').write_text(r'''
#include <cassert>
#include <cstdio>
#include <map>
#include "HalStorage.h"
#include "BookReadingStats.h"
#include "ReadingActivityBooks.h"
std::map<std::string,BookReadingStats> books;unsigned loads=0;
BookReadingStats BookReadingStats::load(const std::string& path,LoadMode mode){assert(mode==LoadMode::ReadOnly);++loads;return books[path];}
int main(){
 entries={"epub_a","xtc_b","epub_c","epub_d","unrelated","epub_missing"};
 books["/.crosspoint/epub_a"].isCompleted=true;books["/.crosspoint/epub_a"].finishedDate={2024,2,29};
 books["/.crosspoint/xtc_b"].isCompleted=true;books["/.crosspoint/xtc_b"].finishedDate={2024,3,1};
 books["/.crosspoint/epub_c"].isCompleted=true;books["/.crosspoint/epub_c"].finishedDate={2023,12,31};
 books["/.crosspoint/epub_d"].isCompleted=false;books["/.crosspoint/epub_d"].finishedDate={2024,3,1};
 auto s=ReadingActivityBooks::load({2024,3,1});assert(s.year==2 && s.month==1);
 auto leap=ReadingActivityBooks::load({2024,2,29});assert(leap.year==1 && leap.month==1);
 auto noRtc=ReadingActivityBooks::load({});assert(!noRtc.valid && noRtc.year==0);
 auto active=ReadingActivityBooks::load({2024,3,1},"/.crosspoint/epub_a",false,{});
 assert(active.year==1 && active.month==1); // unsaved completion removal replaces disk
 active=ReadingActivityBooks::load({2024,3,1},"/.crosspoint/epub_new",true,{2024,3,1});
 assert(active.year==3 && active.month==2);
 active=ReadingActivityBooks::load({2024,3,1},"/.crosspoint/epub_a",true,{2024,3,1});
 assert(active.year==2 && active.month==2); // edited completion date, counted ONCE
 entries.assign(5000,"unrelated");loads=0;s=ReadingActivityBooks::load({2024,3,1});
 assert(s.truncated && loads==0);
 puts("PASS production cache completion dates, leap/year/month/future, active replacement, unknown RTC, bounded enumeration");
}
''')
 flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if a.sanitize else []
 subprocess.run(['g++','-std=c++20','-Wall','-Wextra','-Werror',*flags,'-include','cstdio','-I'+str(d),'-I'+str(R/'src/activities/reader'),str(d/'test.cpp'),str(R/'src/activities/reader/ReadingActivityBooks.cpp'),str(R/'src/activities/reader/ReadingStatsUtils.cpp'),'-o',str(d/'test')],check=True)
 subprocess.run([str(d/'test')],check=True)

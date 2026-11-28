#!/usr/bin/env python3
"""Production period persistence and calendar contracts; synthetic HAL only."""
from pathlib import Path
import argparse
import os
import subprocess
import tempfile

R = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser()
p.add_argument('--sanitize', action='store_true')
a = p.parse_args()
flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'] if a.sanitize else []
with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR'), prefix='reading-activity-') as work:
    d = Path(work)
    storage = (R / 'test/reading_heatmap/stubs/HalStorage.h').read_text()
    storage = storage.replace('  int read(void*', '  bool isDirectory() const {return false;}\n  HalFile openNextFile(){return {};}\n  size_t getName(char*,size_t){return 0;}\n  int read(void*')
    storage = storage.replace('  unsigned mutations = 0;', '  HalFile open(const char*){return {};}\n  unsigned mutations = 0;')
    (d / 'HalStorage.h').write_text(storage)
    (d / 'esp_mac.h').write_text('#pragma once\n#include <cstdint>\ninline int esp_efuse_mac_get_default(uint8_t*){return 1;}\n')
    (d / 'HalClock.h').write_text('#pragma once\n#include <cstdint>\nstruct Clock {bool available=false;bool getDateTime(uint16_t& y,uint8_t& m,uint8_t& d,uint8_t& h,uint8_t& n){y=2024;m=3;d=1;h=12;n=0;return available;}};inline Clock halClock;\n')
    (d / 'CrossPointSettings.h').write_text('#pragma once\nstruct Settings {int clockUtcOffsetQ=48;};inline Settings SETTINGS;\n')
    epub = (R/'src/activities/reader/EpubReaderActivity.cpp').read_text()
    start = epub.index('    if (shouldRecordForwardRead) {', epub.index('void EpubReaderActivity::'))
    end = epub.index('\n  } else {', start)
    epub = epub[start:end]
    xtc = (R/'src/activities/reader/XtcReaderActivity.cpp').read_text()
    start = xtc.index('void XtcReaderActivity::recordForwardPageTurn(')
    end = xtc.index('\n}\n', start)+3
    xtc = xtc[start:end].replace('XtcReaderActivity::', '')
    sync = (R/'src/activities/network/NearbyStatsSyncActivity.cpp').read_text()
    sync_methods = 'constexpr const char* LOG_TAG="TEST";\n'
    sync_header = (R/'src/activities/network/NearbyStatsSyncActivity.h').read_text()
    wire_storage='\n'.join(line.strip() for line in sync_header.splitlines() if 'std::array<uint8_t, GlobalReadingStats::' in line)

    for line in sync.splitlines():
        if line.startswith('constexpr uint8_t MIN_STATS_BYTES') or line.startswith('constexpr uint8_t MAX_STATS_BYTES'):
            sync_methods += line+'\n'
    for name in ['bool isValidStatsPayload(', 'bool readSmallFile(']:
        begin=sync.index(name);finish=sync.index('\n}\n',begin)+3
        sync_methods+=sync[begin:finish]
    global_cpp = (R/'src/activities/reader/GlobalReadingStats.cpp').read_text()
    for name in ['uint32_t addSaturated(', 'void addStats(']:
        begin=global_cpp.index(name);finish=global_cpp.index('\n}\n',begin)+3
        sync_methods+=global_cpp[begin:finish]
    backup = (R/'src/activities/reader/StatsBackup.cpp').read_text()
    begin=backup.index('bool readStatsFile(');finish=backup.index('\n}\n',begin)+3
    sync_methods+='constexpr const char* GLOBAL_STATS_PATH="/.crosspoint/global_stats.bin";\n'+backup[begin:finish]
    (d / 'test.cpp').write_text(r'''
#include <cassert>
#include <cstdio>
#include "HalStorage.h"
#include "Logging.h"
#include "GlobalReadingStats.h"
#include "HalClock.h"
/*SYNC_METHODS*/
/*SYNC_STORAGE*/
struct ReaderHarness {
 struct Book {uint32_t totalPagesTurned=0;void recordForwardPageRead(uint32_t){}} stats;
 GlobalReadingStats globalStats;
 void recordForwardPagePaceSample(uint32_t,const char*){}void notePageTurn(bool,bool){}
 void epubForward(bool shouldRecordForwardRead){bool exitingChapter=false;uint32_t forwardReadSeconds=2;const char* source="test";
 /*EPUB*/
 }
 /*XTC*/
};
int main(){
 GlobalReadingStats s;s.totalReadingSeconds=123;s.totalPagesTurned=456;s.completedBooks=7;
 assert(s.save());auto bytes=Storage.snapshot().at("/.crosspoint/global_stats.bin");
 assert(bytes[0]==4);
 std::array<uint8_t,MAX_STATS_BYTES> wire{};uint8_t wireSize=0;
 assert(readSmallFile("/.crosspoint/global_stats.bin",wire,wireSize));
 assert(readSmallFile("/.crosspoint/global_stats.bin",localStats_,wireSize));
 assert(stats.size()==159);
 assert(wireSize==159 && wire[0]==3 && wire[9]==(456&255));
 assert(isValidStatsPayload(wire.data(),wireSize)); // New dated-page format, never lifetime pages as period pages.

 std::array<uint8_t,GlobalReadingStats::CURRENT_FILE_SIZE> backup{};size_t backupSize=0;
 assert(readStatsFile(backup,backupSize) && backupSize==bytes.size());
 assert(std::equal(bytes.begin(),bytes.end(),backup.begin()));
 assert(bytes.size()==GlobalReadingStats::CURRENT_FILE_SIZE && bytes.size()>159);
 // No inference from lifetime counts or boolean reading-day history.
 assert(s.pagesThisYear({2024,3,1})==0 && s.pagesThisMonth({2024,3,1})==0);
 s.recordForwardPage({2023,12,31});s.recordForwardPage({2024,2,28});
 s.recordForwardPage({2024,2,29});s.recordForwardPage({2024,3,1});
 s.recordForwardPage({});s.recordForwardPage({2024,2,30});
 assert(s.pagesThisYear({2024,3,1})==3 && s.pagesThisMonth({2024,3,1})==1);
 assert(s.pagesThisMonth({2024,2,29})==2 && s.pagesThisYear({})==0);
 assert(s.totalPagesTurned==456); // Dated ledger never owns the existing lifetime counter.
 assert(s.save());auto restored=GlobalReadingStats::load();
 assert(restored.pagesThisYear({2024,3,1})==3 && restored.totalPagesTurned==456);
 assert(restored.completedBooks==7 && restored.totalReadingSeconds==123);
 s.recordForwardPage({2025,3,1});
 assert(s.pagesThisYear({2025,3,1})==1 && s.pagesThisMonth({2024,2,29})==0);
 assert(s.pagesThisYear({2024,12,31})==1); // retained 2024-03-01, excludes future
 s.recordForwardPage({2020,1,1});assert(s.pagesThisYear({2025,3,1})==1);
 GlobalReadingStats epoch;epoch.recordForwardPage({2000,1,1});assert(epoch.pagesThisYear({2000,1,1})==1);
 GlobalReadingStats overflow;overflow.recordForwardPage({2024,2,29},UINT32_MAX);overflow.recordForwardPage({2024,2,29});
 assert(overflow.pagesThisMonth({2024,2,29})==UINT32_MAX);
 overflow.recordForwardPage({2024,3,1});assert(overflow.pagesThisYear({2024,3,1})==UINT32_MAX);
 GlobalReadingStats remote;remote.recordForwardPage({2024,2,29},3);remote.recordForwardPage({2024,3,1},5);
 GlobalReadingStats combined;combined.recordForwardPage({2024,2,28},2);addStats(combined,remote);
 assert(combined.pagesThisYear({2024,3,1})==10 && combined.pagesThisMonth({2024,3,1})==5);
 // Atomic replacement failure retains acknowledged data and succeeds on retry.
 assert(combined.save());auto unchangedBytes=Storage.snapshot();unsigned writes=Storage.mutations;
 assert(combined.save() && Storage.mutations==writes);
 combined.recordForwardPage({2024,3,1});Storage.failNextRenameFrom("/.crosspoint/global_stats.bin.tmp");
 assert(!combined.save());assert(GlobalReadingStats::load().pagesThisYear({2024,3,1})==10);
 assert(combined.save() && GlobalReadingStats::load().pagesThisYear({2024,3,1})==11);
 // All legacy versions keep lifetime counters and have UNKNOWN historical page dates.
 for(int version=1;version<=3;++version){
  Storage.reset();std::vector<uint8_t> old(version==1?13:version==2?17:159,0);
  old[0]=version;old[9]=99;if(version==3){old[17]=42;old[33]=13;old[157]=9;}if(version>1)old[13]=7;
  HalFile f;assert(Storage.openFileForWrite("T","/.crosspoint/global_stats.bin",f));
  assert(f.write(old.data(),old.size())==old.size());f.close();
  auto legacy=GlobalReadingStats::load();assert(legacy.totalPagesTurned==99);
  if(version==3)assert(legacy.timeOfDaySeconds[0]==42 && legacy.dayOfWeekSeconds[0]==13 && legacy.longestReadingStreak==9);
  assert(legacy.completedBooks==(version==1?0u:7u));
  assert(legacy.pagesThisYear({2024,3,1})==0);
  legacy.recordForwardPage({2024,3,1});assert(legacy.save());
  assert(GlobalReadingStats::load().pagesThisMonth({2024,3,1})==1);
 }
 assert(GlobalReadingStats::resetLocal());auto empty=GlobalReadingStats::load();
 assert(empty.pagesThisYear({2024,3,1})==0 && empty.totalPagesTurned==0 && empty.completedBooks==0);
 // Corrupt anchors must not leak partially decoded lifetime fields into defaults/backups.
 Storage.reset();for(int i=159;i<163;++i)bytes[i]=255;
 HalFile corrupt;assert(Storage.openFileForWrite("T","/.crosspoint/global_stats.bin",corrupt));
 corrupt.write(bytes.data(),bytes.size());corrupt.close();
 auto rejected=GlobalReadingStats::load();assert(rejected.totalReadingSeconds==0 && rejected.pageHistoryAnchorPlusOne==0);
 // Future format is protected until an explicit reset; truncated v4 is never decoded.
 Storage.reset();bytes[0]=99;for(int i=159;i<163;++i)bytes[i]=0;
 HalFile future;assert(Storage.openFileForWrite("T","/.crosspoint/global_stats.bin",future));
 future.write(bytes.data(),bytes.size());future.close();
 auto protectedStats=GlobalReadingStats::load();assert(!protectedStats.save());
 assert(GlobalReadingStats::resetLocal());Storage.reset();bytes[0]=4;
 HalFile truncated;assert(Storage.openFileForWrite("T","/.crosspoint/global_stats.bin",truncated));
 truncated.write(bytes.data(),bytes.size()-1);truncated.close();
 assert(GlobalReadingStats::load().totalReadingSeconds==0);
 ReaderHarness reader;halClock.available=true;
 reader.epubForward(false);assert(reader.globalStats.pagesThisMonth({2024,3,1})==0);
 reader.epubForward(true);reader.recordForwardPageTurn(2,true);
 assert(reader.globalStats.pagesThisMonth({2024,3,1})==2 && reader.stats.totalPagesTurned==2);
 halClock.available=false;reader.epubForward(true);reader.recordForwardPageTurn(2,false);
 assert(reader.globalStats.pagesThisMonth({2024,3,1})==2 && reader.stats.totalPagesTurned==4);
 puts("PASS actual EPUB accepted-forward block and XTC production method, RTC-unavailable lifetime preservation");
 puts("PASS v1-v4 production codec, calendar pages, leap/month/year, invalid RTC, retention, reset");
}
'''.replace('/*SYNC_METHODS*/',sync_methods).replace('/*SYNC_STORAGE*/',wire_storage).replace('/*EPUB*/',epub).replace('/*XTC*/',xtc))
    cmd = ['g++', '-std=c++20', '-Wall', '-Wextra', '-Werror', *flags, '-include', 'cstdio', '-I'+str(d), '-I'+str(R/'test/reading_heatmap/stubs'), '-I'+str(R/'src/activities/reader'), str(d/'test.cpp'), str(R/'src/activities/reader/GlobalReadingStats.cpp'), str(R/'src/activities/reader/ReadingStatsUtils.cpp'), '-o', str(d/'test')]
    subprocess.run(cmd, check=True)
    subprocess.run([str(d/'test')], check=True)

# Keep new scanner contracts on the routine period-test entrypoint.
import sys
subprocess.run([sys.executable, str(Path(__file__).with_name('books_probe.py'))] + (['--sanitize'] if a.sanitize else []), check=True)

subprocess.run([sys.executable, str(R/'test/reading_heatmap/render_probe.py'), '--packed-fonts'] + (['--sanitize'] if a.sanitize else []), check=True)

#!/usr/bin/env python3
"""Execute the real heatmap render function against draw-call geometry spies, not screenshots."""
from pathlib import Path
import argparse, os, subprocess, tempfile
R=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');p.add_argument('--packed-fonts',action='store_true');a=p.parse_args()
cpp=(R/'src/activities/reader/BookStatsView.cpp').read_text()
render=cpp[cpp.index('void renderReadingHeatmapPage('):cpp.index('void renderGlobalStatsPage(')]
harness=r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "ReadingHeatmap.h"
#include "RecentReadingStats.h"
constexpr int UI_10_FONT_ID=10,UI_12_FONT_ID=12,SMALL_FONT_ID=8;
namespace EpdFontFamily {constexpr int BOLD=1;}
struct GfxRenderer {
 struct Rect {int x,y,w,h;};struct Text {int x,y,font;std::string value;};
 int width,height;std::vector<Rect> fills,frames;std::vector<Text> texts;std::vector<std::pair<int,int>> pixels;
 void clearScreen(){}int getScreenWidth()const{return width;}int getScreenHeight()const{return height;}
 int getLineHeight(int)const{return 22;}int getTextWidth(int f,const char* s)const{return std::string(s).size()*(f==SMALL_FONT_ID?8:12);}
 void drawText(int f,int x,int y,const char* s,bool=true,int=0){texts.push_back({x,y,f,s});}
 void fillRect(int x,int y,int w,int h,bool){fills.push_back({x,y,w,h});}
 void drawRect(int x,int y,int w,int h,bool){frames.push_back({x,y,w,h});}
 void drawPixel(int x,int y,bool){pixels.push_back({x,y});}
 template<class B>bool drawBitmap(B&,int x,int y,int w,int h){frames.push_back({x,y,w,h});return true;}
 std::vector<std::string> wrappedText(int,const char*,int,int,int=0);
 std::string truncatedText(int f,const char* s,int w){std::string t(s);int n=w/(f==SMALL_FONT_ID?8:12);return int(t.size())>n?t.substr(0,n-3)+"...":t;}

};
std::vector<std::string> GfxRenderer::wrappedText(int f,const char* s,int w,int n,int){int charW=f==SMALL_FONT_ID?8:12;std::string t(s);std::vector<std::string> out;while(!t.empty() && int(out.size())<n){out.push_back(t.substr(0,w/charW));t=t.substr(std::min(t.size(),size_t(w/charW)));}return out;}
struct MappedInputManager {bool hasTouchHardware()const{return true;}std::string withBackArrow(const char* s)const{return s;}
 struct Labels {const char* btn1="",*btn2="",*btn3="",*btn4="";};template<class... Args>Labels mapLabels(Args...)const{return {};}};
struct TouchHeaderBackButton {static void drawCompact(GfxRenderer&,const char*,bool){}};
struct CompactHeader {static void drawTitle(GfxRenderer&,const char*){}};
struct Metrics {int contentSidePadding=20,topPadding=16,homeCoverHeight=370,buttonHintsHeight=36,verticalSpacing=10;};
struct UITheme {static std::string getCoverThumbPath(const std::string& p,int,int){return p;}static std::string getCoverThumbPath(const std::string& p,int){return p;}static UITheme& getInstance(){static UITheme t;return t;}const Metrics& getMetrics(){static Metrics m;return m;}};
struct Layout {int topGap=12;};
Layout getStatsLayout(GfxRenderer&,const MappedInputManager*,bool,bool,bool){return {};}
int statsHeaderHeight(const Metrics&,const Layout&,const MappedInputManager*){return 48;}
struct Gui {template<class... Args>void drawButtonHints(Args...){}} GUI;
constexpr int STR_EXIT=0,STR_BACK=1,STR_MORE=2;
const char* tr(int){return "";}
bool maximumCounts=false;
struct GlobalReadingStats {uint32_t pagesThisYear(const ReadingStatsDate&)const{return maximumCounts?UINT32_MAX:9;}uint32_t pagesThisMonth(const ReadingStatsDate&)const{return maximumCounts?UINT32_MAX:2;}uint32_t readingHistoryAnchorDay=0;std::array<uint8_t,READING_HISTORY_BYTES> readingHistoryBits{};};
struct ReadingActivityBooks {unsigned year=3,month=1;static ReadingActivityBooks load(const ReadingStatsDate&,const std::string&,bool,const ReadingStatsDate&){return {};}};
bool validClock=true;
bool getCurrentLocalReadingStatsDateTime(ReadingStatsDateTime& now){now=validClock?ReadingStatsDateTime{{2024,3,1},12,0,0}:ReadingStatsDateTime{};return validClock;}
'''
harness+=r'''
struct Rect {int x,y,width,height;};
std::vector<Rect> placeholders; std::vector<std::string> opened;
struct HalFile {std::string path;void close(){}};
struct StorageDouble {bool openFileForRead(const char*,const std::string& p,HalFile& f){opened.push_back(p);f.path=p;return p=="cached-A" || p=="corrupt";}} Storage;
enum class BmpReaderError {Ok,Invalid};
struct Bitmap {HalFile& file;Bitmap(HalFile& f):file(f){} BmpReaderError parseHeaders(){return file.path=="corrupt"?BmpReaderError::Invalid:BmpReaderError::Ok;}int getWidth(){return 80;}int getHeight(){return 120;}};
struct BaseTheme {static void drawCoverPlaceholder(GfxRenderer&,Rect r){placeholders.push_back(r);}};
struct BookReadingStats {static void formatDuration(uint32_t n,char* b,size_t s){snprintf(b,s,"%u min",n/60);}};
'''
harness+=render+r'''
void assertLayout(const GfxRenderer& r){
 for(const auto& t:r.texts){
  bool inside=t.x>=20 && t.y>=64 && t.x+r.getTextWidth(t.font,t.value.c_str())<=r.width-20 && t.y+22<r.height-60;
  if(!inside)fprintf(stderr,"OUTSIDE %s (%d,%d) width=%d line=%d viewport=%dx%d\n",t.value.c_str(),t.x,t.y,r.getTextWidth(t.font,t.value.c_str()),r.getLineHeight(t.font),r.width,r.height);
  assert(inside);
 }
 for(size_t i=0;i<r.texts.size();++i)for(size_t j=i+1;j<r.texts.size();++j){
  const auto& a=r.texts[i];const auto& b=r.texts[j];
  assert(a.x+r.getTextWidth(a.font,a.value.c_str())<=b.x || b.x+r.getTextWidth(b.font,b.value.c_str())<=a.x || a.y+22<=b.y || b.y+22<=a.y);
 }
}
int main(){
 for(int width:{480,800}){
  GlobalReadingStats stats;const auto today=readingStatsDayIndex({2024,3,1});
  for(unsigned n=0;n<365;++n)markReadingHistoryDay(stats.readingHistoryAnchorDay,stats.readingHistoryBits,today-n);
  auto before=stats.readingHistoryBits;MappedInputManager input;
  GfxRenderer r{width,width==480?800:480,{},{},{},{}};renderReadingHeatmapPage(r,&input,stats,true,{});
  std::set<int> rows;for(const auto& c:r.fills)rows.insert(c.y);
  assert(rows.size()==7); // Exactly one continuous week-column grid in BOTH orientations.
  int gridRight=0;std::set<int> columns;for(const auto& c:r.fills){gridRight=std::max(gridRight,c.x+c.w);columns.insert(c.x);}
  assert(columns.size()==14);
  assert(gridRight==width-20-2); // Full plot width after weekday band; 2px today-marker clearance.
  assert(r.fills.size()==96 && r.frames.size()==1 && r.pixels.empty());
  assert(r.texts.size()<=24); // One count, small month/weekday labels, no paragraphs/legend/range.
  for(const auto& t:r.texts){assert(t.x>=0 && t.y>=64 && t.x+r.getTextWidth(SMALL_FONT_ID,t.value.c_str())<=width);}
  for(size_t i=0;i<r.texts.size();++i)for(size_t j=i+1;j<r.texts.size();++j){
   const auto& a=r.texts[i];const auto& b=r.texts[j];
   bool separate=a.x+r.getTextWidth(a.font,a.value.c_str())<=b.x || b.x+r.getTextWidth(b.font,b.value.c_str())<=a.x || a.y+r.getLineHeight(a.font)<=b.y || b.y+r.getLineHeight(b.font)<=a.y;
   if(!separate)fprintf(stderr,"OVERLAP %s (%d,%d) / %s (%d,%d)\n",a.value.c_str(),a.x,a.y,b.value.c_str(),b.x,b.y);
   assert(separate);
  }
  for(const auto& c:r.fills){assert(c.x>=0 && c.y>=64 && c.x+c.w<=width && c.y+c.h<r.height-60 && c.w>0 && c.h>0);}
  for(const auto& c:r.frames){assert(c.x>=0 && c.y>=64 && c.x+c.w<=width && c.y+c.h<r.height-60);}
  assert(stats.readingHistoryBits==before);
  GlobalReadingStats empty;GfxRenderer e{width,r.height,{},{},{},{}};renderReadingHeatmapPage(e,&input,empty,true,{});
  assert(e.fills.empty() && e.pixels.size()==96 && e.frames.size()==1);
  assert(e.texts.size()<=24);bool honestEmpty=false;for(const auto& t:e.texts)if(t.value=="No history")honestEmpty=true;assert(honestEmpty);
  validClock=false;GfxRenderer invalid{width,r.height,{},{},{},{}};renderReadingHeatmapPage(invalid,&input,empty,true,{});
  assert(invalid.fills.empty() && invalid.frames.empty() && invalid.pixels.empty());
  assert(invalid.texts.size()>=1 && invalid.texts[0].value=="Set clock");validClock=true;
  RecentReadingStats recent;recent.count=2;
  recent.books[0]={"/a.epub","Neutral Book A","missing",7200,{2024,2,28}};
  recent.books[1]={"/b.epub",std::string(180,'L'),"corrupt",60,{}};

  GfxRenderer cards{width,r.height,{},{},{},{}};placeholders.clear();opened.clear();
  renderReadingHeatmapPage(cards,&input,stats,true,recent);
  assert(placeholders.size()==2);bool lifetime=false,noTime=false;
  assert(placeholders[0].x==20 && placeholders[1].x==20);
  assert(placeholders[1].y>=placeholders[0].y+placeholders[0].height+8);
  int gridBottom=0;for(const auto& c:cards.fills)gridBottom=std::max(gridBottom,c.y+c.h);
  assert(placeholders[0].y>gridBottom);
  assert(placeholders[0].width+12+cards.getTextWidth(SMALL_FONT_ID,"1193046.5 h / 2 days")<=width-40);
  for(const auto& t:cards.texts)if(t.value=="2.0 h / 2 days" || t.value=="0.0 h / -- days")assert(t.x>20+placeholders[0].width);
  for(const auto& t:cards.texts){if(t.value=="2.0 h / 2 days")lifetime=true;if(t.value=="0.0 h / -- days")noTime=true;
   assert(t.x>=0 && t.x+cards.getTextWidth(SMALL_FONT_ID,t.value.c_str())<=width && t.y+22<cards.height-60);}
  assert(lifetime && noTime);
  for(auto label:{"Books year: 3*","Books month: 1*","Pages year: 9*","Pages month: 2*","* Partial: cached books, dated pages"}){
   bool found=false;for(const auto& t:cards.texts)if(t.value==label)found=true;assert(found);
  }
  for(const auto& c:cards.frames)assert(c.x>=0 && c.y>=64 && c.x+c.w<=width && c.y+c.h<cards.height-60);
  for(const auto& c:placeholders)assert(c.width>0 && c.height>0 && c.y+c.height<cards.height-60);
  assertLayout(cards);
  validClock=false;GfxRenderer invalidCards{width,r.height,{},{},{},{}};renderReadingHeatmapPage(invalidCards,&input,stats,true,recent);
  bool invalidLifetime=false;for(const auto& t:invalidCards.texts)if(t.value=="2.0 h / -- days")invalidLifetime=true;assert(invalidLifetime);validClock=true;
  for(size_t n=0;n<=2;++n){
   recent.count=n;recent.books[0].totalReadingSeconds=UINT32_MAX;
   recent.books[0].title="Über die Hügel – "+std::string(200,'X');
   for(size_t i=0;i<n;++i)recent.books[i].coverBmpPath="missing";
   GfxRenderer variant{width,r.height,{},{},{},{}};placeholders.clear();renderReadingHeatmapPage(variant,&input,stats,true,recent);
   assert(placeholders.size()==n);size_t totals=0;bool maximum=n==0;
   for(const auto& t:variant.texts){if(t.value=="1193046.5 h / 2 days")maximum=true;if(t.value.find(" h / ")!=std::string::npos || t.value=="0.0 h / -- days")++totals;
    assert(t.x+variant.getTextWidth(SMALL_FONT_ID,t.value.c_str())<=width-20 && t.y+22<variant.height-60);}
   assert(maximum && totals==n);assertLayout(variant);
   for(size_t i=1;i<n;++i)assert(placeholders[i].x==20 && placeholders[i].y>=placeholders[i-1].y+placeholders[i-1].height+8);
  }
 }
 for(int width:{480,800}){
  RecentReadingStats recent;recent.count=1;recent.books[0]={"/a","Days, not hours","missing",3600,{2024,3,1}};
  GlobalReadingStats stats;MappedInputManager input;
  struct DateCase {ReadingStatsDate start;const char* expected;};
  const DateCase cases[]={{{2024,3,1},"1.0 h / 0 days"},{{2024,2,29},"1.0 h / 1 days"},{{2024,2,28},"1.0 h / 2 days"},{{2023,12,31},"1.0 h / 61 days"},{{2000,1,1},"1.0 h / 8826 days"},{{2024,3,2},"1.0 h / -- days"}};
  maximumCounts=true;
  for(const auto& test:cases){
   recent.books[0].startDate=test.start;
   GfxRenderer r{width,width==480?800:480,{},{},{},{}};renderReadingHeatmapPage(r,&input,stats,true,recent);
   bool found=false;for(const auto& t:r.texts)if(t.value==test.expected)found=true;assert(found);assertLayout(r);
  }
  maximumCounts=false;
 }
 GlobalReadingStats tinyStats;MappedInputManager input;
 GfxRenderer tiny{160,240,{},{},{},{}};renderReadingHeatmapPage(tiny,&input,tinyStats,true,{});
 for(const auto& c:tiny.frames)assert(c.x>=0 && c.y>=0 && c.w>0 && c.h>0 && c.x+c.w<=tiny.width && c.y+c.h<tiny.height-60);
 for(const auto& c:tiny.pixels)assert(c.first>=0 && c.second>=0 && c.first<tiny.width && c.second<tiny.height-60);
 puts("PASS actual heatmap render: one grid portrait/landscape, 96 cells, bounded minimal labels, honest empty/invalid, read-only");
}
'''
if a.packed_fonts:
 harness=harness.replace('namespace EpdFontFamily {constexpr int BOLD=1;}', r'''
#include "EpdFontFamily.h"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "builtinFonts/inter_8_regular.h"
#include "builtinFonts/inter_10_regular.h"
#include "builtinFonts/inter_12_regular.h"
#pragma GCC diagnostic pop
const EpdFont smallFont(&inter_8_regular),ui10Font(&inter_10_regular),ui12Font(&inter_12_regular);
const EpdFontFamily smallFamily(&smallFont),ui10Family(&ui10Font),ui12Family(&ui12Font);
const EpdFontFamily& font(int f){return f==SMALL_FONT_ID?smallFamily:f==UI_12_FONT_ID?ui12Family:ui10Family;}
''')
 harness=harness.replace('int getLineHeight(int)const{return 22;}', 'int getLineHeight(int f)const{return font(f).getData(EpdFontFamily::REGULAR)->advanceY;}')
 harness=harness.replace('int getTextWidth(int f,const char* s)const{return std::string(s).size()*(f==SMALL_FONT_ID?8:12);}', 'int getTextWidth(int f,const char* s)const{int w=0,h=0;font(f).getTextDimensions(s,&w,&h,EpdFontFamily::REGULAR);return w;}')
 harness=harness.replace('std::string t(s);int n=w/(f==SMALL_FONT_ID?8:12);return int(t.size())>n?t.substr(0,n-3)+"...":t;', 'std::string t(s);while(!t.empty() && getTextWidth(f,t.c_str())>w)t.pop_back();return t;')
 harness=harness.replace('t.y+22', 't.y+r.getLineHeight(t.font)').replace('a.y+22', 'a.y+r.getLineHeight(a.font)').replace('b.y+22', 'b.y+r.getLineHeight(b.font)')

with tempfile.TemporaryDirectory(prefix='heatmap-render-' ,dir=os.environ.get('TMPDIR','/root/.hermes/cache/scratch')) as work:
 d=Path(work);(d/'render.cpp').write_text(harness)
 # Stub only SDK clock/settings headers for the real calendar utilities.
 (d/'HalClock.h').write_text('#pragma once\n#include <cstdint>\nstruct Clock { bool getDateTime(uint16_t&,uint8_t&,uint8_t&,uint8_t&,uint8_t&){return false;} }; inline Clock halClock;\n')
 (d/'CrossPointSettings.h').write_text('#pragma once\nstruct Settings { int clockUtcOffsetQ=48; }; inline Settings SETTINGS;\n')
 # The probe supplies the clock function, so compile production utility under a private renamed clock symbol.
 flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if a.sanitize else []
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',*flags,'-include','cstdio','-DgetCurrentLocalReadingStatsDateTime=unusedProductionClock','-I'+str(d),'-I'+str(R/'src/activities/reader'),'-c',str(R/'src/activities/reader/ReadingStatsUtils.cpp'),'-o',str(d/'utils.o')],check=True)
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',*flags,'-I'+str(R/'src/activities/reader'),'-I'+str(R/'lib/EpdFont'),'-I'+str(R/'lib/Utf8'),str(d/'render.cpp'),str(d/'utils.o'),*([str(R/'lib/EpdFont/EpdFont.cpp'),str(R/'lib/EpdFont/EpdFontFamily.cpp'),str(R/'lib/Utf8/Utf8.cpp')] if a.packed_fonts else []),'-o',str(d/'render')],check=True)
 subprocess.run([str(d/'render')],check=True)

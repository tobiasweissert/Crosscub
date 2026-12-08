#include <GfxRenderer.h>
#include <FontCacheManager.h>
#include <FontDecompressor.h>
#include <cstdio>
#include <cmath>
extern "C" {
#include "lauxlib.h"
}
#include <builtinFonts/inter_8_regular.h>
static EpdFont f_inter_8_regular(&inter_8_regular);
#include <builtinFonts/inter_10_regular.h>
static EpdFont f_inter_10_regular(&inter_10_regular);
#include <builtinFonts/inter_10_bold.h>
static EpdFont f_inter_10_bold(&inter_10_bold);
#include <builtinFonts/inter_12_regular.h>
static EpdFont f_inter_12_regular(&inter_12_regular);
#include <builtinFonts/inter_12_bold.h>
static EpdFont f_inter_12_bold(&inter_12_bold);
#include <builtinFonts/lexenddeca_16_regular.h>
static EpdFont f_lexenddeca_16_regular(&lexenddeca_16_regular);
#include <builtinFonts/lexenddeca_16_bold.h>
static EpdFont f_lexenddeca_16_bold(&lexenddeca_16_bold);
static HalDisplay display(800,480);
struct Runner{GfxRenderer renderer_;Runner():renderer_(display){renderer_.begin();}};
static Runner runner;static Runner*s_activeRunner=&runner;
static FontCacheManager cache(runner.renderer_.getFontMap(),runner.renderer_.getSdCardFonts(),runner.renderer_.getTtfFonts());
static FontDecompressor decompressor;
#define SMALL_FONT_ID 8
#define UI_10_FONT_ID 10
#define UI_12_FONT_ID 12
#define LEXENDDECA_10_FONT_ID 10
#define LEXENDDECA_12_FONT_ID 12
#define LEXENDDECA_14_FONT_ID 16
#define LEXENDDECA_16_FONT_ID 16
#define BITTER_10_FONT_ID 10
#define BITTER_12_FONT_ID 12
#define BITTER_14_FONT_ID 16
#define BITTER_16_FONT_ID 16
extern "C" void prod_bounds(int w,int h){auto&r=runner.renderer_;r.setOrientation(w<h?GfxRenderer::Portrait:GfxRenderer::LandscapeCounterClockwise);
r.insertFont(8,EpdFontFamily(8,&f_inter_8_regular));r.insertFont(10,EpdFontFamily(10,&f_inter_10_regular,&f_inter_10_bold));r.insertFont(12,EpdFontFamily(12,&f_inter_12_regular,&f_inter_12_bold));r.insertFont(16,EpdFontFamily(16,&f_lexenddeca_16_regular,&f_lexenddeca_16_bold));cache.setFontDecompressor(&decompressor);r.setFontCacheManager(&cache);r.clearScreen();}

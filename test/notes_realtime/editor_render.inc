extern "C" {
#include "lualib.h"
}
// The Lua binding and bitmap pixel loop are inserted verbatim by the recipe.
static int fixture_read(lua_State* L) {
 const char* name=luaL_checkstring(L,1);int max=luaL_checkinteger(L,2);
 FILE*f=fopen(name,"rb");if(!f)return 0;std::string b;int c;
 while((c=fgetc(f))!=EOF&&int(b.size())<max)b+=char(c);fclose(f);
 lua_pushlstring(L,b.data(),b.size());return 1;
}
static int fixture_device(lua_State*L){lua_pushliteral(L,"sticky");return 1;}
static int fixture_update(lua_State*){return 0;}
static int fixture_capture(lua_State*L){
 auto&r=runner.renderer_;const char*p=luaL_checkstring(L,1);FILE*f=fopen(p,"wb");assert(f);
 int w=r.getScreenWidth(),h=r.getScreenHeight();fprintf(f,"P5\n%d %d\n255\n",w,h);
 for(int y=0;y<h;y++)for(int x=0;x<w;x++)fputc(r.isPixelBlack(x,y)?0:255,f);fclose(f);return 0;
}
static int fixture_geometry(lua_State*){
 MappedInputManager input;KeyboardEntryActivity a(runner.renderer_,input,"",std::string(200,'W'));
 a.setNotesEditor(true);a.text="AVATAR";a.paintSnapshot(1,false,false,0,-1,std::string::npos,false,90);
 const int kerned=18+runner.renderer_.getTextAdvanceX(UI_12_FONT_ID,"AV",EpdFontFamily::REGULAR)-runner.renderer_.getTextAdvanceX(UI_12_FONT_ID,"V",EpdFontFamily::REGULAR);
 assert(observedCursorX==kerned && a.snapshotTouch(1,false,kerned,100,-1,false,90)==1 && "kerning must agree between painted caret and touch");
 a.text="ab אב cd";a.paintSnapshot(3,false,false,0,-1,std::string::npos,false,90);
 const int expected=18+runner.renderer_.getTextAdvanceX(UI_12_FONT_ID,"ab בא",EpdFontFamily::REGULAR);
 assert(observedCursorX==expected && "mixed RTL caret must follow actual reordered glyphs");
 assert(a.snapshotTouch(3,false,expected,100,-1,false,90)==3 && "mixed RTL tap must target the drawn glyph boundary");
 a.text=std::string(200,'W');auto s=a.text;int end=a.lineBreakEnd(s,0,runner.renderer_.getScreenWidth()-36);
 assert(a.snapshotVertical(end+3,false,-1,-1,false,90)==3 && "Notes vertical navigation must use painted wrap width");return 0;
}
static int fixture_caret(lua_State*L){
 lua_pushinteger(L,observedCursorX);lua_pushinteger(L,observedCursorY);
 lua_pushinteger(L,runner.renderer_.getLineHeight(UI_12_FONT_ID));return 3;
}
int main(int argc,char**argv){
 assert(argc==3);prod_bounds(atoi(argv[2]),atoi(argv[2])==480?800:480);
 lua_State*L=luaL_newstate();luaL_openlibs(L);lua_newtable(L);
 #define REG(n,f) lua_pushcfunction(L,f);lua_setfield(L,-2,n)
 REG("rect",l_rect);REG("rounded_rect",l_roundedRect);REG("get_bounds",l_getBounds);
 REG("bitmap",bitmap);REG("read_file",fixture_read);REG("get_device",fixture_device);REG("request_update",fixture_update);
 ink::keyboard::registerPaint(L,runner.renderer_);lua_setglobal(L,"smudge");
 lua_pushcfunction(L,fixture_capture);lua_setglobal(L,"capture");
 lua_pushcfunction(L,fixture_caret);lua_setglobal(L,"caret");
 lua_pushcfunction(L,fixture_geometry);lua_setglobal(L,"geometry");
 int rc=luaL_dofile(L,argv[1]);if(rc)fprintf(stderr,"%s\n",lua_tostring(L,-1));lua_close(L);return rc?1:0;
}

#include <stdio.h>
#include <stdlib.h>

#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
static size_t live, peak;
static void* bounded(void* ud, void* p, size_t old, size_t n) {
  (void)ud;
  if (!p) old = 0;
  if (!n) {
    free(p);
    live -= old;
    return NULL;
  }
  if (n > 2097152 - (live - old)) return NULL;
  void* q = realloc(p, n);
  if (q) {
    live = live - old + n;
    if (live > peak) peak = live;
  }
  return q;
}
static int read_asset(lua_State* L) {
  const char* path = luaL_checkstring(L, 1);
  size_t cap = (size_t)luaL_checkinteger(L, 2);
  FILE* f = fopen(path, "rb");
  if (!f) {
    lua_pushnil(L);
    return 1;
  }
  luaL_Buffer b;
  char* p = luaL_buffinitsize(L, &b, cap);
  size_t n = fread(p, 1, cap, f);
  fclose(f);
  luaL_pushresultsize(&b, n);
  return 1;
}
int main(int argc, char** argv) {
  lua_State* L = lua_newstate(bounded, NULL);
  if (!L) return 2;
  luaL_requiref(L, "_G", luaopen_base, 1);
  lua_pop(L, 1);
  luaL_requiref(L, "table", luaopen_table, 1);
  lua_pop(L, 1);
  luaL_requiref(L, "string", luaopen_string, 1);
  lua_pop(L, 1);
  luaL_requiref(L, "math", luaopen_math, 1);
  lua_pop(L, 1);
  lua_pushcfunction(L, read_asset);
  lua_setglobal(L, "read_asset");
  int rc = argc == 2 ? luaL_dofile(L, argv[1]) : 1;
  if (rc) fprintf(stderr, "%s\n", lua_tostring(L, -1));
  lua_close(L);
  if (live) return 3;
  printf("Notes VM peak=%zu cap=2097152 bytes\n", peak);
  return rc ? 1 : 0;
}

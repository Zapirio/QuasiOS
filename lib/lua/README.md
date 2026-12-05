# Lua 5.4.7 for QuasiOS

Official Lua 5.4.7 sources from https://www.lua.org/ftp/lua-5.4.7.tar.gz
(sha256 9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30),
MIT license (see the end of `src/lua/lua.h`).

- `src/lua_onefile.cpp` builds the interpreter as one C++ file (errors become
  C++ exceptions, so firmware objects are cleaned up).
- Removed: `lua.c`, `luac.c`, `liolib.c`, `loslib.c`, `ldblib.c`, `loadlib.c`,
  `linit.c` (files, OS access, debug, module loading: not for script apps).
- Changed: `LUA_32BITS` set to 1 in `src/lua/luaconf.h` (no FPU on the ESP32-C6).

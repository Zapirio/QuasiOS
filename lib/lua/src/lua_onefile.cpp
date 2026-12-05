// Lua 5.4.7 for QuasiOS, compiled in ONE file and as C++.
// As C++, a Lua error is a C++ exception (LUAI_THROW in ldo.c) instead of a
// longjmp, so the destructors of the firmware's objects (String...) still run
// when a script fails inside a system function: no leaked memory.
// Left out on purpose (they reach files, the OS or the interpreter's insides,
// and script apps must not): lua.c luac.c liolib.c loslib.c ldblib.c loadlib.c linit.c.
// Changes to the sources: LUA_32BITS = 1 in luaconf.h; in ldo.c a coroutine
// yield is a longjmp, not a C++ throw (a throw costs ~90 ms on an ESP32-C6).
// The C++ headers first: some Lua files define short macros (e.g. "next" in
// llex.c) that would break the standard headers included after them.
#include <cctype>
#include <cerrno>
#include <cfloat>
#include <climits>
#include <clocale>
#include <cmath>
#include <csetjmp>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>
#define LUA_CORE
#define LUA_LIB
#include "lua/lprefix.h"
#include "lua/lzio.c"
#include "lua/lctype.c"
#include "lua/lopcodes.c"
#include "lua/lmem.c"
#include "lua/lundump.c"
#include "lua/ldump.c"
#include "lua/lstate.c"
#include "lua/lgc.c"
#include "lua/llex.c"
#include "lua/lcode.c"
#include "lua/lparser.c"
#include "lua/ldebug.c"
#include "lua/lfunc.c"
#include "lua/lobject.c"
#include "lua/ltm.c"
#include "lua/lstring.c"
#include "lua/ltable.c"
#include "lua/ldo.c"
#include "lua/lvm.c"
#include "lua/lapi.c"
#include "lua/lauxlib.c"
#include "lua/lbaselib.c"
#include "lua/lcorolib.c"
#include "lua/lmathlib.c"
#include "lua/lstrlib.c"
#include "lua/ltablib.c"
#include "lua/lutf8lib.c"

#!/bin/sh
# Every function in the map has a size. One without (size=0x0) used to be translated as an
# empty function: calls to it did nothing. Two battle constructors were like that, so the
# monster list was never set up ("Slime x12") and the first Attack crashed (v0.1-nightly8).
cd "$(dirname "$0")/.."
bad=$(grep -rn "kind:function([a-z]*,size=0x0[,)]" games/*/*/arm9 games/*/*/arm7 2>/dev/null)
if [ -n "$bad" ]; then echo "FAIL function_map: functions without a size:"; echo "$bad"; exit 1; fi
echo "ok   function_map: every function has a size"

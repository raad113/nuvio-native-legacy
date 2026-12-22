#!/bin/bash
# tools/mem-android.sh libmain.so: the 32-bit core must copy memory with the system's routines (NEON), not with
# the plain ones inside the Rust library (see CMakeLists.txt). Prints which it uses; 1 when it is the slow ones.
set -eu
so="${1:?mem-android: libmain.so (armeabi-v7a)}"
if readelf --dyn-syms -W "$so" | grep -qE "UND __aeabi_memcpy\b"; then echo "mem-android: ok, the system's"; else
  echo "mem-android: SLOW, the core's own __aeabi_memcpy"; exit 1; fi

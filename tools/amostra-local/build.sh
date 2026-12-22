# Names for the static functions in a slow-frame log WITHOUT the build's symbols (their artifact host may be blocked):
#  1. NDK r27c (dl.google.com) in /tmp/cwt/ndk; the release APK's lib/armeabi-v7a/libmain.so in /tmp/cwt/sym/apk/
#  2. COMMIT=<sha of that release> bash build.sh  (the same sources, keys left out)
#  3. copy casar.py to /tmp/cwt/sym, then: bash nomes2.sh LOG   (the numbers in casar.py say how well they match)
# RUST-mem* in nomes2.sh is the address range of the Rust memcpy of 3.1.6 only.
set -e
W=/tmp/cwt/sym/w; rm -rf $W; mkdir -p $W/inc/SDL2 $W/o; git -C $(cd "$(dirname "$0")/../.." && pwd) archive ${COMMIT:?the commit of the build} src | tar x -C $W
B=${ANDROID_NDK_HOME:-/tmp/cwt/ndk/android-ndk-r27c}/toolchains/llvm/prebuilt/linux-x86_64/bin
cp /usr/include/SDL2/*.h $W/inc/SDL2/ 
# Android's SDL config instead of the desktop one
rm -f $W/inc/SDL2/SDL_config.h $W/inc/SDL2/_real_SDL_config.h
curl -sfL https://raw.githubusercontent.com/libsdl-org/SDL/release-2.30.9/include/SDL_config_android.h -o $W/inc/SDL2/SDL_config.h
sed -i 's/#include "SDL_config_android.h"//' $W/inc/SDL2/SDL_config.h
cd $W; for k in NV_SUPABASE_URL NV_SUPABASE_ANON_KEY NV_TV_LOGIN_BASE NV_TRAKT_CLIENT_ID NV_TRAKT_CLIENT_SECRET NV_SIMKL_CLIENT_ID NV_SIMKL_APP NV_TMDB_API_KEY NV_SEEKR_API_KEY NV_REC_URL NV_DISCORD_CLIENT_ID NV_CLEANSTREAM_URL NV_VERSAO; do echo "#define $k \"abcdefgh\""; done > keys.h
ls src/*.c src/dts/*.c | grep -vE '/(video_tizen|video_tpk|tpk)\.c$' > list
sort -o list list
xargs -P$(nproc) -I{} sh -c 'o=o/$(echo {} | tr / _).o; '$B'/armv7a-linux-androideabi24-clang -mthumb -march=armv7-a -g -DANDROID -fdata-sections -ffunction-sections -funwind-tables -fstack-protector-strong -no-canonical-prefixes -D_FORTIFY_SOURCE=2 -Wformat -fPIC -DNV_ANDROID -DNV_TOUCH_UI -Dmain_EXPORTS -Isrc -Iinc -Iinc/SDL2 -O2 -gline-tables-only -w -include keys.h -DNDEBUG -c {} -o $o 2>>err || echo FAIL {}' < list

$B/armv7a-linux-androideabi24-clang -shared -o libmain.so $(sed 's#/#_#g;s#^#o/#;s#$#.o#' list) -Wl,--unresolved-symbols=ignore-all -Wl,--gc-sections -Wl,-Bsymbolic -Wl,--wrap=pthread_create -Wl,--wrap=SDL_CreateThread -Wl,--wrap=fclose -Wl,--wrap=rename -lGLESv2 -lEGL -llog -landroid -ljnigraphics -lz -lm -ldl

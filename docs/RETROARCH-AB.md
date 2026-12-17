# ARM926 update experiment

Run after [the stock comparison](BETA2.md). Use the same restored root,
options, generated media, SDL dummy and isolated ALSA null. Each row changes
one component. No experiment modifies the image.

|Change and reason|Stock|Experiment|Decision|
|---|---|---|---|
|RetroArch 1.19.1 with the five Miyoo patches, check failed loads and teardown|MAME 2000 and ChaiLove crash. PrBoom crashes on exit. Gearboy passes four launches|Same crashes. Same SRAM sequence 0/1/1/0, A marker, state reload, SDL, PCM and R1 exit. FCEUmm, Gong, Lutro and paired PocketCDG still complete|No demonstrated fix. Keep 1.16.0|
|FreeChaF 76c7a84, investigate missing string_to_lower|Minimal probe cannot link. RetroArch runs with experimental HLE|Probe now links and reports 120/0/88200. RetroArch still uses HLE and exits cleanly|Improvement limited to the probe. No hardware evidence|
|Lutro 7784e02, investigate Lua rejection|Complete main.lua succeeds on stock RetroArch|Same frontend result with newer Lutro and PhysFS fallback|Fix the fixture. Keep stock|

Use absolute paths without spaces from the stock recipe. The following
builds use Zig 0.15.2 instead of the original GCC. Toolchain effects cannot
be separated from version changes. Do not infer frame rate or adopt these
binaries. No cross-version state portability claim.

```bash
set -eu
kit=$PWD
lab=$scratch/ab
mkdir "$lab"
cd "$lab"
curl -fsSL https://codeload.github.com/libretro/RetroArch/tar.gz/refs/tags/v1.19.1 -o newer.tgz
echo '504a3a8a6e5861eb43a61be8339f61183e7ea940c1ff68ac2a2f57d35c67f8ff  newer.tgz' | sha256sum -c -
tar xzf newer.tgz
for patchfile in "$scratch"/sources/recipes/package/retroarch/*.patch; do
    patch --batch -d RetroArch-1.19.1 -p1 <"$patchfile"
done
dpkg-deb -x "$work/alsa-dev.deb" ra-lib
ln -s "$work/tools/usr/include/SDL" ra-lib/usr/include/SDL
ln -s "$root/usr/lib/flip-miyoo/libSDL-1.2.so.0" ra-lib/libSDL.so
ln -s "$root/usr/lib/libasound.so.2" ra-lib/libasound.so
ln -s "$root/usr/lib/libz.so.1" ra-lib/libz.so
arm="zig cc -target arm-linux-musleabi -mcpu=arm926ej_s"
(
    cd RetroArch-1.19.1
    export CPATH= LIBRARY_PATH=
    sed -i 's/-march=armv5te -mtune=arm926ej-s //;s/ -flto//g;s/-Ofast/-Os/g;s/ -fsingle-precision-constant//g;s/-O2 /-Os /;s/-fno-PIC/-fPIC/' Makefile.miyoo
    cc="$arm -I$lab/ra-lib/usr/include -Ilibretro-common/include/compat/zlib -I$work/tools/usr/include/SDL -Wno-date-time -Wno-error=implicit-function-declaration -Wno-error=incompatible-function-pointer-types"
    make STAGING_DIR="$lab/ra-lib" -j3 -f Makefile.miyoo CC="$cc" CXX="$cc" \
        LINK="$cc -dynamic -static-libgcc -L$lab/ra-lib" GCW0_SDL_CONFIG=true \
        GCW0_FREETYPE_CONFIG=true SDL_DINGUX_LIBS=-lSDL
)
git clone https://github.com/libretro/FreeChaF.git freechaf
git -C freechaf checkout --detach 76c7a84f1f7e80f3e6f2bba96fe100cb24e99124
git -C freechaf submodule update --init
git clone https://github.com/libretro/libretro-lutro.git lutro
git -C lutro checkout --detach 7784e02033bf9d786ba55ea1fd33cb0c06fc66b4
# GCC-style atomic add was unresolved on ARMv5. Use PhysFS's own lock path.
sed -i '116c#elif 0 /* ARMv5: use the PhysFS lock fallback */' lutro/deps/physfs/physfs_internal.h
for core in freechaf lutro; do
    make -C "$core" -j3 platform=unix CC="$arm -static-libgcc" AR="zig ar rcu" \
        LDFLAGS="$root/lib/libgcc_s.so.1"
done
cd "$kit"
new=$lab/RetroArch-1.19.1/retroarch
python3 tests/test_games_arm.py "$root" "$work/tools/usr/include" "$new" 1.19.1
for frontend in "$root/bin/retroarch" "$new"; do
    TEST_FRONTEND=1 FRONTEND="$frontend" python3 tests/cores/catalog.py "$root" "$headers" \
        gearboy fceumm gong mame2000 chailove prboom lutro pocketcdg
done
TEST_CORES="$lab/freechaf" python3 tests/cores/catalog.py "$root" "$headers" freechaf
for core in freechaf lutro; do
    TEST_FRONTEND=1 TEST_CORES="$lab/$core" python3 tests/cores/catalog.py "$root" "$headers" "$core"
done
```

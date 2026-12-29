#!/usr/bin/env bash
# Run as an ordinary Linux user. No SD image or physical devices are touched.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

compile() {
    local name=$1
    shift
    gcc -Wall -Wextra -Werror -Isrc -Isrc/music "$@" -o "$work/$name"
}

for test in boot_setup games rootfs serial shutdown splash swap theme_contrast usb; do
    python3 "tests/test_$test.py"
done

python3 scripts/check-games-licenses.py
python3 tests/test_public_core_preflight.py
python3 tests/test_bundle_cores.py
python3 tests/test_bundle_sources.py
python3 tests/v90-vm/test_bench.py

compile storage src/storage.c
python3 tests/test_storage_guards.py "$work/storage"

compile storage-cache src/storage.c tests/test_storage_cache.c \
    -Wl,--wrap={open,pread,fstat,ioctl}
python3 tests/test_storage_cache.py "$work/storage-cache"

shared=(src/{screen,theme,battery,keypad}.c)
compile launcher -D_GNU_SOURCE src/{launcher,games,apps,app-profile}.c "${shared[@]}"
python3 tests/test_launcher.py "$work/launcher"
compile ui -D_GNU_SOURCE tests/test_ui.c src/{theme,battery}.c
"$work/ui"
python3 tests/test_launcher_exec.py
compile games-catalog tests/test_games_catalog.c
mkdir "$work/games"
"$work/games-catalog" "$work/games"
compile editor tests/test_editor.c src/editor.c -Wl,--wrap={write,fsync,renameat}
mkdir "$work/edits"
"$work/editor" "$work/edits"
compile explorer -D_GNU_SOURCE tests/test_explorer.c src/editor.c "${shared[@]}"
mkdir "$work/files"
"$work/explorer" "$work/files"
compile menu src/{menu,sound,settings}.c "${shared[@]}"
python3 tests/test_menu.py "$work/menu"
compile homebrew -D_GNU_SOURCE tests/test_homebrew.c src/{ipk,keypad,app-profile}.c -lz
python3 tests/test_homebrew.py "$work/homebrew"
python3 tests/test_config_save.py
compile apps -D_GNU_SOURCE tests/test_apps.c src/{apps,battery,app-profile}.c
python3 tests/test_apps.py "$work/apps"
compile app-profile -D_GNU_SOURCE tests/test_app_profile.c src/apps.c
mkdir "$work/profiles"
"$work/app-profile" "$work/profiles"
compile menu.o '-DFLIP_RUN="."' -Dmain=menu_main -c src/menu.c
compile screen tests/test_screen.c "$work/menu.o" src/{screen,theme,battery,sound,settings}.c \
    -Wl,--wrap={open,close,ioctl,mmap,munmap,system,read}
"$work/screen"
compile settings '-DFLIP_RUN="."' tests/test_settings.c src/{sound,theme,settings}.c -Wl,--wrap=fsync
compile sound '-DFLIP_RUN="."' tests/test_sound.c "$work/menu.o" src/{sound,settings}.c "${shared[@]}" \
    -Wl,--wrap={open,ioctl,screen_light,screen_set_light}
compile theme '-DFLIP_RUN="."' tests/test_theme.c src/{theme,settings}.c
for name in library title buttons; do
    compile "$name" "tests/music/test_$name.c" "src/music/$name.c"
done
compile mapping tests/music/test_button_menu.c src/music/{button-menu,buttons}.c
for name in settings sound theme library buttons mapping; do
    mkdir "$work/$name-data"
    "$work/$name" "$work/$name-data"
done
"$work/title"

export ALSA_CONFIG_PATH="$PWD/tests/alsa-null.conf"
compile player tests/music/test_player.c src/music/player.c -lmpg123 -lasound
for rate in 22050 44100 48000; do
    channels=2
    if [[ $rate == 22050 ]]; then channels=1; fi
    ffmpeg -loglevel error -f lavfi -i "sine=duration=3:sample_rate=$rate" \
        -ac "$channels" "$work/s-$rate.mp3"
done
printf 'invalid audio' > "$work/bad.mp3"
"$work/player" "$work"

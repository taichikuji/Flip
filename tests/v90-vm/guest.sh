#!/bin/sh
set -eu
bb=/bin/busybox
cd /mnt
IFS= read -r core < core
IFS= read -r rom < rom
IFS= read -r frames < frames
IFS= read -r audio < audio
IFS= read -r swap < swap
IFS= read -r no_auto_state < no_auto_state
"$bb" mount -t sysfs sysfs /sys
"$bb" mount -t tmpfs -o size=2M tmpfs /run
"$bb" hostname flip-vm
mkdir -p home out
if [ "$swap" = 1 ]; then
    "$bb" mkswap /dev/vdc
    "$bb" swapon /dev/vdc
fi
echo FLIPVM_READY
"$bb" uname -a
"$bb" cat /proc/cpuinfo
"$bb" grep -E '^(MemTotal|MemAvailable|Slab|SwapTotal):' /proc/meminfo
"$bb" awk '$1 == "pswpin" || $1 == "pswpout"' /proc/vmstat
"$bb" sed '/^audio_device =\|^system_directory =\|^rgui_config_directory =\|^config_save_on_exit =/d' /etc/retroarch.cfg > test.cfg
{
  echo 'audio_device = "lab"'
  echo 'system_directory = "/mnt/bios"'
  echo 'rgui_config_directory = "/mnt/home"'
  echo 'config_save_on_exit = "false"'
} >> test.cfg
if [ "$no_auto_state" = 1 ]; then
    "$bb" sed -i 's/^savestate_auto_save = .*/savestate_auto_save = "false"/' test.cfg
fi
if [ "$audio" = 1 ]; then
    printf '%s\n' 'pcm.lab { type file; slave.pcm "null"; file "/mnt/sound.raw"; format "raw"; }' 'pcm.null { type null; }' > alsa.conf
else
    echo 'pcm.lab { type null; }' > alsa.conf
fi
export HOME=/mnt/home XDG_CONFIG_HOME=/mnt/home SDL_VIDEODRIVER=dummy ALSA_CONFIG_PATH=/mnt/alsa.conf
export LD_LIBRARY_PATH=/usr/lib/flip-miyoo:/usr/lib
so="/usr/lib/libretro/${core}_libretro.so"
[ ! -f /mnt/override.so ] || so="/mnt/override.so"
before=$("$bb" cut -d' ' -f1 /proc/uptime)
echo "FLIPVM_GAME_START guest_s=$before"
LD_PRELOAD=/mnt/trace.so LD_BIND_NOW=1 /bin/retroarch -v --config /mnt/test.cfg --max-frames="$frames" \
    -L "$so" "/mnt/games/$rom" > /mnt/retroarch.log 2>&1 &
pid=$!
(
    while [ -r /proc/$pid/status ]; do
        rss=$("$bb" awk '
            /^(VmHWM|VmRSS|RssAnon|RssFile|VmSwap|Pss):/{printf "%s=%s ",$1,$2}
            /^[0-9]+ \(/ {sub(/.*\) /, ""); split($0,c," "); printf "CpuTicks=%d ",c[12]+c[13]}
        ' "/proc/$pid/status" "/proc/$pid/smaps_rollup" "/proc/$pid/stat" 2>/dev/null || :)
        avail=$("$bb" awk '/^MemAvailable:/{print $2}' /proc/meminfo)
        printf '%s %s MemAvailable=%s\n' "$("$bb" cut -d' ' -f1 /proc/uptime)" "$rss" "$avail"
        "$bb" sleep 0.25
    done
) > /mnt/memory.log &
monitor=$!
status=0
wait "$pid" || status=$?
after=$("$bb" cut -d' ' -f1 /proc/uptime)
kill "$monitor" 2>/dev/null || :
wait "$monitor" 2>/dev/null || :
echo "FLIPVM_GAME_END status=$status guest_s=$after"
"$bb" awk '$1 == "pswpin" || $1 == "pswpout"' /proc/vmstat
"$bb" dmesg > /mnt/dmesg.log
"$bb" grep -Ei 'oom-kill|out of memory|killed process' /mnt/dmesg.log || :
"$bb" sync
echo FLIPVM_DONE

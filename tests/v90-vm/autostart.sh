# Only run in boot.py's disposable VersatilePB lab.
set -eu
busybox grep -q 'init=/bin/sh' /proc/cmdline
[ -f /run/flip-data.mounted ]
d=/run/flip-data
stamp() { read -r t rest < /proc/uptime; echo "LAB $1 $t"; }
mkdir -p "$d/RetroArch" /dev/snd
if [ "$mode" = damaged ]; then
    mkdir "$d/RetroArch/retroarch.cfg"
else
    : > "$d/RetroArch/retroarch.cfg"
fi
echo autostart=1 > "$d/.flip-launch-config"
echo Probe.gb > "$d/.flip-recent-v1"
printf '[Probe.gb]\ncore=gearboy\n' > "$d/Config/Games.ini"
if [ "$mode" != no-audio ]; then
    for node in controlC0 pcmC0D0p; do busybox mknod /dev/snd/$node c 1 3; done
fi
[ "$mode" != missing ] || echo Missing.gb > "$d/.flip-recent-v1"
mkdir -p "$d/RetroArch/saves/Probe.gb" "$d/RetroArch/states/Probe.gb"
echo save > "$d/RetroArch/saves/Probe.gb/keep"
echo state > "$d/RetroArch/states/Probe.gb/keep"
sha256sum "$d/ROMs/Probe.gb" "$d/Config/Games.ini" "$d/.flip-launch-config" "$d/.flip-recent-v1" "$d"/RetroArch/*/Probe.gb/keep > /run/check
echo 'pcm.default { type null }' > /run/alsa.conf
# Keep the ELF on SquashFS. Only the bind-mounted wrapper sees fake devices.
: > /run/ra
mount -o bind /bin/retroarch /run/ra
cat >/run/frontend <<'EOF'
#!/bin/sh
[ ! -e /run/no-display ] || exec sleep 60
exec 8<>/dev/fb0
if [ -e /run/stall ]; then exec sleep 60; fi
export SDL_VIDEODRIVER=dummy ALSA_CONFIG_PATH=/run/alsa.conf
frames=120
[ ! -e /run/long ] || frames=900
exec /run/ra -v --max-frames="$frames" "$@"
EOF
busybox chmod 755 /run/frontend
mount -o bind /run/frontend /bin/retroarch
: > "/run/$mode"
if [ "$mode" = bypass ]; then stamp hold; sleep 1; fi
stamp start
/etc/flip-home </dev/tty1 > /run/log 2>&1 &
pid=$!
sleep 0.5
for i in $(busybox seq 1 100); do
    cmd=$(busybox tr '\000' ' ' < /proc/$pid/cmdline)
    case "$cmd" in
        *flip-launcher*--boot*) [ "$i" -lt 5 ] || break ;;
        *flip-launcher*) break ;;
    esac
    for ra in $(busybox pidof ra || :); do
        busybox grep -E 'VmHWM|VmSwap' /proc/$ra/status >> /run/rss || :
    done
    sleep 0.25
done
stamp finish
echo "LAB cmd $cmd"
[ ! -e /run/rss ] || busybox sort -k2nr /run/rss | busybox head -1
busybox tail -12 /run/log
cat /run/flip-boot.log
busybox grep -E 'pswp(in|out)' /proc/vmstat
if [ -f "$d/RetroArch/retroarch.cfg" ] && [ -s "$d/RetroArch/retroarch.cfg" ]; then
    busybox cmp /etc/retroarch.cfg "$d/RetroArch/retroarch.cfg" && echo LAB repaired
fi
sha256sum -c /run/check
# Home can briefly reacquire the DATA lock for a catalog scan.
for i in 1 2 3 4 5; do
    [ -d /run/flip-usb.lock ] || break
    sleep 0.25
done
[ ! -d /run/flip-usb.lock ] && echo LAB unlocked
echo LAB END

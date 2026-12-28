#!/usr/bin/env bash
# bench.sh <name> [KEY=VALUE...]: on the phone, menus -> Quick Race (or HP=1: the first Hot Pursuit event), then drives half a minute;
# prints fps per 5 s, the busiest threads with their cores, and errors. Plays with its own saves (test-saves/), never the player's.
# AI=<sec>: the game drives itself (NFS_AUTOPILOT=1) for that long after the first pictures.
# PGO=1, with an NFS_PGO=gen build: the profile of the driving goes to build/run/android-<name>/nfshp2.profraw.
cd "$(dirname "$0")/.."; N=$1; shift; R=build/run/android-$N; L=$R/log.txt; mkdir -p $R
export PATH=${ANDROID_HOME:-$HOME/Android/sdk}/platform-tools:$PATH
A=local.nfshp2; F=/sdcard/Android/data/$A/files; P=$F/test-pad.txt
adb shell pidof $A >/dev/null && { echo "the game is already running on the phone"; exit 1; }
trap 'adb shell am force-stop $A' EXIT
adb shell "[ -d $F/test-saves ]" || adb push build/test/saves/UDATA $F/test-saves/UDATA 2>&1 | tail -1    # a made profile
adb shell ": > $P; rm -f $F/game.log"
[ -z "${AI:-}" ] || set -- NFS_AUTOPILOT=1 "$@"
printf '%s\n' RECOMP_SAVE_DIR=$F/test-saves RECOMP_PAD_LIVE=$P RECOMP_PB_REPORT_MS=5000 "$@" > $R/env.txt; adb push $R/env.txt $F/test-env.txt >/dev/null 2>&1
adb shell am start -n $A/.GameActivity >/dev/null; : > $L
log() { adb exec-out cat $F/game.log > $L 2>/dev/null; adb shell pidof $A >/dev/null || { echo "the game ended"; tail -5 $L; exit 1; }; }
press() { for b; do case $b in [0-9]*) sleep $b;; *) adb shell "echo $b >> $P"; sleep .3;; esac; done; }
shot() { adb exec-out screencap -p > $R/$1.png; }
sleep "${BOOT:-7}"; press start 3 start 3 start 3 start 5 a 2; log; shot menu
if [ -n "${HP:-}" ]; then press a 3 a 3 a 3 a 3 a 3 a 3 a "${LOAD:-12}"; else press up 1.5 a "${LOAD:-13}"; fi; shot load; press a 4 a 1; log
B=$(grep -ac . $L); [ -z "${PGO:-}" ] || adb shell "rm -f $F/nfshp2.profraw; touch $F/pgo-reset"
G=a:14000; [ -z "${AI:-}" ] || G=0; press $G 5; shot drive1; press 6
adb shell 'p=$(pidof '$A'); for t in /proc/$p/task/*; do echo "$(sed "s/.*) //" $t/stat | cut -d" " -f12,13,37) $(cat $t/comm)"; done' 2>/dev/null \
  | awk '{print $1+$2, "cpu"$3, $4}' | sort -rn | head -7
if [ -z "${AI:-}" ]; then press 2 x:1500 1.5 lright:800 a:14000 13; else press "$AI"; fi; log; shot drive2
[ -z "${PAUSE:-}" ] || { press start 2; log; shot pause; }
[ -z "${PGO:-}" ] || { adb shell "touch $F/pgo-write"; sleep 5; adb pull $F/nfshp2.profraw $R/ 2>&1 | tail -1; adb shell rm $F/nfshp2.profraw; }
tail -n +$B $L | grep -aoE 'counters [0-9]+ s[^:]*: flips [0-9]+ \([0-9.]+/s\)|executor [0-9.]+ ms busy \+ [0-9.]+ ms waiting'
grep -aE 'FAULT|\[FPU\]|\[ICALL\] (Failed|target)|\[UNIMPL|\[TOUCH\]|big cores:|VK_ERROR|DEVICE_LOST|HANG|AUTOPILOT' $L | sort | uniq -c | cut -c1-200 | head -12

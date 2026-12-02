#!/bin/sh
# Copyright (C) 2026 eos
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The map's network request for eos-wifi-policy (src/wifirequest.h, p-conn WO-3), on the build host: a
# host C++ compiler builds tst_wifirequest.cpp; a fake dbus-send logs the signal and stays alive 2 s. Checks:
# the request file and its shared lock while held (the policy's test, flock -n -x, fails), one signal per
# change with the policy's path and member, the lock gone after the drop (also while the first signal's
# sender still runs: no descriptor leaked into it), gone when the process is killed, and nothing held or
# sent without the policy's folder. Needs flock (util-linux or BusyBox) and c++ (CXX=).
# usage: tests/wifirequest/run.sh      Ends with "PASS n FAIL m"; exit 1 when a check failed.
set -u
H=$(cd "$(dirname "$0")" && pwd)
D=$(mktemp -d) || exit 2
trap 'rm -rf "$D"' EXIT
pass=0 fail=0
ok() { pass=$((pass + 1)); echo "ok   $1"; }
bad() { fail=$((fail + 1)); echo "FAIL $1"; }
chk() { m=$1; shift; if "$@" > /dev/null 2>&1; then ok "$m"; else bad "$m"; fi; }
${CXX:-c++} -O1 -Wall -Werror -o "$D/tst" "$H/tst_wifirequest.cpp" || { echo "FAIL build"; echo "PASS 0 FAIL 1"; exit 1; }
cat > "$D/dbus-send" <<X
#!/bin/sh
echo "\$*" >> "$D/signals"
sleep 2
X
chmod +x "$D/dbus-send"
mkdir "$D/req"
export EOS_WIFI_REQUESTS="$D/req" EOS_WIFI_DBUS_SEND="$D/dbus-send"
nsig() { if [ -f "$D/signals" ]; then wc -l < "$D/signals" | tr -d ' '; else echo 0; fi; }
free() { flock -n -x "$D/req/map" true; }
held() { ! free; }
waitsig() { i=0; while [ "$(nsig)" -lt "$1" ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i + 1)); done; }

echo "== held while the map runs"
"$D/tst" map 1200 > "$D/out" &
p=$!
sleep 0.5
chk "take: held" grep -qx held "$D/out"
chk "the request file requests/map" test -f "$D/req/map"
chk "its shared lock: the policy's exclusive test fails" held
waitsig 1
chk "one signal" test "$(nsig)" = 1
chk "the signal: system bus, path and member of eos-wifi-policy" \
	grep -qx -- "--system --type=signal /org/asteroidos/eos/WifiPolicy org.asteroidos.eos.WifiPolicy.RequestsChanged" "$D/signals"
wait $p
chk "dropped: the lock is free (the first sender, still running, holds nothing)" free
waitsig 2
chk "a second signal at the drop" test "$(nsig)" = 2

echo "== killed: the kernel drops the lock with the process"
"$D/tst" map 20000 > /dev/null &
p=$!
sleep 0.5
chk "held" held
kill -9 $p; wait $p 2> /dev/null
chk "killed: the lock is free" free

echo "== no policy folder: nothing held, nothing sent"
n=$(nsig)
EOS_WIFI_REQUESTS="$D/none" "$D/tst" map 10 > "$D/out"
chk "none" grep -qx none "$D/out"
sleep 0.3
chk "no signal" test "$(nsig)" = "$n"
echo "PASS $pass FAIL $fail"
[ "$fail" = 0 ]

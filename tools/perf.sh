#!/bin/sh
# Measure milliseconds per update for games on the firmware simulator: builds a
# G_PERF copy (debug overlay, ID dev.p-<folder>) under build/perf and reads the
# overlay from the LCD captures. Four at a time.  sh tools/perf.sh IMAGE folder ...
export MSYS_NO_PATHCONV=1
cd "$(dirname "$0")/.." || exit 1
image=$1; shift
KEYS=${KEYS:-"wait:2000 select wait:3000 select wait:3000 6 wait:2000 select wait:2000 -6 wait:2000 select wait:2000"}
mkdir -p build/perf
one() {
  g=$1
  printf '#define G_PERF\n#include "../../%s/main.c"\n' "$g" > "build/perf/$g.c"
  data=; [ -f "$g/data.bin" ] && data="--data $g/data.bin"
  python -B -S ../firmware/apps/kit.py dev "build/perf/$g.c" --id "dev.p-$g" --name "Timing $g" --game $data --output build/perf >/dev/null 2>&1 || { echo "$g build failed" > "build/perf/$g.txt"; return; }
  timeout 900 wsl.exe -d Ubuntu --exec env "B6_TESTER=Native apps" "B6_TEST_LABEL=Game pack timing $g" \
    python3 -B -u ../firmware/sim/shelf_lab.py --image "$image" --package "build/perf/dev.p-$g.b6dev" --keys "$KEYS" > "build/perf/$g.log" 2>&1
  run=$(sed -n 's/^RUN //p' "build/perf/$g.log" | tail -1)
  echo "$g $(python -I tools/overlay.py "../firmware/$run")" > "build/perf/$g.txt"
}
n=0
for g in "$@"; do one "$g" & n=$((n + 1)); [ $n -ge 4 ] && { wait; n=0; }; done
wait
for g in "$@"; do cat "build/perf/$g.txt"; done

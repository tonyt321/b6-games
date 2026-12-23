#!/bin/sh
# Run ported games on the firmware simulator with a disposable card, four at
# a time, and turn each run's LCD captures into build/games/<folder>/sim.png.
#   sh tools/sim.sh IMAGE folder ...
export MSYS_NO_PATHCONV=1
cd "$(dirname "$0")/.." || exit 1
image=$1; shift
KEYS=${KEYS:-"wait:2000 select wait:1500 select wait:1200 12 wait:600 -12 wait:600 select wait:1500 prev wait:1000 select wait:1500 centerhold wait:1500"}
run() {
  g=$1
  name=$(head -1 "$g/ORIGINAL.md" | sed 's/^# *//')
  out=build/games/$g
  mkdir -p "$out"
  timeout 900 wsl.exe -d Ubuntu --exec env "B6_TESTER=Native apps" "B6_TEST_LABEL=$name game pack check" \
    python3 -B -u ../firmware/sim/shelf_lab.py --image "$image" --package "dist/Apps/dev.$g.b6dev" --keys "$KEYS" >"$out/sim.log" 2>&1
  folder=$(sed -n 's/^RUN //p' "$out/sim.log" | tail -1)
  verdict=$(grep -E '^(PASS|FAIL)' "$out/sim.log" | tail -1)
  tones=$(grep -c "B6: tone" "../firmware/$folder/s31.log" 2>/dev/null)
  faults=$(grep -ciE "guru|panic'ed|exception|abort\(\)|B6SD.*(fail|error)" "../firmware/$folder/s31.log" 2>/dev/null)
  [ -n "$folder" ] && python -I tools/frames.py "../firmware/$folder" "$out/sim.png" >/dev/null 2>&1
  echo "$g | ${verdict:-NO RESULT} | tones $tones | faults $faults | $folder" > "$out/sim.txt"
}
n=0
for g in "$@"; do
  run "$g" &
  n=$((n + 1))
  if [ $n -ge 4 ]; then wait; n=0; fi
done
wait
for g in "$@"; do cat "build/games/$g/sim.txt"; done

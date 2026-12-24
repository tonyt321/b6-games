#!/bin/sh
# Build, host-test and screenshot ported games. Run from native-apps in Git Bash:
#   sh tools/games.sh [folder ...]      (default: every folder with an ORIGINAL.md)
# Writes packages to dist/Apps, test output to build/games/<folder>/ and one
# summary line per game to build/games/<folder>/summary.txt. Builds run six at
# once. Sanitizer runs go one at a time with address randomisation off
# (setarch -R); otherwise ASan crashes at random under this WSL.
export MSYS_NO_PATHCONV=1
cd "$(dirname "$0")/.." || exit 1
KIT=sdk/kit.py INCLUDE=sdk
[ -f $KIT ] || KIT=../firmware/apps/kit.py INCLUDE=../firmware/components/b6_os/include
LINUX=; command -v wsl.exe >/dev/null && LINUX="wsl.exe -d Ubuntu --exec"
command -v python >/dev/null || python() { python3 "$@"; }
SCRIPT=${SCRIPT:-"wait:1500 shot:a select wait:1500 shot:b rand:20000 shot:c rand:20000 shot:d menu"}
games="$*"
[ -n "$games" ] || games=$(for f in */ORIGINAL.md; do dirname "$f"; done)

one() {
  g=$1
  name=$(head -1 "$g/ORIGINAL.md" | sed 's/^# *//')
  out=build/games/$g
  mkdir -p "$out"
  rm -f "$out"/*.ppm "$out"/*.png "$out/test" "$out/result.txt" "$out/test.log"
  data=; hostdata=; [ -f "$g/data.bin" ] && data="--data $g/data.bin" && hostdata="-DGAME_DATA=\"$g/data.bin\""
  python -I tools/sfx.py "$g" >/dev/null
  size=$(python -B -S $KIT dev "$g/main.c" --id "dev.$g" --name "$name" --game $data --version "$(cat "$g/version.txt")" --output dist/Apps 2>"$out/kit.log" | sed -n 's/,//g; s/.*(\([0-9]*\) bytes.*/\1/p; s/.*: \([0-9]*\) of 32512 .*/\1/p')
  [ -n "$size" ] || size="FAILED($(grep -m1 -oE 'overflowed by [0-9]+ bytes|undefined reference to `[^`]*|error: [^[]*' "$out/kit.log"))"
  echo "$size" > "$out/size.txt"
  $LINUX gcc -std=c11 -O1 -g -w -fsanitize=address,undefined -I$INCLUDE \
       "-DGAME=\"../$g/main.c\"" $hostdata common/host_test.c -lm -o "$out/test" 2>"$out/gcc.log"
}

check() {
  g=$1
  name=$(head -1 "$g/ORIGINAL.md" | sed 's/^# *//')
  out=build/games/$g
  size=$(cat "$out/size.txt")
  if [ -f "$out/test" ]; then
    result=$($LINUX sh -c "timeout 300 setarch -R ./$out/test $out '$SCRIPT' 2>&1 >$out/result.txt | head -c 20000 >$out/test.log; cat $out/result.txt" | tail -1)
    [ -n "$result" ] || result="CRASH $(grep -m1 -E 'ERROR|runtime error|PROBLEM' "$out/test.log")"
    (cd "$out" && magick montage a_full.ppm b_full.ppm c_full.ppm d_full.ppm -tile 4x -geometry +2+2 full.png 2>/dev/null
     magick montage a.ppm b.ppm c.ppm d.ppm -tile 4x -geometry +2+2 shown.png 2>/dev/null)
  else
    result="host build failed: $(grep -m1 error "$out/gcc.log")"
  fi
  echo "$g | $name | $size | $result" > "$out/summary.txt"
}

running=0
for g in $games; do
  one "$g" &
  running=$((running + 1))
  if [ $running -ge 6 ]; then wait; running=0; fi
done
wait
for g in $games; do check "$g"; cat "build/games/$g/summary.txt"; done

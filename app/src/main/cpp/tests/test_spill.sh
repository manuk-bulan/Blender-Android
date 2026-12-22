#!/bin/sh
# Linux with clang and systemd. Usage: test_spill.sh
set -e
cd "$(dirname "$0")"
work=$(mktemp -d "$HOME/spill-test-XXXX")
trap 'rm -rf "$work"' EXIT
clang++ -std=c++17 -O1 -g -Wall -Wextra -pthread test_spill.cpp ../spill.cpp -o "$work/test"
clang++ -std=c++17 -O1 -g -pthread -fsanitize=thread test_spill.cpp ../spill.cpp -o "$work/tsan"
"$work/test" "$work"
"$work/tsan" "$work" 1000 && echo "threads: ok"
limited() { systemd-run --user --scope -q -p MemoryMax=200M -p MemorySwapMax=0 "$@"; }
if limited "$work/test" "$work" plain 600; then echo "FAILED: the memory limit does not work"; exit 1; fi
echo "600 MB in 200 MB RAM without the cache: ended by the system, as expected"
limited "$work/test" "$work" big 600
[ "$(ls "$work" | wc -l)" = 2 ] && echo "nothing left behind: ok"

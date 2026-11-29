#!/usr/bin/env bash
# Έλεγχοι ορθότητας με ακραίες περιπτώσεις (1 νήμα, περισσότερα νήματα από
# πυρήνες, μικρές είσοδοι, λάθος ορίσματα) και timeout σε κάθε εκτέλεση.
# Προαιρετικά (--tsan) χτίζει και τρέχει όλα με -fsanitize=thread σε μικρές εισόδους.
#
# Χρήση (από τον κεντρικό φάκελο):  scripts/test.sh [--tsan]
# Έξοδος: results/test_log.txt (και results/tsan_log.txt με --tsan)

set -u
cd "$(dirname "$0")/.."
mkdir -p results
LOG=results/test_log.txt
: > "$LOG"

NPROC=$( (nproc || sysctl -n hw.ncpu) 2>/dev/null )
OVER=$((2 * NPROC))                 # περισσότερα νήματα από λογικούς πυρήνες
TO=60                               # timeout ανά εκτέλεση (δευτερόλεπτα)

# timeout: το GNU timeout υπάρχει στο Linux· αλλιώς (macOS) perl alarm
run_to() {
    local secs=$1; shift
    if command -v timeout >/dev/null 2>&1; then
        timeout "$secs" "$@"
    else
        perl -e 'alarm shift @ARGV; exec @ARGV or die "exec: $!"' "$secs" "$@"
    fi
}

PASS=0; FAIL=0
# expect <περιγραφή> <αναμενόμενος κωδικός εξόδου> <κείμενο που πρέπει να υπάρχει ή -> <εντολή...>
expect() {
    local desc=$1 want_rc=$2 want_txt=$3; shift 3
    local out rc
    out=$(run_to "$TO" "$@" 2>&1); rc=$?
    if [ "$rc" -eq "$want_rc" ] && { [ "$want_txt" = "-" ] || grep -q -- "$want_txt" <<<"$out"; }; then
        PASS=$((PASS + 1)); echo "PASS  $desc" | tee -a "$LOG"
    else
        FAIL=$((FAIL + 1)); echo "FAIL  $desc (rc=$rc, want rc=$want_rc and '$want_txt')" | tee -a "$LOG"
        echo "$out" | sed 's/^/      /' >> "$LOG"
    fi
}

echo "# tests on $(hostname), nproc=$NPROC, $(date)" | tee -a "$LOG"
if [ "${SKIP_BUILD:-0}" != 1 ]; then      # SKIP_BUILD=1: χρήση ήδη χτισμένων εκτελέσιμων
    make -s all || { echo "build failed" | tee -a "$LOG"; exit 1; }
fi

# ---------------- 1.1 ----------------
M=ex1.1/matpow
expect "1.1 n=1 p=0 t=1"               0 "verify: OK" $M 1 0 1
expect "1.1 n=1 p=1 t=4 (t>n)"         0 "verify: OK" $M 1 1 4
expect "1.1 n=5 p=0 t=8 (p=0, t>n)"    0 "verify: OK" $M 5 0 8
expect "1.1 n=7 p=13 t=20 (t>n)"       0 "verify: OK" $M 7 13 20
expect "1.1 n=64 p=2 t=64 (t=n)"       0 "verify: OK" $M 64 2 64
expect "1.1 n=100 p=100 t=3 (n%t!=0)"  0 "verify: OK" $M 100 100 3
expect "1.1 n=128 p=96 t=$OVER"        0 "verify: OK" $M 128 96 $OVER
expect "1.1 n=50 p=64 t=1"             0 "verify: OK" $M 50 64 1
expect "1.1 bad n=0"                   1 "Invalid"    $M 0 5 2
expect "1.1 bad p=-1"                  1 "Invalid"    $M 10 -1 2
expect "1.1 bad threads=abc"           1 "Invalid"    $M 10 5 abc
expect "1.1 missing args"              1 "Usage"      $M 10 5

# ---------------- 1.2 ----------------
C=ex1.2/counter
for mode in mutex rwlock atomic; do
    expect "1.2 $mode t=1 it=0"          0 "verify: OK" $C 1 0 $mode
    expect "1.2 $mode t=1 it=1000"       0 "verify: OK" $C 1 1000 $mode
    expect "1.2 $mode t=4 it=100000"     0 "verify: OK" $C 4 100000 $mode
    expect "1.2 $mode t=$OVER it=20000"  0 "verify: OK" $C $OVER 20000 $mode
done
expect "1.2 bad mode"                    1 "Unknown"    $C 2 10 spin
expect "1.2 bad threads=0"               1 "Invalid"    $C 0 10 mutex

# ---------------- 1.3 ----------------
for b in stats_O2 stats_padded_O2 stats_O0 stats_padded_O0; do
    for sz in 1 3 1000 1000000; do
        expect "1.3 $b size=$sz"         0 "verify: OK" ex1.3/$b $sz
    done
done
expect "1.3 padded sizeof=64"            0 "sizeof_array_stats: 64" ex1.3/stats_padded_O2 10
expect "1.3 original sizeof=24"          0 "sizeof_array_stats: 24" ex1.3/stats_O2 10
expect "1.3 bad size=0"                  1 "Invalid"    ex1.3/stats_O2 0

# ---------------- 1.4 ----------------
B=ex1.4/bank
for s in cm fm cr fr; do
    expect "1.4 $s acc=2 r=0 t=4 (max contention)"   0 "verify: OK" $B 2 20000 0 $s 4
    expect "1.4 $s acc=2 r=0 t=$OVER (deadlock test)" 0 "verify: OK" $B 2 5000 0 $s $OVER
    expect "1.4 $s acc=1000 r=50 t=1"                0 "verify: OK" $B 1000 20000 50 $s 1
    expect "1.4 $s acc=1000 r=100 t=4"               0 "verify: OK" $B 1000 20000 100 $s 4
    expect "1.4 $s acc=10 r=90 t=4 sleep=10"         0 "verify: OK" $B 10 200 90 $s 4 10
    expect "1.4 $s tx=0"                             0 "verify: OK" $B 10 0 50 $s 4
done
expect "1.4 bad accounts=1"       1 "Invalid"  $B 1 10 50 cm 2
expect "1.4 bad read_percent=101" 1 "Invalid"  $B 10 10 101 cm 2
expect "1.4 bad scheme"           1 "Unknown"  $B 10 10 50 xx 2
expect "1.4 bad sleep=-1"         1 "Invalid"  $B 10 10 50 cm 2 -1

# ---------------- 1.5 (εκδόσεις -DCHECK) ----------------
for b in pthread cond sense tree; do
    X=ex1.5/bar_${b}_check
    expect "1.5 $b t=1 N=1000"    0 "check: OK" $X 1 1000
    expect "1.5 $b t=2 N=20000"   0 "check: OK" $X 2 20000
    expect "1.5 $b t=3 N=20000"   0 "check: OK" $X 3 20000
    expect "1.5 $b t=5 N=10000"   0 "check: OK" $X 5 10000
    expect "1.5 $b t=7 N=10000"   0 "check: OK" $X 7 10000
    expect "1.5 $b t=$NPROC N=5000" 0 "check: OK" $X $NPROC 5000
    expect "1.5 $b t=$OVER N=100 (oversubscribed)" 0 "check: OK" $X $OVER 100
    expect "1.5 $b N=0"           0 "check: OK" $X 4 0
done
expect "1.5 bad threads=0"        1 "Invalid"   ex1.5/bar_cond 0 10

echo "== $PASS passed, $FAIL failed" | tee -a "$LOG"

# ---------------- ThreadSanitizer ----------------
if [ "${1:-}" = "--tsan" ]; then
    TL=results/tsan_log.txt
    : > "$TL"
    echo "# ThreadSanitizer on $(hostname), $(date)" | tee -a "$TL"
    if ! make -s tsan >> "$TL" 2>&1; then
        echo "TSan build failed (see $TL)" | tee -a "$TL"
        exit 1
    fi
    tsan() {    # tsan <περιγραφή> <εντολή...>
        local out rc
        out=$(run_to 300 "$@" 2>&1); rc=$?
        local n
        n=$(grep -c "WARNING: ThreadSanitizer" <<<"$out")
        echo "rc=$rc tsan_warnings=$n  $*" | tee -a "$TL"
        [ "$n" -gt 0 ] && echo "$out" | sed 's/^/      /' >> "$TL"
    }
    tsan 1.1 ex1.1/matpow_tsan 30 13 4
    tsan 1.1 ex1.1/matpow_tsan 7 10 9
    for mode in mutex rwlock atomic; do tsan 1.2 ex1.2/counter_tsan 4 2000 $mode; done
    tsan 1.3 ex1.3/stats_tsan 10000
    tsan 1.3 ex1.3/stats_padded_tsan 10000
    for s in cm fm cr fr; do
        tsan 1.4 ex1.4/bank_tsan 5 2000 50 $s 4
        tsan 1.4 ex1.4/bank_tsan 5 50 90 $s 4 5
    done
    for b in pthread cond sense tree; do
        tsan 1.5 ex1.5/bar_${b}_tsan 4 2000
        tsan 1.5 ex1.5/bar_${b}_tsan 5 1000
    done
fi
[ "$FAIL" -eq 0 ]

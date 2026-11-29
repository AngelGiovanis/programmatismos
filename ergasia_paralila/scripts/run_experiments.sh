#!/usr/bin/env bash
# Τρέχει τα πειράματα και γράφει ΚΑΘΕ εκτέλεση σε CSV (results/ex1_X_raw.csv).
# Κάθε διαμόρφωση τρέχει REPS φορές (προεπιλογή 4). Η επανάληψη είναι ο
# εξωτερικός βρόχος, ώστε μια προσωρινή αλλαγή φορτίου να επηρεάζει όλες τις
# διαμορφώσεις εξίσου και όχι μόνο μία.
#
# Χρήση (από τον κεντρικό φάκελο):
#   scripts/run_experiments.sh all            όλες οι ασκήσεις
#   scripts/run_experiments.sh 1.1 1.4        μόνο κάποιες
#   QUICK=1 scripts/run_experiments.sh all    πολύ μικρές είσοδοι (δοκιμή των scripts),
#                                             γράφει στο results/quick/
# Αν ένα CSV υπάρχει ήδη, οι νέες γραμμές προστίθενται στο τέλος.

set -u
cd "$(dirname "$0")/.."
source scripts/lib.sh
QUICK=${QUICK:-0}
RES=results; [ "$QUICK" = 1 ] && RES=results/quick
mkdir -p "$RES"
export LC_ALL=C

# Λίστα νημάτων: 1, 2, 4, ... έως NPROC, μαζί με NPROC και 2*NPROC
thread_list() {
    local t=1 list=""
    while [ $t -lt "$NPROC" ]; do list="$list $t"; t=$((t * 2)); done
    echo "$list $NPROC $((2 * NPROC))"
}

# ------------------------------------------------------------------ 1.1
ex11() {
    local B=ex1.1/matpow F=$RES/ex1_1_raw.csv
    local N_LIST="50 128 256 512 1024" P_LIST="64 96 100" T_LIST
    T_LIST=$(thread_list)
    [ "$QUICK" = 1 ] && { N_LIST="50 128"; P_LIST="64 100"; T_LIST="1 2 $NPROC"; }
    csv_init "$F" "host,rep,n,p,threads,init_time,serial_time,parallel_time,verify,nonfinite,max_value,load1"
    check_load "1.1"
    for rep in $(seq 1 "$REPS"); do
        for n in $N_LIST; do for p in $P_LIST; do for t in $T_LIST; do
            local l out
            l=$(load1)
            out=$(run_to 1800 $B "$n" "$p" "$t")
            echo "$HOST,$rep,$n,$p,$t,$(field init_time "$out"),$(field serial_time "$out"),$(field parallel_time "$out"),$(field verify "$out"),$(field nonfinite "$out"),$(field max_value "$out"),$l" >> "$F"
            echo "1.1 rep=$rep n=$n p=$p t=$t -> $(field parallel_time "$out") $(field verify "$out")"
        done; done; done
    done
}

# Έλεγχος overflow της 1.1: n = 1024 και p γύρω από το εκτιμώμενο όριο (≈115), μία εκτέλεση
ex11_overflow() {
    local B=ex1.1/matpow F=$RES/ex1_1_overflow.csv P_LIST="100 110 112 114 115 116 120"
    [ "$QUICK" = 1 ] && P_LIST="100 115"
    csv_init "$F" "host,n,p,threads,max_value,nonfinite,verify"
    for p in $P_LIST; do
        local out
        out=$(run_to 1800 $B 1024 "$p" "$NPROC")
        echo "$HOST,1024,$p,$NPROC,$(field max_value "$out"),$(field nonfinite "$out"),$(field verify "$out")" >> "$F"
        echo "1.1 overflow p=$p -> nonfinite=$(field nonfinite "$out")"
    done
}

# ------------------------------------------------------------------ 1.2
ex12() {
    local B=ex1.2/counter F=$RES/ex1_2_raw.csv
    local I_LIST="10000 100000 1000000" T_LIST
    T_LIST=$(thread_list)
    [ "$QUICK" = 1 ] && { I_LIST="1000 10000"; T_LIST="1 2 $NPROC"; }
    csv_init "$F" "host,rep,threads,iterations,mode,time,final,expected,verify,load1"
    check_load "1.2"
    for rep in $(seq 1 "$REPS"); do
        for it in $I_LIST; do for t in $T_LIST; do for mode in mutex rwlock atomic; do
            local l out
            l=$(load1)
            out=$(run_to 600 $B "$t" "$it" "$mode")
            echo "$HOST,$rep,$t,$it,$mode,$(field time "$out"),$(field final "$out"),$(field expected "$out"),$(field verify "$out"),$l" >> "$F"
        done; done; done
        echo "1.2 rep=$rep done"
    done
}

# ------------------------------------------------------------------ 1.3
ex13() {
    local F=$RES/ex1_3_raw.csv
    local S_LIST="100000 1000000 10000000 100000000"
    [ "$QUICK" = 1 ] && S_LIST="100000 1000000"
    # 10^8 στοιχεία x 4 πίνακες x 4 bytes = 1.6 GB: τρέχει μόνο αν χωράει άνετα στη μνήμη
    local avail_kb
    avail_kb=$(awk '/MemAvailable/ {print $2}' /proc/meminfo 2>/dev/null || echo 0)
    csv_init "$F" "host,rep,build,opt,version,elements,sizeof,init_time,serial_time,parallel_time,verify,load1"
    check_load "1.3"
    for rep in $(seq 1 "$REPS"); do
        for s in $S_LIST; do
            local need_kb=$(( s * 16 / 1024 ))
            if [ "$avail_kb" -gt 0 ] && [ $((need_kb * 2)) -gt "$avail_kb" ]; then
                echo "1.3 skip size=$s: needs ${need_kb} KB, available ${avail_kb} KB" | tee -a "$RES/ex1_3_skipped.txt"
                continue
            fi
            for b in stats_O0 stats_padded_O0 stats_O2 stats_padded_O2; do
                local opt=${b##*_} l out
                l=$(load1)
                out=$(run_to 600 ex1.3/$b "$s")
                echo "$HOST,$rep,$b,$opt,$(field version "$out"),$s,$(field sizeof_array_stats "$out"),$(field init_time "$out"),$(field serial_time "$out"),$(field parallel_time "$out"),$(field verify "$out"),$l" >> "$F"
            done
        done
        echo "1.3 rep=$rep done"
    done
}

# ------------------------------------------------------------------ 1.4
# Σταθερά 4 νήματα· αλλάζει ΜΙΑ παράμετρος κάθε φορά γύρω από τη βασική διαμόρφωση.
ex14() {
    local B=ex1.4/bank F=$RES/ex1_4_raw.csv T=4
    local ACC=1000 TX=500000 RD=50                   # βασική διαμόρφωση χωρίς sleep
    local ACC_LIST="2 10 100 1000 10000 100000 1000000"
    local TX_LIST="10000 100000 500000 2000000"
    local RD_LIST="0 10 25 50 75 90 99 100"
    local SLEEP=${SLEEP_US:-10} STX=2000 SRD=90      # με sleep: πολύ λιγότερες συναλλαγές
    local SRD_LIST="0 25 50 75 90 100"
    local SACC_LIST="2 10 100 1000"
    if [ "$QUICK" = 1 ]; then
        TX=20000; ACC_LIST="2 1000"; TX_LIST="10000 20000"; RD_LIST="0 50 100"
        STX=200; SRD_LIST="0 90"; SACC_LIST="2 1000"
    fi
    csv_init "$F" "host,rep,experiment,accounts,tx_per_thread,read_percent,scheme,threads,sleep_us,parallel_time,reads,transfers,verify,load1"
    check_load "1.4"
    one() {   # one <experiment> <accounts> <tx> <read%> <sleep>
        local s l out
        for s in cm fm cr fr; do
            l=$(load1)
            out=$(run_to 600 $B "$2" "$3" "$4" "$s" "$T" "$5")
            echo "$HOST,$rep,$1,$2,$3,$4,$s,$T,$5,$(field parallel_time "$out"),$(field reads "$out"),$(field transfers "$out"),$(field verify "$out"),$l" >> "$F"
        done
    }
    for rep in $(seq 1 "$REPS"); do
        for a in $ACC_LIST;  do one accounts     "$a"   "$TX"  "$RD"  0;        done
        for x in $TX_LIST;   do one tx           "$ACC" "$x"   "$RD"  0;        done
        for r in $RD_LIST;   do one read         "$ACC" "$TX"  "$r"   0;        done
        for r in $SRD_LIST;  do one sleep_read   "$ACC" "$STX" "$r"   "$SLEEP"; done
        for a in $SACC_LIST; do one sleep_accounts "$a" "$STX" "$SRD" "$SLEEP"; done
        echo "1.4 rep=$rep done"
    done
}

# ------------------------------------------------------------------ 1.5
# Νήματα κάτω, ίσα και πάνω από τους λογικούς πυρήνες.
# Χωρίς oversubscription: όλα τα N. Με oversubscription το busy-wait μπορεί να
# γίνει πάρα πολύ αργό: ξεκινάμε από μικρό N και ανεβαίνουμε μόνο αν η
# προηγούμενη τιμή τελείωσε μέσα στο timeout. Συγκρίνονται μόνο ίδια N.
ex15() {
    local F=$RES/ex1_5_raw.csv
    local UNDER="2 $((NPROC / 2))" EQ=$NPROC OVER="$((NPROC + 2)) $((2 * NPROC))"
    local N_LIST="10000 100000 1000000" N_OVER="100 1000 10000 100000" TO_OVER=${TO_OVER:-120}
    if [ "$QUICK" = 1 ]; then N_LIST="1000 10000"; N_OVER="100 1000"; TO_OVER=20; fi
    csv_init "$F" "host,rep,barrier,threads,iterations,time,time_per_barrier_us,status,load1"
    check_load "1.5"
    local T_LIST
    T_LIST=$(echo "$UNDER $EQ" | tr ' ' '\n' | awk '$1 >= 2' | sort -nu | tr '\n' ' ')
    local stops=" "        # λίστα "impl,t=N": από αυτό το N και πάνω δεν τρέχουμε (timeout)
    for rep in $(seq 1 "$REPS"); do
        for b in pthread cond sense tree; do
            for t in $T_LIST; do for n in $N_LIST; do
                local l out rc
                l=$(load1)
                out=$(run_to 1200 ex1.5/bar_$b "$t" "$n"); rc=$?
                local st=ok; [ $rc -ne 0 ] && st="rc$rc"
                echo "$HOST,$rep,$b,$t,$n,$(field time "$out"),$(field time_per_barrier_us "$out"),$st,$l" >> "$F"
            done; done
            for t in $OVER; do for n in $N_OVER; do
                local lim
                lim=$(tr ' ' '\n' <<<"$stops" | awk -F= -v k="$b,$t" '$1 == k {print $2}')
                if [ -n "$lim" ] && [ "$n" -ge "$lim" ]; then
                    echo "$HOST,$rep,$b,$t,$n,,,skipped,$(load1)" >> "$F"
                    continue
                fi
                local l out rc
                l=$(load1)
                out=$(run_to "$TO_OVER" ex1.5/bar_$b "$t" "$n"); rc=$?
                local st=ok
                if [ $rc -eq 124 ] || [ $rc -eq 142 ]; then st=timeout; stops="$stops $b,$t=$n"
                elif [ $rc -ne 0 ]; then st="rc$rc"; fi
                echo "$HOST,$rep,$b,$t,$n,$(field time "$out"),$(field time_per_barrier_us "$out"),$st,$l" >> "$F"
            done; done
        done
        echo "1.5 rep=$rep done"
    done
}

# ------------------------------------------------------------------ main
[ $# -eq 0 ] && { echo "Usage: $0 all | 1.1 1.2 1.3 1.4 1.5"; exit 1; }
[ "$1" = all ] && set -- 1.1 1.2 1.3 1.4 1.5
for ex in "$@"; do
    case $ex in
        1.1) ex11; ex11_overflow ;; 1.2) ex12 ;; 1.3) ex13 ;; 1.4) ex14 ;; 1.5) ex15 ;;
        *) echo "unknown exercise $ex"; exit 1 ;;
    esac
done
echo "done: $(date '+%F %T')"

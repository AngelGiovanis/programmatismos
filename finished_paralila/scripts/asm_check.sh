#!/usr/bin/env bash
# Αποθηκεύει τη συμβολική γλώσσα (assembly) του βρόχου ανάλυσης της 1.3 για -O0 και -O2,
# ώστε να τεκμηριωθεί αν ο μεταγλωττιστής γράφει τους μετρητές στη μνήμη σε κάθε
# επανάληψη (οπότε υπάρχει false sharing) ή τους κρατά σε καταχωρητές.
# Κρατά τις συναρτήσεις Thread_work και Analyze (στο -O2 η Analyze μπορεί να
# ενσωματωθεί μέσα στη Thread_work, στο -O0 όχι).
# Έξοδος: results/asm/stats_<opt>[_padded].s και results/asm/summary.txt
cd "$(dirname "$0")/.."
mkdir -p results/asm
: > results/asm/summary.txt
for opt in O0 O2; do
    for v in "" "_padded"; do
        def=""; [ -n "$v" ] && def="-DPADDED"
        f=results/asm/stats_${opt}${v}.s
        gcc -$opt -pthread $def -S -fno-asynchronous-unwind-tables -o "$f" ex1.3/stats.c
        for fn in Thread_work Analyze; do
            # από την ετικέτα "fn:" μέχρι το ".size fn, ..." που κλείνει τη συνάρτηση
            body=$(awk -v fn="$fn" '$0 == fn":" {p=1} p {print} p && $1 == ".size" && index($2, fn",") == 1 {exit}' "$f")
            {
                echo "==== -$opt ${v:-original} : $fn ===="
                echo "$body"
                echo "-- memory-destination add/inc instructions (RMW on all_stats): $(grep -cE '^\s+(add|inc)q?\s+.*\(' <<<"$body")"
                echo
            } >> results/asm/summary.txt
        done
    done
done
gcc --version | head -1 >> results/asm/summary.txt
echo "-> results/asm/summary.txt"

#!/usr/bin/env bash
# Φτιάχνει το zip της παράδοσης: αναφορά PDF, κώδικας, Makefile, README, scripts
# και τα αποτελέσματα (CSV, γραφήματα, logs). Χωρίς εκτελέσιμα και βοηθητικά αρχεία.
#
# Χρήση: scripts/package.sh [όνομα.zip]     (προεπιλογή: pthreads_hw1.zip)
set -eu
cd "$(dirname "$0")/.."
OUT=${1:-pthreads_hw1.zip}
[ -f report/report.pdf ] || echo "WARNING: report/report.pdf not found"
make -s clean
rm -f "$OUT"
zip -r -q "$OUT" \
    README.md Makefile common ex1.1 ex1.2 ex1.3 ex1.4 ex1.5 scripts report results \
    -x 'results/quick/*' 'results/local_mac/*' '*.dSYM/*' '*/__pycache__/*' '*.DS_Store'
echo "created $OUT:"
unzip -l "$OUT" | tail -1

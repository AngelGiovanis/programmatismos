#!/usr/bin/env bash
# Όλη η διαδικασία στο μηχάνημα των μετρήσεων (Linux), με τη σωστή σειρά:
#   1. στοιχεία συστήματος   2. μεταγλώττιση   3. έλεγχοι + ThreadSanitizer
#   4. assembly της 1.3      5. πειράματα      6. επεξεργασία (αν υπάρχει pandas/matplotlib)
#
# Χρήση (από τον κεντρικό φάκελο, ιδανικά μέσα σε tmux/screen ή με nohup):
#   nohup scripts/run_all.sh > results/run_all.log 2>&1 &
# Μετά: python3 scripts/make_report.py (π.χ. στον δικό σας υπολογιστή, αφού αντιγράψετε το results/)
set -u
cd "$(dirname "$0")/.."
mkdir -p results
echo "start: $(date '+%F %T') on $(hostname)"
scripts/sysinfo.sh
make clean >/dev/null && make all || { echo "build failed"; exit 1; }
scripts/test.sh --tsan || echo "WARNING: some tests failed (see results/test_log.txt)"
make all >/dev/null          # το test.sh --tsan χτίζει και τα _tsan· ξαναβεβαιωνόμαστε για τα κανονικά
scripts/asm_check.sh
scripts/run_experiments.sh all
if python3 -c "import pandas, matplotlib" 2>/dev/null; then
    python3 scripts/analyze.py
else
    echo "pandas/matplotlib not available here: run scripts/analyze.py elsewhere"
fi
echo "end: $(date '+%F %T')"
# καμία διεργασία δεν μένει να τρέχει μετά το τέλος του script

# Κοινές συναρτήσεις για τα scripts (φορτώνεται με: source scripts/lib.sh)

NPROC=$( (nproc || sysctl -n hw.ncpu) 2>/dev/null )
HOST=$(hostname -s 2>/dev/null || hostname)
REPS=${REPS:-4}                       # πόσες φορές τρέχει κάθε διαμόρφωση

# timeout: GNU timeout στο Linux, αλλιώς perl alarm (macOS)
run_to() {
    local secs=$1; shift
    if command -v timeout >/dev/null 2>&1; then
        timeout "$secs" "$@"
    else
        perl -e 'alarm shift @ARGV; exec @ARGV or die "exec: $!"' "$secs" "$@"
    fi
}

# Τιμή του πεδίου "key: value" από την έξοδο ενός προγράμματος
field() {   # field <key> <text>
    awk -F': ' -v k="$1" '$1 == k { print $2; exit }' <<<"$2"
}

# Φορτίο του τελευταίου λεπτού
load1() {
    if [ -r /proc/loadavg ]; then
        cut -d' ' -f1 /proc/loadavg
    else
        sysctl -n vm.loadavg | awk '{print $2}'
    fi
}

# Έλεγχος φορτίου πριν από κάθε σειρά μετρήσεων. Το μηχάνημα είναι κοινόχρηστο:
# αν το φορτίο είναι πάνω από LOAD_MAX (προεπιλογή: NPROC/4), περιμένουμε λίγο.
check_load() {
    local max=${LOAD_MAX:-$(awk -v n="$NPROC" 'BEGIN{print (n/4 < 1 ? 1 : n/4)}')}
    local tries=0
    {
        echo "== $(date '+%F %T') before: $1"
        uptime
        echo "users: $(who | awk '{print $1}' | sort -u | tr '\n' ' ')"
        ps -eo pcpu,user,comm --sort=-pcpu 2>/dev/null | head -6
    } >> "${RES:-results}/load_log.txt"
    while awk -v l="$(load1)" -v m="$max" 'BEGIN{exit !(l > m)}'; do
        tries=$((tries + 1))
        if [ $tries -gt 10 ]; then
            echo "WARNING: load $(load1) > $max, continuing anyway" | tee -a "${RES:-results}/load_log.txt"
            break
        fi
        echo "load $(load1) > $max, waiting 30s ($tries/10)" | tee -a "${RES:-results}/load_log.txt"
        sleep 30
    done
}

# Πρώτη γραμμή (header) σε CSV, μόνο αν το αρχείο δεν υπάρχει
csv_init() {   # csv_init <file> <header>
    [ -s "$1" ] || echo "$2" > "$1"
}

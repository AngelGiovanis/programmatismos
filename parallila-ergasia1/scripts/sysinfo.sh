#!/usr/bin/env bash
# Καταγράφει τα στοιχεία του συστήματος στο results/sysinfo.txt:
# hostname, μοντέλο CPU, φυσικούς/λογικούς πυρήνες, cache line, NUMA, μνήμη,
# έκδοση OS και gcc, φορτίο και συνδεδεμένους χρήστες.
cd "$(dirname "$0")/.."
mkdir -p results
OUT=results/sysinfo.txt
{
    echo "date: $(date '+%F %T %Z')"
    echo "hostname: $(hostname)"
    echo "cpu_model: $(lscpu | awk -F: '/Model name/ {gsub(/^ +/, "", $2); print $2; exit}')"
    echo "logical_cpus (nproc): $(nproc)"
    echo "sockets: $(lscpu | awk -F: '/Socket\(s\)/ {gsub(/ /, "", $2); print $2}')"
    echo "cores_per_socket: $(lscpu | awk -F: '/Core\(s\) per socket/ {gsub(/ /, "", $2); print $2}')"
    echo "threads_per_core: $(lscpu | awk -F: '/Thread\(s\) per core/ {gsub(/ /, "", $2); print $2}')"
    echo "physical_cores: $(lscpu -p=Core,Socket | grep -v '^#' | sort -u | wc -l)"
    echo "numa_nodes: $(lscpu | awk -F: '/NUMA node\(s\)/ {gsub(/ /, "", $2); print $2}')"
    echo "cache_line (getconf LEVEL1_DCACHE_LINESIZE): $(getconf LEVEL1_DCACHE_LINESIZE)"
    echo "cache_line (sysfs coherency_line_size): $(cat /sys/devices/system/cpu/cpu0/cache/index0/coherency_line_size 2>/dev/null)"
    echo "os: $( (lsb_release -ds || grep PRETTY_NAME /etc/os-release | cut -d= -f2) 2>/dev/null)"
    echo "kernel: $(uname -srm)"
    echo "gcc: $(gcc --version | head -1)"
    echo "mem_total: $(awk '/MemTotal/ {print $2/1024/1024 " GiB"}' /proc/meminfo)"
    echo "mem_available: $(awk '/MemAvailable/ {print $2/1024/1024 " GiB"}' /proc/meminfo)"
    echo "uptime: $(uptime)"
    echo "users: $(who | awk '{print $1}' | sort -u | tr '\n' ' ')"
    echo
    echo "---- lscpu ----"
    lscpu
    echo
    echo "---- caches (sysfs) ----"
    for d in /sys/devices/system/cpu/cpu0/cache/index*; do
        echo "L$(cat "$d/level") $(cat "$d/type"): size=$(cat "$d/size") line=$(cat "$d/coherency_line_size") shared_with=$(cat "$d/shared_cpu_list")"
    done
} > "$OUT" 2>&1
cat "$OUT" | head -20

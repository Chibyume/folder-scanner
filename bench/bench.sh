#!/bin/bash
# bench.sh: time the scanner @ 1/2/4/8 threads on the same folder to create a benchmark
# each thread count gets timed 3x after one un-timed init warmup

# use: bash bench/bench.sh [ folder ] [ name ]
#   bash bench/bench.sh     (defaults: /usr/include, .h)

folder="${1:-/usr/include}"
extensions="${2:-.h}"
thread_counts="1 2 4 8"
runs_per_count=3

# time_run: runs scanner once and prints only its Elapsed time in seconds. scanner's summary goes to stderr
time_run() {
    ./scanner "$folder" -t "$1" -e "$extensions" 2>&1 >/dev/null |
        awk '/^Elapsed/ {print $2}'
}

# warm_up: first scan reads files from disk; cache in memory, so timed run below starts from same warmed up cache
warm_up() {
    if ! ./scanner "$folder" -t 1 -e "$extensions" > /dev/null 2>&1; then 
        echo "ERROR: scanner failed on '$folder'"
        exit 1
    fi
}

warm_up

printf "%-8s %-10s %-10s %-10s %-10s\n" threads run1 run2 run3 average

for threads in $thread_counts; do
    times=()

    for run in $(seq "$runs_per_count"); do 
        times+=( "$(time_run "$threads")" ) # append the array of logged times
    done 

    # avg the run times, awk adds numbers and divides it
    average=$(printf "%s\n" "${times[@]}" | awk '{sum += $1} END {printf "%.4f", sum / NR}')

    printf "%-8s %-10s %-10s %-10s %-10s\n" \
        "$threads" "${times[0]}" "${times[1]}" "${times[2]}" "$average"
done
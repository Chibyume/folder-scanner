#!/bin/bash

# to use: bash tests/check_same.sh [ folder ] [ extensions ]
# runs the scanner w/ 1 thread and w/ 8 and compares all of the stats

folder="${1:-testdata}"
extensions="${2:-.txt}"
tmp=$(mktemp -d)                 # temp folder for this run's output
trap 'rm -rf "$tmp"' EXIT        # delete it however the script ends

run_scanner() {
    local threads=$1
    local name=$2
    ./scanner "$folder" -t "$threads" -e "$extensions" 2> "$tmp/$name.summary" |
        sort > "$tmp/$name.files"                                                       # the FILE lines, sorted

    # PIPESTATUS[0] is the scanner's exit code & if the scanner failed, stop: dupes.txt would be left over from an old run.
    if [ "${PIPESTATUS[0]}" -ne 0 ]; then
        echo "ERROR: scanner failed with $threads thread(s):"
        cat "$tmp/$name.summary"
        exit 1
    fi

    cp dupes.txt "$tmp/$name.dupes"                                                     # duplicate report
    grep -v -e '^Mode' -e '^Elapsed' "$tmp/$name.summary" > "$tmp/$name.counts"         # the summary, minus Mode and Elapsed, b/c they're supposed to differ btwn runs
}

run_scanner 1 single
run_scanner 8 multi

# compare each result, show the first differences if they don't match
same=yes

for result in files dupes counts; do 
    if ! diff -q "$tmp/single.$result" "$tmp/multi.$result" > /dev/null; then
        echo "DIFFERENT: $result"
        diff "$tmp/single.$result" "$tmp/multi.$result" | head
        same=no
    fi 
done

if [ "$same"  = yes ]; then
    file_count=$(wc -l < "$tmp/single.files")
    dupe_count=$(grep -c '^DUP' "$tmp/single.dupes")
    echo "IDENTICAL ($file_count files, $dupe_count duplicate entries)"
fi 

rm -rf "$tmp"
[ "$same" = yes ]       # exit code is 0 if identical and 1 if not
#!/bin/bash
set -eu -o pipefail
export LC_ALL=C

# Run the checks in a temporary directory and remove it on exit.
repo=$(cd "$(dirname "$0")/.." && pwd)
workdir=$(mktemp -d "${TMPDIR:-/tmp}/folder-index-query.XXXXXX")
trap 'rm -rf "$workdir"' EXIT
cd "$workdir"

# Build sample files with repeated words, punctuation and spaces in paths.
mkdir -p 'samples/sub dir' empty
printf '%s' 'Systems, THREADS! threads. kernel' > samples/b.txt
printf '%s\n' 'Operating SYSTEMS threads, THREADS. C11' > 'samples/sub dir/a file.txt'
printf '%s\n' 'systems-only' > 'samples/sub dir/other.txt'
printf '%s\n' 'systems threads skippedword' > samples/skipped.md

# List the exact rows expected from the sample files.
printf 'c11\t1\tsamples/sub dir/a file.txt\n' > expected-index.txt
printf 'kernel\t1\tsamples/b.txt\n' >> expected-index.txt
printf 'only\t1\tsamples/sub dir/other.txt\n' >> expected-index.txt
printf 'operating\t1\tsamples/sub dir/a file.txt\n' >> expected-index.txt
printf 'systems\t3\tsamples/b.txt\tsamples/sub dir/a file.txt\tsamples/sub dir/other.txt\n' >> expected-index.txt
printf 'threads\t2\tsamples/b.txt\tsamples/sub dir/a file.txt\n' >> expected-index.txt

# Send repeated paths out of order to check sorting and duplicate removal.
file_record() {
    printf 'FILE\t%s\t%d\t0' "$1" "$(wc -c < "$1")"
}

{
    file_record 'samples/sub dir/a file.txt'; printf '\n'
    file_record 'samples/b.txt'; printf '\r\n'
    file_record 'samples/sub dir/a file.txt'; printf '\n'
    file_record 'samples/sub dir/other.txt'
} > records.txt

"$repo/indexer" standalone-index.txt < records.txt
diff -u expected-index.txt standalone-index.txt

# Pipe scanner records into the indexer and show the log if either program fails.
scan_to_index() {
    if ! "$repo/scanner" "$1" -t "$2" 2> scanner.log | "$repo/indexer" "$3"; then
        cat scanner.log >&2
        exit 1
    fi
}

# Compare both worker counts against the same expected index.
for workers in 1 4; do
    scan_to_index samples "$workers" index.txt
    diff -u expected-index.txt index.txt
done

# Compare every line of query output with the expected paths.
check_query() {
    "$repo/query" index.txt "$@" > matches.txt
    diff -u expected-matches.txt matches.txt
}

# Check mixed case, repeated terms and searches with no common path.
printf '%s\n' 'samples/b.txt' 'samples/sub dir/a file.txt' 'samples/sub dir/other.txt' > expected-matches.txt
check_query SyStEmS
printf '%s\n' 'samples/b.txt' 'samples/sub dir/a file.txt' > expected-matches.txt
check_query THREADS systems threads
printf '%s\n' 'samples/sub dir/a file.txt' > expected-matches.txt
check_query operating threads
: > expected-matches.txt
check_query systems absent
check_query operating only

# An empty folder should produce an empty index and no matches.
scan_to_index empty 4 empty-index.txt
test ! -s empty-index.txt
"$repo/query" empty-index.txt systems > matches.txt
diff -u expected-matches.txt matches.txt

# A malformed record must fail without replacing the previous index.
check_bad_record() {
    {
        file_record 'samples/b.txt'; printf '\n'
        printf 'FILE\tsamples/b.txt\t%s\t%s\n' "$1" "$2"
    } > bad-records.txt

    if "$repo/indexer" index.txt < bad-records.txt 2> indexer.log; then
        printf 'Expected indexer to reject %s\n' "$3" >&2
        exit 1
    fi
    test -s indexer.log
    diff -u expected-index.txt index.txt
}

check_bad_record not-a-number 0 'an invalid file size'
check_bad_record 33 not-hex 'an invalid file hash'

# Reject an index row that lists fewer paths than it claims.
printf 'threads\t2\tsamples/b.txt\n' > bad-index.txt
if "$repo/query" bad-index.txt threads > matches.txt 2> query.log; then
    printf '%s\n' 'Expected query to reject a mismatched path count' >&2
    exit 1
fi
test -s query.log
diff -u expected-matches.txt matches.txt

# Empty stdin must still create a zero-byte index.
"$repo/indexer" no-input.txt < /dev/null
test -f no-input.txt
test ! -s no-input.txt

# A missing index should give a normal error exit and no results.
status=0
"$repo/query" missing.txt threads > matches.txt 2> query.log || status=$?
test "$status" -eq 1
test ! -s matches.txt
printf '%s\n' 'missing.txt: No such file or directory' > expected-error.txt
diff -u expected-error.txt query.log

# Check the exact demo paths and require every search word to match.
bash "$repo/tests/make_testdata.sh" > /dev/null
scan_to_index testdata 4 index.txt
printf '%s\n' testdata/alpha/a.txt testdata/beta/a.txt testdata/gamma/copy.txt > expected-matches.txt
check_query THREADS
: > expected-matches.txt
check_query zebra
check_query operating zebra

# Keep the readable file's words when another file disappears after scanning.
{
    file_record testdata/alpha/a.txt; printf '\n'
    printf 'FILE\ttestdata/gone.txt\t0\t0\n'
} > vanished.txt
"$repo/indexer" recovered.txt < vanished.txt 2> indexer.log
grep -Fq 'testdata/gone.txt: No such file or directory' indexer.log
printf '%s\n' testdata/alpha/a.txt > expected-matches.txt
"$repo/query" recovered.txt operating systems use threads > matches.txt
diff -u expected-matches.txt matches.txt

printf '%s\n' 'Indexer and query checks passed.'

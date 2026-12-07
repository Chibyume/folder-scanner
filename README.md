# Folder Scanner

A multithreaded folder scanner in C using POSIX threads, for the Operating Systems
class. It scans a folder tree, reads and hashes every matching file, builds a
searchable word index, and reports duplicate files and duplicate folders.
Team: John Evans, Alexander Rubio, 

## Build and run

Use a POSIX system with a C compiler, make, and Bash.

```sh
make
make run
make test
```

`make run` creates the demo files if needed. The query should return
`testdata/alpha/a.txt`, `testdata/beta/a.txt`, and `testdata/gamma/copy.txt`.
Use `make clean` to remove the executables and reports.

To scan another folder, run these commands from the same directory:

```sh
./scanner folder -t 4 | ./indexer index.txt
./query index.txt operating systems threads
```

The scanner defaults to four workers, a 1 MiB file limit, and the `.txt`
extension. Use `-t 1` for one worker (single-threaded mode), `-m BYTES` to change
the file limit, and `-e .txt,.md` to choose extensions. It writes duplicate results
to `dupes.txt` and prints a summary to stderr: thread count, elapsed time, files
examined / processed / skipped / failed, folders that couldn't be opened, and the
number of duplicate-file groups and duplicate-folder pairs.

## Work queue and visited set

Workers take folders from a shared queue instead of scanning recursively. The
queue is a linked list of folder paths protected by a mutex (`q->mu`) and a
condition variable (`q->cv`). Each worker pops a folder, scans its entries, pushes
any new subfolders, and then calls `queue_done()`.

The pending count covers folders waiting in the queue and folders a worker is
still scanning. It starts at 1 for the root; each push adds 1, and `queue_done()`
subtracts 1 only after a folder is fully scanned. A worker that finds the queue
empty waits on the condition variable while pending > 0, because another worker
may still push subfolders. When pending reaches 0 no more work can appear, so
`queue_done()` broadcasts and every worker exits.

The visited set stores device and inode pairs so the same folder gets queued once.
The check and the insert happen under one lock, so two threads can never both
queue the same folder. Together with `lstat()` (symlinks are skipped, never
followed), this prevents infinite loops.

| Shared data | Protected by |
| --- | --- |
| work queue + pending count | `q->mu` + `q->cv` |
| visited set | `visited_lock` |
| duplicate hash table | `hash_lock` |
| summary counters | `counts_lock` |
| stdout (FILE records) | `output_lock` |

Workers are created with `pthread_create()` and joined with `pthread_join()` in
`scanner.c` `main()`. `-t 1` runs the same code with one worker.

## Message format (scanner -> indexer)

The scanner writes one line to stdout for each file it reads. The pipe sends
these lines to the indexer. Warnings and the scan summary go to stderr.

`FILE<TAB>path<TAB>size<TAB>hash`

Size is the number of bytes in decimal. The hash is a 64-bit FNV-1a value
written as 16 hex digits. Spaces in paths are fine. Tabs separate fields and
line breaks end records, so paths can't contain tabs, carriage returns or
newlines. Each worker holds `output_lock` for the whole line so other workers
can't print in the middle of it.

## Index format and query

The indexer groups ASCII letters and digits into words and converts letters
to lowercase. Everything else separates words. Each index row looks like
`word<TAB>count<TAB>path1<TAB>path2...`, where count is the number of
distinct paths for that word. Sorting both the words and their paths
gives the same index regardless of which worker finishes first.

If a file disappears or can't be read, the indexer warns on stderr, skips
that file and keeps going. A malformed record makes the indexer report the
line number and exit with an error before writing the index.

Run `./query index.txt operating systems` to find files with both words.
Pass the index first, then one word per argument. The search ignores case
and prints one path per line. If no file contains every word, it prints
nothing.

## Duplicates

Duplicate files are two or more processed files with the same size and same hash of their contents. Each worker thread has (hash, size, path) to a shared hash table.

Duplicate folders are duplicates when they contain the same files at the same relative paths with the same content. Folder names aren't compared here.
Each folder gets their own 64-bit fingerprint - the sum over every file inside it, of the hash to the relative path. Mixing path and content inside of it results in a different fingerprint.
Folders with same fingerprint and file count are duplicates.

## Performance comparison

Machine: Intel(R) Core(TM) i7-6700K CPU @ 4.00GHz, 8 cores available to WSL. Input: /usr/include, .h files
(2,008 files). One untimed warm-up run, then 3 timed runs per thread count.
Elapsed time covers the multithreaded scan only; the duplicate analysis runs
afterward on one thread and is not included.

One untimed warm-up run, then 3 timed runs per thread count. Elapsed
time covers the multithreaded scan only; the duplicate analysis runs afterward on
one thread and is not included.

| Threads | Run 1 (s) | Run 2 (s) | Run 3 (s) | Average (s) | Output identical to 1 thread? |
| --- | --- | --- | --- | --- | --- |
| 1 | 0.0484 | 0.0462 | 0.0486 | 0.0477 | (baseline) |
| 2 | 0.0258 | 0.0255 | 0.0242 | 0.0252 | yes |
| 4 | 0.0156 | 0.0172 | 0.0172 | 0.0167 | yes |
| 8 | 0.0160 | 0.0163 | 0.0165 | 0.0163 | yes |

When we take a warm cache, 2 threads scanned usr/include 1.9x faster than 1 thread, and 4 threads 2.9x faster. 8 threads gave no further gain. This machine has 4 physical cores, and the other 4 "cores" are hyperthreads.
Beyond 4 threads there is little new hardware to use, so remaining time heads to the system calls and to threads waiting on the queue. All thread counts produced identical FILE output, summary counts, and dupes.txt.

## Testing

- tests/make_testdata.sh builds a small folder with known answers (duplicate files and folders, a skipped .png, an unreadable file, a symlink loop)
- tests/check_same.sh runs 1 and 8 threads and compares the FILE output, dupes.txt and summary counts; IDENTICAL on testdata and on /usr/include
- ThreadSanitizer: 0 warnings at 8 threads. valgrind: 0 bytes in use at exit and 0 errors for the scanner
- `tests/index_query.sh` checks sorted results, repeated paths, spaces, punctuation, bad records, empty input, missing indexes, vanished files, uppercase searches and missing words in single- and multi-word queries.
- `valgrind --leak-check=full` reported 0 bytes in use at exit and 0 errors for the indexer, a matching query and a query with no matches.

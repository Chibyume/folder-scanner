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

For every file it reads, the scanner writes a tab-separated
`FILE  path  size  hash` record to stdout. The size is in bytes and the
hash is 64-bit FNV-1a in hexadecimal. Scan counts and timing go to stderr.
Paths can contain spaces. The record format reserves tabs and line breaks.
Each record is printed while holding `output_lock`, so records from different
threads never interleave.

## Index format and query

The indexer opens the file in each record and groups paths by word. It
lowercases ASCII letters and splits words at characters other than letters
or digits. The index rows are tab-separated `word  count  path1  path2 ...`.
Words and paths are sorted, and each path appears once per word, so the index
is identical no matter how many scanner threads were used.

Give the query one word per argument. It prints the paths shared by every
requested word. There is no output when no file matches.

## Duplicates

### Duplicate files

Duplicate files are two or more processed files with the same content hash and file size. Each file is recorded in a shared hash table containing its hash, size, and path. Worker threads safely add entries to this table using `hash_lock` to prevent concurrent access problems.

After all worker threads finish, the entries are copied into an array and sorted by hash, size, and path. Files with matching hashes and sizes are grouped together. Groups containing at least two files are written to `dupes.txt`, along with the number of files and their size. Because the results are sorted, dupes.txt is identical for every thread count.

### Duplicate folders

Duplicate folders are folders with matching fingerprints and the same number of processed files. Each processed file contributes a fingerprint based on its content hash and relative path inside the folder. These fingerprints are added together to produce a folder's final 64-bit fingerprint.

Folder names are not included in the fingerprint calculation, so folders can have different names and still be considered duplicates. The relative paths and file contents must match for their fingerprints to match.

### Limitations and threading

Duplicate detection uses 64-bit hashes, so there is a theoretical risk of hash collisions. The scanner compares hashes and file sizes rather than performing a final byte-for-byte comparison. Only processed files contribute to folder fingerprints, and empty folders are not reported as duplicate folders. Nested matches such as alpha/sub and beta/sub are reported as their own pairs.

Duplicate analysis runs after the worker threads have finished. This allows the report to be sorted and generated without workers simultaneously modifying the duplicate results. The shared duplicate hash table is protected by `hash_lock` while workers are scanning.


## Performance comparison

Machine: Intel(R) Core(TM) i7-6700K CPU @ 4.00GHz, 8 cores available to WSL. Input: /usr/include, .h files
(2,008 files). One untimed warm-up run, then 3 timed runs per thread count.
Elapsed time covers the multithreaded scan only; the duplicate analysis runs
afterward on one thread and is not included.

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
- tests/edge_cases.sh checks empty folders, paths with spaces, deeply nested folders, restricted directory permissions, symlink loops, missing arguments, nonexistent folders, and 20 repeated runs with 16 threads.
- tests/index_query.sh tests the indexer and query on their own (paths with spaces,
  \r\n input, malformed records, mixed-case queries, empty input)
- valgrind: 0 bytes in use at exit and 0 errors for the indexer and query
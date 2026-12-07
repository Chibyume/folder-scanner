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

(C)

## Performance comparison

(C)

## Testing

(C)
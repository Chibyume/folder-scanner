#include <time.h>
#include "dupes.h"

// ---------- helpers ---------- //

uint64_t fnv1a(const unsigned char *buf, size_t n) { // hashing algorithm, returns an unsigned int64
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < n; i++) {
        h ^= buf[i];
        h *= 1099511628211ULL;
    }
    return h;
}

double now_seconds(void) { // returns a double for seconds
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

// ---------- shared hash table: (hash, size) -> paths ---------- //

#define NBUCKETS 65536
typedef struct entry {
    uint64_t hash;
    off_t size;
    char *path;
    struct entry *next;
} entry_t;

static entry_t *table[NBUCKETS];
static long n_entries;
static pthread_mutex_t hash_lock = PTHREAD_MUTEX_INITIALIZER;

void dupes_init(void) { // initialize the set of duplicates
    memset(table, 0, sizeof table);
    n_entries = 0;
}

void dupes_add(const char *path, off_t size, uint64_t hash) { // add to the set of duplicates
    entry_t *e = malloc(sizeof *e); // allocate memory before locking, then continue
    e -> hash = hash;
    e -> size = size;
    e -> path = strdup(path);
    size_t b = hash % NBUCKETS;
    pthread_mutex_lock(&hash_lock);
    e -> next = table[b];
    table[b] = e;  // filling new entry only touches already allocated memory.
    n_entries++; // add to the iterator to keep count
    pthread_mutex_unlock(&hash_lock);
}

// ---------- copy entries to one array (after pthread_join) ---------- //

static entry_t **all_entries(void) {
    entry_t **arr = malloc((n_entries + 1) * sizeof *arr); // allocate memory

    long k = 0;
    for (int b = 0; b < NBUCKETS; b++) // loop thru the number of buckets, iterate for every entry, add to array.
        for (entry_t *e = table[b]; e; e = e -> next)
            arr[k++] = e;
    return arr;
}

static int cmp_entry(const void *a, const void *b) {    // sort order: hash, size, path
    const entry_t *x = *(entry_t * const *)a;           // same hash + size = identical content,
    const entry_t *y = *(entry_t * const *)b;           // so dupes end up next to each other.

    // STEP 1: compare content hash:
    if ((x -> hash) < (y -> hash)) return -1;
    if ((x -> hash) > (y -> hash)) return 1;
   
    // STEP 2: compare sizes:
    if ((x -> size) < (y -> size)) return -1;
    if ((x -> size) > (y -> size)) return 1;

    // STEP 3: compare paths:
    return strcmp(x -> path, y -> path);
}

/* Duplicate files: same hash AND same size. Sorting first makes the
   report identical no matter which thread found which file. */
int dupes_report_files(FILE *out) {
    entry_t **arr = all_entries();
    qsort(arr, n_entries, sizeof *arr, cmp_entry);
    int groups = 0;
    long i = 0;
    while (i < n_entries) {
        long j = i + 1;
        while (j < n_entries && arr[j] -> hash == arr[i] -> hash && arr[j] -> size == arr[i] -> size)
            j++;
        if (j - i >= 2) {
            groups++;
            fprintf(out, "DUP_FILES %ld files, %lld bytes each\n", j - i, (long long)arr[i] -> size);
            for (long k = i; k < j; k++)
                fprintf(out, "  %s\n", arr[k] -> path);
        }
        i = j;
    }
    free(arr);
    return groups;
}

// ---- summary (stderr, so it never mixes into the pipe and goes to terminal) ---- //

void print_summary(double secs, int groups, int pairs) { // print function
    fprintf(stderr, "=== Scan summary ===\n");
    if (settings.thread_count == 1)
        fprintf(stderr, "Mode:               single-threaded (1 thread)\n");    // single-vs-multi threaded printing
    else
        fprintf(stderr, "Mode:               multithreaded (%d threads)\n", settings.thread_count);
    fprintf(stderr, "Elapsed:            %.4f s\n", secs);                      // print stats (elapsed, files examined/processed/skipped/failed/errors)
    fprintf(stderr, "Files examined:     %ld\n", counts.examined);
    fprintf(stderr, "Files processed:    %ld\n", counts.processed);
    fprintf(stderr, "Files skipped:      %ld\n", counts.skipped);
    fprintf(stderr, "Files failed:       %ld\n", counts.failed);
    fprintf(stderr, "Folder errors:      %ld\n", counts.folder_errors);
    fprintf(stderr, "Duplicate files:    %d groups (see dupes.txt)\n", groups); // print duplicate files & folders
    fprintf(stderr, "Duplicate folders:  %d pairs (see dupes.txt)\n", pairs);
}
#include <dirent.h>
#include "common.h"
#include "queue.h"
#include "dupes.h"

// globals declared in common.h are defined here
settings_t settings;
counts_t   counts;
pthread_mutex_t counts_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t output_lock = PTHREAD_MUTEX_INITIALIZER;
work_queue_t work_queue;

// every counter change goes through here, so it's always under the lock and prevents memory issues and other errors
static void stat_inc(long *counter) {
    pthread_mutex_lock(&counts_lock);
    (*counter)++;
    pthread_mutex_unlock(&counts_lock);
}

// ---------- command-line parsing ---------- //

// prints how to run the program and uses stderr to go to the terminal
static void usage(const char *prog) {
    fprintf(stderr, "usage: %s <folder> [-t threads] [-m max_file_size] [-e .txt,.md]\n", prog);
}

int parse_args(int argc, char **argv, char **root) { // parse through arguments 
    // STEP 1: defaults first, users can overwrite these
    settings.thread_count    = 4;           // -t
    settings.max_file_size   = 1048576;     // -m: 1 MB (i think? 99% sure but double check this)
    settings.extensions[0]   = ".txt";      // -e
    settings.extension_count = 1;
    *root = NULL;                           // no folder has been seen yet - because it's the start, duh

    // STEP 2: walk the arguments after program name. flags can come in any order
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) { 
            settings.thread_count = atoi(argv[++i]); // moves value and skips on next loop pass
        } else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            settings.max_file_size = atol(argv[++i]); // use atol (ascii to integer, long) because sizes can be huge so we should account for that
        } else if (strcmp(argv[i], "-e") == 0 && i + 1 < argc) {
            settings.extension_count = 0;
            for (char *tok = strtok(argv[++i], ","); tok && settings.extension_count < MAX_EXTENSIONS; // tokenizer
                 tok = strtok(NULL, ","))
                settings.extensions[settings.extension_count++] = tok;
        } else if (argv[i][0] == '-') {
            usage(argv[0]); // starts w/ '-' but isn't a flag we know (like '-j')
            return -1;
        } else {
            *root = argv[i]; // if it isn't a flag it is the folder to scan.
        }
    }
    
    // STEP 3: reject combinations that don't work (no folder or negative threads or no extension list)
    if (*root == NULL || settings.thread_count < 1 || settings.extension_count == 0) {
        usage(argv[0]);
        return -1;
    }

    // STEP 4: strip the trailing slashes so names produce the same paths.
    size_t len = strlen(*root);             // for example: "testdata/"  ->  "testdata"
    while (len > 1 && (*root)[len - 1] == '/')
        (*root)[--len] = '\0';              // overwrite the '/' with end-of-string
    return 0;
}

// ---------- filtering ---------- //

int passes_filter(const char *name, off_t size) { // should this file even be read? (name = file's name, size = in bytes)
    if (size > settings.max_file_size) return 0; // too big, skip before we look at the name

    const char *dot = strrchr(name, '.');   // find the last '.' so "file.test.txt" is ".txt"
    if (dot == NULL) return 0;              // return if no period

    for (int i = 0; i < settings.extension_count; i++)          // compare extension against other allowed ones
        if (strcmp(dot, settings.extensions[i]) == 0) return 1; // return 1 if we need to process it

    return 0; // reject - not in the list
}

// ---------- reading a file ---------- //

void process_file(const char *path, off_t size) { // reads a file, hashes it, prints the FILE line, records for duplicate checking.
    FILE *f = fopen(path, "rb");    // rb = read, binary. bytes come back as sorted.

    if (f == NULL) {                // no permission (locked.txt)
        fprintf(stderr, "warning: cannot open %s\n", path);
        stat_inc(&counts.failed);
        return;
    }

    unsigned char *buf = malloc(size + 1);  // +1 so size 0 is actually valid
    size_t got = fread(buf, 1, size, f);    // got = bytes actually read
    fclose(f);                              // done w/ the file

    if (got != (size_t)size) {      // less bytes than expected (file changed or read error)
        fprintf(stderr, "warning: short read on %s\n", path);
        free(buf);
        stat_inc(&counts.failed);
        return;
    }

    // turn contents into 64bit unsigned int, identical files = same hash
    uint64_t h = fnv1a(buf, got);
    free(buf);                      // free the buffer b/c only hash is needed now

    // message to the indexer (FILE <tab> path <tab> size <tab> hash)
    pthread_mutex_lock(&output_lock);
    printf("FILE\t%s\t%lld\t%016llx\n", path, (long long)size, (unsigned long long)h);
    pthread_mutex_unlock(&output_lock);

    dupes_add(path, size, h);       // remember it for duplicates
    stat_inc(&counts.processed);    // success, count it (stat increment)
}

// ---------- scanning a folder ---------- //

void scan_dir(const char *dir) {    // looks @ every entry in a folder
    // subfolders = queued for later, regular files = read and hashed, everything else = skipped.

    DIR *d = opendir(dir); // reads folder's entries, prints msg if fails (like no permission)
    if (d == NULL) {
        fprintf(stderr, "warning: cannot open folder %s\n", dir);
        stat_inc(&counts.folder_errors);
        return;
    }

    struct dirent *e;               // directory entry
    char child[MAX_PATH_LENGTH];    // local: every thread has its own copy

    // readdir returns next entry OR null when the folder is finished.
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e -> d_name, ".") == 0 || strcmp(e -> d_name, "..") == 0) // every folder lists '.' and '..'
            continue;

        snprintf(child, sizeof child, "%s/%s", dir, e -> d_name); // build the full path (folder/test + "/" + "abc.txt")

        struct stat st; // lsat fills the structure (st) w/ the entry's type and size.
        if (lstat(child, &st) != 0) {
            stat_inc(&counts.examined);
            stat_inc(&counts.failed);
            continue;
        }

        if (S_ISDIR(st.st_mode)) { // subfolders, queue only if we haven't seen it before.
            if (visited_add(st.st_dev, st.st_ino)) // checks and records the folder
                queue_push(&work_queue, child); // push copies the path..
            continue;                           // .. andfolders aren't counted as files
        }

        // non-folder entries
        stat_inc(&counts.examined);

        if (S_ISLNK(st.st_mode))
            stat_inc(&counts.skipped);          // don't follow symlinks
        else if (S_ISREG(st.st_mode) && passes_filter(e -> d_name, st.st_size))
            process_file(child, st.st_size);    // counts itself as processed or failed
        else
            stat_inc(&counts.skipped);          // wrong extension, too big, irregular file 
    }
    closedir(d); // release
}

// ---------- worker loop ---------- //

void *worker(void *arg) {       // the loop every thread runs.
    (void)arg;                  // we don't use the argument
    char *dir;

    // keep taking folders until queue_pop says there's no more work (returns NULL).
    while ((dir = queue_pop(&work_queue)) != NULL) {
        scan_dir(dir);           // pushes subfolders BEFORE queue_done
        free(dir);               // pop handed us ownership of the string

        queue_done(&work_queue); // folder is finished, calling queue_done earlier could desync pending or mess w/ threads
    }
    return NULL;                // a thread's function must return a void
}

// ---------- main (v1) ---------- //

int main(int argc, char **argv) {
    // STEP 1: Read the command line into 'settings'
    char *root;

    if (parse_args(argc, argv, &root) != 0)
        return 1; // bad arguments: usage already printed

    // STEP 2: make sure root exists and is a folder.
    struct stat st;
    if (stat(root, &st) != 0 || !S_ISDIR(st.st_mode)) {
        fprintf(stderr, "error: '%s' is not a folder\n", root);
        return 1;
    }

    // STEP 3: set up shared structures, then seed the queue with the root.
    queue_init(&work_queue);            // initialize queue
    dupes_init();                       // initialize dupes
    visited_add(st.st_dev, st.st_ino);  // add to the visited list
    queue_push(&work_queue, root);      // pending becomes 1

    // STEP 4: Time the scan w/ the monotonic clock.
    double t0 = now_seconds();

    pthread_t *tids = malloc(settings.thread_count * sizeof *tids); // memory allocation

    for (int i = 0; i < settings.thread_count; i++) {
        if (pthread_create(&tids[i], NULL, worker, NULL) != 0) {    // starts a new thread, stores ID. pthread_create returns 0 on success, so if it doesn't..
            fprintf(stderr, "error: pthread_create failed\n");      // .. print an error that it failed to create, and return 1.
            return 1;
        }
    }
    for (int i = 0; i < settings.thread_count; i++)
        pthread_join(tids[i], NULL);
    free(tids);

    double t1 = now_seconds();
    fflush(stdout);

    FILE *d = fopen("dupes.txt", "w");
    if (d == NULL) { perror("dupes.txt"); return 1; }   // open the file, if it's null print the error, otherwise...
    int groups = dupes_report_files(d);                 // ...report dupe files and pairs
    int pairs  = dupes_report_folders(d, root);
    fclose(d);

    print_summary(t1 - t0, groups, pairs);              // print the whole summary

    queue_destroy(&work_queue);                         // reset queue, dupes, and visited files.
    dupes_free();
    visited_free();
    return 0;
}
#include "queue.h"

// -- work queue: a standard, singly linked list w/ a tail pointer. -- //
                        // - john evans 12/3/26

void queue_init(work_queue_t *q) { // initializer
    q -> head = q -> tail = NULL;
    q -> pending = 0;
    pthread_mutex_init(&q -> mu, NULL);
    pthread_cond_init(&q -> cv, NULL);
}

void queue_push(work_queue_t *q, const char *path) { // push onto the queue
    qnode_t *n = malloc(sizeof *n);
    n -> path = strdup(path);  // string dup in push b/c the caller builds path on local buffer & is overwritten.
    n -> next = NULL;
    pthread_mutex_lock(&q -> mu);
    if (q -> tail) q -> tail -> next = n; else q -> head = n;
    q -> tail = n;
    q -> pending++;
    pthread_cond_signal(&q -> cv); // lock is only held for a few pointer updates b/c memory allocation and string duplicate happens before it.
    pthread_mutex_unlock(&q -> mu);
}

char *queue_pop(work_queue_t *q) { // pop off of the queue
    pthread_mutex_lock(&q -> mu); // unlocks mutex, puts thread to sleep, relocks mutex
    while (q -> head == NULL && q -> pending > 0)
        pthread_cond_wait(&q -> cv, &q -> mu);  // waits to see if the head is null and the queue is empty
    if (q -> head == NULL) {                    // if pending == 0, all work finished
        pthread_mutex_unlock(&q -> mu);
        return NULL;
    }
    qnode_t *n = q -> head;
    q -> head = n -> next;
    if (!q -> head) q -> tail = NULL; // take the last node, set tail to NULL or the next push writes to a free node.
    pthread_mutex_unlock(&q -> mu);
    char *p = n -> path;
    free(n);
    return p;
}

void queue_done(work_queue_t *q) {
    pthread_mutex_lock(&q -> mu);
    q -> pending--;  // subtract loop control variable
    if (q -> pending == 0) pthread_cond_broadcast(&q -> cv);  // wake everyone to exit
    pthread_mutex_unlock(&q -> mu);
}

void queue_destroy(work_queue_t *q) { // free the target from the queue
    while (q -> head) {
        qnode_t *n = q -> head;
        q -> head = n -> next;
        free(n -> path);
        free(n);
    }
    pthread_mutex_destroy(&q -> mu);
    pthread_cond_destroy(&q -> cv);
}

// ---------- the visited set of (device, inode) ---------- //
// hash set w/ chaining, 4096 buckets, and each is a short linked list.

#define VBUCKETS 4096
typedef struct vnode { dev_t dev; ino_t ino; struct vnode *next; } vnode_t;
static vnode_t *visited[VBUCKETS];
static pthread_mutex_t visited_lock = PTHREAD_MUTEX_INITIALIZER;

int visited_add(dev_t dev, ino_t ino) {
    size_t b = (size_t)(dev ^ ino) % VBUCKETS; // picks the bucket
    pthread_mutex_lock(&visited_lock);
    for (vnode_t *v = visited[b]; v; v = v -> next) {
        if (v -> dev == dev && v -> ino == ino) {
            pthread_mutex_unlock(&visited_lock); // unlock before return
            return 0;                  // returns that it has been seen before
        }
    }
    vnode_t *v = malloc(sizeof *v);
    v -> dev = dev;
    v -> ino = ino;
    v -> next = visited[b];
    visited[b] = v;
    pthread_mutex_unlock(&visited_lock); // unlock before return
    return 1;                          // returns that this is a new folder
}

void visited_free(void) {
    for (int b = 0; b < VBUCKETS; b++) {
        vnode_t *v = visited[b];
        while (v) { vnode_t *nx = v -> next; free(v); v = nx; }
        visited[b] = NULL;
    }
}
#ifndef QUEUE_H
#define QUEUE_H
#include "common.h"

typedef struct qnode { char *path; struct qnode *next; } qnode_t;

typedef struct {
    qnode_t *head, *tail;
    int pending;              // the # of folders queued OR being scanned
    pthread_mutex_t mu;
    pthread_cond_t  cv;
} work_queue_t;

void  queue_init(work_queue_t *q);
void  queue_push(work_queue_t *q, const char *path); // string duplicate path, pending++
char *queue_pop(work_queue_t *q);   // the caller frees; NULL = no more work 
void  queue_done(work_queue_t *q);  // pending-- after a folder is fully scanned
void  queue_destroy(work_queue_t *q);

int   visited_add(dev_t dev, ino_t ino); // 1 = new folder, 0 = seen before
void  visited_free(void);

#endif
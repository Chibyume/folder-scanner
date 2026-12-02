#include "common.h"
#include "queue.h"
#include "dupes.h"

// globals declared in common.h are defined here
settings_t settings;
counts_t   counts;
pthread_mutex_t counts_lock = PTHREAD_MUTEX_INITIALIZER; // sets up a mutex (lock) compile time, so we don't need a call for a global one.
pthread_mutex_t output_lock = PTHREAD_MUTEX_INITIALIZER;

int main(void) { 
    return 0; 
}
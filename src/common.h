#ifndef COMMON_H
#define COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pthread.h>

#define PATH_MAX_LEN 4096   // max path length
#define MAX_EXTS     16     // max extensions

typedef struct {
    int   threads;                  // -t, default is 4          
    long  max_bytes;                // -m, default is 1048576    
    char *extensions[MAX_EXTS];     // -e, default is {".txt"}   
    int   extension_count;          // # of extensions
} settings_t;

typedef struct {
    long examined;    // this is every non-folder entry we looked at   
    long processed;   // passed the filters & was read    
    long skipped;     // symlink, wrong extension, too big  
    long failed;      // could not be opened or read         
    long dir_errors;  // folders that could not be opened  
} counts_t;

extern settings_t settings; // global copy for the settings
extern counts_t  counts;    // global copy for the counters
extern pthread_mutex_t counts_lock, output_lock; // locks for counters & stdout

#endif
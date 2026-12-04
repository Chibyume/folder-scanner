#ifndef COMMON_H
#define COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <pthread.h>

#define MAX_PATH_LENGTH 4096
#define MAX_EXTENSIONS  16

typedef struct {
    int   thread_count;                 // -t, default 4         
    long  max_file_size;                // -m, default 1048576   
    char *extensions[MAX_EXTENSIONS];   // -e, default {".txt"}  
    int   extension_count;              // how many in the list  
} settings_t;

typedef struct {
    long examined;        // every non-folder entry we looked at 
    long processed;       // passed the filters and was read     
    long skipped;         // symlink, wrong extension, too big   
    long failed;          // could not be opened or read         
    long folder_errors;   // folders that could not be opened    
} counts_t;

extern settings_t settings;
extern counts_t   counts;
extern pthread_mutex_t counts_lock, output_lock;

#endif
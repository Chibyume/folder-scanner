#ifndef DUPES_H
#define DUPES_H
#include "common.h"

uint64_t fnv1a(const unsigned char *buf, size_t n); // hashing algorithm, returns an unsigned int64
double now_seconds(void);   // clock_gettime(CLOCK_MONOTONIC) as seconds

void dupes_init(void); // initializer

void dupes_add(const char *path, off_t size, uint64_t hash);    // adds to the duplicates, is now thread-safe
int  dupes_report_files(FILE *out);                             // returns # of groups 
int  dupes_report_folders(FILE *out, const char *root);         // returns # of pairs  
void dupes_free(void);

void print_summary(double secs, int dup_file_groups, int dup_folder_pairs); // print function

#endif
#ifndef INDEX_H
#define INDEX_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Resize an array and stop if its size overflows or memory runs out.
static inline void *resize(void *ptr, size_t count, size_t size) {
    void *result = NULL;
    if (count <= SIZE_MAX / size)
        result = realloc(ptr, count * size);
    if (!result) {
        fputs("out of memory\n", stderr);
        exit(EXIT_FAILURE);
    }
    return result;
}

// Keep a copy of a string after its input buffer changes.
static inline char *copy_string(const char *s) {
    size_t size = strlen(s) + 1;
    return memcpy(resize(NULL, size, 1), s, size);
}

// Return one tab-separated field and move to the next one.
static inline char *next_field(char **line) {
    if (!*line)
        return NULL;
    char *field = *line;
    char *tab = strchr(field, '\t');
    if (tab)
        *tab++ = '\0';
    *line = tab;
    return field;
}

// Treat ASCII letters and digits as part of a word.
static inline int word_char(int ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
           (ch >= '0' && ch <= '9');
}

// Convert uppercase ASCII letters to lowercase.
static inline int lower_char(int ch) {
    if (ch >= 'A' && ch <= 'Z')
        return ch + ('a' - 'A');
    return ch;
}

#endif

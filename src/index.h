#ifndef INDEX_H
#define INDEX_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------- memory helpers ---------- //

static inline void *resize(void *ptr, size_t count, size_t size) {
    void *result = NULL;
    if (count <= SIZE_MAX / size)  // check for overflow before multiplying
        result = realloc(ptr, count * size);
    if (!result) {
        fputs("out of memory\n", stderr);
        exit(EXIT_FAILURE);
    }
    return result;
}

static inline char *copy_string(const char *s) {
    size_t size = strlen(s) + 1;  // +1 for the '\0'
    return memcpy(resize(NULL, size, 1), s, size);
}

// ---------- tabs separate the fields on each line ---------- //

static inline char *next_field(char **line) {
    if (!*line)
        return NULL;
    char *field = *line;
    char *tab = strchr(field, '\t');
    if (tab)
        *tab++ = '\0';  // end this field and move past the tab
    *line = tab;
    return field;
}

// ---------- word helpers ---------- //

static inline int word_char(int ch) {  // 1 = letter or digit, 0 = separator
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
           (ch >= '0' && ch <= '9');
}

static inline int lower_char(int ch) {  // A thru Z -> a thru z
    if (ch >= 'A' && ch <= 'Z')
        return ch + ('a' - 'A');
    return ch;
}

#endif

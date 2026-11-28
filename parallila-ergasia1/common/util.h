/*
 * util.h: μικρές βοηθητικές συναρτήσεις για έλεγχο ορισμάτων και αποτυχιών.
 */
#ifndef UTIL_H
#define UTIL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* Μετατρέπει το s σε ακέραιο στο [min, max]· αλλιώς τυπώνει μήνυμα και τερματίζει. */
static inline long Parse_long(const char *s, long min, long max, const char *name)
{
    char *end;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < min || v > max) {
        fprintf(stderr, "Invalid %s: '%s' (expected an integer in [%ld, %ld])\n",
                name, s, min, max);
        exit(1);
    }
    return v;
}

/* malloc που τερματίζει το πρόγραμμα αν αποτύχει. */
static inline void *Malloc_or_die(size_t bytes)
{
    void *ptr = malloc(bytes);
    if (ptr == NULL && bytes > 0) {
        perror("malloc");
        exit(1);
    }
    return ptr;
}

/* Οι συναρτήσεις Pthreads επιστρέφουν 0 ή κωδικό σφάλματος (δεν θέτουν errno). */
static inline void Check_rc(int rc, const char *what)
{
    if (rc != 0) {
        fprintf(stderr, "%s: %s\n", what, strerror(rc));
        exit(1);
    }
}

#endif

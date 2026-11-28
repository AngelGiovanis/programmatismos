/*
 * timer.h: μακροεντολή χρονομέτρησης, στο ύφος του timer.h του βιβλίου
 * (Pacheco & Malensek). Το βιβλίο χρησιμοποιεί gettimeofday· εδώ χρησιμοποιούμε
 * clock_gettime(CLOCK_MONOTONIC), ένα ρολόι τοίχου (wall clock) που δεν
 * επηρεάζεται από αλλαγές της ώρας του συστήματος.
 *
 * Χρήση:  double start, finish;
 *         GET_TIME(start);  ...κώδικας...  GET_TIME(finish);
 *         printf("%e\n", finish - start);
 */
#ifndef TIMER_H
#define TIMER_H

#include <time.h>

#define GET_TIME(now) {                                   \
    struct timespec t_;                                   \
    clock_gettime(CLOCK_MONOTONIC, &t_);                  \
    (now) = t_.tv_sec + t_.tv_nsec / 1000000000.0;        \
}

#endif

/*
 * timer.h: χρονομέτρηση, όπως το timer.h του βιβλίου (Pacheco & Malensek).
 * Το βιβλίο χρησιμοποιεί gettimeofday. Εδώ χρησιμοποιούμε clock_gettime με
 * CLOCK_MONOTONIC: ένα ρολόι που δεν «πηδάει» αν αλλάξει η ώρα του συστήματος.
 *
 * Χρήση:  double start, finish;
 *         GET_TIME(start);
 *         ... κώδικας ...
 *         GET_TIME(finish);
 *         printf("%f\n", finish - start);      (δευτερόλεπτα)
 */
#ifndef TIMER_H
#define TIMER_H

#include <time.h>

#define GET_TIME(now) {                          \
    struct timespec ts;                          \
    clock_gettime(CLOCK_MONOTONIC, &ts);         \
    now = ts.tv_sec + ts.tv_nsec / 1000000000.0; \
}

#endif

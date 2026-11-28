/*
 * Άσκηση 1.2: Κοινόχρηστος μετρητής που αυξάνουν όλα τα νήματα.
 * Το counter++ είναι ανάγνωση-πρόσθεση-εγγραφή, άρα χωρίς προστασία έχουμε
 * συνθήκη ανταγωνισμού (race condition). Τρεις τρόποι προστασίας:
 *   mutex  : pthread_mutex_lock / unlock γύρω από το counter++
 *   rwlock : pthread_rwlock_wrlock (γράφουμε, άρα κλείδωμα ΕΓΓΡΑΦΗΣ)
 *   atomic : __atomic_fetch_add (μία ατομική εντολή load-modify-store)
 *
 * Χρήση: ./counter threads iterations mutex|rwlock|atomic
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "../common/timer.h"
#include "../common/util.h"

enum mode { MUTEX, RWLOCK, ATOMIC };

/* Καθολικές (κοινόχρηστες) μεταβλητές */
int  thread_count;
long iterations;                 /* επαναλήψεις ΑΝΑ νήμα */
enum mode mode;
long long counter = 0;           /* η κοινόχρηστη μεταβλητή (αρχικά 0 από τη main) */
pthread_mutex_t  mutex  = PTHREAD_MUTEX_INITIALIZER;
pthread_rwlock_t rwlock = PTHREAD_RWLOCK_INITIALIZER;

/* Ο έλεγχος του mode γίνεται έξω από τον βρόχο, ώστε να μη μετράει στον χρόνο. */
void *Thread_work(void *rank)
{
    (void) rank;
    if (mode == MUTEX) {
        for (long i = 0; i < iterations; i++) {
            pthread_mutex_lock(&mutex);
            counter++;
            pthread_mutex_unlock(&mutex);
        }
    } else if (mode == RWLOCK) {
        for (long i = 0; i < iterations; i++) {
            pthread_rwlock_wrlock(&rwlock);
            counter++;
            pthread_rwlock_unlock(&rwlock);
        }
    } else {
        /* RELAXED: χρειαζόμαστε μόνο ατομικότητα· το pthread_join εγγυάται
           ότι η main βλέπει την τελική τιμή. */
        for (long i = 0; i < iterations; i++)
            __atomic_fetch_add(&counter, 1, __ATOMIC_RELAXED);
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    long thread;
    pthread_t *thread_handles;
    double start, finish;

    if (argc != 4) {
        fprintf(stderr, "Usage: %s threads iterations mutex|rwlock|atomic\n", argv[0]);
        return 1;
    }
    thread_count = (int)Parse_long(argv[1], 1, 100000, "threads");
    iterations   = Parse_long(argv[2], 0, 1000000000000L, "iterations");
    if      (strcmp(argv[3], "mutex")  == 0) mode = MUTEX;
    else if (strcmp(argv[3], "rwlock") == 0) mode = RWLOCK;
    else if (strcmp(argv[3], "atomic") == 0) mode = ATOMIC;
    else {
        fprintf(stderr, "Unknown mode '%s' (use mutex, rwlock or atomic)\n", argv[3]);
        return 1;
    }

    thread_handles = Malloc_or_die((size_t)thread_count * sizeof(pthread_t));

    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        Check_rc(pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread),
                 "pthread_create");
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    long long expected = (long long)thread_count * iterations;
    printf("threads: %d\niterations: %ld\nmode: %s\n", thread_count, iterations, argv[3]);
    printf("final: %lld\nexpected: %lld\n", counter, expected);
    printf("time: %.6f\n", finish - start);
    printf("verify: %s\n", counter == expected ? "OK" : "FAIL");

    pthread_mutex_destroy(&mutex);
    pthread_rwlock_destroy(&rwlock);
    free(thread_handles);
    return counter == expected ? 0 : 2;
}

/*
 * Άσκηση 1.2: Όλα τα νήματα αυξάνουν μια κοινόχρηστη μεταβλητή (counter).
 *
 * Το counter++ ο επεξεργαστής το κάνει σε 3 βήματα: διάβασμα, +1, γράψιμο.
 * Αν δύο νήματα το κάνουν ταυτόχρονα, μπορεί να χαθεί μια αύξηση
 * (συνθήκη ανταγωνισμού / race condition). Τρεις τρόποι προστασίας:
 *   mutex  : pthread_mutex_lock / unlock γύρω από το counter++
 *   rwlock : pthread_rwlock_wrlock / unlock (κλείδωμα ΕΓΓΡΑΦΗΣ, γιατί γράφουμε)
 *   atomic : __atomic_fetch_add, μία αδιαίρετη (ατομική) εντολή του επεξεργαστή
 *
 * Χρήση:  ./counter threads iterations mutex|rwlock|atomic
 *         (iterations = επαναλήψεις ΑΝΑ νήμα)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "../common/timer.h"

#define MUTEX  0
#define RWLOCK 1
#define ATOMIC 2

/* Κοινόχρηστες μεταβλητές */
int thread_count;
long iterations;
int mode;                       /* MUTEX, RWLOCK ή ATOMIC */
long long counter = 0;          /* η κοινόχρηστη μεταβλητή, ξεκινά από 0 */
pthread_mutex_t mutex;
pthread_rwlock_t rwlock;


/* Το if για το mode είναι έξω από το for, για να μη μετράει στον χρόνο. */
void *Thread_work(void *rank)
{
    long i;

    if (mode == MUTEX) {
        for (i = 0; i < iterations; i++) {
            pthread_mutex_lock(&mutex);
            counter++;
            pthread_mutex_unlock(&mutex);
        }
    } else if (mode == RWLOCK) {
        for (i = 0; i < iterations; i++) {
            pthread_rwlock_wrlock(&rwlock);
            counter++;
            pthread_rwlock_unlock(&rwlock);
        }
    } else {
        /* Ατομική πρόσθεση: το διάβασμα, το +1 και το γράψιμο γίνονται σαν
           μία εντολή, οπότε κανένα άλλο νήμα δεν μπορεί να «μπει στη μέση». */
        for (i = 0; i < iterations; i++)
            __atomic_fetch_add(&counter, 1, __ATOMIC_SEQ_CST);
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
    thread_count = strtol(argv[1], NULL, 10);
    iterations   = strtol(argv[2], NULL, 10);
    if (thread_count < 1 || iterations < 0) {
        fprintf(stderr, "Invalid arguments: need threads >= 1, iterations >= 0\n");
        return 1;
    }
    if (strcmp(argv[3], "mutex") == 0) {
        mode = MUTEX;
    } else if (strcmp(argv[3], "rwlock") == 0) {
        mode = RWLOCK;
    } else if (strcmp(argv[3], "atomic") == 0) {
        mode = ATOMIC;
    } else {
        fprintf(stderr, "Unknown mode '%s' (use mutex, rwlock or atomic)\n", argv[3]);
        return 1;
    }

    pthread_mutex_init(&mutex, NULL);
    pthread_rwlock_init(&rwlock, NULL);
    thread_handles = malloc(thread_count * sizeof(pthread_t));

    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    long long expected = (long long) thread_count * iterations;
    printf("threads: %d\n", thread_count);
    printf("iterations: %ld\n", iterations);
    printf("mode: %s\n", argv[3]);
    printf("final: %lld\n", counter);
    printf("expected: %lld\n", expected);
    printf("time: %.6f\n", finish - start);
    if (counter == expected)
        printf("verify: OK\n");
    else
        printf("verify: FAIL\n");

    pthread_mutex_destroy(&mutex);
    pthread_rwlock_destroy(&rwlock);
    free(thread_handles);
    return 0;
}

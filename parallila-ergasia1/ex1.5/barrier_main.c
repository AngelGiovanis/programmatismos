/*
 * Άσκηση 1.5: όλα τα νήματα εκτελούν N επαναλήψεις και σε κάθε μία
 * συγχρονίζονται στο ίδιο φράγμα:
 *     for (i = 0; i < N; i++) barrier_wait(&barrier);
 * Η υλοποίηση του φράγματος επιλέγεται κατά τη μεταγλώττιση (βλ. barriers.h),
 * οπότε προκύπτουν 4 εκτελέσιμα: bar_pthread, bar_cond, bar_sense, bar_tree.
 *
 * Με -DCHECK: πριν από το φράγμα κάθε νήμα δηλώνει σε ποια επανάληψη έφτασε,
 * και μετά ελέγχει ότι ΟΛΑ έφτασαν τουλάχιστον εκεί (η ιδέα της διαφάνειας
 * «Χρησιμοποιώντας φράγματα στην αποσφαλμάτωση»). Ο έλεγχος κοστίζει, γι' αυτό
 * δεν χρησιμοποιείται στις μετρήσεις.
 *
 * Χρήση: ./bar_<impl> threads iterations
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../common/timer.h"
#include "../common/util.h"
#include "barriers.h"

/* Καθολικές (κοινόχρηστες) μεταβλητές */
int  thread_count;
long iterations;
barrier_t barrier;
#ifdef CHECK
long *progress;        /* progress[t] = σε πόσα φράγματα έχει φτάσει το νήμα t */
#endif

void *Thread_work(void *rank)
{
    long my_rank = (long) rank;
    int local_sense = 0;               /* ιδιωτικό sense του νήματος */

    for (long i = 0; i < iterations; i++) {
#ifdef CHECK
        __atomic_store_n(&progress[my_rank], i + 1, __ATOMIC_RELAXED);
#endif
        Barrier_wait(&barrier, my_rank, &local_sense);
#ifdef CHECK
        for (int t = 0; t < thread_count; t++)
            if (__atomic_load_n(&progress[t], __ATOMIC_RELAXED) < i + 1) {
                printf("BARRIER BROKEN: thread %ld passed barrier %ld before thread %d arrived\n",
                       my_rank, i, t);
                exit(3);
            }
#endif
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    long thread;
    pthread_t *thread_handles;
    double start, finish;

    if (argc != 3) {
        fprintf(stderr, "Usage: %s threads iterations\n", argv[0]);
        return 1;
    }
    thread_count = (int)Parse_long(argv[1], 1, 100000, "threads");
    iterations   = Parse_long(argv[2], 0, 1000000000000L, "iterations");

    thread_handles = Malloc_or_die((size_t)thread_count * sizeof(pthread_t));
#ifdef CHECK
    progress = calloc((size_t)thread_count, sizeof(long));
    if (progress == NULL) {
        perror("calloc");
        return 1;
    }
#endif
    Barrier_init(&barrier, thread_count);

    /* ο χρόνος περιλαμβάνει create και join */
    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        /* αν αποτύχει, τα ήδη ξεκινημένα νήματα θα περίμεναν για πάντα στο φράγμα,
           οπότε η Check_rc τερματίζει όλη τη διεργασία */
        Check_rc(pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread),
                 "pthread_create");
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    double elapsed = finish - start;
    printf("barrier: %s\n", BARRIER_NAME);
    printf("threads: %d\niterations: %ld\n", thread_count, iterations);
    printf("time: %.6f\n", elapsed);
    printf("time_per_barrier_us: %.4f\n", iterations > 0 ? elapsed / iterations * 1e6 : 0.0);
#ifdef CHECK
    printf("check: OK\n");
    free(progress);
#endif

    Barrier_destroy(&barrier);
    free(thread_handles);
    return 0;
}

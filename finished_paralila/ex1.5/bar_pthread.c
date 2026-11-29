/*
 * Άσκηση 1.5 (i): φράγμα της βιβλιοθήκης Pthreads (pthread_barrier).
 * Όλα τα νήματα εκτελούν N επαναλήψεις και σε κάθε μία περιμένουν στο ίδιο φράγμα:
 *     for (i = 0; i < N; i++)
 *         barrier_wait(&barrier);
 *
 * Χρήση:  ./bar_pthread threads iterations
 *
 * Με -DCHECK (εκτελέσιμο bar_pthread_check) το πρόγραμμα ελέγχει επιπλέον ότι
 * κανένα νήμα δεν περνάει το φράγμα πριν φτάσουν όλα. Ο έλεγχος κοστίζει
 * χρόνο, γι' αυτό δεν χρησιμοποιείται στις μετρήσεις.
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../common/timer.h"

/* Κοινόχρηστες μεταβλητές */
int thread_count;
long iterations;
pthread_barrier_t barrier;

#ifdef CHECK
long *progress;        /* progress[t] = σε πόσα φράγματα έχει φτάσει το νήμα t */

/* Μετά το φράγμα i, όλα τα νήματα πρέπει να έχουν φτάσει τουλάχιστον σε αυτό. */
void Check_progress(long my_rank, long i)
{
    for (int t = 0; t < thread_count; t++)
        if (__atomic_load_n(&progress[t], __ATOMIC_SEQ_CST) < i + 1) {
            printf("BARRIER BROKEN: thread %ld passed barrier %ld before thread %d arrived\n",
                   my_rank, i, t);
            exit(3);
        }
}
#endif


void *Thread_work(void *rank)
{
#ifdef CHECK
    long my_rank = (long) rank;     /* το χρειαζόμαστε μόνο για τον έλεγχο */
#endif

    for (long i = 0; i < iterations; i++) {
#ifdef CHECK
        __atomic_store_n(&progress[my_rank], i + 1, __ATOMIC_SEQ_CST);
#endif
        pthread_barrier_wait(&barrier);
#ifdef CHECK
        Check_progress(my_rank, i);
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
    thread_count = strtol(argv[1], NULL, 10);
    iterations   = strtol(argv[2], NULL, 10);
    if (thread_count < 1 || iterations < 0) {
        fprintf(stderr, "Invalid arguments: need threads >= 1, iterations >= 0\n");
        return 1;
    }

    thread_handles = malloc(thread_count * sizeof(pthread_t));
#ifdef CHECK
    progress = calloc(thread_count, sizeof(long));
#endif
    /* Το φράγμα «ανοίγει» όταν φτάσουν thread_count νήματα. Είναι ήδη
       επαναχρησιμοποιούμενο: μπορούμε να το χρησιμοποιήσουμε ξανά και ξανά. */
    pthread_barrier_init(&barrier, NULL, thread_count);

    /* ο χρόνος περιλαμβάνει create και join */
    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    double elapsed = finish - start;
    printf("barrier: pthread\n");
    printf("threads: %d\n", thread_count);
    printf("iterations: %ld\n", iterations);
    printf("time: %.6f\n", elapsed);
    if (iterations > 0)
        printf("time_per_barrier_us: %.4f\n", elapsed / iterations * 1000000.0);
    else
        printf("time_per_barrier_us: 0\n");
#ifdef CHECK
    printf("check: OK\n");
    free(progress);
#endif

    pthread_barrier_destroy(&barrier);
    free(thread_handles);
    return 0;
}

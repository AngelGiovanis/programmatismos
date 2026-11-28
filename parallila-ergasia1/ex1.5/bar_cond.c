/*
 * Άσκηση 1.5 (ii): φράγμα με mutex και μεταβλητή συνθήκης (condition variable),
 * όπως το pth_cond_bar.c του βιβλίου (διαφάνεια «Υλοποιώντας φράγματα με
 * μεταβλητές συνθήκης»). Δεν κάνει αναμονή σε εγρήγορση: τα νήματα που
 * περιμένουν «κοιμούνται» και δεν καίνε χρόνο επεξεργαστή.
 *
 * Χρήση:  ./bar_cond threads iterations
 * Με -DCHECK (bar_cond_check): έλεγχος ότι κανένα νήμα δεν περνά νωρίς.
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../common/timer.h"

/* Κοινόχρηστες μεταβλητές */
int thread_count;
long iterations;

/* ---- Το φράγμα ---- */
pthread_mutex_t mutex;
pthread_cond_t cond_var;
int counter = 0;        /* πόσα νήματα έχουν φτάσει στο φράγμα αυτή τη φορά */
long phase = 0;         /* αυξάνεται κατά 1 κάθε φορά που ανοίγει το φράγμα */

/*
 * Υπό το mutex κάθε νήμα αυξάνει τον counter.
 *   - Ο τελευταίος που φτάνει μηδενίζει τον counter (για την επόμενη χρήση),
 *     αλλάζει τη φάση και ξυπνάει όλους τους άλλους (broadcast).
 *   - Οι υπόλοιποι κοιμούνται στο pthread_cond_wait.
 *
 * Διαφορά από το βιβλίο: η pthread_cond_wait μπορεί να επιστρέψει και χωρίς
 * να έχει γίνει broadcast (spurious wakeup). Γι' αυτό κάθε νήμα θυμάται τη
 * φάση στην οποία μπήκε (my_phase) και ξανακοιμάται ΟΣΟ η φάση δεν έχει
 * αλλάξει. Τη φάση την αλλάζει μόνο ο τελευταίος, άρα κανείς δεν βγαίνει νωρίς.
 */
void Barrier_wait(void)
{
    pthread_mutex_lock(&mutex);
    long my_phase = phase;
    counter++;
    if (counter == thread_count) {
        counter = 0;
        phase++;
        pthread_cond_broadcast(&cond_var);
    } else {
        while (phase == my_phase)
            pthread_cond_wait(&cond_var, &mutex);
    }
    pthread_mutex_unlock(&mutex);
}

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
        Barrier_wait();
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
    pthread_mutex_init(&mutex, NULL);
    pthread_cond_init(&cond_var, NULL);

    /* ο χρόνος περιλαμβάνει create και join */
    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    double elapsed = finish - start;
    printf("barrier: cond\n");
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

    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&cond_var);
    free(thread_handles);
    return 0;
}

/*
 * Άσκηση 1.5 (iii): centralized sense-reversal barrier.
 * Κάνει αναμονή σε εγρήγορση (busy-wait), αλλά είναι επαναχρησιμοποιούμενο.
 *
 * Χρήση:  ./bar_sense threads iterations
 * Με -DCHECK (bar_sense_check): έλεγχος ότι κανένα νήμα δεν περνά νωρίς.
 *
 * Γιατί χρειάζεται η σημαία (sense): το απλό φράγμα των διαφανειών
 *     counter++;  while (counter < thread_count);
 * δεν ξαναχρησιμοποιείται, γιατί για να ξεκινήσει πάλι από 0 ο counter πρέπει
 * κάποιος να τον μηδενίσει. Αν τον μηδενίσει πριν βγουν όλοι από το while,
 * ένα αργό νήμα μπορεί να μη δει ποτέ counter == thread_count και να κολλήσει.
 *
 * Εδώ τα νήματα ΔΕΝ περιμένουν τον μετρητή, αλλά μια σημαία (sense) που
 * αλλάζει τιμή (0, 1, 0, 1, ...) σε κάθε χρήση του φράγματος. Κάθε νήμα έχει
 * ιδιωτική μεταβλητή my_sense: την τιμή που περιμένει να πάρει η σημαία.
 *
 * Χρησιμοποιούμε τις ατομικές εντολές του gcc (__atomic_...) με τη διάταξη
 * __ATOMIC_SEQ_CST, την πιο αυστηρή και ασφαλή. Με απλή μεταβλητή ο
 * μεταγλωττιστής θα μπορούσε να διαβάσει τη σημαία μία φορά και να μείνει
 * για πάντα στο while (το πρόβλημα του busy-waiting που αναφέρουν οι διαφάνειες).
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../common/timer.h"

/* Κοινόχρηστες μεταβλητές */
int thread_count;
long iterations;

/* ---- Το φράγμα ---- */
int count;              /* πόσα νήματα δεν έχουν φτάσει ακόμα (ξεκινά από thread_count) */
int sense = 0;          /* η κοινή σημαία */

void Barrier_wait(int my_sense)
{
    /* Μειώνουμε ατομικά το count κατά 1. Η συνάρτηση επιστρέφει τη ΝΕΑ τιμή. */
    if (__atomic_sub_fetch(&count, 1, __ATOMIC_SEQ_CST) == 0) {
        /* Είμαι ο τελευταίος που έφτασε:
           1) ΠΡΩΤΑ ξαναγεμίζω τον μετρητή, ώστε να είναι έτοιμος για την επόμενη χρήση,
           2) ΜΕΤΑ αλλάζω τη σημαία, και έτσι ελευθερώνω όλους τους άλλους. */
        __atomic_store_n(&count, thread_count, __ATOMIC_SEQ_CST);
        __atomic_store_n(&sense, my_sense, __ATOMIC_SEQ_CST);
    } else {
        /* Περιμένω (busy-wait) μέχρι η σημαία να πάρει την τιμή my_sense. */
        while (__atomic_load_n(&sense, __ATOMIC_SEQ_CST) != my_sense)
            ;
    }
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
    int my_sense = 0;               /* ιδιωτική: κάθε νήμα έχει τη δική του */

    for (long i = 0; i < iterations; i++) {
#ifdef CHECK
        __atomic_store_n(&progress[my_rank], i + 1, __ATOMIC_SEQ_CST);
#endif
        my_sense = 1 - my_sense;    /* σε κάθε χρήση περιμένουμε την αντίθετη τιμή */
        Barrier_wait(my_sense);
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
    count = thread_count;
    sense = 0;

    /* ο χρόνος περιλαμβάνει create και join */
    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    double elapsed = finish - start;
    printf("barrier: sense\n");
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

    free(thread_handles);
    return 0;
}

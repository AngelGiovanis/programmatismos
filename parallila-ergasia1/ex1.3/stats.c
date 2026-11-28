/*
 * Άσκηση 1.3: Ανάλυση 4 πινάκων ακεραίων (τιμές 0-9) από ακριβώς 4 νήματα.
 * Το νήμα με αναγνωριστικό my_rank αναλύει τον πίνακα my_rank και γράφει
 * ΜΟΝΟ στο all_stats[my_rank].
 *
 * Το ίδιο αρχείο δίνει δύο εκδόσεις:
 *   χωρίς -DPADDED: η δομή της εκφώνησης (3 x 8 = 24 bytes). Γειτονικά στοιχεία
 *                   του all_stats πέφτουν στην ίδια γραμμή cache -> ψευδοκοινοχρησία
 *                   (false sharing, Κεφ. 2 και 4 των διαφανειών).
 *   με    -DPADDED: η δομή στοιχίζεται στα 64 bytes, άρα κάθε στοιχείο του
 *                   all_stats έχει δική του γραμμή cache.
 *
 * Χρήση: ./stats elements_per_array
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#include "../common/timer.h"
#include "../common/util.h"

#define NUM_THREADS 4

typedef struct {
    long long int nr_of_elements_equal_to_zero;
    long long int nr_of_elements_equal_to_one;
    long long int nr_of_elements_greater_than_one;
}
#ifdef PADDED
__attribute__((aligned(64)))
#endif
array_stats;

array_stats all_stats[NUM_THREADS];        /* αποτελέσματα παράλληλης εκτέλεσης */
array_stats serial_stats[NUM_THREADS];     /* αποτελέσματα σειριακής εκτέλεσης  */

int *arrays[NUM_THREADS];                  /* οι 4 πίνακες */
long size;                                 /* στοιχεία ανά πίνακα */

/* Μετράει μηδενικά, άσους και στοιχεία > 1 του a, γράφοντας κατευθείαν στο *s. */
static void Analyze(const int *a, array_stats *s)
{
    for (long i = 0; i < size; i++) {
        if (a[i] == 0)
            s->nr_of_elements_equal_to_zero++;
        else if (a[i] == 1)
            s->nr_of_elements_equal_to_one++;
        else
            s->nr_of_elements_greater_than_one++;
    }
}

/* Σειριακή εκδοχή: ακριβώς η ίδια ανάλυση για τους 4 πίνακες, ο ένας μετά τον άλλο. */
static void Analyze_serial(void)
{
    for (int t = 0; t < NUM_THREADS; t++)
        Analyze(arrays[t], &serial_stats[t]);
}

/* Δεν χρειάζεται mutex: κανένα στοιχείο του all_stats δεν το γράφουν δύο νήματα. */
void *Thread_work(void *rank)
{
    long my_rank = (long) rank;
    Analyze(arrays[my_rank], &all_stats[my_rank]);
    return NULL;
}

static int Same_stats(const array_stats *a, const array_stats *b)
{
    return a->nr_of_elements_equal_to_zero    == b->nr_of_elements_equal_to_zero &&
           a->nr_of_elements_equal_to_one     == b->nr_of_elements_equal_to_one &&
           a->nr_of_elements_greater_than_one == b->nr_of_elements_greater_than_one;
}

int main(int argc, char *argv[])
{
    long thread;
    pthread_t thread_handles[NUM_THREADS];
    double start, finish;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s elements_per_array\n", argv[0]);
        return 1;
    }
    size = Parse_long(argv[1], 1, 4000000000L, "elements_per_array");

    /* --- δέσμευση και αρχικοποίηση --- */
    GET_TIME(start);
    for (int t = 0; t < NUM_THREADS; t++) {
        arrays[t] = Malloc_or_die((size_t)size * sizeof(int));
        unsigned int seed = 1000u + (unsigned)t;      /* rand_r: η ασφαλής για νήματα εκδοχή */
        for (long i = 0; i < size; i++)
            arrays[t][i] = rand_r(&seed) % 10;        /* τιμές 0-9 */
    }
    GET_TIME(finish);
    double t_init = finish - start;

    /* --- σειριακά --- */
    GET_TIME(start);
    Analyze_serial();
    GET_TIME(finish);
    double t_serial = finish - start;

    /* --- παράλληλα: ακριβώς 4 νήματα, ένα ανά πίνακα (με create και join) --- */
    GET_TIME(start);
    for (thread = 0; thread < NUM_THREADS; thread++)
        Check_rc(pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread),
                 "pthread_create");
    for (thread = 0; thread < NUM_THREADS; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);
    double t_parallel = finish - start;

    /* --- επαλήθευση: ίδια αποτελέσματα με τη σειριακή και άθροισμα = size --- */
    int ok = 1;
    for (int t = 0; t < NUM_THREADS; t++) {
        const array_stats *s = &all_stats[t];
        if (!Same_stats(s, &serial_stats[t]))
            ok = 0;
        if (s->nr_of_elements_equal_to_zero + s->nr_of_elements_equal_to_one +
            s->nr_of_elements_greater_than_one != size)
            ok = 0;
    }

#ifdef PADDED
    printf("version: padded\n");
#else
    printf("version: original\n");
#endif
    printf("sizeof_array_stats: %zu\n", sizeof(array_stats));
    /* σε ποιο byte μιας γραμμής 64 bytes ξεκινά ο all_stats (για να φαίνεται ποια
       στοιχεία του μοιράζονται γραμμή cache) */
    printf("all_stats_offset_in_64B_line: %u\n", (unsigned)((uintptr_t)all_stats % 64));
    printf("elements: %ld\n", size);
    printf("init_time: %.6f\n", t_init);
    printf("serial_time: %.6f\n", t_serial);
    printf("parallel_time: %.6f\n", t_parallel);
    for (int t = 0; t < NUM_THREADS; t++)
        printf("array %d: zero=%lld one=%lld greater=%lld\n", t,
               all_stats[t].nr_of_elements_equal_to_zero,
               all_stats[t].nr_of_elements_equal_to_one,
               all_stats[t].nr_of_elements_greater_than_one);
    printf("verify: %s\n", ok ? "OK" : "FAIL");

    for (int t = 0; t < NUM_THREADS; t++)
        free(arrays[t]);
    return ok ? 0 : 2;
}

/*
 * Άσκηση 1.3: Ανάλυση 4 πινάκων ακεραίων (τιμές 0-9) από ακριβώς 4 νήματα.
 * Το νήμα my_rank αναλύει τον πίνακα my_rank και γράφει ΜΟΝΟ στο all_stats[my_rank].
 *
 * Από το ίδιο αρχείο φτιάχνονται δύο εκδόσεις (δες το Makefile):
 *   - χωρίς -DPADDED: η δομή όπως στην εκφώνηση, 3 x 8 = 24 bytes.
 *     Τα 4 στοιχεία του all_stats πιάνουν 96 συνεχόμενα bytes, άρα γειτονικά
 *     στοιχεία πέφτουν στην ίδια γραμμή cache (64 bytes): ψευδοκοινοχρησία
 *     (false sharing, Κεφ. 2 των διαφανειών).
 *   - με -DPADDED: προσθέτουμε 40 bytes «γέμισμα» (padding), ώστε η δομή να
 *     έχει 64 bytes και κάθε στοιχείο να πέφτει σε δική του γραμμή cache.
 *
 * Χρήση:  ./stats elements_per_array
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../common/timer.h"

#define NUM_THREADS 4

#ifdef PADDED
typedef struct {
    long long int nr_of_elements_equal_to_zero;
    long long int nr_of_elements_equal_to_one;
    long long int nr_of_elements_greater_than_one;
    char padding[40];                /* 24 + 40 = 64 bytes = μία γραμμή cache */
} array_stats;
#else
typedef struct {
    long long int nr_of_elements_equal_to_zero;
    long long int nr_of_elements_equal_to_one;
    long long int nr_of_elements_greater_than_one;
} array_stats;
#endif

array_stats all_stats[NUM_THREADS];      /* αποτελέσματα της παράλληλης εκτέλεσης */
array_stats serial_stats[NUM_THREADS];   /* αποτελέσματα της σειριακής εκτέλεσης  */
int *arrays[NUM_THREADS];                /* οι 4 πίνακες */
long size;                               /* πόσα στοιχεία έχει κάθε πίνακας */


/* Μετράει τα 0, τα 1 και τα >1 του πίνακα a και τα γράφει κατευθείαν στο *s. */
void Analyze(int *a, array_stats *s)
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


/* Δεν χρειάζεται mutex: κάθε νήμα γράφει σε διαφορετικό στοιχείο του all_stats. */
void *Thread_work(void *rank)
{
    long my_rank = (long) rank;
    Analyze(arrays[my_rank], &all_stats[my_rank]);
    return NULL;
}


int main(int argc, char *argv[])
{
    long thread;
    pthread_t thread_handles[NUM_THREADS];
    double start, finish;
    double init_time, serial_time, parallel_time;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s elements_per_array\n", argv[0]);
        return 1;
    }
    size = strtol(argv[1], NULL, 10);
    if (size < 1) {
        fprintf(stderr, "Invalid elements_per_array: need >= 1\n");
        return 1;
    }

    /* ---- Δέσμευση μνήμης και αρχικοποίηση ---- */
    GET_TIME(start);
    srand(1000);
    for (int t = 0; t < NUM_THREADS; t++) {
        arrays[t] = malloc(size * sizeof(int));
        if (arrays[t] == NULL) {
            fprintf(stderr, "Not enough memory\n");
            return 1;
        }
        for (long i = 0; i < size; i++)
            arrays[t][i] = rand() % 10;          /* τιμή από 0 έως 9 */
    }
    GET_TIME(finish);
    init_time = finish - start;

    /* ---- Σειριακά: η ίδια ανάλυση για τους 4 πίνακες, ο ένας μετά τον άλλο ---- */
    GET_TIME(start);
    for (int t = 0; t < NUM_THREADS; t++)
        Analyze(arrays[t], &serial_stats[t]);
    GET_TIME(finish);
    serial_time = finish - start;

    /* ---- Παράλληλα: 4 νήματα, ένα για κάθε πίνακα (με create και join) ---- */
    GET_TIME(start);
    for (thread = 0; thread < NUM_THREADS; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < NUM_THREADS; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);
    parallel_time = finish - start;

    /* ---- Επαλήθευση: ίδια αποτελέσματα με τη σειριακή, και άθροισμα = size ---- */
    int ok = 1;
    for (int t = 0; t < NUM_THREADS; t++) {
        array_stats *par = &all_stats[t];
        array_stats *ser = &serial_stats[t];
        if (par->nr_of_elements_equal_to_zero    != ser->nr_of_elements_equal_to_zero ||
            par->nr_of_elements_equal_to_one     != ser->nr_of_elements_equal_to_one ||
            par->nr_of_elements_greater_than_one != ser->nr_of_elements_greater_than_one)
            ok = 0;
        if (par->nr_of_elements_equal_to_zero + par->nr_of_elements_equal_to_one +
            par->nr_of_elements_greater_than_one != size)
            ok = 0;
    }

#ifdef PADDED
    printf("version: padded\n");
#else
    printf("version: original\n");
#endif
    printf("sizeof_array_stats: %lu\n", sizeof(array_stats));
    /* σε ποιο byte μιας γραμμής cache (64 bytes) ξεκινά ο πίνακας all_stats */
    printf("all_stats_offset_in_64B_line: %lu\n", (unsigned long) all_stats % 64);
    printf("elements: %ld\n", size);
    printf("init_time: %.6f\n", init_time);
    printf("serial_time: %.6f\n", serial_time);
    printf("parallel_time: %.6f\n", parallel_time);
    for (int t = 0; t < NUM_THREADS; t++)
        printf("array %d: zero=%lld one=%lld greater=%lld\n", t,
               all_stats[t].nr_of_elements_equal_to_zero,
               all_stats[t].nr_of_elements_equal_to_one,
               all_stats[t].nr_of_elements_greater_than_one);
    if (ok)
        printf("verify: OK\n");
    else
        printf("verify: FAIL\n");

    for (int t = 0; t < NUM_THREADS; t++)
        free(arrays[t]);
    return 0;
}

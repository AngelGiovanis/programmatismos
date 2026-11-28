/*
 * Άσκηση 1.1: Υπολογισμός A^p με επαναλαμβανόμενο τετραγωνισμό
 * (binary exponentiation), σειριακά και με Pthreads.
 *
 * Χρήση: ./matpow n p threads
 *
 * Η παράλληλη εκδοχή ακολουθεί τον πολλαπλασιασμό μήτρας-διανύσματος των
 * διαφανειών (Pth_mat_vect, Κεφ. 4): κάθε νήμα υπολογίζει ένα συνεχόμενο
 * block γραμμών του αποτελέσματος (block partitioning).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#include "../common/timer.h"
#include "../common/util.h"

/* Καθολικές (κοινόχρηστες) μεταβλητές: προσπελάσιμες από όλα τα νήματα */
int  thread_count;
int  n;                          /* ο πίνακας είναι n x n                     */
long p;                          /* εκθέτης                                   */
double *res0, *base0, *tmp0;     /* buffers της παράλληλης εκδοχής           */
double *par_result;              /* δείκτης στο A^p (τον γράφει το νήμα 0)    */
pthread_barrier_t barrier;

static void Swap(double **a, double **b)
{
    double *t = *a;
    *a = *b;
    *b = t;
}

static void Set_identity(double *M)
{
    memset(M, 0, (size_t)n * n * sizeof(double));
    for (int i = 0; i < n; i++)
        M[(size_t)i * n + i] = 1.0;
}

/*
 * C = X * Y μόνο για τις γραμμές [lo, hi) του C. Το στοιχείο (i,j) είναι στη θέση i*n+j.
 * Σειρά βρόχων i-k-j: ο Y και ο C διατρέχονται κατά γραμμές, άρα διαδοχικές
 * προσπελάσεις πέφτουν στην ίδια γραμμή cache (αρχή της τοπικότητας).
 * Τον ίδιο kernel χρησιμοποιούν η σειριακή (lo=0, hi=n) και η παράλληλη εκδοχή,
 * οπότε κάθε στοιχείο υπολογίζεται με τις ίδιες πράξεις στην ίδια σειρά.
 */
static void Mul_rows(const double *X, const double *Y, double *C, int lo, int hi)
{
    for (int i = lo; i < hi; i++) {
        double *Ci = &C[(size_t)i * n];
        memset(Ci, 0, (size_t)n * sizeof(double));
        for (int k = 0; k < n; k++) {
            double x = X[(size_t)i * n + k];
            const double *Yk = &Y[(size_t)k * n];
            for (int j = 0; j < n; j++)
                Ci[j] += x * Yk[j];
        }
    }
}

/* ---------- σειριακός αλγόριθμος (ο ψευδοκώδικας της εκφώνησης) ---------- */
/* Είσοδος: res = I, base = A. Επιστρέφει τον δείκτη που περιέχει το A^p. */
static double *Power_serial(double *res, double *base, double *tmp)
{
    for (long e = p; e > 0; e /= 2) {
        if (e % 2 == 1) {                      /* tmp = res * base  */
            Mul_rows(res, base, tmp, 0, n);
            Swap(&res, &tmp);
        }
        if (e > 1) {                           /* tmp = base * base */
            Mul_rows(base, base, tmp, 0, n);
            Swap(&base, &tmp);
        }
    }
    return res;
}

/* ---------- παράλληλος αλγόριθμος ---------- */
/*
 * Τα νήματα δημιουργούνται μία φορά και ζουν για όλη την ύψωση.
 * Κάθε νήμα υπολογίζει πάντα το ίδιο block γραμμών. Ο γενικός τύπος
 * my_rank*n/thread_count δουλεύει και όταν το n δεν διαιρείται με το πλήθος
 * νημάτων, και όταν threads > n (τότε κάποια νήματα παίρνουν κενό block).
 *
 * Κάθε νήμα έχει ΙΔΙΩΤΙΚΑ αντίγραφα των δεικτών res/base/tmp και κάνει τα
 * ίδια swaps με τα άλλα, οπότε όλα «βλέπουν» τους ίδιους πίνακες χωρίς να
 * μοιράζονται δείκτες που αλλάζουν.
 *
 * Συγχρονισμός: barrier μετά από κάθε πολλαπλασιασμό, γιατί ο επόμενος
 * πολλαπλασιασμός διαβάζει ΟΛΟΚΛΗΡΟ το αποτέλεσμα του προηγούμενου, και ο
 * πίνακας που γίνεται tmp δεν πρέπει να τον διαβάζει πια κανένα νήμα.
 * Mutex δεν χρειάζεται: κάθε στοιχείο εξόδου το γράφει ακριβώς ένα νήμα.
 */
void *Thread_work(void *rank)
{
    long my_rank = (long) rank;
    int my_first_row = (int)(my_rank * n / thread_count);
    int my_end_row   = (int)((my_rank + 1) * n / thread_count);  /* μία μετά την τελευταία */
    double *res = res0, *base = base0, *tmp = tmp0;               /* ιδιωτικοί δείκτες */

    for (long e = p; e > 0; e /= 2) {
        if (e % 2 == 1) {
            Mul_rows(res, base, tmp, my_first_row, my_end_row);
            pthread_barrier_wait(&barrier);
            Swap(&res, &tmp);
        }
        if (e > 1) {
            Mul_rows(base, base, tmp, my_first_row, my_end_row);
            pthread_barrier_wait(&barrier);
            Swap(&base, &tmp);
        }
    }
    if (my_rank == 0)
        par_result = res;          /* η main το διαβάζει μετά το join */
    return NULL;
}

int main(int argc, char *argv[])
{
    long thread;                   /* long για συστήματα 64-bit, όπως στις διαφάνειες */
    pthread_t *thread_handles;
    double start, finish;

    if (argc != 4) {
        fprintf(stderr, "Usage: %s n p threads\n", argv[0]);
        return 1;
    }
    n            = (int)Parse_long(argv[1], 1, 46340, "n");  /* n*n χωράει σε int */
    p            = Parse_long(argv[2], 0, 1000000000L, "p");
    thread_count = (int)Parse_long(argv[3], 1, 100000, "threads");
    size_t bytes = (size_t)n * n * sizeof(double);

    /* --- δέσμευση και αρχικοποίηση όλων των δομών --- */
    GET_TIME(start);
    double *A        = Malloc_or_die(bytes);
    double *ser_res  = Malloc_or_die(bytes);
    double *ser_base = Malloc_or_die(bytes);
    double *ser_tmp  = Malloc_or_die(bytes);
    res0  = Malloc_or_die(bytes);
    base0 = Malloc_or_die(bytes);
    tmp0  = Malloc_or_die(bytes);
    thread_handles = Malloc_or_die((size_t)thread_count * sizeof(pthread_t));
    unsigned int seed = 12345;
    for (size_t i = 0; i < (size_t)n * n; i++)
        A[i] = (rand_r(&seed) + 1.0) / ((double)RAND_MAX + 2.0);   /* τιμές στο (0, 1) */
    GET_TIME(finish);
    double t_init = finish - start;

    /* --- σειριακά --- */
    GET_TIME(start);
    Set_identity(ser_res);
    memcpy(ser_base, A, bytes);
    double *ser_result = Power_serial(ser_res, ser_base, ser_tmp);
    GET_TIME(finish);
    double t_serial = finish - start;

    /* --- παράλληλα: ο χρόνος περιλαμβάνει create και join --- */
    GET_TIME(start);
    Set_identity(res0);
    memcpy(base0, A, bytes);
    Check_rc(pthread_barrier_init(&barrier, NULL, (unsigned)thread_count), "pthread_barrier_init");
    for (thread = 0; thread < thread_count; thread++)
        /* αν αποτύχει, τα ήδη ξεκινημένα νήματα θα περίμεναν για πάντα στο barrier,
           οπότε η Check_rc τερματίζει όλη τη διεργασία */
        Check_rc(pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread),
                 "pthread_create");
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);
    double t_parallel = finish - start;
    pthread_barrier_destroy(&barrier);

    /* --- επαλήθευση: ίδιος kernel, ίδια σειρά πράξεων => ίδια bits --- */
    int same = memcmp(ser_result, par_result, bytes) == 0;

    /* έλεγχος για overflow: τιμές inf ή nan στο αποτέλεσμα */
    long nonfinite = 0;
    double max_value = 0.0;
    for (size_t i = 0; i < (size_t)n * n; i++) {
        if (!isfinite(ser_result[i]))
            nonfinite++;
        else if (ser_result[i] > max_value)
            max_value = ser_result[i];
    }

    printf("n: %d\np: %ld\nthreads: %d\n", n, p, thread_count);
    printf("init_time: %.6f\n", t_init);
    printf("serial_time: %.6f\n", t_serial);
    printf("parallel_time: %.6f\n", t_parallel);
    printf("max_value: %.6e\n", max_value);
    printf("nonfinite: %ld\n", nonfinite);
    printf("verify: %s\n", same ? "OK" : "FAIL");
    if (nonfinite > 0)
        printf("warning: result contains inf/nan (overflow)\n");

    free(A);
    free(ser_res); free(ser_base); free(ser_tmp);
    free(res0); free(base0); free(tmp0);
    free(thread_handles);
    return same ? 0 : 2;
}

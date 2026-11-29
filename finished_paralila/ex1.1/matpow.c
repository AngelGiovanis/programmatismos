/*
 * Άσκηση 1.1: Ύψωση πίνακα σε δύναμη, A^p, με επαναλαμβανόμενο τετραγωνισμό
 * (binary exponentiation). Ο υπολογισμός γίνεται σειριακά και παράλληλα
 * (Pthreads) και στο τέλος ελέγχουμε ότι βγήκε το ίδιο αποτέλεσμα.
 *
 * Χρήση:  ./matpow n p threads
 *
 * Ιδέα της παράλληλης εκδοχής (όπως ο πολλαπλασιασμός μήτρας-διανύσματος
 * στο Κεφ. 4 των διαφανειών): κάθε νήμα υπολογίζει ένα κομμάτι από
 * συνεχόμενες γραμμές του αποτελέσματος.
 *
 * Κάθε πίνακας n x n αποθηκεύεται σε έναν μονοδιάστατο πίνακα:
 * το στοιχείο (i, j) βρίσκεται στη θέση i*n + j.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <pthread.h>
#include "../common/timer.h"

/* Κοινόχρηστες μεταβλητές (τις βλέπουν όλα τα νήματα) */
int thread_count;
int n;                                  /* ο πίνακας είναι n x n */
long p;                                 /* ο εκθέτης */
double *par_res, *par_base, *par_tmp;   /* οι 3 πίνακες της παράλληλης εκδοχής */
double *par_result;                     /* εδώ το νήμα 0 αφήνει το A^p στο τέλος */
pthread_barrier_t barrier;


/* Κάνει τον M μοναδιαίο πίνακα: 1 στη διαγώνιο, 0 παντού αλλού. */
void Set_identity(double *M)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            M[i*n + j] = 0.0;
    for (int i = 0; i < n; i++)
        M[i*n + i] = 1.0;
}


/*
 * C = X * Y, αλλά υπολογίζει ΜΟΝΟ τις γραμμές first_row έως last_row-1 του C.
 * Η σειριακή εκδοχή την καλεί για όλες τις γραμμές (0 έως n),
 * ενώ κάθε νήμα μόνο για τις δικές του.
 *
 * Σειρά βρόχων i-k-j (αντί για την «κλασική» i-j-k): στον εσωτερικό βρόχο
 * διατρέχουμε τη γραμμή k του Y και τη γραμμή i του C, δηλαδή διαδοχικές
 * θέσεις μνήμης, οπότε η κρυφή μνήμη δουλεύει καλά (αρχή της τοπικότητας).
 */
void Multiply(double *X, double *Y, double *C, int first_row, int last_row)
{
    for (int i = first_row; i < last_row; i++) {
        for (int j = 0; j < n; j++)
            C[i*n + j] = 0.0;
        for (int k = 0; k < n; k++) {
            double x = X[i*n + k];
            for (int j = 0; j < n; j++)
                C[i*n + j] += x * Y[k*n + j];
        }
    }
}


/*
 * Σειριακός αλγόριθμος: ο ψευδοκώδικας της εκφώνησης.
 * Στην αρχή res = I (μοναδιαίος) και base = A.
 * Τα «swap» ανταλλάσσουν μόνο τους δείκτες, όχι τα περιεχόμενα των πινάκων.
 * Επιστρέφει τον δείκτη στον πίνακα που περιέχει το A^p.
 */
double *Power_serial(double *res, double *base, double *tmp)
{
    double *t;
    long e = p;

    while (e > 0) {
        if (e % 2 == 1) {
            Multiply(res, base, tmp, 0, n);       /* tmp = res * base */
            t = res; res = tmp; tmp = t;          /* swap(res, tmp)   */
        }
        if (e > 1) {
            Multiply(base, base, tmp, 0, n);      /* tmp = base * base */
            t = base; base = tmp; tmp = t;        /* swap(base, tmp)   */
        }
        e = e / 2;
    }
    return res;
}


/*
 * Παράλληλος αλγόριθμος. Τα νήματα δημιουργούνται ΜΙΑ φορά και κάνουν όλη
 * την ύψωση μαζί. Κάθε νήμα υπολογίζει πάντα τις ίδιες γραμμές, από
 * my_first_row έως my_last_row-1. Ο τύπος my_rank*n/thread_count δουλεύει
 * και όταν το n δεν διαιρείται ακριβώς με το πλήθος των νημάτων.
 *
 * Κάθε νήμα έχει ΔΙΚΑ του αντίγραφα των δεικτών res, base, tmp και κάνει
 * τα ίδια swap με όλα τα άλλα. Έτσι όλα δείχνουν πάντα στους ίδιους πίνακες.
 *
 * Συγχρονισμός: φράγμα (barrier) μετά από κάθε πολλαπλασιασμό, γιατί
 *   - ο επόμενος πολλαπλασιασμός διαβάζει ΟΛΟ τον πίνακα που μόλις
 *     υπολογίστηκε, άρα πρέπει να έχουν τελειώσει όλα τα νήματα τις γραμμές τους,
 *   - ο πίνακας που γίνεται tmp θα ξαναγραφτεί, άρα δεν πρέπει να τον
 *     διαβάζει πια κανένα νήμα.
 * Mutex δεν χρειάζεται: κάθε στοιχείο του αποτελέσματος το γράφει ένα μόνο νήμα.
 */
void *Thread_work(void *rank)
{
    long my_rank = (long) rank;
    int my_first_row = my_rank * n / thread_count;
    int my_last_row  = (my_rank + 1) * n / thread_count;
    double *res = par_res, *base = par_base, *tmp = par_tmp, *t;
    long e = p;

    while (e > 0) {
        if (e % 2 == 1) {
            Multiply(res, base, tmp, my_first_row, my_last_row);
            pthread_barrier_wait(&barrier);
            t = res; res = tmp; tmp = t;
        }
        if (e > 1) {
            Multiply(base, base, tmp, my_first_row, my_last_row);
            pthread_barrier_wait(&barrier);
            t = base; base = tmp; tmp = t;
        }
        e = e / 2;
    }

    if (my_rank == 0)
        par_result = res;       /* η main το διαβάζει μετά το pthread_join */
    return NULL;
}


int main(int argc, char *argv[])
{
    long thread;
    pthread_t *thread_handles;
    double start, finish;
    double init_time, serial_time, parallel_time;

    if (argc != 4) {
        fprintf(stderr, "Usage: %s n p threads\n", argv[0]);
        return 1;
    }
    n = strtol(argv[1], NULL, 10);
    p = strtol(argv[2], NULL, 10);
    thread_count = strtol(argv[3], NULL, 10);
    if (n < 1 || p < 0 || thread_count < 1) {
        fprintf(stderr, "Invalid arguments: need n >= 1, p >= 0, threads >= 1\n");
        return 1;
    }
    int size = n * n;           /* πλήθος στοιχείων κάθε πίνακα */

    /* ---- Δέσμευση μνήμης και αρχικοποίηση ---- */
    GET_TIME(start);
    double *A        = malloc(size * sizeof(double));
    double *ser_res  = malloc(size * sizeof(double));
    double *ser_base = malloc(size * sizeof(double));
    double *ser_tmp  = malloc(size * sizeof(double));
    par_res  = malloc(size * sizeof(double));
    par_base = malloc(size * sizeof(double));
    par_tmp  = malloc(size * sizeof(double));
    thread_handles = malloc(thread_count * sizeof(pthread_t));

    srand(12345);
    for (int i = 0; i < size; i++)
        A[i] = (double) rand() / RAND_MAX;      /* τυχαία τιμή από 0.0 έως 1.0 */
    GET_TIME(finish);
    init_time = finish - start;

    /* ---- Σειριακός υπολογισμός ---- */
    GET_TIME(start);
    Set_identity(ser_res);                          /* res  = I */
    memcpy(ser_base, A, size * sizeof(double));     /* base = A */
    double *ser_result = Power_serial(ser_res, ser_base, ser_tmp);
    GET_TIME(finish);
    serial_time = finish - start;

    /* ---- Παράλληλος υπολογισμός (ο χρόνος περιλαμβάνει create και join) ---- */
    GET_TIME(start);
    Set_identity(par_res);
    memcpy(par_base, A, size * sizeof(double));
    pthread_barrier_init(&barrier, NULL, thread_count);
    for (thread = 0; thread < thread_count; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);
    parallel_time = finish - start;
    pthread_barrier_destroy(&barrier);

    /* ---- Επαλήθευση ----
       Και οι δύο εκδοχές χρησιμοποιούν την ίδια Multiply, άρα κάθε στοιχείο
       υπολογίζεται με τις ίδιες πράξεις και με την ίδια σειρά. Επομένως τα
       δύο αποτελέσματα πρέπει να είναι ακριβώς ίδια, byte προς byte (memcmp). */
    int ok = (memcmp(ser_result, par_result, size * sizeof(double)) == 0);

    /* Έλεγχος για υπερχείλιση (overflow): πόσα στοιχεία βγήκαν inf ή nan,
       και ποια είναι η μεγαλύτερη κανονική τιμή του αποτελέσματος. */
    long nonfinite = 0;
    double max_value = 0.0;
    for (int i = 0; i < size; i++) {
        if (isinf(ser_result[i]) || isnan(ser_result[i]))
            nonfinite++;
        else if (ser_result[i] > max_value)
            max_value = ser_result[i];
    }

    printf("n: %d\np: %ld\nthreads: %d\n", n, p, thread_count);
    printf("init_time: %.6f\n", init_time);
    printf("serial_time: %.6f\n", serial_time);
    printf("parallel_time: %.6f\n", parallel_time);
    printf("max_value: %.6e\n", max_value);
    printf("nonfinite: %ld\n", nonfinite);
    if (ok)
        printf("verify: OK\n");
    else
        printf("verify: FAIL\n");
    if (nonfinite > 0)
        printf("warning: result contains inf/nan (overflow)\n");

    free(A);
    free(ser_res);
    free(ser_base);
    free(ser_tmp);
    free(par_res);
    free(par_base);
    free(par_tmp);
    free(thread_handles);
    return 0;
}

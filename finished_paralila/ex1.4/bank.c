/*
 * Άσκηση 1.4: Προσομοίωση τράπεζας με κοινόχρηστο πίνακα υπολοίπων (balance).
 * Κάθε νήμα κάνει tx_per_thread συναλλαγές. Κάθε συναλλαγή είναι είτε
 *   - ερώτηση υπολοίπου: διαβάζει έναν λογαριασμό και προσθέτει την τιμή
 *     σε ένα ΙΔΙΩΤΙΚΟ άθροισμα του νήματος, είτε
 *   - μεταφορά: αφαιρεί ένα ποσό από έναν λογαριασμό και το προσθέτει σε άλλον.
 *
 * Τα 4 σχήματα κλειδωμάτων (όπως οι λύσεις της συνδεδεμένης λίστας, Κεφ. 4):
 *   cm  coarse-grained mutex  : ένα mutex για όλον τον πίνακα
 *   fm  fine-grained mutex    : ένα mutex για κάθε λογαριασμό
 *   cr  coarse-grained rwlock : ένα rwlock για όλον τον πίνακα
 *   fr  fine-grained rwlock   : ένα rwlock για κάθε λογαριασμό
 * Με rwlock: rdlock στις ερωτήσεις υπολοίπου, wrlock στις μεταφορές.
 *
 * Χρήση:  ./bank accounts tx_per_thread read_percent cm|fm|cr|fr threads [sleep_us]
 *   sleep_us (προαιρετικό): usleep ΜΕΣΑ στο κρίσιμο τμήμα της ερώτησης
 *   υπολοίπου, ώστε να μεγαλώσει η διάρκειά του.
 *
 * Παραδοχή: ένα υπόλοιπο επιτρέπεται να γίνει αρνητικό, ώστε κάθε μεταφορά
 * να εκτελείται πάντα και ο έλεγχος του συνολικού ποσού να είναι απλός.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include "../common/timer.h"

#define CM 0
#define FM 1
#define CR 2
#define FR 3

/* Κοινόχρηστες μεταβλητές */
int thread_count;
int n_accounts;
long tx_per_thread;
int read_percent;
int scheme;                       /* CM, FM, CR ή FR */
long sleep_us = 0;
long long *balance;               /* τα υπόλοιπα: ο κοινόχρηστος πίνακας */

pthread_mutex_t  big_mutex;       /* coarse-grained: ένα για όλους */
pthread_rwlock_t big_rwlock;
pthread_mutex_t  *account_mutex;  /* fine-grained: ένα για κάθε λογαριασμό */
pthread_rwlock_t *account_rwlock;

/* Τα αποτελέσματα κάθε νήματος. Το νήμα my_rank γράφει μόνο στη θέση my_rank. */
long long *thread_read_sum;
long *thread_reads;
long *thread_transfers;


/* Ερώτηση υπολοίπου του λογαριασμού a. */
long long Read_balance(int a)
{
    long long value;

    if (scheme == CM) {
        pthread_mutex_lock(&big_mutex);
        value = balance[a];
        if (sleep_us > 0)
            usleep(sleep_us);
        pthread_mutex_unlock(&big_mutex);
    } else if (scheme == FM) {
        pthread_mutex_lock(&account_mutex[a]);
        value = balance[a];
        if (sleep_us > 0)
            usleep(sleep_us);
        pthread_mutex_unlock(&account_mutex[a]);
    } else if (scheme == CR) {
        pthread_rwlock_rdlock(&big_rwlock);
        value = balance[a];
        if (sleep_us > 0)
            usleep(sleep_us);
        pthread_rwlock_unlock(&big_rwlock);
    } else {
        pthread_rwlock_rdlock(&account_rwlock[a]);
        value = balance[a];
        if (sleep_us > 0)
            usleep(sleep_us);
        pthread_rwlock_unlock(&account_rwlock[a]);
    }
    return value;
}


/*
 * Μεταφορά amount από τον λογαριασμό from στον λογαριασμό to (from != to).
 *
 * Στα fine-grained σχήματα χρειαζόμαστε ΔΥΟ κλειδώματα. Τα κλειδώνουμε πάντα
 * με την ίδια σειρά: πρώτα τον λογαριασμό με τον ΜΙΚΡΟΤΕΡΟ αριθμό.
 * Αλλιώς θα μπορούσε να γίνει αδιέξοδο (deadlock): το νήμα Α κρατά το 3 και
 * περιμένει το 7, ενώ το νήμα Β κρατά το 7 και περιμένει το 3, για πάντα.
 */
void Transfer(int from, int to, long long amount)
{
    int first = from, second = to;
    if (to < from) {
        first = to;
        second = from;
    }

    if (scheme == CM) {
        pthread_mutex_lock(&big_mutex);
        balance[from] -= amount;
        balance[to]   += amount;
        pthread_mutex_unlock(&big_mutex);
    } else if (scheme == FM) {
        pthread_mutex_lock(&account_mutex[first]);
        pthread_mutex_lock(&account_mutex[second]);
        balance[from] -= amount;
        balance[to]   += amount;
        pthread_mutex_unlock(&account_mutex[second]);
        pthread_mutex_unlock(&account_mutex[first]);
    } else if (scheme == CR) {
        pthread_rwlock_wrlock(&big_rwlock);
        balance[from] -= amount;
        balance[to]   += amount;
        pthread_rwlock_unlock(&big_rwlock);
    } else {
        pthread_rwlock_wrlock(&account_rwlock[first]);
        pthread_rwlock_wrlock(&account_rwlock[second]);
        balance[from] -= amount;
        balance[to]   += amount;
        pthread_rwlock_unlock(&account_rwlock[second]);
        pthread_rwlock_unlock(&account_rwlock[first]);
    }
}


void *Thread_work(void *rank)
{
    long my_rank = (long) rank;
    /* Η rand() δεν είναι ασφαλής για νήματα (Κεφ. 4, «Ασφάλεια νημάτωσης»).
       Η rand_r κρατά την κατάστασή της στο seed, που είναι ιδιωτικό για κάθε νήμα. */
    unsigned int seed = 1234 + 7919 * my_rank;
    long long my_sum = 0;          /* ιδιωτικά: δεν χρειάζονται κλείδωμα */
    long my_reads = 0;
    long my_transfers = 0;

    for (long i = 0; i < tx_per_thread; i++) {
        if (rand_r(&seed) % 100 < read_percent) {
            /* ερώτηση υπολοίπου */
            int a = rand_r(&seed) % n_accounts;
            my_sum += Read_balance(a);
            my_reads++;
        } else {
            /* μεταφορά: διαλέγουμε from και to, με to διαφορετικό από το from */
            int from = rand_r(&seed) % n_accounts;
            int to = rand_r(&seed) % n_accounts;
            while (to == from)
                to = rand_r(&seed) % n_accounts;
            long long amount = 1 + rand_r(&seed) % 100;     /* ποσό 1 έως 100 */
            Transfer(from, to, amount);
            my_transfers++;
        }
    }

    thread_read_sum[my_rank]  = my_sum;
    thread_reads[my_rank]     = my_reads;
    thread_transfers[my_rank] = my_transfers;
    return NULL;
}


/* Το συνολικό ποσό της τράπεζας (άθροισμα όλων των υπολοίπων). */
long long Total_balance(void)
{
    long long sum = 0;
    for (int i = 0; i < n_accounts; i++)
        sum += balance[i];
    return sum;
}


int main(int argc, char *argv[])
{
    long thread;
    pthread_t *thread_handles;
    double start, finish;

    if (argc != 6 && argc != 7) {
        fprintf(stderr, "Usage: %s accounts tx_per_thread read_percent cm|fm|cr|fr threads [sleep_us]\n", argv[0]);
        return 1;
    }
    n_accounts    = strtol(argv[1], NULL, 10);
    tx_per_thread = strtol(argv[2], NULL, 10);
    read_percent  = strtol(argv[3], NULL, 10);
    thread_count  = strtol(argv[5], NULL, 10);
    if (argc == 7)
        sleep_us = strtol(argv[6], NULL, 10);
    if (n_accounts < 2 || tx_per_thread < 0 || read_percent < 0 || read_percent > 100 ||
        thread_count < 1 || sleep_us < 0) {
        fprintf(stderr, "Invalid arguments: need accounts >= 2, tx_per_thread >= 0, "
                        "read_percent 0-100, threads >= 1, sleep_us >= 0\n");
        return 1;
    }
    if (strcmp(argv[4], "cm") == 0) {
        scheme = CM;
    } else if (strcmp(argv[4], "fm") == 0) {
        scheme = FM;
    } else if (strcmp(argv[4], "cr") == 0) {
        scheme = CR;
    } else if (strcmp(argv[4], "fr") == 0) {
        scheme = FR;
    } else {
        fprintf(stderr, "Unknown scheme '%s' (use cm, fm, cr or fr)\n", argv[4]);
        return 1;
    }

    /* ---- Δέσμευση μνήμης και αρχικοποίηση ---- */
    balance = malloc(n_accounts * sizeof(long long));
    srand(42);
    for (int i = 0; i < n_accounts; i++)
        balance[i] = rand() % 1000;              /* αρχικό υπόλοιπο 0 έως 999 */

    pthread_mutex_init(&big_mutex, NULL);
    pthread_rwlock_init(&big_rwlock, NULL);
    if (scheme == FM) {
        account_mutex = malloc(n_accounts * sizeof(pthread_mutex_t));
        for (int i = 0; i < n_accounts; i++)
            pthread_mutex_init(&account_mutex[i], NULL);
    }
    if (scheme == FR) {
        account_rwlock = malloc(n_accounts * sizeof(pthread_rwlock_t));
        for (int i = 0; i < n_accounts; i++)
            pthread_rwlock_init(&account_rwlock[i], NULL);
    }

    thread_handles   = malloc(thread_count * sizeof(pthread_t));
    thread_read_sum  = malloc(thread_count * sizeof(long long));
    thread_reads     = malloc(thread_count * sizeof(long));
    thread_transfers = malloc(thread_count * sizeof(long));

    long long total_before = Total_balance();

    /* ---- Παράλληλη εκτέλεση (ο χρόνος περιλαμβάνει create και join) ---- */
    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    /* ---- Επαλήθευση ----
       Οι μεταφορές απλώς μετακινούν χρήματα, άρα το συνολικό ποσό πρέπει να
       είναι ίδιο πριν και μετά. Και πρέπει να έγιναν όλες οι συναλλαγές. */
    long long total_after = Total_balance();
    long long read_sum = 0;
    long reads = 0, transfers = 0;
    for (thread = 0; thread < thread_count; thread++) {
        read_sum  += thread_read_sum[thread];
        reads     += thread_reads[thread];
        transfers += thread_transfers[thread];
    }
    int ok = (total_before == total_after) &&
             (reads + transfers == thread_count * tx_per_thread);

    printf("accounts: %d\n", n_accounts);
    printf("tx_per_thread: %ld\n", tx_per_thread);
    printf("read_percent: %d\n", read_percent);
    printf("scheme: %s\n", argv[4]);
    printf("threads: %d\n", thread_count);
    printf("sleep_us: %ld\n", sleep_us);
    printf("reads: %ld\n", reads);
    printf("transfers: %ld\n", transfers);
    printf("read_sum: %lld\n", read_sum);
    printf("total_before: %lld\n", total_before);
    printf("total_after: %lld\n", total_after);
    printf("parallel_time: %.6f\n", finish - start);
    if (ok)
        printf("verify: OK\n");
    else
        printf("verify: FAIL\n");

    /* ---- Αποδέσμευση ---- */
    if (scheme == FM) {
        for (int i = 0; i < n_accounts; i++)
            pthread_mutex_destroy(&account_mutex[i]);
        free(account_mutex);
    }
    if (scheme == FR) {
        for (int i = 0; i < n_accounts; i++)
            pthread_rwlock_destroy(&account_rwlock[i]);
        free(account_rwlock);
    }
    pthread_mutex_destroy(&big_mutex);
    pthread_rwlock_destroy(&big_rwlock);
    free(balance);
    free(thread_handles);
    free(thread_read_sum);
    free(thread_reads);
    free(thread_transfers);
    return 0;
}

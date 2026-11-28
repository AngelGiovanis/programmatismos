/*
 * Άσκηση 1.4: Προσομοίωση τράπεζας με κοινόχρηστο πίνακα υπολοίπων.
 * Κάθε νήμα εκτελεί tx_per_thread συναλλαγές, η καθεμία είτε
 *   - ερώτηση υπολοίπου: διαβάζει έναν λογαριασμό και το προσθέτει σε ΙΔΙΩΤΙΚΟ άθροισμα
 *   - μεταφορά: αφαιρεί ένα ποσό από έναν λογαριασμό και το προσθέτει σε άλλον.
 *
 * Σχήματα κλειδωμάτων (όπως οι λύσεις της συνδεδεμένης λίστας, Κεφ. 4):
 *   cm  coarse mutex   : ένα mutex για όλο τον πίνακα   (≈ «ένα mutex για όλη τη λίστα»)
 *   fm  fine mutex     : ένα mutex ανά λογαριασμό       (≈ «ένα mutex ανά κόμβο»)
 *   cr  coarse rwlock  : ένα rwlock για όλο τον πίνακα (rdlock στις ερωτήσεις, wrlock στις μεταφορές)
 *   fr  fine rwlock    : ένα rwlock ανά λογαριασμό
 *
 * Χρήση: ./bank accounts tx_per_thread read_percent cm|fm|cr|fr threads [sleep_us]
 *   sleep_us (προαιρετικό): usleep ΜΕΣΑ στο κρίσιμο τμήμα της ερώτησης υπολοίπου,
 *   για να μεγαλώσει η διάρκειά του.
 *
 * Παραδοχή: τα υπόλοιπα επιτρέπεται να γίνουν αρνητικά (δεν ελέγχεται κάλυψη),
 * ώστε κάθε μεταφορά να εκτελείται πάντα και ο έλεγχος του αθροίσματος να είναι απλός.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include "../common/timer.h"
#include "../common/util.h"

enum scheme { CM, FM, CR, FR };

/* Ιδιωτικά δεδομένα κάθε νήματος (περνάμε δείκτη σε αυτά στο pthread_create) */
typedef struct {
    long my_rank;
    unsigned int seed;          /* ιδιωτικό seed για rand_r (η rand δεν είναι thread-safe) */
    long long read_sum;         /* άθροισμα των υπολοίπων που διάβασε το νήμα */
    long reads, transfers;      /* πόσες συναλλαγές κάθε είδους έκανε */
} thread_data;

/* Καθολικές (κοινόχρηστες) μεταβλητές */
int  thread_count;
int  n_accounts;
long tx_per_thread;
int  read_percent;
long sleep_us = 0;
enum scheme scheme;
long long *balance;                       /* τα υπόλοιπα: ο κοινόχρηστος πίνακας */

pthread_mutex_t  big_mutex;               /* coarse-grained */
pthread_rwlock_t big_rwlock;
pthread_mutex_t  *account_mutex;          /* fine-grained: ένα ανά λογαριασμό */
pthread_rwlock_t *account_rwlock;

/* ---------- κλειδώματα ---------- */

/* Κλείδωμα για ανάγνωση του λογαριασμού a. */
static void Lock_read(int a)
{
    if      (scheme == CM) pthread_mutex_lock(&big_mutex);
    else if (scheme == FM) pthread_mutex_lock(&account_mutex[a]);
    else if (scheme == CR) pthread_rwlock_rdlock(&big_rwlock);
    else                   pthread_rwlock_rdlock(&account_rwlock[a]);
}

/* Ξεκλείδωμα του λογαριασμού a (στα coarse: του ενός κοινού κλειδώματος). */
static void Unlock_one(int a)
{
    if      (scheme == CM) pthread_mutex_unlock(&big_mutex);
    else if (scheme == FM) pthread_mutex_unlock(&account_mutex[a]);
    else if (scheme == CR) pthread_rwlock_unlock(&big_rwlock);
    else                   pthread_rwlock_unlock(&account_rwlock[a]);
}

/*
 * Κλείδωμα για μεταφορά μεταξύ a και b (a != b).
 * Στα fine-grained σχήματα κλειδώνουμε ΠΑΝΤΑ πρώτα τον μικρότερο δείκτη.
 * Αφού όλα τα νήματα ακολουθούν την ίδια καθολική σειρά, δεν μπορεί ένα
 * νήμα να κρατά το 3 και να περιμένει το 7 ενώ άλλο κρατά το 7 και
 * περιμένει το 3: δεν σχηματίζεται κυκλική αναμονή, άρα ούτε αδιέξοδο (deadlock).
 */
static void Lock_transfer(int a, int b)
{
    int lo = a < b ? a : b;
    int hi = a < b ? b : a;
    if      (scheme == CM) pthread_mutex_lock(&big_mutex);
    else if (scheme == CR) pthread_rwlock_wrlock(&big_rwlock);
    else if (scheme == FM) {
        pthread_mutex_lock(&account_mutex[lo]);
        pthread_mutex_lock(&account_mutex[hi]);
    } else {
        pthread_rwlock_wrlock(&account_rwlock[lo]);
        pthread_rwlock_wrlock(&account_rwlock[hi]);
    }
}

static void Unlock_transfer(int a, int b)
{
    Unlock_one(a);
    if (scheme == FM || scheme == FR)      /* στα fine-grained κρατάμε δύο κλειδώματα */
        Unlock_one(b);
}

/* ---------- νήμα ---------- */
void *Thread_work(void *arg)
{
    thread_data *my = arg;
    unsigned int seed = my->seed;
    long long my_sum = 0;                 /* ιδιωτικό: δεν χρειάζεται κλείδωμα */
    long my_reads = 0, my_transfers = 0;

    for (long i = 0; i < tx_per_thread; i++) {
        if (rand_r(&seed) % 100 < read_percent) {
            /* ερώτηση υπολοίπου */
            int a = rand_r(&seed) % n_accounts;
            Lock_read(a);
            my_sum += balance[a];
            if (sleep_us > 0)
                usleep((useconds_t)sleep_us);      /* μεγαλύτερο κρίσιμο τμήμα */
            Unlock_one(a);
            my_reads++;
        } else {
            /* μεταφορά: from != to */
            int from = rand_r(&seed) % n_accounts;
            int to   = rand_r(&seed) % (n_accounts - 1);
            if (to >= from)
                to++;                              /* παρακάμπτουμε το from */
            long long amount = 1 + rand_r(&seed) % 100;
            Lock_transfer(from, to);
            balance[from] -= amount;
            balance[to]   += amount;
            Unlock_transfer(from, to);
            my_transfers++;
        }
    }
    my->read_sum  = my_sum;
    my->reads     = my_reads;
    my->transfers = my_transfers;
    return NULL;
}

static long long Total_balance(void)
{
    long long s = 0;
    for (int i = 0; i < n_accounts; i++)
        s += balance[i];
    return s;
}

int main(int argc, char *argv[])
{
    long thread;
    pthread_t *thread_handles;
    thread_data *data;
    double start, finish;

    if (argc != 6 && argc != 7) {
        fprintf(stderr, "Usage: %s accounts tx_per_thread read_percent cm|fm|cr|fr threads [sleep_us]\n",
                argv[0]);
        return 1;
    }
    n_accounts    = (int)Parse_long(argv[1], 2, 1000000000L, "accounts");  /* >= 2 ώστε from != to */
    tx_per_thread = Parse_long(argv[2], 0, 1000000000000L, "tx_per_thread");
    read_percent  = (int)Parse_long(argv[3], 0, 100, "read_percent");
    if      (strcmp(argv[4], "cm") == 0) scheme = CM;
    else if (strcmp(argv[4], "fm") == 0) scheme = FM;
    else if (strcmp(argv[4], "cr") == 0) scheme = CR;
    else if (strcmp(argv[4], "fr") == 0) scheme = FR;
    else {
        fprintf(stderr, "Unknown scheme '%s' (use cm, fm, cr or fr)\n", argv[4]);
        return 1;
    }
    thread_count = (int)Parse_long(argv[5], 1, 100000, "threads");
    if (argc == 7)
        sleep_us = Parse_long(argv[6], 0, 1000000, "sleep_us");

    /* --- δέσμευση και αρχικοποίηση --- */
    balance        = Malloc_or_die((size_t)n_accounts * sizeof(long long));
    thread_handles = Malloc_or_die((size_t)thread_count * sizeof(pthread_t));
    data           = Malloc_or_die((size_t)thread_count * sizeof(thread_data));
    unsigned int seed = 42;
    for (int i = 0; i < n_accounts; i++)
        balance[i] = rand_r(&seed) % 1000;         /* αρχικά υπόλοιπα 0-999 */

    pthread_mutex_init(&big_mutex, NULL);
    pthread_rwlock_init(&big_rwlock, NULL);
    if (scheme == FM) {
        account_mutex = Malloc_or_die((size_t)n_accounts * sizeof(pthread_mutex_t));
        for (int i = 0; i < n_accounts; i++)
            pthread_mutex_init(&account_mutex[i], NULL);
    } else if (scheme == FR) {
        account_rwlock = Malloc_or_die((size_t)n_accounts * sizeof(pthread_rwlock_t));
        for (int i = 0; i < n_accounts; i++)
            pthread_rwlock_init(&account_rwlock[i], NULL);
    }

    long long total_before = Total_balance();

    /* --- παράλληλη εκτέλεση (ο χρόνος περιλαμβάνει create και join) --- */
    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++) {
        data[thread].my_rank = thread;
        data[thread].seed = 1234u + 7919u * (unsigned)thread;   /* διαφορετικό ανά νήμα */
        Check_rc(pthread_create(&thread_handles[thread], NULL, Thread_work, &data[thread]),
                 "pthread_create");
    }
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    /* --- επαλήθευση: οι μεταφορές δεν δημιουργούν ούτε χάνουν χρήματα --- */
    long long total_after = Total_balance();
    long long read_sum = 0;
    long reads = 0, transfers = 0;
    for (thread = 0; thread < thread_count; thread++) {
        read_sum  += data[thread].read_sum;
        reads     += data[thread].reads;
        transfers += data[thread].transfers;
    }
    int ok = (total_before == total_after) &&
             (reads + transfers == (long)thread_count * tx_per_thread);

    printf("accounts: %d\ntx_per_thread: %ld\nread_percent: %d\nscheme: %s\nthreads: %d\nsleep_us: %ld\n",
           n_accounts, tx_per_thread, read_percent, argv[4], thread_count, sleep_us);
    printf("reads: %ld\ntransfers: %ld\nread_sum: %lld\n", reads, transfers, read_sum);
    printf("total_before: %lld\ntotal_after: %lld\n", total_before, total_after);
    printf("parallel_time: %.6f\n", finish - start);
    printf("verify: %s\n", ok ? "OK" : "FAIL");

    /* --- αποδέσμευση --- */
    if (scheme == FM) {
        for (int i = 0; i < n_accounts; i++)
            pthread_mutex_destroy(&account_mutex[i]);
        free(account_mutex);
    } else if (scheme == FR) {
        for (int i = 0; i < n_accounts; i++)
            pthread_rwlock_destroy(&account_rwlock[i]);
        free(account_rwlock);
    }
    pthread_mutex_destroy(&big_mutex);
    pthread_rwlock_destroy(&big_rwlock);
    free(balance);
    free(thread_handles);
    free(data);
    return ok ? 0 : 2;
}

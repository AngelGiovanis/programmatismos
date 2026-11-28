/*
 * Άσκηση 1.5: τέσσερις υλοποιήσεις φράγματος (barrier) με την ίδια διεπαφή.
 * Επιλέγεται μία με -D κατά τη μεταγλώττιση:
 *   -DBAR_PTHREAD  (i)   pthread_barrier της βιβλιοθήκης
 *   -DBAR_COND     (ii)  mutex + μεταβλητή συνθήκης (βάση: pth_cond_bar.c του βιβλίου)
 *   -DBAR_SENSE    (iii) centralized sense-reversal με αναμονή σε εγρήγορση
 *   -DBAR_TREE     (iv)  combining tree με fan-in 2 και αναμονή σε εγρήγορση
 *
 * Διεπαφή:
 *   void Barrier_init(barrier_t *b, int thread_count);
 *   void Barrier_wait(barrier_t *b, long my_rank, int *local_sense);
 *   void Barrier_destroy(barrier_t *b);
 * Το local_sense είναι ιδιωτική μεταβλητή κάθε νήματος (αρχικά 0)·
 * τη χρησιμοποιούν μόνο τα (iii) και (iv).
 *
 * Για τα (iii) και (iv) χρησιμοποιούμε τα __atomic builtins του gcc:
 *   - η μείωση του μετρητή είναι ατομική ανάγνωση-τροποποίηση-εγγραφή,
 *   - η σημαία (sense) γράφεται με RELEASE και διαβάζεται με ACQUIRE.
 *     Έτσι ό,τι έγραψε ένα νήμα πριν από το φράγμα είναι ορατό σε όλα μετά,
 *     και ο μεταγλωττιστής δεν μπορεί να «κρατήσει» τη σημαία σε καταχωρητή
 *     (το πρόβλημα με τη βελτιστοποίηση που αναφέρουν οι διαφάνειες στο busy-waiting).
 */
#ifndef BARRIERS_H
#define BARRIERS_H

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../common/util.h"

#define CACHE_LINE 64

/* ======================================================================== */
#if defined(BAR_PTHREAD)
/* (i) Το φράγμα της βιβλιοθήκης Pthreads. Είναι ήδη επαναχρησιμοποιούμενο. */
#define BARRIER_NAME "pthread"
typedef struct {
    pthread_barrier_t b;
} barrier_t;

static void Barrier_init(barrier_t *x, int thread_count)
{
    Check_rc(pthread_barrier_init(&x->b, NULL, (unsigned)thread_count), "pthread_barrier_init");
}
static void Barrier_wait(barrier_t *x, long my_rank, int *local_sense)
{
    (void) my_rank; (void) local_sense;
    pthread_barrier_wait(&x->b);  /* σε ένα νήμα επιστρέφει PTHREAD_BARRIER_SERIAL_THREAD, στα άλλα 0 */
}
static void Barrier_destroy(barrier_t *x)
{
    pthread_barrier_destroy(&x->b);
}

/* ======================================================================== */
#elif defined(BAR_COND)
/*
 * (ii) Mutex + μεταβλητή συνθήκης, όπως στο pth_cond_bar.c του βιβλίου
 * (διαφάνεια «Υλοποιώντας φράγματα με μεταβλητές συνθήκης»):
 *     lock; counter++;
 *     if (counter == thread_count) { counter = 0; broadcast; }
 *     else while (pthread_cond_wait(...) != 0);
 *     unlock;
 * Το βιβλίο ξαναμπαίνει στο wait μόνο αν η pthread_cond_wait επιστρέψει
 * σφάλμα. Όμως η wait μπορεί να επιστρέψει 0 και χωρίς signal/broadcast
 * (spurious wakeup). Γι' αυτό προσθέτουμε τη μεταβλητή phase: κάθε νήμα
 * θυμάται τη φάση στην οποία μπήκε και κοιμάται ΟΣΟ η φάση δεν έχει αλλάξει.
 * Τη φάση την αλλάζει μόνο ο τελευταίος, άρα κανείς δεν περνά νωρίς.
 */
#define BARRIER_NAME "cond"
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t  cond_var;
    int counter;                /* πόσοι έχουν φτάσει στην τρέχουσα φάση */
    int thread_count;
    unsigned long phase;        /* αυξάνεται κάθε φορά που ανοίγει το φράγμα */
} barrier_t;

static void Barrier_init(barrier_t *x, int thread_count)
{
    Check_rc(pthread_mutex_init(&x->mutex, NULL), "pthread_mutex_init");
    Check_rc(pthread_cond_init(&x->cond_var, NULL), "pthread_cond_init");
    x->counter = 0;
    x->thread_count = thread_count;
    x->phase = 0;
}
static void Barrier_wait(barrier_t *x, long my_rank, int *local_sense)
{
    (void) my_rank; (void) local_sense;
    pthread_mutex_lock(&x->mutex);
    unsigned long my_phase = x->phase;
    x->counter++;
    if (x->counter == x->thread_count) {     /* ο τελευταίος ανοίγει το φράγμα */
        x->counter = 0;                      /* έτοιμο για την επόμενη χρήση   */
        x->phase++;
        pthread_cond_broadcast(&x->cond_var);
    } else {
        while (my_phase == x->phase)         /* προστασία από spurious wakeups */
            pthread_cond_wait(&x->cond_var, &x->mutex);
    }
    pthread_mutex_unlock(&x->mutex);
}
static void Barrier_destroy(barrier_t *x)
{
    pthread_mutex_destroy(&x->mutex);
    pthread_cond_destroy(&x->cond_var);
}

/* ======================================================================== */
#elif defined(BAR_SENSE)
/*
 * (iii) Centralized sense-reversal barrier με αναμονή σε εγρήγορση.
 *
 * Το φράγμα busy-wait + mutex των διαφανειών (counter++; while (counter < thread_count);)
 * δεν ξαναχρησιμοποιείται: για να μηδενιστεί ο μετρητής πρέπει να έχουν βγει όλοι,
 * αλλιώς ένα αργό νήμα μπορεί να μη δει ποτέ counter == thread_count.
 * Εδώ τα νήματα ΔΕΝ περιμένουν τον μετρητή, αλλά μια σημαία (sense) που
 * αλλάζει τιμή (0/1) σε κάθε φάση. Κάθε νήμα έχει ιδιωτικό local_sense.
 * Ο τελευταίος που φτάνει:
 *   1) επαναφέρει ΠΡΩΤΑ τον μετρητή (ώστε η επόμενη φάση να τον βρει έτοιμο)
 *   2) και ΜΕΤΑ αλλάζει τη σημαία με release, ελευθερώνοντας τους υπόλοιπους.
 * Ένα γρήγορο νήμα που μπαίνει στην επόμενη φάση περιμένει την ΑΝΤΙΘΕΤΗ τιμή,
 * που δεν μπορεί να γραφτεί πριν φτάσουν όλοι ξανά, ακόμα και ο πιο αργός.
 * Οι count και sense βρίσκονται σε διαφορετικές γραμμές cache, ώστε οι
 * μειώσεις του μετρητή να μην ακυρώνουν τη γραμμή όπου κάνουν spin οι άλλοι.
 */
#define BARRIER_NAME "sense"
typedef struct {
    int count __attribute__((aligned(CACHE_LINE)));   /* πόσοι λείπουν ακόμα */
    int thread_count;
    int sense __attribute__((aligned(CACHE_LINE)));   /* η σημαία που αλλάζει τιμή */
} barrier_t;

static void Barrier_init(barrier_t *x, int thread_count)
{
    x->count = thread_count;
    x->thread_count = thread_count;
    x->sense = 0;
}
static void Barrier_wait(barrier_t *x, long my_rank, int *local_sense)
{
    (void) my_rank;
    int my_sense = !*local_sense;      /* η τιμή που σηματοδοτεί το τέλος αυτής της φάσης */
    *local_sense = my_sense;
    if (__atomic_sub_fetch(&x->count, 1, __ATOMIC_ACQ_REL) == 0) {
        __atomic_store_n(&x->count, x->thread_count, __ATOMIC_RELAXED);  /* 1) reset πρώτα */
        __atomic_store_n(&x->sense, my_sense, __ATOMIC_RELEASE);         /* 2) μετά release */
    } else {
        while (__atomic_load_n(&x->sense, __ATOMIC_ACQUIRE) != my_sense)
            ;                          /* καθαρό spinning: χωρίς sleep ή yield */
    }
}
static void Barrier_destroy(barrier_t *x)
{
    (void) x;
}

/* ======================================================================== */
#elif defined(BAR_TREE)
/*
 * (iv) Combining tree barrier, fan-in 2.
 * Στο centralized όλα τα νήματα χτυπούν ΤΟΝ ΙΔΙΟ μετρητή και κάνουν spin
 * στην ίδια σημαία. Εδώ χωρίζονται σε μικρές ομάδες: κάθε κόμβος του
 * δέντρου έχει δικό του μετρητή και δική του σημαία.
 *
 * - Το νήμα my_rank ξεκινά από το φύλλο my_rank/2 (2 νήματα ανά φύλλο).
 * - Σε κάθε κόμβο ο ΤΕΛΕΥΤΑΙΟΣ που φτάνει ανεβαίνει στον γονέα (εκ μέρους
 *   της ομάδας του)· οι υπόλοιποι κάνουν spin στη σημαία του κόμβου.
 * - Όταν φτάσει ο τελευταίος στη ρίζα, έχουν φτάσει όλα τα νήματα.
 * - Στην επιστροφή της αναδρομής κάθε «νικητής» επαναφέρει τον μετρητή του
 *   κόμβου του και αλλάζει τη σημαία του, ελευθερώνοντας όσους περίμεναν εκεί.
 *
 * Κάθε κόμβος καταλαμβάνει δική του γραμμή cache (aligned(64)).
 * Το δέντρο χτίζεται από κάτω προς τα πάνω: κάθε επίπεδο έχει ceil(παιδιά/2)
 * κόμβους, και ο τελευταίος κόμβος ενός επιπέδου μπορεί να έχει 1 παιδί·
 * έτσι δουλεύει για οποιοδήποτε πλήθος νημάτων (όχι μόνο δυνάμεις του 2).
 */
#define BARRIER_NAME "tree"
#define FANIN 2

typedef struct node {
    int count;                  /* πόσα παιδιά δεν έχουν φτάσει ακόμα */
    int k;                      /* πλήθος παιδιών του κόμβου */
    int sense;                  /* αλλάζει τιμή όταν ο κόμβος «ανοίγει» */
    struct node *parent;        /* NULL για τη ρίζα */
} __attribute__((aligned(CACHE_LINE))) node_t;

typedef struct {
    node_t *nodes;              /* όλοι οι κόμβοι, επίπεδο-επίπεδο από τα φύλλα */
} barrier_t;

static void Barrier_init(barrier_t *x, int thread_count)
{
    /* πλήθος κόμβων σε όλα τα επίπεδα */
    int total = 0;
    for (int w = thread_count; ; ) {
        w = (w + FANIN - 1) / FANIN;
        total += w;
        if (w == 1)
            break;
    }
    x->nodes = aligned_alloc(CACHE_LINE, (size_t)total * sizeof(node_t));
    if (x->nodes == NULL) {
        perror("aligned_alloc");
        exit(1);
    }

    /* children = πλήθος «παιδιών» του επιπέδου (στα φύλλα: τα νήματα) */
    int start = 0, children = thread_count;
    for (;;) {
        int w = (children + FANIN - 1) / FANIN;      /* κόμβοι αυτού του επιπέδου */
        for (int i = 0; i < w; i++) {
            node_t *nd = &x->nodes[start + i];
            nd->k      = (i == w - 1) ? children - i * FANIN : FANIN;
            nd->count  = nd->k;
            nd->sense  = 0;
            nd->parent = (w == 1) ? NULL : &x->nodes[start + w + i / FANIN];
        }
        if (w == 1)
            break;
        start += w;
        children = w;
    }
}

static void Combine(node_t *nd, int my_sense)
{
    if (__atomic_sub_fetch(&nd->count, 1, __ATOMIC_ACQ_REL) == 0) {
        /* τελευταίος σε αυτόν τον κόμβο: ανεβαίνει στον γονέα */
        if (nd->parent != NULL)
            Combine(nd->parent, my_sense);
        /* επιστροφή: έχουν φτάσει όλοι· ελευθερώνω τον κόμβο μου */
        __atomic_store_n(&nd->count, nd->k, __ATOMIC_RELAXED);      /* reset πρώτα */
        __atomic_store_n(&nd->sense, my_sense, __ATOMIC_RELEASE);   /* μετά release */
    } else {
        while (__atomic_load_n(&nd->sense, __ATOMIC_ACQUIRE) != my_sense)
            ;                       /* καθαρό spinning: χωρίς sleep ή yield */
    }
}

static void Barrier_wait(barrier_t *x, long my_rank, int *local_sense)
{
    int my_sense = !*local_sense;
    *local_sense = my_sense;
    Combine(&x->nodes[my_rank / FANIN], my_sense);
}
static void Barrier_destroy(barrier_t *x)
{
    free(x->nodes);
}

/* ======================================================================== */
#else
#error "Define one of BAR_PTHREAD, BAR_COND, BAR_SENSE, BAR_TREE"
#endif

#endif /* BARRIERS_H */

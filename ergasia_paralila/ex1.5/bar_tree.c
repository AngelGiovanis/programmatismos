/*
 * Άσκηση 1.5 (iv): combining tree barrier (συνδυαστικό δενδρικό φράγμα).
 * Κάνει αναμονή σε εγρήγορση, όπως το (iii), και χρησιμοποιεί την ίδια ιδέα
 * με τη σημαία (sense), αλλά ΣΕ ΚΑΘΕ ΚΟΜΒΟ ενός δέντρου.
 *
 * Χρήση:  ./bar_tree threads iterations
 * Με -DCHECK (bar_tree_check): έλεγχος ότι κανένα νήμα δεν περνά νωρίς.
 *
 * Η ιδέα: στο (iii) ΟΛΑ τα νήματα μειώνουν τον ίδιο μετρητή και περιμένουν
 * στην ίδια σημαία. Εδώ τα νήματα χωρίζονται σε ζευγάρια. Κάθε κόμβος του
 * δέντρου έχει δικό του μετρητή και δική του σημαία, και τον «διεκδικούν»
 * το πολύ 2 νήματα.
 *   - Το νήμα my_rank ξεκινά από το φύλλο my_rank/2 (2 νήματα σε κάθε φύλλο).
 *   - Σε κάθε κόμβο, όποιος φτάσει ΤΕΛΕΥΤΑΙΟΣ ανεβαίνει στον γονέα, για
 *     λογαριασμό όλης της ομάδας του. Οι άλλοι περιμένουν στη σημαία του κόμβου.
 *   - Όταν ο τελευταίος φτάσει στη ρίζα, έχουν φτάσει όλα τα νήματα.
 *   - Μετά γίνεται η αντίστροφη διαδρομή: κάθε «νικητής» ξαναγεμίζει τον
 *     μετρητή του κόμβου του και αλλάζει τη σημαία του, ελευθερώνοντας όσους
 *     περίμεναν εκεί.
 *
 * Το δέντρο φτιάχνεται για οποιοδήποτε πλήθος νημάτων (όχι μόνο δυνάμεις
 * του 2): ο τελευταίος κόμβος ενός επιπέδου μπορεί να έχει 1 μόνο παιδί.
 * Π.χ. για 5 νήματα: 3 φύλλα (με 2, 2 και 1 παιδιά), μετά 2 κόμβοι
 * (με 2 και 1 παιδιά), μετά η ρίζα (με 2 παιδιά).
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "../common/timer.h"

/* Κοινόχρηστες μεταβλητές */
int thread_count;
long iterations;

/* ---- Το φράγμα ---- */

/*
 * Ένας κόμβος του δέντρου. Όπως στην 1.3, προσθέτουμε padding ώστε ο κόμβος
 * να έχει 64 bytes, δηλαδή μία ολόκληρη γραμμή cache. Έτσι δύο κόμβοι δεν
 * μοιράζονται ποτέ την ίδια γραμμή (false sharing).
 *   4 + 4 + 4 (+4 κενό που βάζει ο μεταγλωττιστής) + 8 = 24 bytes, + 40 = 64.
 */
typedef struct node {
    int count;              /* πόσα παιδιά δεν έχουν φτάσει ακόμα σε αυτόν τον κόμβο */
    int children;           /* πόσα παιδιά έχει ο κόμβος (2, ή 1) */
    int sense;              /* η σημαία του κόμβου */
    struct node *parent;    /* ο γονέας (NULL για τη ρίζα) */
    char padding[40];
} node;

node *tree;                 /* όλοι οι κόμβοι: πρώτα τα φύλλα, μετά το επόμενο επίπεδο κ.ο.κ. */

void Barrier_init(void)
{
    /* Σε δέντρο με 2 παιδιά ανά κόμβο οι κόμβοι είναι λιγότεροι από 2*thread_count.
       Η aligned_alloc δίνει μνήμη που ξεκινά σε αρχή γραμμής cache (πολλαπλάσιο του 64). */
    tree = aligned_alloc(64, 2 * thread_count * sizeof(node));

    int level_start = 0;            /* σε ποια θέση του tree ξεκινά το τρέχον επίπεδο */
    int below = thread_count;       /* πόσα «παιδιά» έχει το επίπεδο από κάτω (στα φύλλα: τα νήματα) */
    while (1) {
        int nodes = (below + 1) / 2;        /* κόμβοι αυτού του επιπέδου: below/2, στρογγυλεμένο προς τα πάνω */
        for (int i = 0; i < nodes; i++) {
            node *nd = &tree[level_start + i];
            if (i == nodes - 1 && below % 2 == 1)
                nd->children = 1;           /* περισσεύει ένα παιδί: το παίρνει μόνο του ο τελευταίος κόμβος */
            else
                nd->children = 2;
            nd->count = nd->children;
            nd->sense = 0;
            if (nodes == 1)
                nd->parent = NULL;          /* ένας κόμβος στο επίπεδο: είναι η ρίζα */
            else
                nd->parent = &tree[level_start + nodes + i / 2];
        }
        if (nodes == 1)
            break;
        level_start = level_start + nodes;
        below = nodes;
    }
}

/* Φτάνω στον κόμβο nd (αναδρομική: ανεβαίνει προς τη ρίζα). */
void Combine(node *nd, int my_sense)
{
    if (__atomic_sub_fetch(&nd->count, 1, __ATOMIC_SEQ_CST) == 0) {
        /* Ήρθα τελευταίος σε αυτόν τον κόμβο: ανεβαίνω στον γονέα. */
        if (nd->parent != NULL)
            Combine(nd->parent, my_sense);
        /* Όταν επιστρέψω εδώ, έχουν φτάσει ΟΛΑ τα νήματα.
           Όπως στο (iii): ΠΡΩΤΑ ξαναγεμίζω τον μετρητή, ΜΕΤΑ αλλάζω τη σημαία. */
        __atomic_store_n(&nd->count, nd->children, __ATOMIC_SEQ_CST);
        __atomic_store_n(&nd->sense, my_sense, __ATOMIC_SEQ_CST);
    } else {
        /* Δεν είμαι ο τελευταίος: περιμένω (busy-wait) στη σημαία αυτού του κόμβου. */
        while (__atomic_load_n(&nd->sense, __ATOMIC_SEQ_CST) != my_sense)
            ;
    }
}

void Barrier_wait(long my_rank, int my_sense)
{
    Combine(&tree[my_rank / 2], my_sense);      /* ξεκινάω από το φύλλο μου */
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
    long my_rank = (long) rank;
    int my_sense = 0;               /* ιδιωτική: κάθε νήμα έχει τη δική του */

    for (long i = 0; i < iterations; i++) {
#ifdef CHECK
        __atomic_store_n(&progress[my_rank], i + 1, __ATOMIC_SEQ_CST);
#endif
        my_sense = 1 - my_sense;    /* σε κάθε χρήση περιμένουμε την αντίθετη τιμή */
        Barrier_wait(my_rank, my_sense);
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
    Barrier_init();

    /* ο χρόνος περιλαμβάνει create και join */
    GET_TIME(start);
    for (thread = 0; thread < thread_count; thread++)
        pthread_create(&thread_handles[thread], NULL, Thread_work, (void *) thread);
    for (thread = 0; thread < thread_count; thread++)
        pthread_join(thread_handles[thread], NULL);
    GET_TIME(finish);

    double elapsed = finish - start;
    printf("barrier: tree\n");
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

    free(tree);
    free(thread_handles);
    return 0;
}

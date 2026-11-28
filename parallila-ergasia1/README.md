# Εργασία 1 – Προγραμματισμός με Pthreads

Παράλληλα Συστήματα, ΕΚΠΑ, 2026-27. Γλώσσα C, πλατφόρμα Linux Ubuntu (linux01–linux30.di.uoa.gr).

## Δομή

```
common/      timer.h         GET_TIME με clock_gettime(CLOCK_MONOTONIC)
ex1.1/       matpow.c        ύψωση πίνακα σε δύναμη (binary exponentiation)
ex1.2/       counter.c       κοινόχρηστος μετρητής: mutex / rwlock / atomic
ex1.3/       stats.c         ανάλυση 4 πινάκων, αρχική και -DPADDED έκδοση
ex1.4/       bank.c          τράπεζα: cm / fm / cr / fr
ex1.5/       bar_pthread.c   (i)   pthread_barrier
             bar_cond.c      (ii)  mutex + μεταβλητή συνθήκης
             bar_sense.c     (iii) sense-reversal με αναμονή σε εγρήγορση
             bar_tree.c      (iv)  combining tree με αναμονή σε εγρήγορση
scripts/     sysinfo.sh, test.sh, run_experiments.sh, analyze.py, make_report.py, package.sh
results/     CSV όλων των εκτελέσεων, σύνοψη (summary/), γραφήματα (plots/), logs
report/      η αναφορά (HTML -> PDF)
```

## Μεταγλώττιση

```
make          # όλα τα εκτελέσιμα, gcc -O2 -Wall -pthread
make tsan     # εκδόσεις με -fsanitize=thread (κατάληξη _tsan)
make clean
```

Παράγονται:

| Εκτελέσιμο | Τι είναι |
|---|---|
| `ex1.1/matpow` | 1.1 |
| `ex1.2/counter` | 1.2 |
| `ex1.3/stats_O2`, `stats_padded_O2`, `stats_O0`, `stats_padded_O0` | 1.3: {αρχική, PADDED} × {-O2, -O0} από το ίδιο `stats.c` |
| `ex1.4/bank` | 1.4 |
| `ex1.5/bar_pthread`, `bar_cond`, `bar_sense`, `bar_tree` | 1.5 (i)–(iv), ένα πρόγραμμα για κάθε φράγμα (`bar_X.c`) |
| `ex1.5/bar_*_check` | ίδια με `-DCHECK`: ελέγχουν ότι κανένα νήμα δεν περνά το φράγμα πριν φτάσουν όλα (όχι για μετρήσεις) |

Σημείωση: το macOS δεν έχει `pthread_barrier_t`, οπότε τα `matpow` και `bar_pthread` χτίζονται μόνο σε Linux.

## Εκτέλεση

```
ex1.1/matpow n p threads                 π.χ. ex1.1/matpow 512 100 4
ex1.2/counter threads iterations mode    mode = mutex | rwlock | atomic   (iterations ανά νήμα)
ex1.3/stats_O2 elements_per_array        π.χ. ex1.3/stats_O2 10000000
ex1.4/bank accounts tx_per_thread read_percent scheme threads [sleep_us]
                                         scheme = cm | fm | cr | fr
                                         sleep_us: usleep μέσα στο κρίσιμο τμήμα της ερώτησης υπολοίπου
ex1.5/bar_<impl> threads iterations      impl = pthread | cond | sense | tree
```

Κάθε πρόγραμμα τυπώνει γραμμές `κλειδί: τιμή` (χρόνους σε δευτερόλεπτα και `verify: OK|FAIL`).
Ο παράλληλος χρόνος περιλαμβάνει τη δημιουργία (`pthread_create`) και την ένωση (`pthread_join`) των νημάτων.
Κωδικός εξόδου: 0 = το πρόγραμμα έτρεξε (το αποτέλεσμα του ελέγχου είναι στη γραμμή `verify`), 1 = λάθος ορίσματα.

## Scripts

Όλα τρέχουν από τον κεντρικό φάκελο:

```
scripts/sysinfo.sh                    # results/sysinfo.txt: μηχάνημα, CPU, πυρήνες, cache line, OS, gcc
scripts/test.sh [--tsan]              # ακραίες περιπτώσεις με timeout (+ ThreadSanitizer)
scripts/run_experiments.sh all        # ή: 1.1 1.4 ...  (REPS=4 εκτελέσεις ανά διαμόρφωση)
python3 scripts/analyze.py            # results/summary/*.csv και results/plots/*.png
python3 scripts/make_report.py        # report/report.html (και PDF, αν βρεθεί Chrome/Chromium)
scripts/package.sh                    # το zip της παράδοσης
```

`QUICK=1 scripts/run_experiments.sh all` τρέχει πολύ μικρές εισόδους για δοκιμή των scripts (γράφει στο `results/quick/`).
Το `run_experiments.sh` ελέγχει το φορτίο του (κοινόχρηστου) μηχανήματος πριν από κάθε άσκηση και το καταγράφει στο `results/load_log.txt`· η τιμή `load1` αποθηκεύεται και σε κάθε γραμμή των CSV.

## Παραδοχές

- 1.1: τιμές του A από 0.0 έως 1.0 (`rand() / RAND_MAX`). Τα στοιχεία του A^p μεγαλώνουν περίπου σαν (n/2)^p· το πρόγραμμα μετρά τιμές inf/nan (`nonfinite`) και τυπώνει προειδοποίηση. Η επαλήθευση είναι `memcmp`: σειριακή και παράλληλη εκδοχή χρησιμοποιούν την ίδια `Multiply` με την ίδια σειρά πράξεων ανά στοιχείο, άρα δίνουν τα ίδια bits.
- 1.4: τα υπόλοιπα μπορούν να γίνουν αρνητικά (δεν ελέγχεται κάλυψη). `from != to` πάντα. Η επαλήθευση ελέγχει ότι το συνολικό ποσό πριν και μετά είναι ίσο και ότι εκτελέστηκαν όλες οι συναλλαγές.
- 1.5: τα (iii) και (iv) κάνουν καθαρό spinning (χωρίς sleep/yield). Με περισσότερα νήματα από πυρήνες μπορεί να γίνουν πάρα πολύ αργά· γι' αυτό τα πειράματα με oversubscription ξεκινούν από μικρό N και έχουν timeout.

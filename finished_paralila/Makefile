# Εργασία 1 - Pthreads
#   make          χτίζει όλα τα εκτελέσιμα
#   make tsan     χτίζει εκδόσεις με ThreadSanitizer (βρίσκει data races), κατάληξη _tsan
#   make clean    σβήνει όλα τα εκτελέσιμα

CC     = gcc
CFLAGS = -O2 -Wall -pthread
LDLIBS = -lm
TSAN   = -O1 -g -fsanitize=thread -Wall -pthread

BINS = ex1.1/matpow \
       ex1.2/counter \
       ex1.3/stats_O2 ex1.3/stats_padded_O2 ex1.3/stats_O0 ex1.3/stats_padded_O0 \
       ex1.4/bank \
       ex1.5/bar_pthread ex1.5/bar_cond ex1.5/bar_sense ex1.5/bar_tree \
       ex1.5/bar_pthread_check ex1.5/bar_cond_check ex1.5/bar_sense_check ex1.5/bar_tree_check

TSAN_BINS = ex1.1/matpow_tsan ex1.2/counter_tsan \
            ex1.3/stats_tsan ex1.3/stats_padded_tsan ex1.4/bank_tsan \
            ex1.5/bar_pthread_tsan ex1.5/bar_cond_tsan ex1.5/bar_sense_tsan ex1.5/bar_tree_tsan

.PHONY: all tsan clean

all: $(BINS)

tsan: $(TSAN_BINS)

# ---------- 1.1, 1.2, 1.4 ----------
ex1.1/matpow: ex1.1/matpow.c common/timer.h
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)
ex1.2/counter: ex1.2/counter.c common/timer.h
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)
ex1.4/bank: ex1.4/bank.c common/timer.h
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

# ---------- 1.3: 4 εκδόσεις από το ίδιο stats.c ----------
#   χωρίς / με -DPADDED  (η δομή όπως στην εκφώνηση / με padding στα 64 bytes)
#   με -O2 / με -O0      (με / χωρίς βελτιστοποιήσεις του μεταγλωττιστή)
ex1.3/stats_O2: ex1.3/stats.c common/timer.h
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)
ex1.3/stats_padded_O2: ex1.3/stats.c common/timer.h
	$(CC) $(CFLAGS) -DPADDED -o $@ $< $(LDLIBS)
ex1.3/stats_O0: ex1.3/stats.c common/timer.h
	$(CC) $(CFLAGS) -O0 -o $@ $< $(LDLIBS)
ex1.3/stats_padded_O0: ex1.3/stats.c common/timer.h
	$(CC) $(CFLAGS) -O0 -DPADDED -o $@ $< $(LDLIBS)

# ---------- 1.5: για κάθε φράγμα X = pthread, cond, sense, tree ----------
#   bar_X        από το bar_X.c       (για τις μετρήσεις)
#   bar_X_check  ίδιο, με -DCHECK     (ελέγχει ότι το φράγμα δουλεύει σωστά)
#   bar_X_tsan   ίδιο, με ThreadSanitizer
# (το % είναι το X· οι κανόνες με _tsan και _check μπαίνουν πρώτοι)
ex1.5/bar_%_tsan: ex1.5/bar_%.c common/timer.h
	$(CC) $(TSAN) -DCHECK -o $@ $< $(LDLIBS)
ex1.5/bar_%_check: ex1.5/bar_%.c common/timer.h
	$(CC) $(CFLAGS) -DCHECK -o $@ $< $(LDLIBS)
ex1.5/bar_%: ex1.5/bar_%.c common/timer.h
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

# ---------- ThreadSanitizer για 1.1 - 1.4 ----------
ex1.1/matpow_tsan: ex1.1/matpow.c common/timer.h
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)
ex1.2/counter_tsan: ex1.2/counter.c common/timer.h
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)
ex1.3/stats_tsan: ex1.3/stats.c common/timer.h
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)
ex1.3/stats_padded_tsan: ex1.3/stats.c common/timer.h
	$(CC) $(TSAN) -DPADDED -o $@ $< $(LDLIBS)
ex1.4/bank_tsan: ex1.4/bank.c common/timer.h
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)

clean:
	rm -f $(BINS) $(TSAN_BINS)
	rm -rf ex1.*/*.dSYM

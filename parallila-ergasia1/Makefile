# Εργασία 1 - Pthreads: κεντρικό Makefile
#   make          χτίζει όλα τα εκτελέσιμα (-O2 -Wall -Wextra -pthread)
#   make tsan     χτίζει εκδόσεις με ThreadSanitizer (κατάληξη _tsan)
#   make clean    σβήνει όλα τα εκτελέσιμα

CC      = gcc
CFLAGS  = -O2 -Wall -Wextra -pthread
LDLIBS  = -lm
TSAN    = -O1 -g -fsanitize=thread -Wall -Wextra -pthread
COMMON  = common/timer.h common/util.h

BAR_IMPLS = pthread cond sense tree

BINS = ex1.1/matpow \
       ex1.2/counter \
       ex1.3/stats_O2 ex1.3/stats_padded_O2 ex1.3/stats_O0 ex1.3/stats_padded_O0 \
       ex1.4/bank \
       $(foreach b,$(BAR_IMPLS),ex1.5/bar_$(b)) \
       $(foreach b,$(BAR_IMPLS),ex1.5/bar_$(b)_check)

TSAN_BINS = ex1.1/matpow_tsan ex1.2/counter_tsan \
            ex1.3/stats_tsan ex1.3/stats_padded_tsan ex1.4/bank_tsan \
            $(foreach b,$(BAR_IMPLS),ex1.5/bar_$(b)_tsan)

.PHONY: all tsan clean

all: $(BINS)

tsan: $(TSAN_BINS)

# ---------- 1.1, 1.2, 1.4 ----------
ex1.1/matpow: ex1.1/matpow.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)
ex1.2/counter: ex1.2/counter.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)
ex1.4/bank: ex1.4/bank.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

# ---------- 1.3: {αρχική, PADDED} x {-O2, -O0} από το ίδιο αρχείο ----------
ex1.3/stats_O2: ex1.3/stats.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)
ex1.3/stats_padded_O2: ex1.3/stats.c $(COMMON)
	$(CC) $(CFLAGS) -DPADDED -o $@ $< $(LDLIBS)
ex1.3/stats_O0: ex1.3/stats.c $(COMMON)
	$(CC) $(CFLAGS) -O0 -o $@ $< $(LDLIBS)
ex1.3/stats_padded_O0: ex1.3/stats.c $(COMMON)
	$(CC) $(CFLAGS) -O0 -DPADDED -o $@ $< $(LDLIBS)

# ---------- 1.5: ένα εκτελέσιμο ανά υλοποίηση φράγματος ----------
# (οι πιο ειδικοί κανόνες πρώτα, για συμβατότητα με παλιές εκδόσεις του make)
ex1.5/bar_%_tsan: ex1.5/barrier_main.c ex1.5/barriers.h $(COMMON)
	$(CC) $(TSAN) -DCHECK -DBAR_$(shell echo $* | tr a-z A-Z) -o $@ $< $(LDLIBS)
ex1.5/bar_%_check: ex1.5/barrier_main.c ex1.5/barriers.h $(COMMON)
	$(CC) $(CFLAGS) -DCHECK -DBAR_$(shell echo $* | tr a-z A-Z) -o $@ $< $(LDLIBS)
ex1.5/bar_%: ex1.5/barrier_main.c ex1.5/barriers.h $(COMMON)
	$(CC) $(CFLAGS) -DBAR_$(shell echo $* | tr a-z A-Z) -o $@ $< $(LDLIBS)

# ---------- ThreadSanitizer ----------
ex1.1/matpow_tsan: ex1.1/matpow.c $(COMMON)
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)
ex1.2/counter_tsan: ex1.2/counter.c $(COMMON)
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)
ex1.3/stats_tsan: ex1.3/stats.c $(COMMON)
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)
ex1.3/stats_padded_tsan: ex1.3/stats.c $(COMMON)
	$(CC) $(TSAN) -DPADDED -o $@ $< $(LDLIBS)
ex1.4/bank_tsan: ex1.4/bank.c $(COMMON)
	$(CC) $(TSAN) -o $@ $< $(LDLIBS)

clean:
	rm -f $(BINS) $(TSAN_BINS)
	rm -rf ex1.*/*.dSYM

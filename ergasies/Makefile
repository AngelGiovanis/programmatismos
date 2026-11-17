CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -I./include
LDLIBS = -pthread

PROGRAMS = start proc

MODULES = modules/functionality.c \
	      modules/thread_functions.c

HEADERS = include/errexit.h \
	      include/shm_common.h \
	      include/functionality.h \
	      include/thread_functions.h

.PHONY: all clean

all: $(PROGRAMS)

start: start.c $(MODULES) $(HEADERS)
	$(CC) $(CFLAGS) start.c $(MODULES) -o start $(LDLIBS)

proc: proc.c $(MODULES) $(HEADERS)
	$(CC) $(CFLAGS) proc.c $(MODULES) -o proc $(LDLIBS)

clean:
	rm -f $(PROGRAMS)
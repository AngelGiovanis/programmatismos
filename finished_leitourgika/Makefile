CC = gcc
# with -std=c11 the linux headers hide shm_open, ftruncate, getopt etc., _DEFAULT_SOURCE brings them back
CFLAGS = -Wall -Wextra -std=c11 -D_DEFAULT_SOURCE -I./include
LDLIBS = -pthread

# on older linux (glibc < 2.34) shm_open and shm_unlink are in librt
ifeq ($(shell uname),Linux)
LDLIBS += -lrt
endif

PROGRAMS = start proc

MODULES = modules/functionality.c \
	      modules/thread_functions.c

HEADERS = include/errexit.h \
	      include/shm_common.h \
	      include/functionality.h \
	      include/thread_functions.h

TARNAME = ergasia1.tar

.PHONY: all clean tar

all: $(PROGRAMS)

start: start.c $(MODULES) $(HEADERS)
	$(CC) $(CFLAGS) start.c $(MODULES) -o start $(LDLIBS)

proc: proc.c $(MODULES) $(HEADERS)
	$(CC) $(CFLAGS) proc.c $(MODULES) -o proc $(LDLIBS)

clean:
	rm -f $(PROGRAMS)

# the file we upload to eclass: code, makefile and the report
tar: clean
	tar -cvf $(TARNAME) Makefile start.c proc.c include modules report.pdf

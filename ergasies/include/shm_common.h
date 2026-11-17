/*
 * shm_common.h - what the POSIX shared memory writer and reader agree on:
 * the object's name and the layout of the data stored in it.
 */
#ifndef SHM_COMMON_H
#define SHM_COMMON_H

#include <sys/types.h>
#include <semaphore.h>

/* POSIX shm names start with '/'. On Linux the object appears as
   /dev/shm/k22_shm_demo while it exists. */

#define DATA_SIZE 256
#define CHECKSUM_SIZE 8
#define SEPARATOR '|'


enum message_type {
    NO_MESSAGE, //για να κανουμε initialize μηνυματα μεσα στα mailboxes
    DATA,
    ACK,
    NACK,
    TERM
};

enum where_to{
    TO_ENC1,
    TO_ENC2
};

enum from_who{
    FROM_P1,
    FROM_P2
};

struct message_sent{
    struct message* message;
    int tries;
    int waiting_for_ack;
};


struct message {
    enum message_type type ;   
    size_t length;
    char  data[256]; //checksum βρισκεται εδω
};

struct mail{
    //TODO Sems: empty full mutex
    struct message message; 

    sem_t empty;
    sem_t full;
    sem_t mutex; //should be initialized as sem_init(address_of_sem,1 because of used by 2 processes, 1)
};

struct edge{
    struct mail left;
    struct mail right;
};

#endif

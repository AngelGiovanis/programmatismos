/*
 * shm_common.h - what the POSIX shared memory writer and reader agree on:
 * the object's name and the layout of the data stored in it.
 */
#ifndef SHM_COMMON_H
#define SHM_COMMON_H

#include <sys/types.h>
#include <semaphore.h>

/* POSIX shm names start with '/'. On Linux the object appears as
   /dev/shm/<name> while it exists. */

#define DATA_SIZE 256
#define CHECKSUM_SIZE 8
#define SEPARATOR '|'

//το μεγαλυτερο κειμενο που μπορει να στειλει ο χρηστης
//χρειαζομαστε χωρο για το |, το checksum και το \0 στο τελος
#define MAX_TEXT_SIZE (DATA_SIZE - CHECKSUM_SIZE - 2)

#define NUM_EDGES 4
#define SETTINGS_NAME "/settings" //shared memory με τις παραμετρους του ./start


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

struct message {
    enum message_type type ;
    size_t length;
    char  data[DATA_SIZE]; //checksum βρισκεται εδω
};

struct mail{
    struct message message;

    sem_t empty;
    sem_t full;
    sem_t mutex; //should be initialized as sem_init(address_of_sem,1 because of used by 2 processes, 1)
};

struct edge{
    struct mail left;
    struct mail right;
};

//οι παραμετροι του ./start που χρειαζονται και οι αλλες διεργασιες
//το ./proc δεν παιρνει το n απο την γραμμη εντολων, το διαβαζει απο εδω
struct settings{
    double probability;
    int max_attempts;
};

#endif

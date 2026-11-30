#include "functionality.h"
#include "shm_common.h"
#include <stdlib.h>
#include <unistd.h>

int create_message(struct message* m,enum message_type type,const char * data){

    //builds the struct message
    m->type = type;
    m->length = 0;
    m->data[0] = '\0';

    if(data != NULL){
        size_t length = strlen(data);

        if(length > MAX_TEXT_SIZE){
            //we need space for the |checksum that the enc puts at the end
            fprintf(stderr,"message too long (max %d characters)\n",MAX_TEXT_SIZE);
            return -1;
        }

        m->length = length;
        memcpy(m->data,data,length);
        m->data[length] = '\0';
    }

    //strcpy(m->data,data); doesnt check if the data is bigger than my buffer

    return 0;
}

int mailbox_send(struct mail* mailbox,struct message* message){
    sem_wait(&mailbox->empty);
    sem_wait(&mailbox->mutex);

    mailbox->message = *message;

    sem_post(&mailbox->mutex);
    sem_post(&mailbox->full);

    return 0;
}

int mailbox_read(struct mail* mailbox,struct message* message){
    sem_wait(&mailbox->full);
    sem_wait(&mailbox->mutex);

    *message = mailbox->message;

    sem_post(&mailbox->mutex);
    sem_post(&mailbox->empty);

    return 0;
}

int initialize_mailbox(struct mail* mail){
    //set semaphores for mailbox
    if(sem_init(&mail->empty,1,1) < 0){
        return -1;
    }

    if(sem_init(&mail->mutex,1,1) < 0){
        return -1;
    }

    if(sem_init(&mail->full,1,0) < 0){
        return -1;
    }

    //the mailbox starts empty
    mail->message.length = 0;
    mail->message.type = NO_MESSAGE;
    mail->message.data[0] = '\0';
    return 0;
}

int destroy_mailbox(struct mail* mail){
    //we try to destroy all three even if one fails
    int result = 0;

    if(sem_destroy(&mail->empty) < 0){
        result = -1;
    }
    if(sem_destroy(&mail->mutex) < 0){
        result = -1;
    }
    if(sem_destroy(&mail->full) < 0){
        result = -1;
    }
    return result;
}

void get_shm_name(char *name, size_t size, const char *base){
    //τα ονοματα των shared memories ειναι κοινα για ολο το μηχανημα
    //αν καποιος αλλος χρηστης στο ιδιο linux εχει ηδη /p1_enc1 θα αποτυχει το shm_open
    //οποτε βαζουμε στο τελος το uid μας
    snprintf(name,size,"%s_%u",base,(unsigned int)getuid());
}


void corrupt_message(struct message* message , size_t length,double p){
    if(message->type != DATA){
        return; //ο chan δεν αλλοιωνει τα TERM, ACK, NACK
    }
    //rand() in glibc uses a lock inside, so the two threads of chan can both call it
    for (size_t i = 0; i < length; i++) {
        double random_value = (double)rand() / ((double)RAND_MAX + 1.0); //random πιθανοτητα απο 0.0 εως 1.0

        if (random_value < p) { //με πιθανοτητα p αλλαζουμε τον χαρακτηρα στην θεση i
            unsigned char character = message->data[i];

            //we put a random printable character (32 εως 126, δηλαδη 95 χαρακτηρες) that is different from the old one
            if (character >= 32 && character <= 126) {
                //we move 1 to 94 positions forward (and wrap around), so we never land on the same character
                int offset = 1 + rand() % 94;
                message->data[i] = (char)(32 + (character - 32 + offset) % 95);
            }
            else{
                //not printable (e.g. greek characters in utf-8), any printable character is different
                message->data[i] = (char)(32 + rand() % 95);
            }
        }
    }
}

/*
 * FNV-1a αλγοριθμος (32 bit)
 * αρχικα πηγα να προσθεσω τους ascii χαρακτηρες, αλλα τοτε abc και cba βγαζουν το ιδιο αθροισμα
 * στο FNV-1a καθε byte κανει xor με το hash και μετα πολλαπλασιαζεται με εναν πρωτο αριθμο (16777619)
 * ετσι καθε byte επηρεαζει ολα τα επομενα, και αν αλλαξει η σειρα των γραμματων αλλαζει και το hash
 * ειναι πολυ γρηγορος (ενα xor και ενας πολλαπλασιασμος ανα byte) και η πιθανοτητα ενα τυχαια
 * αλλοιωμενο μηνυμα να εχει το ιδιο hash ειναι περιπου 1 στα 2^32
 */
uint32_t hash_data(const char *data, size_t length){
    uint32_t hash = 2166136261u;
    for(size_t i = 0; i < length; i++){
        hash ^= (unsigned char)data[i];
        hash *= 16777619u;
    }
    return hash;
}

//writes the hash as CHECKSUM_SIZE hex characters (without \0)
static void checksum_to_hex(uint32_t checksum, char *hex_output){
    static const char hex[] = "0123456789abcdef";

    for (size_t i = 0; i < CHECKSUM_SIZE; ++i) {
        hex_output[i] = hex[(checksum >> ((CHECKSUM_SIZE - 1 - i) * 4)) & 0x0f];
    }
}

int append_checksum(struct message *message){
    const size_t checksum_length = 1 + CHECKSUM_SIZE; // | + checksum

    if (message == NULL || message->length > DATA_SIZE - checksum_length - 1) {
        return -1;
    }

    uint32_t checksum = hash_data(message->data, message->length);
    char *suffix = message->data + message->length;
    suffix[0] = SEPARATOR;
    checksum_to_hex(checksum, suffix + 1);

    message->length += checksum_length;
    message->data[message->length] = '\0';
    return 0;
}

int verify_checksum(const struct message *message){
    //the message looks like text|checksum
    //we dont search for the first | because the user might have typed a | inside the text,
    //the | that we put is always CHECKSUM_SIZE + 1 positions before the end
    if(message->length < CHECKSUM_SIZE + 1 || message->length >= DATA_SIZE){
        return -1;
    }

    size_t text_length = message->length - CHECKSUM_SIZE - 1;

    if(message->data[text_length] != SEPARATOR){
        //the separator got corrupted
        return -1;
    }

    //calculate the hash of the text we received and compare it with the checksum we received
    char calculated_checksum[CHECKSUM_SIZE];
    checksum_to_hex(hash_data(message->data,text_length),calculated_checksum);

    if(memcmp(calculated_checksum,&message->data[text_length + 1],CHECKSUM_SIZE) == 0){
        return 1;
    }
    else{
        return 0;
    }
}

void remove_checksum(struct message *message){
    //only call it after verify_checksum returned 1
    message->length = message->length - CHECKSUM_SIZE - 1;
    message->data[message->length] = '\0';
}

#include "functionality.h"
#include "shm_common.h"
#include <stdlib.h>

struct message* create_message(struct message* m,enum message_type type,char * data){
    
    //! maybe if there is already one message there we should delete it 
    //!maybe delete it 

    //builds the struct message
    m->type = type;
    if(data != NULL){
        m->length = strlen(data);
        
        if(strlen(data) >= DATA_SIZE ){
            //if its bigger than we have we take what we can
            fprintf(stderr,"message too long \n");
            return NULL;
        }
        else if (strlen(data) == 0){
            m->length = strlen(data);
            m->data[0] = '\0';
        }
        else{
            m->length = strlen(data);
            memcpy(m->data,data,m->length);
        }
        
    }


    //strcpy(m->data,data); doesnt check if the data is bigger than my buffer 

    
    return m;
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

    //TODO i need to decide what the empty 
    mail->message.length = 0;
    mail->message.type = NO_MESSAGE;
    mail->message.data[0] = '\0';
    return 0;
}

int initialize_message_sent_struct(struct message_sent* sent,struct message* message){ 
    sent->message = message;
    sent->tries = 1;
    sent->waiting_for_ack = 1;
}


void corrupt_message(struct message* message , size_t length,int p){
    if(message->type != DATA){
        return;
    }
    for (size_t i = 0; i < message->length; i++) {
        double random_value = (double)rand() / ((double)RAND_MAX + 1.0); //random πιθανοτητα απο 0.0 εως 1.0

        if (random_value < p) { //αν ειναι μεγαλυτερη απο p τοτε παρε τον χαρακτηρα στην θεση i
            unsigned char character = message->data[i];

            if (character >= 32 && character <= 126) { //αν ειναι μεταξυ των εκτυπωσιμων τιμων
                    if (character == 126) {
                        message->data[i] = 32;   // από ~ σε space
                    } else {
                        message->data[i] = character + 1; //σαν σιζαρς κρυπτογραφια :)
                    }
            }
        }

    }
}

uint32_t hash_data(const char *data, size_t length){ //FNV-1a αλγοριθμος 
    uint32_t hash = 2166136261u;
    for(size_t i = 0; i < length; i++){
        hash ^= (unsigned char)data[i];
        hash *= 16777619u;
    }
    return hash;
}

int verify_checksum(const struct message *message){
    //find the |
    int i = 0;
    while(i < message->length && message->data[i] != SEPARATOR){
        i++;
    }
    if(i == message->length){
        //we didnt find the separator
        return -1;
    }

    //find our received hash
    char received_checksum[CHECKSUM_SIZE + 1];

    memcpy(received_checksum,&message->data[i + 1],CHECKSUM_SIZE);

    received_checksum[CHECKSUM_SIZE] = '\0';

    uint32_t received_hash = (uint32_t)strtoul(received_checksum, NULL, 16);

    //calculate the has given
    uint32_t hash_calculation = hash_data(message->data,i); // calulates hash
    if(received_hash == hash_calculation){
        return 1;
    }
    else{
        return 0;
    }
    

}
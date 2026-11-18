#include "thread_functions.h"
#include "functionality.h"


#include <pthread.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "errexit.h"


struct thread_information {
    struct edge **edges;
    double propability;
};

struct thread_information_processes{
    struct edge ** edges;
    double retries;
};

struct proc_context {
    struct mail* left;
    struct mail* right;
    int max_attempts;

    enum message_type response_type;

    sem_t response_ready;
    pthread_mutex_t state_mutex;

    int shutting_down;
};

int append_checksum(struct message *message){
    static const char hex[] = "0123456789abcdef";
    const size_t checksum_length = 1 + CHECKSUM_SIZE;

    if (message == NULL || message->length > DATA_SIZE - checksum_length - 1) {
        return -1;
    }

    uint32_t checksum = hash_data(message->data, message->length);
    char *suffix = message->data + message->length;
    suffix[0] = SEPARATOR;
    for (size_t i = 0; i < CHECKSUM_SIZE; ++i) {
        suffix[i + 1] = hex[(checksum >> ((CHECKSUM_SIZE - 1 - i) * 4)) & 0x0f];
    }
    message->length += checksum_length;
    message->data[message->length] = '\0';
    return 0;
}


void *enc2_incoming(void *argument){
    //*while true 

    struct edge ** edges = argument; 
    struct message message;

    while(1){
        if(mailbox_read(&edges[2]->left,&message) == -1){
            return NULL;
        }

        //if it is term
        if(message.type == TERM){
            //send it to the p1 
            mailbox_send(&edges[3]->right,&message);
            break;
        }

        if(message.type == ACK || message.type == NACK){
            //if ack or nack send it to the process
            mailbox_send(&edges[3]->right,&message);
            continue;

        }
        //if it is data
        if(message.type == DATA){
            //we check if checksum is correct
            int checksum_check = verify_checksum(&message);

            //response we are going to send to the other process
    
            struct message response;

            response.length = 0;
            response.data[0] = '\0';

            //if checksum is correct(we send ACK)
            if(checksum_check == 1){
                //find seperator update length
                char *separator = strchr(message.data, SEPARATOR);

                message.length = (size_t)(separator - message.data);

                message.data[message.length] = '\0';

                //send the text to the process
                mailbox_send(&edges[3]->right,&message);

                response.type = ACK;

            }
            else{ //*If the checksum is wrong we have to send nack
                response.type = NACK;
            }
            //here we send a response to the other process either ack or nack 
            mailbox_send(&edges[2]->right,&response);
        }
    }
    return NULL;
}

void*enc2_outgoing(void *argument){
    struct edge** edges = argument;
    struct message message;

    while(1){
        if(mailbox_read(&edges[3]->left,&message) == -1){
            return NULL;
        }

        if(message.type == TERM){
            mailbox_send(&edges[2]->right,&message);
            break;
        }
        else if (message.type == DATA){
            //we add the hash
            if(append_checksum(&message) == -1){
                 continue;
            }
            mailbox_send(&edges[2]->right,&message);
            //we send it to &edges[1]->left
        }
    }
    return NULL;
}

void* chan_to_enc1(void *argument){
    struct thread_information *context  = argument;
    struct edge ** edges = context->edges;
    double p = context->propability;

    struct message message;


    while(1){
        if(mailbox_read(&edges[2]->right,&message) == -1){
            return NULL;
        }

        if(message.type == DATA){
            corrupt_message(&message,message.length,p);
            mailbox_send(&edges[1]->right,&message);
        }

        if(message.type == NACK || message.type == ACK){
            mailbox_send(&edges[1]->right,&message);
            continue;
        }
        if(message.type == TERM){
            mailbox_send(&edges[1]->right,&message);
            break;
        }
    }
    return NULL;
}

void* chan_to_enc2(void *argument){
    struct thread_information *context  = argument;
    struct edge ** edges = context->edges;
    double p = context->propability;

    struct message message;


    while(1){
        if(mailbox_read(&edges[1]->left,&message) == -1){
            return NULL;
        }

        if(message.type == DATA){
            corrupt_message(&message,message.length,p);
            mailbox_send(&edges[2]->left,&message);
        }

        if(message.type == NACK || message.type == ACK){
            mailbox_send(&edges[2]->left,&message);
            continue;
        }
        if(message.type == TERM){
            mailbox_send(&edges[2]->left,&message);
            break;
        }
    }
    return NULL;
}

void*enc1_outgoing(void *argument){
    struct edge** edges = argument;
    struct message message;


    while(1){
        if(mailbox_read(&edges[0]->left,&message) == -1){
            return NULL;
        }

        if(message.type == TERM){
            mailbox_send(&edges[1]->left,&message);
            break;
        }
        else if (message.type == DATA){
            //we add the hash
            if(append_checksum(&message) == -1){
                 continue;
            }
            mailbox_send(&edges[1]->left,&message);
            //we send it to &edges[1]->left
        }
    }
    return NULL;
}

void *enc1_incoming(void *argument){
//*while true 

struct edge ** edges = argument; 
    struct message message;

    while(1){
        if(mailbox_read(&edges[1]->right,&message) == -1){
            return NULL;
        }

        //if it is term
        if(message.type == TERM){
            //send it to the p1 
            mailbox_send(&edges[0]->right,&message);
            break;
        }

        if(message.type == ACK || message.type == NACK){
            //if ack or nack send it to the process
            mailbox_send(&edges[0]->right,&message);
            continue;

        }
        //if it is data
        if(message.type == DATA){
            //we check if checksum is correct
            int checksum_check = verify_checksum(&message);

            //response we are going to send to the other process
    
            struct message response;

            response.length = 0;
            response.data[0] = '\0';

            //if checksum is correct(we send ACK)
            if(checksum_check == 1){
                //find seperator update length
                char *separator = strchr(message.data, SEPARATOR);

                message.length = (size_t)(separator - message.data);

                message.data[message.length] = '\0';

                //send the text to the process
                mailbox_send(&edges[0]->right,&message);

                response.type = ACK;

            }
            else{ //*If the checksum is wrong we have to send nack
                response.type = NACK;
            }
            //here we send a response to the other process either ack or nack 
            mailbox_send(&edges[1]->left,&response);
        }
    }
    return NULL;
}

void *p1_sender(void * argument){
    struct proc_context *context  = argument;
    char input[DATA_SIZE];

    while(1){
        pthread_mutex_lock(&context->state_mutex);
        int shutting_down = context->shutting_down;
        pthread_mutex_unlock(&context->state_mutex);

        if(shutting_down == 1){
            return NULL;
        }

        printf("P1 Input: ");

        //read from terminal
        if(fgets(input,sizeof(input),stdin) == NULL){
            //it failed
            struct message term;
            term.type = TERM;
            term.length = 0;
            term.data[0] = '\0';

            mailbox_send(context->left,&term);
            return NULL;

        }
        
        input[strcspn(input, "\r\n")] = '\0'; //removes the \n at the end of fgets

        if(strcmp(input,"TERM") == 0){
            //they sent a term

            struct message term;
            term.type = TERM;
            term.length = 0;
            term.data[0] = '\0';

            mailbox_send(context->left,&term);
            return NULL;
        }

        struct message pending;
        int tries = 0;
        int receiver_thread_ack = 0;

        if(create_message(&pending,DATA,input) == -1){
            continue;
        } 



        while(tries < context->max_attempts && receiver_thread_ack == 0){
            pthread_mutex_lock(&context->state_mutex);
            context->response_type = NO_MESSAGE;
            pthread_mutex_unlock(&context->state_mutex);

            mailbox_send(context->left,&pending);
            tries++;
            
            sem_wait(&context->response_ready); //we wait to get an answer back from the message we sent 
            //now we got the response

            pthread_mutex_lock(&context->state_mutex);
            enum message_type response = context->response_type;
            shutting_down = context->shutting_down;
            pthread_mutex_unlock(&context->state_mutex);

            if(shutting_down == 1){
                break;
            }
            if(response == ACK){
                receiver_thread_ack = 1;
            }

            //if response is nack then we keep going

        }
    }
}

void *p1_receiver(void * argument){
    struct proc_context *context  = argument;

    struct message message;

    while(1){
        if(mailbox_read(context->right,&message) == -1){
            return NULL;
        }
        if(message.type == DATA){
            printf("Received: %s\n",message.data);

        }
        else if(message.type == TERM){
            pthread_mutex_lock(&context->state_mutex);
            context->shutting_down = 1;
            pthread_mutex_unlock(&context->state_mutex);
            
            sem_post(&context->response_ready); //notify otbher thread that we changed a value
            break;
        }
        else if(message.type == ACK || message.type == NACK){
            //if it is ack or nack i have to communicate with sender thread
            pthread_mutex_lock(&context->state_mutex);
            
            context->response_type = message.type;
            pthread_mutex_unlock(&context->state_mutex);

            sem_post(&context->response_ready);
            continue;
        }
    }
    return NULL;
}

void *p2_sender(void * argument){
    struct proc_context *context  = argument;
    char input[DATA_SIZE];

    while(1){
        pthread_mutex_lock(&context->state_mutex);
        int shutting_down = context->shutting_down;
        pthread_mutex_unlock(&context->state_mutex);

        if(shutting_down == 1){
            return NULL;
        }

        printf("P1 Input: ");

        //read from terminal
        if(fgets(input,sizeof(input),stdin) == NULL){
            //it failed
            struct message term;
            term.type = TERM;
            term.length = 0;
            term.data[0] = '\0';

            mailbox_send(context->left,&term);
            return NULL;

        }
        
        input[strcspn(input, "\r\n")] = '\0'; //removes the \n at the end of fgets

        if(strcmp(input,"TERM") == 0){
            //they sent a term

            struct message term;
            term.type = TERM;
            term.length = 0;
            term.data[0] = '\0';

            mailbox_send(context->left,&term);
            return NULL;
        }

        struct message pending;
        int tries = 0;
        int receiver_thread_ack = 0;

        if(create_message(&pending,DATA,input) == -1){
            continue;
        } 



        while(tries < context->max_attempts && receiver_thread_ack == 0){
            pthread_mutex_lock(&context->state_mutex);
            context->response_type = NO_MESSAGE;
            pthread_mutex_unlock(&context->state_mutex);

            mailbox_send(context->left,&pending);
            tries++;
            
            sem_wait(&context->response_ready); //we wait to get an answer back from the message we sent 
            //now we got the response

            pthread_mutex_lock(&context->state_mutex);
            enum message_type response = context->response_type;
            shutting_down = context->shutting_down;
            pthread_mutex_unlock(&context->state_mutex);

            if(shutting_down == 1){
                break;
            }
            if(response == ACK){
                receiver_thread_ack = 1;
            }

            //if response is nack then we keep going

        }
    }
}
void *p2_receiver(void * argument){
    struct proc_context *context  = argument;

    struct message message;

    while(1){
        if(mailbox_read(context->right,&message) == -1){
            return NULL;
        }
        if(message.type == DATA){
            printf("Received: %s\n",message.data);

        }
        else if(message.type == TERM){
            pthread_mutex_lock(&context->state_mutex);
            context->shutting_down = 1;
            pthread_mutex_unlock(&context->state_mutex);
            
            sem_post(&context->response_ready); //notify otbher thread that we changed a value
            break;
        }
        else if(message.type == ACK || message.type == NACK){
            //if it is ack or nack i have to communicate with sender thread
            pthread_mutex_lock(&context->state_mutex);
            
            context->response_type = message.type;
            pthread_mutex_unlock(&context->state_mutex);

            sem_post(&context->response_ready);
            continue;
        }
    }
    return NULL;
}

//we essentially run the threads that are goin to be looping for the enc1  
void run_enc1(struct edge ** edges){
    pthread_t outgoing;
    pthread_t incoming;

    if( pthread_create(&outgoing,NULL,enc1_outgoing,edges) != 0){
        die("pthread_create");
    }
    if( pthread_create(&incoming,NULL,enc1_incoming,edges) != 0){
        die("pthread_create");
    }

    //join threads
    pthread_join(&outgoing,NULL);
    pthread_join(&incoming,NULL);

}

void run_enc2(struct edge ** edges){
    pthread_t outgoing;
    pthread_t incoming;

    //create threads!!!
    if(errno =  pthread_create(&outgoing,NULL,enc2_outgoing,edges) != 0){
        die("pthread_create");
    }
    if(errno = pthread_create(&incoming,NULL,enc2_incoming,edges) != 0){
        die("pthread_create");
    }

    //join threads
    pthread_join(&outgoing,NULL);
    pthread_join(&incoming,NULL);



}

void run_chan(struct edge **edges, double propability){
    pthread_t to_enc2;
    pthread_t to_enc1;

    //context to pass to the thread functions
    struct thread_information context = {
        .edges = edges,
        .propability = propability
    };

    //*create threads
    if( errno = pthread_create(&to_enc1,NULL,chan_to_enc1,&context) != 0){
        die("pthread create");
    }   
    if( errno = pthread_create(&to_enc2,NULL,chan_to_enc2,&context) != 0){
        die("pthread create");
    }

    //*join threads
    if ((errno = pthread_join(&to_enc1, NULL)) != 0) {
        die("pthread_join");
    }

    if ((errno = pthread_join(&to_enc2, NULL)) != 0) {
        die("pthread_join");
    }
}

int initialize_context(struct proc_context* context,struct edge **edges,int process_id,int max_attempts){
    if(context == NULL || edges == NULL){
        return -1;
    }

    if(process_id == 1){
        context->left = &edges[0]->left;
        context->right = &edges[0]->right;

        context->max_attempts = max_attempts;
        context->response_type = NO_MESSAGE;
        context->shutting_down = 0;
        //initialize semaphores 
        if(sem_init(&context->response_ready,0,0) == -1){
            return -1;
        }   
        if (pthread_mutex_init(&context->state_mutex, NULL) != 0) {
            sem_destroy(&context->response_ready);
            return -1;
        }
        return 0;     
    }
    else if (process_id == 2){
        context->left = &edges[3]->left;
        context->right = &edges[3]->right;

        context->max_attempts = max_attempts;
        context->response_type = NO_MESSAGE;
        context->shutting_down = 0;
        //initialize semaphores 
        if(sem_init(&context->response_ready,0,0) == -1){
            return -1;
        }   
        if (pthread_mutex_init(&context->state_mutex, NULL) != 0) {
            sem_destroy(&context->response_ready);
            return -1;
        }
        return 0;   

    }
    else{
        return -1;
    }
}


void run_p1(struct edge** edges,int n){

    struct proc_context context;
    initialize_context(&context,edges,1,n);
    
    pthread_t sender;
    pthread_t receiver;

    //create threads for procvess 1
    if( errno = pthread_create(&sender,NULL,p2_sender,&context) != 0){
        die("pthread");
    }
    if( errno = pthread_create(&receiver,NULL,p2_receiver,&context) != 0){
        die("pthread");
    }

    //join threads 
    if( errno = pthread_join(&sender,NULL) != 0){
        die("pthread_join");
    }
    if( errno = pthread_join(&receiver,NULL) != 0 ){
        die("pthread_join");
    }
    
}

void run_p2(struct edge** edges,int n){

    struct proc_context context;
    initialize_context(&context,edges,2,n);
    
    pthread_t sender;
    pthread_t receiver;

    //create threads for procvess 1
    if( errno = pthread_create(sender,NULL,p1_sender,&context) != 0){
        die("pthread");
    }
    if( errno = pthread_create(receiver,NULL,p1_receiver,&context) != 0){
        die("pthread");
    }

    //join threads 
    if( errno = pthread_join(sender,NULL) != 0){
        die("pthread_join");
    }
    if( errno = pthread_join(receiver,NULL) != 0 ){
        die("pthread_join");
    }
    
}


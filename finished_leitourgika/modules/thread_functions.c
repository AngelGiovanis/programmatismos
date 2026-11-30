#include "thread_functions.h"
#include "functionality.h"


#include <pthread.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include "errexit.h"


struct thread_information {
    struct edge **edges;
    double probability;
};

struct proc_context {
    struct mail* left;  //we send here (P -> ENC), look at the diagram
    struct mail* right; //we read from here (ENC -> P)
    int process_id;     //1 for p1, 2 for p2
    int max_attempts;

    enum message_type response_type;

    sem_t response_ready;
    pthread_mutex_t state_mutex;

    int shutting_down;
    int sent_term; //1 if our user typed TERM, 0 if the TERM came from the other process
};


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
            //send it to the p2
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
                //remove the |checksum from the end, only the text stays
                remove_checksum(&message);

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
                //create_message already checks the size so this should not happen,
                //but if it does we answer NACK so p2 doesnt wait for an answer forever
                struct message response;
                create_message(&response,NACK,NULL);
                mailbox_send(&edges[3]->right,&response);
                continue;
            }
            mailbox_send(&edges[2]->right,&message);
            //we send it to &edges[2]->right
        }
    }
    return NULL;
}

void* chan_to_enc1(void *argument){
    struct thread_information *context  = argument;
    struct edge ** edges = context->edges;
    double p = context->probability;

    struct message message;


    while(1){
        if(mailbox_read(&edges[2]->right,&message) == -1){
            return NULL;
        }

        if(message.type == DATA){
            //only DATA gets corrupted, TERM ACK and NACK pass as they are
            corrupt_message(&message,message.length,p);
            mailbox_send(&edges[1]->right,&message);
        }
        else if(message.type == NACK || message.type == ACK){
            mailbox_send(&edges[1]->right,&message);
        }
        else if(message.type == TERM){
            mailbox_send(&edges[1]->right,&message);
            break;
        }
    }
    return NULL;
}

void* chan_to_enc2(void *argument){
    struct thread_information *context  = argument;
    struct edge ** edges = context->edges;
    double p = context->probability;

    struct message message;


    while(1){
        if(mailbox_read(&edges[1]->left,&message) == -1){
            return NULL;
        }

        if(message.type == DATA){
            //only DATA gets corrupted, TERM ACK and NACK pass as they are
            corrupt_message(&message,message.length,p);
            mailbox_send(&edges[2]->left,&message);
        }
        else if(message.type == NACK || message.type == ACK){
            mailbox_send(&edges[2]->left,&message);
        }
        else if(message.type == TERM){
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
                //create_message already checks the size so this should not happen,
                //but if it does we answer NACK so p1 doesnt wait for an answer forever
                struct message response;
                create_message(&response,NACK,NULL);
                mailbox_send(&edges[0]->right,&response);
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
                //remove the |checksum from the end, only the text stays
                remove_checksum(&message);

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

//sends TERM to our enc and remembers that we are the ones that started the termination
static void send_term(struct proc_context *context){
    struct message term;
    create_message(&term,TERM,NULL);

    pthread_mutex_lock(&context->state_mutex);
    context->sent_term = 1;
    pthread_mutex_unlock(&context->state_mutex);

    mailbox_send(context->left,&term);
}

//reads a line from the terminal with read() and not with fgets
//when the other process sends TERM we have to cancel the sender while it waits for the user,
//read() is always a cancellation point but fgets is not on every system (on macOS it isnt)
//returns the length of the line or -1 if stdin closed (ctrl+d)
//if the line didnt fit in the buffer *too_long becomes 1 (we still read the whole line,
//otherwise the rest of it would be sent as a new message)
static int read_line(char *buffer, size_t size, int *too_long){
    size_t length = 0;
    char c;
    *too_long = 0;

    while(1){
        ssize_t result = read(STDIN_FILENO,&c,1);

        if(result <= 0){
            if(length == 0){
                return -1; //nothing was read, stdin closed
            }
            break; //last line without \n
        }

        if(c == '\n'){
            break;
        }

        if(length < size - 1){
            buffer[length] = c;
            length++;
        }
        else{
            *too_long = 1;
        }
    }

    buffer[length] = '\0';
    return (int)length;
}

//p1 and p2 do exactly the same thing, only the mailboxes are different (they are in the context)
void *proc_sender(void * argument){
    struct proc_context *context  = argument;
    char input[DATA_SIZE];
    int too_long;

    while(1){
        pthread_mutex_lock(&context->state_mutex);
        int shutting_down = context->shutting_down;
        pthread_mutex_unlock(&context->state_mutex);

        if(shutting_down == 1){
            return NULL;
        }

        printf("P%d Input: ",context->process_id);
        fflush(stdout); //the prompt has no \n so it wont be printed until we flush

        //read from terminal
        if(read_line(input,sizeof(input),&too_long) == -1){
            //stdin closed (ctrl+d), we treat it like TERM
            send_term(context);
            return NULL;
        }

        input[strcspn(input, "\r")] = '\0'; //removes the \r if the terminal sends \r\n

        if(too_long == 1){
            fprintf(stderr,"message too long (max %d characters)\n",MAX_TEXT_SIZE);
            continue;
        }

        if(strcmp(input,"TERM") == 0){
            //they sent a term
            send_term(context);
            return NULL;
        }

        if(input[0] == '\0'){
            //empty line, nothing to send
            continue;
        }

        struct message pending; //copy of the message, we keep it until we get ACK or we run out of tries
        int tries = 0;
        int receiver_thread_ack = 0;

        if(create_message(&pending,DATA,input) == -1){
            continue;
        }



        while(tries < context->max_attempts && receiver_thread_ack == 0){
            pthread_mutex_lock(&context->state_mutex);
            context->response_type = NO_MESSAGE;
            shutting_down = context->shutting_down;
            pthread_mutex_unlock(&context->state_mutex);

            if(shutting_down == 1){
                //the other process sent TERM, we dont send again
                break;
            }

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

        if(receiver_thread_ack == 0 && shutting_down == 0){
            //we sent it max_attempts times and every time we got NACK
            printf("Message \"%s\" was not delivered after %d tries\n",input,context->max_attempts);
            fflush(stdout);
        }
    }
}

void *proc_receiver(void * argument){
    struct proc_context *context  = argument;

    struct message message;

    while(1){
        if(mailbox_read(context->right,&message) == -1){
            return NULL;
        }
        if(message.type == DATA){
            printf("\nReceived: %s\n",message.data);
            fflush(stdout);
        }
        else if(message.type == TERM){
            pthread_mutex_lock(&context->state_mutex);
            context->shutting_down = 1;
            int sent_term = context->sent_term;
            pthread_mutex_unlock(&context->state_mutex);

            if(sent_term == 0){
                //the other process sent TERM. it passed through the threads that go towards us
                //(other enc -> chan -> our enc) and they all ended, but the threads that go
                //the other way are still waiting for a message, so we send TERM back to close them too
                printf("\nThe other process sent TERM, shutting down\n");
                fflush(stdout);

                struct message term;
                create_message(&term,TERM,NULL);
                mailbox_send(context->left,&term);
            }

            sem_post(&context->response_ready); //notify other thread that we changed a value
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

    if((errno = pthread_create(&outgoing,NULL,enc1_outgoing,edges)) != 0){
        die("pthread_create");
    }
    if((errno = pthread_create(&incoming,NULL,enc1_incoming,edges)) != 0){
        die("pthread_create");
    }

    //join threads, each one ends when a TERM passes through it
    pthread_join(outgoing,NULL);
    pthread_join(incoming,NULL);

}

void run_enc2(struct edge ** edges){
    pthread_t outgoing;
    pthread_t incoming;

    //create threads!!!
    if((errno = pthread_create(&outgoing,NULL,enc2_outgoing,edges)) != 0){
        die("pthread_create");
    }
    if((errno = pthread_create(&incoming,NULL,enc2_incoming,edges)) != 0){
        die("pthread_create");
    }

    //join threads, each one ends when a TERM passes through it
    pthread_join(outgoing,NULL);
    pthread_join(incoming,NULL);

}

void run_chan(struct edge **edges, double probability){
    pthread_t to_enc2;
    pthread_t to_enc1;

    //seed for rand(), otherwise every run corrupts the same characters
    srand((unsigned int)(time(NULL) ^ getpid()));

    //context to pass to the thread functions
    struct thread_information context = {
        .edges = edges,
        .probability = probability
    };

    //*create threads
    if((errno = pthread_create(&to_enc1,NULL,chan_to_enc1,&context)) != 0){
        die("pthread_create");
    }
    if((errno = pthread_create(&to_enc2,NULL,chan_to_enc2,&context)) != 0){
        die("pthread_create");
    }

    //*join threads
    pthread_join(to_enc1, NULL);
    pthread_join(to_enc2, NULL);
}

static int initialize_context(struct proc_context* context,struct edge **edges,int process_id,int max_attempts){
    if(context == NULL || edges == NULL){
        return -1;
    }

    //look at the diagram: p1 is on edge[0], p2 is on edge[3]
    //left goes down (P -> ENC), right goes up (ENC -> P)
    if(process_id == 1){
        context->left = &edges[0]->left;
        context->right = &edges[0]->right;
    }
    else if (process_id == 2){
        context->left = &edges[3]->left;
        context->right = &edges[3]->right;
    }
    else{
        return -1;
    }

    context->process_id = process_id;
    context->max_attempts = max_attempts;
    context->response_type = NO_MESSAGE;
    context->shutting_down = 0;
    context->sent_term = 0;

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


void run_proc(struct edge** edges,int process_id,int n){

    struct proc_context context;
    if(initialize_context(&context,edges,process_id,n) == -1){
        die("initialize_context");
    }

    pthread_t sender;
    pthread_t receiver;

    //create threads for the process
    if((errno = pthread_create(&sender,NULL,proc_sender,&context)) != 0){
        die("pthread_create");
    }
    if((errno = pthread_create(&receiver,NULL,proc_receiver,&context)) != 0){
        die("pthread_create");
    }

    //the receiver ends only when TERM arrives, so after this everything is closing
    pthread_join(receiver,NULL);

    //the sender might still be stuck in read_line waiting for the user to type something,
    //so we cancel it (read() is a cancellation point, so it stops there)
    //if the sender has already ended (it sent the TERM) cancel does nothing
    pthread_cancel(sender);
    pthread_join(sender,NULL);

    sem_destroy(&context.response_ready);
    pthread_mutex_destroy(&context.state_mutex);
}

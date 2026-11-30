#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <limits.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <fcntl.h>
#include "include/errexit.h"
#include "include/shm_common.h"
#include "include/functionality.h"
#include "include/thread_functions.h"


static void usage(void){
    fprintf(stderr,"usage: ./start -p <probability in [0,1]> -n <tries, positive integer>\n");
}

int main(int argc,char * argv[]){

    //check if program called correctly and initialize input
    //if something is wrong we print usage and exit before we create any IPC
    double p = 0.0; //number between [0,1] , will be used for interpreting noise
    int n = 0; //num of tries (the first send counts too)
    int got_p = 0;
    int got_n = 0;
    int option;
    char *end;

    while((option = getopt(argc,argv,"p:n:")) != -1){
        switch(option){
            case 'p':
                errno = 0;
                p = strtod(optarg,&end);

                //!(p >= 0 && p <= 1) instead of p < 0 || p > 1 so that "nan" is also rejected
                if(errno != 0 || end == optarg || *end != '\0' || !(p >= 0.0 && p <= 1.0)){
                    fprintf(stderr,"p should be a number between [0,1]\n");
                    usage();
                    return 1;
                }
                got_p = 1;
                break;

            case 'n': {
                errno = 0;
                long value = strtol(optarg,&end,10);

                if(errno != 0 || end == optarg || *end != '\0' || value <= 0 || value > INT_MAX){
                    fprintf(stderr,"n should be bigger than zero!\n");
                    usage();
                    return 1;
                }
                n = (int)value;
                got_n = 1;
                break;
            }

            default:
                usage();
                return 1;
        }
    }

    if(got_p == 0 || got_n == 0 || optind != argc){
        usage();
        return 1;
    }


    const char * edge_names[] = {"/p1_enc1","/enc1_chan","/chan_enc2","/enc2_p2"}; //ονοματα mailboxes
    struct edge* edges[NUM_EDGES]; //πινακας που ουσιαστικα κραταει τα edges
    char name[64];

    for(int i = 0; i < NUM_EDGES; i ++){

        //create the shared memory
        get_shm_name(name,sizeof(name),edge_names[i]);
        int fd = shm_open(name, O_CREAT | O_RDWR, 0600);

        //check if shared memory failed
        if(fd < 0){
            die("shm_open");
        }

        //increment space of shared memory
        if (ftruncate(fd, sizeof(struct edge)) == -1){
            close(fd);
            die("ftruncate");
        }

        //κανουμε map την shared μνημη στο struct list
        edges[i] = mmap(NULL,
                    sizeof(struct edge),
                    PROT_READ | PROT_WRITE,
                    MAP_SHARED,
                    fd,
                    0);
        if(edges[i] == MAP_FAILED){
            die("mmap");
        }

        close(fd);

        //initialize τα δυο mailboxes του καθε edge
        if(initialize_mailbox(&edges[i]->left) == -1){
            die("initialize_mailbox");
        }

        if(initialize_mailbox(&edges[i]->right) == -1){
            die("initialize_mailbox");
        }
    }

    //shared memory με τις παραμετρους, το ./proc χρειαζεται το n για τις επαναμεταδοσεις
    //την φτιαχνουμε τελευταια, οποτε αν υπαρχει σημαινει οτι τα edges ειναι ετοιμα
    get_shm_name(name,sizeof(name),SETTINGS_NAME);
    int settings_fd = shm_open(name, O_CREAT | O_RDWR, 0600);
    if(settings_fd < 0){
        die("shm_open");
    }

    if(ftruncate(settings_fd, sizeof(struct settings)) == -1){
        close(settings_fd);
        die("ftruncate");
    }

    struct settings *settings = mmap(NULL,
                                    sizeof(struct settings),
                                    PROT_READ | PROT_WRITE,
                                    MAP_SHARED,
                                    settings_fd,
                                    0);
    close(settings_fd);

    if(settings == MAP_FAILED){
        die("mmap");
    }

    settings->probability = p;
    settings->max_attempts = n;


    printf("start: ENC1, CHAN and ENC2 are running (p = %.3f, n = %d)\n",p,n);
    printf("start: run ./proc 1 and ./proc 2 in two other terminals\n");
    fflush(stdout); //flush before fork, otherwise the children get a copy of the buffer

    pid_t children[3];

    for(int i = 0; i < 3; i++){
        pid_t pid = fork();

        //check if child was made successfully
        if(pid < 0){
            die("fork");
        }

        if(pid == 0){
            switch(i){
                case 0:
                    run_enc1(edges);
                    _exit(0);
                case 1:
                    run_chan(edges,p);
                    _exit(0);
                case 2:
                    run_enc2(edges);
                    _exit(0);
            }
            _exit(1);
        }
        children[i] = pid;
    }




    // now we wait for the children
    //they end when TERM has passed through both of their threads
    for(int i = 0; i < 3; i++){
        if(waitpid(children[i],NULL,0) < 0){
            die("waitpid");
        }
    }


    //ολα τα παιδια τελειωσαν, οποτε αποδεσμευουμε τις δομες IPC
    //we use perror and not die, so that if one fails we still try to free the rest
    for(int i = 0; i < NUM_EDGES; i++){
        if(destroy_mailbox(&edges[i]->left) == -1 || destroy_mailbox(&edges[i]->right) == -1){
            perror("sem_destroy");
        }

        if(munmap(edges[i],sizeof(struct edge)) == -1){
            perror("munmap");
        }

        get_shm_name(name,sizeof(name),edge_names[i]);
        if(shm_unlink(name) == -1){
            perror("shm_unlink");
        }
    }

    if(munmap(settings,sizeof(struct settings)) == -1){
        perror("munmap");
    }

    get_shm_name(name,sizeof(name),SETTINGS_NAME);
    if(shm_unlink(name) == -1){
        perror("shm_unlink");
    }

    printf("start: all processes ended, IPC structures released\n");

    return 0;
}

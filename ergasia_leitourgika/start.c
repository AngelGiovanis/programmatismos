#include <stdio.h>
#include <stdlib.h> 
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include "include/errexit.h"
#include "include/shm_common.h"
#include <sys/mman.h>
#include <semaphore.h>
#include <fcntl.h>
#include "functionality.h"
//we essentially run the threads that are goin to be looping for the enc1  


int main(int argc,char * argv[]){

    //check if program called correctly and initialize input 
    if(argc != 5){
        printf("function must be called like: ./start -p <possibility> -n <tries>");
        return 1;
    }
    
    float p = atof(argv[2]); //number between [0,1] , will be used for interpreting noise 
    int n = atoi(argv[4]); //num of retries 

    if(p < 0.0 || p > 1.0){
        fprintf(stderr,"p should be between [0,1]\n");
        return 1;
    }

    if(n <= 0){
        fprintf(stderr,"n should be bigger than zero!\n");
        return 1;
    }


    char * edge_names[] = {"/p1_enc1","/enc1_chan","/chan_enc2","/enc2_p2"}; //ονοματα mailboxes
    struct edge* edges[4]; //πινακας που ουσιαστικα κραταει τα edges 
    for(int i = 0; i < 4; i ++){

        //create the shared memory
        int fd = shm_open(edge_names[i], O_CREAT | O_RDWR, 0600);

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
    for(int i = 0; i < 3; i++){
        if(waitpid(children[i],NULL,0) < 0){
            die("waitpid");
        }
    }



    return 0;
}

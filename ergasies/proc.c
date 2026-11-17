#include <stdio.h>
#include <stdlib.h> 
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include "errexit.h"
#include <sys/mman.h>
#include <string.h>

int main(int argc, char *argv[]){

    if (argc < 2 || (strcmp(argv[1],"1") != 0 && strcmp(argv[1], "2") != 0)){ //make sure program is called correctly 
        printf("program should be called as ./proc 1 || ./proc 2\n");
        return 1;
    }

    int parameter = atoi(argv[1]);
    if(parameter == 1){
        //code for initializing process 1
    }
    else{
        //code for initializing process 2 
    }
    return 0;
}
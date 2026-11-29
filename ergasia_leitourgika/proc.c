#include <stdio.h>
#include <stdlib.h> 
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include "errexit.h"
#include <sys/mman.h>
#include <string.h>
#include "thread_functions.h"

int main(int argc, char *argv[]){

    // if (argc < 2 || (strcmp(argv[1],"1") != 0 && strcmp(argv[1], "2") != 0)){ //make sure program is called correctly 
    //     printf("program should be called as ./proc 1 || ./proc 2\n");
    //     return 1;
    // }

    int parameter = atoi(argv[1]);
    int tries = atoi(argv[2]);

    const char *edge_names[] = {
        "/p1_enc1",
        "/enc1_chan",
        "/chan_enc2",
        "/enc2_p2"
    };

    struct edge *edges[4];

    for (int i = 0; i < 4; i++) {
        int fd = shm_open(edge_names[i], O_RDWR, 0600);

        if (fd < 0) {
            die("shm_open");
        }

        edges[i] = mmap(NULL,
                        sizeof(struct edge),
                        PROT_READ | PROT_WRITE,
                        MAP_SHARED,
                        fd,
                        0);

        close(fd);

        if (edges[i] == MAP_FAILED) {
            die("mmap");
        }
    }

    if (parameter == 1) {
        run_p1(edges, tries);
    } else {
        run_p2(edges, tries);
    }

    for (int i = 0; i < 4; i++) {
        if (munmap(edges[i], sizeof(struct edge)) == -1) {
            die("munmap");
        }
    }

    return 0;
}
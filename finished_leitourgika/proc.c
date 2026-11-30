#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include "include/errexit.h"
#include <sys/mman.h>
#include <string.h>
#include "include/functionality.h"
#include "include/thread_functions.h"

int main(int argc, char *argv[]){

    if (argc != 2 || (strcmp(argv[1],"1") != 0 && strcmp(argv[1], "2") != 0)){ //make sure program is called correctly
        fprintf(stderr,"program should be called as ./proc 1 || ./proc 2\n");
        return 1;
    }

    int parameter = atoi(argv[1]);

    const char *edge_names[] = {
        "/p1_enc1",
        "/enc1_chan",
        "/chan_enc2",
        "/enc2_p2"
    };

    struct edge *edges[NUM_EDGES];
    char name[64];

    for (int i = 0; i < NUM_EDGES; i++) {
        get_shm_name(name,sizeof(name),edge_names[i]);
        int fd = shm_open(name, O_RDWR, 0600);

        if (fd < 0) {
            //the shared memories are created by ./start
            die("shm_open (is ./start running?)");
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

    //το n δινεται μονο στο ./start, οποτε το διαβαζουμε απο το settings shared memory
    get_shm_name(name,sizeof(name),SETTINGS_NAME);
    int settings_fd = shm_open(name, O_RDONLY, 0600);
    if(settings_fd < 0){
        die("shm_open (is ./start running?)");
    }

    struct settings *settings = mmap(NULL,
                                    sizeof(struct settings),
                                    PROT_READ,
                                    MAP_SHARED,
                                    settings_fd,
                                    0);
    close(settings_fd);

    if(settings == MAP_FAILED){
        die("mmap");
    }

    int tries = settings->max_attempts;

    if(munmap(settings,sizeof(struct settings)) == -1){
        die("munmap");
    }

    run_proc(edges, parameter, tries);

    for (int i = 0; i < NUM_EDGES; i++) {
        if (munmap(edges[i], sizeof(struct edge)) == -1) {
            die("munmap");
        }
    }

    return 0;
}

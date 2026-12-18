#ifndef THREAD_FUNCTIONS
#define THREAD_FUNCTIONS

#include "shm_common.h"

void *enc2_incoming(void *argument);

void*enc2_outgoing(void *argument);

void *enc1_incoming(void *argument);

void* chan_to_enc1(void *argument);

void* chan_to_enc2(void *argument);

void*enc1_outgoing(void *argument);

void *proc_sender(void *argument);
void *proc_receiver(void *argument);

void run_enc1(struct edge ** edges);
void run_enc2(struct edge ** edges);
void run_chan(struct edge **edges, double probability);

//process_id is 1 for p1 and 2 for p2, n is the max number of sends for each message
void run_proc(struct edge** edges,int process_id,int n);


#endif

#ifndef THREAD_FUNCTIONS
#define THREAD_FUNCTIONS

#include "shm_common.h"

int append_checksum(struct message *message);

void *enc2_incoming(void *argument);

void*enc2_outgoing(void *argument);

void *enc1_incoming(void *argument);

void* chan_to_enc1(void *argument);

void* chan_to_enc2(void *argument);

void*enc1_outgoing(void *argument);

void run_enc1(struct edge ** edges);
void run_enc2(struct edge ** edges);
void run_chan(struct edge **edges, double propability);

void run_p1(struct edge** edges,int n);
void run_p2(struct edge** edges,int n);


#endif
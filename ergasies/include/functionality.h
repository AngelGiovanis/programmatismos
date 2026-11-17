#include <sys/types.h>
#include <semaphore.h>
#include "shm_common.h"
#include <string.h>
#include <stdio.h>
#include <stdint.h>

#ifndef FUNCTIONALITY_H
#define FUNCTIONALITY_H

//*---------BASIC FUNCTIONS-------------//
//takes a pointer message and fills the function with all the data!
struct message* create_message(struct message* m,enum message_type type,char * data);


//*-___-_-__---_SEND & READ_--_--__---_--//
//takes the message and puts it in the mailbox where we want to send it 
int mailbox_send(struct mail* mailbox,struct message* m);

//checks sems and then reads the data
int mailbox_read(struct mail* mailbox,struct message* message);

//*--------------INITIALIZATION FUNCTIONS-------------//
//initializes mailbox with all the values(memory is allocated and mapped in ./start)
int initialize_mailbox(struct mail* mail);

int initialize_message_sent_struct(struct message_sent* sent,struct message* message);

int verify_checksum(const struct message *message);

uint32_t hash_data(const char *data, size_t length);

void corrupt_message(struct message* message , size_t length,int p);


/*
⠀⠀⠀⠀⠀⠀⠀⣀⡤⠴⠒⠛⠉⠉⠉⣉⡉⠩⡉⠩⣉⡙⠒⠲⠤⣤⣀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⣀⡴⠛⣡⠔⠊⠁⠀⣠⠔⠋⢁⠔⠁⠈⢢⠀⠈⠑⠢⣄⡀⠉⠓⢦⡀⠀⠀⠀
⠀⠀⢀⡾⠋⡴⠋⠀⠀⢀⡴⠊⠀⠀⣠⠋⠀⠀⠀⠀⢣⠀⠀⠀⠀⠉⠲⣄⠀⠙⢦⠀⠀
⠀⢠⠟⢀⠎⠀⠀⠀⣠⠊⠀⠀⠀⣰⠃⠀⠀⠀⠀⠀⠈⡇⠀⠀⠀⠀⠀⠈⠳⣄⠈⢧⠀
⠀⡟⢠⠏⠀⠀⠀⡼⠁⠀⠀⠀⢰⠃⠀⠀⠀⠀⠀⠀⠀⢸⠀⠀⠀⠀⠀⠀⠀⠈⠆⠸⡇
⢸⠃⡞⠀⠀⠀⣸⠁⠀⠀⠀⠀⡏⠀⠀⠀⠀⠀⠀⠀⠀⠈⠀⠀⠀⠀⠀⠀⠀⠀⢸⠀⡇
⣾⢠⡇⠀⠀⢠⡇⠀⠀⠀⠀⠀⠃⠀⢠⣴⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⣶⡶⠲⡾⠿⠃
⣿⠸⠇⠀⠀⠀⠃⠀⠀⠀⠀⠀⠀⠀⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⠞⠁⠀⠀
⠙⠓⠒⠒⠒⠒⠶⣖⡒⠒⠒⠒⠒⢺⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠐⠤⠉⠛⠲⠦⡄⠘⣿⣿⣿⣿⣿⣿⣿⡿⣿⣿⣿⣿⣿⣿⣿⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠐⡆⣷⠀⠉⠉⠛⠛⠉⠉⠙⡇⠀⠙⢯⡉⠉⠉⠁⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣠⡼⠀⠀⠀⠀⠀⠀⠀⠀⡇⠀⠀⠀⠻⡄⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⣤⠞⠉⠁⢀⣀⣠⠤⠤⠄⠒⠒⢲⠇⠀⠀⠀⠀⢻⠳⡄⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⣾⠁⢰⠖⠚⠉⠀⢀⣀⣠⣤⠤⠤⣼⠀⠀⠀⠀⠀⢸⠀⣿⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⡸⣧⣈⣠⠤⠖⢺⡋⠀⢠⠇⠀⠀⡏⠀⠀⠀⠀⠀⢸⠟⠁⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⡇⠀⡞⠀⠀⠀⣧⠀⠀⠀⠀⢀⡼⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⡇⢀⡇⡄⠀⠐⠘⠦⣀⣀⡤⠞⠁⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⣀⣇⣸⣃⠅⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢠⡟⢹⣿⣿⡟⢷⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⡟⠀⢘⠉⠋⠠⡼⡆⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣸⠁⠀⢸⠀⠀⠈⡇⣇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⢀⡇⠀⠀⡟⠀⠀⠀⡇⢻⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⠁⠀⠀⡇⠀⠀⠀⢧⠘⣇⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
⠀⠀⠀⠀⠀⠀⠀⠀⠀⢸⠀⠀⢸⠇⠀⠀⠀⢸⠀⢹⡀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀
*/

#endif
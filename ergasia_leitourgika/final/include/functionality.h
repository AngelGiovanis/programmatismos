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
//data can be NULL for messages without text (TERM, ACK, NACK)
int create_message(struct message* m,enum message_type type,const char * data);


//*-___-_-__---_SEND & READ_--_--__---_--//
//takes the message and puts it in the mailbox where we want to send it
int mailbox_send(struct mail* mailbox,struct message* m);

//checks sems and then reads the data
int mailbox_read(struct mail* mailbox,struct message* message);

//*--------------INITIALIZATION FUNCTIONS-------------//
//initializes mailbox with all the values(memory is allocated and mapped in ./start)
int initialize_mailbox(struct mail* mail);

//destroys the semaphores of the mailbox (called by ./start at the end)
int destroy_mailbox(struct mail* mail);

//makes the name of a shared memory unique for our user (e.g. /p1_enc1 -> /p1_enc1_1000)
void get_shm_name(char *name, size_t size, const char *base);

//*--------------CHECKSUM FUNCTIONS-------------//
uint32_t hash_data(const char *data, size_t length);

//adds |checksum at the end of the text
int append_checksum(struct message *message);

//returns 1 if the checksum is correct, 0 if it is wrong, -1 if the message is broken
int verify_checksum(const struct message *message);

//removes the |checksum from the end so only the text is left
void remove_checksum(struct message *message);

void corrupt_message(struct message* message , size_t length,double p);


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
fw
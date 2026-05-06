#ifndef LIST_H
#define LIST_H

#include <pthread.h>

extern pthread_mutex_t mutex;
extern pthread_mutex_t rw_lock;
extern int numReaders;

typedef struct Node {
    void *data;
    struct Node *next;
} Node;

typedef struct User {
    int socket;
    char username[64];
    Node *rooms;
    Node *dms;
} User;

typedef struct Room {
    char name[64];
    Node *users;
} Room;

extern Node *all_users;
extern Node *all_rooms;

void reader_lock();
void reader_unlock();
void writer_lock();
void writer_unlock();

void list_add(Node **head, void *data);
void list_remove(Node **head, void *data);
void free_list_nodes(Node **head); // New helper to prevent leaks

User* create_user(int socket);
Room* get_or_create_room(const char *name);
User* find_user_by_name(const char *name);

// New cleanup helpers for bi-directional consistency
void remove_user_from_room(User *u, Room *r);
void cleanup_user_fully(User *u);

#endif
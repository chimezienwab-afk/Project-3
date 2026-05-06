#include "list.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t rw_lock = PTHREAD_MUTEX_INITIALIZER;
int numReaders = 0;

Node *all_users = NULL;
Node *all_rooms = NULL;

void reader_lock() {
    pthread_mutex_lock(&mutex);
    numReaders++;
    if (numReaders == 1) pthread_mutex_lock(&rw_lock);
    pthread_mutex_unlock(&mutex);
}

void reader_unlock() {
    pthread_mutex_lock(&mutex);
    numReaders--;
    if (numReaders == 0) pthread_mutex_unlock(&rw_lock);
    pthread_mutex_unlock(&mutex);
}

void writer_lock() {
    pthread_mutex_lock(&rw_lock);
}

void writer_unlock() {
    pthread_mutex_unlock(&rw_lock);
}

void list_add(Node **head, void *data) {
    Node *new_node = (Node *)malloc(sizeof(Node));
    if (!new_node) { perror("malloc failed"); exit(1); }
    new_node->data = data;
    new_node->next = *head;
    *head = new_node;
}

void list_remove(Node **head, void *data) {
    Node *curr = *head;
    Node *prev = NULL;
    while (curr != NULL) {
        if (curr->data == data) {
            if (prev == NULL) *head = curr->next;
            else prev->next = curr->next;
            free(curr);
            return;
        }
        prev = curr;
        curr = curr->next;
    }
}

// Safely frees the nodes of a list (not the data they point to)
void free_list_nodes(Node **head) {
    Node *curr = *head;
    while (curr != NULL) {
        Node *temp = curr;
        curr = curr->next;
        free(temp);
    }
    *head = NULL;
}

User* create_user(int socket) {
    User *u = (User *)malloc(sizeof(User));
    if (!u) { perror("malloc failed"); exit(1); }
    u->socket = socket;
    sprintf(u->username, "guest%d", socket);
    u->rooms = NULL;
    u->dms = NULL;
    return u;
}

Room* get_or_create_room(const char *name) {
    Node *curr = all_rooms;
    while (curr) {
        Room *r = (Room *)curr->data;
        if (strcmp(r->name, name) == 0) return r;
        curr = curr->next;
    }
    Room *new_room = (Room *)malloc(sizeof(Room));
    if (!new_room) { perror("malloc failed"); exit(1); }
    strcpy(new_room->name, name);
    new_room->users = NULL;
    list_add(&all_rooms, new_room);
    return new_room;
}

User* find_user_by_name(const char *name) {
    Node *curr = all_users;
    while (curr) {
        User *u = (User *)curr->data;
        if (strcmp(u->username, name) == 0) return u;
        curr = curr->next;
    }
    return NULL;
}

// Bi-directional removal: Removes user from room, room from user, and deletes empty rooms
void remove_user_from_room(User *u, Room *r) {
    list_remove(&(r->users), u);
    list_remove(&(u->rooms), r);
    
    // Proactively clean up empty rooms (except the Lobby)
    if (r->users == NULL && strcmp(r->name, "Lobby") != 0) {
        list_remove(&all_rooms, r);
        free(r);
    }
}

// Full cleanup to prevent dangling pointers when a user disconnects
void cleanup_user_fully(User *u) {
    // 1. Remove user from all their rooms
    while (u->rooms != NULL) {
        Room *r = (Room *)u->rooms->data;
        remove_user_from_room(u, r);
    }
    
    // 2. Remove this user from everyone else's DM lists to prevent dangling pointers
    Node *curr_user_node = all_users;
    while (curr_user_node) {
        User *other = (User *)curr_user_node->data;
        if (other != u) {
            list_remove(&(other->dms), u);
        }
        curr_user_node = curr_user_node->next;
    }

    // 3. Free own lists and struct
    free_list_nodes(&(u->dms));
    list_remove(&all_users, u);
    free(u);
}
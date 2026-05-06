#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include "list.h"

void broadcast_message(User *sender, char *message) {
    reader_lock();
    Node *room_node = sender->rooms;
    while (room_node) {
        Room *r = (Room *)room_node->data;
        Node *user_node = r->users;
        while (user_node) {
            User *target = (User *)user_node->data;
            if (target->socket != sender->socket) {
                send(target->socket, message, strlen(message), 0);
            }
            user_node = user_node->next;
        }
        room_node = room_node->next;
    }
    
    Node *dm_node = sender->dms;
    while (dm_node) {
        User *target = (User *)dm_node->data;
        send(target->socket, message, strlen(message), 0);
        dm_node = dm_node->next;
    }
    reader_unlock();
}

void *handle_client(void *arg) {
    int sock = *(int *)arg;
    free(arg);
    char buffer[2048], cmd[64], prm[64];

    writer_lock();
    User *me = create_user(sock);
    list_add(&all_users, me);
    Room *lobby = get_or_create_room("Lobby");
    list_add(&(me->rooms), lobby);
    list_add(&(lobby->users), me);
    writer_unlock();

    char welcome[128];
    sprintf(welcome, "Welcome! You are logged in as %s.\n", me->username);
    send(sock, welcome, strlen(welcome), 0);

    while (1) {
        memset(buffer, 0, sizeof(buffer));
        int read_size = recv(sock, buffer, sizeof(buffer) - 1, 0);
        if (read_size <= 0) break;

        memset(cmd, 0, sizeof(cmd));
        memset(prm, 0, sizeof(prm));
        sscanf(buffer, "%s %s", cmd, prm);

        if (strcmp(cmd, "login") == 0) {
            writer_lock();
            strcpy(me->username, prm);
            writer_unlock();
            send(sock, "Username updated.\n", 18, 0);
        } 
        else if (strcmp(cmd, "create") == 0) {
            writer_lock();
            get_or_create_room(prm);
            writer_unlock();
            send(sock, "Room created/verified.\n", 23, 0);
        } 
        else if (strcmp(cmd, "join") == 0) {
            writer_lock();
            Room *r = get_or_create_room(prm);
            // Check if already in room
            Node *curr = me->rooms;
            int in_room = 0;
            while(curr) {
                if(curr->data == r) { in_room = 1; break; }
                curr = curr->next;
            }
            if (!in_room) {
                list_add(&(me->rooms), r);
                list_add(&(r->users), me);
                send(sock, "Joined room.\n", 13, 0);
            } else {
                send(sock, "Already in room.\n", 17, 0);
            }
            writer_unlock();
        } 
        else if (strcmp(cmd, "leave") == 0) {
            writer_lock();
            Node *curr = all_rooms;
            Room *target_room = NULL;
            while (curr) {
                Room *r = (Room *)curr->data;
                if (strcmp(r->name, prm) == 0) { target_room = r; break; }
                curr = curr->next;
            }
            if (target_room) {
                remove_user_from_room(me, target_room);
                send(sock, "Left room.\n", 11, 0);
            } else {
                send(sock, "Room not found.\n", 16, 0);
            }
            writer_unlock();
        } 
        else if (strcmp(cmd, "users") == 0) {
            reader_lock();
            Node *curr = all_users;
            char msg[2048] = "Connected users:\n";
            while (curr) {
                User *u = (User *)curr->data;
                strcat(msg, "- ");
                strcat(msg, u->username);
                strcat(msg, "\n");
                curr = curr->next;
            }
            send(sock, msg, strlen(msg), 0);
            reader_unlock();
        } 
        else if (strcmp(cmd, "rooms") == 0) { // IMPLEMENTED MISSING COMMAND
            reader_lock();
            Node *curr = all_rooms;
            char msg[2048] = "Available rooms:\n";
            while (curr) {
                Room *r = (Room *)curr->data;
                strcat(msg, "- ");
                strcat(msg, r->name);
                strcat(msg, "\n");
                curr = curr->next;
            }
            send(sock, msg, strlen(msg), 0);
            reader_unlock();
        }
        else if (strcmp(cmd, "connect") == 0) {
            writer_lock();
            User *target = find_user_by_name(prm);
            if (target && target != me) {
                list_add(&(me->dms), target);
                send(sock, "DM connected.\n", 14, 0);
            } else {
                send(sock, "User not found or invalid.\n", 27, 0);
            }
            writer_unlock();
        } 
        else if (strcmp(cmd, "disconnect") == 0) { // IMPLEMENTED MISSING COMMAND
            writer_lock();
            User *target = find_user_by_name(prm);
            if (target) {
                list_remove(&(me->dms), target);
                send(sock, "DM disconnected.\n", 17, 0);
            } else {
                send(sock, "User not found.\n", 16, 0);
            }
            writer_unlock();
        }
        else if (strcmp(cmd, "exit") == 0 || strcmp(cmd, "logout") == 0) {
            break; 
        } 
        else {
            char chat_msg[2048];
            sprintf(chat_msg, "[%s]: %s", me->username, buffer);
            broadcast_message(me, chat_msg);
        }
    }

    writer_lock();
    cleanup_user_fully(me); // Safely handles all memory and dangling pointer removals
    close(sock);
    writer_unlock();
    
    return NULL;
}
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include "list.h"
#include "server.h"

#define PORT 8888

void *handle_client(void *client_socket);

void sigintHandler(int sig_num) {
    printf("\n[!] Shutting down server gracefully...\n");
    writer_lock();
    
    // Free all users and their sockets
    Node *curr_user = all_users;
    while (curr_user) {
        User *u = (User *)curr_user->data;
        char *msg = "\n[Server] The server is shutting down...\n";
        send(u->socket, msg, strlen(msg), 0);
        close(u->socket);
        
        free_list_nodes(&(u->rooms));
        free_list_nodes(&(u->dms));
        free(u);
        
        Node *temp = curr_user;
        curr_user = curr_user->next;
        free(temp);
    }
    all_users = NULL;

    // Free all rooms
    Node *curr_room = all_rooms;
    while (curr_room) {
        Room *r = (Room *)curr_room->data;
        free_list_nodes(&(r->users));
        free(r);
        
        Node *temp = curr_room;
        curr_room = curr_room->next;
        free(temp);
    }
    all_rooms = NULL;
    
    writer_unlock();
    printf("Cleanup complete. Goodbye!\n");
    exit(0);
}

int main() {
    int server_sock, client_sock;
    struct sockaddr_in server, client;
    socklen_t client_len = sizeof(struct sockaddr_in);

    signal(SIGINT, sigintHandler);

    writer_lock();
    get_or_create_room("Lobby");
    writer_unlock();

    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }
    
    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    server.sin_family = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY;
    server.sin_port = htons(PORT);

    if (bind(server_sock, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }
    
    if (listen(server_sock, 10) < 0) {
        perror("Listen failed");
        exit(EXIT_FAILURE);
    }
    
    printf("Server listening on port %d...\n", PORT);

    while ((client_sock = accept(server_sock, (struct sockaddr *)&client, &client_len))) {
        if (client_sock < 0) {
            perror("Accept failed");
            continue;
        }
        
        printf("Connection accepted. Socket fd: %d\n", client_sock);
        
        pthread_t client_thread;
        int *new_sock = malloc(sizeof(int));
        if (!new_sock) {
            perror("Memory allocation failed for new socket");
            close(client_sock);
            continue;
        }
        *new_sock = client_sock;
        
        if (pthread_create(&client_thread, NULL, handle_client, (void *)new_sock) != 0) {
            perror("Thread creation failed");
            free(new_sock);
            close(client_sock);
        }
        pthread_detach(client_thread);
    }

    return 0;
}
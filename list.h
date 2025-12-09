#ifndef LIST_H
#define LIST_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

/*************** USER LIST ****************/

// Represents a connected user.
struct node {
    char username[30];
    int socket;           // socket descriptor
    struct node *next;    // next user in global list
};

// Insert user at head; returns new head
struct node* insertFirstU(struct node *head, int socket, const char *username);

// Find a user by username
struct node* findU(struct node *head, const char *username);

// Find a user by socket
struct node* findBySocket(struct node *head, int socket);

// Remove a user from the global list (by pointer); returns new head
struct node* removeUser(struct node *head, struct node *u);


/*************** ROOM LIST ****************/

struct room_member {
    struct node *user;
    struct room_member *next;
};

struct room {
    char name[30];
    struct room *next;           // next room in global list
    struct room_member *members; // linked list of members
};

// Insert room at head; returns new head
struct room* insertFirstR(struct room *head, const char *roomname);

// Find room by name
struct room* findR(struct room *head, const char *roomname);

// Add user to a room (0 on success, -1 on error/exists)
int addUserToRoom(struct room *r, struct node *u);

// Remove user from a room (0 on success, -1 on not found)
int removeUserFromRoom(struct room *r, struct node *u);

// Remove user from ALL rooms (called on logout)
void removeUserFromAllRooms(struct room *room_head, struct node *u);


/*************** DM (DIRECT MESSAGE) LIST ****************/

struct dm {
    struct node *u1;
    struct node *u2;
    struct dm *next;
};

// Add a DM connection between two users (order doesn’t matter); returns new head
struct dm* addDM(struct dm *head, struct node *a, struct node *b);

// Remove a DM connection between two users; returns new head
struct dm* removeDM(struct dm *head, struct node *a, struct node *b);

// Check if two users are directly connected (returns true/false)
bool isDMConnected(struct dm *head, struct node *a, struct node *b);
//Remove all DM connections involving user u
void removeUserFromAllDMs(struct dm **head, struct node *u);


/*************** LISTING HELPERS ****************/

// Write list of all users to a socket
void listAllUsers(struct node *user_head, int sock);

// Write list of all rooms to a socket
void listAllRooms(struct room *room_head, int sock);

// Optional: list all users in one room
void listUsersInRoom(struct room *r, int sock);

#endif // LIST_H

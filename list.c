#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <sys/socket.h>   // for send()
#include "list.h"

/**************** USER LIST IMPLEMENTATION ****************/

// insert user at the first location
struct node* insertFirstU(struct node *head, int socket, const char *username) {
    // prevent duplicates by username
    if (findU(head, username) == NULL) {
        struct node *link = (struct node *)malloc(sizeof(struct node));
        if (!link) {
            perror("malloc");
            return head;
        }

        link->socket = socket;
        strncpy(link->username, username, sizeof(link->username) - 1);
        link->username[sizeof(link->username) - 1] = '\0';

        // point it to old first node
        link->next = head;

        // new head
        head = link;
    } else {
        // optional debug
        // printf("Duplicate user: %s\n", username);
    }
    return head;
}

// find a user with given username
struct node* findU(struct node *head, const char *username) {
    struct node *current = head;

    while (current != NULL) {
        if (strcmp(current->username, username) == 0) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}

// find a user by socket
struct node* findBySocket(struct node *head, int socket) {
    struct node *current = head;

    while (current != NULL) {
        if (current->socket == socket) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}

// remove a user from the global list; returns new head
struct node* removeUser(struct node *head, struct node *u) {
    if (head == NULL || u == NULL) return head;

    if (head == u) {
        struct node *tmp = head->next;
        free(head);
        return tmp;
    }

    struct node *prev = head;
    struct node *cur = head->next;

    while (cur != NULL) {
        if (cur == u) {
            prev->next = cur->next;
            free(cur);
            break;
        }
        prev = cur;
        cur = cur->next;
    }

    return head;
}

/**************** ROOM LIST IMPLEMENTATION ****************/

struct room* insertFirstR(struct room *head, const char *roomname) {
    // prevent duplicates
    if (findR(head, roomname) != NULL) {
        return head;
    }

    struct room *r = (struct room *)malloc(sizeof(struct room));
    if (!r) {
        perror("malloc");
        return head;
    }

    strncpy(r->name, roomname, sizeof(r->name) - 1);
    r->name[sizeof(r->name) - 1] = '\0';
    r->members = NULL;
    r->next = head;

    return r;
}

struct room* findR(struct room *head, const char *roomname) {
    struct room *current = head;
    while (current != NULL) {
        if (strcmp(current->name, roomname) == 0) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}

int addUserToRoom(struct room *r, struct node *u) {
    if (!r || !u) return -1;

    // check if already a member
    struct room_member *m = r->members;
    while (m != NULL) {
        if (m->user == u) {
            return -1;  // already in room
        }
        m = m->next;
    }

    struct room_member *newm = (struct room_member *)malloc(sizeof(struct room_member));
    if (!newm) {
        perror("malloc");
        return -1;
    }
    newm->user = u;
    newm->next = r->members;
    r->members = newm;
    return 0;
}

int removeUserFromRoom(struct room *r, struct node *u) {
    if (!r || !u) return -1;

    struct room_member *cur = r->members;
    struct room_member *prev = NULL;

    while (cur != NULL) {
        if (cur->user == u) {
            if (prev == NULL) {
                r->members = cur->next;
            } else {
                prev->next = cur->next;
            }
            free(cur);
            return 0;
        }
        prev = cur;
        cur = cur->next;
    }

    return -1;  // not found
}

void removeUserFromAllRooms(struct room *room_head, struct node *u) {
    struct room *r = room_head;
    while (r != NULL) {
        removeUserFromRoom(r, u);
        r = r->next;
    }
}

/**************** DM LIST IMPLEMENTATION ****************/

static bool dm_match(struct dm *d, struct node *a, struct node *b) {
    if (!d || !a || !b) return false;
    return ((d->u1 == a && d->u2 == b) || (d->u1 == b && d->u2 == a));
}

struct dm* addDM(struct dm *head, struct node *a, struct node *b) {
    if (!a || !b) return head;

    // prevent duplicates
    struct dm *cur = head;
    while (cur != NULL) {
        if (dm_match(cur, a, b)) {
            return head; // already exists
        }
        cur = cur->next;
    }

    struct dm *link = (struct dm *)malloc(sizeof(struct dm));
    if (!link) {
        perror("malloc");
        return head;
    }
    link->u1 = a;
    link->u2 = b;
    link->next = head;
    return link;
}

struct dm* removeDM(struct dm *head, struct node *a, struct node *b) {
    if (!head || !a || !b) return head;

    struct dm *cur = head;
    struct dm *prev = NULL;

    while (cur != NULL) {
        if (dm_match(cur, a, b)) {
            if (prev == NULL) {
                head = cur->next;
            } else {
                prev->next = cur->next;
            }
            free(cur);
            break;
        }
        prev = cur;
        cur = cur->next;
    }
    return head;
}

bool isDMConnected(struct dm *head, struct node *a, struct node *b) {
    struct dm *cur = head;
    while (cur != NULL) {
        if (dm_match(cur, a, b)) {
            return true;
        }
        cur = cur->next;
    }
    return false;
}
void removeUserFromAllDMs(struct dm **head, struct node *u) {
  if (!head || !*head || !u) return;

  struct dm *cur = *head;
  struct dm *prev = NULL;

  while (cur !=NULL) {
    if (cur->u1 == u || cur ->u2 == u) {
      struct dm *todel = cur;
      if (prev == NULL) {
        *head = cur->next;
        cur = *head;
      }else {
        prev->next = cur->next;
        cur = cur->next;
      }
      free(todel);
    }else {
      prev = cur;
      cur = cur->next;
    }
  }
}
/**************** LISTING HELPERS ****************/

void listAllUsers(struct node *user_head, int sock) {
    char line[128];
    struct node *cur = user_head;
    while (cur != NULL) {
        int n = snprintf(line, sizeof(line), "%s\n", cur->username);
        if (n > 0) {
            send(sock, line, (size_t)n, 0);
        }
        cur = cur->next;
    }
}

void listAllRooms(struct room *room_head, int sock) {
    char line[256];
    struct room *cur = room_head;
    while (cur != NULL) {
        int n = snprintf(line, sizeof(line), "%s\n", cur->name);
        if (n > 0) {
            send(sock, line, (size_t)n, 0);
        }
        cur = cur->next;
    }
}

void listUsersInRoom(struct room *r, int sock) {
    if (!r) return;
    char line[128];
    struct room_member *m = r->members;
    while (m != NULL) {
        if (m->user) {
            int n = snprintf(line, sizeof(line), "%s\n", m->user->username);
            if (n > 0) {
                send(sock, line, (size_t)n, 0);
            }
        }
        m = m->next;
    }
}
  
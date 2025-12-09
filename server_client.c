#include "server.h"

// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE
extern int numReaders;
extern pthread_mutex_t rw_lock;
extern pthread_mutex_t mutex;

extern struct node *head;        // global user list
extern struct room *room_head;   // global room list
extern struct dm   *dm_head;     // global DM list

extern char const *server_MOTD;

/*
 *Main thread for each client.  Receives all messages
 *and passes the data off to the correct function.  Receives
 *a pointer to the file descriptor for the socket the thread
 *should listen on
 */

char *trimwhitespace(char *str) {
  char *end;

  // Trim leading space
  while (isspace((unsigned char)*str)) str++;

  if (*str == 0)  // All spaces?
    return str;

  // Trim trailing space
  end = str + strlen(str) - 1;
  while (end > str && isspace((unsigned char)*end)) end--;

  // Write new null terminator character
  end[1] = '\0';

  return str;
}

/************ reader/writer helpers ************/

static void start_read() {
  pthread_mutex_lock(&mutex);
  numReaders++;
  if (numReaders == 1) {
    pthread_mutex_lock(&rw_lock);   // first reader locks writers out
  }
  pthread_mutex_unlock(&mutex);
}

static void end_read() {
  pthread_mutex_lock(&mutex);
  numReaders--;
  if (numReaders == 0) {
    pthread_mutex_unlock(&rw_lock); // last reader unlocks writers
  }
  pthread_mutex_unlock(&mutex);
}

static void start_write() {
  pthread_mutex_lock(&rw_lock);     // exclusive access
}

static void end_write() {
  pthread_mutex_unlock(&rw_lock);
}

/************ room/DM helpers ************/

// return 1 if a and b share at least one room, 0 otherwise
static int shareRoom(struct room *rhead, struct node *a, struct node *b) {
  struct room *r = rhead;
  while (r != NULL) {
    int hasA = 0, hasB = 0;
    struct room_member *m = r->members;
    while (m != NULL) {
      if (m->user == a) hasA = 1;
      if (m->user == b) hasB = 1;
      m = m->next;
    }
    if (hasA && hasB) {
      return 1;
    }
    r = r->next;
  }
  return 0;
}

// decide if receiver should get a message from sender
static int shouldDeliver(struct node *sender, struct node *receiver) {
  if (shareRoom(room_head, sender, receiver)) return 1;
  if (isDMConnected(dm_head, sender, receiver)) return 1;
  return 0;
}

/************ main client thread ************/

void *client_receive(void *ptr) {
   int client = *(int *) ptr;  // socket
  
   int received, i;
   char buffer[MAXBUFF], sbuffer[MAXBUFF];  // data buffer
   char tmpbuf[MAXBUFF];                    // temp buffer
   char cmd[MAXBUFF], username[20];
   char *arguments[80];

   struct node *currentUser;
    
   send(client, server_MOTD, strlen(server_MOTD), 0); // Send Welcome Message of the Day.

   // Creating the guest user name
   sprintf(username, "guest%d", client);

   // Add user to global user list and Lobby
   start_write();
   head = insertFirstU(head, client, username);

   struct node *thisUser = findBySocket(head, client);
   struct room *lobby    = findR(room_head, DEFAULT_ROOM);
   if (thisUser != NULL && lobby != NULL) {
     addUserToRoom(lobby, thisUser);
   }
   end_write();

   while (1) {
       
      if ((received = read(client, buffer, MAXBUFF)) > 0) {
      
            buffer[received] = '\0'; 
            strcpy(cmd, buffer);  
            strcpy(sbuffer, buffer);
         
            /////////////////////////////////////////////////////
            // we got some data from a client

            // 1. Tokenize the input in buf (split it on whitespace)

            // get the first token 
            arguments[0] = strtok(cmd, delimiters);

            // walk through other tokens 
            i = 0;
            while (arguments[i] != NULL) {
               arguments[++i] = strtok(NULL, delimiters);
               if (arguments[i-1] != NULL) {
                 strcpy(arguments[i-1], trimwhitespace(arguments[i-1]));
               }
            }

            if (arguments[0] == NULL) {
               // empty line, just re-print prompt
               sprintf(buffer, "chat>");
               send(client, buffer, strlen(buffer), 0);
               memset(buffer, 0, sizeof(buffer));
               continue;
            }

            // Arg[0] = command
            // Arg[1] = user or room
             
            /////////////////////////////////////////////////////
            // 2. Execute command

            if (strcmp(arguments[0], "create") == 0)
            {
               printf("create room: %s\n", arguments[1]); 
              
               start_write();
               if (arguments[1] == NULL) {
                 sprintf(buffer, "Usage: create <room>\n");
               } else {
                 room_head = insertFirstR(room_head, arguments[1]);
                 sprintf(buffer, "Room %s created (or already exists).\n", arguments[1]);
               }
               end_write();
              
               strcat(buffer, "chat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "join") == 0)
            {
               printf("join room: %s\n", arguments[1]);  

               start_write();
               struct node *u = findBySocket(head, client);
               struct room *r = findR(room_head, arguments[1]);
               if (!u || !r) {
                 sprintf(buffer, "Room %s does not exist.\n", arguments[1] ? arguments[1] : "(null)");
               } else {
                 if (addUserToRoom(r, u) == 0) {
                   sprintf(buffer, "Joined room %s.\n", arguments[1]);
                 } else {
                   sprintf(buffer, "You are already in room %s.\n", arguments[1]);
                 }
               }
               end_write();
              
               strcat(buffer, "chat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "leave") == 0)
            {
               printf("leave room: %s\n", arguments[1]); 

               start_write();
               struct node *u = findBySocket(head, client);
               struct room *r = findR(room_head, arguments[1]);
               if (!u || !r) {
                 sprintf(buffer, "Room %s does not exist.\n", arguments[1] ? arguments[1] : "(null)");
               } else {
                 if (removeUserFromRoom(r, u) == 0) {
                   sprintf(buffer, "Left room %s.\n", arguments[1]);
                 } else {
                   sprintf(buffer, "You are not in room %s.\n", arguments[1]);
                 }
               }
               end_write();

               strcat(buffer, "chat>");
               send(client, buffer, strlen(buffer), 0);
            } 
            else if (strcmp(arguments[0], "connect") == 0)
            {
               printf("connect to user: %s \n", arguments[1]);

               start_write();
               struct node *self   = findBySocket(head, client);
               struct node *target = findU(head, arguments[1]);
               if (!self || !target) {
                 sprintf(buffer, "User %s not found.\n", arguments[1] ? arguments[1] : "(null)");
               } else if (self == target) {
                 sprintf(buffer, "You cannot connect to yourself.\n");
               } else {
                 dm_head = addDM(dm_head, self, target);
                 sprintf(buffer, "DM connection established with %s.\n", arguments[1]);
               }
               end_write();

               strcat(buffer, "chat>");
               send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "disconnect") == 0)
            {             
               printf("disconnect from user: %s\n", arguments[1]);
               
               start_write();
               struct node *self   = findBySocket(head, client);
               struct node *target = findU(head, arguments[1]);
               if (!self || !target) {
                 sprintf(buffer, "User %s not found.\n", arguments[1] ? arguments[1] : "(null)");
               } else {
                 dm_head = removeDM(dm_head, self, target);
                 sprintf(buffer, "DM connection removed with %s.\n", arguments[1]);
               }
               end_write();
                
               strcat(buffer, "chat>");
               send(client, buffer, strlen(buffer), 0);
            }                  
            else if (strcmp(arguments[0], "rooms") == 0)
            {
                printf("List all the rooms\n");
              
                start_read();
                listAllRooms(room_head, client);
                end_read();
       
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }   
            else if (strcmp(arguments[0], "users") == 0)
            {
                printf("List all the users\n");
              
                start_read();
                listAllUsers(head, client);
                end_read();
                
                sprintf(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            }                           
            else if (strcmp(arguments[0], "login") == 0)
            {
                printf("login as: %s\n", arguments[1]);

                start_write();
                struct node *u = findBySocket(head, client);
                if (!u) {
                  sprintf(buffer, "Internal error: user not found.\n");
                } else if (arguments[1] == NULL) {
                  sprintf(buffer, "Usage: login <username>\n");
                } else if (findU(head, arguments[1]) != NULL) {
                  sprintf(buffer, "Username %s already taken.\n", arguments[1]);
                } else {
                  strncpy(u->username, arguments[1], sizeof(u->username) - 1);
                  u->username[sizeof(u->username) - 1] = '\0';
                  sprintf(buffer, "You are now logged in as %s.\n", u->username);
                }
                end_write();
                
                strcat(buffer, "chat>");
                send(client, buffer, strlen(buffer), 0);
            } 
            else if (strcmp(arguments[0], "help") == 0 )
            {
                sprintf(buffer,
                    "login <username> - \"login with username\" \n"
                    "create <room> - \"create a room\" \n"
                    "join <room> - \"join a room\" \n"
                    "leave <room> - \"leave a room\" \n"
                    "users - \"list all users\" \n"
                    "rooms -  \"list all rooms\" \n"
                    "connect <user> - \"connect to user\" \n"
                    "disconnect <user> - \"disconnect from user\" \n"
                    "exit - \"exit chat\" \n");
                send(client, buffer, strlen(buffer), 0);
            }
            else if (strcmp(arguments[0], "exit") == 0 || strcmp(arguments[0], "logout") == 0)
            {
                start_write();
                struct node *u = findBySocket(head, client);
                if (u) {
                    removeUserFromAllRooms(room_head, u);
                    removeUserFromAllDMs(&dm_head, u);  // make sure this is implemented in list.c/list.h
                    head = removeUser(head, u);
                }
                end_write();

                close(client);
                pthread_exit(NULL);
            }                         
            else { 
                 /////////////////////////////////////////////////////////////
                 // 3. sending a message
                 // ::[userfrom]> <message>
              
                 start_read();
                 struct node *sender = findBySocket(head, client);
                 if (!sender) {
                     end_read();
                     memset(buffer, 0, sizeof(buffer));
                     continue;
                 }

                 sprintf(tmpbuf, "\n::%s> %s\nchat>", sender->username, sbuffer);
                 strcpy(sbuffer, tmpbuf);
                       
                 currentUser = head;
                 while (currentUser != NULL) {
                     if (client != currentUser->socket) {  // dont send to yourself 
                         if (shouldDeliver(sender, currentUser)) {
                             send(currentUser->socket, sbuffer, strlen(sbuffer), 0); 
                         }
                     }
                     currentUser = currentUser->next;
                 }
                 end_read();
            }
 
         memset(buffer, 0, sizeof(buffer));
      }
   }
   return NULL;
}

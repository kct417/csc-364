#pragma once

#include <time.h>
#include <signal.h>
#include <pthread.h>

#include <sys/types.h>

#include "mc_protocol.h"

// Client definitions

#define MC_CLIENT_MAX_INPUT_LEN 128
#define MC_CLIENT_SLEEP_INTERVAL 30
#define MC_CLIENT_KEEP_ALIVE_INTERVAL 60

// Client data structures

typedef struct mc_channel_t
{
    char name[MC_CHANNEL_NAME_SIZE + 1];
    struct mc_channel_t *next;
} mc_channel_t;

typedef struct mc_channel_list_t
{
    mc_channel_t *head;
} mc_channel_list_t;

typedef int (*mc_cmd_fn)(int clientfd, char *args);

typedef struct
{
    const char *cmd;
    mc_cmd_fn handler;
} mc_cmd_entry_t;

// mc_client.c

extern volatile sig_atomic_t mc_running;

extern pthread_mutex_t mc_input_mutex;
extern pthread_mutex_t mc_keep_alive_mutex;

extern time_t mc_last_active;

extern char mc_input_buffer[MC_CLIENT_MAX_INPUT_LEN + 1];
extern size_t mc_input_len;
extern char mc_active_channel[MC_CHANNEL_NAME_SIZE + 1];
extern mc_channel_list_t *mc_channel_list;

// mc_client_cmds.c

extern mc_cmd_entry_t commands[];

// mc_client.c

/**
 * @brief Signal handler to gracefully shut down the client
 * @param sig The signal number
 * @return void
 */
void mc_handle_signal(int sig);

/**
 * @brief Thread function to handle server responses
 * @param arg Pointer to the client socket file descriptor
 * @return NULL
 */
void *mc_response_thread(void *arg);

/**
 * @brief Thread function to send periodic keep-alive requests
 * @param arg Pointer to the client socket file descriptor
 * @return NULL
 */
void *mc_keep_alive_thread(void *arg);

/**
 * @brief Update the last active timestamp
 * @return void
 */
time_t mc_get_last_active();

/**
 * @brief Get the last active timestamp
 * @return The last active time_t value
 */
void mc_update_last_active();

// mc_client_dispatch.c

/**
 * @brief Dispatch a client request based on user input
 * @param clientfd The client socket file descriptor
 * @param line The input line from the user
 * @return 0 on success, non-zero on failure
 */
int mc_dispatch_client_request(int clientfd, char *line);

/**
 * @brief Dispatch a server response based on its type
 * @param buffer The received data buffer
 * @param bytes_read The number of bytes read
 * @return 0 on success, non-zero on failure
 */
int mc_dispatch_server_response(unsigned char *buffer, ssize_t bytes_read);

/**
 * @brief Send a login request to the server
 * @param sockfd The client socket file descriptor
 * @param username The username to log in with
 * @return 0 on success, non-zero on failure
 */
int mc_send_login_request(int sockfd, const char *username);

/**
 * @brief Send a logout request to the server
 * @param sockfd The client socket file descriptor
 * @return 0 on success, non-zero on failure
 */
int mc_send_logout_request(int sockfd);

/**
 * @brief Send a join request to the server
 * @param sockfd The client socket file descriptor
 * @param channel The channel to join
 * @return 0 on success, non-zero on failure
 */
int mc_send_join_request(int sockfd, const char *channel);

/**
 * @brief Send a leave request to the server
 * @param sockfd The client socket file descriptor
 * @param channel The channel to leave
 * @return 0 on success, non-zero on failure
 */
int mc_send_leave_request(int sockfd, const char *channel);

/**
 * @brief Send a say request to the server
 * @param sockfd The client socket file descriptor
 * @param channel The channel to send the message to
 * @param message The message to send
 * @return 0 on success, non-zero on failure
 */
int mc_send_say_request(int sockfd, const char *channel, const char *message);

/**
 * @brief Send a list request to the server
 * @param sockfd The client socket file descriptor
 * @return 0 on success, non-zero on failure
 */
int mc_send_list_request(int sockfd);

/**
 * @brief Send a who request to the server
 * @param sockfd The client socket file descriptor
 * @param channel The channel to query
 * @return 0 on success, non-zero on failure
 */
int mc_send_who_request(int sockfd, const char *channel);

/**
 * @brief Send a keep alive request to the server
 * @param sockfd The client socket file descriptor
 * @return 0 on success, non-zero on failure
 */
int mc_send_keep_alive_request(int sockfd);

/**
 * @brief Print a message to the user, handling prompt refresh
 * @param fmt The format string
 * @param ... The arguments for the format string
 * @return void
 */
void client_printf(const char *fmt, ...);

// mc_client_cmds.c

/**
 * @brief Handle the /exit command
 * @param clientfd The client socket file descriptor
 * @param args The command arguments (unused)
 * @return 0 on success, non-zero on failure
 */
int mc_cmd_exit(int clientfd, char *args);

/**
 * @brief Handle the /join command
 * @param clientfd The client socket file descriptor
 * @param args The command arguments (channel name)
 * @return 0 on success, non-zero on failure
 */
int mc_cmd_join(int clientfd, char *args);

/**
 * @brief Handle the /leave command
 * @param clientfd The client socket file descriptor
 * @param args The command arguments (channel name)
 * @return 0 on success, non-zero on failure
 */
int mc_cmd_leave(int clientfd, char *args);

/**
 * @brief Handle the /list command
 * @param clientfd The client socket file descriptor
 * @param args The command arguments (unused)
 * @return 0 on success, non-zero on failure
 */
int mc_cmd_list(int clientfd, char *args);

/**
 * @brief Handle the /who command
 * @param clientfd The client socket file descriptor
 * @param args The command arguments (channel name)
 * @return 0 on success, non-zero on failure
 */
int mc_cmd_who(int clientfd, char *args);

/**
 * @brief Handle the /switch command
 * @param clientfd The client socket file descriptor
 * @param args The command arguments (channel name)
 * @return 0 on success, non-zero on failure
 */
int mc_cmd_switch(int clientfd, char *args);

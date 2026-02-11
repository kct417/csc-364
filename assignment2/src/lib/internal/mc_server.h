
#pragma once

#include <time.h>
#include <signal.h>
#include <pthread.h>

#include <sys/types.h>

#include "mc_protocol.h"

// Server definitions

#define MC_SERVER_SLEEP_INTERVAL 60
#define MC_SERVER_TIMEOUT_INTERVAL 120
#define MC_TIMESTAMP_BUFFER_SIZE 9
#define MC_TIMESTAMP_FORMAT "%H:%M:%S"

// Server data structures

typedef struct mc_user_t
{
    char username[MC_USERNAME_SIZE + 1];
    struct sockaddr_in addr;
    time_t last_active;
    struct mc_user_t *next;
} mc_user_t;

typedef struct mc_member_t
{
    mc_user_t *user;
    struct mc_member_t *next;
} mc_member_t;

typedef struct mc_channel_t
{
    char name[MC_CHANNEL_NAME_SIZE + 1];
    int num_members;
    mc_member_t *members;
    struct mc_channel_t *next;
} mc_channel_t;

typedef struct mc_user_list_t
{
    int count;
    mc_user_t *head;
} mc_user_list_t;

typedef struct mc_channel_list_t
{
    int count;
    mc_channel_t *head;
} mc_channel_list_t;

// mc_server.c

extern volatile sig_atomic_t mc_running;

extern pthread_mutex_t mc_user_mutex;
extern pthread_mutex_t mc_channel_mutex;

extern mc_user_list_t *mc_user_list;
extern mc_channel_list_t *mc_channel_list;

// mc_server.c

/**
 * @brief Signal handler to gracefully shut down the server
 * @param sig The signal number
 */
void mc_handle_signal(int sig);

/**
 * @brief Thread function to periodically remove inactive users
 * @return NULL
 */
void *mc_timeout_thread();

// mc_server_dispatch.c

/**
 * @brief Dispatch a client request based on its type
 * @param sockfd The server socket file descriptor
 * @param buffer The received data buffer
 * @param bytes_read The number of bytes read
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @return 0 on success, non-zero on failure
 */
int mc_dispatch_client_request(int sockfd, unsigned char *buffer, ssize_t bytes_read, struct sockaddr_in *clientaddr, socklen_t clientlen);

/**
 * @brief Process a login request
 * @param sockfd The server socket file descriptor
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @param username The username to log in
 * @return 0 on success, non-zero on failure
 */
int mc_process_login_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *username);

/**
 * @brief Process a logout request
 * @param clientaddr The client's address
 * @return 0 on success, non-zero on failure
 */
int mc_process_logout_request(struct sockaddr_in *clientaddr);

/**
 * @brief Process a join request
 * @param sockfd The server socket file descriptor
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @param channelname The name of the channel to join
 * @return 0 on success, non-zero on failure
 */
int mc_process_join_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname);

/**
 * @brief Process a leave request
 * @param sockfd The server socket file descriptor
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @param channelname The name of the channel to leave
 * @return 0 on success, non-zero on failure
 */
int mc_process_leave_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname);

/**
 * @brief Process a say request
 * @param sockfd The server socket file descriptor
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @param channelname The name of the channel to send the message to
 * @param message The message to send
 * @return 0 on success, non-zero on failure
 */
int mc_process_say_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname, const char *message);

/**
 * @brief Process a list request
 * @param sockfd The server socket file descriptor
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @return 0 on success, non-zero on failure
 */
int mc_process_list_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen);

/**
 * @brief Process a who request
 * @param sockfd The server socket file descriptor
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @param channelname The name of the channel to list members of
 * @return 0 on success, non-zero on failure
 */
int mc_process_who_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname);

/**
 * @brief Process a keep-alive request
 * @param clientaddr The client's address
 * @return 0 on success, non-zero on failure
 */
int mc_process_keep_alive_request(struct sockaddr_in *clientaddr);

/**
 * @brief Send an error response to the client
 * @param sockfd The server socket file descriptor
 * @param clientaddr The client's address
 * @param clientlen The length of the client's address
 * @param fmt The format string for the error message
 * @param ... The arguments for the format string
 * @return 0 on success, non-zero on failure
 */
int mc_send_error_response(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *error_message, ...);

/**
 * @brief Find a user by their address
 * @param clientaddr The client's address
 * @return A pointer to the user if found, NULL otherwise
 */
mc_user_t *mc_find_user(struct sockaddr_in *clientaddr);

/**
 * @brief Find a channel by its name
 * @param channelname The name of the channel
 * @return A pointer to the channel if found, NULL otherwise
 */
mc_channel_t *mc_find_channel(const char *channelname);

/**
 * @brief Find a member in a channel by user
 * @param channel The channel to search in
 * @param user The user to search for
 * @return A pointer to the member if found, NULL otherwise
 */
mc_member_t *mc_find_member(mc_channel_t *channel, mc_user_t *user);

/**
 * @brief Remove inactive users from the user list
 * @param time_str The current time string for logging
 * @return void
 */
void mc_remove_inactive_users(char *time_str);

/**
 * @brief Remove a user from all channels they are a member of
 * @param user The user to remove
 * @param time_str The current time string for logging
 * @return void
 */
void mc_remove_user_from_all_channels(mc_user_t *user, char *time_str);

/**
 * @brief Remove empty channels from the channel list
 * @param time_str The current time string for logging
 * @return void
 */
void mc_remove_empty_channels(char *time_str);
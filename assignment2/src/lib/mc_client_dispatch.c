#include <stdio.h>     /* size_t, printf, vprintf, perror, fflush */
#include <stdint.h>    /* uint32_t */
#include <stdarg.h>    /* va_list, va_start, va_end */
#include <string.h>    /* memcpy, strlen, strncmp, strcspn */
#include <arpa/inet.h> /* ntohl, htonl, send */

#include "mc_client.h"

int mc_dispatch_client_request(int clientfd, char *line)
{
    line[strcspn(line, "\n")] = '\0';
    for (mc_cmd_entry_t *cmd = commands; cmd->cmd; cmd++)
    {
        size_t len = strlen(cmd->cmd);
        if (strncmp(line, cmd->cmd, len) == 0 &&
            (line[len] == ' ' || line[len] == '\0'))
        {
            // Pass the rest of the line as args if there are any
            char *args = line[len] ? line + len + 1 : NULL;
            return cmd->handler(clientfd, args);
        }
    }

    if (line[0] != '/')
    {
        if (mc_active_channel[0] == '\0')
        {
            return -1;
        }
        mc_send_say_request(clientfd, mc_active_channel, line);
        mc_update_last_active();
        return 0;
    }

    printf("Client: unknown command %s\n", line);
    return -1;
}

int mc_dispatch_server_response(unsigned char *buffer, ssize_t bytes_read)
{
    if (bytes_read < MC_TYPE_SIZE)
    {
        client_printf("Client: malformed response from server\n");
        return -1;
    }
    uint32_t type;
    memcpy(&type, buffer, MC_TYPE_SIZE);
    type = ntohl(type);
    switch (type)
    {
    case MC_RESP_SAY:
    {
        if (bytes_read != MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE + MC_USERNAME_SIZE + MC_MESSAGE_SIZE)
        {
            client_printf("Client: malformed say response from server\n");
            return -1;
        }
        char username[MC_USERNAME_SIZE + 1];
        char channel[MC_CHANNEL_NAME_SIZE + 1];
        char message[MC_MESSAGE_SIZE + 1];
        memcpy(channel, buffer + MC_TYPE_SIZE, MC_CHANNEL_NAME_SIZE);
        memcpy(username, buffer + MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE, MC_USERNAME_SIZE);
        memcpy(message, buffer + MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE + MC_USERNAME_SIZE, MC_MESSAGE_SIZE);
        channel[MC_CHANNEL_NAME_SIZE] = '\0';
        username[MC_USERNAME_SIZE] = '\0';
        message[MC_MESSAGE_SIZE] = '\0';
        client_printf("[%s][%s]: %s\n", channel, username, message);
        break;
    }
    case MC_RESP_LIST:
    {
        if (bytes_read < MC_TYPE_SIZE + MC_NUM_CHANNELS_SIZE)
        {
            client_printf("Client: malformed list response from server\n");
            return -1;
        }
        uint32_t num_channels;
        memcpy(&num_channels, buffer + MC_TYPE_SIZE, MC_NUM_CHANNELS_SIZE);
        num_channels = ntohl(num_channels);
        if (bytes_read != MC_TYPE_SIZE + MC_NUM_CHANNELS_SIZE + num_channels * MC_CHANNEL_NAME_SIZE)
        {
            client_printf("Client: malformed list response from server\n");
            return -1;
        }
        client_printf("Existing channels:\n");
        char channel[MC_CHANNEL_NAME_SIZE + 1];
        for (uint32_t i = 0; i < num_channels; i++)
        {
            memcpy(channel, buffer + MC_TYPE_SIZE + MC_NUM_CHANNELS_SIZE + i * MC_CHANNEL_NAME_SIZE, MC_CHANNEL_NAME_SIZE);
            channel[MC_CHANNEL_NAME_SIZE] = '\0';
            client_printf("  %s\n", channel);
        }
        break;
    }
    case MC_RESP_WHO:
    {
        if (bytes_read < MC_TYPE_SIZE + MC_NUM_USERS_SIZE + MC_CHANNEL_NAME_SIZE)
        {
            client_printf("Client: malformed who response from server\n");
            return -1;
        }
        uint32_t num_users;
        memcpy(&num_users, buffer + MC_TYPE_SIZE, MC_NUM_USERS_SIZE);
        num_users = ntohl(num_users);
        if (bytes_read != MC_TYPE_SIZE + MC_NUM_USERS_SIZE + MC_CHANNEL_NAME_SIZE + num_users * MC_USERNAME_SIZE)
        {
            client_printf("Client: malformed who response from server\n");
            return -1;
        }
        char channel[MC_CHANNEL_NAME_SIZE + 1];
        memcpy(channel, buffer + MC_TYPE_SIZE + MC_NUM_USERS_SIZE, MC_CHANNEL_NAME_SIZE);
        channel[MC_CHANNEL_NAME_SIZE] = '\0';
        client_printf("Users in channel %s:\n", channel);
        char user[MC_USERNAME_SIZE + 1];
        for (uint32_t i = 0; i < num_users; i++)
        {
            memcpy(user, buffer + MC_TYPE_SIZE + MC_NUM_USERS_SIZE + MC_CHANNEL_NAME_SIZE + i * MC_USERNAME_SIZE, MC_USERNAME_SIZE);
            user[MC_USERNAME_SIZE] = '\0';
            client_printf("  %s\n", user);
        }
        break;
    }
    case MC_RESP_ERROR:
    {
        if (bytes_read != MC_TYPE_SIZE + MC_MESSAGE_SIZE)
        {
            client_printf("Client: malformed error response from server\n");
            return -1;
        }
        char message[MC_MESSAGE_SIZE + 1];
        memcpy(message, buffer + MC_TYPE_SIZE, MC_MESSAGE_SIZE);
        message[MC_MESSAGE_SIZE] = '\0';
        client_printf("Server: %s\n", message);
        break;
    }
    default:
        break;
    }
    return 0;
}

int mc_send_login_request(int sockfd, const char *username)
{
    unsigned char packet[MC_TYPE_SIZE + MC_USERNAME_SIZE];
    uint32_t type = htonl(MC_REQ_LOGIN);
    memcpy(packet, &type, MC_TYPE_SIZE);
    memcpy(packet + MC_TYPE_SIZE, username, MC_USERNAME_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

int mc_send_logout_request(int sockfd)
{
    unsigned char packet[MC_TYPE_SIZE];
    uint32_t type = htonl(MC_REQ_LOGOUT);
    memcpy(packet, &type, MC_TYPE_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

int mc_send_join_request(int sockfd, const char *channel)
{
    unsigned char packet[MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE];
    uint32_t type = htonl(MC_REQ_JOIN);
    memcpy(packet, &type, MC_TYPE_SIZE);
    memcpy(packet + MC_TYPE_SIZE, channel, MC_CHANNEL_NAME_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

int mc_send_leave_request(int sockfd, const char *channel)
{
    unsigned char packet[MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE];
    uint32_t type = htonl(MC_REQ_LEAVE);
    memcpy(packet, &type, MC_TYPE_SIZE);
    memcpy(packet + MC_TYPE_SIZE, channel, MC_CHANNEL_NAME_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

int mc_send_say_request(int sockfd, const char *channel, const char *message)
{
    unsigned char packet[MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE + MC_MESSAGE_SIZE];
    uint32_t type = htonl(MC_REQ_SAY);
    memcpy(packet, &type, MC_TYPE_SIZE);
    memcpy(packet + MC_TYPE_SIZE, channel, MC_CHANNEL_NAME_SIZE);
    memcpy(packet + MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE, message, MC_MESSAGE_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

int mc_send_list_request(int sockfd)
{
    unsigned char packet[MC_TYPE_SIZE];
    uint32_t type = htonl(MC_REQ_LIST);
    memcpy(packet, &type, MC_TYPE_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

int mc_send_who_request(int sockfd, const char *channel)
{
    unsigned char packet[MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE];
    uint32_t type = htonl(MC_REQ_WHO);
    memcpy(packet, &type, MC_TYPE_SIZE);
    memcpy(packet + MC_TYPE_SIZE, channel, MC_CHANNEL_NAME_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

int mc_send_keep_alive_request(int sockfd)
{
    unsigned char packet[MC_TYPE_SIZE];
    uint32_t type = htonl(MC_REQ_KEEP_ALIVE);
    memcpy(packet, &type, MC_TYPE_SIZE);
    if (send(sockfd, packet, sizeof(packet), 0) < 0)
    {
        perror("send");
        return -1;
    }
    return 0;
}

void client_printf(const char *fmt, ...)
{
    // Clear the current line
    printf("\r\033[K");

    // Print the formatted message
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);

    pthread_mutex_lock(&mc_input_mutex);
    printf("> %s", mc_input_buffer);
    pthread_mutex_unlock(&mc_input_mutex);
    fflush(stdout);
}

#include <stdio.h>     /* printf, perror */
#include <stdlib.h>    /* malloc, free */
#include <stdint.h>    /* uint32_t */
#include <string.h>    /* memcpy, strncmp */
#include <pthread.h>   /* pthread_mutex_lock, pthread_mutex_unlock */
#include <sys/types.h> /* ssize_t */
#include <arpa/inet.h> /* socklen_t, sockaddr, sockaddr_in, sendto, ntohl, htonl */

#include "mc_server.h"

int mc_dispatch_client_request(int sockfd, unsigned char *buffer, ssize_t bytes_read, struct sockaddr_in *clientaddr, socklen_t clientlen)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, sizeof(time_str), MC_TIMESTAMP_FORMAT, tm_info);
    if (bytes_read < MC_TYPE_SIZE)
    {
        mc_send_error_response(sockfd, clientaddr, clientlen, "malformed request");
        printf("[%s][REQUEST FAILED] malformed request\n", time_str);
        return -1;
    }
    uint32_t type;
    memcpy(&type, buffer, MC_TYPE_SIZE);
    type = ntohl(type);

    switch (type)
    {
    case MC_REQ_LOGIN:
    {
        if (bytes_read != MC_TYPE_SIZE + MC_USERNAME_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed login request");
            printf("[%s][REQUEST FAILED] malformed login request\n", time_str);
            return -1;
        }
        char *username = (char *)(buffer + MC_TYPE_SIZE);
        mc_process_login_request(sockfd, clientaddr, clientlen, username);
        break;
    }
    case MC_REQ_LOGOUT:
        if (bytes_read != MC_TYPE_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed logout request");
            printf("[%s][REQUEST FAILED] malformed logout request\n", time_str);
            return -1;
        }
        mc_process_logout_request(clientaddr);
        break;
    case MC_REQ_JOIN:
    {
        if (bytes_read != MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed join request");
            printf("[%s][REQUEST FAILED] malformed join request\n", time_str);
            return -1;
        }
        char *channelname = (char *)(buffer + MC_TYPE_SIZE);
        mc_process_join_request(sockfd, clientaddr, clientlen, channelname);
        break;
    }
    case MC_REQ_LEAVE:
    {
        if (bytes_read != MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed leave request");
            printf("[%s][REQUEST FAILED] malformed leave request\n", time_str);
            return -1;
        }
        char *channelname = (char *)(buffer + MC_TYPE_SIZE);
        mc_process_leave_request(sockfd, clientaddr, clientlen, channelname);
        break;
    }
    case MC_REQ_SAY:
    {
        if (bytes_read != MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE + MC_MESSAGE_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed say request");
            printf("[%s][REQUEST FAILED] malformed say request\n", time_str);
            return -1;
        }
        char *channelname = (char *)(buffer + MC_TYPE_SIZE);
        char *message = (char *)(buffer + MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE);
        mc_process_say_request(sockfd, clientaddr, clientlen, channelname, message);
        break;
    }
    case MC_REQ_LIST:
        if (bytes_read != MC_TYPE_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed list request");
            printf("[%s][REQUEST FAILED] malformed list request\n", time_str);
            return -1;
        }
        mc_process_list_request(sockfd, clientaddr, clientlen);
        break;
    case MC_REQ_WHO:
    {
        if (bytes_read != MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed who request");
            printf("[%s][REQUEST FAILED] malformed who request\n", time_str);
            return -1;
        }
        char *channelname = (char *)(buffer + MC_TYPE_SIZE);
        mc_process_who_request(sockfd, clientaddr, clientlen, channelname);
        break;
    }
    case MC_REQ_KEEP_ALIVE:
        if (bytes_read != MC_TYPE_SIZE)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "malformed keep alive request");
            printf("[%s][REQUEST FAILED] malformed keep alive request\n", time_str);
            return -1;
        }
        mc_process_keep_alive_request(clientaddr);
        break;
    default:
        mc_send_error_response(sockfd, clientaddr, clientlen, "unknown request type");
        printf("[%s][REQUEST FAILED] unknown request type %u\n", time_str, type);
        break;
    }
    return 0;
}

int mc_process_login_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *username)
{
    // Check if username is taken or host is already logged in
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    mc_user_t *user = mc_user_list->head;
    while (user)
    {
        if (strncmp(user->username, username, MC_USERNAME_SIZE) == 0)
        {
            pthread_mutex_unlock(&mc_user_mutex);
            mc_send_error_response(sockfd, clientaddr, clientlen, "username %s taken", username);
            printf("[%s][LOGIN FAILED] username %s taken\n", time_str, username);
            return -1;
        }
        if (user->addr.sin_addr.s_addr == clientaddr->sin_addr.s_addr &&
            user->addr.sin_port == clientaddr->sin_port)
        {
            pthread_mutex_unlock(&mc_user_mutex);
            mc_send_error_response(sockfd, clientaddr, clientlen, "host already logged in", username);
            printf("[%s][LOGIN FAILED] host under %s attempting to log in under %s\n", time_str, user->username, username);
            return -1;
        }
        user = user->next;
    }

    user = (mc_user_t *)malloc(sizeof(mc_user_t));
    if (!user)
    {
        pthread_mutex_unlock(&mc_user_mutex);
        mc_send_error_response(sockfd, clientaddr, clientlen, "internal server error");
        perror("malloc");
        return -1;
    }
    memcpy(user->username, username, MC_USERNAME_SIZE);
    user->username[MC_USERNAME_SIZE] = '\0';
    user->addr = *clientaddr;
    user->last_active = now;
    user->next = mc_user_list->head;
    mc_user_list->head = user;
    mc_user_list->count++;
    pthread_mutex_unlock(&mc_user_mutex);
    printf("[%s][LOGIN] user %s\n", time_str, username);
    return 0;
}

int mc_process_logout_request(struct sockaddr_in *clientaddr)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    pthread_mutex_lock(&mc_channel_mutex);
    mc_user_t **user_ptr = &mc_user_list->head;
    while (*user_ptr)
    {
        if ((*user_ptr)->addr.sin_addr.s_addr == clientaddr->sin_addr.s_addr &&
            (*user_ptr)->addr.sin_port == clientaddr->sin_port)
        {
            mc_user_t *to_delete = *user_ptr;
            *user_ptr = (*user_ptr)->next;
            mc_remove_user_from_all_channels(to_delete, time_str);
            mc_remove_empty_channels(time_str);
            printf("[%s][LOGOUT] user %s\n", time_str, to_delete->username);
            free(to_delete);
            mc_user_list->count--;
            pthread_mutex_unlock(&mc_channel_mutex);
            pthread_mutex_unlock(&mc_user_mutex);
            return 0;
        }
        user_ptr = &(*user_ptr)->next;
    }
    pthread_mutex_unlock(&mc_channel_mutex);
    pthread_mutex_unlock(&mc_user_mutex);
    printf("[%s][LOGOUT FAILED] unknown user\n", time_str);
    return -1;
}

int mc_process_join_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    mc_user_t *user = mc_find_user(clientaddr);
    if (!user)
    {
        pthread_mutex_unlock(&mc_user_mutex);
        printf("[%s][JOIN FAILED] unknown user -> channel %s\n", time_str, channelname);
        return -1;
    }
    user->last_active = now;

    pthread_mutex_lock(&mc_channel_mutex);
    mc_channel_t *channel = mc_find_channel(channelname);
    mc_member_t *member;
    if (channel)
    {
        member = mc_find_member(channel, user);
        if (member)
        {
            mc_send_error_response(sockfd, clientaddr, clientlen, "user %s already member of channel %s", user->username, channel->name);
            printf("[%s][JOIN FAILED] user %s -> channel %s\n", time_str, user->username, channel->name);
            pthread_mutex_unlock(&mc_channel_mutex);
            pthread_mutex_unlock(&mc_user_mutex);
            return -1;
        }
    }
    else
    {
        channel = (mc_channel_t *)malloc(sizeof(mc_channel_t));
        if (!channel)
        {
            pthread_mutex_unlock(&mc_channel_mutex);
            pthread_mutex_unlock(&mc_user_mutex);
            mc_send_error_response(sockfd, clientaddr, clientlen, "internal server error");
            perror("malloc");
            return -1;
        }
        memcpy(channel->name, channelname, MC_CHANNEL_NAME_SIZE);
        channel->name[MC_CHANNEL_NAME_SIZE] = '\0';
        channel->num_members = 0;
        channel->members = NULL;
        channel->next = mc_channel_list->head;
        mc_channel_list->head = channel;
        mc_channel_list->count++;
        printf("[%s][CREATE] channel %s\n", time_str, channel->name);
    }

    member = (mc_member_t *)malloc(sizeof(mc_member_t));
    if (!member)
    {
        // Rollback channel creation if it was just created
        if (!channel->members)
        {
            mc_channel_list->head = channel->next;
            free(channel);
            mc_channel_list->count--;
        }
        pthread_mutex_unlock(&mc_channel_mutex);
        pthread_mutex_unlock(&mc_user_mutex);
        mc_send_error_response(sockfd, clientaddr, clientlen, "internal server error");
        perror("malloc");
        return -1;
    }
    member->user = user;
    member->next = channel->members;
    channel->members = member;
    channel->num_members++;
    printf("[%s][JOIN] user %s -> channel %s\n", time_str, user->username, channel->name);
    pthread_mutex_unlock(&mc_channel_mutex);
    pthread_mutex_unlock(&mc_user_mutex);
    return 0;
}

int mc_process_leave_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    mc_user_t *user = mc_find_user(clientaddr);
    if (!user)
    {
        pthread_mutex_unlock(&mc_user_mutex);
        printf("[%s][LEAVE FAILED] channel %s -> unknown user\n", time_str, channelname);
        return -1;
    }
    user->last_active = now;

    pthread_mutex_lock(&mc_channel_mutex);
    mc_channel_t *channel = mc_find_channel(channelname);
    if (!channel)
    {
        mc_send_error_response(sockfd, clientaddr, clientlen, "channel %s does not exist", channelname);
        printf("[%s][LEAVE FAILED] channel %s -> user %s\n", time_str, channelname, user->username);
        pthread_mutex_unlock(&mc_channel_mutex);
        pthread_mutex_unlock(&mc_user_mutex);
        return -1;
    }

    mc_member_t **member_ptr = &channel->members;
    while (*member_ptr)
    {
        if ((*member_ptr)->user == user)
        {
            mc_member_t *to_delete = *member_ptr;
            *member_ptr = (*member_ptr)->next;
            free(to_delete);
            channel->num_members--;
            printf("[%s][LEAVE] channel %s -> user %s\n", time_str, channel->name, user->username);
            if (!channel->members)
            {
                mc_channel_t **channel_ptr = &mc_channel_list->head;
                while (*channel_ptr)
                {
                    if (*channel_ptr == channel)
                    {
                        *channel_ptr = channel->next;
                        printf("[%s][DELETE] channel %s\n", time_str, channel->name);
                        free(channel);
                        mc_channel_list->count--;
                        break;
                    }
                    channel_ptr = &(*channel_ptr)->next;
                }
            }
            pthread_mutex_unlock(&mc_channel_mutex);
            pthread_mutex_unlock(&mc_user_mutex);
            return 0;
        }
        member_ptr = &(*member_ptr)->next;
    }
    mc_send_error_response(sockfd, clientaddr, clientlen, "user %s not member of channel %s", user->username, channel->name);
    printf("[%s][LEAVE FAILED] channel %s -> user %s\n", time_str, channel->name, user->username);
    pthread_mutex_unlock(&mc_channel_mutex);
    pthread_mutex_unlock(&mc_user_mutex);
    return -1;
}

int mc_process_say_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname, const char *message)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    mc_user_t *user = mc_find_user(clientaddr);
    if (!user)
    {
        pthread_mutex_unlock(&mc_user_mutex);
        printf("[%s][SAY FAILED] unknown user -> channel %s\n", time_str, channelname);
        return -1;
    }
    user->last_active = now;

    pthread_mutex_lock(&mc_channel_mutex);
    mc_channel_t *channel = mc_find_channel(channelname);
    if (!channel)
    {
        pthread_mutex_unlock(&mc_channel_mutex);
        pthread_mutex_unlock(&mc_user_mutex);
        mc_send_error_response(sockfd, clientaddr, clientlen, "channel %s does not exist", channelname);
        printf("[%s][SAY FAILED] user %s -> channel %s\n", time_str, user->username, channelname);
        return -1;
    }

    uint32_t type = htonl(MC_RESP_SAY);
    unsigned char packet[MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE + MC_USERNAME_SIZE + MC_MESSAGE_SIZE];
    memcpy(packet, &type, MC_TYPE_SIZE);
    memcpy(packet + MC_TYPE_SIZE, channelname, MC_CHANNEL_NAME_SIZE);
    memcpy(packet + MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE, user->username, MC_USERNAME_SIZE);
    memcpy(packet + MC_TYPE_SIZE + MC_CHANNEL_NAME_SIZE + MC_USERNAME_SIZE, message, MC_MESSAGE_SIZE);
    mc_member_t *member = channel->members;
    while (member)
    {
        ssize_t bytes_sent = sendto(sockfd, packet, sizeof(packet), 0, (struct sockaddr *)&member->user->addr, sizeof(member->user->addr));
        if (bytes_sent < 0)
        {
            perror("sendto");
            continue;
        }
        member = member->next;
    }
    printf("[%s][%s][%s]: %s\n", time_str, channel->name, user->username, message);
    pthread_mutex_unlock(&mc_channel_mutex);
    pthread_mutex_unlock(&mc_user_mutex);
    return 0;
}

int mc_process_list_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, sizeof(time_str), MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    mc_user_t *user = mc_find_user(clientaddr);
    if (!user)
    {
        pthread_mutex_unlock(&mc_user_mutex);
        printf("[%s][LIST FAILED] unknown user\n", time_str);
        return -1;
    }
    user->last_active = now;

    pthread_mutex_lock(&mc_channel_mutex);
    unsigned char packet[MC_TYPE_SIZE + MC_NUM_CHANNELS_SIZE + mc_channel_list->count * MC_CHANNEL_NAME_SIZE];
    uint32_t type = htonl(MC_RESP_LIST);
    memcpy(packet, &type, MC_TYPE_SIZE);
    uint32_t num_channels = htonl(mc_channel_list->count);
    memcpy(packet + MC_TYPE_SIZE, &num_channels, MC_NUM_CHANNELS_SIZE);
    mc_channel_t *channel = mc_channel_list->head;
    for (int i = 0; i < mc_channel_list->count; i++)
    {
        memcpy(packet + MC_TYPE_SIZE + MC_NUM_CHANNELS_SIZE + i * MC_CHANNEL_NAME_SIZE, channel->name, MC_CHANNEL_NAME_SIZE);
        channel = channel->next;
    }

    if (sendto(sockfd, packet, sizeof(packet), 0, (struct sockaddr *)clientaddr, clientlen) < 0)
    {
        pthread_mutex_unlock(&mc_channel_mutex);
        pthread_mutex_unlock(&mc_user_mutex);
        perror("sendto");
        return -1;
    }
    printf("[%s][LIST] user %s\n", time_str, user->username);
    pthread_mutex_unlock(&mc_channel_mutex);
    pthread_mutex_unlock(&mc_user_mutex);
    return 0;
}

int mc_process_who_request(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *channelname)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    mc_user_t *user = mc_find_user(clientaddr);
    if (!user)
    {
        pthread_mutex_unlock(&mc_user_mutex);
        printf("[%s][WHO FAILED] unknown user\n", time_str);
        return -1;
    }
    user->last_active = now;

    pthread_mutex_lock(&mc_channel_mutex);
    mc_channel_t *channel = mc_find_channel(channelname);
    if (!channel)
    {
        pthread_mutex_unlock(&mc_channel_mutex);
        pthread_mutex_unlock(&mc_user_mutex);
        mc_send_error_response(sockfd, clientaddr, clientlen, "channel %s does not exist", channelname);
        printf("[%s][WHO FAILED] user %s -> channel %s\n", time_str, user->username, channelname);
        return -1;
    }

    unsigned char packet[MC_TYPE_SIZE + MC_NUM_USERS_SIZE + MC_CHANNEL_NAME_SIZE + channel->num_members * MC_USERNAME_SIZE];
    uint32_t type = htonl(MC_RESP_WHO);
    memcpy(packet, &type, MC_TYPE_SIZE);
    uint32_t num_users = htonl(channel->num_members);
    memcpy(packet + MC_TYPE_SIZE, &num_users, MC_NUM_USERS_SIZE);
    memcpy(packet + MC_TYPE_SIZE + MC_NUM_USERS_SIZE, channelname, MC_CHANNEL_NAME_SIZE);
    mc_member_t *member = channel->members;
    for (int i = 0; i < channel->num_members; i++)
    {
        memcpy(packet + MC_TYPE_SIZE + MC_NUM_USERS_SIZE + MC_CHANNEL_NAME_SIZE + i * MC_USERNAME_SIZE, member->user->username, MC_USERNAME_SIZE);
        member = member->next;
    }

    if (sendto(sockfd, packet, sizeof(packet), 0, (struct sockaddr *)clientaddr, clientlen) < 0)
    {
        pthread_mutex_unlock(&mc_channel_mutex);
        pthread_mutex_unlock(&mc_user_mutex);
        perror("sendto");
        return -1;
    }
    printf("[%s][WHO] user %s -> channel %s\n", time_str, user->username, channel->name);
    pthread_mutex_unlock(&mc_channel_mutex);
    pthread_mutex_unlock(&mc_user_mutex);
    return 0;
}

int mc_process_keep_alive_request(struct sockaddr_in *clientaddr)
{
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
    pthread_mutex_lock(&mc_user_mutex);
    mc_user_t *user = mc_find_user(clientaddr);
    if (!user)
    {
        pthread_mutex_unlock(&mc_user_mutex);
        printf("[%s][KEEP ALIVE FAILED] unknown user\n", time_str);
        return -1;
    }
    user->last_active = now;
    printf("[%s][KEEP ALIVE] user %s\n", time_str, user->username);
    pthread_mutex_unlock(&mc_user_mutex);
    return 0;
}

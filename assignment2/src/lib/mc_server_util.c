#include <stdio.h>     /* printf, vsnprintf, perror */
#include <stdlib.h>    /* free */
#include <stdint.h>    /* uint32_t */
#include <stdarg.h>    /* va_list, va_start, va_end */
#include <string.h>    /* memcpy, strncmp */
#include <time.h>      /* difftime */
#include <arpa/inet.h> /* socklen_t, sockaddr, sockaddr_in, sendto, ntohs, htonl, inet_ntop */

#include "mc_server.h"

int mc_send_error_response(int sockfd, struct sockaddr_in *clientaddr, socklen_t clientlen, const char *fmt, ...)
{
    // Account for null terminator from vsnprintf
    unsigned char packet[MC_TYPE_SIZE + MC_MESSAGE_SIZE + 1];
    uint32_t type = htonl(MC_RESP_ERROR);
    memcpy(packet, &type, MC_TYPE_SIZE);

    va_list args;
    va_start(args, fmt);
    // vsnprintf ensures null termination
    vsnprintf((char *)(packet + MC_TYPE_SIZE), MC_MESSAGE_SIZE + 1, fmt, args);
    va_end(args);
    // Account for null terminator in the size sent
    ssize_t bytes_sent = sendto(sockfd, packet, sizeof(packet) - 1, 0, (struct sockaddr *)clientaddr, clientlen);
    if (bytes_sent < 0)
    {
        perror("sendto");
        return -1;
    }
    return 0;
}

mc_user_t *mc_find_user(struct sockaddr_in *clientaddr)
{
    mc_user_t *user = mc_user_list->head;
    while (user)
    {
        if (user->addr.sin_addr.s_addr == clientaddr->sin_addr.s_addr &&
            user->addr.sin_port == clientaddr->sin_port)
        {
            return user;
        }
        user = user->next;
    }
    return NULL;
}

mc_channel_t *mc_find_channel(const char *channelname)
{
    mc_channel_t *channel = mc_channel_list->head;
    while (channel)
    {
        if (strncmp(channel->name, channelname, MC_CHANNEL_NAME_SIZE) == 0)
        {
            return channel;
        }
        channel = channel->next;
    }
    return NULL;
}

mc_member_t *mc_find_member(mc_channel_t *channel, mc_user_t *user)
{
    mc_member_t *member = channel->members;
    while (member)
    {
        if (member->user == user)
        {
            return member;
        }
        member = member->next;
    }
    return NULL;
}

void mc_remove_inactive_users(char *time_str)
{
    double interval;
    mc_user_t **user = &mc_user_list->head;
    while (*user)
    {
        interval = difftime(time(NULL), (*user)->last_active);
        if (interval > MC_SERVER_TIMEOUT_INTERVAL)
        {
            mc_user_t *to_delete = *user;
            *user = (*user)->next;
            // Log timeout before removing user
            printf("[%s][TIMEOUT] %s\n", time_str, to_delete->username);
            mc_remove_user_from_all_channels(to_delete, time_str);
            mc_remove_empty_channels(time_str);
            free(to_delete);
            mc_user_list->count--;
            break;
        }
        user = &(*user)->next;
    }
}

void mc_remove_user_from_all_channels(mc_user_t *user, char *time_str)
{
    mc_channel_t *channel = mc_channel_list->head;
    while (channel)
    {
        mc_member_t **member = &channel->members;
        while (*member)
        {
            if ((*member)->user == user)
            {
                mc_member_t *to_delete = *member;
                *member = (*member)->next;
                printf("[%s][LEAVE] channel %s -> user %s\n", time_str, channel->name, user->username);
                free(to_delete);
                channel->num_members--;
                break;
            }
            member = &(*member)->next;
        }
        channel = channel->next;
    }
}

void mc_remove_empty_channels(char *time_str)
{
    mc_channel_t **channel = &mc_channel_list->head;
    while (*channel)
    {
        if (!(*channel)->members)
        {
            mc_channel_t *to_delete = *channel;
            // point previous channel's next to current channel's next
            *channel = (*channel)->next;
            printf("[%s][DELETE] channel %s\n", time_str, to_delete->name);
            free(to_delete);
            mc_channel_list->count--;
        }
        else
        {
            channel = &(*channel)->next;
        }
    }
}

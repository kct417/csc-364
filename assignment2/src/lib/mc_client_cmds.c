#include <stdio.h>  /* printf, perror */
#include <stdlib.h> /* malloc, free */
#include <string.h> /* memcpy, strncmp */

#include "mc_client.h"

mc_cmd_entry_t commands[] = {
    {"/exit", mc_cmd_exit},
    {"/join", mc_cmd_join},
    {"/leave", mc_cmd_leave},
    {"/list", mc_cmd_list},
    {"/who", mc_cmd_who},
    {"/switch", mc_cmd_switch},
    {NULL, NULL}};

int mc_cmd_exit(int clientfd, char *args)
{
    (void)clientfd;
    (void)args;
    mc_running = 0;
    return 0;
}

int mc_cmd_join(int clientfd, char *args)
{
    if (!args || args[0] == '\0')
    {
        printf("Usage: /join <channel>\n");
        return -1;
    }

    mc_channel_t *channel = mc_channel_list->head;
    if (!channel)
    {
        channel = malloc(sizeof(mc_channel_t));
        if (!channel)
        {
            perror("malloc");
            return -1;
        }
        memcpy(channel->name, args, MC_CHANNEL_NAME_SIZE);
        channel->name[MC_CHANNEL_NAME_SIZE] = '\0';
        channel->next = NULL;
        mc_channel_list->head = channel;
    }
    else
    {
        while (channel)
        {
            if (strncmp(channel->name, args, MC_CHANNEL_NAME_SIZE) == 0)
            {
                printf("Client: already in channel %s\n", args);
                return -1;
            }
            if (!channel->next)
            {
                mc_channel_t *new_channel = malloc(sizeof(mc_channel_t));
                if (!new_channel)
                {
                    perror("malloc");
                    return -1;
                }
                memcpy(new_channel->name, args, MC_CHANNEL_NAME_SIZE);
                new_channel->name[MC_CHANNEL_NAME_SIZE] = '\0';
                new_channel->next = NULL;
                channel->next = new_channel;
                break;
            }
            channel = channel->next;
        }
    }
    // Set active channel to joined channel
    memcpy(mc_active_channel, args, MC_CHANNEL_NAME_SIZE);
    mc_active_channel[MC_CHANNEL_NAME_SIZE] = '\0';
    mc_send_join_request(clientfd, mc_active_channel);
    mc_update_last_active();
    return 0;
}

int mc_cmd_leave(int clientfd, char *args)
{
    if (!args || args[0] == '\0')
    {
        printf("Usage: /leave <channel>\n");
        return -1;
    }

    // Clear active channel if leaving active channel
    if (strncmp(mc_active_channel, args, MC_CHANNEL_NAME_SIZE) == 0)
        mc_active_channel[0] = '\0';
    int found = 0;
    mc_channel_t **channel = &mc_channel_list->head;
    while (*channel)
    {
        if (strncmp((*channel)->name, args, MC_CHANNEL_NAME_SIZE) == 0)
        {
            mc_channel_t *to_free = *channel;
            *channel = (*channel)->next;
            free(to_free);
            found = 1;
            break;
        }
        channel = &(*channel)->next;
    }
    if (!found)
    {
        printf("Client: not in channel %s\n", args);
        return -1;
    }
    mc_send_leave_request(clientfd, args);
    mc_update_last_active();
    return 0;
}

int mc_cmd_list(int clientfd, char *args)
{
    (void)args;
    mc_send_list_request(clientfd);
    mc_update_last_active();
    return 0;
}

int mc_cmd_who(int clientfd, char *args)
{
    if (!args || args[0] == '\0')
    {
        printf("Usage: /who <channel>\n");
        return -1;
    }
    mc_send_who_request(clientfd, args);
    mc_update_last_active();
    return 0;
}

int mc_cmd_switch(int clientfd, char *args)
{
    (void)clientfd;
    if (!args || args[0] == '\0')
    {
        printf("Usage: /switch <channel>\n");
        return -1;
    }

    mc_channel_t *channel = mc_channel_list->head;
    while (channel)
    {
        if (strncmp(channel->name, args, MC_CHANNEL_NAME_SIZE) == 0)
            break;
        channel = channel->next;
    }
    if (!channel)
    {
        printf("Client: channel %s not found\n", args);
        return -1;
    }
    memcpy(mc_active_channel, args, MC_CHANNEL_NAME_SIZE);
    mc_active_channel[MC_CHANNEL_NAME_SIZE] = '\0';
    return 0;
}

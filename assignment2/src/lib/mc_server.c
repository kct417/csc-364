#define _GNU_SOURCE

#include <stdio.h>      /* printf, fprintf, perror */
#include <stdlib.h>     /* free */
#include <string.h>     /* memset */
#include <unistd.h>     /* close, sleep */
#include <signal.h>     /* sig_atomic_t, sigaction, sigemptyset */
#include <pthread.h>    /* pthread_t, pthread_mutex_t, pthread_create, pthread_detach, pthread_mutex_lock, pthread_mutex_unlock */
#include <netdb.h>      /* addrinfo, getaddrinfo, freeaddrinfo, gai_strerror */
#include <sys/types.h>  /* ssize_t */
#include <netinet/in.h> /* socklen_t, sockaddr, sockaddr_in, recvfrom */

#include "mustang_chat.h"
#include "mc_server.h"

volatile sig_atomic_t mc_running = 1;

// statically initialized, no need to destroy
pthread_mutex_t mc_user_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mc_channel_mutex = PTHREAD_MUTEX_INITIALIZER;

mc_user_list_t *mc_user_list = &(mc_user_list_t){0, NULL};
mc_channel_list_t *mc_channel_list = &(mc_channel_list_t){0, NULL};

int mc_run_server(const char *host_str, const char *port_str)
{
    struct sigaction sa;
    sa.sa_handler = mc_handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (sigaction(SIGINT, &sa, NULL) == -1)
    {
        perror("sigaction");
        return 1;
    }

    struct addrinfo hints, *result, *rp;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    char host[NI_MAXHOST];
    char service[NI_MAXSERV];
    int status;
    if ((status = getaddrinfo(host_str, port_str, &hints, &result)) != 0)
    {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
        return 1;
    }
    int sockfd;
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
    {
        perror("socket");
        freeaddrinfo(result);
        return 1;
    }
    for (rp = result; rp != NULL; rp = rp->ai_next)
    {
        if (bind(sockfd, rp->ai_addr, rp->ai_addrlen) == 0)
        {
            break;
        }
        perror("bind");
    }
    if (rp == NULL)
    {
        fprintf(stderr, "Could not bind to any address\n");
        freeaddrinfo(result);
        return 1;
    }
    if ((status = getnameinfo(rp->ai_addr, rp->ai_addrlen, host, sizeof(host), service, sizeof(service), NI_NUMERICHOST | NI_NUMERICSERV)) != 0)
    {
        fprintf(stderr, "getnameinfo: %s\n", gai_strerror(status));
        freeaddrinfo(result);
        return 1;
    }
    printf("Server is listening at %s:%s\n", host, service);
    freeaddrinfo(result);

    pthread_t timeout_thread;
    if (pthread_create(&timeout_thread, NULL, mc_timeout_thread, NULL) != 0)
    {
        perror("pthread_create");
        close(sockfd);
        return 1;
    }
    pthread_detach(timeout_thread);

    /* MAIN SERVER LOOP */

    unsigned char buffer[MC_BUFFER_SIZE + 1];
    struct sockaddr_in clientaddr;
    socklen_t clientlen = sizeof(clientaddr);
    ssize_t bytes_read;
    while (mc_running)
    {
        bytes_read = recvfrom(sockfd, buffer, MC_BUFFER_SIZE, 0, (struct sockaddr *)&clientaddr, &clientlen);
        if (bytes_read < 0)
        {
            // check if interrupted by signal
            if (!mc_running)
                break;
            perror("recvfrom");
            continue;
        }
        buffer[bytes_read] = '\0';
        mc_dispatch_client_request(sockfd, buffer, bytes_read, &clientaddr, clientlen);
    }

    /* SERVER LOOP END */

    while (mc_channel_list->head)
    {
        mc_channel_t *tmp = mc_channel_list->head;
        mc_channel_list->head = mc_channel_list->head->next;
        free(tmp);
    }
    while (mc_user_list->head)
    {
        mc_user_t *tmp = mc_user_list->head;
        mc_user_list->head = mc_user_list->head->next;
        free(tmp);
    }
    close(sockfd);
    return 0;
}

void mc_handle_signal(int sig)
{
    (void)sig;
    mc_running = 0;
}

void *mc_timeout_thread()
{
    time_t now;
    struct tm *tm_info;
    char time_str[MC_TIMESTAMP_BUFFER_SIZE];
    int count;
    while (mc_running)
    {
        sleep(MC_SERVER_SLEEP_INTERVAL);
        now = time(NULL);
        tm_info = localtime(&now);
        strftime(time_str, MC_TIMESTAMP_BUFFER_SIZE, MC_TIMESTAMP_FORMAT, tm_info);
        pthread_mutex_lock(&mc_user_mutex);
        mc_remove_inactive_users(time_str);
        count = mc_user_list->count;
        pthread_mutex_unlock(&mc_user_mutex);
        printf("[%s][TIMEOUT CHECK] active users: %d\n", time_str, count);
    }
    return NULL;
}

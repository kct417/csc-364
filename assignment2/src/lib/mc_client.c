#define _GNU_SOURCE

#include <stdio.h>      /* size_t, printf, fprintf, perror, fflush, getchar, putchar */
#include <stdlib.h>     /* malloc, free */
#include <string.h>     /* memset, memcpy */
#include <unistd.h>     /* close, sleep */
#include <time.h>       /* time_t, time, difftime */
#include <signal.h>     /* sig_atomic_t, sigaction, sigemptyset */
#include <pthread.h>    /* pthread_t, pthread_mutex_t, pthread_create, pthread_detach, pthread_mutex_lock, pthread_mutex_unlock */
#include <netdb.h>      /* addrinfo, getaddrinfo, freeaddrinfo, gai_strerror */
#include <sys/types.h>  /* ssize_t */
#include <sys/socket.h> /* socket, connect, recv */
#include <termios.h>    /* termios, tcgetattr, tcsetattr */
#include <ctype.h>      /* isprint */

#include "mustang_chat.h"
#include "mc_client.h"

volatile sig_atomic_t mc_running = 1;

// statically initialized, no need to destroy
pthread_mutex_t mc_input_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mc_keep_alive_mutex = PTHREAD_MUTEX_INITIALIZER;

time_t mc_last_active = 0;

char mc_input_buffer[MC_CLIENT_MAX_INPUT_LEN + 1] = "";
size_t mc_input_len = 0;
char mc_active_channel[MC_CHANNEL_NAME_SIZE + 1] = MC_DEFAULT_CHANNEL;
mc_channel_list_t *mc_channel_list = &(mc_channel_list_t){NULL};

int mc_run_client(const char *host_str, const char *port_str, const char *username)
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
        if (connect(sockfd, rp->ai_addr, rp->ai_addrlen) == 0)
        {
            break;
        }
        perror("connect");
    }
    if (rp == NULL)
    {
        fprintf(stderr, "Could not connect to any address\n");
        freeaddrinfo(result);
        return 1;
    }
    if ((status = getnameinfo(rp->ai_addr, rp->ai_addrlen, host, sizeof(host), service, sizeof(service), NI_NUMERICHOST | NI_NUMERICSERV)) != 0)
    {
        fprintf(stderr, "getnameinfo: %s\n", gai_strerror(status));
        freeaddrinfo(result);
        return 1;
    }
    printf("Client Connected to %s:%s\n", host, service);
    freeaddrinfo(result);

    pthread_t response_thread;
    pthread_t keep_alive_thread;
    if (pthread_create(&response_thread, NULL, mc_response_thread, &sockfd) != 0)
    {
        fprintf(stderr, "Failed to create response thread\n");
        close(sockfd);
        return 1;
    }
    if (pthread_create(&keep_alive_thread, NULL, mc_keep_alive_thread, &sockfd) != 0)
    {
        fprintf(stderr, "Failed to create keep alive thread\n");
        close(sockfd);
        return 1;
    }
    pthread_detach(response_thread);
    pthread_detach(keep_alive_thread);

    mc_send_login_request(sockfd, username);
    mc_send_join_request(sockfd, MC_DEFAULT_CHANNEL);
    mc_update_last_active();
    mc_channel_t *new_channel = (mc_channel_t *)malloc(sizeof(mc_channel_t));
    if (!new_channel)
    {
        perror("malloc");
        close(sockfd);
        return 1;
    }
    memcpy(new_channel->name, MC_DEFAULT_CHANNEL, sizeof(MC_DEFAULT_CHANNEL));
    new_channel->name[MC_CHANNEL_NAME_SIZE] = '\0';
    new_channel->next = mc_channel_list->head;
    mc_channel_list->head = new_channel;

    /* MAIN CLIENT LOOP */

    struct termios oldt, newt;
    if (tcgetattr(STDIN_FILENO, &oldt) != 0)
    {
        perror("tcgetattr");
        close(sockfd);
        return 1;
    }
    newt = oldt;
    // This allows us to read input character by character without waiting for a newline
    newt.c_lflag &= ~(ICANON | ECHO);
    if (tcsetattr(STDIN_FILENO, TCSANOW, &newt) != 0)
    {
        perror("tcsetattr");
        close(sockfd);
        return 1;
    }
    printf("> ");
    fflush(stdout);
    while (mc_running)
    {
        int ch = getchar();
        if (ch == EOF)
            break;
        pthread_mutex_lock(&mc_input_mutex);
        if (ch == '\n')
        {
            mc_input_buffer[mc_input_len] = '\0';
            printf("\n");
            mc_dispatch_client_request(sockfd, mc_input_buffer);
            mc_input_len = 0;
            mc_input_buffer[0] = '\0';
            printf("> ");
            fflush(stdout);
        }
        else if (ch == 127 || ch == '\b')
        {
            if (mc_input_len > 0)
            {
                mc_input_len--;
                mc_input_buffer[mc_input_len] = '\0';
                // Erase the last character from the terminal and move the cursor back
                printf("\b \b");
                fflush(stdout);
            }
        }
        else if (isprint(ch) && mc_input_len < MC_CLIENT_MAX_INPUT_LEN - 1)
        {
            mc_input_buffer[mc_input_len++] = (char)ch;
            mc_input_buffer[mc_input_len] = '\0';
            putchar(ch);
            fflush(stdout);
        }
        pthread_mutex_unlock(&mc_input_mutex);
    }
    if (tcsetattr(STDIN_FILENO, TCSANOW, &oldt) != 0)
        perror("tcsetattr");

    /* CLIENT LOOP END */

    mc_send_logout_request(sockfd);
    while (mc_channel_list->head)
    {
        mc_channel_t *tmp = mc_channel_list->head;
        mc_channel_list->head = mc_channel_list->head->next;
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

void *mc_response_thread(void *arg)
{
    int sockfd = *(int *)arg;
    unsigned char buffer[MC_BUFFER_SIZE + 1];
    ssize_t bytes_read;
    while (mc_running)
    {
        bytes_read = recv(sockfd, buffer, MC_BUFFER_SIZE, 0);
        if (bytes_read < 0)
        {
            perror("recv");
            continue;
        }
        buffer[bytes_read] = '\0';
        mc_dispatch_server_response(buffer, bytes_read);
    }
    return NULL;
}

void *mc_keep_alive_thread(void *arg)
{
    int sockfd = *(int *)arg;
    while (mc_running)
    {
        sleep(MC_CLIENT_SLEEP_INTERVAL);
        double interval = difftime(time(NULL), mc_get_last_active());
        if (interval > MC_CLIENT_KEEP_ALIVE_INTERVAL)
        {
            mc_send_keep_alive_request(sockfd);
            mc_update_last_active();
        }
    }
    return NULL;
}

void mc_update_last_active()
{
    pthread_mutex_lock(&mc_keep_alive_mutex);
    mc_last_active = time(NULL);
    pthread_mutex_unlock(&mc_keep_alive_mutex);
}

time_t mc_get_last_active()
{
    pthread_mutex_lock(&mc_keep_alive_mutex);
    time_t temp = mc_last_active;
    pthread_mutex_unlock(&mc_keep_alive_mutex);
    return temp;
}

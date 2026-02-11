#pragma once

// mc_server.c

/**
 * @brief Start the chat server
 * @param host_str The host IP address as a string
 * @param port_str The port number as a string
 * @return 0 on success, non-zero on failure
 */
int mc_run_server(const char *host_str, const char *port_str);

// mc_client.c

/**
 * @brief Start the chat client
 * @param host_str The host IP address as a string
 * @param port_str The port number as a string
 * @param username The username for login
 * @return 0 on success, non-zero on failure
 */
int mc_run_client(const char *host_str, const char *port_str, const char *username);

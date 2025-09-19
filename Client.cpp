#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <netinet/in.h>
#include <netinet/tcp.h>

#include <iostream>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <string>

#include "common.h"
#include "helpers.h"

using namespace std;

/// @brief This function take a command from the userr, process it and send it to the server. 
/// @param command_buffer 
/// @param sockfd 
void processing_and_send_command(char command_buffer[], int sockfd)
{
    tcp_command tcp_cmd;
    memset(&tcp_cmd, 0, sizeof(tcp_cmd));

    char *command = strtok(command_buffer, " ");
    strcpy(tcp_cmd.command, command);
    char *topic = strtok(NULL, " \n");

    if (topic != NULL)
    {
        strcpy(tcp_cmd.topic, topic);
    }

    int rc = send_all(sockfd, &tcp_cmd, sizeof(tcp_cmd));
    DIE(rc < 0, "send_all");
    if (rc == 0)
    {
        close(sockfd);
        return;
    }

    if (strstr(tcp_cmd.command, "exit"))
    {
        close(sockfd);
        exit(0);
    }
    else if (strstr(tcp_cmd.command, "unsubscribe"))
    {
        cout << "Unsubscribed from topic " << (char *)tcp_cmd.topic << endl;
    }
    else if (strstr(tcp_cmd.command, "subscribe"))
    {
        cout << "Subscribed to topic " << (char *)tcp_cmd.topic << endl;
    }
}


/// @brief This function is the main loop of the client.
///        This function will wait for a command from the user and then send it to the server.
/// @param sockfd 
/// @param client_ip 
/// @param client_port 
void run_client(int sockfd, char *client_ip, uint16_t client_port)
{
    // Set up the poll file descriptors
    struct pollfd poll_fds[2];
    memset(poll_fds, 0, sizeof(poll_fds));

    // Add the STDIN to the poll_fds
    poll_fds[0].fd = STDIN_FILENO;
    poll_fds[0].events = POLLIN;

    // Add the TCP socket to the poll_fds
    poll_fds[1].fd = sockfd;
    poll_fds[1].events = POLLIN;

    while (1)
    {   
        // Use poll to wait for events from the stdin or the server
        int rc = poll(poll_fds, 2, -1);
        DIE(rc < 0, "poll");

        if (poll_fds[0].revents & POLLIN)
        {
            // Take a command from the STDIN and send it to the server
            char command_buffer[100];
            memset(command_buffer, 0, sizeof(command_buffer));

            fgets(command_buffer, sizeof(command_buffer), stdin);
            
            processing_and_send_command(command_buffer, sockfd);
        }
        else
        {
            // Receive a message from the server
            char buffer[sizeof(udp_message) + 10];
            int buffer_len = 0;
            rc = recv_all(sockfd, &buffer_len, sizeof(int));
            rc = recv_all(sockfd, buffer, buffer_len);
            DIE(rc < 0, "recv_all");
            if (rc == 0)
            {
                close(sockfd);
                break;
            }

            cout << client_ip << ":" << client_port << " - " <<  buffer;
        }
    }
}

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IONBF, BUFSIZ);
    if (argc != 4)
    {
        printf("\n Usage: %s <id> <ip> <port>\n", argv[0]);
        return 1;
    }

    // Take the port from the command line
    uint16_t port;
    int rc = sscanf(argv[3], "%hu", &port);
    DIE(rc != 1, "Given port is invalid");

    // Create the client socket

    // Create the actual socket
    const int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    DIE(sockfd < 0, "socket");

    // Deactivate Nagle's algorithm
    int flags = 1;
    rc = setsockopt(sockfd, IPPROTO_TCP, TCP_NODELAY, &flags, sizeof(int));
    DIE(rc < 0, "setsockopt");

    struct sockaddr_in serv_addr;
    socklen_t socket_len = sizeof(struct sockaddr_in);

    memset(&serv_addr, 0, socket_len);
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    rc = inet_pton(AF_INET, argv[2], &serv_addr.sin_addr.s_addr);
    DIE(rc <= 0, "inet_pton");

    // Connect to the server
    rc = connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr));
    DIE(rc < 0, "connect");

    // Take the client ID from the command line
    char buffer[ID_SIZE];
    memset(buffer, 0, sizeof(buffer));
    memcpy(buffer, argv[1], strlen(argv[1]));

    // Send the client ID to the server
    rc = send_all(sockfd, buffer, ID_SIZE);
    DIE(rc < 0, "send_all");
    if (rc == 0)
    {
        close(sockfd);
        return 0;
    }

    char client_ip[INET_ADDRSTRLEN];
    strcpy(client_ip, argv[2]);
    uint16_t client_port = port;

    // Run the client
    run_client(sockfd, client_ip, client_port);

    // Close the socket
    close(sockfd);

    return 0;
}

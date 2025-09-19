#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
#include <cmath>

#include "common.h"
#include "helpers.h"

using namespace std;

struct tcp_client
{
    int fd;
    int state; // 0 - disconnected, 1 - connected
};

/// @brief This function processes the command received from the TCP client.
/// Has treee cases:
/// 1. unsubscribe from a topic => removes the client from the topic map and the topic from the
///                                client map
/// 2. subscribe to a topic => adds the client to the topic map and the topic to the client map
/// 3. exit => disconnects the client, deletes him from all the topics he had subscribed to but
///            keeps the list of his topics for a possible reconnect
/// @param command
/// @param clients_map
/// @param fd_to_client_id_map
/// @param poll_fds
/// @param poz_fd
/// @param client_to_topics
/// @param topic_to_clients
void processing_command(tcp_command command, unordered_map<string, tcp_client> &clients_map,
                        unordered_map<int, string> &fd_to_client_id_map,
                        vector<struct pollfd> &poll_fds, int poz_fd,
                        unordered_map<string, unordered_set<string>> &client_to_topics,
                        unordered_map<string, unordered_set<string>> &topic_to_clients)
{
    if (command.topic != NULL && (strchr(command.topic, '*') || strchr(command.topic, '+')))
    {
        perror("Invalid topic (wild card not implemented)");
        return;
    }

    int fd = poll_fds[poz_fd].fd;
    if (strstr(command.command, "unsubscribe"))
    {
        // Sterg clientul de la topic
        string client_id = fd_to_client_id_map[fd];
        client_to_topics[client_id].erase(command.topic);
        topic_to_clients[command.topic].erase(client_id);
    }
    else if (strstr(command.command, "subscribe"))
    {
        // Adaug clientul la topic
        string client_id = fd_to_client_id_map[fd];
        client_to_topics[client_id].insert(command.topic);
        topic_to_clients[command.topic].insert(client_id);
    }
    else if (strstr(command.command, "exit"))
    {
        // Deconectez clientul
        string client_id = fd_to_client_id_map[fd];
        for (auto topic : client_to_topics[client_id])
        {
            topic_to_clients[topic].erase(client_id);
        }
        fd_to_client_id_map.erase(fd);
        clients_map[client_id].state = 0;
        poll_fds.erase(poll_fds.begin() + poz_fd);
        close(fd);
        cout << "Client " << client_id << " disconnected." << endl;
    }
}

/// @brief This function sends a message to all the clients that are subscribed to a topic.
/// @param outbuffer
/// @param buffer_len
/// @param topic
/// @param clients_map
/// @param topic_to_clients
void send_message_to_clients(char outbuffer[], int buffer_len, string topic,
                             unordered_map<string, tcp_client> &clients_map,
                             unordered_map<string, unordered_set<string>> &topic_to_clients)
{
    unordered_set<string> clients_id = topic_to_clients[topic];
    for (auto client_id : clients_id)
    {
        int fd = clients_map[client_id].fd;
        int rc = send_all(fd, &buffer_len, sizeof(int));
        DIE(rc < 0, "send_all");
        rc = send_all(fd, outbuffer, buffer_len);
        DIE(rc < 0, "send_all");
    }
}

/// @brief This function processes the UDP message in to a string and then use the
///        send_message_to_clients to send it to all the clinets that are subscribed to the topic.
/// @param buffer
/// @param buffer_len
/// @param clients_map
/// @param topic_to_clients
void processing_and_sending_to_tcp_clients(char buffer[], int buffer_len,
                                           unordered_map<string, tcp_client> &clients_map,
                                           unordered_map<string, unordered_set<string>> &topic_to_clients)
{
    udp_message udp_msg;
    memset(&udp_msg, 0, sizeof(udp_msg));
    memcpy(&udp_msg, buffer, buffer_len);

    char topic[TOPIC_SIZE + 1];
    strncpy(topic, udp_msg.topic, TOPIC_SIZE);
    topic[TOPIC_SIZE] = '\0';

    if (strchr(topic, '*') || strchr(topic, '+'))
    {
        perror("Invalid topic (wild card not accepted)");
        return;
    }

    switch (udp_msg.data_type)
    {
    case 0: // INT
    {
        uint8_t sign = *(uint8_t *)udp_msg.payload;
        uint32_t value = ntohl(*(uint32_t *)(udp_msg.payload + 1));
        int payload = 0;
        if (sign)
        {
            payload = -1 * (int)value;
        }
        else
        {
            payload = (int)value;
        }

        char payload_str[100];
        sprintf(payload_str, "%d", payload);
        buffer_len = strlen(topic) + strlen(payload_str) + 1 + 9 + 1 + 1;
        char client_buffer[buffer_len];
        memset(client_buffer, 0, sizeof(client_buffer));
        snprintf(client_buffer, sizeof(client_buffer), "%s - INT - %s\n", topic, payload_str);
        send_message_to_clients(client_buffer, buffer_len, topic, clients_map, topic_to_clients);

        break;
    }

    case 1: // SHORT_REAL
    {
        uint16_t payload = ntohs(*(uint16_t *)udp_msg.payload);
        double payload_double = (double)payload / 100.0;

        char payload_str[100];
        sprintf(payload_str, "%.2f", payload_double);
        buffer_len = strlen(topic) + strlen(payload_str) + 17 + 1 + 1;
        char client_buffer[buffer_len];
        memset(client_buffer, 0, sizeof(client_buffer));
        snprintf(client_buffer, sizeof(client_buffer), "%s - SHORT_REAL - %s\n", topic, payload_str);
        send_message_to_clients(client_buffer, buffer_len, topic, clients_map, topic_to_clients);

        break;
    }

    case 2: // FLOAT
    {
        uint8_t signe = *(uint8_t *)udp_msg.payload;
        uint32_t value = ntohl(*(uint32_t *)(udp_msg.payload + 1));
        uint8_t zeciaml = *(uint8_t *)(udp_msg.payload + sizeof(uint32_t) + 1);
        double payload = 0;
        if (signe)
        {
            payload = -1 * (double)value / (double)pow(10, zeciaml);
        }
        else
        {
            payload = (double)value / (double)pow(10, zeciaml);
        }

        char payload_str[100];
        sprintf(payload_str, "%.8g", payload);
        buffer_len = strlen(topic) + strlen(payload_str) + 1 + 11 + 1 + 1;
        char client_buffer[buffer_len];
        memset(client_buffer, 0, sizeof(client_buffer));
        snprintf(client_buffer, sizeof(client_buffer), "%s - FLOAT - %s\n", topic, payload_str);
        send_message_to_clients(client_buffer, buffer_len, topic, clients_map, topic_to_clients);

        break;
    }

    case 3: // STRING
    {
        char payload[PAYLOAD_SIZE + 1];
        memset(payload, 0, sizeof(payload));
        strncpy(payload, udp_msg.payload, PAYLOAD_SIZE);
        payload[PAYLOAD_SIZE + 1] = '\0';

        buffer_len = strlen(topic) + strlen(payload) + 1 + 12 + 1 + 1;
        char client_buffer[buffer_len];
        memset(client_buffer, 0, sizeof(client_buffer));
        snprintf(client_buffer, sizeof(client_buffer), "%s - STRING - %s\n", topic, payload);
        send_message_to_clients(client_buffer, buffer_len, topic, clients_map, topic_to_clients);

        break;
    }

    default:
        break;
    }
}

/// @brief This is the main function of the server. This function represent the main loop of the server.
///        In this function the TCP clients are accepted in to the server and the UDP messages are received,
///        processed and than sent to the TCP clients that are subscribed to that topic.
/// @param listenfd
/// @param messagesfd_udp
void run_server(int listenfd, int messagesfd_udp)
{

    vector<struct pollfd> poll_fds(3);
    int rc;

    // Set up the TCP socket for listening
    rc = listen(listenfd, SOMAXCONN);
    DIE(rc < 0, "listen");

    // Add the listening socket to the poll_fds
    poll_fds[0].fd = listenfd;
    poll_fds[0].events = POLLIN;

    // Add the UDP socket to the poll_fds
    poll_fds[1].fd = messagesfd_udp;
    poll_fds[1].events = POLLIN;

    // Add the STDIN to the poll_fds
    poll_fds[2].fd = STDIN_FILENO;
    poll_fds[2].events = POLLIN;

    // Create the maps for the clients ID -> fd + state
    unordered_map<string, tcp_client> clients_map;

    // Create the map for the fd -> client_id
    unordered_map<int, string> fd_to_client_id_map;

    // Create tow maps for the topics -> clients and clients -> topics
    unordered_map<string, unordered_set<string>> client_to_topics;
    unordered_map<string, unordered_set<string>> topic_to_clients;

    while (1)
    {
        // Use poll to wait for events on a socket
        rc = poll(poll_fds.data(), poll_fds.size(), -1);
        DIE(rc < 0, "poll");

        for (int i = 0; i < (int)poll_fds.size(); i++)
        {
            if (poll_fds[i].revents & POLLIN)
            {
                if (poll_fds[i].fd == listenfd)
                {
                    // Accept a new TCP client connection
                    struct sockaddr_in cli_addr;
                    socklen_t cli_len = sizeof(cli_addr);
                    int newsockfd = accept(listenfd, (struct sockaddr *)&cli_addr, &cli_len);
                    DIE(newsockfd < 0, "accept");
                    if (newsockfd == 0)
                    {
                        close(newsockfd);
                        break;
                    }

                    // Deactivate Nagle's algorithm
                    int flags = 1;
                    rc = setsockopt(newsockfd, IPPROTO_TCP, TCP_NODELAY, &flags, sizeof(int));
                    DIE(rc < 0, "setsockopt");

                    // Take the client ID from the TCP client
                    char client_id[ID_SIZE];
                    rc = recv_all(newsockfd, client_id, ID_SIZE);
                    DIE(rc < 0, "recv_all");
                    if (rc == 0)
                    {
                        close(newsockfd);
                        break;
                    }

                    // Check if the client has been connected before
                    if (clients_map.find(client_id) != clients_map.end())
                    {
                        // Check if the client is already connected
                        if (clients_map[client_id].state == 1)
                        {
                            cout << "Client " << client_id << " already connected." << endl;
                            close(newsockfd);
                            continue;
                        }
                        else
                        {
                            // If is not connected, reconnect him and plug him to all of his topics
                            clients_map[client_id].fd = newsockfd;
                            clients_map[client_id].state = 1;
                            fd_to_client_id_map[newsockfd] = client_id;
                            for (auto topic : client_to_topics[client_id])
                            {
                                topic_to_clients[topic].insert(client_id);
                            }
                        }
                    }
                    else
                    {
                        // If the client is for the first time on the server, add him to the maps
                        tcp_client new_client;
                        new_client.fd = newsockfd;
                        new_client.state = 1;

                        clients_map[client_id] = new_client;
                        fd_to_client_id_map[newsockfd] = client_id;
                    }

                    // Add the new client to the fds poll
                    poll_fds.push_back({newsockfd, POLLIN, 0});
                    cout << "New client " << client_id << " connected from "
                         << inet_ntoa(cli_addr.sin_addr) << ":" << ntohs(cli_addr.sin_port) << "." << endl;
                }
                else if (poll_fds[i].fd == messagesfd_udp)
                {
                    // Receive a message from an UDP client
                    char buffer[sizeof(udp_message)];
                    memset(buffer, 0, sizeof(buffer));
                    int buffer_len = 0;

                    struct sockaddr_in udp_cli_addr;
                    socklen_t udp_cli_len = sizeof(udp_cli_addr);
                    rc = recvfrom(messagesfd_udp, buffer, sizeof(buffer), 0, (sockaddr *)&udp_cli_addr, &udp_cli_len);
                    DIE(rc < 0, "recvfrom");
                    if (rc == 0)
                    {
                        close(messagesfd_udp);
                        break;
                    }
                    buffer_len = rc;

                    processing_and_sending_to_tcp_clients(buffer, buffer_len, clients_map, topic_to_clients);
                }
                else if (poll_fds[i].fd == STDIN_FILENO)
                {
                    // Server receives a command from the STDIN
                    char command[10];
                    memset(command, 0, sizeof(command));
                    cin >> command;
                    if (strstr(command, "exit"))
                    {
                        // If the command is valid => command == exit => close all the clients and exit
                        for (auto &[fd, id] : fd_to_client_id_map)
                        {
                            close(fd);
                        }
                        close(messagesfd_udp);
                        return;
                    }
                    else
                    {
                        perror("Invalid command");
                    }
                }
                else
                {
                    // Receive a command from a TCP client
                    tcp_command command;
                    memset(&command, 0, sizeof(command));

                    rc = recv_all(poll_fds[i].fd, &command, sizeof(command));
                    DIE(rc < 0, "recv_all");
                    if (rc == 0)
                    {
                        close(poll_fds[i].fd);
                        fd_to_client_id_map.erase(poll_fds[i].fd);
                        clients_map[fd_to_client_id_map[poll_fds[i].fd]].state = 0;
                        continue;
                    }

                    processing_command(command, clients_map, fd_to_client_id_map, poll_fds, i, client_to_topics, topic_to_clients);
                }
            }
        }
    }
}

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IONBF, BUFSIZ);
    if (argc != 2)
    {
        cout << "Usage: " << argv[0] << " <port>" << endl;
        return 1;
    }

    // Receve the port from the command line
    uint16_t port;
    int rc = sscanf(argv[1], "%hu", &port);
    DIE(rc != 1, "Given port is invalid");

    // Create a TCP socket for listening to clients

    // Obtain the acctual socket
    const int listenfd_tcp = socket(AF_INET, SOCK_STREAM, 0);
    DIE(listenfd_tcp < 0, "socket");

    // Make the socket reusable
    const int enable = 1;
    if (setsockopt(listenfd_tcp, SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(int)) < 0)
        perror("setsockopt(SO_REUSEADDR) failed");

    // Deactivate Nagle's algorithm
    int flags = 1;
    rc = setsockopt(listenfd_tcp, IPPROTO_TCP, TCP_NODELAY, &flags, sizeof(int));
    DIE(rc < 0, "setsockopt");

    struct sockaddr_in serv_addr;
    socklen_t socket_len = sizeof(struct sockaddr_in);
    memset(&serv_addr, 0, socket_len);
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    serv_addr.sin_addr.s_addr = INADDR_ANY;

    // Bind the TCP socket to the server address
    rc = bind(listenfd_tcp, (const struct sockaddr *)&serv_addr, sizeof(serv_addr));
    DIE(rc < 0, "bind");

    // Create a UDP socket for receiving messages

    const int messagesfd_udp = socket(AF_INET, SOCK_DGRAM, 0);
    DIE(messagesfd_udp < 0, "socket");

    // Make the socket reusable
    const int enable_udp = 1;
    if (setsockopt(messagesfd_udp, SOL_SOCKET, SO_REUSEADDR, &enable_udp, sizeof(int)) < 0)
        perror("setsockopt(SO_REUSEADDR) failed");

    struct sockaddr_in serv_addr_udp;
    socklen_t socket_len_udp = sizeof(sockaddr_in);
    memset(&serv_addr_udp, 0, socket_len_udp);
    serv_addr_udp.sin_family = AF_INET;
    serv_addr_udp.sin_port = htons(port);
    serv_addr_udp.sin_addr.s_addr = INADDR_ANY;

    // Bind the UDP socket to the server address
    rc = bind(messagesfd_udp, (const struct sockaddr *)&serv_addr_udp, sizeof(serv_addr_udp));
    DIE(rc < 0, "bind");

    // Run the server
    run_server(listenfd_tcp, messagesfd_udp);

    // Close the UDP and TCP sockets
    close(listenfd_tcp);
    close(messagesfd_udp);

    return 0;
}

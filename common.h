#ifndef __COMMON_H__
#define __COMMON_H__

#include <stddef.h>
#include <stdint.h>

#define ID_SIZE 20
#define COMMAND_SIZE 20
#define TOPIC_SIZE 50
#define PAYLOAD_SIZE 1500

int send_all(int sockfd, void *buff, size_t len);
int recv_all(int sockfd, void *buff, size_t len);

struct __attribute__((packed)) udp_message
{
    char topic[TOPIC_SIZE];
    uint8_t data_type;
    char payload[PAYLOAD_SIZE];
};

struct __attribute__((packed)) tcp_command
{
    char command[COMMAND_SIZE];
    char topic[TOPIC_SIZE + 1];
};

#endif

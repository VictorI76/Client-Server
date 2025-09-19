#include "common.h"

#include <sys/socket.h>
#include <sys/types.h>
#include <iostream>

using namespace std;

/// @brief Receives a message from the socket and stores it in the buffer 
///		   ensuring that the entire message is received.
/// @param sockfd 
/// @param buffer 
/// @param len 
/// @return 
int recv_all(int sockfd, void *buffer, size_t len)
{
	size_t bytes_received = 0;
	size_t bytes_remaining = len;
	char *buff = (char *)buffer;

	while (bytes_remaining)
	{
		int rc = recv(sockfd, buff + bytes_received, bytes_remaining, 0);
		if (rc < 0)
		{
			perror("recv");
			return -1;
		}

		if (rc == 0)
			break;

		bytes_received += rc;
		bytes_remaining -= rc;
	}

	return bytes_received;
}

/// @brief Sends a message to the socket and makes sure that all the bytes
///		   are sent.
/// @param sockfd 
/// @param buffer 
/// @param len 
/// @return 
int send_all(int sockfd, void *buffer, size_t len)
{
	size_t bytes_sent = 0;
	size_t bytes_remaining = len;
	char *buff = (char *)buffer;


	while (bytes_remaining)
	{
		int rc = send(sockfd, buff + bytes_sent, bytes_remaining, 0);
		if (rc < 0)
		{
			perror("send");
			return -1;
		}

		if (rc == 0)
			break;

		bytes_sent += rc;
		bytes_remaining -= rc;
	}

	return bytes_sent;
}

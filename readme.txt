Client-Server Aplication

To implement both the client and the server, I started from the implementations from the lab 7.
https://gitlab.cs.pub.ro/pcom/pcom-laboratoare-public/-/tree/master/lab7

Client

Main function:

1.  Create the socket with function socket() - a TCP socket for IPV4.

2.  Deactivate Nagle's algorithm to avoid delays in transmission.

3.  Set up the sockaddr_in with the server's port and IP and then connected the
    client to the server using connect() after the connection is confirmed
    the client sends his ID to be recognized by the server.

4.  Start the client using run_client().


Run_client function:

1.  Create the fds array (poll_fds) and add the fd for STDIN and for the socket that
    communicates with the server.

2.  If there is an event from STDIN => the client tries to send a command to
    the server using the function processing_and_send_command().

3.  If there is an event on the sockfd => the client received a message from
    the server and prints it to the STDOUT.


Processing_and_send_command function:

1.  First we parse the command into the tcp_command structure.

2.  Send it to the server.

3.  Print to STDOUT the command.



Server

Main function:

1.  Create the listen port for the TCP clients using socket(), deactivate the Nagle's
    algorithm and make it reusable so that there are no problems when successive
    tests are performed.

2.  Set up the serv_addr variable so the server can bind to all of the available
    interfaces.

3.  Bind the TCP socket to the server address.

4.  Create the UDP socket, the steps are similar to the TCP socket, without the deactivation
    of the Nagle's algorithm.

5. Run the Server using run_server().


Run_server function:

1.  Create a resizable array of fds, then add to it the listenfd which receives connection
    requests from TCP clients, the messagesfd_udp from which messages from UDP clients are
    received and the STDIN_FILENO where the server waits for the "exit" command.
    Initialize the maps that store links between fds and client_ids and links between
    clients and topics

2.  The main loop of the server where, by using poll() function, the server waits for events
    to happen.

3.  After an event occurs it iterates through the array of fds to see if it's a new client
    that tries to connect, the exit command, a message from the UDP socket or a command from a connected client.

4.  If it is a new connection the server accepts it, deactivates the Nagle's algorithm and
    gets its ID. Then:
        - checks if is a client that is already connected
        - if it was connected before => reactivates its notification from the topics he was
          subscribed to
        - if it is a completely new client => adds it to all the maps that store the information
          about the clients

5.  If it is the "exit" command the server closes all connections and shuts down.

6.  If it is a message from an UDP client, it processes and sends it to the right clients using
    rocessing_and_sending_to_tcp_clients() function.

7.  If it is a command from a client, it executes it using processing_command() function.


Processing_and_sending_to_tcp_clients function:

- This function is used in the run_server() function, when the server gets a message from an
  UDP client process it and send it to the correct TCP clients.

1.  The function parses the message to get the topic, paylode type and the paylode.

2.  The program processes the payload depending on its type:
    - type == 0 => INT
    - type == 1 => SHORT_REAL
    - type == 2 => FLOAT
    - type == 3 => STRING

3.  After processing, it sends a specific message containing the paylode using
    send_message_to_clients() function.


Send_message_to_clients function:

- This function sends the message received to all the clients who are subscribing to
  the specified topic.
- The function first sends an int with the lenght of the message, and then the message.


Processing_command function:

- This function executes the commands sent by the client.

1.  If the command is "unsubscribe" then the topic will be deleted from the client's
    topics list, and then the client will be deleted from the topic's clients list and
    the client will not receive any more notifications.

2.  If the command is "subscribe" the topic will be added to the client's topics list
    and the client will be added to the topic's clients list and now the client will
    get notifications from the topic.

3.  If the command is exit then the client status will be set to 0 (disconnected)
    and the client will be eliminated from the topic's clients list and
    the client will not receive any more notifications.
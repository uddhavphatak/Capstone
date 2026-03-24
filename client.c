#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <string.h>

#define PORT     23232
#define BUF_SIZE 100

int main() 
{
  struct sockaddr_in Server_info;
  int Socket_FD;
  int result;

  char message[BUF_SIZE];
  char Message_From_Server[BUF_SIZE];

  printf("Initiating connection ...\n");

  // Create socket
  Socket_FD = socket(AF_INET, SOCK_STREAM, 0);
  if (Socket_FD == -1) 
  {
    perror("Socket creation failed");
    return -1;
  }

  // Server address information
  memset(&Server_info, 0, sizeof(Server_info));
  Server_info.sin_family      = AF_INET;
  Server_info.sin_port        = htons(PORT);
  Server_info.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Connect to server
    result = connect(Socket_FD, (struct sockaddr *)&Server_info, sizeof(Server_info));
    if (result < 0) 
    {
      perror("Connect failed");
      close(Socket_FD);
      return -1;
    }

    printf("Connected to server.\n");

    while (1) 
    {
      memset(message, 0, BUF_SIZE);

      printf("Type a message to server (or 'end' to quit): ");
      fflush(stdout);

      if (fgets(message, BUF_SIZE, stdin) == NULL) 
      {
        break;
      }
      message[strcspn(message, "\n")] = '\0';
     
      result = write(Socket_FD, message, strlen(message));
      if (result < 0) 
      {
        perror("Write failed");
        close(Socket_FD);
        return -1;
      }

      if (strcmp(message, "end") == 0) 
      {
        printf("Closing connection ...\n");
        close(Socket_FD);
       	return 0;
      }
     
      // Clear server message buffer before reading
      memset(Message_From_Server, 0, BUF_SIZE);
     
      result = read(Socket_FD, Message_From_Server, BUF_SIZE - 1);
      if (result < 0) 
      {
        perror("Read failed");
        close(Socket_FD);
        return -1;
      }
      if (result == 0) 
      { 
        printf("Server disconnected.\n");
        break;
        }

        printf("Message from server >> %s\n", Message_From_Server);
    }

    close(Socket_FD);
    return 0;
}

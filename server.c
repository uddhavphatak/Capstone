#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/ip.h>
#include <string.h>

#define PORT     23232
#define BUF_SIZE 100

int main() 
{
  struct sockaddr_in Server_info, Client_info;
  socklen_t Client_Info_Len = sizeof(struct sockaddr_in); 
  
  int Socket_Serv_FD, Socket_Client_FD;
  int result;
  int opt = 1;
  char message[BUF_SIZE];
  char Message_From_Client[BUF_SIZE];

  printf("Server initiating ... \n");
 
  // Create socket
  Socket_Serv_FD = socket(AF_INET, SOCK_STREAM, 0);
  if (Socket_Serv_FD < 0) 
  {
    perror("Socket creation failed"); 
    return -1;
  }
 
  if (setsockopt(Socket_Serv_FD, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) 
  {
    perror("setsockopt failed");
    close(Socket_Serv_FD);
    return -1;
  }

  // Binding information
  memset(&Server_info, 0, sizeof(Server_info)); 
  Server_info.sin_family      = AF_INET;
  Server_info.sin_port        = htons(PORT);
  Server_info.sin_addr.s_addr = INADDR_ANY;
 
  // Bind socket to port
  result = bind(Socket_Serv_FD, (struct sockaddr *)&Server_info, sizeof(Server_info));
  if (result < 0) 
  {
    perror("Binding socket failed");
    close(Socket_Serv_FD);
    return -1;
  }

  result = listen(Socket_Serv_FD, 5);
  if (result < 0) 
  {
    perror("Listen failed");
    close(Socket_Serv_FD);
    return -1;
  }
 
  printf("Waiting for client connection on port %d ...\n", PORT);
 
  // Accept a client connection
  Socket_Client_FD = accept(Socket_Serv_FD,
                             (struct sockaddr *)&Client_info,
                             &Client_Info_Len);
  if (Socket_Client_FD < 0) 
  {
    perror("Accept failed");
    close(Socket_Serv_FD);
    return -1;
  }
 
  printf("Client connected.\n");
 
  while (1) 
  {
    memset(Message_From_Client, 0, BUF_SIZE);
   
    // Read message from client
    result = read(Socket_Client_FD, Message_From_Client, BUF_SIZE - 1);
    if (result < 0) 
    {
      perror("Read failed");
      break;
    }
    if (result == 0)
    {
      printf("Client disconnected.\n");
      break;
    }
   
    printf("Message from client >> %s\n", Message_From_Client);
   
    // Close connection when client sends 'end'
    if (strcmp(Message_From_Client, "end") == 0) 
    {
      printf("Closing connection ...\n");
      break;
    }
   
    // Prompt server operator for reply
    printf("Type a message to the client: ");
    fflush(stdout);
   
    if (fgets(message, BUF_SIZE, stdin) == NULL) 
    {
      break;
    }
   
    // Strip trailing newline left by fgets
    message[strcspn(message, "\n")] = '\0';
   
    // Send message to client
    result = write(Socket_Client_FD, message, strlen(message));
    if (result < 0) 
    {
      perror("Write failed");
      break;
    }
  } 
  
  close(Socket_Client_FD);
  close(Socket_Serv_FD); 
  return 0; 
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <openssl/ssl.h>
#include <openssl/err.h>

#define FAIL    -1
#define BUFFER  1024

int OpenConnection(const char *hostname, int port)
{
  int sd;
  struct hostent     *host;
  struct sockaddr_in  addr;

  // Resolve hostname to IP address 
  host = gethostbyname(hostname);
 
  if (host == NULL) 
  {
    fprintf(stderr, "Could not resolve hostname '%s': %s\n",
		    hostname, hstrerror(h_errno));
    exit(EXIT_FAILURE);
  }
 
  sd = socket(AF_INET, SOCK_STREAM, 0);
  if (sd < 0) 
  {
    perror("Socket creation failed");
    exit(EXIT_FAILURE);
  }
 
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port   = htons(port);
 
  // Copy the resolved address from the hostent struct 
  memcpy(&addr.sin_addr.s_addr, host->h_addr, host->h_length);
 
  if (connect(sd, (struct sockaddr *)&addr, sizeof(addr)) < 0) 
  {
    perror("Connect failed");
    close(sd);
    exit(EXIT_FAILURE);
  }
 
  return sd;
}

SSL_CTX *InitCTX()
{
  SSL_CTX *ctx;

  OpenSSL_add_all_algorithms();
  SSL_load_error_strings();

  ctx = SSL_CTX_new(TLS_client_method());
  if (ctx == NULL) 
  {
    ERR_print_errors_fp(stderr);
    exit(EXIT_FAILURE);
  }
 
  return ctx;
}

void ShowCerts(SSL *ssl)
{
  X509 *cert;
  char *line;

  cert = SSL_get_peer_certificate(ssl);
  if (cert != NULL) 
  {
    printf("Server certificates:\n");
    line = X509_NAME_oneline(X509_get_subject_name(cert), 0, 0);
    printf("  Subject : %s\n", line);
    free(line);
    line = X509_NAME_oneline(X509_get_issuer_name(cert), 0, 0);
    printf("  Issuer  : %s\n", line);
    free(line);
    X509_free(cert);
  } 
  else 
  {
    printf("No server certificates presented.\n");
  }
}

int main(int argc, char *argv[])
{
  SSL_CTX *ctx;
  SSL     *ssl;
  int      server_fd;
  int      port;
  char     message[BUFFER];
  char     Message_From_Server[BUFFER];
  pid_t    pid;
  int      bytes;

  if (argc != 3) 
  {
    fprintf(stderr, "Usage: %s <hostname> <port>\n", argv[0]);
    exit(EXIT_FAILURE);
  }

  port = atoi(argv[2]);
  if (port <= 0 || port > 65535) 
  {
    fprintf(stderr, "Invalid port number: %s\n", argv[2]);
    exit(EXIT_FAILURE);
  }

  printf("CryptChat SSL Client starting ...\n");

  // Initialise SSL library 
  SSL_library_init();

  // Create SSL context 
  ctx = InitCTX();

  // Open TCP connection to server 
  server_fd = OpenConnection(argv[1], port);

  /* Wrap the TCP socket in an SSL object */
  ssl = SSL_new(ctx);
  SSL_set_fd(ssl, server_fd);

  /* Perform SSL handshake with the server */
  if (SSL_connect(ssl) <= 0) 
  {
    ERR_print_errors_fp(stderr);
    SSL_free(ssl);
    close(server_fd);
    SSL_CTX_free(ctx);
    exit(EXIT_FAILURE);
  }
 
  printf("[+] Connected with %s encryption.\n", SSL_get_cipher(ssl));
  ShowCerts(ssl);

  /*
   * Fork into two processes:
   *   Child  → reads user input and sends to server (stdin → SSL_write)
   *   Parent → reads from server and prints to terminal (SSL_read → stdout)
   *
   * This gives full-duplex console chat without blocking either direction.
   */
  pid = fork();
  if (pid < 0) 
  {
    perror("Fork failed");
    SSL_shutdown(ssl);
    SSL_free(ssl);
    close(server_fd);
    SSL_CTX_free(ctx);
    exit(EXIT_FAILURE);
  }
 
  if (pid == 0) 
  {
    while (1) 
    {
      memset(message, 0, BUFFER);
     
      printf("Type a message to server (or 'end' to quit): ");
      fflush(stdout);
     
      if (fgets(message, BUFFER, stdin) == NULL) 
      {
        break;
      }
      message[strcspn(message, "\n")] = '\0'; 
      
      if (SSL_write(ssl, message, strlen(message)) <= 0) 
      {
        ERR_print_errors_fp(stderr);
       	break;
      }
     
      if (strcmp(message, "end") == 0)
      {
        printf("Closing connection ...\n");
       	SSL_shutdown(ssl);
       	SSL_free(ssl);
       	close(server_fd);
       	SSL_CTX_free(ctx);
       	exit(EXIT_SUCCESS);
      }
    }
   
    exit(EXIT_SUCCESS);   
  }
 
  while (1) 
  {
    memset(Message_From_Server, 0, BUFFER);
   
    bytes = SSL_read(ssl, Message_From_Server, BUFFER - 1);
    if (bytes <= 0) 
    {
      int err = SSL_get_error(ssl, bytes);
      if (err == SSL_ERROR_ZERO_RETURN) 
      {
        printf("Server closed the connection.\n");
      } 
      else 
      {
        ERR_print_errors_fp(stderr);
      }
      break;
    }
   
    printf("Message from server >> %s\n", Message_From_Server);
  }

  SSL_shutdown(ssl);
  SSL_free(ssl);
  close(server_fd);
  SSL_CTX_free(ctx);
  return 0;
}
